#include "core/exploration/exploration.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <queue>
#include <set>
#include <stdexcept>

namespace ex = exploration;
namespace {
void Check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}
using Edge = std::pair<int, int>;
Edge Key(int a, int b) { return std::minmax(a, b); }
// Independent BFS over the JSON edge list, deliberately bypassing the solver's adjacency cache.
std::vector<int> Distances(const ex::ExplorationEngine& e, int source) {
  std::queue<int> q;
  q.push(source);
  std::vector<int> distance(e.states().size(), -1);
  distance[source] = 0;
  while (!q.empty()) {
    const int here = q.front();
    q.pop();
    for (size_t i = 0; i < e.config().edges.size(); ++i) {
      const auto& road = e.config().edges[i];
      const int next = here == road.from ? road.to : here == road.to ? road.from : -1;
      if (next < 0 || e.blocked()[i] || distance[next] >= 0) continue;
      distance[next] = distance[here] + 1;
      q.push(next);
    }
  }
  return distance;
}
void Settle(ex::ExplorationEngine& e) {
  if (e.phase() == ex::Phase::kEvent) Check(e.ResolveEvent(), "settle event");
  if (e.phase() == ex::Phase::kBattle) Check(e.ResolveBattle(true), "settle combat");
  e.TakeEvents();
}
void Walk(ex::ExplorationEngine& e, int to) {
  Check(e.StepMove(to), "walk");
  Settle(e);
}
template <class Event>
const Event& Expect(const std::vector<ex::MapEvent>& events, size_t index) {
  Check(index < events.size() && std::holds_alternative<Event>(events[index]),
        "presentation cue order");
  return std::get<Event>(events[index]);
}
void Seeds(const ex::ChapterMapConfig& c) {
  const std::set<Edge> specified{{0, 1}, {0, 5}, {0, 8}, {1, 2}, {2, 3}, {3, 4}, {3, 14},
                                 {4, 14}, {4, 12}, {6, 12}, {12, 13}, {4, 13}, {13, 20},
                                 {5, 7}, {7, 15}, {15, 16}, {6, 16}, {6, 17}, {17, 20},
                                 {11, 15}, {11, 16}, {15, 18}, {11, 18}, {10, 18}, {9, 10},
                                 {8, 9}, {11, 19}, {18, 19}, {19, 20}, {17, 21}, {21, 24},
                                 {23, 24}, {22, 23}, {19, 22}, {20, 21}, {22, 24}};
  const std::set<Edge> breakable{{2, 3}, {4, 13}, {6, 16}, {6, 17}, {9, 10}};
  const std::vector<std::string> landmarks{
      "start", "barn", "wood", "dock", "watergate", "toll", "bridge", "south", "chapel",
      "orchard", "eastgate", "post", "wheel", "homes", "mill", "market", "forge", "sTop",
      "store", "armory", "boss", "high_chapel", "viaduct", "falls", "northgate"};
  std::set<Edge> actual, candidates;
  Check(c.nodes.size() == landmarks.size() && c.initial_ap == 10 && c.start == 0 && c.boss == 20,
        "chapter landmarks");
  for (size_t i = 0; i < c.nodes.size(); ++i)
    Check(c.nodes[i].key == landmarks[i] && !c.nodes[i].content.empty(),
          "landmark binding");
  for (const auto& edge : c.edges) {
    actual.insert(Key(edge.from, edge.to));
    if (edge.breakable) candidates.insert(Key(edge.from, edge.to));
    const auto a = c.Road(edge.from, edge.to), b = c.Road(edge.to, edge.from);
    Check(a.size() == b.size(), "road curves");
    for (size_t i = 0; i < a.size(); ++i) {
      const auto p = b[a.size() - 1 - i];
      Check(a[i].x == p.x && a[i].y == p.y && a[i].z == p.z, "reversed curve");
    }
  }
  Check(c.edges.size() == 36 && actual == specified && candidates == breakable, "named roads");
  std::set<std::vector<bool>> configurations;
  for (uint64_t seed = 0; seed < 200; ++seed) {
    ex::ExplorationEngine a(ex::FirstChapterMap(), seed), b(ex::FirstChapterMap(), seed);
    Check(a.blocked() == b.blocked(), "same seed");
    Check(std::count(a.blocked().begin(), a.blocked().end(), true) == 2, "two roadblocks");
    for (size_t i = 0; i < c.edges.size(); ++i)
      Check(!a.blocked()[i] || c.edges[i].breakable, "protected road");
    const auto ds = Distances(a, c.start);
    Check(*std::min_element(ds.begin(), ds.end()) >= 0 && ds[c.boss] <= 9, "BFS fairness");
    Check(int(a.ShortestPath(c.start, c.boss).size()) == ds[c.boss] + 1, "solver shortest path");
    configurations.insert(a.blocked());
  }
  Check(configurations.size() == 10, "all ten fair pairs occur across seeds");
}
void Legality() {
  ex::ExplorationCore e(ex::FirstChapterMap(), 42);
  Check(e.states()[0] == ex::NodeState::kCleared && e.states()[20] == ex::NodeState::kBoss,
        "opening states");
  for (int invalid : {-1, 0, 20, 999}) Check(!e.StepMove(invalid), "illegal move");
  Check(e.remaining_ap() == 10 && e.TakeEvents().empty(), "illegal input atomic");
  auto clone = e.Clone();
  Check(clone.StepMove(5) && clone.phase() == ex::Phase::kEvent && clone.GetLegalMoves().empty(),
        "pending event");
  Check(clone.states()[5] == ex::NodeState::kUnvisited && !clone.StepMove(0), "await settlement");
  Check(clone.ResolveEvent() && !clone.ResolveEvent(), "settle once");
  auto cues = clone.TakeEvents();
  Check(cues.size() == 3, "event count");
  Expect<ex::PlayerMovedEvent>(cues, 0);
  Expect<ex::LandmarkEvent>(cues, 1);
  Expect<ex::NodeClearedEvent>(cues, 2);
  Walk(clone, 0);
  Check(clone.StepMove(5) && clone.TakeEvents().size() == 1 && clone.remaining_ap() == 7,
        "no event farming");
  Check(e.current() == 0 && e.remaining_ap() == 10 && e.states()[5] == ex::NodeState::kUnvisited,
        "clone isolation");
  Check(e.StepMove(1) && e.phase() == ex::Phase::kBattle && !e.StepMove(0) && !e.ResolveEvent(),
        "combat pending");
  auto lost = e.Clone();
  Check(lost.ResolveBattle(false) && lost.phase() == ex::Phase::kLost, "combat loss");
  Settle(e);
  Walk(e, 0);
  Check(e.StepMove(1) && e.TakeEvents().size() == 1 && !e.battle(), "no combat farming");
  for (int seed = 0; seed < 16; ++seed) {
    ex::ExplorationEngine map(ex::FirstChapterMap(), seed);
    for (size_t i = 0; i < map.blocked().size(); ++i)
      if (map.blocked()[i]) {
        auto test = map.Clone();
        const auto edge = test.config().edges[i];
        const auto path = test.ShortestPath(0, edge.from);
        for (size_t j = 1; j < path.size(); ++j) Walk(test, path[j]);
        const int ap = test.remaining_ap();
        Check(!test.StepMove(edge.to) && test.remaining_ap() == ap && test.TakeEvents().empty(),
              "blocked road atomic");
      }
  }
}
void Chase(int intercept, bool win) {
  ex::ExplorationEngine e(ex::FirstChapterMap(), 4);
  for (int step = 1; step <= 10; ++step) Walk(e, step % 2 ? 5 : 0);
  Check(!e.remaining_ap() && e.tier() == ex::OvertimeLevel::kNone, "step ten");
  Check(e.StepMove(5), "step eleven");
  auto first = e.TakeEvents();
  Check(first.size() == 2 &&
            Expect<ex::OvertimeTierChangedEvent>(first, 1).tier == ex::OvertimeLevel::kTier1Alert,
        "alert");
  Check(e.StepMove(0), "step twelve");
  auto second = e.TakeEvents();
  Check(second.size() == 3 && Expect<ex::OvertimeTierChangedEvent>(second, 1).tier ==
                                  ex::OvertimeLevel::kTier2Lockdown,
        "lockdown");
  Check(Expect<ex::BossRoarCutsceneEvent>(second, 2).boss_node_id == 20, "roar");
  Check(e.StepMove(intercept), "step thirteen");
  auto chase = e.TakeEvents();
  Check(
      chase.size() == 4 && Expect<ex::PlayerMovedEvent>(chase, 0).to == intercept &&
          Expect<ex::OvertimeTierChangedEvent>(chase, 1).tier == ex::OvertimeLevel::kTier3BossChase,
      "chase precedence");
  const auto& path = Expect<ex::BossChaseInterceptEvent>(chase, 2).boss_path_nodes;
  Check(path.front() == 20 && path.back() == intercept &&
            int(path.size()) == 1 + Distances(e, 20)[intercept],
        "chase shortest");
  for (size_t i = 1; i < path.size(); ++i) {
    int edge = e.config().FindEdge(path[i - 1], path[i]);
    Check(edge >= 0 && !e.blocked()[edge], "chase passability");
  }
  const auto& b = Expect<ex::BattleRequestedEvent>(chase, 3).battle;
  Check(b.encounter_node == 20 && b.intercept_node == intercept && b.chase_mode &&
            b.boss.strength == 4 && b.boss.initial_block == 16 && b.global.enemy_strength == 1 &&
            b.global.player_vulnerable == 1,
        "chase battle context");
  Check(e.ResolveBattle(win) && e.chase_victory_bonus() == win && !e.ResolveBattle(true),
        "one terminal reward");
  Check(e.phase() == (win ? ex::Phase::kWon : ex::Phase::kLost) && e.GetLegalMoves().empty(),
        "chase end");
}
// Search exact-length walks without visiting the boss before the final step.
bool Approach(const ex::ExplorationEngine& e, int here, int steps, std::vector<int>& walk) {
  if (steps == 0) return here == e.config().boss;
  if (here == e.config().boss || int(e.ShortestPath(here, e.config().boss).size()) > steps + 1)
    return false;
  for (const auto& road : e.config().edges) {
    int dest = here == road.from ? road.to : here == road.to ? road.from : -1;
    if (dest < 0 || e.blocked()[e.config().FindEdge(here, dest)]) continue;
    walk.push_back(dest);
    if (Approach(e, dest, steps - 1, walk)) return true;
    walk.pop_back();
  }
  return false;
}
void Plaza() {
  for (int steps : {9, 11, 12, 13}) {
    ex::ExplorationEngine e(ex::FirstChapterMap(), 19);
    std::vector<int> path;
    Check(Approach(e, 0, steps, path), "route of exact length");
    for (size_t i = 0; i + 1 < path.size(); ++i) Walk(e, path[i]);
    Check(e.StepMove(20), "enter plaza");
    const auto b = *e.battle();
    Check(b.chase_mode == (steps == 13) &&
              b.boss.initial_block == (steps == 13  ? 16
                                       : steps > 10 ? 8
                                                    : 0) &&
              b.global.player_vulnerable == (steps >= 12),
          "boss difficulty");
    if (steps == 13) {
      auto events = e.TakeEvents();
      Check(Expect<ex::BossChaseInterceptEvent>(events, 2).boss_path_nodes == std::vector<int>{20},
            "intercept at plaza");
    }
    Check(e.ResolveBattle(true) && e.phase() == ex::Phase::kWon &&
              e.chase_victory_bonus() == (steps == 13),
          "chapter victory");
  }
  ex::ExplorationEngine e(ex::FirstChapterMap(), 9);
  for (int i = 0; i < 10; ++i) Walk(e, i % 2 == 0 ? 5 : 0);
  Walk(e, 8);
  Check(e.StepMove(9), "late combat");
  Check(e.battle()->global.enemy_strength == 1 && e.battle()->boss.initial_block == 0 &&
            !e.battle()->chase_mode,
        "global only");
}
}  // namespace
int main(int argc, char** argv) {
  try {
    const auto c = ex::FirstChapterMap();
    Seeds(*c);
    Legality();
    Chase(1, true);
    Chase(8, false);
    Plaza();
    Check(argc == 2, "test map path");
    std::ifstream f(argv[1], std::ios::binary);
    // On Windows argv may use a legacy code page. CTest runs with the source root as cwd.
    auto parsed = ex::LoadChapterMap(f);
    Check(parsed.id == c->id && parsed.edges.size() == c->edges.size(), "disk loader");
    auto other = std::make_shared<ex::ChapterMapConfig>(*c);
    other->blocked_count = 0;
    ex::ExplorationEngine open(other, 1);
    Check(std::count(open.blocked().begin(), open.blocked().end(), true) == 0, "zero blocks");
    // A four-node chapter exercises re-draws that the ten fair valley pairs never need.
    auto bridge = std::make_shared<ex::ChapterMapConfig>();
    bridge->nodes = {c->nodes[0], c->nodes[1], c->nodes[5], c->nodes[20]};
    bridge->start = 0;
    bridge->boss = 3;
    bridge->initial_ap = 4;
    bridge->blocked_count = 1;
    bridge->edges = {{0, 1, true, "only entrance"}, {1, 2, true, "shortcut"}, {1, 3}, {2, 3}};
    for (int seed = 0; seed < 32; ++seed) {
      ex::ExplorationEngine trial(bridge, seed);
      Check(!trial.blocked()[0] && trial.blocked()[1], "retry an isolating choice");
    }
    auto impossible = std::make_shared<ex::ChapterMapConfig>(*other);
    impossible->initial_ap = 2;
    bool rejected = false;
    try {
      ex::ExplorationEngine bad(impossible, 2);
    } catch (const std::invalid_argument&) {
      rejected = true;
    }
    Check(rejected, "impossible budget rejected");
    rejected = false;
    try {
      ex::ParseChapterMap("{}");
    } catch (const std::invalid_argument&) {
      rejected = true;
    }
    Check(rejected, "invalid JSON fields");
    std::cout << "PASS  25 landmarks, 36 roads, 200 seeds, 10 roadblock pairs, "
                 "alert/lockdown/chase and plaza victories\n";
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
