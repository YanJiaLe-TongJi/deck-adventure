#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "chapter/model.h"

namespace coop {
enum class Phase { Map, Fight, Choice, Won, Lost };

// Indices are zero-based. The transport supplies the authenticated seat separately.
// move: node; interact: feature (-1 for the guard); choice: option;
// play/potion: hand/belt slot, optional enemy target, optional potion recipient.
struct Command {
  std::string type;
  int index = -1;
  int target = -1;
  int ally = -1;
};

// One instance per room. Only the room's serial command loop writes to it.
// Each seat has a private deck and player state. The map is owned by the session;
// the Run projections mirror it for the single-player query and reward functions.
class Session {
 public:
  Session(int count, std::uint64_t seed, int chapter = 1);
  bool Apply(int seat, const Command& command, std::string& error);
  // One legal input, never a turn or a sequence. Reuses Apply's checks.
  bool Auto(int seat, std::string& error);

  int count() const { return static_cast<int>(players_.size()); }
  int chapter() const { return chapter_; }
  Phase phase() const { return phase_; }
  const act::Run& run(int seat) const { return players_.at(seat).run; }
  const exploration::ExplorationEngine& map() const { return map_; }
  bool ended(int seat) const { return players_.at(seat).ended; }
  bool down(int seat) const { return run(seat).player.hp <= 0; }
  bool ready(int seat) const { return players_.at(seat).ready; }
  int vote(int seat) const { return players_.at(seat).vote; }
  int enemy_target(int enemy) const;
  bool can_give(int seat, int potion_index, int ally) const;
  std::vector<std::pair<int, std::string>> interactions() const;

 private:
  struct Seat {
    act::Run run;
    int vote = -1;
    bool ended = false;
    bool ready = false;
  };
  Session(int count, int chapter, const act::Run& opening);
  bool Valid(int seat) const { return seat >= 0 && seat < count(); }
  bool Move(int seat, int node, std::string& error);
  bool Interact(int slot, std::string& error);
  void Arrive(bool moved);
  bool Choose(int seat, int index, std::string& error);
  void MirrorMap();
  void BeginFight();
  bool Battle(int seat, const Command& command, std::string& error);
  void PublishFoes(const act::Fight& source);
  void FinishRound();
  bool CheckBattle();
  void SwitchChapter();

  int chapter_;
  Phase phase_ = Phase::Map;
  std::vector<Seat> players_;
  exploration::ExplorationEngine map_;
  int turn_ = 1;
};
}  // namespace coop
