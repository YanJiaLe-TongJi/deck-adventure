#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <unordered_map>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/CCCameraBackgroundBrush.h"
#include "cocos2d.h"
#include "chapter_profile.h"
#include "core/mesh_batch.h"
#include "town_ao.h"
#include "town_surface.h"
#include <zlib.h>
#include "canyon_shaders.h"
#include "light_rig.h"
#include "json/document.h"
#include "renderer/backend/Device.h"

namespace market {
using namespace cocos2d;
namespace fs = std::filesystem;
constexpr unsigned short kWorld = static_cast<unsigned short>(CameraFlag::USER1);
constexpr unsigned short kUI = static_cast<unsigned short>(CameraFlag::DEFAULT);
constexpr float kActorWidth = 1.824f, kActorHeight = 1.90f, kPivotDrop = .076f;
constexpr float kWidth = 960, kHeight = 540;

inline Vec3 Read3(const rapidjson::Value& p) {
  return Vec3(p[0].GetFloat(), p[1].GetFloat(), p[2].GetFloat());
}
inline Vec2 Read2(const rapidjson::Value& p) { return Vec2(p[0].GetFloat(), p[1].GetFloat()); }
template <class T>
void Uniform(backend::ProgramState* s, const char* key, const T& v) {
  s->setUniform(s->getUniformLocation(key), &v, sizeof(v));
}
inline backend::Program* BuildStageProgram(const std::string& name, const std::string& v,
                                           const std::string& f) {
  auto* p = backend::Device::getInstance()->newProgram(v, f);
  if (p) p->autorelease();
  if (!p || p->getAttributeLocation("a_position") < 0 || !p->getUniformLocation("u_texture"))
    throw std::runtime_error("Cannot link " + name);
  return p;
}
inline Texture2D* PixelTexture(const std::string& name) {
  auto* t = Director::getInstance()->getTextureCache()->addImage("Assets/" + name + ".png");
  if (!t) throw std::runtime_error("Missing texture " + name);
  t->setAliasTexParameters();
  t->setTexParameters({backend::SamplerFilter::NEAREST, backend::SamplerFilter::NEAREST,
                       backend::SamplerAddressMode::CLAMP_TO_EDGE,
                       backend::SamplerAddressMode::CLAMP_TO_EDGE});
  return t;
}
inline Texture2D* OptionalPixelTexture(const std::string& path) {
  if (!FileUtils::getInstance()->isFileExist(path)) return nullptr;
  auto* texture = Director::getInstance()->getTextureCache()->addImage(path);
  if (texture)
    texture->setTexParameters({backend::SamplerFilter::NEAREST, backend::SamplerFilter::NEAREST,
                              backend::SamplerAddressMode::CLAMP_TO_EDGE,
                              backend::SamplerAddressMode::CLAMP_TO_EDGE});
  return texture;
}

struct Vertex {
  float x, y, z, nx, ny, nz, u, v;
};
static_assert(sizeof(Vertex) == 32, "Serialized vertex format");
// Mesh::draw rewrites depth and blending for transparent geometry. Reuse the
// mesh buffers in a late draw, with a separate immutable submission for each
// outstanding visit (including two views of the same actor before a flush).
class XRayQueue {
 public:
  void Attach(backend::Program* program, float kind) {
    program_ = program;
    kind_ = kind;
    pool_.clear();
  }
  void Frame(Texture2D* atlas, Vec2 frame, bool mirror) {
    if (atlas != atlas_.get()) atlas_ = atlas;
    frame_ = frame;
    mirror_ = mirror;
  }
  bool Ready() const { return program_ && atlas_; }
  void Draw(Renderer* renderer, Mesh* mesh, const Mat4& transform) {
    for (const auto& pass : pool_)
      if (!pass->renderer && pass->mesh.get() == mesh) {
        pass->Submit(*this, renderer, transform);
        return;
      }
    auto* pass = new Pass(program_, kind_, mesh);
    pass->autorelease();
    pool_.emplace_back(pass);
    pass->Submit(*this, renderer, transform);
  }

