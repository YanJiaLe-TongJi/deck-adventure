#include <windows.h>  // Must precede shellapi.h.

#include <shellapi.h>

#include <chrono>
#include <cmath>
#include <cwctype>
#include <iomanip>
#include <set>
#include <sstream>
#include <utility>

#include "chapter/advisor.h"
#include "chapter/valley.h"
#include "chapter_profile.h"
#include "canyon_scene.h"
#include "encounter.h"
#include "exploration_keys.h"
#include "glfw3.h"
#include "map_curtain.h"
#include "map_transition.h"
#include "town_camera.h"
#include "town_world.h"
#include "title_scene.h"
#include "wartable.h"

namespace market {
using Key = EventKeyboard::KeyCode;
constexpr float kSpeed = 2.65f;
bool join_checks_only = false;
bool seam_checks = false;
bool rules_checks = false;
bool wartable_external_assets = true;
enum class Mode { kExplore, kApproaching, kEntering, kFight, kReturning };
class MarketScene final : public Scene {
 public:
  MarketScene(fs::path checks, int& result, bool reel, std::uint64_t seed)
      : run_(act::StartTown(seed)), checks_(std::move(checks)), result_(result), reel_(reel) {}
  bool init() override {
    if (!Scene::init()) return false;
    screen_ = Node::create();
    screen_->setCameraMask(kUI);
    addChild(screen_, -3);
    constexpr auto profile = LegacyTownProfile();
    camera_ = Camera::createPerspective(kTownFov, kWidth / kHeight, profile.near_plane,
                                        profile.far_plane);
    camera_->setCameraFlag(CameraFlag::USER1);
    camera_->setDepth(-4);
    camera_->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
    addChild(camera_);
    pass_ = WorldPass::Make(camera_, screen_);
    addChild(pass_);
    scenery_ = Node::create();
    scenery_->setCameraMask(kWorld);
    pass_->addChild(scenery_);
    chapter_.CheckRules(run_.exploration->config());
    OpenTown();
    BuildHud();
    battle_ = std::make_unique<BattleStage>(this);
    overview_ = std::make_unique<WarTable>(this, chapter_, wartable_external_assets, profile);
    // Load the desk meshes and shader while starting the scene, never at the cut.
    overview_->Prepare(Here(), ScenicCheck() ? nullptr : &run_);
    curtain_ = MakeMapCurtain(this);
    UpdateScene();
    auto* key = EventListenerKeyboard::create();
    key->onKeyPressed = [this](Key k, Event*) { Press(k); };
    key->onKeyReleased = [this](Key k, Event*) { keys_.erase(k); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(key, this);
    auto* touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch* t, Event*) {
      if (map_transition_.Active()) return false;
      if (mode_ == Mode::kExplore) {
        const auto p = t->getLocation();
        if (overview_->Visible()) {
          map_press_ = overview_->Hit(p);
          if (map_press_.empty() && overview_->Intro()) map_press_ = "@skip";
          return true;
        }
        if (show_hud_ && Rect(792, 485, 151, 42).containsPoint(p)) {
          map_press_ = "@open";
          return true;
        }
        for (size_t i = 0; i < markers_.size(); ++i) {
          const auto& marker = markers_[i];
          if (marker.label->isVisible() && marker.hit.containsPoint(p)) {
            pressed_marker_ = static_cast<int>(i);
            return true;
          }
        }
        // Touching a labelled passage walks the player there along its own street.
        for (const auto& mark : pins_) {
          if (mark.second->isVisible() && mark.second->getBoundingBox().containsPoint(p)) {
            map_press_ = mark.first;
            return true;
          }
        }
        return false;
      }
      if (mode_ != Mode::kFight) return false;
      pressed_ = battle_->Hit(t->getLocation());
      battle_->BeginPointer(pressed_, t->getLocation());
      return pressed_ != 0;
    };
    touch->onTouchMoved = [this](Touch* t, Event*) {
      if (mode_ == Mode::kFight && pressed_) battle_->Hover(t->getLocation());
    };
    touch->onTouchEnded = [this](Touch* t, Event*) {
      if (map_transition_.Active()) return;
      if (mode_ == Mode::kExplore) {
        auto p = t->getLocation();
        const auto choice = std::exchange(map_press_, {});
        if (pressed_marker_ >= 0) {
          const int marker = std::exchange(pressed_marker_, -1);
          if (static_cast<size_t>(marker) < markers_.size() &&
              markers_[marker].hit.containsPoint(p))
            WalkToMarker(marker);
        } else if (choice == "@open") {
          if (Rect(792, 485, 151, 42).containsPoint(p)) ToggleMap();
        } else if (overview_->Visible()) {
          if (choice == "@skip") overview_->Skip();
          else if (overview_->Hit(p) == choice) MapChoice(choice);
        } else
          for (const auto& mark : pins_)
            if (mark.first == choice && mark.second->getBoundingBox().containsPoint(p))
              WalkTo(mark.first);
        return;
      }
      if (mode_ != Mode::kFight) return;
      if (const auto hit = battle_->ReleasePointer(run_, t->getLocation(), pressed_)) Command(hit);
      pressed_ = 0;
    };
    touch->onTouchCancelled = [this](Touch*, Event*) {
      if (mode_ == Mode::kFight) battle_->CancelTarget();
      pressed_ = 0;
      pressed_marker_ = -1;
      map_press_.clear();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
      if (map_transition_.Active()) return;
      const auto point = wartable::MousePoint(*e);
      if (mode_ == Mode::kFight) battle_->Hover({point.x, point.y});
      else overview_->Hover({point.x, point.y});
    };
    mouse->onMouseScroll = [this](EventMouse* e) {
      if (mode_ == Mode::kFight) battle_->Scroll(e->getScrollY());
    };
    mouse->onMouseDown = [this](EventMouse* e) {
      if (mode_ == Mode::kFight && e->getMouseButton() == EventMouse::MouseButton::BUTTON_RIGHT) {
        pressed_ = 0;
        battle_->CancelTarget();
      }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    scheduleUpdate();
    return true;
  }
  void ClearInput() { keys_.clear(); }
  void update(float dt) override {
    if (!checks_.empty()) {
      if (++warmup_ > 5 && !capture_pending_) {
        if (rules_checks)
          CheckRulesWalk();
        else if (reel_)
          CaptureWalk();
        else if (seam_checks)
          InspectSeams();
        else
          WalkChecks();
      }
      return;
    }
    Tick(std::min(dt, .10f));
    UpdateScene();
  }

 private:
  bool ScenicCheck() const { return !checks_.empty() && !rules_checks; }
  const exploration::ExplorationEngine& Rules() const { return *run_.exploration; }
  const Place& Here() const { return chapter_.places.at(place_); }
  static Vec2 Spot(exploration::Vec2 p) { return {p.x,p.y}; }
  const exploration::NodeBattleStaging& Staging() const {
    return *Rules().config().nodes[chapter_.Id(place_)].staging;
  }
  const exploration::BlockedBoundaryPortal* Portal(const std::string& target) const {
    if (ScenicCheck()) return nullptr;
    const int id=chapter_.Id(target);
    for (const auto& p : Rules().blocked_boundary_portals())
      if (p.open_node==Rules().current() && p.blocked_node==id) return &p;
    return nullptr;
  }
  void OpenTown() {
    model_=std::make_unique<MarketModel>(scenery_,"town");
    model_->AttachHeroXRay(market_xray_frag);
    walk_ = &model_->Terrain();
    props_=std::make_unique<TownWorldProps>(scenery_,*model_);
    int receivers = 0, covered = 0;
    for (const auto& node : Rules().config().nodes) {
      if (!node.staging || node.region_polygon.size() < 3)
        throw std::runtime_error("Missing staging data: " + node.key);
      const auto& s=*node.staging;
      const int district=chapter_.GridDistrict(node.key);
      const Vec2 hero=Spot(s.hero_spot);
      auto check = [&](Vec2 p) {
        ++receivers;
        if (model_->Coverage().Covers(p.x, p.y)) ++covered;
        if (!walk_->Free(p) || walk_->District(p)!=district || !walk_->Clear(hero,p))
          throw std::runtime_error("Invalid surveyed staging: " + node.key);
      };
      check(hero);
      check(Spot(s.landmark_spot));
      for (auto v : s.enemy_spots) check(Spot(v));
    }
    if (!checks_.empty()) {
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "Town AO source=" << model_->AOSource() << " staging=" << covered << '/' << receivers
          << " samples in bounds, receiver codes aligned=" << model_->AlignedReceivers() << "\n";
      if (std::string_view(model_->AOSource()) != "legacy" && covered != receivers)
        throw std::runtime_error("Town AO left a staging point uncovered");
    }
    if (!ScenicCheck())
      for (const auto& portal : Rules().blocked_boundary_portals()) {
        const auto& from=Rules().config().nodes[portal.open_node].key;
        const auto& to=Rules().config().nodes[portal.blocked_node].key;
        const auto slot=walk_->BoundarySlot(chapter_.places.at(from).Via(to),
                                             chapter_.GridDistrict(from),chapter_.GridDistrict(to));
        blockade_slots_.emplace(portal.edge,slot);
        props_->AddBlockade(slot,portal.kind);
      }
    place_ = ScenicCheck() ? (reel_ ? "market" : "forge")
                           : Rules().config().nodes[Rules().current()].key;
    feet_=Here().hub;
    tracked_height_=model_->Ground(feet_);
    if(!walk_->Free(feet_)) throw std::runtime_error("Town entry obstructed");
    RefreshCamera();
    UpdateActor();
  }
  bool ReadDistrict() {
    int i=walk_->District(feet_);
    if (i < 1 || i > int(chapter_.order.size())) return i == 0;
    const auto& next=chapter_.order[i-1];
    if (next == place_) return true;
    if (!ScenicCheck() && !act::Travel(run_, chapter_.Id(next))) return false;
    place_=next;
    pending_marker_ = -1;
    ++crossings_;
    if(hud_) RefreshSigns();
    if (!ScenicCheck() && run_.screen == act::Screen::Fight) BeginEncounter();
    return true;
  }
  bool ClearBarriers(Vec2 p) const {
    for (const auto& [edge, exit] : blockade_slots_) {
      const Vec2 d = exit.outward.getNormalized(), v = p - exit.end;
      const float along = v.dot(d);
      const float across = std::abs(v.cross(d));
      if (along > -.46f && along < 1.0f && across < exit.half_width + .36f &&
          along > (feet_ - exit.end).dot(d) + .0001f)
        return false;
    }
    return true;
  }
  bool CanEnter(Vec2 p) const {
    if (!ClearBarriers(p)) return false;
    const int region = walk_->District(p);
    if (region == 0) return true;  // neutral thresholds shared by two districts
    if (region < 0 || region > static_cast<int>(chapter_.order.size())) return false;
    if (ScenicCheck()) return true;
    const auto& key = chapter_.order[region - 1];
    if (key == place_) return true;
    const auto legal = Rules().GetLegalMoves();
    return std::find(legal.begin(), legal.end(), chapter_.Id(key)) != legal.end();
  }
  TownSurface<Vec2>::Access Lane(const std::string& destination) const {
    const int a = chapter_.GridDistrict(place_), b = chapter_.GridDistrict(destination);
    return [this, a, b](Vec2 p) {
      const int district = walk_->District(p);
      return (district == 0 || district == a || district == b) && ClearBarriers(p);
    };
  }
  bool TryStep(Vec2 p) {
    if (!walk_->Step(feet_, p, [&](Vec2 q) { return CanEnter(q); })) return false;
    const auto before = feet_;
    feet_ = p;
    if (ReadDistrict()) return true;
    feet_ = before;
    return false;
  }
  bool Blocked(const std::string& key) const {
    if (ScenicCheck()) return false;
    const int edge = Rules().config().FindEdge(Rules().current(), chapter_.Id(key));
    return edge >= 0 && Rules().blocked()[edge];
  }
  void RefreshSigns() {
    for (auto& sign : pins_) sign.second->removeFromParent();
    pins_.clear();
    title_->setString(Here().name);
    title_bg_->clear();
    title_bg_->drawSolidRect({16, 484}, {36 + title_->getContentSize().width, 523},
                             Color4F(.055f, .072f, .089f, .86f));
    title_bg_->drawSolidRect({16, 484}, {19, 523}, Color4F(.83f, .64f, .39f, 1));
    for (const auto& e : Here().exits) {
      auto* mark = PlaceLabel(
          hud_, chapter_.places.at(e.to).name + (Blocked(e.to) ? " · 封锁" : ""), 11, Vec2::ZERO,
          {.5f, 0}, Blocked(e.to) ? Color3B(252, 110, 94) : Color3B(236, 226, 204));
      mark->setCameraMask(kUI);
      pins_.emplace_back(e.to, mark);
    }
    RefreshMarkers();
  }
  void ToggleMap() {
    if (mode_ != Mode::kExplore || map_transition_.Active()) return;
    if (map_transition_.Desk()) {
      CloseMap();
      return;
    }
    if (!map_transition_.Open()) return;
    route_.clear();
    route_index_ = 0;
    stride_ = 0;
    pending_marker_ = pressed_marker_ = -1;
    map_press_.clear();
    overview_->Prepare(Here(), ScenicCheck() ? nullptr : &run_);
  }
  void CloseMap(const std::string& destination = {}) {
    if (overview_->Hopping()) return;
    if (!map_transition_.Close(destination)) return;
    map_press_.clear();
    pressed_marker_ = -1;
    overview_->BeginDeparture(destination);
  }
  void MapChoice(const std::string& choice) {
    if (map_transition_.Active() || !map_transition_.Desk() || overview_->Hopping()) return;
    if (choice == "@rotate") {
      overview_->Rotate();
      return;
    }
    if (choice == "@quick") overview_->ToggleQuickMove(Here());
    else if (choice == "@close") CloseMap();
    else if (!choice.empty() && overview_->QuickMove() && !ScenicCheck()) QuickTravel(choice);
    else if (!choice.empty()) CloseMap(choice);
  }
  void QuickTravel(const std::string& choice) {
    if (!chapter_.places.count(choice)) return;
    const int destination = chapter_.Id(choice);
    const auto landing = chapter_.places.at(choice).hub;
    if (!walk_->Free(landing) || walk_->District(landing) != chapter_.GridDistrict(choice) ||
        !CanEnter(landing) || !act::Travel(run_, destination))
      return;
    place_ = choice;
    ++crossings_;
    route_.clear();
    route_index_ = 0;
    pending_marker_ = pressed_marker_ = -1;
    SetPoint(Here().hub);
    RefreshSigns();
    if (run_.screen == act::Screen::Map && Rules().plans()[destination].Guarded())
      act::Interact(run_, -1);
    quick_encounter_ = run_.screen != act::Screen::Map;
    overview_->Hop(Here(), run_, clock_, false);
  }
  bool WalkTo(const std::string& target) {
    pending_marker_ = -1;
    if (const auto* portal = Portal(target)) {
      road_notice_ = portal->reason;
      notice_until_ = clock_ + 3.f;
      return false;
    }
    if (!ScenicCheck()) {
      const auto legal = act::Reachable(run_);
      if (std::find(legal.begin(), legal.end(), chapter_.Id(target)) == legal.end()) return false;
    }
    const auto& e = Here().Via(target);
    const auto& hub = chapter_.places.at(target).hub;
    auto route = walk_->LanePath(feet_, hub, e.route, chapter_.GridDistrict(place_),
                                 chapter_.GridDistrict(target), Lane(target));
    if (route.empty()) {
      road_notice_ = "这条路无法安全通过，已留在原地";
      notice_until_ = clock_ + 3.f;
      return false;
    }
    route_=std::move(route);route_index_=0;
    return !route_.empty();
  }
  void RefreshMarkers() {
    for (auto& marker : markers_) marker.label->removeFromParent();
    markers_.clear();
    if (ScenicCheck()) { SetEnemies({}); return; }
    const auto& plan = Rules().plans()[Rules().current()];
    auto add = [&](int slot, Vec2 foot, const std::string& text, Color3B color, int enemy=-1) {
      auto* text_label = PlaceLabel(hud_, text, enemy>=0 ? 10 : 13, Vec2::ZERO, {.5f, .5f}, color);
      text_label->enableGlow(Color4B(color.r, color.g, color.b, 215));
      text_label->setCameraMask(kUI);
      markers_.push_back({slot, foot, text_label, color, {}, enemy});
    };
    const bool boss = Rules().current()==Rules().config().boss &&
                      Rules().phase()!=exploration::Phase::kWon;
    std::vector<TownWorldProps::Foe> foes;
    if (plan.Guarded() || boss) {
      const auto& encounter=act::ValleyEncounter(plan.encounter);
      for (size_t i=0;i<encounter.formation.size() && i<Staging().enemy_spots.size();++i) {
        const auto foot=Spot(Staging().enemy_spots[i]);
        foes.push_back({foot,encounter.formation[i].front()});
        add(-1,foot,boss ? "首领" : plan.tier==exploration::EncounterTier::kTierElite ? "精锐" : "敌军",
            Color3B(255,150,100),static_cast<int>(i));
      }
    } else {
      const auto landmark=Spot(Staging().landmark_spot);
      for (size_t i = 0; i < plan.features.size(); ++i)
        if (!plan.features[i].consumed) {
          Vec2 spot=landmark;
          if (i>0 && !markers_.empty()) {
            for (auto delta : {Vec2(.75f,0),Vec2(0,.75f),Vec2(-.75f,0),Vec2(0,-.75f)})
              if (walk_->District(landmark+delta)==chapter_.GridDistrict(place_) &&
                  walk_->Clear(landmark,landmark+delta)) { spot+=delta; break; }
          }
          add(static_cast<int>(i),spot,act::ValleyEvent(plan.features[i].content).name,
              Color3B(253,212,114));
        }
    }
    SetEnemies(std::move(foes));
  }
  void SetEnemies(std::vector<TownWorldProps::Foe> foes) {
    if (!props_) return;
    props_->SetFoes(foes);
    foe_feet_.clear();
    for (const auto& foe : foes) foe_feet_.push_back(foe.foot);
    foe_opacity_.assign(foes.size(),1.f);
  }
  void InteractAt(int marker) {
    if (marker < 0 || static_cast<size_t>(marker) >= markers_.size()) return;
    const auto& point = markers_[marker];
    const bool at_stand = point.slot < 0 && feet_.distance(Spot(Staging().hero_spot)) < .28f;
    if (!at_stand &&
        (feet_.distance(point.foot) > 2.1f || !walk_->Clear(feet_, point.foot, Lane(place_))))
      return;
    if (act::Interact(run_, point.slot)) BeginEncounter();
  }
  void WalkToMarker(int marker) {
    if (mode_ != Mode::kExplore || marker < 0 || static_cast<size_t>(marker) >= markers_.size())
      return;
    const bool guarded = markers_[marker].slot < 0;
    const Vec2 point = guarded ? Spot(Staging().hero_spot) : markers_[marker].foot;
    if (feet_.distance(point) <= (guarded ? .28f : 2.1f) &&
        walk_->Clear(feet_, point, Lane(place_))) {
      InteractAt(marker);
      return;
    }
    auto route = walk_->Path(feet_, point, Lane(place_));
    if (route.empty()) return;
    route_ = std::move(route);
    route_index_ = 0;
    pending_marker_ = marker;
  }
  bool NearestInteraction(bool automatic = false) {
    int nearest = -1;
    float distance = automatic ? 1.70f : 2.1f;
    for (size_t i = 0; i < markers_.size(); ++i) {
      if (automatic && markers_[i].slot >= 0) continue;
      if (!automatic && markers_[i].slot < 0 && feet_.distance(Spot(Staging().hero_spot)) < .28f) {
        InteractAt(static_cast<int>(i));
        return true;
      }
      const float d = feet_.distance(markers_[i].foot);
      if (d <= distance && walk_->Clear(feet_, markers_[i].foot)) {
        distance = d;
        nearest = static_cast<int>(i);
      }
    }
    InteractAt(nearest);
    return nearest >= 0;
  }
  void BeginEncounter() {
    overview_->Close();
    mode_ = Mode::kEntering;
    age_ = 0;
    stride_ = 0;
    route_.clear();
    route_index_ = 0;
    pending_marker_ = -1;
    keys_.clear();
    staged_combat_ = run_.screen == act::Screen::Fight;
    staging_path_.clear();
    staging_index_ = 0;
    if (staged_combat_) {
      std::vector<TownWorldProps::Foe> foes;
      for (size_t i=0;i<run_.fight.foes.size() && i<Staging().enemy_spots.size();++i)
        foes.push_back({Spot(Staging().enemy_spots[i]),run_.fight.foes[i].model->id});
      SetEnemies(std::move(foes));
      const int id = chapter_.GridDistrict(place_);
      staging_path_ = walk_->Path(feet_, Spot(Staging().hero_spot),
                                 [&](Vec2 p) { return walk_->District(p)==id; });
      if (staging_path_.empty())
        throw std::runtime_error("No in-district battle approach: " + place_);
      mode_ = Mode::kApproaching;
    }
    battle_->Reset();
  }
  void BuildHud() {
    hud_ = Node::create();
    addChild(hud_, 9);
    hud_->setCameraMask(kUI);
    hud_->setCascadeOpacityEnabled(true);
    title_bg_ = DrawNode::create();
    hud_->addChild(title_bg_);
    auto* tab = DrawNode::create();
    hud_->addChild(tab);
    tab->drawSolidRect({800, 489}, {943, 524}, Color4F(.055f, .072f, .089f, .85f));
    PlaceLabel(hud_, "M   第一章地图", 14, {818, 506});
    auto label = [&](const std::string& t, float size, Vec2 pos) {
      auto* l = Label::createWithSystemFont(t, "Microsoft YaHei", size);
      l->setAnchorPoint({0, .5f});
      l->setPosition(pos);
      l->enableShadow(Color4B(0, 0, 0, 195), {1, -1}, 1);
      hud_->addChild(l);
      return l;
    };
    title_ = label("", 19, {30, 503});
    guide_ = label("", 12.f, {20, 19});
    status_ = label("", 13, {390, 505});
    sprint_status_ = PlaceLabel(hud_, "加速 ×2", 13, {935, 20}, {1, .5f},
                                Color3B(253, 222, 171));
    road_warning_ = PlaceLabel(hud_, "", 15, {480,451},{.5f,.5f},Color3B(255,203,151));
    marker_glow_ = DrawNode::create();
    hud_->addChild(marker_glow_);
    guide_->setColor(Color3B(250, 241, 219));
    RefreshSigns();
    hud_->setCameraMask(kUI, true);
  }
  void Press(Key k) {
    if (!keys_.insert(k).second) return;
    if (map_transition_.Active()) return;
    if (mode_ == Mode::kFight) {
      if (k >= Key::KEY_0 && k <= Key::KEY_9) {
        const int n = k == Key::KEY_0 ? 9 : int(k) - int(Key::KEY_1);
        if (run_.screen == act::Screen::Fight || n < BattleStage::kPageSize)
          battle_->Number(run_, n);
        AfterCommand();
      }
      if (k == Key::KEY_SPACE) Command(BattleStage::kEnd);
      if (k == Key::KEY_LEFT_ARROW) Command(BattleStage::kPrev);
      if (k == Key::KEY_RIGHT_ARROW) Command(BattleStage::kNext);
      if (k == Key::KEY_ESCAPE) {
        if (battle_->Inspecting()) {
          pressed_ = 0;
          battle_->CancelTarget();
        } else if (ScenicCheck()) {
          run_.screen = act::Screen::Map;
          BeginReturn();
        } else if (run_.screen == act::Screen::Lost || run_.stage > 1) {
          Director::getInstance()->end();
        } else {
          battle_->CancelTarget();
        }
      }
      return;
    }
    if (mode_ != Mode::kExplore) return;
    if (k == Key::KEY_M) {
      ToggleMap();
      return;
    }
    if (overview_->Visible()) {
      if (overview_->Hopping()) return;
      if (k == Key::KEY_ESCAPE) CloseMap();
      if (k == Key::KEY_R) overview_->Rotate();
      if (k == Key::KEY_F) MapChoice("@quick");
      if (k == Key::KEY_SPACE || k == Key::KEY_ENTER || k == Key::KEY_KP_ENTER) overview_->Skip();
      return;
    }
    if (k == Key::KEY_TAB) {
      all_signs_ = !all_signs_;
      return;
    }
    if (k == Key::KEY_H) show_hud_ = !show_hud_;
    if (k == Key::KEY_ESCAPE) Director::getInstance()->end();
    if (k == Key::KEY_E && NearestInteraction()) return;
    if (k == Key::KEY_Q || k == Key::KEY_E || k == Key::KEY_F)
      yaw_goal_ = std::clamp(yaw_goal_ + (k == Key::KEY_Q ? -30.f : 30.f), -30.f, 30.f);
  }
  void SetPoint(Vec2 v) {
    pass_->ResetFocus();
    model_->ResetLights();
    feet_ = v;
    tracked_height_=model_->Ground(feet_);
    ReadDistrict();
    row_ = 0;
    stride_ = 0;
    phase_ = 0;
    UpdateActor();
  }
  TownCameraPose ExplorePose() const {
    auto pose = ExplorationCamera(feet_, tracked_height_, yaw_);
    if (ScenicCheck() && !staged_combat_) return pose;
    // The same framing applies while freely exploring a surveyed pocket. Blend it
    // by walking distance, not by encounter state, and never modify pitch or radius.
    Vec3 target_delta;
    float total = 0, turn = 0;
    for (const auto& node : Rules().config().nodes) {
      const auto& stage = *node.staging;
      const Vec2 anchor = Spot(stage.hero_spot);
      const float t = std::clamp(1.f - (feet_.distance(anchor) - .08f) / 6.12f, 0.f, 1.f);
      if (t == 0) continue;
      const float w = t * t * (3.f - 2.f * t);
      const Vec3 settle(feet_.x, model_->Ground(anchor) + .45f, -feet_.y);
      target_delta += (settle - pose.target) * w;
      turn += (stage.view_turn - yaw_) * w;
      total += w;
    }
    pose.target += target_delta / std::max(1.f, total);
    pose.yaw += turn / std::max(1.f, total);
    return pose;
  }
  void StartCombatPan() {
    combat_view_ = ExplorePose();
    Vec2 centre = Spot(Staging().hero_spot);
    for (const auto p : Staging().enemy_spots) centre += Spot(p);
    combat_pan_ = CombatPan(combat_view_, centre * .25f);
    mode_ = Mode::kEntering;
    stride_ = 0;
    age_ = 0;
  }
  void RefreshCamera() {
    auto pose = staged_combat_ && mode_ != Mode::kApproaching ? combat_view_ : ExplorePose();
    if (staged_combat_ && mode_ != Mode::kApproaching) pose.target += combat_pan_ * camera_blend_;
    const float lift = map_transition_.TownLift();
    pose.target.y += 1.25f * lift;
    pose.pitch -= .95f * lift;
    pose.distance += .72f * lift;
    distance_ = pose.distance;
    actual_yaw_ = pose.yaw;
    right_ = pose.Right();
    const Vec3 back = pose.Back();
    eye_ = pose.target + back * pose.distance;
    forward_ = -back;
    camera_->setPosition3D(eye_);
    camera_->lookAt(pose.target, Vec3::UNIT_Y);
  }
  Vec2 Input() const {
    return MovementInput(keys_);
  }
  bool Sprint() const { return Sprinting(keys_, !checks_.empty()); }
  // Measure on the terrain itself. tracked_height_ is a damped visual and
  // cannot be used to charge the next step. A staging path is prevalidated.
  float GroundStep(Vec2 target, float budget, bool staging = false) {
    const Vec2 from = feet_;
    const float y = model_->Ground(from);
    const auto point = [&](float t) { return t == 1 ? target : from + (target - from) * t; };
    const auto metres = [&](float t) {
      const auto p = point(t);
      return std::hypot(from.distance(p), model_->Ground(p) - y);
    };
    const float t = motion::FitSurfaceStep(budget, metres);
    if (!t) return 0;
    const Vec2 next = point(t);
    if (staging)
      feet_ = next;
    else if (!TryStep(next))
      return 0;
    return metres(t);
  }
  void Walk(Vec2 input, float dt) {
    const Vec2 walk(right_.x * input.x + right_.z * input.y,
                    -right_.z * input.x + right_.x * input.y);
    const bool sprint = Sprint();
    float remaining = motion::WalkBudget(kSpeed, dt, sprint), moved = 0;
    while (walk.lengthSquared() > .0001f && remaining > .00001f && mode_ == Mode::kExplore) {
      const float step = std::min(.055f, remaining);
      const Vec2 combined = feet_ + walk * step;
      float cost = GroundStep(combined, remaining);
      if (!cost) {
        cost = GroundStep({combined.x, feet_.y}, remaining);
        if (mode_ == Mode::kExplore)
          cost += GroundStep({feet_.x, combined.y}, remaining - cost);
      }
      if (!cost) break;
      moved += cost;
      remaining -= std::max(step, cost);
    }
    AnimateStride(input, moved, sprint);
  }
  void FollowRoute(float dt) {
    const bool sprint = Sprint();
    float remaining = motion::WalkBudget(kSpeed, dt, sprint), moved = 0;
    Vec2 input;
    while (remaining > .00001f && mode_ == Mode::kExplore && route_index_ < route_.size()) {
      const auto target = route_[route_index_];
      const auto delta = target - feet_;
      const float distance = delta.length();
      if (distance < .000001f) {
        ++route_index_;
        continue;
      }
      const float step = std::min({remaining, distance, .055f});
      const Vec2 dir = delta / distance;
      const float cost = GroundStep(step >= distance ? target : feet_ + dir * step, remaining);
      if (!cost) {
        if (remaining < .0001f) break;
        route_.clear();
        route_index_ = 0;
        pending_marker_ = -1;
        road_notice_ = "前方已无法通过，已停止移动";
        notice_until_ = clock_ + 3.f;
        break;
      }
      input = {right_.x * dir.x - right_.z * dir.y, right_.z * dir.x + right_.x * dir.y};
      moved += cost;
      remaining -= cost;
      if (mode_ == Mode::kExplore && feet_ == target) ++route_index_;
    }
    AnimateStride(input, moved, sprint);
    if (mode_ == Mode::kExplore && route_index_ == route_.size() && pending_marker_ >= 0)
      InteractAt(std::exchange(pending_marker_, -1));
  }
  void AnimateStride(Vec2 input, float moved, bool sprint) {
    if (input.lengthSquared() > .001f)
      row_ = std::abs(input.x) > std::abs(input.y) ? (input.x < 0 ? 1 : 2) : (input.y > 0 ? 3 : 0);
    if (moved > .0001f) {
      phase_ = std::fmod(phase_ + moved * (motion::StrideScale(sprint) / motion::SpeedScale(sprint)) /
                                     .27f, 4.f);
      stride_ = int(phase_);
    } else {
      stride_ = 0;
      phase_ = 0;
    }
  }
  void UpdateActor() {
    model_->Sync(eye_, forward_, right_, {feet_.x, tracked_height_, -feet_.y},
                 {float(stride_), staged_combat_ && mode_ != Mode::kExplore ? 2.f : float(row_)},
                 clock_, actual_yaw_, true,
                 ScenicCheck() && guard_alive_ && feet_.distance(model_->encounter_foot) < 18.f);
    if (props_) props_->Sync(eye_,forward_,right_,actual_yaw_,clock_,foe_opacity_);
  }
  std::vector<EnemyProjection> ProjectFoes() const {
    std::vector<EnemyProjection> projected;
    for (size_t i=0;i<foe_feet_.size();++i) {
      const auto p=foe_feet_[i];
      const Vec3 feet(p.x,model_->Ground(p),-p.y);
      const auto foot=camera_->projectGL(feet);
      const auto head=camera_->projectGL(feet+Vec3(0,props_->Height(i)+.1f,0));
      const auto w=std::clamp(std::abs(head.y-foot.y)*.45f,17.f,55.f);
      projected.push_back({head,{foot.x-w,foot.y-7,2*w,std::max(17.f,head.y-foot.y+7)}});
    }
    return projected;
  }
  void UpdateScene() {
    RefreshCamera();
    UpdateActor();
    if (!battle_) return;
    const bool desk = overview_->Visible();
    camera_->setVisible(!desk);
    screen_->setVisible(!desk);
    hud_->setVisible((mode_ == Mode::kExplore || mode_ == Mode::kApproaching) && show_hud_ &&
                     !desk);
    const float hud = map_transition_.Hud();
    const auto hud_opacity = static_cast<uint8_t>(255.f * hud + .5f);
    if (hud_->getOpacity() != hud_opacity) hud_->setOpacity(hud_opacity);
    overview_->Animate(clock_, hud, map_transition_.DeskLanding(), map_transition_.DeskDeparture());
    if (quick_encounter_ && !overview_->Hopping() && map_transition_.Desk() &&
        !map_transition_.Active())
      CloseMap();
    // Present the exact peak on the cut frame even if the simulation tick
    // also consumed part of the reveal. The next frame resumes the fade.
    const bool cut = std::exchange(map_cut_frame_, false);
    const float curtain = cut && map_transition_.Active() ? 1.f : map_transition_.Curtain();
    curtain_->setOpacity(static_cast<uint8_t>(255.f * curtain + .5f));
    curtain_->setVisible(curtain_->getOpacity() != 0);
    const std::string guide =
        "WASD / 方向键 移动　　Shift 加速　　M 地图　　E / 点击互动　　Tab 路标　　Q / E 或 F 转向";
    if (guide_->getString() != guide) guide_->setString(guide);
    sprint_status_->setVisible(mode_ == Mode::kExplore && !map_transition_.Active() && Sprint());
    std::string warning = clock_ < notice_until_ ? road_notice_ : "";
    for (size_t i = 0; i < pins_.size(); ++i) {
      auto* mark = pins_[i].second;
      const auto& passage = Here().exits[i];
      const auto* portal = Portal(passage.to);
      const auto& e = portal ? blockade_slots_.at(portal->edge) : passage;
      Vec2 p = camera_->projectGL({e.end.x, model_->Ground(e.end) + .74f, -e.end.y});
      p.x = std::clamp(p.x, mark->getContentSize().width * .5f + 5,
                       kWidth - mark->getContentSize().width * .5f - 5);
      p.y = std::clamp(p.y, 38.f, kHeight - 77);
      mark->setPosition(p);
      mark->setVisible(all_signs_ || feet_.distance(e.end) < 3.15f);
      if (portal && feet_.distance(e.end)<3.6f) warning=portal->reason;
    }
    road_warning_->setVisible(!warning.empty());
    if (!warning.empty() && road_warning_->getString() != "前路封锁  /  "+warning)
      road_warning_->setString("前路封锁  /  "+warning);
    const auto status = ScenicCheck() ? std::string()
                                      : "生命 " + std::to_string(run_.player.hp) + "　行动力 " +
                                            std::to_string(Rules().remaining_ap()) + "　" +
                                            AlertName(Rules().tier());
    if (status_->getString() != status) status_->setString(status);
    marker_glow_->clear();
    for (size_t i = 0; i < markers_.size(); ++i) {
      auto& mark = markers_[i];
      const float h=mark.enemy>=0 && static_cast<size_t>(mark.enemy)<props_->size()
                         ? props_->Height(mark.enemy)+.20f : .22f;
      const Vec2 p =
          camera_->projectGL({mark.foot.x, model_->Ground(mark.foot) + h, -mark.foot.y});
      const bool visible = mode_ == Mode::kExplore && !overview_->Visible() &&
                           feet_.distance(mark.foot) < 21.f &&
                           Rect(25, 42, kWidth - 50, kHeight - 100).containsPoint(p);
      mark.label->setVisible(visible);
      if (!visible) continue;
      mark.label->setPosition(p + Vec2(0, mark.enemy>=0 ? 4.f : 17.f+5.f*static_cast<float>(i)));
      const Rect label = mark.label->getBoundingBox();
      const auto foot=camera_->projectGL({mark.foot.x,model_->Ground(mark.foot),-mark.foot.y});
      const float width = mark.enemy>=0 ? std::clamp(std::abs(p.y-foot.y)*.36f,12.f,33.f) : 12.f;
      const float left = std::min(p.x - width, label.getMinX());
      mark.hit = {left, foot.y - 7, std::max(p.x + width, label.getMaxX()) - left,
                  std::max(12.f,label.getMaxY() - foot.y + 7)};
      if (mark.enemy>=0) continue;
      const float radius = 3.8f + 1.3f * std::sin(clock_ * 3.f);
      const Color4F color(mark.color);
      marker_glow_->drawDot(p, radius * 2.2f, {color.r, color.g, color.b, .14f});
      marker_glow_->drawDot(p, radius, {color.r, color.g, color.b, .58f});
      marker_glow_->drawDot(p, 1.6f, Color4F::WHITE);
    }
    const auto profile = LegacyTownProfile();
    pass_->FollowFocus(eye_, forward_, {feet_.x, tracked_height_, -feet_.y}, clock_,
                       profile.focus_distance, profile.depth_range);
    battle_->Show(mode_==Mode::kFight);
    if (mode_ == Mode::kFight) {
      const Vec3 foot(feet_.x, tracked_height_, -feet_.y);
      battle_->Draw(run_, ProjectFoes(), camera_->projectGL(foot),
                    camera_->projectGL(foot + Vec3(0, kActorHeight, 0)).y);
    }
  }
  void Command(int cmd) {
    if (mode_ != Mode::kFight) return;
    battle_->Command(run_, cmd);
    AfterCommand();
  }
  void AfterCommand() {
    if (run_.screen == act::Screen::Map && run_.stage == 1) BeginReturn();
  }
  void BeginReturn() {
    if (mode_ != Mode::kFight) return;
    mode_ = Mode::kReturning;
    age_ = 0;
    keys_.clear();
  }
  void Tick(float dt) {
    if (mode_ == Mode::kFight) battle_->Advance(dt);
    using Phase = MapTransition::Phase;
    using Cut = MapTransition::Cut;
    while (dt > 0) {
      const auto phase = map_transition_.Current();
      const bool town_runs = phase == Phase::kExplore || phase == Phase::kCloseReveal;
      const auto slice = map_transition_.Advance(dt);
      clock_ += slice.seconds;
      if (town_runs) TickWorld(slice.seconds, phase == Phase::kCloseReveal);
      if (slice.cut == Cut::kToDesk) {
        overview_->Open(clock_);
        if (!overview_->Intro()) map_transition_.LandOnDesk();
        map_cut_frame_ = true;
      } else if (slice.cut == Cut::kToTown) {
        overview_->Close();
        const auto destination = map_transition_.TakeDestination();
        if (std::exchange(quick_encounter_, false)) BeginEncounter();
        else if (!destination.empty()) WalkTo(destination);
        map_cut_frame_ = true;
      }
      dt -= slice.seconds;
    }
  }
  void TickWorld(float dt, bool returning_from_map) {
    if (staged_combat_)
      for (size_t i=0;i<foe_opacity_.size() && i<run_.fight.foes.size();++i)
        if (!run_.fight.foes[i].Alive()) foe_opacity_[i]=std::max(0.f,foe_opacity_[i]-dt*3.5f);
    if (mode_ == Mode::kFight) return;
    if (mode_ == Mode::kExplore) {
      Vec2 input = returning_from_map ? Vec2::ZERO : Input();
      const bool manual = input.lengthSquared() > .001f;
      yaw_ += (yaw_goal_ - yaw_) * (1.f - std::exp(-12.f * dt));
      if (manual) {
        route_.clear();
        route_index_ = 0;
        pending_marker_ = -1;
      }
      if (route_index_ < route_.size())
        FollowRoute(dt);
      else
        Walk(input, dt);
      tracked_height_ = TownSurface<Vec2>::Follow(tracked_height_, model_->Ground(feet_), dt);
      if (!ScenicCheck() && mode_==Mode::kExplore) {
        if (manual) NearestInteraction(true);
        else if (pending_marker_>=0 && static_cast<size_t>(pending_marker_)<markers_.size() &&
                 markers_[pending_marker_].slot >= 0 &&
                 feet_.distance(markers_[pending_marker_].foot)<1.7f)
          InteractAt(pending_marker_);
      }
      return;
    }
    if (mode_ == Mode::kApproaching) {
      // Take the walkable few steps into the pocket with the live exploration
      // camera. Combat starts only once the hero is planted.
      float travel = kSpeed * dt;
      while (staging_index_ < staging_path_.size() && travel > .00001f) {
        const Vec2 goal = staging_path_[staging_index_];
        const Vec2 delta = goal - feet_;
        const float metres = delta.length();
        if (metres < .000001f) {
          ++staging_index_;
          continue;
        }
        const auto next = metres <= .055f ? goal : feet_ + delta * (.055f / metres);
        const float cost = GroundStep(next, travel, true);
        if (!cost) break;
        travel -= cost;
        if (feet_ == goal) ++staging_index_;
      }
      phase_ = std::fmod(phase_ + (kSpeed*dt - travel) / .27f, 4.f);
      stride_ = static_cast<int>(phase_);
      tracked_height_ = TownSurface<Vec2>::Follow(tracked_height_, model_->Ground(feet_), dt);
      if (staging_index_ == staging_path_.size()) StartCombatPan();
      return;
    }
    age_ += dt;
    const float duration = staged_combat_ ? .44f : .10f;
    const float t = std::clamp(age_ / duration, 0.f, 1.f);
    const float eased = t * t * (3 - 2 * t);
    if (staged_combat_) camera_blend_ = mode_ == Mode::kEntering ? eased : 1 - eased;
    if (t>=1.f) {
      mode_=mode_==Mode::kEntering ? Mode::kFight : Mode::kExplore;
      if (mode_==Mode::kExplore) {
        staged_combat_=false;
        RefreshSigns();
      }
      age_ = 0;
      keys_.clear();
    }
  }
  void KeyEvent(Key key, bool on) {
    EventKeyboard event(key, on);
    getEventDispatcher()->dispatchEvent(&event);
  }
  void Tap(Key k) {
    KeyEvent(k, true);
    KeyEvent(k, false);
  }
  void MoveMapMouse(Vec2 point) {
    auto* view = static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView());
    auto* window = view->getWindow();
    const auto viewport = view->getViewPortRect();
    const auto callback = glfwSetCursorPosCallback(window, nullptr);
    glfwSetCursorPosCallback(window, callback);
    Need(callback != nullptr, "Missing GLFW cursor callback");
    const double zoom = view->getFrameZoomFactor();
    callback(window, (viewport.getMinX() + point.x * view->getScaleX()) * zoom,
             (viewport.getMaxY() - point.y * view->getScaleY()) * zoom);
  }
  void MapMouseButton(int action) {
    auto* window=static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView())->getWindow();
    const auto callback=glfwSetMouseButtonCallback(window,nullptr);
    glfwSetMouseButtonCallback(window,callback);
    Need(callback!=nullptr,"Missing GLFW button callback");
    callback(window,GLFW_MOUSE_BUTTON_LEFT,action,0);
  }
  void ClickMapMouse(Vec2 point) {
    MoveMapMouse(point);
    MapMouseButton(GLFW_PRESS);
    MapMouseButton(GLFW_RELEASE);
  }
  void Advance(float seconds) {
    while (seconds > .000001f) {
      float h = std::min(seconds, 1.f / 60);
      Tick(h);
      seconds -= h;
    }
    UpdateScene();
  }
  void Hold(Key k, float seconds) {
    KeyEvent(k, true);
    Advance(seconds);
    KeyEvent(k, false);
  }
  void Check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
    std::ofstream(checks_ / "verification.txt", std::ios::app) << "PASS " << message << "\n";
  }
  void SaveFrame(const std::string& name, bool advance_phase = true) {
    capture_pending_ = true;
    utils::captureScreen(
        [this, advance_phase](bool ok, const std::string&) {
          if (!ok) {
            result_ = 3;
            Director::getInstance()->end();
            return;
          }
          if (advance_phase) ++phase_check_;
          capture_pending_ = false;
        },
        (checks_ / name).u8string());
  }
  void Need(bool condition, const std::string& what) {
    if (!condition)
      throw std::runtime_error(what + " in " + place_ + " (" + std::to_string(feet_.x) + ", " +
                               std::to_string(feet_.y) + ")");
  }
  void VisitTread(Vec2 mark, float expected, float radius) {
    const auto foot = walk_->SurveyFoot(mark, chapter_.GridDistrict(place_), expected, radius);
    Need(bool(foot), "Missing walkable survey tread");
    if (!walk_->Free(mark))
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "Survey obstacle in " << place_ << " at " << mark.x << "," << mark.y << ", same tread "
          << foot->x << "," << foot->y << " h=" << expected << '\n';
    TravelTo(*foot);
    Need(walk_->District(feet_) == chapter_.GridDistrict(place_) &&
             std::abs(model_->Ground(feet_) - expected) < .012f,
         "Different survey floor");
  }
  void TravelTo(Vec2 goal) {
    route_ = walk_->Path(feet_, goal);
    route_index_ = 0;
    Need(!route_.empty(),
         "No walkable route to " + std::to_string(goal.x) + ", " + std::to_string(goal.y));
    for (int i = 0; i < 2400 && route_index_ < route_.size(); ++i) {
      Need(mode_ == Mode::kExplore, "Unexpected interruption");
      const float prev = model_->Ground(feet_);
      Tick(1.f / 60);
      Need(std::abs(model_->Ground(feet_) - prev) < .187f, "Skipped a riser");
    }
    UpdateScene();
    Need(feet_.distance(goal) < .04f,
         "Walk missed target " + std::to_string(goal.x) + ", " + std::to_string(goal.y));
  }
  std::set<std::pair<std::string,std::string>> checked_roads_;
  void Cross(const std::string& to) {
    auto from=place_;
    auto* model=model_.get(); auto* hero=model_->hero;
    if (from=="market" && to=="post") {
      ToggleMap(); Advance(.46f); Need(overview_->Visible(),"Map did not open");
      MapChoice(to);
      Advance(.33f);
      Need(!overview_->Visible() && !route_.empty(),"Map route not accepted");
    } else Need(WalkTo(to),"No route to "+to);
    const auto upper = [](const std::string& id) {
      return id=="armory" || id=="viaduct" || id=="falls" || id=="northgate";
    };
    for(int i=0;i<3600 && route_index_<route_.size();++i) {
      auto p=feet_; auto eye=eye_; Tick(1.f/60);RefreshCamera();
      if(upper(from) || upper(to))
        Need(std::abs(model_->Ground(feet_)-model_->Ground(p))<.187f,
             "Upper lane jumped in height near "+std::to_string(feet_.x)+", "+std::to_string(feet_.y));
      Need(mode_ == Mode::kExplore &&
               std::hypot(p.distance(feet_), model_->Ground(p) - model_->Ground(feet_)) <=
                   kSpeed / 60.f + .001f,
           "Passage interrupted or feet jumped");
      Need(place_==from || place_==to,"The lane crossed a third district on the way from "+from+" to "+to);
      Need(eye.distance(eye_)<.30f && model==model_.get() && hero==model_->hero,"Camera jumped or world was replaced");
    }
    Need(place_==to && feet_.distance(Here().hub)<.04f,"Did not arrive at "+to);
    checked_roads_.emplace(from,to);
    Check(true,from+" -> "+to+" continuous player, camera and resident mesh");
    UpdateScene();
  }
  void CheckRulesWalk() {
    using S=act::Screen;
    using Phase=MapTransition::Phase;
    auto settle=[&](bool stop_at_reward=false) {
      for (int i = 0; i < 240 && (mode_ == Mode::kApproaching || mode_ == Mode::kEntering); ++i)
        Advance(.10f);
      Need(mode_ != Mode::kApproaching && mode_ != Mode::kEntering, "Battle approach did not settle");
      for (int i=0;i<420 && run_.stage==1 && run_.screen!=S::Map;++i) {
        Need(run_.screen!=S::Lost,"Rules smoke lost a battle");
        if (stop_at_reward && run_.screen==S::Reward) { UpdateScene(); return; }
        const auto action=act::Recommend(run_);
        switch (action.type) {
          case act::Input::Cast:
            Command(BattleStage::kEnemy+std::max(0,action.target));
            battle_->Number(run_,action.index);
            AfterCommand();
            break;
          case act::Input::EndTurn: Command(BattleStage::kEnd); break;
          case act::Input::Drink:
            if (action.target>=0) Command(BattleStage::kEnemy+action.target);
            Command(BattleStage::kPotion+action.index);
            Command(BattleStage::kUsePotion);
            break;
          case act::Input::Option: Command(BattleStage::kChoice+action.index); break;
          default: Need(false,"Unexpected combat action");
        }
      }
      Advance(.8f);
      Need(run_.screen==S::Map || run_.stage==2,"Modal did not settle");
    };
    constexpr int kBoundaryCheck = 7;
    auto cross=[&](const std::string& to) {
      const int ap=Rules().remaining_ap();
      const auto steps=run_.path.size();
      const bool clicked=!smoke_map_target_.empty();
      const auto from=place_;
      if (clicked) {
        Need(std::exchange(smoke_map_target_, {})==to && !overview_->Visible() && !route_.empty(),
             "Native 3D model click failed to begin travel");
        Advance(.14f);
      } else Need(WalkTo(to),"Rules route rejected: "+to);
      for (int i=0;i<3600 && mode_==Mode::kExplore && route_index_<route_.size();++i)
        Tick(1.f/60);
      Need(place_==to && Rules().current()==chapter_.Id(to) && run_.path.size()==steps+1 &&
            Rules().remaining_ap()==std::max(0,ap-1),"District entry consumes exactly one AP");
      if (clicked)
        Check(true,"Native 3D route click closes map and reaches "+to+" via the resident world");
      Check(true,"Travel "+from+" -> "+to+"; AP "+std::to_string(ap)+" -> "+
                 std::to_string(Rules().remaining_ap()));
    };
    auto marker=[&](int slot) {
      const auto it=std::find_if(markers_.begin(),markers_.end(),
                                  [&](const Marker& m) { return m.slot==slot; });
      Need(it!=markers_.end(),"Missing world interaction");
      WalkToMarker(static_cast<int>(it-markers_.begin()));
      for (int i=0;i<2400 && mode_==Mode::kExplore && route_index_<route_.size();++i)
        Tick(1.f/60);
      Need(mode_ == Mode::kApproaching || mode_ == Mode::kEntering, "World interaction did not start");
      Check(true,"Native interaction at "+place_+" (slot "+std::to_string(slot)+")");
    };
    auto capture_hover=[&](bool full) {
      int target=-1,best=-1;
      for (int id=0;id<25;++id) {
        const auto intel=act::TownNodeIntel(run_,id);
        if (!intel) continue;
        const int score=(intel->has_event_or_chest ? 3 : 0)+(intel->has_enemy ? 2 : 0);
        if (score>best) { target=id; best=score; }
      }
      Need(target>=0 && act::TownNodeIntel(run_,target)->full.has_value()==full,"Intel gating");
      MoveMapMouse(overview_->Pin(Rules().config().nodes[target].key));
      Need(overview_->HoveredNode() == target, "Native cursor missed the exact map pin");
      Need(overview_->Card().full==full && !overview_->Card().title.empty(),"Wrong native intel card tier");
      Advance(.14f);
    };
    switch (phase_check_) {
      case 0:
        Need(place_=="start" && Rules().remaining_ap()==10,"Starting conditions");
        if (!smoke_open_cover_sampled_) {
          const auto start = feet_;
          const auto exit = Here().exits.front().route.front();
          const Vec2 direction = (exit - start).getNormalized();
          const Vec2 input(right_.x * direction.x - right_.z * direction.y,
                           right_.z * direction.x + right_.x * direction.y);
          constexpr float dt = 1.f / 60;
          Walk(input, dt);
          const float normal = start.distance(feet_);
          SetPoint(start);
          KeyEvent(Key::KEY_LEFT_SHIFT, true);
          Walk(input, dt);
          const float sprint = start.distance(feet_);
          SetPoint(start);
          KeyEvent(Key::KEY_LEFT_SHIFT, false);
          Walk(input, dt);
          Need(normal > .01f && std::abs(sprint / normal - 2.f) < .001f &&
                   std::abs(start.distance(feet_) / normal - 1.f) < .001f,
               "Town free movement failed left Shift 2x and release 1x");
          SetPoint(start);
          Check(!overview_->Cold() && overview_->WeatherCount() == 0,
                "Town sprint 2x and release 1x; no glacier weather");
          const auto eye = eye_, forward = forward_;
          Tap(Key::KEY_M);
          Advance(.110f);
          Need(map_transition_.Current()==Phase::kOpenCover && !overview_->Visible() &&
                   camera_->isVisible() && eye_.y>eye.y+.5f && forward_.y>forward.y &&
                   hud_->getOpacity()>0 && hud_->getOpacity()<127 && curtain_->isVisible(),
               "Opening cover must lift exploration and fade its HUD before cutting");
          Tap(Key::KEY_M);
          Tap(Key::KEY_ESCAPE);
          ClickMapMouse({870, 507});
          Need(map_transition_.Current()==Phase::kOpenCover,"Input re-entered the open cover");
          smoke_open_cover_sampled_ = true;
          SaveFrame("00a-transition-open-cover.png", false);
          return;
        }
        if (!smoke_open_reveal_sampled_) {
          Advance(.090f);
          Need(overview_->Intro() && overview_->Angle()==45 && overview_->Unfold()<.000001f &&
                   overview_->RollerX(0)==-wartable::kRoller &&
                   overview_->RollerX(1)==wartable::kRollerStart && curtain_->getOpacity()==255 &&
                   !camera_->isVisible(), "First M must cut at peak to the folded 45 degree position");
          Advance(.085f);
          Tap(Key::KEY_SPACE);
          Tap(Key::KEY_M);
          Tap(Key::KEY_ESCAPE);
          MoveMapMouse({901, 516});
          MapMouseButton(GLFW_PRESS);  // Hold across the unlock; release must not close the map.
          Need(map_transition_.Current()==Phase::kOpenReveal && overview_->Intro() &&
                   overview_->Angle()==45 && overview_->Unfold()>0 && curtain_->getOpacity()<255,
               "Fade must reveal a moving roll, with keyboard and mouse locked");
          Check(true,"Open cover lifts exploration; peak cuts once; opening reveal runs with the unroll");
          smoke_open_reveal_sampled_ = true;
          SaveFrame("00b-transition-open-reveal.png", false);
          return;
        }
        Advance(.357f);
        MapMouseButton(GLFW_RELEASE);
        Need(map_transition_.Current()==Phase::kDesk && !curtain_->isVisible(),
             "Initial reveal must unlock without replaying a blocked mouse press");
        Need(overview_->Angle()==45 && std::abs(overview_->Unfold()-.45f)<.015f &&
                 overview_->RollerX(0)==-wartable::kRoller &&
                 overview_->RollerX(1)>wartable::kRollerStart &&
                 overview_->UnrollX()==overview_->RollerX(1), "Mid-roll front and axle diverged");
        Check(true, "First M: fixed left axle and rightward paper contact line at 45% progress");
        SaveFrame("00-wartable-unrolling-mid.png");
        return;
      case 1:
        Advance(.513f);
        Need(overview_->Intro() && overview_->Angle()<45.02f && overview_->Unfold()==1 &&
                 overview_->RollerX(0)==-wartable::kRoller &&
                 overview_->RollerX(1)==wartable::kRoller, "Paper must open fully before the tilt");
        Check(true, "Right axle reaches +2.02m after a 0.95s unroll at the cinematic angle");
        Check(true, overview_->UsesScrollArt() ? "Textured scroll_sheet.obj" : "Procedural 3D scroll sheet");
        Check(true, "Three world-space cloud layers; authored puff variants: " +
                        std::to_string(overview_->CloudArtVariants()));
        Check(true, "Independent landmark OBJs: " + std::to_string(overview_->IndependentMiniatures()) +
                        "; textured: " + std::to_string(overview_->TexturedMiniatures()) +
                        "; manifest table_pos: " + std::to_string(overview_->AuthoredPositions()));
        for (int id : Rules().selected_zones()) {
          const auto& zone = Rules().config().blockade_zones[id];
          Check(true, zone.id + (overview_->UsesDisasterArt(id) ? " textured disaster OBJ + particles"
                                                               : " procedural disaster mesh + particles"));
        }
        Check(true, "Textured OBJ blockade placements: " + std::to_string(props_->TexturedBlockades()));
        SaveFrame("01-wartable-intro-45deg.png");
        return;
      case 2:
        Advance(1.05f);
        Need(!overview_->Intro() && overview_->Angle()==70,"Intro did not finish at operation camera");
        Check(true,"First opening completes at 70 degrees");
        SaveFrame("02-wartable-topdown.png");
        return;
      case 3: {
        capture_hover(false);
        Check(true, "Native GLFW cursor selects the exact 3D model and opens BasicIntel");
        SaveFrame("03-wartable-hover-intel.png");
        return;
      }
      case 4: {
        Tap(Key::KEY_R);
        Advance(.67f);
        Need(overview_->Angle()==45,"R did not reach cinematic angle");
        Tap(Key::KEY_R);
        Advance(.67f);
        Need(overview_->Angle()==70,"R did not return to operation angle");
        Check(true,"R switches both perspective cameras smoothly");
        bool found = false;
        auto zones=Rules().selected_zones();
        std::stable_sort(zones.begin(),zones.end(),[&](int a,int b) {
          const auto fire=[&](int id) {
            return wartable::DisasterTheme(Rules().config().blockade_zones[id]).effect==
                   wartable::Disaster::kFire;
          };
          return fire(a)>fire(b);
        });
        for (int id : zones) {
          MoveMapMouse(overview_->BlockadeCentre(id));
          if (overview_->HoveredBlockade() == id) { found = true; break; }
        }
        Need(found && !overview_->Card().rows.empty() &&
             overview_->Card().rows[0].find("无法通行")!=std::string::npos,
             "Native cursor missed the blockade warning");
        Check(true, "Native 3D cursor opens an impassable disaster warning");
        Advance(.12f);
        SaveFrame("04-wartable-hover-disaster.png");
        return;
      }
      case 5: {
        const auto eye = overview_->Eye();
        Tap(Key::KEY_ESCAPE);
        Advance(.075f);
        Need(map_transition_.Current()==Phase::kCloseCover && overview_->Eye().y>eye.y+.06f,
             "Ordinary close must lift the desk lens before the cut");
        Advance(.25f);
        Need(!map_transition_.Active() && !overview_->Visible(),"Escape did not return to town");
        run_.player.relics.push_back(act::Relic::ScoutGlass);
        ClickMapMouse({870, 507});
        Advance(.20f);
        Need(overview_->Visible() && !overview_->Intro() && overview_->Angle()==70 &&
                 overview_->Eye().y>eye.y+.26f, "Reopening must start from a raised 70 degree shot");
        Advance(.11f);
        Need(overview_->Eye().y>eye.y+.025f && overview_->Eye().y<eye.y+.08f,
             "Reopen lens did not ease towards its operation pose");
        Advance(.14f);
        Need(!map_transition_.Active() && overview_->Eye().distance(eye)<.0001f,
             "Raised camera did not return to the original operation pose");
        Check(true,"Escape lifts the desk to close; HUD click reopens and settles at 70 degrees without replay");
        capture_hover(true);
        SaveFrame("10-wartable-scoutglass.png");
        return;
      }
      case 6: {
        const auto& cfg = Rules().config();
        const auto it = std::find_if(cfg.nodes.begin(), cfg.nodes.end(), [&](const auto& node) {
          const auto id = chapter_.Id(node.key);
          return !Rules().blocked_nodes()[id] &&
                 Rules().visibility()[id] == exploration::VisibilityState::kUnseen &&
                 Rules().plans()[id].Guarded();
        });
        Need(it != cfg.nodes.end(), "Missing guarded unseen hover fixture");
        Need(!act::TownNodeIntel(run_, chapter_.Id(it->key)), "Scoutglass leaked unseen intel");
        MoveMapMouse(overview_->Pin(it->key));
        Need(overview_->HoveredNode() == chapter_.Id(it->key), "Native cursor missed hidden open pin");
        Need(overview_->Card().title=="迷雾笼罩" &&
             overview_->Card().rows==std::vector<std::string>{"未探明区域"},
             "Live HUD leaked intel from a guarded unrevealed node");
        UpdateScene();
        Check(true, "Guarded unseen cell with Scoutglass has no tactical intel");
        SaveFrame("11-wartable-unseen-scoutglass.png");
        return;
      }
      case kBoundaryCheck: {
        int best=100;
        const exploration::BlockedBoundaryPortal* portal=nullptr;
        for (const auto& p : Rules().blocked_boundary_portals()) {
          const auto path=Rules().ShortestPath(Rules().current(),p.open_node);
          if (path.empty() || path.size()>=static_cast<size_t>(best) ||
              std::any_of(path.begin(),path.end(),[&](int n) {
                return n==Rules().config().boss || Rules().plans()[n].Guarded();
              })) continue;
          best=static_cast<int>(path.size());
          portal=&p;
        }
        Need(portal!=nullptr,"No unguarded boundary within reach; use a different smoke seed");
        const auto path=Rules().ShortestPath(Rules().current(),portal->open_node);
        if (smoke_map_target_.empty()) {
          run_.player.relics.pop_back();  // The remaining smoke plays the unmodified run.
          ClickMapMouse({901, 516});
          Need(map_transition_.Current()==Phase::kCloseCover,"Close button did not start transition");
          Advance(.33f);
        }
        if (smoke_map_target_.empty() && path.size()>1) {
          Tap(Key::KEY_M);
          Advance(.45f);
          Need(overview_->Visible() && !overview_->Intro() && overview_->Angle()==70,
               "Reopened map did not enter operation camera for the native route");
          smoke_map_target_ = Rules().config().nodes[path[1]].key;
          const auto desk_eye = overview_->Eye();
          const auto feet = feet_;
          ClickMapMouse(overview_->Pin(smoke_map_target_));
          Advance(.095f);
          Need(map_transition_.Current()==Phase::kCloseCover && overview_->Visible() &&
                   overview_->Eye().y<desk_eye.y-.13f && route_.empty() && feet_==feet,
               "Landmark must lower the desk lens before travel begins");
          Tap(Key::KEY_M);
          Tap(Key::KEY_ESCAPE);
          ClickMapMouse({901, 516});
          Need(map_transition_.Current()==Phase::kCloseCover,"Input re-entered the close cover");
          Advance(.055f);
          Need(map_transition_.Current()==Phase::kCloseReveal && !route_.empty() && feet_==feet &&
                   !overview_->Visible() && camera_->isVisible() && curtain_->getOpacity()==255,
               "Peak must hand off directly to resident town and schedule its road");
          Advance(.064f);
          Need(feet_.distance(feet)>.05f && map_transition_.Active() && curtain_->isVisible() &&
                 hud_->getOpacity()>0, "Walker and HUD must animate under the closing reveal");
          Check(true,"Landmark close focuses, ignores repeated input and starts walking on the reveal");
          SaveFrame("00c-transition-close-return.png", false);
          return;
        }
        for (size_t i=1;i<path.size();++i) cross(Rules().config().nodes[path[i]].key);
        const auto& closed=Rules().config().nodes[portal->blocked_node].key;
        const auto& passage=blockade_slots_.at(portal->edge);
        const auto own=[&](Vec2 p) { return chapter_.GridDistrict(place_)==walk_->District(p); };
        Vec2 approach=passage.end-passage.outward*.55f;
        if (!own(approach) || !walk_->Free(approach))
          approach=passage.end-passage.outward*1.10f;
        const int ap=Rules().remaining_ap(), here=Rules().current();
        Need(!WalkTo(closed) && !CanEnter(passage.end+passage.outward*.25f),
             "Map or native crossing allowed blockade");
        auto way=walk_->Path(feet_,approach,own);
        Need(!way.empty(),"Blocked approach cannot be reached");
        TravelTo(approach);
        const auto d=passage.outward;
        for (int i=0;i<40;++i) Walk({right_.x*d.x-right_.z*d.y,right_.z*d.x+right_.x*d.y},1.f/60);
        Need(Rules().current()==here && Rules().remaining_ap()==ap,"Physical blockade consumed AP");
        Tap(Key::KEY_M); Advance(.45f);
        Need(overview_->Hit(overview_->Pin(closed)).empty(),"Blocked map pin appears clickable");
        Tap(Key::KEY_M); Advance(.33f);
        Check(true,"Boundary portal rejects map selection and physical motion without spending AP");
        UpdateScene();
        SaveFrame("12-native-blockade.png");
        return;
      }
      case 8: {
        int best=100, guard=-1;
        for (int n=0;n<25;++n) {
          const auto path=Rules().ShortestPath(Rules().current(),n);
          if (!Rules().plans()[n].Guarded() || path.empty() || path.size()>=static_cast<size_t>(best))
            continue;
          best=static_cast<int>(path.size());
          guard=n;
        }
        Need(guard>=0,"No visible guard fixture");
        const auto path=Rules().ShortestPath(Rules().current(),guard);
        for (size_t i=1;i<path.size();++i) cross(Rules().config().nodes[path[i]].key);
        Need(mode_==Mode::kExplore && props_->size()>0,"No native enemy formation before fight");
        TravelTo(Spot(Staging().hero_spot));
        UpdateScene();
        SaveFrame("05-native-enemy-standees.png");
        return;
      }
      case 9: {
        auto* stage=scenery_;
        const auto before=eye_;
        const auto before_forward = forward_;
        const auto before_distance = distance_;
        marker(-1);
        for (int i = 0; mode_ == Mode::kApproaching && i < 300; ++i) Advance(1.f/60);
        Need(mode_ == Mode::kEntering && camera_blend_ == 0, "Missing unpanned opening frame");
        const auto opening_eye = eye_;
        const auto opening_forward = forward_;
        const auto opening_distance = distance_;
        Need(before.distance(opening_eye) < .16f && before_forward.distance(opening_forward) < .008f &&
             std::abs(before_distance-opening_distance) < .09f, "Explore to battle camera cut");
        for (int i = 0; i < 40 && mode_ == Mode::kEntering; ++i) {
          Advance(1.f/60);
          Need(forward_.distance(opening_forward) < .0001f &&
               std::abs(distance_-opening_distance) < .0001f &&
               std::abs(eye_.y-opening_eye.y) < .0001f && eye_.distance(opening_eye) < 1.86f,
               "Combat camera may only pan gently in the horizontal plane");
        }
        Need(mode_ == Mode::kFight && run_.screen == S::Fight && camera_blend_ == 1 &&
             feet_.distance(Spot(Staging().hero_spot)) < .001f && scenery_ == stage &&
             pass_->isVisible() && props_->size() == run_.fight.foes.size(),
             "Fight must keep resident world, staged hero and real foes");
        const auto hero = camera_->projectGL({feet_.x, model_->Ground(feet_), -feet_.y});
        Need(hero.y > 151 && hero.y < 390, "Hero outside combat safe area");
        for (const auto& foe : ProjectFoes())
          Need(foe.body.getMinY() > 139 && foe.top.y < 463, "Enemy outside combat safe area");
        const auto body=ProjectFoes().front().body;
        Need(battle_->Hit({body.getMidX(),body.getMidY()})==BattleStage::kEnemy,
             "Projected standee can't be clicked as a target");
        Check(true,"Combat keeps exploration angle and distance; horizontal pan only; standees above hand");
        SaveFrame("06-native-battle-exploration-view.png");
        return;
      }
      case 10:
        settle(true);
        Need(run_.screen==S::Reward,"Missing native reward overlay");
        SaveFrame("07-native-reward.png");
        return;
      case 11:
        settle();
        Need(mode_==Mode::kExplore && camera_blend_==0 && props_->size()==0,
             "Missing return to exploration or guards remain");
        Check(true,"Reward card commits and view settles in place; defeated standees disappear");
        for (int i=0;i<80 && run_.stage==1;++i) {
          const auto action=act::Recommend(run_);
          if (action.type==act::Input::Route) cross(Rules().config().nodes[action.index].key);
          else if (action.type==act::Input::Interact) marker(action.index);
          else Need(false,"Expected a native route or landmark");
          if (mode_!=Mode::kExplore) settle();
        }
        Need(Rules().phase()==exploration::Phase::kWon && run_.stage==2,"Native Act 1 victory");
        Check(true,"Northgate victory; owned relics "+std::to_string(run_.player.relics.size()));
        SaveFrame("08-native-northgate-victory.png");
        return;
      case 12: {
        run_ = act::StartTown(run_.seed);
        mode_ = Mode::kExplore;
        place_ = Rules().config().nodes[Rules().current()].key;
        SetPoint(Here().hub);
        RefreshSigns();
        Tap(Key::KEY_M);
        Advance(.45f);
        Need(overview_->Visible() && !overview_->QuickMove(), "Town quick mode default changed");
        ClickMapMouse(WarTable::QuickButtonCenter());
        Need(overview_->QuickMove(), "Town mouse did not set quick mode");
        Tap(Key::KEY_F);
        Need(!overview_->QuickMove(), "Town F did not clear quick mode");
        Tap(Key::KEY_F);
        const auto legal = Rules().GetLegalMoves();
        const auto safe = std::find_if(legal.begin(), legal.end(),
            [&](int node) { return !Rules().plans()[node].Guarded(); });
        Need(safe != legal.end(), "No safe quick target for town smoke");
        const auto target = Rules().config().nodes[*safe].key;
        const auto p = overview_->Pin(target);
        ClickMapMouse(p);
        Need(overview_->Hopping() && Rules().remaining_ap() == 9 && place_ == target &&
                 feet_.distance(Here().hub) < .001f, "Town hop failed to commit real AP and feet");
        Advance(.18f);
        Need(overview_->Hopping() && overview_->Visible(), "Town safe hop cut early");
        Advance(.20f);
        Need(!overview_->Hopping() && overview_->Visible(), "Town safe hop did not stay on map");
        Tap(Key::KEY_ESCAPE);
        Advance(.34f);
        Need(!overview_->Visible() && feet_.distance(Here().hub) < .001f,
             "Town map close lost the fast landing");
        Check(true, "Town native mouse/F toggle and safe quick travel keep the same resident world");
        ++phase_check_;
        return;
      }
      default:
        result_=0;
        Director::getInstance()->end();
    }
  }
  void InspectSeams() {
    struct View { float x, y, yaw; const char* file; };
    static const View views[] = {
      {27.0f, -5.8f, 0.f, "01-east-houses.png"},
      {19.45f, 2.95f, 0.f, "02-upper-market.png"},
      {12.16f, 8.94f, 0.f, "03-guard-steps.png"},
      {9.9f, -1.5f, -30.f, "04-road-fork.png"},
      {3.6f, -.8f, 0.f, "05-forge-yard.png"},
      {-18.15f, 28.1f, 0.f, "06-plaza-north.png"},
      {27.0f, -5.8f, 30.f, "07-east-return.png"},
      {18.9f, 6.35f, 30.f, "08-market-shoulder.png"},
      {7.80f, 33.50f, 0.f, "09-viaduct-gorge.png"},
      {34.10f, 21.93f, 0.f, "10-lower-ward-landing.png"},
      {30.06f, 30.70f, 0.f, "11-joined-upper-court.png"},
      {19.85f, 32.94f, -30.f, "12-bridge-abutment.png"},
    };
    const int count = static_cast<int>(sizeof(views) / sizeof(views[0]));
    if (phase_check_ == count) {
      // Exercise the third slot as well as the usual two-enemy formation.
      static const auto encounter = [] {
        auto formation = act::ValleyEncounter("river_horn_raid");
        formation.formation.push_back({"VALLEY_PATROL"});
        return formation;
      }();
      place_ = "sTop";
      yaw_ = yaw_goal_ = 0;
      RefreshSigns();
      SetPoint(Spot(Staging().hero_spot));
      run_.encounter = &encounter;
      run_.fight = act::BeginFight(run_.player, encounter, run_.seed);
      run_.screen = act::Screen::Fight;
      BeginEncounter();
      for (int i = 0; mode_ == Mode::kApproaching && i < 300; ++i) Advance(1.f / 60);
      Need(mode_ == Mode::kEntering && camera_blend_ == 0, "Missing upper stair approach");
      SaveFrame("13-stair-opening.png");
      return;
    }
    if (phase_check_ == count + 1) {
      Advance(.22f);
      Need(std::abs(camera_blend_ - .5f) < .001f, "Upper stair pan midpoint");
      SaveFrame("14-stair-pan.png");
      return;
    }
    if (phase_check_ == count + 2) {
      Advance(.23f);
      Need(mode_ == Mode::kFight && camera_blend_ == 1 && ProjectFoes().size() == 3,
           "Upper stair combat formation");
      for (const auto& foe : ProjectFoes())
        Need(foe.body.getMinY() > 139 && foe.top.y < 463, "Stair foe outside combat safe area");
      Check(true, "Upper landing three-enemy formation through opening, half pan and battle");
      SaveFrame("15-stair-formation.png");
      return;
    }
    if (phase_check_ >= count) {
      result_ = 0;
      Director::getInstance()->end();
      return;
    }
    const auto& v = views[phase_check_];
    show_hud_ = false;
    guard_alive_ = false;
    yaw_ = yaw_goal_ = v.yaw;
    SetPoint({v.x,v.y}); UpdateScene(); SaveFrame(v.file);
  }
  void WalkChecks() {
    switch(phase_check_) {
      case 0:
        show_hud_=false;guard_alive_=false;UpdateScene();SaveFrame("01-forge.png");return;
      case 1:
        Cross("market");SaveFrame("02-market.png");return;
      case 2:
        Cross("post");SaveFrame("03-watch.png");return;
      case 3:
        Cross("forge");Cross("bridge");TravelTo({-11.9f,-3.58f});SaveFrame("04-river.png");return;
      case 4:
        Advance(.77f);SaveFrame("05-river-running.png");return;
      case 5:
        TravelTo({-7.95f,-2.58f});
        Hold(Key::KEY_D,.76f); Need(place_=="forge","Keyboard bridge exit");
        Hold(Key::KEY_A,.80f); Need(place_=="bridge","Keyboard bridge return");
        Check(true,"Keyboard crosses the same bridge in both directions without a zone cut");
        Cross("sTop");
        for(int k=0;k<15;++k) {
          const Vec2 t(-15.45f,5.49f-4.52f+1.44f+(k+.49f)*.39f);
          TravelTo(t);
          Need(std::abs(model_->Ground(feet_)-(.48f+.168f*(k+1)))<.006f,"Stair rise mismatch");
        }
        Check(true,"15 individual treads, 2.52 m total rise");SaveFrame("06-stair.png");return;
      case 6:
        Cross("boss");SaveFrame("07-fountain.png");return;
      case 7: {
        Need(!walk_->Free({-16.65f,19.f}) && !walk_->Free({-12.95f,-7.25f}),"Basin or millrace is walkable");
        for(int k=0;k<=72;++k) {
          float a=-1.5707963f+6.2831853f*k/72;
          Vec2 p(-16.65f+5.18f*std::cos(a),19.f+5.18f*std::sin(a));
          if(k==0)TravelTo(p);
          else {Need(walk_->Clear(feet_,p),"Blocked ring"); TravelTo(p);}
        }
        Check(true,"Unbroken 360 degree circuit around the fountain, basin and wheel excluded");
        Cross("high_chapel");SaveFrame("08-belfry.png");return;
      }
      case 8:
        Cross("sTop");Cross("high_chapel");Cross("boss");Cross("sTop");Cross("bridge");
        Cross("forge");Cross("post");Cross("market");Cross("forge");Cross("market");
        Check(checked_roads_.size()>=16,"Original districts still connected in both directions");
        run_.encounter = &act::ValleyEncounter("river_horn_raid");
        run_.fight = act::BeginFight(run_.player, *run_.encounter, run_.seed);
        run_.screen = act::Screen::Fight;
        BeginEncounter();
        for (int i = 0; i < 240 && mode_ != Mode::kFight; ++i) Advance(.10f);
        Need(mode_ == Mode::kFight, "Market formation did not start");
        SaveFrame("09-market-battle.png");
        return;
      case 9:
        Need(screen_->isVisible() && pass_->isVisible(),"Resident 3D battle stage");
        SaveFrame("10-resident-battle.png");return;
      case 10:
        Tap(Key::KEY_ESCAPE);Advance(.7f);
        Check(mode_==Mode::kExplore && place_=="market","Resident battle and return");
        show_hud_=true;Tap(Key::KEY_M);Advance(.46f);SaveFrame("11-map.png");return;
      case 11:
        if(overview_->Visible()) { ToggleMap(); Advance(.33f); }
        guard_alive_=false; show_hud_=false;
        Cross("south"); SaveFrame("12-south-gate.png"); return;
      case 12:
        Cross("toll"); SaveFrame("13-grain-levy.png"); return;
      case 13:
        Cross("start"); SaveFrame("14-outer-crossroads.png"); return;
      case 14:
        Cross("barn"); SaveFrame("15-threshing-barn.png"); return;
      case 15:
        TravelTo({2.048f,-50.080f});
        Need(std::abs(model_->Ground(feet_)-(-.48f+.426f))<.012f,"Grain stair landing height");
        // The refreshed collision mesh reserves the back of the granary for sacks.
        VisitTread({2.419f, -48.783f}, -.052f, .60f);
        Need(feet_.y > -49.36f, "Did not pass the barn doors");
        TravelTo(Here().hub);
        Check(true,"Three separate 142 mm risers, entered the barn and returned through open doors");
        Cross("wood"); SaveFrame("16-ferry-east.png"); return;
      case 16:
        Cross("dock"); SaveFrame("17-river-wharf.png"); return;
      case 17:
        TravelTo({-25.0f,-43.38f});
        for(int i=0;i<9;++i) {
          TravelTo({-24.10f+(i+.5f)*.36f,-43.38f});
          Need(std::abs(model_->Ground(feet_)-(.18f-(i+1)*.16f))<.013f,"Lower wharf tread height");
        }
        TravelTo({-17.45f,-42.65f}); Check(true,"Nine 160 mm risers down to cargo berth");
        SaveFrame("18-loading-berth.png"); return;
      case 18:
        TravelTo(Here().hub); Cross("watergate"); SaveFrame("19-old-water-gate.png"); return;
      case 19:
        Cross("mill"); SaveFrame("20-broken-sail-mill.png"); return;
      case 20:
        TravelTo({-32.05f,-34.20f});
        for(int i=0;i<6;++i) {
          VisitTread({-32.05f, -34.f + (i + .5f) * .54f}, .56f + .14f * (i + 1), .38f);
          Need(std::abs(model_->Ground(feet_)-(.56f+.14f*(i+1)))<.012f,"Malt stair tread height");
        }
        TravelTo({-32.12f,-28.95f}); Check(true,"Six 140 mm steps connect mill yard to the upper lane");
        SaveFrame("21-malt-stair.png"); return;
      case 21:
        TravelTo(Here().hub);
        Cross("dock"); Cross("mill"); Cross("watergate");
        Cross("wheel"); SaveFrame("22-riverbend-mill.png"); return;
      case 22:
        Cross("homes"); SaveFrame("23-west-houses.png"); return;
      case 23:
        TravelTo({-34.23f,3.02f});
        for(int i=0;i<7;++i) {
          TravelTo({-34.23f,3.24f+(i+.5f)*.48f});
          Need(std::abs(model_->Ground(feet_)-(1.85f+.16f*(i+1)))<.012f,"Residential stair height");
        }
        TravelTo({-34.23f,7.09f}); SaveFrame("24-hill-landing.png"); return;
      case 24:
        TravelTo(Here().hub); Cross("boss"); Cross("homes"); Cross("watergate"); Cross("homes");
        Cross("wheel");
        TravelTo({-20.74f,-8.23f});
        for(int i=0;i<7;++i) {
          TravelTo({-20.74f,-8.03f+(i+.5f)*.46f});
          Need(std::abs(model_->Ground(feet_)-(-1.12f+.16f*(i+1)))<.012f,"Mill stair height");
        }
        Check(true,"Seven distinct 160 mm treads on each of the residential and mill stairs");
        TravelTo(Here().hub); Cross("bridge"); Cross("wheel"); Cross("watergate"); Cross("dock");
        Cross("wood"); Cross("barn");
        Cross("start"); Cross("chapel"); SaveFrame("25-wayside-chapel.png"); return;
      case 25:
        TravelTo({44.20f,-43.76f});
        Need(!walk_->Free({42.53f,-44.70f}) && !walk_->Free({45.88f,-44.70f}),"Side wall collision");
        Check(true,"Walked through the open chapel entrance and checked both masonry side walls");
        TravelTo(Here().hub); Cross("orchard"); SaveFrame("26-orchard-terraces.png"); return;
      case 26: {
        const float z0=model_->Ground(feet_);
        TravelTo({53.74f,-25.13f});
        Need(model_->Ground(feet_)>z0+1.0f,"Upper orchard lane grade");
        Check(true,"Walked the upper orchard road and gained elevation at the eastern sill");
        TravelTo({53.79f,-22.42f});
        Need(!walk_->Free({51.82f,-24.43f}) && !walk_->Free({55.69f,-24.43f}),"Gate post collision");
        TravelTo({53.34f,-27.56f});
        Check(true,"Crossed the oak gateway, checked its piers and returned to the orchard");
        SaveFrame("27-orchard-upper.png"); return;
      }
      case 27:
        TravelTo(Here().hub); TravelTo({43.67f,-33.60f}); TravelTo(Here().hub);
        Cross("eastgate"); TravelTo({53.72f,-26.38f}); SaveFrame("28-east-orchard-gate.png"); return;
      case 28:
        TravelTo({53.80f,-22.10f}); Cross("store"); SaveFrame("29-storehouse-row.png"); return;
      case 29:
        TravelTo({44.08f,.85f});
        for (int i=0;i<3;++i) {
          TravelTo({44.08f,1.11f+(i+.5f)*.36f});
          Need(std::abs(model_->Ground(feet_)-(1.12f+.145f*(i+1)))<.012f,"Loading step height");
        }
        TravelTo({44.08f,2.65f});
        Need(std::abs(model_->Ground(feet_)-1.555f)<.012f,"Packing hall apron");
        TravelTo(Here().hub); TravelTo({51.72f,2.67f});
        for(int i=0;i<8;++i) {
          TravelTo({51.72f,2.98f+(i+.5f)*.46f});
          Need(std::abs(model_->Ground(feet_)-(1.12f+.1575f*(i+1)))<.012f,"Warehouse stair height");
        }
        TravelTo({51.36f,8.37f}); Check(true,"Three loading steps and eight warehouse street treads match the rendered stone");
        SaveFrame("30-upper-street.png"); return;
      case 30:
        TravelTo(Here().hub); Cross("post"); Cross("store"); Cross("market");
        Cross("store"); Cross("eastgate"); Cross("orchard"); Cross("chapel"); Cross("start"); Cross("toll"); Cross("south"); Cross("market");
        Cross("post");
        TravelTo({41.75f,31.1f}); TravelTo({41.72f,34.06f});
        for(int i=0;i<17;++i){
          Vec2 tread(41.39f-.26f*i,34.06f);
          TravelTo(tread);
          Need(std::abs(model_->Ground(tread)-(4.66f+.18f*(i+1)))<.025f,"Relocated watch stair rise");
        }
        TravelTo({35.65f,34.06f}); TravelTo({37.02f,34.06f});
        for(int i=16;i>=0;--i)TravelTo({41.39f-.26f*i,34.06f});
        TravelTo({41.72f,34.06f}); TravelTo({41.75f,31.1f}); TravelTo(Here().hub);
        Check(true,"Relocated lookout gallery reached and returned over all 17 timber treads");
        Cross("armory"); SaveFrame("31-upper-armory.png"); return;
      case 31:
        Cross("viaduct"); SaveFrame("32-kings-viaduct.png"); return;
      case 32:
        Cross("falls"); SaveFrame("33-snowmelt-falls.png"); return;
      case 33:
        Cross("northgate"); SaveFrame("34-snowline-pass.png"); return;
      case 34:
        TravelTo({-7.20f,49.49f}); TravelTo({-6.71f,52.12f}); TravelTo(Here().hub);
        Cross("high_chapel"); Cross("northgate"); Cross("viaduct"); Cross("northgate");
        Cross("falls"); Cross("viaduct"); Cross("armory"); Cross("boss"); Cross("armory");
        Cross("store"); Cross("armory"); Cross("post");
        for(const auto& r:chapter_.roads) {
          Need(checked_roads_.count({r.a,r.b}) && checked_roads_.count({r.b,r.a}),"Missing actual crossing: "+r.a+" / "+r.b);
        }
        Check(true,std::to_string(chapter_.roads.size())+" map roads traversed both directions"); 
        result_=0; Director::getInstance()->end(); return;
      default:result_=0;Director::getInstance()->end();return;
    }
  }
  int film_leg_=0,film_rest_=0;
  void CaptureWalk() {
    show_hud_=true;guard_alive_=false;
    if(route_index_>=route_.size() && ++film_rest_>3) {
      film_rest_=0;
      const char* leg[]={"forge","bridge","sTop","boss","high_chapel"};
      if(film_leg_==5){Check(place_=="high_chapel","Uncut market-to-belfry walk");result_=0;Director::getInstance()->end();return;}
      Need(WalkTo(leg[film_leg_++]),"Film route blocked");
    }
    Need(phase_check_<1650,"Walk reel timed out"); RecordFilmFrame();
  }
  void RecordFilmFrame() {
    for (int i = 0; i < 2; ++i) Tick(1.f / 48);
    UpdateScene();
    std::ostringstream file;
    file << std::setw(4) << std::setfill('0') << phase_check_ << ".png";
    SaveFrame(file.str());
  }

  struct Marker {
    int slot;
    Vec2 foot;
    Label* label;
    Color3B color;
    Rect hit;
    int enemy = -1;
  };
  Chapter chapter_;
  act::Run run_;
  std::string place_, destination_, map_press_;
  Node* scenery_ = nullptr;
  DrawNode* title_bg_ = nullptr;
  Label* title_ = nullptr;
  std::unique_ptr<WarTable> overview_;
  MapTransition map_transition_;
  Sprite* curtain_ = nullptr;
  bool map_cut_frame_ = false;
  const TownSurface<Vec2>* walk_ = nullptr;
  std::vector<std::pair<std::string, Label*>> pins_;
  std::vector<Vec2> route_;
  size_t route_index_ = 0;
  bool all_signs_ = false;
  int crossings_ = 0;
  std::unique_ptr<MarketModel> model_;
  std::unique_ptr<TownWorldProps> props_;
  std::map<int,Passage> blockade_slots_;
  std::unique_ptr<BattleStage> battle_;
  Mode mode_ = Mode::kExplore;
  int pressed_ = 0, pressed_marker_ = -1, pending_marker_ = -1;
  Camera* camera_ = nullptr;
  Node* hud_ = nullptr;
  Node* screen_ = nullptr;
  WorldPass* pass_ = nullptr;
  DrawNode* marker_glow_ = nullptr;
  std::vector<Marker> markers_;
  Label* guide_ = nullptr;
  Label* status_ = nullptr;
  Label* sprint_status_ = nullptr;
  Label* road_warning_ = nullptr;
  bool guard_alive_ = false, staged_combat_ = false, show_hud_ = true;
  std::string road_notice_;
  float notice_until_ = 0, camera_blend_ = 0;
  size_t staging_index_ = 0;
  TownCameraPose combat_view_{};
  Vec3 combat_pan_;
  std::vector<Vec2> staging_path_, foe_feet_;
  std::vector<float> foe_opacity_;
  float age_ = 0;
  Vec3 eye_, forward_, right_;
  Vec2 feet_, crossing_offset_;
  float actual_yaw_ = 0, tracked_height_ = 0, yaw_goal_ = 0;
  float distance_ = 26, yaw_ = 0, clock_ = 0, phase_ = 0;
  int row_ = 0, stride_ = 0, warmup_ = 0, phase_check_ = 0;
  bool capture_pending_ = false;
  bool quick_encounter_ = false;
  bool smoke_open_cover_sampled_ = false, smoke_open_reveal_sampled_ = false;
  std::string smoke_map_target_;
  ExplorationKeys keys_;
  fs::path checks_;
  int& result_;
  bool reel_ = false;
};

