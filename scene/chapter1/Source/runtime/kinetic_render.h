#pragma once

#include "canyon_render.h"
#include "forge_atmosphere.h"
#include "kinetic_props.h"

namespace market {
// One node per part. The chapter's immutable material buffers and
// graph residency counts remain independent of the moving geometry.
class KineticRig {
 public:
  void Load(const fs::path& assets, const streaming::ChunkManifest& manifest,
            std::vector<SpatialDraw>& chunks, CanyonRenderer& renderer,
            std::unordered_set<std::string>& textures) {
    props_ = kinetic::Load(assets);
    loads_.resize(props_.size());
    parts_.reserve(props_.size());
    for (auto& prop : props_) {
      const auto it = std::find_if(manifest.chunks.begin(), manifest.chunks.end(),
                                   [&](const auto& chunk) { return chunk.id == prop.chunk; });
      if (it == manifest.chunks.end())
        throw std::runtime_error("Unknown kinetic chunk: " + prop.id);
      const size_t owner = it - manifest.chunks.begin();
      auto& chunk = chunks.at(owner);
      const auto batches = canyon_mesh::Read(assets / fs::u8path(prop.mesh));
      streaming::WorldBounds box;
      for (const auto& batch : batches)
        for (const auto& tri : batch.tris) {
          if (prop.bridge_span) prop.bridge_span->AddBoard(tri, prop.pivot);
          for (const auto& v : tri) box.Include(v.p);
        }
      auto* node = Node::create();
      chunk.root->addChild(node);
      Part part{box, owner, chunk.slices.size(), {}};
      const auto stats = renderer.DrawObj(node, batches, false, textures, nullptr, true,
                                          prop.bridge_span ? &part.materials : nullptr);
      if (!box.Valid() || !stats.draws)
        throw std::runtime_error("Missing or empty kinetic mesh: " + prop.mesh);
      node->setCameraMask(kWorld, true);
      chunk.slices.push_back({node, box, {}, stats.draws, stats.triangles, {}, true});
      triangles_ += stats.triangles;
      if (prop.motion == kinetic::Motion::Hammer && prop.spark) ++hammers_;
      if (prop.bridge_span) {
        const auto& span = *prop.bridge_span;
        const auto d = wartable::Vec(span.end) - wartable::Vec(span.start);
        const float inv = 1.f / (d.x * d.x + d.z * d.z);
        const Vec4 projection{d.x * inv, d.z * inv, span.U(prop.pivot), span.hinge};
        for (auto* s : part.materials) {
          Uniform(s, "u_bridgeSpan", projection);
          Uniform(s, "u_bridgeAxis", wartable::Vec(prop.axis));
        }
        // Keep translation on the node. The vertex stage bends planks, ropes,
        // chains and lamps together without a per-frame geometry upload.
        node->setPosition3D(wartable::Vec(prop.pivot));
      }
      parts_.push_back(std::move(part));
    }
  }

  void AdvanceBridges(std::optional<exploration::Vec3> feet, float dt, float speed, float stride) {
    kinetic::AdvanceBridges(props_, loads_, feet, dt, speed, stride);
  }
  void ResetBridges() { std::fill(loads_.begin(), loads_.end(), kinetic::BridgeLoad{}); }
  const kinetic::BridgeLoadState& Loads() const { return loads_; }
  std::optional<float> BridgeOffset(exploration::Vec3 feet) const {
    for (size_t i = 0; i < props_.size(); ++i)
      if (props_[i].bridge_span && props_[i].bridge_span->Contains(feet))
        return kinetic::BridgeVerticalOffset(props_[i], parts_[i].pose, feet);
    return {};
  }

  struct Probe {
    std::string_view node;
    double clock;
  };
  void Update(double time, std::vector<SpatialDraw>& chunks, ForgeAtmosphere* fx,
              std::optional<Probe> probe) {
    const double clock = probe ? probe->clock : time;
    if (parts_.empty()) return;
    if (fx) fx->AdvanceStrikes(clock);
    for (size_t i = 0; i < parts_.size(); ++i) {
      auto& part = parts_[i];
      const auto& prop = props_[i];
      auto& draw = chunks[part.chunk].slices[part.slice];
      const bool animate = !probe || prop.node == probe->node || prop.id == probe->node;
      part.pose = kinetic::Sample(prop, animate ? clock : 0, loads_[i]);
      const auto& pose = part.pose;
      // The exporter already subtracted the pivot from these OBJ vertices.
      // Place the rotated local mesh at the world pivot plus its travel.
      // With no scaling the inverse-transpose normal matrix is R itself.
      Mat4 transform;
      Mat4::createRotation(wartable::Vec(pose.axis),
                           float(std::remainder(pose.degrees, 360.) * kinetic::kTau / 360.),
                           &transform);
      const auto position = wartable::Vec(prop.pivot);
      transform.m[12] = position.x;
      transform.m[13] = position.y;
      transform.m[14] = position.z;
      if (prop.bridge_span) {
        const kinetic::BridgeMotion m(pose);
        const Vec4 motion{m.sine, m.bend, m.heave, m.sag};
        for (auto* s : part.materials) Uniform(s, "u_bridgeMotion", motion);
        // Every partially pinned vertex is between the rest and rotated boxes.
        draw.bounds = Transformed(part.bounds, transform);
        draw.bounds.Include(wartable::Pos(position + wartable::Vec(part.bounds.lo)));
        draw.bounds.Include(wartable::Pos(position + wartable::Vec(part.bounds.hi)));
        draw.bounds.lo.y += std::min(0.f, pose.offset.y) + pose.sag;
        draw.bounds.hi.y += std::max(0.f, pose.offset.y);
        continue;
      }
      transform.m[12] += pose.offset.x;
      transform.m[13] += pose.offset.y;
      transform.m[14] += pose.offset.z;
      // Cocos rebuilds its TRS when a culled node becomes visible again.
      // Keep the rigid transform on the additional matrix across that rebuild.
      draw.root->setAdditionalTransform(transform);
      draw.bounds = Transformed(part.bounds, transform);
      if (animate)
        kinetic::Impacts(prop, previous_, clock, [&](exploration::Vec3 point, double when) {
          if (fx) fx->Impact(wartable::Vec(point), when, draw.root);
        });
      if (prop.spark) {
        const auto& p = *prop.spark;
        draw.bounds.Include({p.x - 5, p.y - 3, p.z - 5});
        draw.bounds.Include({p.x + 5, p.y + 3, p.z + 5});
      }
    }
    previous_ = clock;
  }
  size_t Count() const { return parts_.size(); }
  size_t Triangles() const { return triangles_; }
  size_t Hammers() const { return hammers_; }
  const kinetic::Prop& At(size_t index) const { return props_.at(index); }

 private:
  static streaming::WorldBounds Transformed(const streaming::WorldBounds& box, const Mat4& m) {
    streaming::WorldBounds out;
    for (float x : {box.lo.x, box.hi.x})
      for (float y : {box.lo.y, box.hi.y})
        for (float z : {box.lo.z, box.hi.z}) {
          Vec3 p(x, y, z);
          m.transformPoint(&p);
          out.Include(wartable::Pos(p));
        }
    return out;
  }
  struct Part {
    streaming::WorldBounds bounds;
    size_t chunk, slice;
    std::vector<backend::ProgramState*> materials;
    kinetic::Pose pose{};
  };
  std::vector<kinetic::Prop> props_;
  kinetic::BridgeLoadState loads_;
  std::vector<Part> parts_;
  size_t triangles_ = 0, hammers_ = 0;
  double previous_ = 0;
};
}  // namespace market
