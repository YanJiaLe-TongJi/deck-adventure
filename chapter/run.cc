#include <stdexcept>

#include "chapter/model.h"

namespace act {
namespace {
using E = Effect;
using S = Screen;
bool Contains(const vector<string>& v, const string& s) {
  return std::find(v.begin(), v.end(), s) != v.end();
}
void Give(Run& r, Relic item) {
  if (r.player.Has(item)) {
    r.player.gold += 30;
    return;
  }
  r.player.relics.push_back(item);
  if (item == Relic::Strawberry) {
    r.player.max_hp += 7;
    r.player.hp += 7;
  }
}
Relic RollRelic(Run& r) {
  vector<Relic> left;
  for (int i = int(Relic::Vajra); i <= int(Relic::BloodVial); ++i)
    if (!r.player.Has(Relic(i))) left.push_back(Relic(i));
  return left.empty() ? Relic::Blood : left[r.rng.Below(static_cast<int>(left.size()))];
}
vector<Card> Draft(Run& r) {
  auto pool = RewardPool();
  r.rng.Shuffle(pool);
  pool.resize(3);
  return pool;
}
const Encounter* PickEncounter(Run& r, Rank rank) {
  vector<const Encounter*> pool, fresh;
  for (const auto& e : Encounters())
    if (e.rank == rank && e.region == r.region) {
      pool.push_back(&e);
      if (!Contains(r.used_encounters, e.id)) fresh.push_back(&e);
    }
  if (fresh.empty()) {
    // A pool can cycle; avoid an immediate repeat at the boundary.
    if (pool.size() > 1 && r.encounter)
      pool.erase(std::remove(pool.begin(), pool.end(), r.encounter), pool.end());
  } else
    pool.swap(fresh);
  return pool[r.rng.Below(static_cast<int>(pool.size()))];
}
bool HasEligible(const Player& p, Effect effect) {
  if (effect == E::Remove) return p.deck.size() > 1;
  if (effect == E::Transform) return !p.deck.empty();
  return std::any_of(p.deck.begin(), p.deck.end(), Upgradeable);
}
void StartBattle(Run& r, Rank rank) {
  r.encounter = rank == Rank::Boss ? r.boss : PickEncounter(r, rank);
  r.used_encounters.push_back(r.encounter->id);
  r.fight = BeginFight(r.player, *r.encounter, r.rng.Next());
  r.player.hp = r.fight.hp;
  r.player.flower_turns = r.fight.flower_turns;
  r.screen = S::Fight;
}
void Enter(Run& r, Room room) {
  r.actual = room;
  switch (room) {
    case Room::Battle:
      StartBattle(r, r.normal_rooms++ < 3 ? Rank::Weak : Rank::Normal);
      break;
    case Room::Elite:
      StartBattle(r, Rank::Elite);
      break;
    case Room::Boss:
      StartBattle(r, Rank::Boss);
      break;
    case Room::Unknown: {
      int roll = r.rng.Below(100);
      if (roll < 12) {
        Enter(r, Room::Battle);
        break;
      }
      if (roll < 16) {
        Enter(r, Room::Treasure);
        break;
      }
      if (roll < 20) {
        Enter(r, Room::Shop);
        break;
      }
      vector<const Event*> pool;
      for (const auto& e : Events())
        if ((e.shared || e.region == r.region) && !Contains(r.used_events, e.name))
          pool.push_back(&e);
      if (pool.empty()) {
        Enter(r, Room::Battle);
        break;
      }
      r.event = pool[r.rng.Below(static_cast<int>(pool.size()))];
      r.used_events.push_back(r.event->name);
      r.screen = S::Event;
      break;
    }
    case Room::Rest:
      r.screen = S::Rest;
      break;
    case Room::Shop:
      r.offer = Draft(r);
      r.prize = RollRelic(r);
      r.sold.fill(false);
      r.screen = S::Shop;
      break;
    case Room::Treasure:
      r.prize = RollRelic(r);
      r.screen = S::Treasure;
      break;
  }
}
Choice CardOffer(Card kind, int price) {
  const int cost = Def(kind).cost;
  Choice choice{Def(kind).name,
                (cost < 0 ? string("X") : std::to_string(cost)) + " 费 · " + Description({kind}),
                {}};
  if (price) {
    choice.detail = std::to_string(price) + " 金  ·  " + choice.detail;
    choice.changes.push_back({E::Gold, -price});
  }
  choice.changes.push_back({E::Card, int(kind)});
  return choice;
}
int Price(Card c) {
  if (c == Card::DemonForm || c == Card::Bludgeon) return 90;
  return Def(c).cost == 2 ? 65 : 49;
}
void Select(Run& r, int i) {
  auto& deck = r.player.deck;
  string old = Name(deck[i]);
  if (r.selection == E::Upgrade) {
    deck[i].plus = true;
    r.last = "升级了 " + Name(deck[i]);
  }
  if (r.selection == E::Remove) {
    deck.erase(deck.begin() + i);
    r.last = "移除了 " + old;
  }
  if (r.selection == E::Transform) {
    auto pool = RewardPool();
    pool.erase(std::remove(pool.begin(), pool.end(), deck[i].kind), pool.end());
    deck[i] = {pool[r.rng.Below(static_cast<int>(pool.size()))]};
    r.last = old + " 变化为 " + Name(deck[i]);
  }
  r.screen = r.after_selection;
}
}  // namespace

Run Start(std::uint64_t seed, Region region) {
  Run r;
  r.seed = seed;
  r.region = region;
  // Changing choices inside a room cannot alter the map or the boss.
  Random map_rng{seed ^ (region == Region::Grove ? 0x7dbce165ULL : 0xa4bc109bULL)};
  r.map = GenerateMap(map_rng);
  r.rng.state = map_rng.Next();
  r.boss = PickEncounter(r, Rank::Boss);
  r.player.deck.insert(r.player.deck.end(), 5, {Card::Strike});
  r.player.deck.insert(r.player.deck.end(), 4, {Card::Defend});
  r.player.deck.push_back({Card::Bash});
  r.prize = RollRelic(r);
  r.last = "铁甲战士抵达涅奥的居所";
  return r;
}
int Floor(const Run& r) { return r.row + 2; }
vector<int> Reachable(const Run& r) {
  if (r.screen != S::Map) return {};
  if (r.row == kRows - 1) return {3};
  if (r.row >= 0) return r.map[r.row][r.col].next;
  vector<int> options;
  for (int i = 0; i < kColumns; ++i)
    if (r.map[0][i].exists) options.push_back(i);
  return options;
}
bool Travel(Run& r, int column) {
  auto options = Reachable(r);
  if (std::find(options.begin(), options.end(), column) == options.end()) return false;
  ++r.row;
  r.col = column;
  r.path.push_back(column);
  Enter(r, r.row == kRows ? Room::Boss : r.map[r.row][column].room);
  return true;
}
bool CombatAction(Run& r, Action action) {
  if (r.screen != S::Fight || !Apply(r.fight, action)) return false;
  r.player.hp = r.fight.hp;
  r.player.flower_turns = r.fight.flower_turns;
  r.player.potions = r.fight.potions;
  if (r.fight.outcome == Outcome::Lost) {
    r.screen = S::Lost;
    r.last = "倒在" + r.encounter->name + "面前";
    return true;
  }
  if (r.fight.outcome != Outcome::Won) return true;
  ++r.battles;
  const int healed = std::min(6, r.player.max_hp - r.player.hp);
  r.player.hp += healed;
  if (r.encounter->rank == Rank::Boss) {
    r.screen = S::Won;
    r.last = "击败了" + r.boss->name;
    return true;
  }
  const bool elite = r.encounter->rank == Rank::Elite;
  const int gold = elite ? 30 + r.rng.Below(12) : 11 + r.rng.Below(10);
  r.player.gold += gold;
  r.last =
      "获得 " + std::to_string(gold) + " 金  ·  燃烧之血回复 " + std::to_string(healed) + " 生命";
  if (elite) {
    ++r.elites;
    const auto relic = RollRelic(r);
    Give(r, relic);
    r.last += string("  ·  ") + (relic == Relic::Blood ? "额外 30 金" : Name(relic));
  }
  if (r.player.potions.size() < kPotionSlots && r.rng.Below(100) < 40) {
    auto p = Potion(r.rng.Below(6));
    r.player.potions.push_back(p);
    r.last += string(" · ") + Name(p);
  }
  r.offer = Draft(r);
  r.screen = S::Reward;
  return true;
}
vector<Choice> Choices(const Run& r) {
  const auto leave = Choice{"离开", "返回地图", {}};
  switch (r.screen) {
    case S::Neow:
      return {{"失物盒",
               string("获得遗物 · ") + Name(r.prize) + "  " + Description(r.prize),
               {{E::Relic}}},
              {"沉重石板", "获得恶魔形态，每回合积累力量", {{E::Card, int(Card::DemonForm)}}},
              {"装满金币的袋子", "获得 100 金", {{E::Gold, 100}}}};
    case S::Reward: {
      vector<Choice> c;
      for (auto card : r.offer) c.push_back(CardOffer(card, 0));
      c.push_back({"跳过奖励", "保持现有牌组", {}});
      return c;
    }
    case S::Shop: {
      vector<Choice> c;
      for (auto card : r.offer) c.push_back(CardOffer(card, Price(card)));
      c.push_back(
          {r.prize == Relic::Blood ? "金币袋" : Name(r.prize),
           string("135 金  ·  ") + (r.prize == Relic::Blood ? "取回 30 金" : Description(r.prize)),
           {{E::Gold, -135}, {E::Relic}}});
      const int cost = 75 + 25 * r.removals;
      c.push_back(
          {"移除一张牌", std::to_string(cost) + " 金  ·  自选牌", {{E::Gold, -cost}, {E::Remove}}});
      const Potion bottle = Potion(int(r.offer.front()) % 6);
      c.push_back({Name(bottle),
                   string("45 金 · ") + Description(bottle),
                   {{E::Gold, -45}, {E::Potion, int(bottle)}}});
      c.push_back(leave);
      return c;
    }
    case S::Rest:
      return {{"休息",
               "回复 " + std::to_string(r.player.max_hp * 3 / 10) + " 生命（上限的 30%）",
               {{E::Hp, r.player.max_hp * 3 / 10}}},
              {"锻造", "从牌组选择一张牌升级", {{E::Upgrade}}}};
    case S::Treasure:
      return {{r.prize == Relic::Blood ? "金币袋" : Name(r.prize),
               r.prize == Relic::Blood ? "获得 30 金" : Description(r.prize),
               {{E::Relic}}},
              leave};
    case S::Event: {
      auto c = r.event->choices;
      c.push_back(leave);
      return c;
    }
    case S::SelectCard: {
      vector<Choice> c;
      for (auto card : r.player.deck)
        c.push_back({Name(card),
                     r.selection == E::Upgrade && Upgradeable(card)
                         ? "升级后 · " + Description({card.kind, true})
                         : Description(card),
                     {}});
      return c;
    }
    default:
      return {};
  }
}
bool Enabled(const Run& r, int i) {
  auto choices = Choices(r);
  if (i < 0 || i >= static_cast<int>(choices.size())) return false;
  if (r.screen == S::SelectCard) return r.selection != E::Upgrade || Upgradeable(r.player.deck[i]);
  if (r.screen == S::Shop && i < int(r.sold.size()) && r.sold[i]) return false;
  for (auto c : choices[i].changes) {
    if (c.type == E::Gold && r.player.gold + c.n < 0) return false;
    if (c.type == E::Potion && r.player.potions.size() >= kPotionSlots) return false;
    if (c.type == E::SellPotion && r.player.potions.empty()) return false;
    if (c.type == E::Hp && r.player.hp + c.n <= 0) return false;
    if (c.type == E::MaxHp && r.player.max_hp + c.n < 1) return false;
    if ((c.type == E::Remove || c.type == E::Transform || c.type == E::Upgrade) &&
        !HasEligible(r.player, c.type))
      return false;
  }
  return true;
}
bool Choose(Run& r, int i) {
  if (!Enabled(r, i)) return false;
  if (r.screen == S::SelectCard) {
    Select(r, i);
    return true;
  }
  const auto choice = Choices(r)[i];
  const auto previous = r.screen;
  const bool shopping = previous == S::Shop && i < int(r.sold.size());
  if (shopping) r.sold[i] = true;
  if (shopping && i == 4) ++r.removals;
  r.screen = shopping ? S::Shop : S::Map;
  r.last = choice.title + "  ·  " + choice.detail;
  for (auto c : choice.changes) {
    switch (c.type) {
      case E::Hp:
        r.player.hp = std::min(r.player.max_hp, r.player.hp + c.n);
        break;
      case E::MaxHp:
        r.player.max_hp += c.n;
        r.player.hp = std::min(r.player.max_hp, r.player.hp + std::max(0, c.n));
        break;
      case E::HealFull:
        r.player.hp = r.player.max_hp;
        break;
      case E::Gold:
        r.player.gold += c.n;
        break;
      case E::Potion:
        r.player.potions.push_back(Potion(c.n));
        break;
      case E::SellPotion:
        r.player.potions.pop_back();
        break;
      case E::Card:
        r.player.deck.push_back({Card(c.n % 100), c.n >= 100});
        break;
      case E::Relic: {
        const Relic item = previous == S::Event ? RollRelic(r) : r.prize;
        Give(r, item);
        if (previous == S::Event)
          r.last += string(" · ") + (item == Relic::Blood ? "30 金" : Name(item));
        break;
      }
      case E::RandomUpgrade: {
        vector<int> eligible;
        for (int j = 0; j < int(r.player.deck.size()); ++j)
          if (Upgradeable(r.player.deck[j])) eligible.push_back(j);
        if (!eligible.empty()) {
          auto& card = r.player.deck[eligible[r.rng.Below(static_cast<int>(eligible.size()))]];
          card.plus = true;
          r.last += " · " + Name(card);
        }
        break;
      }
      case E::Upgrade:
      case E::Remove:
      case E::Transform:
        r.after_selection = r.screen;
        r.screen = S::SelectCard;
        r.selection = c.type;
        break;
      case E::Battle:
        Enter(r, Room::Elite);
        break;
    }
  }
  return true;
}
}  // namespace act
