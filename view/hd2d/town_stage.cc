#include "view/hd2d/town_stage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numeric>
#include <utility>

#include "2d/CCCameraBackgroundBrush.h"
#include "core/mesh_batch.h"
#include "json/document.h"

namespace arena::hd2d {
namespace {
using namespace cocos2d;
namespace ex = exploration;
constexpr auto kScreen = static_cast<unsigned short>(CameraFlag::USER3);
constexpr float kPi = 3.14159265f;
constexpr char kPath[] = "hd2d/town/";

Vec3 V(const ex::Vec3& p) { return {p.x, p.y, p.z}; }
Vec3 V(const rapidjson::Value& p) { return {p[0].GetFloat(), p[1].GetFloat(), p[2].GetFloat()}; }
Vec3 Mix(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
float Smooth(float t) { return t * t * (3 - 2 * t); }

class Road {
 public:
  explicit Road(const std::vector<ex::Vec3>& source) {
    float length = 0;
    for (const auto& p : source) {
      const auto v = V(p);
      if (!points_.empty()) {
        const float d = points_.back().distance(v);
        if (d < .001f) continue;
        length += d;
      }
      points_.push_back(v);
      metres_.push_back(length);
    }
  }
  float length() const { return metres_.back(); }
  Vec3 At(float d) const {
    if (d <= 0) return points_.front();
    if (d >= length()) return points_.back();
    const auto i = static_cast<size_t>(std::upper_bound(metres_.begin(), metres_.end(), d) - metres_.begin());
    return Mix(points_[i - 1], points_[i], (d - metres_[i - 1]) / (metres_[i] - metres_[i - 1]));
  }

 private:
  std::vector<Vec3> points_;
  std::vector<float> metres_;
};

class TownMesh final : public Sprite3D {
 public:
  static TownMesh* Create(const unsigned char* bytes, size_t vertices, size_t count,
                          backend::ProgramState* state, Texture2D* texture) {
    std::vector<float> xyz, normals, uv;
    xyz.reserve(vertices * 3);
    normals.reserve(vertices * 3);
    uv.reserve(vertices * 2);
    for (size_t i = 0; i < vertices; ++i) {
      float v[8];
      std::memcpy(v, bytes + i * sizeof(v), sizeof(v));
      xyz.insert(xyz.end(), v, v + 3);
      normals.insert(normals.end(), v + 3, v + 6);
      uv.insert(uv.end(), v + 6, v + 8);
    }
    Mesh::IndexArray indices(count);
    for (size_t i = 0; i < count; ++i) {
      uint16_t index;
      std::memcpy(&index, bytes + vertices * 32 + i * 2, 2);
      if (index >= vertices) return nullptr;
      indices[i] = index;
    }
    auto* mesh = Mesh::create(xyz, normals, uv, indices);
    auto* node = new TownMesh();
    auto* material = Material::createWithProgramState(state);
    if (!mesh || !material || !node->init()) {
      node->release();
      return nullptr;
    }
    node->autorelease();
    node->addMesh(mesh);
    node->setMaterial(material);
    mesh->setTexture(texture);
    material->getStateBlock().setCullFace(false);
    material->getStateBlock().setDepthTest(true);
    material->getStateBlock().setDepthWrite(true);
    node->setForceDepthWrite(true);
    node->setCameraMask(kWorldMask);
    return node;
  }
};

template <typename T>
void Uniform(backend::ProgramState* state, const char* name, const T& value) {
  state->setUniform(state->getUniformLocation(name), &value, sizeof(value));
}
}  // namespace
using namespace cocos2d;

TownStage* TownStage::Attach(Scene* scene) {
  auto* stage = new TownStage();
  if (!stage->init() || !stage->Load()) {
    stage->release();
    return nullptr;
  }
  stage->autorelease();
  scene->addChild(stage, -4);
  stage->Hide();
  stage->scheduleUpdate();
  return stage;
}

bool TownStage::Load() {
  auto* files = FileUtils::getInstance();
  rapidjson::Document doc;
  doc.Parse(files->getStringFromFile(std::string(kPath) + "town.json").c_str());
  if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("batches") ||
      !doc["batches"].IsArray() || !doc.HasMember("lamps") || !doc["lamps"].IsArray() ||
      !doc.HasMember("map") || !doc["map"].IsString() || !doc.HasMember("cameras") ||
      !doc["cameras"].IsObject() || !doc.HasMember("fov_horizontal") ||
      !deck::MeshBatch::Number(doc["fov_horizontal"]) || doc["fov_horizontal"].GetDouble() <= 0 ||
      doc["fov_horizontal"].GetDouble() >= 180)
    return false;
  const auto data = files->getDataFromFile(std::string(kPath) + "town.bin");
  auto* program = LoadProgram("town_matte");
  auto* cache = Director::getInstance()->getTextureCache();
  auto* contact = cache->addImage(std::string(kPath) + "contact.png");
  auto* radial = MakeRadialTexture();
  post_ = HD2DPostProcessPass::Create();
  if (data.isNull() || !program || !contact || !post_ || !radial) return false;
  map_id_ = doc["map"].GetString();
  for (auto it = doc["cameras"].MemberBegin(); it != doc["cameras"].MemberEnd(); ++it) {
    if (!it->value.IsObject() || !it->value.HasMember("eye") ||
        !deck::MeshBatch::Vector(it->value["eye"], 3) || !it->value.HasMember("focus") ||
        !deck::MeshBatch::Vector(it->value["focus"], 3))
      return false;
    poses_[it->name.GetString()] = {V(it->value["eye"]), V(it->value["focus"])};
  }
  const auto size = Director::getInstance()->getWinSize();
  const float half = .5f * CC_DEGREES_TO_RADIANS(doc["fov_horizontal"].GetFloat());
  const float fov = CC_RADIANS_TO_DEGREES(2 * std::atan(std::tan(half) * size.height / size.width));
  camera_ = Camera::createPerspective(fov, size.width / size.height, .15f, 720.f);
  screen_ = Camera::createOrthographic(size.width, size.height, -1024, 1024);
  if (!camera_ || !screen_) return false;
  camera_->setCameraFlag(CameraFlag::USER1);
  camera_->setDepth(-5);
  camera_->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
  screen_->setCameraFlag(CameraFlag::USER3);
  screen_->setDepth(-4);
  screen_->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
  addChild(camera_);
  addChild(screen_);
  addChild(post_, -10);
  post_->setCameraMask(kScreen, true);
  cue_ = DrawNode::create();
  cue_->setCameraMask(kScreen);
  addChild(cue_, 5);

