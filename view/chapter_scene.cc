#include "view/chapter_scene.h"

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
#include "view/menu_preferences.h"
#include "view/page_transition.h"
#include "view/pile_browser.h"
#include "view/ui.h"

namespace arena {
namespace {
using namespace ui;
using namespace act;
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
enum class CombatPanel { None, Pause, Map, Settings, SaveLoad, Abandon };
struct Hit {
  Rect box;
  std::function<void()> fn;
};
class ChapterScene final : public cocos2d::Scene {
 public:
  CREATE_FUNC(ChapterScene);
  bool init() override {
    if (!Scene::init()) return false;
    page_ = cocos2d::Node::create();
    addChild(page_);
    prefs_.Load();
    save_ = ChapterSave(prefs_.slot);
    have_run_ = save_.Load(run_);
    if (have_run_) {
      region_ = run_.origin;
      seed_ = to_string(run_.seed);
    }
    auto* touch = cocos2d::EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (PageTurning(this) || ending_fight_ || reward_flying_) return false;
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
      if (PageTurning(this)) return;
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
        if (Def(run_.fight.hand[selected_].kind).aim == Aim::Enemy ? target >= 0 : pos.y > 155)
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
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    auto* mouse = cocos2d::EventListenerMouse::create();
    mouse->onMouseMove = [this](cocos2d::EventMouse* event) {
      if (PageTurning(this)) return;
      Vec2 pos(event->getCursorX(), event->getCursorY());
      cursor_ = pos;
      if (panel_ != CombatPanel::None) return;
      if (piles_.Visible()) return;
      if (!menu_) {
        if (!inventory_ && run_.screen == Screen::Reward && reward_cards_ && !reward_flying_)
          RewardHover(pos);
        if (!inventory_ && run_.screen == Screen::Fight) {
          if (selected_ >= 0) {
            pointer_ = pos;
            pointing_at_ = EnemyAt(pos);
          } else
            HandPreview(pos);
        }
        if (!reward_receipt_ && !inventory_ && run_.screen == Screen::Shop) ShopPreview(pos);
        if (inventory_ && tab_ <= 1) InventoryPreview(pos);
        return;
      }
      if (menu_page_ == MenuPage::Home) {
        int count = CanContinue() ? 6 : 5;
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
      if (!piles_.Visible() && e->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT && selected_ >= 0 &&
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
    if (piles_.Visible() || panel_ != CombatPanel::None) return;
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
  void Fresh(bool watch = false) {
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
    region_ = StartingRegion(value);
    if (watch && !replaying_) {
      std::ostringstream encoded;
      string result;
      Run verified;
      if (!WriteWinningRun(encoded, value, region_, 32, result, ascension_)) {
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
    replay_pos_ = 0;
    autoplay_ = replaying_;
    elapsed_ = 0;
    run_ = Start(value, ascension_);
    have_run_ = true;
    menu_ = editing_ = inventory_ = false;
    tab_ = page_num_ = 0;
    target_ = 0;
    notice_ = replaying_ || save_.Begin(run_) ? "" : "本局无法写入存档";
    Render();
  }
  void MainMenu() {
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
    EnsureTarget();
    if (run_.screen == Screen::Reward) BeginRewards();
    menu_ = editing_ = false;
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
  void Intel() {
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
    if (reward_flying_ || ending_fight_) return;
    hovered_card_ = -1;
    if (replaying_ && !playback_step) return;
    auto prev = run_.screen;
    int drawn = run_.fight.cards_drawn, turn = run_.fight.turn;
    bool cast = prev == Screen::Fight && a.type == Input::Cast && a.index >= 0 &&
                a.index < int(run_.fight.hand.size());
    int picture = cast ? int(run_.fight.hand[a.index].kind) : 0;
    Vec2 destination(77, 220);
    std::vector<Vec2> impacts;
    if (cast) {
      auto aim = Def(run_.fight.hand[a.index].kind).aim;
      if (aim == Aim::Enemy) destination = EnemyCenter(a.target >= 0 ? a.target : target_);
      if (aim == Aim::All) {
        Vec2 center{};
        for (int i = 0; i < int(run_.fight.foes.size()); ++i)
          if (run_.fight.foes[i].Alive()) {
            impacts.push_back(EnemyCenter(i));
            center += impacts.back();
          }
        if (!impacts.empty()) destination = center * (1.f / impacts.size());
      }
    }
    Vec2 cast_from = cast && a.index < int(hand_faces_.size()) ? hand_faces_[a.index]->getPosition()
                                                               : CardCenter(a.index);
    int old_hp = run_.fight.hp;
    vector<int> damage;
    selected_ = -1;
    if (!Execute(run_, a, &damage)) {
      notice_ =
          prev == Screen::Fight ? "无法打出这张牌，请查看费用、目标或回合限制" : "当前无法选择此项";
    } else {
      if (prev == Screen::Fight) {
        for (int i = 0; i < int(damage.size()); ++i)
          if (damage[i] >= 0) motion::DamageNumber(this, EnemyCenter(i) + Vec2(0, 12), damage[i]);
        if (old_hp > run_.fight.hp) motion::DamageNumber(this, {77, 228}, old_hp - run_.fight.hp);
      }
      if (run_.screen == Screen::Reward && prev != Screen::Reward) BeginRewards();
      if (cast)
        motion::Cast(this, picture, cast_from, destination, impacts,
                     a.index < int(hand_faces_.size()) ? hand_faces_[a.index] : nullptr,
                     run_.fight.last_play_discarded ? Vec2(602, 135) : Vec2(245, 212));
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
    }
    if (prev == Screen::Fight && run_.screen == Screen::Reward) {
      if (aim_) {
        aim_->removeFromParent();
        aim_ = nullptr;
      }
      ending_fight_ = true;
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
  void Hint() { Do(Recommend(run_)); }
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
    if (menu_ || inventory_) return;
    int n = d == 0 ? 9 : d - 1;
    if (run_.screen == Screen::Fight && n < int(run_.fight.hand.size()))
      Do({Input::Cast, n, target_});
    else if (run_.screen == Screen::Map) {
      auto v = Reachable(run_);
      if (n < int(v.size())) Do({Input::Route, v[n]});
    } else if (n < 6) {
      int pos = page_num_ * 6 + n;
      if (pos < int(Choices(run_).size())) Do({Input::Option, pos});
    }
  }
  void Key(K k) {
    if (piles_.Visible()) {
      piles_.Key(k);
      UpdateTitle();
      return;
    }
    if (PageTurning(this) || ending_fight_ || reward_flying_) return;
    if (panel_ != CombatPanel::None) {
      if (k == K::KEY_ESCAPE || (panel_ == CombatPanel::Map && k == K::KEY_M))
        ShowPanel(panel_ == CombatPanel::Pause || panel_ == CombatPanel::Map ? CombatPanel::None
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
      Box(canvas_, x + 2, y - 1, w - 4, h + 1, 0x102126);
      Box(canvas_, x + 2, y, w - 4, h, rim);
      Box(canvas_, x, y + 2, w, h - 4, rim);
      Box(canvas_, x + 1, y + 2, w - 2, h - 5, fill);
      T(name, 320, y + h / 2, 14, enabled ? white : muted, Align::kCenter);
      if (enabled) ClickBox(x, y, w, h, std::move(fn));
    };
    if (panel_ == CombatPanel::Map) {
      MapView(true);
      Btn(513, 329, 115, 24, "返回战斗  M", [this] { ShowPanel(CombatPanel::None); });
    } else if (panel_ == CombatPanel::Settings) {
      Settings();
      Btn(15, 14, 88, 25, "返回暂停", [this] { ShowPanel(CombatPanel::Pause); });
    } else if (panel_ == CombatPanel::Pause) {
      DisplayText("已暂停", 320, 295, 26, gold);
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
    Box(canvas_, 0, 325, 640, 35, 0x2d444b);
    Box(canvas_, 0, 325, 640, 2, 0x152a31);
    Panel(canvas_, 5, 328, 29, 29, 0x192c33, 0x758081);
    HeroArt(canvas_, 19, 330, 25, 24);
    T("铁甲战士", 39, 348, 11, white);
    T("进阶 " + to_string(run_.player.ascension), 39, 334, 9, gold);
    CombatIcon(canvas_, HudIcon::Heart, 99, 334, 0xf26c6b, 0x963d43);
    T(to_string(run_.fight.hp) + "/" + to_string(run_.fight.max_hp), 119, 342, 13, white);
    CombatIcon(canvas_, HudIcon::Coin, 176, 334, 0xecc66c, 0x96713f);
    T(to_string(run_.player.gold), 196, 342, 12, gold);
    int slots = run_.player.PotionSlots();
    Panel(canvas_, 243, 330, 5 + 22 * slots, 25, 0x162a31, 0x51666a);
    for (int i = 0; i < slots; ++i) {
      int x = 247 + i * 22;
      if (i < int(run_.fight.potions.size()))
        ItemPicture(canvas_, int(Relic::Count) + int(run_.fight.potions[i]), x, 332, 21);
      else
        CombatIcon(canvas_, HudIcon::Bottle, x + 2, 334, 0x36474b, 0x58686a);
    }
    ClickBox(243, 330, 5 + 22 * slots, 25, [this] { OpenCollection(2); });
    T(string(Name(run_.region)) + " · 第 " + to_string(Floor(run_)) + " 层", 326, 348, 10, white);
    T(run_.encounter->name, 326, 334, 9, muted);
    auto tool = [&](int x, HudIcon icon, unsigned tint, const string& label,
                    std::function<void()> fn) {
      CombatIcon(canvas_, icon, x + 10, 341, tint, 0x77716a);
      T(label, x + 18, 333, 9, white, Align::kCenter);
      ClickBox(x, 326, 37, 33, std::move(fn));
    };
    tool(508, HudIcon::Map, 0xe3c897, "地图", [this] { ShowPanel(CombatPanel::Map); });
    tool(550, HudIcon::Deck, 0xf1debd, "卡组 " + to_string(run_.player.deck.size()),
         [this] { Inventory(); });
    tool(594, HudIcon::Gear, 0xbfcac5, "设置", [this] { ShowPanel(CombatPanel::Pause); });
  }
  void OpenCollection(int tab) {
    inventory_ = true;
    tab_ = tab;
    page_num_ = 0;
    Render();
  }
  void Top() {
    if (run_.screen == Screen::Fight && !inventory_) {
      CombatTop();
      return;
    }
    Box(canvas_, 0, 325, 640, 35, 0x28252a);
    Box(canvas_, 0, 326, 640, 1, 0xb18f59);
    Box(canvas_, 0, 325, 640, 1, edge);
    T(("第 " + to_string(reward_receipt_ ? reward_stage_ : run_.stage) + " 章 / ") +
          Name(reward_receipt_ ? reward_region_ : run_.region),
      12, 344, 16, gold);
    T("第 " + to_string(reward_receipt_ ? reward_floor_ : Floor(run_)) + " 层", 132, 342, 11,
      muted);
    Box(canvas_, 200, 343, 4, 4, 0xdd8a78);
    Box(canvas_, 205, 343, 4, 4, 0xdd8a78);
    Box(canvas_, 201, 340, 7, 4, 0xc57569);
    Box(canvas_, 203, 338, 3, 3, 0xb8665d);
    Box(canvas_, 317, 339, 8, 7, 0xb8914d);
    Box(canvas_, 319, 340, 4, 7, 0xf0c477);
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
    Box(canvas_, x + 2, y - 2, w - 4, h, 0x101619);
    Box(canvas_, x + 2, y, w - 4, h, rim);
    Box(canvas_, x, y + 2, w, h - 4, rim);
    Box(canvas_, x + 2, y + 1, w - 4, h - 2, fill);
    Box(canvas_, x + 1, y + 3, w - 2, h - 6, fill);
    if (primary) {
      Box(canvas_, x + 5, y + h - 4, w - 10, 1, 0xb96844);
      Box(canvas_, x + 5, y + 3, w - 10, 1, 0x643028);
      for (int end : {x + 10, x + w - 12}) Box(canvas_, end, y + h / 2 - 1, 2, 2, 0xe6b67b);
    } else if (selected) {
      Box(canvas_, x + 4, y + 4, 2, h - 8, 0xd8a965);
    }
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
    if (mode_ == 0 && CanContinue())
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
    if (auto* art = cocos2d::Sprite::create(
            menu_page_ == MenuPage::Prepare ? "adventure/ironclad-select.png" : "menu/spire.png")) {
      art->getTexture()->setAliasTexParameters();
      auto size = art->getContentSize();
      art->setScale(std::max(640.f / size.width, 360.f / size.height));
      art->setFlippedX(menu_page_ != MenuPage::Prepare);
      art->setPosition(320, 180);
      page_->addChild(art, -1);
    } else
      ChapterLandscape(canvas_, 0, 0, 640, 360, region_);
    if (menu_page_ == MenuPage::Prepare) return;
    const bool home = menu_page_ == MenuPage::Home;
    for (int y = 0; y < 360; y += 4) {
      float opacity = home ? .13f + .54f * (360 - y) / 360.f : .84f;
      canvas_->drawSolidRect({0.f, float(y)}, {640.f, float(y + 4)},
                             {.035f, .065f, .095f, opacity});
    }
  }
  void DisplayText(const string& name, int x, int y, int size, unsigned color) {
    Text(page_, name, x + 1, y - 2, size, 0x11151d, Align::kCenter, "SimSun");
    Text(page_, name, x, y, size, color, Align::kCenter, "SimSun");
  }
  int HomeY(int i) const { return (CanContinue() ? 146 : 129) - i * 21; }
  void Home() {
    Panel(canvas_, 13, 322, 25, 26, 0x753b36, 0xc99560);
    RoomIcon(canvas_, Room::Battle, 25, 335, 2, 0xffdc93);
    T("存档 " + to_string(prefs_.slot), 43, 340, 13, gold);
    T("切换存档", 43, 327, 9, blue);
    ClickBox(10, 319, 104, 33, [this] { Go(MenuPage::Profiles); });
    DisplayText("登塔", 264, 238, 51, 0xffce67);
    DisplayText("之旅", 369, 238, 47, 0x94dfd7);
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
        Box(canvas_, 272, y - 1, 3, 3, 0xffdb89);
        Box(canvas_, 365, y - 1, 3, 3, 0xffdb89);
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
    have_run_ = save_.Load(run_);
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
      bool found = slot.Load(progress);
      int y = 230 - (i - 1) * 57;
      string detail =
          found ? string(Name(progress.region)) + " · 第 " + to_string(Floor(progress)) + " 层"
                : "空存档";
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
      T("第 " + to_string(i + 1) + " 章 · " + Name(chapters[i]), x + 74, 105, 13, white,
        Align::kCenter);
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
    Backdrop();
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
        if (!quit) T("新冒险会替换此存档的当前进度。", 320, 183, 14, white, Align::kCenter);
        MenuButton(190, 113, 120, 36, "返回", [this] { Back(); });
        MenuButton(
            330, 113, 120, 36, quit ? "退出" : "开始新冒险",
            [this, quit] {
              if (quit)
                cocos2d::Director::getInstance()->end();
              else
                Fresh();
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
    const auto parchment = 0xf3ddad;
    canvas_->drawSolidRect({0, 0}, {640, 49}, {.035f, .045f, .05f, .80f});
    canvas_->drawSolidRect({28, 135}, {286, 297}, {.035f, .055f, .055f, .84f});
    Box(canvas_, 29, 295, 253, 1, 0x8f7653);
    Box(canvas_, 40, 282, 3, 7, 0xc36a48);
    T("选择角色", 49, 285, 10, 0xbbaa8a);
    Text(page_, "铁甲战士", 40, 259, 30, parchment, Align::kLeft, "SimSun");
    T("生命   80 / 80", 42, 231, 12, 0xf0a090);
    T("金币   99", 156, 231, 12, gold);
    T("以重剑破甲，以鲜血换取力量。", 42, 207, 12, white);
    Box(canvas_, 42, 192, 228, 1, 0x655645);
    ItemPicture(canvas_, int(Relic::Blood), 41, 149, 35);
    T("燃烧之血", 86, 177, 13, gold);
    T("每场战斗结束，回复 6 点生命。", 86, 156, 10, white);

    canvas_->drawSolidRect({29, 64}, {286, 129}, {.075f, .061f, .067f, .93f});
    MenuButton(36, 94, 29, 25, "<", [this] { ChangeAscension(-1); }, false, ascension_ > 0);
    MenuButton(
        248, 94, 29, 25, ">", [this] { ChangeAscension(1); }, false, ascension_ < kMaxAscension);
    T("进阶 " + to_string(ascension_) + "  ·  " + AscensionName(ascension_), 157, 107, 13,
      locked ? muted : gold, Align::kCenter);
    T(AscensionRule(ascension_), 157, 81, 10, white, Align::kCenter);
    if (locked)
      T("通关进阶 " + to_string(ascension_ - 1) + " 后解锁", 512, 59, 10, parchment,
        Align::kCenter);

    T("种子", 30, 330, 10, muted);
    MenuButton(
        60, 319, 148, 23, editing_ ? seed_ + " |" : seed_,
        [this] {
          if (!editing_) {
            old_seed_ = seed_;
            seed_.clear();
            editing_ = true;
            Render();
          }
        },
        editing_);
    MenuButton(215, 319, 52, 23, "随机", [this] { Reroll(); });

    Panel(canvas_, 297, 6, 45, 49, 0x422a27, 0xdfb776);
    if (auto* icon = cocos2d::Sprite::create("adventure/ironclad-select.png",
                                             cocos2d::Rect(595, 8, 160, 177))) {
      icon->getTexture()->setAliasTexParameters();
      icon->setPosition(319.5f, 30.5f);
      icon->setScale(.25f);
      page_->addChild(icon);
    }
    MenuButton(
        480, 10, 139, 32,
        locked       ? "尚未解锁"
        : mode_ == 1 ? "观看胜线"
                     : "启程   →",
        [this] { StartPrepared(); }, false, !locked, true);
    if (!notice_.empty()) Lines(notice_, 301, 76, 300, 10, red, 2);
  }
  static int MapX(int c) { return 225 + c * 61; }
  static int MapY(int r) { return 43 + r * 16; }
  void MapView(bool preview = false) {
    T(preview ? "本章地图" : "选择路线", 12, 301, 20);
    T("种子 " + to_string(run_.seed) + "  ·  进阶 " + to_string(run_.player.ascension), 13, 278, 10,
      muted);
    Panel(canvas_, 12, 169, 179, 94, paper);
    Landscape(canvas_, Illustration(run_.region), 14, 200, 175, 61);
    EnemyArt(canvas_, Species(run_.boss->formation.front().front()), 103, 199, 78, 63);
    if (!preview) ClickBox(12, 169, 179, 94, [this] { Intel(); });
    T(preview ? "首领" : "首领  I", 21, 184, 10, muted);
    T(run_.boss->name, 61, 184, 12, gold);
    for (int i = 0; i < 6; ++i) {
      auto room = Room(i);
      int col = i % 2, row = i / 2;
      RoomIcon(canvas_, room, 22 + col * 85, 149 - 18 * row, 1, Tint(room));
      T(Name(room), 34 + col * 85, 149 - 18 * row, 10, muted);
    }
    T(preview ? "当前位置 · 第 " + to_string(Floor(run_)) + " 层" : "亮金节点可以前往", 13, 83, 11,
      gold);
    Lines(preview ? run_.encounter->name : run_.last, 13, 62, 171, 10, muted, 2);
    Vellum(canvas_, 200, 30, 429, 283);
    T(string(Name(run_.region)) + "地图", 213, 303, 10, 0x654a35);
    T("登塔  ↑", 616, 303, 9, 0x654a35, Align::kRight);
    auto line = [&](int x, int y, int xx, int yy, unsigned col, float w) {
      auto color = Ink(col);
      const cocos2d::Color4F pigment(color.r / 255.f, color.g / 255.f, color.b / 255.f, 1);
      Vec2 start{float(x), float(y)};
      Vec2 delta(float(xx - x), float(yy - y));
      int strokes = std::max(3, int(delta.length() / 7));
      for (int k = 0; k < strokes; ++k)
        canvas_->drawSegment(start + delta * (float(k) / strokes),
                             start + delta * ((k + .58f) / strokes), w, pigment);
    };
    for (int r = 0; r < Rows(run_.region); ++r)
      for (int c = 0; c < kColumns; ++c)
        if (run_.map[r][c].exists) {
          const auto& node = run_.map[r][c];
          for (int to : node.next) {
            bool visited =
                r + 1 < int(run_.path.size()) && run_.path[r] == c && run_.path[r + 1] == to;
            bool ready = r == run_.row && c == run_.col;
            line(MapX(c), MapY(r), MapX(to), MapY(r + 1),
                 visited ? 0x614735
                 : ready ? 0x91492c
                         : 0x948266,
                 visited || ready ? 1.2f : 0.65f);
          }
          if (r == Rows(run_.region) - 1)
            line(MapX(c), MapY(r), MapX(3), MapY(Rows(run_.region)),
                 r == run_.row && c == run_.col ? 0x91492c : 0x948266, 0.8f);
        }
    auto next = Reachable(run_);
    if (run_.second_boss)
      line(MapX(3), MapY(Rows(run_.region)), MapX(3), MapY(Rows(run_.region) + 1), 0x91492c, 1);
    for (int r = 0; r <= Rows(run_.region) + (run_.second_boss != nullptr); ++r)
      for (int c = 0; c < kColumns; ++c) {
        if (r >= Rows(run_.region) ? c != 3 : !run_.map[r][c].exists) continue;
        auto room = r >= Rows(run_.region) ? Room::Boss : run_.map[r][c].room;
        bool current = r == run_.row && c == run_.col,
             visited = r < int(run_.path.size()) && run_.path[r] == c;
        auto it = std::find(next.begin(), next.end(), c);
        bool ready = r == run_.row + 1 && it != next.end();
        int x = MapX(c), y = MapY(r);
        if (ready || current || visited || room == Room::Boss) {
          auto rim = current ? 0x336a65u : ready ? 0x8d4527u : 0x806544u;
          auto ink = Ink(rim);
          canvas_->drawSolidCircle({float(x), float(y)}, 7.6f, 0, 12,
                                   {ink.r / 255.f, ink.g / 255.f, ink.b / 255.f, 1});
          auto inside = Ink(ready ? 0xffdb86 : current ? 0x98c9b5 : 0xcdb487);
          canvas_->drawSolidCircle({float(x), float(y)}, 5.9f, 0, 12,
                                   {inside.r / 255.f, inside.g / 255.f, inside.b / 255.f, 1});
        }
        RoomIcon(canvas_, room, x, y, 1, ready ? 0x62331f : 0x483a30);
        if (ready && !preview) {
          T(to_string(it - next.begin() + 1), x + 10, y, 9, 0x75371e);
          ClickBox(x - 15, y - 8, 36, 16, [this, c] { Do({Input::Route, c}); });
        }
      }
    T("首领", MapX(3) + 14, MapY(Rows(run_.region)), 9, 0x483325);
    if (run_.second_boss) T("最终首领", MapX(3) + 14, MapY(Rows(run_.region) + 1), 9, 0x75371e);
    if (!preview) Footer("点击下一层的亮金节点，或按节点旁的数字");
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
    Panel(paint, x + 3, y + h - titleHeight, 16, titleHeight, 0x733f3c, rim);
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
    loot_ = run_.loot;
    collected_.fill(false);
  }
  void OpenRewardCards(bool open) {
    if (replaying_ || reward_flying_) return;
    reward_cards_ = open;
    Paint();
    UpdateTitle();
  }
  void LeaveRewards() {
    if (replaying_ || reward_flying_) return;
    if (reward_receipt_) {
      reward_receipt_ = false;
      Render();
    } else {
      Do({Input::Option, int(run_.offer.size())});
    }
  }
  void TakeReward(int index) {
    if (replaying_ || reward_flying_ || reward_receipt_ || opening_cards_) return;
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
    if (!take || index >= int(reward_faces_.size())) {
      Paint();
      UpdateTitle();
      return;
    }
    reward_flying_ = true;
    for (int i = 0; i < int(reward_faces_.size()); ++i) {
      auto* face = reward_faces_[i];
      face->stopAllActions();
      if (i != index) {
        face->runAction(cocos2d::Spawn::create(cocos2d::ScaleTo::create(.18f, .81f),
                                               cocos2d::FadeOut::create(.18f), nullptr));
        continue;
      }
      face->setLocalZOrder(25);
      auto start = face->getPosition();
      cocos2d::ccBezierConfig arc{{start.x, start.y + 64}, {414, 339}, {478, 342}};
      face->runAction(cocos2d::Sequence::create(
          cocos2d::Spawn::create(
              cocos2d::EaseSineInOut::create(cocos2d::BezierTo::create(.36f, arc)),
              cocos2d::ScaleTo::create(.36f, .08f), cocos2d::RotateTo::create(.36f, 14), nullptr),
          cocos2d::CallFunc::create([this] {
            reward_flying_ = false;
            Paint();
            motion::Impact(this, {478, 342});
            UpdateTitle();
          }),
          nullptr));
    }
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
    if (row == 1) return int(loot_.relic);
    return int(Relic::Count) + int(loot_.potion);
  }
  void LootIcon(DrawNode* pen, int row, int x, int y) {
    if (row != 0) {
      ItemPicture(pen, LootPicture(row), x - 7, y - 7, 15);
      return;
    }
    for (int dx : {-2, 2}) {
      Vec2 center(float(x + dx), float(y + dx / 2));
      pen->drawSolidCircle(center, 4.5f, 0, 8, {.73f, .49f, .18f, 1});
      pen->drawCircle(center, 3.2f, 0, 8, false, {1, .83f, .41f, 1});
    }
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
    Landscape(canvas_, Illustration(reward_region_), 0, 26, 640, 299);
    HeroArt(canvas_, 77, 181, 105, 100);
    auto* shade = cocos2d::LayerColor::create({7, 9, 13, 212}, 640, 299);
    shade->setPosition(0, 26);
    page_->addChild(shade);
    if (fade_reward_) {
      shade->setOpacity(0);
      shade->runAction(cocos2d::FadeTo::create(.22f, 212));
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

    DisplayText(title, 122, 301, title.size() > 26 ? 15 : 20, gold);
    T(select ? "你的牌组" : run_.screen == Screen::Shop ? "货架" : "可选行动", 247, 300, 14, white);
    Illustration picture = Illustration::Shrine;
    switch (run_.screen) {
      case Screen::Neow:
        picture = Illustration::Ancient;
        break;
      case Screen::Shop:
        picture = Illustration::Merchant;
        break;
      case Screen::Rest:
        picture = Illustration::Camp;
        break;
      case Screen::Treasure:
        picture = Illustration::Chest;
        break;
      case Screen::SelectCard:
        picture = Illustration::Reward;
        break;
      default:
        break;
    }
    Panel(canvas_, 12, 116, 218, 158, 0x241f22, 0xaa8458);
    if (run_.screen == Screen::Event)
      EventScene(canvas_, *run_.event, 15, 119, 212, 152);
    else if (run_.screen == Screen::Neow)
      AncientScene(canvas_, run_.stage, run_.ancient, 15, 119, 212, 152);
    else
      Landscape(canvas_, picture, 15, 119, 212, 152);
    Box(canvas_, 14, 111, 211, 1, 0x745d44);
    Lines(story, 14, 98, 211, 11, muted, 4);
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
    int count = int(run_.fight.hand.size());
    float spacing = std::min(87.f, 394.f / std::max(1, count - 1));
    return {267.f + (index - (count - 1) * .5f) * spacing, 98.f};
  }
  Vec2 EnemyCenter(int i) const {
    int n = int(run_.fight.foes.size());
    if (!n) return {500, 225};
    int width = std::min(175, 474 / n);
    return {float(620 - n * width + std::clamp(i, 0, n - 1) * width + width / 2), 226};
  }
  Rect EnemyBounds(int i) const {
    int count = int(run_.fight.foes.size());
    int size = count == 1 && run_.encounter->rank == Rank::Boss ? 100 : count <= 2 ? 82 : 70;
    int width = std::min(size, std::min(175, 474 / count) - 8);
    return {EnemyCenter(i).x - width * .5f, 184.f, float(width), float(size)};
  }
  int EnemyAt(Vec2 pos) const {
    for (int i = 0; i < int(run_.fight.foes.size()); ++i)
      if (run_.fight.foes[i].Alive() && !run_.fight.foes[i].bursting &&
          EnemyBounds(i).containsPoint(pos))
        return i;
    return -1;
  }
  void ApplyFocus(int index) {
    int focus = index;
    for (int j = 0; j < int(hand_faces_.size()); ++j)
      motion::Fan(hand_faces_[j], CardCenter(j), j, int(hand_faces_.size()), focus, true);
  }
  int HandAt(Vec2 pos) const {
    if (pos.x >= 523 && pos.y >= 122 && pos.y <= 147) return -1;
    int best = -1;
    float distance = 51.f;
    if (pos.y >= 28 && pos.y <= 158)
      for (int j = 0; j < int(hand_faces_.size()); ++j) {
        float dx = std::abs(pos.x - CardCenter(j).x);
        if (dx < distance) {
          distance = dx;
          best = j;
        }
      }
    if (best < 0 && hovered_card_ >= 0 && hovered_card_ < int(hand_faces_.size()) &&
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
    Landscape(canvas_, Illustration(run_.region), 0, 26, 640, 299);
    canvas_->drawSolidRect({0, 293}, {640, 325}, {.05f, .065f, .08f, .76f});
    canvas_->drawSolidRect({0, 26}, {640, 168}, {.05f, .065f, .08f, .65f});
    int relics = int(run_.player.relics.size());
    int spacing = std::min(26, 346 / std::max(1, relics));
    for (int i = 0; i < relics; ++i)
      ItemPicture(canvas_, int(run_.player.relics[i]), 7 + spacing * i, 297, std::min(24, spacing));
    if (relics) ClickBox(6, 294, spacing * relics, 30, [this] { OpenCollection(1); });
    T("回合 " + to_string(f.turn), 364, 306, 11, white);
    int total = 0;
    for (const auto& e : f.foes) total += Threat(f, e);
    T("敌方预计攻击 " + to_string(total), 421, 305, 10, red);
    Btn(548, 295, 79, 20, "敌情  I", [this] { Intel(); });
    HeroArt(canvas_, 77, 181, 105, 100);
    HealthBar(page_, canvas_, 77, 168, 96, f.hp, f.max_hp);
    Panel(canvas_, 16, 270, 104, 19, dark, edge);
    T("铁甲战士  盾 " + to_string(f.block), 23, 280, 10, blue);
    const int count = int(f.foes.size()), width = std::min(175, 474 / count);
    const int start = 620 - count * width;
    for (int i = 0; i < count; ++i) {
      const auto& e = f.foes[i];
      int x = start + width * i, center = x + width / 2;
      if (!e.Alive()) {
        T("已击败", center, 208, 11, muted, Align::kCenter);
        continue;
      }
      const bool boss = run_.encounter->rank == Rank::Boss;
      int size = count == 1 && boss ? 100 : count <= 2 ? 82 : 70;
      EnemyArt(canvas_, *e.model, center, 184, width - 8, size);
      const bool attacking = Threat(f, e) > 0;
      Panel(canvas_, x + 3, 268, width - 6, 20, attacking ? 0x492d30 : 0x24393d,
            i == target_ ? gold : edge);
      T(IntentText(f, e), center, 278, count > 2 ? 9 : 10, attacking ? 0xffbd99 : blue,
        Align::kCenter);
      Panel(canvas_, x + 3, 170, width - 6, 19, dark, i == target_ ? gold : edge);
      T(e.model->name + " " + to_string(e.hp) + "/" + to_string(e.max_hp), center, 182,
        count > 2 ? 9 : 10, white, Align::kCenter);
      Meter(canvas_, x + 9, 171, width - 18, e.hp, e.max_hp, i == target_ ? 0xda856b : 0xaa7265);
      auto hit = EnemyBounds(i);
      ClickBox(int(hit.getMinX()), int(hit.getMinY()), int(hit.size.width), int(hit.size.height),
               [this, i] {
                 if (replaying_ || run_.fight.foes[i].bursting) return;
                 target_ = i;
                 if (selected_ >= 0) {
                   Do({Input::Cast, selected_, i});
                   return;
                 }
                 motion::Impact(this, EnemyCenter(i));
                 notice_.clear();
                 Render();
               });
    }
    string stats = "能量 " + to_string(f.energy) + "   ·   弃 " + to_string(f.discard.size());
    if (f.strength) stats += "   力量 " + to_string(f.strength);
    if (f.weak) stats += "   虚弱 " + to_string(f.weak);
    if (f.vulnerable) stats += "   易伤 " + to_string(f.vulnerable);
    if (f.frail) stats += "   脆弱 " + to_string(f.frail);
    if (f.sand) stats += "   沙坑 " + to_string(f.sand);
    if (f.ringing) stats += "   限 1 张";
    if (f.tangled) stats += "   缠绕";
    if (f.smoggy) stats += "   限 1 技能";
    if (prefs_.hand_count) stats += "   手牌 " + to_string(f.hand.size());
    T(stats, 13, 159, 10, blue);
    if (target_ >= 0 && target_ < count) {
      auto status = EnemyStatus(f.foes[target_]);
      T(status.empty() ? "" : status, 626, 159, 9, gold, Align::kRight);
    }
    Btn(523, 122, 54, 24, "抽牌堆 " + to_string(f.draw.size()), [this] { OpenPile(Pile::Draw); });
    Btn(579, 122, 55, 24, "弃牌堆 " + to_string(f.discard.size()), [this] { OpenPile(Pile::Discard); });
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
      hand_faces_.push_back(face);
      motion::Fan(face, CardCenter(i), j, n, selected_, false);
      if (deal_count_ && i >= int(f.hand.size()) - deal_count_)
        motion::Deal(face, {549, 135}, i - std::max(0, int(f.hand.size()) - deal_count_),
                     deal_after_entry_ ? .15f : 0.f);
    }
    deal_count_ = 0;
    if (selected_ >= 0) {
      aim_ = DrawNode::create();
      page_->addChild(aim_, 22);
      PaintAim();
    }
    Btn(527, 83, 100, 36, "结束回合", [this] { Do({Input::EndTurn}); }, true);
    if (count > 1) Btn(527, 51, 100, 24, "切换目标 Tab", [this] { CycleTarget(); });
    Footer(selected_ >= 0 ? "点击敌人出牌 · 右键或 Esc 取消 · Tab 切换目标，Enter 确认"
                          : f.last + "   ·   拖向敌人或点牌后点目标");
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
    if (tab_ == 3) {
      const bool fighting = run_.screen == Screen::Fight;
      const auto& model = fighting ? *run_.fight.foes[target_].model
                                   : Species(run_.boss->formation.front().front());
      Panel(canvas_, 14, 85, 214, 176, paper);
      Landscape(canvas_, Illustration(run_.region), 16, 87, 210, 172);
      EnemyArt(canvas_, model, 120, 90, 175, 156);
      T(model.name, 247, 243, 20, gold);
      string hint = MonsterTip(model.id);
      if (hint.empty())
        hint =
            "敌人头顶显示下一次行动。攻击意图中的乘号表示连续攻击次数。格挡会在新回合开始时清空。";
      Lines(hint, 247, 203, 367, 13, white, 5);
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
    if (!menu_) {
      Landscape(canvas_, Illustration(run_.region), 0, 0, 640, 360);
      canvas_->drawSolidRect({0, 0}, {640, 360}, {.055f, .065f, .085f, .90f});
    }
    if (menu_)
      Menu();
    else {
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
      title += " asc=" + to_string(menu_ ? ascension_ : run_.player.ascension);
      if (panel_ != CombatPanel::None) title += " panel=" + to_string(int(panel_));
      if (menu_) title += " page=" + to_string(int(menu_page_));
      if (!menu_ && !inventory_ && (reward_receipt_ || run_.screen == Screen::Reward))
        title += reward_receipt_  ? " reward=done"
                 : opening_cards_ ? " reward=opening"
                 : reward_cards_  ? " reward=cards"
                                  : " reward=list";
      if (!menu_ && !inventory_ && run_.screen == Screen::Reward && !reward_cards_)
        title += " cardY=" + to_string(reward_card_y_);
      if (piles_.Visible())
        title += string(" pile=") +
                 (piles_.ShowingDeck()   ? "deck"
                  : piles_.ShowingDraw() ? "draw"
                                         : "discard") +
                 " count=" + to_string(piles_.Total());
      if (selected_ >= 0) title += " selected=" + to_string(selected_);
      if (replaying_) title += " replay=" + to_string(replay_pos_) + "/" + to_string(line_.size());
      SetWindowTextA(hwnd_, title.c_str());
    }
  }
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
  bool dragging_ = false, reward_cards_ = false, reward_receipt_ = false, reward_flying_ = false;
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
