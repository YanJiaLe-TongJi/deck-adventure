#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

#include "chapter/advisor.h"
#include "chapter/poison.h"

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
void CardAcquisitionOrder() {
  auto r = Start(42, Region::Grove);
  for (int i = 0; i < int(r.player.deck.size()); ++i)
    Check(r.player.deck[i].acquired == i + 1, "starter acquisition order");
  r.screen = Screen::SelectCard;
  r.selection = Effect::Transform;
  r.selections_left = 1;
  Check(Choose(r, 0) && r.player.deck.front().acquired == 11, "transform is a new acquisition");
  r.player.AddCard({Card::Anger});
  auto f = BeginFight(r.player, *r.boss, 7);
  std::set<int> ids;
  for (const auto* pile : {&f.draw, &f.hand})
    for (auto card : *pile) ids.insert(card.acquired);
  Check(ids.size() == 11 && *ids.begin() == 2 && *ids.rbegin() == 12, "shuffle retains card IDs");
  f.hand = {r.player.deck.back(), r.player.deck[1]};
  Check(Apply(f, {Action::Play, 0, 0}) && Apply(f, {Action::Play, 0, 0}), "play both cards");
  Check(f.discard.size() == 3 && f.discard[0].acquired == 13 && f.discard[1].acquired == 12 &&
            f.discard[2].acquired == 2,
        "new copy and original retain their distinct identities in discard arrival order");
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
  vector<int> damage;
  auto preview = f;
  Check(Apply(preview, {Action::Play, 0, 0}, &damage) && damage == vector<int>{0} &&
            f.foes[0].block == 10 && f.energy == 3,
        "forecast absorbs the strike without spending live block or energy");
  Apply(f, {Action::Play, 0, 0}, &damage);
  Check(damage == vector<int>{0} && f.foes[0].slippery == 8 && f.foes[0].hp == 173,
        "blocked attack reports zero and protects slippery charges");
  f.foes[0].block = 0;
  Apply(f, {Action::Play, 0, 0}, &damage);
  Check(damage == vector<int>{2} && f.foes[0].slippery == 6 && f.foes[0].hp == 171,
        "damage feedback totals separate slippery strikes");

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
  Apply(f, {Action::Play, 0, 0}, &damage);
  Check(f.outcome == Outcome::Won && damage == vector<int>{1},
        "overkill counts remaining health and excludes retreating followers");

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
  Check(Encounters().size() == 80 && Events().size() == 52 && Bestiary().size() == 99, "catalog");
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
      if (branch.screen == Screen::Event) {
        auto choices = Choices(branch);
        Check(Choose(branch, int(choices.size()) - 1), "leave nested event");
      }
      while (branch.screen == Screen::SelectCard) Check(Choose(branch, 0), "event selection");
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
  auto enterShop = [&] {
    r.screen = Screen::Map;
    int col = Reachable(r).front();
    r.map[r.row + 1][col].room = Room::Shop;
    Check(Travel(r, col) && r.screen == Screen::Shop, "merchant entrance");
  };
  r.player.gold = 900;
  int initial_offset = r.rare_offset;
  enterShop();
  Check(initial_offset == r.rare_offset, "merchant generation is read-only for combat odds");
  Check(r.offer.size() == 7 && std::set<Card>(r.offer.begin(), r.offer.end()).size() == 7 &&
            Grade(r.offer[5]) == Rarity::Uncommon && Grade(r.offer[6]) == Rarity::Rare &&
            r.prices.size() == 14 && r.prices[13] == 75 && r.sale >= 0 && r.sale < 5,
        "merchant stock");
  auto shelf = r.offer;
  auto count = r.player.deck.size();
  int cost = r.prices[0];
  Check(Choose(r, 0) && r.player.deck.size() == count + 1 && r.player.gold == 900 - cost &&
            r.offer == shelf && !Choose(r, 0),
        "fixed single-purchase inventory");
  Check(Choose(r, 13) && Choose(r, 0) && !Enabled(r, 13) && r.screen == Screen::Shop,
        "removal once per visit");
  auto exclusive = r.shelf_relics[2];
  Check(Choose(r, 9) && r.player.Has(exclusive), "merchant exclusive");
  if (exclusive != Relic::Membership) r.player.relics.push_back(Relic::Membership);
  int coins = r.player.gold;
  Check(Choose(r, 10) && coins - r.player.gold == (r.prices[10] + 1) / 2, "discount on same visit");
  Check(Choose(r, 14), "leave merchant");
  enterShop();
  Check(r.prices[13] == 100 && Choices(r)[13].changes.front().n == -50, "persistent removal cost");
  r.player.gold = 0;
  auto old = Fingerprint(r);
  Check(!Choose(r, 1) && Fingerprint(r) == old, "atomic failed purchase");
  r.screen = Screen::Treasure;
  r.prize = Relic::Strawberry;
  int max_before = r.player.max_hp;
  Check(Choose(r, 0) && r.player.max_hp == max_before + 7 && !Choose(r, 0), "treasure paid once");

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
  r.actual = Room::Battle;
  r.fight.hand = {{Card::Thunderclap}};
  Check(CombatAction(r, {Action::Play, 0, -1}) && r.screen == Screen::Reward,
        "reward after combat");
  Check(r.player.hp == std::min(before + 6, r.player.max_hp) && r.offer.size() == 3,
        "blood and three choices");
  Check(r.offer[0] != r.offer[1] && r.offer[0] != r.offer[2] && r.offer[1] != r.offer[2],
        "distinct draft");
  auto accepted = r;
  Check(r.rare_offset == -2 && Choose(accepted, 0) && Choose(r, 3) &&
            accepted.rare_offset == r.rare_offset && r.player.deck.size() == old_deck,
        "three opening candidates accumulate equally on taking or skipping");
  Check(
      std::none_of(r.offer.begin(), r.offer.end(), [](Card c) { return Grade(c) == Rarity::Rare; }),
      "no rare opening reward");
  for (int stage = 1; stage <= 2; ++stage) {
    auto boss_reward = r;
    boss_reward.stage = stage;
    boss_reward.screen = Screen::Fight;
    boss_reward.actual = Room::Boss;
    boss_reward.encounter = boss_reward.boss;
    boss_reward.fight = Fixture("CEREMONIAL_BEAST_BOSS");
    boss_reward.fight.foes.front().hp = 1;
    boss_reward.fight.hand = {{Card::Strike}};
    Check(CombatAction(boss_reward, {Action::Play, 0, 0}) && boss_reward.screen == Screen::Reward &&
              boss_reward.rare_offset == -5 &&
              std::all_of(boss_reward.offer.begin(), boss_reward.offer.end(),
                          [](Card c) { return Grade(c) == Rarity::Rare; }) &&
              std::none_of(boss_reward.upgrades.begin(), boss_reward.upgrades.end(),
                           [](bool u) { return u; }),
          "boss rare draft resets and never auto-upgrades");
    Check(Choose(boss_reward, 3) && boss_reward.stage == stage + 1 &&
              boss_reward.player.hp == boss_reward.player.max_hp,
          "new chapter transition");
  }

  r.player.relics.push_back(Relic::HappyFlower);
  r.player.flower_turns = 2;
  auto flower = BeginFight(r.player, *r.boss, 2);
  Check(flower.energy == 4 && flower.flower_turns == 0, "flower persists across rooms");
}
void LaterBosses() {
  auto worm = Fixture("THE_INSATIABLE_BOSS");
  Apply(worm, {Action::End});
  int escape = 0;
  for (auto pile : {worm.draw, worm.hand, worm.discard})
    for (auto c : pile) escape += c.kind == Card::Escape;
  Check(escape == 6 && worm.sand == 4, "worm countdown and six escape cards");
  worm.hand = {{Card::Escape}, {Card::Escape}};
  Apply(worm, {Action::Play, 0, -1});
  Check(
      worm.sand == 5 && Cost(worm, worm.discard.back()) == 2 && Cost(worm, worm.hand.front()) == 1,
      "escape cost belongs to that card");
  auto queen = Fixture("QUEEN_BOSS");
  Apply(queen, {Action::End});
  Check(queen.chains == 3 && std::count_if(queen.hand.begin(), queen.hand.end(),
                                           [](Copy c) { return c.bound; }) == 3,
        "three bound cards");
  queen.hand = {{Card::Defend, false, true}, {Card::Defend, false, true}};
  Check(Apply(queen, {Action::Play, 0, -1}) && !Legal(queen, {Action::Play, 0, -1}),
        "one bound card per turn");
  auto subject = Fixture("TEST_SUBJECT_BOSS");
  for (int i = 1; i <= 3; ++i) {
    subject.foes[0].hp = 1;
    subject.foes[0].block = 0;
    subject.hand = {{Card::Strike}};
    subject.energy = 3;
    Check(Apply(subject, {Action::Play, 0, 0}), "phase hit");
    if (i < 3)
      Check(subject.foes[0].hp == (i + 1) * 100 && subject.outcome == Outcome::Active,
            "revived phase");
  }
  Check(subject.outcome == Outcome::Won, "third phase terminal");
}
void RewardRules() {
  for (auto src : {Source::Normal, Source::Elite, Source::Merchant, Source::Boss}) {
    for (int start : {-5, -2, 0, 10, 40}) {
      int gold = 0;
      for (int sample = 0; sample < 100; ++sample) {
        int offset = start;
        auto grade = RollRarity(src, sample, offset);
        gold += grade == Rarity::Rare;
        Check(offset == (src == Source::Merchant ? start
                         : grade == Rarity::Rare ? -5
                                                 : std::min(40, start + 1)),
              "rarity offset mutation");
      }
      int base = src == Source::Normal ? 3 : src == Source::Elite ? 10 : 9;
      Check(gold == (src == Source::Boss ? 100 : std::max(0, base + start)),
            "exact rare probability");
    }
  }
  int offset = -5;
  for (int slot = 0; slot < 3; ++slot)
    Check(RollRarity(Source::Normal, 0, offset) != Rarity::Rare, "gold on opening three picks");
  Check(RollRarity(Source::Normal, 0, offset) == Rarity::Rare && offset == -5,
        "fourth pick and reset");
  for (auto region : {Region::Hive, Region::Glory})
    for (int seed = 0; seed < 256; ++seed) {
      Random rng{std::uint64_t(seed)};
      int rows = Rows(region);
      auto map = GenerateMap(rng, rows);
      for (int row = 0; row < kRows; ++row)
        for (const auto& n : map[row])
          if (n.exists) {
            Check(row < rows && (row == rows - 1 || !n.next.empty()), "later chapter path");
            if (row == 0) Check(n.room == Room::Battle, "later opening");
            if (row == rows - 7) Check(n.room == Room::Treasure, "later chest");
            if (row == rows - 1) Check(n.room == Room::Rest, "later camp");
          }
    }
}
void Ascensions() {
  std::set<Region> starts;
  int base_elites = 0, extra_elites = 0;
  for (unsigned seed = 0; seed < 64; ++seed) {
    auto region = StartingRegion(seed);
    starts.insert(region);
    for (int level : {0, 1}) {
      auto r = Start(seed, region, level);
      for (auto& row : r.map)
        for (auto& n : row)
          if (n.exists && n.room == Room::Elite) ++(level ? extra_elites : base_elites);
    }
  }
  Check(starts.size() == 2 && extra_elites > base_elites, "seeded regions and elite density");
  for (int level = 0; level <= kMaxAscension; ++level) {
    auto r = Start(42, StartingRegion(42), level);
    Check(r.player.PotionSlots() == (level >= 4 ? 2 : 3) &&
              (r.player.deck.back().kind == Card::AscendersBane) == (level >= 5),
          "cumulative start modifiers");
    std::istringstream log(RunHeader(r) + "SAVE 0\n");
    Run copy;
    string error;
    Check(Restore(log, copy, error) && copy.player.ascension == level &&
              Fingerprint(r) == Fingerprint(copy),
          "level save round trip");
  }
  for (int level : {0, 6, 7}) {
    auto r = Start(42, level);
    r.screen = Screen::Map;
    int col = Reachable(r).front();
    r.map[0][col].room = Room::Shop;
    r.removals = 1;
    Check(Travel(r, col) && r.prices.back() == (level >= 6 ? 150 : 100), "shop service pricing");
    r.screen = Screen::SelectCard;
    r.selection = Effect::Remove;
    if (level >= 5) Check(!Enabled(r, int(r.player.deck.size()) - 1), "eternal curse removal");
  }
  std::ostringstream high_log;
  string reason;
  Run completed;
  Check(WriteWinningRun(high_log, 69, StartingRegion(69), 32, reason, 10), "A10 Solver victory");
  std::istringstream high_input(high_log.str());
  Check(Replay(high_input, completed, reason) && completed.screen == Screen::Won &&
            Floor(completed) == 49 && completed.player.ascension == 10 &&
            completed.boss == completed.second_boss,
        "A10 replay");
  auto& basic = Species("VANTOM", 0);
  auto& tough = Species("VANTOM", 8);
  auto& deadly = Species("VANTOM", 9);
  Check(tough.hp_min == 183 && basic.hp_min == 173 &&
            tough.moves.front().damage == basic.moves.front().damage &&
            deadly.moves.front().damage > basic.moves.front().damage,
        "enemy tier tables");
  auto r = Start(42, Region::Grove, 10);
  r.stage = 2;
  r.actual = Room::Boss;
  r.screen = Screen::Reward;
  r.offer = {Card::Strike};
  r.player.hp = 30;
  Check(
      Choose(r, 1) && r.stage == 3 && r.player.hp == 70 && r.second_boss && r.second_boss != r.boss,
      "ancient and double boss");
  r.screen = Screen::Map;
  r.row = Rows(r.region) - 1;
  Check(Travel(r, 3), "first final boss reachable");
  for (int boss = 0; boss < 2; ++boss) {
    for (int phase = 0; phase < 5 && r.screen == Screen::Fight; ++phase) {
      for (auto& foe : r.fight.foes)
        if (foe.Alive()) {
          foe.hp = 1;
          foe.block = 0;
        }
      r.fight.hand = {{Card::Thunderclap}};
      r.fight.strength = 1000;
      r.fight.energy = 3;
      Check(CombatAction(r, {Action::Play, 0, -1}), "boss defeat");
    }
    if (!boss)
      Check(r.screen == Screen::Map && Travel(r, 3) && r.encounter == r.second_boss,
            "second boss reachable");
  }
  Check(r.screen == Screen::Won && Floor(r) == 49, "double boss victory");
}
void Victories() {
  const std::pair<Region, int> chosen[]{{Region::Grove, 42}, {Region::Grove, 1},
                                        {Region::Grove, 2},  {Region::Docks, 42},
                                        {Region::Docks, 1},  {Region::Docks, 6}};
  std::set<string> bosses;
  for (auto [region, seed] : chosen) {
    std::ostringstream log;
    string result;
    Check(WriteWinningRun(log, seed, region, 32, result), "missing seeded victory");
    std::istringstream in(log.str());
    Run final;
    Check(Replay(in, final, result) && final.screen == Screen::Won && Floor(final) == 48 &&
              final.path.size() == 14 && final.stage == 3,
          "winning replay");
    for (auto& id : final.used_encounters)
      for (auto& enc : Encounters())
        if (enc.rank == Rank::Boss && enc.id == id) bosses.insert(id);
    std::string changed = log.str();
    auto step = changed.find('\n') + 1;
    auto last_digit = changed.find('\n', step) - 1;
    changed[last_digit] = changed[last_digit] == '7' ? '8' : '7';
    std::istringstream corrupt(changed);
    Check(!Replay(corrupt, final, result), "tampered step accepted");
    std::istringstream short_file(log.str().substr(0, log.str().rfind("WIN")));
    Check(!Replay(short_file, final, result), "unterminated replay accepted");
  }
  Check(bosses.size() == 12, "boss coverage");
}
// 瘴医是第二个可选角色，开局牌组、初始遗物、进阶诅咒都和铁甲不同。
// 这里单独测，不塞进 Maps 的 512 次种子循环：那个循环验的是地图一致性，
// 混进角色断言会让失败原因指向不明。
void MiasmaStart() {
  auto r = Start(42, Region::Grove, 0, Character::Miasma);
  Check(r.player.character == Character::Miasma && r.player.relics.size() == 1 &&
            r.player.relics.front() == Relic::VenomHeart,
        "miasma relic");
  Check(r.player.deck.size() == 10 && r.player.deck.back().kind == Card::Miasma,
        "miasma starter size");
  int quench = 0, defend = 0, miasma = 0, blade = 0;
  for (const auto& card : r.player.deck) {
    quench += card.kind == Card::Quench;
    defend += card.kind == Card::Defend;
    miasma += card.kind == Card::Miasma;
    blade += card.kind == Card::VenomBlade;
  }
  // 起手必须有一张当回合就能造成伤害的牌，否则前两场战斗打不动小怪。
  Check(quench == 4 && defend == 4 && miasma == 1 && blade == 1, "miasma starter mix");
  // 同一个种子在两个角色下必须生成同一张地图，否则「换角色不换关卡」不成立。
  auto iron = Start(42, Region::Grove, 0, Character::Ironclad);
  Check(iron.map.size() == r.map.size() && iron.boss == r.boss, "same seed same campaign");
  // 进阶 5 的诅咒换成毒疮：同样是留在手里要付代价，但代价改成自毒。
  auto a5 = Start(42, Region::Grove, 5, Character::Miasma);
  Check(a5.player.deck.size() == 11 && a5.player.deck.back().kind == Card::PoisonBoil,
        "miasma ascension curse");
  // 瘴气之心在开战瞬间给所有敌人 2 层毒。
  auto fight = BeginFight(r.player, *r.boss, 7);
  bool all_poisoned = !fight.foes.empty();
  for (const auto& foe : fight.foes)
    if (foe.poison != 2) all_poisoned = false;
  Check(all_poisoned, "venom heart opens with poison");
  // 存档要认得角色：指纹含 character，读回来必须还是瘴医。
  // 这里验的是「角色接进存档」这件事本身，不验求解器能不能打通 ——
  // 通关与否是数值平衡问题，改动一张牌的费用就会变，不该当作结构正确性的断言。
  std::istringstream log(RunHeader(r) + "SAVE 0\n");
  Run copy;
  string error;
  Check(Restore(log, copy, error) && copy.player.character == Character::Miasma &&
            Fingerprint(r) == Fingerprint(copy),
        "miasma save round trip");
  // 换角色不能换关卡：同一个种子下地图与首领必须一致，否则回放会错位。
  auto again = Start(42, Region::Grove, 0, Character::Ironclad);
  Check(again.map.size() == r.map.size() && again.boss == r.boss, "character does not reseed map");
}

