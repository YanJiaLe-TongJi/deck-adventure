#pragma once

#include "battle_actions.h"
#include "battle_rewards.h"

namespace market::combat_ui {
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
using hand::pine;
using hand::Print;

inline Rect PileRect(bool draw) { return {draw ? 13.f : 881.f, 7, 66, 92}; }
inline Rect PotionRect(int slot, int count) { return {944 - 89.f * (count - slot), 495, 85, 32}; }
inline const Rect kReturn{411, 14, 138, 39}, kEarlier{287, 17, 96, 33}, kLater{577, 17, 96, 33};
inline const Rect kConfirm{834, 337, 99, 32}, kCancel{728, 337, 90, 32};
inline const Rect kLeft{728, 375, 29, 26}, kRight{904, 375, 29, 26};
inline const Rect kPopover{714, 325, 233, 159};
inline Vec2 Middle(const Rect& r) { return {r.getMidX(), r.getMidY()}; }

inline void Button(Node* parent, Rect r, const std::string& text, bool primary) {
  auto* b = Brush(parent, 2);
  const float x = r.origin.x, y = r.origin.y, w = r.size.width, h = r.size.height;
  Cut(b, x - 1, y - 3, w + 2, h + 4, 9, ink);
  Cut(b, x, y, w, h, 9, primary ? gold : brass);
  Cut(b, x + 2, y + 2, w - 4, h - 4, 7, ink);
  Cut(b, x + 3, y + 3, w - 6, h - 6, 6, primary ? pine : Color4F(.19f, .145f, .137f, 1));
  b->drawSegment({x + 10, y + h - 4}, {x + w - 10, y + h - 4}, .6f, {1, .93f, .72f, .25f});
  Print(parent, text, h > 35 ? 15.f : 12.5f, Middle(r), w - 14, cream);
}
inline void HoverButton(DrawNode* b, Rect r, Vec2 mouse) {
  if (r.containsPoint(mouse))
    Cut(b, r.origin.x + 2, r.origin.y + 2, r.size.width - 4, r.size.height - 4, 6,
        {1, .81f, .39f, .19f});
}

class PileGallery {
 public:
  void Clear() {
    cards_.clear();
    ink_ = nullptr;
  }
  void Build(Node* parent, const PileSnapshot& pile, const act::Fight& f) {
    Clear();
    auto* b = Brush(parent);
    b->drawSolidRect({0, 0}, {960, 540}, {.012f, .026f, .048f, .82f});
    const bool draw = pile.kind == Pile::Draw;
    const Color4F tint = draw ? Color4F(.37f, .90f, .89f, 1) : Color4F(1, .67f, .32f, 1);
    for (float sign : {-1.f, 1.f}) {
      b->drawSegment({480 + sign * 77, 502}, {480 + sign * 178, 502}, .6f, brass);
      Gem(b, 480 + sign * 87, 502, 4, tint);
      Gem(b, 480 + sign * 182, 502, 2, gold);
    }
    const int count = static_cast<int>(pile.cards.size());
    marks::Caption(parent, draw ? "抽牌堆" : "弃牌堆", {464, 504}, 23, 102, cream, 1.35f);
    Disk(b, {526, 503}, 14, tint);
    Disk(b, {526, 503}, 12.5f, ink);
    Print(parent, std::to_string(count), 13, {526, 503}, 22);
    Print(parent, draw ? "随机排列，隐藏实际抽牌顺序" : "按弃置顺序排列，最先弃置的牌在前", 13,
          {480, 470}, 580, draw ? Color3B(172, 224, 224) : ochre);
    const int base = pile.page * PileSnapshot::kPage;
    const int n = std::min(count - base, PileSnapshot::kPage);
    const bool two = n > 5;
    if (!n) {
      auto* back = hand::Back(parent);
      hand::Place(back, {480, 280, .54f, -6});
      back->setOpacity(118);
      marks::Caption(parent, draw ? "抽牌堆已空" : "还没有弃牌", {480, 187}, 16, 235, cream);
    }
    for (int i = 0; i < n; ++i) {
      const int cols = std::min(5, n - (i / 5) * 5);
      const float step = two ? 152.f : cols <= 4 ? 204.f : 176.f;
      const Vec2 center(480 + (i % 5 - (cols - 1) * .5f) * step,
                        two ? (i < 5 ? 354.f : 162.f) : 266.f);
      const float scale = two ? .682f : cols < 5 ? 1.f : .86f;
      auto* node = rewards::Card(parent, pile.cards[base + i], draw ? -1 : base + i, &f);
      node->setPosition(center);
      node->setScale(scale);
      cards_.push_back({node, center, scale, 0});
    }
    if (pile.Pages() > 1) {
      Print(parent, std::to_string(pile.page + 1) + "  /  " + std::to_string(pile.Pages()), 12,
            {480, 66}, 120, ochre);
      if (pile.page > 0) Button(parent, kEarlier, "上一页", false);
      if (pile.page + 1 < pile.Pages()) Button(parent, kLater, "下一页", false);
    }
    Button(parent, kReturn, "返回战斗", true);
    ink_ = Brush(parent, 4);
  }
  void Advance(float dt, Vec2 p, const PileSnapshot& pile) {
    if (!ink_ || !pile.Open()) return;
    ink_->clear();
    HoverButton(ink_, kReturn, p);
    if (pile.page > 0) HoverButton(ink_, kEarlier, p);
    if (pile.page + 1 < pile.Pages()) HoverButton(ink_, kLater, p);
    for (auto& c : cards_) {
      c.focus += ((Inside(c, p) ? 1.f : 0.f) - c.focus) * (1 - std::exp(-19 * dt));
    }
    for (auto& c : cards_) {
      const bool hot = Inside(c, p);
      const bool two = c.scale < .8f, top = c.center.y > 300;
      // Make room in the opposite row so enlarging a card never covers a name or cost.
      float other = 0;
      if (two)
        for (const auto& peer : cards_) {
          if (c.center.y != peer.center.y && std::abs(c.center.x - peer.center.x) < 145)
            other = std::max(other, peer.focus);
        }
      const float s = c.scale + (two ? .178f : .10f) * c.focus - .089f * other;
      const float adjust = two ? (top ? -10.f : 20.f) : 12.f;
      const auto at = c.center + Vec2(0, c.focus * adjust + (top ? 13.f : -10.f) * other);
      c.node->setLocalZOrder(hot ? 26 : 10);
      c.node->setPosition(at);
      c.node->setScale(s);
      if (c.focus > .01f)
        Cut(ink_, at.x - 93 * s, at.y - 125 * s, 186 * s, 250 * s, 12,
            {1, .73f, .27f, c.focus * .78f});
    }
  }

