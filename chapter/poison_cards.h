#pragma once

// 毒系卡牌 —— 数据驱动 + 代数数据类型（std::variant）+ 访问者（std::visit）。
//
// 与既有 chapter/combat.cc 的 Apply() 对照：
//   老写法：switch (card.kind) { case Card::Strike: ... }，每加一张牌就多一个
//           case，效果逻辑与卡牌枚举耦合在同一个 200 行的函数里。
//   本文件：卡牌是数据（CardSpec），效果是 variant，解释器只有一份。
//           新增卡牌 = 往表里加一行，解释器零改动。
//
// 这不是为了炫技：中毒机制后续要做联机同步，效果表如果是一份纯数据，
// 就能被序列化、被回放、被两端的校验器逐条比对；switch 不行。

#include <string>
#include <variant>
#include <vector>

#include "chapter/battle_context.h"
#include "chapter/poison.h"

namespace act {

// ---------------------------------------------------------------------------
// 效果 —— 代数数据类型。每个结构体只带参数，不带行为。
// ---------------------------------------------------------------------------
struct Damage {
  int amount = 0;
  Target target = Target::Enemy;
};

struct ApplyPoison {
  PoisonStacks stacks;
  Target target = Target::Enemy;
};

// 腐蚀：基础施毒，若目标已中毒再追加。把条件逻辑收进效果本身，
// 而不是散落在解释器的 if 里。
struct Corrode {
  PoisonStacks base;
  PoisonStacks bonus;
  Target target = Target::Enemy;
};

struct GainBlock {
  int amount = 0;
};

// 抽牌。名字带 Cards 是为了和 chapter/combat.cc 里匿名命名空间的
// Draw(Fight&, int) 区分开 —— 两个都叫 Draw 时，任何同时包含这两个
// 头文件的翻译单元里 `Draw(f, n)` 都会变成二义性。
struct DrawCards {
  int count = 0;
};

struct SelfPoisonEffect {
  PoisonStacks stacks;
};

struct LoseHp {
  int amount = 0;
};

// 催化：按比例放大目标身上的毒。
struct Catalyze {
  int numerator = 2;
  int denominator = 1;
  Target target = Target::Enemy;
};

// 引爆：提前兑现未来 rounds 回合的毒伤。
struct Detonate {
  int rounds = 3;
  Target target = Target::Enemy;
};

// 蒸馏：从目标身上取走毒，按层数换成格挡。
// 这是"毒即资源"的第二个出口（第一个是血清）。
struct Siphon {
  PoisonStacks take;
  int block_per_stack = 2;
  Target target = Target::Enemy;
};

struct GainBlockPerEnemy {
  int amount = 0;
};

// 毒雾护体：本回合攻击你的敌人中毒。
struct PoisonAttackers {
  PoisonStacks stacks;
};

struct GrantPower {
  PoisonPower power = PoisonPower::VenomMastery;
  int stacks = 1;
};

using PoisonEffect = std::variant<Damage, ApplyPoison, Corrode, GainBlock, DrawCards, SelfPoisonEffect,
                            LoseHp, Catalyze, Detonate, Siphon, GainBlockPerEnemy,
                            PoisonAttackers, GrantPower>;

// ---------------------------------------------------------------------------
// 卡牌定义 —— 纯数据。upgraded 为空表示升级只改数值，由 base 派生。
// ---------------------------------------------------------------------------
enum class PoisonRarity { Common, Uncommon, Rare, Status };

enum class PoisonCard {
  Quench,        // 淬毒
  VenomBlade,    // 毒刃
  Miasma,        // 瘴气
  CorrodeCard,   // 腐蚀
  Distill,       // 蒸馏
  MiasmicWard,   // 毒雾护体
  CatalyzeCard,  // 催化
  DetonateCard,  // 引爆
  VenomSpray,    // 毒液喷溅
  Plague,        // 瘴疠
  ToxicBlood,    // 毒血
  Symbiosis,     // 共生
  Pandemic,      // 瘟疫
  VenomMastery,  // 万毒归宗
  UndyingMiasma, // 不死瘴
  PoisonBoil,    // 毒疮
  Count,
};

struct CardSpec {
  const char* name = "";
  int cost = 0;
  Target target = Target::Enemy;
  PoisonRarity rarity = PoisonRarity::Common;
  bool exhaust = false;
  std::vector<PoisonEffect> effects;
  std::vector<PoisonEffect> upgraded;
};

const CardSpec& Spec(PoisonCard card);

// 按角色强度筛选奖励池：Rare/Uncommon/Common 分层由调用方决定权重。
std::vector<PoisonCard> CardsOfRarity(PoisonRarity rarity);

// 解释器：唯一一份，与卡牌数量无关。
void ResolveEffects(const std::vector<PoisonEffect>& effects, BattleContext& ctx, int chosen_enemy);

void ResolveEffect(const PoisonEffect& effect, BattleContext& ctx, int chosen_enemy);

// 结算整张牌（含升级形态选择）。
void PlayCard(PoisonCard card, bool upgraded, BattleContext& ctx, int chosen_enemy);

// 界面用：卡面文字。数据驱动的另一项红利 —— 描述和效果同源，不会写歪。
std::string Describe(PoisonCard card, bool upgraded);

}  // namespace act
