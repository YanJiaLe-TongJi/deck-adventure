#pragma once

#include <numeric>

#include "exploration_motion.h"
#include "wartable_layout.h"

namespace market::wartable {
inline constexpr float kRouteClearance = .04f, kMaxDotRadius = .0115f;
inline constexpr float kDotPitch = .071f, kProjectedDotGap = .045f;

struct RouteInk {
  std::vector<Position> curve, dots;
  std::vector<std::array<Position, 3>> arrows;
  std::vector<std::array<Position, 4>> cable;
};

// Conservative spacing in the shallow camera, before perspective. The high
// camera foreshortens Z less, so it needs no separate set of baked positions.
inline float DotDistance(Position a, Position b) {
  const float x = a.x - b.x, z = a.z - b.z;
  return std::hypot(x, z * .64f);
}
inline Position RouteMix(Position a, Position b, float t) {
  return {a.x + (b.x - a.x) * t, kRoute, a.z + (b.z - a.z) * t};
}

inline Position TravelerRoute(Position from, Position to, float t, bool cable,
                              const std::vector<Position>& curve = {}) {
  if (t <= 0) return from;
  if (t >= 1) return to;
  const float lift = motion::HopLift(t, cable);
  Position p{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t + lift,
             from.z + (to.z - from.z) * t};
  if (cable && curve.size() > 1) {
    const float u = std::clamp((t - .15f) / .70f, 0.f, 1.f) * (curve.size() - 1);
    const auto i = std::min(static_cast<size_t>(u), curve.size() - 2);
    const float mix = u - i;
    const float y = curve[i].y + (curve[i + 1].y - curve[i].y) * mix;
    // Lift off the two chess sockets, follow the sagging cable, then land.
    const float attach = std::min({t / .15f, (1 - t) / .15f, 1.f});
    p.y += (y - p.y + .039f) * attach;
  }
  return p;
}

inline std::vector<RouteInk> RouteLines(const std::vector<Route>& routes,
                                        const std::vector<NodePick>& nodes,
                                        const std::vector<ZonePick>& zones = {}) {
  struct End {
    size_t edge;
    int side;
    float angle;
  };
  std::vector<std::vector<End>> forks(nodes.size());
  std::vector<std::array<float, 2>> angles(routes.size());
  for (size_t i = 0; i < routes.size(); ++i) {
    const auto& route = routes[i];
    if (route.cable) continue;
    const auto a = nodes[route.from].pin, b = nodes[route.to].pin;
    forks[route.from].push_back({i, 0, std::atan2(b.z - a.z, b.x - a.x)});
    forks[route.to].push_back({i, 1, std::atan2(a.z - b.z, a.x - b.x)});
  }
  for (auto& fork : forks) {
    std::stable_sort(fork.begin(), fork.end(), [](End a, End b) { return a.angle < b.angle; });
    if (fork.size() > 1) {
      const float gap = std::min(.86f, 1.8f * kPi / fork.size());
      // Separate only the headings that need it, including across -pi/pi.
      // The original circular order is preserved.
      for (int pass = 0; pass < 48; ++pass)
        for (size_t i = 0; i < fork.size(); ++i) {
          auto& left = fork[i];
          auto& right = fork[(i + 1) % fork.size()];
          const float error =
              gap - (right.angle - left.angle + (i + 1 == fork.size() ? 2 * kPi : 0));
          if (error > 0) {
            left.angle -= error * .5f;
            right.angle += error * .5f;
          }
        }
    }
    for (const auto end : fork) angles[end.edge][end.side] = end.angle;
  }

  std::vector<RouteInk> ink(routes.size());
  std::vector<size_t> order(routes.size());
  std::iota(order.begin(), order.end(), 0);
  const auto rank = [&](size_t i) { return 2 * routes[i].next + routes[i].history; };
  std::stable_sort(order.begin(), order.end(),
                   [&](size_t a, size_t b) { return rank(a) > rank(b); });
  std::vector<Position> occupied;
  for (size_t i : order) {
    const auto& route = routes[i];
    const auto& src = nodes[route.from];
    const auto& dst = nodes[route.to];
    const auto a = src.pin, b = dst.pin;
    const float length = PlanarDistance(a, b);
    auto& line = ink[i];
    if (route.cable) {
      if (length < 1e-5f) continue;
      const float dx = (b.x - a.x) / length, dz = (b.z - a.z) / length;
      const float trim_a = std::min(length * .28f, src.base_radius * .75f);
      const float trim_b = std::min(length * .28f, dst.base_radius * .75f);
      const auto at = [&](float t, float side = 0, float lift = 0) {
        const float along = trim_a + (length - trim_a - trim_b) * t;
        return Position{a.x + dx * along - dz * side,
                        kRoute + .16f + route.height_bias * (.5f - t) - .032f * t * (1.f - t) + lift,
                        a.z + dz * along + dx * side};
      };
      constexpr int segments = 20;
      for (int j = 0; j <= segments; ++j) {
        const float t = float(j) / segments;
        line.curve.push_back(at(t));
        if (j) {
          const float prev = float(j - 1) / segments;
          line.cable.push_back({at(prev, -.009f), at(prev, .009f), at(t, .009f), at(t, -.009f)});
        }
      }
      const int markers = std::clamp(int(length / .23f), 1, 6);
      const float size = std::min(.095f, length * .20f) / (length - trim_a - trim_b);
      for (int j = 1; j <= markers; ++j) {
        const float t = float(j) / (markers + 1);
        const float tail = t - size * .48f;
        const float wing = std::min(.032f, length * .13f);
        line.arrows.push_back({at(t + size * .52f, 0, .008f), at(tail, wing, .008f),
                               at(tail, -wing, .008f)});
      }
      continue;
    }
    const float ra = src.base_radius + kRouteClearance, rb = dst.base_radius + kRouteClearance;
    if (length <= ra + rb + 2 * kMaxDotRadius) continue;
    const auto control = [&](Position p, float r, float angle) {
      const float arm = std::min(length * .48f, r + .21f);
      return Position{p.x + arm * std::cos(angle), kRoute, p.z + arm * std::sin(angle)};
    };
    const auto c = control(a, ra, angles[i][0]), d = control(b, rb, angles[i][1]);
    const auto at = [&](float t) {
      const auto ac = RouteMix(a, c, t), cd = RouteMix(c, d, t), db = RouteMix(d, b, t);
      return RouteMix(RouteMix(ac, cd, t), RouteMix(cd, db, t), t);
    };
    constexpr int samples = 96;
    const auto clip = [&](Position center, float radius, bool from_end) {
      const auto eval = [&](float t) { return at(from_end ? 1 - t : t); };
      for (int step = 1; step <= samples; ++step) {
        float hi = float(step) / samples;
        if (PlanarDistance(center, eval(hi)) < radius) continue;
        float lo = float(step - 1) / samples;
        for (int j = 0; j < 18; ++j) {
          const float mid = (lo + hi) * .5f;
          if (PlanarDistance(center, eval(mid)) < radius)
            lo = mid;
          else
            hi = mid;
        }
        return from_end ? 1 - hi : hi;
      }
      return from_end ? 0.f : 1.f;
    };
    const float start = clip(a, ra, false), end = clip(b, rb, true);
    if (end <= start) continue;
    std::array<float, samples + 1> distance{};
    for (int s = 0; s <= samples; ++s) {
      line.curve.push_back(at(start + (end - start) * (float(s) / samples)));
      if (s) distance[s] = distance[s - 1] + PlanarDistance(line.curve[s - 1], line.curve[s]);
    }
    // Center the dot train between the trimmed ends so both sockets get an
    // equal margin. Reserve actual dot radius, including while highlighted.
    const float span = distance.back() - 2 * kMaxDotRadius;
    if (span < 0) continue;
    const int intervals = int(span / kDotPitch);
    const float first = (distance.back() - intervals * kDotPitch) * .5f;
    int segment = 1;
    for (int j = 0; j <= intervals; ++j) {
      const float step = first + j * kDotPitch;
      while (distance[segment] < step && segment < samples) ++segment;
      const auto p = RouteMix(line.curve[segment - 1], line.curve[segment],
                              (step - distance[segment - 1]) /
                                  std::max(1e-6f, distance[segment] - distance[segment - 1]));
      if (std::abs(p.x) + kMaxDotRadius >= kWidth * .5f ||
          std::abs(p.z) + kMaxDotRadius >= kDepth * .5f)
        continue;
      if (std::any_of(nodes.begin(), nodes.end(), [&](const NodePick& n) {
            return !n.closed && PlanarDistance(p, n.pin) <
                                    n.base_radius + kRouteClearance + kMaxDotRadius - 1e-5f;
          }))
        continue;
      if (std::any_of(zones.begin(), zones.end(), [&](const ZonePick& zone) {
            return std::hypot((p.x - zone.anchor.x) / zone.rx, (p.z - zone.anchor.z) / zone.rz) <
                   .91f;
          }))
        continue;
      if (std::any_of(occupied.begin(), occupied.end(),
                      [&](Position q) { return DotDistance(p, q) < kProjectedDotGap; }))
        continue;
      line.dots.push_back(p);
      occupied.push_back(p);
    }
  }
  return ink;
}
}  // namespace market::wartable
