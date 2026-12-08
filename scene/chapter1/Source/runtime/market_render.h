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
inline backend::Program* LoadProgram(const std::string& stem, const std::string& vertex_stem = "") {
  auto* files = FileUtils::getInstance();
  auto v =
      files->getStringFromFile("Assets/" + (vertex_stem.empty() ? stem : vertex_stem) + ".vert");
  auto f = files->getStringFromFile("Assets/" + stem + ".frag");
  if (v.empty() || f.empty()) throw std::runtime_error("Missing " + stem + " shaders");
  auto* p = backend::Device::getInstance()->newProgram(v, f);
  if (!p || p->getAttributeLocation("a_position") < 0 || !p->getUniformLocation("u_texture"))
    throw std::runtime_error("Cannot link " + stem);
  p->autorelease();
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
};

// Color in RGB and positive view-space metres in alpha share a single
// render target. The real Z buffer separately resolves characters, props
// and canopy occlusion, irrespective of their submission order.
class WorldPass final : public Node {
 public:
  static WorldPass* Make(Camera* camera, Node* presentation) {
    auto* p = new WorldPass();
    if (!p->init()) {
      p->release();
      throw std::runtime_error("Cannot create world pass");
    }
    p->autorelease();
    p->camera_ = camera;
    p->screen_ = presentation;
    p->post_ = LoadProgram("lens");
    p->setCameraMask(kWorld);
    return p;
  }
  void SetFocusOffset(float value) {
    if (value == focus_offset_) return;
    focus_offset_ = value;
    if (target_) Uniform(target_->getSprite()->getProgramState(), "u_focusOffset", focus_offset_);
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
      if (target_) screen_->removeChild(target_);
      screen_->addChild(t);
      t->setCameraMask(kUI, true);
      target_ = t;
      width_ = w;
      height_ = h;
    }
    target_->beginWithClear(.14f, .17f, .22f, 1, 1);
    group_.init(0);
    r->addCommand(&group_);
    r->pushGroup(group_.getRenderQueueID());
    Node::visit(r, parent, flags);
    r->popGroup();
    target_->end();
  }

 private:
  Camera* camera_ = nullptr;
  Node* screen_ = nullptr;
  RenderTexture* target_ = nullptr;
  backend::Program* post_ = nullptr;
  GroupCommand group_;
  int width_ = 0, height_ = 0;
  float focus_offset_ = 0;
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
    guard = add("goblin_map",
                  {{-.72f, 0, 0, 0, 0, 1, 0, 1},
                   {.72f, 0, 0, 0, 0, 1, 1, 1},
                   {.72f, 1.65f, 0, 0, 0, 1, 1, 0},
                   {-.72f, 1.65f, 0, 0, 0, 1, 0, 0}},
                  {0, 1, 2, 0, 2, 3});
    if (guard) guard->setName("Goblin soldier");
  }
  void Sync(const Vec3& eye, const Vec3& forward, const Vec3& right, const Vec3& p,
            const Vec2& frame, float time, float yaw, bool show_player = true,
            bool show_guard = true) {
    // Fixed at unit scale for the entire play session, including orbit views.
    hero->setPosition3D(p);
    hero->setRotation3D(Vec3(0, yaw, 0));
    hero->setVisible(show_player);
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
};
}  // namespace market
