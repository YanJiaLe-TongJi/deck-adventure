#include "core/exploration/exploration.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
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
void Settle(ex::ExplorationEngine& e);
void Walk(ex::ExplorationEngine& e, int to);
template <class Event>
const Event& Expect(const std::vector<ex::MapEvent>& events, size_t index);
// Independent BFS over the JSON edge list, deliberately bypassing the solver's adjacency cache.
std::vector<int> Distances(const ex::ExplorationEngine& e, int source, bool roads_only = false,
                           bool reverse = false) {
  std::queue<int> q;
  q.push(source);
  std::vector<int> distance(e.states().size(), -1);
  distance[source] = 0;
  while (!q.empty()) {
    const int here = q.front();
    q.pop();
    for (size_t i = 0; i < e.config().edges.size(); ++i) {
      const auto& road = e.config().edges[i];
      if (roads_only && road.traversal == ex::EdgeTraversal::kZipline) continue;
      const int a = reverse ? road.to : road.from, b = reverse ? road.from : road.to;
      const int next = here == a ? b : here == b && !road.directed ? a : -1;
      if (next < 0 || e.blocked()[i] || distance[next] >= 0) continue;
      distance[next] = distance[here] + 1;
      q.push(next);
    }
  }
  return distance;
}

void DirectedMoves() {
  using E = ex::EdgeTraversal;
  auto map = std::make_shared<ex::ChapterMapConfig>();
  const auto src = ex::FirstChapterMap();
  map->nodes = {src->nodes[0], src->nodes[1], src->nodes[2], src->nodes[5], src->nodes[src->boss]};
  map->start = 0;
  map->boss = 4;
  map->blocked_count = 0;
  map->edges = {{0, 1}, {0, 2}, {2, 1}, {1, 3}, {3, 2}, {2, 4}};
  const auto undirected = ex::ExplorationEngine(map, 0).rules_key();
  for (int i : {0, 4}) {
    map->edges[i].directed = true;
    map->edges[i].traversal = E::kZipline;
  }
  ex::ExplorationEngine e(map, 0);
  Check(e.rules_key() != undirected && map->FindEdge(0, 1) == 0 && map->FindEdge(1, 0) < 0 &&
            map->Road(1, 0).empty() && map->Road(0, 1).size() == 2,
        "directional lookup, geometry and rules identity");
  Check(e.ShortestPath(0, 1) == std::vector<int>({0, 1}) &&
            e.ShortestPath(1, 0) == std::vector<int>({1, 2, 0}), "asymmetric shortest path");
  Check(e.visibility()[1] == ex::VisibilityState::kScouted &&
            e.visibility()[3] == ex::VisibilityState::kUnseen, "see landing from launch");
  e.ScoutRadius(2, 1);
  Check(e.visibility()[3] == ex::VisibilityState::kScouted, "see launch from landing");
  Check(e.GetLegalMoves() == std::vector<int>({1, 2}) && e.StepMove(1), "forward cable is legal");
  const auto events = e.TakeEvents();
  const auto& move = Expect<ex::PlayerMovedEvent>(events, 0);
  Check(move.from == 0 && move.to == 1 && move.traversal == E::kZipline && e.remaining_ap() == 9,
        "one AP and a zipline movement event");
  Settle(e);
  Check(e.GetLegalMoves() == std::vector<int>({2, 3}) && !e.StepMove(0) &&
            e.current() == 1 && e.remaining_ap() == 9 && e.TakeEvents().empty(),
        "no reverse move, AP loss, or replay cue");

  auto chase_map = std::make_shared<ex::ChapterMapConfig>(*map);
  chase_map->edges.push_back({4, 1, false, {}, {}, {}, true, E::kZipline});
  ex::ExplorationEngine pursuit(chase_map, 0);
  for (int i = 0; i < 12; ++i) Walk(pursuit, i % 2 ? 0 : 2);
  Check(pursuit.StepMove(1), "slide into tier-three intercept");
  const auto finale = pursuit.TakeEvents();
  Check(Expect<ex::PlayerMovedEvent>(finale, 0).traversal == E::kZipline &&
            Expect<ex::BossChaseInterceptEvent>(finale, 2).boss_path_nodes == std::vector<int>({4, 1}) &&
            Expect<ex::BattleRequestedEvent>(finale, 3).battle.chase_mode,
        "boss may take the same directed traversal, not the reverse detour");

  auto trap = std::make_shared<ex::ChapterMapConfig>(*map);
  const int sink = static_cast<int>(trap->nodes.size());
  trap->nodes.push_back(src->nodes[3]);
  trap->edges.push_back({1, sink, false, {}, {}, {}, true, E::kZipline});
  bool rejected = false;
  try {
    ex::ExplorationEngine cannot_escape(trap, 0);
  } catch (const std::invalid_argument&) {
    rejected = true;
  }
  Check(rejected, "start-reachable one-way sink cannot pass validation");
}

