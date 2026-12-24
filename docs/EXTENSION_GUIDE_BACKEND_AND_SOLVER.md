# 后端内容扩展接口与 Solver 求解器使用手册

本文档是面向**小组成员**的实战开发手册，涵盖：
1. 如何注册与扩展 **角色、卡牌、敌人/Boss、遗物、药水、事件、章节地图**；
2. 每次改动后如何同步**离线 Wiki** 与跑通自动化回归测试；
3. 如何使用项目内置的两套 C++ 求解器（`deck_solver`、`deck_act1`）以及姊妹深度求解器仓库（`sts2-a10-solver`）进行数值验证与策略参考。

> **开发黄金原则**：所有内容注册均在 `chapter/` 与 `core/`（纯 C++17，无图形依赖）完成；建议先编译 `build/headless` 秒级验证规则与测试，再合入 Win32 图形客户端。

---

## 一、核心数据模型速查（`chapter/model.h`）

在动手前，先熟悉 6 个最核心的结构体：

- **`act::Player`**：永久玩家状态（`ascension`、`hp`/`max_hp`、`gold`、`deck`、`relics`、`potions`、`AddCard()`、`Has(Relic)`）。
- **`act::Card` + `act::CardDef`**：卡牌枚举与静态定义（`name`、`cost`、`aim`、`base`、`upgraded`）。
- **`act::Monster` + `act::Encounter`**：单体怪物定义（血量区间、固有能力 `innate`、招式列表 `moves`、循环序列 `cycle`、进阶血量/伤害）与多怪编队（`formation`）。
- **`act::Fight`**：单场战斗运行时状态（手牌 `hand`、抽牌堆 `draw`、弃牌堆 `discard`、能量/格挡/力量/敏捷/易伤/虚弱/脆弱、`foes`）。
- **`act::Event` + `act::Choice` + `act::Change`**：事件标题、文案、选项列表及原子效果序列（`enum class Effect`）。
- **`act::Run`**：整局战役状态（持有 `std::optional<exploration::ExplorationEngine> exploration`、当前 `Screen`、商店货架、战利品、已用事件/遭遇记录与确定性 `Random rng`）。

---

## 二、后端内容注册保姆级教程

### 1. 如何新增一张卡牌（Card）—— 5 步必改清单

**步骤 1：在 `chapter/model.h` 的 `enum class Card` 中添加枚举（放在 `Count` 之前）**
```cpp
enum class Card {
  // ... 现有卡牌 ...
  AscendersBane,
  FrostSlash,      // ← 新增卡牌：寒霜斩
  Count
};
```

**步骤 2：在 `chapter/cards.cc` 的 `Def(Card)` 静态数组中按相同顺序追加定义**（`static_assert(std::size(cards) == int(Card::Count))` 会在编译期强制检查顺序与数量！）：
```cpp
// {"名称", 费用(-1表示X费, 99表示不可打出), 目标(Aim::None / Enemy / All), "未升级说明", "升级后说明"}
{"寒霜斩", 1, A::Enemy, "造成 7 点伤害，获得 5 点格挡", "造成 10 点伤害，获得 7 点格挡"},
```

**步骤 3：在 `chapter/cards.cc` 注册稀有度与掉落池**
- `Grade(Card c)`：将 `Card::FrostSlash` 归入 `Rarity::Common / Uncommon / Rare / Basic / Event / Status / Curse`；
- `RewardPool()`：如果该牌允许进入战斗奖励与商店卡池，将其加入 `RewardPool()` 返回列表。

