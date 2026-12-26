#pragma once

#include <array>
#include <cstdint>
#include <istream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace exploration {
using NodeId = int;
struct Vec2 {
  float x = 0, y = 0;
};
struct Vec3 {
  float x = 0, y = 0, z = 0;
};
enum class NodeKind { kStart, kCombat, kElite, kEvent, kBoss };
enum class NodeState { kUnvisited, kCleared, kBoss };
enum class Phase { kExploring, kEvent, kBattle, kWon, kLost };
enum class OvertimeLevel { kNone, kTier1Alert, kTier2Lockdown, kTier3BossChase };
enum class VisibilityState { kUnseen, kScouted, kVisited };
enum class OccupationState { kClear, kOccupied, kFortified, kLiberated };
enum class EncounterTier { kTierWeak, kTierNormal, kTierElite, kTierBoss };
enum class BlockadeKind { kBridgeCollapse, kRubbleSlide, kSpikedBarricade, kSiegeWreckage };
enum class EdgeTraversal { kRoad, kZipline, kTeleport, kMinecart };
struct BlockadeZone {
  std::string id, family, reason, badge;
  BlockadeKind kind;
  std::vector<NodeId> nodes;
};
struct BlockedBoundaryPortal {
  NodeId open_node, blocked_node;
  int edge, zone;  // Indices into ChapterMapConfig::edges and blockade_zones.
  std::string reason;
  BlockadeKind kind;
};
struct NodeBattleStaging {
  Vec2 hero_spot, landmark_spot;
  std::array<Vec2, 3> enemy_spots;
  float view_turn;  // Exploration yaw preference around the surveyed standing area.
};
struct LandmarkFeature {
  std::string content;
  bool consumed = false;
};
struct NodeRuntimePlan {
  OccupationState occupation = OccupationState::kClear;
  EncounterTier tier = EncounterTier::kTierNormal;
  std::string encounter;
  std::vector<LandmarkFeature> features;
  bool Guarded() const {
    return occupation == OccupationState::kOccupied || occupation == OccupationState::kFortified;
  }
};

struct MapNode {
  struct BattleCamera {
    Vec3 eye, focus;
  };
  std::string key, name, content;
  NodeKind kind;
  Vec3 position, offset;
  std::optional<BattleCamera> battle_camera;
  std::optional<NodeBattleStaging> staging;
  std::vector<Vec2> region_polygon;  // 1536 x 1024, origin at upper left.
  std::string fortification_tier;
  std::optional<Vec2> map_pin;  // Optional illustrated/war-table pin in the same canvas.
  std::string portal_group;
  std::vector<std::string> event_pool;  // Empty for a fixed encounter or a town feature.
  Vec3 Anchor() const {
    return {position.x + offset.x, position.y + offset.y, position.z + offset.z};
  }
};
struct MapEdge {
  NodeId from, to;
  bool breakable = false;
  std::string roadblock_prop_id;
  Vec3 roadblock_position;
  std::vector<Vec3> bends;  // Ordered from "from" to "to", endpoints supplied by the nodes.
  bool directed = false;
  EdgeTraversal traversal = EdgeTraversal::kRoad;
  std::string portal_group;
  bool AllowsTravel(NodeId a, NodeId b) const {
    return (from == a && to == b) || (!directed && from == b && to == a);
  }
  bool IsCable() const { return traversal == EdgeTraversal::kZipline; }
  bool IsRoad() const { return traversal == EdgeTraversal::kRoad; }
  bool IsTeleport() const { return traversal == EdgeTraversal::kTeleport; }
  bool IsMinecart() const { return traversal == EdgeTraversal::kMinecart; }
};
struct BossOvertimeModifier {
  int initial_block = 0, strength = 0;
};
struct GlobalPenaltyModifier {
  int enemy_strength = 0, player_vulnerable = 0;
};
struct ChapterMapConfig {
  std::string id, name, scenery, boss_visual, baked_scenery;
  int initial_ap = 10, blocked_count = 2, chase_bonus_gold = 0;
  NodeId start = -1, boss = -1;
  BossOvertimeModifier alert, chase_extra;
  GlobalPenaltyModifier lockdown;
  std::vector<MapNode> nodes;
  std::vector<MapEdge> edges;
  std::vector<BlockadeZone> blockade_zones;
  // Decoder-only compatibility for pre-v6 forge recordings. Never set by the JSON loader.
  bool legacy_portal_blockades = false;
  // A traversable orientation, independent of the current run's blockades.
  int FindEdge(NodeId from, NodeId to) const;
  std::vector<Vec3> Road(NodeId from, NodeId to) const;
};
ChapterMapConfig ParseChapterMap(std::string_view json);
ChapterMapConfig LoadChapterMap(std::istream& input);
std::shared_ptr<const ChapterMapConfig> FirstChapterMap();
std::shared_ptr<const ChapterMapConfig> LegacyFirstChapterMap();
std::shared_ptr<const ChapterMapConfig> TownChapterMap();
std::shared_ptr<const ChapterMapConfig> TownV5ChapterMap();
std::shared_ptr<const ChapterMapConfig> SecondChapterMap();
std::shared_ptr<const ChapterMapConfig> LegacyForgeChapterMap();
std::shared_ptr<const ChapterMapConfig> ThirdChapterMap();
// Snow and forge campaigns before landmark event rotation.
std::shared_ptr<const ChapterMapConfig> FixedCanyonChapterMap();
std::shared_ptr<const ChapterMapConfig> FixedForgeChapterMap();
// Original encounter tables for replaying existing saves on the same roads.
std::shared_ptr<const ChapterMapConfig> PreviousCanyonChapterMap();
std::shared_ptr<const ChapterMapConfig> PreviousForgeChapterMap();

