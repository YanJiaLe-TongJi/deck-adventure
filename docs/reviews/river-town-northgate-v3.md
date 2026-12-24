# 第一章河谷镇 · 北关 v3 验收

## 交付与改动

已用 `scene/chapter1/Source/runtime/build.ps1` 生成 Win32 Release `TownWalk.exe`，部署到 `D:\杀戮尖塔2\第一章河谷镇合模验收版\TownWalk_北关肉鸽版.exe`。部署件与构建件的 SHA-256 均为 `6BC567F546233276C9D66F8451A05E25447127E442FC66B6056EF4FE1545E367`。同目录原始 `TownWalk.exe` 哈希不变，未写入验收目录的美术资产。

| 改动文件 | 验收项 |
| --- | --- |
| `runtime/demo.cc`、`town_camera.h`、`town_camera_rig.inc` | 使用探索机位的俯角、视距和 24° FOV。到位后全程只做不到 1.86 米的水平缓动，战斗立牌在手牌区上方。 |
| `runtime/overview.h`、`overview_fog.h` | 雾上显示开放区淡墨节点和道路，封锁区内部不绘制拓扑。未探明区即使持望远镜也只提示迷雾。正式云雾 PNG 用双层缓慢漂移并沿 Voronoi 边界羽化，无 PNG 时回退到多层 FBM 卷云。 |
| `runtime/town_world.h`、`market_render.h`、`blockade_obj.h` | OBJ 支持四种常见面索引写法及负索引，有 UV 与同名 PNG 时用近邻采样和哑光光照。无贴图或无 UV 的面保持类别着色，缺模型时保留原程序化路障。 |
| `assets/maps/chapter1_town.json`、`core/exploration/{exploration.h,chapter_map.cc}`、`tools/generate_town_staging.py`、`CMakeLists.txt`、`tests/town_blockade_obj_test.cc` | 更新站位与探索朝向元数据，复测全部 25 区的走面、屏幕安全区、立牌正中和两侧实体遮挡，增补 OBJ 解析回归。 |

表中 `runtime/` 位于 `scene/chapter1/Source/`。

## 测试与实机截图

- Headless Release `ctest --output-on-failure` **11/11**，Win32 Release **13/13**。均含 `wiki_is_current`、`town_campaign`、`town_staging_survey`、`town_staging_sightlines` 和新增的 `town_blockade_obj`。
- 部署版 `--seed 3 --rules-checks "$env:TEMP\deck-northgate-v3-smoke"` 退出码为 0，共 9 张 1920×1080 原生截图。日志为该目录的 `verification.txt`。
- 主验收加载正式羊皮纸、云雾和敌人图片，种子 3 的 9 处路障均加载正式 OBJ 和同名 PNG。预验收另覆盖了缺少模型与云雾图片时的程序化回退。
- `--road-checks` 额外通过 36 条道路的双向走测。集市双敌画面位于 `%TEMP%\deck-northgate-v3-roads\09-market-battle.png`。

| 主验收截图 | 检查内容 |
| --- | --- |
| `01-parchment-blockade-and-fog.png` | 正式云雾、雾中路径与节点、封锁徽章与暗纹 |
| `09-unseen-hover-with-scoutglass.png` | 持望远镜悬停有驻军的未探明区，不泄露军情 |
| `05-native-enemy-standees.png`、`06-native-battle-exploration-view.png` | 同场景战前战中对照，视角和距离不变，立牌在手牌栏上方 |
| `04-native-blockade.png`、`08-native-northgate-victory.png` | 路障拦截不扣行动力，种子 3 可完成北关战役 |
