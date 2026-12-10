# 第一章河谷镇 · 北关 v2 验收

## 交付

新版为验收资产目录中的 `TownWalk_北关肉鸽版.exe`，同目录的原始 `TownWalk.exe` 保留。新版以同目录 `Assets/` 为默认资源根目录。双击按新种子开局，或用 `--seed 3` 重现实机验收局。

已校验部署版和构建产物的 SHA-256 一致，为 `CB4CFB0B6E779B1480BFE2C9B8195494177041A604D6391CD9593EA5E37A77E2`。原版文件的哈希在复制前后不变。另用已部署 exe 不加 `--assets` 完成了一次原生复验。

- **连片封锁**。8 个灾变家族、10 条含互斥变体的定义。按种子抽 2–3 个区块，封锁 6–8 区，对 7 区组合加权。BFS 验证全部开放区连通、入口至少两条开放出口、北关最多 9 步、开放子图至少 6 个独立环。每条开区到封区的边界都生成带灾因和类型的路口槽位。路障网格和手动碰撞对齐实测步行边界。
- **开放区内容与军情**。至少两处回血、两处升/删牌和两处精英据点。普通直出遗物仅在约三分之一的种子出现，每局最多一处。保留精英、守军后的高风险祭坛和北关首领的遗物。持有「斥候望远镜」才显示已侦察区的敌群、事件与奖励摘要，不能透视未侦察区或封锁区。
- **25 点实景站位与镜头**。从验收包 `chapter.json`、`walk.bin`、`region.bin` 与 `height.bin` 实测，写入英雄、三只敌人、地标和镜头位置。开战全程保留原 3D 场景，战斗立牌有接地阴影、呼吸与消散，鼠标可直接点立牌选目标。屋墙遮挡额外使用验收模型的实体三角网格校验。第 13 步追击用拦截所在节点的站位。
- **羊皮纸军情图**。25 个按地图 Pin 裁切的 Voronoi 多边形共同覆盖底图。已侦察、已访问区按多边形羽化散雾。封锁区直接画成员多边形的并集，隐藏内部点位，用墨纹、徽章与灾因标示。

## 验证

| 项目 | 结果 |
| --- | --- |
| Headless Release CTest | **10/10**，含旧 21 节点战役、wiki 一致性和两项 25 节点几何测试 |
| Win32 Release CTest | **12/12**，另含骨骼与原生帧缓冲测试 |
| 后端随机种子 | 200 个测试种子全部通过图论约束、路口元数据、封锁禁入、配额、两级情报和复现检查 |
| 实测几何 | 25/25 通过走面、街区、净空、落脚高度、间距、视锥、底图覆盖和实体网格视线检查 |
| 第一章遗物密度 | 80 个种子各尝试至多 4 套 Solver 策略，80 个都完成第一章，63 局持有 2–4 件，中位数 4，均值 3.84，均含初始「燃烧之血」。实机种子 3 为了走路障和谷仓，额外绕路拿到 5 件 |
| `deck_act1 solve 3 town` 与回放 | 三章胜利，399 步，终局 16/111 HP。首领依次为巴洛克、知觉恶魔、永世沙漏。回放重新校验全部动作 |
| `build.ps1` 和 `TownWalk --rules-checks` | MSVC x86 编译并链接 `chapter.lib`、`exploration_core.lib`。实机通过封锁拒绝、不扣 AP、原位推镜与画面点选、战利品回到实景和北关胜利 |
| `TownWalk --road-checks` | 36 条道路全部完成双向几何走测。该模式专门核对景观连通，按设计不启用玩法路障 |

v2 北关回放重新生成。上一版同为 v5，但单边封锁的旧开局指纹与本版不同。旧 21 节点广场战役的玩法和回放不变。

## 实机截图

位置为 `%TEMP%\deck-northgate-v2-smoke`，原生渲染 1920×1080。日志为同目录的 `verification.txt`。

