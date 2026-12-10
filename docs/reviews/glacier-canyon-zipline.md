# 大冰峡单向滑索验收

北关肉鸽版已部署。默认仍进入第一章。传入 `--chapter 2 --seed 3` 可进入大冰峡独立试玩，M 打开 3D 作战桌，Tab 打开平面图。第二章场地按参考坐标生成，沿用现有战斗和事件资源，不读取并行制作的 Blender 合模，也不接管第一章存档或原有跨章流程。

## 地图与规则

- 25 个地标以及全部 `fortification_tier` 元数据，40 条双向道路。`rock_gallery → chain_gate` 下落 16.5 米，`upper_trestle → ice_dam` 下落 13.5 米。
- 16 个灾变块完整保留。需求写作 8 家族，但列举的 A1–A3、B1–B3、X1–X3 和参考 JSON 均为 9 个家族代码，因此保留原始 9 个代码。
- 滑索沿发射方向消耗 1 AP，不可逆走。侦察可从任一端跨索查看。区域封锁检查起点到所有开放地标、所有开放地标到山顶洞窟、首领到所有开放地标这三组有向路径。
- 3D 作战桌使用青蓝悬索和顺向箭簇。2D 图及合法目的地提示注明 `[单向滑索 ↓]`。原生客户端消费带遍历类型的移动事件，以 0.70 秒平滑下滑、悬吊前倾、跟随镜头和精确落点表现滑索。

## 种子 0–199

| 检查 | 结果 |
|---|---:|
| 封锁 6 / 7 / 8 个节点 | 30 / 168 / 2 局 |
| 开放 0 / 1 / 2 条滑索 | 4 / 119 / 77 局 |
| 起点无法到达开放点、开放点无法到山顶或首领无法追击 | 0 局 |
| 起点至少两条开放出边、开放底图环秩至少为 6 | 200 / 200 局 |
| 起点到山顶最短距离的最大值 | 9 步 |
| 对比同一封锁布局移除滑索后，至少一个开放点到山顶严格缩短 | 33 局 |
| 起点到山顶严格缩短 | 2 局 |
| 无滑索时完全断路、由滑索解锁 | 0 局 |
| 实际触发并验证 Tier-3 追击事件 | 12 局，另有专门验证首领使用滑索的构造用例 |

## 构建与第一章回归

- Headless x64 Release `ctest` 12/12，0 失败。Win32 Release（`%TEMP%\deck-a1-win32`）`ctest` 15/15，0 失败。包括 `first_act`、`town_campaign`、`town_overview_layout`、`hd2d_framebuffer`（Win32）、Solver 回放与 `wiki_is_current`。
- 第一章三套内嵌地图的旧规则指纹通过固定值回归测试。已有 v2 和 v4 胜线文件通过回放，北关 v5 暂存恢复与胜线通过现有集成测试。
- 第二章原生 `--chapter 2 --seed 3 --zipline-checks` 通过。验证 2D 与 3D 正向选择、空中姿态、单次 AP 扣减、落点及逆行拦截。截图保存在 `%TEMP%\deck-zipline-canyon-final`。
- 部署前后对同一份临时第一章资源运行 `--seed 3 --rules-checks`，两次均通关北关，44 条 PASS 验收日志逐字节相同。15 帧截图中 8 帧像素完全相同，其余每帧最多 134 个像素出现单通道最大 1/255 的差异。日志和截图位于 `%TEMP%\deck-zipline-first-before`、`%TEMP%\deck-zipline-first-deployed`。
- 仅替换 `D:\杀戮尖塔2\第一章河谷镇合模验收版\TownWalk_北关肉鸽版.exe`，部署文件与 Win32 发布构建一致。旧北关肉鸽版保留于 `%TEMP%\deck-zipline-before-deploy\TownWalk.exe`。原版 `TownWalk.exe` 和第二章美术验收目录未修改。

| 文件 | SHA-256 |
|---|---|
| 部署后的 `TownWalk_北关肉鸽版.exe` | `A4B06EFEB120F0A777E21ACE7DAC05CB0FAA03D0305085D918E446C8652D516B` |
| 原版 `TownWalk.exe`（前后相同） | `C905850B3AAB84EBAEFF419E0E49DA546F9EC7FE56A1EAF5DFC920491F4944E6` |

## 本次修改文件

- 地图和引擎。`CMakeLists.txt`、`assets/maps/chapter2_canyon.json`、`core/exploration/exploration.h`、`core/exploration/exploration.cc`、`core/exploration/chapter_map.cc`。
- TownWalk 原生运行时。`scene/chapter1/Source/runtime/` 下的 `chapter_nav.h`、`canyon_scene.h`、`demo.cc`、`town_world.h`、`wartable.h`、`wartable_layout.h`、`wartable_routes.h`。
- 视图和共享演出。`view/zipline_presentation.h`、`view/chapter_scene.cc`、`view/hd2d/landmark_stage.cc`、`view/presentation3d/diorama_map_scene_3d.cc`、`view/presentation3d/diorama_map_scene_3d.h`。
- 测试和文档。`tests/exploration_test.cc`、`tests/town_overview_test.cc`、`docs/exploration.md`、`docs/wiki.html`、`tools/wiki/rules.json`、`scene/chapter1/README.md`、本验收报告。
