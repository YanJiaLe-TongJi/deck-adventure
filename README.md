# 卡组构筑冒险 · Deck Adventure（HD-2D 联机肉鸽构筑冒险）

> **2026《程序设计范式》期末项目 · 选题三「联机卡组构筑冒险（参考《杀戮尖塔》）」**  
> **技术栈**：C++17 · Cocos2d-x 4.0（Win32 OpenGL）· Blender 5.x HD-2D 3D 场景与 3D 沙盘 · 离线确定性 Solver 后端

本项目融合 **《八方旅人》风格 HD-2D 实景 3D 探索**、**3D 实体羊皮卷作战桌战略规划**、**《杀戮尖塔》式回合制卡组构筑战斗** 与 **离线确定性求解器验证**。

## 下载与启动

在 [GitHub Releases](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/latest) 下载 Windows 便携包，完整解压后双击 `DeckAdventure.exe`。请保留 `Chapters`、`LAN` 和 `chapter-packages.txt` 的相对位置。

- **新的冒险** 从河谷镇出发，依次经过雪岭冰关和矮人熔炉，牌组和遗物随角色过章。
- **章节选择** 用初始牌组直接进入任一章。探索时连按两次 Esc 结束本局并返回标题，本局进度不会保留。
- **局域网联机** 打开随包提供的 Windows 客户端，支持 2 到 4 名玩家。每台电脑运行同一个版本。
- **操作说明** 可随时在标题页查看。菜单支持鼠标点选、方向键或 W/S 移动、Enter 确认和 Esc 返回。

[三章实景运行时与回归手册](docs/THREE_CHAPTER_RUNTIME.md) 记录了直接启动参数、场景检查和发布打包方式。

> **多台 Windows 电脑联机**　每人打开同一份 `DeckAdventureLAN.exe`。房主开房并统一结算，1–3 名队友在局域网直连。见[开房与加入](coop/lan/先读我.txt)和[原生战斗、构建与验证](coop/lan/README.md)。
> 旧版网页联机保留在 [浏览器版说明](coop/server/README.md)，两版房间使用不同协议。

---

## 一、文档导航（小组成员必读）

| 文档 | 内容说明 | 适合谁看 |
| --- | --- | --- |
| [**多 Agent 协同分工与工程验收规范**](AGENTS.md) | 本项目多模型分工（主控 + `gpt-6.2-sol` + `gpt-6.2-astra`）、6 阶段章节流水线、文件隔离与 Windows 防雷规范 | 全体成员 / AI Agent |
| [**整体设计思路、三章结构与协作分工路线图**](docs/ARCHITECTURE_AND_ROADMAP.md) | 游戏整体设计哲学、三章地图结构规划（含未完成部分）、现有机制总览、**按模块拆分的小组分工与验收标准** | 全体成员 |
| [**第一、二章 3D 地图技术规范与资产管线**](docs/MAPS_CHAPTER1_AND_CHAPTER2.md) | 河谷镇（25 节点）与大冰峡要塞（25 节点 + 单向滑索）拓扑详解、Blender↔Cocos 坐标轴规范、5-Chunk 分块流式加载、导航/光照烘焙协议、3D 作战桌清单规范与第三章复用 Checklist | 地图 / 美术 / 渲染 / 探索开发 |
| [**后端内容扩展接口与 Solver 求解器使用手册**](docs/EXTENSION_GUIDE_BACKEND_AND_SOLVER.md) | **手把手注册指南**：如何添加**角色、卡牌、敌人/Boss、遗物、药水、事件、章节地图 JSON**（附完整代码模板与必改点），以及 `deck_solver`、`deck_act1`、`sts2-a10-solver` 三套求解器的完整用法 | 数值 / 卡牌 / 怪物 / 事件 / 联机开发 |
| [**离线中文游戏 Wiki（自动生成）**](docs/wiki.html) | 覆盖全部 40 张卡牌、敌人图鉴、招式意图、事件分支、遗物、药水与结算规则；修改代码后可用 `update_wiki` 一键刷新 | 全体成员 / 数值策划 |
| [探索规则核心设计](docs/exploration.md) · [河谷镇运行时说明](scene/chapter1/README.md) | 探索状态机细节与 `TownWalk` 运行参数补充 | 引擎维护 |

