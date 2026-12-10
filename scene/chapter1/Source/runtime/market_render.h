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
  if (!p || p->getAttributeLocation("a_position") < 0 || !p->getUniformLocation("u_texture"))
    throw std::runtime_error("Cannot link " + name);
  p->autorelease();
  return p;
}
inline backend::Program* LoadProgram(const std::string& stem, const std::string& vertex_stem = "") {
  auto* files = FileUtils::getInstance();
  auto v =
      files->getStringFromFile("Assets/" + (vertex_stem.empty() ? stem : vertex_stem) + ".vert");
  auto f = files->getStringFromFile("Assets/" + stem + ".frag");
  if (v.empty() || f.empty()) throw std::runtime_error("Missing " + stem + " shaders");
  return BuildStageProgram(stem, v, f);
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
    if (!mesh || !material || !node->init()) {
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
  void AttachXRay(backend::Program* program, float kind) {
    // Mesh::draw forces transparent objects into its sorted queue and rewrites
    // blend/depth-write state. Use a late command with the *same* VBO and MVP.
    hero_xray_ = std::make_unique<CustomCommand>();
    xray_state_ = new backend::ProgramState(program);
    xray_state_->autorelease();
    xray_program_ = xray_state_;
    Uniform(xray_state_, "u_kind", kind);
    const auto layout = xray_state_->getVertexLayout();
    const auto attribute = [&](const char* name, backend::VertexFormat format, size_t offset) {
      const auto index = program->getAttributeLocation(name);
      if (index >= 0) layout->setAttribute(name, index, format, offset, false);
    };
    attribute("a_position", backend::VertexFormat::FLOAT3, offsetof(Vertex, x));
    attribute("a_normal", backend::VertexFormat::FLOAT3, offsetof(Vertex, nx));
    attribute("a_texCoord", backend::VertexFormat::FLOAT2, offsetof(Vertex, u));
    layout->setLayout(sizeof(Vertex));
    auto* mesh = getMeshByIndex(0);
    hero_xray_->setVertexBuffer(mesh->getVertexBuffer());
    hero_xray_->setIndexBuffer(mesh->getIndexBuffer(), backend::IndexFormat::U_SHORT);
    hero_xray_->setIndexDrawInfo(0, mesh->getIndexCount());
    auto& pipeline = hero_xray_->getPipelineDescriptor();
    pipeline.programState = xray_state_;
    auto& blend = pipeline.blendDescriptor;
    blend.blendEnabled = true;
    blend.sourceRGBBlendFactor = backend::BlendFactor::SRC_ALPHA;
    blend.destinationRGBBlendFactor = backend::BlendFactor::ONE_MINUS_SRC_ALPHA;
    // WorldPass alpha is linear depth, not opacity.
    blend.sourceAlphaBlendFactor = backend::BlendFactor::ZERO;
    blend.destinationAlphaBlendFactor = backend::BlendFactor::ONE;
    hero_xray_->setBeforeCallback([this] {
      const auto& projection = Director::getInstance()->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
      Uniform(xray_state_, "u_MVPMatrix", projection * xray_transform_);
      saved_depth_test_ = renderer_->getDepthTest();
      saved_depth_write_ = renderer_->getDepthWrite();
      saved_depth_compare_ = renderer_->getDepthCompareFunction();
      renderer_->setDepthTest(true);
      renderer_->setDepthWrite(false);
      renderer_->setDepthCompareFunction(backend::CompareFunction::GREATER);
    });
    hero_xray_->setAfterCallback([this] {
      renderer_->setDepthTest(saved_depth_test_);
      renderer_->setDepthWrite(saved_depth_write_);
      renderer_->setDepthCompareFunction(saved_depth_compare_);
    });
  }
  void SetXRayFrame(Texture2D* atlas, Vec2 frame, bool mirror = false) {
    if (atlas != xray_atlas_) {
      xray_atlas_ = atlas;
      xray_state_->setTexture(xray_state_->getUniformLocation("u_texture"), 0, atlas->getBackendTexture());
      Uniform(xray_state_, "u_diffuseSize", Vec2(float(atlas->getPixelsWide()), float(atlas->getPixelsHigh())));
      Uniform(xray_state_, "u_premultiplied", atlas->hasPremultipliedAlpha() ? 1.f : 0.f);
    }
    Uniform(xray_state_, "u_frame", frame);
    Uniform(xray_state_, "u_actorMirror", mirror ? 1.f : 0.f);
  }
  void SetDiffuse(Texture2D* atlas) {
    auto* mesh=getMeshByIndex(0);
    mesh->setTexture(atlas);
    // Cocos's texture rebinding restores back-face culling by default.
    mesh->getMaterial()->getStateBlock().setCullFace(false);
  }
  void EnableXRay(bool enabled) { xray_enabled_ = enabled; }
  void draw(Renderer* renderer, const Mat4& transform, uint32_t flags) override {
    Sprite3D::draw(renderer, transform, flags);
    if (!hero_xray_ || !xray_enabled_) return;
    renderer_ = renderer;
    xray_transform_ = transform;
    // Positive global order runs after all opaque meshes inside WorldPass.
    hero_xray_->init(1.f);
    renderer->addCommand(hero_xray_.get());
  }

 private:
  RefPtr<backend::ProgramState> xray_program_;
  backend::ProgramState* xray_state_ = nullptr;
  std::unique_ptr<CustomCommand> hero_xray_;
  Mat4 xray_transform_;
  Texture2D* xray_atlas_ = nullptr;
  Renderer* renderer_ = nullptr;
  bool xray_enabled_ = true, saved_depth_test_ = false, saved_depth_write_ = false;
  backend::CompareFunction saved_depth_compare_ = backend::CompareFunction::LESS;
};

// Color in RGB and positive view-space metres in alpha share a single
// render target. The real Z buffer separately resolves characters, props
// and canopy occlusion, irrespective of their submission order.
class WorldPass final : public Node {
 public:
  static WorldPass* Make(Camera* camera, Node* presentation, backend::Program* post = nullptr,
                         Color4F clear = {.14f, .17f, .22f, 1.f}) {
    auto* p = new WorldPass();
    if (!p->init()) {
      p->release();
      throw std::runtime_error("Cannot create world pass");
    }
    p->autorelease();
    p->camera_ = camera;
    p->screen_ = presentation;
    p->post_ = post ? post : LoadProgram("lens");
    p->clear_ = clear;
    p->setCameraMask(kWorld);
    return p;
  }
  void SetFocusOffset(float value) {
    if (value == focus_offset_) return;
    focus_offset_ = value;
    if (target_) Uniform(target_->getSprite()->getProgramState(), "u_focusOffset", focus_offset_);
  }
  float FocusOffset() const { return focus_offset_; }
  void SetFarBlur(bool enabled) {
    far_blur_=enabled;
    if (target_) ApplyFarBlur(target_->getSprite()->getProgramState());
  }
  void ReadDepthColor(std::function<void(Image*)> callback) {
    if (target_) target_->newImage(std::move(callback), false);
    else callback(nullptr);
  }
  void visit(Renderer* r, const Mat4& parent, uint32_t flags) override {
    if (!isVisible() || Camera::getVisitingCamera() != camera_) return;
    const auto vp = Camera::getDefaultViewport();
    const float csf = CC_CONTENT_SCALE_FACTOR();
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
      auto* state = new backend::ProgramState(post_);
      s->setProgramState(state);
      state->release();
      Vec2 texel(1.f / tex->getPixelsWide(), 1.f / tex->getPixelsHigh());
      Uniform(state, "u_texel", texel);
      Uniform(state, "u_extent", Vec2(w * csf * texel.x, h * csf * texel.y));
      Uniform(state, "u_focusOffset", focus_offset_);
      ApplyFarBlur(state);
      if (target_) screen_->removeChild(target_);
      screen_->addChild(t);
      t->setCameraMask(kUI, true);
      target_ = t;
      width_ = w;
      height_ = h;
    }
    target_->beginWithClear(clear_.r, clear_.g, clear_.b, 1, 1);
    group_.init(0);
    r->addCommand(&group_);
    r->pushGroup(group_.getRenderQueueID());
    Node::visit(r, parent, flags);
    r->popGroup();
    target_->end();
  }

 private:
  void ApplyFarBlur(backend::ProgramState* state) const {
    if (auto loc=state->getUniformLocation("u_farBlur")) {
      const float enabled=far_blur_ ? 1.f : 0.f;
      state->setUniform(loc,&enabled,sizeof(enabled));
    }
  }
  Camera* camera_ = nullptr;
  Node* screen_ = nullptr;
  RenderTexture* target_ = nullptr;
  backend::Program* post_ = nullptr;
  Color4F clear_;
  GroupCommand group_;
  int width_ = 0, height_ = 0;
  float focus_offset_ = 0;
  bool far_blur_ = true;
};

