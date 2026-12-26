#pragma once
#include "chapter/model.h"
#include "chapter_profile.h"

namespace market {
// Each playable graph uses the valley rules (stage 1). After the boss reward,
// NextAct has already applied healing and consumed its random rolls. Install
// the next graph with a fresh local AP clock and carry the run-wide state.
inline act::Run EnterChapter(ChapterProfile next, const act::Run& previous) {
  const auto map = previous.exploration ? previous.exploration->shared_config() : nullptr;
  const bool canyon = map == exploration::SecondChapterMap() ||
                      map == exploration::FixedCanyonChapterMap() ||
                      map == exploration::PreviousCanyonChapterMap();
  if (previous.stage!=2 || !previous.exploration || previous.exploration->scenic_roam() ||
      previous.screen!=act::Screen::Neow || next.Town() ||
      (next.Forge() ? !canyon : map != exploration::TownV5ChapterMap()))
    throw std::logic_error("Cannot advance an unfinished or unrelated chapter");
  auto run=act::StartValley(previous.seed,previous.player.ascension,next.Map());
  run.player=previous.player;
  run.rng=previous.rng;
  run.rare_offset=previous.rare_offset;
  run.potion_odds=previous.potion_odds;
  run.battles=previous.battles;
  run.elites=previous.elites;
  run.removals=previous.removals;
  run.used_encounters=previous.used_encounters;
  run.used_events=previous.used_events;
  return run;
}
}  // namespace market
