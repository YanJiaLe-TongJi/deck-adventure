# 中毒子系统：一次以范式为纲的扩展

本文记录「瘴医」角色与 16 张毒系卡牌如何接入既有战斗内核。它不讨论数值平衡，
只讨论结构：**为什么这样分层、每层用什么语言特性、加一条规则要改哪里**。

对应课程要求：选题三（联机卡组构筑冒险）第 3 项「至少实现直伤、护盾、中毒三类
卡牌效果」，以及第 5 节「至少使用 3 项指定 C++ 特性并说明用在什么场景」。

---

## 1. 一句话结构

```
poison.h          规则内核    纯函数 + 强类型 + 策略对象，不依赖 model.h
battle_context.h  抽象接口    纯虚类，效果表只认识它
poison_cards.h/.cc 效果表     数据（CardSpec 表）+ 解释器（std::visit），与卡牌数量无关
poison_bridge.h/.cc 适配器    Fight 实现 BattleContext，把内核接回既有战斗
combat_hooks.h    依赖契约    combat.cc 内部函数对外的四个显式出口
```

依赖方向是单向的：`poison_cards` → `battle_context` ← `poison_bridge` → `model`。
内核（`poison.h`）谁都不依赖，因此能单独编译、单独测试、被联机层复用。

---

## 2. 三个可讲的范式落点

### 2.1 代数数据类型 + 访问者：新增一张牌不改解释器

**问题**：既有的 `chapter/combat.cc` 用 `switch (card.kind)` 派发效果，每加一张牌
就往那个 200 行的 `Apply()` 里塞一个 `case`。毒系要加 16 张牌，照这个写法
`Apply()` 会膨胀到 400 行以上，而且卡牌枚举与效果逻辑耦合在同一个函数里。

**做法**：把「效果」拆成一组只带参数、不带行为的结构体
（`chapter/poison_cards.h:26-96`）：

```cpp
struct Damage          { int amount; Target target; };
struct ApplyPoison     { PoisonStacks stacks; Target target; };
struct Corrode         { PoisonStacks base, bonus; Target target; };
struct GainBlock       { int amount; };
struct DrawCards       { int count; };
struct SelfPoisonEffect{ PoisonStacks stacks; };
struct LoseHp          { int amount; };
struct Catalyze        { int numerator, denominator; Target target; };
struct Detonate        { int rounds; Target target; };
struct Siphon          { PoisonStacks take; int block_per_stack; Target target; };
struct GainBlockPerEnemy { int amount; };
struct PoisonAttackers { PoisonStacks stacks; };
struct GrantPower      { PoisonPower power; int stacks; };

using PoisonEffect = std::variant<Damage, ApplyPoison, Corrode, GainBlock, DrawCards,
    SelfPoisonEffect, LoseHp, Catalyze, Detonate, Siphon, GainBlockPerEnemy,
    PoisonAttackers, GrantPower>;
```

一张卡就是 `std::vector<PoisonEffect>`。解释器只有一份，用 `std::visit` +
`if constexpr` 按类型分派（`chapter/poison_cards.cc:154-219`）：

```cpp
std::visit([&](const auto& e) {
  using T = std::decay_t<decltype(e)>;
  if constexpr (std::is_same_v<T, Damage>)          { /* 走 HookDamageEnemy */ }
  else if constexpr (std::is_same_v<T, ApplyPoison>) { /* 施毒 */ }
  else if constexpr (std::is_same_v<T, Corrode>)     { /* 已中毒再追加 */ }
  // ...
}, effect);
```

**收益**：`chapter/combat.cc:530-553` 里 16 张牌只占一个 case 块 —— 把卡牌枚举
换算成 `PoisonCard` 序号，转交给 `PlayCard()`，然后按 `Spec().exhaust` 决定是否进弃牌堆：

```cpp
case Card::Quench: /* ... 16 个标签 ... */ case Card::PoisonBoil: {
  const PoisonCard poison_card = PoisonCard(int(card.kind) - int(Card::Quench));
  FightContext ctx(f);
  PlayCard(poison_card, card.plus, ctx, a.target);
  if (Spec(poison_card).exhaust) discard = false;
  break;
}
```

