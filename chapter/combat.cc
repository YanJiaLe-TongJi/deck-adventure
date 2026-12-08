#include "chapter/model.h"
#define POISON_TRACE 1

#include "chapter/poison_bridge.h"
#include "chapter/poison_cards.h"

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
  if (c == Card::MiasmicWard || c == Card::ToxicBlood || c == Card::Symbiosis) return true;
  return c == Card::Defend || c == Card::Shrug || c == Card::BloodWall || c == Card::Bloodletting ||
         c == Card::Trance || c == Card::Barrier || c == Card::Impervious || c == Card::Offering ||
         c == Card::Enlightenment || c == Card::Metamorphosis || c == Card::Finesse ||
         c == Card::Strategy || c == Card::Scrawl || c == Card::UltimateDefend;
}
Enemy CreateEnemy(Fight& f, const string& id) {
  Enemy e;
  e.model = &Species(id, f.ascension);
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
const Move& Intent(const Enemy& e) {
  static const Move stunned{"STUNNED", "晕眩", 0, 1, 0, 0, {}};
  if (e.stunned) return stunned;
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
  return e.model->moves[cycle[index]];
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
  const int old_hp = f.hp;
  if (f.sand > 0 && --f.sand == 0) f.hp = 0;
  for (auto c : f.hand) {
    if (c.kind == Card::Disintegrate || c.kind == Card::Decay)
      HurtPlayer(f, Absorb(f.block, c.kind == Card::Decay ? 2 : 6));
    if (c.kind == Card::BadLuck) HurtPlayer(f, 13);
    // 毒疮：留在手里就继续往自己身上灌毒。状态牌的代价延迟到回合末兑现。
    if (c.kind == Card::PoisonBoil) f.poison += 2;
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
  // 自身毒：发作在自己回合末，先于敌人行动。走的是"发作"管道，
  // 只按 block_percent 抵扣护盾，不吃 Absorb 的全额吸收。
  TickSelfPoison(f);
  if (f.weak) --f.weak;
  // Vulnerable still modifies the incoming attack; new stacks start next turn.
  const bool had_vulnerable = f.vulnerable > 0;
  if (f.frail) --f.frail;
  if (f.tangled) --f.tangled;
  if (f.smoggy) --f.smoggy;
  f.ringing = 0;
  // 敌方毒：在自己回合末、敌人行动之前发作。顺序很关键 ——
  // 毒先杀掉敌人，它这一回合就不会再出手；反过来玩家会白挨一刀。
  TickEnemyPoison(f);
  for (int i = 0, n = static_cast<int>(f.foes.size()); i < n && f.outcome == Outcome::Active; ++i) {
    auto& e = f.foes[i];
    if (!e.Alive()) {
      if (Is(e, "EYE_WITH_TEETH") && f.foes.front().Alive()) e = CreateEnemy(f, e.model->id);
      continue;
    }
    const int hp_before = f.hp;
    EnemyTurn(f, e, totals);
    // 毒雾护体：本回合真正打到你身上的敌人吃一层毒。
    if (f.hp < hp_before && f.poison_attackers > 0) PoisonEnemy(f, i, f.poison_attackers);
    Result(f);
  }
  if (had_vulnerable) --f.vulnerable;
  Result(f);
  f.last = "敌方行动结束，损失 " + std::to_string(old_hp - f.hp) + " 生命";
  if (f.outcome != Outcome::Active) return;
  ++f.turn;
  f.block = f.clay;
  f.clay = f.thorns = f.played = f.skills_played = 0;
  f.poison_attackers = 0;  // 毒雾护体只护这一回合
  for (auto& e : f.foes) {
    e.hit_this_turn = false;
    e.lost_this_turn = 0;
  }
  f.energy = 3;
  Flower(f);
  // 不死瘴：回合末随机向一名存活敌人施毒，且减免自身毒伤（减免在 TickSelfPoison 里）。
  TickUndyingMiasma(f);
  f.strength += f.demon;
  f.draw_locked = false;
  Draw(f, 5);
}
}  // namespace

Fight BeginFight(const Player& p, const Encounter& enc, std::uint64_t seed) {
  Fight f;
  f.rng.state = seed;
  f.ascension = p.ascension;
  f.character = p.character;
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
    Enemy e = CreateEnemy(f, slot[choice]);
    if (!f.foes.empty() && e.model == f.foes.back().model)
      e.cursor = static_cast<int>(f.foes.size()) % static_cast<int>(e.model->cycle.size());
    if (p.Has(Relic::Marble)) Debuff(e, e.vulnerable, 1);
    f.foes.push_back(e);
  }
  if (p.Has(Relic::Vajra)) ++f.strength;
  if (p.Has(Relic::Anchor)) f.block += 10;
  if (p.Has(Relic::FakeAnchor)) f.block += 4;
  if (p.Has(Relic::Lantern)) ++f.energy;
  // 瘴气之心：开战给全体上毒。放在抽牌前，毒层先落地，
  // 第一回合的"毒先发作"才不会漏掉这一场。
  if (p.Has(Relic::VenomHeart)) PoisonAllEnemies(f, 2);
  Draw(f, 5 + (p.Has(Relic::Bag) ? 2 : 0) - (p.Has(Relic::BigMushroom) ? 2 : 0));
  if (p.Has(Relic::RoyalPoison)) {
    HurtPlayer(f, 4);
    Result(f);
  }
  f.last = "先选择目标，再出牌";
  return f;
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
  // 毒排在易伤之后：两者都是"受伤放大类"状态，放一起便于玩家对读。
  add("毒", e.poison);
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
bool Legal(const Fight& f, Action a) {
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
  if (d.cost == 99 || Cost(f, f.hand[a.index]) > f.energy) return false;
  if (f.smoggy && f.skills_played > 0 && Skill(f.hand[a.index].kind)) return false;
  return d.aim != Aim::Enemy || (a.target >= 0 && a.target < static_cast<int>(f.foes.size()) &&
                                 f.foes[a.target].Alive() && !f.foes[a.target].bursting);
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
    // 毒系卡牌统一走数据表解释器：这里只有一份转发，加牌不用改战斗代码。
    case Card::Quench:
    case Card::VenomBlade:
    case Card::Miasma:
    case Card::Corrode:
    case Card::Distill:
    case Card::MiasmicWard:
    case Card::Catalyze:
    case Card::Detonate:
    case Card::VenomSpray:
    case Card::Plague:
    case Card::ToxicBlood:
    case Card::Symbiosis:
    case Card::Pandemic:
    case Card::VenomMastery:
    case Card::UndyingMiasma:
    case Card::PoisonBoil: {
      const PoisonCard poison_card = PoisonCard(int(card.kind) - int(Card::Quench));
      FightContext ctx(f);
      PlayCard(poison_card, card.plus, ctx, a.target);
      if (Spec(poison_card).exhaust) discard = false;
      break;
    }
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
      for (auto k : RewardPool(f.character))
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

// ---------------------------------------------------------------------------
// 战斗钩子 —— 毒子系统（poison_bridge.cc）通过这四个函数访问战斗内部。
//
// 为什么用钩子而不是把 Draw/HurtPlayer/DamageEnemy/Result 直接暴露：
// 这四个函数都在匿名命名空间里，是"只有本文件能改战斗状态"的封装。
// 毒子系统要复用它们，又不该把封装拆掉 —— 钩子就是那道窄门：
// 对外只多四个符号，对内仍然只有 combat.cc 能碰 Fight 的细节。
// ---------------------------------------------------------------------------
void HookDrawCards(Fight& f, int count) { Draw(f, count); }

void HookHurtPlayer(Fight& f, int amount) { HurtPlayer(f, amount); }

void HookResolveDeaths(Fight& f) { Result(f); }

void HookDamageEnemy(Fight& f, int index, int amount) {
  if (index < 0 || index >= int(f.foes.size())) return;
  DamageEnemy(f, f.foes[index], amount, nullptr);
}

}  // namespace act
