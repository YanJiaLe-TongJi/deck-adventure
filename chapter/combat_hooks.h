#pragma once

// 战斗内部钩子 —— 接入现有仓库时唯一需要"开的口子"。
//
// 为什么需要这个文件：
//   chapter/combat.cc 里的 Draw / HurtPlayer / Result 都在匿名命名空间里，
//   外部翻译单元看不见。毒子系统不想复制这三段逻辑（复制必然走样），
//   于是把"我需要你提供什么"写成一份显式契约。
//
// 合并步骤（只有 3 行改动）：
//   1. 把 combat.cc 里 Draw / HurtPlayer / Result 的匿名命名空间声明
//      换成"静态函数 + 在文件末尾实现这三个 Hook"。
//   2. 在 chapter 库里加编译 poison.cc / poison_cards.cc / poison_bridge.cc。
//   3. 删掉 combat_hooks_stub.cc（它只用于独立验证）。
//
// 这就是依赖倒置的落地形态：高层（毒系统）不依赖低层实现细节，
// 双方只依赖这份契约。

#include "chapter/model.h"

namespace act {

// 抽牌：走既有 Draw(f, n)，保留"抽牌上限 10""牌堆洗回""chains 绑定"等全部规则。
void HookDrawCards(Fight& f, int count);

// 对玩家造成伤害：走既有 HurtPlayer(f, n)，保留黏土遗物 +3 格挡等副作用。
void HookHurtPlayer(Fight& f, int amount);

// 结算死亡：走既有 Result(f)，保留 TEST_SUBJECT 复活、CRAB_RAGE 亡语、
// 随从撤退等全部连锁。毒杀必须走这条路，否则 boss 死了小怪不撤退。
void HookResolveDeaths(Fight& f);

// 对指定敌人造成一次"攻击伤害"：走既有 DamageEnemy，保留无实体/格挡/滑溜/
// 硬化甲壳/苏醒/犁地/荆棘的全部顺序。毒卡的直伤部分（毒刃、毒液喷溅）用它，
// 毒层数的结算不用（那是发作，不是砍）。
void HookDamageEnemy(Fight& f, int index, int amount);

}  // namespace act