 private:
  struct Pass final : Ref {
    Pass(backend::Program* program, float kind, Mesh* source) : mesh(source) {
      state.weakAssign(new backend::ProgramState(program));
      Uniform(state, "u_kind", kind);
      Uniform(state, "u_soleUV", 1.f - kPivotDrop / kActorHeight);
      const auto layout = state->getVertexLayout();
      const auto attribute = [&](const char* name, backend::VertexFormat format, size_t offset) {
        const auto index = program->getAttributeLocation(name);
        if (index >= 0) layout->setAttribute(name, index, format, offset, false);
      };
      attribute("a_position", backend::VertexFormat::FLOAT3, offsetof(Vertex, x));
      attribute("a_normal", backend::VertexFormat::FLOAT3, offsetof(Vertex, nx));
      attribute("a_texCoord", backend::VertexFormat::FLOAT2, offsetof(Vertex, u));
      layout->setLayout(sizeof(Vertex));
      command.setVertexBuffer(mesh->getVertexBuffer());
      command.setIndexBuffer(mesh->getIndexBuffer(), backend::IndexFormat::U_SHORT);
      command.setIndexDrawInfo(0, mesh->getIndexCount());
      auto& pipeline = command.getPipelineDescriptor();
      pipeline.programState = state;
      auto& blend = pipeline.blendDescriptor;
      blend.blendEnabled = true;
      blend.sourceRGBBlendFactor = backend::BlendFactor::SRC_ALPHA;
      blend.destinationRGBBlendFactor = backend::BlendFactor::ONE_MINUS_SRC_ALPHA;
      // WorldPass alpha contains the depth of the opaque occluder.
      blend.sourceAlphaBlendFactor = backend::BlendFactor::ZERO;
      blend.destinationAlphaBlendFactor = backend::BlendFactor::ONE;
      command.setBeforeCallback([this] {
        test = renderer->getDepthTest();
        write = renderer->getDepthWrite();
        compare = renderer->getDepthCompareFunction();
        renderer->setDepthTest(true);
        renderer->setDepthWrite(false);
        renderer->setDepthCompareFunction(backend::CompareFunction::GREATER);
      });
      command.setAfterCallback([this] {
        renderer->setDepthTest(test);
        renderer->setDepthWrite(write);
        renderer->setDepthCompareFunction(compare);
        renderer = nullptr;
      });
    }
    void Submit(const XRayQueue& actor, Renderer* r, const Mat4& transform) {
      renderer = r;
      if (atlas.get() != actor.atlas_.get()) {
        atlas = actor.atlas_;
        state->setTexture(state->getUniformLocation("u_texture"), 0, atlas->getBackendTexture());
        Uniform(state, "u_diffuseSize",
                Vec2(float(atlas->getPixelsWide()), float(atlas->getPixelsHigh())));
        Uniform(state, "u_premultiplied", atlas->hasPremultipliedAlpha() ? 1.f : 0.f);
      }
      const auto& projection =
          Director::getInstance()->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
      Uniform(state, "u_MVPMatrix", projection * transform);
      Uniform(state, "u_frame", actor.frame_);
      Uniform(state, "u_actorMirror", actor.mirror_ ? 1.f : 0.f);
      // Hold this pass through the end of the frame even if its node is removed.
      retain();
      autorelease();
      command.init(1.f);
      r->addCommand(&command);
    }
    RefPtr<Mesh> mesh;
    RefPtr<backend::ProgramState> state;
    RefPtr<Texture2D> atlas;
    CustomCommand command;
    Renderer* renderer = nullptr;
    bool test = false, write = false;
    backend::CompareFunction compare = backend::CompareFunction::LESS;
  };
  RefPtr<backend::Program> program_;
  RefPtr<Texture2D> atlas_;
  Vec2 frame_;
  float kind_ = 0;
  bool mirror_ = false;
  std::vector<RefPtr<Pass>> pool_;
};

class StageMesh final : public Sprite3D {
 public:
  static StageMesh* Make(const std::vector<Vertex>& verts, const Mesh::IndexArray& indices,
                         backend::ProgramState* program, Texture2D* tex) {
    std::vector<float> xyz, normal, uv;
    for (const auto& v : verts) {
      xyz.insert(xyz.end(), {v.x, v.y, v.z});
      normal.insert(normal.end(), {v.nx, v.ny, v.nz});
      uv.insert(uv.end(), {v.u, v.v});
    }
    auto* mesh = Mesh::create(xyz, normal, uv, indices);
    auto* material = Material::createWithProgramState(program);
    auto* node = new StageMesh();
    if (!mesh || !mesh->getVertexBuffer() || !mesh->getIndexBuffer() || !material ||
        !node->init()) {
      node->release();
      throw std::runtime_error("Cannot allocate market mesh");
    }
    node->autorelease();
    node->addMesh(mesh);
    node->setMaterial(material);
    mesh->setTexture(tex);
    auto& state = material->getStateBlock();
    state.setCullFace(false);
    state.setBlend(false);
    state.setDepthTest(true);
    state.setDepthWrite(true);
    node->setForceDepthWrite(true);
    node->setCameraMask(kWorld);
    return node;
  }
  void AttachXRay(backend::Program* program, float kind) { xray_.Attach(program, kind); }
  void SetXRayFrame(Texture2D* atlas, Vec2 frame, bool mirror = false) {
    xray_.Frame(atlas, frame, mirror);
  }
  void SetDiffuse(Texture2D* atlas) {
    auto* mesh = getMeshByIndex(0);
    mesh->setTexture(atlas);
    // Cocos's texture rebinding restores back-face culling by default.
    mesh->getMaterial()->getStateBlock().setCullFace(false);
  }
  void EnableXRay(bool enabled) { xray_enabled_ = enabled; }
  void draw(Renderer* renderer, const Mat4& transform, uint32_t flags) override {
    Sprite3D::draw(renderer, transform, flags);
    if (xray_enabled_ && xray_.Ready()) xray_.Draw(renderer, getMeshByIndex(0), transform);
  }

