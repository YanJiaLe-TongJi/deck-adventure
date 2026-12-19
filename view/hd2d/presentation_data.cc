#include "view/hd2d/presentation_data.h"

#include <algorithm>

namespace arena::hd2d {
Motion MotionFromActionTag(std::string_view action) {
  if (action == "MeleeAttack") return Motion::kStrike;
  if (action == "Rush") return Motion::kRush;
  if (action == "Defend") return Motion::kGuard;
  if (action == "BuffPower") return Motion::kRally;
  return Motion::kCast;  // SkillCast, RangedOrMagicAttack and the registry fallback.
}

BattleSnapshot ReadBattle(const deck::State& s) {
  BattleSnapshot out;
  out.actors = {{deck::kPlayerId, s.player_hp, s.player_max_hp, s.player_block, 0},
                {deck::kEnemyId, s.enemy_hp, s.enemy_max_hp, s.enemy_block, s.enemy_poison,
                 s.intent == deck::Intent::kAttack ? IntentIcon::kAttack : IntentIcon::kBlock,
                 s.intent_value}};
  out.energy = s.energy;
  out.max_energy = s.max_energy;
  for (const auto& card : s.hand)
    out.hand.push_back({deck::CardName(card.kind), deck::CardCost(card.kind)});
  return out;
}

BattleEvent ReadBattleEvent(const deck::State& before, const deck::Action& action,
                            const deck::StepResult& result, const deck::State& after) {
  BattleEvent cue;
  if (!result.ok) return cue;
  cue.log = result.events;
  if (action.kind == deck::Action::Kind::kPlay) {
    const auto card = std::find_if(before.hand.begin(), before.hand.end(),
                                   [&](const deck::Card& c) { return c.id == action.card_id; });
    if (card == before.hand.end()) return cue;
    cue.source = action.actor;
    cue.target = action.target;
    switch (card->kind) {
      case deck::CardKind::kStrike:
        cue.motion = Motion::kStrike;
        cue.impact = true;
        break;
      case deck::CardKind::kGuard:
        cue.motion = Motion::kGuard;
        break;
      case deck::CardKind::kVenom:
        cue.motion = Motion::kCast;
        break;
    }
  } else if (action.kind == deck::Action::Kind::kAdvanceEnemy) {
    cue.source = deck::kEnemyId;
    cue.impact = before.intent == deck::Intent::kAttack;
    cue.target = cue.impact ? deck::kPlayerId : deck::kEnemyId;
    cue.motion = cue.impact ? Motion::kRush : Motion::kGuard;
  } else if (after.enemy_hp < before.enemy_hp) {
    cue.target = deck::kEnemyId;
    cue.impact = true;
  }
  return cue;
}

MapSnapshot ReadMap(const exploration::ExplorationEngine& map) {
  return {map.remaining_ap(), map.tier(), map.blocked()};
}
}  // namespace arena::hd2d
