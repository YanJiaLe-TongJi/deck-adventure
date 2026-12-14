#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "core/exploration/exploration.h"
#include "exploration_motion.h"

namespace market::canyon_motion {
using exploration::Vec3;
inline constexpr float kWalkSpeed = 6.4f;
inline constexpr float kPi = 3.14159265358979323846f;

// The paired angles make equal forward progress. Prefer the previous
// successful tangent on ties, so adjacent raster cells do not flip sides.
template<class TryStep>
bool Steer(Vec3 wanted, Vec3& tangent, TryStep try_step) {
  const auto attempt=[&](Vec3 d) {
    if (std::hypot(d.x,d.z)<.00001f || !try_step(d)) return false;
    tangent=d;
    return true;
  };
  // Preserve a preferred wall tangent through a one-cell notch. Straight
  // motion still wins immediately, but must not erase the side preference.
  const float length = std::hypot(wanted.x, wanted.z);
  if (!(length > .00001f)) return false;
  if (tangent.x * wanted.x + tangent.z * wanted.z <= 0) tangent = {};
  if (try_step(wanted)) {
    tangent.x *= .88f;
    tangent.z *= .88f;
    return true;
  }
  const float cross = tangent.z * wanted.x - tangent.x * wanted.z;
  if (std::abs(cross) > .06f * length * length) {
    const float norm = std::hypot(tangent.x, tangent.z);
    const float projection = (wanted.x * tangent.x + wanted.z * tangent.z) / (norm * norm);
    if (projection > 0 && attempt({tangent.x * projection, 0, tangent.z * projection})) return true;
  }
  const bool right=tangent.z*wanted.x-tangent.x*wanted.z>=0;
  for (float degrees : {25.f,50.f,72.f}) {
    const float c=std::cos(degrees*kPi/180), s=std::sin(degrees*kPi/180);
    for (float sign : {right ? 1.f : -1.f,right ? -1.f : 1.f})
      if (attempt({c*(c*wanted.x-sign*s*wanted.z),0,c*(sign*s*wanted.x+c*wanted.z)}))
        return true;
  }
  const Vec3 x{wanted.x,0,0}, z{0,0,wanted.z};
  return std::abs(wanted.x)>=std::abs(wanted.z) ? attempt(x) || attempt(z)
                                              : attempt(z) || attempt(x);
}

// Each attempt measures an uncommitted, supported endpoint. Only the
// accepted fraction may consume AP or trigger an encounter at a seam.
template <class Measure, class Commit, class CanWalk>
float WalkSurface(Vec3 direction, Vec3& tangent, float budget, float max_step,
                  Measure measure, Commit commit, CanWalk can_walk) {
  float travelled = 0;
  while (budget > .00001f && can_walk()) {
    const float slice = std::min(budget, max_step);
    float moved = 0;
    const auto attempt = [&](Vec3 d) {
      const auto offset = [&](float t) { return Vec3{d.x * t, 0, d.z * t}; };
      const float t = motion::FitSurfaceStep(budget, [&](float x) { return measure(offset(x)); });
      if (!t) return false;
      moved = commit(offset(t));
      return moved > 0;
    };
    if (!Steer({direction.x * slice, 0, direction.z * slice}, tangent, attempt)) break;
    travelled += moved;
    // A wall consumes the rejected normal component of the input as well.
    budget -= std::max(slice, moved);
  }
  return travelled;
}

class Footwork {
 public:
  void Reset(float y) { *this=Footwork{}; visual_y=y; }
  void Track(float y,float dt) {
    const float error=visual_y-y, impulse=velocity_+20.f*error;
    const float fade=std::exp(-20.f*dt);
    const float offset=(error+impulse*dt)*fade;
    constexpr float max_lag = .055f;
    visual_y = y + std::clamp(offset, -max_lag, max_lag);
    velocity_ = std::abs(offset) > max_lag ? 0.f : (velocity_ - 20.f * impulse * dt) * fade;
  }
  void Walk(Vec3 delta,float dt) {
    const float ds=std::hypot(delta.x,delta.z);
    const float goal=std::clamp(delta.y/std::max(ds,.001f),-2.f,2.f);
    grade+=(goal-grade)*(1-std::exp(-16.f*dt));
    stop_age_=0;
    weight_=std::clamp((std::abs(grade)-.14f)/.16f,0.f,1.f);
  }
  void Stop(float dt) {
    if (stop_age_==0) { stop_grade_=grade; stop_weight_=weight_; }
    stop_age_=std::min(.12f,stop_age_+dt);
    const float t=stop_age_/.12f, fade=1-t*t*(3-2*t);
    grade=stop_grade_*fade;
    weight_=stop_weight_*fade;
  }
  float Cadence() const {
    const float target = grade > 0 ? .86f : 1.08f;
    return weight_ >= 1 ? target : 1 + (target - 1) * weight_ * weight_ * (3 - 2 * weight_);
  }
  float Lift(float stride) const {
    const float arc=std::abs(std::sin(stride*kPi*.5f));
    return weight_*(grade>0 ? .045f*arc : -.025f*arc*arc);
  }
  float Lean(float screen_direction) const {
    return weight_*screen_direction*(grade>0 ? 3.5f : -2.5f);
  }
  float visual_y=0, grade=0;
 private:
  float velocity_=0, weight_=0, stop_age_=0, stop_grade_=0, stop_weight_=0;
};
}  // namespace market::canyon_motion
