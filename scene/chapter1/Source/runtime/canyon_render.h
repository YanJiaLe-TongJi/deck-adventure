#pragma once

#include <numeric>
#include <unordered_set>

#include "canyon_obj.h"
#include "chapter_profile.h"
#include "canyon_shaders.h"
#include "forge_environment.h"
#include "view_frustum.h"
#include "town_camera.h"
#include "wartable_render.h"

namespace market {
struct CanyonMeshStats { size_t triangles = 0, draws = 0; };

struct SpatialDraw {
  struct Slice {
    Node* root;
    streaming::WorldBounds bounds;
    std::vector<streaming::WorldBounds> clusters;
    size_t calls, triangles;
    streaming::VisibilityHold hold{};
    bool dynamic = false;
  };
  Node* root = nullptr;
  streaming::WorldBounds bounds;
  std::vector<Slice> slices;
  streaming::VisibilityHold hold{};
  bool warm = false;
  void Add(Node* node, streaming::WorldBounds box, std::vector<streaming::WorldBounds> clusters,
           size_t calls, size_t triangles) {
    if (!box.Valid()) return;
    bounds.Include(box.lo);
    bounds.Include(box.hi);
    // Small props have tight bounds already. Keep the extra level only
    // for draws that span substantial gaps in the world.
    if (std::max({box.hi.x - box.lo.x, box.hi.y - box.lo.y, box.hi.z - box.lo.z}) < 8.f)
      clusters = {};
    slices.push_back({node, box, std::move(clusters), calls, triangles});
  }
  void Update(const streaming::ViewFrustum& view, float time, bool pinned) {
    const bool test = view.Intersects(bounds);
    bool visible = pinned || warm;
    for (auto& s : slices) {
      // Rigid props have fresh world bounds and can leave the static chunk AABB.
      const bool hit = (test || s.dynamic) && view.Intersects(s.bounds) &&
                       (s.clusters.empty() ||
                        std::any_of(s.clusters.begin(), s.clusters.end(),
                                    [&](const auto& box) { return view.Intersects(box); }));
      const bool draw = s.dynamic ? hit : s.hold.Test(hit, time);
      s.root->setVisible(draw);
      visible |= draw;
    }
    root->setVisible(hold.Test(visible, time));
  }
  void Reset() {
    hold = {};
    for (auto& s : slices) s.hold = {};
  }
};

inline Texture2D* CanyonTexture(const std::string& name, bool repeat = false) {
  if (name.empty()) return nullptr;
  const auto path = fs::absolute(fs::u8path("Assets/textures/" + name)).generic_u8string();
  auto* t = OptionalPixelTexture(path);
  if (t && repeat)
    t->setTexParameters({backend::SamplerFilter::NEAREST, backend::SamplerFilter::NEAREST,
                         backend::SamplerAddressMode::REPEAT, backend::SamplerAddressMode::REPEAT});
  return t;
}

inline void SmoothCanyonSnow(std::vector<std::vector<canyon_mesh::Batch>>& chunks) {
  using namespace wartable;
  const auto point_key=[](Position p) {
    const auto q=[](float v) { return uint64_t(uint32_t(std::lround(v*512.f))&0x1fffff); };
    return q(p.x)<<42 | q(p.y)<<21 | q(p.z);
  };
  std::unordered_map<uint64_t, Vec3> normals;
  // Share only compatible upward-facing normals across the original OBJ cuts.
  for (const auto& batches : chunks)
    for (const auto& b : batches) {
      if (b.material.texture != "snow_drift.png") continue;
      for (const auto& t : b.tris) {
        const auto face = Vec(Cross(Sub(t[1].p, t[0].p), Sub(t[2].p, t[0].p)));
        const float area = face.length();
        if (area < .09f || face.y < .22f * area) continue;
        const Vec3 weighted = face / std::sqrt(area);
        for (const auto& corner : t) normals[point_key(corner.p)] += weighted;
      }
    }
  for (auto& batches : chunks)
    for (auto& b : batches) {
      if (b.material.texture != "snow_drift.png") continue;
      for (auto& t : b.tris)
        for (auto& corner : t) {
          const auto it = normals.find(point_key(corner.p));
          if (it == normals.end()) continue;
          const Vec3 n = Vec(corner.n), soft = it->second.getNormalized();
          if (n.y > .12f && n.dot(soft) > .43f) corner.n = Pos(n.lerp(soft, .78f).getNormalized());
        }
    }
}

inline std::vector<fs::path> CanyonNavRoots(const ChapterProfile& profile) {
  const auto leaf = fs::path(profile.folder);
  const auto here = fs::current_path();
  return {here / "Assets/nav", here.parent_path() / leaf / "Assets/nav"};
}

// Static orthographic shadow atlas baked from the exact loaded OBJ geometry in
// memory. No GL shadow pass per frame and no writes to the art package. Store
// depth in two channels at the same precision as the town sun-depth map.
class CanyonSunDepth {
 public:
  static constexpr int kSize = 1536;
  explicit CanyonSunDepth(const exploration::ChapterMapConfig& map)
      : depth_(kSize*kSize, 0) {
    light = Vec3(-.57f,.73f,.47f).getNormalized();
    Vec3::cross(Vec3::UNIT_Y, light, &axis_u);
    axis_u.normalize();
    Vec3::cross(light, axis_u, &axis_v);
    Vec3 lo(1e6f,1e6f,1e6f), hi=-lo;
    for (const auto& node : map.nodes) {
      const auto t=wartable::Vec(node.Anchor());
      lo={std::min(lo.x,t.x),std::min(lo.y,t.y),std::min(lo.z,t.z)};
      hi={std::max(hi.x,t.x),std::max(hi.y,t.y),std::max(hi.z,t.z)};
    }
    ao_bounds={lo.x-12,-hi.z-12,hi.x-lo.x+24,hi.z-lo.z+24};
  }
  void Add(const wartable::Triangle& tri) {
    std::array<Vec3, 3> caster;
    for (size_t i = 0; i < 3; ++i) {
      const auto p = wartable::Vec(tri[i].p);
      const Vec3 q{p.dot(axis_u), p.dot(axis_v), p.dot(light)};
      box_.Include(wartable::Pos(q));
      caster[i] = q;
    }
    casters_.push_back(caster);
  }
  void Raster(const std::array<Vec3, 3>& tri, Vec3 middle) {
    const auto project = [&](Vec3 p) {
      p -= middle;
      return Vec3((.5f + p.x / size.x) * kSize - .5f, (.5f + p.y / size.y) * kSize - .5f,
                  .5f + p.z / size.z);
    };
    const Vec3 a=project(tri[0]), b=project(tri[1]), c=project(tri[2]);
    const Vec3 d=b-a,e=c-a;
    const float det=d.x*e.y-d.y*e.x;
    if (std::abs(det)<.00001f) return;
    const int left=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
    const int right=std::min(kSize-1,int(std::floor(std::max({a.x,b.x,c.x}))));
    const int bottom=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
    const int top=std::min(kSize-1,int(std::floor(std::max({a.y,b.y,c.y}))));
    const float inv=1.f/det;
    for (int y=bottom;y<=top;++y) {
      for (int x=left;x<=right;++x) {
        const float p=x-a.x,q=y-a.y;
        const float u=(p*e.y-q*e.x)*inv,v=(q*d.x-p*d.y)*inv;
        if (u<-.00001f || v<-.00001f || u+v>1.00001f) continue;
        const float z=std::clamp(a.z+u*d.z+v*e.z,0.f,1.f);
        auto& pixel=depth_[y*kSize+x];
        pixel=std::max(pixel,uint16_t(z*65535.f+.5f));
      }
    }
  }
  Texture2D* Finish() {
    // Fit the true light-space caster bounds once, including cliffs and
    // overhangs outside the node survey. Leave a guard band for PCF taps.
    if (!box_.Valid()) throw std::runtime_error("No static shadow casters");
    const auto lo = wartable::Vec(box_.lo), hi = wartable::Vec(box_.hi);
    const auto center = (lo + hi) * .5f;
    origin = axis_u * center.x + axis_v * center.y + light * center.z;
    const auto span = hi - lo;
    const float border = 1.f + 14.f / kSize;
    size = {std::max(1.f, span.x * border), std::max(1.f, span.y * border), span.z + 2,
            float(kSize)};
    for (const auto& tri : casters_) Raster(tri, center);
    std::vector<std::array<Vec3, 3>>().swap(casters_);
    std::vector<uint8_t> data(depth_.size()*4);
    for (size_t i=0;i<depth_.size();++i) {
      const auto d=depth_[i];
      if (d) ++covered;
      data[i*4]=uint8_t(d>>8); data[i*4+1]=uint8_t(d); data[i*4+3]=255;
    }
    std::vector<uint16_t>().swap(depth_);
    return wartable::Texture(kSize,kSize,data,true);
  }
  Vec3 origin, light, axis_u, axis_v;
  Vec4 size, ao_bounds;
  size_t covered = 0;
 private:
  streaming::WorldBounds box_;
  std::vector<std::array<Vec3, 3>> casters_;
  std::vector<uint16_t> depth_;
};

class CanyonRenderer {
 public:
  enum Kind {
    Ground,
    Cutout,
    Backdrop,
    Traveler,
    Actor,
    Water,
    Falls,
    Flame,
    Mist,
    Snow,
    Window,
    FireStrip,
    AuthoredFireCard,
    CableTrail,
    TravelerXRay,
    Rock,
    Metal,
    LavaSurface,
    Furnace,
    PortalAzure,
    PortalAmber,
    PortalViolet,
    Lantern
  };
  static Kind ForgeKind(const canyon_mesh::Material& m) {
    using F = canyon_mesh::ForgeSurface;
    switch (canyon_mesh::ForgeSemantic(m)) {
      case F::Rock:
        return Rock;
      case F::Metal:
        return Metal;
      case F::LavaSurface:
        return LavaSurface;
      case F::Furnace:
        return Furnace;
      case F::FlameCard:
        return AuthoredFireCard;
      case F::PortalAzure:
        return PortalAzure;
      case F::PortalAmber:
        return PortalAmber;
      case F::PortalViolet:
        return PortalViolet;
      case F::Lantern:
        return Lantern;
      case F::Water:
        return Water;
      case F::Wood:
        return Ground;
      case F::Cutout:
        return Cutout;
    }
    return Rock;
  }
  static_assert(AuthoredFireCard == 12 && Metal == 16 && LavaSurface == 17 && Furnace == 18 &&
                PortalAzure == 19 && PortalViolet == 21 && Lantern == 22, "winter.frag kinds");
  struct Model { Node* root; size_t draws; };
  static bool IsStrip(Texture2D* t) {
    return t && t->getPixelsWide() % 6 == 0 && t->getPixelsWide() >= 2 * t->getPixelsHigh();
  }

