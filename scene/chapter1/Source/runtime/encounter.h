#pragma once

#include <functional>
#include "battle_hand.h"
#include "battle_inspector.h"
#include "battle_rewards.h"
#include "battle_vitals.h"
#include "chapter/model.h"
#include "chapter/valley.h"
#include "intent_layout.h"
#include "town_hud.h"

namespace market {
struct EnemyProjection {
  Vec2 top;
  Rect body;
};

// A presentation of act::Run. All actions, targets, rewards and settlement go through chapter.
class BattleStage {
 public:
  explicit BattleStage(Node* owner) {
    root_ = Node::create();
    owner->addChild(root_, 12);
    controls_ = Node::create();
    root_->addChild(controls_, 2);
    hand_.Init(root_);
    overlay_ = Node::create();
    root_->addChild(overlay_, 9);
    root_->setCameraMask(kUI, true);
    root_->setVisible(false);
  }

  void Reset() {
    hand_.Clear();
    pile_.Close();
    gallery_.Clear();
    prompt_.Close();
    overlay_->removeAllChildren();
    rewards_.Clear();
    low_energy_ = 0;
    notice_time_ = 0;
    buttons_.clear();
    foe_hits_.clear();
    aimed_ = selected_card_ = target_ = -1;
    page_ = 0;
    dirty_ = true;
  }
  using OnPlay = std::function<void(act::Card,int,int,const act::Fight&)>;
  void OnResolvedPlay(OnPlay fn) { on_play_ = std::move(fn); }
  void Show(bool visible) { root_->setVisible(visible); }
  void Advance(float dt) {
    pulse_time_ += dt;
    hand_.Advance(dt, selected_card_);
    gallery_.Advance(dt, cursor_, pile_);
    rewards_.Advance(dt, hand_.Pointer());
    low_energy_ = std::max(0.f, low_energy_ - dt);
    if (notice_ && notice_time_ > 0) {
      notice_time_ = std::max(0.f, notice_time_ - dt);
      notice_->setOpacity(static_cast<GLubyte>(255 * std::min(1.f, notice_time_ * 3)));
    }
  }
  bool AimingAt(int foe) const { return aimed_ == foe; }
  bool HandReady() const { return hand_.Ready(); }
  bool Inspecting() const { return pile_.Open() || prompt_.Open(); }
  const combat_ui::PileSnapshot& PileContents() const { return pile_; }
  const combat_ui::PotionPrompt& Bottle() const { return prompt_; }
  void SetPotionParty(combat_ui::PotionParty party) {
    if (prompt_.Open()) CancelTarget();
    party_ = std::move(party);
  }
  void Hover(Vec2 p) {
    cursor_ = p;
    if (!Inspecting()) hand_.Hover(p);
  }
  void Scroll(float y) {
    if (!pile_.Open() || y == 0 || pile_.Pages() <= 1) return;
    // Cocos converts a downward GLFW wheel tick to positive Y.
    pile_.Step(y > 0 ? 1 : -1);
    dirty_ = true;
  }
  void BeginPointer(int cmd, Vec2 p) {
    Hover(p);
    if (cmd >= kCard && cmd < kEnemy) hand_.Begin(cmd - kCard, p);
  }
  // Movement is preview only. Re-evaluate the release point even for a
  // fast flick with no intervening move events.
  int ReleasePointer(const act::Run& run, Vec2 p, int down) {
    if (down < kCard || down >= kEnemy) return down == Hit(p) ? down : 0;
    if (!hand_.Pressed() || run.screen != act::Screen::Fight) return 0;
    hand_.Hover(p);
    const int i = hand_.PressIndex();
    const bool drag = hand_.Dragging();
    const bool click = !drag && Hit(p) == down;
    const bool self = hand_.ReleasedOutside();
    hand_.Cancel();
    if (i != down - kCard || !hand_.Selectable(i)) return 0;
    if (click) return down;
    if (!drag) return 0;
    CancelTarget();
    const auto aim = act::Def(run.fight.hand[i].kind).aim;
    if (aim == act::Aim::None) return self ? down : 0;
    if (aim == act::Aim::All) return p.y >= 165 ? down : 0;
    const int cmd = EnemyAt(p);
    if (!cmd || !act::CanSelect(run.fight, {act::Action::Play, i, cmd - kEnemy})) return 0;
    selected_card_ = i;
    return cmd;
  }
  Vec2 EnemyCenter(int index) const {
    for (const auto& button : foe_hits_)
      if (button.command == kEnemy + index) return {button.area.getMidX(), button.area.getMidY()};
    return Vec2::ZERO;
  }
  int EnemyAt(Vec2 point) const {
    for (const auto& button : foe_hits_)
      if (button.area.containsPoint(point)) return button.command;
    return 0;
  }
  int Hit(Vec2 point) const {
    if (!root_->isVisible()) return 0;
    using namespace combat_ui;
    if (pile_.Open()) {
      if (kReturn.containsPoint(point)) return kExitPanel;
      if (pile_.page > 0 && kEarlier.containsPoint(point)) return kPrev;
      if (pile_.page + 1 < pile_.Pages() && kLater.containsPoint(point)) return kNext;
      return kCapture;
    }
    if (prompt_.Open()) {
      if (kConfirm.containsPoint(point)) return kUsePotion;
      if (kCancel.containsPoint(point)) return kExitPanel;
      if (prompt_.Count() > 1 && kLeft.containsPoint(point)) return kPrev;
      if (prompt_.Count() > 1 && kRight.containsPoint(point)) return kNext;
      if (kPopover.containsPoint(point)) return kCapture;
      for (const auto& button : buttons_)
        if (button.command >= kPotion && button.command < kChoice &&
            button.area.containsPoint(point))
          return button.command;
      if (prompt_.Kind() == act::Potion::Fire)
        if (int foe = EnemyAt(point)) return foe;
      return kExitPanel;
    }
    if (rewards_.Visible()) {
      const int reward = rewards_.Hit(point);
      return reward < 0 ? 0 : kChoice + reward;
    }
    if (const int i = hand_.Hit(point); i >= 0) return kCard + i;
    for (const auto& button : buttons_)
      if (button.area.containsPoint(point)) return button.command;
    return EnemyAt(point);
  }
  void Number(act::Run& run, int index) {
    // Ignore physical shortcuts until the finisher reveals the reward.
    if (Inspecting() || !root_->isVisible()) return;
    if (run.screen == act::Screen::Fight)
      Play(run, index);
    else
      Command(run, kChoice + page_ * kPageSize + index);
  }
  void Command(act::Run& run, int cmd) {
    using S = act::Screen;
    if (run.screen == S::Fight) {
      if (cmd == kCapture) return;
      if (cmd == kExitPanel) {
        CancelTarget();
        return;
      }
      if (pile_.Open()) {
        if (cmd == kPrev || cmd == kNext) {
          pile_.Step(cmd == kPrev ? -1 : 1);
          dirty_ = true;
        }
        return;
      }
      if (cmd >= kPotion && cmd < kChoice) {
        const bool repeat = prompt_.Slot() == cmd - kPotion;
        CancelTarget();
        if (!repeat) prompt_.Show(run.fight, cmd - kPotion, target_, party_);
        return;
      }
      if (prompt_.Open()) {
        if (cmd == kPrev || cmd == kNext)
          prompt_.Step(cmd == kPrev ? -1 : 1);
        else if (cmd >= kEnemy && cmd < kPotion)
          prompt_.Select(combat_ui::Recipient::Enemy, cmd - kEnemy);
        else if (cmd == kUsePotion)
          UsePotion(run);
        else
          return;
        dirty_ = true;
        return;
      }
      if (cmd == kInspectDraw || cmd == kInspectDiscard) {
        CancelTarget();
        pile_.Show(run.fight,
                   cmd == kInspectDraw ? combat_ui::Pile::Draw : combat_ui::Pile::Discard);
        return;
      }
      if (cmd >= kCard && cmd < kEnemy) {
        PickCard(run, cmd - kCard);
      } else if (cmd >= kEnemy && cmd < kPotion) {
        const int target = cmd - kEnemy;
        if (target >= int(run.fight.foes.size()) || !run.fight.foes[target].Alive() ||
            run.fight.foes[target].bursting)
          return;
        target_ = target;
        if (selected_card_ >= 0) Play(run, selected_card_);
      } else if (cmd == kEnd) {
        Resolve(run, {act::Action::End});
      }
      if (cmd == kEnd || cmd >= kPotion || run.screen != S::Fight) selected_card_ = -1;
    } else if (cmd == kPrev || cmd == kNext) {
      const int last = std::max(0, (static_cast<int>(act::Choices(run).size()) - 1) / kPageSize);
      page_ = std::clamp(page_ + (cmd == kNext ? 1 : -1), 0, last);
    } else if (cmd >= kChoice && act::Choose(run, cmd - kChoice)) {
      Reset();
    }
    dirty_ = true;
  }
  void CancelTarget() {
    pile_.Close();
    prompt_.Close();
    hand_.Cancel();
    aimed_ = selected_card_ = -1;
    dirty_ = true;
  }
  void Draw(const act::Run& run, const std::vector<EnemyProjection>& projected, Vec2 hero_foot,
            float hero_head) {
    const bool combat = run.screen == act::Screen::Fight;
    if (dirty_) {
      dirty_ = false;
      notice_ = nullptr;
      rewards_.Clear();
      gallery_.Clear();
      overlay_->removeAllChildren();
      controls_->removeAllChildren();
      if (!combat) {
        pile_.Close();
        prompt_.Close();
      }
      controls_->setVisible(!pile_.Open());
      hand_.ShowCards(!pile_.Open());
      controls_->setLocalZOrder(combat ? 2 : 6);
      buttons_.clear();
      foe_panels_.clear();
      panes_ = DrawNode::create();
      controls_->addChild(panes_);
      if (combat) {
        hand_.Open(run.fight, Target(run.fight));
        DrawFight(run);
        tethers_ = DrawNode::create();
        controls_->addChild(tethers_, 2);
        BuildEnemyPanels(run.fight);
      } else if (run.screen == act::Screen::Reward && run.stage == 1) {
        rewards_.Build(controls_, run);
      } else {
        DrawChoices(run);
      }
      hover_ink_ = nullptr;
      if (pile_.Open()) gallery_.Build(overlay_, pile_, run.fight);
      if (prompt_.Open()) {
        combat_ui::BuildPrompt(overlay_, prompt_, int(run.fight.potions.size()));
        hover_ink_ = hand::Brush(overlay_, 10);
      }
      overlay_->setCameraMask(kUI, true);
      controls_->setCameraMask(kUI, true);
    }
    foe_hits_.clear();
    aimed_ = -1;
    if (!combat) return;
    hand_.UpdatePiles(run.fight, draw_, discard_);
    tethers_->clear();
    if (energy_hint_) {
      const float alpha = std::min(1.f, low_energy_ * 4);
      const float phase = 1 - low_energy_;
      energy_hint_->setOpacity(static_cast<GLubyte>(alpha * 255));
      energy_hint_->setPositionY(103 + phase * 9);
      if (alpha > 0)
        tethers_->drawCircle({118, 60}, 30 + 6 * phase, 0, 48, false, {1.f, .23f, .085f, alpha});
    }
    std::vector<size_t> live;
    // Anchor the player meter to the projected feet and keep cards underneath.
    const float meter_y = std::max(142.f, hero_foot.y - 25);
    player_.root->setPosition(std::clamp(hero_foot.x, 74.f, 906.f), meter_y);
    player_.Pulse(pulse_time_);
    float lowest = std::min(hero_foot.y, meter_y - 3), highest = hero_head;
    for (size_t i = 0; i < foe_panels_.size() && i < projected.size(); ++i) {
      if (!foe_panels_[i].root) continue;
      live.push_back(i);
      highest = std::max(highest, projected[i].top.y);
      lowest = std::min(lowest, projected[i].body.getMinY());
    }
    std::stable_sort(live.begin(), live.end(),
                     [&](size_t a, size_t b) { return projected[a].top.x < projected[b].top.x; });
    std::vector<float> heads;
    for (auto i : live) heads.push_back(projected[i].top.x);
    hand_.ReserveActors(lowest);
    const auto row = FitIntents(heads, lowest, highest, 128.f);
    std::vector<Button> panels;
    for (size_t col = 0; col < live.size(); ++col) {
      const auto i = live[col];
      const auto& foe = projected[i];
      const float base = foe.top.y + 5 <= 421 ? foe.top.y + 5 : row.y;
      const Vec2 resolved(row.centers[col], base);
      const int command = kEnemy + static_cast<int>(i);
      if (std::abs(resolved.x - foe.top.x) > 15 || base < foe.top.y) {
        const bool above = base >= foe.top.y;
        const auto from = above ? foe.top : Vec2(foe.body.getMidX(), foe.body.getMinY());
        tethers_->drawSegment(from, resolved + Vec2(0, above ? 0.f : 61.f), .65f, hand::light);
      }
      if (target_ == int(i)) hand::Gem(tethers_, resolved.x, base - 3, 2.8f, hand::light);
      foe_panels_[i].root->setPosition(resolved);
      foe_panels_[i].Pulse(pulse_time_);
      foe_hits_.push_back({foe.body, command});
      panels.push_back({Rect(resolved.x - 63, base - 3, 126, 65), command});
    }
    foe_hits_.insert(foe_hits_.end(), panels.begin(), panels.end());
    if (pile_.Open()) return;
    if (prompt_.Open()) {
      using namespace combat_ui;
      hover_ink_->clear();
      HoverButton(hover_ink_, kConfirm, cursor_);
      HoverButton(hover_ink_, kCancel, cursor_);
      if (prompt_.Count() > 1) {
        HoverButton(hover_ink_, kLeft, cursor_);
        HoverButton(hover_ink_, kRight, cursor_);
      }
      const auto& to = prompt_.Target();
      for (size_t i : live) {
        if (to.kind != Recipient::AllEnemies && !(to.kind == Recipient::Enemy && to.id == int(i)))
          continue;
        const auto& body = projected[i].body;
        FocusOpponent(tethers_, EnemyCenter(int(i)),
                      std::clamp(std::min(body.size.width, body.size.height) * .5f, 16.f, 30.f),
                      pulse_time_);
      }
      return;
    }
    const auto cursor = hand_.Pointer();
    if (!hand_.Dragging()) {
      for (bool left : {true, false}) {
        if (!combat_ui::PileRect(left).containsPoint(cursor)) continue;
        const auto p = left ? hand::kDraw : hand::kDiscard;
        tethers_->drawCircle({p.x, p.y}, 36 + std::sin(pulse_time_ * 6), 0, 52, false, hand::light);
        hand::Gem(tethers_, p.x, p.y + 39, 3.5f, hand::light);
      }
      for (int i = 0; i < int(run.fight.potions.size()); ++i)
        combat_ui::HoverButton(tethers_, combat_ui::PotionRect(i, int(run.fight.potions.size())),
                               cursor);
    }
    const int slot =
        hand_.Pressed() ? (hand_.Dragging() ? hand_.PressIndex() : -1) : selected_card_;
    if (hand_.Selectable(slot) && act::Def(run.fight.hand[slot].kind).aim == act::Aim::Enemy) {
      const int pointed = EnemyAt(cursor);
      const int target = pointed - kEnemy;
      const bool lock = pointed && act::CanSelect(run.fight, {act::Action::Play, slot, target});
      if (lock) {
        aimed_ = target;
        const auto& body = projected[target].body;
        const float radius =
            std::clamp(std::min(body.size.width, body.size.height) * .48f, 16.f, 29.f);
        hand_.Aim(slot, EnemyCenter(target), radius, pulse_time_, player_.root->getPosition());
        for (const auto& panel : panels) {
          if (panel.command != pointed) continue;
          const Vec2 mid(panel.area.getMidX(), panel.area.getMinY());
          tethers_->drawSegment(mid - Vec2(34, 0), mid + Vec2(34, 0), 1.f, {1, .15f, .12f, 1});
        }
      } else {
        hand_.Aim(slot, cursor, 0, pulse_time_, player_.root->getPosition());
      }
    } else if (!hand_.Dragging() && Rect(786, 42, 86, 37).containsPoint(cursor)) {
      hand::Cut(tethers_, 788, 44, 82, 33, 9, {1, .76f, .26f, .25f});
    }
  }
  static constexpr int kEnd = 1, kPrev = 2, kNext = 3, kInspectDraw = 4, kInspectDiscard = 5,
                       kExitPanel = 6, kUsePotion = 7, kCapture = 8, kCard = 10, kEnemy = 30,
                       kPotion = 40, kChoice = 50;
  static constexpr int kPageSize = 6;

