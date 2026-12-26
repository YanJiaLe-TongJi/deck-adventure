#pragma once

#include <cstddef>
#include <string_view>
#include "chapter_profile.h"

namespace market {
// Authored in Cocos world metres. The first foot belongs to the player, then
// one foot per original encounter slot. Defeats never renumber the survivors.
struct BattlePlacement {
  float yaw, pitch, distance, scale;
  exploration::Vec3 target;
  exploration::Vec3 feet[4];
};

struct BattleSite {
  ChapterKind chapter;
  std::string_view key;
  BattlePlacement formations[3];
};

inline constexpr BattleSite kBattleSites[] = {
#include "battle_positions.inc"
};

inline const BattlePlacement* BattlePosition(ChapterKind chapter, std::string_view key,
                                              std::size_t count) {
  if (count == 0 || count > 3) return nullptr;
  for (const auto& site : kBattleSites)
    if (site.chapter == chapter && site.key == key) return &site.formations[count - 1];
  return nullptr;  // Custom maps and larger parties use the procedural lineup.
}
}  // namespace market
