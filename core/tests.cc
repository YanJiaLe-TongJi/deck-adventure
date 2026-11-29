#include "core/battle.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using deck::Action;
using deck::CardKind;
using deck::Phase;
using deck::State;

void Check(bool value, const char* expression, int line) {
  if (!value) {
    throw std::runtime_error(std::string("line ") + std::to_string(line) +
                             ": " + expression);
  }
}

#define CHECK(expr) Check((expr), #expr, __LINE__)

Action Play(int card, int target) {
  return {Action::Kind::kPlay, card, target};
}
constexpr Action kEnd{Action::Kind::kEndTurn};
constexpr Action kAdvance{Action::Kind::kAdvanceEnemy};

void RejectWithoutMutation(State& s, Action action) {
  const std::string before = deck::Fingerprint(s);
  const auto result = deck::Apply(s, action);
  CHECK(!result.ok);
  CHECK(!result.error.empty());
  CHECK(result.events.empty());
  CHECK(deck::Fingerprint(s) == before);
}

void TestOpeningAndValidation() {
  State s = deck::NewBattle();
  CHECK(s.hand.size() == 3 && s.draw.size() == 3 && s.discard.empty());
  CHECK(s.hand[0].id == 4 && s.hand[1].id == 3 && s.hand[2].id == 1);
  CHECK(s.hand[0].kind == CardKind::kVenom);
  CHECK(deck::LegalActions(s).size() == 4);
  const State original = s;
  RejectWithoutMutation(s, Play(2, deck::kEnemyId));
  RejectWithoutMutation(s, Play(1, deck::kPlayerId));
  RejectWithoutMutation(s, Play(3, deck::kEnemyId));
  RejectWithoutMutation(s, {Action::Kind::kPlay, 1, deck::kEnemyId, 2});
  RejectWithoutMutation(s, {Action::Kind::kEndTurn, 0, deck::kEnemyId});
  RejectWithoutMutation(s, kAdvance);
  CHECK(deck::Apply(s, Play(3, deck::kPlayerId)).ok);
  CHECK(s.player_block == 4 && s.energy == 1);
  RejectWithoutMutation(s, Play(3, deck::kPlayerId));
  CHECK(deck::Apply(s, Play(1, deck::kEnemyId)).ok);
  CHECK(s.enemy_hp == 14 && s.energy == 0);
  RejectWithoutMutation(s, Play(4, deck::kEnemyId));
  CHECK(deck::LegalActions(s).size() == 1);
  CHECK(original.hand.size() == 3 && original.player_block == 0);

  CHECK(deck::Apply(s, kEnd).ok && s.phase == Phase::kEnemyPreview);
  CHECK(s.hand.empty() && s.discard.size() == 3);
  RejectWithoutMutation(s, kEnd);
  CHECK(deck::LegalActions(s).size() == 1);
  CHECK(deck::Apply(s, kAdvance).ok);
  CHECK(s.turn == 2 && s.player_hp == 11 && s.player_block == 0);
  CHECK(s.hand.size() == 3 && s.draw.empty() && s.energy == s.max_energy);
}

void TestPoisonRelicAndPreview() {
  State s = deck::NewBattle();
  s.enemy_block = 4;
  const auto events = deck::Apply(s, Play(4, deck::kEnemyId)).events;
  CHECK(events.size() == 4);
  CHECK(events[1].find("中毒") != std::string::npos);
  CHECK(events[2].find("试剂瓶") != std::string::npos);
  CHECK(events[3].find("意图") != std::string::npos);
  CHECK(s.player_block == 1 && s.enemy_poison == 3);
  CHECK(s.intent == deck::Intent::kGuard && s.intent_value == 4);
  CHECK(deck::Apply(s, kEnd).ok);
  CHECK(s.enemy_hp == 15 && s.enemy_block == 4 && s.enemy_poison == 2);
  CHECK(s.phase == Phase::kEnemyPreview);
  CHECK(deck::Apply(s, kAdvance).ok);
  CHECK(s.enemy_block == 8 && s.player_block == 0);

  s.enemy_poison = 1;
  CHECK(deck::Apply(s, kEnd).ok);
  CHECK(s.enemy_poison == 0 && s.enemy_hp == 14 && s.enemy_block == 0);
  CHECK(s.intent == deck::Intent::kAttack && s.intent_value == 5);
  CHECK(deck::Apply(s, kAdvance).ok && s.player_hp == 7);

  State bare = deck::NewBattle();
  bare.relics.clear();
  CHECK(deck::Apply(bare, Play(4, deck::kEnemyId)).ok);
  CHECK(bare.player_block == 0 && bare.enemy_poison == 3);
}

