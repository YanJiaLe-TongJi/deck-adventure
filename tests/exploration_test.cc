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
                           bool reverse = false, bool stop_at_boss = false) {
  std::queue<int> q;
  q.push(source);
  std::vector<int> distance(e.states().size(), -1);
  distance[source] = 0;
  while (!q.empty()) {
    const int here = q.front();
    q.pop();
    if (stop_at_boss && here == e.config().boss) continue;
    for (size_t i = 0; i < e.config().edges.size(); ++i) {
      const auto& road = e.config().edges[i];
      if (roads_only && road.traversal != ex::EdgeTraversal::kRoad) continue;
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
  Check(ex::ExplorationEngine(ex::PreviousCanyonChapterMap(), 3).rules_key() ==
                14070020332663303126ULL &&
            ex::ExplorationEngine(ex::FixedCanyonChapterMap(), 3).rules_key() ==
                698976302620719461ULL &&
            ex::ExplorationEngine(cfg, 3).rules_key() == 17564247931748523888ULL,
        "old and new canyon rules remain independently identifiable");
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
int FindNode(const ex::ChapterMapConfig& cfg, std::string_view key) {
  const auto it = std::find_if(cfg.nodes.begin(), cfg.nodes.end(),
                               [key](const auto& node) { return node.key == key; });
  Check(it != cfg.nodes.end(), "named chapter node exists");
  return static_cast<int>(it - cfg.nodes.begin());
}

void TownV5() {
  const auto town = ex::TownV5ChapterMap();
  const auto old = ex::TownChapterMap();
  const int stairs = FindNode(*town, "sTop"), tower = FindNode(*town, "high_chapel");
  Check(town->nodes.size() == 25 && town->edges.size() == 35 && town->start == 0 &&
            town->boss == 24 && town->nodes[24].key == "northgate" &&
            town->FindEdge(stairs, tower) < 0 && town->FindEdge(tower, stairs) < 0 &&
            old->edges.size() == 36 && old->FindEdge(stairs, tower) >= 0,
        "V5 topology and original town must remain distinct");
  for (const auto& e : town->edges)
    Check(e.IsRoad() && !e.directed && !e.bends.empty() && old->FindEdge(e.from, e.to) >= 0,
          "V5 reciprocal surveyed road");
  for (size_t i = 0; i < town->nodes.size(); ++i)
    Check(town->nodes[i].key == old->nodes[i].key && town->nodes[i].map_pin,
          "V5 district order and pins");
  auto landmark = [&](int id, ex::Vec3 p, ex::Vec2 pin) {
    const auto& node = town->nodes[id];
    const auto a = node.Anchor();
    Check(a.x == p.x && a.y == p.y && a.z == p.z && node.map_pin->x == pin.x &&
              node.map_pin->y == pin.y,
          "V5 resurveyed anchor and map pin");
  };
  landmark(tower, {-35.f, 6.48f, -24.6f}, {93.735385f, 129.575385f});
  landmark(FindNode(*town, "falls"), {8.181792f, 9.249457f, -46.403905f},
           {895.212308f, 129.181538f});
  landmark(town->boss, {-6.75f, 9.84f, -47.13f}, {551.778462f, 84.676923f});
  Check(town->blockade_zones.size() == old->blockade_zones.size(), "V5 authored zones");
  for (size_t i = 0; i < old->blockade_zones.size(); ++i) {
    const auto& z = town->blockade_zones[i];
    const auto& original = old->blockade_zones[i];
    Check(z.id == original.id && z.nodes == original.nodes && z.family == original.family &&
              z.kind == original.kind && z.reason == original.reason && z.badge == original.badge,
          "V5 retained town disaster groups");
  }
  std::ifstream file("assets/maps/chapter1_town_v5.json", std::ios::binary);
  const auto disk = std::make_shared<const ex::ChapterMapConfig>(ex::LoadChapterMap(file));
  const auto key = ex::ExplorationEngine(town, 0).rules_key();
  Check(key == ex::ExplorationEngine(disk, 0).rules_key() &&
            key != ex::ExplorationEngine(old, 0).rules_key(),
        "V5 disk/embedded identity and legacy save isolation");
  std::set<std::vector<int>> draws;
  for (int seed = 0; seed < 200; ++seed) {
    const ex::ExplorationEngine e(town, seed);
    const auto distance = Distances(e, town->start, true, false, true);
    const int closed = int(std::count(e.blocked_nodes().begin(), e.blocked_nodes().end(), true));
    Check(closed >= 6 && closed <= 8 && e.GetLegalMoves().size() >= 2 &&
              distance[town->boss] > 0 && distance[town->boss] < town->initial_ap,
          "V5 opening and AP budget");
    for (size_t n = 0; n < distance.size(); ++n)
      Check((distance[n] < 0) == e.blocked_nodes()[n], "V5 open district behind final boss");
    draws.insert(e.selected_zones());
  }
  std::cout << "Town V5 seeds 0..199: 25 nodes, 35 roads, " << draws.size()
            << " blockade draws, zero pre-boss gaps\n";
}

void ForgeMap() {
  const auto cfg = ex::ThirdChapterMap();
  Check(cfg->nodes.size() == 26 && cfg->edges.size() == 44 && cfg->blockade_zones.size() == 17 &&
            cfg->start == FindNode(*cfg, "sealed_gate") &&
            cfg->boss == FindNode(*cfg, "abyssal_core_altar"),
        "embedded forge map contract");
  const int vault = FindNode(*cfg, "secret_forge_vault");
  int roads = 0, teleports = 0, carts = 0;
  std::set<std::string> vault_neighbors;
  for (size_t i = 0; i < cfg->nodes.size(); ++i)
    Check(cfg->nodes[i].portal_group == (i == 4 || i == 13 || i == 25 ? "azure" : ""),
          "only stations 05/14/26 retain portals");
  for (const auto& edge : cfg->edges) {
    Check(!edge.IsCable() && (!edge.directed || edge.IsMinecart()), "forge traversal directions");
    const bool touches_vault = edge.from == vault || edge.to == vault;
    if (edge.IsMinecart()) {
      ++carts;
      Check(edge.portal_group.empty() && !touches_vault &&
                ((!edge.directed && edge.from == 7 && edge.to == 18) ||
                 (edge.directed && edge.from == 10 && edge.to == 21)),
            "powered and gravity minecart directions");
    } else if (edge.IsTeleport()) {
      ++teleports;
      Check(!edge.portal_group.empty() &&
                cfg->nodes[edge.from].portal_group == edge.portal_group &&
                cfg->nodes[edge.to].portal_group == edge.portal_group,
            "altar group matches both endpoint groups");
      if (touches_vault) {
        Check(edge.portal_group == "azure", "vault altar group");
        vault_neighbors.insert(cfg->nodes[edge.from == vault ? edge.to : edge.from].key);
      }
    } else {
      ++roads;
      Check(edge.traversal == ex::EdgeTraversal::kRoad && edge.portal_group.empty() && !touches_vault,
            "physical road with no altar metadata or vault entrance");
    }
  }
  Check(roads == 40 && teleports == 2 && carts == 2 && cfg->FindEdge(18, 7) >= 0 &&
            cfg->FindEdge(21, 10) < 0 && cfg->Road(21, 10).empty() &&
            vault_neighbors == std::set<std::string>{"ore_sorting_station", "weapon_smithy"},
        "forge road, cart and vault topology");

  std::ifstream f("assets/maps/chapter3_forge.json", std::ios::binary);
  Check(f.good(), "forge JSON fixture");
  const std::string json((std::istreambuf_iterator<char>(f)), {});
  const auto traversal = json.find("\"traversal\"");
  Check(traversal != std::string::npos, "forge traversal field");
  auto alias = json;
  for (auto pos = traversal; pos != std::string::npos; pos = alias.find("\"traversal\"", pos))
    alias.replace(pos, sizeof("\"traversal\"") - 1, "\"kind\"");
  const auto disk = std::make_shared<ex::ChapterMapConfig>(ex::ParseChapterMap(alias));
  const auto rules_key = ex::ExplorationEngine(cfg, 1).rules_key();
  Check(ex::ExplorationEngine(disk, 1).rules_key() == rules_key, "forge traversal alias");
  const int entrance = disk->FindEdge(FindNode(*cfg, "ore_sorting_station"), vault);
  disk->edges[entrance].portal_group = "different";
  Check(ex::ExplorationEngine(disk, 1).rules_key() != rules_key, "altar group affects rules key");
  disk->edges[entrance].portal_group = "azure";
  disk->edges[disk->FindEdge(7, 18)].traversal = ex::EdgeTraversal::kRoad;
  Check(ex::ExplorationEngine(disk, 1).rules_key() != rules_key,
        "a reciprocal minecart must also affect the rules key");

  const std::string portal_field = "\"portal_group\": \"azure\"";
  for (const auto start : {json.find("\"nodes\""), json.find("\"edges\"")}) {
    const auto field = json.find(portal_field, start);
    Check(field != std::string::npos, "forge portal group field");
    auto invalid = json;
    invalid.replace(field, portal_field.size(), "\"portal_group\": false");
    bool rejected = false;
    try {
      ex::ParseChapterMap(invalid);
    } catch (const std::invalid_argument&) {
      rejected = true;
    }
    Check(rejected, "non-string portal group rejected on node or edge");
  }

  for (const auto& edge : cfg->edges) {
    if (edge.IsRoad()) continue;
    auto invalid_zone = std::make_shared<ex::ChapterMapConfig>(*cfg);
    invalid_zone->blockade_zones.front().nodes = {edge.from, edge.to};
    bool rejected = false;
    try {
      ex::ExplorationEngine e(invalid_zone, 1);
    } catch (const std::invalid_argument& error) {
      rejected = std::string_view(error.what()) == "Non-contiguous blockade zone W1_sorting_collapse";
    }
    Check(rejected, "a portal or cart cannot connect a physical blockade zone");
  }
}

void ForgeMoves() {
  using V = ex::VisibilityState;
  auto legacy = std::make_shared<ex::ChapterMapConfig>(*ex::LegacyForgeChapterMap());
  legacy->blockade_zones.clear();
  Check(ex::ExplorationEngine(legacy, 1).visibility().empty(),
        "reciprocal campaign without plans retains legacy visibility");
  auto cfg = std::make_shared<ex::ChapterMapConfig>(*ex::ThirdChapterMap());
  cfg->blockade_zones.clear();
  const int sorting = FindNode(*cfg, "ore_sorting_station");
  const int vault = FindNode(*cfg, "secret_forge_vault");
  const int smithy = FindNode(*cfg, "weapon_smithy");
  cfg->edges[cfg->FindEdge(sorting, vault)].bends.push_back({1, 2, 3});

  ex::ExplorationEngine e(cfg, 1);
  Check(e.visibility().size() == cfg->nodes.size(), "one-way forge traversal enables scouting");
  const auto approach = e.ShortestPath(cfg->start, sorting);
  Check(!approach.empty(), "route to the sorting altar");
  for (size_t i = 1; i < approach.size(); ++i) Walk(e, approach[i]);
  for (int to : {vault, smithy, vault, sorting}) {
    const int from = e.current();
    const int ap = e.remaining_ap();
    const auto road = cfg->Road(from, to);
    const auto a = cfg->nodes[from].Anchor(), b = cfg->nodes[to].Anchor();
    Check(road.size() == 2 && road[0].x == a.x && road[0].y == a.y && road[0].z == a.z &&
              road[1].x == b.x && road[1].y == b.y && road[1].z == b.z,
          "teleport geometry uses only the anchors in travel order");
    const auto legal = e.GetLegalMoves();
    Check(std::find(legal.begin(), legal.end(), to) != legal.end() && e.StepMove(to),
          "reciprocal teleport is legal");
    const auto events = e.TakeEvents();
    const auto& move = Expect<ex::PlayerMovedEvent>(events, 0);
    Check(move.from == from && move.to == to && move.traversal == ex::EdgeTraversal::kTeleport &&
              e.current() == to && ap > 0 && e.remaining_ap() == ap - 1,
          "teleport movement event and one AP spent");
    Settle(e);
  }

  ex::ExplorationEngine fog(cfg, 1, std::vector<ex::NodeRuntimePlan>(cfg->nodes.size()));
  Check(fog.visibility()[cfg->start] == V::kVisited && fog.visibility()[vault] == V::kUnseen,
        "campaign plans enable fog on the forge map");
  fog.ScoutRadius(sorting, 1);
  Check(fog.visibility()[vault] == V::kScouted && fog.visibility()[smithy] == V::kUnseen,
        "scouting crosses one teleport at radius one");
}

void MinecartMoves() {
  auto cfg = std::make_shared<ex::ChapterMapConfig>(*ex::ThirdChapterMap());
  cfg->blockade_zones.clear();
  for (auto& edge : cfg->edges)
    if (edge.IsMinecart()) edge.bends.push_back({3, 4, 5});
  for (auto mode : {ex::TravelMode::kCampaign, ex::TravelMode::kScenicRoam}) {
    for (auto [from, to] : {Edge{7, 18}, Edge{18, 7}, Edge{10, 21}}) {
      ex::ExplorationEngine e(cfg, 1, {}, mode);
      const auto approach = e.ShortestPath(cfg->start, from);
      Check(!approach.empty(), "route to minecart dock");
      for (size_t i = 1; i < approach.size(); ++i) Walk(e, approach[i]);
      const auto road = cfg->Road(from, to);
      const auto start = cfg->nodes[from].Anchor(), end = cfg->nodes[to].Anchor();
      Check(road.size() == 2 && road[0].x == start.x && road[0].y == start.y &&
                road[0].z == start.z && road[1].x == end.x && road[1].y == end.y &&
                road[1].z == end.z,
            "minecart geometry uses dock anchors in travel order");
      const int ap = e.remaining_ap();
      Check(e.StepMove(to) && e.current() == to && ap > 0 &&
                e.remaining_ap() == ap - (e.scenic_roam() ? 0 : 1),
            "minecart AP cost");
      const auto events = e.TakeEvents();
      const auto& move = Expect<ex::PlayerMovedEvent>(events, 0);
      Check(move.from == from && move.to == to && move.traversal == ex::EdgeTraversal::kMinecart,
            "minecart movement cue");
      Settle(e);
      if (to == 21) {
        const int before = e.remaining_ap();
        Check(!e.StepMove(from) && e.current() == to && e.remaining_ap() == before &&
                  e.TakeEvents().empty(), "no uphill gravity ride or AP loss");
      }
    }
  }
}

void ForgeSeeds() {
  const auto cfg = ex::ThirdChapterMap();
  const int vault = FindNode(*cfg, "secret_forge_vault");
  const int sorting = FindNode(*cfg, "ore_sorting_station");
  const int smithy = FindNode(*cfg, "weapon_smithy");
  std::array<int, 9> closed_count{};
  int max_distance = 0;
  for (int seed = 1; seed <= 200; ++seed) {
    ex::ExplorationEngine e(cfg, seed);
    const auto& blocked = e.blocked_nodes();
    const int closed = static_cast<int>(std::count(blocked.begin(), blocked.end(), true));
    Check(closed >= 6 && closed <= 8 && !blocked[cfg->start] && !blocked[cfg->boss] &&
              !blocked[vault] && !(blocked[sorting] && blocked[smithy]),
          "forge blockade quota and protected endpoints");
    const auto distance = Distances(e, cfg->start);
    const auto outward = Distances(e, cfg->start, false, false, true);
    const auto inward = Distances(e, cfg->start, false, true, true);
    const auto pursuit = Distances(e, cfg->boss);
    const auto to_boss = Distances(e, cfg->boss, false, true);
    Check(distance[cfg->boss] > 0 && distance[cfg->boss] <= cfg->initial_ap - 1 &&
              distance[vault] > 0,
          "boss within AP budget and vault reachable");
    for (size_t n = 0; n < cfg->nodes.size(); ++n) {
      const auto path = e.ShortestPath(cfg->start, static_cast<int>(n));
      Check((distance[n] < 0) == blocked[n] && static_cast<int>(path.size()) == distance[n] + 1,
            "forge shortest path agrees with independent BFS for every node");
      Check((outward[n] < 0) == blocked[n] && (inward[n] < 0) == blocked[n] &&
                (pursuit[n] < 0) == blocked[n] && (to_boss[n] < 0) == blocked[n],
            "forge pre-boss round trip, ascent to boss and pursuit");
    }
    ++closed_count[closed];
    max_distance = std::max(max_distance, distance[cfg->boss]);
  }
  std::cout << "Forge seeds 1..200: blocked 6/7/8=" << closed_count[6] << '/' << closed_count[7]
            << '/' << closed_count[8] << ", all open nodes returnable before boss, max distance="
            << max_distance << '\n';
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
    TownV5();
    CanyonSeeds();
    ForgeMap();
    ForgeMoves();
    MinecartMoves();
    ForgeSeeds();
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