struct Surface {
  backend::ProgramState* state;
  backend::UniformLocation eye, forward, feet, right, frame, clock, origin, guard_feet;
  bool is_guard;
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
  explicit MarketModel(Node* world, const std::string& id) {
    const std::string dir = "nodes/" + id + "/";
    auto* files = FileUtils::getInstance();
    auto config =
        files->getStringFromFile("Assets/" + dir + "stage.json");
    meta.Parse(config.c_str());
    if (meta.HasParseError() || !meta.IsObject() || !meta.HasMember("batches") ||
        meta["fires"].Size() != 2)
      throw std::runtime_error("Invalid market manifest");
    for(const auto& p:meta["lights"].GetArray())
      lamps_.push_back({p[0].GetFloat(),p[1].GetFloat(),p[2].GetFloat(),p[3].GetFloat()});
    auto* program = LoadProgram("market");
    auto* shadow = PixelTexture(dir+"sun_depth");
    auto* actor = PixelTexture("traveler");
    auto* ao = PixelTexture(dir+"floor_ao");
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
                           mat == "goblin_map"});
      return mesh;
    };
    auto read_mesh = [&](const rapidjson::Value& config, const std::string& path) {
      auto binary = files->getDataFromFile("Assets/" + path);
      if (!binary.getBytes()) throw std::runtime_error("Missing mesh " + path);
      for (const auto& b : config["batches"].GetArray()) {
        size_t n = b["vertices"].GetUint(), count = b["indices"].GetUint(),
               at = b["offset"].GetUint();
        if (!n || n > 65535 || !count || count % 3 ||
            at + n * sizeof(Vertex) + count * 2 > size_t(binary.getSize()))
          throw std::runtime_error("Invalid market mesh range");
        std::vector<Vertex> vertices(n);
        std::memcpy(vertices.data(), binary.getBytes() + at, n * sizeof(Vertex));
        Mesh::IndexArray indices(count);
        for (size_t i = 0; i < count; ++i) {
          uint16_t value;
          std::memcpy(&value, binary.getBytes() + at + n * sizeof(Vertex) + i * 2, 2);
          if (value >= n) throw std::runtime_error("Invalid market mesh index");
          indices[i] = value;
        }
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
    read_mesh(meta,dir+"stage.mesh");
    std::ifstream grid(fs::u8path("Assets/"+dir+"height.bin"),std::ios::binary);
    grid.read(reinterpret_cast<char*>(&width_),4);
    grid.read(reinterpret_cast<char*>(&height_),4);
    grid.read(reinterpret_cast<char*>(&west_),4);
    grid.read(reinterpret_cast<char*>(&south_),4);
    grid.read(reinterpret_cast<char*>(&spacing_),4);
    if(!grid || width_<1 || height_<1 || width_>2048 || height_>2048 || spacing_<=0)
      throw std::runtime_error("Invalid ground height grid");
    heights_.resize(width_*height_);
    grid.read(reinterpret_cast<char*>(heights_.data()),heights_.size()*sizeof(float));
    if(!grid) throw std::runtime_error("Truncated ground height grid");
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
    auto* files=FileUtils::getInstance();
    auto* program=BuildStageProgram("market traveller x-ray",
                                    files->getStringFromFile("Assets/market.vert"),fragment);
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
    const Vec3 nowhere(980, 890, 920);
    for (auto& s : surfaces_) {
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
  float Ground(Vec2 p) const {
    const int x=std::clamp(int(std::lround((p.x-west_)/spacing_)),0,width_-1);
    const int y=std::clamp(int(std::lround((p.y-south_)/spacing_)),0,height_-1);
    return heights_[y*width_+x];
  }
 private:
  int width_=0,height_=0;
  float west_=0,south_=0,spacing_=1;
  std::vector<float> heights_;
  std::vector<Vec4> lamps_;
  std::vector<Surface> surfaces_;
  std::vector<StageMesh*> passages_;
  Texture2D* actor_atlas_ = nullptr;
};
}  // namespace market
