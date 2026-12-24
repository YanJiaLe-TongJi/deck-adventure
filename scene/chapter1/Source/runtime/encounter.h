#pragma once

#include "chapter/model.h"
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
    root_->setCameraMask(kUI, true);
    root_->setVisible(false);
  }

  void Reset() {
    selected_card_ = target_ = -1;
    page_ = 0;
    dirty_ = true;
  }
  void Show(bool visible) { root_->setVisible(visible); }
  int Hit(Vec2 point) const {
    for (const auto& button : buttons_)
      if (button.area.containsPoint(point)) return button.command;
    for (const auto& button : foe_hits_)
      if (button.area.containsPoint(point)) return button.command;
    return 0;
  }
  void Number(act::Run& run, int index) {
    if (run.screen == act::Screen::Fight)
      Play(run, index);
    else
      Command(run, kChoice + page_ * kPageSize + index);
  }
  void Command(act::Run& run, int cmd) {
    using S = act::Screen;
    if (run.screen == S::Fight) {
      if (cmd >= kCard && cmd < kEnemy) {
        PickCard(run, cmd - kCard);
      } else if (cmd >= kEnemy && cmd < kPotion) {
        target_ = cmd - kEnemy;
        if (selected_card_ >= 0) Play(run, selected_card_);
      } else if (cmd >= kPotion && cmd < kChoice) {
        act::CombatAction(run, {act::Action::Drink, cmd - kPotion, Target(run.fight)});
      } else if (cmd == kEnd) {
        act::CombatAction(run, {act::Action::End});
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
    selected_card_ = -1;
    dirty_ = true;
  }
  void Draw(const act::Run& run, const std::vector<EnemyProjection>& projected, float hero_foot,
            float hero_head) {
    const bool combat = run.screen == act::Screen::Fight;
    if (dirty_) {
      dirty_ = false;
      controls_->removeAllChildren();
      buttons_.clear();
      foe_panels_.clear();
      panes_ = DrawNode::create();
      controls_->addChild(panes_);
      if (combat) {
        DrawFight(run);
        tethers_ = DrawNode::create();
        controls_->addChild(tethers_, 2);
        BuildEnemyPanels(run.fight);
      } else {
        DrawChoices(run);
      }
      controls_->setCameraMask(kUI, true);
    }
    foe_hits_.clear();
    if (!combat) return;
    tethers_->clear();
    std::vector<size_t> live;
    float lowest = hero_foot, highest = hero_head;
    for (size_t i = 0; i < foe_panels_.size() && i < projected.size(); ++i) {
      if (!foe_panels_[i]) continue;
      live.push_back(i);
      highest = std::max(highest, projected[i].top.y);
      lowest = std::min(lowest, projected[i].body.getMinY());
    }
    std::stable_sort(live.begin(), live.end(),
                     [&](size_t a, size_t b) { return projected[a].top.x < projected[b].top.x; });
    std::vector<float> heads;
    for (auto i : live) heads.push_back(projected[i].top.x);
    const auto row = FitIntents(heads, lowest, highest);
    std::vector<Button> panels;
    for (size_t col = 0; col < live.size(); ++col) {
      const auto i = live[col];
      const auto& foe = projected[i];
      const Vec2 resolved(row.centers[col], row.y);
      const bool above = row.y >= foe.top.y;
      const Vec2 from = above ? foe.top : Vec2(foe.body.getMidX(), foe.body.getMinY());
      const Vec2 to = resolved + Vec2(0, above ? 2.f : 61.f);
      tethers_->drawSegment(from, to, .65f, {.95f, .71f, .43f, .70f});
      foe_panels_[i]->setPosition(resolved);
      const int command = kEnemy + static_cast<int>(i);
      foe_hits_.push_back({foe.body, command});
      panels.push_back({Rect(resolved.x - 76, row.y, 152, 61), command});
    }
    foe_hits_.insert(foe_hits_.end(), panels.begin(), panels.end());
  }
  static constexpr int kEnd = 1, kPrev = 2, kNext = 3, kCard = 10, kEnemy = 30, kPotion = 40,
                       kChoice = 50;
  static constexpr int kPageSize = 6;

 private:
  struct Button {
    Rect area;
    int command;
  };
  int Target(const act::Fight& f) const {
    if (target_ >= 0 && target_ < static_cast<int>(f.foes.size()) && f.foes[target_].Alive())
      return target_;
    for (size_t i = 0; i < f.foes.size(); ++i)
      if (f.foes[i].Alive()) return static_cast<int>(i);
    return -1;
  }
  void PickCard(act::Run& run, int i) {
    if (i < 0 || i >= static_cast<int>(run.fight.hand.size())) return;
    const auto aim = act::Def(run.fight.hand[i].kind).aim;
    if (aim == act::Aim::Enemy && std::count_if(run.fight.foes.begin(), run.fight.foes.end(),
                                                [](const auto& e) { return e.Alive(); }) > 1)
      selected_card_ = selected_card_ == i ? -1 : i;
    else
      Play(run, i);
  }
  void Play(act::Run& run, int i) {
    if (run.screen == act::Screen::Fight &&
        act::CombatAction(run, {act::Action::Play, i, Target(run.fight)})) {
      selected_card_ = -1;
    }
    dirty_ = true;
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
    for (size_t i = 0; i < fight.foes.size(); ++i) {
      const auto& foe = fight.foes[i];
      if (!foe.Alive()) {
        foe_panels_.push_back(nullptr);
        continue;
      }
      auto* panel = Node::create();
      controls_->addChild(panel, 3);
      foe_panels_.push_back(panel);
      auto* brush = DrawNode::create();
      panel->addChild(brush);
      const bool active = Target(fight) == static_cast<int>(i);
      brush->drawSolidRect({-76, 2}, {76, 61}, {.078f, .064f, .056f, .92f});
      brush->drawRect({-76, 2}, {76, 61},
                      active ? Color4F(.93f, .68f, .36f, 1) : Color4F(.36f, .30f, .24f, 1));
      brush->drawSolidRect({-66, 34}, {66, 39}, {.26f, .12f, .10f, 1});
      brush->drawSolidRect({-66, 34}, {-66 + 132.f * foe.hp / foe.max_hp, 39},
                           {.79f, .28f, .22f, 1});
      PlaceLabel(panel, foe.model->name, 11, {-66, 51});
      PlaceLabel(panel,
                 std::to_string(foe.hp) + "/" + std::to_string(foe.max_hp) + "   盾 " +
                     std::to_string(foe.block),
                 9, {67, 25}, {1, .5f});
      const auto status = act::EnemyStatus(foe);
      if (!status.empty()) {
        auto* text = PlaceLabel(panel, status, 8, {-66, 25});
        text->setDimensions(77, 13);
        text->setOverflow(Label::Overflow::SHRINK);
      }
      auto* intent = PlaceLabel(panel, act::IntentText(fight, foe), 10, {-66, 12}, {0, .5f},
                                Color3B(255, 193, 109));
      intent->setDimensions(134, 14);
      intent->setOverflow(Label::Overflow::SHRINK);
    }
  }
  void DrawFight(const act::Run& run) {
    const auto& f = run.fight;
    Panel({18, 490, 670, 35});
    Text(run.encounter->name + "    /    第 " + std::to_string(f.turn) + " 回合", 15, {31, 508});
    Text("生命 " + std::to_string(f.hp) + "/" + std::to_string(f.max_hp) + "   格挡 " +
             std::to_string(f.block),
         13, {422, 508});
    const auto launch = run.exploration->battle();
    if (launch && launch->chase_mode) Text("三级警戒   /   督军追击", 12, {714, 508});
    Panel({16, 10, 928, 139}, false, .90f);
    Text(selected_card_ >= 0 ? "点击敌军立牌选择目标（Esc 取消）" : f.last, 12, {28, 137}, 890);
    const float w = std::min(170.f, 907.f / std::max(1, static_cast<int>(f.hand.size())));
    for (size_t i = 0; i < f.hand.size(); ++i) {
      const float x = 26 + w * static_cast<float>(i);
      const auto c = f.hand[i];
      const bool enabled = act::Legal(f, {act::Action::Play, static_cast<int>(i), Target(f)});
      ButtonAt({x, 49, w - 5, 71}, kCard + static_cast<int>(i), enabled,
               selected_card_ == static_cast<int>(i));
      Text(std::to_string((i + 1) % 10) + "  " + act::Name(c), w < 110 ? 11 : 13, {x + 5, 106},
           w - 30, !enabled);
      Text(act::Def(c.kind).cost < 0 ? "X" : std::to_string(act::Cost(f, c)), 11,
           {x + w - 21, 106});
      Text(act::Description(c), 10, {x + 5, 75}, w - 15, !enabled);
    }
    Text("能量  " + std::to_string(f.energy), 14, {29, 29});
    for (size_t i = 0; i < f.potions.size(); ++i) {
      const float x = 124 + 154.f * static_cast<float>(i);
      ButtonAt({x, 15, 146, 28}, kPotion + static_cast<int>(i),
               act::Legal(f, {act::Action::Drink, static_cast<int>(i), Target(f)}));
      Text(act::Name(f.potions[i]), 12, {x + 9, 29});
    }
    ButtonAt({758, 15, 175, 28}, kEnd, true);
    Text("空格   ·   结束回合", 13, {775, 29});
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
      title = "第一章通关 · 雪线北关";
    else if (run.screen == S::Event)
      title = run.event->name;
    else if (run.screen == S::SelectCard)
      title = run.selection == act::Effect::Upgrade ? "升级一张牌" : "移除一张牌";
    else
      title = map.phase() == exploration::Phase::kEvent ? "选取一张牌" : "战利品 · 三选一";
    Text(title, 23, {171, 483});
    auto status = run.screen == S::Event ? run.event->story : run.last;
    if (run.screen == S::Reward && run.loot.potion != act::Potion::Count &&
        status.find(act::Name(run.loot.potion)) == std::string::npos)
      status += " · 获得 " + std::string(act::Name(run.loot.potion));
    if (run.stage > 1)
      status =
          map.chase_victory_bonus() ? "巴洛克拦截失败，追击赏金已到账。" : "北关的道路已经打通。";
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

  Node* root_ = nullptr;
  Node* controls_ = nullptr;
  DrawNode* panes_ = nullptr;
  DrawNode* tethers_ = nullptr;
  std::vector<Button> buttons_, foe_hits_;
  std::vector<Node*> foe_panels_;
  int selected_card_ = -1, target_ = -1, page_ = 0;
  bool dirty_ = true;
};
}  // namespace market