 private:
  struct Button {
    Rect area;
    int command;
  };
  int Target(const act::Fight& f) const {
    if (target_ >= 0 && target_ < static_cast<int>(f.foes.size()) && f.foes[target_].Alive() &&
        !f.foes[target_].bursting)
      return target_;
    for (size_t i = 0; i < f.foes.size(); ++i)
      if (f.foes[i].Alive() && !f.foes[i].bursting) return static_cast<int>(i);
    return -1;
  }
  void PickCard(act::Run& run, int i) {
    if (i < 0 || i >= static_cast<int>(run.fight.hand.size())) return;
    const auto aim = act::Def(run.fight.hand[i].kind).aim;
    const act::Action action{act::Action::Play, i, aim == act::Aim::Enemy ? Target(run.fight) : -1};
    if (!act::CanSelect(run.fight, action)) return;
    low_energy_ = 0;
    if (aim == act::Aim::Enemy &&
        (!act::Legal(run.fight, action) ||
         std::count_if(run.fight.foes.begin(), run.fight.foes.end(),
                       [](const auto& e) { return e.Alive() && !e.bursting; }) > 1))
      selected_card_ = selected_card_ == i ? -1 : i;
    else
      Play(run, i);
  }
  void UsePotion(act::Run& run) {
    const auto use = prompt_.Confirm(run.fight, party_);
    if (!use) return;
    if (use->target.kind == combat_ui::Recipient::Ally) {
      // Only the party bridge may commit a remote use. No local fallback.
      if (party_.use_on_ally(run, *use)) {
        low_energy_ = 0;
        notice_time_ = 1.6f;
      }
      return;
    }
    if (use->target.kind == combat_ui::Recipient::Enemy) target_ = use->target.id;
    Resolve(run, {act::Action::Drink, use->slot, use->target.id});
  }
  void Resolve(act::Run& run, act::Action action) {
    const auto old = run.fight.hand;
    const int draw = static_cast<int>(run.fight.draw.size());
    const int swings = run.fight.energy - (run.fight.tangled ? 1 : 0);
    if (!act::CombatAction(run, action)) return;
    if (on_play_ && action.kind == act::Action::Play)
      on_play_(old.at(action.index).kind,int(old.size()),swings,run.fight);
    low_energy_ = 0;
    const auto plan = hand::Resolve(old, draw, action, run.fight);
    hand_.Transition(plan, run.fight, action, Target(run.fight), run.screen != act::Screen::Fight);
    selected_card_ = -1;
    notice_time_ = action.kind == act::Action::Play ? 0.f : 1.6f;
    dirty_ = true;
  }
  void Play(act::Run& run, int i) {
    if (run.screen != act::Screen::Fight || i < 0 || i >= int(run.fight.hand.size())) return;
    const auto aim = act::Def(run.fight.hand[i].kind).aim;
    const act::Action action{act::Action::Play, i, aim == act::Aim::Enemy ? Target(run.fight) : -1};
    if (!act::CanSelect(run.fight, action)) return;
    if (!act::Legal(run.fight, action)) {
      CancelTarget();
      low_energy_ = 1;
      return;
    }
    Resolve(run, action);
  }
  void Panel(Rect r, bool active = false, float opacity = .94f) {
    const Vec2 a(r.getMinX(), r.getMinY()), b(r.getMaxX(), r.getMaxY());
    panes_->drawSolidRect(a, b, Color4F(.065f, .087f, .108f, opacity));
    panes_->drawRect(a, b, active ? Color4F(.95f, .70f, .36f, 1) : Color4F(.29f, .34f, .40f, .96f));
  }
  void Text(std::string value, float size, Vec2 point, float width = 0, bool muted = false) {
    auto* label = PlaceLabel(controls_, value, size, point, {0, .5f},
                             muted ? Color3B(153, 165, 174) : Color3B(251, 232, 196));
    if (width > 0) {
      label->setWidth(width);
      label->enableWrap(true);
    }
  }
  void ButtonAt(Rect r, int command, bool enabled, bool highlight = false) {
    Panel(r, highlight || enabled);
    if (enabled) buttons_.push_back({r, command});
  }
  void BuildEnemyPanels(const act::Fight& fight) {
    for (const auto& foe : fight.foes) {
      if (!foe.Alive()) {
        foe_panels_.push_back({});
        continue;
      }
      auto meter = marks::Health(controls_, foe.hp, foe.max_hp, foe.block, false);
      marks::Caption(meter.root, foe.model->name, {0, 25}, 12, 122, {255, 243, 214}, 1.35f);
      marks::Next(meter.root, marks::Intents(fight, foe));
      marks::Effects(meter, foe, false);
      foe_panels_.push_back(meter);
    }
  }
  void DrawFight(const act::Run& run) {
    using namespace hand;
    const auto& f = run.fight;
    auto* b = panes_;
    player_ = marks::Health(controls_, f.hp, f.max_hp, f.block, true);
    marks::Effects(player_, f, true);
    const auto launch = run.exploration->battle();
    const auto name = launch && launch->chase_mode ? "三级警戒 · 首领追击" : run.encounter->name;
    const bool duplicate = f.foes.size() == 1 && f.foes[0].model->name == name;
    const auto turn = "第 " + std::to_string(f.turn) + " 回合";
    const float reach = duplicate ? 59.f : 116.f;
    Gem(b, 480 - reach, 512, 4, gold);
    Gem(b, 480 + reach, 512, 4, gold);
    if (!duplicate) marks::Caption(controls_, name, {442, 512}, 13, 136, cream, 1.3f);
    marks::Caption(controls_, turn, {duplicate ? 480.f : 551.f, 512}, 13, 72, ochre, 1.3f);
    const char* hint = f.foes.size() == 1 ? act::BossCounterHint(f.foes.front()) : "";
    if (*hint) marks::Caption(controls_, hint, {480, 490}, 13, 265, cream, 1.4f);

    for (int i = 0; i < int(f.potions.size()); ++i) {
      const auto box = combat_ui::PotionRect(i, int(f.potions.size()));
      combat_ui::BottleButton(controls_, box, f.potions[i], i == prompt_.Slot());
      if (act::Legal(f, {act::Action::Drink, i, Target(f)})) buttons_.push_back({box, kPotion + i});
    }
    if (selected_card_ >= 0 || notice_time_ > 0) {
      const bool picking = selected_card_ >= 0;
      auto* label =
          Print(controls_, picking ? "选择目标    右键取消" : f.last, 12, {480, *hint ? 469.f : 478.f}, 420);
      label->enableOutline({22, 16, 13, 255}, 2);
      if (!picking) notice_ = label;
    }
    draw_ = Pile(controls_, kDraw, false);
    discard_ = Pile(controls_, kDiscard, true);
    buttons_.push_back({combat_ui::PileRect(true), kInspectDraw});
    buttons_.push_back({combat_ui::PileRect(false), kInspectDiscard});
    energy_hint_ = nullptr;
    if (low_energy_ > 0) {
      energy_hint_ = Node::create();
      controls_->addChild(energy_hint_, 7);
      energy_hint_->setPosition(118, 103);
      energy_hint_->setCascadeOpacityEnabled(true);
      marks::Caption(energy_hint_, "能量不足", {0, 0}, 14, 110, {255, 194, 134}, 1.5f);
    }
    const Vec2 energy(118, 60);
    Disk(b, energy, 29, ink);
    Disk(b, energy, 27, gold);
    Disk(b, energy, 25, pine);
    b->drawCircle(energy, 22, 0, 48, false, brass);
    for (float x : {91.f, 145.f}) Gem(b, x, 60, 4, light);
    Print(controls_, std::to_string(f.energy), 23, {118, 65}, 40, cream);
    Print(controls_, "能量", 9, {118, 46}, 38, {164, 224, 221});
    const Rect end(786, 42, 86, 37);
    Cut(b, 786, 40, 86, 39, 10, ink);
    Cut(b, 786, 42, 86, 37, 10, gold);
    Cut(b, 788, 44, 82, 33, 9, {.34f, .14f, .085f, 1});
    Cut(b, 790, 46, 78, 29, 7, {.43f, .19f, .105f, 1});
    Print(controls_, "结束回合", 13, {829, 61}, 76);
    buttons_.push_back({end, kEnd});
  }
  void DrawChoices(const act::Run& run) {
    using S = act::Screen;
    const auto& map = *run.exploration;
    const auto choices = act::Choices(run);
    const int rows = std::min(kPageSize, static_cast<int>(choices.size()));
    const float floor = rows > 0 ? std::max(31.f, 335.f - 48.f * (rows - 1)) : 305.f;
    Panel({147, choices.size() > kPageSize ? 31.f : floor, 666,
           513 - (choices.size() > kPageSize ? 31.f : floor)},
          true, .95f);
    std::string title;
    if (run.screen == S::Lost)
      title = "旅程结束";
    else if (run.stage > 1)
      title = "已通关 · " + map.config().nodes.at(map.config().boss).name;
    else if (run.screen == S::Event)
      title = run.event->name;
    else if (run.screen == S::SelectCard)
      title = run.selection == act::Effect::Upgrade ? "升级一张牌" : "移除一张牌";
    else
      title = "选择行动";
    Text(title, 23, {171, 483});
    auto status = run.screen == S::Event ? run.event->story : run.last;
    if (run.stage > 1)
      status = map.chase_victory_bonus() ? "击退了追击的首领，赏金已到账。" : "已击败本章首领。";
    Text(status, 14, {171, 444}, 620);
    Text("生命 " + std::to_string(run.player.hp) + "/" + std::to_string(run.player.max_hp) +
             "   金币 " + std::to_string(run.player.gold) + "   牌组 " +
             std::to_string(run.player.deck.size()) + "   遗物 " +
             std::to_string(run.player.relics.size()) + "   行动力 " +
             std::to_string(map.remaining_ap()),
         13, {171, 407});
    if (run.screen == S::Lost || run.stage > 1) {
      Text("Esc 退出 TownWalk", 16, {171, 341});
      return;
    }
    const int start = page_ * kPageSize;
    for (int i = start; i < std::min(static_cast<int>(choices.size()), start + kPageSize); ++i) {
      const float y = 341.f - 48.f * static_cast<float>(i - start);
      const bool enabled = act::Enabled(run, i);
      ButtonAt({171, y, 618, 43}, kChoice + i, enabled);
      Text(std::to_string(i - start + 1) + "   " + choices[i].title, 14, {183, y + 30}, 590,
           !enabled);
      Text(choices[i].detail, 11, {183, y + 13}, 590, !enabled);
    }
    if (choices.size() > kPageSize) {
      ButtonAt({171, 44, 166, 28}, kPrev, page_ > 0);
      Text("← 上一页", 12, {181, 58});
      ButtonAt({623, 44, 166, 28}, kNext, start + kPageSize < static_cast<int>(choices.size()));
      Text("下一页 →", 12, {633, 58});
    }
  }

  Node* overlay_ = nullptr;
  DrawNode* hover_ink_ = nullptr;
  Vec2 cursor_;
  combat_ui::PileSnapshot pile_;
  combat_ui::PileGallery gallery_;
  combat_ui::PotionPrompt prompt_;
  combat_ui::PotionParty party_;
  OnPlay on_play_;
  hand::Hand hand_;
  rewards::View rewards_;
  Node* energy_hint_ = nullptr;
  float low_energy_ = 0;
  hand::PileView draw_, discard_;
  Label* notice_ = nullptr;
  float notice_time_ = 0;
  Node* root_ = nullptr;
  Node* controls_ = nullptr;
  DrawNode* panes_ = nullptr;
  DrawNode* tethers_ = nullptr;
  std::vector<Button> buttons_, foe_hits_;
  marks::Meter player_;
  std::vector<marks::Meter> foe_panels_;
  float pulse_time_ = 0;
  int aimed_ = -1;
  int selected_card_ = -1, target_ = -1, page_ = 0;
  bool dirty_ = true;
};
}  // namespace market
