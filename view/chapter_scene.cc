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
#include "view/battle_scene.h"
#include "view/chapter_art.h"
#include "view/chapter_save.h"
#include "view/menu_preferences.h"
#include "view/page_transition.h"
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
vector<string> Wrapped(const string& text, int limit, int size) {
  vector<string> out;
  string line;
  int width = 0;
  for (size_t i = 0; i < text.size();) {
    unsigned char ch = text[i];
    int len = ch < 128 ? 1 : ch < 224 ? 2 : ch < 240 ? 3 : 4;
    int advance = ch < 128 ? (size + 1) / 2 + 1 : size + 1;
    if (!line.empty() && (width + advance > limit || ch == '\n')) {
      out.push_back(line);
      line.clear();
      width = 0;
    }
    if (ch != '\n') {
      line.append(text, i, len);
      width += advance;
    }
    i += len;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}
unsigned Tint(Room room) {
  static const unsigned palette[]{0xd5a389, 0xadcabb, 0xe59a79, 0xdcb277,
                                  0xead498, 0xa8c7c8, 0xf4ca83};
  return palette[int(room)];
}
enum class MenuPage { Home, Modes, Prepare, Settings, Timeline, Profiles, Quit, Replace };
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
    touch->onTouchBegan = [this](cocos2d::Touch*, cocos2d::Event*) { return !PageTurning(this); };
    touch->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (PageTurning(this)) return;
      auto pos = t->getLocation();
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
      if (!menu_ || PageTurning(this)) return;
      Vec2 pos(event->getCursorX(), event->getCursorY());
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
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* keys = cocos2d::EventListenerKeyboard::create();
    keys->onKeyReleased = [this](K k, cocos2d::Event*) { Key(k); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
    Render();
    scheduleUpdate();
    return true;
  }
  void update(float dt) override {
    if (PageTurning(this) || !replaying_ || !autoplay_ || inventory_ || replay_pos_ >= line_.size())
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
    if (watch && !replaying_) {
      std::ostringstream encoded;
      string result;
      Run verified;
      if (!WriteWinningRun(encoded, value, region_, 32, result)) {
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
    run_ = Start(value, region_);
    have_run_ = true;
    menu_ = editing_ = inventory_ = false;
    tab_ = page_num_ = 0;
    target_ = 0;
    notice_ = replaying_ || save_.Begin(run_) ? "" : "本局无法写入存档";
    Render();
  }
  void MainMenu() {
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
    inventory_ = !inventory_;
    tab_ = page_num_ = 0;
    Render();
  }
  void Do(Input a, bool playback_step = false) {
    if (replaying_ && !playback_step) return;
    auto prev = run_.screen;
    if (!Execute(run_, a)) {
      notice_ =
          prev == Screen::Fight ? "无法打出这张牌，请查看费用、目标或回合限制" : "当前无法选择此项";
    } else {
      notice_ = replaying_ || save_.Record(a, run_) ? "" : "本局无法写入存档";
      if (prev != run_.screen || a.type == Input::Option) {
        page_num_ = 0;
        hand_page_ = 0;
      }
      if (run_.screen == Screen::Fight) {
        if (prev != Screen::Fight) target_ = 0;
        EnsureTarget();
        const auto& f = run_.fight;
        if (hand_page_ * 5 >= int(f.hand.size())) hand_page_ = 0;
      }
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
    if (PageTurning(this)) return;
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
        region_ = region_ == Region::Grove ? Region::Docks : Region::Grove;
        Render();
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
      MainMenu();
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
  void Top() {
    Box(canvas_, 0, 325, 640, 35, 0x20292c);
    Box(canvas_, 0, 325, 640, 1, edge);
    T(("第 " + to_string(run_.stage) + " 章 / ") + Name(run_.region), 12, 344, 16, gold);
    T("第 " + to_string(Floor(run_)) + " 层", 132, 342, 11, muted);
    T("生命 " + to_string(run_.player.hp) + " / " + to_string(run_.player.max_hp), 206, 342, 12,
      red);
    T("金币 " + to_string(run_.player.gold), 328, 342, 12, gold);
    Btn(429, 331, 102, 23, "行囊  D", [this] { Inventory(); });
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
    if (i == 2)
      Training();
    else
      Go(MenuPage::Prepare);
  }
  void StartPrepared() {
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
    notice_ = "未能打开游戏百科，请检查游戏目录中的 wiki.html";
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
      ChapterLandscape(canvas_, x + 9, 145, 138, 72,
                       i == 0   ? region_
                       : i == 1 ? Region::Glory
                                : Region::Docks);
      if (i == 0)
        IroncladArt(canvas_, x + 80, 150, 3);
      else
        RoomIcon(canvas_, i == 1 ? Room::Boss : Room::Elite, x + 78, 180, 5, i == 1 ? gold : red);
      Lines(desc[i], x + 12, 120, 136, 11, white, 2);
      ClickBox(x, 87, 156, 177, [this, i] { ChooseMode(i); });
    }
  }
  void SwitchSlot(int slot) {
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
      ChapterLandscape(canvas_, x + 3, 162, 142, 78, chapters[i]);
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
      T("数字键 出牌     Tab 切换目标     D 行囊     Esc 返回", 320, 157, 13, muted,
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
  void Prepare() {
    const bool forest = region_ == Region::Grove;
    // The scene remains visible between the stepped brass corners of the panel.
    canvas_->drawSolidRect({362, 14}, {626, 344}, cocos2d::Color4F(.075f, .09f, .095f, .92f));
    for (int x : {365, 622}) {
      Box(canvas_, x, 17, 1, 324, 0x66584a);
      for (int y : {17, 340}) {
        Box(canvas_, x == 365 ? x : x - 12, y, 13, 1, 0xb99761);
        Box(canvas_, x, y == 17 ? y : y - 8, 2, 9, 0xb99761);
      }
    }
    for (int y : {18, 341}) Box(canvas_, 379, y, 230, 1, 0x5e5144);
    Box(canvas_, 17, 307, 3, 17, 0xc76443);
    Text(page_, "铁甲战士 · 三章冒险", 26, 314, 11, 0x182023);
    Text(page_, "铁甲战士 · 三章冒险", 25, 315, 11, 0xf2cb8c);
    Text(page_, "登塔之旅", 19, 273, 42, 0x172026, Align::kLeft, "SimSun");
    Text(page_, "登塔之旅", 17, 276, 42, 0xffeac1, Align::kLeft, "SimSun");
    Box(canvas_, 18, 247, 66, 1, 0xca9860);
    Box(canvas_, 85, 246, 3, 3, 0xdfad70);
    Text(page_, mode_ == 1 ? "胜线回放" : "冒险整备", 376, 317, 23, 0xf2d6a6, Align::kLeft,
         "SimSun");
    Box(canvas_, 375, 295, 237, 1, 0x655448);
    T("起始地区", 375, 277, 11, 0xc6b99e);
    MenuButton(
        374, 230, 114, 33, "密林",
        [this] {
          region_ = Region::Grove;
          Render();
        },
        forest);
    MenuButton(
        496, 230, 118, 33, "暗港",
        [this] {
          region_ = Region::Docks;
          Render();
        },
        !forest);
    T("地图种子", 375, 207, 11, 0xc6b99e);
    MenuButton(
        374, 165, 162, 28, editing_ ? seed_ + " |" : seed_,
        [this] {
          editing_ = true;
          if (!seed_.empty()) old_seed_ = seed_;
          seed_.clear();
          Render();
        },
        editing_);
    MenuButton(544, 165, 70, 28, "随机", [this] { Reroll(); });
    T(editing_ ? "输入数字，按 Enter 确认" : "同一地区与种子可重玩同一路线", 375, 150, 10, muted);
    MenuButton(
        374, 91, 240, 36, mode_ == 1 ? "观看胜线" : "开始新冒险", [this] { StartPrepared(); },
        false, true, true);
    if (!notice_.empty()) Lines(notice_, 375, 66, 230, 11, red, 2);
  }
  static int MapX(int c) { return 225 + c * 61; }
  static int MapY(int r) { return 43 + r * 16; }
  void MapView() {
    T("选择路线", 12, 301, 20);
    T("种子 " + to_string(run_.seed), 13, 278, 10, muted);
    Panel(canvas_, 12, 169, 179, 94, paper);
    ChapterLandscape(canvas_, 14, 200, 175, 61, run_.region);
    MonsterArt(canvas_, Species(run_.boss->formation.front().front()), 103, 202, 3);
    ClickBox(12, 169, 179, 94, [this] { Intel(); });
    T("首领  I", 21, 184, 10, muted);
    T(run_.boss->name, 61, 184, 12, gold);
    for (int i = 0; i < 6; ++i) {
      auto room = Room(i);
      int col = i % 2, row = i / 2;
      RoomIcon(canvas_, room, 22 + col * 85, 149 - 18 * row, 1, Tint(room));
      T(Name(room), 34 + col * 85, 149 - 18 * row, 10, muted);
    }
    T("亮金节点可以前往", 13, 83, 11, gold);
    Lines(run_.last, 13, 62, 171, 10, muted, 2);
    Panel(canvas_, 200, 30, 429, 283, 0x212c2e, edge);
    auto line = [&](int x, int y, int xx, int yy, unsigned col, float w) {
      auto color = Ink(col);
      canvas_->drawSegment({float(x), float(y)}, {float(xx), float(yy)}, w,
                           cocos2d::Color4F(color.r / 255.f, color.g / 255.f, color.b / 255.f, 1));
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
                 visited ? 0xab976a
                 : ready ? 0xbb965d
                         : 0x515f5d,
                 visited || ready ? 1.2f : 0.65f);
          }
          if (r == Rows(run_.region) - 1)
            line(MapX(c), MapY(r), MapX(3), MapY(Rows(run_.region)),
                 r == run_.row && c == run_.col ? gold : edge, 0.8f);
        }
    auto next = Reachable(run_);
    for (int r = 0; r <= Rows(run_.region); ++r)
      for (int c = 0; c < kColumns; ++c) {
        if (r == Rows(run_.region) ? c != 3 : !run_.map[r][c].exists) continue;
        auto room = r == Rows(run_.region) ? Room::Boss : run_.map[r][c].room;
        bool current = r == run_.row && c == run_.col,
             visited = r < int(run_.path.size()) && run_.path[r] == c;
        auto it = std::find(next.begin(), next.end(), c);
        bool ready = r == run_.row + 1 && it != next.end();
        int x = MapX(c), y = MapY(r);
        Panel(canvas_, x - 7, y - 6, 15, 13,
              current ? 0x47645c
              : ready ? 0x594734
                      : dark,
              current   ? green
              : ready   ? gold
              : visited ? 0x968566
                        : 0x475552);
        RoomIcon(canvas_, room, x, y, 1, ready ? white : Tint(room));
        if (ready) {
          T(to_string(it - next.begin() + 1), x + 10, y, 9, gold);
          ClickBox(x - 15, y - 8, 36, 16, [this, c] { Do({Input::Route, c}); });
        }
      }
    T("首领", MapX(3) + 14, MapY(Rows(run_.region)), 9, gold);
    Footer("点击下一层的亮金节点，或按节点旁的数字");
  }
  void RoomView() {
    bool select = run_.screen == Screen::SelectCard;
    string title, story;
    Room icon = run_.actual;
    switch (run_.screen) {
      case Screen::Neow: {
        title = string(AncientName(run_.stage, run_.ancient)) + "的赠礼";
        story = "选择一项祝福，带它走进" + string(Name(run_.region)) + "。";
        icon = Room::Unknown;
        break;
      }
      case Screen::Reward:
        title = "战斗胜利";
        story = run_.last;
        icon = Room::Battle;
        break;
      case Screen::Event:
        title = run_.event->name;
        story = run_.event->story;
        icon = Room::Unknown;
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
    T(title, 13, 300, 21, gold);
    if (run_.screen == Screen::Reward)
      T("从三张牌中选一张，或跳过", 247, 300, 13, white);
    else
      T(select ? "你的牌组" : "可选行动", 247, 300, 13, white);
    Panel(canvas_, 12, 116, 218, 158, paper);
    ChapterLandscape(canvas_, 14, 118, 214, 154, run_.region);
    if (run_.screen == Screen::Reward)
      IroncladArt(canvas_, 120, 133, 5);
    else {
      Panel(canvas_, 98, 168, 48, 46, 0x283334, 0x7f8065);
      RoomIcon(canvas_, icon, 122, 191, 4, gold);
    }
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
      Panel(canvas_, 245, y, 382, high, ok ? paper : 0x232a2b, ok ? edge : 0x343d3c);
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
  void FightView() {
    const auto& f = run_.fight;
    T(run_.encounter->name, 13, 306, 17, gold);
    T("回合 " + to_string(f.turn), 252, 305, 12, white);
    int total = 0;
    for (const auto& e : f.foes) total += Threat(f, e);
    T("敌方预计攻击 " + to_string(total), 380, 305, 12, red);
    Btn(548, 295, 79, 20, "敌情  I", [this] { Intel(); });
    Panel(canvas_, 12, 148, 616, 144, paper);
    ChapterLandscape(canvas_, 14, 150, 612, 140, run_.region);
    IroncladArt(canvas_, 76, 163, 4);
    Panel(canvas_, 18, 261, 125, 23, dark, edge);
    T("铁甲战士  盾 " + to_string(f.block), 25, 273, 11, blue);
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
      MonsterArt(canvas_, *e.model, center, 179,
                 count == 1 && boss               ? 5
                 : count <= 2 || (boss && i == 0) ? 4
                                                  : 3);
      Panel(canvas_, x + 2, 260, width - 4, 25, i == target_ ? 0x463e34 : dark,
            i == target_ ? gold : edge);
      T(IntentText(f, e), center, 273, count > 2 ? 10 : 11, Threat(f, e) > 0 ? red : blue,
        Align::kCenter);
      Panel(canvas_, x + 2, 150, width - 4, 28, dark, i == target_ ? gold : edge);
      T(e.model->name + " " + to_string(e.hp) + "/" + to_string(e.max_hp), center, 167,
        count > 2 ? 9 : 11, white, Align::kCenter);
      Meter(canvas_, x + 9, 154, width - 18, e.hp, e.max_hp, i == target_ ? 0xc98769 : 0x967861);
      ClickBox(x + 2, 149, width - 4, 137, [this, i] {
        target_ = i;
        notice_.clear();
        Render();
      });
    }
    string stats = "能量 " + to_string(f.energy) + "   ·   抽 " + to_string(f.draw.size()) +
                   "  /  弃 " + to_string(f.discard.size());
    if (f.strength) stats += "   力量 " + to_string(f.strength);
    if (f.weak) stats += "   虚弱 " + to_string(f.weak);
    if (f.vulnerable) stats += "   易伤 " + to_string(f.vulnerable);
    if (f.frail) stats += "   脆弱 " + to_string(f.frail);
    if (f.sand) stats += "   沙坑 " + to_string(f.sand);
    if (f.ringing) stats += "   限 1 张";
    if (f.tangled) stats += "   缠绕";
    if (f.smoggy) stats += "   限 1 技能";
    if (prefs_.hand_count) stats += "   手牌 " + to_string(f.hand.size());
    T(stats, 13, 135, 11, blue);
    if (target_ >= 0 && target_ < count) {
      auto status = EnemyStatus(f.foes[target_]);
      T(status.empty() ? "" : status, 626, 135, 9, gold, Align::kRight);
    }
    const int start_card = hand_page_ * 5, n = std::min(5, int(f.hand.size()) - start_card);
    for (int j = 0; j < n; ++j) {
      int i = start_card + j, x = 13 + j * 102;
      auto card = f.hand[i];
      const auto& d = Def(card.kind);
      bool ok = Legal(f, {Action::Play, i, target_});
      unsigned tint = d.aim == Aim::None ? blue : d.aim == Aim::All ? gold : red;
      Panel(canvas_, x, 36, 98, 85, ok ? 0x303a3a : 0x272f31, ok ? tint : edge);
      Box(canvas_, x + 1, 116, 96, 4, ok ? tint : edge);
      int cost = Cost(f, card);
      T(cost == 99 ? "—" : cost < 0 ? "X" : to_string(cost), x + 7, 104, 11, gold);
      T(Name(card), x + 23, 105, 11, ok ? white : muted);
      Lines(Description(card), x + 6, 83, 87, 10, ok ? white : muted, 3);
      T(to_string((i + 1) % 10), x + 7, 46, 9, muted);
      T(card.bound ? "魂缚" : Name(Grade(card.kind)), x + 24, 46, 9,
        card.bound                         ? red
        : Grade(card.kind) == Rarity::Rare ? gold
                                           : muted);
      T(d.aim == Aim::All     ? "全体"
        : d.aim == Aim::Enemy ? "单体"
                              : "自身",
        x + 92, 46, 9, tint, Align::kRight);
      ClickBox(x, 36, 98, 85, [this, i] { Do({Input::Cast, i, target_}); });
    }
    Btn(527, 83, 100, 36, "结束回合", [this] { Do({Input::EndTurn}); }, true);
    if (f.hand.size() > 5)
      Btn(527, 51, 100, 24, hand_page_ ? "前五张" : "其余手牌", [this] {
        hand_page_ = 1 - hand_page_;
        Render();
      });
    else if (count > 1)
      Btn(527, 51, 100, 24, "切换目标 Tab", [this] { CycleTarget(); });
    Btn(
        527, 29, 100, 19, "药水 " + to_string(f.potions.size()) + "  Q",
        [this] {
          inventory_ = true;
          tab_ = 2;
          page_num_ = 0;
          Render();
        },
        false, !f.potions.empty());
    Footer(f.last + "   ·   数字出牌 / 空格结束回合");
  }
  void Finish() {
    const bool won = run_.screen == Screen::Won;
    ChapterLandscape(canvas_, 12, 46, 323, 260, run_.region);
    IroncladArt(canvas_, 176, 66, 7);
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
          Fresh();
        },
        true);
    Btn(349, 58, 262, 28, "选择新冒险", [this] { MainMenu(); });
    Footer(won ? "本次登塔冒险已完成" : "可以用同一种子调整路线与牌组", false);
  }
  void Collection() {
    T("行囊", 14, 300, 21, gold);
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
      ChapterLandscape(canvas_, 16, 87, 210, 172, run_.region);
      MonsterArt(canvas_, model, 120, 107, 6);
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
      for (int i = 0; i < kPotionSlots; ++i) {
        int y = 227 - i * 62;
        Panel(canvas_, 15, y, 608, 51, paper);
        T("0" + to_string(i + 1), 24, y + 26, 12, gold);
        if (i >= int(run_.player.potions.size())) {
          T("空药水栏", 62, y + 26, 13, muted);
          continue;
        }
        auto p = run_.player.potions[i];
        T(Name(p), 62, y + 34, 14, white);
        T(Description(p), 62, y + 15, 11, green);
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
        name = Name(r);
        detail = Description(r);
      } else {
        auto c = run_.player.deck[i];
        name = Name(c);
        detail = string(Name(Grade(c.kind))) + " · " + Description(c);
      }
      T(name, x + 8, y + 22, 11, white);
      T(detail, x + 8, y + 9, 9, muted);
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
    if (menu_) return {-1, int(menu_page_), menu_page_ == MenuPage::Settings ? settings_tab_ : 0};
    if (inventory_) return {-2, tab_, 0};
    return {int(run_.screen), run_.stage, run_.screen == Screen::Event ? run_.event_page : 0};
  }
  void Reveal() {
    Shutter(this, true, [this] { UpdateTitle(); });
  }
  void Render() {
    if (PageTurning(this)) return;
    if (isRunning() && painted_ && *painted_ != CurrentView()) {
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
    painted_ = CurrentView();
    hits_.clear();
    page_->removeAllChildren();
    canvas_ = DrawNode::create();
    page_->addChild(canvas_);
    if (!menu_) Box(canvas_, 0, 0, 640, 360, bg);
    if (menu_)
      Menu();
    else {
      Top();
      if (inventory_)
        Collection();
      else if (run_.screen == Screen::Map)
        MapView();
      else if (run_.screen == Screen::Fight)
        FightView();
      else if (run_.screen == Screen::Won || run_.screen == Screen::Lost)
        Finish();
      else
        RoomView();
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
      if (menu_) title += " page=" + to_string(int(menu_page_));
      if (replaying_) title += " replay=" + to_string(replay_pos_) + "/" + to_string(line_.size());
      SetWindowTextA(hwnd_, title.c_str());
    }
  }
  MenuPreferences prefs_;
  MenuPage menu_page_ = MenuPage::Home;
  int home_focus_ = 0, mode_ = 0, settings_tab_ = 0;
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
  Region region_ = Region::Grove;
  bool menu_ = true, editing_ = false, have_run_ = false, inventory_ = false;
  int page_num_ = 0, tab_ = 0, target_ = 0, hand_page_ = 0, tick_ = 0;
  string seed_ = "42", old_seed_ = "42", notice_;
  HWND hwnd_ = nullptr;
};
}  // namespace
cocos2d::Scene* NewChapterScene() { return ChapterScene::create(); }
}  // namespace arena
