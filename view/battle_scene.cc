#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "view/battle_scene.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <future>
#include <string>
#include <utility>
#include <vector>

#include "view/pixel_art.h"
#include "core/battle.h"
#include "solver/solver.h"

namespace arena {
namespace {
using cocos2d::DrawNode;
using cocos2d::Node;
using cocos2d::Rect;
using cocos2d::Vec2;
using std::string;

constexpr unsigned int kBg = 0x121920;
constexpr unsigned int kPanel = 0x1e2730;
constexpr unsigned int kEdge = 0x39464c;
constexpr unsigned int kWhite = 0xf1e7cf;
constexpr unsigned int kMute = 0xacb4a9;
constexpr unsigned int kAmber = 0xf1be78;
constexpr unsigned int kGreen = 0x9fd2ae;
constexpr unsigned int kRed = 0xe69374;
constexpr uint64_t kSeed = 42;

void Panel(DrawNode* c, int x, int y, int w, int h,
           unsigned int fill, unsigned int edge = kEdge) {
  Box(c, x, y, w, h, edge);
  Box(c, x + 1, y + 1, w - 2, h - 2, fill);
}

enum class Align { kLeft, kCenter, kRight };

// Rasterize the installed Chinese system font at logical resolution. Using
// nearest sampling preserves the grid of both text and sprites at 2x.
void Text(Node* layer, const string& text, int x, int y, int size,
          unsigned int color, Align align = Align::kLeft) {
  if (text.empty()) return;
  cocos2d::FontDefinition font;
  font._fontName = "Microsoft YaHei";
  font._fontSize = size;
  auto* texture = new cocos2d::Texture2D();
  if (!texture->initWithString(text.c_str(), font)) {
    texture->release();
    return;
  }
  texture->setAliasTexParameters();
  auto* label = cocos2d::Sprite::createWithTexture(texture);
  texture->release();
  if (!label) return;
  float left = static_cast<float>(x);
  const auto box = label->getContentSize();
  if (align == Align::kCenter) left -= box.width / 2;
  if (align == Align::kRight) left -= box.width;
  label->setAnchorPoint(Vec2::ZERO);
  label->setPosition(std::round(left), std::round(y - box.height / 2));
  label->setColor(Ink(color));
  layer->addChild(label, 1);
}

void Meter(DrawNode* c, int x, int y, int w, int hp, int max_hp,
           unsigned int color) {
  Box(c, x, y, w, 5, 0x10181e);
  if (max_hp > 0) Box(c, x, y + 1, (w * hp) / max_hp, 3, color);
}

void Button(Node* layer, DrawNode* c, const Rect& r, const string& name,
            unsigned int fill, unsigned int edge, unsigned int text_color) {
  Panel(c, static_cast<int>(r.origin.x), static_cast<int>(r.origin.y),
        static_cast<int>(r.size.width), static_cast<int>(r.size.height),
        fill, edge);
  Text(layer, name, static_cast<int>(r.getMidX()), static_cast<int>(r.getMidY()),
       11, text_color, Align::kCenter);
}

const Rect kPrimary(483, 71, 144, 29);
const Rect kSolver(483, 43, 144, 22);
const Rect kRestart(483, 16, 144, 21);
const Rect kLogOlder(574, 294, 21, 15);
const Rect kLogNewer(600, 294, 21, 15);

struct HandSlot {
  Rect bounds;
  int card;
};

// Approximate display width in a 10 px Chinese system font. Splitting only
// at UTF-8 boundaries keeps long causal log entries readable in the sidebar.
std::vector<string> WrapLog(const string& message) {
  std::vector<string> lines;
  string current;
  int width = 0;
  for (size_t i = 0; i < message.size();) {
    const auto byte = static_cast<unsigned char>(message[i]);
    const int count = byte < 0x80 ? 1 : (byte < 0xe0 ? 2 : (byte < 0xf0 ? 3 : 4));
    const int advance = count == 1 ? 6 : 10;
    if ((width + advance > 126 || byte == '\n') && !current.empty()) {
      lines.push_back(current);
      current.clear();
      width = 0;
    }
    if (byte != '\n') {
      current.append(message, i, count);
      width += advance;
    }
    i += count;
  }
  if (!current.empty()) lines.push_back(current);
  return lines;
}


Icon CardIcon(deck::CardKind kind) {
  switch (kind) {
    case deck::CardKind::kStrike: return Icon::kStrike;
    case deck::CardKind::kGuard: return Icon::kGuard;
    case deck::CardKind::kVenom: return Icon::kPoison;
  }
  return Icon::kStrike;
}

unsigned int CardTint(deck::CardKind kind) {
  if (kind == deck::CardKind::kGuard) return 0x86c9bc;
  if (kind == deck::CardKind::kVenom) return 0xb9ce80;
  return 0xe7a57e;
}

class ArenaScene final : public cocos2d::Scene {
 public:
  CREATE_FUNC(ArenaScene);