 private:
  XRayQueue xray_;
  bool xray_enabled_ = true;
};

// Color in RGB and positive view-space metres in alpha share a single
// render target. The real Z buffer separately resolves characters, props
// and canopy occlusion, irrespective of their submission order.
class WorldPass final : public Node {
 public:
  static WorldPass* Make(Camera* camera, Node* presentation, backend::Program* post = nullptr,
                         Color4F clear = {.14f, .17f, .22f, 1.f},
                         ChapterKind theme = ChapterKind::kRiverTown) {
    auto* p = new WorldPass();
    if (!p->init()) {
      p->release();
      throw std::runtime_error("Cannot create world pass");
    }
    p->autorelease();
    p->camera_ = camera;
    p->screen_ = presentation;
    p->post_ =
        post ? post : BuildStageProgram("town lens", canyon_shaders::lens_vert, market_lens_frag);
    p->clear_ = clear;
    p->theme_ = theme;
    p->setCameraMask(kWorld);
    return p;
  }
  void ResetFocus() { last_focus_time_ = -1; }
  void ProbeCoverage(bool active) { probe_coverage_ = active; }
  void FollowFocus(Vec3 eye, Vec3 forward, Vec3 feet, float time, float focus, float depth_range,
                   float probe = 0, Vec3 up = Vec3::UNIT_Y) {
    const Vec3 chest = feet + up * .72f;
    const float distance = (chest - eye).dot(forward);
    const float goal = focus - distance;
    const float dt = time - last_focus_time_;
    if (last_focus_time_ < 0 || dt < 0 || dt > .5f)
      smoothed_ = goal;
    else
      smoothed_ += (goal - smoothed_) * (1.f - std::exp(-16.f * dt));
    last_focus_time_ = time;
    const auto center = camera_->projectGL(chest);
    const auto head = camera_->projectGL(chest + up * 1.22f);
    actor_bounds_ = {center.x / kWidth, center.y / kHeight, std::abs(head.y - center.y) / kHeight,
                     distance};
    optics_ = {focus, depth_range};
    if (target_) LensUniforms(target_->getSprite()->getProgramState());
    SetFocusOffset(smoothed_ + probe);
  }
  void SetFocusOffset(float value) {
    if (value == focus_offset_) return;
    focus_offset_ = value;
    if (target_) Uniform(target_->getSprite()->getProgramState(), "u_focusOffset", focus_offset_);
  }
  float FocusOffset() const { return focus_offset_; }
  void SetFarBlur(float amount) {
    if (far_blur_ == amount) return;
    far_blur_ = amount;
    if (target_) ApplyFarBlur(target_->getSprite()->getProgramState());
  }
  void ReadDepthColor(std::function<void(Image*)> callback) {
    if (!target_) return callback(nullptr);
    // newImage references the source texture during its completion callback.
    // A resize or scene switch may replace the displayed target in between.
    target_->newImage([keep = target_, done = std::move(callback)](Image* image) { done(image); },
                      false);
  }
  void visit(Renderer* r, const Mat4& parent, uint32_t flags) override {
    if (!isVisible() || Camera::getVisitingCamera() != camera_) return;
    const auto vp = Camera::getDefaultViewport();
    const float csf = CC_CONTENT_SCALE_FACTOR();
    if (!(csf > 0 && vp.w > 0 && vp.h > 0)) return;
    int w = std::max(1, int(std::round(vp.w / csf))), h = std::max(1, int(std::round(vp.h / csf)));
    if (!target_ || w != width_ || h != height_) {
      auto* t =
          RenderTexture::create(w, h, backend::PixelFormat::RGBA8888, backend::PixelFormat::D24S8);
      if (!t) throw std::runtime_error("Cannot allocate RGBA-depth render target");
      t->setKeepMatrix(true);
      t->setAutoDraw(false);
      auto* s = t->getSprite();
      auto* tex = s->getTexture();
      tex->setAliasTexParameters();
      s->setTextureRect(Rect(0, 0, w, h));
      s->setPosition(kWidth * .5f, kHeight * .5f);
      s->setScaleX(kWidth / w);
      s->setScaleY(kHeight / h);
      s->setBlendFunc(BlendFunc::DISABLE);
      auto* state = new backend::ProgramState(post_.get());
      s->setProgramState(state);
      state->release();
      Vec2 texel(1.f / tex->getPixelsWide(), 1.f / tex->getPixelsHigh());
      Uniform(state, "u_texel", texel);
      Uniform(state, "u_extent", Vec2(w * csf * texel.x, h * csf * texel.y));
      Uniform(state, "u_focusOffset", focus_offset_);
      LensUniforms(state);
      ApplyFarBlur(state);
      if (target_) screen_->removeChild(target_);
      screen_->addChild(t);
      t->setCameraMask(kUI, true);
      target_ = t;
      width_ = w;
      height_ = h;
    }
    // The two reference frames use different clear colours. A single
    // uncovered pixel then fails the same RGBA comparison as a false cull.
    const auto clear = probe_coverage_ ? Color4F(1, 0, 1, 1) : clear_;
    target_->beginWithClear(clear.r, clear.g, clear.b, 1, 1);
    group_.init(0);
    r->addCommand(&group_);
    r->pushGroup(group_.getRenderQueueID());
    Node::visit(r, parent, flags);
    r->popGroup();
    target_->end();
  }

