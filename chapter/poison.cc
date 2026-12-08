#include "chapter/poison.h"

namespace act {

PoisonTick ComputePoisonTick(PoisonStacks stacks, int block, const PoisonPolicy& policy,
                             int strength) {
  PoisonTick tick;
  tick.before = stacks;
  tick.after = stacks;
  if (stacks.empty()) return tick;

  int raw = stacks.value();
  if (policy.scaled_by_strength) raw = std::max(0, raw + strength);

  const int percent = std::clamp(policy.block_percent, 0, 100);
  // 向下取整：1 层毒时 20% 为 0，即薄毒完全穿透。
  // 这是有意为之 —— 否则"1 点毒永远打不动有盾的敌人"，手感很差。
  const int share = raw * percent / 100;

  tick.raw = raw;
  tick.block_spent = std::min(std::max(0, block), share);
  tick.absorbed = tick.block_spent;
  tick.through = raw - tick.absorbed;
  tick.after = stacks - PoisonStacks(policy.decay_per_turn);
  return tick;
}

void ApplyPoisonTick(const PoisonTick& tick, PoisonStacks& stacks, int& block, int& hp) {
  block = std::max(0, block - tick.block_spent);
  hp = std::max(0, hp - tick.through);
  stacks = tick.after;
}

PoisonTick ComputeDetonation(PoisonStacks stacks, int block, const PoisonPolicy& policy,
                             int rounds) {
  PoisonTick tick;
  tick.before = stacks;
  tick.after = stacks;
  if (stacks.empty() || rounds <= 0) return tick;

  // 未来 rounds 回合的理论伤害：n + (n-1) + ... 直到归零。
  int raw = 0;
  for (int i = 0; i < rounds; ++i) {
    const int term = stacks.value() - i;
    if (term <= 0) break;
    raw += term;
  }

  const int percent = std::clamp(policy.block_percent, 0, 100);
  const int share = raw * percent / 100;

  tick.raw = raw;
  tick.block_spent = std::min(std::max(0, block), share);
  tick.absorbed = tick.block_spent;
  tick.through = raw - tick.absorbed;
  // 引爆把未来的层数一次性用掉。
  tick.after = stacks - PoisonStacks(rounds);
  return tick;
}

ReapResult ComputeReap(int hp_lost, const ReapRule& rule) {
  ReapResult result;
  result.hp_lost = hp_lost;
  if (hp_lost < rule.min_hp_lost || rule.max_cards <= 0) return result;
  const int per = std::max(1, rule.hp_per_card);
  const int cards = 1 + (hp_lost - rule.min_hp_lost) / per;
  result.cards = std::min(rule.max_cards, cards);
  return result;
}

SerumResult DrinkSerum(PoisonStacks& self, int& block, int& hp, int max_hp,
                       const SerumRule& rule) {
  SerumResult result;
  result.cleared = self;
  self = PoisonStacks();
  result.block_gained = result.cleared.value() * std::max(0, rule.block_per_stack);
  block += result.block_gained;
  if (rule.heal > 0) {
    const int before = hp;
    hp = std::min(max_hp, hp + rule.heal);
    result.healed = hp - before;
  }
  return result;
}

std::string DescribeTick(const PoisonTick& tick) {
  if (tick.before.empty()) return "无毒";
  std::string text = "毒 " + std::to_string(tick.before.value()) + " 层：";
  text += "伤害 " + std::to_string(tick.raw);
  if (tick.absorbed > 0) text += "，护盾吸收 " + std::to_string(tick.absorbed);
  text += "，穿透 " + std::to_string(tick.through);
  text += "，剩 " + std::to_string(tick.after.value()) + " 层";
  return text;
}

}  // namespace act
