#pragma once

// Whitelist the values required by the native renderer. Keep both ends in sync
// without serializing object layouts, model pointers, future rolls or RNG state.
namespace lan::projection {
inline constexpr int kVersion = 1;

template <class Card, class Visit>
void CardFields(Card& c, Visit v) {
  v("bound", c.bound);
  v("extra_cost", c.extra_cost);
  v("combat_cost", c.combat_cost, -1);
  v("turn_cost", c.turn_cost, -1);
  v("acquired", c.acquired);
}

template <class Fight, class Visit>
void FightFields(Fight& f, Visit v) {
  v("turn", f.turn, 1);
  v("hp", f.hp);
  v("max_hp", f.max_hp, 1);
  v("energy", f.energy);
  v("block", f.block);
  v("strength", f.strength, -10000);
  v("dexterity", f.dexterity, -10000);
  v("weak", f.weak);
  v("vulnerable", f.vulnerable);
  v("frail", f.frail);
  v("thorns", f.thorns);
  v("demon", f.demon);
  v("ringing", f.ringing);
  v("constrict", f.constrict);
  v("clay", f.clay);
  v("played", f.played);
  v("tangled", f.tangled);
  v("smoggy", f.smoggy);
  v("skills_played", f.skills_played);
  v("flower_turns", f.flower_turns);
  v("sand", f.sand);
  v("chains", f.chains);
  v("cards_drawn", f.cards_drawn);
  v("bound_played", f.bound_played);
  v("draw_locked", f.draw_locked);
  v("last_acquired", f.last_acquired);
  v("last_play_discarded", f.last_play_discarded);
}

template <class Enemy, class Visit>
void EnemyFields(Enemy& e, Visit v) {
  v("hp", e.hp);
  v("max_hp", e.max_hp, 1);
  v("block", e.block);
  v("cursor", e.cursor);
  v("strength", e.strength, -10000);
  v("ritual", e.ritual);
  v("weak", e.weak);
  v("vulnerable", e.vulnerable);
  v("frail", e.frail);
  v("intangible", e.intangible);
  v("slippery", e.slippery);
  v("thorns", e.thorns);
  v("artifact", e.artifact);
  v("asleep", e.asleep);
  v("steam", e.steam);
  v("plow", e.plow);
  v("vigor", e.vigor);
  v("form", e.form, 0, 2);
  v("fuse", e.fuse);
  v("lost_this_turn", e.lost_this_turn);
  v("stunned", e.stunned);
  v("broken", e.broken);
  v("bursting", e.bursting);
  v("hit_this_turn", e.hit_this_turn);
  v("death_resolved", e.death_resolved);
  v("chase_mode", e.chase_mode);
}
}  // namespace lan::projection
