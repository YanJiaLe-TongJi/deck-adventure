#include <cmath>
#include <iostream>
#include <stdexcept>

#include "scene/chapter1/Source/runtime/canyon_walk_motion.h"

namespace {
using namespace market;
using exploration::Vec3;
void Check(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}

double Walk(int degrees, int fps, bool sprint) {
  const double slope = std::tan(degrees * canyon_motion::kPi / 180.);
  const float speed = canyon_motion::kWalkSpeed * motion::SpeedScale(sprint);
  const float budget = motion::WalkBudget(canyon_motion::kWalkSpeed, 1.f / fps, sprint);
  double metres = 0, horizontal = 0;
  Vec3 tangent{};
  const auto distance = [&](Vec3 d) {
    const double run = std::hypot(double(d.x), double(d.z));
    return float(std::hypot(run, run * slope));
  };
  for (int i = 0; i < fps; ++i) {
    const auto before = metres;
    const float stride = canyon_motion::WalkSurface(
        {.6f, 0, -.8f}, tangent, budget, .045f, distance,
        [&](Vec3 d) {
          horizontal += std::hypot(double(d.x), double(d.z));
          metres += distance(d);
          return distance(d);
        },
        [] { return true; });
    Check(metres - before <= budget + 1e-6, "overspent the last partial step");
    Check(std::abs(stride - (metres - before)) < 1e-6, "stride lost surface distance");
  }
  Check(metres <= speed * 1.03 && std::abs(metres - speed) < .002, "wrong surface speed");
  Check(std::abs(horizontal - speed / std::sqrt(1. + slope * slope)) < .002,
        "wrong horizontal projection");
  std::cout << degrees << " deg " << fps << " Hz speed=" << speed << " arc=" << metres
            << " horizontal=" << horizontal << '\n';
  return metres;
}
}  // namespace

int main() {
  for (int fps : {10, 30, 60, 144}) {
    for (bool sprint : {false, true}) {
      const double flat = Walk(0, fps, sprint);
      for (int slope : {28, -28, 45, -45})
        Check(Walk(slope, fps, sprint) <= flat + .00002, "stairs faster than level ground");
    }
  }
  // A change in grade inside the last step invalidates a single cosine estimate.
  const auto tread = [](float t) { return std::hypot(.05f * t, std::max(0.f, .1f * t - .04f)); };
  const float fraction = market::motion::FitSurfaceStep(.04f, tread);
  Check(tread(fraction) <= .04f && tread(fraction) > .03999f, "tread boundary");
}
