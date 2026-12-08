#include "chapter/poison_cards.h"

#include <algorithm>

namespace act {
namespace {

// 能力加成的统一入口：所有施毒都过这一层，才保证「万毒归宗/共生」不漏算。
PoisonStacks Boosted(BattleContext& ctx, PoisonStacks base) {
  int extra = ctx.PowerStacks(PoisonPower::VenomMastery) + ctx.PowerStacks(PoisonPower::Symbiosis);
  if (extra <= 0) return base;
  return base + PoisonStacks(extra);
}

void PoisonOne(BattleContext& ctx, int index, PoisonStacks stacks) {
  if (index < 0 || index >= ctx.EnemyCount() || !ctx.EnemyAlive(index)) return;
  ctx.SetEnemyPoison(index, ctx.EnemyPoison(index) + Boosted(ctx, stacks));
}

void PoisonAll(BattleContext& ctx, PoisonStacks stacks) {
  for (int i = 0; i < ctx.EnemyCount(); ++i) {
    if (ctx.EnemyAlive(i)) PoisonOne(ctx, i, stacks);
  }
}

// 目标解析：单体效果统一走这里，避免每个效果自己判越界。
int ResolveTarget(const PoisonEffect& effect, BattleContext& ctx, int chosen) {
  const Target t = std::visit(
      [](const auto& e) -> Target {
        using T = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<T, Damage> || std::is_same_v<T, ApplyPoison> ||
                      std::is_same_v<T, Corrode> || std::is_same_v<T, Catalyze> ||
                      std::is_same_v<T, Detonate> || std::is_same_v<T, Siphon>) {
          return e.target;
        } else {
          return Target::None;
        }
      },
      effect);
  if (t == Target::AllEnemies) return -1;
  if (chosen >= 0 && chosen < ctx.EnemyCount() && ctx.EnemyAlive(chosen)) return chosen;
  for (int i = 0; i < ctx.EnemyCount(); ++i) {
    if (ctx.EnemyAlive(i)) return i;
  }
  return -1;
}

}  // namespace

