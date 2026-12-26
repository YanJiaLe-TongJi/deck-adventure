#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "chapter/model.h"

namespace market::hand {
// Positions are card centres in the chapter client's 960 x 540 viewport.
struct Pose {
  float x, y, scale, angle;
};
inline constexpr Pose kDraw{46, 61, .26f, -10}, kDiscard{914, 61, .26f, 10};
inline constexpr float kDealSeconds = .38f, kDiscardSeconds = .35f, kPlayedSeconds = .49f;
inline constexpr float kStagger = .073f;
inline float Unit(float t) { return std::clamp(t, 0.f, 1.f); }
inline float Smooth(float t) {
  t = Unit(t);
  return t * t * (3 - 2 * t);
}

// The highest corner in the resting fan is at y=125. Require a short
// upward pull as well, in case the press started on a raised card.
inline bool SelfRelease(act::Aim aim, float originY, float pointerY) {
  return aim == act::Aim::None && pointerY >= 137.f && pointerY - originY >= 18.f;
}

inline Pose Fan(int slot, int count, int focus = -1) {
  const float offset = slot - (count - 1) * .5f;
  const float span = std::max(1.f, (count - 1) * .5f);
  const float step = std::min(84.f, 460.f / std::max(1, count - 1));
  const float arc = offset / std::max(2.8f, span);
  const float x = 480 + offset * step;
  if (slot == focus) return {x, 98, .85f, 0};
  const float spread = std::min(25.f, 113.f - step);
  const float shift = focus < 0 ? 0.f : (slot > focus ? spread : -spread);
  return {x + shift, 66 - 2 * arc * arc, .5f, arc * 10};
}
inline Pose Blend(Pose a, Pose b, float t) {
  return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.scale + (b.scale - a.scale) * t,
          a.angle + (b.angle - a.angle) * t};
}
// Keep the pointer affordance and the upper corners below the lowest
// projected actor. Never compress the resting row to rescue a bad camera.
inline float Ceiling(float foot) { return std::max(136.f, foot - 7); }
inline Pose Inspect(Pose p, float ceiling) {
  p.scale = std::min(p.scale, (ceiling - 15) / 216);
  p.y = std::min(p.y, ceiling - 9 - p.scale * 108);
  return p;
}
inline float HalfHeight(Pose p) {
  const float a = std::abs(p.angle) * .017453293f;
  return p.scale * (108 * std::cos(a) + 84 * std::sin(a));
}
inline Pose Arc(Pose a, Pose b, float t, float height, float ceiling = 540) {
  t = std::clamp(t, 0.f, 1.f);
  auto p = Blend(a, b, t * t * (3 - 2 * t));
  // Ease out over the final 18 px of headroom instead of clipping the arc.
  const float limit = ceiling - HalfHeight(p);
  const float available = std::max(0.f, limit - p.y);
  const float soft = std::min(18.f, available);
  const float lift = height * 4 * t * (1 - t);
  const float excess = lift - (available - soft);
  if (excess > 0)
    p.y = limit - soft * soft / (soft + excess);
  else
    p.y = std::min(limit, p.y + lift);
  return p;
}
// Each flight owns its pose, never a timer that can mutate the rules.
enum class FlightKind { Play, Sweep, Exhaust, Shuffle };
inline float Flip(float t, float pivot) {
  return std::max(.025f, std::abs(std::sin(std::clamp((t - pivot) * 6.f, -1.570796f, 1.570796f))));
}
inline constexpr float kDealTurn = .68f;
inline float ReturnTurn(FlightKind kind) { return kind == FlightKind::Play ? .37f : .18f; }

inline Pose DealPose(Pose to, float t, float ceiling) {
  t = Unit(t);
  if (t == 0) return kDraw;
  if (t == 1) return to;
  const float travel = Unit(t / .92f);
  const float arc = 4 * travel * (1 - travel);
  const float settle = std::sin(Unit((t - .68f) / .32f) * 3.14159265f);
  const float reach = Smooth(travel);
  Pose p = Blend(kDraw, to, reach);
  // Keep a small silhouette over the table; reveal the face on reaching the fan.
  p.scale = .128f + (kDraw.scale - .128f) * (1 - Smooth(t / .17f)) +
            (to.scale - .128f) * Smooth((t - .65f) / .275f) + settle * .025f;
  p.angle -= 24 * arc;
  p.x += 5 * settle;
  p.y = std::min(ceiling - HalfHeight(p), p.y + 96 * arc + 4 * settle);
  return p;
}
inline Pose Outgoing(Pose from, FlightKind kind, float t, float ceiling) {
  t = Unit(t);
  if (kind == FlightKind::Exhaust)
    return Blend(from, {from.x, from.y + 52, .01f, from.angle - 13}, Smooth(t));
  if (t == 0) return from;
  const bool played = kind == FlightKind::Play;
  const bool shuffle = kind == FlightKind::Shuffle;
  const auto to = shuffle ? kDraw : kDiscard;
  if (t == 1) return to;
  if (played) {
    const float top = std::max(ceiling, from.y + HalfHeight(from));
    const auto raised = Inspect(
        {from.x + (480 - from.x) * .10f, from.y + 24, std::max(from.scale, .63f), 0}, top + 9);
    if (t < .18f) return Blend(from, raised, Smooth(t / .18f));
    from = raised;
    t = (t - .18f) / .82f;
  }
  const float arc = 4 * t * (1 - t);
  const float tiny = shuffle ? .107f : .121f;
  auto p = Blend(from, to, Smooth(t));
  p.scale = tiny + (from.scale - tiny) * (1 - Smooth(t / .36f)) +
            (to.scale - tiny) * Smooth((t - .86f) / .14f);
  p.angle += arc * (shuffle ? -27.f : 32.f);
  // A self card may have been released high over the board. Carry it
  // continuously back below the combatants, without snapping on release.
  const float floor = std::max(0.f, from.y + HalfHeight(from) - ceiling) * (1 - Smooth(t / .5f));
  const float lift = shuffle ? 88.f : played ? 73.f : 84.f;
  const float available = std::max(0.f, ceiling + floor - (std::max(from.y, to.y) + 21));
  p.y = std::min(ceiling + floor - HalfHeight(p), p.y + arc * std::min(lift, available));
  return p;
}

enum class Move { Stay, Discard, Exhaust };
struct Change {
  std::vector<Move> before;
  int kept = 0;
  int redraw_at = -1;
};

// Apply() leaves surviving hand cards in order, then appends draws. Always
// send the old hand out on End, even if a shuffle returns identical copies.
inline Change Resolve(const std::vector<act::Copy>& old, int draw, act::Action action,
                      const act::Fight& after) {
  Change change;
  for (int i = 0; i < static_cast<int>(old.size()); ++i) {
    Move move = Move::Stay;
    if (action.kind == act::Action::End)
      move = old[i].kind == act::Card::AscendersBane ? Move::Exhaust : Move::Discard;
    else if (action.kind == act::Action::Play) {
      if (action.index == i)
        move = after.last_play_discarded ? Move::Discard : Move::Exhaust;
      else if (old[action.index].kind == act::Card::FiendFire)
        move = Move::Exhaust;
    }
    change.before.push_back(move);
    if (move == Move::Stay) ++change.kept;
  }
  if (change.kept + draw < static_cast<int>(after.hand.size()))
    change.redraw_at = change.kept + draw;
  return change;
}
}  // namespace market::hand