void TestDeathAndEmptyPiles() {
  State s = deck::NewBattle();
  s.enemy_hp = 2;
  CHECK(deck::Apply(s, Play(4, deck::kEnemyId)).ok);
  CHECK(deck::Apply(s, kEnd).ok);
  CHECK(s.phase == Phase::kWon && s.enemy_hp == 0 && s.player_hp == 12);
  CHECK(deck::LegalActions(s).empty());
  RejectWithoutMutation(s, kAdvance);

  s = deck::NewBattle();
  s.enemy_hp = 2;
  s.enemy_block = 2;
  CHECK(deck::Apply(s, Play(1, deck::kEnemyId)).ok);
  CHECK(s.phase == Phase::kWon && s.enemy_hp == 0 && s.enemy_block == 0);
  CHECK(s.discard.size() == 1);

  s = deck::NewBattle();
  s.hand.clear();
  s.draw.clear();
  s.discard.clear();
  CHECK(deck::Apply(s, kEnd).ok);
  CHECK(deck::Apply(s, kAdvance).ok && s.hand.empty());
  s.discard.push_back({99, CardKind::kGuard});
  CHECK(deck::Apply(s, kEnd).ok);
  CHECK(deck::Apply(s, kAdvance).ok && s.hand.size() == 1);
  CHECK(s.hand[0].id == 99 && s.discard.empty() && s.draw.empty());
  CHECK(deck::Apply(s, kEnd).ok);
  CHECK(deck::Apply(s, kAdvance).ok && s.phase == Phase::kLost);
  CHECK(s.player_hp == 0 && deck::LegalActions(s).empty());
  RejectWithoutMutation(s, kEnd);
}

void CheckPiles(const State& s) {
  std::array<int, 7> seen{};
  for (const auto* pile : {&s.draw, &s.discard, &s.hand}) {
    for (auto card : *pile) {
      CHECK(card.id > 0 && card.id <= 6);
      ++seen[card.id];
    }
  }
  for (int id = 1; id <= 6; ++id) CHECK(seen[id] == 1);
}

void TestDeterminismAndConservation() {
  for (std::uint64_t seed : {0, 1, 42, 99}) {
    State s = deck::NewBattle(seed);
    State replay = deck::NewBattle(seed);
    for (int step = 0; step != 30; ++step) {
      CHECK(deck::Fingerprint(s) == deck::Fingerprint(replay));
      CheckPiles(s);
      const auto actions = deck::LegalActions(s);
      if (actions.empty()) break;
      for (const Action candidate : actions) {
        State branch = s;
        CHECK(deck::Apply(branch, candidate).ok);
        CHECK(deck::Fingerprint(branch) != deck::Fingerprint(s));
      }
      const Action chosen = actions.front();
      auto a = deck::Apply(s, chosen);
      auto b = deck::Apply(replay, chosen);
      CHECK(a.ok && b.ok && a.events == b.events);
    }
    CHECK(deck::Fingerprint(s) == deck::Fingerprint(replay));
    CheckPiles(s);
  }
  State different_rng = deck::NewBattle();
  ++different_rng.rng_state;
  CHECK(deck::Fingerprint(different_rng) != deck::Fingerprint(deck::NewBattle()));
}

}  // namespace

int main() {
  try {
    TestOpeningAndValidation();
    TestPoisonRelicAndPreview();
    TestDeathAndEmptyPiles();
    TestDeterminismAndConservation();
    std::cout << "PASS core rules, validation, preview, RNG, piles and replay\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

