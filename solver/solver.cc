#include "solver/solver.h"

#include <algorithm>
#include <charconv>
#include <istream>
#include <ostream>
#include <sstream>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace deck::solver {
namespace {

struct Node {
  State state;
  std::size_t parent;
  Action move;
};

void BuildPath(const std::vector<Node>& nodes, std::size_t index,
               SearchResult& result) {
  while (index != 0) {
    const Node& node = nodes[index];
    result.actions.push_back(node.move);
    result.fingerprints.push_back(Fingerprint(node.state));
    index = node.parent;
  }
  std::reverse(result.actions.begin(), result.actions.end());
  std::reverse(result.fingerprints.begin(), result.fingerprints.end());
  result.won = true;
}

std::vector<std::string> Fields(const std::string& line) {
  std::istringstream row(line);
  std::vector<std::string> fields;
  for (std::string field; row >> field;) fields.push_back(std::move(field));
  return fields;
}

template <typename Integer>
bool ParseInt(std::string_view field, Integer* value) {
  const char* end = field.data() + field.size();
  auto parsed = std::from_chars(field.data(), end, *value);
  return parsed.ec == std::errc() && parsed.ptr == end;
}

bool SameAction(const Action& a, const Action& b) {
  return a.kind == b.kind && a.card_id == b.card_id && a.target == b.target &&
         a.actor == b.actor;
}

VerifiedReplay Error(std::string message) {
  VerifiedReplay failure;
  failure.error = std::move(message);
  return failure;
}

}  // namespace

const char* ActionName(Action::Kind kind) {
  switch (kind) {
    case Action::Kind::kPlay: return "play";
    case Action::Kind::kEndTurn: return "end";
    case Action::Kind::kAdvanceEnemy: return "advance";
  }
  return "unknown";
}

SearchResult FindWin(const State& opening, std::size_t max_nodes) {
  SearchResult result;
  result.initial_fingerprint = Fingerprint(opening);
  if (opening.phase == Phase::kWon) {
    result.won = true;
    return result;
  }
  if (opening.phase == Phase::kLost) return result;

  std::vector<Node> nodes;
  nodes.push_back({opening, 0, {}});
  // The set compares all serialized bytes on a bucket collision.
  std::unordered_set<std::string> visited{CanonicalStateKey(opening)};

  // Appending children after all existing nodes makes nodes a FIFO frontier.
  // Store parent indices, since appending can reallocate the vector.
  for (std::size_t parent = 0; parent < nodes.size(); ++parent) {
    if (result.expanded >= max_nodes) {
      result.budget_exhausted = true;
      return result;
    }
    ++result.expanded;
    for (const Action& action : LegalActions(nodes[parent].state)) {
      State child = nodes[parent].state;
      if (!Apply(child, action).ok || child.phase == Phase::kLost) continue;
      if (!visited.insert(CanonicalStateKey(child)).second) continue;
      const auto index = nodes.size();
      const bool won = child.phase == Phase::kWon;
      nodes.push_back({std::move(child), parent, action});
      if (won) {
        BuildPath(nodes, index, result);
        return result;
      }
    }
  }
  return result;
}

bool WriteReplay(std::ostream& out, std::uint64_t seed, const SearchResult& win) {
  if (!win.won || win.actions.size() != win.fingerprints.size() ||
      Fingerprint(NewBattle(seed)) != win.initial_fingerprint) return false;
  out << "DECK-REPLAY " << kReplayVersion << ' ' << kRulesVersion << '\n';
  out << "OPEN " << seed << ' ' << win.initial_fingerprint << '\n';
  for (std::size_t i = 0; i < win.actions.size(); ++i) {
    const Action& action = win.actions[i];
    out << "STEP " << ActionName(action.kind) << ' ' << action.card_id << ' '
        << action.target << ' ' << action.actor << ' ' << win.fingerprints[i]
        << '\n';
  }
  out << "WIN " << win.actions.size() << ' '
      << (win.fingerprints.empty() ? win.initial_fingerprint
                                   : win.fingerprints.back()) << '\n';
  return static_cast<bool>(out);
}

VerifiedReplay VerifyReplay(std::istream& in) {
  std::string line;
  if (!std::getline(in, line)) return Error("missing replay header");
  if (Fields(line) != std::vector<std::string>{"DECK-REPLAY",
          std::to_string(kReplayVersion), kRulesVersion}) {
    return Error("unsupported replay format or battle rules version");
  }
  if (!std::getline(in, line)) return Error("missing opening");
  auto fields = Fields(line);
  VerifiedReplay replay;
  if (fields.size() != 3 || fields[0] != "OPEN" ||
      !ParseInt(fields[1], &replay.seed)) return Error("invalid opening");
  State state = NewBattle(replay.seed);
  replay.initial_fingerprint = Fingerprint(state);
  if (fields[2] != replay.initial_fingerprint) {
    return Error("initial state fingerprint mismatch");
  }
  while (std::getline(in, line)) {
    fields = Fields(line);
    if (fields.empty()) return Error("empty replay record");
    if (fields[0] == "WIN") {
      std::size_t count = 0;
      if (fields.size() != 3 || !ParseInt(fields[1], &count) ||
          count != replay.actions.size() || state.phase != Phase::kWon ||
          fields[2] != Fingerprint(state)) {
        return Error("winning terminal record mismatch");
      }
      while (std::getline(in, line)) {
        if (!Fields(line).empty()) return Error("unexpected record after WIN");
      }
      if (in.bad()) return Error("error reading replay");
      replay.ok = true;
      return replay;
    }
    const std::string position = "step " + std::to_string(replay.actions.size() + 1);
    Action action{};
    if (fields.size() != 6 || fields[0] != "STEP" ||
        !ParseInt(fields[2], &action.card_id) || !ParseInt(fields[3], &action.target) ||
        !ParseInt(fields[4], &action.actor)) return Error(position + ": malformed action");
    if (fields[1] == "play") {
      action.kind = Action::Kind::kPlay;
    } else if (fields[1] == "end") {
      action.kind = Action::Kind::kEndTurn;
    } else if (fields[1] == "advance") {
      action.kind = Action::Kind::kAdvanceEnemy;
    } else {
      return Error(position + ": unknown action kind");
    }
    auto legal = LegalActions(state);
    auto matches = [&](const Action& candidate) { return SameAction(action, candidate); };
    if (std::none_of(legal.begin(), legal.end(), matches) || !Apply(state, action).ok) {
      return Error(position + ": action is illegal in this state");
    }
    std::string actual = Fingerprint(state);
    if (actual != fields[5]) return Error(position + ": state fingerprint mismatch");
    replay.actions.push_back(action);
    replay.fingerprints.push_back(std::move(actual));
  }
  return Error("missing winning terminal record");
}

}  // namespace deck::solver