// ---------------------------------------------------------------------------
// 效果表。一张表定义整个角色的卡池。
// ---------------------------------------------------------------------------
const CardSpec& Spec(PoisonCard card) {
  static const CardSpec kCards[] = {
      // 淬毒 1 费 5 层，升级 7 层
      {"淬毒", 1, Target::Enemy, PoisonRarity::Common, false,
       {ApplyPoison{PoisonStacks(5)}},
       {ApplyPoison{PoisonStacks(7)}}},

      // 毒刃 1 费 5 伤 + 3 层，升级 7 伤 + 4 层
      {"毒刃", 1, Target::Enemy, PoisonRarity::Common, false,
       {Damage{5}, ApplyPoison{PoisonStacks(3)}},
       {Damage{7}, ApplyPoison{PoisonStacks(4)}}},

      // 瘴气 1 费 全体 3 层，升级 4 层
      {"瘴气", 1, Target::AllEnemies, PoisonRarity::Common, false,
       {ApplyPoison{PoisonStacks(3), Target::AllEnemies}},
       {ApplyPoison{PoisonStacks(4), Target::AllEnemies}}},

      // 腐蚀 1 费 4 层；已有毒再 +3。升级 5 / +4
      {"腐蚀", 1, Target::Enemy, PoisonRarity::Common, false,
       {Corrode{PoisonStacks(4), PoisonStacks(3)}},
       {Corrode{PoisonStacks(5), PoisonStacks(4)}}},

      // 蒸馏 1 费 取 4 层换 6 格挡，升级 9 格挡
      {"蒸馏", 1, Target::Enemy, PoisonRarity::Common, false,
       {Siphon{PoisonStacks(4), 6}},
       {Siphon{PoisonStacks(4), 9}}},

      // 毒雾护体 1 费 8 格挡，攻击者中毒 2 层。升级 11 / 3 层
      // 1 费 8 格挡对标铁甲的「挡开」，这是瘴医唯一的高效防御牌：
      // 实测 2 费 10 格挡时毒层堆得起来但人先死，防御费用太高是主要死因。
      {"毒雾护体", 1, Target::None, PoisonRarity::Common, false,
       {GainBlock{8}, PoisonAttackers{PoisonStacks(2)}},
       {GainBlock{11}, PoisonAttackers{PoisonStacks(3)}}},

      // 催化 1 费 ×2，升级 ×3。消耗
      {"催化", 1, Target::Enemy, PoisonRarity::Uncommon, true,
       {Catalyze{2, 1}},
       {Catalyze{3, 1}}},

      // 引爆 2 费 兑现 3 回合，升级 4 回合。消耗
      {"引爆", 2, Target::Enemy, PoisonRarity::Uncommon, true,
       {Detonate{3}},
       {Detonate{4}}},

      // 毒液喷溅 2 费 全体 6 伤 + 3 层。升级 8 + 4
      {"毒液喷溅", 2, Target::AllEnemies, PoisonRarity::Uncommon, false,
       {Damage{6, Target::AllEnemies}, ApplyPoison{PoisonStacks(3), Target::AllEnemies}},
       {Damage{8, Target::AllEnemies}, ApplyPoison{PoisonStacks(4), Target::AllEnemies}}},

      // 瘴疠 2 费 全体 2 层 + 每敌人 3 格挡。升级 3 层 / 4 格挡
      {"瘴疠", 2, Target::AllEnemies, PoisonRarity::Uncommon, false,
       {ApplyPoison{PoisonStacks(2), Target::AllEnemies}, GainBlockPerEnemy{3}},
       {ApplyPoison{PoisonStacks(3), Target::AllEnemies}, GainBlockPerEnemy{4}}},

      // 毒血 1 费 自毒 2 层抽 2。升级抽 3
      {"毒血", 1, Target::None, PoisonRarity::Uncommon, false,
       {SelfPoisonEffect{PoisonStacks(2)}, DrawCards{2}},
       {SelfPoisonEffect{PoisonStacks(2)}, DrawCards{3}}},

      // 共生 1 费 失 4 血，每次施毒 +1。升级失 2 血
      {"共生", 1, Target::None, PoisonRarity::Uncommon, false,
       {LoseHp{4}, GrantPower{PoisonPower::Symbiosis, 1}},
       {LoseHp{2}, GrantPower{PoisonPower::Symbiosis, 1}}},

      // 瘟疫 3 费 全体 5 层，毒死传染。升级 6 层
      {"瘟疫", 3, Target::AllEnemies, PoisonRarity::Rare, false,
       {ApplyPoison{PoisonStacks(5), Target::AllEnemies}, GrantPower{PoisonPower::Pandemic, 1}},
       {ApplyPoison{PoisonStacks(6), Target::AllEnemies}, GrantPower{PoisonPower::Pandemic, 1}}},

      // 万毒归宗 2 费 能力：施毒 +1。升级 +2
      {"万毒归宗", 2, Target::None, PoisonRarity::Rare, false,
       {GrantPower{PoisonPower::VenomMastery, 1}},
       {GrantPower{PoisonPower::VenomMastery, 2}}},

      // 不死瘴 3 费 能力：回合末随机施毒，自身毒伤 -1。升级 3 层 / -2
      {"不死瘴", 3, Target::None, PoisonRarity::Rare, false,
       {GrantPower{PoisonPower::UndyingMiasma, 1}},
       {GrantPower{PoisonPower::UndyingMiasma, 2}}},

      // 毒疮 不可打出，回合末在手中则自毒 2 层。cost=99 是既有哨兵值。
      {"毒疮", 99, Target::None, PoisonRarity::Status, true,
       {SelfPoisonEffect{PoisonStacks(2)}},
       {SelfPoisonEffect{PoisonStacks(2)}}},
  };
  static_assert(std::size(kCards) == int(PoisonCard::Count),
                "效果表条目数必须与枚举一致；顺序不一致不会被编译器发现，"
                "因此下面用 Spec 的自检用例兜底");
  const int index = int(card);
  if (index < 0 || index >= int(PoisonCard::Count)) return kCards[0];
  return kCards[index];
}

