#pragma once
#include <iosfwd>

#include "chapter/model.h"

namespace act {
struct Input {
  enum Type {
    Route,
    Option,
    Cast,
    EndTurn,
    Drink,
    Interact,
    NoRoute,
    AtDestination
  } type = EndTurn;
  int index = 0, target = -1;
};
bool Execute(Run&, Input, vector<int>* enemy_damage = nullptr);
Input Recommend(const Run&, int strategy = 0);
std::uint64_t Fingerprint(const Run&);
std::string RunHeader(const Run&);
bool WriteWinningRun(std::ostream&, std::uint64_t seed, Region region, int attempts, string& result,
                     int ascension = 0, bool valley = false);
bool WriteWinningTownRun(std::ostream&, std::uint64_t seed, int attempts, string& result,
                         int ascension = 0);
bool Replay(std::istream&, Run& final, string& error, vector<Input>* actions = nullptr);
bool Restore(std::istream&, Run& final, string& error);
}  // namespace act
