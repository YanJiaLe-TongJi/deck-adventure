#pragma once

#include <deque>
#include <functional>
#include "chapter_journey.h"

#include "chapter_profile.h"
#include "portal_palette.h"
#include "traversal_plan.h"
#include "canyon_walk_motion.h"
#include "encounter.h"
#include "scene/battle2d/arena.h"
#include "exploration_keys.h"
#include "glfw3.h"
#include "map_curtain.h"
#include "map_transition.h"
#include "town_camera.h"
#include "town_world.h"
#include "wartable.h"

namespace market {
enum class ChunkCheck {
  kNone, kZipline, kStreaming, kLive, kPortals, kCampaign, kAtmosphere, kKinetic, kForgeReel, kUnified, kJourney, kShortcuts,
  kBattlePreview, kRewardPreview, kPotionPreview, kBattleUI, kBattleStaging, kBossPreview
};

class ChunkChapterScene final : public Scene {
 public:
  ChunkChapterScene(ChapterProfile profile, std::uint64_t seed, fs::path checks, int& result,
              ChunkCheck check, bool external_table, int zipline_launch, std::string desk_fallback,
              exploration::TravelMode mode)
      : profile_(profile),
        run_(act::StartValley(seed, 0, profile.Map(), mode)),
        chapter_(Map().config()),
        checks_(std::move(checks)),
        result_(result),
        rig_(profile.yaw),
        check_(check),
        external_table_(external_table),
        zipline_launch_(zipline_launch),
        desk_fallback_(std::move(desk_fallback)) {}

  std::weak_ptr<int> Lifetime() const { return lifetime_; }
  void CheckTitleReturn() {
    if (!leave_to_title_ || !OnMap() || Map().scenic_roam())
      throw std::runtime_error("Expected a campaign launched from the title");
    Press(EventKeyboard::KeyCode::KEY_ESCAPE);
    Release(EventKeyboard::KeyCode::KEY_ESCAPE);
    if (changing_) throw std::runtime_error("Returned to title before confirming");
    Press(EventKeyboard::KeyCode::KEY_ESCAPE);
    if (!changing_) throw std::runtime_error("Failed to return to title");
  }
  void BindTitle(std::function<void()> leave) { leave_to_title_ = std::move(leave); }
  using SwitchChapter = std::function<void(ChapterKind, bool, std::optional<act::Run>)>;
  void BindJourney(SwitchChapter change, std::optional<act::Run> prior,
                   std::optional<bool> snow, TerrainBatches incoming,
                   std::function<bool(ChapterKind)> preload) {
    terrain_=std::move(incoming);
    preload_=std::move(preload);
    switch_chapter_ = std::move(change);
    if (prior) run_ = EnterChapter(profile_, *prior);
    if (prior && (check_ == ChunkCheck::kBattlePreview || check_ == ChunkCheck::kRewardPreview ||
                  check_ == ChunkCheck::kPotionPreview || check_ == ChunkCheck::kBossPreview))
      check_ = ChunkCheck::kNone;
    if (snow) {
      snow_ = *snow;
      arrival_time_ = 0;
    }
  }

