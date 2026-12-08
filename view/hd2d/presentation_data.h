#ifndef DECK_ADVENTURE_VIEW_HD2D_PRESENTATION_DATA_H_
#define DECK_ADVENTURE_VIEW_HD2D_PRESENTATION_DATA_H_

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/battle.h"
#include "core/exploration/exploration.h"
#include "view/hd2d/pixel_standee_node.h"

namespace arena::hd2d {
enum class IntentIcon { kNone, kAttack, kBlock, kSpell };
struct Vitals {
  int id, hp, max_hp, block, poison;
  IntentIcon intent = IntentIcon::kNone;
  int intent_value = 0, hits = 1;
};
struct CardFace {
  std::string name;
  int cost;
};
struct BattleSnapshot {
  std::vector<Vitals> actors;
  std::vector<CardFace> hand;
  int energy = 0, max_energy = 0;
};

// Presentation cue for an already accepted action. IDs come from the host.
struct BattleEvent {
  int source = -1, target = -1;
  std::optional<Motion> motion;
  bool impact = false;
  std::vector<std::string> log;
  std::vector<int> other_impacts;  // Same hit beat for a multi-target card.
};
struct MapSnapshot {
  int ap;
  exploration::OvertimeLevel tier;
  std::vector<bool> blocked;  // Same edge indices as ChapterMapConfig::edges.
};

BattleSnapshot ReadBattle(const deck::State& state);
Motion MotionFromActionTag(std::string_view action);
BattleEvent ReadBattleEvent(const deck::State& before, const deck::Action& action,
                            const deck::StepResult& result, const deck::State& after);
MapSnapshot ReadMap(const exploration::ExplorationEngine& map);
}  // namespace arena::hd2d

#endif  // DECK_ADVENTURE_VIEW_HD2D_PRESENTATION_DATA_H_
