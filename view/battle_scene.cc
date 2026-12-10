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
#include <string_view>
#include <string>
#include <utility>
#include <vector>

#include "core/battle.h"
#include "solver/solver.h"
#include "view/adventure_art.h"
#include "view/battle_motion.h"
#include "view/page_transition.h"
#include "view/presentation3d/visual_registry.h"
#include "view/presentation3d/world.h"
#include "view/pile_browser.h"
#include "view/ui.h"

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

using namespace ui;

const Rect kDrawPile(9, 9, 39, 15), kDiscardPile(51, 9, 39, 15);
const Rect kPrimary(536, 11, 96, 22);
const Rect kSolver(536, 337, 48, 16), kRestart(587, 337, 45, 16);
const Rect kJournal(486, 337, 47, 16);
const Rect kLogOlder(574, 294, 21, 15), kLogNewer(600, 294, 21, 15);
const Rect kBattleArea(82, 104, 476, 175);
constexpr int kCardWidth = 40, kCardHeight = 50;

struct HandSlot {
  Node* face;
  Node* detail;
  Rect bounds;
  int card;
};

void Chip(Node* layer, DrawNode* pen, const Rect& box, const string& label,
          unsigned color = kWhite, unsigned edge = 0x716247) {
  Panel(pen, int(box.origin.x), int(box.origin.y), int(box.size.width), int(box.size.height),
        0x252329, edge);
  Text(layer, label, int(box.getMidX()), int(box.getMidY()), 8, color, Align::kCenter);
}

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
    world_ = presentation3d::World3D::Attach(this);
    if (!world_) return false;
    world_->SetStage(presentation3d::Stage::kBattle);
    world_->SetBattleArea(kBattleArea);
    page_ = Node::create();
    addChild(page_);
    auto* touch = cocos2d::EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (ui::PageTurning(this)) return false;
      press_ = t->getLocation();
      pressed_ = -1;
      if (piles_.Visible() || kDrawPile.containsPoint(press_) || kDiscardPile.containsPoint(press_))
        return true;
      if (!replay_ && !search_.valid() && state_.phase == deck::Phase::kPlayer)
        for (auto& slot : hand_slots_)
          if (slot.bounds.containsPoint(press_)) pressed_ = slot.card;
      dragging_ = false;
      return true;
    };
    touch->onTouchMoved = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (pressed_ < 0) return;
      pointer_ = t->getLocation();
      if (!dragging_ && pointer_.y > press_.y + 12) {
        dragging_ = true;
        auto card = std::find_if(state_.hand.begin(), state_.hand.end(),
                                 [this](auto& item) { return item.id == pressed_; });
        if (card == state_.hand.end()) {
          pressed_ = -1;
          return;
        }
        drag_enemy_ = deck::CardTarget(card->kind) == deck::kEnemyId;
        if (drag_enemy_) {
          armed_ = pressed_;
          origin_ = {press_.x, kCardHeight + 6.f};
          Redraw();
        }
      }
      if (dragging_ && !drag_enemy_)
        for (auto& slot : hand_slots_)
          if (slot.card == pressed_) {
            motion::Pose(slot.face, pointer_, 0, 1.18f, false);
            slot.face->setLocalZOrder(18);
          }
    };
    touch->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event*) {
      if (ui::PageTurning(this)) return;
      auto pos = t->getLocation();
      if (dragging_) {
        int card = pressed_;
        dragging_ = false;
        pressed_ = -1;
        if (card >= 0 && (drag_enemy_ ? PointsAtEnemy(pos) : pos.y > kCardHeight + 14))
          Play(card);
        else
          CancelAim();
      } else {
        pressed_ = -1;
        Click(pos);
      }
    };
    touch->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) {
      pressed_ = -1;
      if (dragging_) CancelAim();
      dragging_ = false;
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    auto* mouse = cocos2d::EventListenerMouse::create();
    mouse->onMouseMove = [this](cocos2d::EventMouse* e) {
      if (piles_.Visible()) return;
      pointer_ = {e->getCursorX(), e->getCursorY()};
      if (armed_ < 0 && !dragging_) {
        int focus = -1;
        for (int i = 0; i < int(hand_slots_.size()); ++i)
          if (hand_slots_[i].bounds.containsPoint(pointer_)) focus = i;
        if (focus < 0 && hovered_slot_ >= 0 &&
            hand_slots_[hovered_slot_].face->getBoundingBox().containsPoint(pointer_))
          focus = hovered_slot_;
        if (focus != hovered_slot_) {
          hovered_slot_ = focus;
          for (int i = 0; i < int(hand_slots_.size()); ++i) {
            auto& slot = hand_slots_[i];
            motion::Fan(slot.face, {slot.bounds.getMidX(), slot.bounds.getMidY()}, i,
                        int(hand_slots_.size()), focus, true);
            slot.detail->setVisible(i == focus);
          }
        }
      }
    };
    mouse->onMouseUp = [this](cocos2d::EventMouse* e) {
      if (!piles_.Visible() && armed_ >= 0 && e->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT)
        CancelAim();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* keyboard = cocos2d::EventListenerKeyboard::create();
    keyboard->onKeyReleased = [this](cocos2d::EventKeyboard::KeyCode key,
                                     cocos2d::Event*) { Key(key); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);
    Restart();
    scheduleUpdate();
    return true;
  }

  void onEnterTransitionDidFinish() override {
    Scene::onEnterTransitionDidFinish();
    ui::Shutter(this, true, [this] { UpdateTitle(); });
  }

  void update(float dt) override {
    UpdateAnchors();
    if (piles_.Visible()) {
      world_->Highlight(-1);
      return;
    }
    world_->Highlight(PointsAtEnemy(pointer_) ? deck::kEnemyId : -1);
    if (aim_ && !ui::PageTurning(this)) {
      aim_time_ += dt;
      PaintAim();
    }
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
    world_->Skip();
    world_->SetActors({});
    state_ = deck::NewBattle(kSeed);
    armed_ = -1;
    dealing_ = true;
    log_.clear();
    AddLog("开局 42 · 战斗开始");
    notice_.clear();
    Redraw();
  }

  void BeginPlayback() {
    world_->Skip();
    world_->SetActors({});
    state_ = deck::NewBattle(kSeed);
    armed_ = -1;
    dealing_ = true;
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
    armed_ = -1;
    if (solution_.won) { BeginPlayback(); return; }
    notice_ = "正在从固定开局寻找胜线";
    const auto opening = deck::NewBattle(kSeed);
    search_ = std::async(std::launch::async, [opening] {
      return deck::solver::FindWin(opening);
    });
    Redraw();
  }

  bool Commit(deck::Action action) {
    const int turn = state_.turn;
    const auto intent = state_.intent;
    int picture = -1;
    std::string visual_key;
    bool deals_damage = false;
    Vec2 from;
    Node* played_face = nullptr;
    if (action.kind == Kind::kPlay) {
      for (size_t i = 0; i < state_.hand.size() && i < hand_slots_.size(); ++i)
        if (state_.hand[i].id == action.card_id) {
          auto kind = state_.hand[i].kind;
          picture = TrainingPicture(kind);
          visual_key = "training.card." + std::to_string(static_cast<int>(kind));
          deals_damage = kind == deck::CardKind::kStrike;
          played_face = hand_slots_[i].face;
          from = played_face->getPosition();
        }
    }
    const int old_player = state_.player_hp, old_enemy = state_.enemy_hp;
    const auto result = deck::Apply(state_, action);
    if (!result.ok) {
      notice_ = result.error;
      AddLog(result.error);
      return false;
    }
    armed_ = -1;
    const int enemy_loss = old_enemy - state_.enemy_hp;
    const int player_loss = old_player - state_.player_hp;
    if (action.kind == Kind::kPlay) {
      const auto& cue = p3d::CardAction(visual_key);
      const int damage = deals_damage ? enemy_loss : -1;
      world_->Play(deck::kPlayerId, action.target, cue.action, cue.vfx, damage);
    } else if (action.kind == Kind::kAdvanceEnemy) {
      const bool attack = intent == deck::Intent::kAttack;
      const auto& cue = p3d::IntentAction(attack ? "Attack" : "Guard");
      world_->Play(deck::kEnemyId, attack ? deck::kPlayerId : deck::kEnemyId,
                   cue.action, cue.vfx, attack ? player_loss : -1);
    } else if (enemy_loss > 0) {
      world_->Play(deck::kEnemyId, deck::kEnemyId, "Hit", p3d::StatusVisual("poison").vfx,
                   enemy_loss);
    }
    if (picture >= 0) motion::Cast(this, picture, from, played_face, {kDiscardPile.getMidX(), kDiscardPile.getMidY()});
    if (state_.turn != turn) dealing_ = true;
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
    if (piles_.Visible()) {
      piles_.Click(point);
      UpdateTitle();
      return;
    }
    if (kDrawPile.containsPoint(point) || kDiscardPile.containsPoint(point)) {
      piles_.Open(this, kDrawPile.containsPoint(point) ? Pile::Draw : Pile::Discard,
                  state_.draw, state_.discard, [](const deck::Card& card) {
                    return PileFace{card.id, TrainingPicture(card.kind), deck::CardCost(card.kind),
                                    deck::CardName(card.kind),
                                    card.kind == deck::CardKind::kStrike ? "攻击" : "技能",
                                    deck::CardText(card.kind), CardTint(card.kind)};
                  });
      UpdateTitle();
      return;
    }
    if (armed_ >= 0 && PointsAtEnemy(point)) {
      Play(armed_);
      return;
    }
    if (kJournal.containsPoint(point)) { ToggleJournal(); return; }
    if (journal_open_ && kLogOlder.containsPoint(point)) { Scroll(6); return; }
    if (journal_open_ && kLogNewer.containsPoint(point)) { Scroll(-6); return; }
    if (search_.valid()) return;
    if (kRestart.containsPoint(point)) { Restart(); return; }
    if (kSolver.containsPoint(point)) { RequestSolve(); return; }
    if (kPrimary.containsPoint(point)) { Primary(); return; }
    for (const auto slot : hand_slots_) {
      if (!slot.bounds.containsPoint(point) &&
          !(hovered_slot_ >= 0 && slot.card == hand_slots_[hovered_slot_].card &&
            slot.face->getBoundingBox().containsPoint(point)))
        continue;
      if (replay_ || state_.phase != deck::Phase::kPlayer) return;
      if (armed_ == slot.card) {
        CancelAim();
        return;
      }
      auto found = std::find_if(state_.hand.begin(), state_.hand.end(),
                                [&](const deck::Card& card) { return card.id == slot.card; });
      if (found == state_.hand.end()) return;
      if (deck::CardTarget(found->kind) != deck::kEnemyId ||
          state_.energy < deck::CardCost(found->kind)) {
        Play(slot.card);
        return;
      }
      armed_ = slot.card;
      origin_ = {slot.bounds.getMidX(), slot.bounds.getMaxY()};
      pointer_ = point;
      notice_ = "点击守卫出牌，右键或 Esc 取消";
      Redraw();
      return;
    }
  }

  void Key(cocos2d::EventKeyboard::KeyCode key) {
    using K = cocos2d::EventKeyboard::KeyCode;
    if (ui::PageTurning(this)) return;
    if (piles_.Visible()) {
      piles_.Key(key);
      UpdateTitle();
      return;
    }
    if (armed_ >= 0 && key == K::KEY_ESCAPE) {
      CancelAim();
      return;
    }
    if (armed_ >= 0 && key == K::KEY_ENTER) {
      Play(armed_);
      return;
    }
    if (key == K::KEY_ESCAPE) {
      ui::Shutter(this, false, [] { cocos2d::Director::getInstance()->popScene(); });
      return;
    }
    if (key == K::KEY_TAB) {
      world_->Skip();
      return;
    }
    if (key == K::KEY_F) {
      fast_playback_ = !fast_playback_;
      world_->SetPlaybackSpeed(fast_playback_ ? 2.0f : 1.0f);
      Redraw();
      return;
    }
    if (key == K::KEY_L) { ToggleJournal(); return; }
    if (key == K::KEY_UP_ARROW) { journal_open_ = true; Scroll(6); return; }
    if (key == K::KEY_DOWN_ARROW) { journal_open_ = true; Scroll(-6); return; }
    if (search_.valid()) return;
    if (key == K::KEY_R) { Restart(); return; }
    if (key == K::KEY_S) { RequestSolve(); return; }
    if (key == K::KEY_SPACE || key == K::KEY_ENTER) { Primary(); return; }
    const int slot = static_cast<int>(key) - static_cast<int>(K::KEY_1);
    if (slot >= 0 && slot < static_cast<int>(hand_slots_.size()))
      Play(hand_slots_[slot].card);
  }

  bool PointsAtEnemy(Vec2 point) const {
    return state_.enemy_hp > 0 && point.y > kCardHeight + 14 &&
           !(journal_open_ && Rect(478, 139, 150, 175).containsPoint(point)) &&
           world_->PickActor(point) == deck::kEnemyId;
  }

  void ToggleJournal() {
    journal_open_ = !journal_open_;
    Redraw();
  }

  void UpdateAnchors() {
    if (hero_tag_) hero_tag_->setPosition(world_->HeadPoint(deck::kPlayerId));
    if (enemy_tag_) enemy_tag_->setPosition(world_->HeadPoint(deck::kEnemyId));
    if (enemy_detail_) enemy_detail_->setVisible(armed_ >= 0 || PointsAtEnemy(pointer_));
  }

  void DrawArena(DrawNode*& c) {
    world_->SetActors({{deck::kPlayerId, "hero", true, state_.player_hp > 0},
                       {deck::kEnemyId, "CUBEX_CONSTRUCT", false, state_.enemy_hp > 0}});
    hero_tag_ = DrawNode::create();
    enemy_tag_ = DrawNode::create();
    page_->addChild(hero_tag_);
    page_->addChild(enemy_tag_);
    Meter(hero_tag_, -13, 1, 26, state_.player_hp, state_.player_max_hp, 0xb2d19c);
    Meter(enemy_tag_, -13, 1, 26, state_.enemy_hp, state_.enemy_max_hp, 0xe3966e);
    const bool attack = state_.intent == deck::Intent::kAttack;
    Chip(enemy_tag_, enemy_tag_, {-13, 7, 26, 11},
         string(attack ? "攻 " : "盾 ") + std::to_string(state_.intent_value),
         attack ? kAmber : kGreen);
    enemy_detail_ = DrawNode::create();
    enemy_tag_->addChild(enemy_detail_);
    string details = "守卫  " + std::to_string(state_.enemy_hp) + "/" + std::to_string(state_.enemy_max_hp) +
                     "    盾 " + std::to_string(state_.enemy_block) + "   毒 " + std::to_string(state_.enemy_poison);
    Chip(enemy_detail_, enemy_detail_, {-48, 21, 96, 14}, details);
    hero_tag_->setVisible(state_.player_hp > 0);
    enemy_tag_->setVisible(state_.enemy_hp > 0);
    UpdateAnchors();
    if (Terminal()) {
      const bool won = state_.phase == deck::Phase::kWon;
      Panel(c, 268, 161, 104, 39, 0x172129, won ? 0x75ac92 : 0xae7969);
      Text(page_, won ? "战斗胜利" : "战斗失败", 320, 186, 14,
           won ? kGreen : kRed, Align::kCenter);
      Text(page_, replay_ ? "胜线回放" : "手动战斗", 320, 170, 8, kMute, Align::kCenter);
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

  void DrawHand(DrawNode*& c) {
    const int count = static_cast<int>(state_.hand.size());
    hovered_slot_ = -1;
    hand_slots_.clear();
    Chip(page_, c, kDrawPile, "抽 " + std::to_string(state_.draw.size()), kAmber);
    Chip(page_, c, kDiscardPile, "弃 " + std::to_string(state_.discard.size()), kMute);
    Chip(page_, c, {9, 27, 81, 15}, "能量   " + std::to_string(state_.energy) + " / " +
         std::to_string(state_.max_energy), kAmber);
    const int gap = 5;
    const int start = (640 - count * kCardWidth - std::max(0, count - 1) * gap) / 2;
    for (int i = 0; i < count; ++i) {
      const auto& card = state_.hand[i];
      const int x = start + i * (kCardWidth + gap);
      const int y = 5;
      auto* face = motion::Face(page_, x, y, kCardWidth, kCardHeight);
      auto* paint = DrawNode::create();
      face->addChild(paint);
      const auto color = CardTint(card.kind);
      const int cost = deck::CardCost(card.kind);
      const bool active = state_.phase == deck::Phase::kPlayer && state_.energy >= cost;
      Panel(paint, 0, 0, kCardWidth, kCardHeight, 0x211e23, active ? color : kEdge);
      CardPicture(paint, TrainingPicture(card.kind), 2, 13, kCardWidth - 4, kCardHeight - 15);
      Panel(paint, 1, kCardHeight - 12, 11, 11, 0x382c2b, color);
      Text(face, std::to_string(cost), 7, kCardHeight - 6, 8, kAmber, Align::kCenter);
      Text(face, deck::CardName(card.kind), kCardWidth / 2, 7, 8, active ? kWhite : kMute, Align::kCenter);
      auto* detail = DrawNode::create();
      face->addChild(detail, 4);
      const auto lines = Wrapped(deck::CardText(card.kind), 96, 8);
      const int bottom = kCardHeight + 2;
      Panel(detail, kCardWidth / 2 - 53, bottom, 106, 5 + int(lines.size()) * 10, 0x282427, color);
      for (int j = 0; j < int(lines.size()); ++j)
        Text(detail, lines[j], kCardWidth / 2, bottom + 8 + int(lines.size() - 1 - j) * 10, 8,
             kWhite, Align::kCenter);
      detail->setVisible(armed_ == card.id);
      motion::Fan(face, face->getPosition(), i, count, armed_ == card.id ? i : -1, false);
      if (dealing_) motion::Deal(face, {kDrawPile.getMidX(), kDrawPile.getMidY()}, i, isRunning() ? 0.f : .15f);
      if (replay_ && replay_index_ < solution_.actions.size()) {
        const auto& next = solution_.actions[replay_index_];
        if (next.kind == Kind::kPlay && next.card_id == card.id)
          Text(face, "下一步", kCardWidth / 2, kCardHeight + 6, 8, kGreen, Align::kCenter);
      }
      hand_slots_.push_back({face, detail, Rect(float(x), y, kCardWidth, kCardHeight), card.id});
    }
  }

  void Redraw() {
    aim_ = nullptr;
    page_->removeAllChildren();
    auto* c = DrawNode::create();
    page_->addChild(c);
    Chip(page_, c, {8, 337, 142, 16},
         "训练场    生命 " + std::to_string(state_.player_hp) + "/" +
         std::to_string(state_.player_max_hp) + "    盾 " + std::to_string(state_.player_block),
         kWhite);
    Chip(page_, c, {278, 337, 84, 16}, (replay_ ? "回放" : "回合") +
         string("   ") + std::to_string(state_.turn) + (fast_playback_ ? "    2×" : "    1×"), kAmber);
    Chip(page_, c, kJournal, journal_open_ ? "收起  L" : "日志  L", kMute);
    DrawArena(c);
    if (journal_open_) {
      DrawJournal(c);
      Text(page_, "试剂瓶 · 每次施毒获盾", 487, 152, 8, p3d::RelicVisual("vial").color);
    }
    DrawHand(c);
    dealing_ = false;
    if (armed_ >= 0) {
      aim_ = DrawNode::create();
      page_->addChild(aim_, 22);
      PaintAim();
    }
    string primary;
    if (replay_) primary = replay_index_ == solution_.actions.size() ? "再看一次" :
        "下一步  " + std::to_string(replay_index_ + 1) + " / " +
        std::to_string(solution_.actions.size());
    else if (Terminal()) primary = "再战一场  [空格]";
    else if (state_.phase == deck::Phase::kEnemyPreview) primary = "执行敌方行动  [空格]";
    else primary = "结束回合  [空格]";
    Chip(page_, c, kPrimary, primary, kAmber, 0xad8050);
    Chip(page_, c, kSolver, search_.valid() ? "推演中" : "推演  S", kGreen);
    Chip(page_, c, kRestart, "重开  R", kMute);
    if (!notice_.empty()) {
      int width = 12;
      for (const unsigned char ch : notice_) {
        if (ch < 128) width += 5;
        else if ((ch & 0xc0) != 0x80) width += 8;
      }
      width = std::clamp(width, 50, 340);
      Chip(page_, c, {320.f - width * .5f, 318, float(width), 13}, notice_, kAmber, 0x60523c);
    }
    UpdateTitle();
  }

  static BOOL CALLBACK FindWindowForThread(HWND handle, LPARAM result) {
    wchar_t name[96]{};
    GetWindowTextW(handle, name, 96);
    if (std::wstring(name).find(L"Deck Adventure") != 0) return TRUE;
    *reinterpret_cast<HWND*>(result) = handle;
    return FALSE;
  }

  void UpdateTitle() {
    if (!isRunning()) return;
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
    if (piles_.Visible())
      title += std::wstring(piles_.ShowingDraw() ? L" · 抽牌堆 " : L" · 弃牌堆 ") +
               std::to_wstring(piles_.Total());
    if (journal_open_) title += L" · 日志";
    if (armed_ >= 0) title += L" · 选择目标";
    if (gui_test_) {
      const auto box = world_->ActorBounds(deck::kEnemyId);
      title += L" pick=" + std::to_wstring(static_cast<int>(box.getMidX())) + L"," +
               std::to_wstring(static_cast<int>(box.getMidY()));
    }
    SetWindowTextW(window_, title.c_str());
  }

  static int TrainingPicture(deck::CardKind kind) {
    return kind == deck::CardKind::kStrike ? 0 : kind == deck::CardKind::kGuard ? 1 : int(act::Card::Count);
  }
  void PaintAim() {
    if (dragging_ && !drag_enemy_) {
      aim_->clear();
      aim_->removeAllChildren();
      return;
    }
    const auto target = PointsAtEnemy(pointer_) ? world_->ActorBounds(deck::kEnemyId) : Rect::ZERO;
    motion::Aim(aim_, origin_, pointer_, aim_time_, target);
    motion::DamagePreview(aim_, target, armed_, [this] {
      auto preview = state_;
      if (!deck::Apply(preview, {Kind::kPlay, armed_, deck::kEnemyId}).ok) return -1;
      return state_.enemy_hp - preview.enemy_hp;
    });
  }
  void CancelAim() {
    pressed_ = armed_ = -1;
    dragging_ = false;
    notice_.clear();
    Redraw();
  }
  presentation3d::World3D* world_ = nullptr;
  DrawNode* hero_tag_ = nullptr;
  DrawNode* enemy_tag_ = nullptr;
  DrawNode* enemy_detail_ = nullptr;
  bool journal_open_ = false;
  bool fast_playback_ = false;
  const bool gui_test_ = std::wstring_view(GetCommandLineW()).find(L"--gui-test") != std::wstring_view::npos;
  int armed_ = -1, hovered_slot_ = -1, pressed_ = -1;
  Vec2 press_{};
  bool dragging_ = false, drag_enemy_ = false;
  Vec2 pointer_{}, origin_{};
  float aim_time_ = 0;
  bool dealing_ = false;
  PileBrowser piles_;
  DrawNode* aim_ = nullptr;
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