---

## 二、当前开发进度总览

### 已完成（主线最新可用）

- **核心规则引擎（Headless 纯 C++17，跨平台零渲染依赖）**
  - `core/exploration`：有向/无向图探索引擎、**10 行动点（AP）+ 超时三阶警戒与 Boss 追击**、**连通性验证的 7 节点随机灾变封锁**、**战争迷雾与侦察**、**单向滑索（`directed + kZipline`）**、**自由巡景无怪模式（`kScenicRoam`）**。
  - `chapter/`：完整《杀戮尖塔》风肉鸽战役循环（40 张卡牌、24 件遗物、6 种药水、完整敌人/精英/Boss 意图状态机、区域事件、商店/营火/宝箱/奖励、A0–A10 十级进阶、确定性随机种子与完整回放/断点续玩）。
  - `solver/` + `chapter/advisor.cc`：确定性战斗求解器 `deck_solver`（带 Python `CourseBackend`）与整章胜线自动推演/回放校验 `deck_act1`。
- **第一章 3D 场景与 3D 沙盘：「河谷镇 · 雪线北关」**（`assets/maps/chapter1_town.json`）
  - 25 节点、36 条双向街道连续行走，完整 Blender 烘焙场景与 `walk.bin / height.bin / region.bin / floor_ao.png / lights.json`。
  - 3D 实体羊皮卷作战桌（45° 展开卷轴动画 → 俯拍沙盘、烛火与羽毛笔、25 处独立微缩建筑模型、灾变 3D 废墟/烧穿羊皮纸与火焰特效、体积迷雾、快速移动 `F`）。
  - 街区就地开打（保持探索俯视角）、全 25 节点生态特征与军情侦察。
- **第二章 3D 场景与 3D 沙盘：「凛冬雪岭 · 大冰峡要塞」**（`assets/maps/chapter2_canyon.json`）
  - 25 节点狭长 S 型双线冰峡（左低冰河谷底 vs 右高绝壁木栈道 + 3 处跨峡枢纽 + **三联穿堡群 `24/23/19 -> 25`** + **两条高→低单向滑索 `11->09`、`16->18`**）。
  - **5-Chunk 空间分块流式加载 + 实机空间视锥补载**（总面数 `<= 50 万`、0 共面闪烁、60fps 流畅）+ 独立远景山幕 `Backdrop_Cards`。
  - **HD-2D 长焦景深管线**：`24°` 长焦、`33.5 m` 扩大视野、`near = 2.5 m` 高精度深度缓冲、16-tap 远景散景虚化、24 盏最近动态暖光、`floor_ao` 与 `travellerShadow`。
  - **操作与演出细节**：`Shift` 2 倍速冲刺、`Q / E` 阻尼转向、双线性楼梯高度与斜向贴墙滑动、坡度感知楼梯步频动画、**第一/二章通用建筑遮挡人物透视轮廓（`GL_GREATER` + 分通道混色）**、**2.65 秒三阶段贴缆滑索与专属「双手抓滑杆」差分动作立绘**（`traveler_zipline.png`）、寒冬暴雪主题 3D 作战桌（3D 飘雪 + 狂风条纹 + 寒雾）。

### 待完成（规划与小组成员分工）