**步骤 4：在 `chapter/combat.cc` 实现出牌结算逻辑**
- 如果新牌是**技能牌**，先将其加入 `combat.cc` 顶部的 `Skill(Card c)` 判断函数（影响「雾气/技能计数」等机制）；
- 如果新牌是**能力牌**，同步在 `chapter/run.cc` 的 `Type(Card c)` 中返回 `Slot::Power`（保证商店能力牌槽位正确抽到它）；
- 在 `combat.cc` 的 `Apply(Fight& f, Action a, ...)` 中新增对应 `case Card::FrostSlash:` 分支：
```cpp
case Card::FrostSlash: {
  Hit(f, target, plus ? 10 : 7, enemy_damage);   // 伤害自动结算力量/易伤/虚弱
  GainBlock(f, plus ? 7 : 5);                    // 格挡自动结算敏捷/脆弱
  break;
}
```
> 若该牌具有「消耗（Exhaust）」属性，请将牌移出局内循环而不放回 `f.discard`（参考 `Card::Impervious` / `Card::Offering` 的写法）。

**步骤 5：更新 Wiki 并跑测试**
```powershell
cmake --build build/headless --target update_wiki --config Release
ctest --test-dir build/headless -C Release --output-on-failure
```

---

### 2. 如何新增敌人、精英、Boss 与敌群编队（Monster & Encounter）

项目将怪物按章节拆分存放：
- 通用三幕图鉴：`chapter/bestiary.cc`（`Bestiary()`、`Encounters()`）；
- 第一章河谷镇专属：`chapter/valley.cc`（`ValleyMonsters()`、`ValleyEncounters()`）与 `chapter/town.cc`（`TownEncounters()`）；
- **第二、三章建议**：新增 `chapter/glacier.cc`（第二章雪岭）与 `chapter/forge_depths.cc`（第三章地窟），并在 `bestiary.cc` 的 `Species(id)` 与 `valley.cc` 的查找入口中挂接。

**步骤 1：注册 `Monster` 数据结构**
```cpp
{"GLACIER_HALBERDIER",                // 全局唯一 ID（像素立绘同名：Assets/enemies/GLACIER_HALBERDIER.png）
 "寒霜戟卫",                           // 中文显示名
 44, 48,                              // 基础血量区间 [hp_min, hp_max]
 {{"PLATING", 4}},                    // 固有能力（PLATING / ARTIFACT / SLIPPERY / ASLEEP / HARDENED_SHELL 等）
 {
   // {招式ID, 中文名, 单段伤害, 段数, 格挡, 回复, 附加能力列表, 进阶A9伤害(0表示不变)}
   {"FROST_SWEEP", "凛冬横扫", 9, 1, 0, 0, {{"FRAIL", 1}}, 11},
   {"ICE_WALL",    "举盾凝冰", 0, 1, 10, 0, {{"STRENGTH", 2}}, 0},
   {"PIERCE_TWO",  "双连突刺", 6, 2, 0, 0, {}, 7},
 },
 {0, 1, 2},                           // 默认循环下标（对应 moves[0] -> moves[1] -> moves[2]）
 48, 52}                              // 进阶 A8 血量区间 [ascended_min, ascended_max]（0 表示沿用基础值）
```

**步骤 2：注册 `Encounter` 编队**
```cpp
// formation 的每一项是一个槽位，槽位内可列多个候选怪物 ID 实现随机变体
{"glacier_gate_elite", "要塞主堡重甲卫队", Region::Grove, Rank::Elite,
 {{"GLACIER_HALBERDIER"}, {"VALLEY_HORN", "GLACIER_CROSSBOW"}}}
```
> 地图配置 `assets/maps/chapter2_canyon.json` 中，节点的 `"content": "glacier_gate_elite"` 字段即对应此处 `Encounter.id`。

**步骤 3（可选）：为精英 / Boss 编写动态 AI 状态机**
- 如果怪物不止按 `cycle` 机械循环（例如半血狂暴、破盾晕眩、Boss 追击模式 `e.chase_mode`），直接在 `chapter/combat.cc` 的 `Intent(const Enemy& e)` 中追加分支：
```cpp
if (Is(e, "GLACIER_WARLORD") && e.hp * 2 <= e.max_hp && !e.broken) {
  return NamedMove(e, "BLIZZARD_RAGE");
}
```
- 特殊受击/死亡触发（如受击破甲、濒死锁血）写在 `combat.cc` 的 `DamageEnemy()` 中。

