#pragma once
#include "core/battle.h"
#include "chapter_backdrop.h"

namespace market {
enum class BattleBackground { kMarket, kChapter };
enum class MoveFx { kNone, kStrike, kGuard, kVenom, kEnemyStrike, kEnemyGuard };

class Encounter {
 public:
  void Start(uint64_t seed) {
    state_ = deck::NewBattle(seed);
    message_ = "哥布林士兵挡住了去路。";
    fx_ = MoveFx::kNone;
    anim_ = 0;
    response_ = 0;
  }
  const deck::State& state() const { return state_; }
  const std::string& message() const { return message_; }
  MoveFx fx() const { return fx_; }
  float progress() const { return 1.f - anim_ / kDuration; }
  bool finished() const {
    return state_.phase == deck::Phase::kWon || state_.phase == deck::Phase::kLost;
  }
  void Play(size_t slot) {
    if (state_.phase != deck::Phase::kPlayer || slot >= state_.hand.size()) return;
    const auto card = state_.hand[slot];
    auto result =
        deck::Apply(state_, {deck::Action::Kind::kPlay, card.id, deck::CardTarget(card.kind)});
    if (!result.ok) {
      message_ = result.error;
      return;
    }
    switch (card.kind) {
      case deck::CardKind::kStrike:
        Show(MoveFx::kStrike, "旅人挥剑打击。");
        break;
      case deck::CardKind::kGuard:
        Show(MoveFx::kGuard, "旅人举起护盾。");
        break;
      case deck::CardKind::kVenom:
        Show(MoveFx::kVenom, "毒雾缠住了士兵。");
        break;
    }
  }
  void EndTurn() {
    if (state_.phase != deck::Phase::kPlayer) return;
    auto result = deck::Apply(state_, {deck::Action::Kind::kEndTurn});
    if (result.ok && !finished()) {
      response_ = .72f;
      message_ = "哥布林士兵准备行动。";
    }
  }
  void Tick(float dt) {
    anim_ = std::max(0.f, anim_ - dt);
    if (anim_ == 0) fx_ = MoveFx::kNone;
    if (state_.phase != deck::Phase::kEnemyPreview) return;
    response_ -= dt;
    if (response_ > 0) return;
    bool strike = state_.intent == deck::Intent::kAttack;
    auto result = deck::Apply(state_, {deck::Action::Kind::kAdvanceEnemy});
    if (result.ok)
      Show(strike ? MoveFx::kEnemyStrike : MoveFx::kEnemyGuard,
           strike ? "士兵反击，铁刃扫过石路。" : "士兵用圆盾护住身前。");
  }

