#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "chapter/valley.h"

namespace market::wartable {
using Point = exploration::Vec2;
using Position = exploration::Vec3;
inline constexpr float kWidth = 3.90f, kDepth = 2.60f, kPaper = .012f, kGround = .014f;
inline constexpr float kRoute = .018f, kRoller = 2.02f, kReach = .24f;
inline constexpr float kPi = 3.14159265f;
inline constexpr float kRollerStart = -1.78f, kUnrollSeconds = .95f, kTiltSeconds = 1.f;
inline Position World(Point p, float y = kGround) {
  return {(p.x / 1536.f - .5f) * kWidth, y, (p.y / 1024.f - .5f) * kDepth};
}
inline float Ease(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * (3 - 2 * x);
}

struct Shot {
  float angle = 70, unfold = 1;
  float LeftX() const { return -kRoller; }
  float RightX() const {
    return unfold >= 1 ? kRoller : kRollerStart + (kRoller - kRollerStart) * unfold;
  }
  float UnrollX() const { return RightX(); }
  float RollDegrees(float radius) const {
    // Clockwise as the roller moves right, with no slip at the contact line.
    // The authored UV seam faces its original direction at the final stop.
    return (kRoller - RightX()) * (180.f / kPi) / std::max(radius, .001f);
  }
  float Reveal(float x) const {
    // Slightly trail the contact line. Leave enough runout at the paper edge
    // for even the rightmost miniature to finish rising before the tilt.
    return Ease((UnrollX() - x) / std::clamp(kRoller - x, .07f, .20f));
  }
};
class CameraSequence {
 public:
  void Open(std::string_view chapter) {
    const bool first = opened_.emplace(chapter).second;
    shot_ = first ? Shot{45, 0} : Shot{};
    elapsed_ = 0;
    intro_ = first;
    turning_ = false;
    high_ = true;
  }
  void Skip() {
    if (!intro_) return;
    shot_ = {};
    intro_ = false;
  }
  void Toggle() {
    if (intro_) {
      Skip();
      return;
    }
    high_ = !high_;
    start_ = shot_.angle;
    elapsed_ = 0;
    turning_ = true;
  }
  void Advance(float dt) {
    elapsed_ += std::max(0.f, dt);
    if (intro_) {
      shot_.unfold = Ease(elapsed_ / kUnrollSeconds);
      shot_.angle = 45 + 25 * Ease((elapsed_ - kUnrollSeconds) / kTiltSeconds);
      if (elapsed_ >= kUnrollSeconds + kTiltSeconds) Skip();
    } else if (turning_) {
      shot_.angle = start_ + ((high_ ? 70.f : 45.f) - start_) * Ease(elapsed_ / .65f);
      if (elapsed_ >= .65f) turning_ = false;
    }
  }
  bool Intro() const { return intro_; }
  const Shot& Current() const { return shot_; }

