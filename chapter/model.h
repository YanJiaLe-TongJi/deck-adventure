#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace act {
using std::string;
using std::vector;

// SplitMix64. All random decisions take their stream by value as part of the run.
struct Random {
  std::uint64_t state = 0;
  std::uint64_t Next() {
    auto x = (state += 0x9e3779b97f4a7c15ULL);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
  }
  int Below(int n) { return static_cast<int>(Next() % static_cast<unsigned>(n)); }
  template <class T>
  void Shuffle(vector<T>& v) {
    for (int i = static_cast<int>(v.size()); i > 1; --i) {
      int j = Below(i);
      std::swap(v[i - 1], v[j]);
    }
  }
};

enum class Region { Grove, Docks, Hive, Glory };
enum class Room { Battle, Unknown, Elite, Rest, Treasure, Shop, Boss };
enum class Rank { Weak, Normal, Elite, Boss };
const char* Name(Region);
const char* Name(Room);

// The playable classes. Adding a character means: a starter deck and relic in
// Start(), a reward pool in RewardPool(), and an entry in the art/copy tables.
enum class Character { Ironclad, Miasma, Count };
const char* Name(Character);
const char* CharacterTip(Character);

enum class Card {
  Strike,
  Defend,
  Bash,
  Anger,
  Pommel,
  Shrug,
  Twin,
  IronWave,
  Thunderclap,
  Uppercut,
  Inflame,
  BloodWall,
  Bloodletting,
  Bludgeon,
  Barrier,
  Breakthrough,
  Trance,
  Whirlwind,
  DemonForm,
  Wound,
  Greed,
  Impervious,
  Offering,
  FiendFire,
  Finesse,
  Flash,
  Strategy,
  Scrawl,
  Escape,
  Disintegrate,
  UltimateStrike,
  UltimateDefend,
  Exterminate,
  Squash,
  Decay,
  Normality,
  BadLuck,
  Metamorphosis,
  Enlightenment,
  AscendersBane,
  // Miasma (瘴医) pool. Order must match the effect table in poison_cards.cc.
  Quench,
  VenomBlade,
  Miasma,
  Corrode,
  Distill,
  MiasmicWard,
  Catalyze,
  Detonate,
  VenomSpray,
  Plague,
  ToxicBlood,
  Symbiosis,
  Pandemic,
  VenomMastery,
  UndyingMiasma,
  PoisonBoil,
  Count
};
struct Copy {
  Card kind;
  bool plus = false, bound = false;
  int extra_cost = 0, combat_cost = -1, turn_cost = -1;
  int acquired = 0;  // Display order only; replayed acquisitions reconstruct it for old saves.
  Copy AsNew(int& last_acquired) const {
    auto copy = *this;
    copy.acquired = ++last_acquired;
    return copy;
  }
};
enum class Aim { None, Enemy, All };
struct CardDef {
  const char* name;
  int cost;
  Aim aim;
  const char* base;
  const char* upgraded;
};
const CardDef& Def(Card);
string Name(Copy);
string Description(Copy);
bool Upgradeable(Copy);
// Card pools are per character: a Miasma run must never be offered Ironclad cards.
vector<Card> RewardPool(Character = Character::Ironclad);
// True when the card belongs to the Miasma poison pool; its text lives in poison_cards.cc.
bool IsPoisonCard(Card);
enum class Rarity { Basic, Common, Uncommon, Rare, Event, Status, Curse };
Rarity Grade(Card);
const char* Name(Rarity);
enum class Source { Normal, Elite, Boss, Merchant };
Rarity RollRarity(Source, int roll, int& offset);
int Rows(Region);

