#include "chapter/combat_flow.h"
#include "chapter/valley.h"

namespace act {
namespace {
bool Has(const Fight& f, Relic r) {
  return std::find(f.relics.begin(), f.relics.end(), r) != f.relics.end();
}
bool Is(const Enemy& e, const char* id) { return e.model->id == id; }
int Innate(const Enemy& e, const char* id) {
  for (const auto& p : e.model->innate)
    if (p.id == id) return p.amount;
  return 0;
}
bool Skill(Card c) {
  return c == Card::Defend || c == Card::Shrug || c == Card::BloodWall || c == Card::Bloodletting ||
         c == Card::Trance || c == Card::Barrier || c == Card::Impervious || c == Card::Offering ||
         c == Card::Enlightenment || c == Card::Metamorphosis || c == Card::Finesse ||
         c == Card::Strategy || c == Card::Scrawl || c == Card::UltimateDefend;
}
Enemy CreateEnemy(Fight& f, const string& id, bool fixed_mountain = false) {
  Enemy e;
  e.model = fixed_mountain ? FixedMountainSpecies(id) : nullptr;
  if (!e.model) e.model = &Species(id, f.ascension);
  e.hp = e.max_hp = e.model->hp_min + f.rng.Below(e.model->hp_max - e.model->hp_min + 1);
  e.slippery = Innate(e, "SLIPPERY");
  e.artifact = Innate(e, "ARTIFACT");
  e.asleep = Innate(e, "ASLEEP");
  e.block = Innate(e, "PLATING");
  return e;
}
const Move& NamedMove(const Enemy& e, const char* id) {
  for (const auto& move : e.model->moves)
    if (move.id == id) return move;
  return e.model->moves.front();
}
constexpr int kBreathPerPlayer = 12;
struct PartyCounter {
  Move guard;
  int breath;
  string guard_hint, charge_hint, inhale_hint, breath_hint;
};
// These bosses have fixed base HP. Match the exact host rounding so the size
// stays constant when a player is downed. Legacy fixed-map replays use their
// own catalogs and preserve the original guard and interruption requirements.
const PartyCounter* PartyCounterFor(const Enemy& e) {
  if (e.max_hp <= e.model->hp_max || e.model != ValleySpecies(e.model->id)) return nullptr;
  // Stable references for NextMove and BossCounterHint across simultaneous rooms.
  static const auto counters = [] {
    std::array<PartyCounter, 3> result;
    const auto& guard = NamedMove(Enemy{ValleySpecies("ICE_WARDEN")}, "WARDEN_GUARD");
    for (int n = 2; n <= 4; ++n) {
      auto& c = result[n - 2];
      c.guard = guard;
      c.guard.block *= n;
      c.breath = kBreathPerPlayer * n;
      const auto shield = std::to_string(c.guard.block);
      const auto damage = std::to_string(c.breath);
      c.guard_hint = "将获得 " + shield + " 点冰盾，下回合冲锋";
      c.charge_hint = "合力击破 " + shield + " 点冰盾可阻止冲锋";
      c.inhale_hint = "下回合合力打掉 " + damage + " 生命可打断龙息";
      c.breath_hint = "本回合合力打掉 " + damage + " 生命可打断龙息";
    }
    return result;
  }();
  for (int n = 2; n <= 4; ++n)
    if (e.max_hp == PartyEnemyMaxHp(e.model->hp_max, n)) return &counters[n - 2];
  return nullptr;
}
const Move& Intent(const Enemy& e) {
  static const Move stunned{"STUNNED", "晕眩", 0, 1, 0, 0, {}};
  if (e.stunned) return stunned;
  if (Is(e, "VALLEY_HORN") && e.hp * 2 <= e.max_hp) return e.model->moves[2];
  if (Is(e, "VALLEY_GUARD") && e.hp * 2 <= e.max_hp && e.cursor % 2 == 0)
    return NamedMove(e, "RIPOSTE");
  if (e.chase_mode && Is(e, "VALLEY_BARLOK")) {
    static const char* chase[]{"CHASE_RUSH", "RALLY", "CHASE_BRAND", "AXE"};
    return NamedMove(e, chase[e.cursor % 4]);
  }
  if (e.bursting) return NamedMove(e, e.fuse > 1 ? "ABOUT_TO_BLOW" : "EXPLODE");
  if (Is(e, "CEREMONIAL_BEAST")) {
    if (!e.broken) return NamedMove(e, e.cursor == 0 ? "STAMP" : "PLOW");
    static const char* order[]{"STUN", "BEAST_CRY", "STOMP", "CRUSH"};
    return NamedMove(e, order[e.cursor < 2 ? e.cursor : 2 + (e.cursor - 2) % 2]);
  }
  if (Is(e, "LAGAVULIN_MATRIARCH")) {
    if (e.asleep) return NamedMove(e, "SLEEP");
    static const char* order[]{"SLASH", "DISEMBOWEL", "SLASH2", "SOUL_SIPHON"};
    return NamedMove(e, order[e.cursor % 4]);
  }
  if (Is(e, "TERROR_EEL") && e.broken && e.cursor < 2)
    return NamedMove(e, e.cursor == 0 ? "STUN" : "TERROR");
  if (Is(e, "TEST_SUBJECT")) {
    if (e.form && e.cursor == 0) return NamedMove(e, "RESPAWN");
    const char* moves[]{"BITE", "SKULL_BASH", e.form == 2 ? "PHASE3_LACERATE" : "MULTI_CLAW",
                        e.form == 2 ? "BIG_POUNCE" : "BURNING_GROWL"};
    return NamedMove(e, moves[(e.cursor - (e.form ? 1 : 0)) % 4]);
  }
  if (Is(e, "THE_INSATIABLE") && e.cursor > 0) {
    const char* moves[]{"THRASH", "LUNGING_BITE", "SALIVATE", "THRASH_MOVE_2"};
    return NamedMove(e, moves[(e.cursor - 1) % 4]);
  }
  const auto& cycle = e.model->cycle;
  int index = e.cursor % static_cast<int>(cycle.size());
  if (e.cursor > 0) {
    if (Is(e, "CALCIFIED_CULTIST") || Is(e, "DAMP_CULTIST")) return NamedMove(e, "DARK_STRIKE");
    if (Is(e, "WATERFALL_GIANT") || Is(e, "FUZZY_WURM_CRAWLER") || Is(e, "FOGMOG"))
      index = 1 + (e.cursor - 1) % (static_cast<int>(cycle.size()) - 1);
    if (Is(e, "BYGONE_EFFIGY") && e.cursor > 1) index = 2 + (e.cursor - 2) % 3;
  }
  const Move& planned = e.model->moves[cycle[index]];
  // Resolve the telegraphed attack from the shared enemy state each time
  // the UI or rules ask. Removing the last shield point cancels the ram.
  // The breath check deliberately counts HP loss, not absorbed damage.
  if (planned.id == "WARDEN_GUARD") {
    if (const auto* party = PartyCounterFor(e)) return party->guard;
  }
  if (planned.id == "WARDEN_CHARGE" && e.block == 0) return NamedMove(e, "WARDEN_STUMBLE");
  if (planned.id == "DRAGON_BREATH") {
    const auto* party = PartyCounterFor(e);
    if (e.lost_this_turn >= (party ? party->breath : kBreathPerPlayer))
      return NamedMove(e, "DRAGON_CHOKE");
  }
  return planned;
}
void Draw(Fight& f, int count) {
  if (f.draw_locked) return;
  for (int i = 0; i < count && f.hand.size() < 10; ++i) {
    if (f.draw.empty()) {
      if (f.discard.empty()) break;
      f.draw.swap(f.discard);
      f.rng.Shuffle(f.draw);
    }
    auto card = f.draw.back();
    if (++f.cards_drawn <= f.chains) card.bound = true;
    f.hand.push_back(card);
    f.draw.pop_back();
  }
}
void HurtPlayer(Fight& f, int amount) {
  if (amount <= 0) return;
  f.hp = std::max(0, f.hp - amount);
  if (Has(f, Relic::Clay)) f.clay += 3;
}
int Absorb(int& block, int amount) {
  const int used = std::min(block, amount);
  block -= used;
  return amount - used;
}
void DamageEnemy(Fight& f, Enemy& e, int amount, vector<int>* totals) {
  int before = e.hp;
  if (e.bursting || !e.Alive() || amount <= 0) return;
  if (e.intangible) amount = std::min(amount, 1);
  int damage = Absorb(e.block, amount);
  if (damage > 0 && e.slippery) {
    damage = 1;
    --e.slippery;
  }
  int cap = Innate(e, "HARDENED_SHELL");
  if (cap) damage = std::min(damage, std::max(0, cap - e.lost_this_turn));
  e.lost_this_turn += damage;
  e.hp = std::max(0, e.hp - damage);
  if (!e.hit_this_turn) e.block += Innate(e, "SKITTISH");
  e.hit_this_turn = true;
  if (damage > 0 && e.asleep) {
    e.asleep = 0;
    e.cursor = 0;
  }
  if (e.plow > 0 && e.hp <= e.plow) {
    e.plow = 0;
    e.broken = true;
    e.strength = 0;
    e.cursor = 0;
  }
  if (Is(e, "TERROR_EEL") && !e.broken && e.hp <= e.max_hp / 2) {
    e.broken = true;
    e.cursor = 0;
  }
  if (e.hp == 0 && Is(e, "WATERFALL_GIANT")) {
    e.bursting = true;
    e.fuse = 2;
    e.hp = 1;
  }
  if (totals) {
    auto slot = static_cast<size_t>(&e - f.foes.data());
    if (totals->size() <= slot) totals->resize(slot + 1, -1);
    (*totals)[slot] = std::max(0, (*totals)[slot]) + before - e.hp;
  }
}
void Result(Fight& f) {
  // The Kin followers and the fog's gas bomb retreat with their leader.
  if (!f.foes.front().Alive() &&
      (Is(f.foes.front(), "KIN_PRIEST") || Is(f.foes.front(), "LIVING_FOG") ||
       Is(f.foes.front(), "QUEEN") || Is(f.foes.front(), "FOGMOG"))) {
    for (auto& e : f.foes) e.hp = 0;
  }
  for (int i = 0, n = static_cast<int>(f.foes.size()); i < n; ++i) {
    if (f.foes[i].Alive() || f.foes[i].death_resolved) continue;
    auto& dead = f.foes[i];
    dead.death_resolved = true;
    if (Is(dead, "TEST_SUBJECT") && dead.form < 2) {
      int stage = dead.form + 1;
      dead = CreateEnemy(f, "TEST_SUBJECT");
      dead.form = stage;
      dead.hp = dead.max_hp =
          stage == 1 ? (f.ascension >= 8 ? 212 : 200) : (f.ascension >= 8 ? 313 : 300);
      continue;
    }
    if (Innate(dead, "CRAB_RAGE"))
      for (auto& ally : f.foes)
        if (ally.Alive()) {
          ally.strength += 6;
          ally.block += 99;
        }
    if (Is(dead, "CORPSE_SLUG"))
      for (auto& ally : f.foes)
        if (ally.Alive() && Is(ally, "CORPSE_SLUG")) {
          ally.stunned = 1;
          ++ally.strength;
        }
    if (Is(dead, "GREMLIN_MERC")) {
      dead = CreateEnemy(f, "SNEAKY_GREMLIN");
      f.foes.push_back(CreateEnemy(f, "FAT_GREMLIN"));
    } else if (Is(dead, "PHROG_PARASITE")) {
      const int count = Innate(dead, "INFESTED");
      dead = CreateEnemy(f, "WRIGGLER");
      for (int j = 1; j < count; ++j) f.foes.push_back(CreateEnemy(f, "WRIGGLER"));
    }
  }
  if (f.hp <= 0)
    f.outcome = Outcome::Lost;
  else if (std::none_of(f.foes.begin(), f.foes.end(), [](const Enemy& e) { return e.Alive(); }))
    f.outcome = Outcome::Won;
}
int Modified(int base, int strength, int weak, int vulnerable) {
  int n = std::max(0, base + strength);
  if (weak) n = n * 3 / 4;
  if (vulnerable) n = n * 3 / 2;
  return n;
}
int HitSize(const Fight& f, const Enemy& e) {
  const auto& m = Intent(e);
  if (e.bursting) return e.fuse > 1 ? 0 : e.steam;
  if (m.id == "PRESSURE_GUN") return std::max(1, e.steam / 2);
  if (m.id == "SIPHON") return 6;
  if (!m.damage) return 0;
  return Modified(m.damage, e.strength + e.vigor, e.weak, f.vulnerable);
}
void Debuff(Enemy& e, int& status, int amount) {
  if (e.artifact > 0)
    --e.artifact;
  else
    status += amount;
}
void Attack(Fight& f, int target, int base, int hits, vector<int>* totals) {
  Enemy& e = f.foes[target];
  for (int i = 0; i < hits && e.Alive() && !e.bursting && f.hp > 0; ++i) {
    int damage = Modified(base, f.strength, f.weak, e.vulnerable);
    if (Innate(e, "SLOW")) damage = damage * (10 + std::max(0, f.played - 1)) / 10;
    DamageEnemy(f, e, damage, totals);
    HurtPlayer(f, Absorb(f.block, e.thorns));
  }
}
void Guard(Fight& f, int base) {
  int n = std::max(0, base + f.dexterity);
  f.block += f.frail ? n * 3 / 4 : n;
}
void ApplyPower(Fight& f, Enemy& e, const Power& p) {
  const auto& id = p.id;
  if (id == "STRENGTH")
    e.strength += p.amount;
  else if (id == "RITUAL")
    e.ritual += p.amount;
  else if (id == "VULNERABLE")
    f.vulnerable += p.amount;
  else if (id == "WEAK")
    f.weak += p.amount;
  else if (id == "FRAIL")
    f.frail += p.amount;
  else if (id == "INTANGIBLE")
    e.intangible += p.amount;
  else if (id == "THORNS")
    e.thorns += p.amount;
  else if (id == "VIGOR")
    e.vigor += p.amount;
  else if (id == "RINGING")
    f.ringing = p.amount;
  else if (id == "CONSTRICT")
    f.constrict += p.amount;
  else if (id == "STEAM_ERUPTION")
    e.steam += p.amount;
  else if (id == "PLOW")
    e.plow = p.amount;
  else if (id == "TANGLED")
    f.tangled = 2;
  else if (id == "SMOGGY")
    f.smoggy = std::max(1, p.amount);
}
void EnemyTurn(Fight& f, Enemy& e, vector<int>* totals) {
  const auto& m = Intent(e);
  if (e.stunned) {
    --e.stunned;
    return;
  }
  if (e.bursting && e.fuse > 1) {
    --e.fuse;
    return;
  }
  const int hit = HitSize(f, e);
  const bool was_asleep = e.asleep > 0;
  const int old_cursor = e.cursor;
  e.block = 0;
  e.strength += e.ritual;
  if (e.intangible) --e.intangible;
  if (hit) e.vigor = 0;
  for (int i = 0; i < m.hits && f.hp > 0 && e.Alive(); ++i) {
    if (hit <= 0) break;
    const int dealt = Absorb(f.block, hit);
    HurtPlayer(f, dealt);
    if (dealt > 0 && Is(e, "TEST_SUBJECT") && e.form == 1)
      f.discard.push_back(Copy{Card::Wound}.AsNew(f.last_acquired));
    if (dealt > 0) e.strength += Innate(e, "SUCK");
    if (m.id == "SIPHON") e.hp = std::min(e.max_hp, e.hp + dealt);
    DamageEnemy(f, e, f.thorns + (Has(f, Relic::Scales) ? 3 : 0), totals);
  }
  if (!e.Alive()) return;
  if (m.id == "EXPLODE" || m.id == "FLEE") {
    e.hp = 0;
    return;
  }
  if (m.id == "LIQUIFY_GROUND" && !f.sand) {
    f.sand = 4;
    for (int i = 0; i < 3; ++i)
      f.draw.insert(f.draw.begin() + f.rng.Below(int(f.draw.size()) + 1),
                    Copy{Card::Escape}.AsNew(f.last_acquired));
    for (int i = 0; i < 3; ++i) f.discard.push_back(Copy{Card::Escape}.AsNew(f.last_acquired));
  }
  if (m.id == "PUPPET_STRINGS") f.chains = 3;
  if (m.id == "CURSE_OF_KNOWLEDGE")
    f.discard.push_back(Copy{Card::Disintegrate}.AsNew(f.last_acquired));
  if (m.id == "INCREASING_INTENSITY") e.strength += 3;
  e.strength += Innate(e, "TERRITORIAL");
  e.block += m.block;
  e.hp = std::min(e.max_hp, e.hp + m.heal);
  if (e.weak) --e.weak;
  if (e.vulnerable) --e.vulnerable;
  for (const auto& p : m.powers) ApplyPower(f, e, p);
  if (m.id == "SOUL_SIPHON") {
    --f.strength;
    --f.dexterity;
  }
  if (m.id == "BECKON" || m.id == "DISMEMBER" || m.id == "STICKY_SHOT" || m.id == "INFECT" ||
      m.id == "DISEASE_BITE")
    f.discard.push_back(Copy{Card::Wound}.AsNew(f.last_acquired));
  if (was_asleep) {
    if (e.asleep > 0 && --e.asleep > 0) e.block = 12;
    e.cursor = 0;
  } else if (old_cursor == e.cursor)
    ++e.cursor;
}
void Flower(Fight& f) {
  if (!Has(f, Relic::HappyFlower)) return;
  f.flower_turns = (f.flower_turns + 1) % 3;
  if (!f.flower_turns) ++f.energy;
}
void EndTurn(Fight& f, vector<int>* totals) {
  const auto previous = flow::CloseHand(f);
  for (int i = 0, n = static_cast<int>(f.foes.size()); i < n && f.outcome == Outcome::Active; ++i)
    flow::ResolveEnemy(f, i, totals);
  flow::OpenHand(f, previous);
}
}  // namespace

flow::HandEnd flow::CloseHand(Fight& f) {
  const int old_hp = f.hp;
  if (f.sand > 0 && --f.sand == 0) f.hp = 0;
  for (auto c : f.hand) {
    if (c.kind == Card::Disintegrate || c.kind == Card::Decay)
      HurtPlayer(f, Absorb(f.block, c.kind == Card::Decay ? 2 : 6));
    if (c.kind == Card::BadLuck) HurtPlayer(f, 13);
  }
  for (auto* pile : {&f.hand, &f.draw, &f.discard})
    for (auto& card : *pile) {
      card.bound = false;
      card.turn_cost = -1;
    }
  f.cards_drawn = 0;
  f.bound_played = false;
  for (auto card : f.hand)
    if (card.kind != Card::AscendersBane) f.discard.push_back(card);
  f.hand.clear();
  if (!f.block) f.block = (Has(f, Relic::Orichalcum) ? 6 : 0) + (Has(f, Relic::FakeSteel) ? 3 : 0);
  HurtPlayer(f, Absorb(f.block, f.constrict));
  if (f.weak) --f.weak;
  // Vulnerable still modifies the incoming attack; new stacks start next turn.
  const bool had_vulnerable = f.vulnerable > 0;
  if (f.frail) --f.frail;
  if (f.tangled) --f.tangled;
  if (f.smoggy) --f.smoggy;
  f.ringing = 0;
  return {old_hp, had_vulnerable};
}

void flow::ResolveEnemy(Fight& f, int index, vector<int>* totals) {
  auto& e = f.foes[index];
  if (!e.Alive()) {
    if (Is(e, "EYE_WITH_TEETH") && f.foes.front().Alive()) e = CreateEnemy(f, e.model->id);
    return;
  }
  EnemyTurn(f, e, totals);
  Result(f);
}

void flow::OpenHand(Fight& f, HandEnd previous) {
  if (previous.was_vulnerable) --f.vulnerable;
  Result(f);
  f.last = "敌方行动结束，损失 " + std::to_string(previous.hp_before - f.hp) + " 生命";
  if (f.outcome != Outcome::Active) return;
  ++f.turn;
  f.block = f.clay;
  f.clay = f.thorns = f.played = f.skills_played = 0;
  for (auto& e : f.foes) {
    e.hit_this_turn = false;
    e.lost_this_turn = 0;
  }
  f.energy = 3;
  Flower(f);
  f.strength += f.demon;
  f.draw_locked = false;
  Draw(f, 5);
}

Fight BeginFight(const Player& p, const Encounter& enc, std::uint64_t seed,
                 bool fixed_mountain) {
  Fight f;
  f.rng.state = seed;
  f.ascension = p.ascension;
  f.hp = std::min(p.max_hp, p.hp + (p.Has(Relic::BloodVial) ? 2 : 0));
  f.max_hp = p.max_hp;
  f.relics = p.relics;
  f.potions = p.potions;
  f.flower_turns = p.flower_turns;
  Flower(f);
  f.last_acquired = p.last_acquired;
  f.draw = p.deck;
  f.rng.Shuffle(f.draw);
  for (const auto& slot : enc.formation) {
    const int choice = f.rng.Below(static_cast<int>(slot.size()));
    Enemy e = CreateEnemy(f, slot[choice], fixed_mountain);
    if (!f.foes.empty() && e.model == f.foes.back().model)
      e.cursor = static_cast<int>(f.foes.size()) % static_cast<int>(e.model->cycle.size());
    if (p.Has(Relic::Marble)) Debuff(e, e.vulnerable, 1);
    f.foes.push_back(e);
  }
  if (p.Has(Relic::Vajra)) ++f.strength;
  if (p.Has(Relic::Anchor)) f.block += 10;
  if (p.Has(Relic::FakeAnchor)) f.block += 4;
  if (p.Has(Relic::Lantern)) ++f.energy;
  Draw(f, 5 + (p.Has(Relic::Bag) ? 2 : 0) - (p.Has(Relic::BigMushroom) ? 2 : 0));
  if (p.Has(Relic::RoyalPoison)) {
    HurtPlayer(f, 4);
    Result(f);
  }
  f.last = "先选择目标，再出牌";
  return f;
}
const Move& NextMove(const Enemy& e) { return Intent(e); }
const char* BossCounterHint(const Enemy& e) {
  if (!e.model || !e.Alive() || (!Is(e, "ICE_WARDEN") && !Is(e, "FORGE_DRAGON"))) return "";
  const auto& id = NextMove(e).id;
  if (const auto* party = PartyCounterFor(e)) {
    if (id == "WARDEN_GUARD") return party->guard_hint.c_str();
    if (id == "WARDEN_CHARGE") return party->charge_hint.c_str();
    if (id == "DRAGON_INHALE") return party->inhale_hint.c_str();
    if (id == "DRAGON_BREATH") return party->breath_hint.c_str();
  }
  if (id == "WARDEN_GUARD") return "门兽蓄势，下回合将冲锋";
  if (id == "WARDEN_CHARGE") return "本回合击破冰盾可阻止冲锋";
  if (id == "WARDEN_STUMBLE") return "冰盾已破，冲锋落空";
  if (id == "DRAGON_INHALE") return "火龙吸气，下回合将喷火";
  if (id == "DRAGON_BREATH") return "本回合打掉 12 生命可打断龙息";
  if (id == "DRAGON_CHOKE") return "龙息已打断";
  return "";
}
int Threat(const Fight& f, const Enemy& e) {
  return e.Alive() ? HitSize(f, e) * Intent(e).hits : 0;
}
string IntentText(const Fight& f, const Enemy& e) {
  if (!e.Alive()) return "已击败";
  const auto& m = Intent(e);
  string text = m.name;
  if (HitSize(f, e) > 0) {
    text += " " + std::to_string(HitSize(f, e));
    if (m.hits > 1) text += "×" + std::to_string(m.hits);
  } else if (m.block)
    text += " 盾" + std::to_string(m.block);
  if (m.id == "DRAGON_BREATH") {
    if (const auto* party = PartyCounterFor(e))
      text += " · 打断 " + std::to_string(e.lost_this_turn) + "/" + std::to_string(party->breath);
  }
  return text;
}
string EnemyStatus(const Enemy& e) {
  string s;
  auto add = [&](const char* name, int n) {
    if (n) s += string(name) + std::to_string(n) + " ";
  };
  add("盾", e.block);
  add("力", e.strength);
  add("易伤", e.vulnerable);
  add("弱", e.weak);
  add("滑", e.slippery);
  add("无实体", e.intangible);
  add("沉睡", e.asleep);
  add("犁", e.plow);
  add("蒸汽", e.steam);
  add("刺", e.thorns);
  add("人工", e.artifact);
  return s;
}
int Cost(const Fight& f, Copy c) {
  if (c.turn_cost >= 0) return c.turn_cost;
  if (c.combat_cost >= 0) return c.combat_cost;
  if (c.kind == Card::Scrawl && c.plus) return 0;
  if (c.kind == Card::Escape) return 1 + c.extra_cost;
  const auto& def = Def(c.kind);
  return def.cost >= 0 && f.tangled && def.aim != Aim::None ? def.cost + 1 : def.cost;
}
bool CanSelect(const Fight& f, Action a) {
  if (f.outcome != Outcome::Active) return false;
  if (a.kind == Action::End) return true;
  if (a.kind == Action::Drink) {
    if (a.index < 0 || a.index >= int(f.potions.size())) return false;
    return f.potions[a.index] != Potion::Fire ||
           (a.target >= 0 && a.target < int(f.foes.size()) && f.foes[a.target].Alive() &&
            !f.foes[a.target].bursting);
  }
  if (a.index < 0 || a.index >= static_cast<int>(f.hand.size()) || (f.ringing && f.played > 0))
    return false;
  const auto& d = Def(f.hand[a.index].kind);
  if (f.played >= 3 &&
      std::any_of(f.hand.begin(), f.hand.end(), [](Copy c) { return c.kind == Card::Normality; }))
    return false;
  if (f.hand[a.index].bound && f.bound_played) return false;
  if (d.cost == 99) return false;
  if (f.smoggy && f.skills_played > 0 && Skill(f.hand[a.index].kind)) return false;
  return d.aim != Aim::Enemy || (a.target >= 0 && a.target < static_cast<int>(f.foes.size()) &&
                                 f.foes[a.target].Alive() && !f.foes[a.target].bursting);
}
bool Legal(const Fight& f, Action a) {
  return CanSelect(f, a) && (a.kind != Action::Play || Cost(f, f.hand[a.index]) <= f.energy);
}
bool Apply(Fight& f, Action a, vector<int>* totals) {
  if (totals) totals->clear();
  if (!Legal(f, a)) return false;
  if (a.kind == Action::End) {
    EndTurn(f, totals);
    return true;
  }
  if (a.kind == Action::Drink) {
    const auto p = f.potions[a.index];
    switch (p) {
      case Potion::Fire:
        DamageEnemy(f, f.foes[a.target], 20, totals);
        break;
      case Potion::Explosive:
        for (auto& foe : f.foes) DamageEnemy(f, foe, 10, totals);
        break;
      case Potion::Block:
        f.block += 12;
        break;
      case Potion::Strength:
        f.strength += 2;
        break;
      case Potion::Energy:
        f.energy += 2;
        break;
      case Potion::Swift:
        Draw(f, 3);
        break;
    }
    f.potions.erase(f.potions.begin() + a.index);
    f.last = string("使用了") + Name(p);
    Result(f);
    return true;
  }
  Copy card = f.hand[a.index];
  if (card.bound) f.bound_played = true;
  const int u = card.plus ? 1 : 0, x = f.energy;
  const int cost = Cost(f, card);
  f.energy -= cost < 0 ? x : cost;
  ++f.played;
  if (Skill(card.kind)) ++f.skills_played;
  f.hand.erase(f.hand.begin() + a.index);
  // A played card enters discard after its own draw/reshuffle has finished.
  bool discard = true;
  auto hit = [&](int n, int count = 1) { Attack(f, a.target, n, count, totals); };
  switch (card.kind) {
    case Card::Impervious:
      Guard(f, 30 + 10 * u);
      discard = false;
      break;
    case Card::Offering:
      HurtPlayer(f, 6);
      f.energy += 2;
      Draw(f, 3 + 2 * u);
      discard = false;
      break;
    case Card::FiendFire: {
      int count = int(f.hand.size());
      f.hand.clear();
      hit(7 + 3 * u, count);
      discard = false;
      break;
    }
    case Card::Finesse:
      Guard(f, 4 + 3 * u);
      Draw(f, 1);
      break;
    case Card::Flash:
      hit(5 + 3 * u);
      Draw(f, 1);
      break;
    case Card::Strategy:
      Draw(f, 3 + u);
      discard = false;
      break;
    case Card::Scrawl:
      Draw(f, 10);
      discard = false;
      break;
    case Card::Enlightenment:
      for (auto& c : f.hand)
        if (Def(c.kind).cost != 99 && Cost(f, c) > 1) {
          if (u)
            c.combat_cost = 1;
          else
            c.turn_cost = 1;
        }
      discard = false;
      break;
    case Card::Metamorphosis: {
      vector<Card> pool;
      for (auto k : RewardPool())
        if (Def(k).aim != Aim::None) pool.push_back(k);
      for (int j = 0; j < 3 + 2 * u; ++j) {
        Copy made{pool[f.rng.Below(int(pool.size()))]};
        made.combat_cost = 0;
        f.draw.insert(f.draw.begin() + f.rng.Below(int(f.draw.size()) + 1),
                      made.AsNew(f.last_acquired));
      }
      discard = false;
      break;
    }
    case Card::Escape:
      ++f.sand;
      ++card.extra_cost;
      break;
    case Card::UltimateStrike:
      hit(14 + 6 * u);
      break;
    case Card::UltimateDefend:
      Guard(f, 11 + 4 * u);
      break;
    case Card::Exterminate:
      for (int i = 0; i < int(f.foes.size()); ++i) Attack(f, i, 3 + u, 4, totals);
      break;
    case Card::Squash:
      hit(10 + 2 * u);
      Debuff(f.foes[a.target], f.foes[a.target].vulnerable, 2 + u);
      break;
    case Card::Strike:
      hit(6 + 3 * u);
      break;
    case Card::Defend:
      Guard(f, 5 + 3 * u);
      break;
    case Card::Bash:
      hit(8 + 2 * u);
      Debuff(f.foes[a.target], f.foes[a.target].vulnerable, 2 + u);
      break;
    case Card::Anger:
      hit(6 + 2 * u);
      f.discard.push_back(card.AsNew(f.last_acquired));
      break;
    case Card::Pommel:
      hit(9 + u);
      Draw(f, 1 + u);
      break;
    case Card::Shrug:
      Guard(f, 8 + 3 * u);
      Draw(f, 1);
      break;
    case Card::Twin:
      hit(5 + 2 * u, 2);
      break;
    case Card::IronWave:
      Guard(f, 5 + 2 * u);
      hit(5 + 2 * u);
      break;
    case Card::Thunderclap:
    case Card::Breakthrough:
    case Card::Whirlwind:
      if (card.kind == Card::Breakthrough) HurtPlayer(f, 1);
      for (int i = 0; i < static_cast<int>(f.foes.size()); ++i)
        if (f.foes[i].Alive()) {
          if (card.kind == Card::Breakthrough) Attack(f, i, 9 + 4 * u, 1, totals);
          if (card.kind == Card::Whirlwind)
            Attack(f, i, 5 + 3 * u, std::max(0, x - (f.tangled ? 1 : 0)), totals);
          if (card.kind == Card::Thunderclap) {
            Attack(f, i, 4 + 3 * u, 1, totals);
            Debuff(f.foes[i], f.foes[i].vulnerable, 1);
          }
        }
      break;
    case Card::Uppercut:
      hit(13);
      Debuff(f.foes[a.target], f.foes[a.target].weak, 1 + u);
      Debuff(f.foes[a.target], f.foes[a.target].vulnerable, 1 + u);
      break;
    case Card::Inflame:
      f.strength += 2 + u;
      discard = false;
      break;
    case Card::BloodWall:
      HurtPlayer(f, 2);
      Guard(f, 16 + 4 * u);
      break;
    case Card::Bloodletting:
      HurtPlayer(f, 3);
      f.energy += 2 + u;
      break;
    case Card::Bludgeon:
      hit(32 + 10 * u);
      break;
    case Card::Barrier:
      Guard(f, 12 + 4 * u);
      f.thorns += 4 + 2 * u;
      break;
    case Card::Trance:
      Draw(f, 3 + u);
      f.draw_locked = true;
      break;
    case Card::DemonForm:
      f.demon += 3 + u;
      discard = false;
      break;
    default:
      break;
  }
  if (Has(f, Relic::LostWisp) && (card.kind == Card::DemonForm || card.kind == Card::Inflame))
    for (auto& e : f.foes)
      if (e.Alive()) DamageEnemy(f, e, 8, totals);
  f.last_play_discarded = discard;
  if (discard) f.discard.push_back(card);
  Result(f);
  f.last =
      Name(card) + (Def(card.kind).aim == Aim::Enemy ? " → " + f.foes[a.target].model->name : "");
  return true;
}
}  // namespace act
