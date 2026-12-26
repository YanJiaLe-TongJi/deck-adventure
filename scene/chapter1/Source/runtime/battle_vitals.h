#pragma once

#include "battle_cards.h"
#include "intent_symbols.h"

namespace market::marks {
using hand::Brush;
using hand::Cut;
using hand::Disk;
using hand::Gem;
using hand::ink;
using hand::light;

// Win32's system-font backend does not reliably stroke glyphs. Render the
// eight neighbouring samples from one texture, leaving the scene visible
// through and around the lettering.
inline void Caption(Node* parent, const std::string& text, Vec2 at, float size, float width,
                    Color3B color = {255, 250, 228}, float stroke = 1) {
  auto* type = new Texture2D();
  type->autorelease();
  if (!type->initWithString(text.c_str(), "Microsoft YaHei", size * 2))
    throw std::runtime_error("Battle label could not be rendered");
  const float scale = std::min(.5f, width / std::max(1.f, type->getContentSize().width));
  for (int i = 0; i <= 8; ++i) {
    auto* glyph = Sprite::createWithTexture(type);
    glyph->setScale(scale);
    glyph->setPosition(i == 8 ? at : at + Vec2::forAngle(i * .78539816f) * stroke);
    glyph->setColor(i == 8 ? color : Color3B(31, 19, 20));
    parent->addChild(glyph, i == 8 ? 6 : 5);
  }
}

inline void Shape(DrawNode* b, std::initializer_list<Vec2> points, Color4F shade,
                  float edge = .85f) {
  b->drawPolygon(points.begin(), int(points.size()), shade, edge, {.092f, .066f, .075f, 1});
}
inline void Stick(DrawNode* b, Vec2 a, Vec2 z, float r, Color4F face) {
  b->drawSegment(a, z, r + 1, ink);
  b->drawSegment(a, z, r, face);
}
inline void Shield(DrawNode* b, bool active) {
  Shape(b, {{-9, 7}, {0, 10}, {9, 7}, {8, -2}, {5, -7}, {0, -11}, {-5, -7}, {-8, -2}},
        {.62f, .93f, 1, 1}, 1.1f);
  Shape(b, {{-7, 5.5f}, {0, 8}, {7, 5.5f}, {6, -2}, {4, -5}, {0, -8.5f}, {-4, -5}, {-6, -2}},
        active ? Color4F(.05f, .28f, .49f, 1) : Color4F(.16f, .51f, .82f, 1), 0);
  b->drawTriangle({0, 8}, {7, 5.5f}, {0, -8.5f}, {.09f, .32f, .59f, 1});
  if (!active) {
    b->drawSegment({0, 5}, {0, -5}, 1, {.81f, .97f, 1, 1});
    b->drawSegment({-4, 2}, {4, 2}, 1, {.81f, .97f, 1, 1});
  }
}

// All glyphs share a 24-point drawing grid. Silhouette, colour and the
// adjacent numeral remain distinct even on the snow and furnace backgrounds.
inline void Symbol(Node* owner, Icon icon, Vec2 at, float scale = 1) {
  auto* b = Brush(owner, 3);
  b->setPosition(at);
  b->setScale(scale);
  const Color4F ivory(1, .94f, .78f, 1), hot(1, .4f, .19f, 1), amber(1, .67f, .25f, 1),
      lilac(.87f, .63f, 1, 1), violet(.57f, .24f, .84f, 1);
  switch (icon) {
    case Icon::Knife:
    case Icon::Sword: {
      const bool small = icon == Icon::Knife;
      b->setRotation(small ? 42 : 34);
      Stick(b, {0, -10}, {0, -2}, 1.6f, hot);
      if (small) {
        Shape(b, {{-3, -3}, {-3, 3}, {3, 8}, {3, -3}}, ivory, 1.1f);
        b->drawTriangle({0, -3}, {3, 8}, {3, -3}, hot);
      } else {
        Shape(b, {{-3.5f, -4}, {-3.5f, 7}, {0, 13}, {3.5f, 7}, {3.5f, -4}}, ivory, 1.1f);
        b->drawTriangle({0, -4}, {0, 12}, {3.5f, 7}, amber);
        b->drawTriangle({0, -4}, {3.5f, 7}, {3.5f, -4}, hot);
      }
      Stick(b, {-5, -4}, {5, -4}, 1.2f, amber);
      break;
    }
    case Icon::Axe:
      b->setRotation(30);
      Stick(b, {0, -12}, {0, 10}, 1.5f, amber);
      Shape(b, {{-3, 8}, {4, 8}, {9, 12}, {11, 5}, {9, -3}, {4, 1}, {-3, 1}}, hot, 1.1f);
      b->drawTriangle({9, 12}, {11, 5}, {9, -3}, ivory);
      b->drawTriangle({9, 12}, {9, -3}, {6, 4}, ivory);
      Disk(b, {0, 5}, 1.6f, ivory);
      break;
    case Icon::Scythe:
      Stick(b, {-9, -11}, {0, 10}, 1.5f, amber);
      b->drawQuadBezier({-7, 5}, {8, 16}, {12, -7}, 18, ink);
      Shape(b, {{-7, 6}, {-2, 11}, {5, 10}, {10, 4}, {4, 6}, {-2, 5}}, hot, 1);
      Shape(b, {{5, 10}, {11, 4}, {12, -8}, {7, 1}, {4, 6}}, ivory, 1);
      b->drawTriangle({6, 8}, {10, 4}, {11, -4}, hot);
      Gem(b, -1, 7, 3, light);
      break;
    case Icon::Guard:
      Shield(b, false);
      break;
    case Icon::Vulnerable:
    case Icon::Frail:
    case Icon::Weak:
    case Icon::Curse:
      if (icon == Icon::Vulnerable) {
        Shape(b, {{0, 11}, {8, 5}, {0, -3}, {-8, 5}}, lilac, 1.2f);
        Gem(b, 0, 5, 4, violet);
        Disk(b, {0, 5}, 1.6f, ink);
      } else if (icon == Icon::Frail) {
        Shape(b, {{-8, 9}, {0, 11}, {-3, 5}, {0, 4}, {-4, -2}, {-7, 2}}, lilac);
        Shape(b, {{3, 10}, {8, 9}, {7, 2}, {-1, -3}, {3, 4}, {0, 6}}, violet);
      } else if (icon == Icon::Weak) {
        Stick(b, {-5, 10}, {5, 4}, 1.7f, lilac);
        Stick(b, {5, 10}, {-5, 4}, 1.7f, lilac);
      } else {
        Disk(b, {0, 4}, 7, ink);
        Disk(b, {0, 4}, 5.8f, lilac);
        Disk(b, {-2, 4}, 1.6f, ink);
        Disk(b, {2, 4}, 1.6f, ink);
      }
      Stick(b, {-7, -2}, {0, -9}, 2, lilac);
      Stick(b, {0, -9}, {7, -2}, 2, lilac);
      break;
    case Icon::Buff:
    case Icon::Strength:
      for (float y : {-5.f, 3.f}) {
        Stick(b, {-7, y}, {0, y + 6}, 1.7f, amber);
        Stick(b, {0, y + 6}, {7, y}, 1.7f, amber);
      }
      break;
    case Icon::Heal:
      Stick(b, {0, -8}, {0, 8}, 2.8f, {.4f, 1, .6f, 1});
      Stick(b, {-8, 0}, {8, 0}, 2.8f, {.4f, 1, .6f, 1});
      break;
    case Icon::Wait:
      for (float x : {-7.f, 0.f, 7.f}) {
        Disk(b, {x, 0}, 3, ink);
        Disk(b, {x, 0}, 1.8f, ivory);
      }
      break;
    case Icon::Flee:
      Stick(b, {-8, 0}, {7, 0}, 1.8f, ivory);
      Stick(b, {2, 6}, {8, 0}, 1.8f, ivory);
      Stick(b, {2, -6}, {8, 0}, 1.8f, ivory);
      break;
    case Icon::Burst:
      Gem(b, 0, 0, 11, ink);
      Gem(b, 0, 0, 9, hot);
      Stick(b, {0, 4}, {0, 0}, 1.1f, ivory);
      Disk(b, {0, -4}, 1.3f, ivory);
      break;
  }
}

inline void Next(Node* parent, const std::vector<Mark>& marks) {
  float width = 0;
  auto measure = [](Mark m) {
    return 26.f + (m.value ? (m.hits > 1 ? 32.f : m.value > 9 ? 20.f : 12.f) : 0);
  };
  for (auto m : marks) width += measure(m);
  auto* row = Node::create();
  parent->addChild(row, 3);
  row->setPosition(0, 49);
  row->setScale(std::min(1.f, 121.f / std::max(1.f, width)));
  float x = -width * .5f;
  for (auto m : marks) {
    Symbol(row, m.icon, {x + 12, 0});
    if (m.value) {
      std::string number = std::to_string(m.value);
      if (m.hits > 1) number += "×" + std::to_string(m.hits);
      const float w = measure(m) - 24;
      Caption(row, number, {x + 23 + w * .5f, 0}, 15, w, {255, 249, 218}, 1.35f);
    }
    x += measure(m);
  }
}

struct Meter {
  Node* root = nullptr;
  DrawNode* sheen = nullptr;
  float half = 0;
  void Pulse(float seconds) const {
    if (!sheen) return;
    const float t = .5f + .5f * std::sin(seconds * 3.4f);
    const float x = (2 * half - 10) * std::fmod(seconds * .48f, 1.f) - half + 5;
    sheen->clear();
    for (float y : {0.f, 14.f}) {
      sheen->drawSegment({-half + 4, y}, {half - 4, y}, 1.8f, {.26f, .84f, 1, .15f + .22f * t});
      sheen->drawSegment({x - 4, y}, {x + 4, y}, .85f, {.86f, 1, 1, .82f});
    }
    Gem(sheen, half, 7, 2.3f + t, {.72f, 1, 1, 1});
  }
};

// Existing effects stay beside the meter. Upcoming effects sit above the name.
template <class Actor>
inline void Effects(Meter meter, const Actor& actor, bool hero) {
  int slot = 0;
  const auto add = [&](Icon icon, int number) {
    if (!number) return;
    const Vec2 at(meter.half + 8 + (hero ? slot * 25.f : 0.f), 7 + (hero ? 0.f : slot * 16.f));
    Symbol(meter.root, icon, at, .56f);
    Caption(meter.root, std::to_string(number), at + Vec2(9, 0), 10, 13);
    ++slot;
  };
  add(Icon::Vulnerable, actor.vulnerable);
  add(Icon::Weak, actor.weak);
  add(Icon::Frail, actor.frail);
  add(Icon::Strength, actor.strength);
}

inline Meter Health(Node* owner, int current, int maximum, int armor, bool player) {
  Meter meter;
  auto* node = meter.root = Node::create();
  owner->addChild(node, 3);
  const float half = meter.half = player ? 48.f : 41.f;
  auto* b = Brush(node);
  const auto rim = armor    ? Color4F(.45f, .89f, 1, 1)
                   : player ? Color4F(1, .82f, .46f, 1)
                            : Color4F(.96f, .68f, .45f, 1);
  if (armor) {
    Cut(b, -half - 3, -3, 2 * half + 6, 20, 6, {.13f, .65f, 1, .35f});
    meter.sheen = Brush(node, 2);
  }
  Cut(b, -half - 1, -1, half * 2 + 2, 16, 4, ink);
  Cut(b, -half, 0, half * 2, 14, 3, rim);
  Cut(b, -half + 1, 1, half * 2 - 2, 12, 2, {.25f, .068f, .09f, 1});
  const float extent = (half * 2 - 2) * std::clamp(float(current) / std::max(1, maximum), 0.f, 1.f);
  const float edge = -half + 1;
  if (extent > 0) {
    Cut(b, edge, 1, extent, 12, std::min(2.f, extent / 2), {.73f, .105f, .105f, 1});
    b->drawSolidRect({edge, 7}, {edge + extent, 11}, {.91f, .24f, .16f, 1});
    if (extent > 5)
      b->drawSegment({edge + 2, 12}, {edge + extent - 2, 12}, .48f, {1, .49f, .29f, 1});
  }
  Caption(node, std::to_string(current) + "/" + std::to_string(maximum), {0, 7}, 11, half * 2 - 6);
  if (armor > 0) {
    auto* badge = Brush(node, 2);
    badge->setPosition(-half - 11, 7);
    badge->setScale(1.12f);
    Shield(badge, true);
    Caption(node, std::to_string(armor), {-half - 11, 7}, 11.5f, 17, {235, 255, 255});
  }
  return meter;
}
}  // namespace market::marks
