#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

#include "chapter/advisor.h"
#include "chapter/valley.h"

namespace {
using namespace act;
void Check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}
void TestAdapter() {
  auto run = StartValley(42);
  Check(InValley(run) && run.screen == Screen::Map && run.boss->id == "barlok", "campaign entry");
  std::ostringstream log;
  log << RunHeader(run);
  int actions = 0;
  auto record = [&](Input action) {
    Check(Execute(run, action), "execute");
    log << int(action.type) << " " << action.index << " " << action.target << " "
        << Fingerprint(run) << "\n";
    ++actions;
  };
  record({Input::Route, 5});
  record({Input::Option, 1});
  Check(run.screen == Screen::Reward && run.exploration->phase() == exploration::Phase::kEvent,
        "event card draft");
  const auto initial_deck = run.player.deck.size();
  record({Input::Option, 0});
  Check(run.player.deck.size() == initial_deck + 1 &&
            run.exploration->states()[5] == exploration::NodeState::kCleared,
        "draft settled once");
  for (int step = 2; step <= 12; ++step) record({Input::Route, step % 2 ? 5 : 0});
  Check(run.used_events.size() == 1 && run.player.deck.size() == initial_deck + 1,
        "no revisit reward");
  record({Input::Route, 1});
  Check(run.screen == Screen::Fight && run.encounter == run.boss &&
            run.exploration->battle()->intercept_node == 1,
        "intercept replaces wheat raider");
  auto& boss = run.fight.foes.front();
  Check(run.fight.vulnerable == 1 && boss.block == 16 && boss.strength == 5 && boss.chase_mode,
        "injected modifier");
  Check(IntentText(run.fight, boss).find("破门冲锋") != std::string::npos, "first chase move");
  auto later = boss;
  later.cursor = 2;
  Check(IntentText(run.fight, later).find("烬印追击") != std::string::npos, "second chase move");
  later.chase_mode = false;
  Check(IntentText(run.fight, later).find("裂甲斧") != std::string::npos, "ordinary boss move");
  run.exploration->TakeEvents();  // Presentation is optional and cannot change a save fingerprint.
  std::istringstream save(log.str() + "SAVE " + std::to_string(actions) + "\n");
  Run restored;
  string error;
  Check(Restore(save, restored, error) && Fingerprint(restored) == Fingerprint(run),
        "v4 restore during chase");
  const int gold_before = run.player.gold;
  run.fight.hand = {{Card::Strike}};
  boss.hp = 1;
  boss.block = 0;
  Check(CombatAction(run, {Action::Play, 0, 0}), "win with real combat");
  Check(run.screen == Screen::Reward && run.exploration->chase_victory_bonus() &&
            run.loot.gold == 145 && run.player.gold == gold_before + 145,
        "bonus actually paid");
  Check(Choose(run, static_cast<int>(run.offer.size())) && run.stage == 2 && !InValley(run) &&
            run.exploration->phase() == exploration::Phase::kWon,
        "chapter hand-off");
  for (const auto& n : exploration::FirstChapterMap()->nodes) {
    if (n.kind == exploration::NodeKind::kEvent)
      Check(!ValleyEvent(n.content).choices.empty(), "bound event");
    else if (n.kind != exploration::NodeKind::kStart) {
      for (const auto& slot : ValleyEncounter(n.content).formation)
        for (const auto& id : slot) Check(Species(id).id == id, "bound monster");
    }
  }
  auto guard = BeginFight(run.player, ValleyEncounter("shield_wardens"), 1);
  auto& front = guard.foes[0];
  Check(IntentText(guard, front).find("列盾") != std::string::npos, "full shield intent");
  front.hp = 1;
  Check(IntentText(guard, front).find("负伤反击") != std::string::npos, "dynamic elite intent");
}
void TestNormalVictory() {
  auto run = StartValley(2);
  for (int i = 0; i < 500 && run.stage == 1; ++i) {
    if (run.screen == Screen::Fight && run.actual == Room::Boss && run.fight.turn == 1) {
      const auto& boss = run.fight.foes.front();
      Check(!boss.chase_mode && boss.strength == 0 && boss.block == 0, "daytime plaza boss");
    }
    Check(Execute(run, Recommend(run)), "winning strategy");
  }
  Check(run.stage == 2 && !run.exploration->chase_victory_bonus() &&
            run.exploration->phase() == exploration::Phase::kWon,
        "solver won normal chapter");
}
void TestBossCounter(const char* encounter, const char* telegraph, const char* strike,
                     const char* interrupted, int hits, int incoming) {
  Player p;
  for (int i = 0; i < 16; ++i) p.AddCard({Card::Strike});
  auto f = BeginFight(p, ValleyEncounter(encounter), 42);
  auto& boss = f.foes.front();
  Check(!*BossCounterHint(boss), "no instruction on a basic attack");
  Check(Apply(f, {Action::End}) && NextMove(boss).id == telegraph && *BossCounterHint(boss),
        "warning before the heavy attack");
  Check(Apply(f, {Action::End}) && NextMove(boss).id == strike && Threat(f, boss) == incoming &&
            *BossCounterHint(boss),
        "heavy attack is visible");
  auto ignored = f;
  Check(Apply(ignored, {Action::End}) && ignored.hp == f.hp - incoming, "unbroken attack resolves");
  const int hp = f.hp;
  for (int hit = 0; hit < hits; ++hit) {
    Check(NextMove(boss).id == strike, "counter triggered too early");
    Check(Apply(f, {Action::Play, 0, 0}), "strike the boss");
  }
  Check(NextMove(boss).id == interrupted && Threat(f, boss) == 0 && *BossCounterHint(boss),
        "counter must immediately update intent");
  Check(Apply(f, {Action::End}) && f.hp == hp &&
            NextMove(boss).id == NextMove(ignored.foes[0]).id && !*BossCounterHint(boss),
        "counter cancelled only the current attack");
}
void TestMountainNodes(const std::shared_ptr<const exploration::ChapterMapConfig>& cfg,
                       const string& region, const string& boss, int events, int elites) {
  namespace ex = exploration;
  std::set<string> species, stories;
  int elite_count = 0, event_nodes = 0;
  const ex::ExplorationEngine presentation(cfg, 3);
  for (int i = 0; i < int(cfg->nodes.size()); ++i) {
    const auto& n = cfg->nodes[i];
    if (n.kind == ex::NodeKind::kStart) continue;
    if (n.kind == ex::NodeKind::kEvent) {
      ++event_nodes;
      Check(n.event_pool.size() >= 3 && presentation.EventContent(i) == n.content,
            "the example run keeps every original landmark event");
      for (const auto& key : n.event_pool) {
        const auto& event = ValleyEvent(key);
        Check(MountainEvents().count(key) && stories.insert(event.name).second &&
                  !event.story.empty() && event.choices.size() == 2,
              "unique two-option mountain event");
      }
      continue;
    }
    const auto& enc = ValleyEncounter(n.content);
    Check((enc.rank == Rank::Elite) == (n.kind == ex::NodeKind::kElite) &&
              (enc.rank == Rank::Boss) == (n.kind == ex::NodeKind::kBoss),
          "encounter rank must match reward tier");
    elite_count += enc.rank == Rank::Elite;
    for (const auto& slot : enc.formation)
      for (const auto& id : slot) {
        Check(id.find(region) == 0 && !Species(id).moves.empty() && *MonsterTip(id),
              "regional monster with combat tips");
        species.insert(id);
      }
  }
  Check(species.size() == 5 && event_nodes == events && stories.size() == 22 &&
            elite_count == elites && cfg->boss_visual == boss &&
            ValleyEncounter(cfg->nodes[cfg->boss].content).formation ==
                vector<vector<string>>{{boss}},
        "regional bestiary, event count and boss binding");

  // Enter every non-start location on a real legal route. Different seeds
  // expose different nodes, so carry results across runs rather than unblocking a road.
  std::set<int> visited{cfg->start};
  std::set<std::pair<string, int>> options;
  std::set<string> revisited;
  for (int seed = 0;
       seed < 512 && (visited.size() < cfg->nodes.size() || options.size() < 2 * stories.size() ||
                      revisited.size() < stories.size());
       ++seed) {
    const auto start = StartValley(seed, 0, cfg);
    for (int i = 0; i < int(cfg->nodes.size()); ++i) {
      const auto& node = cfg->nodes[i];
      const auto& key = start.exploration->EventContent(i);
      if (visited.count(i) && (node.kind != ex::NodeKind::kEvent ||
          (options.count({key, 0}) && options.count({key, 1}) && revisited.count(key))))
        continue;
      const auto route = start.exploration->ShortestPath(cfg->start, i);
      if (route.empty() || route.size() > size_t(cfg->initial_ap + 1)) continue;
      auto r = start;
      for (size_t k = 1; k < route.size(); ++k) {
        if (!Travel(r, route[k]) || route[k] == i) break;
        for (int j = 0;
             j < 160 && r.screen != Screen::Map && r.screen != Screen::Lost && InValley(r); ++j)
          Check(Execute(r, Recommend(r)), "legal approach action");
        if (r.screen != Screen::Map || !InValley(r)) break;
      }
      if (r.exploration->current() != i) continue;
      if (node.kind == ex::NodeKind::kEvent) {
        Check(r.screen == Screen::Event && r.event == &ValleyEvent(key),
              "entered the authored event");
        const auto notices = r.exploration->TakeEvents();
        Check(!notices.empty(), "missing landmark event notification");
        const auto* request = std::get_if<ex::LandmarkEvent>(&notices.back());
        Check(request && request->node == i && request->content == key,
              "map notification and gameplay agree on the landmark event");
        for (int k = 0; k < 2; ++k) {
          if (!Enabled(r, k)) continue;
          auto branch = r;
          const auto ap = branch.exploration->remaining_ap();
          Check(Choose(branch, k), "event option accepted");
          for (const auto& c : r.event->choices[k].changes)
            if (c.type == Effect::ActionPoints)
              Check(branch.exploration->remaining_ap() == ap + c.n, "one travel refund");
          if (branch.screen == Screen::SelectCard || branch.screen == Screen::Reward)
            Check(Execute(branch, Recommend(branch)), "finish nested event");
          Check(branch.screen == Screen::Map &&
                    branch.exploration->states()[i] == ex::NodeState::kCleared,
                "event settled on map");
          options.emplace(key, k);
          const auto back = route.at(route.size() - 2);
          const auto moves = Reachable(branch);
          if (branch.exploration->remaining_ap() >= 2 &&
              std::find(moves.begin(), moves.end(), back) != moves.end()) {
            const auto before = branch.used_events.size();
            Check(Travel(branch, back) && Travel(branch, i) && branch.screen == Screen::Map &&
                      branch.used_events.size() == before, "no redraw or reward on a return visit");
            revisited.insert(key);
          }
        }
      } else {
        Check(r.screen == Screen::Fight && r.encounter == &ValleyEncounter(node.content),
              "entered the authored battle");
      }
      visited.insert(i);
    }
  }
  Check(visited.size() == cfg->nodes.size() && options.size() == stories.size() * 2 &&
            revisited.size() == stories.size(),
        "not every mountain node, choice and return trip was reachable");
}
void TestOriginalMapSave(std::shared_ptr<const exploration::ChapterMapConfig> map) {
  auto original = StartValley(42, 0, std::move(map));
  std::ostringstream log;
  log << RunHeader(original);
  const Input windmill{Input::Route, 5};
  Check(Execute(original, windmill), "original windmill");
  log << int(windmill.type) << " 5 " << windmill.target << ' ' << Fingerprint(original) << "\nSAVE 1\n";
  Run restored;
  string error;
  std::istringstream input(log.str());
  Check(Restore(input, restored, error) && Fingerprint(restored) == Fingerprint(original) &&
            restored.exploration->config().id == original.exploration->config().id,
        "restore an existing run on its original roads");
}
}  // namespace
int main() {
  try {
    TestAdapter();
    TestNormalVictory();
    TestBossCounter("ice_warden", "WARDEN_GUARD", "WARDEN_CHARGE", "WARDEN_STUMBLE", 2, 24);
    TestBossCounter("forge_dragon", "DRAGON_INHALE", "DRAGON_BREATH", "DRAGON_CHOKE", 2, 24);
    Check(MountainEvents().size() == 44, "44 regional event records");
    TestMountainNodes(exploration::SecondChapterMap(), "ICE_", "ICE_WARDEN", 6, 6);
    TestMountainNodes(exploration::ThirdChapterMap(), "FORGE_", "FORGE_DRAGON", 5, 8);
    TestOriginalMapSave(exploration::LegacyFirstChapterMap());
    TestOriginalMapSave(PreviousStreetMap());
    std::cout << "PASS  valley campaign, 49 regional nodes, 44 events, 88 choices, boss counters, saves\n";
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
