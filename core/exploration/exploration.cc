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
    if (e.AllowsTravel(a, b)) return static_cast<int>(i);
  }
  return -1;
}
std::vector<Vec3> ChapterMapConfig::Road(NodeId from, NodeId to) const {
  const int index = FindEdge(from, to);
  if (index < 0) return {};
  const auto& edge = edges[index];
  if (!edge.IsRoad()) return {nodes[from].Anchor(), nodes[to].Anchor()};
  auto points = edge.bends;
  if (edge.from != from) std::reverse(points.begin(), points.end());
  points.insert(points.begin(), nodes[from].Anchor());
  points.push_back(nodes[to].Anchor());
  return points;
}

ExplorationEngine::ExplorationEngine(std::shared_ptr<const ChapterMapConfig> config,
                                     std::uint64_t seed, std::vector<NodeRuntimePlan> plans,
                                     TravelMode mode)
    : config_(std::move(config)), seed_(seed), plans_(std::move(plans)), mode_(mode), current_(-1),
      remaining_ap_(0) {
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
        (!e.directed && c.FindEdge(e.to, e.from) != static_cast<int>(i)) ||
        (e.breakable && (e.roadblock_prop_id.empty() || !props.insert(e.roadblock_prop_id).second)))
      throw std::invalid_argument("Invalid road or roadblock ID");
    has_directed_edges_ |= e.directed;
    has_transfers_ |= e.IsTeleport() || e.IsMinecart();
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
    if (!n.event_pool.empty()) {
      number(-2);
      number(static_cast<int>(n.event_pool.size()));
      for (const auto& id : n.event_pool) text(id);
    }
  }
  for (const auto& edge : c.edges) {
    number(edge.from);
    number(edge.to);
    number(edge.breakable);
  }
  for (const auto& zone : c.blockade_zones) {
    text(zone.id);
    text(zone.family);
    number(static_cast<int>(zone.nodes.size()));
    for (int n : zone.nodes) number(n);
  }
  // Keep the entire legacy byte stream unchanged for old roads and saves.
  for (size_t i = 0; i < c.edges.size(); ++i) {
    const auto& edge = c.edges[i];
    if (edge.directed || edge.IsCable() || edge.IsTeleport() || edge.IsMinecart()) {
      number(-1);
      number(static_cast<int>(i));
      number(edge.directed);
      number(static_cast<int>(edge.traversal));
      if (edge.IsTeleport()) text(edge.portal_group);
    }
  }
  current_ = c.start;
  remaining_ap_ = c.initial_ap;
  blocked_.resize(c.edges.size());
  blocked_nodes_.resize(count);
  if (scenic_roam()) {
    plans_.clear();
    states_.assign(count, NodeState::kCleared);
    visibility_.assign(count, VisibilityState::kScouted);
    visibility_[current_] = VisibilityState::kVisited;
    return;
  }
  states_.assign(count, NodeState::kUnvisited);
  states_[c.start] = NodeState::kCleared;
  states_[c.boss] = NodeState::kBoss;
  if (c.blockade_zones.empty())
    ChooseRoadblocks(seed);
  else
    ChooseBlockadeZones(seed);
  const bool transfer_fog = has_transfers_ && !c.blockade_zones.empty() && !c.legacy_portal_blockades;
  if (has_directed_edges_ || !plans_.empty() || transfer_fog) {
    visibility_.assign(count, VisibilityState::kUnseen);
    visibility_[current_] = VisibilityState::kVisited;
    visibility_[c.boss] = VisibilityState::kScouted;
    ScoutRadius(current_, 1);
  }
  if (!plans_.empty()) {
    if (plans_.size() != c.nodes.size() || plans_[c.start].Guarded() ||
        std::any_of(plans_.begin(), plans_.end(), [](const auto& p) {
          return p.features.size() > 2 || (p.Guarded() && p.encounter.empty());
        }))
      throw std::invalid_argument("Invalid chapter runtime plan");
    for (int n = 0; n < count; ++n)
      if (!blocked_nodes_[n] && n != c.boss && !plans_[n].Guarded() && plans_[n].features.empty())
        states_[n] = NodeState::kCleared;
    for (int n = 0; n < count; ++n)
      if (blocked_nodes_[n] &&
          (plans_[n].Guarded() || !plans_[n].features.empty() || !plans_[n].encounter.empty()))
        throw std::invalid_argument("Content assigned to a blocked district");
  }
}

