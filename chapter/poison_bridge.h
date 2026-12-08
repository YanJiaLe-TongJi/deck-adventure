#pragma once

// Fight 适配器 —— 把既有的 Fight/Enemy 接到毒子系统的 BattleContext 上。
//
// 关键设计决定：**毒伤不走 DamageEnemy**。
//
//   DamageEnemy 是"攻击伤害"的管道，它按顺序做：无实体截断 → 格挡吸收 →
//   滑溜减到 1 → 硬化甲壳封顶 → 触发沉睡苏醒 → 犁地判定 → 荆棘反弹。
//   毒是"已注入体内的剂量"，语义上不是一次攻击：
//     · 不该触发荆棘（你没碰它）
//     · 不该被滑溜减到 1（滑溜是闪避攻击）
//     · 不该唤醒沉睡（毒在睡梦里发作）
//   但**应该**受无实体约束（无实体是"任何来源的伤害都减到 1"，是绝对规则）。
//
//   所以这里有一条独立的 ApplyPoisonDamage：它只做无实体截断 + 扣血。
//   这不是重复造轮子，而是承认"毒伤"和"攻击伤害"是两种不同的东西。
//   这条区别要写进设计文档，评审会问。
//
// 状态放在哪：
//   敌人毒层 → Enemy::poison（和 易伤/虚弱/荆棘 一样是敌人身上的状态）
//   玩家毒层 → Fight::poison
//   毒系能力 → Fight::venom / symbiosis / undying / pandemic / poison_attackers
//   不做并行数组：两份真相迟早会不同步，而存档回放会把不同步放大成读档失败。

#include "chapter/battle_context.h"
#include "chapter/combat_hooks.h"
#include "chapter/model.h"
#include "chapter/poison.h"
#include "chapter/poison_cards.h"

namespace act {

// 毒规则常量：护盾抵消 20% 毒伤（向下取整，薄毒因此完全穿透），每回合衰减 1 层。
PoisonPolicy DefaultPoisonPolicy();

// 自毒换牌：每失去 4 点生命换 1 张牌，最多 3 张。牌数由数据决定，结算代码零改动。
ReapRule DefaultReapRule();

// 把 Fight 包成 BattleContext，供 poison_cards.cc 的卡牌解释器使用。
class FightContext : public BattleContext {
 public:
  explicit FightContext(Fight& fight) : f_(fight) {}

  int EnemyCount() const override;
  bool EnemyAlive(int index) const override;
  PoisonStacks EnemyPoison(int index) const override;
  void SetEnemyPoison(int index, PoisonStacks stacks) override;
  void DamageEnemy(int index, int amount) override;
  void DamageAllEnemies(int amount) override;

  void GainBlock(int amount) override;
  void LoseHp(int amount) override;
  PoisonStacks SelfPoison() const override;
  void SetSelfPoison(PoisonStacks stacks) override;
  void DrawCards(int count) override;

  const PoisonPolicy& Policy() const override;
  int NextRandom(int bound) override;

  void GrantPower(PoisonPower power, int stacks) override;
  int PowerStacks(PoisonPower power) const override;

  void Log(const std::string& text) override;

 private:
  Fight& f_;
};

// 毒伤专用管道：只做无实体截断 + 扣血。返回实际造成的伤害。
int ApplyPoisonDamage(Enemy& e, int amount, const char* source);

// 施毒：叠加层数并尊重人工制品（人工制品挡掉这一次施毒）。返回实际叠上的层数。
int PoisonEnemy(Fight& f, int index, int stacks);
int PoisonAllEnemies(Fight& f, int stacks);

// 回合结算：对每个存活敌人结算一次毒，写回状态并结算死亡。
// 调用位置：EndTurn 里 EnemyTurn 循环之前（敌人行动前）。
void TickEnemyPoison(Fight& f);

// 玩家自身毒结算：掉血后按 ReapRule 换牌。
// 调用位置：EndTurn 里 HurtPlayer(constrict) 附近。
ReapResult TickSelfPoison(Fight& f);

// 不死瘴：回合末向随机存活敌人施毒。
void TickUndyingMiasma(Fight& f);

// 血清：清自身毒并按层数转格挡。
SerumResult DrinkSerum(Fight& f, BattleContext& ctx, const SerumRule& rule);

}  // namespace act