 private:
  void Show(MoveFx fx, const char* message) {
    fx_ = fx;
    anim_ = kDuration;
    message_ = message;
  }
  static constexpr float kDuration = .38f;
  deck::State state_;
  std::string message_;
  MoveFx fx_ = MoveFx::kNone;
  float anim_ = 0, response_ = 0;
};

class BattleStage {
 public:
  enum class Click { kNone, kMarket, kChapter, kCard1, kCard2, kCard3, kEnd, kReturn };
  explicit BattleStage(Node* owner) {
    root_ = Node::create();
    owner->addChild(root_, 12);
    field_ = ChapterBackdrop::Create({kWidth, kHeight});
    root_->addChild(field_);
    shade_ = DrawNode::create();
    root_->addChild(shade_, 2);
    MakeShadow(246, 95, 66, 10);
    MakeShadow(683, 226, 40, 6);
    hero_ = Figure("battle_traveler", 2.44f);
    enemy_ = Figure("battle_goblin", 1.95f);
    effects_ = DrawNode::create();
    root_->addChild(effects_, 5);
    panes_ = DrawNode::create();
    root_->addChild(panes_, 6);
    Text("哥布林士兵", 18, {32, 502});
    foe_stats_ = Text("", 13, {158, 501});
    intent_ = Text("", 12, {32, 465});
    Text("旅人", 16, {720, 143});
    hero_stats_ = Text("", 13, {810, 143});
    own_block_ = Text("", 11, {720, 113});
    tab_a_ = Text("A   劫余集市", 13, {674, 511});
    tab_b_ = Text("B   第一章荒道", 13, {812, 511});
    turn_ = Text("", 18, {23, 59});
    energy_ = Text("", 13, {24, 34});
    for (int i = 0; i < 3; ++i) {
      float x = 155.f + i * 151;
      card_title_[i] = Text("", 17, {x + 11, 59});
      card_desc_[i] = Text("", 11, {x + 11, 35});
    }
    end_ = Text("空格   结束回合", 16, {634, 57});
    message_ = Text("", 12, {22, 98});
    Text("Tab 切景　Esc 撤离", 11, {812, 45});
    result_ = Node::create();
    root_->addChild(result_, 11);
    auto* plaque = DrawNode::create();
    result_->addChild(plaque);
    Panel(plaque, 314, 244, 646, 329, Color4F(.071f, .086f, .095f, .96f), true);
    result_title_ = Text("", 22, {480, 297}, result_, true);
    Text("回车或点击返回集市", 12, {480, 266}, result_, true);
    root_->setCameraMask(kUI, true);
    root_->setVisible(false);
  }
  void SetVisible(bool visible) { root_->setVisible(visible); }
  Click Hit(Vec2 p, const Encounter& encounter) const {
    if (Rect(657, 489, 136, 43).containsPoint(p)) return Click::kMarket;
    if (Rect(796, 489, 148, 43).containsPoint(p)) return Click::kChapter;
    if (encounter.finished() && Rect(314, 244, 332, 85).containsPoint(p)) return Click::kReturn;
    for (int i = 0; i < 3; ++i)
      if (Rect(155.f + i * 151, 17, 144, 62).containsPoint(p))
        return static_cast<Click>(int(Click::kCard1) + i);
    if (Rect(620, 17, 163, 62).containsPoint(p)) return Click::kEnd;
    return Click::kNone;
  }
  void Draw(const Encounter& encounter, BattleBackground bg, float time) {
    const bool chapter = bg == BattleBackground::kChapter;
    const auto& s = encounter.state();
    field_->setVisible(chapter);
    if (chapter) field_->SetClock(time);
    panes_->clear();
    Panel(panes_, 18, 452, 261, 525, ink_, false);
    Panel(panes_, 707, 106, 943, 166, ink_, false);
    Bar(32, 482, 211, s.enemy_hp, s.enemy_max_hp);
    Bar(720, 123, 207, s.player_hp, s.player_max_hp);
    auto meters = [](int hp, int max) { return std::to_string(hp) + " / " + std::to_string(max); };
    foe_stats_->setString(meters(s.enemy_hp, s.enemy_max_hp));
    hero_stats_->setString(meters(s.player_hp, s.player_max_hp));
    std::string intent = s.intent == deck::Intent::kAttack ? "意图  攻击 " : "意图  防御 ";
    intent += std::to_string(s.intent_value);
    if (s.enemy_block) intent += "    盾 " + std::to_string(s.enemy_block);
    if (s.enemy_poison) intent += "    毒 " + std::to_string(s.enemy_poison);
    intent_->setString(intent);
    own_block_->setString("护盾 " + std::to_string(s.player_block));
    Panel(panes_, 657, 495, 793, 527, ink_, !chapter);
    Panel(panes_, 796, 495, 943, 527, ink_, chapter);
    tab_a_->setColor(chapter ? muted_ : gold_);
    tab_b_->setColor(chapter ? gold_ : muted_);
    panes_->drawSolidRect({0, 0}, {960, 86}, Color4F(.058f, .074f, .083f, .97f));
    panes_->drawLine({0, 86}, {960, 86}, edge_);
    turn_->setString("第 " + std::to_string(s.turn) + " 回合");
    energy_->setString("能量   " + meters(s.energy, s.max_energy));
    std::string msg = encounter.message();
    if (encounter.finished())
      msg = s.phase == deck::Phase::kWon ? "守卫败退，集市的通道已经打开。"
                                         : "旅人力竭，先撤回南门。";
    message_->setString(msg);
    // A compact, dark backing keeps the battle log readable on both backgrounds.
    panes_->drawSolidRect({14, 87}, {25 + message_->getContentSize().width, 109},
                          Color4F(.055f, .063f, .071f, .82f));
    for (int i = 0; i < 3; ++i) {
      const float x = 155.f + i * 151;
      bool present = i < int(s.hand.size());
      card_title_[i]->setVisible(present);
      card_desc_[i]->setVisible(present);
      if (!present) continue;
      auto k = s.hand[i].kind;
      bool enabled = s.phase == deck::Phase::kPlayer && s.energy >= deck::CardCost(k);
      Panel(panes_, x, 17, x + 144, 77, enabled ? Color4F(.155f, .158f, .148f, 1) : ink_, false);
      card_title_[i]->setColor(enabled ? ivory_ : muted_);
      card_title_[i]->setString(std::to_string(i + 1) + "   " + deck::CardName(k));
      card_desc_[i]->setString(std::string(deck::CardText(k)) + "   ·   " +
                               std::to_string(deck::CardCost(k)) + " 能");
    }
    Panel(panes_, 620, 17, 783, 77, ink_, s.phase == deck::Phase::kPlayer);
    end_->setColor(s.phase == deck::Phase::kPlayer ? gold_ : muted_);
    result_->setVisible(encounter.finished());
    result_title_->setString(s.phase == deck::Phase::kWon ? "战斗胜利" : "战斗失利");
    Pose(encounter, time);
  }

