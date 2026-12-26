#pragma once

#include "battle_cards.h"

namespace market::hand {
// An enemy-only cue. Self and area cards never enter the aiming renderer.
inline void EnemyAim(DrawNode* pen, Vec2 start, Vec2 goal, float radius, float seconds,
                     Vec2 meter) {
  const bool locked = radius > 0;
  const float beat = .5f + .5f * std::sin(seconds * 6);
  const Color4F edge(.26f, .016f, .047f, .98f);
  const Color4F red = locked ? Color4F(1, .12f, .14f, 1) : Color4F(.91f, .12f, .16f, .94f);
  const Color4F shine(1, .67f, .52f, 1);

  // Leave the center of the sprite visible. Four short arcs pulse only
  // on the enemy the rules would accept if released at this instant.
  if (locked) {
    radius += 1.8f * beat;
    for (int quadrant = 0; quadrant < 4; ++quadrant) {
      const float angle = quadrant * 1.5707963f;
      for (int layer = 0; layer < 2; ++layer) {
        auto point = [&](int j) { return goal + Vec2::forAngle(angle + j * .105f) * radius; };
        for (int j = -4; j < 4; ++j)
          pen->drawSegment(point(j), point(j + 1), layer ? 1.2f : 2.1f, layer ? red : edge);
      }
      const auto axis = Vec2::forAngle(angle);
      const auto outer = goal + axis * (radius + 4);
      pen->drawTriangle(outer - axis.getPerp() * 2.7f, outer + axis.getPerp() * 2.7f,
                        outer - axis * 6, shine);
    }
  }
  const float span = start.distance(goal);
  if (span < radius + 20) return;
  // Bend outward and then back into the target. Stop the arrowhead at
  // the near edge of the reticle instead of painting over the enemy.
  const Vec2 delta = goal - start;
  const float rise = std::clamp(std::abs(delta.x) * .43f, 14.f, 88.f);
  const float sweep = 18.f * std::exp(-std::abs(delta.x) / 50.f);
  Vec2 curve = start.lerp(goal, .5f) + Vec2(sweep, rise);
  // A card under the player's meter should leave the fan sideways.
  // Blend the bend as the pointer moves from one side of the hero to the other.
  const float flank = std::clamp((goal.x - meter.x) / 40.f, -1.f, 1.f);
  const float cross = std::clamp((90.f - (start.x - meter.x) * flank) / 36.f, 0.f, 1.f);
  const float above = std::clamp((goal.y - meter.y) / 20.f, 0.f, 1.f);
  if (meter.y > start.y && delta.y > 0) {
    const Vec2 around(goal.x + flank * std::min(46.f, .36f * span), start.y);
    curve = curve.lerp(around, cross * above * std::abs(flank));
  }
  // Keep the final tangent pointing into the ring even on very short drags.
  if (curve.distance(goal) < radius + 19.f) curve = start;
  const Vec2 approach = (goal - curve).getNormalized();
  const Vec2 tip = goal - approach * (locked ? radius + 2.f : 0.f);
  const float length = std::min(17.f, start.distance(tip) * .32f);
  const Vec2 base = tip - approach * (length * .65f);
  const auto point = [&](float t) { return start.lerp(curve, t).lerp(curve.lerp(base, t), t); };
  const int n = std::clamp(int(span / 5), 12, 72);
  // A tapered ribbon with a dark contour and moving highlights. The
  // outline keeps red legible in both the snow and the furnace.
  for (int layer = 0; layer < 3; ++layer) {
    const float extra = layer == 0 ? 2.7f : layer == 1 ? .95f : 0.f;
    const Color4F color = layer == 0 ? Color4F(1, .035f, .045f, .16f) : layer == 1 ? edge : red;
    auto prev = point(0);
    Vec2 side = (curve - start).getNormalized().getPerp() * (1.15f + extra);
    for (int i = 1; i <= n; ++i) {
      const float t = float(i) / n;
      const Vec2 p = point(t);
      const Vec2 tangent = (curve - start).lerp(base - curve, t).getNormalized();
      const Vec2 next = tangent.getPerp() * (1.15f + 1.2f * t + extra);
      pen->drawTriangle(prev - side, prev + side, p + next, color);
      pen->drawTriangle(prev - side, p + next, p - next, color);
      prev = p;
      side = next;
    }
  }
  const int streaks = std::max(1, int(span / 58));
  for (int j = 0; j < streaks; ++j) {
    const float t = (j + std::fmod(seconds * 1.65f, 1.f)) / streaks;
    const float end = std::min(1.f, t + 9.f / span);
    pen->drawSegment(point(t), point(end), .78f, shine);
  }
  const Vec2 normal = approach.getPerp();
  const auto wing = tip - approach * length;
  for (float sign : {-1.f, 1.f}) {
    const Vec2 side = normal * sign;
    pen->drawTriangle(tip + approach * 2, wing + side * (length * .49f + 2) - approach * 2, base,
                      edge);
    pen->drawTriangle(tip, wing + side * (length * .49f), base, red);
    pen->drawSegment(tip - approach * 2, wing + side * (length * .42f), .56f, shine);
  }
}
}  // namespace market::hand