| 文件 | 检查内容 |
| --- | --- |
| `01-parchment-blockade-and-fog.png` | 羊皮纸底、区块云雾、开局暗纹封锁、灾因标签 |
| `02-coarse-intel.png` | 默认悬停只显示是否有驻军及未探地标 |
| `03-scoutglass-intel.png` | 同一区块装备望远镜后的敌群、地标和奖励摘要 |
| `04-native-blockade.png` | 教堂外果园坡道实体路障与「东墙坍塌封道」提示 |
| `05-native-enemy-standees.png` | 谷仓探索态像素敌人、接地阴影和西侧断桥路障 |
| `06-native-battle-push-in.png` | 同一谷仓实景推镜、主角站位、敌人立牌上方的血量与意图、底部手牌栏 |
| `07-native-reward.png` | 依然保留实景的简洁战利品浮层 |
| `08-native-northgate-victory.png` | 北关胜利与第一章结算 |
| `09-native-multi-foe-market.png` | 由道路验收触发的集市双敌测试，展示两套独立血条、格挡、意图和真实立牌 |

## 后续正式资产接口

所有路径均相对于 **验收目录**。文件不存在时自动回退到本轮的程序化占位或现有像素素材。

| 路径 | 制作约定 |
| --- | --- |
| `Assets/parchment_map.png` | 建议 1536×1024，左上原点，与原 `overview.png` 的地图投影一致。不要烘焙云雾、地标文字或封锁色。道路、徽章、文字与云雾由运行时叠加 |
| `Assets/blockades/bridge_collapse.obj` | 断桥残木 |
| `Assets/blockades/rubble_slide.obj` | 塌方巨石 |
| `Assets/blockades/spiked_barricade.obj` | 尖刺木拒马 |
| `Assets/blockades/siege_wreckage.obj` | 燃烧的攻城残骸 |
| `Assets/enemies/VALLEY_RAIDER.png`、`VALLEY_PATROL.png`、`VALLEY_THROWER.png`、`VALLEY_GUARD.png`、`VALLEY_HORN.png`、`VALLEY_SPIDER.png`、`VALLEY_BARLOK.png` | 透明 RGBA 单帧立牌、脚底贴下缘。游戏按物种绑定、按相机面向渲染、以近邻采样保持像素边缘 |

OBJ 用本地坐标，原点为路障接地点，Y 向上，Z 朝封锁区，横向 X 归一化到约 `[-0.5, 0.5]` 并按实际道路宽度缩放，Y/Z 以米为单位。加载器接受 `v`、`f` 与常见 OBJ 面索引，按路障种类提供材质色，不读取 MTL 贴图。碰撞跟随路口，不依赖美术网格。物种 PNG 和地图 PNG 需使用上表中的准确文件名。

## 变更位置与复跑

- 规则与数据：`assets/maps/chapter1_town.json`、`core/exploration/{exploration.h,exploration.cc,chapter_map.cc}`、`chapter/{town.cc,valley.h,model.h,cards.cc,run.cc,advisor.cc}`。
- 原生：`scene/chapter1/Source/runtime/{demo.cc,overview.h,encounter.h,chapter_nav.h,market_render.h,town_world.h}`。沿用 `build.ps1` 编译。
- 测试与说明：`tools/generate_town_staging.py`、`tests/town_campaign_test.cc`、`CMakeLists.txt`、`tools/wiki/rules.json`、`docs/wiki.html`、`docs/exploration.md`、两处 README 和本报告。

```powershell
$assets = 'D:\杀戮尖塔2\第一章河谷镇合模验收版'
python tools/generate_town_staging.py "$assets\Assets" --visibility
powershell -ExecutionPolicy Bypass -File scene/chapter1/Source/runtime/build.ps1 -OutputDir "$env:TEMP\deck-northgate-v2-townwalk"
& "$env:TEMP\deck-northgate-v2-townwalk\TownWalk.exe" --assets $assets --seed 3 --rules-checks "$env:TEMP\deck-northgate-v2-smoke"
```

仅重生成站位时追加 `--write`，需要 NumPy。若本机未配置外置验收资产，CTest 仍跑后端拓扑与站位元数据测试，可通过 `-DTOWN_SURVEY_ASSETS=...` 接入外置栅格与模型测试。