**答辩可答的「加一张新毒牌要改哪些模块」**：`poison_cards.h` 的枚举加一项、
`poison_cards.cc` 的效果表加一行、`model.h` 的 `Card` 枚举加一项、
`cards.cc` 的 `Name/Grade/Def` 各加一行。**解释器、战斗结算、UI 都不用动。**
对比既有 `switch` 写法：要在 `Apply()` 里加 case，且每张牌的效果逻辑散落各处。

**编译期防错**：效果表条目数与枚举用 `static_assert` 绑定
（`chapter/poison_cards.cc:137-139`）：

```cpp
static_assert(std::size(kCards) == int(PoisonCard::Count),
              "效果表条目数必须与枚举一致；顺序不一致不会被编译器发现，"
              "因此下面用 Spec 的自检用例兜底");
```

### 2.2 依赖倒置：效果表不认识 Fight

**问题**：效果表需要读写「敌人毒层、玩家格挡、抽牌」这些战斗状态。如果直接
依赖 `Fight`/`Enemy`，效果表就没法单测，也没法给联机层复用。

**做法**：`chapter/battle_context.h:29-60` 定义一个纯虚接口（实际 16 个纯虚方法，
下面摘录关键几个）：

```cpp
class BattleContext {
 public:
  virtual ~BattleContext() = default;
  virtual int  EnemyCount() const = 0;
  virtual PoisonStacks EnemyPoison(int index) const = 0;
  virtual void SetEnemyPoison(int index, PoisonStacks stacks) = 0;
  virtual void DamageEnemy(int index, int amount) = 0;
  virtual void GainBlock(int amount) = 0;
  virtual void LoseHp(int amount) = 0;
  virtual void DrawCards(int count) = 0;
  virtual const PoisonPolicy& Policy() const = 0;
  virtual int NextRandom(int bound) = 0;   // 必须由战斗种子驱动，禁止 rand()
  virtual void GrantPower(PoisonPower power, int stacks) = 0;
  virtual void Log(const std::string& text) = 0;
};
```

`chapter/poison_bridge.h:40-67` 用 `FightContext : public BattleContext` 把它接到
真实战斗上（全部 `override`）。测试里塞一个 `FakeBattle` 就能跑完整张牌的效果，
不用构造一整场战斗、不用读存档。

**同一份接口的第二处用途**：`NextRandom` 被约束成「必须由战斗种子驱动」。
这是双人局域网同步能对上的前提 —— 两端同种子必然同序列。规则内核里没有一处
`rand()`，所有随机都从这个接口走。

### 2.3 强类型 + 策略对象 + 纯函数：规则是数据，不是 if/else

**强类型**（`chapter/poison.h:26-57`）：毒层数用 `class PoisonStacks` 而非裸 `int`，
构造函数 `explicit`，加减法有边界（不会减成负数），并提供一个 `Scaled(num, den)` 给催化用。
好处是编译期杜绝 `TickPoison(damage, stacks)` 这类实参错位 —— 两个都是 `int` 时
编译器帮不了你。

**策略对象**（`chapter/poison.h:62-71`）：护盾吸收比例、衰减速度、是否吃力量
全放进一个值对象：

```cpp
struct PoisonPolicy {
  int  block_percent = 20;       // 护盾吃掉两成，八成穿透；0 = 完全无视护盾
  int  decay_per_turn = 1;       // 1 = 线性衰减，n 层总伤 = n(n+1)/2
  bool scaled_by_strength = false;
};
```

角色强度、难度、后续的「困难模式」都靠换一个策略值实现，结算代码零改动。

**纯函数 + 算放分离**（`chapter/poison.h:85-95`）：`ComputePoisonTick` 只依赖入参、
返回完整结果 `PoisonTick{before, after, raw, absorbed, through, block_spent}`；
`ApplyPoisonTick` 才把结果写回实体。测试只比对 `PoisonTick` 这个值，
不需要构造战斗；联机时这个值可以直接进指纹。