**步骤 4：放入像素立绘**
- 将透明背景像素立绘放到运行目录的 `Assets/enemies/<MONSTER_ID>.png`（例如 `Assets/enemies/GLACIER_HALBERDIER.png`），3D 战斗舞台会自动按高度缩放加载；缺失时会优雅回退默认像素怪。

---

### 3. 如何新增一件遗物（Relic）或药水（Potion）

**新增遗物（4 步）**：
1. `chapter/model.h`：`enum class Relic`（`Count` 前）追加枚举，例如 `FrostCharm`。
2. `chapter/cards.cc`：在 `Name(Relic)` 和 `Description(Relic)` 中按顺序补齐中文名与描述（编译期 `static_assert` 校验数量一致）。
3. `chapter/run.cc`：
   - 若为拾取即生效类（如加生命上限/回血），在 `Give(Run& r, Relic item)` 中添加逻辑；
   - 设置商店定价 `RelicPrice(Relic)`，并决定是否加入 `RollRelic()` 通用池或 `chapter/town.cc` 的 `TownRelicPool(bool high_tier)` 章节池。
4. `chapter/combat.cc`：按触发时机添加 `if (Has(f, Relic::FrostCharm))` 钩子：
   - **开战触发**：`BeginFight()`；
   - **出牌触发**：`Apply()`；
   - **受击触发**：`HurtPlayer()`；
   - **回合末触发**：`Apply()` 的 `Action::End` 分支；
   - **战后胜利触发**：`chapter/run.cc` 战斗胜利结算处（参考 `Relic::Blood` 回血）。

**新增药水**：同理在 `model.h` `enum class Potion` → `cards.cc` `Name/Description` → `combat.cc` `Action::Drink` 分支注册即可。

---

### 4. 如何新增一个事件（Event）与区域地标（Landmark）

所有事件选项均由 `chapter/model.h` 的原子效果 **`enum class Effect`** 组合驱动，无需另写 UI：

| 常用 `Effect` | 参数 `n` 含义 | 效果说明 |
| --- | --- | --- |
| `Gold` / `Hp` / `MaxHp` | 正数增加、负数扣除 | 增减金币 / 生命 / 生命上限 |
| `HealFull` | 忽略 | 生命回满 |
| `Card` | `int(Card::X)`（`+100` 表示升级版 `+`） | 牌组加入指定牌 |
| `Relic` / `SpecificRelic` | `0` 基础池、`1` 高阶池 / `int(Relic::X)` | 获得随机或指定遗物 |
| `Potion` | `int(Potion::X)` | 获得指定药水 |
| `Upgrade` / `Remove` / `Transform` / `Duplicate` | 数量（默认 1） | 弹出选牌界面进行升级 / 移除 / 变化 / 复制 |
| `RandomUpgrade` / `RandomCard` / `Draft` | 忽略 | 随机升级 / 随机给牌 / 3 选 1 选牌 |
| `Battle` | 忽略 | 立即进入本区遭遇战 |
| `Scout` | 侦察跳数（如 `2`） | 驱散周围 `n` 跳内的作战桌迷雾 |
| `ActionPoints` | 增减 AP 数（如 `+2`） | 回复或扣除当前章探索行动点 |

- **添加到通用随机事件池**：在 `chapter/events.cc` 的 `Events()` 中直接追加一条 `{Region::..., "事件名", "故事文案", {{"选项一", "效果说明", {{E::Gold, 50}}}, ...}}`。
- **添加到章节 25 节点生态地标**：参照 `chapter/town.cc` 的 `Landmarks()` 注册 `{id, Ecology, preferred_node_key, Event}`，系统会在开局按种子自动将该地标绑定到匹配生态的未封锁节点上。

---

### 5. 如何新增一名可玩角色（Character）—— 推荐扩展方案

当前 `Player` 默认以首位主角（铁甲战士 / 旅人）初始化。小组成员扩展多角色时，建议按以下最小侵入方式落地：

