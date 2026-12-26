#include <stdexcept>

#include "chapter/combat_flow.h"
#include "chapter/valley.h"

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
  int hp = item == Relic::BigMushroom                           ? 20
           : item == Relic::Mango                               ? 14
           : item == Relic::Pear                                ? 10
           : item == Relic::Strawberry || item == Relic::Waffle ? 7
           : item == Relic::FakeMango                           ? 3
                                                                : 0;
  r.player.max_hp += hp;
  r.player.hp = item == Relic::Waffle ? r.player.max_hp : r.player.hp + hp;
}
int RelicPrice(Relic item) {
  if (item == Relic::Mango) return 275;
  if (item == Relic::Clay || item == Relic::Pear) return 225;
  if (item == Relic::Membership || item == Relic::Waffle) return 200;
  return 175;
}
Relic RollRelic(Run& r, Relic excluded = Relic::Blood) {
  int roll = r.rng.Below(100), price = roll < 50 ? 175 : roll < 83 ? 225 : 275;
  vector<Relic> eligible, tier;
  for (int i = int(Relic::Vajra); i <= int(Relic::Mango); ++i) {
    Relic item = Relic(i);
    if (item == Relic::Membership || item == excluded || r.player.Has(item)) continue;
    eligible.push_back(item);
    if (RelicPrice(item) == price) tier.push_back(item);
  }
  auto& pool = tier.empty() ? eligible : tier;
  return pool.empty() ? Relic::Blood : pool[r.rng.Below(int(pool.size()))];
}
void GiveTownRelic(Run& r, bool high_tier) {
  vector<Relic> eligible;
  for (auto item : TownRelicPool(high_tier))
    if (!r.player.Has(item)) eligible.push_back(item);
  if (eligible.empty()) {
    r.player.gold += 30;
    if (high_tier) r.loot.gold += 30;
    r.last += " · 遗物池已空，获得 30 金";
    return;
  }
  const auto item = eligible[r.rng.Below(static_cast<int>(eligible.size()))];
  Give(r, item);
  if (high_tier) r.loot.relic = item;
  r.last += string(" · 获得遗物 ") + Name(item);
}
enum class Slot { Any, Attack, Skill, Power };
Slot Type(Card c) {
  if (c == Card::DemonForm || c == Card::Inflame) return Slot::Power;
  return Def(c).aim == Aim::None ? Slot::Skill : Slot::Attack;
}
Card PickCard(Run& r, Rarity rarity, Slot slot) {
  vector<Card> pool;
  for (auto c : RewardPool())
    if ((slot == Slot::Any || slot == Type(c)) &&
        std::find(r.offer.begin(), r.offer.end(), c) == r.offer.end())
      pool.push_back(c);
  // A slot may have no cards of the rolled rarity, particularly a Common Power.
  for (int delta : {0, 1, 2, -1, -2}) {
    vector<Card> match;
    for (auto c : pool)
      if (int(Grade(c)) == int(rarity) + delta) match.push_back(c);
    if (!match.empty()) return match[r.rng.Below(int(match.size()))];
  }
  throw std::logic_error("Empty card slot");
}
// At A7 the offset is counted in basis points so half-percent pity is reproducible.
Rarity RewardRarity(Run& r, Source source) {
  if (r.player.ascension < 7) return RollRarity(source, r.rng.Below(100), r.rare_offset);
  int roll = r.rng.Below(10000);
  int rare = (source == Source::Elite      ? 500
              : source == Source::Merchant ? 450
                                           : 149) +
             r.rare_offset;
  int uncommon = source == Source::Elite ? 4000 : 3700;
  Rarity result = source == Source::Boss || roll < rare ? Rarity::Rare
                  : roll < rare + uncommon              ? Rarity::Uncommon
                                                        : Rarity::Common;
  if (source != Source::Merchant)
    r.rare_offset = result == Rarity::Rare ? -500 : std::min(4000, r.rare_offset + 50);
  return result;
}
int LootGold(const Run& r, int base) { return r.player.ascension >= 3 ? base * 3 / 4 : base; }
Rarity TownRewardRarity(Run& r, Source source, bool oracle) {
  const int scale = r.player.ascension >= 7 ? 100 : 1;
  const int roll = r.rng.Below(100 * scale);
  const int rare = (oracle ? 13 : source == Source::Elite ? 10 : 2) * scale + r.rare_offset;
  const int uncommon = (oracle ? 58 : source == Source::Elite ? 50 : 26) * scale;
  const auto result = source == Source::Boss || roll < rare ? Rarity::Rare
                      : roll < rare + uncommon              ? Rarity::Uncommon
                                                            : Rarity::Common;
  r.rare_offset =
      result == Rarity::Rare ? -5 * scale : std::min(40 * scale, r.rare_offset + (scale + 1) / 2);
  return result;
}
void Draft(Run& r, Source src, bool oracle = false) {
  r.offer.clear();
  for (int i = 0; i < 3; ++i) {
    auto grade = InTown(r) ? TownRewardRarity(r, src, oracle) : RewardRarity(r, src);
    auto c = PickCard(r, grade, Slot::Any);
    r.offer.push_back(c);
    r.upgrades[i] =
        grade != Rarity::Rare &&
        (r.player.ascension >= 7 ? r.rng.Below(200) : r.rng.Below(100)) < 25 * (r.stage - 1);
  }
}
int Price(Run& r, int base, int spread, int markup = 100, bool sale = false) {
  int factor = 100 - spread + r.rng.Below(2 * spread + 1);
  return (base * factor * markup + (sale ? 10000 : 5000)) / (sale ? 20000 : 10000);
}
void Stock(Run& r) {
  r.offer.clear();
  r.prices.clear();
  r.shelf_relics.clear();
  r.shelf_potions.clear();
  r.sold.fill(false);
  r.sale = r.rng.Below(5);
  for (auto slot : {Slot::Attack, Slot::Attack, Slot::Skill, Slot::Skill, Slot::Power}) {
    auto grade = RewardRarity(r, Source::Merchant);
    r.offer.push_back(PickCard(r, grade, slot));
  }
  r.offer.push_back(r.rng.Below(2) ? Card::Finesse : Card::Flash);
  r.offer.push_back(r.rng.Below(2) ? Card::Strategy : Card::Scrawl);
  for (int i = 0; i < 7; ++i) {
    auto grade = Grade(r.offer[i]);
    int base = grade == Rarity::Rare ? 150 : grade == Rarity::Uncommon ? 75 : 50;
    r.prices.push_back(Price(r, base, 5, i >= 5 ? 115 : 100, i == r.sale));
  }
  Relic first = RollRelic(r);
  Relic exclusive = r.player.Has(Relic::Membership) ? Relic::Waffle
                    : r.player.Has(Relic::Waffle)   ? Relic::Membership
                    : r.rng.Below(2)                ? Relic::Membership
                                                    : Relic::Waffle;
  for (auto item : {first, RollRelic(r, first), exclusive}) {
    int index = 7 + int(r.shelf_relics.size());
    r.shelf_relics.push_back(item);
    r.sold[index] = r.player.Has(item);
    r.prices.push_back(Price(r, RelicPrice(item), 15));
  }
  vector<Potion> bottles{Potion::Fire,     Potion::Block,     Potion::Energy,
                         Potion::Strength, Potion::Explosive, Potion::Swift};
  r.rng.Shuffle(bottles);
  for (int i = 0; i < 3; ++i) {
    r.shelf_potions.push_back(bottles[i]);
    r.prices.push_back(Price(r, 50, 5));
  }
  r.prices.push_back(r.player.ascension >= 6 ? 100 + 50 * r.removals : 75 + 25 * r.removals);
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
  r.screen = r.fight.outcome == Outcome::Lost ? S::Lost : S::Fight;
}
void Enter(Run& r, Room room) {
  r.actual = room;
  switch (room) {
    case Room::Battle:
      StartBattle(r, r.normal_rooms++ < (r.stage == 1 ? 3 : 2) ? Rank::Weak : Rank::Normal);
      break;
    case Room::Elite:
      StartBattle(r, Rank::Elite);
      break;
    case Room::Boss:
      StartBattle(r, Rank::Boss);
      break;
    case Room::Unknown: {
      int roll = r.rng.Below(100), selected = -1;
      const std::array<int, 3> base{10, 2, 3};
      for (int i = 0; i < 3; ++i) {
        int weight = r.unknown[i];
        if (roll < weight) {
          selected = i;
          break;
        }
        roll -= weight;
      }
      for (int i = 0; i < 3; ++i) r.unknown[i] = i == selected ? base[i] : r.unknown[i] + base[i];
      if (selected >= 0) {
        Enter(r, std::array<Room, 3>{Room::Battle, Room::Treasure, Room::Shop}[selected]);
        break;
      }
      vector<const Event*> pool;
      for (const auto& e : Events())
        if ((e.shared || e.region == r.region) && !Contains(r.used_events, e.name) &&
            r.player.hp >= e.requires_entry.hp && r.player.gold >= e.requires_entry.gold &&
            r.stage >= e.requires_entry.stage)
          pool.push_back(&e);
      if (pool.empty()) {
        Enter(r, Room::Battle);
        break;
      }
      r.event = pool[r.rng.Below(static_cast<int>(pool.size()))];
      r.used_events.push_back(r.event->name);
      r.event_page = 0;
      r.screen = S::Event;
      break;
    }
    case Room::Rest:
      r.screen = S::Rest;
      break;
    case Room::Shop:
      Stock(r);
      r.screen = S::Shop;
      break;
    case Room::Treasure:
      r.chest_gold = LootGold(r, 42 + r.rng.Below(11));
      r.prize = RollRelic(r);
      r.screen = S::Treasure;
      break;
  }
}
Choice CardOffer(Card kind, int price, bool plus = false) {
  Copy c{kind, plus};
  Choice choice{Name(c),
                string(Name(Grade(kind))) + " · " +
                    (Def(kind).cost < 0 ? "X" : std::to_string(Def(kind).cost)) + " 费 · " +
                    Description(c),
                {}};
  if (price) {
    choice.detail = std::to_string(price) + " 金 · " + choice.detail;
    choice.changes.push_back({E::Gold, -price});
  }
  choice.changes.push_back({E::Card, int(kind) + (plus ? 100 : 0)});
  return choice;
}
void NextAct(Run& r) {
  ++r.stage;
  r.region = r.stage == 2 ? Region::Hive : Region::Glory;
  r.row = r.col = -1;
  r.path.clear();
  r.normal_rooms = 0;
  r.encounter = nullptr;
  r.event = nullptr;
  r.map = GenerateMap(r.rng, Rows(r.region), r.player.ascension);
  r.boss = PickEncounter(r, Rank::Boss);
  if (r.stage == 3 && r.player.ascension >= 10) {
    vector<const Encounter*> candidates;
    for (const auto& e : Encounters())
      if (e.region == r.region && e.rank == Rank::Boss && &e != r.boss) candidates.push_back(&e);
    r.second_boss = candidates.at(r.rng.Below(int(candidates.size())));
  }
  r.ancient = r.rng.Below(3);
  r.player.hp += (r.player.max_hp - r.player.hp) * (r.player.ascension >= 2 ? 80 : 100) / 100;
  r.unknown = {10, 2, 3};
  r.actual = Room::Unknown;
  r.screen = S::Neow;
  r.prize = RollRelic(r);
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
    deck[i] = Copy{pool[r.rng.Below(static_cast<int>(pool.size()))]}.AsNew(r.player.last_acquired);
    r.last = old + " 变化为 " + Name(deck[i]);
  }
  r.screen = --r.selections_left > 0 ? S::SelectCard : r.after_selection;
}
}  // namespace