| 优先级 | 模块 | 归属计划 | 说明 |
| --- | --- | --- | --- |
| 已接入 | **第三章 3D 地图与沙盘**（矮人熔炉地窟） | 地图与引擎 | 26 节点、40 条实体路、2 条青蓝传送边、双向动力矿车与单向重力矿车 |
| P1 | **第二、三章怪物图鉴、精英与 Boss** | 小组成员 | 填充雪岭魔军要塞与熔炉地窟专属敌人/编队/Boss AI 与像素立绘 |
| P1 | **新角色 + 武器系统 + 扩展卡池** | 小组成员 | 至少新增第 2 位可选角色、武器装备/切换机制、二/三章新流派卡牌 |
| P2 | **遗物、药水与章节专属事件** | 小组成员 | 补全第二、三章地标事件、遗物池与风味叙事 |
| P2 | **局内 UI 精修与音频系统** | 小组成员 | 统一战斗 HUD、卡牌手牌交互动效、地图提示、BGM 与音效 |
| P3 | **2–4 人互联网联机协作** | 小组成员 | [房间服务与浏览器客户端](coop/server/README.md)支持共同探索、独立奖励、并发出牌与统一回合结算 |

---

## 三、快速构建、测试与运行

### 1. 纯规则与 Solver（Headless，无需 Cocos2d-x，Linux / macOS / Windows 通用）

适合**数值、卡牌、敌人、遗物、事件、Solver 开发者**日常秒级编译与单测：

```powershell
cmake -S . -B build/headless -DDECK_BUILD_GAME=OFF
cmake --build build/headless --config Release
ctest --test-dir build/headless -C Release --output-on-failure
```

构建后可直接使用两大命令行工具：

```powershell
# 1) 课程单场战斗 BFS 精确求解器与重放校验
.\build\headless\Release\deck_solver.exe solve --seed 42 --out win42.deckreplay
.\build\headless\Release\deck_solver.exe replay win42.deckreplay --trace

# 2) 完整章节肉鸽自动推演与数值回归（支持 town / valley / grove / docks / auto）
.\build\headless\Release\deck_act1.exe solve 42 town town42.act1 0
.\build\headless\Release\deck_act1.exe replay town42.act1
```

### 2. Windows 完整 3D 客户端（Cocos2d-x 4.0，x86 MSVC）

1. 准备 Cocos2d-x 4.0 SDK（参见 [third_party/README.md](third_party/README.md) 或运行 `python tools/prepare_sdk.py`）。
2. 使用 x86 MSVC 工具链配置并构建：

```powershell
# 推荐直接调用封装脚本（自动探测 x86 MSVC + Ninja）
tools\build_windows.cmd <Cocos2d-x-SDK目录> build\win32
ctest --test-dir build\win32 -C Release --output-on-failure
```

### 3. 启动三章试玩

在 Win32 构建目录运行。程序通过同目录 `chapter-packages.txt` 查找三个外部验收包，详见[三章实景运行手册](docs/THREE_CHAPTER_RUNTIME.md)。

```powershell
# 启动标题菜单
.\DeckAdventure.exe

# 直接进入无怪巡景
.\DeckAdventure_三章完整试玩版.exe --seed 3

# 三章连续战役
.\TownWalk.exe --demo --combat --seed 3

# 直接进入第二章或第三章，也可用 --chapter 1、2、3 指定章节
.\GlacierWalk.exe --seed 3
.\ForgeWalk.exe --seed 3

# 传统河谷镇 36 路版本
.\TownWalk.exe --legacy-town --seed 3
```

- `WASD` 或方向键移动，`Shift` 加速，`Q / E` 左右转向。站在站台或关口时，按 `E` 或点击提示互动。
- `M` 开合作战桌，`F` 切换快速移动，`R` 切换桌面视角。`Tab` 查看路标与平面图入口。
- 仅巡景可按 `F1 / F2 / F3` 切换章节。第三章 26 号密库按住 `R` 可俯瞰熔池。

### 4. 修改内容后刷新离线 Wiki（提交前必跑）

每当新增或修改了卡牌、敌人、遗物、药水、事件，务必运行以下命令同步 `docs/wiki.html`，否则 `wiki_is_current` 测试会提示不一致：

