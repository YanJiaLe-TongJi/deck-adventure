#pragma once
#include "market_render.h"

namespace market {
inline constexpr float kTownFov = 24.f;
inline constexpr float kCanyonNear = 2.5f, kCanyonFar = 240.f;
struct TownCameraPose {
  Vec3 target;
  float yaw, pitch, distance;  // Degrees, degrees, metres.
  Vec3 Right() const {
    const float angle = CC_DEGREES_TO_RADIANS(yaw);
    return {std::cos(angle), 0, -std::sin(angle)};
  }
  Vec3 Back() const {
    const float tilt = CC_DEGREES_TO_RADIANS(pitch);
    const auto r = Right();
    return {-r.z * std::cos(tilt), std::sin(tilt), r.x * std::cos(tilt)};
  }
};

class CanyonCameraRig {
 public:
  static constexpr float kDefaultYaw = -8.f, kFollowDistance = 33.5f, kFlightDolly = 7.f;
  // Keep these in step with canyon_lens.frag and winter.frag.
  static constexpr float kFocusDistance = 34.f, kDepthRange = 120.f;
  void Reset(Vec3 feet) {
    track_.Reset(feet + Vec3(0, 1.35f, 0));
    flight_.Reset(0);
    lead_.Reset(Vec3::ZERO);
  }
  void Turn(int direction) {
    goal_yaw_ = std::clamp(goal_yaw_ + 30.f * direction, -30.f, 30.f);
  }
  void Update(Vec3 feet, float dt, float cable = 0.f, Vec3 heading = Vec3::ZERO) {
    yaw_.Advance(goal_yaw_, dt, 13.f);
    // Normal follow damps XZ and height, while cable flight tracks the much
    // faster rider without leaving them outside the central sharp band.
    lead_.Advance(heading*(1.65f*cable),dt,11.f);
    track_.Advance(feet + Vec3(0, 1.35f, 0), dt, 14.f + 37.f*cable);
    flight_.Advance(cable, dt, 14.f);
  }
  TownCameraPose Pose() const {
    const float flight = std::clamp(flight_.value, 0.f, 1.f);
    return {track_.value+lead_.value, kDefaultYaw + yaw_.value, 24.f + 2.f*flight,
            kFollowDistance + kFlightDolly*flight};
  }
  static float FocusOffset(const TownCameraPose& p, Vec3 feet) {
    const Vec3 back = p.Back();
    const Vec3 eye = p.target + p.distance*back;
    return kFocusDistance - (feet + Vec3(0, .72f, 0) - eye).dot(-back);
  }

 private:
  template <class T>
  struct Spring {
    T value{}, velocity{};
    void Reset(T v) { value = v; velocity = T{}; }
    void Advance(T goal, float dt, float frequency) {
      const T error = value - goal;
      const T impulse = velocity + error*frequency;
      const float fade = std::exp(-frequency*dt);
      value = goal + (error + impulse*dt)*fade;
      velocity = (velocity - impulse*(frequency*dt))*fade;
    }
  };
  Spring<Vec3> track_, lead_;
  Spring<float> yaw_, flight_;
  float goal_yaw_ = 0;
};

inline TownCameraPose ExplorationCamera(Vec2 feet, float height, float yaw) {
  auto weight = [&](Vec2 centre, float inner, float outer) {
    const float t = std::clamp((outer - feet.distance(centre)) / (outer - inner), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
  };
  const float wide = weight({-16.65f, 18.3f}, 7.5f, 17.5f);
  TownCameraPose p{{feet.x, height + 1.30f, -feet.y - 1.50f}, yaw + 4.f * (1.f - wide),
                   24.f + 5.f * wide, 25.f + 9.3f * wide};
  p.target.x += (-16.65f - p.target.x) * wide * .25f;
  p.target.z += (-19.f - p.target.z) * wide * .30f;
#define TOWN_CAMERA(x, y, inner, outer, dx, dy, dz, dist, tilt, turn)           \
  {                                                                           \
    const float w = weight({float(x), float(y)}, float(inner), float(outer));  \
    p.target += Vec3(float(dx), float(dy), float(dz)) * w;                      \
    p.distance += float(dist) * w;                                             \
    p.pitch += float(tilt) * w;                                                 \
    p.yaw += float(turn) * w;                                                   \
  }
// The same local framing data is consumed by the offline sightline survey.
#include "town_camera_rig.inc"
#undef TOWN_CAMERA
  return p;
}

inline Vec3 CombatPan(const TownCameraPose& pose, Vec2 centre) {
  const auto right = pose.Right();
  const Vec3 rear(-right.z, 0, right.x);
  const Vec3 delta = Vec3(centre.x, pose.target.y, -centre.y) - pose.target;
  return right * std::clamp(delta.dot(right), -1.45f, 1.45f) + rear * 1.15f;
}
}  // namespace market
