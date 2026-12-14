#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "core/exploration/exploration.h"

namespace market::streaming {
using exploration::Vec3;
struct WorldBounds {
  Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  bool Valid() const { return lo.x <= hi.x && lo.y <= hi.y && lo.z <= hi.z; }
  void Include(Vec3 p) {
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
};

// Each plane points inward. Reject only when the AABB's most positive
// vertex is outside, so a bridge or corner crossing a plane stays visible.
class ViewFrustum {
 public:
  ViewFrustum(Vec3 eye, Vec3 right, Vec3 back, float vertical_fov, float aspect, float near_plane,
              float far_plane, float margin = 1.4f) {
    const auto up = Vec3{back.y * right.z - back.z * right.y, back.z * right.x - back.x * right.z,
                         back.x * right.y - back.y * right.x};
    auto plane = [&](Vec3 axis, float axial, float lateral, float offset = 0) {
      Vec3 n{axis.x * lateral - back.x * axial, axis.y * lateral - back.y * axial,
             axis.z * lateral - back.z * axial};
      return Plane{n, offset - Dot(n, eye) + margin * std::sqrt(Dot(n, n))};
    };
    const float v = std::tan((vertical_fov * .5f + 1.25f) * .01745329252f);
    planes_ = {plane(right, v * aspect, 1),
               plane(right, v * aspect, -1),
               plane(up, v, 1),
               plane(up, v, -1),
               plane({}, 1, 0, -near_plane),
               plane({}, -1, 0, far_plane)};
  }
  bool Intersects(const WorldBounds& box) const {
    if (!box.Valid()) return false;
    for (const auto& p : planes_) {
      const Vec3 support{p.n.x >= 0 ? box.hi.x : box.lo.x, p.n.y >= 0 ? box.hi.y : box.lo.y,
                         p.n.z >= 0 ? box.hi.z : box.lo.z};
      if (Dot(support, p.n) + p.d < 0) return false;
    }
    return true;
  }

 private:
  static float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
  struct Plane {
    Vec3 n;
    float d;
  };
  std::array<Plane, 6> planes_;
};

struct VisibilityHold {
  float until = -1;
  bool Test(bool wanted, float clock) {
    if (wanted) until = clock + .20f;
    return wanted || clock < until;
  }
};
}  // namespace market::streaming
