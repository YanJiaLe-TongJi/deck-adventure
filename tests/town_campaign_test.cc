#include <cmath>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>

#include "chapter/advisor.h"
#include "chapter/valley.h"

namespace {
using namespace act;
namespace ex = exploration;
using O = ex::OccupationState;
using T = ex::EncounterTier;
using V = ex::VisibilityState;
void Check(bool yes, const char* what) {
  if (!yes) throw std::runtime_error(what);
}
bool HasEffect(const Event& event, Effect type, int n = 0) {
  for (const auto& choice : event.choices)
    for (const auto& c : choice.changes)
      if (c.type == type && c.n >= n) return true;
  return false;
}
void PlansAndFog() {
  const auto map = ex::TownChapterMap();
  Check(map->nodes.size() == 25 && map->edges.size() == 36 && map->start == 0 && map->boss == 24 &&
            map->nodes[24].key == "northgate" && map->initial_ap == 10 && map->blocked_count == 0 &&
            map->blockade_zones.size() == 10,
        "authored geometry and eight families");
  auto open = std::make_shared<ex::ChapterMapConfig>(*map);
  open->blockade_zones.clear();
  Check(ex::ExplorationEngine(open, 0).ShortestPath(0, 24).size() == 8, "seven open-road steps");
  for (const auto& node : map->nodes) {
    Check(node.staging.has_value() && node.region_polygon.size() >= 3, "25 authored layouts");
    const auto& st = *node.staging;
    for (const auto& spot : st.enemy_spots)
      Check(std::hypot(spot.x - st.hero_spot.x, spot.y - st.hero_spot.y) >= 1.85f &&
                std::hypot(spot.x - st.hero_spot.x, spot.y - st.hero_spot.y) < 5.6f,
            "hero spacing");
  }

  std::set<std::vector<bool>> layouts;
  std::set<int> drawn_zones;
  std::set<string> seen_events, seen_encounters;
  int seven = 0, double_slots = 0;
  std::mt19937_64 seeds(0x7269766572ULL);
  for (int iteration = 0; iteration < 200; ++iteration) {
    const auto seed = seeds();
    const auto a = StartTown(seed), repeat = StartTown(seed);
    const auto& e = *a.exploration;
    Check(Fingerprint(a) == Fingerprint(repeat) &&
              e.selected_zones() == repeat.exploration->selected_zones() &&
              e.blocked_nodes() == repeat.exploration->blocked_nodes(),
          "same seed reproduces zones and plans");
    layouts.insert(e.blocked_nodes());
    const int blocked =
        static_cast<int>(std::count(e.blocked_nodes().begin(), e.blocked_nodes().end(), true));
    seven += blocked == 7;
    Check(blocked >= 6 && blocked <= 8 && !e.blocked_nodes().front() && !e.blocked_nodes().back() &&
              e.GetLegalMoves().size() >= 2,
          "count and open endpoints");
    Check(e.selected_zones().size() >= 2 && e.selected_zones().size() <= 3, "two or three zones");
    std::set<string> families;
    std::vector<int> owner(25, -1);
    for (int z : e.selected_zones()) {
      drawn_zones.insert(z);
      Check(families.insert(map->blockade_zones[z].family).second,
            "variants are mutually exclusive");
      for (int n : map->blockade_zones[z].nodes) {
        Check(owner[n] < 0 && e.blocked_nodes()[n], "zone union");
        owner[n] = z;
      }
    }
    const auto path = e.ShortestPath(0, 24);
    Check(!path.empty() && path.size() <= 10, "boss reachable in <= 9 steps");
    int open_edges = 0, boundaries = 0;
    for (size_t i = 0; i < map->edges.size(); ++i) {
      const auto& edge = map->edges[i];
      const bool x = owner[edge.from] >= 0, y = owner[edge.to] >= 0;
      Check(e.blocked()[i] == (x || y), "blocked edges match zone union");
      open_edges += !x && !y;
      boundaries += x != y;
    }
    Check(open_edges - (25 - blocked) + 1 >= 6, "cycle rank");
    Check(static_cast<int>(e.blocked_boundary_portals().size()) == boundaries,
          "one portal per boundary edge");
    std::set<int> covered;
    for (const auto& p : e.blocked_boundary_portals()) {
      Check(covered.insert(p.edge).second && map->FindEdge(p.open_node, p.blocked_node) == p.edge &&
                owner[p.open_node] == -1 && owner[p.blocked_node] == p.zone &&
                map->blockade_zones[p.zone].kind == p.kind &&
                map->blockade_zones[p.zone].reason == p.reason,
            "boundary metadata and orientation");
      auto clone = e.Clone();
      for (int n : std::vector<int>(clone.ShortestPath(0, p.open_node))) {
        if (n == 0) continue;
        if (clone.plans()[clone.current()].Guarded()) {
          clone.StartGuard();
          clone.ResolveBattle(true);
        }
        if (clone.current() != 24) clone.StepMove(n);
      }
      Check(!clone.StepMove(p.blocked_node), "blocked entry cannot be made");
    }
    int rests = 0, craft = 0, direct_relics = 0, elite = 0, occupied = 0;
    std::set<string> events;
    std::set<vector<vector<string>>> formations;
    for (int n = 0; n < 25; ++n) {
      const auto& plan = e.plans()[n];
      const auto expected = n == 0                                                  ? V::kVisited
                            : n == 24 || (map->FindEdge(0, n) >= 0 && owner[n] < 0) ? V::kScouted
                                                                                    : V::kUnseen;
      Check(e.visibility()[n] == expected, "initial fog");
      if (owner[n] >= 0) {
        Check(plan.features.empty() && plan.encounter.empty() && !plan.Guarded() &&
                  e.ShortestPath(0, n).empty() && e.ShortestPath(n, n).empty(),
              "closed districts have no plans or paths");
        continue;
      }
      Check(!e.ShortestPath(0, n).empty(), "all open districts connected");
      Check(plan.features.size() <= 2, "at most two interaction slots");
      double_slots += plan.features.size() == 2;
      occupied += plan.occupation == O::kOccupied;
      elite += plan.occupation == O::kFortified;
      if (plan.Guarded()) {
        const auto& encounter = ValleyEncounter(plan.encounter);
        auto formation = encounter.formation;
        std::sort(formation.begin(), formation.end());
        Check(formation.size() <= 3 && formations.insert(formation).second &&
                  int(encounter.rank) == int(plan.tier),
              "exclusive formation and rank");
        for (const auto& slot : formation)
          for (const auto& species : slot)
            Check(ValleySpecies(species) != nullptr, "bound monster");
        seen_encounters.insert(plan.encounter);
      }
      bool rest = false, work = false;
      for (const auto& slot : plan.features) {
        Check(!slot.consumed && events.insert(slot.content).second, "exclusive event in run");
        const auto& event = ValleyEvent(slot.content);
        rest |= HasEffect(event, Effect::Hp, 1);
        work |= HasEffect(event, Effect::Upgrade) || HasEffect(event, Effect::Remove);
        direct_relics += HasEffect(event, Effect::Relic) && slot.content != "chapel_altar";
        if (slot.content == "chapel_altar")
          Check(plan.Guarded(), "high-risk altar remains guarded");
        seen_events.insert(slot.content);
      }
      rests += rest;
      craft += work;
    }
    Check(e.plans()[24].tier == T::kTierBoss && e.plans()[24].encounter == "barlok",
          "fixed Northgate boss");
    Check(rests >= 2 && craft >= 2 && direct_relics <= 1 && elite >= 2 &&
              direct_relics + elite >= 2 && occupied >= 4,
          "independent open-node quotas with at most one ordinary relic event");

    auto clone = e.Clone();
    const int next = e.GetLegalMoves().front();
    Check(clone.StepMove(next) && clone.remaining_ap() == 9 &&
              clone.visibility()[next] == V::kVisited,
          "move spends AP and visits");
    const auto before = clone.visibility();
    clone.ScoutRadius(next, 2);
    for (int i = 0; i < 25; ++i) {
      const auto route = clone.ShortestPath(next, i);
      Check(clone.visibility()[i] == (before[i] == V::kUnseen && !route.empty() && route.size() <= 3
                                          ? V::kScouted
                                          : before[i]),
            "open-road scouting radius");
    }
    Check(e.current() == 0 && e.remaining_ap() == 10, "clone is independent");
  }
  Check(layouts.size() >= 15 && drawn_zones.size() == 10 && seven > 100 &&
            seen_events.size() >= 19 && seen_encounters.size() == TownEncounters().size() &&
            double_slots > 0,
        "all candidates and pools reachable, plus preference for seven districts");
}
void Intel() {
  bool tested_guard = false, tested_event = false;
  for (int seed = 0; seed < 200 && !(tested_guard && tested_event); ++seed) {
    auto run = StartTown(seed);
    const auto& e = *run.exploration;
    for (int n = 0; n < 25; ++n) {
      const auto coarse = TownNodeIntel(run, n);
      auto with_glass = run;
      with_glass.player.relics.push_back(Relic::ScoutGlass);
      const auto detail = TownNodeIntel(with_glass, n);
      if (e.blocked_nodes()[n] || e.visibility()[n] == V::kUnseen) {
        Check(!coarse && !detail, "glass cannot bypass fog or blockade");
        continue;
      }
      Check(coarse && detail && coarse->landmark == e.config().nodes[n].name && !coarse->full &&
                detail->full,
            "coarse view redacts names and rewards");
      Check(coarse->has_enemy == detail->has_enemy && coarse->is_elite == detail->is_elite &&
                coarse->cleared == detail->cleared &&
                coarse->has_event_or_chest == detail->has_event_or_chest,
            "same coarse flags with or without relic");
      if (coarse->has_enemy && n != 24) {
        Check(detail->full->encounter_name == ValleyEncounter(e.plans()[n].encounter).name,
              "real enemy group name gated");
        tested_guard = true;
      }
      if (coarse->has_event_or_chest) {
        Check(detail->full->event_names.front() ==
                      ValleyEvent(e.plans()[n].features[0].content).name &&
                  !detail->full->rewards.empty(),
              "event names and reward summaries gated");
        tested_event = true;
      }
    }
  }
  Check(tested_guard && tested_event, "scouted guard and event fixtures covered");
}

void WinFixture(Run& r) {
  // Boundary fixtures settle a real Fight with controlled HP. The natural run below
  // uses the unchanged deck, foes, intents and full damage calculations.
  while (r.screen == Screen::Fight) {
    auto foe =
        std::find_if(r.fight.foes.begin(), r.fight.foes.end(), [](auto& f) { return f.Alive(); });
    Check(foe != r.fight.foes.end(), "fight has live opponent");
    foe->hp = 1;
    foe->block = 0;
    r.fight.energy = 3;
    r.fight.hand = {{Card::Strike}};
    Check(CombatAction(r, {Action::Play, 0, static_cast<int>(foe - r.fight.foes.begin())}),
          "fixture combat action");
  }
}
void CheckDraft(const Run& r, bool boss) {
  Check(r.screen == Screen::Reward && r.offer.size() == 3 &&
            std::set<Card>(r.offer.begin(), r.offer.end()).size() == 3,
        "distinct draft");
  for (auto c : r.offer) {
    Check(Grade(c) == Rarity::Rare ||
              (!boss && (Grade(c) == Rarity::Common || Grade(c) == Rarity::Uncommon)),
          "T1 cards, boss all Rare");
  }
}
void Walk(Run& r, int to) {
  Check(Travel(r, to), "authored movement");
  if (InTown(r) && r.exploration->plans()[to].Guarded() && r.screen == Screen::Map) {
    Check(Interact(r, -1), "guard start");
    WinFixture(r);
    CheckDraft(r, false);
    Check(Choose(r, 3), "skip fixture reward");
  }
}
void Path(Run& r, int to) {
  const auto path = r.exploration->ShortestPath(r.exploration->current(), to);
  for (size_t i = 1; i < path.size(); ++i) Walk(r, path[i]);
}

bool Exact(const ex::ExplorationEngine& e, int here, int left, vector<int>& path) {
  if (left == 0) return here == 24;
  if (here == 24 || static_cast<int>(e.ShortestPath(here, 24).size()) > left + 1) return false;
  for (const auto& edge : e.config().edges) {
    const int to = edge.from == here ? edge.to : edge.to == here ? edge.from : -1;
    if (to < 0 || e.blocked()[e.config().FindEdge(here, to)]) continue;
    path.push_back(to);
    if (Exact(e, to, left - 1, path)) return true;
    path.pop_back();
  }
  return false;
}
void BossAndAlerts() {
  for (int steps : {10, 11, 12}) {
    auto r = StartTown(42);
    vector<int> path;
    Check(Exact(*r.exploration, 0, steps, path), "exact-length route");
    for (int node : path) Walk(r, node);
    const auto& boss = r.fight.foes.at(0);
    Check(r.screen == Screen::Fight && r.exploration->current() == 24 &&
              r.exploration->remaining_ap() == 0 && r.exploration->overtime_steps() == steps - 10 &&
              !boss.chase_mode && boss.block == (steps > 10 ? 8 : 0) &&
              boss.strength == (steps > 10 ? 2 : 0) + (steps == 12) &&
              r.fight.vulnerable == (steps == 12),
          "10th/11th/12th step boss modifiers");
    WinFixture(r);
    CheckDraft(r, true);
    Check(r.exploration->phase() == ex::Phase::kWon && !r.exploration->chase_victory_bonus() &&
              r.loot.gold == 100 && r.loot.relic != Relic::Count,
          "normal Northgate victory and boss loot");
    const auto picked = r.offer[0];
    Check(Choose(r, 0) && r.stage == 2 && r.player.deck.back().kind == picked,
          "real chapter handoff");
  }
  auto chase = StartTown(42);
  const int chase_node = chase.exploration->GetLegalMoves().front();
  for (int i = 0; i < 11; ++i) Walk(chase, i % 2 ? 0 : chase_node);
  Walk(chase, 0);
  Check(chase.exploration->tier() == ex::OvertimeLevel::kTier2Lockdown, "twelfth-step lockdown");
  Check(Travel(chase, chase_node), "13th step interrupts chapel");
  const auto& e = *chase.exploration;
  const auto& boss = chase.fight.foes.at(0);
  Check(e.battle()->encounter_node == 24 && e.battle()->intercept_node == chase_node &&
            e.tier() == ex::OvertimeLevel::kTier3BossChase && boss.chase_mode && boss.block == 16 &&
            boss.strength == 5 && chase.fight.vulnerable == 1,
        "chase interception and stacked initial modifiers");
  Check(IntentText(chase.fight, boss).find("破门冲锋") != string::npos, "chase intent");
  bool found = false;
  const auto wanted = e.ShortestPath(24, chase_node);
  for (const auto& event : chase.exploration->TakeEvents())
    if (auto* cue = std::get_if<ex::BossChaseInterceptEvent>(&event))
      found = cue->boss_path_nodes == wanted;
  Check(found && !Interact(chase, 0), "chase uses BFS and blocks feature");
  WinFixture(chase);
  CheckDraft(chase, true);
  Check(chase.exploration->chase_victory_bonus() && chase.loot.gold == 145 && Choose(chase, 3) &&
            chase.stage == 2,
        "chase victory bounty and handoff");

  bool late_regular = false;
  for (int seed = 0; seed < 200 && !late_regular; ++seed) {
    auto late = StartTown(seed);
    if (!late.exploration->plans()[9].Guarded() || late.exploration->blocked_nodes()[8]) continue;
    const int late_node = late.exploration->GetLegalMoves().front();
    for (int i = 0; i < 10; ++i) Walk(late, i % 2 ? 0 : late_node);
    Walk(late, 8);
    Check(Travel(late, 9) && Interact(late, -1) && late.fight.vulnerable == 1 &&
              late.exploration->tier() == ex::OvertimeLevel::kTier2Lockdown,
          "step twelve also applies vulnerability in a regular battle");
    for (const auto& foe : late.fight.foes)
      Check(foe.strength == 1, "lockdown strengthens every enemy");
    late_regular = true;
  }
  Check(late_regular, "regular lockdown fixture");
}
void FeatureAndLoot() {
  bool dual = false, oracle = false, relic = false, ap = false, scout = false;
  for (int seed = 0; seed < 200 && !(dual && oracle && relic && ap && scout); ++seed) {
    auto r = StartTown(seed);
    for (int node : {8, 7, 14, 16, 12, 15, 19, 20}) {
      auto sample = r;
      const auto plan = sample.exploration->plans()[node];
      if (plan.features.empty()) continue;
      const auto path = sample.exploration->ShortestPath(0, node);
      for (size_t i = 1; i + 1 < path.size(); ++i) Walk(sample, path[i]);
      Check(Travel(sample, node), "approach feature");
      if (plan.Guarded()) {
        Check(Reachable(sample).empty() && !Interact(sample, 0) && Interact(sample, -1),
              "inner feature locked before victory");
        auto clone = sample;
        WinFixture(sample);
        WinFixture(clone);
        CheckDraft(sample, false);
        Check(Fingerprint(sample) == Fingerprint(clone) && sample.loot.relic == clone.loot.relic,
              "combat loot reproducible");
        if (plan.tier == T::kTierElite) {
          Check(std::find(TownRelicPool(true).begin(), TownRelicPool(true).end(),
                          sample.loot.relic) != TownRelicPool(true).end(),
                "elite loot uses high tier");
          auto full = r;
          full.player.relics.insert(full.player.relics.end(), TownRelicPool(true).begin(),
                                    TownRelicPool(true).end());
          const auto full_path = full.exploration->ShortestPath(0, node);
          for (size_t k = 1; k + 1 < full_path.size(); ++k) Walk(full, full_path[k]);
          Check(Travel(full, node) && Interact(full, -1), "full-pool elite fixture");
          WinFixture(full);
          Check(full.loot.relic == Relic::Count && full.loot.gold >= 65,
                "elite exhausted pool gold");
        }
        const auto card = sample.offer[0];
        Check(!Interact(sample, 0) && Choose(sample, 0) && sample.player.deck.back().kind == card &&
                  sample.exploration->plans()[node].occupation == O::kLiberated,
              "garrison settles once, permanent draft then feature");
      }
      const int spent = sample.exploration->remaining_ap();
      for (size_t i = 0; i < plan.features.size(); ++i) {
        const int slot = static_cast<int>(i);
        Check(Interact(sample, slot), "open independent feature");
        const auto& event = *sample.event;
        const auto same = sample;
        if (plan.features[i].content == "chapel_oracle") {
          auto upgraded = sample;
          Check(Choose(upgraded, 1) && upgraded.screen == Screen::SelectCard &&
                    !upgraded.exploration->plans()[node].features[i].consumed &&
                    Choose(upgraded, 0) && upgraded.player.deck[0].plus,
                "oracle upgrade settles only after card selection");
          Check(Choose(sample, 0), "oracle draft");
          CheckDraft(sample, false);
          auto duplicate = same;
          Check(Choose(duplicate, 0) && duplicate.offer == sample.offer,
                "deterministic oracle pool");
          Check(Choose(sample, 0), "draft commits");
          oracle = true;
        } else if (plan.features[i].content != "chapel_altar" && HasEffect(event, Effect::Relic) &&
                   event.choices[0].changes[0].type == Effect::Relic) {
          auto duplicate = same;
          auto exhausted = same;
          for (auto item : TownRelicPool(false))
            if (!exhausted.player.Has(item)) exhausted.player.relics.push_back(item);
          const auto held = exhausted.player.relics;
          const auto gold = exhausted.player.gold;
          Check(Choose(sample, 0) && Choose(duplicate, 0) &&
                    sample.player.relics == duplicate.player.relics &&
                    sample.player.relics.size() == same.player.relics.size() + 1 &&
                    Choose(exhausted, 0) && exhausted.player.gold == gold + 30 &&
                    exhausted.player.relics == held,
                "basic relic seed, uniqueness and empty pool");
          relic = true;
        } else if (HasEffect(event, Effect::ActionPoints)) {
          Check(Choose(sample, 0) && sample.exploration->remaining_ap() == spent + 1,
                "orders refund one movement point");
          ap = true;
        } else if (event.choices[0].changes[0].type == Effect::Scout) {
          auto expected = sample.exploration->Clone();
          expected.ScoutRadius(node, 2);
          Check(Choose(sample, 0) && sample.exploration->visibility() == expected.visibility(),
                "scout effect applies core radius");
          scout = true;
        } else {
          Check(Choose(sample, static_cast<int>(event.choices.size())), "leave landmark");
        }
        Check(sample.exploration->current() == node &&
                  sample.exploration->plans()[node].features[i].consumed && !Interact(sample, slot),
              "same-node settlement and one-use slot");
      }
      if (plan.Guarded() && plan.features.size() == 2) dual = true;
      const int neighbor = sample.exploration->GetLegalMoves().front();
      Walk(sample, neighbor);
      Walk(sample, node);
      Check(sample.screen == Screen::Map && !Interact(sample, -1) && !Interact(sample, 0),
            "no farming on paid revisit");
    }
  }
  Check(dual && oracle && relic && ap && scout, "covered both slots and all special effects");
}

void NaturalVictory() {
  for (int seed = 0; seed < 500; ++seed) {
    auto r = StartTown(seed);
    const auto& chapel = r.exploration->plans()[8];
    if (!chapel.Guarded() || ValleyEncounter(chapel.encounter).formation.size() != 2) continue;
    const auto deck = r.player.deck.size();
    std::ostringstream log;
    log << RunHeader(r);
    int count = 0;
    auto record = [&](Input action) {
      Check(Execute(r, action), "advisor produced a legal action");
      log << int(action.type) << ' ' << action.index << ' ' << action.target << ' '
          << Fingerprint(r) << '\n';
      ++count;
    };
    record({Input::Route, 8});
    for (int i = 0; i < 700 && r.stage == 1 && r.screen != Screen::Lost; ++i) record(Recommend(r));
    if (r.stage != 2) continue;
    Check(r.exploration->phase() == ex::Phase::kWon && r.exploration->current() == 24 &&
              r.player.deck.size() > deck,
          "natural fight, rewards and Northgate victory");
    std::istringstream input(log.str() + "SAVE " + std::to_string(count));
    Run restored;
    string error;
    Check(Restore(input, restored, error) && Fingerprint(restored) == Fingerprint(r),
          "v5 deterministic round trip");
    std::cout << "PASS natural chapel-to-Northgate fight and replay, seed " << seed << '\n';
    return;
  }
  throw std::runtime_error("No natural chapel-to-Northgate victory");
}
void SolverAndRelicDensity() {
  std::ostringstream log;
  string result, error;
  Check(WriteWinningTownRun(log, 3, 32, result), "seed 3 three-chapter solver victory");
  std::istringstream input(log.str());
  Run final;
  Check(Replay(input, final, error) && final.screen == Screen::Won,
        "verified seed 3 victory replay");
  std::cout << result << '\n';

  int total = 0, typical = 0;
  std::vector<size_t> counts;
  for (int seed = 0; seed < 80; ++seed) {
    for (int strategy = 0; strategy < 4; ++strategy) {
      auto run = StartTown(seed);
      for (int step = 0; step < 700 && run.stage == 1 && run.screen != Screen::Lost; ++step)
        Check(Execute(run, Recommend(run, strategy)), "legal sampled strategy");
      if (run.stage != 2) continue;
      const auto owned = run.player.relics.size();
      counts.push_back(owned);
      typical += owned >= 2 && owned <= 4;
      total += static_cast<int>(owned);
      break;
    }
  }
  std::cout << "First-act completions " << counts.size() << "/80, typical " << typical << '\n';
  Check(counts.size() >= 10 && typical * 4 >= static_cast<int>(counts.size()) * 3,
        "at least three quarters of Act 1 completions own two to four relics");
  std::sort(counts.begin(), counts.end());
  std::cout << "PASS first-act relic density: " << typical << "/" << counts.size()
            << " of 80 seed runs owned 2-4, median " << counts[counts.size() / 2] << ", mean "
            << static_cast<double>(total) / counts.size() << " including starter\n";
}
}  // namespace

int main() {
  try {
    PlansAndFog();
    Intel();
    BossAndAlerts();
    FeatureAndLoot();
    NaturalVictory();
    SolverAndRelicDensity();
    std::cout << "PASS 200 random seeds, 25 districts, blockade topology, fog, intel, quotas and "
                 "overtime\n";
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
