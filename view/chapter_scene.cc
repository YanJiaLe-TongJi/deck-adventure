#include "view/chapter_scene.h"
#include "view/zipline_presentation.h"

#include <mmsystem.h>
#include <shellapi.h>
#include <windows.h>

#include <charconv>
#include <chrono>
#include <functional>
#include <optional>
#include <sstream>
#include <string_view>
#include <tuple>
#include <utility>

#include "chapter/advisor.h"
#include "view/adventure_art.h"
#include "view/battle_motion.h"
#include "view/battle_scene.h"
#include "view/chapter_art.h"
#include "view/chapter_save.h"
#include "view/combat_icons.h"
#include "view/hd2d/landmark_stage.h"
#include "view/menu_preferences.h"
#include "view/page_transition.h"
#include "view/pile_browser.h"
#include "view/presentation3d/diorama_map_scene_3d.h"
#include "view/presentation3d/visual_registry.h"
#include "view/presentation3d/world.h"
#include "view/ui.h"

namespace arena {
namespace {
using namespace ui;
using namespace act;
namespace world = presentation3d;
constexpr int kHero = 0;
constexpr int kFirstEnemy = 100;
constexpr int kExitsPerPage = 3;
const char* RouteKind(Room room) {
  switch (room) {
    case Room::Battle:
      return "monster";
    case Room::Unknown:
      return "event";
    case Room::Elite:
      return "elite";
    case Room::Rest:
      return "rest";
    case Room::Treasure:
      return "treasure";
    case Room::Shop:
      return "shop";
    case Room::Boss:
      return "boss";
  }
  return "event";
}
const char* RegionKit(Region r) {
  switch (r) {
    case Region::Grove:
      return "grove";
    case Region::Docks:
      return "docks";
    case Region::Hive:
      return "hive";
    case Region::Glory:
      return "glory";
  }
  return "grove";
}
using K = cocos2d::EventKeyboard::KeyCode;
using std::to_string;
constexpr unsigned bg = 0x161f23, paper = 0x252e31, edge = 0x495351, muted = 0xb0b6a7,
                   white = 0xf5e9cc;
constexpr unsigned gold = 0xedbb75, green = 0xa3c9a0, red = 0xe99c80, blue = 0x9ac7ca,
                   dark = 0x182226;
const char* ScreenCode(Screen s) {
  const char* names[]{"NEOW", "MAP",      "FIGHT",  "REWARD", "EVENT", "REST",
                      "SHOP", "TREASURE", "SELECT", "WON",    "LOST"};
  return names[int(s)];
}
unsigned Tint(Room room) {
  static const unsigned palette[]{0xd5a389, 0xadcabb, 0xe59a79, 0xdcb277,
                                  0xead498, 0xa8c7c8, 0xf4ca83};
  return palette[int(room)];
}
enum class MenuPage { Home, Modes, Prepare, Settings, Timeline, Profiles, Quit, Replace };
enum class CombatPanel { None, Pause, Map, Settings, SaveLoad, Abandon, Log };
struct Hit {
  Rect box;
  std::function<void()> fn;
};
class ChapterScene final : public cocos2d::Scene {
 public:
  CREATE_FUNC(ChapterScene);
  bool init() override {
    if (!Scene::init()) return false;
    classic_map_ =
        std::wstring_view(GetCommandLineW()).find(L"--classic-map") != std::wstring_view::npos;
    world_ = world::World3D::Attach(this);
    if (!world_) return false;
    diorama_ = world::DioramaMapScene3D::Attach(this);
    if (!diorama_) return false;
    landmarks_ = hd2d::LandmarkStage::Attach(this);
    page_ = cocos2d::Node::create();
    addChild(page_);
    prefs_.Load();
    save_ = ChapterSave(prefs_.slot);
    slot_state_ = save_.Load(run_);
    have_run_ = slot_state_ == ChapterSave::LoadResult::kOk;
    if (have_run_) ascension_ = run_.player.ascension;
    if (have_run_) {
      region_ = run_.origin;
      seed_ = to_string(run_.seed);
    }
    auto* touch = cocos2d::EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (PageTurning(this) || walking_ || ending_fight_) return false;
      press_ = t->getLocation();
      if (piles_.Visible()) return true;
      pressed_card_ = panel_ == CombatPanel::None && !menu_ && !inventory_ && !replaying_ &&
                              run_.screen == Screen::Fight
                          ? HandAt(press_)
                          : -1;
      dragging_ = false;
      return true;
    };
    touch->onTouchMoved = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (piles_.Visible() || pressed_card_ < 0 || PageTurning(this)) return;
      auto pos = t->getLocation();
      if (!dragging_ && pos.y > press_.y + 12) {
        dragging_ = true;
        selected_ = pressed_card_;
        ApplyFocus(selected_);
        DrawAim();
      }
      if (dragging_) {
        pointer_ = pos;
        pointing_at_ = EnemyAt(pos);
        if (Def(run_.fight.hand[selected_].kind).aim != Aim::Enemy) {
          hand_faces_[selected_]->stopActionByTag(motion::kPoseAction);
          hand_faces_[selected_]->setPosition(pos);
        }
      }
    };
    touch->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) {
      pressed_card_ = -1;
      if (dragging_) CancelAim();
      dragging_ = false;
    };
    touch->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (PageTurning(this) || walking_) return;
      auto pos = t->getLocation();
      if (piles_.Visible()) {
        piles_.Click(pos);
        UpdateTitle();
        return;
      }
      int pressed = pressed_card_;
      pressed_card_ = -1;
      if (dragging_) {
        dragging_ = false;
        if (selected_ < 0) return;
        int target = EnemyAt(pos);
        if (Def(run_.fight.hand[selected_].kind).aim == Aim::Enemy ? target >= 0 : pos.y > 73)
          Do({Input::Cast, selected_, target >= 0 ? target : target_});
        else
          CancelAim();
        return;
      }
      if (pressed >= 0 && HandAt(pos) == pressed && (selected_ < 0 || EnemyAt(pos) < 0)) {
        SelectCard(pressed);
        return;
      }
      for (auto i = hits_.rbegin(); i != hits_.rend(); ++i)
        if (i->box.containsPoint(pos)) {
          auto fn = i->fn;
          fn();
          return;
        }
      if (menu_ || inventory_ || panel_ != CombatPanel::None || replaying_ || reward_receipt_)
        return;
      if (Facility() && world_->PickLandmark(pos)) {
        BrowseRoom(!browsing_);
      } else if (run_.screen == Screen::Map) {
        if (LocationArt()) {
          const auto& map = *run_.exploration;
          if (viewed_site_ >= 0 && viewed_site_ != map.current()) return;
          int picked = landmarks_->Pick(map.config(), viewed_site_, pos);
          if (picked >= 0) InspectOrWalk(picked);
          return;
        }
        const int column = InValley(run_) ? diorama_->PickNode(pos) : world_->PickRoute(pos);
        if (column >= 0)
          SelectExit(column);
        else if (InValley(run_)) {
          const int blocked = diorama_->PickRoadblock(pos);
          if (blocked >= 0) {
            const auto& c = run_.exploration->config();
            const auto& road = c.edges[blocked];
            selected_column_ = -1;
            notice_ = c.nodes[road.from].name + " 至 " + c.nodes[road.to].name + " 已封堵";
            Render();
          }
        }
      } else if (run_.screen == Screen::Fight) {
        const int foe = EnemyAt(pos);
        if (foe >= 0)
          TargetEnemy(foe);
        else if (selected_ >= 0 && pos.y > 65 && pos.y < 327) {
          notice_ = "请选择可攻击的敌人";
          Render();
        }
      }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    auto* mouse = cocos2d::EventListenerMouse::create();
    mouse->onMouseScroll = [this](cocos2d::EventMouse* event) {
      if (!menu_ && !inventory_ && !walking_ && !replaying_ && !piles_.Visible() &&
          run_.screen == Screen::Map && InValley(run_) && !LocationArt() && !PageTurning(this)) {
        diorama_->ZoomAt({event->getCursorX(), event->getCursorY()}, -event->getScrollY());
        Render();
      }
    };
    mouse->onMouseMove = [this](cocos2d::EventMouse* event) {
      if (PageTurning(this) || walking_) return;
      Vec2 pos(event->getCursorX(), event->getCursorY());
      cursor_ = pos;
      if (panel_ != CombatPanel::None) return;
      if (piles_.Visible()) return;
      if (!menu_) {
        if (!inventory_ && run_.screen == Screen::Reward && reward_cards_) RewardHover(pos);
        if (!inventory_ && run_.screen == Screen::Fight) {
          if (selected_ >= 0) {
            pointer_ = pos;
            pointing_at_ = EnemyAt(pos);
          } else {
            HandPreview(pos);
          }
          const int hovered = EnemyAt(pos);
          world_->Highlight(hovered >= 0 ? ActorId(hovered) : ActorId(target_));
        }
        if (!reward_receipt_ && !inventory_ && run_.screen == Screen::Shop && browsing_)
          ShopPreview(pos);
        if (inventory_ && tab_ <= 1) InventoryPreview(pos);
        return;
      }
      if (menu_page_ == MenuPage::Home) {
        const int count = static_cast<int>(HomeItems().size());
        for (int i = 0; i < count; ++i)
          if (i != home_focus_ && Rect(242, HomeY(i) - 10, 156, 20).containsPoint(pos)) {
            home_focus_ = i;
            Paint();
            break;
          }
      } else if (menu_page_ == MenuPage::Modes) {
        for (int i = 0; i < 3; ++i)
          if (i != mode_ && Rect(76 + i * 166, 87, 156, 177).containsPoint(pos)) {
            mode_ = i;
            Paint();
            break;
          }
      }
    };
    mouse->onMouseUp = [this](cocos2d::EventMouse* e) {
      if (!piles_.Visible() &&
          e->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT && selected_ >= 0 &&
          !PageTurning(this))
        CancelAim();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* keys = cocos2d::EventListenerKeyboard::create();
    keys->onKeyReleased = [this](K k, cocos2d::Event*) { Key(k); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
    Render();
    scheduleUpdate();
    return true;
  }
  void update(float dt) override {
    PositionHeadLabels();
    if (piles_.Visible() || panel_ != CombatPanel::None || walking_) return;
    if (aim_ && !ending_fight_ && !PageTurning(this)) {
      aim_time_ += dt;
      PaintAim();
    }
    if (ending_fight_ || PageTurning(this) || !replaying_ || !autoplay_ || inventory_ ||
        replay_pos_ >= line_.size())
      return;
    elapsed_ += dt;
    if (elapsed_ >= (prefs_.fast ? 0.20f : 0.55f)) {
      elapsed_ = 0;
      ReplayStep();
    }
  }
  void onEnterTransitionDidFinish() override {
    Scene::onEnterTransitionDidFinish();
    Paint();
    Reveal();
  }

 private:
  void T(const string& s, int x, int y, int size, unsigned color = white,
         Align align = Align::kLeft) {
    Text(page_, s, x, y, size, color, align);
  }
  void Lines(const string& s, int x, int y, int width, int size, unsigned color, int limit = 4) {
    auto lines = Wrapped(s, width, size);
    for (int i = 0; i < int(lines.size()) && i < limit; ++i)
      T(lines[i], x, y - i * (size + 4), size, color);
  }
  void Btn(int x, int y, int w, int h, const string& label, std::function<void()> fn,
           bool accent = false, bool enabled = true) {
    Rect b(float(x), float(y), static_cast<float>(w), static_cast<float>(h));
    Button(page_, canvas_, b, label,
           !enabled ? 0x262d30
           : accent ? 0x594736
                    : paper,
           !enabled ? 0x3a4242
           : accent ? 0xa88155
                    : edge,
           !enabled ? 0x78837d
           : accent ? gold
                    : white);
    if (enabled) hits_.push_back({b, std::move(fn)});
  }
  void Glass(int x, int y, int w, int h) {
    RoundRect(canvas_, x, y, w, h, 3.6f, cocos2d::Color4F(.56f, .49f, .35f, .76f));
    RoundRect(canvas_, x + .55f, y + .55f, w - 1.1f, h - 1.1f, 3.1f,
              cocos2d::Color4F(.047f, .081f, .092f, .94f));
  }
  void HudButton(int x, int y, int w, int h, const string& label, std::function<void()> fn,
                 bool accent = false, bool enabled = true) {
    Glass(x, y, w, h);
    if (accent) Box(canvas_, x, y, w, 1, 0xbd935b);
    T(label, x + w / 2, y + h / 2, 9, !enabled ? muted : accent ? gold : white, Align::kCenter);
    if (enabled) ClickBox(x, y, w, h, std::move(fn));
  }
  void ClickBox(int x, int y, int w, int h, std::function<void()> fn) {
    hits_.push_back({Rect(float(x), float(y), float(w), float(h)), std::move(fn)});
  }
  bool CanContinue() const {
    return have_run_ && run_.screen != Screen::Won && run_.screen != Screen::Lost;
  }
  void ReplayStep() {
    if (!replaying_ || replay_pos_ >= line_.size()) return;
    auto input = line_[replay_pos_++];
    inventory_ = false;
    if ((input.type == Input::Cast || input.type == Input::Drink) && input.target >= 0)
      target_ = input.target;
    if (replay_pos_ == line_.size()) autoplay_ = false;
    Do(input, true);
  }
  void TogglePlayback() {
    autoplay_ = !autoplay_;
    elapsed_ = 0;
    Render();
  }
  void Fresh(bool watch = false, bool confirmed = false) {
    browsing_ = false;
    std::uint64_t value = 0;
    auto res = std::from_chars(seed_.data(), seed_.data() + seed_.size(), value);
    if (seed_.empty() || res.ec != std::errc() || res.ptr != seed_.data() + seed_.size()) {
      editing_ = true;
      notice_ = "请输入有效的非负整数种子";
      Render();
      return;
    }
    if (ascension_ > save_.Unlocked()) {
      notice_ = "请先通关上一进阶";
      Render();
      return;
    }
    region_ = classic_map_ ? StartingRegion(value) : Region::Grove;
    if (watch && !replaying_) {
      std::ostringstream encoded;
      string result;
      Run verified;
      if (!WriteWinningRun(encoded, value, region_, 32, result, ascension_, !classic_map_)) {
        notice_ = "此种子在本次搜索预算内未找到胜线";
        Render();
        return;
      }
      std::istringstream log(encoded.str());
      if (!Replay(log, verified, result, &line_)) {
        notice_ = "录制校验未通过";
        Render();
        return;
      }
      if (have_run_) parked_ = std::move(run_);
      replaying_ = true;
    }
    auto opening =
        classic_map_ ? Start(value, region_, ascension_) : StartValley(value, ascension_);
    if (!replaying_) {
      if (!confirmed && save_.NeedsConfirmation()) {
        menu_ = true;
        Go(MenuPage::Replace);
        return;
      }
      if (!save_.Begin(opening, confirmed)) {
        menu_ = true;
        menu_page_ = MenuPage::Prepare;
        notice_ = "新存档校验或写入失败，原存档和备份已保留";
        Render();
        return;
      }
      slot_state_ = ChapterSave::LoadResult::kOk;
    }
    replay_pos_ = 0;
    autoplay_ = replaying_;
    elapsed_ = 0;
    world_->Skip();
    actor_keys_.clear();
    actor_ids_.clear();
    selected_column_ = -1;
    viewed_site_ = -1;
    route_page_ = 0;
    log_.clear();
    run_ = std::move(opening);
    have_run_ = true;
    menu_ = editing_ = inventory_ = false;
    tab_ = page_num_ = 0;
    target_ = 0;
    notice_.clear();
    Render();
  }
  void MainMenu() {
    world_->Skip();
    selected_column_ = -1;
    route_page_ = 0;
    panel_ = CombatPanel::None;
    reward_cards_ = reward_receipt_ = false;
    if (replaying_) {
      replaying_ = autoplay_ = false;
      line_.clear();
      have_run_ = parked_.has_value();
      if (parked_) run_ = std::move(*parked_);
      parked_.reset();
    }
    menu_ = true;
    menu_page_ = MenuPage::Home;
    home_focus_ = 0;
    editing_ = inventory_ = false;
    notice_.clear();
    Render();
  }
  void EnsureTarget() {
    if (run_.screen != Screen::Fight) return;
    const auto& foes = run_.fight.foes;
    if (target_ >= 0 && target_ < int(foes.size()) && foes[target_].Alive() &&
        !foes[target_].bursting)
      return;
    target_ = 0;
    for (int i = 0; i < int(foes.size()); ++i)
      if (foes[i].Alive() && !foes[i].bursting) {
        target_ = i;
        break;
      }
  }
  void Resume() {
    browsing_ = false;
    viewed_site_ = LocationArt() ? run_.exploration->current() : -1;
    selected_column_ = -1;
    EnsureTarget();
    if (run_.screen == Screen::Reward) BeginRewards();
    menu_ = editing_ = false;
    ascension_ = run_.player.ascension;
    region_ = run_.origin;
    seed_ = to_string(run_.seed);
    notice_.clear();
    Render();
  }
  void Training() {
    Shutter(this, false, [] { cocos2d::Director::getInstance()->pushScene(NewBattleScene()); });
  }
  void Reroll() {
    Random rng{static_cast<std::uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count())};
    seed_ = to_string(1 + rng.Below(9999999));
    editing_ = false;
    notice_.clear();
    Render();
  }
  string BossTitle() const { return run_.boss ? "首领 · " + run_.boss->name : "自由巡景 · 无首领"; }
  bool HasIntel() const { return run_.screen == Screen::Fight || run_.boss; }
  void Intel() {
    if (!HasIntel()) {
      notice_ = "自由巡景中没有敌人";
      Render();
      return;
    }
    inventory_ = true;
    tab_ = 3;
    page_num_ = 0;
    Render();
  }
  void Inventory() {
    if (!inventory_ && run_.screen == Screen::Fight) {
      OpenPile(Pile::Deck);
      return;
    }
    inventory_ = !inventory_;
    tab_ = page_num_ = 0;
    Render();
  }
  void Do(Input a, bool playback_step = false) {
    if (ending_fight_ || walking_) return;
    hovered_card_ = -1;
    if (replaying_ && !playback_step) return;
    auto prev = run_.screen;
    int drawn = run_.fight.cards_drawn, turn = run_.fight.turn;
    bool cast = prev == Screen::Fight && a.type == Input::Cast && a.index >= 0 &&
                a.index < int(run_.fight.hand.size());
    int picture = cast ? int(run_.fight.hand[a.index].kind) : 0;
    Vec2 cast_from = cast && a.index < int(hand_faces_.size()) ? hand_faces_[a.index]->getPosition()
                                                               : CardCenter(a.index);
    const int old_hp = run_.fight.hp;
    const int old_block = run_.fight.block;
    const auto old_actor_ids = actor_ids_;
    vector<EnemyCue> enemy_turn;
    if (prev == Screen::Fight && a.type == Input::EndTurn) {
      for (const auto& foe : run_.fight.foes)
        enemy_turn.push_back(
            {foe.Alive(), foe.cursor, foe.stunned, foe.block, Threat(run_.fight, foe)});
    }
    vector<int> damage;
    const bool valley_move = prev == Screen::Map && InValley(run_) && a.type == Input::Route;
    const int previous_alert = valley_move ? run_.exploration->overtime_steps() : 0;
    if (prev == Screen::Map && a.type == Input::Route && !valley_move) {
      const auto exits = Reachable(run_);
      const auto it = std::find(exits.begin(), exits.end(), a.index);
      if (it != exits.end()) {
        route_page_ = static_cast<int>(it - exits.begin()) / kExitsPerPage;
        PrepareRoutes(exits);
      }
    }
    selected_ = -1;
    if (!Execute(run_, a, &damage)) {
      notice_ =
          prev == Screen::Fight ? "无法打出这张牌，请查看费用、目标或回合限制" : "当前无法选择此项";
    } else {
      if (prev == Screen::Fight)
        PresentAction(a, picture, old_hp, old_block, damage, old_actor_ids, enemy_turn);
      if (prev != run_.screen) browsing_ = prev == Screen::SelectCard && Facility().has_value();
      if (prev != Screen::Fight && run_.screen == Screen::Fight) {
        log_.clear();
        log_page_ = 0;
        actor_keys_.clear();
        actor_ids_.clear();
        world_->Skip();
      }
      if (run_.screen == Screen::Reward && prev != Screen::Reward) BeginRewards();
      if (cast) {
        if (a.index < static_cast<int>(hand_faces_.size())) {
          if (auto* summary = hand_faces_[a.index]->getChildByName("summary"))
            summary->setVisible(false);
        }
        motion::Cast(this, picture, cast_from,
                     a.index < int(hand_faces_.size()) ? hand_faces_[a.index] : nullptr,
                     run_.fight.last_play_discarded ? Vec2(604, 48) : Vec2(305, 104));
      }
      if (run_.screen == Screen::Fight) {
        deal_after_entry_ = prev != Screen::Fight;
        deal_count_ = prev != Screen::Fight || turn != run_.fight.turn
                          ? int(run_.fight.hand.size())
                          : std::max(0, run_.fight.cards_drawn - drawn);
      }
      notice_ = replaying_ || save_.Record(a, run_) ? "" : "本局无法写入存档";
      if (prev != run_.screen || a.type == Input::Option) {
        page_num_ = 0;
      }
      if (run_.screen == Screen::Fight) {
        if (prev != Screen::Fight) target_ = 0;
        EnsureTarget();
      }
      if (valley_move) {
        const bool inside = viewed_site_ >= 0;
        selected_column_ = -1;
        walking_ = true;
        hits_.clear();
        TravelHud(previous_alert, false);
        const auto cue = [this](int level) {
          TravelHud(level, true);
          if (level != 1 || !prefs_.sound) return;
          const auto sound = GameDirectory() / L"Resources/3d/valley/warning.wav";
          PlaySoundW(sound.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
        };
        const auto arrive = [this] {
          if (LocationArt()) viewed_site_ = run_.exploration->current();
          walking_ = false;
          Render();
        };
        auto events = run_.exploration->TakeEvents();
        if (LocationArt())
          landmarks_->Travel(*run_.exploration, events, prefs_.fast, inside, cue, arrive);
        else
          diorama_->Play(events, prefs_.fast, cue, arrive);
        return;
      }
    }
    if (prev == Screen::Map && a.type == Input::Route && run_.screen != Screen::Map) {
      selected_column_ = -1;
      walking_ = true;
      hits_.clear();
      world_->WalkTo(a.index, [this] {
        walking_ = false;
        route_page_ = 0;
        Render();
      });
      return;
    }
    if (prev == Screen::Fight && (run_.screen == Screen::Reward || run_.screen == Screen::Won ||
                                  run_.screen == Screen::Lost)) {
      // The result is already saved. Render the final resources and intent in
      // the same frame while the last hit settles beneath the incoming overlay.
      ending_fight_ = true;
      Paint();
      runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(.40f),
                                          cocos2d::CallFunc::create([this] {
                                            ending_fight_ = false;
                                            fade_reward_ = true;
                                            Render();
                                            fade_reward_ = false;
                                          }),
                                          nullptr));
      return;
    }
    Render();
  }
  void Hint() {
    if (Facility() && !browsing_) {
      BrowseRoom(true);
      return;
    }
    const auto hint = Recommend(run_);
    if (hint.type == Input::AtDestination || hint.type == Input::NoRoute) {
      notice_ = hint.type == Input::AtDestination ? "已到达目的地" : "没有可通行的路线";
      Render();
      return;
    }
    Do(hint);
  }
  void CycleTarget() {
    const auto& foes = run_.fight.foes;
    for (int i = 1; i <= int(foes.size()); ++i) {
      int x = (target_ + i) % int(foes.size());
      if (foes[x].Alive() && !foes[x].bursting) {
        target_ = x;
        pointing_at_ = x;
        pointer_ = EnemyCenter(x);
        break;
      }
    }
    Render();
  }
  void Digit(int d) {
    if (menu_ && editing_) {
      if (seed_.size() < 20) seed_ += char('0' + d);
      Render();
      return;
    }
    if (inventory_ && tab_ == 2 && run_.screen == Screen::Fight && d >= 1 &&
        d <= int(run_.player.potions.size())) {
      inventory_ = false;
      Do({Input::Drink, d - 1, target_});
      return;
    }
    if (menu_ || inventory_ || replaying_ || (Facility() && !browsing_)) return;
    int n = d == 0 ? 9 : d - 1;
    if (run_.screen == Screen::Fight && n < int(run_.fight.hand.size()))
      Do({Input::Cast, n, target_});
    else if (run_.screen == Screen::Map) {
      if (LocationArt() && viewed_site_ >= 0 && viewed_site_ != run_.exploration->current())
        return;
      auto v = Reachable(run_);
      if (n < int(v.size())) Do({Input::Route, v[n]});
    } else if (n < 6) {
      int pos = page_num_ * 6 + n;
      if (pos < int(Choices(run_).size())) Do({Input::Option, pos});
    }
  }
  void Key(K k) {
    if (walking_ && InValley(run_)) return;
    if (piles_.Visible()) {
      piles_.Key(k);
      UpdateTitle();
      return;
    }
    if (k == K::KEY_V && !menu_ && !inventory_ && (walking_ || run_.screen == Screen::Fight)) {
      world_->Skip();
      UpdateTitle();
      return;
    }
    if (PageTurning(this) || walking_ || ending_fight_) return;
    if (panel_ != CombatPanel::None) {
      if (k == K::KEY_ESCAPE || (panel_ == CombatPanel::Map && k == K::KEY_M) ||
          (panel_ == CombatPanel::Log && k == K::KEY_L))
        ShowPanel(panel_ == CombatPanel::Pause || panel_ == CombatPanel::Map ||
                          panel_ == CombatPanel::Log
                      ? CombatPanel::None
                      : CombatPanel::Pause);
      else
        UpdateTitle();
      return;
    }
    if (!menu_ && !inventory_ && !replaying_ &&
        (reward_receipt_ || run_.screen == Screen::Reward)) {
      if (k == K::KEY_ESCAPE && reward_cards_) {
        OpenRewardCards(false);
        return;
      }
      if (reward_receipt_ && (k == K::KEY_ENTER || k == K::KEY_SPACE)) {
        LeaveRewards();
        return;
      }
      if (!reward_receipt_ && (k == K::KEY_ENTER || k == K::KEY_SPACE) && !reward_cards_) {
        OpenRewardCards(true);
        return;
      }
      if (k >= K::KEY_1 && k <= K::KEY_9) {
        int index = int(k) - int(K::KEY_1);
        if (!reward_receipt_ && reward_cards_ && index <= int(run_.offer.size()))
          TakeReward(index);
        else if (!reward_receipt_ && !reward_cards_ && index == 0)
          OpenRewardCards(true);
        return;
      }
      if (k == K::KEY_H && !reward_receipt_) {
        if (!reward_cards_)
          OpenRewardCards(true);
        else
          TakeReward(Recommend(run_).index);
        return;
      }
      if (reward_receipt_ && k != K::KEY_ESCAPE) return;
    }
    if (!menu_ && !inventory_ && !replaying_ && Facility() &&
        (k == K::KEY_E || k == K::KEY_ENTER || (k == K::KEY_ESCAPE && browsing_))) {
      BrowseRoom(!browsing_);
      return;
    }
    if (selected_ >= 0 && k == K::KEY_ESCAPE) {
      CancelAim();
      return;
    }
    if (selected_ >= 0 && (k == K::KEY_ENTER || k == K::KEY_KP_ENTER)) {
      if (pointing_at_ >= 0) target_ = pointing_at_;
      Do({Input::Cast, selected_, target_});
      return;
    }
    if (k >= K::KEY_0 && k <= K::KEY_9) {
      Digit(int(k) - int(K::KEY_0));
      return;
    }
    if (menu_) {
      if (editing_) {
        if (k == K::KEY_BACKSPACE && !seed_.empty()) seed_.pop_back();
        if (k == K::KEY_ESCAPE || ((k == K::KEY_ENTER || k == K::KEY_KP_ENTER) && seed_.empty()))
          seed_ = old_seed_;
        if (k == K::KEY_ESCAPE || k == K::KEY_ENTER || k == K::KEY_KP_ENTER) editing_ = false;
        Render();
        return;
      }
      if (k == K::KEY_ESCAPE) {
        Back();
        return;
      }
      if (k == K::KEY_C && CanContinue()) {
        Resume();
        return;
      }
      if (k == K::KEY_S) {
        Fresh(true);
        return;
      }
      if (k == K::KEY_T) {
        Training();
        return;
      }
      const bool accept = k == K::KEY_ENTER || k == K::KEY_KP_ENTER || k == K::KEY_SPACE;
      if (menu_page_ == MenuPage::Home) {
        const int count = int(HomeItems().size());
        if (k == K::KEY_UP_ARROW || k == K::KEY_DOWN_ARROW) {
          home_focus_ = (home_focus_ + (k == K::KEY_UP_ARROW ? count - 1 : 1)) % count;
          Render();
        } else if (accept)
          HomeItems()[home_focus_].second();
        return;
      }
      if (menu_page_ == MenuPage::Modes) {
        if (k == K::KEY_LEFT_ARROW || k == K::KEY_RIGHT_ARROW) {
          mode_ = (mode_ + (k == K::KEY_LEFT_ARROW ? 2 : 1)) % 3;
          Render();
        } else if (accept)
          ChooseMode(mode_);
        return;
      }
      if (menu_page_ != MenuPage::Prepare) return;
      if (k == K::KEY_LEFT_ARROW || k == K::KEY_RIGHT_ARROW) {
        ChangeAscension(k == K::KEY_LEFT_ARROW ? -1 : 1);
      }
      if (k == K::KEY_R) Reroll();
      if (accept) StartPrepared();
      return;
    }
    if (inventory_) {
      if (k == K::KEY_D || k == K::KEY_Q || k == K::KEY_I || k == K::KEY_ESCAPE) Inventory();
      return;
    }
    if (k == K::KEY_ESCAPE) {
      if (run_.screen == Screen::Fight)
        ShowPanel(CombatPanel::Pause);
      else
        MainMenu();
      return;
    }
    if (run_.screen == Screen::Map && selected_column_ >= 0 && k == K::KEY_ENTER) {
      Do({Input::Route, selected_column_});
      return;
    }
    if (k == K::KEY_M && run_.screen == Screen::Map && LocationArt() && !replaying_) {
      FlipMap();
      return;
    }
    if (k == K::KEY_L && run_.screen == Screen::Fight) {
      log_page_ = 0;
      ShowPanel(CombatPanel::Log);
      return;
    }
    if (k == K::KEY_M && run_.screen == Screen::Fight) {
      ShowPanel(CombatPanel::Map);
      return;
    }
    if (k == K::KEY_D) {
      Inventory();
      return;
    }
    if (replaying_) {
      if (k == K::KEY_SPACE) {
        autoplay_ = false;
        ReplayStep();
      }
      if (k == K::KEY_P) TogglePlayback();
      return;
    }
    if (run_.screen == Screen::Won || run_.screen == Screen::Lost) {
      if (k == K::KEY_R) Fresh();
      return;
    }
    if (k == K::KEY_I && (run_.screen == Screen::Fight || run_.screen == Screen::Map)) {
      Intel();
      return;
    }
    if (k == K::KEY_H) {
      Hint();
      return;
    }
    if (run_.screen == Screen::Fight) {
      if (k == K::KEY_Q) {
        inventory_ = true;
        tab_ = 2;
        page_num_ = 0;
        Render();
        return;
      }
      if (k == K::KEY_TAB) CycleTarget();
      if (k == K::KEY_SPACE || (k == K::KEY_ENTER && prefs_.enter_ends_turn)) Do({Input::EndTurn});
    }
  }
  void ShowPanel(CombatPanel panel) {
    selected_ = pointing_at_ = pressed_card_ = -1;
    dragging_ = false;
    inventory_ = false;
    panel_message_.clear();
    panel_ = panel;
    Render();
  }
  void PaintCombatPanel() {
    auto* background = page_;
    auto* old_pen = canvas_;
    page_ = cocos2d::Node::create();
    background->addChild(page_, 75);
    canvas_ = DrawNode::create();
    page_->addChild(canvas_);
    canvas_->drawSolidRect({0, 0}, {640, 360}, {.018f, .027f, .033f, .89f});
    hits_.clear();
    auto action = [&](int y, const string& name, std::function<void()> fn, bool danger = false,
                      bool enabled = true) {
      int x = 248, w = 144, h = 27;
      unsigned rim = !enabled ? 0x43545a : danger ? 0xdf8679 : 0x6ebbbd;
      unsigned fill = !enabled ? 0x303a40 : danger ? 0x934e49 : 0x356a70;
      Panel(canvas_, x, y, w, h, fill, rim);
      T(name, 320, y + h / 2, 14, enabled ? white : muted, Align::kCenter);
      if (enabled) ClickBox(x, y, w, h, std::move(fn));
    };
    if (panel_ == CombatPanel::Log) {
      CombatLogView();
    } else if (panel_ == CombatPanel::Map) {
      ChapterProgress();
      Btn(513, 329, 115, 24, "返回战斗  M", [this] { ShowPanel(CombatPanel::None); });
    } else if (panel_ == CombatPanel::Settings) {
      Settings();
      Btn(15, 14, 88, 25, "返回暂停", [this] { ShowPanel(CombatPanel::Pause); });
    } else if (panel_ == CombatPanel::Pause) {
      DisplayText("已暂停", 320, 295, 26, gold);
      HudButton(67, 144, 92, 22, "跳过演出  V", [this] {
        world_->Skip();
        ShowPanel(CombatPanel::None);
      });
      if (!replaying_)
        HudButton(67, 174, 92, 22, "采用建议  H", [this] {
          panel_ = CombatPanel::None;
          Hint();
        });
      action(242, "继续", [this] { ShowPanel(CombatPanel::None); });
      action(209, "设置", [this] {
        settings_tab_ = 0;
        ShowPanel(CombatPanel::Settings);
      });
      action(176, "百科大全", [this] { OpenWiki(); });
      action(143, "S & L", [this] { ShowPanel(CombatPanel::SaveLoad); }, false, !replaying_);
      action(110, "放弃", [this] { ShowPanel(CombatPanel::Abandon); }, true, !replaying_);
      action(77, replaying_ ? "退出回放" : "保存并退出", [this] {
        if (replaying_ || save_.Store())
          MainMenu();
        else {
          panel_message_ = "未能保存本局";
          Render();
        }
      });
    } else if (panel_ == CombatPanel::SaveLoad) {
      DisplayText("存档与读档", 320, 282, 23, gold);
      action(209, "保存当前进度", [this] {
        panel_message_ = save_.SaveCheckpoint() ? "已保存当前回合" : "保存失败";
        Render();
      });
      action(
          168, "读取手动存档",
          [this] {
            if (save_.LoadCheckpoint(run_)) {
              world_->Skip();
              log_.clear();
              actor_keys_.clear();
              actor_ids_.clear();
              target_ = 0;
              EnsureTarget();
              notice_.clear();
              ShowPanel(CombatPanel::None);
            } else {
              panel_message_ = "读取失败";
              Render();
            }
          },
          false, save_.HasCheckpoint());
      action(127, "返回", [this] { ShowPanel(CombatPanel::Pause); });
    } else {
      DisplayText("放弃本次冒险？", 320, 264, 23, gold);
      T("当前冒险和手动存档将被清除，已解锁的进阶保留。", 320, 223, 12, muted, Align::kCenter);
      action(164, "继续冒险", [this] { ShowPanel(CombatPanel::None); });
      action(
          124, "确认放弃",
          [this] {
            if (save_.Abandon()) {
              have_run_ = false;
              slot_state_ = ChapterSave::LoadResult::kMissing;
              MainMenu();
            } else {
              panel_message_ = "未能清除当前存档";
              Render();
            }
          },
          true);
    }
    T(panel_message_, 320, 47, 11, gold, Align::kCenter);
    page_ = background;
    canvas_ = old_pen;
  }
  void CombatTop() {
    const auto& f = run_.fight;
    Glass(8, 332, 174, 20);
    Box(canvas_, 8, 332, 2, 20, 0xb89b68);
    T(InValley(run_) ? "第 " + to_string(run_.path.size()) + " 步"
                     : "第 " + to_string(Floor(run_)) + " 层",
      17, 342, 9, gold);
    T(to_string(f.hp) + "/" + to_string(f.max_hp) + " 生命", 65, 342, 9, white);
    T(to_string(run_.player.gold) + " 金", 135, 342, 9, gold);
    HudButton(483, 333, 34, 18, "日志", [this] {
      log_page_ = 0;
      ShowPanel(CombatPanel::Log);
    });
    HudButton(519, 333, 34, 18, "进度", [this] { ShowPanel(CombatPanel::Map); });
    HudButton(555, 333, 34, 18, "卡组", [this] { Inventory(); });
    HudButton(591, 333, 40, 18, "暂停", [this] { ShowPanel(CombatPanel::Pause); });
  }
  void OpenCollection(int tab) {
    inventory_ = true;
    tab_ = tab;
    page_num_ = 0;
    Render();
  }
  void MapMeters(int tier) {
    const auto& map = *run_.exploration;
    const char* levels[]{"日间", "黄昏警戒", "全面戒严", "督军追击"};
    Glass(8, 326, 154, 26);
    T("河谷小镇", 15, 343, 11, white);
    T("行动 " + to_string(map.remaining_ap()) + " / " + to_string(map.config().initial_ap), 153,
      343, 10, gold, Align::kRight);
    Meter(canvas_, 16, 329, 136, map.remaining_ap(), map.config().initial_ap, gold);
    Glass(170, 331, 107, 21);
    T(levels[tier], 177, 342, 10, tier ? red : blue);
    for (int i = 0; i < 3; ++i) Box(canvas_, 240 + i * 11, 338, 8, 6, i < tier ? red : edge);
  }
  void TravelHud(int tier, bool changed) {
    page_->removeAllChildren();
    canvas_ = DrawNode::create();
    page_->addChild(canvas_);
    MapMeters(tier);
    const auto& e = *run_.exploration;
    const char* cues[]{"", "广场烽火升起", "巴洛克的战吼响彻小镇", "巴洛克已离开广场"};
    Glass(8, 10, 183, 20);
    T(changed ? string(cues[tier]) : "前往 · " + e.config().nodes[e.current()].name, 15, 20, 10,
      changed ? gold : white);
  }
  void Top() {
    if (run_.screen == Screen::Fight && !inventory_) {
      CombatTop();
      return;
    }
    if (!inventory_ && !reward_receipt_ && run_.screen == Screen::Map) {
      if (InValley(run_)) {
        MapMeters(run_.exploration->overtime_steps());
        HudButton(445, 333, 59, 18, "卡组  D", [this] { Inventory(); });
        if (!replaying_) HudButton(508, 333, 62, 18, "采用建议 H", [this] { Hint(); });
        HudButton(574, 333, 58, 18, "主菜单", [this] { MainMenu(); });
        return;
      }
      Glass(8, 328, 137, 24);
      T("第 " + to_string(run_.stage) + " 章 · " + Name(run_.region), 15, 343, 10, white);
      const int rows = Rows(run_.region);
      const int current = std::clamp(run_.row + 1, 0, rows);
      Meter(canvas_, 15, 330, 76, current, rows, gold);
      T(to_string(current) + " / " + to_string(rows), 136, 338, 8, gold, Align::kRight);
      HudButton(445, 333, 59, 18, "卡组  D", [this] { Inventory(); });
      if (!replaying_) HudButton(508, 333, 62, 18, "采用建议 H", [this] { Hint(); });
      HudButton(574, 333, 58, 18, "主菜单", [this] { MainMenu(); });
      return;
    }
    Box(canvas_, 0, 325, 640, 35, 0x28252a);
    Box(canvas_, 0, 326, 640, 1, 0xb18f59);
    Box(canvas_, 0, 325, 640, 1, edge);
    T(("第 " + to_string(reward_receipt_ ? reward_stage_ : run_.stage) + " 章 / ") +
          ((run_.exploration && (reward_receipt_ ? reward_stage_ : run_.stage) == 1)
               ? "河谷小镇"
               : Name(reward_receipt_ ? reward_region_ : run_.region)),
      12, 344, 16, gold);
    T("第 " + to_string(reward_receipt_ ? reward_floor_ : Floor(run_)) + " 层", 132, 342, 11,
      muted);
    Heart(canvas_, 203, 342, 4.8f, red);
    Coin(canvas_, 318.5f, 342, 4.9f, gold);
    T("生命 " + to_string(run_.player.hp) + " / " + to_string(run_.player.max_hp), 212, 342, 12,
      red);
    bool settling =
        !inventory_ && !replaying_ && (run_.screen == Screen::Reward || reward_receipt_);
    int displayed_gold = run_.player.gold - (settling && !collected_[0] ? loot_.gold : 0);
    T("金币 " + to_string(displayed_gold), 328, 342, 12, gold);
    Btn(429, 331, 102, 23, "卡组  D", [this] { Inventory(); });
    if (run_.screen == Screen::Fight)
      Btn(539, 331, 88, 23, "设置", [this] { ShowPanel(CombatPanel::Pause); });
    else
      Btn(539, 331, 88, 23, "主菜单  Esc", [this] { MainMenu(); });
  }
  void Footer(const string& message, bool hint = true) {
    Box(canvas_, 0, 0, 640, 26, dark);
    Box(canvas_, 0, 25, 640, 1, edge);
    if (replaying_) {
      T("胜线回放  " + to_string(replay_pos_) + " / " + to_string(line_.size()), 12, 13, 11, gold);
      bool more = replay_pos_ < line_.size();
      Btn(
          281, 3, 92, 19, autoplay_ ? "暂停  P" : "自动  P", [this] { TogglePlayback(); }, false,
          more);
      Btn(
          378, 3, 116, 19, "下一步  空格",
          [this] {
            autoplay_ = false;
            ReplayStep();
          },
          false, more);
      Btn(500, 3, 127, 19, "退出回放", [this] { MainMenu(); });
      return;
    }
    auto lines = Wrapped(notice_.empty() ? message : notice_, hint ? 510 : 608, 10);
    if (!lines.empty()) T(lines.front(), 12, 13, 10, notice_.empty() ? muted : red);
    if (hint) Btn(523, 3, 105, 19, "采用建议  H", [this] { Hint(); });
  }
  void MenuButton(int x, int y, int w, int h, const string& label, std::function<void()> fn,
                  bool selected = false, bool enabled = true, bool primary = false) {
    const unsigned rim = primary ? 0xe0af69 : selected ? 0xc09963 : enabled ? 0x726251 : 0x493f38;
    const unsigned fill = primary ? 0x863c30 : selected ? 0x46443a : enabled ? 0x292c2b : 0x242625;
    Panel(canvas_, x, y, w, h, fill, rim);
    if (selected)
      canvas_->drawSolidCircle({x + 7.f, y + h * .5f}, 1.45f, 0, 16, cocos2d::Color4F(Ink(gold)));
    T(label, x + w / 2, y + h / 2,
      primary  ? 16
      : h > 28 ? 13
               : 11,
      enabled ? (primary ? 0xffe6ad : white) : 0x8b897d, Align::kCenter);
    if (enabled) ClickBox(x, y, w, h, std::move(fn));
  }
  std::filesystem::path GameDirectory() const {
    wchar_t path[32768];
    auto n = GetModuleFileNameW(nullptr, path, 32768);
    return n && n < 32768 ? std::filesystem::path(path).parent_path() : std::filesystem::path{};
  }
  void MenuSound() {
    if (!prefs_.sound) return;
    static const auto path = GameDirectory() / L"Resources/menu/select.wav";
    PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
  }
  void Go(MenuPage next) {
    MenuSound();
    menu_page_ = next;
    editing_ = false;
    notice_.clear();
    Render();
  }
  void Back() {
    if (menu_page_ == MenuPage::Prepare)
      Go(MenuPage::Modes);
    else if (menu_page_ == MenuPage::Replace)
      Go(MenuPage::Prepare);
    else if (menu_page_ == MenuPage::Home)
      Go(MenuPage::Quit);
    else
      Go(MenuPage::Home);
  }
  void ChooseMode(int i) {
    mode_ = i;
    ascension_ = save_.Unlocked();
    if (i == 2)
      Training();
    else
      Go(MenuPage::Prepare);
  }
  void StartPrepared() {
    if (ascension_ > save_.Unlocked()) return;
    if (mode_ == 0 && save_.NeedsConfirmation())
      Go(MenuPage::Replace);
    else
      Fresh(mode_ == 1);
  }
  void OpenWiki() {
    const auto dir = GameDirectory();
    for (const auto& path : {dir / L"docs/wiki.html", dir / L"wiki.html"}) {
      if (std::filesystem::is_regular_file(path) &&
          reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr,
                                                  SW_SHOWNORMAL)) > 32) {
        MenuSound();
        return;
      }
    }
    (panel_ == CombatPanel::Pause ? panel_message_ : notice_) =
        "未能打开游戏百科，请检查游戏目录中的 wiki.html";
    Render();
  }
  using MenuItem = std::pair<string, std::function<void()>>;
  vector<MenuItem> HomeItems() {
    vector<MenuItem> list;
    if (CanContinue()) list.push_back({"继续冒险", [this] { Resume(); }});
    list.push_back({"单人模式", [this] {
                      mode_ = 0;
                      Go(MenuPage::Modes);
                    }});
    list.push_back({"时间线", [this] { Go(MenuPage::Timeline); }});
    list.push_back({"设置", [this] {
                      settings_tab_ = 0;
                      Go(MenuPage::Settings);
                    }});
    list.push_back({"百科大全", [this] { OpenWiki(); }});
    list.push_back({"退出", [this] { Go(MenuPage::Quit); }});
    return list;
  }
  void Backdrop() {
    if (auto* art = cocos2d::Sprite::create("menu/spire.png")) {
      art->getTexture()->setAntiAliasTexParameters();
      auto size = art->getContentSize();
      art->setScale(std::max(640.f / size.width, 360.f / size.height));
      art->setPosition(320, 180);
      page_->addChild(art, -1);
    }
    const bool home = menu_page_ == MenuPage::Home;
    auto* shade = cocos2d::LayerGradient::create(
        {9, 20, 29, static_cast<unsigned char>(home ? 19 : 160)},
        {8, 16, 22, static_cast<unsigned char>(home ? 173 : 230)}, {0, -1});
    shade->setContentSize({640, 360});
    page_->addChild(shade, -1);
  }
  void DisplayText(const string& name, int x, int y, int size, unsigned color) {
    Text(page_, name, x + 1, y - 2, size, 0x11151d, Align::kCenter, "KaiTi");
    Text(page_, name, x, y, size, color, Align::kCenter, "KaiTi");
  }
  int HomeY(int i) const { return (CanContinue() ? 146 : 129) - i * 21; }
  void Home() {
    Glass(10, 319, 91, 32);
    Panel(canvas_, 13, 322, 25, 26, 0x753b36, 0xc99560);
    RoomIcon(canvas_, Room::Battle, 25, 335, 2, 0xffdc93);
    T("存档 " + to_string(prefs_.slot), 43, 340, 13, gold);
    T("切换存档", 43, 327, 9, blue);
    ClickBox(10, 319, 104, 33, [this] { Go(MenuPage::Profiles); });
    DisplayText("登 塔 之 旅", 320, 237, 43, 0xffe7b7);
    Box(canvas_, 243, 206, 50, 1, 0xc79b60);
    Box(canvas_, 347, 206, 50, 1, 0xc79b60);
    T("铁甲战士", 320, 206, 11, white, Align::kCenter);
    auto items = HomeItems();
    for (int i = 0; i < int(items.size()); ++i) {
      int y = HomeY(i);
      bool selected = i == home_focus_;
      if (selected) {
        Box(canvas_, 248, y, 23, 1, 0xc99760);
        Box(canvas_, 369, y, 23, 1, 0xc99760);
        canvas_->drawDot({273.f, float(y)}, 1.7f, cocos2d::Color4F(Ink(gold)));
        canvas_->drawDot({366.f, float(y)}, 1.7f, cocos2d::Color4F(Ink(gold)));
      }
      DisplayText(items[i].first, 320, y, 16, selected ? 0xffdb89 : 0xf6eddc);
      ClickBox(242, y - 10, 156, 20, items[i].second);
    }
    if (!notice_.empty()) T(notice_, 320, 9, 10, red, Align::kCenter);
  }
  void Modes() {
    DisplayText("单人模式", 320, 310, 25, gold);
    const char* names[]{"标准冒险", "胜线回放", "单场训练"};
    const char* desc[]{"扮演铁甲战士，挑战三章首领。", "从指定开局逐步观看通关路线。",
                       "练习出牌，查看战斗胜线。"};
    const unsigned tones[]{0x574535, 0x354952, 0x4b3943};
    for (int i = 0; i < 3; ++i) {
      int x = 76 + i * 166;
      Panel(canvas_, x, 87, 156, 177, tones[i], i == mode_ ? 0xf5ca86 : 0x807268);
      DisplayText(names[i], x + 78, 239, 18, 0xffdf9a);
      Landscape(canvas_,
                i == 0   ? Illustration(region_)
                : i == 1 ? Illustration::Victory
                         : Illustration::Slash,
                x + 9, 145, 138, 72);
      if (i == 0) HeroArt(canvas_, x + 78, 145, 68, 70);
      Lines(desc[i], x + 12, 120, 136, 11, white, 2);
      ClickBox(x, 87, 156, 177, [this, i] { ChooseMode(i); });
    }
  }
  void SwitchSlot(int slot) {
    ascension_ = 0;
    prefs_.slot = slot;
    prefs_.Store();
    save_ = ChapterSave(slot);
    run_ = Run{};
    actor_keys_.clear();
    actor_ids_.clear();
    log_.clear();
    route_page_ = page_num_ = target_ = 0;
    selected_column_ = viewed_site_ = selected_ = -1;
    browsing_ = reward_cards_ = reward_receipt_ = false;
    slot_state_ = save_.Load(run_);
    have_run_ = slot_state_ == ChapterSave::LoadResult::kOk;
    if (have_run_) ascension_ = run_.player.ascension;
    region_ = have_run_ ? run_.origin : Region::Grove;
    seed_ = have_run_ ? to_string(run_.seed) : "42";
    home_focus_ = 0;
    Go(MenuPage::Home);
  }
  void Profiles() {
    DisplayText("选择存档", 320, 302, 25, gold);
    for (int i = 1; i <= 3; ++i) {
      ChapterSave slot(i);
      Run progress;
      const auto status = slot.Load(progress);
      const bool found = status == ChapterSave::LoadResult::kOk;
      int y = 230 - (i - 1) * 57;
      string detail = found
                          ? (InValley(progress) ? progress.exploration->config().name + " · 已走 " +
                                                      to_string(progress.path.size()) + " 步"
                                                : string(Name(progress.region)) + " · 第 " +
                                                      to_string(Floor(progress)) + " 层")
                      : status == ChapterSave::LoadResult::kMissing ? "空存档"
                                                                    : "存档损坏或版本不兼容";
      MenuButton(
          132, y - 18, 376, 38, "存档 " + to_string(i) + "     " + detail,
          [this, i] { SwitchSlot(i); }, i == prefs_.slot);
    }
  }
  void Timeline() {
    DisplayText("冒险时间线", 320, 312, 25, gold);
    const Region chapters[]{have_run_ ? run_.origin : region_, Region::Hive, Region::Glory};
    Box(canvas_, 108, 130, 424, 2, 0x8a795e);
    for (int i = 0; i < 3; ++i) {
      int x = 66 + i * 180;
      bool reached = have_run_ && run_.stage >= i + 1;
      Panel(canvas_, x, 159, 148, 84, 0x24303a, reached ? gold : edge);
      Landscape(canvas_, Illustration(chapters[i]), x + 3, 162, 142, 78);
      RoomIcon(canvas_, Room::Boss, x + 74, 200, 3, reached ? gold : muted);
      Box(canvas_, x + 70, 127, 8, 8, reached ? gold : edge);
      T("第 " + to_string(i + 1) + " 章 · " +
            (i == 0 && (!have_run_ || run_.exploration) ? "河谷小镇" : Name(chapters[i])),
        x + 74, 105, 13, white, Align::kCenter);
      string status = !reached                                           ? "未抵达"
                      : run_.stage > i + 1 || run_.screen == Screen::Won ? "已通关"
                      : run_.screen == Screen::Lost ? "冒险结束"
                                                    : "当前 · 第 " + to_string(Floor(run_)) + " 层";
      T(status, x + 74, 82, 11, reached ? gold : muted, Align::kCenter);
    }
  }
  void SettingRow(int row, const string& label, const string& value, std::function<void()> change) {
    int y = 224 - row * 47;
    T(label, 137, y, 14, white);
    Box(canvas_, 133, y - 19, 374, 1, 0x514d47);
    MenuButton(352, y - 13, 149, 27, value, std::move(change));
  }
  void Toggle(bool& setting) {
    setting = !setting;
    prefs_.Store();
    MenuSound();
    Render();
  }
  void Settings() {
    const char* tabs[]{"游戏设置", "视频设置", "音频设置", "操作设置"};
    for (int i = 0; i < 4; ++i)
      MenuButton(
          68 + i * 127, 285, 120, 32, tabs[i],
          [this, i] {
            settings_tab_ = i;
            MenuSound();
            Render();
          },
          settings_tab_ == i);
    auto on = [](bool value) { return value ? "已开启" : "已关闭"; };
    if (settings_tab_ == 0) {
      SettingRow(0, "回放加速", on(prefs_.fast), [this] { Toggle(prefs_.fast); });
      SettingRow(1, "显示手牌计数", on(prefs_.hand_count), [this] { Toggle(prefs_.hand_count); });
    } else if (settings_tab_ == 1) {
      auto* view =
          static_cast<cocos2d::GLViewImpl*>(cocos2d::Director::getInstance()->getOpenGLView());
      SettingRow(0, "全屏模式", on(view->isFullscreen()), [this, view] {
        if (view->isFullscreen())
          view->setWindowed(prefs_.window_width, prefs_.window_height);
        else {
          auto size = view->getFrameSize();
          prefs_.window_width = int(size.width);
          prefs_.window_height = int(size.height);
          view->setFullscreen();
        }
        prefs_.fullscreen = view->isFullscreen();
        prefs_.Store();
        Render();
      });
      auto size = view->getFrameSize();
      string dimensions = to_string(int(size.width)) + " × " + to_string(int(size.height));
      if (!view->isFullscreen())
        SettingRow(1, "窗口分辨率", dimensions, [this, view] {
          int w = int(view->getFrameSize().width);
          int next = w < 960 ? 960 : w < 1280 ? 1280 : 640;
          view->setWindowed(next, next * 9 / 16);
          prefs_.window_width = next;
          prefs_.window_height = next * 9 / 16;
          prefs_.Store();
          Render();
        });
    } else if (settings_tab_ == 2) {
      SettingRow(0, "菜单确认音", on(prefs_.sound), [this] { Toggle(prefs_.sound); });
    } else {
      SettingRow(0, "结束回合", prefs_.enter_ends_turn ? "空格 / Enter" : "仅空格",
                 [this] { Toggle(prefs_.enter_ends_turn); });
      T("数字键 出牌     Tab 切换目标     D 卡组     Esc 返回", 320, 157, 13, muted,
        Align::kCenter);
    }
  }
  void Menu() {
    if (menu_page_ != MenuPage::Prepare) Backdrop();
    switch (menu_page_) {
      case MenuPage::Home:
        Home();
        return;
      case MenuPage::Modes:
        Modes();
        break;
      case MenuPage::Prepare:
        Prepare();
        break;
      case MenuPage::Settings:
        Settings();
        break;
      case MenuPage::Timeline:
        Timeline();
        break;
      case MenuPage::Profiles:
        Profiles();
        break;
      case MenuPage::Quit:
      case MenuPage::Replace: {
        bool quit = menu_page_ == MenuPage::Quit;
        DisplayText(quit ? "退出游戏？" : "开始新的冒险？", 320, 223, 25, gold);
        if (!quit) {
          const bool corrupt = slot_state_ == ChapterSave::LoadResult::kCorruptOrIncompatible;
          T(corrupt ? "存档损坏或版本不兼容。确认覆盖存档和手动备份？"
                    : "新冒险会替换当前进度和手动备份。",
            320, 183, 14, corrupt ? red : white, Align::kCenter);
        }
        MenuButton(190, 113, 120, 36, "返回", [this] { Back(); });
        MenuButton(
            330, 113, 120, 36, quit ? "退出" : "开始新冒险",
            [this, quit] {
              if (quit)
                cocos2d::Director::getInstance()->end();
              else
                Fresh(false, true);
            },
            true);
        return;
      }
    }
    MenuButton(8, 13, 76, 25, "← 返回", [this] { Back(); });
  }
  void ChangeAscension(int delta) {
    ascension_ = std::clamp(ascension_ + delta, 0, kMaxAscension);
    notice_.clear();
    Render();
  }
  void Prepare() {
    const bool locked = ascension_ > save_.Unlocked();
    Glass(12, 238, 148, 74);
    Box(canvas_, 12, 238, 2, 74, 0xb89b68);
    T("铁甲战士", 21, 295, 16, white);
    T("80 生命   ·   99 金", 22, 274, 10, blue);
    T("燃烧之血 · 战后回复 6 生命", 22, 253, 9, gold);
    Glass(12, 327, 149, 24);
    T("种子", 19, 339, 9, muted);
    HudButton(
        45, 330, 71, 18, editing_ ? seed_ + " |" : seed_,
        [this] {
          if (editing_) return;
          old_seed_ = seed_;
          seed_.clear();
          editing_ = true;
          Render();
        },
        editing_);
    HudButton(119, 330, 39, 18, "随机", [this] { Reroll(); });
    Glass(12, 62, 149, 37);
    T("进阶 " + to_string(ascension_) + " · " + AscensionName(ascension_), 86, 87, 10,
      locked ? muted : gold, Align::kCenter);
    T(AscensionRule(ascension_), 86, 71, 8, white, Align::kCenter);
    HudButton(13, 79, 19, 17, "‹", [this] { ChangeAscension(-1); }, false, ascension_ > 0);
    HudButton(
        141, 79, 19, 17, "›", [this] { ChangeAscension(1); }, false, ascension_ < kMaxAscension);
    HudButton(
        528, 12, 92, 26,
        locked       ? "尚未解锁"
        : mode_ == 1 ? "观看胜线"
                     : "启程  →",
        [this] { StartPrepared(); }, true, !locked);
    if (!notice_.empty()) {
      Glass(177, 13, 278, 20);
      T(notice_, 186, 23, 9, red);
    }
  }
  Room ExitRoom(int column) const {
    if (InValley(run_)) {
      switch (run_.exploration->config().nodes.at(column).kind) {
        case exploration::NodeKind::kBoss:
          return Room::Boss;
        case exploration::NodeKind::kElite:
          return Room::Elite;
        case exploration::NodeKind::kCombat:
          return Room::Battle;
        default:
          return Room::Unknown;
      }
    }
    const int row = run_.row + 1;
    return row >= Rows(run_.region) ? Room::Boss : run_.map[row][column].room;
  }
  void PrepareRoutes(const vector<int>& reachable) {
    const int pages =
        std::max(1, (static_cast<int>(reachable.size()) + kExitsPerPage - 1) / kExitsPerPage);
    route_page_ = std::clamp(route_page_, 0, pages - 1);
    visible_columns_.clear();
    vector<world::Route> roads;
    const int first = route_page_ * kExitsPerPage;
    const int last = std::min(static_cast<int>(reachable.size()), first + kExitsPerPage);
    for (int index = first; index < last; ++index) {
      const int column = reachable[index];
      roads.push_back({column, RouteKind(ExitRoom(column))});
      visible_columns_.push_back(column);
    }
    world_->SetRoutes(roads);
  }
  Vec2 RouteLabelPoint(int column) const {
    if (LocationArt()) return landmarks_->Point(run_.exploration->config(), viewed_site_, column);
    if (InValley(run_)) return diorama_->ScreenPoint(column);
    // The more distant camera can project two neighboring signs closer together
    // than their touch labels. Keep the physical exits and the labels in order.
    constexpr float spacing = 73.f;
    float minimum = 40.f;
    for (size_t i = 0; i < visible_columns_.size(); ++i) {
      const int id = visible_columns_[i];
      const Vec2 point = world_->RoutePoint(id);
      const float remaining = static_cast<float>(visible_columns_.size() - i - 1);
      const float x = std::clamp(point.x, minimum, 600.f - remaining * spacing);
      if (id == column) return {x, std::clamp(point.y + 6.f, 72.f, 299.f)};
      minimum = x + spacing;
    }
    return Vec2::ZERO;
  }
  bool LocationArt() const {
    return landmarks_ && run_.exploration &&
           (InValley(run_) || (reward_receipt_ && reward_stage_ == 1)) &&
           landmarks_->Supports(run_.exploration->config());
  }
  void FlipMap() {
    selected_column_ = -1;
    viewed_site_ = viewed_site_ < 0 ? run_.exploration->current() : -1;
    notice_.clear();
    Render();
  }
  void InspectOrWalk(int destination) {
    if (walking_ || replaying_) return;
    const auto& map = *run_.exploration;
    const auto legal = map.GetLegalMoves();
    const bool open = std::find(legal.begin(), legal.end(), destination) != legal.end();
    if (viewed_site_ < 0) {
      viewed_site_ = destination;
      selected_column_ = open ? destination : -1;
      notice_.clear();
      Render();
    } else if (viewed_site_ == map.current() && open) {
      Do({Input::Route, destination});
    } else {
      notice_ = "道路已封，请选择其他出口";
      Render();
    }
  }
  void DrawZiplineHints(const exploration::ExplorationEngine& map,
                        const std::function<Vec2(int)>& point) {
    for (size_t i = 0; i < map.config().edges.size(); ++i) {
      const auto& e = map.config().edges[i];
      if (!e.IsCable() || map.blocked()[i]) continue;
      const auto a = point(e.from), b = point(e.to);
      if (a.distanceSquared(b) < 16.f) continue;
      const auto d = (b - a).getNormalized();
      const Vec2 side(-d.y, d.x);
      const cocos2d::Color4F cable(.42f, .83f, .99f, .94f), tip(.78f, .98f, 1.f, 1.f);
      canvas_->drawSegment(a.lerp(b, .13f), a.lerp(b, .87f), 1.f, cable);
      for (float t : {.34f, .57f, .78f}) {
        const auto p = a.lerp(b, t);
        canvas_->drawTriangle(p + 4.f * d, p - 3.f * d + 3.f * side,
                              p - 3.f * d - 3.f * side, tip);
      }
    }
  }
  string MoveLabel(const exploration::ExplorationEngine& map, int id) const {
    const auto& name = map.config().nodes[id].name;
    if (!exploration::presentation::IsOneWayZipline(map.config(), map.current(), id)) return name;
    return name + " " + exploration::presentation::kZiplineLabel;
  }
  void IllustratedMapView(const vector<int>& reachable) {
    const auto& map = *run_.exploration;
    const auto& cfg = map.config();
    visible_columns_.clear();
    const bool overview = viewed_site_ < 0;
    const bool preview = !overview && viewed_site_ != map.current();
    const auto name = [&](int id) -> const string& { return cfg.nodes[id].name; };
    if (!replaying_)
      HudButton(300, 333, 89, 18, overview ? "队伍近景   M" : "地图总览   M",
                [this] { FlipMap(); });
    if (overview) {
      visible_columns_ = reachable;
      DrawZiplineHints(map, [&](int n) { return landmarks_->Point(cfg, -1, n); });
      for (int i = 0; i < static_cast<int>(cfg.nodes.size()); ++i) {
        const Vec2 p = landmarks_->Point(cfg, -1, i);
        const bool open = std::find(reachable.begin(), reachable.end(), i) != reachable.end();
        const bool party = i == map.current();
        const auto color = party ? 0x81eee2 : open ? 0xffd38b : 0xb2b7ac;
        const auto ring = cocos2d::Color4F(Ink(color));
        canvas_->drawDot(p, open || party ? 5.3f : 2.5f, {.055f, .08f, .10f, .85f});
        canvas_->drawCircle(p, open || party ? 4.3f : 1.8f, 0, 12, false, ring);
        if (party) canvas_->drawDot(p, 2, ring);
      }
      for (size_t i = 0; i < cfg.edges.size(); ++i) {
        if (!map.blocked()[i]) continue;
        const auto& road = cfg.edges[i];
        const auto p = landmarks_->Roadblock(cfg, road);
        const cocos2d::Color4F color(.97f, .42f, .31f, 1);
        canvas_->drawDot(p, 5, {.12f, .08f, .08f, .9f});
        canvas_->drawSegment(p - Vec2(2.5f, 2.5f), p + Vec2(2.5f, 2.5f), .9f, color);
        canvas_->drawSegment(p - Vec2(-2.5f, 2.5f), p + Vec2(-2.5f, 2.5f), .9f, color);
      }
      T("队伍所在", 541, 302, 9, blue);
      Lines(name(map.current()), 541, 284, 94, 11, white, 2);
      T("相邻目的地", 541, 245, 9, gold);
      for (int i = 0; i < static_cast<int>(reachable.size()); ++i) {
        const int n = reachable[i];
        HudButton(536, 211 - i * 26, 99, 21, MoveLabel(map, n), [this, n] { InspectOrWalk(n); });
      }
      T("金环  可前往", 541, 66, 9, gold);
      T("红叉  已封路", 541, 48, 9, red);
      T("点击地标看近景", 541, 24, 9, white);
      return;
    }
    const int id = viewed_site_;
    Glass(9, 8, 239, 39);
    T((preview ? string("预览 · ") : string("所在 · ")) + name(id), 17, 34, 12, white);
    if (preview) {
      const int edge = cfg.FindEdge(map.current(), id);
      const bool zip = exploration::presentation::IsOneWayZipline(cfg, map.current(), id);
      const string text = selected_column_ >= 0 ? (zip ? exploration::presentation::kZiplineLabel
                                                       : "相邻地标 · 前往消耗 1 步")
                          : edge >= 0 && map.blocked()[edge] ? "道路已封，请从其他路口绕行"
                                                             : "与队伍不相邻，可回总览选择路线";
      T(text, 17, 18, 9, selected_column_ < 0 ? muted : gold);
      if (!replaying_ && selected_column_ >= 0)
        HudButton(
            518, 12, 111, 24, "进入此地  ↵", [this] { Do({Input::Route, selected_column_}); },
            true);
      return;
    }
    T(notice_.empty() ? "点击路口前往相邻地点" : notice_, 17, 18, 9, notice_.empty() ? muted : red);
    for (size_t i = 0; i < cfg.edges.size(); ++i) {
      const auto& e = cfg.edges[i];
      if (e.from != id && e.to != id) continue;
      const int dest = e.from == id ? e.to : e.from;
      if (!e.AllowsTravel(id, dest)) continue;
      const bool open = std::find(reachable.begin(), reachable.end(), dest) != reachable.end();
      const auto p = landmarks_->Point(cfg, id, dest);
      const int width =
          std::max(58, static_cast<int>(name(dest).size() / 3) * 9 + (open ? 18 : 40));
      const int x = std::clamp(static_cast<int>(p.x) - width / 2, 4, 636 - width);
      const int y = std::clamp(static_cast<int>(p.y) + 11, 55, 305);
      const cocos2d::Color4F ink(Ink(open ? gold : red));
      canvas_->drawSegment(p, {float(x + width / 2), float(y)}, .8f, ink);
      canvas_->drawDot(p, 3.8f, {.09f, .12f, .14f, 1});
      canvas_->drawCircle(p, 3.4f, 0, 12, false, ink);
      HudButton(
          x, y, width, 16, open ? "› " + MoveLabel(map, dest) : "封路 · " + name(dest),
          [this, dest] { InspectOrWalk(dest); }, open);
      if (open) visible_columns_.push_back(dest);
    }
  }
  void SelectExit(int column) {
    const auto reachable = Reachable(run_);
    if (walking_ || replaying_) return;
    if (std::find(reachable.begin(), reachable.end(), column) == reachable.end()) {
      if (InValley(run_)) {
        const auto& map = *run_.exploration;
        const int edge_id = map.config().FindEdge(map.current(), column);
        selected_column_ = -1;
        notice_ = column == map.current()                  ? "队伍在这里"
                  : edge_id >= 0 && map.blocked()[edge_id] ? "这条路已被封堵，请绕行"
                                                           : "这个地标需要经相邻道路抵达";
        Render();
      }
      return;
    }
    if (selected_column_ == column) {
      Do({Input::Route, column});
    } else {
      selected_column_ = column;
      notice_.clear();
      Render();
    }
  }
  void ChangeRoutePage(int delta) {
    route_page_ += delta;
    selected_column_ = -1;
    Render();
  }
  void MapView() {
    const auto reachable = Reachable(run_);
    if (LocationArt()) {
      IllustratedMapView(reachable);
      return;
    }
    if (InValley(run_)) {
      visible_columns_ = reachable;
      const auto& map = *run_.exploration;
      DrawZiplineHints(map, [&](int n) { return diorama_->ScreenPoint(n); });
      const bool selection = selected_column_ >= 0;
      const int id = selection ? selected_column_ : map.current();
      Glass(8, 8, 223, 37);
      T((selection ? string("前往 · ") : string("所在 · ")) + map.config().nodes[id].name, 16, 33,
        11, white);
      const bool zip = selection && exploration::presentation::IsOneWayZipline(map.config(), map.current(), id);
      const string help = map.scenic_roam() ? "自由巡景 · 移动不消耗行动力"
                          : zip             ? exploration::presentation::kZiplineLabel
                          : selection       ? (map.states()[id] == exploration::NodeState::kCleared
                                                   ? "已探索 · 再次经过仍消耗一步"
                                                   : "首次探索 · " + string(Name(ExitRoom(id))))
                                            : (map.config().baked_scenery.empty()
                                                   ? "金环可达  ·  青环队伍  ·  红色路障封路"
                                                   : "金环可达  ·  红环封路  ·  滚轮缩放");
      T(notice_.empty() ? help : notice_, 16, 17, 9, notice_.empty() ? muted : red);
      if (replaying_) {
        Footer("", false);
        return;
      }
      if (selection)
        HudButton(
            524, 12, 99, 23, "前往地标  ↵", [this] { Do({Input::Route, selected_column_}); }, true);
      // Keep labels off the 3D buildings. Number keys and the compact destination list
      // remain usable when two inner-city streets project close to each other.
      const int left = 640 - 9 - 95;
      for (int i = 0; i < static_cast<int>(reachable.size()); ++i) {
        const int n = reachable[i];
        HudButton(
            left, 298 - i * 21, 95, 17, to_string(i + 1) + "  " + MoveLabel(map, n),
            [this, n] { SelectExit(n); }, n == selected_column_);
      }
      return;
    }
    Glass(8, 308, 137, 17);
    T(BossTitle(), 15, 317, 9, gold);
    ClickBox(8, 308, 137, 17, [this] { Intel(); });
    for (int i = 0; i < static_cast<int>(visible_columns_.size()); ++i) {
      const int column = visible_columns_[i];
      const Room room = ExitRoom(column);
      const Vec2 point = RouteLabelPoint(column);
      const int x = static_cast<int>(point.x), y = static_cast<int>(point.y);
      const unsigned tint = Tint(room);
      const bool selected = column == selected_column_;
      const Vec2 anchor = world_->RoutePoint(column);
      if (std::abs(anchor.x - point.x) > 5.f)
        canvas_->drawSegment(anchor, {point.x, point.y - 7.f}, .7f, {.86f, .77f, .60f, .9f});
      Glass(x - 35, y - 8, 70, 16);
      if (selected) Box(canvas_, x - 35, y - 8, 70, 1, gold);
      RoomIcon(canvas_, room, x - 27, y, 1, tint);
      T(to_string(route_page_ * kExitsPerPage + i + 1) + "  " + Name(room), x + 5, y, 9,
        selected ? gold : white, Align::kCenter);
      ClickBox(x - 35, y - 9, 70, 18, [this, column] { SelectExit(column); });
    }
    const int pages = (static_cast<int>(reachable.size()) + kExitsPerPage - 1) / kExitsPerPage;
    if (pages > 1) {
      HudButton(12, 13, 39, 19, "上一组", [this] { ChangeRoutePage(-1); }, false, route_page_ > 0);
      T(to_string(route_page_ + 1) + " / " + to_string(pages), 70, 23, 9, white, Align::kCenter);
      HudButton(
          90, 13, 39, 19, "下一组", [this] { ChangeRoutePage(1); }, false, route_page_ + 1 < pages);
    }
    if (!replaying_ && selected_column_ >= 0)
      HudButton(
          524, 12, 99, 23, string("前往") + Name(ExitRoom(selected_column_)) + "   ↵",
          [this] { Do({Input::Route, selected_column_}); }, true);
    if (reachable.empty()) T("本层没有可用出口", 320, 184, 15, red, Align::kCenter);
    if (replaying_)
      Footer("", false);
    else if (selected_column_ < 0) {
      Glass(247, 10, 146, 19);
      T("选择岔路 · 再按一次确认", 320, 20, 9, white, Align::kCenter);
    }
  }
  void ChapterProgress() {
    T("章节进度", 30, 299, 23, gold);
    if (InValley(run_)) {
      const auto& e = *run_.exploration;
      T(e.config().name, 32, 265, 15, white);
      T("已走 " + to_string(run_.path.size()) + " 步   ·   行动力 " + to_string(e.remaining_ap()) +
            "   ·   超时 " + to_string(e.overtime_steps()),
        32, 238, 12, blue);
      T(BossTitle(), 32, 211, 12, gold);
      // Keep the last five visible rows even for campaigns with thousands of moves.
      const size_t first = run_.path.size() > 20 ? run_.path.size() - 20 : 0;
      for (size_t i = first; i < run_.path.size(); ++i) {
        int x = 34 + static_cast<int>((i - first) % 4) * 150,
            y = 168 - static_cast<int>((i - first) / 4) * 28;
        T(to_string(i + 1) + "  " + e.config().nodes.at(run_.path[i]).name, x, y, 9, muted);
      }
      return;
    }
    const int rows = Rows(run_.region);
    const int current = std::clamp(run_.row + 1, 0, rows);
    T("第 " + to_string(run_.stage) + " 章   " + Name(run_.region), 31, 265, 15, white);
    T("当前位置 · 第 " + to_string(Floor(run_)) + " 层", 31, 238, 12, blue);
    T(BossTitle(), 31, 215, 12, gold);
    Meter(canvas_, 32, 194, 562, current, rows, gold);
    T("已走房间", 31, 171, 12, white);
    for (int row = 0; row < static_cast<int>(run_.path.size()); ++row) {
      const Room room = row >= rows ? Room::Boss : run_.map[row][run_.path[row]].room;
      const int x = 38 + (row % 6) * 96, y = 139 - (row / 6) * 30;
      RoomIcon(canvas_, room, x, y, 1, Tint(room));
      T(to_string(row + 1) + " " + Name(room), x + 11, y, 10, muted);
    }
  }
  void CombatLogView() {
    constexpr int per_page = 7;
    const int pages = std::max(1, (static_cast<int>(log_.size()) + per_page - 1) / per_page);
    log_page_ = std::clamp(log_page_, 0, pages - 1);
    T("战斗日志", 30, 297, 22, gold);
    const auto& f = run_.fight;
    string status = "能量 " + to_string(f.energy) + "   护盾 " + to_string(f.block);
    for (const auto& [name, value] :
         std::initializer_list<std::pair<const char*, int>>{{"力量", f.strength},
                                                            {"虚弱", f.weak},
                                                            {"易伤", f.vulnerable},
                                                            {"脆弱", f.frail},
                                                            {"沙坑", f.sand},
                                                            {"缠绕", f.tangled},
                                                            {"限制出牌", f.ringing},
                                                            {"限制技能", f.smoggy}})
      if (value) status += "   " + string(name) + " " + to_string(value);
    T(status, 32, 274, 10, blue);
    const int end = static_cast<int>(log_.size()) - log_page_ * per_page;
    for (int i = std::max(0, end - per_page), line = 0; i < end; ++i, ++line)
      Lines(log_[i], 32, 253 - line * 27, 580, 11, white, 2);
    if (log_.empty()) T("本次进入战斗后尚无行动", 32, 249, 12, muted);
    Btn(
        31, 34, 68, 22, "更早",
        [this] {
          ++log_page_;
          Render();
        },
        false, log_page_ + 1 < pages);
    Btn(
        110, 34, 68, 22, "更新",
        [this] {
          --log_page_;
          Render();
        },
        false, log_page_ > 0);
    Btn(508, 34, 101, 22, "返回战斗  L", [this] { ShowPanel(CombatPanel::None); });
  }
  cocos2d::Node* CardFace(Copy card, int x, int y, int w, int h, const string& cost,
                          const string& shortcut, bool active) {
    auto* face = motion::Face(page_, x, y, w, h);
    auto* paint = DrawNode::create();
    face->addChild(paint);
    x = y = 0;
    const unsigned rim = active ? RarityInk(Grade(card.kind)) : 0x706967;
    const bool compact = h < 140;
    const int titleHeight = compact ? 18 : 25, footer = compact ? 13 : 18;
    const int artHeight = compact ? 37 : 47;
    if (compact && active) {
      paint->drawRect({-1, -1}, {float(w + 1), float(h + 1)}, {.29f, .85f, .76f, .78f});
    }
    Panel(paint, x, y, w, h, active ? 0x302a2c : 0x27262b, rim);
    Box(paint, x + 2, y + 2, w - 4, footer, 0x222128);
    int imgTop = y + h - titleHeight - 1;
    CardPicture(paint, int(card.kind), x + 3, imgTop - artHeight, w - 6, artHeight);
    if (!active)
      paint->drawSolidRect({float(x + 3), float(imgTop - artHeight)},
                           {float(x + w - 3), float(imgTop)}, {.08f, .07f, .09f, .48f});
    Box(paint, x + 3, imgTop - artHeight - 1, w - 6, 1, rim);
    Medallion(paint, x + 11, y + h - titleHeight * .5f, compact ? 8.f : 9.f, rim);
    Text(face, cost, x + 11, y + h - titleHeight / 2, compact ? 10 : 12, gold, Align::kCenter);
    Text(face, Name(card), x + 21, y + h - titleHeight / 2, compact ? 10 : 13,
         active ? white : muted);
    int size = compact ? 9 : 10;
    auto lines = Wrapped(Description(card), w - 10, size);
    for (int i = 0; i < std::min(int(lines.size()), compact ? 3 : 4); ++i)
      Text(face, lines[i], x + 5, imgTop - artHeight - 9 - i * (size + 4), size,
           active ? white : muted);
    Text(face, shortcut, x + 6, y + footer / 2 + 1, 9, muted);
    Text(face, card.bound ? "魂缚" : Name(Grade(card.kind)), x + w - 5, y + footer / 2 + 1,
         compact ? 9 : 10, rim, Align::kRight);
    return face;
  }
  void BeginRewards() {
    reward_cards_ = reward_receipt_ = false;
    reward_region_ = run_.region;
    reward_stage_ = run_.stage;
    reward_floor_ = Floor(run_);
    reward_boss_ = run_.encounter && run_.encounter->rank == Rank::Boss;
    loot_ = run_.loot;
    collected_.fill(false);
  }
  void OpenRewardCards(bool open) {
    if (replaying_ || reward_receipt_) return;
    reward_cards_ = open;
    Paint();
    UpdateTitle();
  }
  void LeaveRewards() {
    if (replaying_) return;
    if (reward_receipt_) {
      reward_receipt_ = false;
      Render();
    } else {
      Do({Input::Option, int(run_.offer.size())});
    }
  }
  void TakeReward(int index) {
    if (replaying_ || reward_receipt_ || opening_cards_) return;
    const bool take = index < int(run_.offer.size());
    reward_result_ = take ? "已加入牌组  ·  " + Name(Copy{run_.offer[index], run_.upgrades[index]})
                          : "已跳过卡牌";
    // Save the same decision as the Solver before the decorative flight starts.
    Input choice{Input::Option, index};
    if (!Execute(run_, choice)) return;
    notice_ = save_.Record(choice, run_) ? "" : "本局无法写入存档";
    reward_cards_ = false;
    reward_receipt_ = true;
    page_num_ = 0;
    // Move the selected face into the receipt as a decorative child. Painting
    // the receipt installs its Continue button immediately, independently of
    // this flight. Leaving the page early disposes of the flight with the page.
    cocos2d::Node* face =
        take && index < static_cast<int>(reward_faces_.size()) ? reward_faces_[index] : nullptr;
    if (face) {
      face->retain();
      face->stopAllActions();
      face->removeFromParent();
    }
    Paint();
    if (face) {
      page_->addChild(face, 25);
      face->release();
      const auto start = face->getPosition();
      cocos2d::ccBezierConfig arc{{start.x, start.y + 64}, {414, 339}, {478, 342}};
      face->runAction(cocos2d::Sequence::create(
          cocos2d::Spawn::create(
              cocos2d::EaseSineInOut::create(cocos2d::BezierTo::create(.36f, arc)),
              cocos2d::ScaleTo::create(.36f, .08f), cocos2d::RotateTo::create(.36f, 14), nullptr),
          cocos2d::RemoveSelf::create(), nullptr));
    }
    UpdateTitle();
  }
  void RewardHover(Vec2 pos) {
    int focus = -1;
    for (int i = 0; i < int(reward_faces_.size()); ++i)
      if (Rect(139 + 124 * i, 88, 114, 143).containsPoint(pos)) focus = i;
    if (focus < 0 && reward_hover_ >= 0 &&
        reward_faces_[reward_hover_]->getBoundingBox().containsPoint(pos))
      focus = reward_hover_;
    if (reward_hover_ == focus) return;
    reward_hover_ = focus;
    for (int i = 0; i < int(reward_faces_.size()); ++i) {
      auto* face = reward_faces_[i];
      face->setLocalZOrder(i == focus ? 18 : 3);
      // Hover only changes scale; the opening spread can finish under the cursor.
      face->stopActionByTag(motion::kPoseAction);
      auto* scale =
          cocos2d::EaseSineOut::create(cocos2d::ScaleTo::create(.12f, i == focus ? 1.23f : 1.f));
      scale->setTag(motion::kPoseAction);
      face->runAction(scale);
    }
  }
  int LootPicture(int row) const {
    if (row == 0) return int(Relic::Count) + int(Potion::Count);
    if (row == 1) return int(loot_.relic);
    return int(Relic::Count) + int(loot_.potion);
  }
  void LootIcon(DrawNode* parent, int row, int x, int y) {
    // The atlas sprite follows the reward row and its flight to the inventory.
    auto* ink = DrawNode::create();
    parent->addChild(ink);
    ItemPicture(ink, LootPicture(row), x - 8, y - 8, 16);
  }
  void CollectLoot(int row, Vec2 from) {
    if (replaying_ || collected_[row]) return;
    collected_[row] = true;
    removed_row_ = row;
    Paint();
    removed_row_ = -1;
    auto* icon = DrawNode::create();
    addChild(icon, 30);
    LootIcon(icon, row, 0, 0);
    icon->setPosition(from);
    Vec2 dest(row == 0 ? 321.f : 478.f, 343);
    cocos2d::ccBezierConfig arc{{from.x + 20, from.y + 65}, {dest.x - 36, 350}, dest};
    icon->runAction(cocos2d::Sequence::create(
        cocos2d::EaseSineInOut::create(cocos2d::BezierTo::create(.32f, arc)),
        cocos2d::CallFunc::create([this, dest] { motion::Impact(this, dest); }),
        cocos2d::RemoveSelf::create(), nullptr));
    UpdateTitle();
  }
  DrawNode* LootRow(DrawNode* panel, int row) {
    auto* strip = DrawNode::create();
    panel->addChild(strip, 1);
    if (removed_row_ >= 0 && row > removed_row_) {
      strip->setPositionY(-29);
      strip->runAction(cocos2d::EaseSineOut::create(cocos2d::MoveTo::create(.16f, Vec2::ZERO)));
    }
    return strip;
  }
  void RewardView() {
    auto* shade = cocos2d::LayerColor::create({7, 9, 13, 150}, 640, 299);
    shade->setPosition(0, 26);
    page_->addChild(shade);
    if (fade_reward_) {
      shade->setOpacity(0);
      shade->runAction(cocos2d::FadeTo::create(.22f, 150));
    }
    auto* panel = DrawNode::create();
    page_->addChild(panel, 2);
    if (!reward_cards_) {
      Panel(panel, 226, 69, 188, 169, 0x344349, 0x5b7072);
      Panel(panel, 232, 75, 176, 154, 0x192429, 0x202e32);
    }
    const int banner = reward_cards_ ? 268 : 246;
    for (int x : {205, 402}) {
      Panel(panel, x, banner - 15, 33, 21, 0x987652, 0x4a392d);
      Box(panel, x + 3, banner - 13, 26, 2, 0xb99465);
    }
    Panel(panel, 224, banner - 9, 192, 29, 0xba996d, 0x65503b);
    Box(panel, 227, banner + 17, 186, 2, 0xe2bf8e);
    Text(panel, reward_cards_ ? "选择一张牌" : "战利品", 320, banner + 6, 18, 0x322921,
         Align::kCenter);
    if (removed_row_ < 0) {
      panel->setPositionY(-9);
      panel->runAction(cocos2d::EaseSineOut::create(cocos2d::MoveTo::create(.18f, Vec2::ZERO)));
    }
    if (!reward_cards_) {
      int y = 206;
      for (int row = 0; row < 3; ++row) {
        if (collected_[row] || (row == 0 && loot_.gold == 0) ||
            (row == 1 && loot_.relic == Relic::Count) ||
            (row == 2 && loot_.potion == Potion::Count))
          continue;
        auto label = row == 0 ? to_string(loot_.gold) + " 金币"
                              : string(row == 1 ? Name(loot_.relic) : Name(loot_.potion));
        auto* strip = LootRow(panel, row);
        Panel(strip, 239, y - 11, 162, 24, 0x355659, 0x668f8e);
        LootIcon(strip, row, 251, y);
        Text(strip, label, 266, y, 11, white);
        ClickBox(239, y - 11, 162, 24, [this, row, y] { CollectLoot(row, {251.f, float(y)}); });
        y -= 29;
      }
      int card_y = y;
      reward_card_y_ = y;
      Rect row(239, card_y - 11, 162, 24);
      auto* card_row = LootRow(panel, 3);
      Button(card_row, card_row, row, reward_receipt_ ? reward_result_ : "将一张牌添加到牌组",
             reward_receipt_ ? 0x303c39 : 0x385e60, reward_receipt_ ? 0x52665d : 0x74a6a1, white);
      if (!reward_receipt_) motion::Back(card_row, 245, card_y - 6, 10, 14);
      if (!reward_receipt_) ClickBox(239, card_y - 11, 162, 24, [this] { OpenRewardCards(true); });
      Btn(
          516, 64, 97, 29, reward_receipt_ ? "前进   >" : "跳过选牌", [this] { LeaveRewards(); },
          true);
      if (loot_.healed > 0)
        Text(panel, "燃烧之血  ·  回复 " + to_string(loot_.healed) + " 生命", 320, 87, 9, muted,
             Align::kCenter);
      Footer("点击战利品收取  ·  离开时自动收取剩余金币与物品", false);
      return;
    }
    for (int i = 0; i < int(run_.offer.size()); ++i) {
      Copy card{run_.offer[i], run_.upgrades[i]};
      auto& def = Def(card.kind);
      int x = 139 + 124 * i;
      auto* face = CardFace(card, x, 88, 114, 143, def.cost < 0 ? "X" : to_string(def.cost),
                            to_string(i + 1), true);
      reward_faces_.push_back(face);
      auto finish = face->getPosition();
      face->setCascadeOpacityEnabled(true);
      face->setOpacity(75);
      face->setPosition(320, finish.y - 5);
      face->runAction(cocos2d::Spawn::create(
          cocos2d::EaseCubicActionOut::create(cocos2d::MoveTo::create(.48f, finish)),
          cocos2d::FadeIn::create(.42f), nullptr));
    }
    opening_cards_ = true;
    panel->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(.28f),
                                               cocos2d::CallFunc::create([this] {
                                                 opening_cards_ = false;
                                                 UpdateTitle();
                                               }),
                                               nullptr));
    RewardHover(cursor_);
    ClickBox(119, 69, 404, 176, [this] {
      RewardHover(press_);
      if (reward_hover_ >= 0) TakeReward(reward_hover_);
    });
    Btn(270, 40, 100, 24, "跳过", [this] { TakeReward(int(run_.offer.size())); });
    Footer("选择一张牌加入牌组  ·  Esc 返回战利品", false);
  }
  void ShopItem(int i, int j, const Choice& item, bool available) {
    const int x = 245 + (j % 2) * 192, y = 204 - (j / 2) * 75;
    const bool sold = i < int(run_.sold.size()) && run_.sold[i];
    Panel(canvas_, x, y, 187, 69, available ? 0x342b2b : 0x28252a, available ? 0xa08258 : edge);
    if (i < 7)
      CardPicture(canvas_, int(run_.offer[i]), x + 4, y + 24, 43, 40);
    else if (i < 10)
      ItemPicture(canvas_, int(run_.shelf_relics[i - 7]), x + 4, y + 24, 40);
    else if (i < 13)
      ItemPicture(canvas_, int(Relic::Count) + int(run_.shelf_potions[i - 10]), x + 4, y + 24, 40);
    else
      RoomIcon(canvas_, i == 13 ? Room::Unknown : Room::Rest, x + 24, y + 44, 3, gold);
    if (i < 7) {
      T(Def(run_.offer[i]).name, x + 51, y + 55, 12, available ? white : muted);
      T(string(Name(Grade(run_.offer[i]))) + (i == run_.sale ? " · 半价"
                                              : i >= 5       ? " · 无色"
                                                             : ""),
        x + 51, y + 37, 10, RarityInk(Grade(run_.offer[i])));
    } else
      T(item.title, x + 51, y + 52, 12, available ? white : muted);
    string detail = item.detail;
    auto separator = detail.find(" · ");
    if (i < 14 && separator != string::npos) detail = detail.substr(separator + 4);
    Lines(detail, x + 6, y + 17, 176, 9, muted, 1);
    if (i < 14) {
      int price = run_.prices[i];
      if (run_.player.Has(Relic::Membership)) price = (price + 1) / 2;
      T(sold ? "已售出" : to_string(price) + " 金", x + 180, y + 35, 10,
        sold        ? muted
        : available ? gold
                    : red,
        Align::kRight);
    }
    T(to_string(j + 1), x + 179, y + 56, 9, muted, Align::kRight);
    if (available) ClickBox(x, y, 187, 69, [this, i] { Do({Input::Option, i}); });
  }
  std::optional<world::Stage> Facility() const {
    switch (run_.screen) {
      case Screen::Rest:
        return world::Stage::kCamp;
      case Screen::Treasure:
        return world::Stage::kTreasure;
      case Screen::Shop:
        return world::Stage::kShop;
      default:
        return std::nullopt;
    }
  }

  void BrowseRoom(bool open) {
    browsing_ = open;
    page_num_ = 0;
    world_->OpenLandmark(open);
    Render();
  }

  void RoomView() {
    bool select = run_.screen == Screen::SelectCard;
    string title, story;

    switch (run_.screen) {
      case Screen::Neow: {
        title = string(AncientName(run_.stage, run_.ancient)) + "的赠礼";
        story = "选择一项祝福，带它走进" + string(Name(run_.region)) + "。";

        break;
      }
      case Screen::Reward:
        title = "战斗胜利";
        story = run_.last;

        break;
      case Screen::Event:
        title = run_.event->name;
        story = run_.event->story;

        break;
      case Screen::Rest:
        title = "营火";
        story = "火光可以缓解伤势，也足以烧红你的武器。";
        break;
      case Screen::Shop:
        title = "商人的货摊";
        story = "可以购买多件商品。每次到访可付费删牌一次。";
        break;
      case Screen::Treasure:
        title = "发现宝箱";
        story = "箱子里藏着一件遗物。拿起它，效果会随你穿过余下的楼层。";
        break;
      case Screen::SelectCard:
        title = run_.selection == Effect::Upgrade  ? "升级一张牌"
                : run_.selection == Effect::Remove ? "移除一张牌"
                                                   : "变化一张牌";
        story = "选择右侧的牌。卡名后的 + 表示已经升级。";
        break;
      default:
        break;
    }

    if (Facility() && !browsing_) {
      const bool market = run_.screen == Screen::Shop, camp = run_.screen == Screen::Rest;
      Glass(17, 48, 202, 53);
      T(title, 26, 85, 15, gold);
      Lines(story, 26, 66, 185, 9, white, 2);
      HudButton(
          246, 48, 111, 23,
          market ? "浏览货架   E"
          : camp ? "在营火停留   E"
                 : "打开宝箱   E",
          [this] { BrowseRoom(true); }, true);
      Footer(market ? "点击摊位查看商品"
             : camp ? "点击火堆选择休息或锻造"
                    : "点击宝箱查看里面的遗物");
      return;
    }
    if (Facility() || (select && (run_.actual == Room::Rest || run_.actual == Room::Shop))) {
      Glass(15, 49, 191, 48);
      T(title, 23, 82, 14, gold);
      Lines(story, 23, 65, 177, 9, white, 2);
      Glass(237, 27, 396, 287);
      if (Facility()) HudButton(520, 286, 101, 20, "收起   E", [this] { BrowseRoom(false); });
    } else {
      const bool story_room = run_.screen == Screen::Event || run_.screen == Screen::Neow;
      if (story_room) {
        // Keep the illustrated subject and its caption together along the left edge.
        Glass(12, 37, 219, 86);
        T(title, 21, 107, title.size() > 26 ? 13 : 16, gold);
        Lines(story, 21, 87, 202, 10, white, 4);
        Glass(237, 27, 396, 287);
      } else {
        DisplayText(title, 122, 301, title.size() > 26 ? 15 : 20, gold);
        Panel(canvas_, 12, 116, 218, 158, 0x241f22, 0xaa8458);
        Landscape(canvas_, Illustration::Reward, 15, 119, 212, 152);
        Lines(story, 14, 98, 211, 11, muted, 4);
      }
    }
    T(select ? "你的牌组" : run_.screen == Screen::Shop ? "货架" : "可选行动", 247, 300, 14, white);
    auto choices = Choices(run_);
    const int per_page = 6;
    int pages = (int(choices.size()) + per_page - 1) / per_page;
    page_num_ = std::clamp(page_num_, 0, std::max(0, pages - 1));
    int n = std::min(per_page, int(choices.size()) - per_page * page_num_);
    int spacing = n <= 4 ? 52 : 36, high = n <= 4 ? 46 : 33;
    for (int j = 0; j < n; ++j) {
      int i = j + per_page * page_num_, y = 276 - high - spacing * j;
      bool ok = Enabled(run_, i);
      if (run_.screen == Screen::Shop) {
        ShopItem(i, j, choices[i], ok);
        continue;
      }
      Panel(canvas_, 245, y, 382, high, ok ? paper : 0x232a2b, ok ? edge : 0x343d3c);
      Box(canvas_, 246, y + 2, 2, high - 4, ok ? 0xa38356 : edge);
      T(to_string(j + 1), 255, y + high / 2, 11, ok ? gold : muted);
      T(choices[i].title, 275, y + high - 10, 12, ok ? white : muted);
      string desc = (run_.screen == Screen::Shop && i < int(run_.sold.size()) && run_.sold[i])
                        ? "已售出"
                        : choices[i].detail;
      T(desc, 275, y + 10, 10, ok ? green : 0x89918a);
      if (ok) ClickBox(245, y, 382, high, [this, i] { Do({Input::Option, i}); });
    }
    if (pages > 1) {
      Btn(
          245, 30, 70, 20, "上一页",
          [this] {
            --page_num_;
            Render();
          },
          false, page_num_ > 0);
      T(to_string(page_num_ + 1) + " / " + to_string(pages), 328, 40, 10, muted);
      Btn(
          382, 30, 70, 20, "下一页",
          [this] {
            ++page_num_;
            Render();
          },
          false, page_num_ + 1 < pages);
    }
    Footer("点击一项或按对应数字");
  }
  void InventoryPreview(Vec2 pos) {
    int index = -1, x = 0, y = 0;
    int total = tab_ ? int(run_.player.relics.size()) : int(run_.player.deck.size());
    for (int j = 0; j < 12 && j + 12 * page_num_ < total; ++j) {
      int left = 12 + (j % 2) * 310, bottom = 245 - (j / 2) * 35;
      if (Rect(left, bottom, 305, 32).containsPoint(pos)) {
        index = 12 * page_num_ + j;
        x = left;
        y = bottom > 150 ? bottom - 59 : bottom + 33;
      }
    }
    if (index == hovered_card_) return;
    hovered_card_ = index;
    page_->removeChildByName("item-detail");
    if (index < 0) return;
    string name, detail;
    if (tab_) {
      auto r = run_.player.relics[index];
      name = Name(r);
      detail = Description(r);
    } else {
      auto card = run_.player.deck[index];
      name = Name(card);
      detail = Description(card);
    }
    auto* note = DrawNode::create();
    page_->addChild(note, 8, "item-detail");
    auto lines = Wrapped(detail, 286, 11);
    int height = 29 + 14 * int(lines.size());
    Panel(note, x, y, 305, height, 0x28242b, 0xae8e62);
    Text(note, name, x + 9, y + height - 12, 12, gold);
    for (int k = 0; k < int(lines.size()); ++k)
      Text(note, lines[k], x + 9, y + height - 28 - k * 14, 11, white);
  }
  void ShopPreview(Vec2 pos) {
    int index = -1;
    for (int j = 0; j < 6; ++j) {
      if (Rect(245 + (j % 2) * 192, 204 - (j / 2) * 75, 187, 69).containsPoint(pos))
        index = page_num_ * 6 + j;
    }
    if (index == hovered_card_) return;
    hovered_card_ = index;
    page_->removeChildByName("shop-preview");
    if (index < 0) return;
    auto choices = Choices(run_);
    if (index >= int(choices.size())) return;
    const auto& item = choices[index];
    auto* overlay = DrawNode::create();
    page_->addChild(overlay, 8, "shop-preview");
    Panel(overlay, 12, 114, 218, 92, 0x28242b, 0x997950);
    Text(overlay, item.title, 21, 190, 12, gold);
    auto lines = Wrapped(item.detail, 199, 11);
    for (int k = 0; k < int(lines.size()) && k < 4; ++k)
      Text(overlay, lines[k], 21, 169 - k * 14, 11, white);
  }
  Vec2 CardCenter(int index) const {
    const int count = static_cast<int>(run_.fight.hand.size());
    const float spacing = std::min(44.f, 325.f / std::max(1, count - 1));
    return {305.f + (index - (count - 1) * .5f) * spacing, 31.f};
  }
  struct EnemyCue {
    bool alive;
    int cursor;
    int stunned;
    int block;
    int threat;
  };
  void PresentAction(Input input, int card, int old_hp, int old_block, const vector<int>& damage,
                     const vector<int>& ids, const vector<EnemyCue>& enemy_turn) {
    const auto& fight = run_.fight;
    string entry = fight.last;
    vector<std::pair<int, int>> impacts;
    for (size_t i = 0; i < std::min(ids.size(), damage.size()); ++i) {
      if (damage[i] < 0) continue;
      impacts.emplace_back(ids[i], damage[i]);
      entry += " · 目标 " + to_string(i + 1) + " 损失 " + to_string(damage[i]) + " 生命";
    }
    if (input.type == Input::EndTurn) {
      // A completed move can change its cursor, clear a stun, or grant block. The
      // chapter API reports only total player damage, even for multiple attackers.
      for (size_t i = 0; i < std::min(ids.size(), enemy_turn.size()); ++i) {
        const auto& before = enemy_turn[i];
        const auto& after = fight.foes[i];
        if (!before.alive || (before.cursor == after.cursor && before.block == after.block &&
                              before.stunned == after.stunned))
          continue;
        const string kind = before.threat                ? "Attack"
                            : after.block > before.block ? "Guard"
                                                         : "Buff";
        const auto& motion = p3d::IntentAction(kind);
        world_->Play(ids[i], before.threat ? kHero : ids[i], motion.action, motion.vfx);
      }
      for (const auto& impact : impacts)
        world_->Play(impact.first, impact.first, "Hit", "", impact.second);
    } else {
      const auto& motion = input.type == Input::Cast
                               ? p3d::CardAction("chapter.card." + to_string(card))
                               : p3d::IntentAction("Skill");
      if (impacts.empty()) {
        const bool single =
            input.type == Input::Cast && Def(static_cast<Card>(card)).aim == Aim::Enemy;
        const int id = single && input.target >= 0 && input.target < static_cast<int>(ids.size())
                           ? ids[input.target]
                           : kHero;
        impacts.emplace_back(id, -1);
      }
      world_->PlayGroup(kHero, impacts, motion.action, motion.vfx);
    }
    if (old_hp > fight.hp) world_->Play(kHero, kHero, "Hit", "", old_hp - fight.hp);
    if (fight.block > old_block) entry += " · 护盾 +" + to_string(fight.block - old_block);
    log_.push_back(std::move(entry));
  }
  void SyncCombatActors() {
    vector<world::Actor> cast{{kHero, "ironclad", true, run_.fight.hp > 0}};
    const auto& foes = run_.fight.foes;
    actor_keys_.resize(foes.size());
    actor_ids_.resize(foes.size(), -1);
    for (size_t i = 0; i < foes.size(); ++i) {
      const auto& foe = foes[i];
      const auto key = std::make_pair(foe.model->id, foe.form);
      if (actor_ids_[i] < 0 || key != actor_keys_[i]) {
        actor_keys_[i] = key;
        actor_ids_[i] = next_enemy_id_++;
      }
      cast.push_back({actor_ids_[i], foe.model->id, false, foe.Alive()});
    }
    world_->SetActors(cast);
    world_->Highlight(ActorId(target_));
  }
  bool SyncWorld() {
    const bool selection = menu_ && menu_page_ == MenuPage::Prepare;
    const bool active = !menu_ && !inventory_;
    const bool reward = active && (reward_receipt_ || run_.screen == Screen::Reward);
    const bool fork = active && !reward && run_.screen == Screen::Map;
    const bool illustrated = LocationArt();
    const bool location_room = illustrated && active &&
        (fork || reward || run_.screen == Screen::Fight || run_.screen == Screen::Event ||
         run_.screen == Screen::SelectCard || ending_fight_);
    if (location_room) {
      landmarks_->Show(*run_.exploration, fork ? viewed_site_ : run_.exploration->current(),
                       fork || run_.screen == Screen::Event);
    } else if (landmarks_) {
      landmarks_->Hide();
    }
    if (fork && InValley(run_)) {
      world_->setVisible(false);
      if (illustrated) diorama_->Hide();
      else diorama_->Show(*run_.exploration);
      return true;
    }
    const bool fight = active && (run_.screen == Screen::Fight || ending_fight_);
    const bool valley_site = run_.exploration && (fight || reward) &&
                             (InValley(run_) || (reward_receipt_ && reward_stage_ == 1));
    if (valley_site && !illustrated)
      diorama_->Show(*run_.exploration, true);
    else
      diorama_->Hide();
    auto facility = active ? Facility() : std::nullopt;
    if (active && run_.screen == Screen::SelectCard) {
      if (run_.actual == Room::Rest) facility = world::Stage::kCamp;
      if (run_.actual == Room::Shop) facility = world::Stage::kShop;
    }
    const bool study = !menu_ && inventory_ && tab_ == 3 && HasIntel();
    const bool visible = selection || reward || fork || fight || facility.has_value() || study;
    world_->setVisible(visible);
    world_->SetPlaybackSpeed(prefs_.fast ? 2.f : 1.f);
    auto region = run_.region;
    if (selection) {
      region = Region::Grove;
      if (classic_map_) {
        std::uint64_t seed = 0;
        auto parsed = std::from_chars(seed_.data(), seed_.data() + seed_.size(), seed);
        if (parsed.ec == std::errc() && parsed.ptr == seed_.data() + seed_.size())
          region = StartingRegion(seed);
      }
      world_->SetStage(world::Stage::kSelection, RegionKit(region));
      world_->SetActors({{kHero, "ironclad", true, true}});
    } else if (study) {
      const auto& model = run_.screen == Screen::Fight
                              ? *run_.fight.foes[target_].model
                              : Species(run_.boss->formation.front().front());
      world_->SetStage(world::Stage::kStudy, RegionKit(region));
      world_->SetActors({{kFirstEnemy, model.id, false, true}});
    } else if (facility) {
      world_->SetStage(*facility, RegionKit(region));
      world_->SetActors({{kHero, "ironclad", true, true}});
      world_->OpenLandmark(browsing_);
    } else if (fork) {
      world_->SetStage(world::Stage::kFork, RegionKit(region));
      world_->SetActors({{kHero, "ironclad", true, true}});
      PrepareRoutes(Reachable(run_));
    } else if (fight || reward) {
      const bool boss = reward ? reward_boss_ : run_.encounter->rank == Rank::Boss;
      world_->SetStage(
          boss ? world::Stage::kBoss : world::Stage::kBattle,
          valley_site ? "landmark" : RegionKit(reward_receipt_ ? reward_region_ : region));
      world_->SetBattleArea(location_room ? landmarks_->BattleArea(*run_.exploration)
                                          : Rect(75, 103, 495, 180));
      // A selected boss reward may already have advanced the authoritative run.
      // Retain the previous battlefield until the player leaves the receipt.
      if (!reward_receipt_) {
        if (reward && valley_site && run_.actual == Room::Unknown)
          world_->SetActors({{kHero, "ironclad", true, true}});
        else
          SyncCombatActors();
      }
    }
    return visible || location_room;
  }
  void BuildHeadLabels() {
    head_leaders_ = DrawNode::create();
    page_->addChild(head_leaders_);
    const auto& f = run_.fight;
    auto add = [&](int id, const string& intent, int hp, int maximum, bool attacking,
                   bool selected) {
      const bool hero = id == kHero;
      const int width = hero ? 27 : 43;
      const int height = hero ? 5 : 15;
      auto* node = DrawNode::create();
      page_->addChild(node);
      const int left = -width / 2;
      node->drawSolidRect({static_cast<float>(left), 0},
                          {static_cast<float>(left + width), static_cast<float>(height)},
                          {.05f, .09f, .10f, .90f});
      const int fill = maximum > 0 ? (width - 4) * std::clamp(hp, 0, maximum) / maximum : 0;
      Box(node, left + 2, 1, width - 4, 2, 0x57413a);
      if (fill) Box(node, left + 2, 1, fill, 2, hero ? 0x8ac7a1 : selected ? 0xe2a373 : 0xc87f70);
      if (!hero) {
        const Vec2 icon(static_cast<float>(left + 6), 9);
        if (attacking) {
          const cocos2d::Color4F ink(.99f, .72f, .54f, 1);
          node->drawSegment(icon + Vec2(-2, -2), icon + Vec2(2, 3), .65f, ink);
          node->drawSegment(icon + Vec2(-3, 0), icon + Vec2(0, -2), .6f, ink);
        } else {
          node->drawCircle(icon, 2.2f, 0, 4, false, {.53f, .84f, .78f, 1});
        }
        Text(node, intent, 4, 9, 8, attacking ? red : blue, Align::kCenter);
      }
      head_labels_.push_back({node, id, width, height});
    };
    add(kHero, "", f.hp, f.max_hp, false, false);
    for (size_t i = 0; i < f.foes.size(); ++i) {
      const auto& foe = f.foes[i];
      if (!foe.Alive()) continue;
      const int threat = Threat(f, foe);
      const auto short_name = Wrapped(IntentText(f, foe), 30, 8);
      const string intent = threat               ? to_string(threat)
                            : short_name.empty() ? "行动"
                                                 : short_name.front();
      add(ActorId(static_cast<int>(i)), intent, foe.hp, foe.max_hp, threat > 0,
          static_cast<int>(i) == target_);
    }
    PositionHeadLabels();
  }
  void PositionHeadLabels() {
    if (head_labels_.empty()) return;
    head_leaders_->clear();
    float highest_enemy = 0;
    for (auto& label : head_labels_) {
      label.anchor = world_->HeadPoint(label.actor);
      if (label.actor != kHero) highest_enemy = std::max(highest_enemy, label.anchor.y);
    }
    // Three or more enemies may occupy two depth rows. Position the HUD above
    // the highest head and preserve the left-to-right order of their anchors.
    std::sort(head_labels_.begin(), head_labels_.end(), [](const HeadLabel& a, const HeadLabel& b) {
      return std::tie(a.anchor.x, a.actor) < std::tie(b.anchor.x, b.actor);
    });
    const bool dense = head_labels_.size() >= 5;
    constexpr int gap = 3;
    float previous_right = 2.f;
    int remainder = 0;
    for (const auto& label : head_labels_) remainder += label.width + gap;
    for (const auto& label : head_labels_) {
      remainder -= label.width + gap;
      const Vec2 point = label.anchor;
      const float left = std::max(
          previous_right, std::min(point.x - label.width * .5f, 638.f - remainder - label.width));
      const float baseline = dense && label.actor != kHero ? highest_enemy : point.y;
      const float y = std::clamp(baseline + 2.f, 75.f, 304.f - label.height);
      const float x = left + label.width * .5f;
      label.node->setPosition(x, y);
      if (std::abs(x - point.x) > 5.f || y - point.y > 6.f) {
        const Vec2 end(x, y);
        head_leaders_->drawSegment(point, end, 1.2f, {.07f, .10f, .12f, .95f});
        head_leaders_->drawSegment(point, end, .55f, {.91f, .80f, .62f, 1.f});
      }
      previous_right = left + label.width + gap;
    }
  }
  int ActorId(int slot) const {
    if (slot < 0 || slot >= static_cast<int>(actor_ids_.size())) return -1;
    return actor_ids_[slot];
  }
  Vec2 EnemyCenter(int slot) const {
    const auto box = world_->ActorBounds(ActorId(slot));
    return {box.getMidX(), box.getMidY()};
  }
  Rect EnemyBounds(int slot) const { return world_->ActorBounds(ActorId(slot)); }
  int EnemyAt(Vec2 pos) const {
    if (pos.y < 65 || pos.y > 327 || pos.x < 0 || pos.x >= 640) return -1;
    const int id = world_->PickActor(pos);
    const auto it = std::find(actor_ids_.begin(), actor_ids_.end(), id);
    if (it == actor_ids_.end()) return -1;
    const int slot = static_cast<int>(it - actor_ids_.begin());
    if (slot >= static_cast<int>(run_.fight.foes.size())) return -1;
    const auto& enemy = run_.fight.foes[slot];
    return enemy.Alive() && !enemy.bursting ? slot : -1;
  }
  void TargetEnemy(int slot) {
    target_ = slot;
    if (selected_ >= 0) {
      Do({Input::Cast, selected_, slot});
    } else {
      notice_.clear();
      Render();
    }
  }
  void PoseHandCard(int slot, int focus, bool animated) {
    auto* face = hand_faces_[slot];
    const bool raised = slot == focus;
    if (auto* summary = face->getChildByName("summary")) summary->setVisible(!raised);
    const float side = slot - (static_cast<int>(hand_faces_.size()) - 1) * .5f;
    Vec2 position = CardCenter(slot);
    position.y += raised ? 55.f : -std::min(4.f, side * side * .38f);
    if (!raised && focus >= 0) position.x += slot < focus ? -6.f : 6.f;
    face->setLocalZOrder(raised ? 20 : 2 + slot);
    motion::Pose(face, position, raised ? 0.f : side * 3.f, raised ? 1.03f : .50f, animated);
  }
  void ApplyFocus(int index) {
    for (int slot = 0; slot < static_cast<int>(hand_faces_.size()); ++slot)
      PoseHandCard(slot, index, true);
  }
  int HandAt(Vec2 pos) const {
    int best = -1;
    float distance = 25.f;
    if (pos.y >= 0 && pos.y <= 65) {
      for (int i = 0; i < static_cast<int>(hand_faces_.size()); ++i) {
        const float dx = std::abs(pos.x - CardCenter(i).x);
        if (dx < distance) {
          best = i;
          distance = dx;
        }
      }
    }
    if (best < 0 && hovered_card_ >= 0 && hovered_card_ < static_cast<int>(hand_faces_.size()) &&
        hand_faces_[hovered_card_]->getBoundingBox().containsPoint(pos))
      return hovered_card_;
    return best;
  }
  void PaintAim() {
    if (Def(run_.fight.hand[selected_].kind).aim != Aim::Enemy) {
      aim_->clear();
      aim_->removeAllChildren();
      return;
    }
    const Rect target = pointing_at_ >= 0 ? EnemyBounds(pointing_at_) : Rect::ZERO;
    motion::Aim(aim_, CardCenter(selected_) + Vec2(0, 68), pointer_, aim_time_, target);
    motion::DamagePreview(
        aim_, target, selected_ * int(run_.fight.foes.size()) + pointing_at_, [this] {
          auto preview = run_.fight;
          vector<int> damage;
          if (!Apply(preview, {Action::Play, selected_, pointing_at_}, &damage)) return -1;
          return pointing_at_ < int(damage.size()) ? std::max(0, damage[pointing_at_]) : 0;
        });
  }
  void DrawAim() {
    if (selected_ < 0 || Def(run_.fight.hand[selected_].kind).aim != Aim::Enemy) return;
    if (!aim_) {
      aim_ = DrawNode::create();
      page_->addChild(aim_, 22);
    }
    pointer_ = cursor_;
    pointing_at_ = -1;
  }
  void CancelAim() {
    selected_ = pressed_card_ = hovered_card_ = -1;
    dragging_ = false;
    if (aim_) {
      aim_->removeFromParent();
      aim_ = nullptr;
    }
    ApplyFocus(-1);
    notice_.clear();
    UpdateTitle();
  }
  void SelectCard(int i) {
    if (replaying_) return;
    if (selected_ == i) {
      CancelAim();
      return;
    }
    const auto& f = run_.fight;
    if (Def(f.hand[i].kind).aim != Aim::Enemy || !Legal(f, {Action::Play, i, target_})) {
      Do({Input::Cast, i, target_});
      return;
    }
    selected_ = i;
    ApplyFocus(i);
    DrawAim();
    UpdateTitle();
  }
  void HandPreview(Vec2 pos) {
    int index = HandAt(pos);
    if (index == hovered_card_) return;
    hovered_card_ = index;
    ApplyFocus(index);
  }
  void OpenPile(Pile pile) {
    const auto& f = run_.fight;
    const bool deck = pile == Pile::Deck;
    const vector<Copy> empty;
    const Fight base_costs;
    piles_.Open(
        this, pile, deck ? run_.player.deck : f.draw, deck ? empty : f.discard, [&](Copy card) {
          auto grade = Grade(card.kind);
          string type = grade == Rarity::Curse || grade == Rarity::Status            ? Name(grade)
                        : card.kind == Card::DemonForm || card.kind == Card::Inflame ? "能力"
                        : Def(card.kind).aim == Aim::None                            ? "技能"
                                                                                     : "攻击";
          if (card.bound) type += "·魂缚";
          return PileFace{card.acquired,   int(card.kind), Cost(deck ? base_costs : f, card),
                          Name(card),      type,           Description(card),
                          RarityInk(grade)};
        });
    UpdateTitle();
  }
  void FightView() {
    const auto& f = run_.fight;
    const int count = static_cast<int>(f.foes.size());
    HudButton(8, 309, 49, 16, "遗物 " + to_string(run_.player.relics.size()),
              [this] { OpenCollection(1); });
    HudButton(59, 309, 49, 16, "药水 " + to_string(f.potions.size()),
              [this] { OpenCollection(2); });
    Glass(8, 8, 66, 43);
    T("能量 " + to_string(f.energy), 16, 36, 11, gold);
    T("盾 " + to_string(f.block), 16, 17, 9, blue);
    T("回合 " + to_string(f.turn), 66, 17, 8, white, Align::kRight);
    if (prefs_.hand_count) T(to_string(f.hand.size()) + " 张", 67, 36, 8, muted, Align::kRight);
    BuildHeadLabels();
    if (target_ >= 0 && target_ < count) {
      const auto& foe = f.foes[target_];
      const string identity =
          foe.model->name + "  " + to_string(foe.hp) + "/" + to_string(foe.max_hp);
      const string intent = IntentText(f, foe) + (foe.block ? " · 盾 " + to_string(foe.block) : "");
      Glass(503, 300, 128, 30);
      T(identity, 509, 320, 8, white);
      T(intent, 509, 307, 8, gold);
      ClickBox(503, 300, 128, 30, [this] { Intel(); });
    }
    HudButton(525, 39, 51, 17, "抽牌 " + to_string(f.draw.size()),
              [this] { OpenPile(Pile::Draw); });
    HudButton(578, 39, 53, 17, "弃牌 " + to_string(f.discard.size()),
              [this] { OpenPile(Pile::Discard); });
    const int n = int(f.hand.size());
    for (int j = 0; j < n; ++j) {
      int i = j, x = int(CardCenter(i).x) - 49;
      auto card = f.hand[i];
      bool ok = Legal(f, {Action::Play, i, target_});
      int cost = Cost(f, card);
      auto* face = CardFace(card, x, 30, 98, 119,
                            cost == 99 ? "—"
                            : cost < 0 ? "X"
                                       : to_string(cost),
                            to_string((i + 1) % 10), ok);
      auto* summary = cocos2d::Node::create();
      face->addChild(summary, 6, "summary");
      // CardPicture adds its sprite as the pen's sibling and advances the pen.
      // Keep both pen layers, the cropped artwork and the labels in one group.
      auto* ink = DrawNode::create();
      summary->addChild(ink);
      const unsigned rim = ok ? RarityInk(Grade(card.kind)) : edge;
      Panel(ink, 0, 0, 98, 119, 0x22282c, rim);
      CardPicture(ink, static_cast<int>(card.kind), 3, 24, 92, 65);
      Medallion(ink, 13, 104, 11, rim);
      Text(summary,
           cost == 99 ? "—"
           : cost < 0 ? "X"
                      : to_string(cost),
           13, 104, 17, gold, Align::kCenter);
      const auto names = Wrapped(Name(card), 69, 14);
      if (!names.empty()) Text(summary, names.front(), 27, 104, 14, ok ? white : muted);
      Text(summary, to_string((i + 1) % 10), 7, 12, 13, muted);
      Text(summary, Name(Grade(card.kind)), 89, 12, 13, rim, Align::kRight);
      hand_faces_.push_back(face);
    }
    for (int i = 0; i < n; ++i) {
      PoseHandCard(i, selected_, false);
      if (deal_count_ && i >= n - deal_count_)
        motion::Deal(hand_faces_[i], {550, 48}, i - std::max(0, n - deal_count_),
                     deal_after_entry_ ? .15f : 0.f);
    }
    deal_count_ = 0;
    if (selected_ >= 0) {
      aim_ = DrawNode::create();
      page_->addChild(aim_, 22);
      PaintAim();
    }
    HudButton(525, 10, 106, 25, "结束回合", [this] { Do({Input::EndTurn}); }, true);
    if (count > 1) HudButton(525, 58, 60, 15, "目标 Tab", [this] { CycleTarget(); });
    HudButton(587, 58, 44, 15, prefs_.fast ? "2×" : "1×", [this] { Toggle(prefs_.fast); });
    if (replaying_) {
      HudButton(218, 333, 52, 18, autoplay_ ? "暂停 P" : "自动 P", [this] { TogglePlayback(); });
      HudButton(273, 333, 59, 18, "下一步", [this] {
        autoplay_ = false;
        ReplayStep();
      });
      HudButton(335, 333, 55, 18, "退出回放", [this] { MainMenu(); });
    } else if (!notice_.empty() || selected_ >= 0) {
      const string text = notice_.empty() ? "点选目标 · Esc 取消" : notice_;
      Glass(198, 74, 216, 16);
      T(text, 306, 82, 8, notice_.empty() ? white : red, Align::kCenter);
    }
  }
  void Finish() {
    const bool won = run_.screen == Screen::Won;
    Panel(canvas_, 11, 45, 325, 262, paper, 0x947348);
    Landscape(canvas_, won ? Illustration::Victory : Illustration::Defeat, 13, 47, 321, 258);
    T(won ? "三章通关" : "冒险结束", 349, 277, 29, won ? gold : red);
    Lines(run_.last, 351, 228, 270, 15, white);
    T("抵达第 " + to_string(Floor(run_)) + " 层   ·   胜利 " + to_string(run_.battles) + " 场", 351,
      178, 12, muted);
    T("种子 " + to_string(run_.seed) + "   ·   " + Name(run_.region), 351, 152, 12, muted);
    Btn(
        349, 100, 262, 32, replaying_ ? "重新观看" : "同种子再战",
        [this] {
          region_ = run_.origin;
          seed_ = to_string(run_.seed);
          ascension_ = run_.player.ascension;
          Fresh();
        },
        true);
    Btn(349, 58, 262, 28, "选择新冒险", [this] { MainMenu(); });
    if (won && !replaying_ && run_.player.ascension < kMaxAscension)
      T("已解锁至进阶 " + to_string(save_.Unlocked()), 351, 137, 10, gold);
    Footer(won ? "本次登塔冒险已完成" : "可以用同一种子调整路线与牌组", false);
  }
  void Collection() {
    const char* titles[] = {"卡组", "遗物", "药水", "敌情"};
    T(titles[tab_], 14, 300, 21, gold);
    Btn(
        103, 286, 91, 25, "牌组",
        [this] {
          tab_ = 0;
          page_num_ = 0;
          Render();
        },
        tab_ == 0);
    Btn(
        200, 286, 91, 25, "遗物",
        [this] {
          tab_ = 1;
          page_num_ = 0;
          Render();
        },
        tab_ == 1);
    Btn(
        297, 286, 91, 25, "药水",
        [this] {
          tab_ = 2;
          page_num_ = 0;
          Render();
        },
        tab_ == 2);
    Btn(516, 286, 110, 25, "返回冒险  D", [this] { Inventory(); });
    if (tab_ == 3 && HasIntel()) {
      const bool fighting = run_.screen == Screen::Fight;
      const auto& model = fighting ? *run_.fight.foes[target_].model
                                   : Species(run_.boss->formation.front().front());
      Glass(236, 50, 394, 221);
      T(model.name, 247, 243, 20, gold);
      string hint = MonsterTip(model.id);
      if (hint.empty())
        hint =
            "敌人头顶显示下一次行动。攻击意图中的乘号表示连续攻击次数。格挡会在新回合开始时清空。";
      Lines(hint, 247, 203, 367, 13, white, 5);
      if (fighting) {
        const auto& enemy = run_.fight.foes[target_];
        T("本轮意图 · " + IntentText(run_.fight, enemy), 247, 135, 12, gold);
        T(EnemyStatus(enemy), 247, 154, 10, blue);
      }
      T("下一步可能见到的行动", 247, 112, 11, muted);
      string moves;
      for (const auto& m : model.moves) {
        if (!moves.empty()) moves += " / ";
        moves += m.name;
      }
      Lines(moves, 247, 89, 360, 11, green, 3);
      Footer("按 I 返回。战斗中先选择目标，再查看对应敌情", false);
      return;
    }
    if (tab_ == 2) {
      for (int i = 0; i < run_.player.PotionSlots(); ++i) {
        int y = 227 - i * 62;
        Panel(canvas_, 15, y, 608, 51, paper);
        T("0" + to_string(i + 1), 24, y + 26, 12, gold);
        if (i >= int(run_.player.potions.size())) {
          T("空药水栏", 62, y + 26, 13, muted);
          continue;
        }
        auto p = run_.player.potions[i];
        ItemPicture(canvas_, int(Relic::Count) + int(p), 19, y + 3, 44);
        T(Name(p), 70, y + 34, 14, white);
        T(Description(p), 70, y + 15, 11, green);
        if (run_.screen == Screen::Fight)
          Btn(
              487, y + 13, 125, 26, "使用 " + to_string(i + 1),
              [this, i] {
                inventory_ = false;
                Do({Input::Drink, i, target_});
              },
              true, Legal(run_.fight, {Action::Drink, i, target_}));
      }
      Footer(run_.screen == Screen::Fight ? "火焰药水会命中当前选中的敌人。按数字饮用，Q 返回"
                                          : "药水可在战斗中使用",
             false);
      return;
    }
    int total = tab_ ? int(run_.player.relics.size()) : int(run_.player.deck.size());
    int pages = std::max(1, (total + 11) / 12);
    page_num_ = std::clamp(page_num_, 0, pages - 1);
    for (int j = 0; j < 12; ++j) {
      int i = page_num_ * 12 + j;
      if (i >= total) break;
      int x = 12 + (j % 2) * 310, y = 245 - (j / 2) * 35;
      Panel(canvas_, x, y, 305, 32, paper);
      string name, detail;
      if (tab_) {
        auto r = run_.player.relics[i];
        ItemPicture(canvas_, int(r), x + 2, y + 2, 28);
        name = Name(r);
        detail = Description(r);
      } else {
        auto c = run_.player.deck[i];
        CardPicture(canvas_, int(c.kind), x + 2, y + 2, 28, 28);
        name = Name(c);
        detail = string(Name(Grade(c.kind))) + " · " + Description(c);
      }
      T(name, x + 34, y + 22, 11, white);
      Lines(detail, x + 34, y + 9, 268, 9, muted, 1);
    }
    Btn(
        12, 31, 80, 23, "上一页",
        [this] {
          --page_num_;
          Render();
        },
        false, page_num_ > 0);
    T(to_string(page_num_ + 1) + " / " + to_string(pages), 104, 42, 10, muted);
    Btn(
        158, 31, 80, 23, "下一页",
        [this] {
          ++page_num_;
          Render();
        },
        false, page_num_ + 1 < pages);
    Footer("点击返回冒险，继续当前房间", false);
  }
  static BOOL CALLBACK FindGame(HWND hwnd, LPARAM p) {
    wchar_t name[80]{};
    GetClassNameW(hwnd, name, 80);
    if (IsWindowVisible(hwnd) && std::wstring(name) == L"GLFW30") {
      *reinterpret_cast<HWND*>(p) = hwnd;
      return FALSE;
    }
    return TRUE;
  }
  using ViewKey = std::tuple<int, int, int>;
  ViewKey CurrentView() const {
    if ((reward_receipt_ || run_.screen == Screen::Reward) && !menu_ && !inventory_)
      return {int(Screen::Reward), 0, 0};
    if (menu_) return {-1, int(menu_page_), menu_page_ == MenuPage::Settings ? settings_tab_ : 0};
    if (inventory_) return {-2, tab_, 0};
    return {int(run_.screen), run_.stage, run_.screen == Screen::Event ? run_.event_page : 0};
  }
  void Reveal() {
    Shutter(this, true, [this] { UpdateTitle(); });
  }
  void Render() {
    if (PageTurning(this)) return;
    bool combat_reward = painted_ && std::get<0>(*painted_) == int(Screen::Fight) &&
                         run_.screen == Screen::Reward && !menu_ && !inventory_;
    if (!combat_reward && isRunning() && painted_ && *painted_ != CurrentView()) {
      Shutter(this, false, [this] {
        Paint();
        Reveal();
      });
    } else {
      Paint();
      UpdateTitle();
    }
  }
  void Paint() {
    head_labels_.clear();
    head_leaders_ = nullptr;
    hovered_card_ = reward_hover_ = -1;
    hand_faces_.clear();
    reward_faces_.clear();
    opening_cards_ = false;
    pressed_card_ = -1;
    dragging_ = false;
    aim_ = nullptr;
    if (menu_ || inventory_ || run_.screen != Screen::Fight) {
      selected_ = -1;
      deal_count_ = 0;
    }
    painted_ = CurrentView();
    hits_.clear();
    page_->removeAllChildren();
    canvas_ = DrawNode::create();
    page_->addChild(canvas_);
    const bool uses_world = SyncWorld();
    if (!menu_ && !uses_world) {
      bool narrative = !inventory_ && (run_.screen == Screen::Event || run_.screen == Screen::Neow);
      if (narrative) {
        if (run_.screen == Screen::Event)
          EventScene(canvas_, *run_.event, 0, 0, 640, 360);
        else
          AncientScene(canvas_, run_.stage, run_.ancient, 0, 0, 640, 360);
        auto* wash = cocos2d::LayerGradient::create({13, 20, 25, 18}, {10, 18, 23, 216}, {1, 0});
        wash->setContentSize({640, 360});
        page_->addChild(wash);
        canvas_ = DrawNode::create();
        page_->addChild(canvas_);
      } else {
        Landscape(canvas_, Illustration(run_.region), 0, 0, 640, 360);
        canvas_->drawSolidRect({0, 0}, {640, 360}, {.055f, .065f, .085f, .83f});
      }
    }
    if (menu_)
      Menu();
    else if (ending_fight_) {
      CombatTop();
      FightView();
    } else {
      Top();
      if (inventory_)
        Collection();
      else if (reward_receipt_ || run_.screen == Screen::Reward)
        RewardView();
      else if (run_.screen == Screen::Map)
        MapView();
      else if (run_.screen == Screen::Fight)
        FightView();
      else if (run_.screen == Screen::Won || run_.screen == Screen::Lost)
        Finish();
      else
        RoomView();
      if (panel_ != CombatPanel::None) PaintCombatPanel();
    }
  }
  std::optional<Vec2> RouteTestPoint(int column) const {
    if (LocationArt()) return landmarks_->Point(run_.exploration->config(), viewed_site_, column);
    if (InValley(run_)) {
      const auto p = diorama_->ScreenPoint(column);
      return diorama_->PickNode(p) == column ? std::optional<Vec2>(p) : std::nullopt;
    }
    const auto anchor = world_->RoutePoint(column);
    const int origin_x = static_cast<int>(std::lround(anchor.x));
    const int origin_y = static_cast<int>(std::lround(anchor.y));
    vector<Vec2> interior;
    Vec2 sum;
    for (int dy = 12; dy <= 60; dy += 4) {
      for (int dx = -16; dx <= 16; dx += 4) {
        const Vec2 point(static_cast<float>(origin_x + dx), static_cast<float>(origin_y - dy));
        if (world_->PickRoute(point) == column) {
          interior.push_back(point);
          sum += point;
        }
      }
    }
    if (interior.empty()) return std::nullopt;
    const Vec2 center = sum / static_cast<float>(interior.size());
    std::sort(interior.begin(), interior.end(), [center](Vec2 a, Vec2 b) {
      return (a - center).lengthSquared() < (b - center).lengthSquared();
    });
    for (const Vec2 point : interior) {
      bool safe = true;
      for (int dy : {-2, 0, 2})
        for (int dx : {-2, 0, 2})
          if (world_->PickRoute(point + Vec2(static_cast<float>(dx), static_cast<float>(dy))) !=
              column)
            safe = false;
      if (safe) return point;
    }
    return std::nullopt;
  }
  void UpdateTitle() {
    if (!isRunning()) return;
    if (!hwnd_) EnumThreadWindows(GetCurrentThreadId(), FindGame, reinterpret_cast<LPARAM>(&hwnd_));
    if (hwnd_ &&
        std::wstring_view(GetCommandLineW()).find(L"--gui-test") == std::wstring_view::npos) {
      std::wstring title = L"Deck Adventure  |  铁甲战士 · 登塔之旅";
      if (!menu_)
        title += (std::wstring(L" · 第 ") + std::to_wstring(run_.stage) + L" 章") + L" · 第 " +
                 std::to_wstring(Floor(run_)) + L" 层";
      SetWindowTextW(hwnd_, title.c_str());
    } else if (hwnd_) {
      string state = menu_ ? "MENU" : inventory_ ? "DECK" : ScreenCode(run_.screen);
      string title = "Deck Adventure | ACT1 " + state + " | " +
                     (region_ == Region::Grove ? "GROVE" : "DOCKS") + " seed=" + seed_ +
                     " floor=" + to_string(have_run_ ? Floor(run_) : 0) +
                     " hp=" + to_string(have_run_ ? run_.player.hp : 0) +
                     " turn=" + to_string(run_.fight.turn) + " target=" + to_string(target_) +
                     " tick=" + to_string(++tick_);
      if (!menu_ && !inventory_ && Facility()) title += browsing_ ? " browsing=1" : " browsing=0";
      title += " asc=" + to_string(menu_ ? ascension_ : run_.player.ascension);
      if (panel_ != CombatPanel::None) title += " panel=" + to_string(int(panel_));
      if (menu_) title += " page=" + to_string(int(menu_page_));
      if (!menu_ && !inventory_ && (reward_receipt_ || run_.screen == Screen::Reward))
        title += reward_receipt_  ? " reward=done"
                 : opening_cards_ ? " reward=opening"
                 : reward_cards_  ? " reward=cards"
                                  : " reward=list";
      if (!menu_ && !inventory_ && !reward_receipt_ && run_.screen == Screen::Map) {
        title += " page3d=" + to_string(route_page_) + " route=" + to_string(selected_column_);
        if (InValley(run_))
          title += " landmark=" + to_string(run_.exploration->current()) +
                   " ap=" + to_string(run_.exploration->remaining_ap()) +
                   " alert=" + to_string(run_.exploration->overtime_steps());
        if (LocationArt())
          title += string(" view=") + (viewed_site_ < 0 ? "overview" : "near") +
                   " site=" + to_string(viewed_site_);
        for (const int column : visible_columns_) {
          const Vec2 pt = RouteLabelPoint(column);
          title += " e" + to_string(column) + "=" + to_string(static_cast<int>(pt.x)) + "," +
                   to_string(static_cast<int>(pt.y));
          if (const auto road = RouteTestPoint(column))
            title += " r" + to_string(column) + "=" + to_string(static_cast<int>(road->x)) + "," +
                     to_string(static_cast<int>(road->y));
        }
      }
      if (!menu_ && !inventory_ && run_.screen == Screen::Reward && !reward_cards_)
        title += " cardY=" + to_string(reward_card_y_);
      if (piles_.Visible())
        title += string(" pile=") +
                 (piles_.ShowingDeck()   ? "deck"
                  : piles_.ShowingDraw() ? "draw"
                                         : "discard") +
                 " count=" + to_string(piles_.Total());
      if (!menu_ && !inventory_ && run_.screen == Screen::Fight) {
        if (!run_.fight.hand.empty())
          title += " h0=" + to_string(static_cast<int>(std::lround(CardCenter(0).x))) +
                   " spacing=" +
                   to_string(static_cast<int>(std::lround(CardCenter(1).x - CardCenter(0).x)));
        for (int i = 0; i < static_cast<int>(actor_ids_.size()); ++i) {
          if (!run_.fight.foes[i].Alive()) continue;
          const Vec2 p = EnemyCenter(i);
          title += " f" + to_string(i) + "=" + to_string(static_cast<int>(std::lround(p.x))) + "," +
                   to_string(static_cast<int>(std::lround(p.y)));
        }
      }
      if (selected_ >= 0) title += " selected=" + to_string(selected_);
      if (replaying_) title += " replay=" + to_string(replay_pos_) + "/" + to_string(line_.size());
      SetWindowTextA(hwnd_, title.c_str());
    }
  }
  struct HeadLabel {
    cocos2d::Node* node;
    int actor;
    int width;
    int height;
    Vec2 anchor{};
  };
  DrawNode* head_leaders_ = nullptr;
  world::World3D* world_ = nullptr;
  world::DioramaMapScene3D* diorama_ = nullptr;
  hd2d::LandmarkStage* landmarks_ = nullptr;
  int viewed_site_ = -1;
  bool classic_map_ = false;
  vector<HeadLabel> head_labels_;
  vector<std::pair<string, int>> actor_keys_;
  vector<int> actor_ids_;
  int next_enemy_id_ = kFirstEnemy;
  vector<string> log_;
  int log_page_ = 0;
  int route_page_ = 0, selected_column_ = -1;
  vector<int> visible_columns_;
  bool browsing_ = false;
  bool walking_ = false;
  bool reward_boss_ = false;
  PileBrowser piles_;
  CombatPanel panel_ = CombatPanel::None;
  string panel_message_;
  MenuPreferences prefs_;
  MenuPage menu_page_ = MenuPage::Home;
  int home_focus_ = 0, mode_ = 0, settings_tab_ = 0;
  bool deal_after_entry_ = false;
  int selected_ = -1, pointing_at_ = -1, deal_count_ = 0;
  float aim_time_ = 0;
  Vec2 pointer_{};
  DrawNode* aim_ = nullptr;
  int hovered_card_ = -1, pressed_card_ = -1, reward_hover_ = -1;
  bool dragging_ = false, reward_cards_ = false, reward_receipt_ = false;
  bool opening_cards_ = false, ending_fight_ = false, fade_reward_ = false;
  int reward_stage_ = 1, reward_floor_ = 1;
  Region reward_region_ = Region::Grove;
  BattleLoot loot_;
  std::array<bool, 3> collected_{};
  int reward_card_y_ = 0, removed_row_ = -1;
  string reward_result_;
  Vec2 press_{}, cursor_{-100, -100};
  vector<cocos2d::Node*> hand_faces_, reward_faces_;
  std::optional<ViewKey> painted_;
  cocos2d::Node* page_ = nullptr;
  DrawNode* canvas_ = nullptr;
  vector<Hit> hits_;
  Run run_;
  ChapterSave save_;
  ChapterSave::LoadResult slot_state_ = ChapterSave::LoadResult::kMissing;
  std::optional<Run> parked_;
  vector<Input> line_;
  size_t replay_pos_ = 0;
  bool replaying_ = false, autoplay_ = false;
  float elapsed_ = 0;
  int ascension_ = 0;
  Region region_ = Region::Grove;
  bool menu_ = true, editing_ = false, have_run_ = false, inventory_ = false;
  int page_num_ = 0, tab_ = 0, target_ = 0, tick_ = 0;
  string seed_ = "42", old_seed_ = "42", notice_;
  HWND hwnd_ = nullptr;
};
}  // namespace
cocos2d::Scene* NewChapterScene() { return ChapterScene::create(); }
}  // namespace arena
