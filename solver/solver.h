#ifndef DECK_SOLVER_SOLVER_H_
#define DECK_SOLVER_SOLVER_H_

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

#include "core/battle.h"

namespace deck::solver {

inline constexpr int kReplayVersion = 1;

struct SearchResult {
  bool won = false;
  bool budget_exhausted = false;
  std::size_t expanded = 0;
  std::string initial_fingerprint;
  std::vector<Action> actions;
  std::vector<std::string> fingerprints;
};

// Search layers are ordered by action count. Each child owns its battle state.
SearchResult FindWin(const State& opening, std::size_t max_nodes = 100000);

struct VerifiedReplay {
  bool ok = false;
  std::string error;
  std::uint64_t seed = 0;
  std::string initial_fingerprint;
  std::vector<Action> actions;
  std::vector<std::string> fingerprints;
};

bool WriteReplay(std::ostream& out, std::uint64_t seed, const SearchResult& win);
VerifiedReplay VerifyReplay(std::istream& in);
const char* ActionName(Action::Kind kind);

}  // namespace deck::solver

#endif  // DECK_SOLVER_SOLVER_H_
