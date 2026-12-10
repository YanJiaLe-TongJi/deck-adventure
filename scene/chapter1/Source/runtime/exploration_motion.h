#pragma once

#include <algorithm>
#include <cmath>

namespace market::motion {
inline constexpr float SpeedScale(bool sprint) { return sprint ? 2.f : 1.f; }
inline constexpr float WalkBudget(float speed, float dt, bool sprint) {
  return speed * dt * SpeedScale(sprint);
}
inline constexpr float StrideScale(bool sprint) { return sprint ? 1.7f : 1.f; }
inline constexpr float kDeskHopSeconds = .35f;

inline float HopProgress(float elapsed) {
  const float t = std::clamp(elapsed / kDeskHopSeconds, 0.f, 1.f);
  return t * t * (3 - 2 * t);
}
inline float HopLift(float t, bool cable) {
  return 4 * t * (1 - t) * (cable ? .25f : .103f);
}
}  // namespace market::motion