std::vector<PoisonCard> CardsOfRarity(PoisonRarity rarity) {
  std::vector<PoisonCard> result;
  for (int i = 0; i < int(PoisonCard::Count); ++i) {
    const PoisonCard card = PoisonCard(i);
    if (Spec(card).rarity == rarity) result.push_back(card);
  }
  return result;
}

void ResolveEffect(const PoisonEffect& effect, BattleContext& ctx, int chosen_enemy) {
  const int target = ResolveTarget(effect, ctx, chosen_enemy);
  const bool all = target < 0;

  std::visit(
      [&](const auto& e) {
        using T = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<T, Damage>) {
          if (all) {
            ctx.DamageAllEnemies(e.amount);
          } else if (target >= 0) {
            ctx.DamageEnemy(target, e.amount);
          }
        } else if constexpr (std::is_same_v<T, ApplyPoison>) {
          if (e.target == Target::AllEnemies) {
            PoisonAll(ctx, e.stacks);
          } else {
            PoisonOne(ctx, target, e.stacks);
          }
        } else if constexpr (std::is_same_v<T, Corrode>) {
          if (target < 0) return;
          const bool already = !ctx.EnemyPoison(target).empty();
          PoisonOne(ctx, target, already ? e.base + e.bonus : e.base);
        } else if constexpr (std::is_same_v<T, GainBlock>) {
          ctx.GainBlock(e.amount);
        } else if constexpr (std::is_same_v<T, DrawCards>) {
          ctx.DrawCards(e.count);
        } else if constexpr (std::is_same_v<T, SelfPoisonEffect>) {
          ctx.SetSelfPoison(ctx.SelfPoison() + e.stacks);
        } else if constexpr (std::is_same_v<T, LoseHp>) {
          ctx.LoseHp(e.amount);
        } else if constexpr (std::is_same_v<T, Catalyze>) {
          if (target < 0) return;
          const PoisonStacks scaled = ctx.EnemyPoison(target).Scaled(e.numerator, e.denominator);
          ctx.SetEnemyPoison(target, scaled);
        } else if constexpr (std::is_same_v<T, Detonate>) {
          if (target < 0) return;
          // 引爆复用 poison.cc 的纯函数：算与放分离，护盾只分配一次。
          const PoisonTick tick =
              ComputeDetonation(ctx.EnemyPoison(target), 0, ctx.Policy(), e.rounds);
          ctx.DamageEnemy(target, tick.through);
          ctx.SetEnemyPoison(target, tick.after);
          ctx.Log(DescribeTick(tick));
        } else if constexpr (std::is_same_v<T, Siphon>) {
          if (target < 0) return;
          const PoisonStacks have = ctx.EnemyPoison(target);
          const PoisonStacks take = have.value() > e.take.value() ? e.take : have;
          ctx.SetEnemyPoison(target, have - take);
          ctx.GainBlock(take.value() * e.block_per_stack);
        } else if constexpr (std::is_same_v<T, GainBlockPerEnemy>) {
          int alive = 0;
          for (int i = 0; i < ctx.EnemyCount(); ++i) {
            if (ctx.EnemyAlive(i)) ++alive;
          }
          ctx.GainBlock(alive * e.amount);
        } else if constexpr (std::is_same_v<T, PoisonAttackers>) {
          // 具体"谁攻击了玩家"由战斗层在受击时回调；此处登记本回合的层数，
          // 战斗层在敌人造成伤害后读取 PoisonPower::PoisonAttackers 施加。
          ctx.GrantPower(PoisonPower::PoisonAttackers, e.stacks.value());
          ctx.Log("毒雾护体：本回合攻击者将中毒 " +
                  std::to_string(e.stacks.value()) + " 层");
        } else if constexpr (std::is_same_v<T, GrantPower>) {
          ctx.GrantPower(e.power, e.stacks);
        }
      },
      effect);
}

