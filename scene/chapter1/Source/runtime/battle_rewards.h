#pragma once

#include "battle_vitals.h"

namespace market::rewards {
using hand::brass;
using hand::Brush;
using hand::cream;
using hand::Cut;
using hand::Disk;
using hand::Gem;
using hand::gold;
using hand::ink;
using hand::light;
using hand::ochre;
using hand::Print;

inline constexpr float kRow = 253;
inline float Center(int i, int count) { return 480.f + (i - (count - 1) * .5f) * 223; }

inline void Spark(DrawNode* b, Vec2 p, float w, Color4F c) {
  Vec2 a[] = {{0, w},  {w * .22f, w * .23f},   {w * .73f, 0},  {w * .22f, -w * .23f},
              {0, -w}, {-w * .22f, -w * .23f}, {-w * .73f, 0}, {-w * .22f, w * .23f}};
  for (int i = 0; i < 8; ++i) b->drawTriangle(p, p + a[i], p + a[(i + 1) % 8], c);
}
inline void Ribbon(Node* owner) {
  auto* b = Brush(owner);
  // Raised embroidered centre with two folded, forked tails.
  const Vec2 center(480, 467);
  for (float side : {-1.f, 1.f}) {
    const auto v = [&](float x, float y) { return center + Vec2(side * x, y); };
    const Color4F wine(.36f, .09f, .09f, 1);
    b->drawTriangle(v(91, 12), v(161, 10), v(143, -10), wine);
    b->drawTriangle(v(91, 12), v(143, -10), v(102, -32), wine);
    b->drawTriangle(v(102, -32), v(143, -10), v(159, -32), wine);
    b->drawTriangle(v(91, -19), v(118, -21), v(102, -32), {.18f, .04f, .05f, 1});
    b->drawSegment(v(118, 7), v(154, 6), .7f, gold);
    b->drawSegment(v(116, -29), v(152, -29), .7f, brass);
  }
  Cut(b, 360, 440, 240, 52, 8, ink);
  Cut(b, 362, 443, 236, 50, 7, gold);
  Cut(b, 363.5f, 444.5f, 233, 47, 6, {.35f, .074f, .08f, 1});
  Cut(b, 366, 447, 228, 42, 6, {.52f, .126f, .105f, 1});
  b->drawSolidRect({368, 467}, {592, 485}, {.75f, .25f, .15f, .24f});
  for (float x : {386.f, 574.f}) {
    Gem(b, x, 468, 9, brass);
    Spark(b, {x, 468}, 8, light);
  }
  marks::Caption(owner, "选择一张牌", {480, 469}, 24, 159, cream, 1.15f);
}
inline void Heart(DrawNode* b, Vec2 at) {
  const Color4F ruby(.94f, .26f, .25f, 1);
  for (float d : {-3.f, 3.f}) Disk(b, at + Vec2(d, 2), 4, ruby);
  b->drawTriangle(at + Vec2(-6.5f, 0), at + Vec2(6.5f, 0), at + Vec2(0, -7), ruby);
  Disk(b, at + Vec2(-3, 3), 1.4f, {1, .77f, .57f, 1});
}
inline void Coin(DrawNode* b, Vec2 p) {
  Disk(b, p, 7, brass);
  Disk(b, p, 6, light);
  Disk(b, p, 4.6f, {.85f, .5f, .12f, 1});
  Gem(b, p.x, p.y, 3, light);
}
inline void Summary(Node* parent, const act::Run& run) {
  const auto& player = run.player;
  const auto& loot = run.loot;
  auto* b = Brush(parent);
  Heart(b, {31, 512});
  marks::Caption(parent, std::to_string(player.hp) + "/" + std::to_string(player.max_hp), {68, 512},
                 13, 54, cream);
  Coin(b, {121, 512});
  Print(parent, std::to_string(player.gold), 13, {135, 512}, 52, ochre, 0);
  Print(parent,
        "牌组 " + std::to_string(player.deck.size()) + "     遗物 " +
            std::to_string(player.relics.size()) + "     行动力 " +
            std::to_string(run.exploration->remaining_ap()),
        13, {935, 512}, 265, cream, 1);

  // These drops have already been credited. Choosing "skip" affects only the card.
  if (run.exploration->phase() == exploration::Phase::kEvent && loot.gold == 0) {
    marks::Caption(parent, run.last, {480, 417}, 13, 625, cream);
    return;
  }
  struct Drop {
    std::string text;
    int type;
    float width;
  };
  std::vector<Drop> drops;
  if (loot.gold) drops.push_back({"+" + std::to_string(loot.gold) + " 金币", 0, 99});
  if (loot.healed) drops.push_back({"+" + std::to_string(loot.healed) + " 生命", 1, 95});
  if (loot.relic != act::Relic::Count) drops.push_back({act::Name(loot.relic), 2, 106});
  if (loot.potion != act::Potion::Count) drops.push_back({act::Name(loot.potion), 3, 106});
  float x = 480;
  for (auto& d : drops) x -= d.width * .5f;
  for (auto& d : drops) {
    const Vec2 p(x + 14, 417);
    if (d.type == 0) Coin(b, p);
    if (d.type == 1) Heart(b, p);
    if (d.type == 2) {
      Gem(b, p.x, p.y, 8, light);
      Gem(b, p.x, p.y, 6, {.34f, .19f, .47f, 1});
      Spark(b, p, 5, {.9f, .8f, 1, 1});
    }
    if (d.type == 3) {
      Disk(b, p - Vec2(0, 2), 6, light);
      Disk(b, p - Vec2(0, 2), 4.7f, hand::pine);
      Disk(b, p - Vec2(0, 3), 3.5f, {.36f, .88f, .7f, 1});
      b->drawSolidRect(p + Vec2(-2, 3), p + Vec2(2, 7), brass);
      b->drawSolidRect(p + Vec2(-3, 6), p + Vec2(3, 8), gold);
    }
    Print(parent, d.text, 13, p + Vec2(13, 0), d.width - 30, cream, 0);
    x += d.width;
  }
}

inline Node* Card(Node* parent, act::Copy copy, int i, const act::Fight* fight = nullptr) {
  using C = act::Card;
  const auto& def = act::Def(copy.kind);
  const auto grade = act::Grade(copy.kind);
  const bool power = copy.kind == C::DemonForm || copy.kind == C::Inflame;
  const bool attack = def.aim != act::Aim::None;
  const char* type = def.cost == 99 ? "不可打出" : power ? "能力" : attack ? "攻击" : "技能";
  const Color4F enamel = power    ? Color4F(.31f, .18f, .40f, 1)
                         : attack ? Color4F(.51f, .145f, .10f, 1)
                                  : Color4F(.075f, .295f, .305f, 1);
  const Color4F rim = grade == act::Rarity::Rare       ? Color4F(1, .77f, .32f, 1)
                      : grade == act::Rarity::Uncommon ? Color4F(.57f, .83f, .90f, 1)
                                                       : Color4F(.79f, .72f, .58f, 1);
  auto* node = Node::create();
  parent->addChild(node, 5 + i);
  auto* b = Brush(node);
  for (int j = 0; j < 4; ++j) {
    const auto d = 2.f * j;
    Cut(b, -88 - d, -130 - d, 180 + 2 * d, 245 + 2 * d, 12 + d, {.015f, .012f, .018f, .16f});
  }
  Cut(b, -90, -122, 180, 244, 13, ink);
  Cut(b, -88, -120, 176, 240, 12, rim);
  Cut(b, -85, -117, 170, 234, 11, {.19f, .13f, .11f, 1});
  Cut(b, -82, -114, 164, 228, 10, enamel);
  Cut(b, -77, -108, 154, 216, 9, gold);
  Cut(b, -75, -106, 150, 212, 8, {.935f, .84f, .66f, 1});
  Cut(b, -73, -102, 146, 93, 8, {.978f, .91f, .754f, 1});
  Cut(b, -78, -14, 156, 99, 6, ink);
  b->drawSolidRect({-75, -10}, {75, 82}, {.111f, .181f, .21f, 1});
  hand::Illustration(node, copy.kind, 150, 89, 36);
  auto* trim = Brush(node, 2);
  Cut(trim, -82, 81, 164, 34, 9, ink);
  Cut(trim, -80, 83, 160, 30, 8, rim);
  Cut(trim, -78, 85, 156, 26, 7, enamel);
  trim->drawSegment({-68, 109}, {68, 109}, .65f, {1, .88f, .6f, .45f});
  marks::Caption(node, act::Name(copy), {9, 98}, 18, 109,
                 copy.plus ? Color3B(175, 255, 183) : cream);
  const int cost = fight ? act::Cost(*fight, copy) : act::Cost(act::Fight{}, copy);
  const Vec2 gem(-72, 99);
  Disk(trim, gem, 21, ink);
  Disk(trim, gem, 19, rim);
  Disk(trim, gem, 16.4f, ink);
  Disk(trim, gem, 14.7f, {.064f, .32f, .36f, 1});
  Disk(trim, gem + Vec2(-4, 5), 8, {.37f, .85f, .79f, .25f});
  marks::Caption(node,
                 def.cost == 99 ? "–"
                 : cost < 0     ? "X"
                                : std::to_string(cost),
                 gem + Vec2(0, 1), 21, 27, cream);
  trim->drawSegment({-80, -12}, {80, -12}, 1.4f, rim);
  Cut(trim, -52, -24, 104, 24, 9, ink);
  Cut(trim, -50, -22.5f, 100, 21, 8, rim);
  Cut(trim, -48, -21, 96, 18, 7, enamel);
  Print(node, std::string(type) + "  ·  " + act::Name(grade), 11.5f, {0, -11.5f}, 87, cream);
  for (float x : {-63.f, 63.f}) {
    Gem(trim, x, -12, 5, ink);
    Gem(trim, x, -12, 3.7f, rim);
    Gem(trim, x, -96, 2.4f, brass);
    trim->drawSegment({x * .39f, -96}, {x * .89f, -96}, .45f, brass);
  }
  Print(node, hand::CardText(copy), 15.5f, {0, -57}, 137, {54, 34, 25}, .5f, 66);
  Gem(trim, 0, -112, 14, ink);
  Gem(trim, 0, -112, 12.5f, rim);
  Gem(trim, 0, -112, 11, enamel);
  if (i >= 0)
    Print(node, std::to_string(i + 1), 11.5f, {0, -111}, 18, cream);
  else
    Spark(trim, {0, -112}, 7, light);
  return node;
}

class View {
 public:
  void Clear() {
    cards_.clear();
    skip_ = nullptr;
    age_ = 0;
    skip_focus_ = 0;
  }
  bool Visible() const { return skip_ != nullptr; }
  void Build(Node* owner, const act::Run& run) {
    Clear();
    auto* shade = Brush(owner, -1);
    shade->drawSolidRect({0, 0}, {960, 540}, {.018f, .032f, .065f, .68f});
    for (int i = 0; i < 18; ++i) {
      shade->drawSolidRect({0, 0}, {960, 8.f * i}, {.02f, .027f, .06f, .049f});
      shade->drawSolidRect({0, 540 - 6.f * i}, {960, 540}, {.02f, .027f, .06f, .039f});
    }
    Ribbon(owner);
    Summary(owner, run);
    glints_ = Brush(owner, 1);
    const int count = int(run.offer.size());
    for (int i = 0; i < count; ++i) {
      auto* node = Card(owner, {run.offer[i], run.upgrades[i]}, i);
      cards_.push_back({node, 0, act::Enabled(run, i)});
    }
    skip_ = Node::create();
    owner->addChild(skip_, 3);
    skip_->setPosition(480, 56);
    auto* b = Brush(skip_);
    Cut(b, -67, -23, 134, 42, 13, ink);
    Cut(b, -66, -19, 132, 40, 12, gold);
    Cut(b, -64, -17, 128, 36, 11, ink);
    Cut(b, -62, -15, 124, 32, 10, hand::pine);
    b->drawSegment({-51, 14}, {51, 14}, .6f, {.62f, .93f, .87f, .48f});
    Print(skip_, "跳过", 16, {-6, 2}, 66);
    Gem(b, 36, 1, 11, ink);
    Print(skip_, std::to_string(count + 1), 11, {36, 1}, 20, ochre);
    for (float sign : {-1.f, 1.f}) {
      b->drawSegment({sign * 74, 1}, {sign * 98, 1}, .55f, brass);
      Gem(b, sign * 105, 1, 3, gold);
    }
    Advance(0, {-1, -1});
  }
  int Hit(Vec2 point) const {
    if (!Visible()) return -1;
    if (Rect(414, 36, 132, 41).containsPoint(point)) return int(cards_.size());
    for (int i = 0; i < int(cards_.size()); ++i) {
      if (!cards_[i].enabled) continue;
      const auto local = cards_[i].node->convertToNodeSpace(point);
      if (std::abs(local.x) <= 90 && std::abs(local.y) <= 122) return i;
    }
    return -1;
  }
  void Advance(float dt, Vec2 cursor) {
    if (!Visible()) return;
    age_ += dt;
    glints_->clear();
    const int count = int(cards_.size());
    const int hover = dt > 0 ? Hit(cursor) : -1;
    const float a = 1 - std::exp(-17 * dt);
    skip_focus_ += ((hover == count ? 1.f : 0.f) - skip_focus_) * a;
    skip_->setScale(1 + .07f * skip_focus_);
    for (int i = 0; i < count; ++i) {
      auto& card = cards_[i];
      const float t = hand::Unit((age_ - .055f * i) / .30f);
      const float rest = 1 - hand::Smooth(t);
      const float rise = std::sin(t * 3.14159265f);
      card.focus += ((hover == i ? 1.f : 0.f) - card.focus) * a;
      const float scale = 1 - .15f * rest + .035f * rise + .09f * card.focus;
      const float x = Center(i, count);
      const float y = kRow - 32 * rest + 7 * rise + 10 * card.focus;
      card.node->setPosition(x, y);
      card.node->setRotation((i - (count - 1) * .5f) * 5 * rest);
      card.node->setScale(scale);
      if (card.focus > .01f) {
        for (int j = 1; j <= 5; ++j) {
          const float w = scale * 90 + j * 1.6f, h = scale * 122 + j * 1.6f;
          Cut(glints_, x - w, y - h, 2 * w, 2 * h, 13 + j, {1, .69f, .24f, card.focus * .075f});
        }
        for (float d : {-1.f, 1.f}) {
          Spark(glints_, {x + d * 105, y - 20 + 6 * std::sin(age_ * 4)}, card.focus * 6, light);
          Spark(glints_, {x + d * 98, y + 116 + 4 * std::cos(age_ * 5)}, card.focus * 4, light);
        }
      }
    }
    for (int j = 0; j < 21; ++j) {
      const float phase = std::fmod(j * .371f + age_ * .11f, 1.f);
      const float x = 48 + float((j * 139) % 863) + 4 * std::sin(3 * phase + j);
      const float y = 92 + phase * 291;
      Spark(glints_, {x, y}, (1.4f + (j % 3) * .7f) * std::sin(phase * 3.14159f),
            {1, .78f, .41f, .64f});
    }
  }

 private:
  struct Entry {
    Node* node;
    float focus;
    bool enabled;
  };
  std::vector<Entry> cards_;
  Node* skip_ = nullptr;
  DrawNode* glints_ = nullptr;
  float age_ = 0, skip_focus_ = 0;
};
}  // namespace market::rewards