  CanyonRenderer(ChapterProfile profile, const exploration::ChapterMapConfig& map, Texture2D* actor,
                 Vec4 region_bounds)
      : profile_(profile), sun_(map), actor_(actor) {
    program_=BuildStageProgram("winter",canyon_shaders::winter_vert,canyon_shaders::winter_frag);
    white_=wartable::Texture(1,1,{255,255,255,255},true);
    {
      auto* strip = CanyonTexture("fire_strip.png");
      if (!IsStrip(strip)) strip = OptionalPixelTexture("Assets/fire_strip.png");
      if (IsStrip(strip)) fire_strip_ = strip;
    }
    ao_bounds_=sun_.ao_bounds;
    for (const auto& dir : CanyonNavRoots(profile)) {
      if (!ao_) ao_=OptionalPixelTexture((dir/"floor_ao.png").generic_u8string());
      if (lights_.empty()) ReadLights(dir/"lights.json");
    }
    if (region_bounds.z>0) ao_bounds_=region_bounds;
    external_lights_=!lights_.empty();
  }
  bool HasFloorAO() const { return ao_ != nullptr; }
  size_t FireCards() const { return authored_fire_triangles_ / 2 + fallback_fires_; }
  const std::vector<Vec4>& Halos() const { return halos_; }
  void PrepareForge(const std::vector<forge::Altar>& pads,
                    std::vector<std::vector<canyon_mesh::Batch>>& chunks) {
    if (!profile_.Forge()) return;
    if (pads.size() > altars_.size()) throw std::runtime_error("Too many forge altars");
    for (size_t i = 0; i < pads.size(); ++i) {
      const auto& p = pads[i];
      altars_[i] = {p.center.x, p.center.y, p.center.z, p.live ? p.radius : -p.radius};
    }
    legacy_bed_faces_ = forge::LegacyBeds(chunks);
    // Prefer exact hearth sockets to the legacy furnace-fill approximation.
    std::stable_partition(fire_sockets_.begin(), fire_sockets_.end(),
                          [](const auto& s) { return !s.legacy; });
    for (const auto& chunk : chunks)
      for (const auto& b : chunk)
        if (ForgeKind(b.material) == Furnace)
          for (const auto& tri : b.tris)
            for (auto& socket : fire_sockets_) socket.SampleBed(tri);
  }
  void DescribeForge(std::ostream& out) const {
    out << " lava_faces=" << lava_faces_ << " legacy_bed_faces=" << legacy_bed_faces_
        << " generated_lava_tile=" << bool(crust_) << " fire_strip=" << bool(fire_strip_)
        << " flame_card_faces=" << authored_fire_triangles_ << " fallback_fires=" << fallback_fires_;
  }
  bool AuthoredLights() const { return external_lights_; }
  size_t LightCount() const { return lights_.size(); }
  size_t ActiveLights() const { return light_rig_.Count(); }
  void ResetLights() { light_rig_.Reset(); }
  size_t ShadowPixels() const { return sun_.covered; }
  Texture2D* White() const { return white_.get(); }
  void AttachTravelerXRay(StageMesh* mesh) const {
    mesh->AttachXRay(program_, float(TravelerXRay));
  }
  void TravelerFrame(StageMesh* mesh, Texture2D* atlas, Vec2 frame, bool mirror) {
    if (atlas!=traveler_texture_) {
      traveler_texture_=atlas;
      mesh->SetDiffuse(atlas);
      Uniform(traveler_state_, "u_premultiplied", atlas->hasPremultipliedAlpha() ? 1.f : 0.f);
      Uniform(traveler_state_, "u_diffuseSize", Vec2(float(atlas->getPixelsWide()), float(atlas->getPixelsHigh())));
    }
    Uniform(traveler_state_, "u_actorMirror", mirror ? 1.f : 0.f);
    mesh->SetXRayFrame(atlas, frame, mirror);
  }

