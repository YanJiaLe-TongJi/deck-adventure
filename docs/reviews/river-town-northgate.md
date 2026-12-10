# 第一章河谷镇 · 北关闭环验收

## 结论

TownWalk 已接入 `chapter.lib` 与 `exploration_core.lib`。验收场景包含 25 个编号地点与 36 条双向道路，新玩法从 01 镇外三岔口出发，以 25 雪线北关为首领点。广场版与更早的战役入口、地图和回放保留。

## 核心设计

| 验收项 | 实现 |
| --- | --- |
| 路网与超时 | 开局 10 AP，从 6 条候选中封锁 2 条。BFS 同时约束全图连通与北关最短路不超过 9 步，未封路基准为 7 步。耗尽 AP 后依序触发增援、戒严和沿路追击。追击胜利额外奖励 45 金。 |
| 迷雾与占领 | 开局可见入口、三处开放邻区及北关。每次到访开放邻区，侦察事件沿开放路网翻开两跳。清剿后在同一地点解锁独立互动槽，折返扣 AP，不重发战利品。 |
| 事件与守军 | 20 个地标事件按生态和专属标签分配。每局至少 3 处回血、2 处升/删牌、3 处遗物来源、4 处精英据点。外围、常规、精英编队无放回抽取。北关固定巴洛克，精英和追击保留动态意图。 |
| 卡牌和遗物 | 常规、精英、神谕和首领分别使用 T1 卡牌权重，保留稀有补偿，首领必给三张不同 Rare。基础和高阶遗物分池，池内排除已持有遗物，空池回补 30 金。 |
| 兼容与复现 | `StartTown` 显式启用北关战役，`Run` 复制和 `ExplorationEngine::Clone()` 保持状态独立。v5 动作记录覆盖新互动，旧版 v2/v3/v4 回放入口和结算保留。 |
| 客户端入口 | 走过合法街区边界才扣 AP。M 查看迷雾、敌方红旗、精英、路障和警戒；E 或点击实景光点触发战斗或地标。真实战斗和发奖均经由同一份 `act::Run`。 |

## 验证结果

| 验证 | 结果 |
| --- | --- |
| Headless Release CMake、`update_wiki` 与 `ctest --output-on-failure` | 8/8 通过。包含 `exploration_rules`、`valley_campaign`、`town_campaign`、`first_act`、`battle_rules`、`solver_replay`、`wiki_is_current`、`python_solver_backend`。 |
| Win32 Release CMake 与 `ctest --output-on-failure` | 10/10 通过。另含 `skeletal_playback`、`hd2d_framebuffer`。 |
| TownWalk 的 MSVC x86 `build.ps1` | 编译、链接、DLL 部署成功。产物位于 `%TEMP%\deck-northgate-townwalk\TownWalk.exe`，未覆盖验收目录的旧程序。 |
| `town_campaign` | 压测 200 个种子；验证迷雾展开、两跳侦察、两槽防重复、四池及配额、第 10–13 步、北关和追击结算。固定种子另外执行未改数值的教堂到北关全流程及 v5 恢复。 |
| TownWalk `--rules-checks` | 种子 3 实景跑通三岔口 → 教堂双怪 → 选牌 → 回到教堂 → 神谕 → 北关胜利。截图及日志在 `%TEMP%\deck-northgate-smoke`。 |
| TownWalk `--road-checks` | 36 条道路均完成双向几何走测。此模式不启用随机路障，避免将有意封路视作模型断路。 |
| `deck_act1 solve 3 town` / `replay` | v5 三章胜线 508 步，回放通过。首领顺序为巴洛克、知识恶魔、永世沙漏。 |

## 改动文件

- 地图与探索核心 · `assets/maps/chapter1_town.json`、`core/exploration/{chapter_map.cc,exploration.h,exploration.cc}`
- 战役、内容与求解回放 · `chapter/{town.cc,valley.h,valley.cc,model.h,run.cc,combat.cc,advisor.h,advisor.cc,replay.cc,main.cc}`
- 原生客户端 · `scene/chapter1/Source/runtime/{chapter_nav.h,demo.cc,encounter.h,overview.h,build.ps1}`
- 构建与单测 · `CMakeLists.txt`、`tests/town_campaign_test.cc`
- 说明与图鉴 · `README.md`、`docs/exploration.md`、`scene/chapter1/README.md`、`tools/wiki_catalog.cc`、`tools/wiki/rules.json`、`docs/wiki.html`、本报告

## 使用与边界

```powershell
& "$env:TEMP\deck-northgate-townwalk\TownWalk.exe" --assets "D:\杀戮尖塔2\第一章河谷镇合模验收版" --seed 3
```

TownWalk 在第一章结算后显示通关页，第二、三章继续由后端和命令行支持。TownWalk 未接存档槽，战斗立绘继续使用现有的示意素材，怪物、意图及数值来自正式后端。原生实景验证走正常北关路线，追击机制与奖励由无头用例验证。