1. **在 `chapter/model.h` 新增角色枚举与配置表**：
   ```cpp
   enum class Hero { Ironclad, Frostblade, Runesmith, Count };
   struct HeroDef {
     const char* id;
     const char* name;
     int max_hp;
     int gold;
     Relic starter_relic;
     vector<Card> starter_deck;
     const char* walk_sprite;     // 例："Assets/heroes/frostblade.png" (192x200, 4x4)
     const char* zipline_sprite;  // 例："Assets/heroes/frostblade_zipline.png" (192x200, 4x4)
   };
   ```
2. **在 `Player` 中新增 `Hero hero = Hero::Ironclad;`**，并在 `chapter/run.cc` 的 `Start` / `StartValley` / `StartTown` 中按 `HeroDef` 初始化血量、初始遗物与初始牌组，同时在 `RewardPool(Hero)` 中按职业过滤职业卡池（保留通用中立卡）。
3. **选角页与 3D 精灵对接**：
   - `view/chapter_scene.cc` 的角色选择界面读取 `HeroDef` 列表切换角色；
   - `scene/chapter1/Source/runtime/town_world.h` 与 `market_render.h` 按 `run.player.hero` 加载对应的 `walk_sprite` 与 `zipline_sprite`（因为 `hero_xray_` 遮挡透视与 `travellerShadow` 均自动采样当前精灵图集，新角色接入后自动享有遮挡透视、投影与双手滑索动画！）。

---

### 6. 如何注册新章节地图 JSON（如第三章）

1. 在 `assets/maps/` 下创建 `chapter3_forge.json`，完整 Schema 参见 [assets/maps/chapter2_canyon.json](assets/maps/chapter2_canyon.json)：
   - `id`、`title`、`initial_ap`、`start`、`boss`、`overtime`（`alert` / `lockdown` / `chase_extra`）
   - `nodes[]`：`key`、`name`、`kind`（`start/combat/elite/event/boss`）、`content`（对应 Encounter/Event ID）、`fortification_tier`、`position`（Cocos 3D 坐标）、`map_pin`（2D 坐标）
   - `edges[]`：`from`、`to`、`directed`（单向边设为 `true`）、`traversal`（`"road"` 或 `"zipline"`）
   - `blockade_zones[]`：每组灾变封锁的节点列表与中文提示原因（引擎开局随机抽选组合并校验连通性）
2. 在 `CMakeLists.txt` 的 `foreach(map_name ...)` 中追加 `chapter3_forge`，并在 `core/exploration/chapter_map.cc` 新增 `ThirdChapterMap()` 加载函数。
3. 在 `tests/exploration_test.cc` 中追加 **200-seed 连通性与无死锁回归测试**（验证任何合法种子下起点到 Boss 均有解，且有向滑索反向不可通行）。

---

## 三、Solver 求解器与自动验证使用指南

本项目配套 **3 套不同层级的求解器工具**，分别服务于课程精确验证、数值回归测试和尖塔深度策略参考：

### 工具 1：课程单场战斗 BFS 精确求解器（`deck_solver`）

- **源码位置**：`core/battle.{h,cc}` + `solver/solver.{h,cc}` + `solver/main.cc` + `solver/course_backend.py`
- **原理**：按动作步数分层进行确定性状态空间搜索（默认上限 `100,000` 节点），找到必胜出牌序列后输出带每步 64-bit 状态指纹的 `.deckreplay` 记录，并在独立进程逐手校验。
- **CLI 用法**：
  ```powershell
  # 求解指定种子的必胜路径并保存校验记录
  .\build\headless\Release\deck_solver.exe solve --seed 42 --max-nodes 100000 --out win42.deckreplay

  # 在独立进程重放并打印每一步的 JSON 动作与状态指纹
  .\build\headless\Release\deck_solver.exe replay win42.deckreplay --trace
  ```
