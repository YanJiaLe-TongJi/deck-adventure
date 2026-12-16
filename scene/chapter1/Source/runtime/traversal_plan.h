#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "canyon_walk_surface.h"
#include "chapter/advisor.h"
#include "chunk_streamer.h"
#include "minecart_traversal.h"
#include "view/zipline_presentation.h"

namespace market::travel {
using canyon_mesh::WalkSurface;
using exploration::EdgeTraversal;
using exploration::Vec3;
using streaming::PortalPad;

// World-space pads are offset from the workshop pins. Only an authored edge
// creates an exit: the two azure workshops cannot jump directly to each other.
inline std::vector<int> Exits(const exploration::ExplorationEngine& map) {
  auto moves = map.GetLegalMoves();
  moves.erase(
      std::remove_if(moves.begin(), moves.end(),
                     [&](int to) {
                       const auto& config = map.config();
                       return !config.edges[config.FindEdge(map.current(), to)].IsTeleport();
                     }),
      moves.end());
  return moves;
}

inline bool Within(const PortalPad& pad, Vec3 feet) {
  return std::abs(feet.y - pad.center.y) < .38f &&
         wartable::PlanarDistance(feet, pad.center) <= pad.radius;
}

inline std::optional<Vec3> PadFoot(const WalkSurface& surface, int node, const PortalPad& pad) {
  if (!surface.Bake().Loaded()) return {};
  const auto center = surface.Step(node, pad.center, pad.center);
  if (!center || center->region != node) return {};
  const auto p = center->foot;
  // The navigation was already eroded for a 22 cm actor. Check the full
  // landing footprint and a walkable way off the pad, even on the vault island.
  bool exit = false;
  for (auto d : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}}) {
    const auto side = surface.Trace(node, node, p, {p.x + .22f * d.x, p.y, p.z + .22f * d.z});
    if (!side || std::abs(side->y - p.y) > .18f) return {};
    const float step = pad.radius + .15f;
    if (surface.Trace(node, node, p, {p.x + step * d.x, p.y, p.z + step * d.z})) exit = true;
  }
  return exit ? std::optional<Vec3>(p) : std::nullopt;
}

struct Plan {
  int from, to, edge;
  EdgeTraversal traversal;
  std::uint64_t fingerprint;
  Vec3 launch{}, landing{};
  std::vector<Vec3> walk;  // Excludes the start, includes the final supported foot.
  exploration::presentation::ZipCable cable{};
  std::vector<Vec3> steps;  // Supported substeps for constant-speed playback.
};