 private:
  void LensUniforms(backend::ProgramState* state) const {
    Uniform(state, "u_actorBounds", actor_bounds_);
    Uniform(state, "u_optics", optics_);
    if (state->getUniformLocation("u_chapterTheme")) {
      Uniform(state, "u_chapterTheme", float(theme_));
      Uniform(state, "u_time", last_focus_time_);
    }
  }
  void ApplyFarBlur(backend::ProgramState* state) const {
    if (auto loc=state->getUniformLocation("u_farBlur")) {
      state->setUniform(loc, &far_blur_, sizeof(far_blur_));
    }
  }
  Camera* camera_ = nullptr;
  Node* screen_ = nullptr;
  RefPtr<RenderTexture> target_;
  RefPtr<backend::Program> post_;
  Color4F clear_;
  ChapterKind theme_ = ChapterKind::kRiverTown;
  bool probe_coverage_ = false;
  GroupCommand group_;
  int width_ = 0, height_ = 0;
  Vec2 optics_{25, 70};
  Vec4 actor_bounds_{};
  float focus_offset_ = 0, smoothed_ = 0, last_focus_time_ = -1;
  float far_blur_ = 1.f;
};

struct Surface {
  backend::ProgramState* state;
  backend::UniformLocation eye, forward, feet, right, frame, clock, origin, guard_feet;
  bool is_guard, is_hero;
  template <class T>
  void Set(const backend::UniformLocation& loc, const T& v) {
    state->setUniform(loc, &v, sizeof(v));
  }
};
class MarketModel {
 public:
  rapidjson::Document meta;
  StageMesh* hero = nullptr;
  StageMesh* guard = nullptr;
  Vec2 encounter_foot;
  explicit MarketModel(Node* world, const std::string& id)
      : terrain_(fs::u8path("Assets/nodes/" + id)) {
    const std::string dir = "nodes/" + id + "/";
    auto* files = FileUtils::getInstance();
    auto config =
        files->getStringFromFile("Assets/" + dir + "stage.json");
    meta.Parse(config.c_str());
    using deck::MeshBatch;
    if (meta.HasParseError() || !meta.IsObject() || !meta.HasMember("batches") ||
        !meta["batches"].IsArray() || !meta.HasMember("fires") || !meta["fires"].IsArray() ||
        meta["fires"].Size() != 2 || !meta.HasMember("lights") || !meta["lights"].IsArray() ||
        !meta.HasMember("light") || !meta["light"].IsObject() || !meta.HasMember("encounter") ||
        !meta["encounter"].IsObject() || !meta["encounter"].HasMember("feet") ||
        !MeshBatch::Vector(meta["encounter"]["feet"], 2))
      throw std::runtime_error("Invalid market manifest: " + dir + "stage.json");
    for (const auto& p : meta["lights"].GetArray()) {
      if (!MeshBatch::Vector(p, 4)) throw std::runtime_error("Invalid market lamp");
      lamps_.push_back({p[0].GetFloat(),p[1].GetFloat(),p[2].GetFloat(),p[3].GetFloat()});
    }
    auto* program = BuildStageProgram("market", market_vert, market_frag);
    const auto& light = meta["light"];
    for (const auto* key : {"key", "u", "v"})
      if (!light.HasMember(key) || !MeshBatch::Vector(light[key], 3))
        throw std::runtime_error("Invalid market light basis");
    if (light.HasMember("atlas_span"))
      for (const auto* key : {"atlas_span", "depth_range", "atlas_size"})
        if (!light.HasMember(key) || !MeshBatch::Number(light[key]) || light[key].GetFloat() <= 0)
          throw std::runtime_error("Invalid market shadow bounds");
    const auto path = dir + "stage.mesh";
    const auto binary = files->getDataFromFile("Assets/" + path);
    if (!binary.getBytes() || binary.getSize() <= 0)
      throw std::runtime_error("Missing mesh " + path);
    const float pitch = terrain_.Spacing();
    const Vec4 receiver(terrain_.West() - .5f * pitch, terrain_.South() - .5f * pitch,
                        terrain_.Width() * pitch, terrain_.Height() * pitch);
    const auto& samples = terrain_.Samples();
    const auto [low, high] = std::minmax_element(samples.begin(), samples.end());
    const Vec2 range(*low, std::max(.01f, *high - *low));
    auto* shadow = PixelTexture(dir+"sun_depth");
    auto* actor = PixelTexture("traveler");
    Texture2D* ao = nullptr;
    // Prefer the package's own metadata. The v3 supplement is usable only
    // with the exact original scene, receiver raster and navigation mask.
    if (light.HasMember("floor_ao_bounds")) {
      if (!ao_.Parse(light)) throw std::runtime_error("Invalid town AO bounds");
      ao_source_ = ao_.packed_height ? "package-rgb16" : "package";
    } else {
      ao = CompatibleAO(config, binary, {receiver.x, receiver.y, receiver.z, receiver.w});
    }
    if (ao_.packed_height)
      ao = PackedAO("Assets/" + dir + "floor_ao.png",
                    {receiver.x, receiver.y, receiver.z, receiver.w});
    if (!ao) ao = PixelTexture(dir + "floor_ao");
    ao->setAntiAliasTexParameters();
    // The RGB export contains the actual receiving surface under eaves and
    // outside the walk mask. Older red-only bakes need a separate height grid.
    auto* support = ao_.packed_height ? ao : HeightTexture(samples, range);
    auto* guard_atlas = PixelTexture("goblin_map");
    auto* quiet_water = PixelTexture("town/current");
    encounter_foot = Read2(meta["encounter"]["feet"]);
    auto add = [&](const std::string& mat, const std::vector<Vertex>& verts,
                   const Mesh::IndexArray& indices) {
      auto* s = new backend::ProgramState(program);
      s->autorelease();
      auto* diffuse=PixelTexture(mat);
      auto* mesh = StageMesh::Make(verts, indices, s, diffuse);
      world->addChild(mesh);
      s->setTexture(s->getUniformLocation("u_sunDepth"), 1, shadow->getBackendTexture());
      s->setTexture(s->getUniformLocation("u_actorAtlas"), 2, actor->getBackendTexture());
      s->setTexture(s->getUniformLocation("u_floorAO"), 3, ao->getBackendTexture());
      s->setTexture(s->getUniformLocation("u_guardAtlas"), 4, guard_atlas->getBackendTexture());
      s->setTexture(s->getUniformLocation("u_baseCurrent"),5,quiet_water->getBackendTexture());
      s->setTexture(s->getUniformLocation("u_groundHeight"), 6, support->getBackendTexture());
      Uniform(s, "u_heightRange", range);
      Uniform(s, "u_depthRange", LegacyTownProfile().depth_range);
      Uniform(s, "u_groundBounds", receiver);
      Uniform(s, "u_aoBounds", Vec4(ao_.west, ao_.south, ao_.width, ao_.height));
      Uniform(s, "u_aoFlip", ao_.north_first ? 1.f : 0.f);
      Uniform(s, "u_aoPackedHeight", ao_.packed_height ? 1.f : 0.f);
      // Stable local lights belong to the receiving geometry. Crossing a street
      // or moving the camera cannot switch the light on a wall.
      auto ranked=lamps_;
      if(ranked.size()>24) {
        Vec3 lo(verts.front().x,verts.front().y,verts.front().z), hi=lo;
        for(const auto& v:verts) {
          lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);lo.z=std::min(lo.z,v.z);
          hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);hi.z=std::max(hi.z,v.z);
        }
        auto distance=[&](const Vec4& l) {
          Vec3 near_point(std::clamp(l.x,lo.x,hi.x),std::clamp(l.y,lo.y,hi.y),std::clamp(l.z,lo.z,hi.z));
          return near_point.distanceSquared({l.x,l.y,l.z});
        };
        std::stable_sort(ranked.begin(),ranked.end(),[&](const Vec4& a,const Vec4& b){return distance(a)<distance(b);});
      }
      for(size_t i=0;i<24;++i) {
        char name[]="u_fireA";name[6]=char('A'+i);
        Uniform(s,name,i<ranked.size()?ranked[i]:Vec4::ZERO);
      }
      const auto& l = meta["light"];
      const Vec3 atlas=l.HasMember("atlas_span")
          ? Vec3(l["atlas_span"].GetFloat(),l["depth_range"].GetFloat(),l["atlas_size"].GetFloat())
          : Vec3(122.f,158.f,896.f);
      Uniform(s, "u_shadowAtlas",atlas);
      Uniform(s, "u_light", Read3(l["key"]));
      Uniform(s, "u_lightU", Read3(l["u"]));
      Uniform(s, "u_lightV", Read3(l["v"]));
      float kind = 0;
      if (mat == "banner" || mat == "fir0" || mat == "raid_ground") kind = 1;
      if (mat == "fire_strip") kind = 2;
      if (mat == "traveler") kind = 3;
      if (mat == "snowline" || mat == "sky") kind = 4;
      if (mat == "lampglass" || mat == "coals") kind = 5;
      if (mat == "chandlery" || mat == "chandlery_raid") kind = 6;
      if (mat == "windowpaint") kind = 7;
      if (mat == "honey") kind = 8;
      if (mat == "goblin_map") kind = 9;
      if (mat == "river" || mat == "stream_teal") kind = 10;
      if (mat == "cascade_flow") kind = 11;
      if (mat == "wheat0" || mat == "wheat1" || mat == "wheat2" || mat == "reeds" ||
          mat == "appletree")
        kind = 12;
      if (mat == "foothill" || mat.find("distant_") == 0) kind = 4;
      if (mat == "banner") kind = 13;
      if (mat == dir + "standard") kind = 14;
      if (mat == dir + "valley") kind = 4;
      if (mat == dir + "fir_tall" || mat == dir + "fir_broad" || mat == dir + "snow_brush" ||
          mat == dir + "dry_grass" || mat == dir + "guard_front")
        kind = 1;
      if (mat == "nodes/forge/hearth_fire") kind = 15;
      if (mat == "nodes/forge/plume") kind = 16;
      if (mat == "nodes/forge/run") kind = 17;
      if (mat == "nodes/forge/foam") kind = 18;
      if (mat == "nodes/forge/furnace_back") kind = 19;
      if (mat == "nodes/forge/glass") kind = 5;
      if (mat == "nodes/post/valley") kind = 4;
      if (mat == "nodes/post/fir_tall" || mat == "nodes/post/fir_broad" ||
          mat == "nodes/post/dry_grass" || mat == "nodes/post/snow_brush")
        kind = 1;
      if (mat == "road/water") kind = 17;
      if (mat == "road/fall" || mat == "town/cascade") kind = 11;
      if (mat == "road/pennon") kind = 14;
      if (mat == "town/current") kind = 20;
      if (mat == "town/millwater") kind = 21;
      if (mat == "town/pool") kind = 22;
      if (mat == "town/rapids") kind = 23;
      if (mat == "town/foamline") kind = 24;
      if (mat == "town/sedge") kind = 1;
      if (mat == "town/leaded_glass" || mat == "town/saint_face" || mat == "town/rose") kind = 1;
      if (mat == "nodes/post/treeline") kind = 4;
      if (mat == "nodes/post/standard" || mat == "nodes/forge/standard") kind = 14;
      Uniform(s,"u_diffuseSize",Vec2(float(diffuse->getPixelsWide()),float(diffuse->getPixelsHigh())));
      Uniform(s,"u_spinAxis",Vec3(0,1,0));
      Uniform(s, "u_roofCut", 0.f);
      Uniform(s, "u_watchGrade", 1.f);
      Uniform(s, "u_rotation", Vec4::ZERO);
      Uniform(s, "u_kind", kind);
      Uniform(s, "u_paving", mat == "setts" ? 1.f : 0.f);
      surfaces_.push_back({s, s->getUniformLocation("u_eye"), s->getUniformLocation("u_forward"),
                           s->getUniformLocation("u_feet"), s->getUniformLocation("u_right"),
                           s->getUniformLocation("u_frame"), s->getUniformLocation("u_time"),
                           s->getUniformLocation("u_origin"), s->getUniformLocation("u_guardFeet"),
                           mat == "goblin_map", mat == "traveler"});
      return mesh;
    };
    auto read_mesh = [&] {
      size_t batch = 0;
      for (const auto& b : meta["batches"].GetArray()) {
        ++batch;
        deck::MeshBatch range;
        if (binary.getSize() <= 0 ||
            !MeshBatch::Read(b, binary.getBytes(), size_t(binary.getSize()), range) ||
            !b.HasMember("material") || !MeshBatch::Material(b["material"]) ||
            (b.HasMember("cutaway") && !MeshBatch::Number(b["cutaway"])) ||
            (b.HasMember("pivot") && (!MeshBatch::Vector(b["pivot"], 3) || !b.HasMember("axis") ||
                                      !MeshBatch::Vector(b["axis"], 3) || !b.HasMember("speed") ||
                                      !MeshBatch::Number(b["speed"]))))
          throw std::runtime_error("Invalid market mesh " + path + " batch " +
                                   std::to_string(batch));
        const auto* data = binary.getBytes() + range.offset;
        std::vector<Vertex> vertices(range.vertices);
        std::memcpy(vertices.data(), data, range.vertices * sizeof(Vertex));
        Mesh::IndexArray indices(range.indices);
        static_assert(sizeof(indices[0]) == sizeof(uint16_t), "Town indices are U16");
        std::memcpy(indices.data(), data + range.vertices * sizeof(Vertex),
                    range.indices * sizeof(uint16_t));
        auto* mesh = add(b["material"].GetString(), vertices, indices);
        if (b.HasMember("cutaway"))
          Uniform(surfaces_.back().state, "u_roofCut", b["cutaway"].GetFloat());
        if (b.HasMember("roof")) Uniform(surfaces_.back().state, "u_roofCut", 1.f);
        if (b.HasMember("pivot")) {
          Vec3 pivot = Read3(b["pivot"]);
          Uniform(surfaces_.back().state,"u_spinAxis",Read3(b["axis"]));
          Uniform(surfaces_.back().state, "u_rotation",
                  Vec4(pivot.x, pivot.y, pivot.z, b["speed"].GetFloat()));
        }
        if (b.HasMember("passage")) passages_.push_back(mesh);
      }
    };
    read_mesh();
    float a = kActorWidth * .5f, b = -kPivotDrop, t = kActorHeight - kPivotDrop;
    hero = add("traveler",
               {{-a, b, 0, 0, 0, 1, 0, 1},
                {a, b, 0, 0, 0, 1, 1, 1},
                {a, t, 0, 0, 0, 1, 1, 0},
                {-a, t, 0, 0, 0, 1, 0, 0}},
               {0, 1, 2, 0, 2, 3});
    hero->setName("Traveller in metres");
    actor_atlas_ = actor;
    guard = add("goblin_map",
                  {{-.72f, 0, 0, 0, 0, 1, 0, 1},
                   {.72f, 0, 0, 0, 0, 1, 1, 1},
                   {.72f, 1.65f, 0, 0, 0, 1, 1, 0},
                   {-.72f, 1.65f, 0, 0, 0, 1, 0, 0}},
                  {0, 1, 2, 0, 2, 3});
    if (guard) guard->setName("Goblin soldier");
  }
  void AttachHeroXRay(const char* fragment) {
    auto* program = BuildStageProgram("market traveller x-ray", market_vert, fragment);
    hero->AttachXRay(program,25.f);
  }
  void Sync(const Vec3& eye, const Vec3& forward, const Vec3& right, const Vec3& p,
            const Vec2& frame, float time, float yaw, bool show_player = true,
            bool show_guard = true) {
    // Fixed at unit scale for the entire play session, including orbit views.
    hero->setPosition3D(p);
    hero->setRotation3D(Vec3(0, yaw, 0));
    hero->setVisible(show_player);
    hero->SetXRayFrame(actor_atlas_, frame);
    if (guard) guard->setVisible(show_guard);
    for (auto* mesh : passages_) mesh->setVisible(show_player);
    Vec3 gp(encounter_foot.x, Ground(encounter_foot), -encounter_foot.y);
    if (guard) {
      guard->setPosition3D(gp);
      guard->setRotation3D(Vec3(0, yaw, 0));
      guard->setScaleY(1.f + .008f * std::sin(time * 3.7f));
    }
    const bool moved = hero_lights_.Update(lamps_, p, time);
    const bool guard_moved = guard_lights_.Update(lamps_, gp, time);
    const Vec3 nowhere(980, 890, 920);
    for (auto& s : surfaces_) {
      if ((s.is_hero && moved) || (s.is_guard && guard_moved)) {
        const auto& rig = s.is_hero ? hero_lights_ : guard_lights_;
        for (size_t i = 0; i < LightRig::kBudget; ++i) {
          char name[] = "u_fireA";
          name[6] = char('A' + i);
          Uniform(s.state, name, rig.Sample(lamps_, i));
        }
      }
      s.Set(s.eye, eye);
      s.Set(s.forward, forward);
      s.Set(s.right, right);
      s.Set(s.feet, show_player ? p : nowhere);
      s.Set(s.frame, frame);
      s.Set(s.clock, time);
      s.Set(s.origin, s.is_guard ? gp : p);
      s.Set(s.guard_feet, show_guard && guard ? gp : nowhere);
    }
  }
  void Contacts(const std::array<Vec4, 3>& feet) {
    if (contacts_set_ && contacts_ == feet) return;
    contacts_set_ = true;
    contacts_ = feet;
    for (const auto& surface : surfaces_) {
      Uniform(surface.state, "u_foeA", feet[0]);
      Uniform(surface.state, "u_foeB", feet[1]);
      Uniform(surface.state, "u_foeC", feet[2]);
    }
  }
  void ResetLights() {
    hero_lights_.Reset();
    guard_lights_.Reset();
  }
  // The guard in the market and the battle formations are different meshes.
  // The latter use a small opacity shader. Evaluate the same lamp falloff at
  // the two ends of each upright sprite, without another 24 uniforms per prop.
  Vec2 ActorLight(LightRig& rig, Vec3 foot, float height, Vec3 right, float time) const {
    rig.Update(lamps_, foot, time);
    const Vec3 facing(-right.z, 0, right.x);
    const auto incident = [&](float h) {
      float sum = 0;
      for (size_t i = 0; i < rig.Count(); ++i) {
        const auto l = rig.Sample(lamps_, i);
        const Vec3 delta = Vec3(l.x, l.y, l.z) - foot - Vec3(0, h, 0);
        const float d2 = delta.lengthSquared();
        if (d2 >= 43.f || l.w <= 0) continue;
        const float falloff = 1 - d2 / 43.f;
        const float angle = std::max(.13f, delta.dot(facing) / std::sqrt(d2 + .000001f));
        const float pulse =
            .94f + .045f * std::sin(time * 6.3f + l.x) + .02f * std::sin(time * 13.1f);
        sum += l.w * pulse * angle * falloff * falloff * 2.9f / (1 + .72f * d2);
      }
      return sum / (1 + .55f * sum);
    };
    return {incident(.12f), incident(height)};
  }
  float Ground(Vec2 p) const { return terrain_.Ground(p); }
  const TownSurface<Vec2>& Terrain() const { return terrain_; }
  const TownAO& Coverage() const { return ao_; }
  const char* AOSource() const { return ao_source_; }
  size_t AlignedReceivers() const { return aligned_receivers_; }

 private:
  TownAO ao_;
  const char* ao_source_ = "legacy";
  size_t aligned_receivers_ = 0;
  Texture2D* PackedAO(const std::string& path, const TownAO& grid) {
    // Decode once into an owned buffer. Never mutate the texture cache or the
    // package when a newer navigation bake moves a tread.
    RefPtr<Image> image;
    image.weakAssign(new Image());
    if (!image->initWithImageFile(path)) throw std::runtime_error("Cannot decode " + path);
    const auto format = image->getPixelFormat();
    const int stride = format == backend::PixelFormat::RGB888     ? 3
                       : format == backend::PixelFormat::RGBA8888 ? 4
                                                                  : 0;
    if (!stride || image->getDataLen() <= 0)
      throw std::runtime_error("Missing packed town receiver channels: " + path);
    if (ao_.SameExtent(grid) && image->getWidth() == terrain_.Width() &&
        image->getHeight() == terrain_.Height())
      aligned_receivers_ = ao_.AlignWalkable(image->getData(), size_t(image->getDataLen()), stride,
                                             image->getWidth(), image->getHeight(),
                                             terrain_.Samples(), terrain_.WalkMask());
    auto* t = new Texture2D();
    t->autorelease();
    if (!t->initWithImage(image)) throw std::runtime_error("Cannot upload " + path);
    return t;
  }
  Texture2D* CompatibleAO(const std::string& config, const Data& binary, const TownAO& grid) {
    const auto resource = [](const wchar_t* name) -> std::string_view {
      const auto id = FindResourceW(nullptr, name, MAKEINTRESOURCEW(10));
      if (!id) return {};
      const auto bytes = static_cast<const char*>(LockResource(LoadResource(nullptr, id)));
      if (!bytes) return {};
      return {bytes, SizeofResource(nullptr, id)};
    };
    const auto check = [](const void* data, size_t size) {
      return std::uint32_t(crc32(0, static_cast<const Bytef*>(data), static_cast<uInt>(size)));
    };
    const auto& heights = terrain_.Samples();
    const auto& mask = terrain_.WalkMask();
    ReceiverStamp stamp{
        check(config.data(), config.size()), check(binary.getBytes(), binary.getSize()),
        check(heights.data(), heights.size() * sizeof(float)), check(mask.data(), mask.size()), 0};
    TownAO candidate;
    std::string_view image;
    // The launch package and the corrected navigation have identical geometry
    // but different receiver heights and walk masks. Never mix their bakes.
    const auto matches = [&](const wchar_t* metadata, const wchar_t* png) {
      const auto json = resource(metadata);
      image = resource(png);
      if (json.empty() || image.empty()) return false;
      rapidjson::Document doc;
      doc.Parse(json.data(), json.size());
      stamp.png = check(image.data(), image.size());
      return !doc.HasParseError() && stamp.Matches(doc) && candidate.Parse(doc) &&
             candidate.SameExtent(grid);
    };
    if (!matches(L"TOWN_AO_STAMP", L"TOWN_AO_IMAGE") &&
        !matches(L"TOWN_ORIGINAL_STAMP", L"TOWN_ORIGINAL_IMAGE"))
      return nullptr;
    auto* decoded = new Image();
    decoded->autorelease();
    if (!decoded->initWithImageData(reinterpret_cast<const unsigned char*>(image.data()),
                                    image.size()))
      return nullptr;
    auto* t = new Texture2D();
    t->autorelease();
    if (!t->initWithImage(decoded)) return nullptr;
    ao_ = candidate;
    ao_source_ = "verified-v3";
    return t;
  }
  Texture2D* HeightTexture(const std::vector<float>& heights, Vec2 range) const {
    // Linear filtering packed RG reconstructs a bilinear receiver height.
    std::vector<uint8_t> rgba(heights.size() * 4, 255);
    for (size_t i = 0; i < heights.size(); ++i) {
      const auto q =
          uint16_t(std::clamp((heights[i] - range.x) / range.y, 0.f, 1.f) * 65535.f + .5f);
      rgba[4 * i] = uint8_t(q >> 8);
      rgba[4 * i + 1] = uint8_t(q);
      rgba[4 * i + 2] = terrain_.WalkMask()[i] ? 255 : 0;
    }
    auto* t = new Texture2D();
    t->autorelease();
    const int w = terrain_.Width(), h = terrain_.Height();
    if (!t->initWithData(rgba.data(), rgba.size(), backend::PixelFormat::RGBA8888, w, h,
                         {float(w), float(h)}))
      throw std::runtime_error("Cannot create town height texture");
    t->setAntiAliasTexParameters();
    return t;
  }
  std::array<Vec4, 3> contacts_{};
  bool contacts_set_ = false;
  LightRig hero_lights_, guard_lights_;
  TownSurface<Vec2> terrain_;
  std::vector<Vec4> lamps_;
  std::vector<Surface> surfaces_;
  std::vector<StageMesh*> passages_;
  Texture2D* actor_atlas_ = nullptr;
};
}  // namespace market