- **Python 调用封装（`solver/course_backend.py`）**：
  ```python
  from solver.course_backend import CourseBackend

  backend = CourseBackend("build/headless/Release/deck_solver.exe")
  summary = backend.solve(seed=42, recording="win42.deckreplay", max_nodes=100000)
  trace   = backend.trace("win42.deckreplay")   # 每一步 {"step", "action", "card", "target", "fingerprint"}
  ```

### 工具 2：完整肉鸽战役自动推演与平衡回归器（`deck_act1`）

- **源码位置**：`chapter/advisor.{h,cc}` + `chapter/replay.cc` + `chapter/main.cc`
- **原理**：在完整 `act::Run`（含探索地图选路、灾变封锁绕行、事件/商店/火堆决策、战斗出牌建议 `Recommend()`）上运行多策略自动推演（最多 32 次策略尝试），输出可确定性重放的 `.act1` 胜线记录。
- **CLI 用法（非常适合小组成员改完卡牌/敌人数值后做回归自检！）**：
  ```powershell
  # 格式：deck_act1 solve <seed> <town|valley|auto|grove|docks> <输出文件> [进阶 0-10]
  .\build\headless\Release\deck_act1.exe solve 42 town town-42.act1 0
  .\build\headless\Release\deck_act1.exe replay town-42.act1

  # 测试进阶 10 三幕完整通关
  .\build\headless\Release\deck_act1.exe solve 42 grove grove-42-a10.act1 10
  .\build\headless\Release\deck_act1.exe replay grove-42-a10.act1
  ```
- **如何让 AI 策略认识你新增的卡牌 / 遗物**：
  - 在 `chapter/advisor.cc` 中检查出牌优先级评分函数与选牌偏好表，为新卡的爆发/过牌/防御价值添加权重即可让 `H` 键局内建议和 `deck_act1` 自动推演立即发挥新卡威力。

### 工具 3：独立进阶 10 深度求解器与多人合作参考仓库（`sts2-a10-solver`）

- **仓库地址**：`https://github.com/YanJiaLe-TongJi/sts2-a10-solver.git`（独立仓库，不混入客户端代码）
- **定位与价值**：
  - 面向《杀戮尖塔 2》v0.114.0 全解锁 A10，底层接入 `CombatSolver 1.0.3` 战斗求解器，上层以 `act1.py` 协调多幕路线/抓牌/事件/商店联合搜索，并支持 **2–4 人合作局房主统一规划出牌与三幕路线**；
  - 仓库内 `strategy/` 目录沉淀了完整的职业卡牌评分（`cards.json`、`character_cards.json`）、分幕策略文档（`第一幕策略.md`～`第三幕策略.md`、`五角色三幕策略.md`）以及多人合作搜索协议（`mod/README.md`、`experiments/coop-search/`），小组成员在设计**新职业卡池数值强度**、**局内 `H` 键出牌助手**和**LAN 双人合作同步架构**时可直接参考！
- **基本用法**（需 Python 3 + .NET 9 SDK + 本地游戏程序集环境）：
  ```sh
  python3 build.py
  python3 act1.py replay examples/v114/silent-ESYF9P6EUR-act3.json
  python3 act1.py search --character ironclad --seed ACT1A102026B --acts 3 --policy expert --combat-effort high --trials 4 --out runs/out.json
  ```

---

## 四、团队提交规范（提交 PR / Push 前自检）

1. **只提交源码、轻量化地图 JSON、SVG/像素图集与文档**，绝不把 `build/`、`out/`、`dist/`、临时截图或 `> 50 MB` 的 `.blend`/`.zip` 大文件提交到 Git；
2. **新增或修改游戏内容后，务必执行 `update_wiki`** 更新 [docs/wiki.html](docs/wiki.html)；
3. **提交前至少跑通 Headless 全部 18 项测试**（有 Windows SDK 环境则跑通全部 25 项 Win32 测试）：
   ```powershell
   ctest --test-dir build/headless -C Release --output-on-failure
   ```
4. **勿触碰第一章基线锁定资产**，新增第二/三章内容优先新建独立源文件（如 `chapter/glacier.cc`、`chapter/forge_depths.cc`），最大化减少多人合并冲突。