 private:
  static void Panel(DrawNode* d, float l, float b, float r, float t, Color4F fill, bool select) {
    Vec2 pts[] = {{l + 4, b}, {r - 4, b}, {r, b + 4}, {r, t - 4},
                  {r - 4, t}, {l + 4, t}, {l, t - 4}, {l, b + 4}};
    const Color4F frame = select ? Color4F(.84f, .66f, .36f, 1) : Color4F(.36f, .35f, .29f, .95f);
    d->drawPolygon(pts, 8, fill, 1.f, frame);
    if (select) d->drawSolidRect({l + 5, t - 2}, {r - 5, t}, frame);
  }
  void Bar(float x, float y, float w, int hp, int max) {
    panes_->drawSolidRect({x, y}, {x + w, y + 5}, Color4F(.03f, .037f, .04f, 1));
    float ratio = float(hp) / std::max(1, max);
    Color4F color = ratio > .35f ? Color4F(.53f, .70f, .47f, 1) : Color4F(.90f, .48f, .28f, 1);
    if (ratio > 0) panes_->drawSolidRect({x + 1, y + 1}, {x + 1 + (w - 2) * ratio, y + 4}, color);
  }
  Label* Text(const std::string& value, float size, Vec2 pos, Node* parent = nullptr,
              bool centered = false) {
    auto* l = Label::createWithSystemFont(value, "Microsoft YaHei", size);
    l->setAnchorPoint({centered ? .5f : 0.f, .5f});
    l->setPosition(pos);
    l->setColor(ivory_);
    (parent ? parent : root_)->addChild(l, 8);
    return l;
  }
  Sprite* Figure(const std::string& name, float scale) {
    auto* s = Sprite::createWithTexture(PixelTexture(name));
    s->setAnchorPoint({.5f, 0});
    s->setScale(scale);
    root_->addChild(s, 3);
    return s;
  }
  void MakeShadow(float x, float y, float rx, float ry) {
    for (int layer = 0; layer < 3; ++layer) {
      Vec2 p[28];
      float f = 1.f - layer * .24f;
      for (int i = 0; i < 28; ++i) {
        float a = float(i) * 6.2831853f / 28;
        p[i] = {x + 9 + rx * f * std::cos(a),
                y + ry * f * std::sin(a) + .04f * rx * f * std::cos(a)};
      }
      shade_->drawSolidPoly(p, 28, Color4F(.064f, .056f, .080f, .19f));
    }
  }
  void Pose(const Encounter& e, float time) {
    effects_->clear();
    float t = std::clamp(e.progress(), 0.f, 1.f);
    float pulse = e.fx() == MoveFx::kNone ? 0.f : std::sin(t * 3.14159265f);
    Vec2 hero_anchor(246, 93), foe_anchor(683, 225);
    if (e.fx() == MoveFx::kStrike || e.fx() == MoveFx::kVenom) hero_anchor += Vec2(22, 7) * pulse;
    if (e.fx() == MoveFx::kEnemyStrike) {
      foe_anchor += Vec2(-19, -7) * pulse;
      hero_anchor.x += 3 * std::sin(t * 23) * pulse;
    }
    if (e.fx() == MoveFx::kStrike) foe_anchor.x += 5 * std::sin(t * 26) * pulse;
    hero_->setPosition(hero_anchor);
    enemy_->setPosition(foe_anchor);
    hero_->setScaleY(2.44f * (1.f + .004f * std::sin(time * 3.3f)));
    enemy_->setScaleY(1.95f * (1.f + .008f * std::sin(time * 3.7f)));
    hero_->setColor(e.fx() == MoveFx::kEnemyStrike && pulse > .5f ? Color3B(255, 177, 146)
                                                                  : Color3B::WHITE);
    enemy_->setColor(e.fx() == MoveFx::kStrike && pulse > .5f ? Color3B(255, 174, 141)
                                                              : Color3B::WHITE);
    if (e.fx() == MoveFx::kGuard || e.fx() == MoveFx::kEnemyGuard) {
      Vec2 q = e.fx() == MoveFx::kGuard ? hero_anchor + Vec2(52, 115) : foe_anchor + Vec2(-36, 60);
      Vec2 pts[] = {q + Vec2(-15, 23), q + Vec2(16, 23), q + Vec2(14, -6), q + Vec2(0, -21),
                    q + Vec2(-14, -6)};
      effects_->drawPolygon(pts, 5, Color4F(.31f, .67f, .89f, .20f * pulse), 2,
                            Color4F(.61f, .87f, .99f, pulse));
    } else if (e.fx() == MoveFx::kVenom) {
      for (int i = 0; i < 8; ++i) {
        Vec2 q = foe_anchor + Vec2(std::sin(i * 2.4f) * 34, 32 + t * 65 + i * 3);
        effects_->drawDot(q, 2.f, Color4F(.62f, .82f, .34f, pulse));
      }
    } else if (e.fx() == MoveFx::kStrike || e.fx() == MoveFx::kEnemyStrike) {
      Vec2 q = e.fx() == MoveFx::kStrike ? foe_anchor + Vec2(0, 66) : hero_anchor + Vec2(0, 100);
      Vec2 p[] = {q + Vec2(-32, -17) * pulse, q + Vec2(8, 12) * pulse, q + Vec2(40, 31) * pulse};
      effects_->drawSolidPoly(p, 3, Color4F(1, .84f, .58f, pulse));
    }
  }
  const Color3B ivory_{242, 231, 204}, muted_{176, 176, 163}, gold_{241, 196, 121};
  const Color4F ink_{.073f, .088f, .095f, .95f}, edge_{.69f, .54f, .36f, 1};
  Node *root_ = nullptr, *result_ = nullptr;
  ChapterBackdrop* field_ = nullptr;
  Sprite *hero_ = nullptr, *enemy_ = nullptr;
  DrawNode *shade_ = nullptr, *effects_ = nullptr, *panes_ = nullptr;
  Label *foe_stats_ = nullptr, *intent_ = nullptr, *hero_stats_ = nullptr, *own_block_ = nullptr,
        *tab_a_ = nullptr, *tab_b_ = nullptr, *turn_ = nullptr, *energy_ = nullptr, *end_ = nullptr,
        *message_ = nullptr, *result_title_ = nullptr;
  std::array<Label*, 3> card_title_{}, card_desc_{};
};
}  // namespace market
