#pragma once

#include "battle_cards.h"

namespace market::hand {
// Sample the same animation clock as the sprite. A dropped frame cannot
// shorten the ribbon, and its tail can finish after the sprite is gone.
struct Ribbon {
  Pose anchor;
  FlightKind kind;
  float age, duration, ceiling;
  bool draw;
  static constexpr float kLifetime = .19f;
  bool Expired() const { return age >= duration + kLifetime; }
  void Paint(DrawNode* strokes) const {
    if (age <= 0 || kind == FlightKind::Exhaust || Expired()) return;
    const float launch = draw || kind != FlightKind::Play ? 0.f : duration * .18f;
    const float begin = std::max(launch, age - kLifetime), end = std::min(duration, age);
    if (end <= begin) return;
    const auto point = [&](float at) {
      const auto p = draw ? DealPose(anchor, at / duration, ceiling)
                          : Outgoing(anchor, kind, at / duration, ceiling);
      return Vec2(p.x, p.y);
    };
    const auto a = point(begin), b = point(end);
    const float fade = Smooth(a.distance(b) / 65.f) * (1 - Smooth((age - duration) / kLifetime));
    if (fade < .002f) return;
    const bool cool = draw || kind == FlightKind::Shuffle;
    const auto aura = cool ? Color4F(.18f, .83f, 1, 1) : Color4F(1, .43f, .09f, 1);
    const auto inner = cool ? Color4F(.63f, .97f, 1, 1) : Color4F(1, .82f, .34f, 1);
    const auto hot = cool ? Color4F(.94f, 1, 1, 1) : Color4F(1, .99f, .83f, 1);
    const float size =
        kind == FlightKind::Shuffle ? 1.32f : (!draw && kind == FlightKind::Sweep ? .78f : 1.f);
    constexpr int steps = 21;
    Vec2 points[steps + 1], normals[steps + 1];
    for (int i = 0; i <= steps; ++i) points[i] = point(begin + (end - begin) * i / steps);
    for (int i = 0; i <= steps; ++i)
      normals[i] =
          (points[std::min(i + 1, steps)] - points[std::max(0, i - 1)]).getNormalized().getPerp();
    for (int layer = 0; layer < 4; ++layer) {
      Color4F col = layer < 2 ? aura : layer == 2 ? inner : hot;
      const float width = (layer == 0   ? 10.8f
                           : layer == 1 ? 6.7f
                           : layer == 2 ? 4.f
                                        : 1.85f) *
                          size;
      const float alpha = (layer == 0 ? .14f : layer == 1 ? .36f : layer == 2 ? .8f : 1.f) * fade;
      Vec2 prev = a, left = a;
      for (int i = 1; i <= steps; ++i) {
        const float s = float(i) / steps;
        const float widthAt = s * (1.68f - .72f * s);
        const auto offset = normals[i] * (width * widthAt);
        const auto next = points[i] - offset, right = points[i] + offset;
        col.a = alpha * s;
        strokes->drawTriangle(prev, left, next, col);
        strokes->drawTriangle(left, right, next, col);
        prev = next;
        left = right;
      }
    }
    // A few fading motes peel away from the curve.
    for (int i = 2; i < steps; i += 4) {
      const float t = float(i) / steps;
      const float s = i % 8 == 2 ? 1.f : -1.f;
      const Vec2 at = points[i] + normals[i] * s * (5 + 6 * std::sin(i * 2.f + age * 12));
      auto color = inner;
      color.a = fade * t;
      Gem(strokes, at.x, at.y, 1.5f + 1.1f * t, color);
    }
  }
};
}  // namespace market::hand
