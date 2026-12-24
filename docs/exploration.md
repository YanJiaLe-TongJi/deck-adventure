# 第一章河谷小镇 · 自由探索

## TownWalk 北关战役

新闭环由 `act::StartTown(seed)` 显式启用，使用 `assets/maps/chapter1_town.json`。地图编号、地名和道路端点与验收场景的 `Assets/chapter.json` 对齐，TownWalk 加载时也会校验绑定。原 `StartValley` 仍以裂泉广场为首领点，下面的广场演出和 v2/v3/v4 回放说明仍适用于原战役。

- 开局从 8 个灾变区块家族中抽 2–3 组。封锁 6–8 个节点，优先 7 个，保证所有开放节点连通、入口至少两个出口、独立环不少于 6、北关最多 9 步可达。跨区花 1 AP，同区走路和互动免费。10 AP 用完后，额外第 1/2/3 步依次触发增援、戒严和追击。军令可返还 1 AP，但不会降低已触发的警戒。
- 封锁区开局可见。WASD 和 M 地图都不能穿越封锁边界，实景路口会显示路障和灾变原因。到访揭开相邻开放街区，侦察事件沿开放路网扩散两跳。悬停只显示粗粒度军情，持有「斥候望远镜」才显示已侦察地块的具体敌群、事件和奖励摘要。
- 事件与驻军只分配到开放节点。每局至少有两个回血点、两个升/删牌地点和两处精英遗物来源。普通地标遗物仅在部分种子出现，每局至多一个，守军后的高风险祭坛和北关首领奖励不受这项上限影响。守军清除前不能搜刮或离开该处，结算后回到同一场景，每个地标互动槽独立结算一次。
- 守军编队按弱敌、城内常规和精英池无放回分配。普通战、精英、神谕和首领分别抽 T1 卡牌，北关必出三张不同的 Rare。基础与高阶遗物池分别抽取，已持有的不会重复发放，池空返 30 金。
- `act::Travel`、`act::Interact`、`act::CombatAction` 和 `act::Choose` 是客户端和求解器共用入口。行动回放通过 `CAMPAIGN 5` 复现并校验迷雾、占领、被消耗的互动槽及战斗状态。可用 `deck_act1 solve <seed> town <recording>` 和 `deck_act1 replay <recording>` 从命令行验证三章回放。TownWalk 默认启动第一章，第二章独立试玩通过 `--chapter 2` 启动，不覆盖第一章存档。
- 本版的 25 节点封锁规则与上版单边路障不同，原 v5 北关录制会因开局指纹不同而拒绝载入。原 21 节点广场战役和对应旧版回放仍保留。

## 第二章大冰峡 · 单向滑索

`SecondChapterMap()` 内嵌 `assets/maps/chapter2_canyon.json`。25 处地标沿用参考图的顺序和 Cocos 坐标，40 条普通道路双向，崖壁凿岩窄廊 → 河谷铁锁卡口、第二高崖栈道 → 冰坝水门关为 16.5 米与 13.5 米的单向下行滑索。下滑消耗 1 AP，抵达后照常结算地标或追击。滑索两端可以相互侦察，但不能沿索折返。

地图保留参考配置的 16 个灾变块和九个家族代码（A1–A3、B1–B3、X1–X3）。筛选保证入口到每个开放点、每个开放点到山顶洞窟以及首领下山追击均有合法方向的路径。入口保留至少两个开放出口，至山顶至多九步，开放底图的环秩至少为六。10 AP 和三段超时机制与第一章一致。

`directed` 可写作 `one_way`，`traversal` 可写作 `kind`。普通道路省略两项时仍双向，第一章地图的规则指纹和回放格式不变。`fortification_tier`、`map_pin` 和 3D 坐标是展示元数据，不影响规则指纹。`PlayerMovedEvent` 携带遍历类型，客户端据此切换为 0.70 秒的悬吊下滑。TownWalk 的 M 作战桌与 Tab 平面图均使用相同的合法目的地列表。

