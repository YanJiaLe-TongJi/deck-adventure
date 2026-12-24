# 第一章 · 河谷镇

从镇外三岔口出发。WASD 或方向键在实景中移动，M 打开羊皮纸军情图，点击开放的相邻地点可沿实路前往。悬停在已侦察地区查看军情，暗纹区域开局即显示灾变原因且不可通行。Tab 切换路标，Q/F 转向，H 显隐界面。

靠近敌人立牌、按 E 或点击立牌可进入原地战斗。镜头推近时仍显示当前 3D 街区，数字键对当前目标出牌，点击敌人换目标，空格结束回合。清怪后可按 E 或点击微光查看地标。抵达北关并取胜，或通过超时追击战，均可结算第一章。上一版试玩和模型见[历史发布页](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/tag/river-town-ch1-2026-12-08)。

## 文件与建模

- [25 地点布局与邻接关系](Source/layout/chapter-one.json)按缩略图编号；[交接记录](Source/建模交接.md)列出逐点入口与复查位置。旧交接中提到的 `Preview/` 指完整本地交付目录。
- [Source/inputs](Source/inputs/) 保留已有街区的 Blender 输入，[Source/layout](Source/layout/)、[Source/roads](Source/roads/) 和 [Source/shared](Source/shared/) 构建街区、道路与可走面。[Assets](Assets/) 提供输入的材质、着色器、独立场地数据。[Reference](Reference/) 保存生成脚本需要的材料参考。
- 下载整章文件可直接旋转、选择网格、按地点顶点组选区。相机 02 看桥梁—军械库—岗楼，相机 03 看桥底，相机 04 看下院接坡。
- 独立场地包按原始 `Models/`、`Reference/` 层级解压到本目录。只运行试玩时，单独解压 Windows 包即可。

## 构建与复核

从本目录运行以下命令，使用带 Python 与 NumPy 的 Blender（验收版本 5.3）。构建会写入 `Models/`、`Review/` 与 `Assets/nodes/town/`。请在独立检出目录生成，以保留手动保存的模型版本。

```powershell
blender --background --python-exit-code 1 --python Source/layout/build.py
blender --background --python-exit-code 1 --python Source/layout/chapter_assembly.py
blender --background --python-exit-code 1 --python Source/verification/assembled_chapter.py
```

[原生构建脚本](Source/runtime/build.ps1)使用仓库的 Win32 Ninja Release 目录构建 `town_walk` 目标。可传入 `-EngineBuild`、`-VsRoot`、`-SdkDir`、`-OutputDir` 和 `-GamePackage`。后者应包含依赖 DLL 与 `licenses/*.txt`。各平台的第三方许可在 [Licenses](Licenses/)。

```powershell
powershell -ExecutionPolicy Bypass -File .\Source\runtime\build.ps1 -OutputDir "$env:TEMP\TownWalk"
& "$env:TEMP\TownWalk\TownWalk.exe" --assets "D:\杀戮尖塔2\第一章河谷镇合模验收版" --seed 3
& "$env:TEMP\TownWalk\TownWalk.exe" --assets "D:\杀戮尖塔2\第一章河谷镇合模验收版" --seed 3 --rules-checks "$env:TEMP\TownWalk-verify"
```

`--assets` 指向含 `Assets/` 的验收目录。不传时从 exe 所在目录加载资源。不传 `--seed` 时每次启动使用新种子。`--rules-checks` 验收军情图、区块封锁、实景推镜、战利品与北关通关。`--road-checks` 验收全部 36 条路的双向几何通行，不启用玩法路障和守军。

## 第二章大冰峡独立试玩

双击 `GlacierWalk_第二章雪岭试玩版.exe` 直接进入大冰峡。北关肉鸽版默认进第一章，加 `--chapter 2` 时自动探测相邻的第二章验收目录。第二章优先读取自己目录的 `Assets/`，不会把河谷镇作战桌当成雪岭资产。`--assets` 可显式覆盖场景资源目录。

