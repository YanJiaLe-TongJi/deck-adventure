#pragma once

#include <algorithm>
#include <cmath>

namespace market::motion {
inline constexpr float SpeedScale(bool sprint) { return sprint ? 2.f : 1.f; }
inline constexpr float WalkBudget(float speed, float dt, bool sprint) {
  return speed * dt * SpeedScale(sprint);
}
inline constexpr float StrideScale(bool sprint) { return sprint ? 1.7f : 1.f; }
// Measure supported feet before committing a district change. On one plane
// the first ratio is exactly cos(slope). A tread boundary can change the
// grade, so bracket the last partial step against the actual height field.
// A nonpositive measurement means no support (let the caller try sliding).
template <class Measure>
float FitSurfaceStep(float budget, Measure metres) {
  if (!(budget > 0)) return 0;
  const float full = metres(1.f);
  if (!(full > 0)) return 0;
  if (full <= budget) return 1;
  float lo = 0, hi = 1, t = budget / full;
  for (int i = 0; i < 15; ++i) {
    const float d = metres(t);
    if (d > 0 && d <= budget) {
      lo = t;
      if (budget - d < .000002f) break;
    } else {
      hi = t;
    }
    t = (lo + hi) * .5f;
  }
  return lo;
}

inline constexpr float kDeskHopSeconds = .35f;

inline float HopProgress(float elapsed) {
  const float t = std::clamp(elapsed / kDeskHopSeconds, 0.f, 1.f);
  return t * t * (3 - 2 * t);
}
inline float HopLift(float t, bool cable) {
  return 4 * t * (1 - t) * (cable ? .25f : .103f);
}
}  // namespace market::motion
