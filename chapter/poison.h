#pragma once

// 毒（Poison）子系统 —— 规则与状态分离的结算核心。
//
// 本文件刻意不依赖 model.h，因此可以单独编译、单独测试、单独被联机层复用。
//
// 体现的编程范式：
//   1. 强类型（strong typedef）：毒层数用 PoisonStacks 而非裸 int，
//      编译期杜绝 TickPoison(damage, stacks) 这类实参错位。
//   2. 策略模式（strategy）：护盾吸收比例、衰减速度、是否吃力量都放进
//      PoisonPolicy。角色与难度通过"换一个策略值"改变规则，结算代码零改动。
//   3. 纯函数 + 值语义：ComputePoisonTick 只依赖入参，返回完整结果。
//      同一份 (层数, 护盾, 策略) 在任何客户端得到同一份 PoisonTick，
//      这是双人局域网同步能对上的前提。
//   4. 算与放分离（command/apply）：Compute 决定"发生什么"，Apply 决定
//      "写回哪里"。测试只比对 PoisonTick，不必构造一整场战斗。

#include <algorithm>
#include <string>

namespace act {

// ---------------------------------------------------------------------------
// 范式 1：强类型。层数是层数，伤害是伤害，两者不能互相赋值。
// ---------------------------------------------------------------------------
class PoisonStacks {
 public:
  constexpr PoisonStacks() = default;
  explicit constexpr PoisonStacks(int n) : value_(n < 0 ? 0 : n) {}

  constexpr int value() const { return value_; }
  constexpr bool empty() const { return value_ == 0; }

  constexpr bool operator==(PoisonStacks o) const { return value_ == o.value_; }
  constexpr bool operator!=(PoisonStacks o) const { return !(*this == o); }

  // 叠加：层数线性相加，不设上限（与既有 Debuff 的语义保持一致）。
  constexpr PoisonStacks& operator+=(PoisonStacks o) {
    value_ += o.value_;
    return *this;
  }
  // 衰减 / 消耗：不会减成负数。
  constexpr PoisonStacks& operator-=(PoisonStacks o) {
    value_ = value_ > o.value_ ? value_ - o.value_ : 0;
    return *this;
  }
  // 催化：按比例放大，times 次翻倍即 num=2^times, den=1。
  constexpr PoisonStacks Scaled(int numerator, int denominator) const {
    return PoisonStacks(denominator > 0 ? value_ * numerator / denominator : value_);
  }

 private:
  int value_ = 0;
};

constexpr PoisonStacks operator+(PoisonStacks a, PoisonStacks b) { return a += b; }
constexpr PoisonStacks operator-(PoisonStacks a, PoisonStacks b) { return a -= b; }

// ---------------------------------------------------------------------------
// 范式 2：策略。规则是数据，不是 if/else。
// ---------------------------------------------------------------------------
struct PoisonPolicy {
  // 护盾可抵消的毒伤百分比。20 = 护盾吃掉两成，八成穿透。
  // 0 表示完全无视护盾（经典规则），100 表示毒等同于普通伤害。
  int block_percent = 20;
  // 每回合结算后衰减的层数。1 = 线性衰减，n 层总伤 = n(n+1)/2。
  int decay_per_turn = 1;
  // 毒伤是否叠加力量。默认 false：毒是"已注入体内的剂量"，
  // 与施毒者此刻的力量无关，否则毒×催化×易伤会数值爆炸。
  bool scaled_by_strength = false;
};

// ---------------------------------------------------------------------------
// 一次毒结算的完整结果。纯值类型：可打印、可比较、可作为联机指纹的一部分。
// ---------------------------------------------------------------------------
struct PoisonTick {
  PoisonStacks before;
  PoisonStacks after;
  int raw = 0;          // 理论伤害
  int absorbed = 0;     // 被护盾抵消
  int through = 0;      // 穿透到生命
  int block_spent = 0;  // 护盾实际扣除量
};

// 范式 3：纯函数。不改入参，不读全局，不掷骰。
PoisonTick ComputePoisonTick(PoisonStacks stacks, int block, const PoisonPolicy& policy,
                             int strength = 0);

// 范式 4：算与放分离。把 Compute 的结果落回实体。
void ApplyPoisonTick(const PoisonTick& tick, PoisonStacks& stacks, int& block, int& hp);

// 引爆：把未来 rounds 回合的毒伤一次性兑现，层数直接扣除 rounds。
// 与逐回合结算的差别在于护盾只分配一次，因此引爆的穿透率更高。
PoisonTick ComputeDetonation(PoisonStacks stacks, int block, const PoisonPolicy& policy,
                             int rounds);

// ---------------------------------------------------------------------------
// 角色特性：自毒兑现（轴 3）。
// 自身中毒掉血后，把"痛苦"换成手牌。数量由角色强度决定 ——
// 强度不写在结算代码里，而是写在 CharacterDef::reap 这一行数据里。
// ---------------------------------------------------------------------------
struct ReapRule {
  int hp_per_card = 4;  // 每损失多少生命换 1 张牌；值越小角色越强
  int max_cards = 3;    // 单次结算上限
  int min_hp_lost = 1;  // 触发门槛
};

struct ReapResult {
  int cards = 0;
  int hp_lost = 0;
};

ReapResult ComputeReap(int hp_lost, const ReapRule& rule);

// 血清：清除自身中毒，并按层数折算格挡。
// 这是"自毒"闭环的另一半 —— 毒既是代价，也是可兑现的防御资源。
struct SerumRule {
  int block_per_stack = 2;
  int heal = 0;
};

struct SerumResult {
  PoisonStacks cleared;
  int block_gained = 0;
  int healed = 0;
};

SerumResult DrinkSerum(PoisonStacks& self, int& block, int& hp, int max_hp,
                       const SerumRule& rule);

// 界面用：把一次结算压成一行中文，供战斗日志与状态栏复用。
std::string DescribeTick(const PoisonTick& tick);

}  // namespace act