第二章交互试玩默认是「自由巡景（无怪）」。25 个地点、40 条双向道路和两条单向滑索全开放，不消耗行动力，也不会在山顶触发战斗。加 `--combat` 恢复遭遇、随机封锁和超时追击。原生自动化检查始终使用完整规则。

两章均可用 M 打开 3D 作战桌，鼠标或 F 切换「快速移动」。默认选点后合桌，按道路步行或滑索下行。勾选后，棋子约 0.35 秒到达，实景脚点立即更新，巡景时可留在地图继续选点。肉鸽模式下，快速移动仍会扣除 AP 并更新视野，遇守军、首领、事件或三级追击会在落子后合桌。实景按住任一 Shift 会以 2 倍速步行，滑索仍固定 0.70 秒。

第二章桌面采用霜蓝光、三层冷雾、128 片雪花和 24 道风纹。若桌面美术未交付，冷木、雪山卷轴、雪灯、迷你堡垒和滑索塔都有程序化保底。可在本章 `Assets/wartable/` 添加 `snowflake_particle.png` 与 `wind_streak.png` 替换天气贴图。Tab 打开平面图，平面图继续使用实景赶路。

```powershell
& "$env:TEMP\TownWalk\TownWalk.exe" --assets "$AssetRoot" --chapter 2 --seed 3 --zipline-checks "$env:TEMP\Canyon-verify"
```

### 第二章分块资源与性能验收

- `Assets/chunks/chunks_manifest.json` 为可选清单。`chunks[]` 包含五条记录，每条提供 `id`、`name`、`mesh`、`nodes`、`triangles`、`aabb_min`、`aabb_max`、`adjacent_chunks`。节点首选地图英文键（如 `rock_gallery`），也支持从 1 起算的美术编号。`backdrop_cards` 提供 `mesh` 与 `triangles`。参见仓库里的 `tests/fixtures/canyon_chunks_manifest.json`。
- OBJ 使用地图锚点的世界坐标（Y 向上），`mesh` 相对 `Assets/chunks/`。读取 479,255 面真实分块，按 MTL 使用最近邻贴图。冷杉卡透明裁切并写深度，寒雾在透明队列中排序。缺失或无效的清单会回退到五个内置空间分块，单个 OBJ 缺失则只回退对应块。道路和滑索以地图的测绘路径为准，节点附近自由移动采样实景地面并测试墙面。清单邻接从 40 条双向道和 2 条单向滑索重新推导。
- 引擎在进入场景时准备绘制缓冲，行进时只切换分块根节点，不在 0.70 秒滑降中读盘或上传分块。停驻时只绘制脚下块及当前节点出边的一跳邻块，出发前另确保目的块就绪，落地按目的节点重算。`kUnloaded` 指停绘，缓冲仍保留在内存中。
- 远景层独立于分块。`Assets/textures/ch2_peaks_backdrop.png` 缺失时用内置冷蓝雪峰纹理，32 面保底幕布始终覆盖相机视野。`backdrop_cards.obj` 存在时以世界坐标、OBJ UV 叠加远景。实际面数由创建的网格统计，不依赖清单声明的面数。

```powershell
& "$env:TEMP\TownWalk\TownWalk.exe" --assets "$AssetRoot" --chapter 2 --seed 3 --perf-checks "$env:TEMP\Canyon-perf"
```

`--perf-checks` 在 `verification.txt` 输出 25 个停驻点的分块、静态网格面数和批次数，随后执行原生滑索冒烟测试。可加 `--zipline-launch 11` 或 `--zipline-launch 16` 指定出发点，所选线路须在当前种子中开放。帧间隔取自本次运行环境，仅供同机比较。正常进游戏时不显示这些指标。

`$AssetRoot` 指向含第二章 `Assets/` 的目录。原生检查验证作战桌滑索标记、单次 AP 扣减、空中滑降、精确落点和逆行拦截。`--live-checks <输出目录>` 另验收真实模型、原生风雪、Shift、鼠标/F 开关、棋子跳点与地图到战斗的衔接，并输出帧缓冲截图。

[v2 验收报告和正式美术替换接口](../../docs/reviews/river-town-northgate-v2.md)。
