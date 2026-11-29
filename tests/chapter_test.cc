#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

#include "chapter/advisor.h"

namespace {
using namespace act;
void Check(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}

void Maps() {
  std::set<string> layouts;
  for (auto region : {Region::Grove, Region::Docks})
    for (int seed = 0; seed < 256; ++seed) {
      auto r = Start(seed, region);
      auto same = Start(seed, region);
      Check(Fingerprint(r) == Fingerprint(same), "Seed drift");
      string layout;
      for (const auto& band : r.map)
        for (const auto& node : band) {
          layout.push_back(node.exists ? char('A' + int(node.room)) : '.');
          for (int next : node.next) layout.push_back(char('0' + next));
        }
      layouts.insert(layout);
      Check(r.player.hp == 80 && r.player.gold == 99 && r.player.deck.size() == 10 &&
                r.player.deck.back().kind == Card::Bash && r.player.Has(Relic::Blood),
            "Ironclad start");
      bool branch = false;
      std::set<Room> rooms;
      for (int row = 0; row < kRows; ++row)
        for (int col = 0; col < kColumns; ++col) {
          const auto& node = r.map[row][col];
          if (!node.exists) continue;
          rooms.insert(node.room);
          if (row == 0) Check(node.room == Room::Battle, "first row");
          if (row == 8) Check(node.room == Room::Treasure, "treasure row");
          if (row == kRows - 1) Check(node.room == Room::Rest, "last camp");
          if (node.next.size() > 1) branch = true;
          if (row != kRows - 1) Check(!node.next.empty(), "isolated node");
          if (row > 0) {
            bool parent = false;
            for (const auto& p : r.map[row - 1])
              if (std::find(p.next.begin(), p.next.end(), col) != p.next.end()) parent = true;
            Check(parent, "unreachable node");
          }
          for (int to : node.next) {
            Check(row < kRows - 1 && std::abs(to - col) <= 1 && r.map[row + 1][to].exists,
                  "bad destination");
            for (int other = col + 1; other < kColumns; ++other)
              for (int end : r.map[row][other].next) Check(end >= to, "crossed paths");
          }
        }
      Check(rooms.size() == 6, "missing room category");
      Check(Choose(r, 1) && Reachable(r).size() >= 2, "opening choices");
      Check(branch || Reachable(r).size() >= 2, "no route choice");
      auto h = Fingerprint(r);
      Check(!Travel(r, -1) && !Travel(r, 9) && Fingerprint(r) == h, "illegal travel mutation");
      int col = Reachable(r).front();
      Check(Travel(r, col) && r.screen == Screen::Fight && Floor(r) == 2, "first battle");
      Check(r.fight.hand.size() == 5 && r.fight.energy == 3 && !Travel(r, col), "room lock");
    }
  Check(layouts.size() == 512, "repeated map layouts");
}

Fight Fixture(const char* encounter) {
  auto p = Start(42, Region::Grove).player;
  for (const auto& e : Encounters())
    if (e.id == encounter) return BeginFight(p, e, 7);
  throw std::runtime_error("fixture missing");
}
void SpecialMoves() {
  auto f = Fixture("CEREMONIAL_BEAST_BOSS");
  Apply(f, {Action::End});
  Check(f.foes[0].plow == 150, "beast plow");
  f.foes[0].hp = 151;
  f.foes[0].strength = 8;
  f.hand = {{Card::Strike}};
  Check(Apply(f, {Action::Play, 0, 0}) && f.foes[0].broken && f.foes[0].strength == 0 &&
            Threat(f, f.foes[0]) == 0,
        "beast stagger at 150 HP");

  f = Fixture("VANTOM_BOSS");
  f.foes[0].block = 10;
  f.hand = {{Card::Strike}, {Card::Twin}};
  Apply(f, {Action::Play, 0, 0});
  Check(f.foes[0].slippery == 8 && f.foes[0].hp == 173, "block protects slippery charges");
  f.foes[0].block = 0;
  Apply(f, {Action::Play, 0, 0});
  Check(f.foes[0].slippery == 6 && f.foes[0].hp == 171, "slippery per strike");

  f = Fixture("WATERFALL_GIANT_BOSS");
  f.foes[0].steam = 18;
  f.foes[0].hp = 1;
  f.hand = {{Card::Strike}};
  Apply(f, {Action::Play, 0, 0});
  Check(f.foes[0].bursting && f.outcome == Outcome::Active && !Threat(f, f.foes[0]), "giant fuse");
  Apply(f, {Action::End});
  Check(Threat(f, f.foes[0]) == 18 && f.hp == 80, "giant warning turn");
  f.hand = {{Card::Defend}};
  Apply(f, {Action::Play, 0, -1});
  Apply(f, {Action::End});
  Check(f.hp == 67 && f.outcome == Outcome::Won, "giant final damage absorbs block");

  f = Fixture("LAGAVULIN_MATRIARCH_BOSS");
  f.hand = {{Card::Strike}, {Card::Bludgeon}};
  f.energy = 4;
  Apply(f, {Action::Play, 0, 0});
  Check(f.foes[0].asleep == 3, "blocked attack keeps sleep");
  Apply(f, {Action::Play, 0, 0});
  Check(!f.foes[0].asleep && Threat(f, f.foes[0]) == 19, "damage wakes matriarch");

  f = Fixture("THE_KIN_BOSS");
  f.foes[0].hp = 1;
  f.hand = {{Card::Strike}};
  Check(f.foes.size() == 3 && !Apply(f, {Action::Play, 0, 4}) && f.energy == 3,
        "target validation");
  Apply(f, {Action::Play, 0, 0});
  Check(f.outcome == Outcome::Won, "followers retreat");

  f = Fixture("PHROG_PARASITE_ELITE");
  f.foes[0].hp = 1;
  f.hand = {{Card::Strike}};
  Apply(f, {Action::Play, 0, 0});
  Check(f.foes.size() == 4 && f.outcome == Outcome::Active && f.foes[0].model->id == "WRIGGLER",
        "parasite hatches");
  f = Fixture("SKULKING_COLONY_ELITE");
  f.hand = {{Card::Bludgeon}};
  int old_hp = f.foes[0].hp;
  Apply(f, {Action::Play, 0, 0});
  Check(old_hp - f.foes[0].hp == 20, "hard shell caps total HP loss per turn");

  f = Fixture("SOUL_FYSH_BOSS");
  f.foes[0].cursor = 3;
  Apply(f, {Action::End});
  Check(f.foes[0].intangible == 2, "fish fades");
  auto hp = f.foes[0].hp;
  f.hand = {{Card::Bludgeon}};
  Apply(f, {Action::Play, 0, 0});
  Check(f.foes[0].hp == hp - 1, "intangibility caps damage");

  f = Fixture("TOADPOLES_WEAK");
  f.potions = {Potion::Fire, Potion::Block};
  Check(!Apply(f, {Action::Drink, 0, 9}) && f.potions.size() == 2, "potion target");
  auto first = f.foes[0].hp;
  Apply(f, {Action::Drink, 0, 1});
  Apply(f, {Action::Drink, 0, -1});
  Check(f.potions.empty() && f.foes[0].hp == first && f.block == 12 && f.energy == 3,
        "targeted potion");
  f.hp = 1;
  f.block = 0;
  f.foes[0].cursor = 1;
  Apply(f, {Action::End});
  Check(f.outcome == Outcome::Lost && !Apply(f, {Action::End}), "death is terminal");
}
void RoomsAndDeck() {
  auto r = Start(42, Region::Docks);
  Check(Encounters().size() == 42 && Events().size() == 32 && Bestiary().size() == 51, "catalog");
  for (const auto& e : Encounters()) {
    auto f = BeginFight(r.player, e, 137);
    Check(!f.foes.empty() && f.hand.size() == 5, "all encounters load");
    for (const auto& foe : f.foes)
      Check(foe.hp > 0 && !IntentText(f, foe).empty(), "missing foe intent");
  }
  for (const auto& e : Events()) {
    auto base = r;
    base.screen = Screen::Event;
    base.event = &e;
    base.player.gold = 400;
    base.player.potions = {Potion::Block};
    for (int i = 0; i < int(Choices(base).size()); ++i) {
      auto branch = base;
      Check(Enabled(branch, i) && Choose(branch, i), "event option executes");
      if (branch.screen == Screen::SelectCard) Check(Choose(branch, 0), "event selection");
      Check(branch.screen == Screen::Map || branch.screen == Screen::Fight,
            "event did not resolve");
    }
  }
  r.screen = Screen::Rest;
  r.player.hp = 23;
  Check(Choose(r, 0) && r.player.hp == 47, "camp heals 30 percent");
  r.screen = Screen::Rest;
  Check(Choose(r, 1) && r.screen == Screen::SelectCard && Choose(r, 9) && r.player.deck[9].plus,
        "smith target");
  r.screen = Screen::Shop;
  r.player.gold = 500;
  r.offer = {Card::Pommel, Card::Anger, Card::Shrug};
  r.prize = Relic::Anchor;
  int count = int(r.player.deck.size());
  Check(Choose(r, 0) && r.player.deck.size() == count + 1 && r.player.gold == 451, "shop purchase");
  Check(!Choose(r, 0) && Choose(r, 3) && r.player.Has(Relic::Anchor), "relic inventory");
  Check(Choose(r, 4) && Choose(r, 0) && !Enabled(r, 4) && r.screen == Screen::Shop,
        "shop removal once");
  Check(Choose(r, 5) && !Enabled(r, 5) && Choose(r, 6) && r.screen == Screen::Map,
        "potion purchase and leave");
  r.screen = Screen::Shop;
  r.player.gold = 0;
  auto old = Fingerprint(r);
  Check(!Choose(r, 1) && Fingerprint(r) == old, "shop cost atomic");
  r.screen = Screen::Treasure;
  r.prize = Relic::Strawberry;
  Check(Choose(r, 0) && r.player.max_hp == 87 && !Choose(r, 0), "treasure paid once");

  auto old_deck = r.player.deck.size();
  r.screen = Screen::Fight;
  r.encounter = r.boss;
  for (const auto& e : Encounters())
    if (e.rank == Rank::Weak) {
      r.encounter = &e;
      break;
    }
  r.fight = BeginFight(r.player, *r.encounter, 43);
  for (auto& foe : r.fight.foes) foe.hp = 1;
  int before = r.fight.hp;
  r.fight.hand = {{Card::Thunderclap}};
  Check(CombatAction(r, {Action::Play, 0, -1}) && r.screen == Screen::Reward,
        "reward after combat");
  Check(r.player.hp == std::min(before + 6, r.player.max_hp) && r.offer.size() == 3,
        "blood and three choices");
  Check(r.offer[0] != r.offer[1] && r.offer[0] != r.offer[2] && r.offer[1] != r.offer[2],
        "distinct draft");
  Check(Choose(r, 3) && r.player.deck.size() == old_deck, "skip draft");

  r.player.relics.push_back(Relic::HappyFlower);
  r.player.flower_turns = 2;
  auto flower = BeginFight(r.player, *r.boss, 2);
  Check(flower.energy == 4 && flower.flower_turns == 0, "flower persists across rooms");
}
void Victories() {
  const std::pair<Region, int> chosen[]{{Region::Grove, 42}, {Region::Grove, 1},
                                        {Region::Grove, 2},  {Region::Docks, 42},
                                        {Region::Docks, 5},  {Region::Docks, 6}};
  std::set<string> bosses;
  for (auto [region, seed] : chosen) {
    std::ostringstream log;
    string result;
    Check(WriteWinningRun(log, seed, region, 8, result), "missing seeded victory");
    std::istringstream in(log.str());
    Run final;
    Check(Replay(in, final, result) && final.screen == Screen::Won && Floor(final) == 17 &&
              final.path.size() == 16,
          "winning replay");
    bosses.insert(final.boss->id);
    std::string changed = log.str();
    auto step = changed.find('\n') + 1;
    auto last_digit = changed.find('\n', step) - 1;
    changed[last_digit] = changed[last_digit] == '7' ? '8' : '7';
    std::istringstream corrupt(changed);
    Check(!Replay(corrupt, final, result), "tampered step accepted");
    std::istringstream short_file(log.str().substr(0, log.str().rfind("WIN")));
    Check(!Replay(short_file, final, result), "unterminated replay accepted");
  }
  Check(bosses.size() == 6, "boss coverage");
}
}  // namespace
int main() {
  try {
    Maps();
    SpecialMoves();
    RoomsAndDeck();
    Victories();
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
  std::cout << "PASS: 512 maps, all 42 encounters and 32 events, combat and room rules, six boss "
               "victories and replay checks\n";
}