Region StartingRegion(std::uint64_t seed) {
  Random region_rng{seed};
  return region_rng.Below(2) ? Region::Grove : Region::Docks;
}
Run Start(std::uint64_t seed, int ascension) {
  return Start(seed, StartingRegion(seed), ascension);
}
Run Start(std::uint64_t seed, Region region, int ascension) {
  Run r;
  if (ascension < 0 || ascension > kMaxAscension) throw std::invalid_argument("Invalid ascension");
  r.player.ascension = ascension;
  if (ascension >= 7) r.rare_offset = -500;
  r.seed = seed;
  r.origin = r.region = region;
  // Changing choices inside a room cannot alter the map or the boss.
  Random map_rng{seed ^ (region == Region::Grove ? 0x7dbce165ULL : 0xa4bc109bULL)};
  r.map = GenerateMap(map_rng, kRows, ascension);
  r.rng.state = map_rng.Next();
  r.boss = PickEncounter(r, Rank::Boss);
  for (int i = 0; i < 5; ++i) r.player.AddCard({Card::Strike});
  for (int i = 0; i < 4; ++i) r.player.AddCard({Card::Defend});
  r.player.AddCard({Card::Bash});
  if (ascension >= 5) r.player.AddCard({Card::AscendersBane});
  r.prize = RollRelic(r);
  r.last = "铁甲战士抵达涅奥的居所";
  return r;
}
int Floor(const Run& r) { return (r.stage == 1 ? 0 : r.stage == 2 ? 17 : 33) + r.row + 2; }
vector<int> Reachable(const Run& r) {
  if (r.screen != S::Map) return {};
  if (InValley(r)) return r.exploration->GetLegalMoves();
  if (r.row == Rows(r.region) - 1 || (r.second_boss && r.row == Rows(r.region))) return {3};
  if (r.row >= 0) return r.map[r.row][r.col].next;
  vector<int> options;
  for (int i = 0; i < kColumns; ++i)
    if (r.map[0][i].exists) options.push_back(i);
  return options;
}
bool Interact(Run& r, int slot) {
  if (!InTown(r) || r.screen != S::Map || slot < -1) return false;
  auto& engine = *r.exploration;
  if (slot == -1) {
    if (!engine.StartGuard()) return false;
    LaunchValleyBattle(r, *engine.battle());
  } else {
    if (!engine.StartFeature(slot)) return false;
    r.actual = Room::Unknown;
    r.encounter = nullptr;
    r.event = &ValleyEvent(engine.plans()[engine.current()].features[slot].content);
    r.used_events.push_back(r.event->name);
    r.screen = S::Event;
    r.event_page = 0;
  }
  return true;
}
bool Travel(Run& r, int column) {
  auto options = Reachable(r);
  if (std::find(options.begin(), options.end(), column) == options.end()) return false;
  if (InValley(r)) {
    auto& engine = *r.exploration;
    engine.TakeEvents();
    if (!engine.StepMove(column)) return false;
    ++r.row;
    r.col = column;
    r.path.push_back(column);
    if (engine.battle()) {
      LaunchValleyBattle(r, *engine.battle());
    } else if (engine.phase() == exploration::Phase::kEvent) {
      r.actual = Room::Unknown;
      r.encounter = nullptr;
      r.event = &ValleyEvent(engine.EventContent(column));
      r.used_events.push_back(r.event->name);
      r.screen = S::Event;
      r.event_page = 0;
    } else {
      r.last = "经过" + engine.config().nodes[column].name;
    }
    return true;
  }
  ++r.row;
  r.col = column;
  r.path.push_back(column);
  Enter(r, r.row >= Rows(r.region) ? Room::Boss : r.map[r.row][column].room);
  return true;
}
bool CombatAction(Run& r, Action action, vector<int>* enemy_damage) {
  if (r.screen != S::Fight || !Apply(r.fight, action, enemy_damage)) return false;
  r.player.hp = r.fight.hp;
  r.player.flower_turns = r.fight.flower_turns;
  r.player.potions = r.fight.potions;
  if (r.fight.outcome == Outcome::Lost) {
    if (InValley(r)) r.exploration->ResolveBattle(false);
    r.screen = S::Lost;
    r.last = "倒在" + r.encounter->name + "面前";
    return true;
  }
  if (r.training) {
    if (r.fight.outcome == Outcome::Won || r.fight.turn > 3) {
      r.screen = S::Map;
      r.last = "训练结束";
      if (r.fight.outcome == Outcome::Won) {
        if (r.training == 300) {
          auto item = RollRelic(r);
          Give(r, item);
          r.last += " · " + string(Name(item));
        } else if (r.training == 75 && r.player.potions.size() < r.player.PotionSlots()) {
          auto potion = Potion(r.rng.Below(6));
          r.player.potions.push_back(potion);
          r.last += " · " + string(Name(potion));
        } else if (r.training == 150) {
          for (int k = 0; k < 2; ++k) {
            vector<int> pool;
            for (int j = 0; j < int(r.player.deck.size()); ++j)
              if (Upgradeable(r.player.deck[j])) pool.push_back(j);
            if (!pool.empty()) r.player.deck[pool[r.rng.Below(int(pool.size()))]].plus = true;
          }
          r.last += " · 锻造完成";
        }
      }
      r.training = 0;
    }
    return true;
  }
  if (r.fight.outcome != Outcome::Won) return true;
  if (InValley(r)) r.exploration->ResolveBattle(true);
  flow::GrantVictory(r);
  return true;
}
void flow::GrantVictory(Run& r) {
  ++r.battles;
  const int healed = std::min(6, r.player.max_hp - r.player.hp);
  r.loot = {};
  r.loot.healed = healed;
  r.player.hp += healed;
  if (r.encounter->rank == Rank::Boss && r.stage < 3) {
    r.loot.gold = LootGold(r, 100);
    if (InValley(r) && r.exploration->chase_victory_bonus())
      r.loot.gold += r.exploration->config().chase_bonus_gold;
    r.player.gold += r.loot.gold;
    if (InValley(r) && r.encounter->id == "forge_dragon")
      r.last = "烬冠火龙已被击败，获得 " + std::to_string(r.loot.gold) + " 金。选牌后完成冒险。";
    else if (InValley(r) && r.encounter->id == "ice_warden")
      r.last = "霜牙门兽倒下，熔炉大门开启。获得 " + std::to_string(r.loot.gold) + " 金。";
    else
      r.last = "首领已击败，获得 " + std::to_string(r.loot.gold) + " 金。选牌后前往下一章。";
    if (InValley(r) && r.exploration->chase_victory_bonus()) r.last += " 已发放破城追击赏金。";
    if (InTown(r)) GiveTownRelic(r, true);
    Draft(r, Source::Boss);
    r.screen = S::Reward;
    return;
  }
  if (r.encounter->rank == Rank::Boss) {
    if (r.second_boss && r.boss != r.second_boss) {
      r.boss = r.second_boss;
      r.screen = S::Map;
      r.last = "第一位首领已击败，前往最后的首领。";
      return;
    }
    r.screen = S::Won;
    r.last = "击败了" + r.boss->name;
    return;
  }
  const bool elite = r.encounter->rank == Rank::Elite;
  int minimum = LootGold(r, elite ? 35 : 10), maximum = LootGold(r, elite ? 45 : 20);
  const int gold = minimum + r.rng.Below(maximum - minimum + 1);
  r.loot.gold = gold;
  r.player.gold += gold;
  r.last =
      "获得 " + std::to_string(gold) + " 金  ·  燃烧之血回复 " + std::to_string(healed) + " 生命";
  if (elite) {
    ++r.elites;
    if (InTown(r)) {
      GiveTownRelic(r, true);
    } else {
      const auto relic = RollRelic(r);
      if (r.player.Has(relic))
        r.loot.gold += 30;
      else
        r.loot.relic = relic;
      Give(r, relic);
      r.last += string("  ·  ") + (relic == Relic::Blood ? "额外 30 金" : Name(relic));
    }
  }
  const bool drop = r.rng.Below(1000) < 10 * r.potion_odds + (elite ? 125 : 0);
  r.potion_odds += drop ? -10 : 10;
  if (drop && r.player.potions.size() < r.player.PotionSlots()) {
    auto p = Potion(r.rng.Below(6));
    r.loot.potion = p;
    r.player.potions.push_back(p);
    r.last += string(" · ") + Name(p);
  }
  Draft(r, elite ? Source::Elite : Source::Normal);
  r.screen = S::Reward;
}
vector<Choice> Choices(const Run& r) {
  const auto leave = Choice{"离开", "返回地图", {}};
  switch (r.screen) {
    case S::Neow:
      if (r.stage > 1)
        return {{"收下遗物", string(Name(r.prize)) + " · " + Description(r.prize), {{E::Relic}}},
                {"研习战技", "选择一张牌升级", {{E::Upgrade}}},
                {"补充物资", "获得 100 金", {{E::Gold, 100}}}};
      return {{"失物盒",
               string("获得遗物 · ") + Name(r.prize) + "  " + Description(r.prize),
               {{E::Relic}}},
              {"沉重石板", "获得恶魔形态，每回合积累力量", {{E::Card, int(Card::DemonForm)}}},
              {"装满金币的袋子", "获得 100 金", {{E::Gold, 100}}}};
    case S::Reward: {
      vector<Choice> c;
      for (int i = 0; i < int(r.offer.size()); ++i)
        c.push_back(CardOffer(r.offer[i], 0, r.upgrades[i]));
      c.push_back({"跳过奖励", "保持现有牌组", {}});
      return c;
    }
    case S::Shop: {
      vector<Choice> c;
      auto price = [&](int i) {
        return r.player.Has(Relic::Membership) ? (r.prices[i] + 1) / 2 : r.prices[i];
      };
      for (int i = 0; i < 7; ++i) {
        auto item = CardOffer(r.offer[i], price(i));
        if (i == r.sale) item.title += " · 半价";
        if (i >= 5) item.title += " · 无色";
        c.push_back(item);
      }
      for (int i = 7; i < 13; ++i) {
        bool relic = i < 10;
        auto cost = price(i);
        string name = relic ? Name(r.shelf_relics[i - 7]) : Name(r.shelf_potions[i - 10]);
        string detail =
            relic ? Description(r.shelf_relics[i - 7]) : Description(r.shelf_potions[i - 10]);
        c.push_back({name,
                     std::to_string(cost) + " 金 · " + detail,
                     {{E::Gold, -cost},
                      relic ? Change{E::Relic, int(r.shelf_relics[i - 7])}
                            : Change{E::Potion, int(r.shelf_potions[i - 10])}}});
      }
      c.push_back({"移除一张牌",
                   std::to_string(price(13)) + " 金 · 自选牌",
                   {{E::Gold, -price(13)}, {E::Remove}}});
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
               std::to_string(r.chest_gold) + " 金 · " +
                   (r.prize == Relic::Blood ? "额外 30 金" : Description(r.prize)),
               {{E::Gold, r.chest_gold}, {E::Relic}}},
              leave};
    case S::Event: {
      auto c = r.event->choices;
      if (r.event_page && r.event->name == "巨大花卉") {
        int gold = r.event_page == 1 ? 75 : 125;
        c = {{"取走花蜜", "获得 " + std::to_string(gold) + " 金", {{E::Gold, gold}}}};
        if (r.event_page == 1)
          c.push_back({"继续深入", "失去 6 生命", {{E::Hp, -6}, {E::Deeper, 2}}});
        else
          c.push_back({"摘取花芯", "失去 7 生命，获得遗物", {{E::Hp, -7}, {E::Relic}}});
      } else if (r.event_page && r.event->name == "审判") {
        c = {{"判为有罪", "获得 50 金", {{E::Gold, 50}}},
             {"宣告无罪", "随机升级一张牌", {{E::RandomUpgrade}}}};
      } else if (r.event_page && r.event->name == "打造时间") {
        bool attack = r.event_page == 1;
        c = {{"减重加工",
              attack ? "获得愤怒+" : "获得妙计+",
              {{E::Card, 100 + int(attack ? Card::Anger : Card::Finesse)}}},
             {"加固加工",
              attack ? "获得究极打击+" : "获得究极防御+",
              {{E::Card, 100 + int(attack ? Card::UltimateStrike : Card::UltimateDefend)}}}};
      }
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
  if (r.screen == S::SelectCard)
    return r.selection == E::Upgrade ? Upgradeable(r.player.deck[i])
                                     : r.player.deck[i].kind != Card::BadLuck &&
                                           r.player.deck[i].kind != Card::AscendersBane;
  if (r.screen == S::Shop && i < int(r.sold.size()) && r.sold[i]) return false;
  for (auto c : choices[i].changes) {
    if (c.type == E::Remove || c.type == E::Transform) {
      int wanted = std::max(1, c.n);
      int eligible = int(std::count_if(r.player.deck.begin(), r.player.deck.end(), [](Copy k) {
        return k.kind != Card::BadLuck && k.kind != Card::AscendersBane;
      }));
      if (eligible < wanted || (c.type == E::Remove && int(r.player.deck.size()) <= wanted))
        return false;
    }
    if (c.type == E::SpecificRelic && r.player.Has(Relic(c.n))) return false;
    if (c.type == E::Fuse && std::count_if(r.player.deck.begin(), r.player.deck.end(),
                                           [&](Copy card) { return card.kind == Card(c.n); }) < 2)
      return false;
    if (c.type == E::Gold && r.player.gold + c.n < 0) return false;
    if (c.type == E::Potion && r.player.potions.size() >= r.player.PotionSlots()) return false;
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
    if (InValley(r) && r.screen == S::Map) r.exploration->ResolveEvent();
    return true;
  }
  const auto choice = Choices(r)[i];
  const auto previous = r.screen;
  const bool shopping = previous == S::Shop && i < int(r.sold.size());
  if (shopping) r.sold[i] = true;
  if (shopping && i == 13) ++r.removals;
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
      case E::Train: {
        static const Encounter dummy{
            "TRAINING_DUMMY", "计时训练", Region::Glory, Rank::Normal, {{"BIG_DUMMY"}}};
        r.training = c.n;
        r.encounter = &dummy;
        r.fight = BeginFight(r.player, dummy, r.rng.Next());
        r.player.hp = r.fight.hp;
        r.player.flower_turns = r.fight.flower_turns;
        r.fight.foes[0].hp = r.fight.foes[0].max_hp = c.n;
        r.screen = r.fight.outcome == Outcome::Lost ? S::Lost : S::Fight;
        break;
      }
      case E::Deeper:
        r.event_page = c.n;
        r.screen = S::Event;
        break;
      case E::Fuse: {
        for (int j = 0; j < 2; ++j) {
          auto it = std::find_if(r.player.deck.begin(), r.player.deck.end(),
                                 [&](Copy k) { return int(k.kind) == c.n; });
          r.player.deck.erase(it);
        }
        r.player.AddCard({c.n == 0 ? Card::UltimateStrike : Card::UltimateDefend});
        break;
      }
      case E::RandomGold:
        r.player.gold += 45 + r.rng.Below(31);
        break;
      case E::RandomCard:
      case E::PowerCard:
      case E::ZeroCard: {
        auto pool = RewardPool();
        if (c.type != E::RandomCard)
          pool.erase(std::remove_if(pool.begin(), pool.end(),
                                    [&](Card k) {
                                      return c.type == E::PowerCard ? Type(k) != Slot::Power
                                                                    : Def(k).cost != 0;
                                    }),
                     pool.end());
        if (c.type != E::RandomCard) {
          int neutral = 0;
          auto grade = RollRarity(Source::Normal, r.rng.Below(100), neutral);
          vector<Card> tier;
          for (int step : {0, 1, 2, -1, -2}) {
            for (auto k : pool)
              if (int(Grade(k)) == int(grade) + step) tier.push_back(k);
            if (!tier.empty()) break;
          }
          pool.swap(tier);
        }
        r.rng.Shuffle(pool);
        int n = c.type == E::RandomCard ? c.n : 1;
        for (int j = 0; j < n; ++j) r.player.AddCard({pool[j]});
        break;
      }
      case E::Downgrade: {
        vector<int> plus;
        for (int j = 0; j < int(r.player.deck.size()); ++j)
          if (r.player.deck[j].plus) plus.push_back(j);
        if (!plus.empty()) r.player.deck[plus[r.rng.Below(int(plus.size()))]].plus = false;
        break;
      }
      case E::Duplicate: {
        auto copy = r.player.deck;
        for (auto card : copy) r.player.AddCard(card);
        break;
      }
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
        r.player.AddCard({Card(c.n % 100), c.n >= 100});
        break;
      case E::SpecificRelic:
        Give(r, Relic(c.n));
        break;
      case E::Relic: {
        if (previous == S::Event && InTown(r)) {
          GiveTownRelic(r, c.n != 0);
          break;
        }
        const Relic item = previous == S::Shop    ? Relic(c.n)
                           : previous == S::Event ? RollRelic(r)
                                                  : r.prize;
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
        r.selections_left = std::max(1, c.n);
        r.after_selection = r.screen;
        r.screen = S::SelectCard;
        r.selection = c.type;
        break;
      case E::Battle:
        Enter(r, Room::Elite);
        break;
      case E::Draft:
        Draft(r, Source::Normal, InTown(r) && r.event == &ValleyEvent("chapel_oracle"));
        r.loot = {};
        r.screen = S::Reward;
        break;
      case E::Scout:
        if (InTown(r)) r.exploration->ScoutRadius(r.exploration->current(), c.n);
        break;
      case E::ActionPoints:
        if (InValley(r)) r.exploration->AddActionPoints(c.n);
        break;
    }
  }
  if (InValley(r) && r.screen == S::Map) r.exploration->ResolveEvent();
  if (previous == S::Reward && r.actual == Room::Boss && r.stage < 3) NextAct(r);
  return true;
}
}  // namespace act