void ResolveEffects(const std::vector<PoisonEffect>& effects, BattleContext& ctx, int chosen_enemy) {
  for (const PoisonEffect& effect : effects) ResolveEffect(effect, ctx, chosen_enemy);
}

void PlayCard(PoisonCard card, bool upgraded, BattleContext& ctx, int chosen_enemy) {
  const CardSpec& spec = Spec(card);
  const std::vector<PoisonEffect>& effects =
      (upgraded && !spec.upgraded.empty()) ? spec.upgraded : spec.effects;
  ResolveEffects(effects, ctx, chosen_enemy);
}

// ---------------------------------------------------------------------------
// 卡面文字：与效果表同源，改数值时描述自动跟着变。
// ---------------------------------------------------------------------------
std::string Describe(PoisonCard card, bool upgraded) {
  const CardSpec& spec = Spec(card);
  const std::vector<PoisonEffect>& effects =
      (upgraded && !spec.upgraded.empty()) ? spec.upgraded : spec.effects;

  std::string text;
  for (const PoisonEffect& effect : effects) {
    std::string part = std::visit(
        [](const auto& e) -> std::string {
          using T = std::decay_t<decltype(e)>;
          if constexpr (std::is_same_v<T, Damage>) {
            return "造成 " + std::to_string(e.amount) + " 点伤害";
          } else if constexpr (std::is_same_v<T, ApplyPoison>) {
            return "施加 " + std::to_string(e.stacks.value()) + " 层中毒";
          } else if constexpr (std::is_same_v<T, Corrode>) {
            return "施加 " + std::to_string(e.base.value()) + " 层中毒；若已中毒再 +" +
                   std::to_string(e.bonus.value()) + " 层";
          } else if constexpr (std::is_same_v<T, GainBlock>) {
            return "获得 " + std::to_string(e.amount) + " 点格挡";
          } else if constexpr (std::is_same_v<T, DrawCards>) {
            return "抽 " + std::to_string(e.count) + " 张牌";
          } else if constexpr (std::is_same_v<T, SelfPoisonEffect>) {
            return "自身中毒 " + std::to_string(e.stacks.value()) + " 层";
          } else if constexpr (std::is_same_v<T, LoseHp>) {
            return "失去 " + std::to_string(e.amount) + " 点生命";
          } else if constexpr (std::is_same_v<T, Catalyze>) {
            return "目标中毒层数 ×" + std::to_string(e.numerator / e.denominator);
          } else if constexpr (std::is_same_v<T, Detonate>) {
            return "立即结算未来 " + std::to_string(e.rounds) + " 回合的中毒伤害";
          } else if constexpr (std::is_same_v<T, Siphon>) {
            return "移除目标 " + std::to_string(e.take.value()) + " 层中毒，每层获得 " +
                   std::to_string(e.block_per_stack) + " 点格挡";
          } else if constexpr (std::is_same_v<T, GainBlockPerEnemy>) {
            return "每名敌人提供 " + std::to_string(e.amount) + " 点格挡";
          } else if constexpr (std::is_same_v<T, PoisonAttackers>) {
            return "本回合攻击你的敌人中毒 " + std::to_string(e.stacks.value()) + " 层";
          } else if constexpr (std::is_same_v<T, GrantPower>) {
            return "获得能力（" + std::to_string(e.stacks) + " 层）";
          } else {
            return "";
          }
        },
        effect);
    if (part.empty()) continue;
    if (!text.empty()) text += "；";
    text += part;
  }
  if (spec.exhaust) text += "。消耗";
  return text;
}

}  // namespace act
