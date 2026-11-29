#ifndef DECK_ADVENTURE_CORE_BATTLE_H_
#define DECK_ADVENTURE_CORE_BATTLE_H_

#include <cstdint>
#include <string>
#include <vector>

namespace deck {

enum class CardKind { kStrike, kGuard, kVenom };
struct Card {
  int id;
  CardKind kind;
};

enum class Intent { kAttack, kGuard };
enum class Phase { kPlayer, kEnemyPreview, kWon, kLost };
enum class RelicKind { kVial };

struct Action {
  enum class Kind { kPlay, kEndTurn, kAdvanceEnemy };
  Kind kind;
  int card_id = 0;
  int target = 0;
  int actor = 1;
};

inline constexpr int kPlayerId = 1;
inline constexpr int kEnemyId = 2;
inline constexpr int kCardsPerTurn = 3;
inline constexpr char kRulesVersion[] = "smoke-battle-1";

// Value-owned, including the exact random stream and ordered piles.
// The back of draw is the top of the pile.
struct State {
  std::uint64_t seed = 42;
  std::uint64_t rng_state = 0;
  int turn = 1;
  int player_hp = 12;
  int player_max_hp = 12;
  int player_block = 0;
  int enemy_hp = 18;
  int enemy_max_hp = 18;
  int enemy_block = 0;
  int enemy_poison = 0;
  int energy = 2;
  int max_energy = 2;
  std::vector<Card> hand;
  std::vector<Card> draw;
  std::vector<Card> discard;
  std::vector<RelicKind> relics = {RelicKind::kVial};
  Intent intent = Intent::kAttack;
  int intent_value = 5;
  Phase phase = Phase::kPlayer;
};

struct StepResult {
  bool ok;
  std::string error;
  std::vector<std::string> events;
};

State NewBattle(std::uint64_t seed = 42);
std::vector<Action> LegalActions(const State& state);
StepResult Apply(State& state, Action action);
// Complete, ordered binary encoding, including RNG and every mutable pile.
std::string CanonicalStateKey(const State& state);
std::string Fingerprint(const State& state);
int CardCost(CardKind kind);
int CardTarget(CardKind kind);
const char* CardName(CardKind kind);
const char* CardText(CardKind kind);

}  // namespace deck

#endif  // DECK_ADVENTURE_CORE_BATTLE_H_