大冰峡独立试玩目前使用由坐标生成的 3D 冰峡地形与现有战斗内容，不依赖另行制作的 Blender 合模。启动参数与原生验收方式见 [TownWalk 构建说明](../scene/chapter1/README.md)。

## 广场战役（原客户端）

从单人标准冒险进入河谷小镇。把鼠标指向双塔南门或断翼风车，向上滚动可看近景，向下滚动回到全景。青环是队伍，金环和路面光点指向当前可走的地标，红圈围住本局两处路障。点地标可以查看目的地，再点一次或按回车前进。右侧列表支持数字键直接移动。关闭游戏后点「继续冒险」可从上次结算处继续。

## 行动力和追击

| 总步数 | 移动后的结果 |
|---|---|
| 1–10 | 每步消耗 1 点行动力。已结算的房间可折返，战斗、事件和奖励各结算一次。 |
| 11 | 烽火升起，镇内转入黄昏。此后开打的首领获得 8 点初始格挡和 2 点力量。 |
| 12 | 广场战吼和冲击波出现，全镇进入戒严。此后每场战斗中所有敌人开场再加 1 点力量，玩家获得 1 层易伤。 |
| 13 | 督军从广场沿最短通路拦截队伍，取代目的地内容。首领额外获得 8 格挡、2 力量，启用破门冲锋和烬印追击。获胜可领取常规首领奖励和 45 金追击赏金。 |

想快速验收演出，可以从入口走向征粮哨卡，在干草车旁找到磨坊主，完成一个选项，再沿同一条路往返。第 12 步回到入口，第 13 步走向战火牧场，可以看到巴洛克沿仍然畅通的道路追到牧场。主动抵达广场同样可以过章，当时的警戒等级决定首领开场状态。两条胜利路径都在首领奖励结算后进入现有的第二章。

## 模块与依赖

```mermaid
classDiagram
    class ChapterMapConfig
    class ExplorationEngine {
        +Clone()
        +GetLegalMoves()
        +StepMove(destination)
        +ShortestPath(from, to)
        +ResolveEvent()
        +ResolveBattle(won)
        +TakeEvents()
    }
    class BattleLaunchContext
    class MapEvent
    class DioramaMapScene3D
    class CampaignAdapter
    class Solver
    ExplorationEngine --> ChapterMapConfig : 共享只读图
    ExplorationEngine --> MapEvent : 按顺序产生
    MapEvent --> BattleLaunchContext : 战斗请求
    DioramaMapScene3D --> MapEvent : 消费演出队列
    DioramaMapScene3D --> ChapterMapConfig : 地标与道路曲线
    CampaignAdapter --> ExplorationEngine : 移动与结算
    CampaignAdapter --> BattleLaunchContext : 初始化真实战斗
    Solver --> ExplorationEngine : 查询可达路线
```

| 文件 | 职责 |
|---|---|
| `core/exploration/exploration.{h,cc}` | 纯 C++17 探索库。`ExplorationCore` 是 `ExplorationEngine` 的公开别名。 |
| `core/exploration/chapter_map.cc` | 读取 JSON 字段、坐标和符号 ID，提供内嵌配置入口。 |
| `assets/maps/chapter1_map.json` | 21 个地标、29 条具名道路、5 个候选路障、计步与战斗修正。 |
| `chapter/valley.{h,cc}`、`chapter/run.cc`、`chapter/combat.cc` | 地标内容、真实战斗初始状态、专属意图、事件与奖励结算。 |
| `chapter/advisor.cc`、`chapter/replay.cc` | 路线建议、种子回放、存档校验。 |
| `view/presentation3d/diorama_map_scene_3d.{h,cc}`、`view/chapter_scene.cc` | 沙盘、射线拾取、路障实例、灯光、棋子行进、镜头和 HUD。 |
| `assets/3d/valley/`、`assets/3d/registry.json` | 河谷运行时网格、贴图、报警音及模型绑定。 |
| `tests/exploration_test.cc`、`tests/valley_campaign_test.cc`、`tests/exploration_gui.py` | 图规则、真实战斗和存档适配、Windows 客户端实测。 |

### 地图数据和确定性

