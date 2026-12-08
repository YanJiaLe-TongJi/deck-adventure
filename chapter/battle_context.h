#pragma once

// 战斗上下文接口 —— 依赖倒置（Dependency Inversion）。
//
// 效果表（poison_cards.h）只认识这个纯虚接口，不认识 Fight/Enemy。
// 三个直接好处：
//   1. 可单测：测试里塞一个 FakeBattle，不用构造整场战斗、不用读存档。
//   2. 可移植：联机层换一个实现即可复用同一份效果表。
//   3. 可审计：所有会改动战斗状态的入口都在这一个头文件里列全了，
//      评审想确认"毒到底改了哪些状态"时只需读这一页。

#include <string>

#include "chapter/poison.h"

namespace act {

enum class Target { None, Enemy, AllEnemies };

// 角色能力（能力牌授予的持久效果）。
enum class PoisonPower {
  VenomMastery,     // 万毒归宗：每次施毒额外 +N 层
  Symbiosis,        // 共生：每次施毒额外 +N 层（代价是自损生命）
  UndyingMiasma,    // 不死瘴：回合末随机施毒，且自身毒伤减免
  Pandemic,         // 瘟疫：敌人因毒死亡时传染
  PoisonAttackers,  // 毒雾护体：本回合攻击你的敌人中毒 N 层
};

class BattleContext {
 public:
  virtual ~BattleContext() = default;

  // --- 敌方状态 ---
  virtual int EnemyCount() const = 0;
  virtual bool EnemyAlive(int index) const = 0;
  virtual PoisonStacks EnemyPoison(int index) const = 0;
  virtual void SetEnemyPoison(int index, PoisonStacks stacks) = 0;
  virtual void DamageEnemy(int index, int amount) = 0;
  virtual void DamageAllEnemies(int amount) = 0;

  // --- 玩家状态 ---
  virtual void GainBlock(int amount) = 0;
  virtual void LoseHp(int amount) = 0;
  virtual PoisonStacks SelfPoison() const = 0;
  virtual void SetSelfPoison(PoisonStacks stacks) = 0;
  virtual void DrawCards(int count) = 0;

  // --- 规则与随机 ---
  virtual const PoisonPolicy& Policy() const = 0;
  // 必须由战斗种子驱动的确定性随机，禁止 rand()。
  // 这是双人局域网同步能对上的前提：两端同种子必然同序列。
  virtual int NextRandom(int bound) = 0;

  // --- 能力 ---
  virtual void GrantPower(PoisonPower power, int stacks) = 0;
  virtual int PowerStacks(PoisonPower power) const = 0;

  // --- 战斗日志 ---
  virtual void Log(const std::string& text) = 0;
};

}  // namespace act
