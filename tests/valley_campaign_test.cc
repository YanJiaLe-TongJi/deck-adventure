#include <iostream>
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
    TestOriginalMapSave(exploration::LegacyFirstChapterMap());
    TestOriginalMapSave(PreviousStreetMap());
    std::cout << "PASS  valley battles, rewards, solver and save migration\n";
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