enum class Relic {
  Blood,
  Vajra,
  Anchor,
  Bag,
  Scales,
  Marble,
  Strawberry,
  Lantern,
  Orichalcum,
  Clay,
  HappyFlower,
  BloodVial,
  Membership,
  Pear,
  Mango,
  Waffle,
  FakeAnchor,
  FakeMango,
  FakeSteel,
  BigMushroom,
  FragrantMushroom,
  RoyalPoison,
  LostWisp,
  VenomHeart,
  Count
};
const char* Name(Relic);
const char* Description(Relic);
// 每个角色的初始遗物；视图层的准备页要用它显示当前角色带什么。
Relic StartingRelic(Character);
enum class Potion { Fire, Block, Strength, Energy, Explosive, Swift, Count };
const char* Name(Potion);
const char* Description(Potion);
inline constexpr int kPotionSlots = 3;
struct Player {
  int ascension = 0;
  Character character = Character::Ironclad;
  int PotionSlots() const { return kPotionSlots - (ascension >= 4); }
  int hp = 80, max_hp = 80, gold = 99, flower_turns = 0;
  int last_acquired = 0;
  vector<Copy> deck;
  void AddCard(Copy card) { deck.push_back(card.AsNew(last_acquired)); }
  vector<Relic> relics{Relic::Blood};
  vector<Potion> potions;
  bool Has(Relic r) const { return std::find(relics.begin(), relics.end(), r) != relics.end(); }
};

struct Power {
  string id;
  int amount;
  int ascended = 0;
};
struct Move {
  string id, name;
  int damage, hits, block, heal;
  vector<Power> powers;
  int ascended_damage = 0;
};
struct Monster {
  string id, name;
  int hp_min, hp_max;
  vector<Power> innate;
  vector<Move> moves;
  vector<int> cycle;
  int ascended_min = 0, ascended_max = 0;
};
struct Encounter {
  string id, name;
  Region region;
  Rank rank;
  // Each slot independently samples one species from its allowed alternatives.
  vector<vector<string>> formation;
};
const vector<Monster>& Bestiary();
const vector<Encounter>& Encounters();
const char* MonsterTip(const string& id);
const char* AncientName(int stage, int index);
const Monster& Species(const string& id, int ascension = 0);

struct Enemy {
  const Monster* model = nullptr;
  int hp = 0, max_hp = 0, block = 0, cursor = 0, strength = 0, ritual = 0;
  int weak = 0, vulnerable = 0, frail = 0, intangible = 0, slippery = 0;
  int thorns = 0, artifact = 0, asleep = 0, steam = 0, plow = 0, vigor = 0;
  int poison = 0;  // Stacks; dealt as damage at the start of the enemy's turn.
  int form = 0;
  int fuse = 0, lost_this_turn = 0, stunned = 0;
  bool broken = false, bursting = false, hit_this_turn = false, death_resolved = false;
  bool Alive() const { return hp > 0; }
};
enum class Outcome { Active, Won, Lost };
struct Fight {
  int ascension = 0;
  Character character = Character::Ironclad;
  Random rng;
  int turn = 1, hp = 0, max_hp = 0, energy = 3, block = 0;
  int strength = 0, dexterity = 0, weak = 0, vulnerable = 0, frail = 0;
  int thorns = 0, demon = 0, ringing = 0, constrict = 0, clay = 0, played = 0;
  int tangled = 0, smoggy = 0, skills_played = 0, flower_turns = 0;
  int sand = 0, chains = 0, cards_drawn = 0;
  int poison = 0;          // Self-poison stacks carried into the next turn.
  int venom = 0;           // 万毒归宗：每次施毒额外 +N 层。
  int symbiosis = 0;       // 共生：每次施毒额外 +N 层（代价是自损生命）。
  int undying = 0;         // 不死瘴：回合末随机施毒，自身毒伤 -N。
  int pandemic = 0;        // 瘟疫：敌人因毒死亡时向同伴传染。
  int poison_attackers = 0;  // 毒雾护体：本回合攻击你的敌人中毒 N 层。
  bool bound_played = false;
  bool draw_locked = false;
  int last_acquired = 0;
  vector<Copy> hand, draw, discard;
  bool last_play_discarded = false;  // Presentation of the most recently resolved play.
  vector<Enemy> foes;
  vector<Relic> relics;
  vector<Potion> potions;
  Outcome outcome = Outcome::Active;
  string last;
};
struct Action {
  enum Kind { Play, End, Drink } kind = End;
  int index = 0, target = -1;
};
Fight BeginFight(const Player&, const Encounter&, std::uint64_t seed);
int Cost(const Fight&, Copy);
bool Legal(const Fight&, Action);
// Optional damage totals by enemy slot; -1 marks a slot that was not hit.
bool Apply(Fight&, Action, vector<int>* enemy_damage = nullptr);
int Threat(const Fight&, const Enemy&);
string IntentText(const Fight&, const Enemy&);
string EnemyStatus(const Enemy&);
Action Suggest(const Fight&);