  bool init() override {
    if (!Scene::init()) return false;
    camera_ = Camera::createPerspective(kTownFov, kWidth / kHeight, profile_.near_plane,
                                        profile_.far_plane);
    camera_->setCameraFlag(CameraFlag::USER1);
    camera_->setDepth(-4);
    camera_->setBackgroundBrush(CameraBackgroundBrush::createNoneBrush());
    addChild(camera_);
    screen_ = Node::create();
    screen_->setCameraMask(kUI);
    addChild(screen_, -3);
    auto* lens = BuildStageProgram("canyon lens",canyon_shaders::lens_vert,canyon_shaders::lens_frag);
    pass_ = WorldPass::Make(
        camera_, screen_, lens,
        profile_.Forge() ? Color4F(.065f, .06f, .073f, 1) : Color4F(.18f, .245f, .34f, 1.f),
        profile_.kind);
    addChild(pass_);
    world_ = std::make_unique<CanyonWorld>(pass_, Map(), profile_, std::move(terrain_));
    if (profile_.Forge()) rig_.FrameAltar(At(Map().config().boss));
    if (!checks_.empty()) {
      std::ofstream log(checks_ / "verification.txt", std::ios::app);
      world_->DescribeAssets(log);
    }
    desk_ = std::make_unique<WarTable>(this, chapter_, external_table_, profile_,
                                       fs::absolute("Assets/wartable").generic_u8string() + "/",
                                       desk_fallback_);
    if (!Map().scenic_roam()) {
      arena_ = std::make_unique<duel::Arena>(this,checks_);
      battle_ = std::make_unique<BattleStage>(this);
      battle_->OnResolvedPlay([this](act::Card kind,int hand,int swings,const act::Fight& after) {
        arena_->Action(kind,hand,swings,after);
      });
    }
    curtain_ = MakeMapCurtain(this, profile_.kind == ChapterKind::kGlacierCanyon, profile_.Forge());
    veil_ = LayerColor::create({0,0,0,0},kWidth,kHeight);
    addChild(veil_,40);
    chapter_title_=PlaceLabel(this,profile_.Town() ? "第一章 · 河谷镇 · 雪线北关" :
        profile_.Forge() ? "第三章 · 赤岩地窟 · 矮人熔炉深渊" : "第二章 · 凛冬雪岭 · 大冰峡要塞",
        27,{480,380},{.5f,.5f},{255,245,220});
    title_band_=LayerColor::create({19,22,30,0},kWidth,59);
    title_band_->setPositionY(350);
    addChild(title_band_,41);
    chapter_title_->setLocalZOrder(42);
    chapter_title_->enableOutline({26,24,31,235},2);
    hud_ = Node::create();
    addChild(hud_, 5);
    sprint_status_ = PlaceLabel(this, "加速 ×2", 13, {936, 53}, {1, .5f}, {218, 243, 255});
    const bool preview_boss = check_ == ChunkCheck::kBossPreview ||
        (check_ == ChunkCheck::kBattleStaging &&
         (fs::is_directory(checks_ / "boss") || fs::is_directory(checks_ / "dragon") ||
          fs::is_directory(checks_ / "warden")));
    if (check_ == ChunkCheck::kBattlePreview || check_ == ChunkCheck::kRewardPreview ||
        check_ == ChunkCheck::kPotionPreview || check_ == ChunkCheck::kBattleUI || preview_boss) {
      // Play a real route, including its events and rewards. Never manufacture a
      // different enemy in an unrelated room or mutate the player's save.
      const auto ready = [&] {
        return run_.screen == S::Fight && (!preview_boss ||
          (run_.actual == act::Room::Boss && Map().current() == Map().config().boss));
      };
      for (int n = 0; n < (preview_boss ? 600 : 80) && !ready(); ++n)
        if (run_.screen == S::Lost || !act::Execute(run_, act::Recommend(run_))) break;
      if (!ready()) throw std::runtime_error("Preview route did not reach the requested encounter");
      if (preview_boss) staging_node_ = Map().current();
      if (check_ == ChunkCheck::kPotionPreview) {
        run_.player.potions = run_.fight.potions = {act::Potion::Fire, act::Potion::Block, act::Potion::Swift};
      }
      if (check_ == ChunkCheck::kRewardPreview) {
        for (int n = 0; n < 100 && run_.screen == S::Fight; ++n)
          if (!act::Execute(run_, act::Recommend(run_))) break;
        if (run_.screen != S::Reward) throw std::runtime_error("No reward for preview");
      }
      run_.exploration->TakeEvents();
      world_->UpdateForLocation(Map().current());
    }
    ResetFeet(At(Map().current()));
    notice_ = PlaceLabel(this, "", 15, {480, 67}, {.5f,.5f}, {255,220,174});
    notice_->setLocalZOrder(6);
    cable_hud_ = Node::create();
    addChild(cable_hud_,6);
    auto* cable_bg=DrawNode::create();
    cable_bg->drawSolidRect({279,33},{681,62},{.055f,.106f,.145f,.95f});
    cable_bg->drawSolidRect({279,33},{283,62},{.54f,.93f,1.f,1.f});
    cable_hud_->addChild(cable_bg);
    cable_label_=PlaceLabel(cable_hud_, "", 15, {480,47},{.5f,.5f},{225,249,255});
    portal_hud_ = Node::create();
    addChild(portal_hud_, 7);
    RefreshHud();
    Render();

    auto* keys = EventListenerKeyboard::create();
    keys->onKeyPressed = [this](Key k, Event*) { Press(k); };
    keys->onKeyReleased = [this](Key k, Event*) { Release(k); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
      if (Locked()) return;
      const auto p = wartable::MousePoint(*e);
      if (battle_ && (run_.screen == S::Fight || run_.screen == S::Reward)) {
        battle_->Hover({p.x, p.y});
        return;
      }
      desk_->Hover({p.x, p.y});
      if (flat_map_ && flat_hover_) {
        const int id = PickFlat({p.x, p.y}, false);
        const std::string name = id >= 0 ? Map().config().nodes[id].name : std::string{};
        const auto legal = Map().GetLegalMoves();
        const bool zip = id >= 0 && std::find(legal.begin(), legal.end(), id) != legal.end() &&
            exploration::presentation::IsOneWayZipline(Map().config(), Map().current(), id);
        flat_hover_->setString(zip ? name + " " + exploration::presentation::kZiplineLabel : name);
      }
    };
    mouse->onMouseScroll = [this](EventMouse* e) {
      if (battle_ && run_.screen == S::Fight) battle_->Scroll(e->getScrollY());
    };
    mouse->onMouseDown = [this](EventMouse* event) {
      if (battle_ && run_.screen == S::Fight &&
          event->getMouseButton() == EventMouse::MouseButton::BUTTON_RIGHT) {
        down_.clear();
        battle_->CancelTarget();
      }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch* t, Event*) {
      down_ = Hit(t->getLocation());
      if (battle_ && !down_.empty() && down_.front() == '!')
        battle_->BeginPointer(std::stoi(down_.substr(1)), t->getLocation());
      return !down_.empty();
    };
    touch->onTouchMoved = [this](Touch* t, Event*) {
      if (battle_ && !down_.empty() && down_.front() == '!') battle_->Hover(t->getLocation());
    };
    touch->onTouchEnded = [this](Touch* t, Event*) {
      const auto choice = std::exchange(down_, {});
      if (battle_ && !choice.empty() && choice.front() == '!') {
        const int cmd = battle_->ReleasePointer(run_, t->getLocation(), std::stoi(choice.substr(1)));
        if (cmd) Choose("!" + std::to_string(cmd));
      } else if (!choice.empty() && Hit(t->getLocation()) == choice) Choose(choice);
    };
    touch->onTouchCancelled = [this](Touch*, Event*) {
      down_.clear();
      if (battle_ && run_.screen == S::Fight) battle_->CancelTarget();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    scheduleUpdate();
    return true;
  }

  void update(float dt) override {
    if (capture_pending_ || changing_) return;
    if (check_ == ChunkCheck::kBattleStaging) {
      CheckBattleStaging();
      return;
    }
    if (check_ == ChunkCheck::kStreaming && CheckStreaming(dt)) return;
    if (check_ == ChunkCheck::kKinetic && profile_.Forge()) {
      CheckForgeKinetics();
      return;
    }
    if (check_ == ChunkCheck::kKinetic && kinetic_probe_) {
      CheckCanyonKinetics();
      return;
    }
    if (check_ == ChunkCheck::kAtmosphere) {
      CheckForgeAtmosphere();
      return;
    }
    if (!checks_.empty()) dt = check_ == ChunkCheck::kCampaign ? 1.f / 15.f : 1.f / 60.f;
    if (check_ == ChunkCheck::kForgeReel) dt = 1.f / 30.f;
    if (check_ == ChunkCheck::kUnified || check_ == ChunkCheck::kJourney ||
        check_ == ChunkCheck::kShortcuts) dt=1.f/15.f;
    dt = std::clamp(dt, 0.f, .10f);
    battle_dt_ = dt;
    if (battle_) battle_->Advance(dt);
    const auto before = hero_;
    walking_=false;
    if (arrival_time_ >= 0) {
      arrival_time_ += dt;
      if (arrival_time_ >= 2.65f) arrival_time_=-1;
    }
    if (!probe_frozen_) clock_ += dt;
    if (run_.stage > 1 && world_->Passage().Available() && !Locked() && motion_.empty() &&
        !desk_->Visible() && close_age_<0 && !portal_.Active()) BeginExit();
    if (departing_) {
      if (TickExit(dt)) return;
    } else if (portal_.Active())
      TickPortal(dt);
    else if (close_age_ >= 0)
      TickClose(dt);
    else if (!motion_.empty()) Advance(dt);
    else if (pending_portal_)
      StartPortalFade();
    else if (!Locked() && OnMap() && !desk_->Visible() && !flat_map_) WalkManual(dt);
    portal_.StepAway(wartable::Pos(hero_));
    if (slide_ || RidingCart() || departing_) footwork_.Reset(hero_.y);
    else {
      footwork_.Track(hero_.y,dt);
      if (!walking_) footwork_.Stop(dt);
    }
    if (!slide_ && !walking_ && footwork_.grade==0) stride_=0;
    if (!probe_frozen_) {
      const float speed = walking_ && dt > 0 ? std::hypot(hero_.x - before.x, hero_.z - before.z) / dt : 0;
      world_->Mechanisms().AdvanceBridges(BridgeFeet(), dt, speed, stride_);
    }
    float cable=0;
    Vec3 lead=Vec3::ZERO;
    if (slide_) {
      using namespace exploration::presentation;
      const float t=age_/kZiplineSeconds;
      cable=ZipEase(std::clamp(t/kHookEnd,0.f,1.f))*
            ZipEase(std::clamp((1-t)/(1-kBrakeEnd),0.f,1.f));
      lead=Vec3(slide_->tangent.x,0,slide_->tangent.z).getNormalized()*
           (.35f+.65f*slide_->speed_norm);
    } else if (motion_.empty() || !motion_.front().boss) focus_=hero_;
    Vec3 tracking=focus_;
    if (!slide_) tracking.y+=footwork_.visual_y-hero_.y;
    rig_.Update(tracking,dt,cable,lead,RidingCart());
    if (profile_.Forge()) UpdateVaultLook(dt);
    Render();
    switch (check_) {
      case ChunkCheck::kKinetic: CheckCanyonKinetics(); break;
      case ChunkCheck::kUnified: CheckUnified(); break;
      case ChunkCheck::kJourney: CheckJourney(); break;
      case ChunkCheck::kBattleUI: CheckBattleUI(); break;
      case ChunkCheck::kShortcuts: CheckShortcuts(); break;
      case ChunkCheck::kForgeReel:
        CaptureForgeReel();
        break;
      case ChunkCheck::kCampaign:
        CheckForgeCampaign();
        break;
      case ChunkCheck::kPortals:
        CheckForge();
        break;
      case ChunkCheck::kLive:
        CheckLive();
        break;
      case ChunkCheck::kZipline:
        CheckZipline();
        break;
      default:
        break;
    }
  }
  void ClearInput() {
    keys_.clear();
    down_.clear();
    slide_tangent_ = {};
    portal_.Release();
  }

 private:
  using Key = EventKeyboard::KeyCode;
  using E = exploration::EdgeTraversal;
  using S = act::Screen;
  using ZipCable=exploration::presentation::ZipCable;
  enum class TravelStyle { Walk, Hop, OnFoot };
  struct Leg {
    Vec3 from, to;
    E traversal;
    bool boss;
    float seconds;
    ZipCable cable{};
    const cart::Line* line=nullptr;
    int source=-1;
  };

  const exploration::ExplorationEngine& Map() const { return *run_.exploration; }
  Vec3 At(int i) const { return world_->Spawn(i); }
  bool OnMap() const { return run_.screen == S::Map && run_.stage == 1; }
  bool AtVault() const {
    return profile_.Forge() && Map().config().nodes[Map().current()].key == "secret_forge_vault";
  }
  void UpdateVaultLook(float dt) {
    const bool active = keys_.count(Key::KEY_R) && OnMap() && AtVault() && !desk_->Visible() &&
                        !flat_map_ && !portal_.Active() && !pending_portal_ && motion_.empty();
    vault_look_ = std::clamp(vault_look_ + (active ? 1.f : -1.f) * dt / .72f, 0.f, 1.f);
  }
  const Place& Here() const { return chapter_.places.at(Map().config().nodes[Map().current()].key); }
  void Release(Key k) {
    if (k == Key::KEY_R && vault_look_ > 0) rig_.FaceForward();
    keys_.erase(k);
    if (k == Key::KEY_E || k == Key::KEY_1 || k == Key::KEY_2)
      if (!keys_.count(Key::KEY_E) && !keys_.count(Key::KEY_1) && !keys_.count(Key::KEY_2))
        portal_.Release();
  }
  bool Sprint() const { return Sprinting(keys_, !checks_.empty()); }
  bool RidingCart() const {
    return !motion_.empty() && !motion_.front().boss && motion_.front().traversal==E::kMinecart;
  }
  std::optional<exploration::Vec3> BridgeFeet() const {
    if (slide_ || RidingCart() || departing_ || portal_.Active() || probe_hero_) return {};
    return wartable::Pos(hero_);
  }
  bool Locked() const { return changing_ || departing_ || (arrival_time_>=0 && arrival_time_<.84f); }
  bool CanExit() const {
    return !profile_.Forge() && Map().scenic_roam() && Map().current()==Map().config().boss &&
           world_->Passage().Near(hero_);
  }
  void BeginExit();
  bool TickExit(float dt);
  void ChapterOverlay();
  void JumpTo(ChapterKind chapter);
  void CheckUnified();
  void CheckShortcuts();
  void CheckJourney();
  void CampaignCommand(act::Input action);
  std::string LocalAction() const;
  void InteractLocal();
  bool RidingCable() const { return !motion_.empty() && motion_.front().traversal == E::kZipline; }
  void ResetFeet(Vec3 p) {
    notice_until_ = 0;
    vault_look_ = 0;
    hero_=focus_=p;
    footwork_.Reset(p.y);
    stride_=0;
    slide_tangent_ = {};
    slide_.reset();
    rig_.Reset(p);
    world_->ResetView();
    pass_->ResetFocus();
  }
  int CableHere() const {
    if (!OnMap() || !motion_.empty() || profile_.Forge()) return -1;
    using namespace exploration::presentation;
    const auto& c=Map().config();
    const int from=Map().current();
    for (int to : Map().GetLegalMoves()) {
      if (IsOneWayZipline(c,from,to) && InLaunchArea(wartable::Pos(hero_),wartable::Pos(At(from)),
                                                   CableFor(c,from,to))) return to;
    }
    return -1;
  }
  void Notice(const std::string& message) {
    notice_->setString(message);
    notice_until_=clock_+2.7f;
  }

  void RefreshHud() {
    hud_->removeAllChildren();
    flat_hover_ = nullptr;
    choices_.clear();
    const auto& map = Map();
    const bool ended = run_.stage != 1 || run_.screen == S::Lost || run_.screen == S::Won;
    const std::string title =
        run_.screen == S::Lost ? (profile_.Town() ? "河谷镇 · 探索终结" :
          profile_.Forge() ? "熔炉地窟 · 探索终结" : "大冰峡 · 冰原终结")
        : ended ? (profile_.Town() ? "河谷镇 · 雪线北关已攻克" :
          profile_.Forge() ? "熔炉地窟 · 核心祭坛已攻克" : "大冰峡 · 封印门已攻克")
        : capture_node_ >= 0 ? map.config().nodes[capture_node_].name
                             : Here().name;
    auto* panel = DrawNode::create();
    hud_->addChild(panel, -1);
    const Color4F ink(.036f,.044f,.052f,.79f), brass(.82f,.63f,.39f,1);
    const Color3B ivory(245,236,221);
    auto* place=PlaceLabel(hud_,title,19,{26,508},{0,.5f},ivory);
    panel->drawSolidRect({13,489},{39+place->getContentSize().width,527},ink);
    panel->drawSolidRect({13,489},{16,527},brass);
    if (ended) return;
    const auto alert=[&]() {
      using Tier=exploration::OvertimeLevel;
      switch (map.tier()) {
        case Tier::kTier1Alert: return "警戒 · 要塞增援";
        case Tier::kTier2Lockdown:
          return profile_.Town() ? "警戒 · 北关封锁" :
                 profile_.Forge() ? "警戒 · 熔炉封锁" : "警戒 · 冰关封锁";
        case Tier::kTier3BossChase: return "警戒 · 首领追击";
        default: return "未触发";
      }
    };
    const std::string status = map.scenic_roam() ? "自由巡景（无怪）"
        : "生命 " + std::to_string(run_.player.hp) + "   行动力 " +
              std::to_string(map.remaining_ap()) + "   " + alert();
    const auto* status_label=PlaceLabel(hud_,status,15,{480,511},{.5f,.5f},ivory);
    const float half=status_label->getContentSize().width*.5f+13.f;
    panel->drawSolidRect({480-half,497},{480+half,525},{.025f,.033f,.042f,.42f});
    if (!OnMap()) return;
    panel->drawSolidRect({803,491},{945,526},ink);
    PlaceLabel(hud_, profile_.Town() ? "M  第一章地图" : profile_.Forge() ? "M  第三章地图" : "M  第二章地图", 16, {874, 509},
               {.5f, .5f}, ivory);
    panel->drawSolidRect({0,0},{960,28},{.033f,.037f,.043f,.60f});
    std::string controls = "WASD/方向键 移动  ·  Shift 加速  ·  M 地图  ·  E 互动  ·  Tab 路标  ·  Q/E 转向";
    const int node = capture_node_ >= 0 ? capture_node_ : map.current();
    if (profile_.Forge() && map.config().nodes[node].key == "secret_forge_vault")
      controls += "  ·  按住 R 俯瞰熔池";
    PlaceLabel(hud_, controls, 13, {16, 14}, {0, .5f}, ivory);
    if (map.scenic_roam() && !flat_map_ && !show_routes_) {
      panel->drawSolidRect({804,461},{945,485},ink);
      PlaceLabel(hud_,"F1 / F2 / F3  切章",12,{874,473},{.5f,.5f},ivory);
    }
    if (flat_map_) BuildFlat();
    if (show_routes_ || flat_map_) {
      panel->drawSolidRect({804,453},{945,482},ink);
      PlaceLabel(hud_,flat_map_ ? "返回探索" : "查看平面图",13,{874,468},{.5f,.5f},ivory);
    }
    float x = 12;
    const auto legal = map.GetLegalMoves();
    for (size_t i = 0; i < legal.size(); ++i) {
      const int n = legal[i];
      const auto& node = map.config().nodes[n];
      const bool zip = exploration::presentation::IsOneWayZipline(map.config(), map.current(), n);
      std::string label = std::to_string(i + 1) + "  " + node.name;
      if (zip) label += std::string(" ") + exploration::presentation::kZiplineLabel;
      const auto& edge = map.config().edges[map.config().FindEdge(map.current(), n)];
      if (edge.IsMinecart()) label += edge.directed ? " [重力矿车 ↓]" : " [动力矿车]";
      if (edge.IsTeleport())
        label += std::string(" [") + NetworkColor(edge.portal_group).name + "传送]";
      auto* text = PlaceLabel(hud_, label, 13, {x + 9, 46}, {0, .5f},
                             zip ? Color3B(162, 239, 255) : Color3B(232, 238, 244));
      const float w = text->getContentSize().width + 20;
      auto* bg = DrawNode::create();
      bg->drawSolidRect({x, 33}, {x + w, 59}, {.04f,.05f,.061f,.87f});
      if (!show_routes_ && !flat_map_) text->setVisible(false);
      else hud_->addChild(bg, -1);
      choices_.push_back({node.key, {x, 33, w, 26}});
      x += w + 6;
    }
  }
  Vec2 FlatPoint(int id) const {
    const auto p = Map().config().nodes[id].map_pin.value_or(exploration::Vec2{768, 512});
    return {70.f + p.x * (820.f / 1536.f), 465.f - p.y * (396.f / 1024.f)};
  }
  int PickFlat(Vec2 cursor, bool legal_only) const {
    int picked = -1;
    float gap = 16.f * 16.f;
    const auto legal = Map().GetLegalMoves();
    for (size_t i = 0; i < Map().config().nodes.size(); ++i) {
      const int n = static_cast<int>(i);
      if (legal_only && std::find(legal.begin(), legal.end(), n) == legal.end()) continue;
      const float d = cursor.distanceSquared(FlatPoint(n));
      if (d < gap) picked = n, gap = d;
    }
    return picked;
  }
  void BuildFlat() {
    auto* paper = DrawNode::create();
    hud_->addChild(paper);
    paper->drawSolidRect({38, 58}, {922, 470}, {.055f, .12f, .19f, .98f});
    const auto& map = Map();
    const auto legal = map.GetLegalMoves();
    for (size_t i = 0; i < map.config().edges.size(); ++i) {
      if (map.blocked()[i]) continue;
      const auto& e = map.config().edges[i];
      const auto a = FlatPoint(e.from), b = FlatPoint(e.to);
      if (e.IsTeleport()) {
        const auto color = NetworkColor(e.portal_group).rgb;
        const Color4F ink(color.x, color.y, color.z, .95f);
        const auto side = Vec2(a.y - b.y, b.x - a.x).getNormalized();
        const auto curve = [&](float u) { return a.lerp(b, u) + side * (84 * u * (1 - u)); };
        for (int j = 0; j < 28; j += 2)
          paper->drawSegment(curve(j / 28.f), curve((j + 1) / 28.f), 1.25f, ink);
        for (const auto p : {a, b}) paper->drawCircle(p, 8.5f, 0, 24, false, ink);
      } else if (e.IsMinecart()) {
        const auto d=(b-a).getNormalized();
        const Vec2 side(-d.y,d.x);
        const auto curve=[&](float t){return a.lerp(b,t)+side*(4*t*(1-t)*(e.directed ? 38.f : 52.f));};
        for (int j=0;j<40;++j) {
          const float t=j/40.f;
          for (float s : {-2.f,2.f})
            paper->drawSegment(curve(t)+side*s,curve(t+.025f)+side*s,1.f,{1,.63f,.26f,1});
          if (j%2==0) paper->drawSegment(curve(t)-side*3,curve(t)+side*3,.68f,{.74f,.43f,.24f,1});
          if (e.directed && j%10==5)
            paper->drawTriangle(curve(t)+d*7,curve(t)-d*5+side*5,curve(t)-d*5-side*5,{1,.92f,.6f,1});
        }
      } else if (e.IsCable()) {
        const auto d = (b - a).getNormalized();
        const Vec2 side(-d.y, d.x);
        paper->drawSegment(a, b, 1.7f, {.37f, .82f, .98f, 1});
        for (float t : {.30f, .52f, .74f}) {
          const auto p = a.lerp(b, t);
          paper->drawTriangle(p + d * 7.f, p - d * 4.f + side * 4.f,
                              p - d * 4.f - side * 4.f, {.76f, .97f, 1, 1});
        }
      } else {
        const int n = std::max(1, int(a.distance(b) / 7.f));
        for (int j = 1; j < n; ++j) paper->drawDot(a.lerp(b, float(j) / n), 1.4f, {.70f, .55f, .39f, .85f});
      }
    }
    for (int i = 0; i < static_cast<int>(map.config().nodes.size()); ++i) {
      const auto p = FlatPoint(i);
      const bool closed = map.blocked_nodes()[i], here = i == map.current();
      const bool open = std::find(legal.begin(), legal.end(), i) != legal.end();
      if (closed) {
        const Color4F red(.92f, .40f, .33f, 1);
        paper->drawSegment(p + Vec2(-4, -4), p + Vec2(4, 4), 1.3f, red);
        paper->drawSegment(p + Vec2(-4, 4), p + Vec2(4, -4), 1.3f, red);
      } else {
        paper->drawDot(p, open || here ? 6.f : 3.6f, here ? Color4F(.34f, .94f, .90f, 1)
                        : open ? Color4F(.98f, .76f, .39f, 1) : Color4F(.61f, .71f, .78f, 1));
      }
    }
    flat_hover_ = PlaceLabel(hud_, "", 14, {56, 452}, {0, .5f}, {201, 238, 255});
  }
  std::string Hit(Vec2 p) const {
    if (Locked() || !motion_.empty() || pending_portal_ || portal_.Active() || close_age_ >= 0) return {};
    if (portal_hud_->isVisible() && OnPad() && !show_routes_)
      for (const auto& button : portal_buttons_)
        if (button.second.containsPoint(p)) return button.first;
    if (desk_->Visible()) return desk_->Hit(p);
    if (OnMap()) {
      if (Rect(803, 489, 144, 40).containsPoint(p)) return "@open";
      if ((show_routes_ || flat_map_) && Rect(803,452,144,30).containsPoint(p)) return "@flat";
      if (!flat_map_ && !show_routes_ && Rect(279,33,402,29).containsPoint(p) && !LocalAction().empty())
        return "@interact";
      if (!flat_map_ && Rect(279,33,402,29).containsPoint(p) && CableHere()>=0)
        return "@cable";
      if (show_routes_ || flat_map_) for (const auto& c : choices_)
        if (c.second.containsPoint(p)) return c.first;
      if (flat_map_) {
        const int id = PickFlat(p, true);
        if (id >= 0) return Map().config().nodes[id].key;
      }
    } else if (battle_ && run_.stage == 1 && run_.screen != S::Lost && run_.screen != S::Won) {
      if (const int cmd = battle_->Hit(p)) return "!" + std::to_string(cmd);
    }
    return {};
  }
  void Choose(const std::string& choice) {
    if (Locked() || !motion_.empty() || pending_portal_ || portal_.Active() || close_age_ >= 0 ||
        desk_->Hopping())
      return;
    if (choice == "@open") {
      if (!OnMap()) return;
      flat_map_ = false;
      ClearInput();
      RefreshHud();
      desk_->Prepare(Here(), &run_);
      desk_->Open(clock_);
    } else if (choice == "@flat") {
      flat_map_ = !flat_map_;
      RefreshHud();
    } else if (choice == "@interact") {
      InteractLocal();
    } else if (choice == "@cable") {
      if (const int n=CableHere(); n>=0) Move(n);
    } else if (choice == "@close") {
      CloseDesk();
    } else if (choice == "@quick") {
      desk_->ToggleQuickMove(Here());
    } else if (choice == "@rotate") {
      desk_->Rotate();
    } else if (battle_ && !choice.empty() && choice.front() == '!') {
      const auto old = run_.screen;
      battle_->Command(run_, std::stoi(choice.substr(1)));
      if (old != run_.screen) RefreshHud();
    } else if (OnMap() && chapter_.places.count(choice)) {
      const int destination = chapter_.Id(choice);
      const auto legal = Map().GetLegalMoves();
      if (std::find(legal.begin(), legal.end(), destination) == legal.end()) return;
      if (desk_->Visible()) {
        if (desk_->QuickMove()) Move(destination, TravelStyle::Hop);
        else CloseDesk(destination);
      } else {
        Move(destination);
      }
    }
  }
  void CloseDesk(int destination = -1) {
    if (!desk_->Visible() || close_age_ >= 0 || desk_->Hopping()) return;
    close_age_ = 0;
    close_destination_ = destination;
    desk_->BeginDeparture(destination < 0 ? "" : Map().config().nodes[destination].key);
    keys_.clear();
    down_.clear();
  }
  void TickClose(float dt) {
    const float before = close_age_;
    close_age_ += dt;
    if (before < MapTransition::kCloseCover && close_age_ >= MapTransition::kCloseCover) {
      desk_->Close();
      if (close_destination_ >= 0) Move(std::exchange(close_destination_, -1));
    }
    if (close_age_ >= MapTransition::kCloseCover + MapTransition::kCloseReveal) close_age_ = -1;
    if (!motion_.empty() && before >= MapTransition::kCloseCover) Advance(dt);
  }
  void Press(Key key) {
    if (key != Key::KEY_ESCAPE) return_until_ = -1;
    if (key==Key::KEY_F8 && arena_ && run_.screen==S::Fight) {
      arena_->VolumeKey();
      return;
    }
    // Shift can change speed on a queued walk. All other input is edge-triggered
    // and must not leak out of a map cut, arrival or jump.
    if (Locked() || portal_.Active() || pending_portal_ || close_age_ >= 0 || desk_->Hopping()) return;
    if (Map().scenic_roam() && OnMap() && motion_.empty() && !desk_->Visible() &&
        (key==Key::KEY_F1 || key==Key::KEY_F2 || key==Key::KEY_F3)) {
      JumpTo(key==Key::KEY_F1 ? ChapterKind::kRiverTown :
             key==Key::KEY_F2 ? ChapterKind::kGlacierCanyon : ChapterKind::kForgeDepths);
      return;
    }
    if (!motion_.empty() && key != Key::KEY_SHIFT && key != Key::KEY_LEFT_SHIFT &&
        key != Key::KEY_RIGHT_SHIFT)
      return;
    if (!keys_.insert(key).second || !motion_.empty()) return;
    if (OnPad() && !show_routes_ && (key == Key::KEY_E || key == Key::KEY_1 || key == Key::KEY_2)) {
      if (portal_.Latched()) return;
      const auto exits = travel::Exits(Map());
      if (exits.empty())
        Notice("传送无法启动，行动力未消耗");
      else if (key == Key::KEY_E && exits.size() > 1)
        Notice("请选择出口 · 1 / 2 或点击目标工坊");
      else if (key != Key::KEY_2 || exits.size() > 1)
        Move(exits[key == Key::KEY_2 ? 1 : 0]);
      return;
    }
    if (OnMap() && (key == Key::KEY_M || (key == Key::KEY_ESCAPE && desk_->Visible()))) {
      Choose(desk_->Visible() ? "@close" : "@open");
    } else if (OnMap() && !desk_->Visible() && key == Key::KEY_TAB) {
      if (flat_map_) Choose("@flat");
      else { show_routes_=!show_routes_; RefreshHud(); }
    } else if (OnMap() && !desk_->Visible() && !flat_map_ &&
               (key==Key::KEY_Q || key==Key::KEY_E)) {
      if (key==Key::KEY_E && !LocalAction().empty()) InteractLocal();
      else if (key==Key::KEY_E && CableHere()>=0) Choose("@cable");
      else rig_.Turn(key==Key::KEY_Q ? -1 : 1);
    } else if (desk_->Visible() && key == Key::KEY_R) {
      desk_->Rotate();
    } else if (desk_->Visible() && key == Key::KEY_F) {
      Choose("@quick");
    } else if (desk_->Visible() &&
               (key == Key::KEY_SPACE || key == Key::KEY_ENTER || key == Key::KEY_KP_ENTER)) {
      desk_->Skip();
    } else if (battle_ && battle_->Inspecting() && run_.screen == S::Fight &&
               (key == Key::KEY_LEFT_ARROW || key == Key::KEY_RIGHT_ARROW)) {
      battle_->Command(run_, key == Key::KEY_LEFT_ARROW ? BattleStage::kPrev : BattleStage::kNext);
    } else if (key == Key::KEY_ESCAPE && battle_ && run_.screen == S::Fight) {
      down_.clear();
      battle_->CancelTarget();
    } else if (key == Key::KEY_ESCAPE && flat_map_) {
      Choose("@flat");
    } else if (key == Key::KEY_ESCAPE &&
               (OnMap() || run_.stage != 1 || run_.screen == S::Won || run_.screen == S::Lost)) {
      if (!leave_to_title_) {
        Director::getInstance()->end();
      } else if (OnMap() && clock_ > return_until_) {
        return_until_ = clock_ + 2.7f;
        Notice("再次按 Esc 结束本局并返回标题，当前进度不会保留");
      } else {
        changing_ = true;
        leave_to_title_();
      }
    } else if ((key >= Key::KEY_1 && key <= Key::KEY_9) ||
               (key == Key::KEY_0 && run_.screen == S::Fight)) {
      const int i = key == Key::KEY_0 ? 9 : static_cast<int>(key) - static_cast<int>(Key::KEY_1);
      if (OnMap()) {
        if (static_cast<size_t>(i) < choices_.size()) Choose(choices_[i].first);
      } else if (battle_ && run_.stage == 1 && run_.screen != S::Lost) {
        const auto old = run_.screen;
        battle_->Number(run_, i);
        if (old != run_.screen) RefreshHud();
      }
    } else if (run_.screen == S::Fight && (key == Key::KEY_ENTER || key == Key::KEY_SPACE)) {
      Choose("!" + std::to_string(BattleStage::kEnd));
    }
  }
  void QueueRoad(Vec3 a, Vec3 b, bool boss = false) {
    const float metres = (b - a).length();
    if (metres > .000001f)
      motion_.push_back({a, b, E::kRoad, boss, metres / (boss ? 44.f : kWalkSpeed)});
  }
  void Push(int from, int to, E traversal, bool boss) {
    if (traversal == E::kZipline) {
      const auto cable=exploration::presentation::CableFor(Map().config(),from,to);
      motion_.push_back({At(from), At(to), traversal, boss,
                         exploration::presentation::kZiplineSeconds,cable});
      return;
    }
    if (traversal == E::kTeleport) {
      const auto& pads = world_->Streaming().Manifest().portal_pads;
      motion_.push_back({wartable::Vec(pads.at(from).center), wartable::Vec(pads.at(to).center),
                         traversal, boss, .32f});
      return;
    }
    if (traversal==E::kMinecart) {
      const auto* line=world_->Carts().Rails().Find(from,to);
      if (!line) throw std::runtime_error("Invalid pursuit rail");
      motion_.push_back({wartable::Vec(line->Dock(from)),wartable::Vec(line->Dock(to)),
                         traversal,boss,.88f,{},line,from});
      return;
    }
    auto points = canyon_mesh::WalkSurface::Road(Map().config(),from,to);
    if (points.size()>=2) { points.front()=wartable::Pos(At(from)); points.back()=wartable::Pos(At(to)); }
    for (size_t i = 1; i < points.size(); ++i)
      QueueRoad(wartable::Vec(points[i - 1]), wartable::Vec(points[i]), boss);
  }
  bool OnPad() const {
    if (!profile_.Forge() || !OnMap() || flat_map_ || desk_->Visible() || !motion_.empty() ||
        pending_portal_ || portal_.Active() || close_age_ >= 0)
      return false;
    const auto& pads = world_->Streaming().Manifest().portal_pads;
    const auto pad = pads.find(Map().current());
    return pad != pads.end() && travel::Within(pad->second, wartable::Pos(hero_));
  }
  std::string SealedAltar() const {
    for (const auto& p : Map().blocked_boundary_portals()) {
      if (p.open_node == Map().current() && Map().config().edges[p.edge].IsTeleport())
        return "祭坛失效 · " + Map().config().nodes[p.blocked_node].name + " · " + p.reason;
    }
    return "祭坛失效 · 通往对侧的符文已封锁";
  }
  void PortalPrompt() {
    const bool visible = OnPad() && !show_routes_;
    portal_hud_->setVisible(visible);
    if (!visible) {
      prompt_pad_ = -1;
      return;
    }
    if (prompt_pad_ == Map().current()) return;
    prompt_pad_ = Map().current();
    portal_buttons_.clear();
    portal_hud_->removeAllChildren();
    const auto exits = travel::Exits(Map());
    const auto color = NetworkColor(Map().config().nodes[prompt_pad_].portal_group);
    auto* panel = DrawNode::create();
    portal_hud_->addChild(panel, -1);
    const auto c = color.rgb;
    const Color4F accent(c.x, c.y, c.z, 1);
    const auto button = [&](float x, float w, const std::string& text) {
      panel->drawSolidRect({x, 34}, {x + w, 64}, {.04f, .056f, .071f, .96f});
      panel->drawSolidRect({x, 34}, {x + 3, 64}, accent);
      PlaceLabel(portal_hud_, text, 14, {x + w * .5f, 49}, {.5f, .5f}, {244, 238, 226});
    };
    if (exits.empty()) {
      button(130, 700, SealedAltar());
      return;
    }
    const bool dual = exits.size() > 1;
    for (size_t j = 0; j < exits.size(); ++j) {
      const auto& dest = Map().config().nodes[exits[j]];
      const float x = dual ? 146.f + j * 338.f : 258.f, w = dual ? 330.f : 444.f;
      const std::string key = dual ? std::to_string(j + 1) : "E / 点击";
      button(x, w, key + "   " + color.name + "传送阵  →  " + dest.name);
      portal_buttons_.push_back({dest.key, {x, 34, w, 30}});
    }
    if (!dual) {
      for (const auto& p : Map().blocked_boundary_portals())
        if (p.open_node == prompt_pad_ && Map().config().edges[p.edge].IsTeleport()) {
          PlaceLabel(portal_hud_, SealedAltar(), 12, {480, 85}, {.5f, .5f}, {220, 172, 143});
          break;
        }
    }
  }
  void QueueWalk(const travel::Plan& plan) {
    Vec3 cursor = hero_;
    for (const auto& point : plan.steps) {
      QueueRoad(cursor, wartable::Vec(point));
      cursor = wartable::Vec(point);
    }
    if (plan.traversal == E::kMinecart) {
      const auto* line=world_->Carts().Rails().Find(plan.from,plan.to);
      rig_.FaceForward();
      motion_.push_back({wartable::Vec(plan.launch),wartable::Vec(plan.landing),
                         E::kMinecart,false,line->Duration(),{},line,plan.from});
    }
    if (plan.traversal == E::kZipline)
      motion_.push_back({wartable::Vec(plan.launch), wartable::Vec(plan.landing), E::kZipline,
                         false, exploration::presentation::kZiplineSeconds, plan.cable});
  }
  void StartPortalFade() {
    if (!portal_.Begin()) return;
    notice_until_ = 0;
    if (!keys_.count(Key::KEY_E) && !keys_.count(Key::KEY_1) && !keys_.count(Key::KEY_2))
      portal_.Release();
    keys_.clear();
    down_.clear();
    slide_tangent_ = {};
  }
  void TickPortal(float dt) {
    if (!portal_.Advance(dt)) return;
    const auto plan = std::move(*pending_portal_);
    pending_portal_.reset();
    const auto& pads = world_->Streaming().Manifest().portal_pads;
    const auto landing = travel::PadFoot(world_->Navigation(), plan.to, pads.at(plan.to));
    if (!landing || (!portal_hop_ && !travel::Within(pads.at(plan.from), wartable::Pos(hero_))) ||
        !travel::Commit(run_, plan)) {
      Notice("祭坛状态已改变，传送已取消");
      portal_.Release();
      world_->UpdateForLocation(Map().current());
      return;
    }
    ResetFeet(wartable::Vec(*landing));
    portal_.Land(*landing);
    arrived_at_ = clock_;
    arrival_node_ = plan.to;
    FinishMove(portal_hop_ ? TravelStyle::Hop : TravelStyle::Walk, &plan);
    world_->UpdateForLocation(plan.to);
    RefreshHud();
  }
  bool Move(int destination, TravelStyle style = TravelStyle::Walk) {
    if (!OnMap() || !motion_.empty() || pending_portal_ || portal_.Active()) return false;
    if (style == TravelStyle::OnFoot) {
      const auto& config = Map().config();
      const int edge = config.FindEdge(Map().current(), destination);
      if (edge < 0 || !config.edges[edge].IsRoad() || !act::Travel(run_, destination)) return false;
      FinishMove(style, nullptr);
      return true;
    }
    std::string reason;
    auto plan = travel::Prepare(run_, world_->Navigation(), world_->Streaming().Manifest(),
                                wartable::Pos(hero_), destination, reason, &world_->Carts().Rails());
    if (!plan) {
      Notice(reason);
      return false;
    }
    for (const auto& step : plan->steps) {
      if (world_->Passage().Blocked(wartable::Vec(step))) {
        Notice("通道尚未开启");
        return false;
      }
    }
    if (plan->traversal == E::kTeleport) {
      if (portal_.Latched()) return false;
      world_->UpdateForLocation(plan->from, plan->to);
      world_->WarmExits(Map(), plan->to);
      flat_map_ = false;
      age_ = 0;
      portal_hop_ = style == TravelStyle::Hop;
      if (!portal_hop_ && !OnPad()) QueueWalk(*plan);
      if (show_routes_) {
        show_routes_ = false;
        RefreshHud();
      }
      pending_portal_ = std::move(plan);
      if (motion_.empty()) StartPortalFade();
      return true;
    }
    if (!travel::Commit(run_, *plan)) return false;
    FinishMove(style, &*plan);
    return true;
  }
  void FinishMove(TravelStyle style, const travel::Plan* plan) {
    if (flat_map_) show_routes_=false;
    flat_map_ = false;
    age_ = 0;
    bool cable = false;
    const int destination = Map().current();
    for (const auto& event : run_.exploration->TakeEvents()) {
      if (const auto* move = std::get_if<exploration::PlayerMovedEvent>(&event)) {
        cable = move->traversal == E::kZipline;
        if (style != TravelStyle::Walk || move->traversal == E::kTeleport) {
          if (style == TravelStyle::Hop && move->traversal != E::kTeleport)
            ResetFeet(move->traversal==E::kMinecart && plan ? wartable::Vec(plan->landing) : At(destination));
          world_->UpdateForLocation(destination);
          if (!checks_.empty())
            LogStreaming(style == TravelStyle::Hop ? "hop" : "land", destination);
          continue;
        }
        world_->UpdateForLocation(move->from, move->to);
        if (!checks_.empty()) {
          const auto& streaming = world_->Streaming();
          if (!world_->VisibilityMatchesStreaming() || streaming.State(streaming.ChunkFor(move->to)) !=
                  streaming::ChunkState::kLoadedVisible)
            throw std::runtime_error("Target chunk was not visible before departure");
          LogStreaming("depart", move->from, move->to);
        }
        QueueWalk(*plan);
      } else if (const auto* chase = std::get_if<exploration::BossChaseInterceptEvent>(&event);
                 chase && style != TravelStyle::Hop) {
        const auto& path = chase->boss_path_nodes;
        for (size_t i = 1; i < path.size(); ++i) {
          const int edge = Map().config().FindEdge(path[i - 1], path[i]);
          Push(path[i - 1], path[i], Map().config().edges.at(edge).traversal, true);
        }
      }
    }
    if (style == TravelStyle::Hop) {
      if (run_.screen == S::Map && !Map().plans().empty() && Map().plans()[destination].Guarded())
        act::Interact(run_, -1);
      desk_->Hop(Here(), run_, clock_, cable);
      quick_encounter_ = run_.screen != S::Map;
    }
    if (style != TravelStyle::Walk || motion_.empty()) RefreshHud();
    if (battle_) battle_->Reset();
  }
  void Advance(float dt) {
    while (dt > 0 && !motion_.empty()) {
      const auto& leg = motion_.front();
      const bool stride = !leg.boss && leg.traversal == E::kRoad;
      const bool sprint = stride && Sprint();
      const float scale = motion::SpeedScale(sprint);
      const float slice = std::min(dt, std::max(0.f, (leg.seconds - age_) / scale));
      const Vec3 before=hero_;
      if (!stride && !leg.boss) stride_ = 0;
      AdvanceLeg(slice * scale);
      if (stride && slice>0) Stride(hero_ - before, hero_.distance(before), slice, sprint);
      dt -= slice;
      if (slice <= .000001f && !motion_.empty() && age_ > 0) break;
    }
  }
  void AdvanceLeg(float dt) {
    const auto& leg = motion_.front();
    age_ += dt;
    const float t = std::min(1.f, age_ / leg.seconds);
    auto p = leg.from.lerp(leg.to, t);
    float lean = 0;
    if (leg.traversal == E::kTeleport) {
      // A pursuer disappears at the source rune and materializes at the far
      // one. There is no midair interpolated bridge between the two pads.
      p = t < .5f ? leg.from : leg.to;
    } else if (leg.traversal==E::kMinecart) {
      auto frame=leg.line->Sample(leg.source,t*leg.line->Duration(),wartable::Pos(leg.from),wartable::Pos(leg.to));
      p=wartable::Vec(frame.foot);
      world_->Carts().Ride(frame);
      if (!leg.boss) {
        row_=wartable::Vec(frame.tangent).dot(rig_.Pose().Right())<0 ? 1 : 2;
        footwork_.Reset(p.y);
      }
    } else if (leg.traversal == E::kRoad && leg.boss) {
      // Player legs already follow the sampled 3-D polyline. Reprojecting
      // after interpolation would accelerate the feet again at riser edges.
      const auto foot = world_->Navigation().Along(Map().current(), wartable::Pos(leg.from),
                                                   wartable::Pos(leg.to), t);
      if (foot) p = wartable::Vec(*foot);
    } else if (leg.traversal == E::kZipline) {
      const auto frame=exploration::presentation::SampleZipline(
          leg.cable,wartable::Pos(leg.from),wartable::Pos(leg.to),t);
      p=wartable::Vec(frame.foot);
      const Vec3 right=rig_.Pose().Right(), dir=wartable::Vec(frame.tangent);
      const float projected=dir.dot(right)/std::max(.001f,std::hypot(dir.x,dir.z));
      lean=-projected*frame.lean;
      if (!leg.boss) {
        slide_=frame;
        footwork_.Reset(p.y);
        row_=projected<0 ? 1 : 2;
      }
    }
    if (leg.boss) {
      world_->Pursuer(p, rig_.Pose().yaw, lean);
      // Frame the intercept without snapping across the gorge to the summit.
      focus_ = hero_.lerp(p, .18f * std::sin(t * wartable::kPi));
    } else {
      hero_ = focus_ = p;
    }
    if (age_ >= leg.seconds) {
      const bool player = !leg.boss;
      if (player && (leg.traversal==E::kZipline || leg.traversal==E::kMinecart)) {
        hero_=focus_=leg.to;
        footwork_.Reset(hero_.y);
        slide_.reset();
        // Landing can enter the 2-D arena before the next map render. Release
        // the cable pose here so the suspended map already has standing feet.
        if (leg.traversal==E::kZipline && world_->UsingZiplineAtlas())
          world_->Hero(hero_,rig_.Pose().yaw,0.f,row_,0,slide_);
      }
      motion_.pop_front();
      age_ = 0;
      if (player && !pending_portal_ && (motion_.empty() || motion_.front().boss)) {
        world_->UpdateForLocation(Map().current());
        if (!checks_.empty()) LogStreaming("land", Map().current());
      }
      if (motion_.empty()) {
        focus_ = hero_;
        stride_ = 0;
        world_->HidePursuer();
        RefreshHud();
      }
    }
  }
  void Stride(Vec3 delta, float metres, float dt, bool sprint) {
    if (std::hypot(delta.x,delta.z)<.00001f) return;
    walking_=true;
    footwork_.Walk(wartable::Pos(delta),dt);
    const auto pose = rig_.Pose();
    const float x = delta.dot(pose.Right());
    stride_side_=x/std::hypot(delta.x,delta.z);
    const Vec3 back = pose.Back();
    const float z = -delta.dot(Vec3(back.x, 0, back.z).getNormalized());
    if (std::hypot(x, z) > .002f)
      row_ = std::abs(x) > std::abs(z) ? (x < 0 ? 1 : 2) : (z > 0 ? 3 : 0);
    const float effective = metres / (kWalkSpeed * motion::SpeedScale(sprint));
    stride_ = std::fmod(
        stride_ + effective * 7.6f * motion::StrideScale(sprint) * footwork_.Cadence(), 4.f);
  }
  bool WalkStep(Vec3 target) {
    const int current=Map().current();
    if (world_->Passage().Blocked(target)) return false;
    if (const auto* why=world_->BlockedAt(current,hero_,target)) { Notice(*why); return false; }
    const auto step=world_->LocalStep(current,hero_,target);
    if (!step) return false;
    const int next=step->region;
    if (next>=0 && next!=current) {
      const auto& map=Map();
      const int edge=map.config().FindEdge(current,next);
      if (edge < 0 || !map.config().edges[edge].IsRoad()) return false;
      if (map.blocked()[edge]) {
        for (const auto& p : map.blocked_boundary_portals())
          if (p.edge==edge) { Notice(p.reason); break; }
        return false;
      }
      const Vec3 before=hero_;
      hero_=focus_=wartable::Vec(step->foot);
      if (!Move(next,TravelStyle::OnFoot)) { hero_=focus_=before; return false; }
      return true;  // Do not recenter at the destination anchor.
    }
    hero_=focus_=wartable::Vec(step->foot);
    return true;
  }
  void WalkManual(float dt) {
    const Vec2 input = MovementInput(keys_);
    if (input.lengthSquared() < .001f) { slide_tangent_={}; return; }
    const auto pose = rig_.Pose();
    const auto back = pose.Back();
    const Vec3 wanted = pose.Right()*input.x-Vec3(back.x,0,back.z).getNormalized()*input.y;
    const bool sprint=Sprint();
    const Vec3 start=hero_;
    const float travelled = canyon_motion::WalkSurface(
        wartable::Pos(wanted), slide_tangent_, motion::WalkBudget(kWalkSpeed, dt, sprint),
        world_->MaxStride(),
        [&](auto d) {
          const auto step = world_->LocalStep(Map().current(), hero_, hero_ + wartable::Vec(d));
          return step ? hero_.distance(wartable::Vec(step->foot)) : 0.f;
        },
        [&](auto d) {
          const auto before = hero_;
          return WalkStep(hero_ + wartable::Vec(d)) ? hero_.distance(before) : 0.f;
        },
        [&] { return OnMap() && motion_.empty(); });
    if (travelled > .00001f) Stride(hero_ - start, travelled, dt, sprint);
  }
  void Render() {
    const bool desk = desk_->Visible();
    camera_->setVisible(!desk);
    screen_->setVisible(!desk);
    const float desk_cover = close_age_ < 0 ? 0.f
                             : close_age_ < MapTransition::kCloseCover
                                 ? wartable::Ease(close_age_ / MapTransition::kCloseCover)
                                 : 1 - wartable::Ease((close_age_ - MapTransition::kCloseCover) /
                                                      MapTransition::kCloseReveal);
    const float cover = std::max(desk_cover, portal_.Cover());
    if (desk) desk_->Animate(clock_, 1 - desk_cover, 0, desk_cover);
    curtain_->setOpacity(static_cast<uint8_t>(255 * cover));
    curtain_->setVisible(cover > 0);
    if (quick_encounter_ && !desk_->Hopping()) {
      quick_encounter_ = false;
      CloseDesk();
    }
    // Switch to an independent, full-screen 2D scene. The same run owns
    // rewards and the suspended map, so no combat state needs to be copied.
    const bool overlay = battle_ && !portal_.Active() && !desk && motion_.empty() &&
                         close_age_ < 0 && run_.stage == 1 && run_.screen != S::Map &&
                         run_.screen != S::Lost && run_.screen != S::Won;
    const int node = check_ == ChunkCheck::kBattleStaging ? staging_node_ : Map().current();
    const bool in_arena = overlay && (run_.screen == S::Fight || run_.screen == S::Reward);
    if (battle_) battle_->Show(overlay);
    pass_->setVisible(!in_arena);
    if (in_arena) {
      camera_->setVisible(false);
      screen_->setVisible(false);
      hud_->setVisible(false);
      cable_hud_->setVisible(false);
      portal_hud_->setVisible(false);
      sprint_status_->setVisible(false);
      notice_->setVisible(false);
      if (!checks_.empty()) arena_->SetClock(frames_/60.0);
      arena_->Draw(run_, int(profile_.kind), node, *battle_, std::exchange(battle_dt_, 0.f));
      ChapterOverlay();
      return;
    }
    if (arena_ && arena_->Showing(int(profile_.kind), node)) pass_->ResetFocus();
    if (arena_) arena_->Hide();
    TownCameraPose pose = rig_.Pose();
    const float lookout = vault_look_ > 0 && AtVault() ? wartable::Ease(vault_look_) : 0.f;
    if (lookout > 0) {
      // Rotate around the island, not around the edge of the walkable pad.
      // Preserve yaw, focal length and the same chest depth used by X-ray.
      const auto right = pose.Right();
      const auto rim = At(Map().current()) + Vec3(0, 1.35f, 0) - right * 4.1f +
                       Vec3(-right.z, 0, right.x) * 1.95f;
      pose.pitch += (69.f - pose.pitch) * lookout;
      pose.target = pose.target.lerp(rim, lookout);
    }
    // WalkManual/AdvanceLeg and the damped camera have all updated before
    // the render traversal, including frames where only Q/E changes the view.
    world_->Carts().Update(pose,wartable::Pos(hero_),clock_);
    world_->UpdateForView(pose, clock_, kinetic_probe_);
    const bool reference =
        check_ == ChunkCheck::kStreaming && perf_sample_ < 9 && perf_sample_ % 3 == 1;
    if (reference) world_->ShowAllForComparison();
    pass_->ProbeCoverage(reference);
    const auto eye = pose.target + pose.Back() * pose.distance;
    camera_->setPosition3D(eye);
    camera_->lookAt(pose.target, Vec3::UNIT_Y);
    hud_->setVisible(!Locked() && !overlay && !desk && motion_.empty());
    const std::vector<EnemyProjection> projected;
    // Ground the sole and its contact shadow on the same moving plank.
    // Keep the baked walk surface, traversal speed and camera independent of roll.
    const auto feet = BridgeFeet();
    const auto bridge = feet ? world_->Mechanisms().BridgeOffset(*feet) : std::nullopt;
    const float y = bridge ? hero_.y + *bridge : footwork_.visual_y;
    const Vec3 foot = probe_hero_.value_or(Vec3(hero_.x, y, hero_.z));
    const float tilt = profile_.Forge() ? std::max(0.f, pose.pitch - 38.f) : 0.f;
    const auto visual =
        world_->Hero(foot + Vec3(0, slide_ || bridge ? 0.f : footwork_.Lift(stride_), 0),
                     pose.yaw, footwork_.Lean(stride_side_) + 7.f*world_->Passage().Strain(),
                     row_, int(stride_), slide_, tilt, 1.f);
    if (profile_.Forge()) pass_->SetFarBlur(1.f - .48f * lookout);
    pass_->FollowFocus(eye, -pose.Back(), visual, clock_, profile_.focus_distance,
                       profile_.depth_range, probe_focus_,
                       tilt > 0 ? world_->HeroUp() : Vec3::UNIT_Y);
    PortalPrompt();
    const bool exploring =
        !Locked() && !desk && !portal_.Active() && close_age_ < 0 && OnMap() && motion_.empty() && !flat_map_;
    notice_->setPositionY(portal_hud_->isVisible() ? 108.f : 67.f);
    notice_->setVisible(exploring && !portal_.Active() && clock_ < notice_until_);
    const int cable=exploring ? CableHere() : -1;
    const auto action=exploring && !show_routes_ ? LocalAction() : std::string{};
    cable_hud_->setVisible(cable>=0 || !action.empty());
    if (!action.empty()) {
      prompt_destination_=-1;
      if (action!=cable_label_->getString()) {
        cable_label_->setString(action);
        cable_label_->setScale(std::min(1.f,380.f/std::max(1.f,cable_label_->getContentSize().width)));
      }
    }
    if (cable>=0 && cable!=prompt_destination_) {
      cable_label_->setScale(1);
      prompt_destination_=cable;
      const auto& n=Map().config().nodes[cable];
      cable_label_->setString("E / 点击  乘滑索飞降 → "+(n.key=="chain_gate" ? "铁链栈道关" : n.name));
    }
    sprint_status_->setVisible(!desk && close_age_ < 0 && !flat_map_ &&
                               (OnMap() || (!motion_.empty() && !motion_.front().boss)) && Sprint());
    float transfer = 0;
    if (profile_.Forge()) {
      if (portal_.Active() && !portal_.Arriving())
        transfer = -std::sqrt(portal_.Cover());
      else if (arrival_node_ == Map().current())
        transfer = 1.f - wartable::Ease((clock_ - arrived_at_) / .94f);
    }
    world_->Light(pose, eye, foot, clock_, bool(slide_) || RidingCart() || probe_no_shadow_, !probe_no_fire_,
                  Map().current(), transfer);
    ChapterOverlay();
    if (overlay)
      battle_->Draw(run_, projected, camera_->projectGL(visual),
                    camera_->projectGL(visual + Vec3(0, kActorHeight, 0)).y);
  }

  void CheckBattleUI();
  void CheckBattleStaging();
  void Capture(const char* name) {
    Render();
    capture_pending_ = true;
    utils::captureScreen([this](bool ok, const std::string&) {
      if (!ok) throw std::runtime_error("Canyon screenshot capture failed");
      capture_pending_ = false;
    }, (checks_ / name).u8string());
  }
  void Click(Vec2 point) { Pointer(point, true, true); }
  void Pointer(Vec2 point, bool press, bool release) {
    auto* view = static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView());
    auto* window = view->getWindow();
    const auto viewport = view->getViewPortRect();
    const auto cursor = glfwSetCursorPosCallback(window, nullptr);
    const auto button = glfwSetMouseButtonCallback(window, nullptr);
    glfwSetCursorPosCallback(window, cursor);
    glfwSetMouseButtonCallback(window, button);
    if (!cursor || !button) throw std::runtime_error("Missing native GLFW mouse callbacks");
    const double zoom = view->getFrameZoomFactor();
    cursor(window, (viewport.getMinX() + point.x * view->getScaleX()) * zoom,
           (viewport.getMaxY() - point.y * view->getScaleY()) * zoom);
    if (press) button(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
    if (release) button(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
  }
  void LogStreaming(const char* phase, int node, std::optional<int> target = std::nullopt) const;
  void VerifyCoverage(const std::string& location);
  bool CheckStreaming(float dt);
  bool CheckTransitionViews();
  std::vector<uint8_t> ReadWorld() {
    std::vector<uint8_t> pixels;
    pass_->ReadDepthColor([&](Image* image) {
      if (!image) return;
      const auto* data=image->getData();
      pixels.assign(data,data+image->getDataLen());
      image->release();
    });
    return pixels;
  }
  static size_t DifferentPixels(const std::vector<uint8_t>& a,const std::vector<uint8_t>& b) {
    if (a.empty() || a.size()!=b.size()) throw std::runtime_error("Incompatible FBO readback");
    size_t changed=0;
    for (size_t i=0;i+3<a.size();i+=4) {
      if (a[i+3]!=b[i+3]) throw std::runtime_error("Lighting changed linear alpha");
      if (std::abs(int(a[i])-b[i])+std::abs(int(a[i+1])-b[i+1])+std::abs(int(a[i+2])-b[i+2])>11)
        ++changed;
    }
    return changed;
  }
  void CheckForge();
  void CheckForgeCampaign();
  void CheckForgeAtmosphere();
  void CheckForgeKinetics();
  void CheckCanyonKinetics();
  std::optional<KineticRig::Probe> kinetic_probe_;
  void CaptureForgeReel();
  void PlaceForgeFixture(int to);
  enum class ForgeInput { Key, Button, FlatMap, Desk };
  struct ForgeCase {
    int from, to;
    ForgeInput input;
  };
  std::vector<ForgeCase> forge_cases_;
  size_t forge_index_ = 0;
  int forge_phase_ = 0, forge_frames_ = 0;
  float vault_look_ = 0;
  Key forge_key_ = Key::KEY_E;
  void CheckHd2d() {
    const auto need=[](bool value,const char* m) { if (!value) throw std::runtime_error(m); };
    const auto changed_pixels = [&](Image& a, Image& b, int top, int bottom) {
      const size_t w = a.getWidth(), h = a.getHeight();
      need(w && h && w == b.getWidth() && h == b.getHeight(), "Unexpected capture dimensions");
      const size_t channels = a.getDataLen() / (w * h);
      need(channels >= 3 && channels <= 4, "Unexpected capture pixel format");
      size_t count = 0;
      for (size_t p = w * (h * top / 100); p < w * (h * bottom / 100); ++p)
        for (size_t i = p * channels; i < p * channels + 3; ++i)
          if (std::abs(int(a.getData()[i]) - b.getData()[i]) > 8) {
            ++count;
            break;
          }
      return count;
    };
    switch (hd2d_phase_++) {
      case 0: {
        need(world_->RendererState().ActiveLights()==24 && world_->RendererState().ShadowPixels()>10000,
             "Canyon atlas or nearest 24 lights not bound");
        const auto p=rig_.Pose();
        const float fov=CC_RADIANS_TO_DEGREES(2.f*std::atan(1.f/camera_->getProjectionMatrix().m[5]));
        need(std::abs(fov-24.f)<.01f && p.pitch>=24 && p.pitch<=26 &&
                 std::abs(p.distance-33.5f)<.01f &&
                 camera_->getNearPlane()==2.5f && camera_->getFarPlane()==240.f,
             "Canyon long lens or clipping calibration failed");
        const float yaw=p.yaw;
        Press(Key::KEY_Q);
        keys_.erase(Key::KEY_Q);
        need(std::abs(rig_.Pose().yaw-yaw)<.001f,"Yaw jumped on input");
        rig_.Update(hero_,.016f);
        need(rig_.Pose().yaw<yaw && rig_.Pose().yaw>yaw-5,"Yaw did not ease left");
        for (int k=0;k<90;++k) rig_.Update(hero_,.016f);
        need(std::abs(rig_.Pose().yaw-yaw+30)<.02f,"Left yaw limit failed");
        Press(Key::KEY_E);
        keys_.erase(Key::KEY_E);
        for (int k=0;k<90;++k) rig_.Update(hero_,.016f);
        need(std::abs(rig_.Pose().yaw-yaw)<.02f,"E did not ease right");
        const Vec3 high=hero_+Vec3(0,32,0);
        rig_.Update(high,.016f);
        need(rig_.Pose().target.y>p.target.y && rig_.Pose().target.y<p.target.y+4,
             "Altitude follow snapped on a rise");
        for (int k=0;k<80;++k) rig_.Update(high,.016f,1.f,Vec3::UNIT_X);
        const auto cable=rig_.Pose();
        const Vec3 eye=cable.target+cable.Back()*cable.distance;
        need(std::abs(cable.distance-40.5f)<.02f && cable.pitch<=26 && cable.target.x>high.x+1.f &&
             std::abs((high+Vec3(0,.72f,0)-eye).dot(-cable.Back())+
                      CanyonCameraRig::FocusOffset(cable,high)-CanyonCameraRig::kFocusDistance)<.01f,
             "Cable dolly or camera-space focus tracking failed");
        rig_.Reset(hero_);
        probe_frozen_=true;
        Capture("01-exploration.png");
        break;
      }
      case 1: {
        probe_world_=ReadWorld();
        std::array<size_t,3> counts{};
        for (size_t i=3;i<probe_world_.size();i+=4) {
          if (probe_world_[i]==255) continue;  // Clear or saturated, not a measured far surface.
          const float d=CanyonCameraRig::kDepthRange*probe_world_[i]/255.f+pass_->FocusOffset();
          if (d<CanyonCameraRig::kFocusDistance-6.5f) ++counts[0];
          else if (d<=CanyonCameraRig::kFocusDistance+7.5f) ++counts[1];
          else ++counts[2];
        }
        need(counts[0]>100 && counts[1]>100 && counts[2]>100,"FBO has no distinct foreground, focus and far depth");
        probe_no_shadow_=true;
        Render();
        break;
      }
      case 2: {
        probe_shadow_pixels_=DifferentPixels(probe_world_,ReadWorld());
        need(probe_shadow_pixels_>35 && probe_shadow_pixels_<probe_world_.size()/64,
             "travellerShadow is not a localized ground projection");
        probe_no_shadow_=false;
        probe_no_fire_=true;
        Render();
        break;
      }
      case 3: {
        probe_fire_pixels_=DifferentPixels(probe_world_,ReadWorld());
        need(probe_fire_pixels_>1000,"Point lights did not illuminate surrounding objects");
        probe_no_fire_=false;
        probe_focus_=42.f;
        Capture("06-focus-defocused-test.png");
        break;
      }
      case 4: {
        Image sharp, blur;
        need(sharp.initWithImageFile((checks_/"01-exploration.png").u8string()) &&
             blur.initWithImageFile((checks_/"06-focus-defocused-test.png").u8string()) &&
             sharp.getDataLen()==blur.getDataLen(),"Could not inspect lens pass screenshots");
        const size_t lens_pixels = changed_pixels(sharp, blur, 30, 74);
        need(lens_pixels>1200,"lens focus offset did not change the rendered sharp band");
        probe_world_.clear();
        probe_world_.shrink_to_fit();
        probe_focus_=0;
        std::ofstream(checks_/"verification.txt",std::ios::app)
            << "PASS linear-depth FBO foreground/focus/far, lens focus pixels=" << lens_pixels
            << ", 24 warm lights changed pixels=" << probe_fire_pixels_
            << ", travellerShadow changed pixels=" << probe_shadow_pixels_
            << ", Q/E damped ±30°, 24 degree FOV, 24–26 degree pitch, cable dolly and focus tracking\n";
        pass_->SetFarBlur(false);
        Capture("07-far-blur-disabled-test.png");
        break;
      }
      case 5: {
        Image lens, no_far;
        need(lens.initWithImageFile((checks_/"01-exploration.png").u8string()) &&
             no_far.initWithImageFile((checks_/"07-far-blur-disabled-test.png").u8string()) &&
             lens.getDataLen()==no_far.getDataLen(),"Could not isolate canyon far blur");
        const size_t far_pixels = changed_pixels(lens, no_far, 0, 100);
        need(far_pixels > 1000 && far_pixels < size_t(lens.getWidth()) * lens.getHeight() / 3,
             "Far-only lens scatter produced no localized blur");
        std::ofstream(checks_ / "verification.txt", std::ios::app)
            << "PASS 16-tap 7 px far-only blur, changed pixels=" << far_pixels << '\n';
        pass_->SetFarBlur(true);
        // Project the real animated mesh into clear air near the camera.
        // The opaque fixture in front of it on demand uses the same world FBO.
        const auto pose=rig_.Pose();
        probe_frozen_=true;
        probe_no_shadow_=true;
        probe_hero_=pose.target+pose.Back()*(pose.distance-8.f)-Vec3(0,.85f,0);
        occlusion_probe_=world_->MakeOcclusionProbe();
        occlusion_probe_->setPosition3D(pose.target+pose.Back()*(pose.distance-5.f));
        occlusion_probe_->setRotation3D({0,pose.yaw,0});
        occlusion_probe_->setVisible(false);
        world_->EnableHeroXRay(false);
        Render();
        break;
      }
      case 6: {
        probe_world_=ReadWorld();
        size_t actor_depth=0;
        for (size_t i=3;i<probe_world_.size();i+=4)
          if (probe_world_[i]>=14 && probe_world_[i]<=20) ++actor_depth;
        need(actor_depth>1000,"Visible traveller did not write its normal pass depth");
        world_->EnableHeroXRay(true);
        Render();
        break;
      }
      case 7:
        need(!probe_world_.empty() && probe_world_==ReadWorld(),"X-ray drew over the visible traveller");
        occlusion_probe_->setVisible(true);
        world_->EnableHeroXRay(false);
        Render();
        break;
      case 8:
        probe_world_=ReadWorld();
        world_->EnableHeroXRay(true);
        Render();
        break;
      case 9: {
        const auto changed=DifferentPixels(probe_world_,ReadWorld());
        need(changed>100,"Occluded traveller x-ray did not change RGB");
        std::ofstream(checks_/"verification.txt",std::ios::app)
            << "PASS GREATER x-ray only behind opaque wall, RGB pixels=" << changed
            << ", every FBO depth alpha byte unchanged\n";
        occlusion_probe_->setVisible(false);
        probe_hero_.reset();
        probe_no_shadow_=probe_frozen_=false;
        probe_world_.clear();
        break;
      }
      default: break;
    }
  }
  void CheckManualWalk() {
    const auto saved=run_;
    const int start=Map().current(), ap=Map().remaining_ap();
    const Vec3 feet=hero_;
    keys_.insert(Key::KEY_W);
    keys_.insert(Key::KEY_D);
    for (int f=0;f<30;++f) WalkManual(1.f/60.f);
    keys_.clear();
    if (hero_.distance(feet)<2.3f || Map().current()!=start)
      throw std::runtime_error("Real WASD did not freely leave the old 2.25 metre pocket, distance="+
                               std::to_string(hero_.distance(feet)));
    const int dest=Map().GetLegalMoves().front();
    const auto points=canyon_mesh::WalkSurface::Road(Map().config(),start,dest);
    ResetFeet(feet);
    for (size_t i=1;i<points.size() && Map().current()==start;++i) {
      const auto a=wartable::Vec(points[i-1]),b=wartable::Vec(points[i]);
      const int steps=int(std::ceil(a.distance(b)/world_->MaxStride()));
      for (int j=1;j<=steps && Map().current()==start;++j) {
        const auto q=a.lerp(b,float(j)/steps);
        if (!WalkStep(q))
          throw std::runtime_error("First real walk blocked on survey at "+
                                   std::to_string(q.x)+","+std::to_string(q.y)+","+std::to_string(q.z));
      }
    }
    if (Map().current()!=dest || Map().remaining_ap()!=ap-1 || hero_.distance(At(dest))<.7f ||
        !world_->VisibilityMatchesStreaming())
      throw std::runtime_error("Manual district crossing did not update AP/streaming in place");
    run_=saved;
    bool blocked=false;
    for (const auto& portal : Map().blocked_boundary_portals()) {
      const auto& edge=Map().config().edges[portal.edge];
      if (edge.IsCable()) continue;
      const auto path=Map().ShortestPath(start,portal.open_node);
      if (path.empty() || path.size()>4 ||
          std::find(path.begin(),path.end(),Map().config().boss)!=path.end()) continue;
      for (size_t i=1;i<path.size();++i) {
        if (!act::Travel(run_,path[i])) throw std::runtime_error("Could not reach blockade smoke site");
        if (run_.screen==S::Fight) run_.exploration->ResolveBattle(true);
        if (run_.screen==S::Event) run_.exploration->ResolveEvent();
        run_.screen=S::Map;
      }
      const auto gate=world_->Navigation().Boundary(portal.edge,edge.to==portal.open_node);
      const auto at=wartable::Vec(gate.foot), direction=wartable::Vec(gate.direction);
      const int before=Map().remaining_ap();
      ResetFeet(at-.51f*direction);
      if (WalkStep(at-.46f*direction) || Map().remaining_ap()!=before ||
          notice_->getString()!=portal.reason)
        throw std::runtime_error("Physical blockade did not stop and explain entry without AP");
      blocked=true;
      break;
    }
    if (!blocked) throw std::runtime_error("Smoke seed has no nearby barricade");
    std::ofstream(checks_/"verification.txt",std::ios::app)
        << "PASS real WASD beyond 2.25m, AP charged once without a snap, blockade reason with no AP charge\n";
    run_=saved;
    ResetFeet(feet);
    rig_.Reset(feet);
    notice_until_=0;
    world_->UpdateForLocation(start);
    RefreshHud();
  }
  void CheckLive() {
    const auto need = [](bool ok, const char* message) {
      if (!ok) throw std::runtime_error(message);
    };
    if (++frames_ > 2200) throw std::runtime_error("Canyon live smoke timed out");
    if (frames_ < 8) return;
    if (hd2d_phase_<10) { CheckHd2d(); return; }
    if (live_phase_ == 0) {
      need(world_->UsesRealAssets(), "Expected real canyon manifest, five OBJ chunks, backdrop and 26 textures");
      need(desk_->WeatherTime() == 0, "Weather ran in the 3D world");
      const auto legal = Map().GetLegalMoves();
      need(!legal.empty(), "No opening destination");
      check_from_ = Map().current();
      check_to_ = legal.front();
      CheckManualWalk();
      ++live_phase_;
    } else if (live_phase_ == 1) {
      Press(Key::KEY_M);
      keys_.erase(Key::KEY_M);
      desk_->Skip();
      need(desk_->Cold() && desk_->WeatherCount() == 152 && !desk_->QuickMove(),
           "Cold desk, weather counts or default checkbox state are incorrect");
      const float weather = desk_->WeatherTime();
      const auto point = desk_->Pin(Map().config().nodes[check_to_].key);
      need(desk_->Hit(point) == Map().config().nodes[check_to_].key, "Default pointer did not hit node");
      Click(point);
      need(desk_->Visible() && close_age_ >= 0 && Map().current() == check_from_,
           "Default map choice must close before walking");
      live_weather_ = weather;
      ++live_phase_;
    } else if (live_phase_ == 2 && close_age_ < 0 && !motion_.empty()) {
      need(!desk_->Visible() && hero_.distance(At(check_to_)) > .1f,
           "Default map choice teleported instead of walking");
      const Vec3 start = hero_;
      constexpr float dt = 1.f / 60;
      Advance(dt);
      const float walk = hero_.distance(start);
      Press(Key::KEY_RIGHT_SHIFT);
      const Vec3 middle = hero_;
      Advance(dt);
      const float sprint = hero_.distance(middle);
      keys_.erase(Key::KEY_RIGHT_SHIFT);
      const Vec3 next = hero_;
      Advance(dt);
      need(std::abs(sprint / walk - 2.f) < .002f &&
               std::abs(hero_.distance(next) / walk - 1.f) < .002f,
           "Right Shift failed exact 2x walk and immediate release");
      need(desk_->WeatherTime() > live_weather_, "Desk weather never advanced");
      live_weather_ = desk_->WeatherTime();
      ++live_phase_;
    } else if (live_phase_ == 3 && motion_.empty()) {
      need(desk_->WeatherTime() == live_weather_, "Hidden weather did not pause");
      world_->UpdateForLocation(Map().current());
      need(world_->VisibilityMatchesStreaming(), "Chunk handoff failed after default walk");
      if (run_.screen == S::Fight) run_.exploration->ResolveBattle(true);
      if (run_.screen == S::Event) run_.exploration->ResolveEvent();
      run_.screen = S::Map;
      Choose("@open");
      desk_->Skip();
      Press(Key::KEY_F);
      keys_.erase(Key::KEY_F);
      need(desk_->QuickMove(), "F did not set quick movement");
      const auto button = WarTable::QuickButtonCenter();
      Click(button);
      need(!desk_->QuickMove(), "Checkbox click did not clear quick movement");
      Click(button);
      need(desk_->QuickMove(), "Checkbox click did not set quick movement");
      live_weather_ = desk_->WeatherTime();
      ++live_phase_;
    } else if (live_phase_ == 4 && desk_->WeatherTime() > live_weather_ + .47f) {
      ++live_phase_;
      Capture("02-snow-gale-war-table.png");
    } else if (live_phase_ == 5) {
      check_ap_ = Map().remaining_ap();
      const auto safe = desk_->Pin(Map().config().nodes[check_from_].key);
      const auto choice = desk_->Hit(safe);
      need(choice == Map().config().nodes[check_from_].key, "Could not select return node");
      live_piece_ = desk_->TravelerPosition();
      Click(safe);
      const auto& streamer = world_->Streaming();
      need(desk_->Visible() && desk_->Hopping() && desk_->Hit(safe).empty() &&
               Map().current() == check_from_ && Map().remaining_ap() == check_ap_ - 1 &&
               hero_.distance(At(check_from_)) < .001f &&
               streamer.State(streamer.ChunkFor(check_from_)) == streaming::ChunkState::kLoadedVisible &&
               world_->VisibilityMatchesStreaming(),
           "Fast move did not atomically update position, AP, lock and chunk visibility");
      live_weather_ = clock_;
      ++live_phase_;
    } else if (live_phase_ == 6 && clock_ > live_weather_ + .17f) {
      need(desk_->Hopping() && desk_->TravelerPosition().distance(live_piece_) > .015f,
           "Fast traveler did not animate during the hop");
      ++live_phase_;
      Capture("03-quick-hop-in-flight.png");
    } else if (live_phase_ == 7 && !desk_->Hopping()) {
      need(desk_->Visible() && close_age_ < 0 && OnMap(),
           "Safe fast target closed the desk");
      ++live_phase_;
      Capture("04-quick-hop-landed.png");
    } else if (live_phase_ == 8) {
      int fresh = -1;
      for (const int id : Map().GetLegalMoves())
        if (Map().visibility()[id] != exploration::VisibilityState::kVisited) { fresh = id; break; }
      need(fresh >= 0, "No fresh node for forced-encounter smoke");
      const auto before = Map().visibility();
      Click(desk_->Pin(Map().config().nodes[fresh].key));
      need(desk_->Hopping() && desk_->Visible() && quick_encounter_ &&
               Map().visibility() != before && Map().visibility()[fresh] == exploration::VisibilityState::kVisited &&
               desk_->DispersingClouds() > 0,
           "Fast encounter did not start fog clearing or defer transition");
      ++live_phase_;
    } else if (live_phase_ == 9 && close_age_ < 0 && !desk_->Visible()) {
      need(!OnMap() && hero_.distance(At(Map().current())) < .001f,
           "Fast encounter did not enter the scene at its destination");
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "PASS real chunk/material assets, cold fog and 128 snow + 24 gale particles, no hidden weather\n"
          << "PASS default walk, right Shift 2.0x / release 1.0x, F and mouse checkbox\n"
          << "PASS fast hop duration/lock, AP and fog, immediate world/chunk landing, safe continuation, delayed forced encounter\n";
      result_ = 0;
      Director::getInstance()->end();
    }
  }
  void CheckZipline() {
    // Native presentation smoke, independent of the combat AI: settle intervening encounters
    // directly in the core, then use the same keyed map choice as the interactive client.
    if (++frames_ > 7200) throw std::runtime_error("Canyon smoke timed out");
    if (frames_ < 8) return;
    if (check_presentation_ >= 3) {
      CheckFastZipline();
      return;
    }
    if (close_age_ >= 0) return;
    if (!motion_.empty()) {
      if (check_started_ && motion_.front().traversal == E::kZipline) {
        world_->UpdateForLocation(check_from_,check_to_);
        const auto& s = world_->Streaming();
        if (!world_->VisibilityMatchesStreaming() || s.State(s.ChunkFor(check_to_)) !=
                streaming::ChunkState::kLoadedVisible)
          throw std::runtime_error("Canyon target chunk disappeared in flight");
        world_->UpdateForView(rig_.Pose(), clock_);
        if (slide_) {
          const auto right=rig_.Pose().Right();
          const auto cel=exploration::presentation::ZiplineAtlas(*slide_,wartable::Vec(slide_->tangent).dot(right)>=0);
          if (!world_->UsingZiplineAtlas() || world_->HeroFrame()!=Vec2(float(cel.column),float(cel.row)))
            throw std::runtime_error("Canyon native zipline did not apply the sampled atlas frame");
          zip_rows_seen_ |= 1u << cel.row;
        }
      }
      if (check_started_ && !saw_air_ && slide_ && slide_->speed_norm>.85f &&
          slide_->gripping && hero_.distance(motion_.front().from) > 1.f &&
          hero_.distance(motion_.front().to) > 1.f) {
        saw_air_ = true;
        Capture("03-canyon-airborne.png");
      }
      return;
    }
    if (check_started_) {
      if (run_.screen == S::Fight) run_.exploration->ResolveBattle(true);
      if (run_.screen == S::Event) run_.exploration->ResolveEvent();
      run_.screen = S::Map;
      Choose("@flat");
      const bool reverse_pick = !Hit(FlatPoint(check_from_)).empty();
      const bool reverse = Move(check_from_);
      if (reverse || reverse_pick || !saw_air_ || Map().current() != check_to_ ||
          Map().remaining_ap() != check_ap_ - 1 || hero_.distance(check_landing_) > .001f ||
          !world_->LocalStep(check_to_,hero_,hero_))
        throw std::runtime_error("Invalid native zipline movement or landing");
      if (world_->UsingZiplineAtlas() || (zip_rows_seen_&9u)!=9u || !(zip_rows_seen_&6u))
        throw std::runtime_error("Canyon native zipline missed a phase or did not restore the walk atlas");
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "PASS dedicated zipline atlas through hook/ride/land and restored walk atlas\n"
          << "PASS 2D/3D forward selection, E/click launch, 2.65 s three-phase ride, safe landing, AP charged once, reverse denied\n";
      run_ = std::move(*zip_snapshot_);
      zip_snapshot_.reset();
      ResetFeet(At(Map().current()));
      world_->UpdateForLocation(Map().current());
      Choose("@open");
      desk_->Skip();
      Render();
      Click(WarTable::QuickButtonCenter());
      if (!desk_->QuickMove()) throw std::runtime_error("Could not enable fast zipline");
      const auto pin = desk_->Pin(Map().config().nodes[check_to_].key);
      live_piece_ = desk_->TravelerPosition();
      check_presentation_ = 3;
      live_weather_ = clock_;
      Click(pin);
      if (!desk_->Hopping() || !desk_->Visible() || hero_.distance(At(check_to_)) > .001f ||
          Map().current() != check_to_ || Map().remaining_ap() != check_ap_ - 1)
        throw std::runtime_error("Forward fast zipline did not teleport immediately");
      return;
    }
    if (run_.screen == S::Fight) run_.exploration->ResolveBattle(true);
    if (run_.screen == S::Event) run_.exploration->ResolveEvent();
    run_.screen = S::Map;
    if (check_from_ < 0) {
      for (size_t i = 0; i < Map().config().edges.size(); ++i) {
        const auto& e = Map().config().edges[i];
        if (e.traversal != E::kZipline || Map().blocked()[i]) continue;
        if (zipline_launch_ && e.from + 1 != zipline_launch_) continue;
        auto path = Map().ShortestPath(Map().current(), e.from);
        if (path.empty() || std::find(path.begin(), path.end(), Map().config().boss) != path.end())
          continue;
        check_from_ = e.from;
        check_to_ = e.to;
        break;
      }
      if (check_from_ < 0) throw std::runtime_error("Canyon smoke seed has no usable launch");
    }
    if (Map().current() != check_from_) {
      auto path = Map().ShortestPath(Map().current(), check_from_);
      if (path.size() < 2 || !Move(path[1])) throw std::runtime_error("Canyon smoke approach failed");
      return;
    }
    const auto& key = Map().config().nodes[check_to_].key;
    if (check_presentation_ == 0) {
      Choose("@flat");
      if (Hit(FlatPoint(check_to_)) != key)
        throw std::runtime_error("Native flat map did not select the outgoing cable");
      flat_hover_->setString(Map().config().nodes[check_to_].name + " " +
                             exploration::presentation::kZiplineLabel);
      ++check_presentation_;
      Capture("01-canyon-flat-map.png");
      return;
    }
    if (check_presentation_ == 1) {
      Choose("@open");
      desk_->Skip();
    }
    const auto p = desk_->Pin(key);
    desk_->Hover(p);
    const auto& rows = desk_->Card().rows;
    if (desk_->Hit(p) != key || std::find(rows.begin(), rows.end(),
                                         exploration::presentation::kZiplineLabel) == rows.end())
      throw std::runtime_error("Native war table did not advertise the outgoing cable");
    if (check_presentation_ == 1) {
      ++check_presentation_;
      Capture("02-canyon-war-table.png");
      return;
    }
    check_ap_ = Map().remaining_ap();
    zip_snapshot_ = run_;
    check_started_ = true;
    desk_->Close();
    const auto cable=exploration::presentation::CableFor(Map().config(),check_from_,check_to_);
    // Exercise the actual platform hit even if the current bake omits the
    // cell directly under the pulley. Restore a supported standing position.
    const Vec3 supported=hero_;
    ResetFeet(wartable::Vec(cable.launch)-Vec3(0,1.45f,0));
    if (CableHere()!=check_to_) throw std::runtime_error("Real elevated launch platform missed");
    ResetFeet(supported);
    Render();
    const Vec2 button(480,47);
    if (CableHere()!=check_to_ || Hit(button)!="@cable")
      throw std::runtime_error("Native launch prompt did not expose the cable");
    if (zipline_launch_==16) Click(button);
    else { Press(Key::KEY_E); keys_.erase(Key::KEY_E); }
    if (motion_.empty() || motion_.back().traversal!=E::kZipline)
      throw std::runtime_error("Native launch prompt did not queue flight");
    check_landing_=motion_.back().to;
  }
  void CheckFastZipline() {
    if (check_presentation_ == 3 && clock_ - live_weather_ > .16f) {
      if (!desk_->Hopping() || desk_->TravelerPosition().y < live_piece_.y + .08f)
        throw std::runtime_error("Fast zipline traveler did not follow the aerial cable");
      ++check_presentation_;
      Capture("05-canyon-fast-cable.png");
      return;
    }
    if (check_presentation_ != 4 || desk_->Hopping() || close_age_ >= 0) return;
    if (run_.screen == S::Fight) run_.exploration->ResolveBattle(true);
    if (run_.screen == S::Event) run_.exploration->ResolveEvent();
    run_.screen = S::Map;
    if (Move(check_from_, TravelStyle::Hop) || Map().remaining_ap() != check_ap_ - 1)
      throw std::runtime_error("Reverse fast zipline was not denied");
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS fast forward cable hops above the desk, immediate 3D landing, AP charged once, reverse denied\n";
    result_ = 0;
    Director::getInstance()->end();
  }

  static constexpr float kWalkSpeed = canyon_motion::kWalkSpeed;
  std::shared_ptr<int> lifetime_=std::make_shared<int>(0);
  TerrainBatches terrain_;
  std::function<bool(ChapterKind)> preload_;
  std::function<void()> leave_to_title_;
  float return_until_ = -1;
  SwitchChapter switch_chapter_;
  LayerColor* veil_=nullptr;
  LayerColor* title_band_=nullptr;
  Label* chapter_title_=nullptr;
  float arrival_time_=-1, exit_time_=0, approach_fade_=0;
  bool snow_=false, departing_=false, changing_=false;
  int unified_phase_=0, unified_frames_=0;
  ChapterProfile profile_;
  act::Run run_;
  Chapter chapter_;
  fs::path checks_;
  int& result_;
  Camera* camera_ = nullptr;
  WorldPass* pass_ = nullptr;
  Node* screen_ = nullptr;
  Node* hud_ = nullptr;
  Node* cable_hud_ = nullptr;
  Node* portal_hud_ = nullptr;
  std::vector<std::pair<std::string, Rect>> portal_buttons_;
  int prompt_pad_ = -1;
  bool portal_hop_ = false;
  float arrived_at_ = -5;
  int arrival_node_ = -1;
  travel::PortalTransition portal_;
  std::optional<travel::Plan> pending_portal_;
  Label* notice_ = nullptr;
  Label* cable_label_=nullptr;
  int prompt_destination_=-1;
  float notice_until_ = 0;
  bool show_routes_ = false;
  Label* flat_hover_ = nullptr;
  Label* sprint_status_ = nullptr;
  Sprite* curtain_ = nullptr;
  std::unique_ptr<CanyonWorld> world_;
  std::unique_ptr<WarTable> desk_;
  std::unique_ptr<BattleStage> battle_;
  std::unique_ptr<duel::Arena> arena_;
  float battle_dt_ = 0;
  int staging_node_ = 0;
  std::vector<std::pair<std::string, Rect>> choices_;
  std::deque<Leg> motion_;
  std::string down_;
  Vec3 hero_, focus_;
  Vec3 check_landing_;
  CanyonCameraRig rig_;
  canyon_motion::Footwork footwork_;
  exploration::Vec3 slide_tangent_;
  std::optional<exploration::presentation::SlideFrame> slide_;
  float clock_ = 0, age_ = 0, stride_ = 0, close_age_ = -1, stride_side_=0;
  bool walking_=false;
  int row_ = 0, close_destination_ = -1;
  ExplorationKeys keys_;
  int frames_ = 0, check_from_ = -1, check_to_ = -1, check_ap_ = 0, check_presentation_ = 0;
  ChunkCheck check_;
  bool external_table_;
  std::unique_ptr<act::Run> campaign_reference_;
  int campaign_steps_ = 0;
  bool saw_fight_ = false, saw_vault_ = false, saw_boss_ = false, saw_victory_ = false;
  int zipline_launch_;
  std::string desk_fallback_;
  size_t perf_edge_ = 0, perf_crossings_ = 0;
  int perf_view_ = 0;
  size_t perf_node_ = 0, perf_chunks_ = 0, perf_max_ = 0, perf_batches_ = 0;
  std::uint64_t perf_triangles_ = 0, perf_draws_ = 0, perf_visible_ = 0;
  int perf_sample_ = 0, capture_node_ = -1;
  std::vector<float> perf_ms_;
  std::vector<uint8_t> perf_reference_;
  int live_phase_ = 0;
  float live_weather_ = 0;
  Vec3 live_piece_;
  int hd2d_phase_=0;
  bool probe_frozen_=false, probe_no_shadow_=false, probe_no_fire_=false;
  std::optional<Vec3> probe_hero_;
  Node* occlusion_probe_=nullptr;
  unsigned zip_rows_seen_=0;
  float probe_focus_=0;
  std::vector<uint8_t> probe_world_;
  size_t probe_shadow_pixels_=0, probe_fire_pixels_=0;
  std::optional<act::Run> zip_snapshot_;
  bool check_started_ = false, saw_air_ = false, flat_map_ = false, capture_pending_ = false,
       quick_encounter_ = false;
};
}  // namespace market

#include "chapter_transition.h"
#include "canyon_stream_checks.h"
#include "forge_native_checks.h"
#include "unified_checks.h"
#include "battle_ui_checks.h"
#include "battle_staging_checks.h"
