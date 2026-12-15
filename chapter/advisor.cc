#include "chapter/advisor.h"

#include <cmath>
#include <limits>

#include "chapter/valley.h"

namespace act {
namespace {
// Score only visible resources and telegraphed intents. Each candidate itself
// is a normal action on a copy of the very same fight used by the client.
double Value(const Fight& f) {
  if (f.outcome == Outcome::Lost) return -1e6;
  if (f.outcome == Outcome::Won) return 1e6 + f.hp * 5;
  int incoming = f.constrict, alive = 0, max_hp = 0;
  double value = 0;
  const bool kin = f.foes.front().model->id == "KIN_PRIEST";
  for (const auto& e : f.foes) {
    if (!e.Alive()) continue;
    ++alive;
    max_hp = std::max(max_hp, e.hp);
    const double target_value = kin && &e != &f.foes.front() ? 0.47 : 1.0;
    value -= target_value * (e.hp + 0.35 * e.block + 8);
    value -= e.slippery * 1.5;
    value += target_value * (std::min(3, e.vulnerable) * 2.4 + std::min(2, e.weak) * 2.0);
    incoming += Threat(f, e);
    if (Threat(f, e) > 0) value += f.thorns * 0.8;
  }
  const int loss = std::max(0, incoming - f.block);
  if (loss >= f.hp) value -= 700;
  double hp_weight = f.hp < 24 ? 3.2 : 2.15;
  value += f.hp * hp_weight;  // Loss is scored below against the same opening health.
  // Continuous HP utility around the low-health boundary.
  if (f.hp >= 24) value += 24 * (3.2 - 2.15);
  value -= loss * (max_hp <= 16 && alive == 1 ? 1.25 : hp_weight);
  value += (f.strength * 3.5 + f.demon * 7.5) * std::min(4.0, 0.6 + max_hp / 33.0);
  if (f.sand > 0) value -= f.sand == 1 ? 250 : f.sand == 2 ? 60 : 0;
  value += f.hand.size() * 0.09 + f.energy * 0.04;
  return value;
}
struct Candidate {
  Fight f;
  Action first;
  double score;
};
int CardValue(Card c) {
  switch (c) {
    case Card::Impervious:
      return 91;
    case Card::FiendFire:
      return 79;
    case Card::Offering:
      return 88;
    case Card::Strategy:
    case Card::Scrawl:
      return 82;
    case Card::Inflame:
      return 91;
    case Card::DemonForm:
      return 85;
    case Card::Pommel:
      return 83;
    case Card::Shrug:
      return 84;
    case Card::IronWave:
      return 81;
    case Card::Barrier:
      return 87;
    case Card::Whirlwind:
      return 86;
    case Card::Anger:
      return 79;
    case Card::Twin:
      return 79;
    case Card::Thunderclap:
      return 77;
    case Card::Uppercut:
      return 75;
    case Card::Bludgeon:
      return 78;
    case Card::Breakthrough:
      return 74;
    case Card::BloodWall:
      return 68;
    case Card::Trance:
      return 80;
    case Card::Bloodletting:
      return 59;
    case Card::Bash:
      return 72;
    case Card::Strike:
      return 34;
    case Card::Defend:
      return 38;
    default:
      return -10;
  }
}
int Copies(const Player& p, Card c) {
  return static_cast<int>(
      std::count_if(p.deck.begin(), p.deck.end(), [c](Copy d) { return d.kind == c; }));
}
int DraftValue(const Player& p, Card c) {
  int n = Copies(p, c);
  int penalty = c == Card::DemonForm || c == Card::Inflame ? 32 : 14;
  return CardValue(c) - n * penalty;
}
double RoomValue(const Run& r, Room room, int strategy) {
  const double health = double(r.player.hp) / r.player.max_hp;
  switch (room) {
    case Room::Treasure:
      return 10;
    case Room::Shop:
      return r.player.gold >= 95 ? 8 : 1;
    case Room::Rest:
      return health < 0.76 ? 12 : 6;
    case Room::Elite:
      return health > 0.78 && strategy % 3 == 1 ? 11 : 1;
    case Room::Unknown:
      return strategy % 3 == 2 ? 5 : 8;
    case Room::Battle:
      return r.battles < 3 ? 7 : 4;
    default:
      return 0;
  }
}
double RouteValue(const Run& r, int row, int col, int depth, int strategy) {
  if (row >= Rows(r.region)) return 0;
  const auto& node = r.map[row][col];
  double future = 0;
  if (depth > 0)
    for (int x : node.next)
      future = std::max(future, RouteValue(r, row + 1, x, depth - 1, strategy));
  return RoomValue(r, node.room, strategy) + 0.56 * future;
}
}  // namespace

Action Suggest(const Fight& f) {
  const Action end{Action::End};
  Action best = end;
  double top = Value(f);
  vector<Candidate> layer{{f, end, top}};
  for (int depth = 0; depth < 7 && !layer.empty(); ++depth) {
    vector<Candidate> next;
    for (const auto& n : layer) {
      if (n.f.outcome != Outcome::Active) continue;
      vector<Copy> seen;
      for (int i = 0; i < int(n.f.hand.size()); ++i) {
        const auto card = n.f.hand[i];
        bool accepted = false;
        const bool targeted = Def(card.kind).aim == Aim::Enemy;
        for (int j = 0; j < (targeted ? int(n.f.foes.size()) : 1); ++j) {
          Action a{Action::Play, i, targeted ? j : -1};
          if (!Legal(n.f, a)) continue;
          if (!accepted) {
            // Only equivalent playable copies share a branch. A bound or
            // differently priced copy must not suppress a later legal play.
            if (std::any_of(seen.begin(), seen.end(), [&](const Copy& prior) {
                  return prior.kind == card.kind && prior.plus == card.plus &&
                         prior.bound == card.bound && prior.extra_cost == card.extra_cost &&
                         prior.combat_cost == card.combat_cost && prior.turn_cost == card.turn_cost;
                }))
              break;
            seen.push_back(card);
            accepted = true;
          }
          Fight copy = n.f;
          Apply(copy, a);
          const double score = Value(copy);
          Action first = depth == 0 ? a : n.first;
          if (score > top + 0.00001) {
            top = score;
            best = first;
          }
          if (copy.outcome == Outcome::Active) next.push_back({std::move(copy), first, score});
        }
      }
    }
    // Stable ties preserve hand/target order in both the client and replay CLI.
    std::stable_sort(next.begin(), next.end(),
                     [](const auto& a, const auto& b) { return a.score > b.score; });
    if (next.size() > 10) next.resize(10);
    layer = std::move(next);
  }
  return best;
}
bool Execute(Run& r, Input in, vector<int>* enemy_damage) {
  switch (in.type) {
    case Input::AtDestination:
    case Input::NoRoute:
      return false;
    case Input::Route:
      return Travel(r, in.index);
    case Input::Option:
      return Choose(r, in.index);
    case Input::Cast:
      return CombatAction(r, {Action::Play, in.index, in.target}, enemy_damage);
    case Input::Drink:
      return CombatAction(r, {Action::Drink, in.index, in.target}, enemy_damage);
    case Input::EndTurn:
      return CombatAction(r, {Action::End}, enemy_damage);
    case Input::Interact:
      return Interact(r, in.index);
  }
  return false;
}
Input Recommend(const Run& r, int strategy) {
  if (r.screen == Screen::Fight) {
    const auto& f = r.fight;
    int incoming = 0, target = -1;
    for (int i = 0; i < int(f.foes.size()); ++i)
      if (f.foes[i].Alive()) {
        incoming += Threat(f, f.foes[i]);
        if (!f.foes[i].bursting && (target < 0 || f.foes[i].hp < f.foes[target].hp)) target = i;
      }
    for (int i = 0; i < int(f.potions.size()); ++i) {
      auto p = f.potions[i];
      bool boss = r.encounter->rank == Rank::Boss;
      if (p == Potion::Strength && (boss || r.encounter->rank == Rank::Elite))
        return {Input::Drink, i};
      if (p == Potion::Block && incoming - f.block >= 12 && f.energy <= 1) return {Input::Drink, i};
      if (p == Potion::Fire && target >= 0 && (boss || (incoming >= 10 && f.foes[target].hp <= 20)))
        return {Input::Drink, i, target};
      if (p == Potion::Explosive && (boss || (incoming >= 14 && f.foes.size() >= 2)))
        return {Input::Drink, i};
      if (p == Potion::Energy && f.energy == 0 && f.hand.size() > 1 && incoming >= 8)
        return {Input::Drink, i};
      if (p == Potion::Swift && f.energy > 0 && f.hand.size() <= 1 && !f.draw_locked)
        return {Input::Drink, i};
    }
    auto a = Suggest(r.fight);
    return {a.kind == Action::Play ? Input::Cast : Input::EndTurn, a.index, a.target};
  }
  if (r.screen == Screen::Map) {
    if (InValley(r)) {
      const auto& map = *r.exploration;
      const auto path = map.ShortestPath(map.current(), map.config().boss);
      if (path.empty()) return {Input::NoRoute, -1};
      if (path.size() == 1) return {Input::AtDestination, map.current()};
      const auto legal = map.GetLegalMoves();
      const auto usable = [&](const vector<int>& route) {
        return route.size() >= 2 && std::find(legal.begin(), legal.end(), route[1]) != legal.end();
      };
      if (InTown(r)) {
        const auto& plan = map.plans()[map.current()];
        if (plan.Guarded()) return {Input::Interact, -1};
        for (size_t i = 0; i < plan.features.size(); ++i)
          if (!plan.features[i].consumed) return {Input::Interact, static_cast<int>(i)};
        if (!usable(path)) return {Input::NoRoute, -1};
        // Use spare AP to establish a deck before Northgate. Never detour onto
        // a visited district, and reserve a complete open route to the boss.
        const int style = strategy % 4;
        double best = -1e9;
        int next = path[1];
        for (int to : legal) {
          const auto rest = map.ShortestPath(to, map.config().boss);
          if (rest.empty()) continue;
          const bool progress = rest.size() < path.size();
          const bool fresh = map.visibility()[to] != exploration::VisibilityState::kVisited;
          const bool detour = style && fresh && to != map.config().boss &&
                              static_cast<int>(rest.size()) <= map.remaining_ap();
          if (!progress && !detour) continue;
          const auto& ahead = map.plans()[to];
          double score = -7 * static_cast<double>(rest.size()) + (strategy % 2 ? to : -to) * .01;
          if (ahead.Guarded()) {
            const bool elite = ahead.tier == exploration::EncounterTier::kTierElite;
            score += !style || r.player.hp < 31 ? (elite ? -10 : -5)
                     : fresh ? (elite ? (style == 3 && r.player.hp >= 48 ? 11 : -4)
                                     : style == 2 ? 14 : 8) : 0;
          }
          if (style && fresh) {
            for (const auto& slot : ahead.features) {
              if (slot.consumed) continue;
              double utility = 2;
              for (const auto& choice : ValleyEvent(slot.content).choices)
                for (const auto& effect : choice.changes) {
                  if (effect.type == Effect::Hp && effect.n > 0 && r.player.hp < 58)
                    utility = std::max(utility, r.player.hp < 32 ? 22. : 10.);
                  if (effect.type == Effect::Upgrade || effect.type == Effect::Relic ||
                      effect.type == Effect::Draft)
                    utility = std::max(utility, style == 1 ? 14. : 7.);
                }
              score += utility;
            }
          }
          if (strategy >= 4 && fresh) {
            Random mix{r.seed ^ (std::uint64_t(strategy) << 39) ^
                       (std::uint64_t(r.path.size()) << 25) ^ std::uint64_t(to)};
            score += mix.Below(style ? 14 : 4);
          }
          if (score > best) {
            best = score;
            next = to;
          }
        }
        return {Input::Route, next};
      }
      if (!usable(path)) return {Input::NoRoute, -1};
      // Alternate strategies can develop the deck at an unvisited landmark, as long
      // as the remaining AP still covers both that detour and the trip to the plaza.
      if (strategy % 4 && map.remaining_ap() > static_cast<int>(path.size()) - 1) {
        double best = 0;
        int first = path[1];
        for (int i = 0; i < static_cast<int>(map.states().size()); ++i) {
          if (map.blocked_nodes()[i] || map.states()[i] != exploration::NodeState::kUnvisited)
            continue;
          const auto there = map.ShortestPath(map.current(), i);
          if (!usable(there) ||
              std::find(there.begin(), there.end(), map.config().boss) != there.end())
            continue;
          const auto home = map.ShortestPath(i, map.config().boss);
          if (home.empty() || static_cast<int>(there.size() + home.size()) - 2 > map.remaining_ap())
            continue;
          using Kind = exploration::NodeKind;
          auto type = map.config().nodes[i].kind;
          double utility = type == Kind::kEvent   ? (strategy % 4 == 1 ? 8 : 4)
                           : type == Kind::kElite ? (r.player.hp > 40 && strategy % 4 == 2 ? 10 : 2)
                                                  : 5;
          double score = (utility + ((i + strategy) % 5) * .23) / (there.size() - 1);
          if (score > best) {
            best = score;
            first = there[1];
          }
        }
        return {Input::Route, first};
      }
      return {Input::Route, path[1]};
    }
    int pick = 0;
    double best = -1;
    for (int x : Reachable(r)) {
      double s = RouteValue(r, r.row + 1, x, 4, strategy) + (strategy % 2 ? x : 6 - x) * 0.01;
      if (strategy >= 4) {
        // Explore alternate legal branches when the first route falls short.
        Random mix{r.seed ^ (std::uint64_t(strategy) << 40) ^ (std::uint64_t(Floor(r)) << 24) ^
                   std::uint64_t(x)};
        s += mix.Below(24);
      }
      if (s > best) {
        best = s;
        pick = x;
      }
    }
    return {Input::Route, pick};
  }
  auto list = Choices(r);
  int pick = 0;
  double best = -1e9;
  for (int i = 0; i < int(list.size()); ++i) {
    if (!Enabled(r, i)) continue;
    const auto& c = list[i];
    double score = 0;
    if (r.screen == Screen::Neow) score = i == (strategy % 4 == 3 ? 0 : 1) ? 10 : 0;
    if (r.screen == Screen::SelectCard) {
      auto card = r.player.deck[i];
      score = CardValue(card.kind);
      if (r.selection != Effect::Upgrade) score = -score;
    }
    if (r.screen == Screen::Rest)
      score = i == 0 ? (r.player.hp < r.player.max_hp * 0.74 ? 100 : -1) : 50;
    if (r.screen == Screen::Reward || r.screen == Screen::Shop) {
      if (i < int(r.offer.size()))
        score = DraftValue(r.player, r.offer[i]) - (r.screen == Screen::Shop ? 25 : 0);
      else if (r.screen == Screen::Reward)
        score = r.player.deck.size() > 16 ? 71 : 51;
      else if (i >= 7 && i <= 9)
        score = 58;
      else if (i == 13)
        score = r.player.gold > 125 ? 52 : 24;
      else
        score = 45;
    }
    if (r.screen == Screen::Treasure) score = i == 0 ? 1 : 0;
    if (r.screen == Screen::Event) {
      for (auto change : c.changes) switch (change.type) {
          case Effect::Hp:
            score += (change.n < 0 ? 2 : 1) * std::min(change.n, r.player.max_hp - r.player.hp);
            break;
          case Effect::MaxHp:
            score += change.n * 2;
            break;
          case Effect::HealFull:
            score += r.player.max_hp - r.player.hp;
            break;
          case Effect::Gold:
            score += change.n * 0.12;
            break;
          case Effect::Relic:
            score += 25;
            break;
          case Effect::Card:
            score += (CardValue(Card(change.n % 100)) - 55) * 0.35;
            break;
          case Effect::Upgrade:
          case Effect::RandomUpgrade:
            score += 12;
            break;
          case Effect::Remove:
          case Effect::Transform:
            score += 11;
            break;
          case Effect::Potion:
            score += 12;
            break;
          case Effect::SellPotion:
            score -= 7;
            break;
          case Effect::Battle:
            score -= 10;
            break;
          case Effect::Draft:
            if (InTown(r)) score += 15;
            break;
          case Effect::Scout:
            score += 5;
            break;
          case Effect::ActionPoints:
            score += 14;
            break;
        }
    }
    if (score > best) {
      best = score;
      pick = i;
    }
  }
  return {Input::Option, pick};
}
}  // namespace act
