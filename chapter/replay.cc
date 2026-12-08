#include <istream>
#include <ostream>
#include <sstream>

#include "chapter/advisor.h"

namespace act {
namespace {
struct Hash {
  std::uint64_t value = 14695981039346656037ULL;
  void Num(std::uint64_t n) {
    for (int i = 0; i < 8; ++i, n >>= 8) {
      value ^= n & 255;
      value *= 1099511628211ULL;
    }
  }
  void Text(const string& s) {
    Num(s.size());
    for (unsigned char ch : s) {
      value ^= ch;
      value *= 1099511628211ULL;
    }
  }
  void Pile(const vector<Copy>& cards) {
    Num(cards.size());
    for (auto c : cards) {
      Num(int(c.kind));
      Num(c.plus);
      Num(c.bound);
      Num(c.extra_cost);
      Num(c.combat_cost);
      Num(c.turn_cost);
    }
  }
  void List(std::initializer_list<int> numbers) {
    for (int n : numbers) Num(n);
  }
};
}  // namespace
std::uint64_t Fingerprint(const Run& r) {
  Hash h;
  h.Num(r.seed);
  // The class is part of the opening state: same seed, different class, different run.
  h.Num(int(r.player.character));
  if (r.player.ascension) {
    h.Num(r.player.ascension);
    h.Text(r.second_boss ? r.second_boss->id : "");
  }
  h.List({int(r.origin), r.stage, r.ancient, r.rare_offset, r.potion_odds, r.sale,
          r.selections_left, r.chest_gold, r.event_page, r.training});
  for (int n : r.unknown) h.Num(n);
  for (bool n : r.upgrades) h.Num(n);
  for (int n : r.prices) h.Num(n);
  for (auto n : r.shelf_relics) h.Num(int(n));
  for (auto n : r.shelf_potions) h.Num(int(n));
  h.Num(r.rng.state);
  h.List({int(r.region), int(r.screen), r.row, r.col, r.battles, r.elites, r.normal_rooms,
          r.removals, int(r.actual), int(r.prize), int(r.selection), int(r.after_selection)});
  h.Text(r.boss->id);
  h.Text(r.encounter ? r.encounter->id : "");
  h.Text(r.event ? r.event->name : "");
  for (const auto& row : r.map)
    for (const auto& n : row) {
      h.List({n.exists, int(n.room), int(n.next.size())});
      for (int x : n.next) h.Num(x);
    }
  h.Num(r.path.size());
  for (int pos : r.path) h.Num(pos);
  h.Num(r.used_events.size());
  for (const auto& v : r.used_events) h.Text(v);
  h.Num(r.used_encounters.size());
  for (const auto& v : r.used_encounters) h.Text(v);
  h.Num(r.offer.size());
  for (auto c : r.offer) h.Num(int(c));
  for (bool sold : r.sold) h.Num(sold);
  h.List({r.player.hp, r.player.max_hp, r.player.gold});
  h.Pile(r.player.deck);
  h.Num(r.player.flower_turns);
  h.Num(r.player.potions.size());
  for (auto potion : r.player.potions) h.Num(int(potion));
  h.Num(r.player.relics.size());
  for (auto relic : r.player.relics) h.Num(int(relic));
  if (r.screen == Screen::Fight) {
    const auto& f = r.fight;
    h.Num(f.rng.state);
    h.List({f.turn,          f.hp,          f.max_hp,      f.energy, f.block,   f.strength,
            f.dexterity,     f.weak,        f.vulnerable,  f.frail,  f.thorns,  f.demon,
            f.ringing,       f.constrict,   f.clay,        f.played, f.tangled, f.smoggy,
            f.skills_played, f.draw_locked, int(f.outcome)});
    h.List({f.sand, f.chains, f.cards_drawn, f.bound_played});
    // Poison lives on the fight, not in a side table, so it must be hashed here
    // or a divergence in poison would replay silently.
    h.List({f.poison, f.venom, f.symbiosis, f.undying, f.pandemic, f.poison_attackers});
    h.Pile(f.hand);
    h.Pile(f.draw);
    h.Pile(f.discard);
    h.Num(f.foes.size());
    for (const auto& e : f.foes) {
      h.Num(e.form);
      h.Text(e.model->id);
      h.List({e.hp,         e.max_hp,        e.block,
              e.cursor,     e.strength,      e.ritual,
              e.weak,       e.vulnerable,    e.frail,
              e.intangible, e.slippery,      e.thorns,
              e.artifact,   e.asleep,        e.steam,
              e.plow,       e.vigor,         e.broken,
              e.bursting,   e.fuse,          e.lost_this_turn,
              e.stunned,    e.hit_this_turn, e.death_resolved, e.poison});
    }
  }
  return h.value;
}
string RunHeader(const Run& r) {
  std::ostringstream out;
  // Version 4 adds the class to the header. Version 3 files still replay: they
  // predate the second class, so they are read back as Ironclad.
  out << "CAMPAIGN 4 " << r.seed << " " << int(r.origin) << " " << r.player.ascension << " "
      << int(r.player.character) << " " << Fingerprint(r) << "\n";
  return out.str();
}
bool WriteWinningRun(std::ostream& out, std::uint64_t seed, Region region, int attempts,
                     string& result, int ascension, Character who) {
  int reached = 1;
  for (int strategy = 0; strategy < attempts; ++strategy) {
    auto r = Start(seed, region, ascension, who);
    std::ostringstream log;
    log << RunHeader(r);
    int steps = 0;
    while (r.screen != Screen::Won && r.screen != Screen::Lost && steps < 2600) {
      auto input = Recommend(r, strategy);
      if (!Execute(r, input)) {
        result = "Invalid search action";
        return false;
      }
      log << int(input.type) << " " << input.index << " " << input.target << " " << Fingerprint(r)
          << "\n";
      ++steps;
    }
    reached = std::max(reached, Floor(r));
    if (r.screen == Screen::Won) {
      log << "WIN " << steps << "\n";
      out << log.str();
      result = "WIN  boss=" + r.boss->id + "  hp=" + std::to_string(r.player.hp) + "/" +
               std::to_string(r.player.max_hp) + "  floor=" + std::to_string(Floor(r)) +
               "  steps=" + std::to_string(steps);
      return bool(out);
    }
  }
  result = "No win within strategy budget. Reached floor " + std::to_string(reached);
  return false;
}
static bool ReadLog(std::istream& in, Run& final, string& error, bool checkpoint,
                    vector<Input>* actions) {
  vector<Input> verified;
  string token;
  int version, region, ascension = 0, character = 0;
  std::uint64_t seed, key;
  if (!(in >> token >> version >> seed >> region) || token != "CAMPAIGN" ||
      (version != 2 && version != 3 && version != 4) || region < 0 || region > 1) {
    error = "Invalid replay header";
    return false;
  }
  // Version 3 introduced the ascension field; version 4 added the class and
  // always writes the ascension, including 0. Version 3 only wrote it for
  // ascension runs, so there the field must still be at least 1.
  if (version >= 3 && (!(in >> ascension) || ascension > kMaxAscension ||
                       (version == 3 && ascension < 1))) {
    error = "Invalid replay header";
    return false;
  }
  if (version >= 4 && (!(in >> character) || character < 0 || character >= int(Character::Count))) {
    error = "Invalid replay header";
    return false;
  }
  if (!(in >> key)) {
    error = "Invalid replay header";
    return false;
  }
  Run r = Start(seed, Region(region), ascension, Character(character));
  if (key != Fingerprint(r)) {
    error = "Opening mismatch";
    return false;
  }
  int steps = 0;
  while (in >> token) {
    if (token == (checkpoint ? "SAVE" : "WIN")) {
      int count;
      if (!(in >> count) || count != steps || (!checkpoint && r.screen != Screen::Won) ||
          (in >> token))
        break;
      if (actions) *actions = std::move(verified);
      final = std::move(r);
      return true;
    }
    Input input;
    if (token.size() != 1 || token[0] < '0' || token[0] > '4' ||
        !(in >> input.index >> input.target >> key) || steps >= 2600)
      break;
    input.type = Input::Type(token[0] - '0');
    if (!Execute(r, input) || Fingerprint(r) != key) {
      error = "Action/state mismatch at step " + std::to_string(steps + 1);
      return false;
    }
    if (actions) verified.push_back(input);
    ++steps;
  }
  error = "Invalid or incomplete victory at step " + std::to_string(steps);
  return false;
}
bool Replay(std::istream& in, Run& final, string& error, vector<Input>* actions) {
  return ReadLog(in, final, error, false, actions);
}
bool Restore(std::istream& in, Run& final, string& error) {
  return ReadLog(in, final, error, true, nullptr);
}
}  // namespace act