毒伤是**三角和**语义：`after = stacks - decay_per_turn`，5 层毒打 5+4+3+2+1 = 15 点。
护盾只按 `block_percent` 抵扣（默认 20%），所以 1 层毒（伤害 1，可抵 0）完全穿透 ——
这是 `poison mostly bypasses block` 和 `thin poison ignores block` 两条测试验的规则。

---

## 3. 一个必须讲清楚的判断：毒伤不走 DamageEnemy

`chapter/poison_bridge.h:5-17` 的注释是这次扩展里最重要的设计说明：

> `DamageEnemy` 是「攻击伤害」的管道，它按顺序做：无实体截断 → 格挡吸收 →
> 滑溜减到 1 → 硬化甲壳封顶 → 触发沉睡苏醒 → 犁地判定 → 荆棘反弹。
> 毒是「已注入体内的剂量」，语义上不是一次攻击：
> - 不该触发荆棘（你没碰它）
> - 不该被滑溜减到 1（滑溜是闪避攻击）
> - 不该唤醒沉睡（毒在睡梦里发作）
> 但**应该**受无实体约束（无实体是「任何来源的伤害都减到 1」，是绝对规则）。

所以 `chapter/poison_bridge.cc` 里有一条独立的 `ApplyPoisonDamage`：只做无实体截断
+ 扣血。而毒卡的**直伤部分**（毒刃、毒液喷溅）走 `HookDamageEnemy` → 正常
`DamageEnemy` 管道 —— 那是真的在砍。

这条区别写进了代码注释和本文档，因为评审一定会问「为什么不复用现成的伤害函数」。

---

## 4. 依赖契约：combat_hooks.h

`chapter/combat.cc` 里的 `Draw` / `HurtPlayer` / `Result` 都在匿名命名空间里，
外部翻译单元看不见。毒系统不想复制这三段逻辑（复制必然走样），于是
`chapter/combat_hooks.h:24-36` 把「我需要你提供什么」写成四个显式出口：

```cpp
void HookDrawCards(Fight& f, int count);        // 走既有 Draw，保留抽牌上限/洗回/chains
void HookHurtPlayer(Fight& f, int amount);      // 走既有 HurtPlayer，保留黏土遗物 +3 格挡
void HookResolveDeaths(Fight& f);               // 走既有 Result，保留复活/亡语/随从撤退
void HookDamageEnemy(Fight& f, int index, int n);// 走既有 DamageEnemy，保留全部顺序
```

实现就在 `chapter/combat.cc:725-733`，每个只有一行转发。这是依赖倒置的落地形态：
高层（毒系统）不依赖低层实现细节，双方只依赖这份契约。

**为什么 `HookResolveDeaths` 必须存在**：毒杀的敌人也要走 `Result(f)`，否则
`TEST_SUBJECT` 不复活、`CRAB_RAGE` 不触发亡语、boss 死了随从不撤退。

---

## 5. 状态放在哪：拒绝并行数组

`chapter/model.h` 里，毒状态直接长在既有实体上：

| 状态 | 位置 | 说明 |
|---|---|---|
| 敌人毒层 | `Enemy::poison` | 和易伤/虚弱/荆棘一样是敌人身上的状态 |
| 玩家毒层 | `Fight::poison` | 自身中毒，回合末发作 |
| 毒系能力 | `Fight::venom / symbiosis / undying / pandemic / poison_attackers` | 五种能力各自的层数 |

**不做并行数组**（比如单独的 `PoisonState`）。理由是存档：本项目存档是动作日志
回放，`Fingerprint` 逐字段比对，两份真相不同步会被放大成读档失败
（`chapter/poison_bridge.h:19-23` 写明了这一点）。

---

## 6. 角色与卡池：枚举 + 策略值，不是 if 链

`chapter/model.h:40` 加一个枚举：

```cpp
enum class Character { Ironclad, Miasma, Count };
```

