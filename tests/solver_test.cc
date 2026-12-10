#include "solver/solver.h"

#include <iostream>
#include <sstream>
#include <string>

namespace {
bool Verify(const std::string& text) {
  std::istringstream input(text);
  return deck::solver::VerifyReplay(input).ok;
}

std::string Replace(std::string text, const std::string& old,
                    const std::string& replacement) {
  const auto at = text.find(old);
  if (at == std::string::npos) return {};
  text.replace(at, old.size(), replacement);
  return text;
}
}  // namespace

int main() {
  auto opening = deck::NewBattle(42);
  const auto before = deck::Fingerprint(opening);
  const auto limited = deck::solver::FindWin(opening, 0);
  const auto win = deck::solver::FindWin(opening);
  if (!limited.budget_exhausted || limited.won || !win.won || !win.expanded ||
      win.actions.empty() || win.actions.size() != win.fingerprints.size() ||
      before != deck::Fingerprint(opening)) return 1;
  std::ostringstream out;
  if (!deck::solver::WriteReplay(out, 42, win)) return 1;
  const std::string text = out.str();
  if (!Verify(text) || Verify(text + "STEP trailing\n") ||
      Verify(text.substr(0, text.find("WIN "))) ||
      Verify(Replace(text, "DECK-REPLAY 1 ", "DECK-REPLAY 0 ")) ||
      Verify(Replace(text, "OPEN 42 ", "OPEN 43 ")) ||
      Verify(Replace(text, win.fingerprints.front(), "bad-fingerprint"))) return 1;
  auto state = opening;
  for (std::size_t i = 0; i < win.actions.size(); ++i) {
    if (!deck::Apply(state, win.actions[i]).ok ||
        deck::Fingerprint(state) != win.fingerprints[i]) return 1;
  }
  if (state.phase != deck::Phase::kWon) return 1;
  std::cout << "Solver and replay contracts passed.\n";
}
