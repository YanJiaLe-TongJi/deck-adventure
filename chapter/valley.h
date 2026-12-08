#pragma once
#include <filesystem>

#include "chapter/model.h"

namespace act {
// Called once at application startup, before creating runs or starting a solver.
void LoadValleyMapFile(const std::filesystem::path& file);
std::shared_ptr<const exploration::ChapterMapConfig> PreviousStreetMap();
const Encounter& ValleyEncounter(const string& key);
const Event& ValleyEvent(const string& key);
const Monster* ValleySpecies(const string& id);
void LaunchValleyBattle(Run& run, const exploration::BattleLaunchContext& context);
}  // namespace act