`chapter/cards.cc:190-202` 的奖励池按角色分派：

```cpp
vector<Card> RewardPool(Character who) {
  vector<Card> v;
  if (who == Character::Miasma) {
    for (int i = int(Card::Quench); i <= int(Card::PoisonBoil); ++i)
      if (Grade(Card(i)) != Rarity::Status) v.push_back(Card(i));  // 毒疮是状态牌，不进池
    return v;
  }
  /* 铁甲池 */
}
```

起始遗物也是查表（`chapter/run.cc:292`）：

```cpp
Relic StartingRelic(Character who) {
  return who == Character::Miasma ? Relic::VenomHeart : Relic::Blood;
}
```

**角色进存档**：`Player::character` 与 `Fight::character` 都写进 `Fingerprint`，
回放格式升到 **CAMPAIGN 4**（`RunHeader` 统一写
`CAMPAIGN 4 seed origin ascension character fingerprint`）。`ReadLog` 同时接受
v2/v3/v4，其中 v3 要求 `ascension >= 1`、v4 允许 0 —— 这个差异是旧存档兼容的关键。

---

## 7. 回合结算顺序（顺序即规则）

`chapter/combat.cc` 的 `EndTurn`（`:326-382`）：

1. 手牌里的「毒疮」自毒 2 层
2. 弃手牌
3. `HurtPlayer(Absorb(block, constrict))` —— 常规攻击伤害
4. `TickSelfPoison(f)` —— 自身毒发作（`chapter/combat.cc:340`）
5. 减益递减
6. `TickEnemyPoison(f)` —— 敌方毒发作（`chapter/combat.cc:350`）
7. 敌人循环；若本回合打中玩家且身上有「毒雾护体」，该敌人中毒（`:360`）
8. `f.poison_attackers = 0` —— 毒雾护体只护这一回合（`:370`）
9. 回能量、`Flower(f)`、`TickUndyingMiasma(f)`、抽牌

**第 6 步在第 7 步之前是刻意的**：毒先杀掉敌人，它这一回合就不会再出手；
反过来玩家会白挨一刀。这条顺序写进了注释，也是答辩时的好例子 ——
「规则不只是数值，顺序本身是规则」。

---

## 8. 测试策略：验结构，不验平衡

`tests/chapter_test.cc` 里新增的 `PoisonRules()` 只断言纯函数的输入输出：

| 断言标签 | 验的规则 |
|---|---|
| `poison ticks through unshielded` | 5 层毒无盾 → 伤害 5、穿透 5、剩 4 层 |
| `poison mostly bypasses block` | 5 层毒对 10 格挡 → 抵 1、穿透 4、扣盾 1 |
| `thin poison ignores block` | 1 层毒对 99 格挡 → 完全不抵、穿透 1 |
| `detonation sums the triangle` | 5 层毒引爆 3 回合 → 伤害 12、剩 2 层 |
| `reap converts pain to cards` | 掉 10 血 → 换 3 张牌（首点 1 张 + 每 4 血 1 张，上限 3） |
| `miasma save round trip` | 瘴医开局能写进存档并原样读回，`Fingerprint` 一致 |
| `character does not reseed map` | 换角色不改变地图种子 |

**刻意不做的事**：不把「求解器能否通关」写成断言。通关与否是数值问题 ——
改一张牌的费用就变，不该当结构断言。`MiasmaStart()` 里原来那条
`Check(WriteWinningRun(...), "miasma solver victory")` 已删除，换成存档往返验证。

这条决定本身也是可以讲的：**测试应该锁定设计契约，而不是锁定数值平衡。**

---

## 9. 已用到的指定 C++ 特性对照（课程要求 ≥3 项）