```powershell
cmake --build build/headless --target update_wiki --config Release
ctest --test-dir build/headless -R wiki_is_current -C Release --output-on-failure
```

---

## 四、仓库目录导览

```text
deck-adventure/
├── core/                         # 核心无渲染规则层
│   ├── battle.{h,cc}             # 课程基础战斗规则内核（供 deck_solver 精确搜索）
│   └── exploration/              # 章节地图探索状态机（AP / 超时警戒 / 7点断路 / 滑索 / 迷雾 / 巡景）
├── chapter/                      # 完整肉鸽战役内容层（小组成员扩展主战场！）
│   ├── model.h                   # 核心枚举与数据结构：Card / Relic / Potion / Monster / Event / Player / Run
│   ├── cards.cc                  # 卡牌数值表、稀有度、奖励池、遗物/药水文案、进阶规则
│   ├── bestiary.cc               # 三幕基础敌人图鉴与编队
│   ├── valley.cc / town.cc       # 第一章河谷镇专属敌人、编队、25区生态与地标事件（二/三章照此扩展）
│   ├── combat.cc                 # 战斗结算引擎（出牌效果、敌人 AI 意图 Intent()、遗物/能力钩子）
│   ├── events.cc                 # 区域随机事件表
│   ├── run.cc                    # 局内流程控制（地图推进、奖励、商店、营火、选牌、跨章）
│   └── advisor.cc / replay.cc    # 整章自动推演策略、确定性指纹与回放校验（deck_act1）
├── solver/                       # 战斗 BFS 精确求解器（deck_solver）与 Python 封装（course_backend.py）
├── assets/
│   ├── maps/                     # 章节地图拓扑 JSON（chapter1_town.json / chapter2_canyon.json）
│   ├── illustrations/            # 卡牌、遗物、事件、主菜单 SVG 原稿
│   └── adventure/ / hd2d/        # 导出后的游戏图集与菜单资源
├── art/hd2d/                     # 第一、二章概念图与 25 节点标注索引（ch2_nodes/）
├── scene/chapter1/               # HD-2D 3D 运行时客户端核心代码与着色器（一、二章共用）
│   ├── Assets/                   # traveler.png / traveler_zipline.png / winter.{vert,frag} / lens.frag / canyon_lens.frag
│   └── Source/runtime/           # demo.cc / canyon_scene.h / town_world.h / chunk_streamer.h / wartable*.h / encounter.h
├── view/                         # 主菜单、三章战役界面、3D 沙盘封装与滑索表现曲线（zipline_presentation.h）
├── tests/                        # 25 项 Win32 + 18 项 Headless 自动化回归测试套件
├── tools/                        # 构建脚本、SVG 导出、离线 Wiki 生成器（wiki_catalog.cc + generate_wiki.py）
└── docs/                         # 架构路线图、地图规范、后端扩展与 Solver 手册、离线 wiki.html
```

> **大型二进制 3D 资产包与 Blender 原稿下载**：  
> 全部试玩包、运行时 3D 资产及 `.blend` 主工程已发布至 GitHub Release [**`ch1-ch2-assets-2026-12-11`**](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/tag/ch1-ch2-assets-2026-12-11)（含 `Chapter02-GlacierWalk-Windows-x86.zip`、`Chapter01-TownWalk-Windows-x86.zip`、`Chapter02_GlacierCanyon.blend`、`Chapter01_RiverTown.blend`、`Chapter02-Models-Blends.zip` 与 `SHA256SUMS.txt`）。  
> 将两章 zip 解压为与 `deck-adventure/` 同级的 `第一章河谷镇合模验收版/` 与 `第二章雪岭冰关合模验收版/` 即可零配置直接运行试玩并跑通全部 25 项 Win32 `ctest`（也支持 CMake 参数 `-DTOWN_SURVEY_ASSETS=...` / `-DCANYON_SURVEY_ASSETS=...` 自定义路径）。