// An opaque, asset-free scene separates GL generations. Director releases
// the old graph after the last draw. Wait through an autorelease drain
// before purging cached textures and allocating the next world's buffers.
class ChapterLoader final : public Scene {
 public:
  static ChapterLoader* Make(bool snow, std::function<void()> load) {
    auto* scene=new ChapterLoader;
    scene->autorelease();
    if (!scene->init()) throw std::runtime_error("Cannot create chapter cover");
    const auto c=PassageColor(snow);
    scene->addChild(LayerColor::create({c.r,c.g,c.b,255},kWidth,kHeight));
    scene->load_=std::move(load);
    scene->scheduleUpdate();
    return scene;
  }
  void update(float) override {
    if (!shown_) { shown_=true; return; }
    unscheduleUpdate();
    Director::getInstance()->getTextureCache()->removeUnusedTextures();
    FileUtils::getInstance()->purgeCachedEntries();
    load_();
  }
 private:
  bool shown_=false;
  std::function<void()> load_;
};

class App final : public Application {
 public:
  App(fs::path checks, bool reel, std::uint64_t seed, ChapterProfile profile, bool combat,
      ChunkCheck check, int zipline_launch, fs::path shared_assets,
      std::string canyon_desk_fallback, std::array<fs::path,3> packages)
      : packages_(std::move(packages)), checks_(std::move(checks)),
        reel_(reel),
        seed_(seed),
        profile_(profile),
        check_(check),
        combat_(combat),
        zipline_launch_(zipline_launch),
        shared_assets_(std::move(shared_assets)),
        canyon_desk_fallback_(std::move(canyon_desk_fallback)) {}
  void EnableTitle(fs::path home, fs::path probe) {
    menu_home_ = std::move(home);
    menu_probe_ = std::move(probe);
  }
  int status = 1;
  bool applicationDidFinishLaunching() override {
    if (!checks_.empty() || !menu_probe_.empty()) {
      glfwInit();
      glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
      glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    }
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    float width = std::max(640.f, std::min({1440.f, (work.right - work.left) * .92f,
                                            (work.bottom - work.top - 64) * 16.f / 9.f}));
    if (!checks_.empty()) width = reel_ ? 960.f : 1920.f;
    if (check_ == ChunkCheck::kForgeReel) width = 1280.f;
    if (check_ == ChunkCheck::kBattleStaging || !menu_probe_.empty()) width = 1280.f;
    auto context = GLView::getGLContextAttrs();
    context.multisamplingCount = 4;
    GLView::setGLContextAttrs(context);
    const auto make_view = [&] {
      return GLViewImpl::createWithRect(profile_.title, {0, 0, width, width * 9 / 16}, 1, true);
    };
    auto* view = make_view();
    if (!view) {
      context.multisamplingCount = 0;
      GLView::setGLContextAttrs(context);
      view = make_view();
    }
    if (!view) return false;
    auto* d = Director::getInstance();
    d->setOpenGLView(view);
    base_paths_=FileUtils::getInstance()->getSearchPaths();
    FileUtils::getInstance()->addSearchPath(fs::current_path().generic_u8string() + "/", true);
    if (profile_.Chunked() && fs::is_directory(shared_assets_) &&
        shared_assets_ != fs::current_path())
      FileUtils::getInstance()->addSearchPath(shared_assets_.generic_u8string() + "/");
    view->setDesignResolutionSize(kWidth, kHeight, ResolutionPolicy::SHOW_ALL);
    d->setAnimationInterval(1.f / 60);
    d->setProjection(Director::Projection::_2D);
    d->setDisplayStats(false);
    Scene* scene = nullptr;
    if (!menu_home_.empty()) {
      scene = MakeTitle();
    } else if (profile_.Chunked()) {
      scene=MakeChapter(std::nullopt,std::nullopt);
    } else {
      scene = stage_ = new MarketScene(checks_, status, reel_, seed_);
    }
    scene->autorelease();
    if (!scene->init()) {
      stage_ = nullptr;
      canyon_stage_ = nullptr;
      return false;
    }
    d->runWithScene(scene);
    if (checks_.empty() && menu_probe_.empty()) status = 0;
    return true;
  }
  void applicationDidEnterBackground() override {
    if (stage_ && checks_.empty()) stage_->ClearInput();
    if (canyon_stage_ && checks_.empty()) canyon_stage_->ClearInput();
  }
  void applicationWillEnterForeground() override {}

