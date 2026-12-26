#pragma once

#include "title_camp.h"
#include "wartable_layout.h"

namespace market {
class TitleScene final : public Scene {
  using Key = EventKeyboard::KeyCode;
  using C = Color4F;
  enum class Page { Home, Chapters, Guide, Exit };
  static constexpr float center = 231;
  static constexpr float step = 51;
  const Color3B ivory{255, 241, 203}, brass{236, 183, 100}, pale{201, 207, 220};
  Page page_ = Page::Home;
  std::function<void(ChapterKind)> start_;
  std::array<bool, 3> present_;
  fs::path lan_, checks_;
  Campfire camp_;
  duel::Sfx sfx_;
  Node *page_root_ = nullptr, *focus_ = nullptr;
  Label* hint_ = nullptr;
  std::vector<Label*> labels_;
  HANDLE lan_process_ = nullptr;
  bool leaving_ = false, capturing_ = false;
  float age_ = 0;
  int index_ = 0, down_ = -1, check_step_ = 0;
  float first_ = 0;

  Label* Text(Node* at, const std::string& text, float size, Vec2 pos, Color3B color,
              const char* face = "Microsoft YaHei", float anchor = .5f) {
    auto* p = Label::createWithSystemFont(text, face, size);
    if (!p) throw std::runtime_error("Cannot render title text");
    p->setAnchorPoint({anchor, .5f});
    p->setColor(color);
    p->setPosition(pos);
    p->enableShadow({5, 5, 16, 230}, {1, -2}, 0);
    at->addChild(p, 4);
    return p;
  }
  static void Gem(DrawNode* ink, Vec2 v, float s, C color) {
    Vec2 edges[] = {{v.x - s, v.y}, {v.x, v.y + s}, {v.x + s, v.y}, {v.x, v.y - s}};
    ink->drawSolidPoly(edges, 4, color);
  }
  static void Rule(DrawNode* ink, float x, float y, float width) {
    const C gold{.94f, .71f, .35f, .89f};
    for (float dir : {-1.f, 1.f}) {
      ink->drawSegment({x + dir * 11, y}, {x + dir * width, y}, .55f, gold);
      Gem(ink, {x + dir * width, y}, 2.5f, gold);
    }
    Gem(ink, {x, y}, 5, gold);
    Gem(ink, {x, y}, 2.8f, {.06f, .1f, .16f, 1});
  }
  void Emblem() {
    auto* ink = DrawNode::create();
    addChild(ink, 10);
    const C gold{.98f, .78f, .46f, 1};
    for (int j : {-1, 1, 0}) {
      float a = -j * .42f;
      Vec2 h(std::cos(a) * 9, std::sin(a) * 9), v(-std::sin(a) * 14, std::cos(a) * 14);
      Vec2 c(center + j * 14, 474.f + (j ? 0 : 4));
      Vec2 p[] = {c - h - v, c - h + v, c + h + v, c + h - v};
      ink->drawPolygon(p, 4, {.07f, .11f, .19f, 1}, 1, gold);
      Gem(ink, c, j ? 3.5f : 6, gold);
      if (!j) Gem(ink, c, 3, {.13f, .34f, .44f, 1});
    }
    for (float dir : {-1.f, 1.f}) {
      ink->drawSegment({center + dir * 36, 474}, {center + dir * 107, 474}, .65f, gold);
      Gem(ink, {center + dir * 113, 474}, 2.5f, gold);
    }
    Text(this, "卡组构筑冒险", 54, {center + 1, 414}, {130, 68, 35}, "STZhongsong")
        ->setLocalZOrder(10);
    auto* title = Text(this, "卡组构筑冒险", 54, {center, 417}, ivory, "STZhongsong");
    title->setLocalZOrder(11);
    title->enableBold();
    Text(this, "D E C K    A D V E N T U R E", 15, {center, 372}, brass, "Georgia")
        ->setLocalZOrder(11);
  }

