#pragma once

#include "chapter/model.h"

// Internal steps shared by the single-player and cooperative coordinators.
// These functions assume valid input and must not be exposed as network actions.
namespace act::flow {
struct HandEnd {
  int hp_before;
  bool was_vulnerable;
};
HandEnd CloseHand(Fight& f);
void ResolveEnemy(Fight& f, int index, vector<int>* totals = nullptr);
void OpenHand(Fight& f, HandEnd previous);
// The coordinator has already resolved the encounter on the world map.
void GrantVictory(Run& r);
}  // namespace act::flow