  Model Make(Node* parent, const std::vector<wartable::Triangle>& tris, Texture2D* tex, Kind kind,
             Vec4 tint = {1, 1, 1, 1}, bool dynamic = false, bool casts = false,
             SpatialDraw* spatial = nullptr, float lava_mode = 0) {
    auto* root=Node::create();
    root->setCameraMask(kWorld);
    parent->addChild(root);
    constexpr size_t max_faces=65535/3;
    if (!tex) tex=white_.get();
    size_t count=0;
    streaming::WorldBounds box;
    std::vector<streaming::WorldBounds> clusters;
    constexpr size_t cluster_size = 8;
    const bool phase = kind == FireStrip || kind == AuthoredFireCard;
    if (spatial) clusters.resize((tris.size() + cluster_size - 1) / cluster_size);
    for (size_t at=0;at<tris.size();at+=max_faces) {
      const size_t end=std::min(at+max_faces,tris.size());
      std::vector<Vertex> verts;
      Mesh::IndexArray indices;
      verts.reserve((end-at)*3);
      indices.reserve((end-at)*3);
      for (size_t i=at;i<end;++i) {
        if (casts) sun_.Add(tris[i]);
        const float offset = phase ? forge::FlamePhase(tris[i]) : 0.f;
        for (const auto& v : tris[i]) {
          if (spatial) {
            auto& cluster = clusters[i / cluster_size];
            cluster.Include(v.p);
            // Animated billboards are expanded by the vertex shader.
            if (kind == FireStrip || kind == AuthoredFireCard) {
              cluster.Include({v.p.x - 2.5f, v.p.y - .3f, v.p.z - 2.5f});
              cluster.Include({v.p.x + 2.5f, v.p.y + 3.f, v.p.z + 2.5f});
            }
          }
          indices.push_back(static_cast<unsigned short>(verts.size()));
          verts.push_back({v.p.x, v.p.y, v.p.z, v.n.x, v.n.y, phase ? offset : v.n.z, v.uv.x,
                           v.uv.y});
        }
      }
      auto* s=new backend::ProgramState(program_);
      s->autorelease();
      auto* mesh=StageMesh::Make(verts,indices,s,tex);
      root->addChild(mesh);
      Uniform(s,"u_model",Mat4::IDENTITY);
      Uniform(s,"u_bridgeSpan",Vec4::ZERO);
      Uniform(s,"u_kind",float(kind));
      if (kind == LavaSurface) Uniform(s, "u_lavaMode", lava_mode);
      Uniform(s,"u_tint",tint);
      Uniform(s,"u_premultiplied",tex->hasPremultipliedAlpha() ? 1.f : 0.f);
      Uniform(s,"u_diffuseSize",Vec2(float(tex->getPixelsWide()),float(tex->getPixelsHigh())));
      if (kind==Traveler) traveler_state_=s;
      Surface surface{mesh,s,{},{},dynamic};
      for (size_t j=0;j<surface.frame.size();++j)
        surface.frame[j]=s->getUniformLocation(kFrameUniforms[j]);
      for (size_t j=0;j<surface.fire.size();++j) {
        char name[]="u_fireA"; name[6]=char('A'+j);
        surface.fire[j]=s->getUniformLocation(name);
      }
      surfaces_.push_back(surface);
      if (shadow_) Bind(s);
      ++count;
    }
    if (spatial) {
      for (const auto& cluster : clusters) {
        box.Include(cluster.lo);
        box.Include(cluster.hi);
      }
      spatial->Add(root, box, std::move(clusters), count, tris.size());
    }
    return {root,count};
  }
  CanyonMeshStats DrawObj(Node* root, const std::vector<canyon_mesh::Batch>& batches, bool backdrop,
                          std::unordered_set<std::string>& used, SpatialDraw* spatial = nullptr,
                          bool dynamic = false,
                          std::vector<backend::ProgramState*>* bindings = nullptr) {
    const auto first = surfaces_.size();
    CanyonMeshStats stats;
    struct FlameFoot { Vec3 centre; float floor, top; };
    std::vector<FlameFoot> flames;
    for (const auto& b : batches) {
      using canyon_mesh::Alpha;
      if (b.tris.empty()) continue;
      const auto& m=b.material;
      const bool mist=m.alpha==Alpha::Mist, cutout=m.alpha==Alpha::Cutout;
      auto* tex=CanyonTexture(m.texture,!backdrop && !cutout && !mist);
      if (tex) used.insert(m.texture);
      else if (m.texture.compare(0,9,"pine_card")==0) tex=CanyonTexture("pine_foliage.png");
      if (!tex && (mist || (backdrop && cutout))) continue;
      Kind kind=Ground;
      const bool hot=m.emission.x>.45f && m.emission.x>1.30f*m.emission.z;
      if (mist) kind=Mist;
      else if (backdrop) kind=Backdrop;
      else if (profile_.Forge())
        kind = ForgeKind(m);
      else if (m.texture=="fire_strip.png") kind=AuthoredFireCard;
      else if (profile_.Town() && (m.texture == "current.png" || m.texture == "pool.png" ||
               m.texture == "rapids.png" || m.texture == "millwater.png")) kind = Water;
      else if (profile_.Town() && (m.texture == "fall.png" || m.texture == "cascade.png" ||
               m.texture == "foamline.png")) kind = Falls;
      else if (profile_.Town() && (m.texture == "windowpaint.png" || m.texture == "lampglass.png" ||
               m.texture == "leaded_glass.png" || m.texture == "wick.png")) kind = Window;
      else if (cutout) kind=Cutout;
      else if (m.texture=="glacier_water.png") kind=Water;
      else if (m.texture=="frozen_falls.png") kind=Falls;
      else if (m.texture=="snow_drift.png" || m.texture=="winter_track.png") kind=Snow;
      else if (m.texture=="window_glow.png" || m.texture=="cavern_ember.png" ||
               (hot && m.name.find("window")==0)) kind=Window;
      else if (hot) kind=Flame;
      float lava_mode = 0;
      if (profile_.Forge() || kind == AuthoredFireCard) {
        if (kind == AuthoredFireCard) {
          // A card with no map_Kd must never turn into an opaque white quad.
          if (!IsStrip(tex)) tex = fire_strip_.get();
          if (!tex) continue;
          authored_fire_triangles_ += b.tris.size();
          for (const auto& t : b.tris)
            authored_fire_points_.push_back(
                (wartable::Vec(t[0].p) + wartable::Vec(t[1].p) + wartable::Vec(t[2].p)) / 3.f);
        } else if (kind == LavaSurface) {
          lava_faces_ += b.tris.size();
          using canyon_mesh::ForgeToken;
          if (ForgeToken(m.texture, "thin_tap") || ForgeToken(m.name, "thin_tap"))
            lava_mode = 1;
          if (ForgeToken(m.texture, "slag_crust") || ForgeToken(m.name, "slag_crust")) lava_mode = 2;
          if (ForgeToken(m.texture, "lava_chute") || ForgeToken(m.name, "lava_chute")) lava_mode = 3;
          if (!tex) {
            if (!crust_) {
              crust_ = wartable::Texture(forge::kTileSize, forge::kTileSize, forge::CrustTile(), true);
              crust_->setTexParameters({backend::SamplerFilter::NEAREST, backend::SamplerFilter::NEAREST,
                                        backend::SamplerAddressMode::REPEAT, backend::SamplerAddressMode::REPEAT});
            }
            tex = crust_.get();
          }
        }
      }
      if (!dynamic && !external_lights_ && (kind==Flame || kind==Window || kind==AuthoredFireCard))
        SurveyLights(b,kind==AuthoredFireCard ? Flame : kind);
      stats.triangles+=b.tris.size();
      if (kind==Flame && fire_strip_) {
        for (const auto& tri : b.tris) {
          const Vec3 a=wartable::Vec(tri[0].p),q=wartable::Vec(tri[1].p),r=wartable::Vec(tri[2].p);
          const Vec3 p=(a+q+r)/3.f;
          const float low=std::min({a.y,q.y,r.y}), high=std::max({a.y,q.y,r.y});
          auto f=std::find_if(flames.begin(),flames.end(),[&](const auto& c) {
            return p.distanceSquared(c.centre)<.68f;
          });
          if (f==flames.end()) flames.push_back({p,low,high});
          else { f->floor=std::min(f->floor,low); f->top=std::max(f->top,high); }
        }
        continue;
      }
      const auto drawn =
          Make(root, b.tris, tex, kind, {m.color.x, m.color.y, m.color.z, m.opacity}, dynamic,
               !dynamic && !backdrop && (kind == Ground || kind == Snow || kind == Window || kind == Rock ||
                             kind == Metal || kind == Furnace),
               spatial, lava_mode);
      stats.draws+=drawn.draws;
    }
    if (!flames.empty()) {
      std::vector<wartable::Triangle> cards;
      for (const auto& f : flames) {
        const auto h=std::clamp(f.top-f.floor,.42f,1.65f);
        const auto p=wartable::Pos({f.centre.x,f.floor-.025f,f.centre.z});
        const wartable::Position size{h*1.18f,h*1.28f,1};
        const wartable::Corner a{p,size,{0,1}}, b{p,size,{1,1}}, c{p,size,{1,0}}, d{p,size,{0,0}};
        cards.push_back({a,b,c}); cards.push_back({a,c,d});
      }
      stats.draws +=
          Make(root, cards, fire_strip_.get(), FireStrip, {1, 1, 1, 1}, dynamic, false, spatial)
              .draws;
    }
    if (bindings)
      for (size_t i = first; i < surfaces_.size(); ++i) bindings->push_back(surfaces_[i].state);
    return stats;
  }
  void Finish(Node* root, const exploration::ChapterMapConfig& map) {
    if (profile_.Forge() && fire_strip_) {
      std::vector<wartable::Triangle> cards;
      for (const auto& socket : fire_sockets_) {
        const Vec3 f = wartable::Vec(socket.light);
        // A stoke door can have both a furnace fill and a hearth light.
        // Deduplicate those while keeping neighbouring grates independent.
        if (std::any_of(authored_fire_points_.begin(), authored_fire_points_.end(),
                        [&](Vec3 p) { return p.distanceSquared(f) < .90f; }))
          continue;
        authored_fire_points_.push_back(f);
        // Only legacy stoke doors and explicitly tagged open braziers.
        // Never replace the furnace geometry or animate a sealed lantern.
        const auto p = socket.Base();
        const wartable::Position size{socket.Width(), socket.Height(), 1};
        const wartable::Corner a{p,size,{0,1}}, b{p,size,{1,1}}, c{p,size,{1,0}}, d{p,size,{0,0}};
        cards.push_back({a,b,c});
        cards.push_back({a,c,d});
      }
      fallback_fires_ = cards.size() / 2;
      if (!cards.empty()) Make(root, cards, fire_strip_.get(), FireStrip);
    }
    if (!external_lights_) {
      for (const auto& l : surveyed_)
        lights_.push_back({l.point.x,l.point.y,l.point.z,std::min(l.power,3.5f)});
    }
    if (!external_lights_ || lights_.size()<24) {
      for (const auto& n : map.nodes) {
        auto p=wartable::Vec(n.Anchor());
        auto nearby=[&](Vec4 l) { return p.distanceSquared({l.x,l.y,l.z}) < 32.f; };
        if (std::any_of(lights_.begin(),lights_.end(),nearby)) continue;
        p+=Vec3(n.fortification_tier=="wild" ? -1.85f : 1.82f,1.55f,-1.1f);
        lights_.push_back({p.x,p.y,p.z,.66f});
      }
    }
    shadow_=sun_.Finish();
    for (auto& s : surfaces_) Bind(s.state);
  }
  void Contacts(const std::array<Vec4, 3>& feet) {
    if (contacts_ != feet) {
      contacts_ = feet;
      ++contact_revision_;
    }
  }
  void StrikeLight(Vec4 impact) { impact_ = impact; }
  void Runes(Vec4 altar, Vec4 glow) {
    rune_center_ = altar;
    rune_glow_ = glow;
  }
  void Sync(Vec3 eye, Vec3 forward, Vec3 right, Vec3 feet, Vec2 frame, float time, bool grounded,
            bool practicals_enabled = true) {
    if (light_rig_.Update(lights_, feet, time) || practicals_enabled != practicals_enabled_ ||
        (profile_.Forge() && practicals_enabled && time != light_time_)) {
      practicals_enabled_ = practicals_enabled;
      light_time_ = time;
      for (size_t i = 0; i < frame_lights_.size(); ++i) {
        auto& p = frame_lights_[i];
        p = practicals_enabled ? light_rig_.Sample(lights_, i) : Vec4::ZERO;
        if (profile_.Forge() && p.w > 0.f) {
          p.w *= .96f + .109f * std::sin(time * 6.3f + p.x) +
                 .053f * std::sin(time * 13.1f + p.z * .5f) + .031f * std::sin(time * 3.5f + p.y);
        }
      }
      ++light_revision_;
    }
    for (auto& s : surfaces_) {
      bool visible=true;
      for (const Node* n=s.mesh; n; n=n->getParent()) if (!n->isVisible()) { visible=false; break; }
      if (!visible) continue;
      const auto set=[&](size_t i, const auto& v) { s.state->setUniform(s.frame[i],&v,sizeof(v)); };
      set(0,eye); set(1,forward); set(2,right); set(3,feet);
      set(4,frame); set(5,time); set(6,grounded ? 1.f : 0.f);
      if (s.dynamic) set(7,s.mesh->getNodeToWorldTransform());
      if (profile_.Forge()) {
        set(8, rune_center_);
        set(9, rune_glow_);
      }
      set(10, impact_);
      if (s.contacts != contact_revision_) {
        s.contacts = contact_revision_;
        Uniform(s.state, "u_foeA", contacts_[0]);
        Uniform(s.state, "u_foeB", contacts_[1]);
        Uniform(s.state, "u_foeC", contacts_[2]);
      }
      if (s.revision==light_revision_) continue;
      s.revision=light_revision_;
      for (size_t i = 0; i < frame_lights_.size(); ++i)
        s.state->setUniform(s.fire[i], &frame_lights_[i], sizeof(Vec4));
    }
  }