  void PageTo(Page p, int selected = 0) {
    page_ = p;
    down_ = -1;
    index_ = selected;
    if (page_root_) page_root_->removeFromParent();
    labels_.clear();
    page_root_ = Node::create();
    addChild(page_root_, 12);
    auto* line = DrawNode::create();
    page_root_->addChild(line, 1);
    auto row = [&](const std::string& title) {
      auto* label = Text(page_root_, title, 22, {center, first_ - step * labels_.size()}, pale);
      labels_.push_back(label);
    };
    if (p == Page::Home) {
      first_ = 304;
      for (const auto& caption : {"新的冒险", "章节选择", "局域网联机", "操作说明", "退出游戏"})
        row(caption);
    } else if (p == Page::Chapters) {
      first_ = 282;
      Text(page_root_, "选 择 起 始 章 节", 16, {center, 329}, brass);
      for (const auto& chapter :
           {"第一章    河谷镇", "第二章    雪岭冰关", "第三章    矮人熔炉", "返回"})
        row(chapter);
    } else if (p == Page::Guide) {
      const std::pair<const char*, const char*> info[] = {{"W A S D", "移动，按住 Shift 加速"},
                                                          {"M", "打开或收起作战桌"},
                                                          {"E", "与当前地标互动"},
                                                          {"拖动手牌", "瞄准目标，右键取消"},
                                                          {"空格", "结束战斗回合"},
                                                          {"Esc", "探索时连按两次返回标题"}};
      for (int i = 0; i < 6; ++i) {
        Text(page_root_, info[i].first, 16, {64, 317 - i * 33.f}, brass, "Microsoft YaHei", 0);
        Text(page_root_, info[i].second, 16, {166, 317 - i * 33.f}, ivory, "Microsoft YaHei", 0);
      }
      first_ = 98;
      row("返回");
    } else {
      Text(page_root_, "确定要退出游戏吗？", 22, {center, 276}, ivory);
      first_ = 205;
      row("继续游戏");
      row("确认退出");
    }
    Rule(line, center, 60, 120);
    hint_ = Text(page_root_, "", 14, {center, 29}, pale);
    focus_ = Node::create();
    page_root_->addChild(focus_, 2);
    auto* plate = DrawNode::create();
    focus_->addChild(plate);
    Vec2 panel[] = {{-170, 0}, {-145, 22}, {145, 22}, {170, 0}, {145, -22}, {-145, -22}};
    plate->drawPolygon(panel, 6, {.07f, .21f, .29f, .91f}, .85f, {.93f, .68f, .33f, .95f});
    for (float d : {-1.f, 1.f}) {
      plate->drawSegment({-143, d * 18}, {143, d * 18}, .45f, {.97f, .76f, .47f, .43f});
      Gem(plate, {d * 144, 0}, 6, {1, .82f, .46f, 1});
      Gem(plate, {d * 144, 0}, 3, {.31f, .41f, .48f, 1});
      Gem(plate, {d * 178, 0}, 2.5f, {1, .82f, .46f, 1});
    }
    Focus(selected);
  }
  void Focus(int n) {
    index_ = n;
    focus_->setPosition(center, first_ - step * n);
    for (int i = 0; i < int(labels_.size()); ++i)
      labels_[i]->setColor(i == index_ ? ivory : Color3B(221, 220, 218));
    camp_.Landscape(page_ == Page::Chapters && n < 3 ? n + 1 : 1);
    hint_->setColor(pale);
    if (page_ == Page::Guide)
      hint_->setString("战斗音效    F8    开启或静音");
    else if (page_ == Page::Chapters && n < 3)
      hint_->setString(n ? "从本章开始，使用初始牌组" : "从河谷镇出发，带着牌组走完三章");
    else
      hint_->setString("↑ ↓   选择       Enter   确认       Esc   返回");
  }
  int Hit(Vec2 p) const {
    if (std::abs(p.x - center) > 170) return -1;
    for (int i = 0; i < int(labels_.size()); ++i)
      if (std::abs(p.y - first_ + i * step) <= 23) return i;
    return -1;
  }
  void Hint(const char* note) {
    hint_->setColor(brass);
    hint_->setString(note);
  }
  void Multiplayer() {
    if (lan_process_) return;
    if (lan_.empty() || !fs::is_regular_file(lan_)) {
      Hint("请将联机版解压到游戏目录下的 LAN 文件夹");
      return;
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION proc{};
    std::wstring command = L"\"" + lan_.wstring() + L"\"";
    if (!checks_.empty()) {
      command += L" --self-test";
      startup.dwFlags = STARTF_USESHOWWINDOW;
      startup.wShowWindow = SW_HIDE;
    }
    if (!CreateProcessW(lan_.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        lan_.parent_path().c_str(), &startup, &proc)) {
      Hint("联机客户端启动失败，请检查游戏文件");
      return;
    }
    CloseHandle(proc.hThread);
    lan_process_ = proc.hProcess;
    Hint("联机客户端已打开");
    if (checks_.empty()) {
      auto* view = static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView());
      glfwIconifyWindow(view->getWindow());
    }
  }
  void Begin(int chapter) {
    if (!present_[chapter - 1]) {
      Hint("章节资源缺失，请完整解压游戏压缩包");
      return;
    }
    leaving_ = true;
    hint_->setColor(brass);
    hint_->setString("正在进入  " + labels_[index_]->getString());
    auto* curtain = LayerColor::create({10, 14, 27, 0}, kWidth, kHeight);
    addChild(curtain, 21);
    curtain->runAction(Sequence::create(
        FadeTo::create(.22f, 255),
        CallFunc::create([this, chapter] { start_(static_cast<ChapterKind>(chapter)); }), nullptr));
  }
  void Back() {
    if (page_ == Page::Home)
      PageTo(Page::Exit);
    else
      PageTo(Page::Home, page_ == Page::Guide ? 3 : page_ == Page::Chapters ? 1 : 0);
  }
  void Activate() {
    if (leaving_ || lan_process_) return;
    if (checks_.empty()) sfx_.Fire(duel::Sound::Magic, -.22f, .28f, 0);
    if (page_ == Page::Guide) {
      Back();
      return;
    }
    if (page_ == Page::Exit) {
      if (index_ == 1) {
        leaving_ = true;
        Director::getInstance()->end();
      } else
        Back();
      return;
    }
    if (page_ == Page::Chapters) {
      if (index_ == 3)
        Back();
      else
        Begin(index_ + 1);
      return;
    }
    switch (index_) {
      case 0:
        Begin(1);
        break;
      case 1:
        PageTo(Page::Chapters);
        break;
      case 2:
        Multiplayer();
        break;
      case 3:
        PageTo(Page::Guide);
        break;
      case 4:
        PageTo(Page::Exit);
        break;
    }
  }
  void Press(Key key) {
    if (leaving_ || lan_process_) return;
    if (key == Key::KEY_ESCAPE) {
      Back();
      return;
    }
    if (key == Key::KEY_ENTER || key == Key::KEY_KP_ENTER || key == Key::KEY_SPACE) {
      Activate();
      return;
    }
    const int d = (key == Key::KEY_W || key == Key::KEY_UP_ARROW)     ? -1
                  : (key == Key::KEY_S || key == Key::KEY_DOWN_ARROW) ? 1
                                                                      : 0;
    const int total = int(labels_.size());
    if (d) Focus((index_ + d + total) % total);
  }
  bool PointerDown(Vec2 p) {
    if (leaving_ || lan_process_) return false;
    down_ = Hit(p);
    if (down_ < 0) return false;
    Focus(down_);
    return true;
  }
  void PointerUp(Vec2 p) {
    const int n = std::exchange(down_, -1);
    if (n >= 0 && n == Hit(p)) {
      Focus(n);
      Activate();
    }
  }
  void Controls() {
    auto* keys = EventListenerKeyboard::create();
    keys->onKeyPressed = [this](Key k, Event*) { Press(k); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
      if (leaving_ || lan_process_) return;
      auto p = wartable::MousePoint(*e);
      int n = Hit({p.x, p.y});
      if (n >= 0 && n != index_) Focus(n);
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch* t, Event*) { return PointerDown(t->getLocation()); };
    touch->onTouchEnded = [this](Touch* t, Event*) { PointerUp(t->getLocation()); };
    touch->onTouchCancelled = [this](Touch*, Event*) { down_ = -1; };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
  }
  // Hidden acceptance run traverses the same hit boxes and key bindings.
  void Probe() {
    if (capturing_ || leaving_ || age_ < .38f) return;
    auto shot = [this](const char* name) {
      capturing_ = true;
      utils::captureScreen(
          [this](bool ok, const std::string&) {
            if (!ok) throw std::runtime_error("Title capture failed");
            capturing_ = false;
          },
          (checks_ / name).u8string());
    };
    auto click = [this](int i) {
      Vec2 p{center, first_ - step * i};
      if (!PointerDown(p)) throw std::runtime_error("Title hit box failed");
      PointerUp(p);
    };
    switch (check_step_++) {
      case 0:
        shot("01-home.png");
        break;
      case 1:
        click(3);
        break;
      case 2:
        shot("02-guide.png");
        break;
      case 3:
        Press(Key::KEY_ESCAPE);
        click(1);
        break;
      case 4:
        shot("03-town.png");
        break;
      case 5:
        Press(Key::KEY_DOWN_ARROW);
        break;
      case 6:
        shot("04-canyon.png");
        break;
      case 7:
        Press(Key::KEY_S);
        break;
      case 8:
        shot("05-forge.png");
        break;
      case 9:
        Press(Key::KEY_ESCAPE);
        click(4);
        break;
      case 10:
        shot("06-quit.png");
        break;
      case 11:
        Press(Key::KEY_ENTER);
        break;
      case 12:
        if (page_ != Page::Home || index_ != 0 || !present_[0] || !present_[1] || !present_[2])
          throw std::runtime_error("Menu return or packaged chapters missing");
        if (fs::exists(checks_ / "lan")) {
          click(2);
          if (!lan_process_) throw std::runtime_error("Cannot launch LAN from menu");
          break;
        }
        [[fallthrough]];
      case 13:
        Focus(0);
        if (fs::exists(checks_ / "chapter2")) {
          click(1);
          click(1);
        } else if (fs::exists(checks_ / "chapter3")) {
          click(1);
          click(2);
        } else
          Press(Key::KEY_ENTER);
        break;
    }
  }