 private:
  struct Item {
    Node* node;
    Vec2 center;
    float scale, focus;
  };
  static bool Inside(const Item& c, Vec2 p) {
    return std::abs(c.center.x - p.x) <= 90 * c.scale &&
           std::abs(c.center.y - p.y) <= 122 * c.scale;
  }
  std::vector<Item> cards_;
  DrawNode* ink_ = nullptr;
};

// Bottles share a glass silhouette. The liquid and label distinguish the six effects.
inline void Bottle(Node* parent, act::Potion kind, Vec2 pos, float scale) {
  const Color4F liquid[] = {{1, .26f, .08f, 1}, {.21f, .67f, 1, 1}, {.94f, .18f, .33f, 1},
                            {1, .75f, .06f, 1}, {.78f, .35f, 1, 1}, {.17f, .9f, .67f, 1}};
  const auto fill = liquid[static_cast<int>(kind)];
  auto* b = Brush(parent, 3);
  b->setPosition(pos);
  b->setScale(scale);
  Disk(b, {0, -2}, 10.6f, ink);
  Disk(b, {0, -2}, 9.4f, {.79f, .90f, .89f, 1});
  Disk(b, {0, -2}, 8.2f, {.095f, .16f, .19f, 1});
  b->drawSolidRect({-4, 4}, {4, 11}, light);
  b->drawSolidRect({-2.7f, 3}, {2.7f, 10}, pine);
  b->drawSolidRect({-5, 8}, {5, 10}, gold);
  b->drawSolidRect({-3, 10}, {3, 13}, brass);
  b->drawSolidRect({-3, 12}, {3, 13}, gold);
  Disk(b, {0, -3.4f}, 6.5f, fill);
  b->drawSegment({-5, 0}, {5, 0}, 1, fill);
  b->drawSegment({-4.6f, 0}, {4.6f, 0}, .65f, {1, 1, .85f, .48f});
  Disk(b, {-4, 2}, 1.54f, {1, 1, .89f, .9f});
  Gem(b, 1, -4, 2.45f, {1, 1, .95f, .86f});
}

inline void BottleButton(Node* owner, Rect box, act::Potion kind, bool selected) {
  auto* b = Brush(owner);
  const auto p = box.origin;
  Cut(b, p.x, p.y, 85, 32, 9, selected ? light : brass);
  Cut(b, p.x + 1, p.y + 1, 83, 30, 8, selected ? pine : ink);
  Bottle(owner, kind, p + Vec2(15, 16), .92f);
  Print(owner, act::Name(kind), 11.5f, p + Vec2(53, 16), 56, cream);
}

inline void BuildPrompt(Node* owner, const PotionPrompt& prompt, int count) {
  auto* b = Brush(owner);
  const auto tab = Middle(PotionRect(prompt.Slot(), count));
  const float x = std::clamp(tab.x, 734.f, 929.f);
  Cut(b, 711, 321, 239, 165, 14, {.02f, .015f, .02f, .62f});
  Cut(b, 714, 325, 233, 159, 12, gold);
  b->drawTriangle({x, 494}, {x - 10, 483}, {x + 10, 483}, gold);
  Cut(b, 716, 327, 229, 155, 11, ink);
  Cut(b, 719, 330, 223, 149, 9, {.087f, .127f, .145f, 1});
  b->drawSegment({735, 413}, {926, 413}, .55f, brass);
  Bottle(owner, prompt.Kind(), {752, 450}, 1.52f);
  marks::Caption(owner, act::Name(prompt.Kind()), {842, 460}, 16.5f, 157, cream);
  Print(owner, act::Description(prompt.Kind()), 12.5f, {849, 434}, 166, ochre);
  const auto& target = prompt.Target();
  const bool hostile = target.kind == Recipient::Enemy || target.kind == Recipient::AllEnemies;
  const auto tint = hostile                          ? Color3B(255, 157, 121)
                    : target.kind == Recipient::Ally ? Color3B(143, 209, 255)
                                                     : Color3B(156, 228, 205);
  Print(owner, "目标  " + target.label, 12.8f, {830, 389}, 141, tint);
  if (prompt.Count() > 1) {
    for (float side : {-1.f, 1.f}) {
      const auto c = Middle(side < 0 ? kLeft : kRight);
      for (float y : {-6.f, 6.f})
        b->drawSegment(c + Vec2(side * 3, 0), c + Vec2(-side * 3, y), 1.5f, gold);
    }
  }
  Button(owner, kCancel, "取消", false);
  Button(owner, kConfirm, "确认使用", true);
}

inline void FocusOpponent(DrawNode* pen, Vec2 center, float radius, float time) {
  const float r = radius + 2.f * std::sin(5 * time);
  for (int i = 0; i < 4; ++i) {
    const Vec2 v = Vec2::forAngle(i * 1.5707963f);
    const auto base = center + v * (r + 5);
    pen->drawTriangle(base - v.getPerp() * 4, base + v.getPerp() * 4, base - v * 7, light);
    for (int k = -5; k < 5; ++k) {
      const auto a = center + Vec2::forAngle(i * 1.5707963f + k * .085f) * r;
      const auto b = center + Vec2::forAngle(i * 1.5707963f + (k + 1) * .085f) * r;
      pen->drawSegment(a, b, 2.1f, {.3f, .035f, .02f, 1});
      pen->drawSegment(a, b, 1.12f, {1, .22f, .08f, 1});
    }
  }
}
}  // namespace market::combat_ui