 private:
  fs::path menu_home_, menu_probe_;
  bool probe_launched_ = false;

  void Replace(Scene* scene) {
    scene->autorelease();
    if (!scene->init()) throw std::runtime_error("Cannot initialize scene");
    Director::getInstance()->replaceScene(scene);
  }
  void Caption(const char* text) {
    auto* view = static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView());
    glfwSetWindowTitle(view->getWindow(), text);
  }
  void ChapterFiles(ChapterKind kind) {
    const auto& root = packages_.at(int(kind)-1);
    fs::current_path(root);
    auto* files = FileUtils::getInstance();
    files->setSearchPaths(base_paths_);
    files->addSearchPath(root.generic_u8string()+"/", true);
    if (root != shared_assets_) files->addSearchPath(shared_assets_.generic_u8string()+"/");
    profile_ = Profile(kind);
    canyon_desk_fallback_.clear();
    Caption(profile_.title);
  }
  TitleScene* MakeTitle() {
    Caption("卡组构筑冒险   ·   Deck Adventure");
    auto lan = menu_home_ / "LAN" / "DeckAdventureLAN.exe";
    if (!fs::is_regular_file(lan))
      lan = menu_home_.parent_path() / L"DeckAdventure_局域网联机版" / "DeckAdventureLAN.exe";
    std::array<bool,3> available{};
    for (int i=0;i<3;++i) {
      const auto profile=Profile(static_cast<ChapterKind>(i+1));
      available[i]=!packages_[i].empty() && fs::is_regular_file(packages_[i]/ChunkFile(profile));
    }
    return new TitleScene([this](ChapterKind kind) {
      Director::getInstance()->replaceScene(ChapterLoader::Make(false,[this,kind] {
        ChapterFiles(kind);
        combat_ = true;
        if(menu_probe_.empty())
          seed_=static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
        auto* next = MakeChapter(std::nullopt,std::nullopt);
        Replace(next);
        if(!menu_probe_.empty()) {
          const int wanted=fs::exists(menu_probe_/"chapter3") ? 3 : fs::exists(menu_probe_/"chapter2") ? 2 : 1;
          if(int(kind)!=wanted) throw std::runtime_error("Unexpected start chapter");
          probe_launched_=true;
          next->scheduleOnce([this](float) {
            utils::captureScreen([this](bool ok,const std::string&){
              if(!ok) throw std::runtime_error("Failed to capture first chapter frame");
              canyon_stage_->scheduleOnce([this](float) {
                canyon_stage_->CheckTitleReturn();
              }, .4f, "title.return");
            },(menu_probe_/"07-start.png").u8string());
          },.65f,"title.check");
        }
      }));
    },available,lan,probe_launched_ ? fs::path{} : menu_probe_);
  }
  void ReturnToTitle() {
    auto retired=canyon_stage_->Lifetime();
    canyon_stage_=nullptr;
    Director::getInstance()->replaceScene(ChapterLoader::Make(false,[this,retired] {
      if (!retired.expired()) throw std::runtime_error("Retained chapter under title");
      if (pending_.valid()) pending_.get();
      // Cocos 4's GL backend enables each layout's attributes without
      // disabling the extra attributes from a retired 3D mesh. Detach them
      // before submitting the unlit title geometry on the shared context.
      GLint attributes = 0;
      glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &attributes);
      for (int i = 0; i < attributes; ++i) glDisableVertexAttribArray(i);
      glBindBuffer(GL_ARRAY_BUFFER, 0);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
      glActiveTexture(GL_TEXTURE0);
      auto* title=MakeTitle();
      Replace(title);
      if(probe_launched_) {
        title->scheduleOnce([this](float) {
          std::ofstream(menu_probe_/"verification.txt") << "PASS menu, controls, chapter "
            << int(profile_.kind) << ", retired game and restored title\n";
          status=0;
          Director::getInstance()->end();
        },.12f,"title.done");
      }
    }));
  }

  ChunkChapterScene* MakeChapter(std::optional<act::Run> previous, std::optional<bool> snow) {
    const bool regression=check_==ChunkCheck::kZipline || check_==ChunkCheck::kLive ||
                          (check_==ChunkCheck::kStreaming && profile_.kind==ChapterKind::kGlacierCanyon);
    canyon_stage_=new ChunkChapterScene(profile_,seed_,checks_,status,check_,wartable_external_assets,
                                  zipline_launch_,canyon_desk_fallback_,profile_.Mode(combat_ || regression));
    if (!menu_home_.empty()) canyon_stage_->BindTitle([this] {ReturnToTitle();});
    TerrainBatches prepared;
    if (pending_.valid()) prepared=pending_.get();
    canyon_stage_->BindJourney([this](ChapterKind target,bool cold,std::optional<act::Run> carry) {
      const auto root=packages_.at(int(target)-1);
      if (root.empty()) throw std::runtime_error("Missing chapter package " + std::to_string(int(target)));
      auto retired=canyon_stage_->Lifetime();
      canyon_stage_=nullptr;
      auto* loader=ChapterLoader::Make(cold,[this,target,cold,retired,carry=std::move(carry)]() mutable {
        if (!retired.expired()) throw std::runtime_error("Outgoing chapter still retained");
        const auto started=std::chrono::steady_clock::now();
        ChapterFiles(target);
        auto* next=MakeChapter(std::move(carry),cold);
        next->autorelease();
        if (!next->init()) throw std::runtime_error("Could not enter chapter");
        auto* director=Director::getInstance();
        if (!checks_.empty()) {
          const auto elapsed=std::chrono::steady_clock::now()-started;
          std::ofstream(checks_/"verification.txt",std::ios::app)
              << "PASS retired chapter released, load under cover ms="
              << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() << '\n';
        }
        director->replaceScene(next);
      });
      Director::getInstance()->replaceScene(loader);
    },std::move(previous),snow,std::move(prepared),[this](ChapterKind target) {
      const auto root=packages_.at(int(target)-1);
      if (root.empty()) return false;
      if (!pending_.valid()) {
        const auto profile=Profile(target);
        pending_=std::async(std::launch::async,[profile,root] {
          const auto manifest=streaming::LoadCanyonManifest(root/ChunkFile(profile),*profile.Map());
          return ReadTerrain(root,manifest.manifest);
        });
      }
      return true;
    });
    return canyon_stage_;
  }
  std::future<TerrainBatches> pending_;
  std::array<fs::path,3> packages_;
  std::vector<std::string> base_paths_;
  fs::path checks_;
  MarketScene* stage_ = nullptr;
  ChunkChapterScene* canyon_stage_ = nullptr;
  bool reel_ = false;
  std::uint64_t seed_;
  ChapterProfile profile_;
  ChunkCheck check_;
  bool combat_;
  int zipline_launch_;
  fs::path shared_assets_;
  std::string canyon_desk_fallback_;
};
}  // namespace market

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  namespace fs = std::filesystem;
  SetProcessDPIAware();
  wchar_t path[32768];
  GetModuleFileNameW(nullptr, path, 32768);
  int argc = 0;
  auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  fs::path checks;
  const fs::path module(path), home = module.parent_path();
  auto kind = market::ChapterFromName(module.stem().wstring());
  fs::path assets;
  using market::ChunkCheck;
  auto check = ChunkCheck::kNone;
  bool reel = false, combat = false, legacy=false, seeded = false;
  const auto stem = module.stem().wstring();
  bool menu = argc == 1 && (stem == L"TownWalk" || stem.rfind(L"DeckAdventure",0)==0);
  fs::path menu_probe;
  int zipline_launch = 0;
  auto seed =
      static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
  // Like the chapter launchers, the double-click preview needs no shell script.
  if (argc == 1 && (module.stem() == L"BattlePreview" || module.stem() == L"RewardPreview" ||
                    module.stem() == L"PotionPreview")) {
    check = module.stem() == L"PotionPreview" ? ChunkCheck::kPotionPreview :
            module.stem() == L"RewardPreview" ? ChunkCheck::kRewardPreview : ChunkCheck::kBattlePreview;
    combat = true;
    seed = 3;
  }
  try {
    for (int i = 1; i < argc; ++i) {
      const std::wstring option = argv[i];
      if (option == L"--menu") {menu=true;continue;}
      if (option == L"--demo" || option == L"--legacy-town") {
        kind=market::ChapterKind::kRiverTown;
        legacy=option==L"--legacy-town";
        continue;
      }
      if (option == L"--combat" || option == L"--battle-preview" || option == L"--boss-preview") {
        if (option == L"--battle-preview") check = ChunkCheck::kBattlePreview;
        if (option == L"--boss-preview") check = ChunkCheck::kBossPreview;
        combat = true;
        continue;
      }
      if (i + 1 >= argc) throw std::invalid_argument("Missing TownWalk argument");
      const std::wstring value = argv[++i];
      if (option == L"--menu-checks") {
        menu = true;
        menu_probe = fs::absolute(value);
        fs::create_directories(menu_probe);
      } else if (option == L"--assets") {
        assets = fs::absolute(value);
      } else if (option == L"--chapter") {
        kind = market::ChapterArgument(value);
        legacy=false;
      } else if (option == L"--battle-ui-checks" || option == L"--battle-staging-checks") {
        combat = true;
        check = option == L"--battle-ui-checks" ? ChunkCheck::kBattleUI : ChunkCheck::kBattleStaging;
        checks = fs::absolute(value);
      } else if (option==L"--shortcut-checks") {
        check=ChunkCheck::kShortcuts;
        checks=fs::absolute(value);
      } else if (option==L"--unified-checks" || option==L"--journey-checks") {
        check=option==L"--unified-checks" ? ChunkCheck::kUnified : ChunkCheck::kJourney;
        checks=fs::absolute(value);
      } else if (option == L"--portal-checks" || option == L"--campaign-checks" ||
                 option == L"--zipline-checks" || option == L"--perf-checks" ||
                 option == L"--atmosphere-checks" || option == L"--kinetic-checks" ||
                 option == L"--live-checks") {
        check = option == L"--portal-checks"       ? ChunkCheck::kPortals
                : option == L"--campaign-checks"   ? ChunkCheck::kCampaign
                : option == L"--zipline-checks"    ? ChunkCheck::kZipline
                : option == L"--perf-checks"       ? ChunkCheck::kStreaming
                : option == L"--atmosphere-checks" ? ChunkCheck::kAtmosphere
                : option == L"--kinetic-checks"    ? ChunkCheck::kKinetic
                                                   : ChunkCheck::kLive;
        checks = fs::absolute(value);
      } else if (option == L"--zipline-launch" && (value == L"11" || value == L"16")) {
        zipline_launch = std::stoi(value);
      } else if (option == L"--wartable-assets" && (value == L"auto" || value == L"fallback")) {
        market::wartable_external_assets = value == L"auto";
      } else if (option == L"--seed") {
        size_t end = 0;
        seed = std::stoull(value, &end);
        seeded = true;
        if (value.empty() || value.front() == L'-' || end != value.size())
          throw std::invalid_argument("Expected an unsigned seed");
      } else if (option == L"--smoke" || option == L"--road-checks" || option == L"--seam-checks" ||
                 option == L"--join-checks" || option == L"--capture-walk" ||
                 option == L"--rules-checks") {
        reel = option == L"--capture-walk";
        market::join_checks_only = option == L"--join-checks";
        market::seam_checks = option == L"--seam-checks";
        market::rules_checks = option == L"--rules-checks";
        checks = fs::absolute(value);
      } else {
        throw std::invalid_argument("Unknown TownWalk argument");
      }
    }
    if (menu && (legacy || check!=ChunkCheck::kNone || !checks.empty() || reel))
      throw std::invalid_argument("Run --menu separately from gameplay checks");
    // The original TownWalk QA commands explicitly exercise MarketScene.
    if (kind==market::ChapterKind::kRiverTown && !checks.empty() && check==ChunkCheck::kNone)
      legacy=true;
    if (check == ChunkCheck::kBossPreview && !seeded) seed = 3;
    const auto profile = legacy ? market::LegacyTownProfile() : market::Profile(kind);
    if (check==ChunkCheck::kJourney && !combat)
      throw std::invalid_argument("--journey-checks requires --combat");
    if (check==ChunkCheck::kShortcuts && (combat || !profile.Town()))
      throw std::invalid_argument("--shortcut-checks starts in scenic chapter 1");
    if (check==ChunkCheck::kUnified && combat)
      throw std::invalid_argument("--unified-checks requires scenic mode");
    if (profile.Forge() && reel) check = ChunkCheck::kForgeReel;
    if (profile.Forge() && check == ChunkCheck::kLive) check = ChunkCheck::kPortals;
    if (check == ChunkCheck::kCampaign && !combat)
      throw std::invalid_argument("--campaign-checks requires --combat");
    if ((!checks.empty() && profile.Chunked() != (check != ChunkCheck::kNone)) ||
        ((check == ChunkCheck::kPortals || check == ChunkCheck::kCampaign) && !profile.Forge()) ||
        (check == ChunkCheck::kKinetic && (profile.Town() || combat)) ||
        ((check == ChunkCheck::kAtmosphere || check == ChunkCheck::kForgeReel) &&
         (!profile.Forge() || combat)) ||
        (profile.Forge() && check == ChunkCheck::kZipline))
      throw std::invalid_argument("Wrong checks for the selected chapter");
    if (zipline_launch &&
        (kind != market::ChapterKind::kGlacierCanyon || check != ChunkCheck::kZipline))
      throw std::invalid_argument("--zipline-launch requires chapter 2 checks");
    const auto town_folder = market::Profile(market::ChapterKind::kRiverTown).folder;
    const auto package = [&](const fs::path& base) { return base / profile.folder; };
    const auto has_town = [](const fs::path& root) {
      return fs::is_regular_file(root / "Assets/nodes/town/stage.mesh");
    };
    const auto has_shared = [&](const fs::path& root) {
      return fs::is_regular_file(root / "Assets/traveler.png") &&
             (fs::is_regular_file(root / "Assets/chunks/chunks.json") || has_town(root));
    };
    const auto package_matches = [&](const fs::path& root, market::ChapterProfile wanted) {
      if (!wanted.Chunked()) return has_town(root);
      std::ifstream in(root / (wanted.Town() ? "Assets/chunks/chunks.json" :
                                                "Assets/chunks/chunks_manifest.json"), std::ios::binary);
      if (!in) return false;
      std::string raw((std::istreambuf_iterator<char>(in)), {});
      rapidjson::Document doc;
      doc.Parse(raw.c_str());
      return doc.IsObject() && doc.HasMember("chapter") && doc["chapter"].IsInt() &&
             doc["chapter"].GetInt() == int(wanted.kind);
    };
    const auto matches=[&](const fs::path& root){return package_matches(root,profile);};
    const auto here = fs::current_path();
    // Resolve the portable package list once, before any chdir for a chapter.
    std::ifstream roots(home / "chapter-packages.txt", std::ios::binary);
    auto listed = market::PackageRoots(roots);
    for (auto& root : listed)
      if (root.is_relative()) root = (home / root).lexically_normal();
    if (assets.empty())
      for (const auto& root : listed)
        if (matches(root)) { assets = root; break; }
    if (assets.empty()) {
      for (const auto& root : {home, package(home.parent_path()), here, package(here),
                               package(here.parent_path()), package(home)}) {
        if (matches(root)) {
          assets = root;
          break;
        }
      }
      if (assets.empty()) assets = home;
    } else {
      if (assets.filename().empty() && assets != assets.root_path()) assets = assets.parent_path();
      if (assets.filename() == L"Assets" && fs::is_directory(assets)) assets = assets.parent_path();
      if (!matches(assets) && matches(package(assets))) assets = package(assets);
    }
    fs::path shared = home;
    auto shared_roots = listed;
    shared_roots.insert(shared_roots.end(),
                        {assets.parent_path() / town_folder, home.parent_path() / town_folder, home,
                         here.parent_path() / town_folder});
    for (const auto& root : shared_roots) {
      if (has_shared(root)) {
        shared = root;
        break;
      }
    }
    std::array<fs::path,3> packages;
    for (int i=0;i<3;++i) {
      const auto wanted=market::Profile(static_cast<market::ChapterKind>(i+1));
      if (wanted.kind==kind) { packages[i]=assets; continue; }
      auto candidates=shared_roots;
      candidates.insert(candidates.end(),{assets.parent_path()/wanted.folder,home/wanted.folder,
          home.parent_path()/wanted.folder,here/wanted.folder,here.parent_path()/wanted.folder});
      for (const auto& root : candidates)
        if (package_matches(root,wanted)) { packages[i]=root; break; }
    }
    fs::current_path(assets);
    if (!checks.empty()) {
      fs::create_directories(checks);
      fs::remove(checks / "error.txt");
      std::ofstream(checks / "verification.txt", std::ios::trunc)
          << (check==ChunkCheck::kShortcuts ? "Deck Adventure: native chapter shortcuts and war tables\n"
              : check==ChunkCheck::kUnified || check==ChunkCheck::kJourney ? "Deck Adventure: unified OpenGL journey\n"
              : profile.Forge()        ? "Forge Depths: native OpenGL acceptance\n"
              : profile.Town() && profile.Chunked() ? "River Town V5: OpenGL streaming acceptance\n"
              : check==ChunkCheck::kKinetic ? "Glacier Canyon V5: native suspension bridges\n"
              : check==ChunkCheck::kStreaming ? "Glacier Canyon V5: native streaming acceptance\n"
              : profile.Chunked()    ? "Glacier Canyon: native directed zipline acceptance\n"
              : market::rules_checks ? "River Town Northgate v6: native 3D War Table acceptance\n"
                                     : "River Road: native Cocos2d-x walk and reciprocal joins\n");
    }
    const auto sibling = package(assets.parent_path());
    const auto desk_fallback = profile.Chunked() && assets != sibling
                                   ? (sibling / "Assets/wartable").generic_u8string() + "/"
                                   : std::string{};
    market::App app(checks, reel, seed, profile, combat, check, zipline_launch, shared,
                    desk_fallback, std::move(packages));
    if (menu) app.EnableTitle(home,menu_probe);
    app.run();
    LocalFree(argv);
    return app.status;
  } catch (const std::exception& e) {
    LocalFree(argv);
    if (!menu_probe.empty()) checks=menu_probe;
    if (checks.empty())
      MessageBoxA(nullptr, e.what(), "Deck Adventure", MB_ICONERROR);
    else
      std::ofstream(checks / "error.txt") << e.what();
    return 2;
  }
}