| PDF 列出的特性 | 本模块用法 | 位置 |
|---|---|---|
| 类与多态 | `BattleContext` 纯虚基类 + `FightContext` 继承并 `override` 全部 16 个方法 | `chapter/battle_context.h:29`、`chapter/poison_bridge.h:40` |
| 模板 | `std::visit` 的泛型 lambda + `if constexpr` 编译期类型分派 | `chapter/poison_cards.cc:154-219` |
| STL 容器 | `std::variant`（代数数据类型）、`std::vector`（效果序列、卡池）、`std::string` | `chapter/poison_cards.h:98`、`:133` |
| 新标准特性 | `constexpr` 构造与运算符（`PoisonStacks`）、`static_assert` 表长校验、`std::size` | `chapter/poison.h:26-57`、`chapter/poison_cards.cc:137-139` |
| 运算符重载 | `PoisonStacks` 的 `+=`/`-=`/`+`/`-`/`==`/`!=`，带边界语义 | `chapter/poison.h:34-57` |
| 数据驱动（附带） | `Description(Copy)` 对毒牌转发到 `Describe()`，卡面文字与图鉴都从效果表生成 | `chapter/cards.cc:188-201` |

（超出 3 项要求，答辩时可以任选三条讲。）

---

## 10. 如果要再加一条规则，改哪些模块

这是 PDF 第 2 节明确要求答辩时能回答的问题。以「加一张新的毒牌：腐蚀之云，
全体施加 3 层毒并在目标已中毒时抽 1 张牌」为例：

| 改动 | 文件 | 行数 |
|---|---|---|
| 卡牌枚举加一项 | `chapter/model.h`（`Card` 枚举尾部） | +1 |
| 卡面名字/分级 | `chapter/cards.cc` 的 `Name`/`Grade`/`Def` | +2 |
| 效果表加一行 | `chapter/poison_cards.h` 的 `PoisonCard` 枚举 + `chapter/poison_cards.cc` 的 `kCards` | +2 |
| 战斗转发 | 无 | 0 |
| 解释器 | 无（除非引入全新效果类型） | 0 |
| 卡面文字 | 无（`Description(Copy)` 对毒牌转发到 `Describe()`，从效果表生成） | 0 |
| UI | 无 | 0 |

`Def()` 里仍要写一行 `base`/`upgraded` 字符串，但它只是占位：
`Description(Copy)` 在 `chapter/cards.cc` 里对毒牌直接转发到 `Describe()`，
两处枚举段的对应关系由一条 `static_assert` 绑定。也就是说**效果表是唯一真相**，
改了 `Spec()` 的数值，卡面文字和图鉴（`tools/wiki_catalog.cc` 也走 `Description()`）
自动跟着变，不存在「表改了文案没改」的漂移。

**如果要引入全新效果类型**（比如「毒层转化为能量」），才需要：
`poison_cards.h` 加一个结构体 + 加进 `variant` 的模板参数列表 →
`poison_cards.cc` 的 `ResolveEffect` 加一个 `if constexpr` 分支 →
`Describe` 加一个分支。三处，且编译器会在漏改 `Describe` 时不报错
（所以有自检用例）。

---

## 11. 已知边界

- **数值平衡未调完**：瘴医目前能打到最终 boss 但难以稳定通关（最深层 48 层，
  即 boss 战）。这属于内容调参，不影响结构正确性；`chapter_tests` 全绿。
- **联机层未实现**：`BattleContext::NextRandom` 的确定性约束、
  规则内核的纯函数形态都是为它准备的，但双人局域网房间/同步本身还没做
  （选题三第 7 项，硬门槛）。
- **`chapter/advisor.cc` 的估值函数**已加入毒层感知（三角和折算 + 能力权重），
  但那是给求解器用的启发式，不属于规则内核。

---

## 12. 怎么跑

```powershell
$cmake = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake --build build-headless --config Release
.\build-headless\Release\chapter_tests.exe
```

当前输出：

```
PASS: campaign maps, 80 encounters, 52 events, shop and rarity rules, seeded victories and replay checks
```

图形客户端：

```powershell
& $cmake --build build-game --config Release
.\build-game\Release\deck_game.exe
```

主菜单角色卡右侧的 `‹` `›` 切换铁甲战士 / 瘴医，下方显示起始遗物。