 public:
  TitleScene(std::function<void(ChapterKind)> start, std::array<bool, 3> present, fs::path lan,
             fs::path checks)
      : start_(std::move(start)),
        present_(present),
        lan_(std::move(lan)),
        checks_(std::move(checks)) {}
  ~TitleScene() override {
    if (lan_process_) CloseHandle(lan_process_);
  }
  bool init() override {
    if (!Scene::init()) return false;
    camp_.Build(this);
    camp_.Animate(0);
    Emblem();
    PageTo(Page::Home);
    Controls();
    scheduleUpdate();
    return true;
  }
  void update(float dt) override {
    if (lan_process_) {
      if (WaitForSingleObject(lan_process_, 0) == WAIT_TIMEOUT) return;
      DWORD code = 1;
      GetExitCodeProcess(lan_process_, &code);
      CloseHandle(lan_process_);
      lan_process_ = nullptr;
      Focus(index_);
      auto* view = static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView());
      if (checks_.empty())
        glfwRestoreWindow(view->getWindow());
      else if (code)
        throw std::runtime_error("LAN client self-test failed");
      else
        std::ofstream(checks_ / "lan-ok.txt") << "PASS bundled LAN from title";
      if (code) Hint("联机客户端未正常退出，请重试");
    }
    age_ = std::fmod(age_ + std::min(dt, .055f), 120.f);
    camp_.Animate(age_);
    if (!checks_.empty()) Probe();
  }
};
}  // namespace market