void CanyonSeeds() {
  using E = ex::EdgeTraversal;
  const auto cfg = ex::SecondChapterMap();
  const std::map<std::string, std::string> tiers{
      {"demon_keep", "main_citadel"}, {"fortress_wall", "main_citadel"},
      {"summit_cavern", "main_citadel"}, {"start", "outpost"},
      {"east_iron_gate", "aux_gate"}, {"summit_arcade", "aux_gate"},
      {"ice_dam", "aux_gate"}, {"cliff_camp", "aux_gate"},
      {"ice_bridge", "outpost"}, {"chain_gate", "outpost"}, {"rock_gallery", "outpost"},
      {"gorge_pass", "outpost"}, {"canyon_bridge", "outpost"}, {"wind_tower", "outpost"}};
  Check(cfg->nodes.size() == 25 && cfg->edges.size() == 42 && cfg->initial_ap == 10 &&
            cfg->nodes[cfg->start].key == "start" && cfg->nodes[cfg->boss].key == "summit_cavern" &&
            cfg->blockade_zones.size() == 16, "embedded canyon contract");
  std::set<std::string> actual_tiers, families;
  for (const auto& n : cfg->nodes) {
    const auto it = tiers.find(n.key);
    Check(n.fortification_tier == (it == tiers.end() ? "wild" : it->second) && n.map_pin,
          "canyon fortification tier and pin");
    if (it != tiers.end()) actual_tiers.insert(n.key);
  }
  for (const auto& z : cfg->blockade_zones) families.insert(z.family);
  Check(actual_tiers.size() == tiers.size() &&
            families == std::set<std::string>({"A1", "A2", "A3", "B1", "B2", "B3", "X1", "X2", "X3"}),
        "authored tier keys and blockade families");
  std::map<std::pair<std::string, std::string>, float> zip;
  for (const auto& e : cfg->edges) {
    if (e.traversal == E::kRoad) {
      Check(!e.directed, "all 40 ordinary roads are reciprocal");
    } else {
      const auto& a = cfg->nodes[e.from];
      const auto& b = cfg->nodes[e.to];
      Check(e.directed && cfg->FindEdge(e.to, e.from) < 0, "one-way canyon cable");
      zip[{a.key, b.key}] = a.Anchor().y - b.Anchor().y;
    }
  }
  Check(zip == decltype(zip){{{"rock_gallery", "chain_gate"}, 16.5f},
                            {{"upper_trestle", "ice_dam"}, 13.5f}}, "surveyed cables and drops");

  std::ifstream f("assets/maps/chapter2_canyon.json", std::ios::binary);
  std::string aliases((std::istreambuf_iterator<char>(f)), {});
  for (const auto& [original, alias] : {std::pair{"\"directed\"", "\"one_way\""},
                                       std::pair{"\"traversal\"", "\"kind\""}}) {
    size_t pos = 0;
    while ((pos = aliases.find(original, pos)) != std::string::npos) {
      aliases.replace(pos, std::char_traits<char>::length(original), alias);
      pos += std::char_traits<char>::length(alias);
    }
  }
  const auto disk = std::make_shared<const ex::ChapterMapConfig>(ex::ParseChapterMap(aliases));
  Check(ex::ExplorationEngine(disk, 0).rules_key() == ex::ExplorationEngine(cfg, 0).rules_key(),
        "disk map, traversal aliases and embedded map match");

  std::array<int, 9> closed_count{};
  int saves_from_anywhere = 0, unlocks_from_anywhere = 0, saves_from_start = 0, max_distance = 0;
  int both_open = 0, one_open = 0, chase_checks = 0;
  for (int seed = 0; seed < 200; ++seed) {
    ex::ExplorationEngine e(cfg, seed);
    const auto start = Distances(e, cfg->start);
    const auto to_boss = Distances(e, cfg->boss, false, true);
    const auto chase = Distances(e, cfg->boss);
    const auto roads_to_boss = Distances(e, cfg->boss, true, true);
    const int closed = static_cast<int>(std::count(e.blocked_nodes().begin(), e.blocked_nodes().end(), true));
    Check(closed >= 6 && closed <= 8 && e.GetLegalMoves().size() >= 2 &&
              start[cfg->boss] > 0 && start[cfg->boss] <= 9 &&
              int(std::count(e.blocked().begin(), e.blocked().end(), false)) - (25 - closed) + 1 >= 6,
          "canyon blockade quota, outgoing degree, distance and cycle rank");
    ++closed_count[closed];
    max_distance = std::max(max_distance, start[cfg->boss]);
    bool helps = false, unlocks = false;
    for (int i = 0; i < 25; ++i) {
      const bool open = !e.blocked_nodes()[i];
      Check((start[i] >= 0) == open && (to_boss[i] >= 0) == open && (chase[i] >= 0) == open,
            "start, summit and chase reach every open canyon node without reversing a cable");
      if (!open) continue;
      const auto path = e.ShortestPath(i, cfg->boss);
      Check(!path.empty() && int(path.size()) - 1 == to_boss[i], "shortest path matches independent BFS");
      unlocks |= roads_to_boss[i] < 0;
      helps |= roads_to_boss[i] < 0 || roads_to_boss[i] > to_boss[i];
    }
    saves_from_anywhere += helps;
    unlocks_from_anywhere += unlocks;
    saves_from_start += roads_to_boss[cfg->start] < 0 || roads_to_boss[cfg->start] > to_boss[cfg->start];
    int cables_open = 0;
    for (size_t i = 0; i < cfg->edges.size(); ++i)
      cables_open += cfg->edges[i].traversal == E::kZipline && !e.blocked()[i];
    both_open += cables_open == 2;
    one_open += cables_open == 1;
    if (seed < 12) {
      const int neighbor = e.GetLegalMoves().front();
      for (int i = 0; i < 12; ++i) Walk(e, i % 2 ? cfg->start : neighbor);
      Check(e.StepMove(neighbor), "canyon tier-three move");
      const auto events = e.TakeEvents();
      const auto& intercept = Expect<ex::BossChaseInterceptEvent>(events, 2);
      Check(intercept.boss_path_nodes == e.ShortestPath(cfg->boss, neighbor) &&
                static_cast<int>(intercept.boss_path_nodes.size()) - 1 == chase[neighbor] &&
                Expect<ex::BattleRequestedEvent>(events, 3).battle.chase_mode,
            "real intercept uses open forward edges from summit to player");
      ++chase_checks;
    }
  }
  Check(closed_count[7] > 100 && saves_from_anywhere > 1 && saves_from_start > 1,
        "seven-node mode and multi-seed shortcut from the start");
  std::cout << "Canyon seeds 0..199: blocked 6/7/8=" << closed_count[6] << '/' << closed_count[7]
            << '/' << closed_count[8] << ", zero softlocks, max summit distance=" << max_distance
            << ", cables open 0/1/2=" << 200 - one_open - both_open << '/' << one_open << '/'
            << both_open << ", improvement from an open node=" << saves_from_anywhere
            << " (unlocks=" << unlocks_from_anywhere << "), from start=" << saves_from_start
            << ", real tier-three chases=" << chase_checks << '\n';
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
    // Golden keys from the legacy byte stream, before the traversal extension.
    Check(ex::ExplorationEngine(ex::FirstChapterMap(), 3).rules_key() == 6051304626687969525ULL &&
              ex::ExplorationEngine(ex::LegacyFirstChapterMap(), 3).rules_key() == 13078662996172424252ULL &&
              ex::ExplorationEngine(ex::TownChapterMap(), 3).rules_key() == 12252143913986545923ULL,
          "all three first-chapter map keys remain save-compatible");
    DirectedMoves();
    CanyonSeeds();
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