// One shared preflight for map clicks, desk hops and physical interactions.
// No gameplay state, event queue or random stream is mutated during pathfinding.
inline std::optional<Plan> Prepare(const act::Run& run, const WalkSurface& nav,
                                   const streaming::ChunkManifest& manifest, Vec3 feet, int to,
                                   std::string& reason, const cart::Network* rails = nullptr) {
  using namespace exploration::presentation;
  const auto reject = [&](const char* why) {
    reason = why;
    return std::optional<Plan>{};
  };
  reason.clear();
  if (!act::InValley(run) || run.screen != act::Screen::Map) return reject("当前无法移动");
  const auto& map = *run.exploration;
  const auto& c = map.config();
  const int from = map.current(), edge = c.FindEdge(from, to);
  const auto legal = map.GetLegalMoves();
  if (edge < 0 || std::find(legal.begin(), legal.end(), to) == legal.end())
    return reject("道路或祭坛已封锁");
  const auto standing = nav.Step(from, feet, feet);
  if (!standing || (standing->region >= 0 && standing->region != from))
    return reject("当前脚点没有支撑");
  Plan plan{from, to, edge, c.edges[edge].traversal, act::Fingerprint(run)};
  auto cursor = standing->foot;
  const auto walk = [&](int destination, Vec3 goal) {
    const auto points = nav.Path(from, destination, cursor, goal);
    if (points.empty()) return false;
    plan.walk.insert(plan.walk.end(), points.begin(), points.end());
    cursor = points.back();
    return true;
  };
  switch (plan.traversal) {
    case EdgeTraversal::kRoad: {
      const auto target = nav.Anchor(to);
      const auto hit = nav.Step(to, target, target);
      if (!hit || hit->region != to) return reject("目的地缺少可站立的地面");
      if (!walk(from, nav.Anchor(from))) return reject("无法走到当前路口");
      const auto survey = WalkSurface::Road(c, from, to);
      auto p = cursor;
      std::vector<Vec3> route;
      for (size_t i = 1; i < survey.size(); ++i) {
        const auto q = nav.Trace(from, to, p, i + 1 == survey.size() ? hit->foot : survey[i]);
        if (!q) {
          route.clear();
          break;
        }
        route.push_back(p = *q);
      }
      if (!route.empty() && std::abs(p.y - hit->foot.y) <= .05f) {
        plan.walk.insert(plan.walk.end(), route.begin(), route.end());
        cursor = p;
      } else if (!walk(to, hit->foot)) {
        return reject("路线没有连续支撑，已留在原地");
      }
      if (std::abs(cursor.y - hit->foot.y) > .05f ||
          wartable::PlanarDistance(cursor, hit->foot) > .03f)
        return reject("路线落点高度不匹配");
      plan.landing = cursor;
      break;
    }
    case EdgeTraversal::kZipline: {
      plan.cable = CableFor(c, from, to);
      auto start = plan.cable.launch, end = plan.cable.arrival;
      start.y -= plan.cable.surveyed ? 1.82f : 2.15f;
      end.y -= plan.cable.surveyed ? .66f : 2.15f;
      if (plan.cable.surveyed) {
        const float length = std::max(.001f, wartable::PlanarDistance(start, end));
        end.x += .85f * (end.x - start.x) / length;
        end.z += .85f * (end.z - start.z) / length;
      }
      const auto launch = nav.StationFoot(from, start);
      const auto arrival = nav.StationFoot(to, end);
      if (!launch || !arrival || !walk(from, *launch)) return reject("滑索站台或接近路线不可用");
      plan.launch = *launch;
      plan.landing = *arrival;
      break;
    }
    case EdgeTraversal::kMinecart: {
      const auto* line = rails ? rails->Find(from,to) : nullptr;
      if (!line) return reject("矿车线路不可用或方向相反");
      const auto dock = [&](int id) -> std::optional<Vec3> {
        const auto p=line->Dock(id);
        const auto hit=nav.Step(id,p,p);
        if (!hit || hit->region!=id || std::abs(hit->foot.y-p.y)>.35f) return {};
        return hit->foot;
      };
      const auto launch=dock(from), landing=dock(to);
      if (!launch || !landing || !walk(from,*launch) ||
          nav.Path(to,to,*landing,nav.Anchor(to)).empty())
        return reject("矿车站台没有安全的进出路线");
      plan.launch=*launch;
      plan.landing=*landing;
      break;
    }
    case EdgeTraversal::kTeleport: {
      const auto a = manifest.portal_pads.find(from), b = manifest.portal_pads.find(to);
      if (a == manifest.portal_pads.end() || b == manifest.portal_pads.end() ||
          a->second.group != c.edges[edge].portal_group || b->second.group != a->second.group)
        return reject("祭坛网络不匹配");
      const auto launch = PadFoot(nav, from, a->second), arrival = PadFoot(nav, to, b->second);
      if (!launch || !arrival || !walk(from, *launch)) return reject("传送阵台缺少安全落点或出口");
      plan.launch = *launch;
      plan.landing = *arrival;
      break;
    }
  }
  // A survey chord with level endpoints can contain a whole flight of
  // stairs. Keep the supported 3-D polyline before committing AP so playback
  // never has to guess the floor or discover a missing tread mid-walk.
  cursor = standing->foot;
  const int arrival = plan.traversal == EdgeTraversal::kRoad ? to : from;
  for (const auto& goal : plan.walk) {
    const auto end = nav.Trace(from, arrival, cursor, goal, &plan.steps);
    if (!end || std::abs(end->y - goal.y) > .05f) return reject("路线中途缺少连续支撑");
    cursor = *end;
  }
  return plan;
}

inline bool Commit(act::Run& run, const Plan& plan) {
  if (!act::InValley(run) || run.screen != act::Screen::Map ||
      run.exploration->current() != plan.from || act::Fingerprint(run) != plan.fingerprint)
    return false;
  const auto& map = *run.exploration;
  if (plan.edge < 0 || map.config().FindEdge(plan.from, plan.to) != plan.edge ||
      map.config().edges[plan.edge].traversal != plan.traversal || map.blocked()[plan.edge])
    return false;
  auto next = run;
  if (!act::Travel(next, plan.to)) return false;
  run = std::move(next);
  return true;
}

// A cut always yields one fully covered frame, even when a long frame crosses
// the midpoint. Arm only after release (or a deliberate step off the arrival).
class PortalTransition {
 public:
  static constexpr float kFade = .25f;
  bool Begin() {
    if (Active() || latched_) return false;
    phase_ = Phase::Out;
    age_ = 0;
    latched_ = true;
    return true;
  }
  bool Active() const { return phase_ != Phase::Idle; }
  bool Arriving() const { return phase_ == Phase::In; }
  bool Latched() const { return latched_; }
  void Release() { latched_ = false; }
  void StepAway(Vec3 foot) {
    if (!Active() && wartable::PlanarDistance(foot, landed_) > .28f) Release();
  }
  bool Advance(float dt) {
    if (!Active()) return false;
    age_ += std::max(0.f, dt);
    if (age_ + .000001f < kFade) return false;
    age_ = 0;
    if (phase_ == Phase::Out) {
      phase_ = Phase::In;
      return true;
    }
    phase_ = Phase::Idle;
    return false;
  }
  void Land(Vec3 foot) { landed_ = foot; }
  float Cover() const {
    if (!Active()) return 0;
    const float t = wartable::Ease(age_ / kFade);
    return Arriving() ? 1 - t : t;
  }

 private:
  enum class Phase { Idle, Out, In };
  Phase phase_ = Phase::Idle;
  Vec3 landed_{};
  float age_ = 0;
  bool latched_ = false;
};
}  // namespace market::travel