  bool init() override {
    if (!Scene::init()) return false;
    page_ = Node::create();
    addChild(page_);
    auto* touch = cocos2d::EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) { return true; };
    touch->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event*) {
      Click(t->getLocation());
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    auto* keyboard = cocos2d::EventListenerKeyboard::create();
    keyboard->onKeyReleased = [this](cocos2d::EventKeyboard::KeyCode key,
                                     cocos2d::Event*) { Key(key); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);
    Restart();
    scheduleUpdate();
    return true;
  }

  void update(float) override {
    if (!search_.valid() ||
        search_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    solution_ = search_.get();
    if (solution_.won) BeginPlayback();
    else {
      notice_ = "推演预算内未找到胜线";
      Redraw();
    }
  }

 private:
  using Kind = deck::Action::Kind;

  bool Terminal() const {
    return state_.phase == deck::Phase::kWon || state_.phase == deck::Phase::kLost;
  }

  void AddLog(const string& line) {
    for (const auto& part : WrapLog(line)) log_.push_back(part);
    log_offset_ = 0;
  }

  void Restart() {
    replay_ = false;
    replay_index_ = 0;
    state_ = deck::NewBattle(kSeed);
    log_.clear();
    AddLog("开局 42 · 战斗开始");
    notice_ = "点击手牌出牌，或按对应数字键";
    Redraw();
  }

  void BeginPlayback() {
    state_ = deck::NewBattle(kSeed);
    log_.clear();
    replay_index_ = 0;
    replay_ = false;
    if (solution_.initial_fingerprint != deck::Fingerprint(state_)) {
      notice_ = "回放失败：初始状态不同";
    } else {
      replay_ = true;
      AddLog("Solver 已找到胜线");
      notice_ = "按下一步或空格，逐步查看胜线";
    }
    Redraw();
  }

  void RequestSolve() {
    if (search_.valid()) return;
    if (solution_.won) { BeginPlayback(); return; }
    notice_ = "正在从固定开局寻找胜线";
    const auto opening = deck::NewBattle(kSeed);
    search_ = std::async(std::launch::async, [opening] {
      return deck::solver::FindWin(opening);
    });
    Redraw();
  }

  bool Commit(deck::Action action) {
    const auto result = deck::Apply(state_, action);
    if (!result.ok) {
      notice_ = result.error;
      AddLog(result.error);
      return false;
    }
    notice_ = result.events.empty() ? "行动已结算" : result.events.back();
    for (const auto& event : result.events) AddLog(event);
    if (state_.phase == deck::Phase::kEnemyPreview)
      notice_ = "敌方意图已锁定，确认后执行";
    return true;
  }

  void Primary() {
    if (search_.valid()) return;
    if (replay_) {
      if (replay_index_ >= solution_.actions.size()) {
        BeginPlayback();
        return;
      }
      bool applied = Commit(solution_.actions[replay_index_]);
      if (!applied || deck::Fingerprint(state_) != solution_.fingerprints.at(replay_index_)) {
        notice_ = "回放中止：状态校验失败";
        replay_ = false;
      } else {
        ++replay_index_;
        if (replay_index_ == solution_.actions.size()) {
          notice_ = state_.phase == deck::Phase::kWon
                        ? "胜线重放完成，每一步状态一致" : "回放终局校验失败";
          AddLog(notice_);
        }
      }
    } else if (Terminal()) {
      Restart();
      return;
    } else {
      const Kind requested = state_.phase == deck::Phase::kEnemyPreview
                                 ? Kind::kAdvanceEnemy : Kind::kEndTurn;
      for (const auto& action : deck::LegalActions(state_)) {
        if (action.kind == requested) { Commit(action); break; }
      }
    }
    Redraw();
  }

  void Play(int card_id) {
    if (search_.valid() || replay_ || Terminal()) return;
    const auto found = std::find_if(state_.hand.begin(), state_.hand.end(),
        [card_id](const deck::Card& c) { return c.id == card_id; });
    if (found == state_.hand.end()) return;
    deck::Action action{};
    action.kind = Kind::kPlay;
    action.card_id = found->id;
    action.target = deck::CardTarget(found->kind);
    Commit(action);
    Redraw();
  }

  void Scroll(int amount) {
    log_offset_ = std::clamp(log_offset_ + amount, 0,
                             std::max(0, static_cast<int>(log_.size()) - 8));
    Redraw();
  }

  void Click(Vec2 point) {
    if (kLogOlder.containsPoint(point)) { Scroll(6); return; }
    if (kLogNewer.containsPoint(point)) { Scroll(-6); return; }
    if (search_.valid()) return;
    if (kRestart.containsPoint(point)) { Restart(); return; }
    if (kSolver.containsPoint(point)) { RequestSolve(); return; }
    if (kPrimary.containsPoint(point)) { Primary(); return; }
    for (const auto slot : hand_slots_) {
      if (slot.bounds.containsPoint(point)) { Play(slot.card); return; }
    }
  }

  void Key(cocos2d::EventKeyboard::KeyCode key) {
    using K = cocos2d::EventKeyboard::KeyCode;
    if (key == K::KEY_UP_ARROW) { Scroll(6); return; }
    if (key == K::KEY_DOWN_ARROW) { Scroll(-6); return; }
    if (search_.valid()) return;
    if (key == K::KEY_R) { Restart(); return; }
    if (key == K::KEY_S) { RequestSolve(); return; }
    if (key == K::KEY_SPACE || key == K::KEY_ENTER) { Primary(); return; }
    const int slot = static_cast<int>(key) - static_cast<int>(K::KEY_1);
    if (slot >= 0 && slot < static_cast<int>(hand_slots_.size()))
      Play(hand_slots_[slot].card);
  }

  void DrawArena(DrawNode* c) {
    Panel(c, 12, 139, 458, 175, kPanel);
    DrawStage(c);
    Text(page_, "旅人", 24, 301, 13, kWhite);
    Text(page_, "守卫", 295, 301, 13, kWhite);
    Text(page_, std::to_string(state_.player_hp) + " / " +
         std::to_string(state_.player_max_hp), 174, 300, 12, kGreen, Align::kRight);
    Text(page_, std::to_string(state_.enemy_hp) + " / " +
         std::to_string(state_.enemy_max_hp), 456, 300, 12, kRed, Align::kRight);
    Meter(c, 24, 282, 150, state_.player_hp, state_.player_max_hp, 0x81b79e);
    Meter(c, 295, 282, 161, state_.enemy_hp, state_.enemy_max_hp, 0xd48671);
    DrawFighter(c, false, 83, 178);
    DrawFighter(c, true, 334, 178);
    Panel(c, 299, 242, 122, 20, 0x28303a, 0x65554b);
    const bool attack = state_.intent == deck::Intent::kAttack;
    Text(page_, string("意图  ") + (attack ? "攻击 " : "防御 ") +
         std::to_string(state_.intent_value), 360, 252, 11,
         attack ? kAmber : kGreen, Align::kCenter);
    DrawIcon(c, Icon::kGuard, 29, 146, 1);
    Text(page_, "护盾 " + std::to_string(state_.player_block), 44, 152, 10, kMute);
    if (std::find(state_.relics.begin(), state_.relics.end(), deck::RelicKind::kVial)
        != state_.relics.end()) {
      Text(page_, "试剂瓶 · 施毒获盾", 143, 152, 10, kGreen);
    }
    Text(page_, "护盾 " + std::to_string(state_.enemy_block) + "   中毒 " +
         std::to_string(state_.enemy_poison), 456, 152, 10, kMute, Align::kRight);
    if (Terminal()) {
      const bool won = state_.phase == deck::Phase::kWon;
      Panel(c, 153, 183, 155, 49, 0x172129, won ? 0x75ac92 : 0xae7969);
      Text(page_, won ? "战斗胜利" : "战斗失败", 230, 214, 18,
           won ? kGreen : kRed, Align::kCenter);
      Text(page_, replay_ ? "胜线回放" : "手动战斗", 230, 193, 10, kMute, Align::kCenter);
    }
  }

  void DrawJournal(DrawNode* c) {
    Panel(c, 478, 139, 150, 175, 0x1a222a);
    Text(page_, "战斗记录", 486, 301, 12, kWhite);
    Button(page_, c, kLogOlder, "↑", kPanel, kEdge, kMute);
    Button(page_, c, kLogNewer, "↓", kPanel, kEdge, kMute);
    Box(c, 485, 289, 136, 1, kEdge);
    const int end = static_cast<int>(log_.size()) - log_offset_;
    const int start = std::max(0, end - 8);
    for (int i = start; i < end; ++i) {
      const int y = 278 - (i - start) * 18;
      Box(c, 486, y, 2, 2, i == end - 1 ? kAmber : 0x5e6a68);
      Text(page_, log_[i], 491, y, 10, i == end - 1 ? kWhite : kMute);
    }
  }

  void DrawHand(DrawNode* c) {
    const int count = static_cast<int>(state_.hand.size());
    hand_slots_.clear();
    Text(page_, "手牌", 14, 121, 14, kWhite);
    Text(page_, "能量", 67, 121, 11, kMute);
    for (int i = 0; i < state_.max_energy; ++i) {
      const int x = 99 + i * 13;
      Panel(c, x, 116, 9, 10, i < state_.energy ? 0xe5b577 : 0x32363c,
            i < state_.energy ? 0xf6d498 : 0x595549);
    }
    Text(page_, "抽牌 " + std::to_string(state_.draw.size()) + "   弃牌 " +
        std::to_string(state_.discard.size()), 465, 121, 11, kMute, Align::kRight);
    if (count == 0) {
      Panel(c, 13, 17, 455, 83, 0x19212a);
      Text(page_, Terminal() ? "战斗已结束" : "当前没有手牌", 241, 59, 13, kMute,
           Align::kCenter);
      return;
    }
    const int card_width = std::min(145, (457 - (count - 1) * 6) / count);
    for (int i = 0; i < count; ++i) {
      const auto& card = state_.hand[i];
      const int x = 13 + i * (card_width + 6);
      const auto color = CardTint(card.kind);
      const int cost = deck::CardCost(card.kind);
      const bool active = state_.phase == deck::Phase::kPlayer && state_.energy >= cost;
      Panel(c, x, 17, card_width, 83, active ? 0x293038 : 0x22272d,
            active ? color : kEdge);
      Box(c, x + 1, 96, card_width - 2, 3, active ? color : kEdge);
      DrawIcon(c, CardIcon(card.kind), x + 9, 69, 2);
      Text(page_, deck::CardName(card.kind), x + 35, 80, 13, active ? kWhite : kMute);
      const string cost_label = std::to_string(cost);
      Panel(c, x + card_width - 22, 72, 16, 18, 0x3c3832, 0x645744);
      Text(page_, cost_label, x + card_width - 14, 81, 12, kAmber, Align::kCenter);
      Box(c, x + 8, 62, card_width - 16, 1, 0x414b4c);
      const auto parts = WrapLog(deck::CardText(card.kind));
      if (!parts.empty()) Text(page_, parts[0], x + 8, 52, 10, kWhite);
      if (parts.size() > 1) Text(page_, parts[1], x + 8, 40, 10, kWhite);
      if (replay_ && replay_index_ < solution_.actions.size()) {
        const auto& next = solution_.actions[replay_index_];
        if (next.kind == Kind::kPlay && next.card_id == card.id)
          Text(page_, "下一步", x + 8, 27, 10, kGreen);
      }
      Text(page_, std::to_string(i + 1), x + card_width - 12, 27, 10, color, Align::kCenter);
      hand_slots_.push_back({Rect(static_cast<float>(x), 17,
                                  static_cast<float>(card_width), 83), card.id});
    }
  }

  void Redraw() {
    UpdateTitle();
    page_->removeAllChildren();
    auto* c = DrawNode::create();
    page_->addChild(c);
    Box(c, 0, 0, 640, 360, kBg);
    Box(c, 13, 332, 4, 15, kAmber);
    Box(c, 19, 328, 2, 15, 0x806543);
    Text(page_, "卡牌试炼", 28, 339, 17, kWhite);
    Box(c, 112, 330, 1, 16, kEdge);
    Text(page_, "开局 42", 124, 339, 11, kMute);
    Text(page_, replay_ ? "胜线回放" : "手动战斗", 440, 339, 12, kMute, Align::kRight);
    Panel(c, 477, 327, 151, 24, 0x262b2b, 0x53534a);
    Text(page_, "第 " + std::to_string(state_.turn) + " 回合", 552, 339, 13, kAmber, Align::kCenter);
    DrawArena(c);
    DrawJournal(c);
    DrawHand(c);
    string primary;
    if (replay_) primary = replay_index_ == solution_.actions.size() ? "再看一次" :
        "下一步  " + std::to_string(replay_index_ + 1) + " / " +
        std::to_string(solution_.actions.size());
    else if (Terminal()) primary = "再战一场  [空格]";
    else if (state_.phase == deck::Phase::kEnemyPreview) primary = "执行敌方行动  [空格]";
    else primary = "结束回合  [空格]";
    Button(page_, c, kPrimary, primary, 0xe3b374, 0xf4ce91, 0x282824);
    Button(page_, c, kSolver, search_.valid() ? "正在推演…" : "推演胜线  [S]",
           0x29383a, 0x527674, 0xaed5c4);
    Button(page_, c, kRestart, "手动重开  [R]", 0x222a31, 0x445058, kMute);
    Text(page_, notice_, 14, 8, 10, kAmber);
  }

  static BOOL CALLBACK FindWindowForThread(HWND handle, LPARAM result) {
    wchar_t name[96]{};
    GetWindowTextW(handle, name, 96);
    if (std::wstring(name).find(L"Deck Adventure") != 0) return TRUE;
    *reinterpret_cast<HWND*>(result) = handle;
    return FALSE;
  }

  void UpdateTitle() {
    if (!window_) {
      EnumThreadWindows(GetCurrentThreadId(), FindWindowForThread,
                        reinterpret_cast<LPARAM>(&window_));
    }
    if (!window_) return;
    std::wstring mode = replay_ ? L"回放 " + std::to_wstring(replay_index_) + L"/" +
        std::to_wstring(solution_.actions.size()) : L"手动";
    const wchar_t* phase = L"玩家行动";
    if (state_.phase == deck::Phase::kEnemyPreview) phase = L"敌方预览";
    if (state_.phase == deck::Phase::kWon) phase = L"胜利";
    if (state_.phase == deck::Phase::kLost) phase = L"失败";
    const wchar_t* intent = state_.intent == deck::Intent::kAttack ? L"攻击" : L"防御";
    std::wstring title = L"Deck Adventure | " + mode + L" · " + phase +
        L" | T" + std::to_wstring(state_.turn) + L" HP " +
        std::to_wstring(state_.player_hp) + L" / FOE " +
        std::to_wstring(state_.enemy_hp) + L" / EN " +
        std::to_wstring(state_.energy) + L" | " + intent +
        std::to_wstring(state_.intent_value);
    SetWindowTextW(window_, title.c_str());
  }

  HWND window_ = nullptr;
  Node* page_ = nullptr;
  deck::State state_{};
  deck::solver::SearchResult solution_{};
  std::future<deck::solver::SearchResult> search_;
  bool replay_ = false;
  size_t replay_index_ = 0;
  std::vector<HandSlot> hand_slots_;
  std::vector<string> log_;
  int log_offset_ = 0;
  string notice_;
};
}  // namespace

cocos2d::Scene* NewBattleScene() { return ArenaScene::create(); }
}  // namespace arena