 private:
  backend::ProgramState* traveler_state_ = nullptr;
  Texture2D* traveler_texture_ = nullptr;
  static constexpr const char* kFrameUniforms[] = {
      "u_eye",  "u_forward",       "u_right", "u_feet",       "u_frame",
      "u_time", "u_actorGrounded", "u_model", "u_runeCenter", "u_runeGlow", "u_impact"};
  struct Surface {
    StageMesh* mesh;
    backend::ProgramState* state;
    std::array<backend::UniformLocation, 11> frame;
    std::array<backend::UniformLocation, LightRig::kBudget> fire;
    bool dynamic;
    size_t revision = 0, contacts = 0;
  };
  struct SurveyedLight { Vec3 point; float power; int samples; };
  void Bind(backend::ProgramState* s) const {
    s->setTexture(s->getUniformLocation("u_sunDepth"),1,shadow_->getBackendTexture());
    s->setTexture(s->getUniformLocation("u_actorAtlas"),2,actor_->getBackendTexture());
    s->setTexture(s->getUniformLocation("u_floorAO"),3,(ao_ ? ao_.get() : white_.get())->getBackendTexture());
    Uniform(s,"u_hasAO",ao_ ? 1.f : 0.f);
    Uniform(s, "u_chapterTheme", float(profile_.kind));
    if (profile_.Forge()) Uniform(s, "u_altars", altars_);
    Uniform(s, "u_depthRange", profile_.depth_range);
    Uniform(s,"u_aoBounds",ao_bounds_);
    Uniform(s,"u_shadowAtlas",sun_.size);
    Uniform(s,"u_shadowOrigin",sun_.origin);
    Uniform(s,"u_light",sun_.light);
    Uniform(s,"u_lightU",sun_.axis_u);
    Uniform(s,"u_lightV",sun_.axis_v);
  }
  void ReadLights(const fs::path& file) {
    std::ifstream f(file,std::ios::binary);
    if (!f) return;
    std::string raw((std::istreambuf_iterator<char>(f)),{});
    rapidjson::Document doc;
    const char* input=raw.c_str();
    if (raw.compare(0,3,"\xef\xbb\xbf")==0) input+=3;
    doc.Parse(input);
    if (doc.HasParseError()) return;
    const rapidjson::Value* values=&doc;
    if (doc.IsObject() && doc.HasMember("lights")) values=&doc["lights"];
    if (!values->IsArray()) return;
    for (const auto& row : values->GetArray()) {
      Vec4 p;
      const auto number=[](const rapidjson::Value& v) { return v.IsNumber() && std::isfinite(v.GetFloat()); };
      const auto xyz=[&](const rapidjson::Value& a) {
        return a.IsArray() && a.Size()>=3 && number(a[0]) && number(a[1]) && number(a[2]);
      };
      if (xyz(row) && row.Size()>=4 && number(row[3])) p={row[0].GetFloat(),row[1].GetFloat(),row[2].GetFloat(),row[3].GetFloat()};
      else if (row.IsObject()) {
        const auto* point=row.HasMember("cocos") ? &row["cocos"] :
                          row.HasMember("position") ? &row["position"] : nullptr;
        if (point && xyz(*point)) {
          const auto& a=*point;
          p={a[0].GetFloat(),a[1].GetFloat(),a[2].GetFloat(),2.1f};
        } else if (row.HasMember("x") && row.HasMember("y") && row.HasMember("z") &&
                   number(row["x"]) && number(row["y"]) && number(row["z"]))
          p={row["x"].GetFloat(),row["y"].GetFloat(),row["z"].GetFloat(),2.1f};
        else continue;
        for (const char* name : {"intensity","power","strength","w"})
          if (row.HasMember(name) && number(row[name])) { p.w=row[name].GetFloat(); break; }
        if (!profile_.Forge() && row.HasMember("kind") && row["kind"].IsString()) {
          const std::string_view kind = row["kind"].GetString();
          if (kind != "glacier_bounce")
            halos_.push_back({p.x,p.y,p.z,kind == "brazier" ? 1.18f : .76f});
        }
        if (profile_.Forge() && row.HasMember("kind") && row["kind"].IsString()) {
          const std::string_view kind = row["kind"].GetString();
          // The altar shader supplies network-coloured spill. Treating a
          // sealed pad as a permanently burning point light defeats the cut.
          if (kind == "portal") continue;
          // A row of reflected-light samples describes one extended source.
          // Leave headroom for the real flame and the continuous pool bounce.
          if (kind == "forge_bounce" || kind == "shaft_bounce" || kind == "underside" ||
              kind == "altar_sconce") p.w *= .44f;
          if (kind == "lava_pool" || kind == "lava_shore" || kind == "altar_moat" ||
              kind == "lava_river" || kind == "lava_fall") p.w *= .64f;
          if (kind == "mine_lamp" || kind == "mine_lantern" || kind == "lantern")
            halos_.push_back({p.x, p.y, p.z, .76f});
          if (kind == "brazier" || kind == "open_fire" || kind == "hearth") {
            halos_.push_back({p.x, p.y, p.z, 1.42f});
            fire_sockets_.push_back({{p.x, p.y, p.z}, kind == "hearth"});
          }
          if (kind == "furnace" && row.HasMember("region") && row["region"].IsInt() &&
              row["region"].GetInt() == 20)
            fire_sockets_.push_back({{p.x, p.y - .69f, p.z - .32f}, true, true});
        }
      } else continue;
      if (p.w>0) lights_.push_back(p);
    }
  }
  void SurveyLights(const canyon_mesh::Batch& b, Kind kind) {
    // The existing OBJ has no light manifest, but its emissive flame and
    // lantern glass triangles preserve the practicals' actual world positions.
    for (const auto& tri : b.tris) {
      const Vec3 a=wartable::Vec(tri[0].p),q=wartable::Vec(tri[1].p),r=wartable::Vec(tri[2].p);
      if (a.distanceSquared(q)>5.f || a.distanceSquared(r)>5.f) continue;
      auto p=(a+q+r)/3.f;
      auto it=std::find_if(surveyed_.begin(),surveyed_.end(),[&](const auto& l) {
        return p.distanceSquared(l.point)<.62f;
      });
      const float power=kind==Flame ? 1.32f : .91f;
      if (it==surveyed_.end()) surveyed_.push_back({p,power,1});
      else {
        it->point+=(p-it->point)/float(++it->samples);
        it->power=std::max(it->power,power);
      }
    }
  }
  ChapterProfile profile_;
  CanyonSunDepth sun_;
  backend::Program* program_=nullptr;
  RefPtr<Texture2D> actor_,white_,ao_,shadow_,fire_strip_;
  RefPtr<Texture2D> crust_;
  std::array<Vec4, 7> altars_{};
  std::vector<forge::FireSocket> fire_sockets_;
  std::vector<Vec3> authored_fire_points_;
  std::vector<Vec4> halos_;
  size_t lava_faces_ = 0, legacy_bed_faces_ = 0, authored_fire_triangles_ = 0, fallback_fires_ = 0;
  Vec4 ao_bounds_, rune_center_{}, rune_glow_{}, impact_{};
  std::vector<Surface> surfaces_;
  std::vector<SurveyedLight> surveyed_;
  std::vector<Vec4> lights_;
  LightRig light_rig_;
  std::array<Vec4, LightRig::kBudget> frame_lights_{};
  float light_time_ = -1;
  std::array<Vec4, 3> contacts_{};
  size_t light_revision_ = 0, contact_revision_ = 1;
  bool external_lights_=false, practicals_enabled_=true;
};
}  // namespace market
