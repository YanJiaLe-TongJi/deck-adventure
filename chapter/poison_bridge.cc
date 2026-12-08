#include "chapter/poison_bridge.h"

#include <algorithm>
#include <string>

namespace act {

PoisonPolicy DefaultPoisonPolicy() {
  PoisonPolicy policy;
  policy.block_percent = 20;
  policy.decay_per_turn = 1;
  return policy;
}

ReapRule DefaultReapRule() {
  ReapRule rule;
  rule.hp_per_card = 4;
  rule.max_cards = 3;
  rule.min_hp_lost = 1;
  return rule;
}

// ---------------------------------------------------------------------------
// 毒伤管道
// ---------------------------------------------------------------------------
int ApplyPoisonDamage(Enemy& e, int amount, const char* source) {
  (void)source;
  if (amount <= 0 || !e.Alive() || e.bursting) return 0;

  // 无实体是绝对规则：任何来源的伤害都减到 1。毒也不例外。
  if (e.intangible) amount = std::min(amount, 1);

  // 有意不经过 Absorb(e.block, ...)：毒的护盾交互在 ComputePoisonTick 里
  // 已经按 PoisonPolicy::block_percent 处理过，这里再吸一次就是双重扣盾。
  const int before = e.hp;
  e.hp = std::max(0, e.hp - amount);
  return before - e.hp;
}

int PoisonEnemy(Fight& f, int index, int stacks) {
  if (stacks <= 0 || index < 0 || index >= int(f.foes.size())) return 0;
  Enemy& e = f.foes[index];
  if (!e.Alive()) return 0;
  // 人工制品挡掉一次施毒，这是仓库既有规则，毒不例外。
  if (e.artifact > 0) {
    --e.artifact;
    return 0;
  }
  e.poison += stacks;
  return stacks;
}

int PoisonAllEnemies(Fight& f, int stacks) {
  int applied = 0;
  for (int i = 0; i < int(f.foes.size()); ++i) applied += PoisonEnemy(f, i, stacks);
  return applied;
}

// ---------------------------------------------------------------------------
// FightContext：BattleContext 的仓库实现
// ---------------------------------------------------------------------------
int FightContext::EnemyCount() const { return int(f_.foes.size()); }

bool FightContext::EnemyAlive(int index) const {
  return index >= 0 && index < int(f_.foes.size()) && f_.foes[index].Alive();
}

PoisonStacks FightContext::EnemyPoison(int index) const {
  if (index < 0 || index >= int(f_.foes.size())) return PoisonStacks();
  return PoisonStacks(f_.foes[index].poison);
}

void FightContext::SetEnemyPoison(int index, PoisonStacks stacks) {
  if (index < 0 || index >= int(f_.foes.size())) return;
  f_.foes[index].poison = stacks.value();
}

void FightContext::DamageEnemy(int index, int amount) {
  if (!EnemyAlive(index)) return;
  // 卡牌直伤走正常管道（会触发荆棘/滑溜/苏醒），这是对的：
  // 毒刃的 5 点伤害是"砍"，只有毒的层数结算是"发作"。
  HookDamageEnemy(f_, index, amount);
  HookResolveDeaths(f_);
}

void FightContext::DamageAllEnemies(int amount) {
  for (int i = 0; i < EnemyCount(); ++i) DamageEnemy(i, amount);
}

void FightContext::GainBlock(int amount) {
  if (amount > 0) f_.block += amount;
}

void FightContext::LoseHp(int amount) {
  // 走既有 HurtPlayer：保留黏土遗物与后续连锁。
  HookHurtPlayer(f_, amount);
}

PoisonStacks FightContext::SelfPoison() const { return PoisonStacks(f_.poison); }

void FightContext::SetSelfPoison(PoisonStacks stacks) { f_.poison = stacks.value(); }

void FightContext::DrawCards(int count) { HookDrawCards(f_, count); }

const PoisonPolicy& FightContext::Policy() const {
  static const PoisonPolicy policy = DefaultPoisonPolicy();
  return policy;
}

int FightContext::NextRandom(int bound) {
  // 必须用战斗种子：两端同种子必然同序列，这是联机同步的地基。
  if (bound <= 0) return 0;
  return f_.rng.Below(bound);
}

void FightContext::GrantPower(PoisonPower power, int stacks) {
  if (stacks == 0) return;
  switch (power) {
    case PoisonPower::VenomMastery:
      f_.venom += stacks;
      break;
    case PoisonPower::Symbiosis:
      f_.symbiosis += stacks;
      break;
    case PoisonPower::UndyingMiasma:
      f_.undying += stacks;
      break;
    case PoisonPower::Pandemic:
      f_.pandemic += stacks;
      break;
    case PoisonPower::PoisonAttackers:
      f_.poison_attackers += stacks;
      break;
  }
}

int FightContext::PowerStacks(PoisonPower power) const {
  switch (power) {
    case PoisonPower::VenomMastery:
      return f_.venom;
    case PoisonPower::Symbiosis:
      return f_.symbiosis;
    case PoisonPower::UndyingMiasma:
      return f_.undying;
    case PoisonPower::Pandemic:
      return f_.pandemic;
    case PoisonPower::PoisonAttackers:
      return f_.poison_attackers;
  }
  return 0;
}

void FightContext::Log(const std::string& text) { f_.last = text; }

// ---------------------------------------------------------------------------
// 回合结算
// ---------------------------------------------------------------------------
void TickEnemyPoison(Fight& f) {
  const PoisonPolicy policy = DefaultPoisonPolicy();
  for (int i = 0; i < int(f.foes.size()); ++i) {
    Enemy& e = f.foes[i];
    if (!e.Alive() || e.poison <= 0) continue;

    const PoisonTick tick = ComputePoisonTick(PoisonStacks(e.poison), e.block, policy);
    // 毒的护盾交互在这里完成：只扣 block_spent，不走 Absorb。
    e.block = std::max(0, e.block - tick.block_spent);
    ApplyPoisonDamage(e, tick.through, "poison");
    e.poison = tick.after.value();

    if (tick.through > 0 && e.model)
      f.last = e.model->name + " 中毒：" + DescribeTick(tick);
  }
  // 毒可能造成死亡，必须走正常死亡结算（复活、亡语、随从撤退）。
  HookResolveDeaths(f);

  // 瘟疫：敌人因毒死亡时向同伴传染。判定放在死亡结算之后，
  // 这样 TEST_SUBJECT 复活的情况不会被误算成"死了一次"。
  if (f.pandemic <= 0) return;
  for (int i = 0; i < int(f.foes.size()); ++i) {
    if (f.foes[i].Alive() || f.foes[i].poison <= 0) continue;
    for (int j = 0; j < int(f.foes.size()); ++j) {
      if (j == i || !f.foes[j].Alive()) continue;
      f.foes[j].poison += 3 * f.pandemic;
    }
    f.foes[i].poison = 0;
  }
}

ReapResult TickSelfPoison(Fight& f) {
  ReapResult result;
  if (f.poison <= 0) return result;

  const PoisonPolicy policy = DefaultPoisonPolicy();
  const PoisonTick tick = ComputePoisonTick(PoisonStacks(f.poison), f.block, policy);
  f.block = std::max(0, f.block - tick.block_spent);
  // 不死瘴减免自身毒伤。
  const int through = std::max(0, tick.through - f.undying);
  const int before = f.hp;
  if (through > 0) HookHurtPlayer(f, through);
  const int lost = before - f.hp;
  f.poison = tick.after.value();

  if (lost > 0) {
    result = ComputeReap(lost, DefaultReapRule());
    if (result.cards > 0) {
      // 自毒兑现：把痛苦换成手牌。走既有 Draw 以保留手牌上限 10。
      HookDrawCards(f, result.cards);
      f.last = "自毒反噬：失去 " + std::to_string(lost) + " 生命，换来 " +
               std::to_string(result.cards) + " 张牌";
    }
  }
  return result;
}

void TickUndyingMiasma(Fight& f) {
  if (f.undying <= 0) return;
  int alive = 0;
  for (const auto& e : f.foes)
    if (e.Alive()) ++alive;
  if (!alive) return;
  int pick = f.rng.Below(alive);
  for (int i = 0; i < int(f.foes.size()); ++i) {
    if (!f.foes[i].Alive()) continue;
    if (pick-- == 0) {
      PoisonEnemy(f, i, f.undying);
      return;
    }
  }
}

SerumResult DrinkSerum(Fight& f, BattleContext& ctx, const SerumRule& rule) {
  (void)ctx;
  PoisonStacks self(f.poison);
  const SerumResult result = act::DrinkSerum(self, f.block, f.hp, f.max_hp, rule);
  f.poison = self.value();
  return result;
}

}  // namespace act