入口三岔分别通向西侧谷仓、中央征粮哨卡和东侧废教堂。29 条可选路线沿 Blender 道路中线、桥面和踏步连接 21 处遭遇地点。钟楼和攻城营地是上城路线途经的地标，北关和雪道位于首领广场后方。每局用 SplitMix64 洗牌 5 个路障候选点，按顺序尝试封闭其中两条路，同时检查全图连通和到首领的距离。新版的 10 种组合都能在 6 步抵达首领。

引擎按节点索引排序邻居，同长路线的 BFS 结果可以稳定复现。克隆对象共享只读地图，独立保存当前位置、断路、行动力、节点状态、待结算战斗和事件队列。非法移动不会消耗步数。首次进入事件后，选牌、升级或移除等子步骤完成才会清空地标。第 13 步优先拦截，即使此步刚好抵达广场，追击路径也合法地只含广场自身。

开局优先读取程序旁的 `Resources/maps/chapter1_map.json`。单独分发的无头程序内嵌同一份源 JSON。模型位置为 Cocos 世界坐标（米，Y 向上），`offset` 可单独调整标记位置。`bends` 存储按起终点顺序排列的三维路面采样点，折返会反向使用整条曲线。路障由注册表将 `roadblock_prop_id` 绑定到模型。调整玩法参数会改变 v4 回放指纹，坐标和材质可以独立迭代。v2、v3 存档仍按原版地图恢复。

新章节可用 `LoadChapterMap(stream)` 加载另一份数据，然后将只读配置和种子传给引擎。节点顺序支持任意排列，入口和首领通过类型识别。新敌人、事件与美术资产由章节内容适配器和视觉注册表绑定。第一章近景战斗使用遇敌地标的沙盘地形，战斗角色、卡牌输入和数值结算沿用现有系统。

## 运行验证

```powershell
cmake -S . -B out/exploration-headless -DBUILD_TESTING=ON
cmake --build out/exploration-headless --config Release --parallel
ctest --test-dir out/exploration-headless -C Release --output-on-failure
out/exploration-headless/Release/deck_act1.exe solve 2 valley out/valley.act1
out/exploration-headless/Release/deck_act1.exe replay out/valley.act1
python tests/exploration_gui.py dist/exploration/windows/deck_game.exe --evidence out/valley-frames
```

独立测试对 200 个种子用另一套 BFS 验证连通性与步数上限，并覆盖折返、断路拦截、克隆隔离、三个警戒等级、广场原地拦截、普通胜利与追击胜负。集成测试验证实际初始状态、动态意图、追击金币、第二章交接以及存档恢复。图形测试在临时存档栏中用实际鼠标拾取地标，走完 13 步并截图。

新版源文件是验收目录里的《第一章 · 河谷镇沿街重搭.blend》。在 Blender 后台打开该文件，运行 `tools/blender_valley/export_street_town.py` 导出建筑与地形，运行 `tools/blender_valley/survey_street_town.py` 采样桥面、楼梯和街道。建筑保留模型贴图和实时光照，地面和桥梁使用在完整场景里烘焙的光影。旧版 v4 探索存档由开局指纹识别，沿用 `chapter1_legacy.json` 对应的模型和路线。

## 原生双章试玩

TownWalk 的快速移动与实景步行通过同一探索引擎提交。行动力、警戒、方向限制与视野不因地图模式改变。快速移动同时更新实景脚点与分块可见性，作战桌保留地标缓冲，只刷新路线与情报。安全点落子后留在桌面，强制遭遇在落子后切入实景。

雪岭实景读取外部 OBJ/MTL 及像素贴图，当前节点和合法方向的一跳邻块参与绘制，雪山远景独立常驻。地图天气仅由第二章的作战桌时钟驱动。Shift 对实景步行距离乘 2，对走路帧率乘 1.7，保持滑索用时不变。

随验收资产可用时，`canyon_exported_obj` 验证清单与真实几何，Win32 的 `canyon_native_client` 和 `town_native_rules` 用原生事件和帧缓冲验证两个章节。启动方式、控制和采集命令见 [TownWalk 试玩说明](../scene/chapter1/README.md)。
