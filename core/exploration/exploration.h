#pragma once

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
struct Vec3 {
  float x = 0, y = 0, z = 0;
};
enum class NodeKind { kStart, kCombat, kElite, kEvent, kBoss };
enum class NodeState { kUnvisited, kCleared, kBoss };
enum class Phase { kExploring, kEvent, kBattle, kWon, kLost };
enum class OvertimeLevel { kNone, kTier1Alert, kTier2Lockdown, kTier3BossChase };

struct MapNode {
  struct BattleCamera {
    Vec3 eye, focus;
  };
  std::string key, name, content;
  NodeKind kind;
  Vec3 position, offset;
  std::optional<BattleCamera> battle_camera;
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
  int FindEdge(NodeId a, NodeId b) const;
  std::vector<Vec3> Road(NodeId from, NodeId to) const;
};
ChapterMapConfig ParseChapterMap(std::string_view json);
ChapterMapConfig LoadChapterMap(std::istream& input);
std::shared_ptr<const ChapterMapConfig> FirstChapterMap();
std::shared_ptr<const ChapterMapConfig> LegacyFirstChapterMap();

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

class ExplorationEngine {
 public:
  ExplorationEngine(std::shared_ptr<const ChapterMapConfig> config, std::uint64_t seed);
  ExplorationEngine Clone() const { return *this; }
  std::vector<NodeId> GetLegalMoves() const;
  std::vector<NodeId> ShortestPath(NodeId from, NodeId to) const;
  bool StepMove(NodeId destination);
  bool ResolveEvent();
  bool ResolveBattle(bool won);
  std::vector<MapEvent> TakeEvents();
  const ChapterMapConfig& config() const { return *config_; }
  std::shared_ptr<const ChapterMapConfig> shared_config() const { return config_; }
  NodeId current() const { return current_; }
  int remaining_ap() const { return remaining_ap_; }
  int overtime_steps() const { return overtime_; }
  OvertimeLevel tier() const { return static_cast<OvertimeLevel>(overtime_); }
  Phase phase() const { return phase_; }
  bool chase_victory_bonus() const { return chase_victory_bonus_; }
  std::uint64_t rules_key() const { return rules_key_; }
  const std::vector<NodeState>& states() const { return states_; }
  const std::vector<bool>& blocked() const { return blocked_; }
  const std::optional<BattleLaunchContext>& battle() const { return battle_; }

 private:
  std::vector<int> Parents(NodeId from) const;
  void ChooseRoadblocks(std::uint64_t seed);
  void EnterBattle(NodeId encounter, bool chase);
  void ClearCurrent();
  std::shared_ptr<const ChapterMapConfig> config_;
  std::vector<std::vector<std::pair<NodeId, int>>> adjacent_;
  std::vector<NodeState> states_;
  std::vector<bool> blocked_;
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
