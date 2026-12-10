#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "core/exploration/exploration.h"

namespace market::canyon_motion {
using exploration::Vec3;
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
  if (attempt(wanted)) return true;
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

class Footwork {
 public:
  void Reset(float y) { *this=Footwork{}; visual_y=y; }
  void Track(float y,float dt) {
    const float error=visual_y-y, impulse=velocity_+20.f*error;
    const float fade=std::exp(-20.f*dt);
    const float offset=(error+impulse*dt)*fade;
    visual_y=y+std::clamp(offset,-.24f,.24f);
    velocity_=std::abs(offset)>.24f ? 0.f : (velocity_-20.f*impulse*dt)*fade;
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
  float Cadence() const { return grade>.14f ? .86f : grade<-.14f ? 1.08f : 1.f; }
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
