#include "view/hd2d/hd2d_scene_base.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "2d/CCCameraBackgroundBrush.h"
#include "view/ui.h"

namespace arena::hd2d {
using cocos2d::Camera;
using cocos2d::CameraBackgroundBrush;
using cocos2d::CameraFlag;
using cocos2d::Color4F;
using cocos2d::DelayTime;
using cocos2d::Director;
using cocos2d::DrawNode;
using cocos2d::Hide;
using cocos2d::Mat4;
using cocos2d::Node;
using cocos2d::Ray;
using cocos2d::Rect;
using cocos2d::Renderer;
using cocos2d::Scene;
using cocos2d::Sequence;
using cocos2d::Size;
using cocos2d::Texture2D;
using cocos2d::Vec2;
using cocos2d::Vec3;
using cocos2d::Vec4;
namespace {
Node* Layer(Node* parent, int z = 0) {
  auto* layer = Node::create();
  parent->addChild(layer, z);
  return layer;
}

void DrawVitals(Node* layer, const Vitals& v) {
  layer->removeAllChildren();
  auto* pen = DrawNode::create();
  layer->addChild(pen);
  ui::HealthBar(layer, pen, 0, 0, 48, v.hp, v.max_hp);
  std::string status;
  if (v.block > 0) status += "盾 " + std::to_string(v.block);
  if (v.poison > 0) status += "  毒 " + std::to_string(v.poison);
  ui::Text(layer, status, 0, -7, 9, 0xccecae, ui::Align::kCenter);
  if (v.intent == IntentIcon::kNone) return;
  const auto ink = Color4F(Ink(v.intent == IntentIcon::kAttack ? 0xffb492 : 0x94d7ff));
  ui::Panel(pen, -21, 14, 42, 13, 0x212933, 0x68717a);
  if (v.intent == IntentIcon::kAttack) {
    pen->drawSegment({-15, 17}, {-8, 24}, 1.1f, ink);
    pen->drawSegment({-16, 21}, {-12, 17}, .8f, ink);
  } else if (v.intent == IntentIcon::kBlock) {
    const Vec2 shield[] = {{-16, 24}, {-8, 24}, {-9, 19}, {-12, 16}, {-15, 19}};
    pen->drawSolidPoly(shield, 5, ink);
  } else {
    const Vec2 gem[] = {{-12, 25}, {-8, 20}, {-12, 16}, {-16, 20}};
    pen->drawSolidPoly(gem, 4, ink);
  }
  std::string value = std::to_string(v.intent_value);
  if (v.hits > 1) value += "×" + std::to_string(v.hits);
  ui::Text(layer, value, 5, 21, 9, 0xffefd0, ui::Align::kCenter);
}

void DrawHand(Node* layer, const BattleSnapshot& snapshot) {
  layer->removeAllChildren();
  auto* pen = DrawNode::create();
  layer->addChild(pen);
  Medallion(pen, 22, 26, 15, 0x4885a8);
  ui::Text(layer, std::to_string(snapshot.energy) + "/" + std::to_string(snapshot.max_energy), 22,
           26, 10, 0xffffff, ui::Align::kCenter);
  const float width = Director::getInstance()->getWinSize().width;
  const float spacing = std::min(67.f, (width - 95.f) / std::max<size_t>(1, snapshot.hand.size()));
  for (size_t i = 0; i < snapshot.hand.size(); ++i) {
    const int x = static_cast<int>(48.f + i * spacing);
    ui::Panel(pen, x, 5, 59, 36, 0x253448, 0xad9066);
    ui::Text(layer, snapshot.hand[i].name, x + 30, 20, 10, 0xffecd1, ui::Align::kCenter);
    ui::Text(layer, std::to_string(snapshot.hand[i].cost), x + 4, 34, 8, 0xb2eaff);
  }
}
}  // namespace

HD2DSceneBase* HD2DSceneBase::Create() {
  auto* scene = new HD2DSceneBase();
  if (!scene->init()) {
    scene->release();
    return nullptr;
  }
  scene->autorelease();
  return scene;
}

bool HD2DSceneBase::init() {
  if (!Scene::init()) return false;
  auto* director = Director::getInstance();
  if (director->getProjection() != Director::Projection::_2D)
    director->setProjection(Director::Projection::_2D);
  getDefaultCamera()->setDepth(0);
  world_ = Layer(this);
  world_->setCameraMask(kWorldMask);
  sky_ = cocos2d::AmbientLight::create({142, 153, 177});
  sun_ = cocos2d::DirectionLight::create({.42f, -.85f, -.30f}, {136, 124, 111});
  if (!sky_ || !sun_) return false;
  sky_->setLightFlag(kStageLight);
  sun_->setLightFlag(kStageLight);
  AddWorldNode(sky_);
  AddWorldNode(sun_);
  standee_program_ = LoadProgram("hd2d_standee");
  radial_ = MakeRadialTexture();
  post_ = HD2DPostProcessPass::Create();
  if (!post_ || !standee_program_ || !radial_) return false;
  addChild(post_, -100);
  hud_ = Layer(this, 100);
  hand_ = Layer(hud_);
  map_hud_ = Layer(hud_);
  log_ = Layer(hud_);
  roar_ = Layer(hud_, 2);
  RefreshViewport();
  scheduleUpdate();
  return camera_ != nullptr;
}

void HD2DSceneBase::RefreshViewport() {
  const Size design = Director::getInstance()->getWinSize();
  if (design.width <= 0 || design.height <= 0) return;
  post_->Resize(design, Camera::getDefaultViewport());
  const float aspect = design.width / design.height;
  if (std::abs(aspect - aspect_) > .0001f) {
    auto* next = Camera::createPerspective(36.f, aspect, .15f, 900.f);
    if (!next) return;
    next->setCameraFlag(CameraFlag::USER1);
    next->setCameraMask(kWorldMask);
    next->setDepth(-1);
    next->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
    if (camera_) removeChild(camera_);
    addChild(next);
    camera_ = next;
    aspect_ = aspect;
    SetView(focus_, distance_, pitch_);
  }
  map_hud_->setPosition(10, design.height - 16);
  log_->setPosition(design.width - 8, design.height - 13);
  roar_->setPosition(design.width * .5f, design.height * .76f);
}

void HD2DSceneBase::SetView(Vec3 focus, float distance, float pitch_degrees) {
  focus_ = focus;
  distance_ = std::max(.5f, distance);
  pitch_ = std::clamp(pitch_degrees, 30.f, 45.f);
  const float radians = CC_DEGREES_TO_RADIANS(pitch_);
  camera_->setPosition3D(focus + Vec3(0, std::sin(radians), std::cos(radians)) * distance_);
  camera_->lookAt(focus, Vec3::UNIT_Y);
}

void HD2DSceneBase::SetStageLight(cocos2d::Color3B sky, cocos2d::Color3B sun) {
  sky_->setColor(sky);
  sun_->setColor(sun);
}

void HD2DSceneBase::visit(Renderer* renderer, const Mat4& parent, uint32_t flags) {
  if (camera_ && Camera::getVisitingCamera() == camera_) {
    post_->BeginWorld(renderer);
    Scene::visit(renderer, parent, flags);
    post_->EndWorld(renderer);
  } else {
    if (Camera::getVisitingCamera() == getDefaultCamera()) UpdateHeads();
    Scene::visit(renderer, parent, flags);
  }
}

void HD2DSceneBase::AddWorldNode(Node* node) {
  if (!node) return;
  node->setCameraMask(kWorldMask, true);
  world_->addChild(node);
}

bool HD2DSceneBase::AddTerrain(const TerrainPatch& patch, Texture2D* tile, float units_per_tile) {
  auto* mesh = MakeTerrain(patch, tile, units_per_tile);
  if (!mesh) return false;
  AddWorldNode(mesh);
  terrain_.push_back(patch);
  return true;
}

const TerrainPatch* HD2DSceneBase::GroundAt(Vec3 foot) const {
  const TerrainPatch* surface = nullptr;
  float height = std::numeric_limits<float>::lowest();
  for (const auto& patch : terrain_) {
    if (!patch.xz.containsPoint({foot.x, foot.z})) continue;
    const float y = patch.Surface(foot.x, foot.z).y;
    if (y > height) {
      height = y;
      surface = &patch;
    }
  }
  return surface;
}

void HD2DSceneBase::Plant(PixelStandeeNode* piece, Vec3 foot) const {
  if (const auto* surface = GroundAt(foot))
    piece->SetGround(surface->Surface(foot.x, foot.z), surface->Normal());
  else
    piece->SetGround(foot);
}

void HD2DSceneBase::Install(PickKind kind, int id, PixelStandeeNode* piece) {
  auto& previous = pieces_[{kind, id}];
  if (previous) world_->removeChild(previous);
  AddWorldNode(piece);
  previous = piece;
}

PixelStandeeNode* HD2DSceneBase::AddPiece(PickKind kind, int id, const StandeeArt& art, Vec3 foot) {
  auto* piece = PixelStandeeNode::Create(art, standee_program_, radial_);
  if (piece) {
    Plant(piece, foot);
    Install(kind, id, piece);
  }
  return piece;
}

PixelStandeeNode* HD2DSceneBase::Piece(PickKind kind, int id) const {
  const auto it = pieces_.find({kind, id});
  return it != pieces_.end() ? it->second : nullptr;
}

Vec3 HD2DSceneBase::BattleSlot(bool ally, int slot, int count) {
  if (ally) return {slot == 0 ? -2.15f : -3.65f, 0, count == 1 ? 0.f : (slot == 0 ? .48f : -.80f)};
  const float lane = slot - (std::max(1, count) - 1) * .5f;
  return {2.55f + lane * 1.48f, 0, lane * 1.35f};
}

bool HD2DSceneBase::BuildMap(
    const exploration::ChapterMapConfig& config,
    const std::function<StandeeArt(const exploration::MapNode&)>& node_art,
    const std::function<StandeeArt(const exploration::MapEdge&)>& block_art, Texture2D* road_tile,
    float road_width) {
  auto* roads = Node::create();
  std::map<std::pair<PickKind, int>, PixelStandeeNode*> pending;
  auto stage = [&](PickKind kind, int id, const StandeeArt& art, exploration::Vec3 p) {
    auto* piece = PixelStandeeNode::Create(art, standee_program_, radial_);
    if (!piece) return false;
    Plant(piece, {p.x, p.y, p.z});
    piece->setVisible(kind != PickKind::kRoadblock);
    pending[{kind, id}] = piece;
    return true;
  };
  for (size_t i = 0; i < config.nodes.size(); ++i) {
    const auto& node = config.nodes[i];
    if (!stage(PickKind::kMapNode, static_cast<int>(i), node_art(node), node.Anchor()))
      return false;
  }
  for (size_t i = 0; i < config.edges.size(); ++i) {
    const auto& edge = config.edges[i];
    if (road_tile) {
      std::vector<Vec3> points;
      for (const auto p : config.Road(edge.from, edge.to)) {
        Vec3 foot(p.x, p.y, p.z);
        if (const auto* surface = GroundAt(foot)) foot = surface->Surface(p.x, p.z);
        points.push_back(foot);
      }
      auto* road = MakeRoad(points, road_tile, road_width);
      if (!road) return false;
      roads->addChild(road);
    }
    if (edge.breakable &&
        !stage(PickKind::kRoadblock, static_cast<int>(i), block_art(edge), edge.roadblock_position))
      return false;
  }
  for (auto it = pieces_.begin(); it != pieces_.end();) {
    if (it->first.first == PickKind::kActor) {
      ++it;
      continue;
    }
    world_->removeChild(it->second);
    it = pieces_.erase(it);
  }
  for (const auto& [key, piece] : pending) Install(key.first, key.second, piece);
  if (roads_) world_->removeChild(roads_);
  AddWorldNode(roads);
  roads_ = roads;
  have_map_snapshot_ = false;
  return true;
}

std::optional<PickHit> HD2DSceneBase::Pick(Vec2 point, PickKind kind) const {
  const Size size = Director::getInstance()->getWinSize();
  if (!Rect(0, 0, size.width, size.height).containsPoint(point)) return std::nullopt;
  const Vec3 near_point = camera_->unprojectGL({point.x, point.y, 0});
  const Vec3 span = camera_->unprojectGL({point.x, point.y, 1}) - near_point;
  const Ray ray(near_point, span.getNormalized());
  float nearest = span.length();
  std::optional<PickHit> result;
  for (const auto& [key, piece] : pieces_) {
    float distance = 0;
    if (key.first == kind && piece->Intersects(ray, &distance) && distance < nearest) {
      nearest = distance;
      result = PickHit{key.second, distance};
    }
  }
  return result;
}

std::optional<Vec2> HD2DSceneBase::ProjectHead(PickKind kind, int id) const {
  auto* piece = Piece(kind, id);
  if (!piece || !piece->isVisible()) return std::nullopt;
  const Vec3 head = piece->HeadWorld();
  Vec4 clip(head.x, head.y, head.z, 1);
  camera_->getViewProjectionMatrix().transformVector(&clip);
  if (clip.w <= 0 || std::abs(clip.x) > clip.w || std::abs(clip.y) > clip.w ||
      std::abs(clip.z) > clip.w)
    return std::nullopt;
  return camera_->projectGL(head);
}

void HD2DSceneBase::SetBattleSnapshot(const BattleSnapshot& snapshot) {
  for (const auto& [key, piece] : pieces_)
    if (key.first == PickKind::kActor) piece->setVisible(false);
  for (auto& entry : meters_) entry.second->setVisible(false);
  for (const auto& actor : snapshot.actors) {
    if (auto* piece = Piece(PickKind::kActor, actor.id)) piece->setVisible(actor.hp > 0);
    auto& meter = meters_[actor.id];
    if (!meter) meter = Layer(hud_);
    DrawVitals(meter, actor);
  }
  DrawHand(hand_, snapshot);
  UpdateHeads();
}

void HD2DSceneBase::QueueBattle(const BattleEvent& event) {
  if (event.motion || event.impact || !event.other_impacts.empty() || !event.log.empty())
    cues_.push_back(event);
}

void HD2DSceneBase::StartCue(const BattleEvent& cue) {
  auto* source = Piece(PickKind::kActor, cue.source);
  auto* target = Piece(PickKind::kActor, cue.target);
  if (source && cue.motion) {
    const Vec3 aim = target ? target->getPosition3D() - source->getPosition3D() : Vec3::UNIT_X;
    source->Play(*cue.motion, aim);
  }
  if (target && cue.impact) target->FlashHit();
  for (int id : cue.other_impacts)
    if (auto* other = Piece(PickKind::kActor, id)) other->FlashHit();
  if (cue.log.empty()) return;
  for (const auto& line : cue.log) {
    recent_log_.push_back(line);
    if (recent_log_.size() > 3) recent_log_.pop_front();
  }
  log_->removeAllChildren();
  int y = 0;
  for (const auto& line : recent_log_) {
    ui::Text(log_, line, 0, y, 9, 0xf3dfc2, ui::Align::kRight);
    y -= 12;
  }
}

void HD2DSceneBase::SetMapSnapshot(const MapSnapshot& snapshot) {
  const int tier = static_cast<int>(snapshot.tier);
  post_->SetOvertime(tier, !have_map_snapshot_);
  have_map_snapshot_ = true;
  for (const auto& [key, piece] : pieces_) {
    if (key.first != PickKind::kRoadblock) continue;
    const auto edge = static_cast<size_t>(key.second);
    piece->setVisible(edge < snapshot.blocked.size() && snapshot.blocked[edge]);
  }
  map_hud_->removeAllChildren();
  static const char* const kTier[] = {"行军", "黄昏警戒", "戒严", "首领追击"};
  ui::Text(map_hud_,
           "行动力 " + std::to_string(snapshot.ap) + "   " + kTier[std::clamp(tier, 0, 3)], 0, 0,
           12, tier >= 2 ? 0xffb5a1 : 0xf3e2bf);
}

void HD2DSceneBase::ConsumeMapEvents(const std::vector<exploration::MapEvent>& events) {
  for (const auto& event : events) {
    if (auto* change = std::get_if<exploration::OvertimeTierChangedEvent>(&event))
      post_->SetOvertime(static_cast<int>(change->tier));
    if (auto* roar = std::get_if<exploration::BossRoarCutsceneEvent>(&event)) {
      if (auto* boss = Piece(PickKind::kMapNode, roar->boss_node_id))
        boss->Play(Motion::kRally, Vec3::ZERO);
      roar_->stopAllActions();
      roar_->removeAllChildren();
      roar_->setVisible(true);
      ui::Text(roar_, "首领战吼", 0, 0, 18, 0xffac84, ui::Align::kCenter);
      roar_->runAction(Sequence::create(DelayTime::create(1.1f), Hide::create(), nullptr));
      if (on_boss_roar) on_boss_roar(roar->boss_node_id);
    }
  }
}

void HD2DSceneBase::UpdateHeads() {
  for (auto& [id, meter] : meters_) {
    auto point = ProjectHead(PickKind::kActor, id);
    meter->setVisible(point.has_value());
    if (point) meter->setPosition(hud_->convertToNodeSpace(*point) + Vec2(0, 4));
  }
}

void HD2DSceneBase::update(float dt) {
  RefreshViewport();
  cue_delay_ = std::max(0.f, cue_delay_ - dt);
  if (!cues_.empty() && cue_delay_ <= 0) {
    StartCue(cues_.front());
    cues_.pop_front();
    cue_delay_ = .38f;
  }
}
}  // namespace arena::hd2d