inline constexpr int kRows = 15, kColumns = 7;
struct Node {
  bool exists = false;
  Room room = Room::Battle;
  vector<int> next;
};
using Map = std::array<std::array<Node, kColumns>, kRows>;
Map GenerateMap(Random&, int rows = kRows, int ascension = 0);

enum class Screen { Neow, Map, Fight, Reward, Event, Rest, Shop, Treasure, SelectCard, Won, Lost };
enum class Effect {
  Gold,
  Hp,
  MaxHp,
  HealFull,
  Card,
  Relic,
  Upgrade,
  Remove,
  Transform,
  RandomUpgrade,
  Potion,
  SpecificRelic,
  SellPotion,
  Fuse,
  Downgrade,
  Duplicate,
  RandomCard,
  PowerCard,
  ZeroCard,
  RandomGold,
  Deeper,
  Train,
  Battle
};
struct Change {
  Effect type;
  int n = 0;
};
struct Choice {
  string title, detail;
  vector<Change> changes;
};
struct EventRequirements {
  int hp = 0, gold = 0, stage = 1;
};
struct Event {
  Region region;
  string name, story;
  vector<Choice> choices;
  bool shared = false;
  EventRequirements requires_entry{};
};
const vector<Event>& Events();

struct BattleLoot {
  int gold = 0, healed = 0;
  Relic relic = Relic::Count;
  Potion potion = Potion::Count;
};
struct Run {
  BattleLoot loot;
  const Encounter* second_boss = nullptr;
  std::uint64_t seed = 0;
  Region region = Region::Grove, origin = Region::Grove;
  int stage = 1, ancient = 0, rare_offset = -5, potion_odds = 40;
  std::array<int, 3> unknown{10, 2, 3};
  std::array<bool, 3> upgrades{};
  int chest_gold = 0, selections_left = 0;
  int sale = 0, event_page = 0, training = 0;
  vector<int> prices;
  vector<Relic> shelf_relics;
  vector<Potion> shelf_potions;
  Random rng;
  Map map{};
  Player player;
  Screen screen = Screen::Neow;
  int row = -1, col = -1, battles = 0, elites = 0, normal_rooms = 0, removals = 0;
  const Encounter* boss = nullptr;
  const Encounter* encounter = nullptr;
  const Event* event = nullptr;
  vector<int> path;
  vector<string> used_events, used_encounters;
  Room actual = Room::Battle;
  Fight fight;
  vector<Card> offer;
  std::array<bool, 14> sold{};
  Relic prize = Relic::Vajra;
  Effect selection = Effect::Upgrade;
  Screen after_selection = Screen::Map;
  string last;
};
constexpr int kMaxAscension = 10;
Region StartingRegion(std::uint64_t seed);
const char* AscensionName(int level);
const char* AscensionRule(int level);
Run Start(std::uint64_t seed, int ascension = 0, Character who = Character::Ironclad);
Run Start(std::uint64_t, Region, int ascension = 0, Character who = Character::Ironclad);
vector<int> Reachable(const Run&);
bool Travel(Run&, int column);
bool CombatAction(Run&, Action, vector<int>* enemy_damage = nullptr);
vector<Choice> Choices(const Run&);
bool Enabled(const Run&, int index);
bool Choose(Run&, int index);
int Floor(const Run&);
}  // namespace act