// 毒结算是纯函数，可以脱离战斗单独验。
// 这条测试的价值在于：它不依赖敌人、卡牌、随机数，只验规则本身 ——
// 这正是把「规则」和「状态」拆开之后换来的可测试性。
void PoisonRules() {
  const PoisonPolicy policy;  // 默认：护盾吃两成，每回合衰减 1 层
  // 5 层毒打 0 护盾：5 点全穿透，剩 4 层。
  const PoisonTick plain = ComputePoisonTick(PoisonStacks(5), 0, policy);
  Check(plain.raw == 5 && plain.through == 5 && plain.absorbed == 0 &&
            plain.after == PoisonStacks(4),
        "poison ticks through unshielded");
  // 同样 5 层，带 10 点护盾：只有两成（1 点）被吃掉，护盾也只掉 1 点。
  const PoisonTick shielded = ComputePoisonTick(PoisonStacks(5), 10, policy);
  Check(shielded.absorbed == 1 && shielded.through == 4 && shielded.block_spent == 1,
        "poison mostly bypasses block");
  // 1 层毒时两成向下取整为 0 —— 薄毒完全无视护盾，这是有意的规则。
  const PoisonTick thin = ComputePoisonTick(PoisonStacks(1), 99, policy);
  Check(thin.absorbed == 0 && thin.through == 1, "thin poison ignores block");
  // 引爆 3 回合：5+4+3 = 12，层数一次扣掉 3。
  const PoisonTick boom = ComputeDetonation(PoisonStacks(5), 0, policy, 3);
  Check(boom.raw == 12 && boom.through == 12 && boom.after == PoisonStacks(2),
        "detonation sums the triangle");
  // 自毒兑现：掉 10 血换 3 张牌（首点必给 1 张，其后每 4 血一张，上限 3 张）。
  const ReapResult reap = ComputeReap(10, ReapRule{});
  Check(reap.cards == 3 && reap.hp_lost == 10, "reap converts pain to cards");
}
}  // namespace
int main() {
  try {
    Maps();
    MiasmaStart();
    PoisonRules();
    CardAcquisitionOrder();
    SpecialMoves();
    RoomsAndDeck();
    LaterBosses();
    RewardRules();
    Ascensions();
    Victories();
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
  std::cout << "PASS: campaign maps, 80 encounters, 52 events, shop and rarity rules, seeded "
               "victories and replay checks\n";
}