  auto texture = [&](const std::string& name) {
    return cache->addImage(std::string(kPath) + "textures/" + name + ".png");
  };
  for (const auto& l : doc["lamps"].GetArray()) {
    if (!deck::MeshBatch::Vector(l, 6) || !l[5].IsInt()) return false;
    Lamp lamp{V(l), l[3].GetFloat(), l[4].GetFloat(), l[5].GetInt() != 0};
    lamp.halo = WorldSprite::Create(radial, false);
    if (!lamp.halo) return false;
    lamp.halo->setColor(Color3B(255, 130, 46));
    lamp.halo->setBlendFunc(BlendFunc::ADDITIVE);
    lamp.halo->setScale((lamp.window ? 1.7f : 3.65f) / radial->getContentSize().width);
    lamp.halo->setPosition3D(lamp.position + Vec3(0, .03f, .14f));
    addChild(lamp.halo);
    if (!lamp.window) {
      lamp.ember = WorldSprite::Create(texture("ember"), false);
      if (!lamp.ember) return false;
      lamp.ember->setScale(1.f / 16);
      lamp.ember->setBlendFunc(BlendFunc::ADDITIVE);
      addChild(lamp.ember);
    }
    lamps_.push_back(lamp);
  }
  for (const auto& b : doc["batches"].GetArray()) {
    deck::MeshBatch batch;
    if (!deck::MeshBatch::Textured(b) || data.getSize() <= 0 ||
        !deck::MeshBatch::Read(b, data.getBytes(), size_t(data.getSize()), batch))
      return false;
    const auto [offset, n, count] = batch;
    const std::string key = b["texture"].GetString(), tag = b["tag"].GetString();
    const Vec3 origin = V(b["origin"]), center = V(b["center"]);
    auto* albedo = texture(key);
    if (!albedo) return false;
    SetPixelSampler(albedo, b["repeat"].GetBool());
    const bool window = key.size() == 6 && key.substr(0, 5) == "house";
    auto* mask = window ? texture("house_glow" + key.substr(5)) : albedo;
    if (!mask) return false;
    auto* state = new backend::ProgramState(program);
    state->autorelease();
    auto* node = TownMesh::Create(data.getBytes() + offset, size_t(n), size_t(count), state, albedo);
    if (!node) return false;
    state->setTexture(state->getUniformLocation("u_windows"), 1, mask->getBackendTexture());
    state->setTexture(state->getUniformLocation("u_contact"), 2, contact->getBackendTexture());
    Uniform(state, "u_origin", origin);
    Uniform(state, "u_repeat", b["repeat"].GetBool() ? 1.f : 0.f);
    Uniform(state, "u_surface", Vec4(key == "river", key == "fire_strip", window,
        key == "sky" || key == "snowline" || key == "foothill" || key == "traveler"));
    Uniform(state, "u_time", time_);
    std::vector<size_t> order(lamps_.size());
    std::iota(order.begin(), order.end(), 0);
    const size_t total = std::min<size_t>(order.size(), 3);
    std::partial_sort(order.begin(), order.begin()+total, order.end(), [&](size_t a, size_t d) {
      return center.distanceSquared(lamps_[a].position) < center.distanceSquared(lamps_[d].position);
    });
    static const char* slots[] = {"u_lamp0", "u_lamp1", "u_lamp2"};
    for (size_t j = 0; j < total; ++j) {
      const auto& l = lamps_[order[j]];
      Uniform(state, slots[j], Vec4(l.position.x, l.position.y, l.position.z, l.power / 92.f));
    }
    // Only water, flames and surfaces reached by a warm practical need a changing uniform.
    if (key == "river" || key == "fire_strip" ||
        (total && center.distanceSquared(lamps_[order[0]].position) < 400.f))
      clocks_.push_back({state, state->getUniformLocation("u_time")});
    node->setPosition3D(origin);
    addChild(node);
    if (tag == "party") party_ = node;
    else if (tag == "sails") sails_ = node;
    else if (tag == "waterwheel") wheel_ = node;
    else if (tag.find("block:") == 0) blockers_[tag.substr(6)] = node;
  }
  shadow_ = WorldSprite::Create(radial, false);
  if (!shadow_) return false;
  shadow_->setColor(Color3B::BLACK);
  shadow_->setOpacity(153);
  shadow_->setScaleX(1.25f / radial->getContentSize().width);
  shadow_->setScaleY(.64f / radial->getContentSize().height);
  shadow_->setRotation3D({-90, 0, 0});
  addChild(shadow_);
  return party_ && wheel_ && sails_ && poses_.count("overview");
}

bool TownStage::Supports(const ex::ChapterMapConfig& map) const {
  return map.id == map_id_ && map.nodes.size() + 1 == poses_.size() &&
         std::all_of(map.nodes.begin(), map.nodes.end(), [&](const auto& n) { return poses_.count(n.key); });
}

void TownStage::SetPose(const Pose& pose) {
  camera_->setPosition3D(pose.eye);
  camera_->lookAt(pose.focus, Vec3::UNIT_Y);
}

void TownStage::SetParty(Vec3 p, bool visible) {
  party_->setPosition3D(p);
  party_->setVisible(visible);
  shadow_->setPosition3D(p + Vec3(0, .012f, 0));
  shadow_->setVisible(visible);
}

void TownStage::Show(const ex::ExplorationEngine& map, int site, bool show_party) {
  const auto& config = map.config();
  post_->SetOvertime(map.overtime_steps(), !isVisible());
  setVisible(true);
  camera_->setVisible(true);
  screen_->setVisible(true);
  SetPose(poses_.at(site < 0 ? "overview" : config.nodes.at(site).key));
  SetParty(V(config.nodes.at(map.current()).Anchor()), show_party && (site < 0 || site == map.current()));
  for (size_t i = 0; i < config.edges.size(); ++i) {
    const auto it = blockers_.find(config.edges[i].roadblock_prop_id);
    if (it != blockers_.end()) it->second->setVisible(map.blocked()[i]);
  }
}

void TownStage::Hide() {
  setVisible(false);
  camera_->setVisible(false);
  screen_->setVisible(false);
}
Vec2 TownStage::Point(const ex::ChapterMapConfig& map, int site, int target) const {
  if (site < 0) return camera_->projectGL(V(map.nodes.at(target).Anchor()));
  const Road road(map.Road(site, target));
  Vec2 p = camera_->projectGL(road.At(std::min(road.length() * .74f, 7.1f)) + Vec3(0, .22f, 0));
  p.x = std::clamp(p.x, 18.f, 622.f);
  p.y = std::clamp(p.y, 55.f, 292.f);
  return p;
}
Vec2 TownStage::Roadblock(const ex::MapEdge& e) const { return camera_->projectGL(V(e.roadblock_position)); }

void TownStage::Travel(const ex::ExplorationEngine& map, const std::vector<ex::MapEvent>& events,
                       bool fast, bool close, const std::function<void(int)>& alert,
                       std::function<void()> arrived) {
  const auto& cfg = map.config();
  const bool cinematic = std::any_of(events.begin(), events.end(), [](const auto& e) {
    return std::holds_alternative<ex::BossRoarCutsceneEvent>(e) ||
           std::holds_alternative<ex::BossChaseInterceptEvent>(e);
  });
  const float speed = fast ? 2.25f : 1.f;
  Vector<FiniteTimeAction*> steps;
  const Pose overview = poses_.at("overview");
  if (cinematic || !close) SetPose(overview);
  for (const auto& e : events) {
    if (const auto* move = std::get_if<ex::PlayerMovedEvent>(&e)) {
      const Road road(cfg.Road(move->from, move->to));
      const Pose a = poses_.at(cfg.nodes[move->from].key), b = poses_.at(cfg.nodes[move->to].key);
      const bool track = close && !cinematic;
      if (track) SetPose(a);
      SetParty(road.At(0), true);
      steps.pushBack(ActionFloat::create(std::clamp(road.length() * .065f, .75f, 1.65f) / speed, 0, 1,
          [this, road, a, b, track](float progress) {
        const float t = Smooth(progress);
        const Vec3 foot = road.At(t * road.length());
        SetParty(foot + Vec3(0, .038f * std::abs(std::sin(progress * 24.f)), 0), true);
        if (track) {
          const Vec3 curvature = foot - Mix(road.At(0), road.At(road.length()), t);
          SetPose({Mix(a.eye, b.eye, t) + curvature, Mix(a.focus, b.focus, t) + curvature});
        } else {
          cue_->clear();
          cue_->drawDot(camera_->projectGL(foot), 3.5f, Color4F(.39f,.93f,.84f,1));
        }
      }));
    } else if (const auto* tier = std::get_if<ex::OvertimeTierChangedEvent>(&e)) {
      const int level = static_cast<int>(tier->tier);
      steps.pushBack(CallFunc::create([this, level, alert] { post_->SetOvertime(level); alert(level); }));
      steps.pushBack(DelayTime::create(.35f / speed));
    } else if (const auto* roar = std::get_if<ex::BossRoarCutsceneEvent>(&e)) {
      const auto p = V(cfg.nodes[roar->boss_node_id].Anchor());
      steps.pushBack(ActionFloat::create(1.65f / speed, 0, 1, [this, p](float t) {
        cue_->clear();
        cue_->drawCircle(camera_->projectGL(p), 4.f + 350.f*t, 0, 80, false, Color4F(1,.39f,.15f,1-t));
      }));
    } else if (const auto* chase = std::get_if<ex::BossChaseInterceptEvent>(&e)) {
      for (size_t i = 1; i < chase->boss_path_nodes.size(); ++i) {
        const Road road(cfg.Road(chase->boss_path_nodes[i-1], chase->boss_path_nodes[i]));
        steps.pushBack(ActionFloat::create(.26f / speed, 0, 1, [this, road](float t) {
          cue_->clear();
          cue_->drawDot(camera_->projectGL(road.At(road.length()*t)), 4.f, Color4F(1,.28f,.14f,1));
        }));
      }
    }
  }
  steps.pushBack(CallFunc::create([this, done=std::move(arrived)] { cue_->clear(); done(); }));
  runAction(Sequence::create(steps));
}

void TownStage::update(float dt) {
  if (!isVisible()) return;
  time_ = std::fmod(time_ + dt, 3600.f);
  for (const auto& c : clocks_) c.state->setUniform(c.time, &time_, sizeof(time_));
  wheel_->setRotation(360.f * time_ * 24.f / 172.f);
  sails_->setRotation(-10.3f + 360.f * time_ * 24.f / 320.f);
  for (const auto& l : lamps_) {
    const float t = time_ + l.phase;
    l.halo->setOpacity(static_cast<uint8_t>((l.window ? 41.f : 69.f) + 10.f*std::sin(t*6.4f)));
    if (l.ember) {
      const float rise = std::fmod(t*.79f, 1.f);
      l.ember->setPosition3D(l.position + Vec3(.20f*std::sin(t*4.1f),rise*.97f,.08f));
      l.ember->setOpacity(static_cast<uint8_t>(215*(1-rise)));
    }
  }
}

void TownStage::visit(Renderer* renderer, const Mat4& parent, uint32_t flags) {
  if (!isVisible()) return;
  auto* visiting = Camera::getVisitingCamera();
  if (visiting == camera_) {
    post_->Resize(Director::getInstance()->getWinSize(), Camera::getDefaultViewport());
    post_->setCameraMask(kScreen, true);
    post_->BeginWorld(renderer);
    Node::visit(renderer, parent, flags);
    post_->EndWorld(renderer);
  } else if (visiting == screen_) {
    Node::visit(renderer, parent, flags);
  }
}
}  // namespace arena::hd2d