struct BattleLaunchContext {
  NodeId encounter_node, intercept_node;
  std::string encounter_id;
  NodeKind kind;
  OvertimeLevel tier;
  BossOvertimeModifier boss;
  GlobalPenaltyModifier global;
  bool chase_mode = false;
};
struct PlayerMovedEvent {
  NodeId from, to;
  EdgeTraversal traversal = EdgeTraversal::kRoad;
};
struct OvertimeTierChangedEvent {
  OvertimeLevel tier;
};
struct BossRoarCutsceneEvent {
  NodeId boss_node_id;
};
struct BossChaseInterceptEvent {
  std::vector<NodeId> boss_path_nodes;
};
struct BattleRequestedEvent {
  BattleLaunchContext battle;
};
struct LandmarkEvent {
  NodeId node;
  std::string content;
};
struct NodeClearedEvent {
  NodeId node;
};
struct ChapterFinishedEvent {
  bool won, chase_victory_bonus;
};
using MapEvent = std::variant<PlayerMovedEvent, OvertimeTierChangedEvent, BossRoarCutsceneEvent,
                              BossChaseInterceptEvent, BattleRequestedEvent, LandmarkEvent,
                              NodeClearedEvent, ChapterFinishedEvent>;

enum class TravelMode { kCampaign, kScenicRoam };

class ExplorationEngine {
 public:
  ExplorationEngine(std::shared_ptr<const ChapterMapConfig> config, std::uint64_t seed,
                    std::vector<NodeRuntimePlan> plans = {},
                    TravelMode mode = TravelMode::kCampaign);
  ExplorationEngine Clone() const { return *this; }
  std::vector<NodeId> GetLegalMoves() const;
  std::vector<NodeId> ShortestPath(NodeId from, NodeId to) const;
  bool StepMove(NodeId destination);
  void ScoutRadius(NodeId center, int radius);
  bool StartGuard();
  bool StartFeature(int slot);
  void AddActionPoints(int amount);
  bool ResolveEvent();
  bool ResolveBattle(bool won);
  std::vector<MapEvent> TakeEvents();
  const ChapterMapConfig& config() const { return *config_; }
  std::shared_ptr<const ChapterMapConfig> shared_config() const { return config_; }
  const std::string& EventContent(NodeId node) const;
  NodeId current() const { return current_; }
  int remaining_ap() const { return remaining_ap_; }
  int overtime_steps() const { return overtime_; }
  OvertimeLevel tier() const { return static_cast<OvertimeLevel>(overtime_); }
  Phase phase() const { return phase_; }
  bool chase_victory_bonus() const { return chase_victory_bonus_; }
  bool scenic_roam() const { return mode_ == TravelMode::kScenicRoam; }
  std::uint64_t rules_key() const { return rules_key_; }
  const std::vector<NodeState>& states() const { return states_; }
  const std::vector<bool>& blocked() const { return blocked_; }
  const std::vector<bool>& blocked_nodes() const { return blocked_nodes_; }
  const std::vector<int>& selected_zones() const { return selected_zones_; }
  const std::vector<BlockedBoundaryPortal>& blocked_boundary_portals() const { return portals_; }
  const std::vector<VisibilityState>& visibility() const { return visibility_; }
  const std::vector<NodeRuntimePlan>& plans() const { return plans_; }
  int active_feature() const { return active_feature_; }
  const std::optional<BattleLaunchContext>& battle() const { return battle_; }

 private:
  enum class SearchDirection { kForward, kReverse };
  std::vector<int> Parents(NodeId from, SearchDirection dir = SearchDirection::kForward,
                           bool stop_at_boss = false) const;
  void ChooseRoadblocks(std::uint64_t seed);
  void ChooseBlockadeZones(std::uint64_t seed);
  void EnterBattle(NodeId encounter, bool chase);
  void ClearCurrent();
  std::shared_ptr<const ChapterMapConfig> config_;
  std::uint64_t seed_;
  // Edge incidence for scouting and zone validation. Movement filters direction.
  std::vector<std::vector<std::pair<NodeId, int>>> adjacent_;
  bool has_directed_edges_ = false, has_transfers_ = false;
  std::vector<NodeState> states_;
  std::vector<bool> blocked_;
  std::vector<bool> blocked_nodes_;
  std::vector<int> selected_zones_;
  std::vector<BlockedBoundaryPortal> portals_;
  std::vector<VisibilityState> visibility_;
  std::vector<NodeRuntimePlan> plans_;
  TravelMode mode_;
  int active_feature_ = -1;
  NodeId current_;
  int remaining_ap_, overtime_ = 0;
  Phase phase_ = Phase::kExploring;
  bool chase_victory_bonus_ = false;
  std::uint64_t rules_key_ = 14695981039346656037ULL;
  std::optional<BattleLaunchContext> battle_;
  std::vector<MapEvent> events_;
};
using ExplorationCore = ExplorationEngine;
}  // namespace exploration