void ExplorationEngine::ScoutRadius(NodeId center, int radius) {
  if (center < 0 || static_cast<size_t>(center) >= visibility_.size() || radius < 0 ||
      blocked_nodes_[center])
    return;
  std::vector<int> distance(visibility_.size(), -1);
  std::queue<NodeId> open;
  open.push(center);
  distance[center] = 0;
  while (!open.empty()) {
    const NodeId from = open.front();
    open.pop();
    if (visibility_[from] == VisibilityState::kUnseen)
      visibility_[from] = VisibilityState::kScouted;
    if (distance[from] == radius) continue;
    for (auto [to, edge] : adjacent_[from]) {
      if (blocked_[edge] || distance[to] >= 0) continue;
      distance[to] = distance[from] + 1;
      open.push(to);
    }
  }
}

std::vector<int> ExplorationEngine::Parents(NodeId from, SearchDirection dir,
                                            bool stop_at_boss) const {
  std::vector<int> parent(adjacent_.size(), -1);
  if (from < 0 || static_cast<size_t>(from) >= adjacent_.size() || blocked_nodes_[from])
    return parent;
  std::queue<NodeId> queue;
  parent[from] = from;
  queue.push(from);
  while (!queue.empty()) {
    const NodeId here = queue.front();
    queue.pop();
    if (stop_at_boss && here == config_->boss) continue;
    for (auto [next, edge] : adjacent_[here]) {
      if (blocked_[edge] || parent[next] >= 0) continue;
      const auto& e = config_->edges[edge];
      const bool allowed = dir == SearchDirection::kReverse ? e.AllowsTravel(next, here)
                                                            : e.AllowsTravel(here, next);
      if (!allowed) continue;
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
    if (has_directed_edges_) {
      const auto to_boss = Parents(config_->boss, SearchDirection::kReverse);
      if (std::find(to_boss.begin(), to_boss.end(), -1) != to_boss.end()) continue;
      const auto chase = Parents(config_->boss);
      if (std::find(chase.begin(), chase.end(), -1) != chase.end()) continue;
    }
    int distance = 0;
    for (int n = config_->boss; n != config_->start; n = parent[n]) ++distance;
    if (distance <= config_->initial_ap - 1) return;
  } while (std::prev_permutation(mask.begin(), mask.end()));
  throw std::invalid_argument("No connected roadblock combination within the chapter AP budget");
}
void ExplorationEngine::ChooseBlockadeZones(std::uint64_t seed) {
  const auto& c = *config_;
  const int count = static_cast<int>(c.nodes.size());
  const int zones = static_cast<int>(c.blockade_zones.size());
  std::unordered_set<std::string> ids;
  for (const auto& z : c.blockade_zones) {
    std::unordered_set<NodeId> pending(z.nodes.begin(), z.nodes.end());
    if (z.id.empty() || z.family.empty() || !ids.insert(z.id).second ||
        pending.size() != z.nodes.size() || pending.empty() || pending.count(c.start) ||
        pending.count(c.boss))
      throw std::invalid_argument("Invalid blockade zone " + z.id);
    for (auto n : pending)
      if (n < 0 || n >= count) throw std::invalid_argument("Invalid blockade member");
    std::vector<NodeId> wave{z.nodes.front()};
    pending.erase(wave.front());
    for (size_t i = 0; i < wave.size(); ++i)
      for (auto [n, edge] : adjacent_[wave[i]])
        if (c.edges[edge].IsRoad() && pending.erase(n)) wave.push_back(n);
    if (!pending.empty()) throw std::invalid_argument("Non-contiguous blockade zone " + z.id);
  }
  auto apply = [&](const std::vector<int>& selection) {
    std::fill(blocked_nodes_.begin(), blocked_nodes_.end(), false);
    for (int z : selection)
      for (auto n : c.blockade_zones[z].nodes) blocked_nodes_[n] = true;
    for (size_t i = 0; i < c.edges.size(); ++i)
      blocked_[i] = blocked_nodes_[c.edges[i].from] || blocked_nodes_[c.edges[i].to];
  };
  struct Candidate {
    std::vector<int> zones;
    int weight;
  };
  std::vector<Candidate> valid;
  int total_weight = 0;
  auto trial = [&](std::vector<int> choice) {
    std::unordered_set<std::string> families;
    int expected = 0;
    for (int z : choice) {
      if (!families.insert(c.blockade_zones[z].family).second) return;
      expected += static_cast<int>(c.blockade_zones[z].nodes.size());
    }
    if (expected < 6 || expected > 8) return;
    apply(choice);
    if (std::count(blocked_nodes_.begin(), blocked_nodes_.end(), true) != expected) return;
    if (std::count_if(adjacent_[c.start].begin(), adjacent_[c.start].end(),
                      [&](const auto& n) {
                        return !blocked_[n.second] && c.edges[n.second].AllowsTravel(c.start, n.first);
                      }) < 2)
      return;
    // Entering the boss ends the chapter. A vault/branch reachable only by
    // walking *through* that fight is not an open destination. Keep the old
    // candidate order, weights and RNG draw for every pre-portal map.
    const bool before_boss = has_transfers_ && !c.legacy_portal_blockades;
    const auto parents = Parents(c.start, SearchDirection::kForward, before_boss);
    // Blocked nodes are unreachable by construction, so every open node needs a parent.
    if (std::count(parents.begin(), parents.end(), -1) != expected) return;
    if (has_directed_edges_ && before_boss) {
      // A one-way descent can leave a station whose only way back runs through
      // the final fight. Check the return trip without expanding the boss.
      // Together the two searches also guarantee a pursuit route from the boss.
      const auto back = Parents(c.start, SearchDirection::kReverse, true);
      if (std::count(back.begin(), back.end(), -1) != expected) return;
    } else if (has_directed_edges_) {
      const auto to_boss = Parents(c.boss, SearchDirection::kReverse);
      if (std::count(to_boss.begin(), to_boss.end(), -1) != expected) return;
      const auto chase = Parents(c.boss);
      if (std::count(chase.begin(), chase.end(), -1) != expected) return;
    }
    int distance = 0;
    for (int n = c.boss; n != c.start; n = parents[n]) ++distance;
    const int open_edges = static_cast<int>(std::count(blocked_.begin(), blocked_.end(), false));
    if (distance > c.initial_ap - 1 || open_edges - (count - expected) + 1 < 6) return;
    const int weight = expected == 7 ? 5 : 1;
    total_weight += weight;
    valid.push_back({std::move(choice), weight});
  };
  for (int a = 0; a < zones; ++a) {
    if (c.blockade_zones[a].nodes.size() == 7) trial({a});
    for (int b = a + 1; b < zones; ++b) {
      trial({a, b});
      for (int d = b + 1; d < zones; ++d) trial({a, b, d});
    }
  }
  if (valid.empty()) throw std::invalid_argument("No legal chapter blockade zone combination");
  act::Random rng{seed ^ 0x626c6f636b616465ULL};
  int draw = rng.Below(total_weight);
  for (auto& candidate : valid) {
    if (draw < candidate.weight) {
      selected_zones_ = std::move(candidate.zones);
      break;
    }
    draw -= candidate.weight;
  }
  apply(selected_zones_);
  std::vector<int> owner(count, -1);
  for (int z : selected_zones_)
    for (auto n : c.blockade_zones[z].nodes) owner[n] = z;
  for (size_t i = 0; i < c.edges.size(); ++i) {
    auto [a, b] = std::pair{c.edges[i].from, c.edges[i].to};
    if (blocked_nodes_[a] == blocked_nodes_[b]) continue;
    if (blocked_nodes_[a]) std::swap(a, b);
    if (!c.edges[i].AllowsTravel(a, b)) continue;  // No entrance from the open side.
    const auto& z = c.blockade_zones[owner[b]];
    portals_.push_back({a, b, static_cast<int>(i), owner[b], z.reason, z.kind});
  }
}
std::vector<NodeId> ExplorationEngine::GetLegalMoves() const {
  std::vector<NodeId> legal;
  if (phase_ == Phase::kExploring && (plans_.empty() || !plans_[current_].Guarded()))
    for (auto [next, edge] : adjacent_[current_])
      if (!blocked_[edge] && config_->edges[edge].AllowsTravel(current_, next)) legal.push_back(next);
  return legal;
}
void ExplorationEngine::EnterBattle(NodeId encounter, bool chase) {
  const auto& node = config_->nodes[encounter];
  BattleLaunchContext ctx{encounter, current_, node.content, node.kind, tier(), {}, {}, chase};
  if (!plans_.empty() && node.kind != NodeKind::kBoss) {
    const auto& plan = plans_[encounter];
    ctx.encounter_id = plan.encounter;
    ctx.kind =
        plan.occupation == OccupationState::kFortified ? NodeKind::kElite : NodeKind::kCombat;
  }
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
const std::string& ExplorationEngine::EventContent(NodeId node) const {
  const auto& landmark = config_->nodes.at(node);
  const auto& pool = landmark.event_pool;
  if (pool.empty()) return landmark.content;
  // A landmark owns one draw for the whole run. Route order, previews, combat
  // RNG and each co-op player's private deck cannot change that draw.
  act::Random local{seed_ ^ ((std::uint64_t(node) + 1) * 0x9e3779b97f4a7c15ULL)};
  return pool[local.Below(static_cast<int>(pool.size()))];
}
bool ExplorationEngine::StepMove(NodeId destination) {
  const int edge = config_->FindEdge(current_, destination);
  if (phase_ != Phase::kExploring || edge < 0 || blocked_[edge] ||
      (!plans_.empty() && plans_[current_].Guarded()))
    return false;
  events_.emplace_back(PlayerMovedEvent{current_, destination, config_->edges[edge].traversal});
  current_ = destination;
  if (!visibility_.empty()) {
    visibility_[current_] = VisibilityState::kVisited;
    if (!scenic_roam()) ScoutRadius(current_, 1);
  }
  // Sightseeing uses the normal traversal and movement events, but no gameplay clock or rooms.
  if (scenic_roam()) return true;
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
  if (!plans_.empty()) {
    if (current_ == config_->boss) EnterBattle(current_, false);
    return true;
  }
  if (states_[current_] == NodeState::kCleared) return true;
  const auto& node = config_->nodes[current_];
  if (node.kind == NodeKind::kEvent) {
    phase_ = Phase::kEvent;
    events_.emplace_back(LandmarkEvent{current_, EventContent(current_)});
  } else {
    EnterBattle(current_, false);
  }
  return true;
}
bool ExplorationEngine::StartGuard() {
  if (phase_ != Phase::kExploring || plans_.empty() || !plans_[current_].Guarded()) return false;
  EnterBattle(current_, false);
  return true;
}
bool ExplorationEngine::StartFeature(int slot) {
  if (phase_ != Phase::kExploring || plans_.empty() || plans_[current_].Guarded()) return false;
  const auto& features = plans_[current_].features;
  if (slot < 0 || static_cast<size_t>(slot) >= features.size() || features[slot].consumed)
    return false;
  active_feature_ = slot;
  phase_ = Phase::kEvent;
  events_.emplace_back(LandmarkEvent{current_, features[slot].content});
  return true;
}
void ExplorationEngine::AddActionPoints(int amount) {
  // Both town features and fixed chapter events can grant extra travel.
  if (phase_ == Phase::kEvent && amount > 0) remaining_ap_ += amount;
}
void ExplorationEngine::ClearCurrent() {
  phase_ = Phase::kExploring;
  if (!plans_.empty()) {
    const auto& features = plans_[current_].features;
    if (std::any_of(features.begin(), features.end(), [](const auto& f) { return !f.consumed; }))
      return;
  }
  states_[current_] = NodeState::kCleared;
  events_.emplace_back(NodeClearedEvent{current_});
}
bool ExplorationEngine::ResolveEvent() {
  if (phase_ != Phase::kEvent) return false;
  if (active_feature_ >= 0) {
    plans_[current_].features[active_feature_].consumed = true;
    active_feature_ = -1;
  }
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
    if (!plans_.empty()) plans_[current_].occupation = OccupationState::kLiberated;
    ClearCurrent();
  }
  battle_.reset();
  return true;
}
std::vector<MapEvent> ExplorationEngine::TakeEvents() { return std::exchange(events_, {}); }
}  // namespace exploration
