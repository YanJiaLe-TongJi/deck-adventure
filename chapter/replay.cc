#include <istream>
#include <ostream>
#include <sstream>

#include "chapter/advisor.h"
#include "chapter/valley.h"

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
  if (r.exploration) {
    const auto& map = *r.exploration;
    h.Text(map.config().id);
    h.Num(map.rules_key());
    h.List({map.current(), map.remaining_ap(), map.overtime_steps(), int(map.phase()),
            map.chase_victory_bonus()});
    for (auto state : map.states()) h.Num(int(state));
    for (bool closed : map.blocked()) h.Num(closed);
    if (!map.plans().empty()) {
      h.Num(map.active_feature());
      for (auto seen : map.visibility()) h.Num(int(seen));
      for (const auto& plan : map.plans()) {
        h.List({int(plan.occupation), int(plan.tier), static_cast<int>(plan.features.size())});
        h.Text(plan.encounter);
        for (const auto& feature : plan.features) {
          h.Text(feature.content);
          h.Num(feature.consumed);
        }
      }
    }
    if (map.battle()) {
      const auto& b = *map.battle();
      h.Text(b.encounter_id);
      h.List({b.encounter_node, b.intercept_node, b.boss.initial_block, b.boss.strength,
              b.global.enemy_strength, b.global.player_vulnerable, b.chase_mode});
    }
  }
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
  // A scenic run deliberately has no encounter or boss. Keep every campaign
  // byte (including the length prefix) exactly as recorded in versions 2-5.
  h.Text(r.boss ? r.boss->id : r.exploration && r.exploration->scenic_roam() ? "@scenic" : "");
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
    h.Pile(f.hand);
    h.Pile(f.draw);
    h.Pile(f.discard);
    h.Num(f.foes.size());
    for (const auto& e : f.foes) {
      if (r.exploration) h.Num(e.chase_mode);
      h.Num(e.form);
      h.Text(e.model->id);
      h.List({e.hp,         e.max_hp,        e.block,
              e.cursor,     e.strength,      e.ritual,
              e.weak,       e.vulnerable,    e.frail,
              e.intangible, e.slippery,      e.thorns,
              e.artifact,   e.asleep,        e.steam,
              e.plow,       e.vigor,         e.broken,
              e.bursting,   e.fuse,          e.lost_this_turn,
              e.stunned,    e.hit_this_turn, e.death_resolved});
    }
  }
  return h.value;
}
string RunHeader(const Run& r) {
  std::ostringstream out;
  if (r.exploration) {
    const auto& map = *r.exploration;
    if (map.scenic_roam() || map.shared_config() == exploration::TownV5ChapterMap() ||
        map.config().id == exploration::SecondChapterMap()->id ||
        (map.config().id == exploration::ThirdChapterMap()->id &&
         !map.config().legacy_portal_blockades)) {
      out << "CAMPAIGN 6 " << r.seed << ' ' << int(r.origin) << ' ' << r.player.ascension << ' '
          << map.config().id << (map.scenic_roam() ? " scenic " : " campaign ") << "ironclad 1 "
          << map.rules_key() << ' ' << Fingerprint(r) << '\n';
      return out.str();
    }
  }
  out << (r.exploration && !r.exploration->plans().empty() ? "CAMPAIGN 5 "
          : r.exploration                                  ? "CAMPAIGN 4 "
          : r.player.ascension                             ? "CAMPAIGN 3 "
                                                           : "CAMPAIGN 2 ")
      << r.seed << " " << int(r.origin) << " ";
  if (r.exploration || r.player.ascension) out << r.player.ascension << " ";
  out << Fingerprint(r) << "\n";
  return out.str();
}
static bool WriteWinning(std::ostream& out, Run opening, int attempts, string& result) {
  int reached = 1;
  for (int strategy = 0; strategy < attempts; ++strategy) {
    auto r = opening;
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
bool WriteWinningRun(std::ostream& out, std::uint64_t seed, Region region, int attempts,
                     string& result, int ascension, bool valley) {
  return WriteWinning(out, valley ? StartValley(seed, ascension) : Start(seed, region, ascension),
                      attempts, result);
}
bool WriteWinningTownRun(std::ostream& out, std::uint64_t seed, int attempts, string& result,
                         int ascension) {
  return WriteWinning(out, StartTown(seed, ascension), attempts, result);
}
static bool ReadLog(std::istream& in, Run& final, string& error, bool checkpoint,
                    vector<Input>* actions) {
  vector<Input> verified;
  string token;
  int version, region, ascension = 0;
  std::uint64_t seed, key;
  if (!(in >> token >> version >> seed >> region) || token != "CAMPAIGN" ||
      (version < 2 || version > 6) || (version >= 4 && region != int(Region::Grove)) ||
      (version >= 3 &&
       (!(in >> ascension) || ascension < (version == 3 ? 1 : 0) || ascension > kMaxAscension)) ||
      region < 0 || region > 1) {
    error = "Invalid replay header";
    return false;
  }
  Run r;
  if (version == 6) {
    string id, mode, hero;
    int revision;
    std::uint64_t rules;
    if (!(in >> id >> mode >> hero >> revision >> rules >> key) || hero != "ironclad" ||
        revision != 1 || (mode != "scenic" && mode != "campaign")) {
      error = "Invalid map, mode or content version";
      return false;
    }
    std::shared_ptr<const exploration::ChapterMapConfig> map;
    for (const auto& candidate :
         {exploration::FirstChapterMap(), PreviousStreetMap(), exploration::LegacyFirstChapterMap(),
          exploration::TownChapterMap(), exploration::TownV5ChapterMap(), exploration::SecondChapterMap(),
          exploration::ThirdChapterMap(), exploration::FixedCanyonChapterMap(),
          exploration::FixedForgeChapterMap(), exploration::PreviousCanyonChapterMap(),
          exploration::PreviousForgeChapterMap(), exploration::LegacyForgeChapterMap()}) {
      if (candidate->id != id) continue;
      map = candidate;
      // Art revisions share a stable campaign ID. The recorded key selects the graph.
      if (exploration::ExplorationEngine(candidate, seed).rules_key() == rules) break;
    }
    if (!map) {
      error = "Unknown campaign map: " + id;
      return false;
    }
    r = StartValley(seed, ascension, map,
                    mode == "scenic" ? exploration::TravelMode::kScenicRoam
                                     : exploration::TravelMode::kCampaign);
    if (rules != r.exploration->rules_key()) {
      error = "Map rules mismatch";
      return false;
    }
  } else {
    if (!(in >> key)) {
      error = "Invalid replay header";
      return false;
    }
    r = version == 5   ? StartTown(seed, ascension)
        : version == 4 ? StartValley(seed, ascension)
                       : Start(seed, Region(region), ascension);
    // v4 implicitly identified the authored graph by its opening fingerprint.
    // Keep the historical priority, even if the process overrides its default map.
    if (version == 4 && key != Fingerprint(r)) {
      for (const auto& candidate :
           {PreviousStreetMap(), exploration::LegacyFirstChapterMap(),
            exploration::FirstChapterMap(), exploration::PreviousCanyonChapterMap(),
            exploration::SecondChapterMap()}) {
        r = StartValley(seed, ascension, candidate);
        if (key == Fingerprint(r)) break;
      }
      if (key != Fingerprint(r)) {
        auto legacy =
            std::make_shared<exploration::ChapterMapConfig>(*exploration::LegacyForgeChapterMap());
        legacy->legacy_portal_blockades = true;
        r = StartValley(seed, ascension, std::move(legacy));
      }
    }
  }
  if (key != Fingerprint(r)) {
    error = "Opening mismatch";
    return false;
  }
  std::uint64_t steps = 0;
  while (in >> token) {
    if (token == (checkpoint ? "SAVE" : "WIN")) {
      std::uint64_t count;
      if (!(in >> count) || count != steps || (!checkpoint && r.screen != Screen::Won) ||
          (in >> token) || in.bad())
        break;
      if (actions) *actions = std::move(verified);
      final = std::move(r);
      return true;
    }
    Input input;
    if (token.size() != 1 || token[0] < '0' || token[0] > (version == 5 || (version == 6 && InTown(r)) ? '5' : '4') ||
        !(in >> input.index >> input.target >> key))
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
