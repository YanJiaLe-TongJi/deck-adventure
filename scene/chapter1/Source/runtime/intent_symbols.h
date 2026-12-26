#pragma once

#include <string>
#include <vector>

#include "chapter/model.h"

namespace market::marks {
enum class Icon {
  Knife,
  Sword,
  Axe,
  Scythe,
  Guard,
  Weak,
  Vulnerable,
  Frail,
  Curse,
  Strength,
  Buff,
  Heal,
  Wait,
  Flee,
  Burst
};
struct Mark {
  Icon icon;
  int value = 0;
  int hits = 1;
};
inline Icon AttackIcon(int total) {
  if (total <= 5) return Icon::Knife;
  if (total <= 9) return Icon::Sword;
  if (total <= 14) return Icon::Axe;
  return Icon::Scythe;
}
inline Icon PowerIcon(const std::string& id) {
  if (id == "WEAK") return Icon::Weak;
  if (id == "VULNERABLE") return Icon::Vulnerable;
  if (id == "FRAIL") return Icon::Frail;
  if (id == "RINGING" || id == "TANGLED" || id == "CONSTRICT" || id == "SMOGGY") return Icon::Curse;
  if (id == "STRENGTH" || id == "VIGOR" || id == "RITUAL") return Icon::Strength;
  return Icon::Buff;
}
// Use the same move selector and modified damage that resolve the next turn.
// A defence intent and the shield the enemy already has are independent.
inline std::vector<Mark> Intents(const act::Fight& fight, const act::Enemy& foe) {
  if (!foe.Alive()) return {};
  const auto& move = act::NextMove(foe);
  const int total = act::Threat(fight, foe);
  std::vector<Mark> marks;
  if (total > 0) marks.push_back({AttackIcon(total), total / move.hits, move.hits});
  if (move.block) marks.push_back({Icon::Guard, move.block});
  if (move.heal) marks.push_back({Icon::Heal, move.heal});
  for (const auto& power : move.powers)
    marks.push_back({PowerIcon(power.id), power.id == "TANGLED" ? 2 : power.amount});
  const auto& id = move.id;
  if (id == "SOUL_SIPHON" || id == "PUPPET_STRINGS" || id == "CURSE_OF_KNOWLEDGE" ||
      id == "LIQUIFY_GROUND" || id == "BECKON" || id == "DISMEMBER" || id == "STICKY_SHOT" ||
      id == "INFECT" || id == "DISEASE_BITE")
    marks.push_back({Icon::Curse});
  if (id == "INCREASING_INTENSITY") marks.push_back({Icon::Strength, 3});
  if (id == "ABOUT_TO_BLOW") marks.push_back({Icon::Burst, foe.fuse});
  if (id == "FLEE") marks.push_back({Icon::Flee});
  if (marks.empty()) marks.push_back({Icon::Wait});
  return marks;
}
}  // namespace market::marks