 private:
  std::unordered_set<std::string> opened_;
  Shot shot_;
  float elapsed_ = 0, start_ = 70;
  bool intro_ = false, turning_ = false, high_ = true;
};

struct Ray {
  Position from, to;
};
struct Bounds {
  Position low, high;
};
struct NodePick {
  Position pin;
  Bounds box;
  bool closed = false;
  float base_radius = .13f;
};
struct ZonePick {
  int id;
  Position anchor;
  float rx, rz;
  Bounds box;
};
struct Selection {
  int node = -1, zone = -1;
};
inline float HitBox(const Ray& r, const Bounds& box) {
  const float origin[]{r.from.x, r.from.y, r.from.z};
  const float end[]{r.to.x, r.to.y, r.to.z};
  const float low[]{box.low.x, box.low.y, box.low.z};
  const float high[]{box.high.x, box.high.y, box.high.z};
  float entry = 0, exit = 1;
  for (int a = 0; a < 3; ++a) {
    const float d = end[a] - origin[a];
    if (std::abs(d) < 1e-6f) {
      if (origin[a] < low[a] || origin[a] > high[a]) return INFINITY;
      continue;
    }
    float t0 = (low[a] - origin[a]) / d, t1 = (high[a] - origin[a]) / d;
    if (t0 > t1) std::swap(t0, t1);
    entry = std::max(entry, t0);
    exit = std::min(exit, t1);
    if (entry > exit) return INFINITY;
  }
  return entry;
}
inline bool IntersectPaper(const Ray& r, Position& p) {
  const float dy = r.to.y - r.from.y;
  if (std::abs(dy) < 1e-6f) return false;
  const float t = (kGround - r.from.y) / dy;
  if (t < 0 || t > 1) return false;
  p = {r.from.x + t * (r.to.x - r.from.x), kGround, r.from.z + t * (r.to.z - r.from.z)};
  return true;
}
inline Selection Pick(const std::vector<NodePick>& nodes, const std::vector<ZonePick>& zones,
                      const Ray& ray) {
  Position ground{};
  const bool on_paper = IntersectPaper(ray, ground);
  if (!on_paper) return {};
  // The nearest physical model gets first refusal. Only the soft ground
  // tolerance is restricted by the edge of the sheet.
  int id = -1;
  float best = INFINITY;
  for (size_t i = 0; i < nodes.size(); ++i)
    if (!nodes[i].closed) {
      const float t = HitBox(ray, nodes[i].box);
      if (t < best) {
        best = t;
        id = static_cast<int>(i);
      }
    }
  if (id >= 0) return {id, -1};
  if (std::abs(ground.x) > kWidth / 2 || std::abs(ground.z) > kDepth / 2) return {};
  best = kReach * kReach;
  for (size_t i = 0; i < nodes.size(); ++i)
    if (!nodes[i].closed) {
      const auto p = nodes[i].pin;
      const float d = (p.x - ground.x) * (p.x - ground.x) + (p.z - ground.z) * (p.z - ground.z);
      if (d < best || (id < 0 && d <= best)) {
        best = d;
        id = static_cast<int>(i);
      }
    }
  if (id >= 0) return {id, -1};
  best = 1;
  int zone_id = -1;
  for (const auto& zone : zones) {
    const float x = (ground.x - zone.anchor.x) / zone.rx, z = (ground.z - zone.anchor.z) / zone.rz;
    const float d = x * x + z * z;
    if (d < best || (zone_id < 0 && d <= best)) {
      best = d;
      zone_id = zone.id;
    }
  }
  if (zone_id >= 0) return {-1, zone_id};
  best = INFINITY;
  for (const auto& zone : zones) {
    const float t = HitBox(ray, zone.box);
    if (t < best) {
      best = t;
      zone_id = zone.id;
    }
  }
  return {-1, zone_id};
}

struct Route {
  int from, to;
  bool next, history;
  bool cable = false;
  float height_bias = 0;
  std::string portal_group;
  bool minecart = false, directed = false;
  bool Teleport() const { return !portal_group.empty(); }
};
inline float PlanarDistance(Position a, Position b) { return std::hypot(a.x - b.x, a.z - b.z); }
struct LandmarkLayout {
  std::string_view key, preferred, family;
  float x, z, radius;
};
inline const LandmarkLayout* DefaultLandmark(std::string_view key) {
  // Chapter-specific display layout, deliberately independent of gameplay/node UVs.
  static constexpr LandmarkLayout layout[] = {
      {"start", "crossroads", "crossroads", .43f, 1.04f, .14f},
      {"barn", "barn", "barn", -.43f, .94f, .15f},
      {"wood", "ferry_bank", "dock", -.94f, .95f, .12f},
      {"dock", "dock", "dock", -1.50f, .83f, .13f},
      {"watergate", "watergate", "watergate", -1.04f, .46f, .13f},
      {"toll", "toll_post", "barn", .54f, .57f, .11f},
      {"bridge", "west_bridge", "stone_bridge", -.46f, -.12f, .15f},
      {"south", "twin_gate", "twin_gate", .49f, .14f, .15f},
      {"chapel", "chapel", "chapel", 1.47f, .94f, .12f},
      {"orchard", "orchard", "orchard", 1.14f, .53f, .14f},
      {"eastgate", "east_gate", "orchard", 1.69f, .40f, .12f},
      {"post", "watchtower", "watchtower", 1.01f, -.68f, .12f},
      {"wheel", "watermill", "watermill", -.67f, .27f, .13f},
      {"homes", "west_homes", "cottages", -1.47f, -.10f, .13f},
      {"mill", "windmill", "windmill", -1.64f, .36f, .11f},
      {"market", "market", "market", .97f, -.20f, .15f},
      {"forge", "smithy", "smithy", .07f, -.19f, .13f},
      {"sTop", "stairs", "stairs", -.68f, -.57f, .12f},
      {"store", "store_street", "cottages", 1.62f, -.21f, .13f},
      {"armory", "armory", "watchtower", .40f, -.68f, .13f},
      {"boss", "plaza", "plaza", -1.40f, -.57f, .15f},
      {"high_chapel", "belltower", "chapel", -1.26f, -1.05f, .12f},
      {"viaduct", "viaduct", "stone_bridge", -.15f, -.59f, .13f},
      {"falls", "waterfall", "waterfall", -.01f, -1.08f, .13f},
      {"northgate", "northgate", "northgate", -.64f, -1.07f, .14f},
  };
  for (const auto& node : layout)
    if (node.key == key) return &node;
  return nullptr;
}
inline std::vector<Route> Routes(const exploration::ChapterMapConfig& cfg,
                                 const std::vector<NodePick>& nodes,
                                 const exploration::ExplorationEngine* rules, int current,
                                 const std::vector<int>& legal, const std::vector<int>& path) {
  std::vector<Route> routes;
  for (size_t i = 0; i < cfg.edges.size(); ++i) {
    const auto& edge = cfg.edges[i];
    const int a = edge.from, b = edge.to;
    if (nodes[a].closed || nodes[b].closed || (rules && rules->blocked()[i])) continue;
    const int neighbor = a == current ? b : b == current && !edge.directed ? a : -1;
    const bool next = neighbor >= 0 && std::find(legal.begin(), legal.end(), neighbor) != legal.end();
    bool history = false;
    int prev = cfg.start;
    for (int id : path) {
      history |= edge.AllowsTravel(prev, id);
      prev = id;
    }
    const float bias = std::clamp((cfg.nodes[a].Anchor().y - cfg.nodes[b].Anchor().y) * .008f,
                                  -.15f, .15f);
    routes.push_back({a, b, next, history, edge.IsCable(), bias,
                      edge.IsTeleport() ? edge.portal_group : std::string(), edge.IsMinecart(), edge.directed});
  }
  return routes;
}

enum class Disaster { kFire, kFlood, kRubble, kRaid };
struct Theme {
  Disaster effect;
  const char* mesh;
  const char* decal;
  const char* caption;
};
inline Theme DisasterTheme(const exploration::BlockadeZone& zone, bool forge = false) {
  using B = exploration::BlockadeKind;
  if (forge) {
    switch (zone.kind) {
      case B::kSiegeWreckage:
        return {Disaster::kFire, "fire_ruin", "fire_burnhole_decal", "熔炉失控"};
      case B::kBridgeCollapse:
        return {Disaster::kFlood, "flood_bridge", "flood_stain_decal", "栈桥断裂"};
      case B::kRubbleSlide:
        return {Disaster::kRubble, "rubble_wall", "rubble_decal", "矿道塌方"};
      case B::kSpikedBarricade:
        return {Disaster::kRaid, "raider_fort", "raider_decal", "重闸封锁"};
    }
  }
  if (zone.id == "C2_bridge_fire" || zone.kind == B::kSiegeWreckage)
    return {Disaster::kFire, "fire_ruin", "fire_burnhole_decal",
            zone.id == "C2_bridge_fire" ? "石桥垮塌失火" : "广场焚毁"};
  if (zone.kind == B::kBridgeCollapse)
    return {Disaster::kFlood, "flood_bridge", "flood_stain_decal",
            zone.id == "U1_viaduct_collapse" ? "高架崩塌" : "洪水断桥"};
  if (zone.kind == B::kRubbleSlide)
    return {Disaster::kRubble, "rubble_wall", "rubble_decal",
            zone.family == "E1" ? "东墙坍塌" : "山坡塌方"};
  return {Disaster::kRaid, "raider_fort", "raider_decal",
          zone.family == "E2" ? "魔军封街" : "魔军封门"};
}
// The retired region data supplies only the historical centre of mass. It is
// never rendered, used as a stencil, or used for hit testing.
inline Position BlockadeAnchor(const exploration::ChapterMapConfig& cfg,
                               const exploration::BlockadeZone& zone) {
  float total = 0, x = 0, y = 0;
  for (int id : zone.nodes) {
    const auto& p = cfg.nodes[id].region_polygon;
    for (size_t i = 1; i + 1 < p.size(); ++i) {
      const float w = std::abs((p[i].x - p[0].x) * (p[i + 1].y - p[0].y) -
                               (p[i].y - p[0].y) * (p[i + 1].x - p[0].x));
      total += w;
      x += w * (p[0].x + p[i].x + p[i + 1].x);
      y += w * (p[0].y + p[i].y + p[i + 1].y);
    }
  }
  if (total > 0) return World({x / (3 * total), y / (3 * total)});
  x = y = 0;
  int pins = 0;
  for (int id : zone.nodes)
    if (const auto p = cfg.nodes[id].map_pin) {
      x += p->x;
      y += p->y;
      ++pins;
    }
  return pins ? World({x / pins, y / pins}) : World({768, 512});
}

struct IntelCard {
  std::string title;
  std::vector<std::string> rows;
  bool full = false;
};
inline IntelCard Intel(const act::Run* run, int id, bool seen, const std::string& name) {
  if (!seen) return {"迷雾笼罩", {"未探明区域"}};
  const auto intel = run ? act::TownNodeIntel(*run, id) : std::nullopt;
  if (!intel) return {name, {}};
  IntelCard card{intel->landmark,
                 {intel->is_elite    ? "精锐重兵驻守"
                  : intel->has_enemy ? "发现敌军"
                                     : "未见敌军",
                  intel->has_event_or_chest ? "有未探索的事件或宝箱" : "暂无待探索地标"},
                 !!intel->full};
  if (intel->cleared) card.rows.push_back("该处已肃清");
  if (intel->full) {
    if (!intel->full->encounter_name.empty())
      card.rows.push_back("敌群 · " + intel->full->encounter_name);
    for (const auto& name : intel->full->event_names) card.rows.push_back("事件 · " + name);
    for (const auto& reward : intel->full->rewards) card.rows.push_back("奖励 · " + reward);
  }
  return card;
}
template <class MouseEvent>
Point MousePoint(const MouseEvent& e) {
  return {e.getCursorX(), e.getCursorY()};
}
}  // namespace market::wartable
