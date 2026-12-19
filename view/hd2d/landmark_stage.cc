#include "view/hd2d/landmark_stage.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "2d/CCCameraBackgroundBrush.h"
#include "json/document.h"
#include "view/hd2d/block_stage.h"
#include "view/hd2d/render_support.h"
#include "view/hd2d/town_stage.h"
#include "view/zipline_presentation.h"

namespace arena::hd2d {
namespace {
using namespace cocos2d;
namespace ex = exploration;
constexpr auto kMask = static_cast<unsigned short>(CameraFlag::USER3);
constexpr float kTau = 6.2831853f;
constexpr char kFolder[] = "hd2d/locations/";

std::string Path(const std::string& key, bool mask) {
  return kFolder + key + (mask ? "_fx.png" : ".png");
}
bool ReadPoint(const rapidjson::Value& pair, Vec2* point) {
  if (!pair.IsArray() || pair.Size() != 2 || !pair[0].IsNumber() || !pair[1].IsNumber())
    return false;
  *point = {pair[0].GetFloat(), pair[1].GetFloat()};
  return point->x >= 0 && point->x <= 1 && point->y >= 0 && point->y <= 1;
}
}  // namespace
using namespace cocos2d;

LandmarkStage* LandmarkStage::Attach(Scene* scene) {
  auto* stage = new LandmarkStage();
  if (!stage->init()) {
    stage->release();
    return nullptr;
  }
  stage->autorelease();
  // An unavailable legacy layout must not disable the current campaign.
  stage->Load();
  stage->camera_ = Camera::createOrthographic(640, 360, -1024, 1024);
  stage->camera_->setCameraFlag(CameraFlag::USER3);
  stage->camera_->setDepth(-3);
  stage->camera_->setBackgroundBrush(
      CameraBackgroundBrush::createColorBrush(Color4F(.048f, .075f, .102f, 1.f), 1));
  stage->addChild(stage->camera_);
  stage->trail_ = DrawNode::create();
  stage->trail_->setCameraMask(kMask);
  stage->addChild(stage->trail_, 1);
  scene->addChild(stage, -3);
  stage->blocks_ = BlockStage::Attach(scene);
  stage->town_ = TownStage::Attach(scene);
  stage->Hide();
  stage->scheduleUpdate();
  return stage;
}
bool LandmarkStage::Load() {
  const auto raw =
      FileUtils::getInstance()->getStringFromFile(std::string(kFolder) + "landmarks.json");
  rapidjson::Document doc;
  doc.Parse(raw.c_str());
  if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("map") || !doc["map"].IsString() ||
      !doc.HasMember("sites") || !doc["sites"].IsObject())
    return false;
  map_id_ = doc["map"].GetString();
  const auto& sites = doc["sites"];
  for (auto s = sites.MemberBegin(); s != sites.MemberEnd(); ++s) {
    const auto& site = s->value;
    auto& out = locations_[s->name.GetString()];
    if (!site.IsObject() || !site.HasMember("pin") || !ReadPoint(site["pin"], &out.pin) ||
        !site.HasMember("exits") || !site["exits"].IsObject())
      return false;
    const auto& exits = site["exits"];
    if (!site.HasMember("floor") || !site["floor"].IsArray() || site["floor"].Size() != 2 ||
        !ReadPoint(site["floor"][0], &out.ally_floor) ||
        !ReadPoint(site["floor"][1], &out.enemy_floor))
      return false;
    for (auto e = exits.MemberBegin(); e != exits.MemberEnd(); ++e) {
      if (!ReadPoint(e->value, &out.exits[e->name.GetString()])) return false;
    }
  }
  program_ = LoadProgram("landmark_waterlight");
  if (program_) program_->retain();
  return program_ != nullptr;
}
LandmarkStage::~LandmarkStage() { CC_SAFE_RELEASE(program_); }
bool LandmarkStage::Supports(const ex::ChapterMapConfig& map) const {
  if (blocks_ && blocks_->Supports(map)) return true;
  if (town_ && town_->Supports(map)) return true;
  if (!program_ || map.id != map_id_) return false;
  for (const auto& n : map.nodes)
    if (!locations_.count(n.key)) return false;
  for (const auto& e : map.edges) {
    const auto& a = map.nodes[e.from].key;
    const auto& b = map.nodes[e.to].key;
    if (!locations_.at(a).exits.count(b) || (!e.directed && !locations_.at(b).exits.count(a)))
      return false;
  }
  return true;
}
void LandmarkStage::ReleaseLocation(const std::string& key) {
  if (key.empty() || key == "overview") return;
  auto* cache = Director::getInstance()->getTextureCache();
  cache->removeTextureForKey(Path(key, false));
  cache->removeTextureForKey(Path(key, true));
}
void LandmarkStage::SetArt(const std::string& key) {
  if (key == art_) return;
  auto* cache = Director::getInstance()->getTextureCache();
  auto* plate = cache->addImage(Path(key, false));
  auto* mask = cache->addImage(Path(key, true));
  CCASSERT(plate && mask, "Missing location painting or material map");
  if (!plate || !mask) return;
  SetPixelSampler(plate);
  mask->setAntiAliasTexParameters();
  auto* next = Sprite::createWithTexture(plate);
  auto* state = new backend::ProgramState(program_);
  next->setProgramState(state);
  state->release();
  next->setCameraMask(kMask);
  next->setBlendFunc(BlendFunc::DISABLE);
  const Size size = next->getContentSize();
  const Rect bounds = key == "overview" ? Rect(0, 0, 535, 360) : Rect(0, 0, 640, 360);
  const float scale = std::min(bounds.size.width / size.width, bounds.size.height / size.height);
  next->setScale(scale);
  next->setPosition(bounds.getMidX(), bounds.getMidY());
  frame_ = next->getBoundingBox();
  const Vec2 pixel(1.f / plate->getPixelsWide(), 1.f / plate->getPixelsHigh());
  state->setTexture(state->getUniformLocation("u_material"), 1, mask->getBackendTexture());
  state->setUniform(state->getUniformLocation("u_pixel"), &pixel, sizeof(pixel));
  time_uniform_ = state->getUniformLocation("u_seconds");
  grade_uniform_ = state->getUniformLocation("u_grade");
  state->setUniform(time_uniform_, &clock_, sizeof(clock_));
  state->setUniform(grade_uniform_, &grade_, sizeof(grade_));
  addChild(next);
  if (surface_) removeChild(surface_);
  surface_ = next;
  ReleaseLocation(art_);
  art_ = key;
}
void LandmarkStage::Show(const ex::ExplorationEngine& map, int site, bool show_party) {
  if (blocks_ && blocks_->Supports(map.config())) {
    if (town_) town_->Hide();
    setVisible(false);
    camera_->setVisible(false);
    blocks_->Show(map, site, show_party);
    return;
  }
  if (blocks_) blocks_->Hide();
  if (town_ && town_->Supports(map.config())) {
    setVisible(false);
    camera_->setVisible(false);
    town_->Show(map, site, show_party);
    return;
  }
  if (town_) town_->Hide();
  target_grade_ = static_cast<float>(std::min(2, map.overtime_steps()));
  if (!isVisible()) grade_ = target_grade_;
  SetArt(site < 0 ? "overview" : map.config().nodes.at(site).key);
  setVisible(true);
  camera_->setVisible(true);
}
Rect LandmarkStage::BattleArea(const ex::ExplorationEngine& map) const {
  if ((blocks_ && blocks_->Supports(map.config())) || (town_ && town_->Supports(map.config())))
    return {35, 48, 565, 185};
  const auto& art = locations_.at(map.config().nodes.at(map.current()).key);
  // World3D::Arrange places a solo ally/foe at (.24,.33) and (.72,.54) of its arena.
  // Align those feet to two pieces of walkable ground in this particular painting.
  const float width = (art.enemy_floor.x - art.ally_floor.x) * frame_.size.width / .48f;
  const float height = (art.ally_floor.y - art.enemy_floor.y) * frame_.size.height / .21f;
  return {frame_.getMinX() + art.ally_floor.x * frame_.size.width - .24f * width,
          frame_.getMaxY() - art.ally_floor.y * frame_.size.height - .33f * height, width, height};
}
void LandmarkStage::Hide() {
  if (blocks_) blocks_->Hide();
  if (town_) town_->Hide();
  setVisible(false);
  camera_->setVisible(false);
}
Vec2 LandmarkStage::Point(const ex::ChapterMapConfig& map, int site, int target) const {
  if (blocks_ && blocks_->Supports(map)) return blocks_->Point(map, site, target);
  if (town_ && town_->Supports(map)) return town_->Point(map, site, target);
  const auto& key = map.nodes.at(target).key;
  const Vec2 p =
      site < 0 ? locations_.at(key).pin : locations_.at(map.nodes.at(site).key).exits.at(key);
  return {frame_.getMinX() + p.x * frame_.size.width, frame_.getMaxY() - p.y * frame_.size.height};
}
Vec2 LandmarkStage::Roadblock(const ex::ChapterMapConfig& map, const ex::MapEdge& edge) const {
  if (blocks_ && blocks_->Supports(map)) return blocks_->Roadblock(edge);
  if (town_ && town_->Supports(map)) return town_->Roadblock(edge);
  return Point(map, -1, edge.from).lerp(Point(map, -1, edge.to), .5f);
}
int LandmarkStage::Pick(const ex::ChapterMapConfig& map, int site, Vec2 point) const {
  const bool spatial = (blocks_ && blocks_->Supports(map)) || (town_ && town_->Supports(map));
  const Rect bounds = spatial ? Rect(0, 0, site < 0 ? 535 : 640, 360) : frame_;
  if (!bounds.containsPoint(point)) return -1;
  // Compare distances in a local ellipse so neighboring town buildings stay independently pickable.
  float closest = 1.f;
  int result = -1;
  for (int i = 0; i < static_cast<int>(map.nodes.size()); ++i) {
    if (site >= 0 && map.FindEdge(site, i) < 0) continue;
    const auto delta = point - Point(map, site, i);
    const float x = delta.x / (site < 0 ? 13.f : 32.f);
    const float y = delta.y / (site < 0 ? 11.f : 25.f);
    const float d = x * x + y * y;
    if (d < closest) {
      closest = d;
      result = i;
    }
  }
  return result;
}
void LandmarkStage::update(float dt) {
  // All animation is cosmetic. No gameplay clock or RNG is sampled.
  clock_ = std::fmod(clock_ + dt, 3600.f);
  if (!isVisible() || !surface_) return;
  grade_ += (target_grade_ - grade_) * (1.f - std::exp(-4.f * dt));
  auto* state = surface_->getProgramState();
  state->setUniform(time_uniform_, &clock_, sizeof(clock_));
  state->setUniform(grade_uniform_, &grade_, sizeof(grade_));
}
void LandmarkStage::Travel(const ex::ExplorationEngine& map,
                           const std::vector<ex::MapEvent>& events, bool fast, bool from_closeup,
                           const std::function<void(int)>& alert, std::function<void()> arrived) {
  if (blocks_ && blocks_->Supports(map.config())) {
    blocks_->Travel(map, events, fast, from_closeup, alert, std::move(arrived));
    return;
  }
  if (town_ && town_->Supports(map.config())) {
    town_->Travel(map, events, fast, from_closeup, alert, std::move(arrived));
    return;
  }
  const float speed = fast ? 2.25f : 1.f;
  Vector<FiniteTimeAction*> steps;
  const auto& config = map.config();
  // Use the same illustration for the actual walked edge, the roar and the boss's authoritative
  // path.
  const float old_grade = target_grade_;
  const bool chase_camera = std::any_of(events.begin(), events.end(), [](const auto& e) {
    return std::holds_alternative<ex::BossRoarCutsceneEvent>(e) ||
           std::holds_alternative<ex::BossChaseInterceptEvent>(e);
  });
  const bool inside = from_closeup && !chase_camera;
  Show(map, inside ? map.current() : -1);
  target_grade_ = old_grade;
  auto walk = [&](const std::vector<int>& ids, bool boss) {
    if (ids.empty()) return;
    const auto color = boss ? Color4F(1, .30f, .12f, 1) : Color4F(.38f, .95f, .87f, 1);
    for (size_t i = 1; i < ids.size(); ++i) {
      const Vec2 a = Point(config, -1, ids[i - 1]), b = Point(config, -1, ids[i]);
      steps.pushBack(
          ActionFloat::create((boss ? .25f : .42f) / speed, 0, 1, [this, a, b, color](float t) {
            trail_->clear();
            const auto p = a.lerp(b, t);
            trail_->drawSegment(a, p, 1.1f, color);
            trail_->drawDot(p, 3.3f, color);
          }));
    }
  };
  for (const auto& event : events) {
    if (const auto* move = std::get_if<ex::PlayerMovedEvent>(&event)) {
      if (move->traversal == ex::EdgeTraversal::kZipline && !inside) {
        const auto a = Point(config, -1, move->from), b = Point(config, -1, move->to);
        steps.pushBack(ActionFloat::create(ex::presentation::kZiplineSeconds / speed, 0, 1,
                                           [this, a, b](float t) {
          trail_->clear();
          const auto p = a.lerp(b, t * t * (3 - 2 * t));
          trail_->drawSegment(a, b, 1.f, {.39f, .76f, .94f, .75f});
          trail_->drawDot(p, 3.6f, {.70f, .99f, 1, 1});
        }));
      } else if (inside) {
        steps.pushBack(ActionFloat::create(.32f / speed, 0, 1, [this](float t) {
          trail_->clear();
          trail_->drawSolidRect({0, 0}, {640, 360}, Color4F(.04f, .06f, .09f, .65f * (1 - t)));
        }));
      } else {
        walk({move->from, move->to}, false);
      }
    } else if (const auto* change = std::get_if<ex::OvertimeTierChangedEvent>(&event)) {
      const int level = static_cast<int>(change->tier);
      steps.pushBack(CallFunc::create([this, level, alert] {
        target_grade_ = static_cast<float>(std::min(2, level));
        alert(level);
      }));
      steps.pushBack(DelayTime::create(.38f / speed));
    } else if (const auto* roar = std::get_if<ex::BossRoarCutsceneEvent>(&event)) {
      const auto p = Point(config, -1, roar->boss_node_id);
      steps.pushBack(ActionFloat::create(1.65f / speed, 0, 1, [this, p](float t) {
        trail_->clear();
        for (float d : {0.f, .19f}) {
          if (t <= d) continue;
          trail_->drawCircle(p, 5 + 360 * (t - d), kTau, 96, false, Color4F(1, .47f, .19f, 1 - t));
        }
      }));
    } else if (const auto* intercept = std::get_if<ex::BossChaseInterceptEvent>(&event)) {
      walk(intercept->boss_path_nodes, true);
    }
  }
  steps.pushBack(CallFunc::create([this, done = std::move(arrived)] {
    trail_->clear();
    done();
  }));
  runAction(Sequence::create(steps));
}
}  // namespace arena::hd2d
