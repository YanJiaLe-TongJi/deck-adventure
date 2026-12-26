#pragma once
#include <filesystem>
#include <map>

#include "chapter/model.h"

namespace act {
// Called once at application startup, before creating runs or starting a solver.
void LoadValleyMapFile(const std::filesystem::path& file);
std::shared_ptr<const exploration::ChapterMapConfig> PreviousStreetMap();
const Encounter& ValleyEncounter(const string& key);
const Event& ValleyEvent(const string& key);
const Monster* FixedMountainSpecies(const string& id);
const Monster* ValleySpecies(const string& id);
const vector<Monster>& ValleyMonsters();
// Empty for ordinary intents. Both the host and local renderer use the same
// resolved action, including a charge/breath already interrupted this turn.
const char* BossCounterHint(const Enemy& enemy);
const vector<Encounter>& ValleyEncounters();
const vector<Encounter>& TownEncounters();
const std::map<string, Event>& TownEvents();
const std::map<string, Event>& MountainEvents();
const vector<Relic>& TownRelicPool(bool high_tier);
struct FullIntel {
  string encounter_name;
  vector<string> event_names, rewards;
};
struct NodeIntel {
  string landmark;
  bool has_enemy = false, is_elite = false, has_event_or_chest = false, cleared = false;
  std::optional<FullIntel> full;
};
bool HasFullMapIntel(const Player& player);
std::optional<NodeIntel> TownNodeIntel(const Run& run, exploration::NodeId node);
void LaunchValleyBattle(Run& run, const exploration::BattleLaunchContext& context);
}  // namespace act
