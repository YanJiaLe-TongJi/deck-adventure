#include "core/exploration/exploration.h"

#include <algorithm>
#include <queue>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "chapter/random.h"

namespace exploration {
int ChapterMapConfig::FindEdge(NodeId a, NodeId b) const {
  for (size_t i = 0; i < edges.size(); ++i) {
    const auto& e = edges[i];
    if ((e.from == a && e.to == b) || (e.from == b && e.to == a)) return static_cast<int>(i);
  }
  return -1;
}
std::vector<Vec3> ChapterMapConfig::Road(NodeId from, NodeId to) const {
  const int index = FindEdge(from, to);
  if (index < 0) return {};
  const auto& edge = edges[index];
  auto points = edge.bends;
  if (edge.from != from) std::reverse(points.begin(), points.end());
  points.insert(points.begin(), nodes[from].Anchor());
  points.push_back(nodes[to].Anchor());
  return points;
}

ExplorationEngine::ExplorationEngine(std::shared_ptr<const ChapterMapConfig> config,
                                     std::uint64_t seed)
    : config_(std::move(config)), current_(-1), remaining_ap_(0) {
  if (!config_) throw std::invalid_argument("Missing chapter map");
  const auto& c = *config_;
  const int count = static_cast<int>(c.nodes.size());
  auto valid = [count](NodeId id) { return id >= 0 && id < count; };
  if (!valid(c.start) || !valid(c.boss) || c.nodes[c.start].kind != NodeKind::kStart ||
      c.nodes[c.boss].kind != NodeKind::kBoss || c.initial_ap < 2 || c.blocked_count < 0)
    throw std::invalid_argument("Invalid chapter endpoints, AP or block count");
  adjacent_.resize(count);
  std::unordered_set<std::string> keys, props;
  for (int n = 0; n < count; ++n) {
    const auto& node = c.nodes[n];
    if (node.key.empty() || !keys.insert(node.key).second ||
        (node.kind == NodeKind::kStart) != (n == c.start) ||
        (node.kind == NodeKind::kBoss) != (n == c.boss))
      throw std::invalid_argument("Duplicate node or chapter endpoint");
  }
  for (size_t i = 0; i < c.edges.size(); ++i) {
    const auto& e = c.edges[i];
    if (!valid(e.from) || !valid(e.to) || e.from == e.to ||
        c.FindEdge(e.from, e.to) != static_cast<int>(i) ||
        (e.breakable && (e.roadblock_prop_id.empty() || !props.insert(e.roadblock_prop_id).second)))
      throw std::invalid_argument("Invalid road or roadblock ID");
    adjacent_[e.from].emplace_back(e.to, static_cast<int>(i));
    adjacent_[e.to].emplace_back(e.from, static_cast<int>(i));
  }
  for (auto& neighbours : adjacent_) std::sort(neighbours.begin(), neighbours.end());
  // Save identity includes all gameplay fields and the deterministic candidate order.
  // An artist can move a landmark, rename it or resurvey a curve without breaking a replay.
  auto number = [this](int n) {
    auto value = static_cast<uint32_t>(n);
    for (int i = 0; i < 4; ++i, value >>= 8)
      rules_key_ = (rules_key_ ^ (value & 255)) * 1099511628211ULL;
  };
  auto text = [&](const std::string& s) {
    number(static_cast<int>(s.size()));
    for (unsigned char ch : s) rules_key_ = (rules_key_ ^ ch) * 1099511628211ULL;
  };
  for (int n : {c.initial_ap, c.blocked_count, c.start, c.boss, c.alert.initial_block,
                c.alert.strength, c.chase_extra.initial_block, c.chase_extra.strength,
                c.lockdown.enemy_strength, c.lockdown.player_vulnerable, c.chase_bonus_gold})
    number(n);
  for (const auto& n : c.nodes) {
    text(n.key);
    text(n.content);
    number(static_cast<int>(n.kind));
  }
  for (const auto& edge : c.edges) {
    number(edge.from);
    number(edge.to);
    number(edge.breakable);
  }
  current_ = c.start;
  remaining_ap_ = c.initial_ap;
  states_.assign(count, NodeState::kUnvisited);
  states_[c.start] = NodeState::kCleared;
  states_[c.boss] = NodeState::kBoss;
  blocked_.resize(c.edges.size());
  ChooseRoadblocks(seed);
}

std::vector<int> ExplorationEngine::Parents(NodeId from) const {
  std::vector<int> parent(adjacent_.size(), -1);
  if (from < 0 || static_cast<size_t>(from) >= adjacent_.size()) return parent;
  std::queue<NodeId> queue;
  parent[from] = from;
  queue.push(from);
  while (!queue.empty()) {
    const NodeId here = queue.front();
    queue.pop();
    for (auto [next, edge] : adjacent_[here]) {
      if (blocked_[edge] || parent[next] >= 0) continue;
      parent[next] = here;
      queue.push(next);
    }
  }
  return parent;
}
std::vector<NodeId> ExplorationEngine::ShortestPath(NodeId from, NodeId to) const {
  const auto parent = Parents(from);
  if (to < 0 || static_cast<size_t>(to) >= parent.size() || parent[to] < 0) return {};
  std::vector<NodeId> path{to};
  while (path.back() != from) path.push_back(parent[path.back()]);
  std::reverse(path.begin(), path.end());
  return path;
}
void ExplorationEngine::ChooseRoadblocks(std::uint64_t seed) {
  std::vector<int> candidates;
  for (size_t i = 0; i < config_->edges.size(); ++i)
    if (config_->edges[i].breakable) candidates.push_back(static_cast<int>(i));
  const int k = config_->blocked_count;
  if (static_cast<size_t>(k) > candidates.size())
    throw std::invalid_argument("Too few breakable roads");
  act::Random rng{seed};
  rng.Shuffle(candidates);
  // Try all distinct combinations in seed-shuffled order. An impossible chapter fails at
  // construction; a valid chapter always terminates without a seed-dependent retry cutoff.
  std::vector<int> mask(candidates.size());
  std::fill_n(mask.begin(), k, 1);
  do {
    for (size_t i = 0; i < mask.size(); ++i) blocked_[candidates[i]] = mask[i] != 0;
    const auto parent = Parents(config_->start);
    if (std::find(parent.begin(), parent.end(), -1) != parent.end()) continue;
    int distance = 0;
    for (int n = config_->boss; n != config_->start; n = parent[n]) ++distance;
    if (distance <= config_->initial_ap - 1) return;
  } while (std::prev_permutation(mask.begin(), mask.end()));
  throw std::invalid_argument("No connected roadblock combination within the chapter AP budget");
}
std::vector<NodeId> ExplorationEngine::GetLegalMoves() const {
  std::vector<NodeId> legal;
  if (phase_ == Phase::kExploring)
    for (auto [next, edge] : adjacent_[current_])
      if (!blocked_[edge]) legal.push_back(next);
  return legal;
}
void ExplorationEngine::EnterBattle(NodeId encounter, bool chase) {
  const auto& node = config_->nodes[encounter];
  BattleLaunchContext ctx{encounter, current_, node.content, node.kind, tier(), {}, {}, chase};
  if (node.kind == NodeKind::kBoss && overtime_ >= 1) ctx.boss = config_->alert;
  if (overtime_ >= 2) ctx.global = config_->lockdown;
  if (chase) {
    ctx.boss.initial_block += config_->chase_extra.initial_block;
    ctx.boss.strength += config_->chase_extra.strength;
  }
  battle_ = ctx;
  phase_ = Phase::kBattle;
  events_.emplace_back(BattleRequestedEvent{ctx});
}
bool ExplorationEngine::StepMove(NodeId destination) {
  const int edge = config_->FindEdge(current_, destination);
  if (phase_ != Phase::kExploring || edge < 0 || blocked_[edge]) return false;
  events_.emplace_back(PlayerMovedEvent{current_, destination});
  current_ = destination;
  if (remaining_ap_ > 0) {
    --remaining_ap_;
  } else {
    ++overtime_;
    events_.emplace_back(OvertimeTierChangedEvent{tier()});
    if (overtime_ == 2) events_.emplace_back(BossRoarCutsceneEvent{config_->boss});
    if (overtime_ == 3) {
      events_.emplace_back(BossChaseInterceptEvent{ShortestPath(config_->boss, current_)});
      EnterBattle(config_->boss, true);
      return true;
    }
  }
  if (states_[current_] == NodeState::kCleared) return true;
  const auto& node = config_->nodes[current_];
  if (node.kind == NodeKind::kEvent) {
    phase_ = Phase::kEvent;
    events_.emplace_back(LandmarkEvent{current_, node.content});
  } else {
    EnterBattle(current_, false);
  }
  return true;
}
void ExplorationEngine::ClearCurrent() {
  states_[current_] = NodeState::kCleared;
  events_.emplace_back(NodeClearedEvent{current_});
  phase_ = Phase::kExploring;
}
bool ExplorationEngine::ResolveEvent() {
  if (phase_ != Phase::kEvent) return false;
  ClearCurrent();
  return true;
}
bool ExplorationEngine::ResolveBattle(bool won) {
  if (phase_ != Phase::kBattle) return false;
  if (!won || battle_->kind == NodeKind::kBoss) {
    chase_victory_bonus_ = won && battle_->chase_mode;
    phase_ = won ? Phase::kWon : Phase::kLost;
    events_.emplace_back(ChapterFinishedEvent{won, chase_victory_bonus_});
  } else {
    ClearCurrent();
  }
  battle_.reset();
  return true;
}
std::vector<MapEvent> ExplorationEngine::TakeEvents() { return std::exchange(events_, {}); }
}  // namespace exploration
