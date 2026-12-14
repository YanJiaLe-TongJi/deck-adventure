#pragma once

#include <numeric>

#include "exploration_motion.h"
#include "wartable_manifest.h"

namespace market::wartable {
inline constexpr float kRouteClearance = .04f, kMaxDotRadius = .0115f;
inline constexpr float kDotPitch = .071f, kProjectedDotGap = .045f;

struct RouteInk {
  std::vector<Position> curve, dots;
  std::vector<std::array<Position, 3>> arrows;
  std::vector<std::array<Position, 4>> cable;
  bool printed_rail = false;
};

// The scroll already carries the sleepers and direction arrows. Only add
// two fine highlights when selected. Fast travel follows the same centre line.
inline void TracePrintedRail(RouteInk& ink, const RailGuide& guide) {
  ink.printed_rail = true;
  ink.curve = guide.points;
  const auto side = [&](size_t i, float offset) {
    const auto p = ink.curve[i];
    const auto a = ink.curve[i ? i - 1 : 0];
    const auto b = ink.curve[std::min(i + 1, ink.curve.size() - 1)];
    const float scale = offset / std::max(PlanarDistance(a, b), 1e-5f);
    return Position{p.x - (b.z - a.z) * scale, p.y, p.z + (b.x - a.x) * scale};
  };
  for (size_t i = 1; i < ink.curve.size(); ++i)
    for (float d : {-.011f, .011f})
      ink.cable.push_back({side(i - 1, d - .003f), side(i - 1, d + .003f),
                           side(i, d + .003f), side(i, d - .003f)});
}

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

inline Position PortalTraveler(Position from, Position to, float t,
                               const std::vector<Position>& arc) {
  if (arc.size() < 2) return t < .5f ? from : to;
  if (t <= 0) return from;
  if (t >= 1) return to;
  const float u = t * (arc.size() - 1);
  const size_t i = std::min(size_t(u), arc.size() - 2);
  const float attach = Ease(std::min(t, 1 - t) / .18f);
  const auto along = RouteMix(arc[i], arc[i + 1], u - i);
  auto p = RouteMix(from, to, t);
  p.x += (along.x - p.x) * attach;
  p.z += (along.z - p.z) * attach;
  const float ground = from.y + t * (to.y - from.y);
  p.y = ground + (arc[i].y + (arc[i + 1].y - arc[i].y) * (u - i) + .038f - ground) * attach;
  return p;
}
inline std::vector<RouteInk> RouteLines(const std::vector<Route>& routes,
                                        const std::vector<NodePick>& nodes,
                                        const std::vector<ZonePick>& zones = {},
                                        const std::vector<RailGuide>& guides = {}) {
  struct End {
    size_t edge;
    int side;
    float angle;
  };
  std::vector<std::vector<End>> forks(nodes.size());
  std::vector<std::array<float, 2>> angles(routes.size());
  for (size_t i = 0; i < routes.size(); ++i) {
    const auto& route = routes[i];
    if (route.cable || route.minecart || route.Teleport()) continue;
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
    if (route.minecart && length > .001f) {
      const auto guide = std::find_if(guides.begin(), guides.end(), [&](const RailGuide& g) {
        return g.from == route.from && g.to == route.to && g.directed == route.directed &&
               g.points.size() >= 2 && PlanarDistance(a, g.points.front()) <= kReach &&
               PlanarDistance(b, g.points.back()) <= kReach;
      });
      if (guide != guides.end()) {
        TracePrintedRail(line, *guide);
        continue;
      }
      // Separate the two viaducts from the vault. Draw two bronze rails and
      // sleepers, keeping the centreline for the fast-travel miniature.
      const float trimA = std::min(.23f,src.base_radius*.85f/length);
      const float trimB = std::min(.23f,dst.base_radius*.85f/length);
      const float dx=(b.x-a.x)/length, dz=(b.z-a.z)/length;
      const auto at = [&](float t,float side,float up=0) {
        auto p = RouteMix(a,b,trimA+t*(1-trimA-trimB));
        const float arch=4*t*(1-t);
        const float bend=length*arch*(route.directed ? .14f-.075f*(2*t-1) : .20f);
        p.x-=dz*(side+bend);
        p.z+=dx*(side+bend);
        p.y=kRoute+.064f+arch*(route.directed ? .23f : .31f)+
            route.height_bias*(.5f-t)*.65f+up;
        return p;
      };
      for (int j=0;j<=48;++j) {
        const float t=j/48.f, prev=(j-1)/48.f;
        line.curve.push_back(at(t,0));
        if (!j) continue;
        for (float offset : {-.018f,.018f})
          line.cable.push_back({at(prev,offset-.006f),at(prev,offset+.006f),
                                at(t,offset+.006f),at(t,offset-.006f)});
        if (j%2==0)
          line.cable.push_back({at(t-.007f,-.032f,-.004f),at(t-.007f,.032f,-.004f),
                                at(t,.032f,-.004f),at(t,-.032f,-.004f)});
        if (route.directed && j%9==5)
          line.arrows.push_back({at(t+.024f,0,.014f),at(t-.024f,.042f,.014f),
                                 at(t-.024f,-.042f,.014f)});
      }
      continue;
    }
    if (route.Teleport()) {
      // Three distinct heights keep crossing networks legible. Endpoints
      // touch the edge of the miniatures, with no ground dots or arrows.
      if (length < 1e-5f) continue;
      const float trim_a = std::min(.25f, .90f * src.base_radius / length);
      const float trim_b = std::min(.25f, .90f * dst.base_radius / length);
      // At both desk tilts the two long diagonals would otherwise appear
      // to terminate at the azure vault. Bow them to opposite sides in
      // table space. Parameterize left-to-right even for a reverse edge.
      const bool amber = route.portal_group == "amber";
      const bool violet = route.portal_group == "violet";
      const float lift = amber ? .37f : violet ? .30f : .28f;
      const float facing = b.x < a.x || (a.x == b.x && b.z < a.z) ? -1.f : 1.f;
      for (int j = 0; j <= 40; ++j) {
        const float t = float(j) / 40;
        const float arch = 4.f * t * (1 - t);
        const float side = amber ? -.20f : violet ? .14f - .075f * facing * (2 * t - 1) : 0.f;
        auto p = RouteMix(a, b, trim_a + t * (1 - trim_a - trim_b));
        p.x -= (b.z - a.z) * arch * side * facing;
        p.z += (b.x - a.x) * arch * side * facing;
        p.y = kRoute + .04f + arch * lift;
        line.curve.push_back(p);
      }
      continue;
    }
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
