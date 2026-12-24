# Deck Adventure 后端架构与三章运行时审查

审查日期 2026-12-12（上海）　｜　基准提交 `347f6fa159fd5077a4dcd704866343e33856400b` 加审查开始时的工作树

[依赖与架构](#coupling) · [安全与工程质量](#safety) · [七类扩展接口](#extensions) · [三章运行时](#runtime) · [文档与工具](#roadmap) · [修复优先级](#priority) · [验收名单](#acceptance) · [文件索引](#files)

## 审查结论

**建议先解决 4 项 P0，再放开新章节、回放和内容并行接入。** 全文归为 **4 项 P0、19 项 P1、6 项 P2**，按可独立交付的修复项计数。第五节给出唯一编号、风险、改动范围和回归要求。多处调用同一缺陷只计一次。

| 优先级 | 首先处理的证据 | 可观察后果 |
|---|---|---|
| P0-01 | `view/chapter_save.cc:22–38,52–65`、`view/chapter_scene.cc:407,1106–1111,1223–1233` | 不兼容、损坏、读失败都被视作空槽，新开局可跳过确认并替换旧存档 |
| P0-02 | `R/market_render.h:414–430`、`CMakeLists.txt:19–22` | 强制 x86，网格长度加法可回绕并越界读 |
| P0-03 | `chapter/valley.cc:225–234`、`chapter/replay.cc:85,137–145` | 合法巡景局没有首领对象，公开指纹接口解引用空指针 |
| P0-04 | `chapter/advisor.cc:222–225,279–301` | 第三章种子 15 的封锁节点可使 `Recommend` 对空路径取第二项，抛出异常 |

**最影响下一轮精修的事实**

- 第三章已经有 26 个节点、40 条普通路和 4 条双向传送边。`TownWalk` 仍只有河谷镇与雪岭两个入口。地窟在此版本无法选用独立场景、着色器或传送演出。以下第三章画面相关结论均为接入风险和设计建议。
- 河谷镇的 AO 公式覆盖固定 38 米正方形。按仓内着色器和战斗站位推算，25 个英雄站位中 20 个在范围外。雪岭按角色选 24 盏灯，河谷镇按静态批次选灯。
- 雪岭 25 站图论驻留均值为 2 块，静止锚点加上实时补载后为 **4.96 块**。五块 GPU 网格已在启动时建好。先测真实提交量、路径求解和帧时，不能凭图论统计推断跨块读盘。
- 战役过关、三张实景图选图、课程单场求解分别走不同入口。`rules_key_` 只标识一部分地图规则。联机、章节续玩和可替换内容需要另一个版本化协议。

### 审查口径与证据边界

- 对象是工作树。开始时已有 `CMakeLists.txt`、`core/exploration/{chapter_map.cc,exploration.cc,exploration.h}` 和 `tests/exploration_test.cc` 的未提交修改，另有未跟踪的 `assets/maps/chapter3_forge.json` 及第三章美术。以下行号按这份快照，从 1 开始。章节序号、图上节点编号都从 1 开始，C++ `NodeId` 从 0 开始。
- 路径简写为 `X/ = core/exploration/`、`R/ = scene/chapter1/Source/runtime/`、`S/ = scene/chapter1/Assets/`、`M/ = assets/maps/`、`G = docs/EXTENSION_GUIDE_BACKEND_AND_SOLVER.md`。出现 SDK 路径时以现有 Cocos SDK 的 `cocos/` 为根。`CMake` 行号均指仓库根 `CMakeLists.txt`。
- 全量清单按 UTF-8 去 BOM、`splitlines()` 计物理行，含空行、注释及末行。递归覆盖下表目录，排除字节码缓存。`core/battle` 实际是平铺文件 `core/battle.{h,cc}`，无独立 `core/content/`。内容在 `chapter/`。此外核读仓内雪岭轻量清单、图集、地表二进制、构建缓存与相关 SDK 后端，未纳入下表行数。

| 范围 | 文件数 | 行数 | 审查对象 |
|---|---:|---:|---|
| `core/` | 8 | 1,500 | 课程战斗、探索、地图解析和模板、记录写入、核心测试 |
| `chapter/` | 15 | 5,288 | 所有规则、数据、随机、推荐、回放、命令行 |
| `solver/` | 4 | 377 | 搜索、回放、命令行、Python 进程适配器 |
| `view/` | 47 | 10,230 | 全部场景、UI、存档、HD-2D 与 presentation3d，含未编译实现 |
| `tools/` | 53 | 13,286 | Blender 与旧地图工具、资源/SDK/打包脚本、Wiki 的 C++、Python、模板、脚本、样式和数据 |
| `tests/` | 20 | 4,115 | C++、Python、分块 fixture、固定胜线 |
| `R/` | 33 | 10,405 | 28 个 .h、demo.cc、2 个 .inc、着色器头模板、build.ps1 |
| `S/*.{vert,frag}` | 8 | 656 | market、winter、lens 各一对，canyon_lens.frag、chapter_field.frag |
| 构建入口、五份指定文档、六份地图 | 12 | 5,310 | 250 + 764 + 4,296 行 |
| **合计** | **200** | **51,167** | 其中前八组合计 188 份、45,857 行 |

**证据等级**　源码事实可沿所列行号复核。复算数据来自独立的内存脚本，读取仓内 JSON、清单和 VLY2，按源码还原算法，未调用游戏执行这些场景。故障样例给出源码可推导的触发条件。画面与性能推断均需在目标显卡和最终资产上确认。

仅对现有构建参数做 MSVC 语法检查，另读已有 CTest 清单与历史日志。未重新配置、链接、运行 CTest、启动客户端、生成 Wiki、部署、提交、推送或读写三个外部验收目录。没有对外部资产版本、基线文件哈希和实时截图作通过声明。独立 Solver 只核对同级仓库说明和文件存在性。

<a id="coupling"></a>

## 一、模块耦合与依赖边界

### 1.1 真实 include 图与链接图

下表是直接 `#include` **出现次数**。按源码字面统计，含条件编译分支，未把传递包含重复计入。行引用列。B 为课程战斗与 `core/tests.cc`，X 为探索，K 为 `core/record_file.h`，A 为 chapter，S 为 solver，V 为 view，T 为 tools，Q 为 tests，R 为实景运行时。M 为生成的六份地图 .inc，着色器头按模板归 R。SDK 含 Cocos 与 GLFW，系统列含标准库、CRT 和 unistd，Win 为额外 Windows API 头。

| 引用方 | B | X | K | A | S | V | T | Q | R | M | JSON | SDK | Win | 系统 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| B | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 18 |
| X | 0 | 2 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 5 | 1 | 0 | 0 | 21 |
| K | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 4 |
| A | 0 | 1 | 1 | 19 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 31 |
| S | 1 | 0 | 1 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 20 |
| V | 2 | 6 | 2 | 5 | 1 | 75 | 0 | 0 | 0 | 0 | 5 | 23 | 7 | 128 |
| T | 1 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 3 |
| Q | 0 | 1 | 0 | 8 | 1 | 3 | 0 | 0 | 16 | 0 | 1 | 6 | 0 | 47 |
| R | 0 | 4 | 0 | 4 | 0 | 2 | 0 | 0 | 56 | 0 | 2 | 6 | 3 | 73 |

以 114 个 .cc/.h 为起点，项目内直接引用共 224 处。排除六份生成地图与一份生成着色器头后余 217 处，含两份仓内 .inc 的引用，未发现文件级有向环。下列 CMake 目标间也没有链接环。**按目录聚合存在 X ↔ A 双向依赖**，头内实现与共享头路径让部分依赖不显示在链接行上。

| 根 CMake 行 | 目标或生成步骤 | 直接链接、依赖与传播 |
|---|---|---|
| 5–16、18–40 | MSVC/Ninja 探测、`DECK_BUILD_GAME` 默认 OFF | 写编译探针并读本地化头前缀。开游戏强制 Win32 MSVC x86，导入 cocos2d，改 SDK PCH、接口源和编译属性。升级 SDK 要复核这组全局覆盖 |
| 42–60 | `battle_core`、`exploration_core` 两个 STATIC | 无相互链接，根目录 include、C++17、MSVC UTF-8 公开。探索私用 generated。48–54 配置时读六图并设重新配置依赖，五图进 `X/chapter_map.cc:197–223`，旧街道进 `chapter/valley.cc:14–19` |
| 61–79 | `chapter`、`deck_act1`、`course_solver`、`deck_solver` | chapter PUBLIC → exploration_core，deck_act1 PRIVATE → chapter。course_solver PUBLIC → battle_core，deck_solver PRIVATE → course_solver。MinGW 对两个 CLI 加 Unicode 入口 |
| 81–92 | `deck_hd2d`、`deck_game` | 前者 PUBLIC → battle_core、exploration_core、cocos2d。后者 PRIVATE → chapter、course_solver、deck_hd2d、winmm、shell32，直接编译主场景与 presentation3d。没有名为 `view` 的库 |
| 93–110 | `menu_art`、DLL 复制 | deck_game 显式依赖 menu_art。复制 hd2d、总览、maps、3d、adventure、menu 到 Resources。无输出清单，重复拷贝且旧文件可残留 |
| 111–125 | `town_walk`，输出名 `TownWalk` | 单独编译 `R/demo.cc`，PRIVATE → chapter、cocos2d、winmm、shell32，禁默认 LIBCMT。配置时嵌 5 个 shader，复制差分精灵到构建树，另复制 DLL。没有链接 deck_hd2d 或 course_solver |
| 128–142 | `wiki_catalog`、`game_wiki`、`update_wiki` | 有 Python 才存在。catalog PRIVATE → chapter、battle_core。生成 HTML 依赖 catalog、生成器、模板、脚本、样式、rules.json、spire.svg。game_wiki 进 ALL，update_wiki 才写 docs |
| 144–170 | `exploration_tests`、`chunk_streamer_tests`、`exploration_client_tests` | 前两者 PRIVATE → exploration_core，后者 PRIVATE → chapter。一次编译对应 motion、nav 以及按资产存在性注册的三个导出审计 |
| 171–195 | `valley_campaign_tests`、`town_campaign_tests`、`town_overview_tests`、`town_blockade_obj_tests` | 前三者 PRIVATE → chapter。最后一项仅头和 C++17。两个 staging 测试通过 Python 调脚本，第二项另需 NumPy 与 mesh |
| 196–234 | 四个原生场景检查，`town_overview_mouse_tests`、`animation_quality`、`hd2d_frame_test` | 原生检查复用 town_walk。鼠标、动画分别 PRIVATE → cocos2d，动画直接再编 visual_registry.cc。帧测试 PRIVATE → deck_hd2d。后两者依赖 menu_art |
| 235–250 | `chapter_tests`、`core_tests`、`solver_tests`、Wiki 与 Python 校验 | 分别 PRIVATE → chapter、battle_core、course_solver。另由 CMake 比较 HTML，由 Python 启动 deck_solver |

**需要改边界的依赖（P2-01、P2-02）**

1. `X/exploration.cc:9,206,299` 直接使用 `chapter/random.h:9–23` 的 `act::Random`，`chapter/model.h:11` 反向包含探索。今天随机数实现是头内纯函数，未来一旦调用战役符号，独立的 exploration_tests 就可能链接失败。把同一实现下沉为无业务依赖的 RNG，保留 act 别名、64 位溢出语义、取模方案、派生种子和抽取顺序。不能在迁移中顺手更换分布。
2. `R/canyon_walk_surface.h:10 → wartable_obj.h:7 → wartable_layout.h:11 → chapter/valley.h:5 → model.h`。地面采样经 OBJ 数学引入战役和整张桌，`tests/chunk_streamer_test.cc:1–2` 只链接探索却也解析这条链。把向量、三角、索引和只读网格独立为纯 C++ 几何库。`R/chunk_streamer.h:3–14,21–30` 的 vector、string、optional 等应直接包含使用的标准头。
3. `R/town_world.h:7`、`R/wartable.h:12` 通过 `view/zipline_presentation.h:6` 借用纯数学。把轨迹和姿态移到两个客户端共同依赖的表现库，图规则只交付遍历种类与端点。`R/encounter.h:3`、`R/demo.cc:13–14` 直接读写 Run，`R/wartable_layout.h:314` 取 Town 专属情报，宜由只读展示模型供给。
4. `view/battle_scene.cc:18–19` 依赖课程战斗和求解，`view/adventure_art.h:2` 又引入战役。`view/adventure_art.cc:56–64` 用 `int(act::Card::Count)` 作训练施毒图保留位。`view/hd2d/presentation_data.h:9–10` 同时依赖两种状态。各规则域输出独立稳定的图像 ID，避免把另一个枚举的哨兵当资源。
5. `core/record_file.h:5–12,16–40` 引入平台 API，经 `chapter/main.cc:9`、`solver/main.cc:11`、`view/chapter_save.cc:8`、`view/menu_preferences.h:5` 扩散。将平台写入实现移出头。`R/market_render.h:17` 用 SDK json，`R/chunk_streamer.h:14` 和 `X/chapter_map.cc` 用仓内 RapidJSON。当前 SDK 与仓内 document.h 内容相同，不能依赖 include guard 和顺序长期消解版本差异。
6. `tests/exploration_client_test.cc:6–11`、`tests/town_overview_test.cc:8–13`、`tests/town_overview_mouse_test.cc:6–8` 直接包含运行时实现，利于无窗口回归，但会把场景私有实现锁成接口。改测提取后的纯模块，保留少量真实渲染集成测试。工具脚本另有 `tools/blender_valley/architecture.py:104 ↔ forts.py:7`、`tools/valley/geometry.py:170 ↔ finish.py:9` 的延迟导入，暂未形成启动递归。

### 1.2 变更集中点与编译代价（P2-01、P2-02）

| 文件与精确行数 | 过度集中或共享的状态 | 优先切口 |
|---|---|---|
| `view/chapter_scene.cc` 3,109，ChapterScene 95–3106 | 3050–3105 同时持有三套视图、输入命中、菜单、奖励、Run、停放的局、存档和回放游标。新开局、战斗、换槽和绘制可互相改状态 | 提取 CampaignSession、存档协调、回放游标及各屏 Presenter，先统一输入提交 |
| `R/demo.cc` 1,863，MarketScene 33–1678 | 1624–1677 同时管街区、脚点、路线、遭遇、相机、战斗、桌面切场、HUD、检查与录屏。841–1614 大段验收代码编进正式客户端。1680 起又是 App 和命令行 | 分离启动、场景状态、手动/自动移动、验收驱动。验收继续走真实输入 |
| `view/presentation3d/world.cc` 1,414 | 61–221 生成网格和深度刷，443–488 Impl 同持灯、阴影、骨骼、路径、回调和战场。与 TownWalk 有独立表现生命周期 | 将模型缓存、动作队列和镜头拆出，保留 World3D 外观接口 |
| `R/canyon_scene.h` 1,377 | 1320–1375 持有 Run、Chapter、世界、战斗、桌、运动队列、轨迹、脚步、镜头、性能和像素探针。734–1318 多为验收 | 提取 SceneController、TraversalController、只读探针，避免自测直接重置生产状态 |
| `R/town_world.h` 920 | 12 起 TownWorldProps 管第一章模型与特效，391 起 CanyonWorld 管第二章导入、补模、索道、导航、可见性、演员和渲染，898–918 持有两套驻留状态 | 先拆材质/世界构建和导航，按章节适配器实例化 |
| `R/wartable*.h` 9 份共 3,067 | wartable 1,055，geometry 502，layout 337，manifest 63，obj 188，ray 15，render 618，routes 201，weather 88。主类 128–231、832–869、874–1054 交织非拥有 Run/config、资源、迷雾、天气、路线、拾取和跳棋 | 纯桌面快照、拾取/路径、常驻静物、动态层和 GPU 资源分离，OBJ 不依赖布局 |
| `R/market_render.h` 522、`canyon_walk_surface.h` 493、`canyon_render.h` 414、`chunk_streamer.h` 332、`encounter.h` 305 | 读取/验证、CPU 烘焙、寻路、着色器、DrawCommand 与战斗 UI 在头中可见 | 纯数据/算法成无窗口库，Cocos 对象只在渲染 .cc 中出现 |
| `chapter/` 5,288，`model.h` 337、`run.cc` 783、`combat.cc` 675、`advisor.cc` 403、`town.cc` 471 | model.h:282–315 的 Run 同时承载两类地图、商店、战斗、选牌、奖励、RNG 和借用指针。run.cc:345–490,493–781 横跨移动与结算，combat.cc:467–675 集中处理动作。五条内容线改同一公共头 | 分离数值定义、会话状态和命令接口。拆 Choice/Shop/Reward 局部归约器并保留旧入口 |
| `chapter/bestiary.cc` 1,331、`events.cc` 372、`cards.cc` 201 | 大量是静态数据，风险集中在手工顺序、字符串关联和升级变体缓存 | 先加启动校验与稳定 ID，再按章节拆只读数据表 |

按可达源码去重，`demo.cc` 直接或间接拉入 36 份项目文件、9,236 行，加自身约 11,099 行。`canyon_scene.h` 的下游为 34 份 7,838 行，`town_world.h` 为 21 份 4,887 行，`wartable.h` 为 18 份 3,660 行。以上不相加，模板按展开前计，不含 SDK。R 中 .h 共 8,383 行，占 80.6%。`model.h` 被 12 份直接引用、26 个 .cc 传递可达，`exploration.h` 分别为 14 和 37。单个 TownWalk 编译单元的直接损失是增量失效面大、无法并行编译内部组件。测试或其他客户端重复实例化 inline/模板还有对象代码和调试信息成本。未测编译秒数、链接去重后体积或 ODR 故障。提取非模板实现后比较冷构建、编辑一处后的重编文件数和链接 map，保留小型值类型与真正模板在头中。

### 1.3 三套选图路径与资源真源（P1-03、P1-15、P1-17）

| 路径 | 当前真实行为 | 硬编码边界 |
|---|---|---|
| `deck_game` / `deck_act1` | `chapter/valley.cc:9–34` 默认 `FirstChapterMap()`，可由 Resources/maps/chapter1_map.json 覆盖全局静态指针。`view/chapter_scene.cc:402`、`chapter/main.cc:19–48` 使用默认 valley 或经典战役、town 命令 | `hd2d_river_blocks` 与 `river_town_northgate` 都是 25/36，首领、坐标、断路机制与内容不同。`chapter/run.cc:263–284` 的后续幕转 Hive/Glory，`model.h:325–326` 以 stage、exploration、plans 判当前逻辑。没有河谷镇自动接雪岭再接地窟的状态迁移 |
| `TownWalk` 第一章 | `R/demo.cc:33–58,175–210` 走 StartTown、MarketScene，`chapter/town.cc:422–430` 固定 TownChapterMap。`R/chapter_nav.h:35–101` 再读 Assets/chapter.json 绑定端口与测绘编号 | 规则编号取 number−1，区域编号取文件顺序+1。已有边数、反向端口和 ID 检查，但无法证明无重复漏边、区域栅格重排匹配。`R/demo.cc:194–205` 的巡检分支部分绕开战役 |
| `TownWalk` 第二章 | `R/demo.cc:1717–1733,1777–1827` 由文件名或 --chapter 1/2 决定 canyon 布尔值。正常无 --combat 默认巡景，检查模式会走战役。`R/canyon_scene.h:18–47` 固定 SecondChapterMap、雪地 shader、CameraRig、CanyonWorld | `R/canyon_scene.h:149–150,176–225,239–277` 绑定第一幕判定、雪岭文案和 pin。`R/town_world.h:391–426,475–545` 绑定峡谷资源及缆绳。`R/wartable_manifest.h:9–10` 仅识别一个冰雪 ID |
| 第三章 | `CMake:48–54`、`X/chapter_map.cc:219–223` 和 `tests/exploration_test.cc:222–365` 已接地图与 kTeleport。`M/chapter3_forge.json:846–879` 有四条新边 | 启动参数 3 到 `R/demo.cc:1821` 报未知参数。直接替换地图仍会继承雪地色调、默认分块、滑索/步行二分和旧战斗内容。三图首领 content 均为 `barlok`，`chapter/valley.cc:143–151` 解析到同一编队 |

**仓内默认客户端存在可量化的错配。** `M/chapter1_map.json:2–5` 指向旧街镇模型。`view/hd2d/block_stage.cc:85,154` 有对应实现，未列入 `CMake:82–92`。`view/hd2d/landmark_stage.cc:50,85–96` 只认另两种 ID。`view/chapter_scene.cc:1456–1459,2331–2335,3006` 因此会回落 Diorama。按 `view/presentation3d/diorama_map_scene_3d.cc:33–83` 对仓内 `assets/3d/valley/street-town/landscape/ground.mesh` 解码，5 批、83,796 三角，恰好耗完 2,699,822 字节。逐锚点在 XZ 做重心插值，取覆盖三角最高 Y，减 Anchor.y。默认图 25/25 差值在 2.329–11.469 米，起点 4.758，首领 11.453。旧 streets_v4 同测 0/21 超过 0.48 米。该类 180、212–220、236–243、383–399 直接用锚点放人物、标记仅加 0.48 米，存在埋地风险。最高面可能是重叠地表，这个测量不等价于最终像素遮挡。应绑定匹配地图 ID 的 Stage 和数据，补实际视角可见像素检查，勿通过改规则锚点破坏旧地图。

**同名资源跨版本混用**　`CMake:112–125`、`R/canyon_shaders.h.in:3–9` 嵌入 lens.vert、canyon_lens.frag、winter.vert/frag 和 market.frag。第一章普通 pass 又由 `R/market_render.h:44–50,299–316` 从包内读 market.vert/frag、lens 文件，X-Ray 片元取嵌入版。`R/demo.cc:1717–1719,1828–1849` 改工作目录，追加共享搜索根与桌面回退。`R/canyon_render.h:52–56,132–143` 能分开找 AO 与灯。`.gitignore:13–32` 特意不跟踪整套重资产，仓内着色器、轻量清单和运行包不会自动同版。当前未知各外部包是否真的漂移。`M/chapter3_forge.json` 在快照中未跟踪，若只合入 CMake 与代码，干净配置连 Headless 都会因 file(READ) 失败。

**建议的接口拆法**　保留规则入口，先增加可选组合层。所有下列名称均为建议。

1. `ChapterProfile` 保存稳定 mapId、规则与内容版本、图工厂、战役/巡景能力、合法机关、资源包 ID、相机与光照参数、作战桌主题。逻辑部分不引用 Cocos，画面参数以 mapId 在客户端单独绑定。把 `stage`、地图 ID、是否有 plans、是否可见迷雾分为四项。`--chapter`、文件名兼容别名、CLI 和回放统一查注册表。
2. `AssetResolver` 一次确定包根和只读清单，核对图 ID、节点顺序、坐标转换、单位、nav、mesh、桌、精灵、shader 及哈希。全局只读共享资源需显式列白名单。跨包回退在开发模式记录实际路径，发布模式拒绝版本不符。规则仍由 `M/*.json` 生成，二进制只带清单与校验值，不入 Git。
3. `WorldRenderer` 只收世界快照、CameraPose、可见集合和时间。第一章接单世界适配器，二、三章接分块适配器。共用深度、光照、X-Ray、镜头和生命周期代码，各章自选材质、衰减及天气。`TraversalController` 只读图、采样 Surface，预检路径与落点，成功后经同一个命令入口提交，演出消费不可变结果。
4. 内容按独立章节文件提供只读目录。注册时按稳定顺序校验重复 ID、交叉引用、AI、图集和回放版本，完成后冻结。运行中避免修改 `CampaignMap()` 或扩容被指针引用的容器。每份会话持有目录生命周期，菜单、求解器和重放器可并存。

**拆分后的调用顺序**　先让两个旧客户端在原规则上调用同一入口。以下是拟议 C++17 接口草图，类型名只描述职责。会话层独占可变 Run，纯规则层只接收一条已验证的输入。

```cpp
struct TraversalController {
    [[nodiscard]] PlanResult Plan(const WorldSnapshot&, const TravelRequest&,
                                  const SurfaceQuery&) const;
};
struct CampaignSession {
    [[nodiscard]] CommitResult Commit(const TraversalPlan&, Revision expected);
    [[nodiscard]] WorldSnapshot Snapshot() const;
};
struct WorldRenderer {
    [[nodiscard]] PrepareResult Prepare(const ChapterProfile&, const TraversalPlan&);
    void Draw(const WorldSnapshot&, const CameraPose&, const VisibleSet&, float dt);
};
```

PlanResult 区分封锁、守卫、非邻接、无支撑和缺省配置。Prepare 只准备表现资源，失败不改 Run。Commit 复核修订号并调用原有 Travel，成功返回新修订号和事件序列。Draw 不读全局战役变量。Headless 复用同一条规则命令，无需引用渲染器或从资产推导 AP。

<a id="safety"></a>

## 二、代码规范、内存安全与工程质量

### 2.1 会话与数据边界

**P0-01　失败的读取会变成覆盖许可。** `view/chapter_save.cc:22–38` 用一个 bool 表示文件不存在、打不开、损坏、版本或指纹不匹配。`view/chapter_scene.cc:1106–1111,1210–1233` 根据可继续性决定是否确认，`402–407` 调 Begin。`view/chapter_save.cc:52–59` 先删除 checkpoint，随后才 Store。即使新档写入失败，手动备份也可能已丢。另有 `61–65,103–108` 无步数限制写出，`chapter/replay.cc:155,225–227` 把搜索的 2,600 步上限用于读档，第 2,601 步后可写不可恢复。`core/record_file.h:22–39` 已采用同目录暂存和替换，能保护单个文件写失败，不涵盖两个文件的提交顺序。

复现设计为复制一份存档到测试沙箱，破坏开局指纹或在短局尾部截断，切槽再点新游戏。断言提示不兼容/损坏，原文件和 checkpoint 哈希不变。新写入先在独立候选上编码、回读、校验局 ID，再原子替换主档并处理旧 checkpoint。已有文件即使解析失败也必须显式确认覆盖，失败保留备份。对 2,599/2,600/2,601 步及同进程并发写同槽加测试。临时文件名还需避免仅按 PID 冲突。`view/chapter_save.cc:37,46–50,74–90` 把 Credit 从 Load 分离，防止浏览槽位引起写入，校验跨局 checkpoint。

**P0-02　长度校验表达式本身可能溢出。** `R/market_render.h:71–74,414–430` 以 `size_t` 加总，x86 上 offset 为 `0xfffffff0`、顶点 1、索引 3，末端计算为 22，长度至少 22 的文件可能通过，随后在原始 offset 上 memcpy。现有非零、65535、三角倍数和索引上界检查均晚于错误的区间判定或无法覆盖它。`view/hd2d/town_stage.cc:171–185` 采用 uint64 字段，极端值同样可回绕，`view/hd2d/block_stage.cc:188–202` 接入前一并审计。参考 `view/presentation3d/diorama_map_scene_3d.cc:63–83,98` 的剩余字节校验。统一先查 `offset ≤ bytes`，再查 `n ≤ (bytes−offset)/32`，扣掉顶点字节后查 `count ≤ remaining/2`，全部通过后才转为宿主尺寸、分配和取指针。再验索引、材质、坐标、法线和总内存。对畸形本地资产应返回带文件和批次号的错误。

**P0-03　巡景局的合法空值。** `chapter/model.h:302,322–326` 允许空 boss。`chapter/valley.cc:230–232` 主动将巡景的 boss 置空。对 `StartValley(42,0,exploration::SecondChapterMap(),exploration::TravelMode::kScenicRoam)` 调 `act::Fingerprint` 或 `RunHeader` 即达 `chapter/replay.cc:85`。这是公开 API 可触发的未定义行为。当前 CanyonScene 巡景不自动调用存档，不能据此称启动必崩。旧战役字节保持不动，巡景采用独立标记和只读快照，或在持久化和推荐入口明确返回模式不支持。不能只把 nullptr 编码成空串再沿用 v4。

**P0-04　封锁节点仍是未访问，空路径进入建议器。** `X/exploration.cc:118–143,169–196` 的 states 与 blocked_nodes 分开。用 `act::StartValley(15,0,exploration::ThirdChapterMap())` 后调用 `act::Recommend(r,1)`。本次复算选中 `W1_sorting_collapse + C2_slag_arch_drop + C3_gear_bridge_sink`，首领距离 6，初始 AP 10。首个未访问候选 02（minecart_yard）被封，there、home 为空。`chapter/advisor.cc:279–296` 的预算检查得 −2，`there.size()−1` 在无符号域下溢，得很小的正分，高于初值 0，随后 `there.at(1)` 抛出 out_of_range。种子 1–200 中有 28 个满足此首候选条件。此数只代表命中触发条件的种子数。`234,281,301` 还假定首领路径至少两项。先过滤封锁和不可达，分别断言主路径、去程长度至少 2，回程非空，第一跳在合法集合中。无解/已达/巡景返回显式状态。不要把无效建议变成免费移动。

### 2.2 文件、浮点与几何边界（P1-01、P1-17）

| 读取位置 | 已有防护与剩余缺口 | 改动与最小负例 |
|---|---|---|
| `X/chapter_map.cc:14–64,79–133,138–193`、`X/exploration.cc:32–64,226–264` | 有 UTF-8、原始 NUL、类型、字段、整数范围、坐标、端点、重边检查。读流无总长上限。位置分量可接近 float 上界，Anchor 相加仍可溢出。多别名可冲突，直接构造 config 绕开 JSON 层 | 限字节、点、边、折线和区域组合数。解析与代码构图共用 Validate。拒绝重复字段、非法字符串、非有限和超世界范围坐标。zone 组合为三重枚举，不能允许无限输入 |
| `R/chapter_nav.h:35–69,81–101`、`R/market_render.h:28–31,299–316,417–443` | 只有外层对象等检查便调用 `doc["nodes"].GetArray()`、`fires.Size()`、`lights`、数组下标和 GetFloat。缺键、短数组或错型可触发 RapidJSON 断言或 Release 非法访问 | 统一带 JSON 路径的必填、可选、定长向量读取。校验 number、key、边集合双射，pivot/axis/speed 成组，拒绝零旋转轴 |
| `R/chapter_nav.h:112–135,220–224`、`R/market_render.h:446–456,508–511` | 第一章 walk 和 height 各读原生 20 字节头，边长上限 2048，无两头完全一致或尾部检查。region 直接按裸字节读，若按地图文档加头会错位 20 格且吞尾。间距 NaN 可绕过 `spacing_ <= 0`，高度样本也未验有限性 | 接受有明确识别的旧裸 region 与同头格式，校验精确长度、同界同向、walk∈{0,1}、可走高度有限、region 合法。越界先拒绝再 round，禁止把缺数据默认为边缘高度 |
| `R/canyon_walk_surface.h:24–89,107–165` | 雪岭单文件上限 64 MiB，边长 ≤8192，步长 0.01–2，显式小端、精确长度、walk/height 同头、region 可裸可带头。Load 接受任意非零 walk，At 只认 1。区域 0 可成中性区，加载失败可回到旧测绘 | 禁止全 2 掩码等歧义，约定中性格边界。发布包区分无文件、损坏、版本错误，报告实际回退。测错头、末字节、NaN、高差跳变与 26 号区域 |
| `R/chunk_streamer.h:37–73,139–227` | 实际文件为 `chunks/chunks_manifest.json`。256 KiB、相对路径、单项三角上限、AABB 顺序、可选锚点 0.025 米误差和唯一全覆盖已有检查。加载入口限制 5 块，邻接读入后按有向图重建。无总面预算、真实 mesh 边界与资产版本一致性，异常会尝试雪岭专用 fallback | 交叉检查 chapter/units/axes、number 与 key、实测包围盒、总量、重复模型及 missing 26。发布模式明确失败，禁止地窟套用旧 key。保留图邻接与几何邻接两张表 |
| `R/blockade_obj.h:18–94`、`wartable_obj.h:20–33,53–107,126–151`、`canyon_obj.h:25–52` | OBJ 有索引/退化处理，但缺全局顶点、面、单多边形、行长与材质计数预算。MTL 流提取失败和空行操作码需明确处理，不能沿用前一项 | 按资产类型约束格式、有限法线和纹理根。错误附物件及行号。空几何不得传给依赖 front 的步骤，区分合法回退和部分资产损坏 |
| `R/canyon_walk_surface.h:174–177,387–397,446–459`、`town_world.h:718–722` | 分桶 floor 转 int、双层迭代无空间预算，重心分母未就地检查。上游面筛选降低概率。归一化切线后 asin 未钳位 | 对三角投影面积设 epsilon、坐标有限且可表示、跨度有上限，方向过短沿用上一姿态，asin 前钳位。测共线、垂面、重复点和超大有限值 |
| `view/hd2d/town_stage.cc:116–133,155–168`、`render_support.cc:67–72` | 缺 ember 时 WorldSprite::Create 可返回空，紧接着 setScale。map、cameras、lamps 字段类型未逐项检查 | 必需资源失败时整层不挂载，可选粒子缺失则跳过并记录。加载前按 mapId 选择 Stage |
| `R/canyon_render.h:349–383`、`R/wartable_manifest.h:19–60` | lights 接受多种结构、忽略坏条目，无输入或功率预算。桌面覆盖项未形成完整 v6 校验 | 验唯一灯 ID、有限正功率和单位、节点/图集契约，分级输出缺失、忽略、替代数量 |

数值政策应统一到边界。`chapter/random.h:17` 的 Below(0) 会取模零，`core/battle.cc:28–35` 的 assert 在 Release 消失。当前课程合法生成路径给出正界，扩展池仍需在进入随机抽样前验证。`S/market.vert:24–28`、`market.frag:79–91,113–119,177–188` 等对零法线、旋转轴、眼到头向量和水平光使用 normalize 或除 y，`S/winter.frag` 也依赖有效方向。先 CPU 拒绝，再用安全归一化、垂直夹角阈值和无阴影默认值，避免将非有限值传入后处理。

### 2.3 Cocos 与 GL 生命周期（P1-10）

没有在项目渲染代码中找到裸 `glDepthMask`、`glDepthFunc`、`glBlendFuncSeparate`、`glActiveTexture`、`glBindFramebuffer` 调用。必须沿 Cocos 命令执行时刻检查状态。对照本机已有 SDK 源文件的结论如下。

| 资源或状态 | 实际所有权及恢复点 | 风险与验收 |
|---|---|---|
| FBO / RenderTexture | `R/market_render.h:192–264` 延迟创建 RGBA8888 + D24S8，按尺寸替换 screen 子节点，隔离渲染组，beginWithClear 与 end 配对。SDK `2d/CCRenderTexture.cpp:563–582` 恢复逻辑附件、视口和矩阵 | `target_` 是借用指针。`renderer/backend/opengl/CommandBufferGL.cpp:108–127,246–275,357–359` 按 pass 绑定，恢复清屏深度状态，endRenderPass 不会自动恢复全部 GL 状态。验证最小化、零尺寸、反复 resize、销毁前未完成的图像读回及下一相机绘制 |
| VBO、IBO、VAO | `R/market_render.h:105–128,168–186` 用 CustomCommand 复用网格和 U_SHORT 索引。SDK `renderer/CCCustomCommand.cpp:38–41,100–115` 管缓冲引用，`renderer/backend/opengl/BufferGL.cpp:52–65` 释放。`renderer/backend/opengl/CommandBufferGL.cpp:377–426` 绑定缓冲与属性 | 未见项目自行创建且遗漏销毁的 VAO。`R/canyon_render.h:165–184` 按 65535/3 面切分，`wartable_render.h:591–597` 每批 20,000 面。保留 16 位上限，测试刚好到界和超一面。防止一个排队的 command 在多相机重入时被覆盖 |
| 真实深度状态 | `R/market_render.h:137–148` 在回调存取 renderer 的 test/write/compare，X-Ray 用 GREATER 且关闭写深度，随后还原。SDK `renderer/CCRenderer.cpp:655–687` 和 `renderer/backend/opengl/DepthStencilStateGL.cpp:49–61` 消费描述符 | 当前有配对，不能把静态代码描述为已发生状态污染。保存槽在对象上，若多次入队，共用 transform、renderer 和保存值有风险。测试连续两相机、两个遮挡者、切桌后第一帧 |
| 混色与纹理单元 | `R/market_render.h:128–134,151–159,324–328` 用独立 RGB、Alpha 因子，绑定多槽。SDK `renderer/backend/opengl/RenderPipelineGL.cpp:63–73` 应用混色，`renderer/backend/opengl/TextureGL.cpp:284–285` 设置活动纹理 | 后续命令依靠自己的描述符重新设置，未见每次绘制都显式复位到单元 0。新裸 GL 插件须在边界保存和恢复 FBO、viewport、active unit、blend、depth 并同步 Cocos 缓存。测试后续不透明、加色、HUD 与读回，不要每帧全量 glGet |
| Program / State | `R/market_render.h:36–42,194–204,242–244,275–276`、`R/wartable_render.h:466–473`。SDK `renderer/backend/ProgramState.cpp:163–174` 持有 Program，GL 的 `renderer/backend/opengl/ProgramGL.cpp:73–78` 与 `renderer/backend/opengl/TextureGL.cpp:122–125` 有析构清理 | newProgram 返回非空但接口检查失败时，在转交引用前 throw 会泄漏。WorldPass::post_ 是裸借用，首次 visit 延后到 autorelease 池清空之后存在悬空窗口。创建后立即交给 RAII，查 uniform/attribute、编译日志和失败路径。首次成功绑定后另有 ProgramState 持有 |
| 纹理、道具、缓存 | `R/town_world.h:71–78,373–379` 先持有 program，再取可能抛错的 stone，手动 release，忽略蜘蛛纹理 init 返回。`R/wartable_render.h:548–568` 缓存仅用 stem，Texture2D* 借自 cache。`R/canyon_render.h:402–412` 多数纹理是 RefPtr。`view/presentation3d/world.cc:443–455` 手动 release 两张纹理 | 构造中断不调用完整析构，隐式复制有双重 release 隐患。用 RefPtr 接管一次初始引用，显式禁拷贝或按需实现移动。按包版本、模型、纹理和采样方式做键，跨章清理前先使排队命令失效。测缺纹理、编译失败及 100 次切图显存平台值 |

以上是资源路径审计，没有测到持续泄漏曲线。`R/demo.cc:1724–1741` 的 new Scene 在 init 返回 false 时 release，抛异常退出则不走该分支。建议构造成功才交给场景树，错误转成含资产键的诊断。`view/hd2d/hd2d_post_process_pass.cc` 和 `hd2d_scene_base.cc` 是另一套离屏链，需和实景 WorldPass 分开做状态检查。

### 2.4 C++17 契约、告警与可维护性（P2-03）

- `core/battle.h:10–31`、`X/exploration.h:22–30` 使用 k 前缀，`chapter/model.h:17–23,205–207` 混合 scoped 与非 scoped 枚举，`chapter/advisor.h:7–10` 又是裸序号协议。`R/market_render.h:20–26` 在头的命名空间内 using namespace，`R/demo.cc:27–36` 还有进程级选项。先在边界给 ID 和物理量明确类型，区分米、屏幕点、纹素、数组序号与节点编号。只改内部命名，持久化值用显式映射。
- `core/battle.h:63–72` 的查询、`X/exploration.h:166–195` 的只读 getter 与 `shared_ptr<const ChapterMapConfig>` 是可保留的边界。`chapter/model.h:174–184,282–315` 的定义指针为 const，但整个会话的字段公开可写，直接修改能绕过合法性、RNG、指纹和事件。对 UI 公开只读快照。`Clone()` 会复制待消费事件和动态容器，分支求解需定义是否带历史事件。
- 本范围 C++ 未见 `[[nodiscard]]`。优先标记 `Apply/Execute/Travel/Choose/Resolve*/SaveRecording/Restore`，显式处理失败。已有 `R/market_render.h:299`、`chapter_nav.h:71`、`canyon_walk_surface.h:111` 使用 explicit。聚合体不宜机械加构造器，保留列表初始化，新增单参强类型构造才强制 explicit。
- `core/battle.h:11–13,20–25`、`chapter/model.h:66–70,142–166,257–260`、`X/exploration.h:31–46,120–127` 的若干标量在默认初始化下没有值。多数现有调用是聚合初始化，尚无证据表明这些点已经读取垃圾值。为可默认构造的命令/DTO 给非法哨兵或工厂，区分 `T x` 与 `T x{}`。`Fight`、`Run` 和地图共享定义的复制仅在目录冻结时安全。
- `chapter/run.cc:362–383` 先丢弃旧事件、移动、改 row/path，再查内容，缺失 ID 会抛异常并留下半提交状态。`chapter/valley.cc:21–34` 仅对文件覆盖执行部分预检。让注册校验覆盖所有内置图和自定义图，动作在工作副本上成功后一次提交。`chapter/advisor.cc:147–160` 的每分支 Fight 深拷贝是正确性基线，性能改造须保留 RNG 与手牌顺序。
- `R/market_render.h:356–405` 和 `S/market.frag:94–124` 用数字区间辨材质，`chapter/run.cc:125–161,513–546,726` 把商店槽和升级偏移写死。用生成的材质常量、商品类别和带类型的奖励载荷。绘制层显式做有界转换，优先消除负数混入无符号比较，不能只加 cast 消音。

**实际告警清单**　使用本机 MSVC 14.51.36231 Hostx64/x86，按现有 Win32 Release Ninja 中每个源文件的首条目标定义、包含目录和编译选项，附加 `/Zs /W4`。50 个已列入目标的唯一 .cc 语法检查退出码为 0。另以 town_stage 的参数单检未列入目标的 block_stage.cc 亦通过。下表按已列目标统计，项目内共 180 次，去重键为文件、行号、告警号，合计 63 处。保留同一行不同转换的原始次数，排除 SDK 和 third_party。没有重新生成 .inc、链接、GLSL 编译或开启 /WX。

| 告警 | 次数 | 位置数 | 全部位置 |
|---|---:|---:|---|
| C4018 | 5 | 5 | `chapter/run.cc:412,483,613`、`R/canyon_scene.h:902,925` |
| C4244 | 157 | 46 | `view/ui.h:19,76,77,85,86`、`view/adventure_art.cc:63`、`view/pile_browser.h:78,84`、`view/battle_scene.cc:550`、`view/chapter_art.cc:11,12`、`view/chapter_scene.cc:251,258,327,334,973,1180,1181,1249,1263,1673,1779,1785,1786,1863,1935,1938,1963,2159,2192,2224,2412,2413`、`view/hd2d/hd2d_post_process_pass.cc:39,49`、`view/hd2d/landmark_stage.cc:179`、`view/hd2d/preview.cc:28,60`、`view/main.cc:44,50`、`R/market_render.h:237`、`R/encounter.h:224`、`R/town_world.h:878,879`、`R/wartable.h:582`、`R/demo.cc:348` |
| C4459 | 1 | 1 | `view/chapter_scene.cc:1555` |
| C4305 | 1 | 1 | `view/main.cc:59` |
| C4457 | 6 | 2 | `R/wartable_layout.h:328`、`R/town_world.h:144` |
| C4456 | 10 | 8 | `R/wartable_geometry.h:385`、`tests/town_overview_test.cc:378,409,424,431,432`、`R/town_world.h:543`、`R/canyon_scene.h:701` |

C4018 是符号比较，C4244/C4305 是窄化，C4456/C4457/C4459 分别遮蔽局部、参数和全局。优先处理容器长度与槽数、颜色到 uint8_t、相机像素转换。按目标保存基准，新增项目告警即失败，逐步清旧后再对自有目标开 /WX。

### 2.5 测试与基线（P1-16）

**43 个运行位置，25 个不同测试名。** 读取 `%TEMP%/deck-a1-win32` 和 `%TEMP%/deck-northgate-headless` 已有 CTestTestfile.cmake，分别 25、18 个，后者全是前者子集。两处已有 LastTest.log 分别有 25 和 18 条通过记录，仅是历史证据，不能证明本次工作树或并行更新后的资源已通过。两套均有 11 项基础 C++，Python 可再加 2 项，外部雪岭导出 3 项、河谷镇测绘 2 项，合计 18。Win32 另有 3 项独立图形和 4 项外部原生。`CMake:158–170,184–214,244–249` 依赖配置时文件存在、Python/NumPy。缺内容会静默减少注册数，不能只看「全部通过」。

| 全部测试与基线位置 | 已保护 | 下一组缺口 |
|---|---|---|
| `core/tests.cc:34–169`、`tests/solver_test.cc:8–45`、`solver_backend_test.py:13–49`、`solver_seed42.deckreplay:1–12` | 非法动作不改状态、毒与遗物、预览、空堆、确定性与守恒、搜索预算、篡改、Unicode 文件及跨进程。种子 42 固定 9 步，首尾 `9c56c271edc1badc → b2530a429954a38d` | 超长行、截断、非法 actor、并发写、进程取消和输出限制 |
| `tests/chapter_test.cc:14–509`、`valley_campaign_test.cc:13–120`、`town_campaign_test.cc:26–513` | 地图、拿牌顺序、特殊招式、房间、首领、稀有度、进阶、胜线、迷雾、情报、守卫与掉落。valley 94–114 用当前代码重构旧图样例 | 归档的原始 v2–5 字节、不同地图/模式恢复、空首领、混合同名牌、链式事件、长档写失败、真实职业过滤 |
| `tests/exploration_test.cc:46–214,222–365,382–550,552–613` | 有向边、旧键、雪岭和地窟种子、传送、追击、终局及解析。`295–334` 的部分传送用例清除了封锁 | 增加不可穿过首领的独立 BFS、受封传送组、指纹与推荐器联测，多层落点和巡景恢复 |
| `tests/chunk_streamer_test.cc:27–220`、`fixtures/canyon_chunks_manifest.json:1–10`、`exploration_client_test.cc:21–394` | 五块归属、阈值、合法性、取消预取、连续路、步态、巡景、可选导出 OBJ 与导航核验。fixture 是小三角数代理 | 真视锥、转向中峰值、真实提交计数、异常资源、传送两端常驻和连续输入的失败回滚 |
| `tests/town_blockade_obj_test.cc:16–42`、`town_overview_test.cc:26–456`、`town_overview_mouse_test.cc:14–157` | OBJ、镜头与帷幕、拾取、迷雾隐私、战役布局、缆绳和鼠标 | v6 错版、跨主题切换、26 节点拾取、同色两出口及已封端点、不同 DPI |
| `tests/animation_quality.cc:74–76`、`hd2d_frame_test.cc:52–75,119–162` | 9 个角色抽检，320×180 合成场景的 HD2DSceneBase 地形、人物、HUD 和相机 | 不涵盖正式默认图或 TownWalk 的最终镜头。需直接捕获 lens 后画面、Alpha、遮挡、暗部与光晕 |
| `tests/game_window.py:10–122`、`gui_smoke.py:12–84`、`chapter_gui.py:47–304`、`exploration_gui.py:13–78`、`window_resize.py:14–73` | 窗口、输入、战斗/重放、选点和缩放脚本，未加入根 CTest | `tests/exploration_gui.py:21,27–37` 依赖 overview/near，默认回退缺此状态。`tests/window_resize.py:23,49–53` 未带 --classic-map 却等 NEOW。显式选模式、隔离 LOCALAPPDATA、按生产客户端跑 |
| `R/demo.cc:841–1614`、`R/canyon_scene.h:734–1318`、`tools/generate_town_staging.py:1–351` | 实景另有巡路、边界、性能、规则、像素和滑索检查，CTest 原生只选 town_native_rules、canyon_native_client 和两次 zipline | `--road-checks`、`--seam-checks`、`--perf-checks` 不在 43 项里。加正常巡景、地窟、真实逐帧移动与手动穿越，不要用重置位置替代 |

保留原名、原阈值和两套测试。将现有 25/18 名单作为最低集合，新增测试独立列出。缺包时单列未满足条件并阻断发布。后续合模验收命令见第五节。

<a id="extensions"></a>

## 三、对外接口与七类扩展交接

`G:8,14–21` 六组模型的主要名字和字段基本正确，但定义、可调用函数、匿名命名空间助手、拟议接口必须分开。`chapter/model.h:85–95,168–172,209–217,275,317–336`、`chapter/valley.h:8–30`、`chapter/advisor.h:7–20`、`X/exploration.h:113–195` 构成当前公开战役边界。没有统一的动态注册中心。仅改 core/chapter 尚不能完成美术、Wiki、提示、回放和正式客户端接入。

| 交付内容 | 今天可从其他翻译单元调用的入口 | 需要维护者协同修改的内部位置 |
|---|---|---|
| 角色 | `chapter/model.h:317–328` 的 Start、StartValley、StartTown | 初始状态、奖励与商店、选角、图集、指纹 |
| 卡牌 | `chapter/model.h:85–94,209–217` 的 Def、Grade、RewardPool、Legal、Apply | Skill、Type、出牌分派、顾问估值、图集索引 |
| 物种与意图 | `chapter/model.h:168–172,209–217`、`chapter/valley.h:11–17` 的 Species、编队表和意图查询 | 进阶复制、Intent、受击/死亡分派、站位与资源 |
| 遗物和药水 | `chapter/model.h:124–139`、`chapter/valley.h:18` 的 Name、Description、Has、TownRelicPool | 拾取、价格、来源、作战时序、饮用、图标 |
| 事件、商店、营地 | `chapter/model.h:275,329–335` 的 Events、Interact、Choices、Enabled、Choose | 生态分配、商店槽、选牌续步、界面和自动决策 |
| 章节与机关 | `X/exploration.h:78–92,113–195` 的 MapEdge、地图工厂、ExplorationEngine | 生成清单、种子与规则键、战役入口、模型/桌面/相机、回放 |
| 搜索、回放和同步 | `solver/solver.h:14–39` 与 `chapter/advisor.h:7–20` 两套入口 | 课程和战役各自的编码器、动作身份、读档候选与版本迁移 |

这些入口大多只支持查询或执行。多人并行开发时，建议各自维护一份按稳定 ID 排序的内容定义和对应测试，由单一入口在启动时完成整体验证。旧局使用冻结的原始枚举与抽样顺序。

### 3.1 角色（P1-02、P1-12）

- `G:156–177` 明示为建议。当前没有 Hero、HeroDef、Player.hero 或 RewardPool(Hero)。`chapter/model.h:130–139` 固定 80 HP、99 金、Blood。`chapter/run.cc:314–332` 固定五打击、四防御、一痛击、A5 诅咒、A7 稀有度和开局抽奖。`StartValley` 在 `valley.cc:225–236`，`StartTown` 在 `town.cc:422–430`，两者复用 Start 生成角色。
- `R/market_render.h:312,457–480` 固定 traveler，`R/town_world.h:403–412,621–625,707–757` 使用固定差分名与 192×200 检验，`R/canyon_render.h:154–162` 才同步 diffuse 和 X-Ray。`view/adventure_art.cc:54`、主菜单、战斗像素和 3D 模型另有入口。替换路径不保证影子、抓杆手位、镜像、预乘 Alpha、枢轴和图集帧都匹配。
- 建议经 `RunOptions` 传 heroId、规则版、图 ID、模式与进阶。把基础属性、卡池、初始物品做成 HeroDef，表现另用 HeroVisual，注册时查每个职业的奖励/商店槽可满足性。保留旧 Start 重载及旧局默认主角、首次 RNG 状态与拿牌顺序。新英雄需 A0/A5/A10 开局、非 Blood 胜利、选角重开、回放和全姿态覆盖。

### 3.2 卡牌及建议器（P1-11、P1-12）

| 指南 | 源码核对与漏项 |
|---|---|
| `G:29–47` | `chapter/model.h:23–91` 现有 40 种卡。`chapter/cards.cc:32–76,94–150` 的 static_assert 只验数量，换序仍编译。Grade、RewardPool、Upgradeable、X 费与 99 不可打规则分离。`chapter/run.cc:61–78` 还会按槽和稀有度邻近回退，卡池须能填足互异槽 |
| `G:49–60` | 例中 `Hit(f,target,plus…,enemy_damage)`、`GainBlock` 不能直接编译。`chapter/combat.cc:467,501–512,611–614` 实际用捕获 a.target 和 totals 的局部 `hit(7 + 3 * u)`、`Guard(f,5 + 2 * u)`。消耗须设置 `discard=false`。`662–670` 的 default 可让未实现的新卡扣费、出手、弃牌却无效果 |
| 技能、能力与特殊费用 | `combat.cc:14–18,438–465,507,665–667` 的 Skill、Aim 费用、LostWisp 两张能力白名单，与 `run.cc:61–65` 的 Type 各自判断。`Copy` 另有 bound、extra_cost、combat_cost、turn_cost、acquired。`run.cc:260,725–726`、`advisor.cc:366` 用 100 偏移区分升级。编号到 100 会碰撞。当前增加 60 张刚好到 99，不能以此保证长期安全 |
| `G:232–233` | `chapter/advisor.cc:147–175` **在 Legal 之前**用 kind×2+plus 去重。构造 bound_played=true、能量 1、仅一名 1 HP 可攻击敌人，手中第一张是 bound Strike，第二张是普通 Strike。首张非法却占用 seen，后张被丢弃，丢失致胜动作。不同费用同样受影响。先枚举所有合法实体，确需剪枝才按完整等价状态折叠，保留稳定顺序。`R/demo.cc:526` 的 H 切 HUD，助手入口不通用于全部客户端 |

新增战役卡至少要协调标识、定义、稀有度、来源、类型、费用、结算、AI 和图集。建议给 CardDef 增稳定 ID、类别、目标、标签、池、费用和效果分派，注册校验涵盖基础/升级、命中、抽弃堆、自消耗和特殊费用。`core/battle.h:10–18`、`core/battle.cc:92–117` 是另一套三张教学牌、固定 Vial 触发，不会随战役卡扩展自动变化。

### 3.3 敌人、编队和意图 AI（P1-13）

- `G:72–99` 的 Monster、Move 和 Encounter 列表顺序大体对应 `chapter/model.h:142–172`。示例里的 glacier_gate_elite 与 GLACIER_* 是待添加 ID，当前雪岭没有该 content。`chapter/valley.cc:96–100,146–156,207–224` 的 ValleyEncounter 先查 Valley，再 Town。ValleyEvent 反过来先查 Town。经典地图用 `bestiary.cc:1069` 起的 Encounters。只加 Species 不会使地图找到编队。新增 .cc 还要进 `CMake:61–62`。fortification_tier 未自动变成强度分档。
- `chapter/bestiary.cc:1040–1066` 仅为 Bestiary 创建进阶变体，ValleySpecies 先返回。沿 Valley 注册会跳过示例声称的 A8 生命、A9 伤害。`chapter/combat.cc:20–38,68–76,373–392` 假定 HP 区间有效、槽非空、moves/cycle 非空且下标正确。NamedMove 查不到静默回首招，同类连排还对 cycle.size() 取模。
- `G:101–108` 的 Is、Intent、NamedMove、DamageEnemy 都是 `combat.cc:4–8,30–76,102–141` 的内部函数。公开的只有 `Threat/IntentText/EnemyStatus` 等。`combat.cc:220–250,279` 不认识的能力静默无效果，同名 EXPLODE、FLEE 可能触发自灭。例如 `bestiary.cc:656–664` 的 TENDER 未在该能力分派中结算。应把有意简化项显式标注，按物种、招式和状态阶段登记触发，检验预报与实际结算同源。
- `G:111` 自动按物种加载只覆盖部分表现。`R/demo.cc:357–362,441–445` 预览取每槽 front，开战再按抽中物种，站位只有三格。`R/town_world.h:249–295` 查物种 PNG 并有特例。雪岭 `621–626,764–778` 固定追兵与通用怪图，位置偏移也未逐怪采样支撑面。先生成只读编队结果，禁止预览为此多推进 RNG，未揭示的槽显示剪影。登记模型、脚点、可占站位和缺图策略。
- 交付前遍历每个候选槽、每个升级变体与完整周期，校验 ID 唯一、招式引用、正血量、效果支持度、最大同时上场人数。测 A0/8/9、召唤/变身、受击、追击、死亡和同名招式隔离。

### 3.4 遗物与药水（P1-12）

`G:117–130` 的名称与描述数量校验属实，见 `chapter/cards.cc:151–199`。`Give`、`RelicPrice`、`RollRelic` 在 `chapter/run.cc:7–45,305` 的匿名命名空间内。`Has`、`HurtPlayer` 和 `EndTurn` 也仅在 `chapter/combat.cc:4–6,92–96,318–341,371` 内可用。`Apply` 的 End 分支只在 470–472 行转调 EndTurn。HurtPlayer 同时覆盖反伤、诅咒、失血与来袭伤害，新增「受攻击」遗物必须区分伤害来源。`chapter/events.cc:306–312` 的芳香蘑菇把扣血和升级放在事件里，单走 Give 不会复现 `chapter/cards.cc:181` 的说明。

| 主题 | 真实依赖、故障与改法 |
|---|---|
| 掉落与价格 | `chapter/run.cc:13–59` 的 Give 处理重复补偿和生命，RollRelic 只枚举 Vajra 至 Mango，排除 Membership 等。追加在 Count 前不会自动进池。`town.cc:414–420` 另有基础和高阶池，ScoutGlass 来自高阶池，并影响 `432–458` 情报。把价格、可获得来源和空池奖励分开建模 |
| 胜利与空池 | `run.cc:44,433–436,466,478,548–551,731–743` 既把 Blood 当空池哨兵，又无条件战后回 6 并显示燃烧之血。默认角色掩盖了无此遗物也回血、奖励兜底可能真送 Blood 的问题。`combat.cc:377` 的 BloodVial 是开战回 2 的另一件遗物。用显式空池结果，按持有者触发胜利钩子，旧版保持原行为 |
| 药水 | `model.h:126–139`、`run.cc:154–158,412–413,483–484,613,719–724` 明列六瓶和两处 Below(6)，另有容量。`combat.cc:449–453,474–499` 只有 Fire 要目标，switch 后统一抹瓶，漏分支会白消耗。`advisor.cc:203–216` 另有六种策略。统一可购、可掉、权重、目标、效果与估值，测 A4 容量和满槽 |
| **已发生图集错位** | `model.h:97–126` 为 24 遗物 + 6 药水，`assets/illustrations/items.svg:243,247,258,302,313` 仍是 LostWisp[22]、Fire[23]、Block[24]、Swift[28]、Gold[29]。`view/chapter_scene.cc:1880–1889,2014–2017,2786–2787` 令 ScoutGlass=23 取火药，Fire=24 取格挡，Swift=29 取金币，金币=30 越出 6×5。具体越界显示由纹理采样决定。`view/adventure_art.cc:13–25,56–67` 无边界保护，8×5 卡图也满了。`tools/export_illustrations.cjs:8–9,40–45` 校验旧数量仍能过。按稳定 ID 生成图集坐标，检查 31 个物品/金币槽和卡图缺项，运行时缺项用明确占位图 |

### 3.5 事件、商店与营地（P1-14、P1-18）

`chapter/model.h:228–275` 的 Change 仅含 Effect 和默认 0 的 n。`G:136–152` 将所有语义描述为通用原子效果，实际受来源、章节与当前画面限制。`chapter/events.cc:4–13` 在表内声明了 E 别名。通用池还按 `chapter/model.h:265–274` 与 `chapter/run.cc:219–232` 的 shared、region、requires_entry 和已用名称过滤，空池转战斗。`chapter/town.cc:9,49–59,247,373` 的 Landmarks、PlanTown 均为内部实现。

| G 行号与效果 | 现状与隐藏条件 |
|---|---|
| 140–142　Gold、Hp、MaxHp、HealFull、Card | `chapter/run.cc:612–619,639–645,713–726` 拒绝单项致死、负金或无效上限，正 MaxHp 同时补当前生命，Card 按 n%100 和 n≥100 解释，未校验所有枚举范围 |
| 143–144　Relic、SpecificRelic、Potion | `run.cc:719–743` 只有 Town 事件按 n 是否非零分池。普通事件随机、商店把 n 当枚举、其他场景用 prize。SpecificRelic 检重复，Potion 按容量插入 |
| 145　Upgrade、Remove、Transform、Duplicate | `run.cc:286–303,591–620,708–711,755–762` 前三者进入选牌，次数至少 1。Duplicate 忽略 n，复制整副牌，既不弹窗也不单选。Upgrade 仅查存在一张，若只一张可升而 n=2，第一次之后可进入无合法项的 SelectCard |
| 146–147　RandomUpgrade、RandomCard、Draft、Battle | `run.cc:674–699,744–769` 随机升级至多一张。RandomCard 取 n 张，省略为零，超过池长越界。PowerCard/ZeroCard 过滤空池也有风险。Draft 有 chapel_oracle 指针特例。Battle 固定调用 `Enter(r,Room::Elite)` |
| 148–149　Scout、ActionPoints | `run.cc:771–775` 限 InTown。`X/exploration.cc:147–166,401–402` 侦察按无向关联扩散，避开封边，不等同于可走方向。只有有 plans 的事件中正数 AP 有效，负值不会扣 |
| 151–152　事件池与地标 | 通用 `chapter/events.cc`、`valley.cc:153–205` 的按键查表以及 `town.cc:49–59,247–378` 三路。PlanTown 强校验 kDistricts 数量与顺序，固定 chapel=8、前 3 个事件及特定补给 ID，首选点不保证命中。`X/exploration.cc:131–144,386–399` 限每节点两特性，守卫优先，封锁点不能挂内容。`run.cc:221–230,555–565` 用中文名去重、控制翻页，改名会影响行为和回放 |

**连锁效果没有原子保证。** `run.cc:591–638,662–669,716–724,755–762` 对每个变化用同一原状态检查，执行时才依次变更。两次扣金各自足够但合计超额、单瓶两次 SellPotion、重复 Fuse 或两组选牌可造成负金、空容器访问、迭代器无效或覆盖待选阶段。它们是扩展输入可触发的故障，未断言现有某个事件已含这些组合。建议显式 Command 队列在副本中逐项校验并推进一次 RNG，异步选牌作为可序列化的后续步骤，失败整条回滚。

**商店和营地接口欠缺。** `model.h:310` 固定 14 个 sold，`run.cc:125–161,513–546,632–634` 以 0–6、7–9、10–12、13、14 分别代表卡、遗物、药、移除和离开。`advisor.cc:333–345` 和 `view/chapter_scene.cc:2008–2035` 重复解码，休息也假定索引 0。提供带稳定 optionId、类别、价格、可见/可用原因的 ChoiceView，客户端和 AI 消费同一列表，旧回放保留序号映射。

**输入与会话错位。** `view/chapter_scene.cc:625–642,700–716,2057–2061,2107–2121` 数字键可在未展开或已收起的设施直接执行隐藏第一页选项，`543` 还会存档。收起确会清页码，问题在缺少可见性门禁。`109–115,443–453,810,1210–1219,2710–2715` 恢复进阶局后快捷重开与按钮不同步。`401,521,905,1727–1748` 日志清理未覆盖切槽、退出回放。统一键鼠命令映射和恢复入口，验证收起时金钱、HP、日志与存档无变化。

### 3.6 章节、遍历和拓扑（P1-01、P1-03、P1-04、P1-05）

**G:183–189 的建图模板无法按原样加载。** 可直接按下表更新规范。

| 层级 | `X/chapter_map.cc` 的实际字段 |
|---|---|
| 58–81 顶层 | 必需 id、name、scenery、boss_visual、initial_ap、blocked_count、overtime、nodes、edges，可选 baked_scenery。title 不能替代 name。起终点从 kind 推导，另写 start/boss 不生效 |
| 73–78 超时 | tier1_boss、tier3_extra 都含 initial_block、strength。tier2_global 含 enemy_strength、player_vulnerable，另含 chase_bonus_gold。不能照抄 alert/lockdown/chase_extra |
| 82–137 节点 | id、name、content、kind、position、offset。kind 必须为 START/COMBAT/ELITE/EVENT/BOSS，非 key 和小写。可选 fortification_tier、portal_group、map_pin、battle_camera、battle_staging、region_polygon。staging 要三敌位。difficulty_band 未读取。`R/canyon_scene.h:239–241` 却直接解引用可选 pin，须按实际消费者验必填 |
| 138–166 边 | from、to、breakable、bends 必须有。可破坏时另需 roadblock_prop_id 和 roadblock_position。directed 与 one_way 做逻辑或，kind/traversal 接受 road、zipline、teleport，冲突无诊断。portal_group 当前可空 |
| 167–189 灾变 | 可选 blockade_zones，成员必有 id、family、reason、badge、kind、nodes。kind 为 bridge_collapse、rubble_slide、spiked_barricade 或 siege_wreckage。`X/exploration.cc:226–245` 校验唯一、成员、首尾和连续性，组内连通已排除传送边。无 zones 时改走普通道路封锁 |

`G:188–189` 的第三章嵌入、工厂和 200 种子测试代码已在本工作树中。仍需给每个配置加内容/表现能力校验。`tests/exploration_test.cc:259–277` 允许在内存中修改边组后构造并比较 key。严格的节点组和边组一致性应先放在交付校验器，避免破坏当前底层键测试。`X/exploration.h:87–91` 允许方向与遍历类型正交，但 IsCable 将一切有向边视作索道。建议把 `AllowsTravel`、`RequiresWalkSurface`、`TraversalKind` 与旧键编码谓词分开，具体分派见第四节。

**经典地图也有无防护的外部参数。** `chapter/model.h:219–226` 的 Map 固定 15×7，`chapter/map.cc:4–13,31–35` 却接受任意 rows。传 16 会越界写，非正值可产空图。现有 `chapter/cards.cc:27` 返回 15/14/13，常规入口没有越界。对公开工厂先查 1..kRows 及玩法最小行数，拒绝无效 region、等级和枚举，保护 `chapter/cards.cc:4–31` 直接下标。`chapter/run.cc:273–277` A10 双首领还要求可选的第二个不同首领。

**独立复算的种子与组合。** 对三份有灾变图，按 `X/exploration.cc:259–308` 的输入顺序枚举合规单组、双组、三组，禁止同 family 和重叠。开放起点至少两个出口，开放边数−开放点数+1 ≥6，起点全通且首领距离 ≤初始 AP−1，有向图还检查往返首领。单组只枚举恰好 7 点的组。6/7/8 封锁权重 1/5/1。`chapter/random.h:9–23` 使用 seed 异或 `0x626c6f636b616465` 后首个 SplitMix64 值取模总权重。再增加一次「到达首领即不再展开」的 BFS，模拟战役的本章终止条件。

| 地图 | 合法组合 / 权重和 | 样本种子 | 封 6 / 7 / 8 节点 | 最大首领距离 | 首领前存在不可达开放点的组合 / 命中种子 |
|---|---:|---|---:|---:|---:|
| 河谷镇 | 28 / 56 | 0–199 | 50 / 122 / 28 | 8 | 0 / 0 |
| 雪岭 | 106 / 270 | 0–199 | 30 / 168 / 2 | 9 | 0 / 0 |
| 地窟 | 319 / 795 | 1–200 | 41 / 156 / 3 | 8 | **21 / 10** |

- **没有发现首领死锁。** `X/exploration.cc:169–189,274–287` 的 Parents 会继续从首领出发。`347–385,423–434`、`chapter/run.cc:437–447,779–780` 实际进首领后本图结束。地窟 21 个组合中 19 个影响 21 号 west_obsidian_dike，2 个影响 22 号 rune_charging_bay。受影响的种子为 7、9、133、158、161、162、163、175、191、195。`tests/exploration_test.cc:336–365` 的独立距离检查沿用可穿过首领的语义。
- 种子 7 选 `W2b_west_golem_jam`、`E3b_furnace_seal`、`C3_gear_bridge_sink`。`M/chapter3_forge.json:803–818,834–837,873–879,917,1018,1063` 可见 22 号相连的 20、23、11 被封，仅剩 25 号首领。若要求所有开放点可在过关前抵达，只在新版组合生成中过滤此类候选。旧记录沿用原顺序和权重。若设计接受这些点，须在 UI 标明不可先往，建议器亦须避开。
- 26 号孤岛始终有路可达。200 种子中 144 次两条 azure 边都开放，56 次只剩一条。种子 3 封 14，只能从 05 往返。不能假设传送阵总有两个出口。
- `X/exploration.cc:214–222` 的普通断路校验有向图只查所有点可去首领，缺少首领追到所有点的正向检查。示例 S↔A→B，B 为首领，AP=3，无封锁，往返 S 与 A 至第三级超时，`367` 可发出空追击路线。复用 zone 分支 277–282 的双向检查，或明确追击者单独的合法路径契约。

### 3.7 Solver、回放与联机（P1-02、P1-11、P2-05）

| 接口 | 指南核对与边界 |
|---|---|
| `G:197–207`、`core/battle.h:31–72`、`solver/solver.h:14–39` | `deck_solver` 处理 smoke-battle-1。`core/battle.cc:119–142,226–296` 先验 actor、阶段与目标，完整有序字节去重。`solver/solver.cc:70–106` FIFO 按动作数 BFS，默认 100,000 是 expanded 上限，无法限制已入队总内存。未找到胜线须区分预算耗尽和穷尽。写入器只接受与 NewBattle(seed) 匹配的开局 |
| `G:209–216`、`solver/main.cc:43–51,72–103`、`course_backend.py:8–32` | solve 进程内部先回验缓冲，再保存。另调 replay/trace 才是新进程。trace 实际还有 actor，seed 与 fingerprint 为字符串，step 从 1 开始，Python 去掉最后摘要。缺超时、取消、输出上限和结构验证。`solver/solver.cc:126–183` 核版本、逐步合法性、指纹、终局与尾部，但未限单行和累计记录字节 |
| `G:218–233`、`chapter/main.cc:25–63` | town/valley/auto/grove/docks 和 A0–10 参数正确，无法选择 canyon/forge。`chapter/advisor.cc:127–175,177–193` 是最多 7 层、宽 10 的出牌建议与离散 Execute。`chapter/replay.cc:148–186` 每策略最多 2,600 步，CLI 传 32 次，遇非法动作提前失败，无最优性保证。`view/chapter_scene.cc:605,817–819` 的 H 直接执行建议。主线程运行此搜索与回验见 374–389 |
| `G:235–246` 独立仓库 | 只读核对 `../sts2-a10-solver/README.md:3–15,21–27,48`，版本、合作说明、示例文件、策略目录和脚本存在。文档列明已验证 macOS Apple Silicon、本地程序集、.NET 9 等前提。该仓库不在本项目 CMake 图中，不能据此认为本项目已具备相同状态格式、Windows 构建或 LAN 实现。未执行外部脚本 |

**三类身份必须区分。**

1. `X/exploration.cc:65–106` 的 rules_key_ 用 FNV-1a 64，整数按四字节小端，字符串带长度。包含 AP、断路数、端点、超时、节点 key/content/kind、边及区组顺序。旧串后仅对 `IsCable() 或 IsTeleport()` 附加 −1、边序、方向、种类，传送再写边组。节点 portal_group、地图名/坐标、pin、材质和运行模式不入此键。不能因拆掉 IsCable 的方向判断而改旧串。
2. `chapter/replay.cc:10–35,41–135` 的 Run 指纹另含地图 ID 和规则键、随机流、牌堆、战斗等，数字用八字节。只有 plans 非空才计 visibility，雪岭战役可有视野却不计。`Fight` 的 potions、relics、flower_turns、ascension 未独立计入，正常路径 `chapter/run.cc:392–396` 等会同步部分镜像。要么断言镜像恒等，要么新版单独编码。acquired 明确仅用于显示，提示文字、渲染帧、已消费事件无须强行加入历史键。事件中文名却已参与指纹和去重。
3. `chapter/replay.cc:137–145,187–235` 的 CAMPAIGN 2/3 表示经典无进阶/进阶，4 表示无 plans 的探索，5 表示带 plans。读 v4 仅试默认 CampaignMap、PreviousStreetMap、LegacyFirstChapterMap，v5 固定 StartTown。默认进程中对 `StartValley(42,0,exploration::ThirdChapterMap())` 的 RunHeader 追加 `SAVE 0` 再 Restore，就会 Opening mismatch。雪岭同理。旧 map 覆盖还能改变首选候选。执行成功才赋值 final 的做法值得保留。

**规则键保护表**　按六份 JSON 独立复算，十六进制为无符号 64 位数。标注「候选」的固定值应再用 C++ 实现交叉验证后入库。

| 地图 | 节点 / 边 / 首领序号 | rules_key_ | 当前保护 |
|---|---|---|---|
| chapter1_legacy | 21 / 29 / 21 | `b580beb387e7443c` | tests/exploration_test.cc:556 |
| chapter1_map | 25 / 36 / 21 | `53fa8d7f2d6a08f5` | 同上 555 |
| chapter1_streets_v4 | 21 / 29 / 21 | `329f7d5d2840f203` | 候选，旧图恢复另测 |
| chapter1_town | 25 / 36 / 25 | `aa085bf9a221d903` | 同上 557 |
| chapter2_canyon | 25 / 42 / 25 | `c342c0f246eb6bd6` | 同上 107 |
| chapter3_forge | 26 / 44 / 25 | `3eb50bf831510b63` | 候选，现有 262–266 只比较相等和变化 |

**兼容迁移**　保留 v2–5 的解码、旧地图不可变副本、旧算法和旧数字 ID。新建独立的战役协议版本（例如 CAMPAIGN 6，与桌面 manifest v6 无关），头部显式包含 mapId、mapRulesKey、rulesetVersion、contentVersion、heroId、mode、seed、ascension 和 RNG 版本。旧地图装载失败要报告具体版本，不猜当期默认图。命令使用稳定动作码与实体 ID，避免把手牌/选项/节点当前下标直接跨版本转发。现有 `act::Input` 只有 type/index/target，课程 actor 也只认单一玩家。LAN 需另有会话、玩家、序号、前置哈希、结果哈希、房主裁决、幂等去重和断线快照。按逻辑命令复制状态，脚步和镜头只做表现。FNV 用于比对，不作认证。补跨进程同种子、乱序/重复包、旧档迁移、错版本拒绝及逐字段扰动测试。

<a id="runtime"></a>

## 四、三张实景图的四类问题与精修落点

### 4.1 光影、AO、材质与 24 灯（P1-08）

#### 河谷镇

1. **AO 采样范围明显小于地图。** `S/market.vert:21–23,48–52` 的静态顶点直接进世界坐标。`S/market.frag:177–198` 用 `u=.5+x/38`、`v=.5+(-z−3)/38`，有效东向范围 [−19,19]，北向 [−16,22] 米。`R/market_render.h:52–58` 为 NEAREST 和 CLAMP_TO_EDGE，越界重复边缘颜色。groundMix 还在绝对高度 0.14–0.90 米淡出，高台会失去此项。按 `R/demo.cc:164,185–192,636` 的东、北到 x、−z 转换，复算 `M/chapter1_town.json` 的 staging，范围内只有英雄 5/25、地标 4/25、敌位 12/75。此为仓内公式的几何覆盖，不等于外部包一定显示黑边。改用 bake 的 origin、width×step、height×step 和显式行方向，越界回退中性 AO，按地面材质、支撑面高差混合，不能按绝对海拔。
2. **动态亮度与选灯是两件事。** `R/market_render.h:308–346,457–472,480–506` 加载时用每批顶点 AABB 到灯的距离选前 24，墙面稳定。英雄/守卫以原点附近的局部四边形参加排序，移动仅更新 origin 和相机，灯表不随移动重选。大批次内许多灯的距离同时为 0，按文件顺序截断。静态接收面宜按小空间簇预算，动态角色用变换后的世界包围盒。保留静物不随镜头换灯的优点。
3. `S/market.frag:54–76,79–91,177–224` 太阳图 RG 解码、中心双权 5 点比较，法线偏移 .020 米、比较偏移 .00055。地面投影需 ny≥.8 且与脚高差 ≤.30 米。`S/market.frag:197–198,222` 先在直射中乘一次角色影，再对地表全色乘一次角色影，会连带压暗火光。法线长度还承载环境亮度，统一规范化前须把这个标量另存。`R/town_world.h:22–69` 的道具另用固定方向、常数漫反射、屏幕空间抖动与 /70 深度，未共享主场景 AO、日照图或灯表，可能出现同位置道具明暗断层和移动噪点。

#### 雪岭冰关

- `R/canyon_render.h:61–118,165–184,251–252` 在 CPU 按节点外包加边距建立 1536² 的静态正交太阳图，深度分两通道，只投 Ground、Snow、Window 等选中类别。`S/winter.frag:16–34` 的法线偏移 .056、比较偏移 .00069 和 5 点采样另算接触项。图外返回全亮，远离节点的外挑岩体、遮片、动态物体未必投影。按实际投影体边界拟合并按世界米/纹素与斜率计算偏移。先用太阳图可视化排查漏光与悬浮，再调整颜色。
- `S/winter.frag:35–66,132–153` 使用 grounded、ny≥.48、垂直差 .32–.86 的连续支撑，AO 从 nav 范围采样并翻 Y，最低 .23。没有分层 ID，同一 XZ 的上下栈道可能共用平面 AO。人物影也同时进入 key 和末次乘色。`R/canyon_render.h:337–346` 的投影图集与 `154–163` 切换的显示图集路径不同，`R/canyon_scene.h:707` 在滑索时关闭地影，目前避免了抓杆投影错帧，换角色仍需统一取样来源。
- `R/canyon_render.h:24–50` 在单个分块内只对 snow_drift.png 位置量化并平滑法线。`R/town_world.h:576–586` 按块独立调用，跨块同角未共享。`S/winter.frag:133–138` 再把雪面向上混至 .74，可能压平台阶明暗。`S/winter.vert:41–44` 用模型矩阵左上 3×3，非均匀缩放时不能代替逆转置。对静态单位变换无需额外成本，对动态变换传法线矩阵。按材质、硬边、连续面共享烘焙法线，避免隔层合并。
- `R/canyon_render.h:132–143,268–320,349–383` 优先读灯表，可从发光材质推灯，无表或少于 24 时可再补虚拟灯。每帧对全表按脚点三维距离 partial_sort，选中 ID 排序只消除内部顺序变化，无法防止第 24/25 名交换，也未判遮挡。独立按仓内 158 个正强度灯和雪岭 Anchor 复算，40 条普通路两端的 24 灯集合平均更换 10.375 个，21→23 与两条滑索两端均更换 24 个。此处统计**端点集合差**。单帧闪烁仍需沿路线实测。记录每帧增删和接收面辐照，保留旧灯直到新灯贡献超过门槛，经短时间淡入淡出并始终约束活动槽位 ≤24。
- `S/market.frag:68–76` 对比 `S/winter.frag:51–59`，灯半径分别为 √43≈6.56 和 7 米，角度下限 .13/.17，平方窗后分别乘 `2.9/(1+.72d²)`、`2.65/(1+.63d²)`，闪烁相位和振幅不同。背面仍有贡献，隔墙和隔层没有局部阴影。两边对火光调色、高亮压缩也不同。统一光源单位和距离窗，允许章节改色温、振幅和曝光。优先用房间/楼层可见性或烘焙遮蔽，避免 x86 上为每盏灯开动态阴影图。

#### 地窟的建议视觉契约

`R/canyon_render.h:223–264` 将无专用标签的偏红高发光材质归为 Flame，有 fire_strip 时会跳过原三角，用聚类火片替代。直接接熔岩面可能改变几何轮廓和统计。`S/winter.frag:124–170` 的冷雾、水雪和亮度压缩也会串入。应先定义 rock、metal、lava_surface、furnace、flame_card、portal 等明确材质语义，只有标为火片的物件才替代，熔岩几何保留。全章共享漫反射、遮蔽、太阳/主光、动态灯、发光、色调映射和雾的顺序。

美术起调建议为低饱和赤褐岩、偏中性的暗部与略冷环境反射，暖色局限在炉口、熔流窄边和近处反射面。粗糙岩石用宽弱高光，磨损金属用较窄高光，远处降低发光占比。两份现有地表 shader 没有独立粗糙度输入，暖金边缘主要来自遮挡轮廓。若加边缘光，按视角、遮蔽和材质限制，只给角色或金属棱边。用独立发光掩码驱动 bloom，避免红岩整片泛光。传送组色与炉火分开。验收固定同曝光的入口、炉前、背光台阶、孤岛四机位，输出 AO、法线、阴影、入选灯和最终色分层图。

### 4.2 景深、焦点、光晕和 X-Ray（P1-09、P1-10）

| 参数 | 河谷镇 | 雪岭 | 地窟建议 |
|---|---|---|---|
| 相机 | `R/demo.cc:42,543–588`，FOV 24°，near .75、far 159，`R/town_camera.h:71–100` 与 `town_camera_rig.inc:2–20` 另有分区构图和战前平移 | `R/town_camera.h:5–68`、`R/canyon_scene.h:28,114–127,670–680`，24°，2.5/240，33.5 米，滑索最多再退 7 米，pitch 24→26° | 初始继承雪岭配置，单独测洞顶裁切、纵深和近景遮挡，不能直接覆盖第一章 near |
| 深度 | `S/market.vert:52`、`market.frag:268`、`R/town_world.h:68` 写沿视轴线性距离 /70 | `S/winter.vert:44`、`winter.frag:96,171` 写 /120 | 由 profile 同时提供编码范围、实际 focus、采样阈值，所有材质同单位 |
| 对焦 | `R/demo.cc:728` 仅 `25−distance`，没有跟随平移、镜头滞后、脚点相对目标的投影 | `R/town_camera.h:47–50` 用可见脚点 +.72 米投影，偏移为 `34−dot(subject−eye,forward)`。抓杆修正后的位置进焦点 | 共用世界空间 subject，平时胸口，战斗可混向主目标，传送遮黑帧硬重置，不跨层慢追 |
| 景深 | `S/lens.frag:9–32`，12 个盘点，近端 12.5–19.9 米、半径 3.2，远端 33.5–44、半径 2.55 | `S/canyon_lens.frag:9–42`，16 个盘点，近端 16–27.5 米、半径 3，远端 41.5–68、半径 7，可关远景 | 保持各章默认观感，以实测近、中、远遮罩调整，地窟热扰动仅限炉口背后远景 |

1. `R/market_render.h:223–257` 创建 RGBA8888 与 D24S8。真实遮挡用 Z，后处理取颜色 Alpha，只有 8 位线性深度。量化步长分别 70/255≈0.275 米、120/255≈0.471 米。写入下限 .005、上限 1，超过范围与清屏背景不可区分。移动近裁面会改变 Z 精度，不会增加 Alpha 位数。`S/lens.vert:4–9` 只传 UV。先统一参数并检查裁切和色阶。需要更精确散景时才评估独立 R16F 线性深度或额外深度 pass，能力探测和 8 位兼容路径不可省。
2. `S/lens.frag:18–24` 用同一个 `u_extent.y / 540` 当两个 UV 轴的步长。在有效 960×540 且无填充时，水平方向相同 UV 已是垂直的 1.78 倍像素，散景与辉光都横向拉宽。复用 `S/canyon_lens.frag:22` 的双轴 texel 公式，保留半纹素 clamp，测 16:9、4:3、HiDPI 和分配尺寸有填充的纹理。
3. 河谷镇跨深度权重在差 1.5–5.5 米降至 0。雪岭 `S/canyon_lens.frag:27–37` 在差 2–12 米降到 .12，中心在远景而采样点在清晰带或更近时另乘 .035，反向仍可混色。两者 glow 都另取 6 像素级邻域，用红色与红蓝差阈值，无深度门控，亮窗、暖边和熔岩可穿过暗墙。建议近远分开处理，限制前景向远景扩散，给发光也加深度/材质权重。`S/winter.frag:89–97,119–127` 的风迹、雾片是裁切后写深度，薄片可造成硬轮廓，应分出只写 RGB 的气氛层或明确其景深归属。
4. `S/market.frag:94–111`、`winter.frag:70–87` 按当前 4×4 帧的内侧一纹素做金边。前者直接除 Alpha，后者按预乘标记还原。`R/market_render.h:124–148` 保留 destination Alpha 的做法正确，**被遮挡人物的 RGB 仍继承墙深度**，后续 lens 有可能把轮廓虚化并参与暖光。第一章另有 `market.frag:113–123` 屋顶 discard，先区分主动挖孔和真遮挡。必要时另存人物遮挡 mask，景深后按 mask 合成，或限制边缘局部 CoC。不能把人物深度写回墙体来纠正模糊。
5. `R/canyon_scene.h:826–856,866–928,949–969` 有相机、灯、清晰带、屏幕差分和 X-Ray 的 Alpha 检查。`901–904,922–925` 按字节计数，部分变量称 pixels，不能直接当面积。补逐像素位置和 ROI，测墙后金边的最终对比度、世界 Alpha 零变化、移动焦点误差和前后景泄色。`S/chapter_field.frag:7–27` 是旗帜、壁炉与火星的平面效果，`R/chapter_backdrop.h` 未进入 demo 的 include 闭包，不应把它当第三章镜头链。

### 4.3 区块与边界视野（P1-07、P1-17）

**三种统计口径必须并列。**

| 口径 | 代码与实质 | 当前可复核结果 |
|---|---|---|
| 图论驻留 | `R/chunk_streamer.h:272–331` 每节点 owner 加合法方向的一跳 owner，另可给一个目标。基于静态图，不按本局封锁缩减 | 雪岭 25 站有 7/12/5/1 站分别选择 1/2/3/4 块，合计 50，平均 2，峰值 4。保留 `tests/chunk_streamer_test.cc:50–88` 的约束 |
| 实际可见根节点 | `R/town_world.h:632–642` 重新计算当前图集，再并入 `R/chunk_streamer.h:234–265` 的空间集合 | 令 hero、pose.target 的 XZ 均等于每站 Anchor，无遮蔽转场或显式目标。仅 01 可见 4 块，其余 24 站可见 5 块，平均 **4.96**。fixture 与仓内雪岭清单归属复算一致 |
| 常驻资源与提交 | `R/town_world.h:391–426,563–629` 启动时读五份 OBJ、建导航、上传全部批次并建背景。切换只改根节点可见性。`R/canyon_render.h:306–320` 仍需遍历表面、查父链，跳过隐藏更新 | 五块清单分别 99,275 / 81,962 / 101,727 / 108,165 / 110,988 面，合计 502,117。按上述可见根加权平均为 497,677.48 面，未计背景、替代网格和额外绘制，**GPU 实际提交量待采集** |

复算只需按 `R/chunk_streamer.h:237–264` 取每块 owner 的节点锚点 XZ 最小外框，四边各扩 26 米。target 到外框最近距离 ≤48 米，或 hero/target 到任一块内节点 ≤54 米，即加入。该外框没有使用已解析的 mesh AABB，也没使用相机近平面、方向、高度或遮挡关系。同一层可大幅多画，伸出锚点范围的山壁、桥拱和高层也不能保证覆盖。`R/canyon_scene.h:511,590–593,671–673` 出发先标来源和目标，每帧 UpdateForView 又用已前移的 current 重算，显式保留来源的意图可能丢失。是否真的出现方洞取决于实际地形、相机和空间补集。

**性能测例漏掉生产路径。** `R/canyon_scene.h:673,748–797` 的 perf 模式关闭 UpdateForView，每站重设图论集合，前两次采样不进帧时。`R/town_world.h:675–689` 用纹理非空判断真实资产，`R/canyon_scene.h:1049` 却打印 26 纹理的期望。`R/canyon_render.h:237–264` 在替换火片前累加原三角，屏障、人物、画面特效和后处理另计。`R/backdrop_card_layer.h:11–58` 又叠加 16 段程序幕布与外部 OBJ，按初始姿态建宽 238、高 148 米面，随 yaw 与距眼 218 米的偏移走，缺图用 MakePeaks。能遮远景底色，无法修复缺近景。初始俯仰与飞行俯仰还需检查。当前没有证据支持每次过界同步读 OBJ 或断言稳定 60 FPS。

**改造顺序**

1. 保留原 ChunkStreamer 和数值不动，另建渲染可见集，取规则集、过渡钉住的源/终块、真实世界 AABB 与扩张视锥相交集、不可裁背景的并集。预取考虑下一帧 yaw、速度和镜头滞后，退出保留短时滞回。调试层分别绘制 owner、AABB、相机和每块纳入理由。第一章 `R/demo.cc:175–179`、`R/market_render.h:445` 整章 stage.mesh 先作为单块常驻实现，保留 36 路和测绘坐标。
2. 第三章 5 块应覆盖 26 个 key 各一次。孤岛 26 必须有唯一 owner、独立可走区和落脚点，不强行加实体路或第六个近景块。过渡开始保留当前块、目标块、目标镜头所需邻块和背景。05/14 封掉一个时仍保证返回端，26 上先预热可用出口。分层洞顶、熔岩远景用本章背景配置，避免雪峰回退。
3. 用正常路径跑 40 路双向、两索、所有传送方向、边界摇摆与全角度转向。记录每帧新增/移除块、实际 draw/三角、纹理和缓冲字节、路径 CPU、GL 提交和 GPU 时间、P50/P95/P99 与最大值，单列切换前后帧，不跳前两帧。先量化主线程路径计算、材质切换和 overdraw，确认显存压力后再决定是否上异步 CPU 解码与渲染线程限额上传。现状隐藏块不释放 GPU 缓冲。

### 4.4 角色实际运动与章节机关（P1-04、P1-06、P1-18）

#### 第一章的脚点、路径与相机不共用同一约束

- `R/market_render.h:508–511` 使用 lround 最近格并钳在边界。`R/demo.cc:635–640,795,822` 角色取原始高度，tracked_height_ 只平滑相机，脚点会按格跳。`R/chapter_nav.h:164–176` 一步只看目标可走和两点高度差 ≤.186 米。`189–214` BFS 拒绝斜切双侧障碍，但 Clear 的直线简化和实时 Step 没有同样检查。`R/demo.cc:594–623` 步长上限 .055 米，先整体，后固定 X 再 Y，容易在台阶边产生侧向偏置或顶角。按 walk 步长限制子步，统一对角支撑、角色半径和连续碰撞。保留真实台阶的阈值与实测踏面，物理高度和显示高度分开，不能直接把所有高度平均。
- `R/demo.cc:211–241,297–340,404,604–620` 的 CanEnter 已查临近屏障和合法点，但无效区域会被放行，ReadDistrict 可直接返回。实移先写 feet，再尝试 Travel，拒绝时缺少统一回滚。WalkTo 先判目标合法，途中 Clear/Path 未传相同区域过滤，可穿过第三街区或被实体路障挡住。QuickTravel 也先提交规则再把脚点放至 hub。以当前区、目标区、封锁和守卫构成只读 Access，路径简化、手动与点击共用。无合法结果返回原因与最后安全脚点。
- `R/demo.cc:775–795` 点击路线每帧最多消耗一个路段，离路点小于 .024 米就增下标并直接返回，最后一小步也可能留残差。短折线和低帧率累计停顿，持续无进展时不重规划。参考同文件 805–823 的进场预算循环，处理剩余时间和零长度段，按实际弧长推进帧，并在持续受阻时中止或限频重算。
- `R/demo.cc:484–531,543–563,677` 第一章 Q/F 离散 ±30°，E 互动。战位附近 `view_turn−yaw` 加权会抵消手动偏航。建议将分区基础姿态、战位偏好和手动偏航分层，最后用解析阻尼，保留当前按键别名与战斗构图。`R/town_camera_rig.inc:2–20` 的局部例外归档为有版本的测绘数据。

#### 第二章有两条移动路径

| 环节 | 实际代码 | 风险与建议 |
|---|---|---|
| 手动输入 | `R/exploration_keys.h:12–35`、`exploration_motion.h:7–19`、`canyon_scene.h:615–653,1320` | 斜向输入已归一化。河谷镇基础 2.65 米/秒，雪岭 6.4，Shift 速度 ×2、步频 ×1.7，桌面跳棋 .35 秒。保留差异作为配置。`R/canyon_scene.h:367` 在检查输入锁之前就把按键写入集合，须说明长按跨过渡是否允许，切换焦点与结束遮罩时清理边沿输入 |
| 高度与碰撞 | `R/canyon_walk_surface.h:71–89,107,191–235` | 烘焙路径以最近格确定区域，在可走且相对最近高度差 ≤.48 米的邻格内做双线性加权，最大步长 min(.055,.3×格距)，步高 .40，侧格只检查可采样。烘焙的相邻 .35 米、运行单步 .40 和插值 .48 是不同指标。烘焙命中后不再用三角墙校正。无烘焙时中心线附近 .45 米有允许缺面支撑的条件。Anchor 采样失败可保留原坐标。按层与支撑面 ID 限制插值，落点必须返回成功或原因 |
| 贴墙与楼梯 | `R/canyon_walk_motion.h:13–33,35–67`、`canyon_scene.h:98–113,602–614,638–653` | Steer 先直行，后按上一次切向试 ±25/50/72° 再分轴。无真实墙法线，齿状边缘可左右切换。脚点弹簧频率 20、偏差限 .24 米，坡度指数平滑后 cadence 在 ±.14 跳为 .86 或 1.08，停步 .12 秒。手动仅移动一点也按整帧 dt 计步，出现滑步风险。用实际有效位移和连续坡度曲线、切向滞回，试探过程只收集失败原因，最终失败再发一次提示 |
| 点击寻路 | `R/canyon_scene.h:450–483,485–529,540–600`，`canyon_walk_surface.h:276–335` | 先 act::Travel，再 Path/Trace。接近锚点失败仍 QueueRoad，主路全失败又 Push 旧折线。寻路可同步扩展约 38,000 状态。Advance 已消耗余时，但 leg 只在端点之间 lerp，即使 Trace 逐步检查过，丢掉中间高度仍会穿台阶或悬空。采用带支撑、楼层和弧长的验证路径，播放时重采样。发布包无路则拒绝，旧测绘的显式回退必须可诊断 |
| 帧时间 | `R/demo.cc:142–156,746–769`、`R/canyon_scene.h:98–127,540–553`、`town_camera.h:31–67` | 两场景把单帧截到 .10 秒，雪岭检查常用固定 1/60。相机已有解析临界阻尼，非所有运动都帧率相关。大帧会丢模拟时间，动画和输入锁可不同步。明确暂停与长帧政策，用受限累积器分步并保留余量。测 30/60/120 Hz、交替 8/33 ms 和偶发 150 ms，比较同一输入轨迹的脚点、朝向、相位、AP 与事件次数 |

**滑索。** `view/zipline_presentation.h:9–17,35–57,77–139` 固定 11→09、16→18 两组实测端点，弧垂 .43/.36 米，时长 2.65 秒，约 .13 挂杆、.77 起松手、.86 制动段结束。发射范围只按 XZ 的 5.2/6/4.2 米判定，未验所在支撑层。`R/canyon_scene.h:160–169,300–325,374–376` 的 E/点击提示走 CableHere，普通路线和桌面另有入口。`417–449` 找不到着陆点会拒绝，这是正确保护。找不到起点或接近路径可退回当前脚点。`R/canyon_walk_surface.h:239–272` 搜索站台邻域，最终退回 anchor 的检查比安全圆盘宽松。`R/canyon_scene.h:489–508` 的 Hop 跳过 CableLeg。需分别验证手动已在发射区、自动走得到、落台有净空和可离开，三种入口共享落点约束。

`R/town_world.h:475–545` 依赖旧材质名和距离切除旧跨距，再分块重画半径 .113 米的细缆。`707–757` 以最终朝向与倾斜纠正手位，手柄和英雄脚点用于不同计算。应冻结同一份端点、弧垂、半径和落脚配置，供建模、桌面、演出和验收读取。保留双手差分帧，覆盖不同朝向、镜像、起跳、交界、落台后首步和反向拒绝，检查全程手到握杆误差，不能仅查行号是否播放。

#### 第三章传送需明确实施的状态转换

| 现有分支 | 直接复用的后果 | 目标行为 |
|---|---|---|
| `X/exploration.cc:19–29,309–325,347–370` | Road 对滑索和传送返回两个端点。GetLegalMoves、StepMove 已能沿显式边移动且事件携带 traversal。端点可用于展示，不能证明中间有地面 | 以有向可走性筛选边，再按 Road/Zipline/Teleport 完整分派，禁止 default 退回普通道路 |
| `R/canyon_walk_surface.h:111–165`、`town_world.h:470–561,608–611`、`canyon_scene.h:615–632` | 只排除 IsCable，会合成跨空通道、尝试普通边界路障，手动跨区若底图相接可绕过传送交互 | 只有 Road 建地面、墙口与连续跨区。封锁传送端显示失效祭坛和原因，不在虚空中取 Boundary |
| `R/canyon_scene.h:401–416,450–483,496–535,555–587` | 玩家或追兵走到传送边会按道路分段线性插值，Hop 日志里的 teleport 只表示快速移动 | 两端各有站台、组色、朝向、半径和层号。世界暗场过渡，桌面用两端符文，追击消费同种离散跳跃 |
| `R/wartable_layout.h:193–198,237–257`、`wartable_routes.h:28–45,47–129`、`wartable.h:71–106,939–947`、`canyon_scene.h:239–277` | cable 布尔量只能区分两类，平面图会连实体线，同色多出口有歧义 | 路线结构携带 traversal、edgeId 和 portal_group，普通路线、单向箭头、成对符文分别绘制，保留历史和可拾取性 |

1. **交互选择。** `M/chapter3_forge.json:845–880` 的 azure 是 05↔26↔14，amber 为 08↔19，violet 为 11↔22。组色不能推断 05↔14 直达。E 或点击只列当前源台可用出边，有两个出口时让玩家选方向。F 仍是桌面快速方式，不能绕过封锁、守卫、AP 或额外多跳。
2. **预检与预热。** 读取当前局修订号、起点、合法边、落点周围净空、所属层、离台支撑和源/终块。`WalkBake::At` 是单个 XZ 对应单一高度，多层矿洞在同一 XZ 重叠时必须引入 layerId/分层栅格或分区多高度采样。先测有无重叠再选格式，不能靠提高步高容限跨层。
3. **一次提交。** 建议把输入解析成 TravelRequest，先在只读 Surface 上构造经过验证的 TraversalPlan，预热失败留在源点。淡出和短暂锁输入后，复查修订号，在副本上通过原 Travel 提交并一次交换，记录一条 Route，消费一次事件。若第三次超时拦截则按现有顺序展示追兵和战斗，不重复触发地标。旧版提交语义由适配器维持。
4. **恢复。** 遮黑时切脚点、重置坡度/速度/镜头与焦点，淡入后等玩家离开触发区或松键再允许回传。存档只在稳定边界写入。任何提交前取消、断包、落点失效都不得推动 RNG、视野、AP、历史或扣费。提交后的表现失败由已提交状态重建。巡景保留 `X/exploration.cc:111–116,358–359` 的无怪无时钟行为。

#### 作战桌和迷雾同样需要章节化（P1-17、P2-04）

`X/exploration.cc:125–130` 只为有向图或有 plans 的战役分配视野。地窟全双向且 StartValley 无 plans，visibility 为空。`R/wartable.h:90,180–181` 把空视野视作全可见，`wartable_layout.h:314–326` 与 `chapter/town.cc:434–450` 的情报只认 InTown。若需要地窟迷雾，必须显式设定 FogPolicy 和情报来源，并区分巡景，不能靠新加一条有向边触发。

`R/wartable.h:128–159,189–225,352–389,402–441,939–947` 首次创建家具才按 IsGlacier 设冷暖，ReadAnchors 只读烛点、nodes 覆盖和部分灾变尺寸。`R/wartable_manifest.h:33–60` 容忍坏行，重复 ID 可合并。只填 theme=molten_forge 不会进入新主题。`R/wartable_layout.h:268–281` 还有按旧 zone ID/family 选择的灾变标题。注册版本、主题、标题、灾变映射、节点总数、气候粒子和 fallback，缺模型返回清单错误，旧 v6 走兼容别名。

`R/wartable.h:147–160,625–649,874–921,985–995` 可重建子树、路线与纹理。160×108 雾蒙版逐像素遍历已见节点与灾区，26 个可见点对应最多约 45 万次节点指数计算一次，未计灾区。`R/wartable_weather.h:6,35–75` 另管 128 雪和 24 风的更新。按地图/主题缓存静物，只在视野位集或区组变化时重算 stencil，拾取变化只换高亮。测第一次开桌、同局重开、连续 F 和跨章资源释放。

<a id="roadmap"></a>

## 五、分级重构路线图与验收

### 5.1 五份交接文档对账（P2-06）

| 文档行号 | 应保留或澄清的事实 | 修改文档时的落点 |
|---|---|---|
| `README.md:8,29–41,47,143–158` | 课程战斗与战役分离，40/24/6 数量正确。7 个封锁点为众数，实际 6–8，默认 valley 另为普通断路。第一章灯来自 stage.json。第三章 25 点说法滞后，运行时接通程度不能由图 JSON 推断 | 把四个客户端/CLI 入口与地图名对应，列版本化资产清单、图论/实际可见统计，注明 60 FPS 所需硬件与验收场景 |
| `README.md:58–88,91–112,151–158` | Headless 构建须在单配置生成器显式指定 Release，Release 子目录示例只对应多配置。build_windows.cmd:20–24 已执行 CTest。自动识别和雪岭 --combat 基本一致。第一章 Q/F、E 互动，数字键在战斗分支。25/18 依赖资产、解释器、NumPy 和配置时序 | 写清 `deck_game`、`TownWalk` 两套热键，不要把旧基线名当新版部署名。验收同时检查注册集合 |
| `AGENTS.md:25–29,36–51,53–61,114–119` | 保留 5+1、总面 ≤520,000、每块 60k–125k、无错高、0.35 米、图论统计、单独命名试玩版和旧基线约束。25 点、7 点、全图栅格连通与地窟孤岛已冲突。33.5 米/2.5 米 near 是雪岭配置 | 第三章改为 26 个逻辑点、40 路双向、4 传送双向，物理道路连通分量与包含机关的逻辑可达性分验。部署阶段依然由主控独立验收。本次只读审查不执行合模流程 |
| `docs/ARCHITECTURE_AND_ROADMAP.md:9–35,44–49,58–70` | 纯规则可无 GL 构建，目录仍有反向依赖。后续经典幕与实景章不同，25 点及单向矿车为早期规划。第三章 25 号为深渊炽核古祭坛，26 号为孤岛。巡景不减 AP，旧按键、双线性和 16 点镜头未在两章全部统一 | 按「当前可运行、仅规则、规划」拆表。现有地窟与雪岭内容复用 Valley，战役和表现不能笼统宣称每个操作均可恢复 |
| `docs/ARCHITECTURE_AND_ROADMAP.md:79–103,110–117` | Hero 路径约定与 G 不同。fortification_tier 当前为 wild/outpost/aux_gate/main_citadel，难度字段并未进入 MapNode，未使用 side_fort/boss 分档。Intent 是内部函数。Fingerprint、Input 还不具备多人协议 | 明确角色目录、物种升级器、房主命令协议的负责人和交付测试。wiki_is_current 只检查页面一致性，不能检验胜率，deck_act1 有策略偏差 |
| `docs/MAPS_CHAPTER1_AND_CHAPTER2.md:11–22,36–40,54–76` | chapter1_town 应对应 TownChapterMap()，FirstChapterMap() 对应 chapter1_map。36 路与雪岭 40+2、坐标轴与两条缆绳坐标相符。城镇起点、首领、封锁区有独立的分配约束。北关通往雪岭仍需接入。58 行把 25 标成 boss，其原始 difficulty_band 为 elite，节点 kind 才是 BOSS | 从 JSON 自动生成拓扑和属性表，给逻辑种类与难度分列。18–20 行及 README:39 的资产数字需与清单对账 |
| 同文件 81–100、106–112 | 第一章裸 region、最近格、静态批次灯与第二章不同。90–91 是图和空间近似，未验证全视角。94–95 的 theme、desk、landmarks、fog_puffs 描述与实际 nodes、mist、assets 等层级不等价。X-Ray 仍依赖 4×4、手位和预乘约定。地窟不可只换参数 | 给旧/新 nav 版本、桌 v6 示例、强制字段和导入失败政策。25/25 更新为分层物理验证与 26/26 逻辑验证 |
| `G:8–21,27–189,195–246,250–258` | 七类差异均见第三节。区分现有公开函数、内部实现示例和待实现建议。CLI 范例中的 Release 路径取决于生成器，独立求解仓库有平台前提 | G:183 链接应按 docs 相对路径改到 `../assets/maps/...`，253 应指同目录 `wiki.html`。MAPS:28–29,46,48 同样少上一级。示例应有可编译或可解析的最小 fixture |

**仓内清单的定量差异**　`scene/chapter2/Assets/chunks/chunks_manifest.json:225,377,519,674,851,941,1570,1593–1610` 给出五块加背景 502,285 面，超过 README/MAPS 的 500,000 说法 2,285 面，仍低于 AGENTS 上限 520,000。导航尺寸为 1372×1233，文档为 1361×1234。`scene/chapter2/Assets/nav/lights.json:1–2688` 有 158 个正强度条目，文档为 159。这里只能证明仓内两份记录不同，不能据此判定实物包不合格。随包附实际导出版本、文件哈希、预算统计和轴向，区分“标准上限”和“某版测量”。

### 5.2 工具链与真源保护（P0-01、P1-19、P2-06）

1. **历史工具能改写现行图。** `docs/exploration.md:102` 仍指向 `tools/blender_valley/survey_street_town.py:13–67,308–326`，后者将 21/29 的 river_town_streets 写回现行 25/36 文件。重打包后 `chapter/replay.cc:201–211` 缺原图候选，叠加 P0-01 的「空槽」路径。`survey_exploration.py:100–106` 直接写 legacy。`build.py:22–24,193`、`review.py:10–14,116,126–137` 含历史验收输出。改为仓内独立 out 默认路径，目标与输入同名时拒绝，迁移先出 ID、顺序、rules_key 差异。不要为新增资产覆盖历史快照。
2. **美术脚本会影响规则。** `tools/generate_town_staging.py:317–345` 的 --write 同时重建 blockade_zones 和 blocked_count，不能当成纯站位更新。普通检查含 Python assert，优化模式会跳过。`tools/snapshot_canyon_survey.py:6–12,31–49` 从外部布局和 ch2_routes 生成 `R/canyon_survey.inc:1–71`，CMake 未声明重新采样依赖。给源布局、导出器、采样容差和 .inc 留共同摘要，做可复算差异报告。`tools/valley/settlement.py:861–885`、`tools/build_3d_assets.py:1196–1207` 和 `build_landmark_masks.py:37–52` 分别输出另一条模型、注册表与效果掩码路径，不能替代三章 nav/chunks 的实际审计。
3. **打包会中途失败。** `tools/package_windows.ps1:15–42,59–60` 先往 Destination 覆盖复制并清理旧图集，再查 README 中已不存在的「正式战役 · 铁甲战士三章登塔」标题。按当前 README，只要执行到该检查就会 throw，ZIP 不会更新。将玩家说明独立成输入，先核对所有文件再向新版本目录写，最后核 ZIP 和哈希。脚本有中文且无 BOM，需兼顾 Windows PowerShell 5.1。它只打包 deck_game、deck_solver 和 deck_act1，不能代替 TownWalk 部署。
4. `tools/prepare_sdk.py:12–34` 校验下载 SHA-256，使用 hashlib.file_digest，需匹配 Python 版本。缓存校验失败后下次仍可能命中同一坏文件。`tools/build_windows.cmd:13–25` 走 x86 Ninja Release。`R/build.ps1:4–10,16–25,29–56` 依赖已有缓存和单配置输出路径，复制 EXE、四个 DLL 和许可，没有完整资源组装。默认输出在仓内，传任意 OutputDir 会强制覆盖同名 TownWalk.exe。必须在创建输出前校验规范化目标，禁止原始基线路径，使用独立版本名。`.gitignore:1–32` 仅按特定路径排除部分大资产，增加提交前文件类型、大小及应跟踪轻量 JSON 检查。
5. **生成页面相同仍可漏内容。** `tools/wiki_catalog.cc:46–48,76–90,228–269` 用展示名构 ID，按枚举范围把 ScoutGlass 归成事件遗物，未列 `chapter/valley.cc:158–205` 的 9 个默认地标事件。`tools/wiki/rules.json:28,42,198` 的滑索 0.70 秒与 `view/zipline_presentation.h:9` 的 2.65 秒不符，还把经典地图当默认。`tools/generate_wiki.py:38–56` 嵌入模板、目录、图标、样式与 app.js，`CMake:245–246` 只比较最终字节。先做可达内容 ID、获得途径、链接和运行常量的集合校验，再生成与比较。`tools/verify_chapter.cmd:5–21` 只验 Grove/Docks 六局，`verify_solver.cmd:3–7` 只验课程种子 42，不代表三张实景图。

<a id="priority"></a>

### 5.3 修复清单与交付顺序

优先级按触发条件和后果划分。P0 为现有存档或资产可导致数据损失、越界，或已有合法开局可使公开接口崩溃。P1 为接入阻断、扩展输入不安全、规则或画面会出错、验收结果会误导。P2 为拆分、效率、规范和交接可维护性。每行是一个可单独验收的修复项，横向问题在前文引用同一编号。建议第一批按下表前十项推进，允许先写失败用例再拆实现。P1-16 的测试名单保护应在第一批开始前启用。

#### 首先落地的十项

| 编号 | 定位与风险 | 改动边界与验收 |
|---|---|---|
| P0-01 | `view/chapter_save.cc:22–38,52–65`、`view/chapter_scene.cc:1106–1111,1223–1233`、`chapter/replay.cc:225–227` 读失败变空槽，长局不可读 | 分解读档状态，候选档回读通过后才提交。保留原格式及原槽。坏档、拒绝覆盖、磁盘失败、2,601 步均有确定结果，原主档和备份不被提前清理 |
| P0-02 | `R/market_render.h:414–430`、`view/hd2d/town_stage.cc:171–185` 网格区间可绕回 | 共用按剩余长度校验的二进制读取器，保留原布局。在 x86 验证 `0xfffffff0`、截断、最大合法批次和越界索引，不分配异常尺寸 |
| P0-03 | `chapter/valley.cc:230–232`、`chapter/replay.cc:85,137–145` 巡景空首领进入指纹 | 明确模式能力。巡景可安全查询指纹或显式拒绝不支持的操作，不改战役字节。覆盖两种模式的开局、记录头和恢复 |
| P0-04 | `chapter/advisor.cc:222–225,279–301` 封锁点让推荐器对空路径取第二项 | 过滤后再评分，区分无解、已达和有下一跳。种子 15 及三图全种子只返回合法动作或明确原因，保留正常候选的稳定顺序 |
| P1-01 | `R/chapter_nav.h:35–69,112–135`、`R/canyon_walk_surface.h:24–89`、`R/chunk_streamer.h:139–227`、`chapter/map.cc:4–13`、`view/hd2d/town_stage.cc:155–166` 错型、越界、空资源 | 入场前统一校验 JSON、二进制、OBJ、维度和有限性。旧裸 region 有显式兼容路径，缺 ember、rows=16、NaN、截断和超预算均有可定位错误 |
| P1-02 | `chapter/replay.cc:41–70,137–145,187–211` 版本只隐含地图类型，雪岭和地窟开局可能无法恢复 | 冻结旧解码器，新增带图、模式、角色、规则和内容版的协议。三图各跑新进程读写，错版本不得破坏现局，旧键和旧录像逐步比对 |
| P1-03 | `CMake:48–54`、`R/demo.cc:1725–1733,1795–1821`、`R/canyon_scene.h:21–28`、`chapter/run.cc:263–284` 新图未跟踪，场景分派和战役进度断开 | 同批交付地窟 JSON 与生成依赖。引入 ChapterProfile、包解析器和独立选图入口，旧命令行别名不变。先验干净配置和单章巡景，再按明确的战役规则接续章 |
| P1-04 | `X/exploration.h:87–91`、`R/canyon_walk_surface.h:111–165`、`R/canyon_scene.h:405–415,624`、`R/wartable_routes.h:28–45` 传送误走连续地面 | 方向与类型分别判断。世界、追兵、平面图、作战桌、E 和 F 使用同一边 ID。4 边共 8 个方向、单端受封、双出口均覆盖，旧滑索反向仍拒绝 |
| P1-05 | `X/exploration.cc:169–189,214–222,274–287,367` 21/319 组含首领前不可达点，普通有向图追击可无路 | 单列首领终止 BFS 与追击可达性。确认开放点设计后只在新规则中过滤或标示，保留旧权重、种子与顺序。种子 7 和 S↔A→B 作为固定回归 |
| P1-06 | `R/demo.cc:211–241,297–340,775–795`、`R/canyon_scene.h:417–540,602–653`、`R/canyon_walk_motion.h:13–67` 规则与落脚分离，台阶、碰撞和节奏不一致 | TraversalController 先验支撑、路线和落点，再一次提交。统一步进余量、坡度与实际弧长。错层、缺路、受阻不扣 AP，测 30/60/120 Hz、长帧、滑索和传送前后状态 |

#### 体验、团队扩展与发布

| 编号 | 定位与风险 | 改动边界与验收 |
|---|---|---|
| P1-07 | `R/chunk_streamer.h:234–265,272–331`、`R/town_world.h:632–642`、`R/canyon_scene.h:673,748–797` 图论 2 块不能代表实际负载 | 不改 owner 与图论计数。独立世界 AABB/视锥、过渡两端驻留和滞回，测边界与孤岛 26 的全角度缺口、实际提交量和 P99 |
| P1-08 | `R/market_render.h:329–346`、`S/market.frag:177–198`、`R/canyon_render.h:223–264,287–320`、`S/winter.frag:132–170` AO 范围、选灯和发光分类失配 | 统一坐标、材质和投影约定，按章保留色温。25 个站位逐点验 AO 与法线、24 灯换入换出、隔层漏光、熔岩轮廓和暗部色彩 |
| P1-09 | `S/lens.frag:18–29`、`S/canyon_lens.frag:22–39`、`R/demo.cc:728` 焦面与人物漂移，光晕穿墙 | 共用焦点投影、双轴纹素和深度门控，保留 D24S8 与原 Alpha 兼容路径。多分辨率逐帧验 X-Ray 前后 Alpha 一致、最终金边清晰和高亮遮蔽 |
| P1-10 | `R/market_render.h:36–42,124–148,194–204,242–244`、`R/town_world.h:71–78`、`R/wartable_render.h:466–473` 引用移交与排队状态有失效窗口 | RAII 接持有权，每命令保存必要状态。沿用 Cocos 缓存。注入 shader/纹理失败、延迟首次 visit、重复 resize、切桌、销毁与多相机检查 |
| P1-11 | `chapter/advisor.cc:147–156`、`chapter/combat.cc:438–465` 不等价副本去重丢合法牌 | 先筛 Legal，保留实体身份与顺序，按完整等价关系剪枝。受缚牌在前的 1 HP 敌人样例必须找到可击杀动作，旧录像仍按原动作执行 |
| P1-12 | `chapter/model.h:23–139`、`chapter/run.cc:34–44,433–436`、`view/chapter_scene.cc:1880–1889,2014–2017,2786–2787` 角色写死、触发和图集错位 | 冻结旧数字 ID，新建职业、卡、遗物和药水只读目录，展示按 ID 映射。校验全部图格、空池、满槽和新职业胜利，原职业开局与 RNG 不变 |
| P1-13 | `chapter/bestiary.cc:1040–1066`、`chapter/combat.cc:30–38,220–250,386–390`、`R/town_world.h:764–778` 物种变体、意图和实战表现分叉 | 编队注册时验槽和招式，AI 预报与效果用同一解析，未知 ID 拒绝或显式列入简化表。全周期比对 A0/A8/A9，预览不耗随机数 |
| P1-14 | `chapter/run.cc:513–546,591–638,674–775` 复合效果透支、空池越界、选牌卡死 | 选项改用稳定 ID，副本逐项验证和执行，选牌续步可保存。旧索引只在兼容层解码。双扣费、双卖瓶、多次升级和商店末槽均覆盖 |
| P1-15 | `CMake:82–92`、`view/hd2d/landmark_stage.cc:85–96`、`view/presentation3d/diorama_map_scene_3d.cc:180,242,385` 默认图锚点与地表不匹配 | 先明确 BlockStage 支持数据，再接匹配的 Stage 或重烘表现层。用正式默认入口逐点验 25 处脚底和标记，不改逻辑锚点与旧图 |
| P1-16 | `CMake:158–214,244–249`、`tests/exploration_gui.py:21–37` 条件注册和检查模式会漏掉实际路径 | 两套最低名单、依赖清单和发布检查分开，缺包明确失败。保留原 43 个位置，新增普通客户端、三图和故障用例单列 |
| P1-17 | `R/wartable.h:128–181,352–389,939–947`、`X/exploration.cc:125–130` 桌面主题、迷雾和情报由旧地图决定 | v6 解析兼容旧键，对新包校验节点全覆盖、灾变、气候和模型。显式声明 FogPolicy。验证 26 点拾取、保密性和跨章换桌 |
| P1-18 | `view/chapter_scene.cc:625–642,700–716,810`、`R/canyon_scene.h:367–376` 隐藏选项仍能执行，过渡可能继承按键 | 键鼠共用可见命令表，恢复和换槽时重建同一会话视图。收起商店按数字不得扣钱，恢复时保持进阶，切场无残留输入且原热键可用 |
| P1-19 | `tools/package_windows.ps1:15–42,59–60`、`tools/blender_valley/survey_street_town.py:326`、`tools/generate_town_staging.py:334–344`、`R/build.ps1:49–56` 脚本可半更新或覆盖真源 | 打包预检与输出分开。历史工具默认隔离，禁止覆盖首章基线。测试说明缺失、路径冲突、哈希不一致，失败不改上次包和地图 |

#### 中期维护

| 编号 | 定位与风险 | 改动边界与验收 |
|---|---|---|
| P2-01 | `X/exploration.cc:9`、`chapter/model.h:11`、`R/canyon_walk_surface.h:10` 反向依赖与几何穿透 | 下沉 RNG、几何和轨迹，禁止规则反向依赖展示。逐头独立编译，纯探索单独链接，首个随机值与整局序列不变 |
| P2-02 | `R/demo.cc:841–1678`、`R/canyon_scene.h:734–1375`、`view/chapter_scene.cc:3050–3106` 大量状态随单文件重编 | 先抽验收驱动，再拆 Session、WorldRenderer 与各屏显示。保持诊断参数、生产输入和截图行为，比较增量构建数、耗时和符号体积 |
| P2-03 | `chapter/run.cc:412,483,613`、`view/ui.h:19,76–86` 等第二节 63 处告警与公开可变状态 | 将有界转换、默认值、const、nodiscard 与失败处理按目标迁移，旧序列化值固定。相同 MSVC 参数下新增告警为零，逐类消减基准 |
| P2-04 | `R/wartable.h:147–160,625–649,985–995` 桌面反复建网格与雾图 | 按包和视野版本缓存，保留遮罩语义。无变化重开不烘雾，检查拾取、旧主题释放和打开耗时 |
| P2-05 | `solver/solver.cc:79–104`、`solver/course_backend.py:12–32`、`view/chapter_scene.cc:374–389,1222–1229` 内存和进程无硬上限，求解会阻塞 UI | 区分耗尽与超预算，增加取消、输出上限和后台快照，丢弃过期结果。旧种子 42 的存档可回验，最短步数独立比较。联机另按第三节验证序号、重发和状态哈希 |
| P2-06 | `tools/wiki_catalog.cc:76–90,254–269`、`tools/wiki/rules.json:28,42,198`、`G:183–189` 文档和生成页可同时过时 | 从注册目录生成契约示例、覆盖清单和字段表。示例纳入编译/解析，核五份交接文档与 Wiki 的 ID、链接和内容，保留 wiki_is_current |

<a id="acceptance"></a>

### 5.4 兼容性与发布门禁

**1. 先保留历史行为。** 从旧版独立归档 CAMPAIGN 2/3/4/5 原始字节与中间指纹，包括被替换过的地图、损坏档和 checkpoint。课程固定 `tests/solver_seed42.deckreplay` 的 9 步录制样本。第三节列出的 4 个已锁定 rules_key_ 必须原值通过。另 2 个候选经原生交叉验证后固定。对比同 seed 的出边顺序、封锁、RNG、AP、奖励、首领拦截和首尾指纹。任何改变旧种子结果的修复都需要可选用旧算法的版本分支。

**2. 新规则独立验收。** 河谷镇 36 路双向与肉鸽机制保留，雪岭 40 路及两条单向滑索保留。地窟 40 路另验 4 对传送端。每图至少 200 种子并遍历合规灾变组合，分别核到达首领、首领前可达开放点、追击路线和孤岛进出。第三章先验无怪巡景，再验 --combat。第一章单体和新章五块走各自资产适配器，禁止为满足全图物理连通伪造孤岛道路。

**3. 保留双套 CTest 最低名单。** 检查配置后实际注册的名字、未运行、禁用、超时和跳过项。常规桌面、原生验收、独立算法和无窗口图形检查分开记录。新增故障样例与第三章测试不抵扣旧项。名单来自现有两个构建目录，注册条件见 `CMake:144–250`。

| 集合 | 数量 | 必保留的测试名 |
|---|---:|---|
| 两套共用的规则与导航 | 11 | `exploration_rules`、`canyon_chunk_streaming`、`exploration_client_motion`、`canyon_continuous_navigation`、`valley_campaign`、`town_campaign`、`town_overview_layout`、`town_blockade_obj`、`first_act`、`battle_rules`、`solver_replay` |
| 两套共用的解释器与生成物 | 2 | `wiki_is_current`、`python_solver_backend` |
| 两套共用的资产检查 | 5 | `canyon_exported_obj`、`canyon_exported_navigation`、`canyon_baked_navigation`、`town_staging_survey`、`town_staging_sightlines` |
| 仅 Win32 的显示与原生交互 | 7 | `town_overview_native_mouse`、`skeletal_playback`、`hd2d_framebuffer`、`canyon_native_client`、`canyon_native_zipline_lower`、`canyon_native_zipline_upper`、`town_native_rules` |

以下命令供后续合模复验，在依赖就绪、两套 Release 配置和构建已更新且允许访问验收包时执行。游戏内容变化时先用 `cmake --build "$env:TEMP\deck-northgate-headless" --config Release --target update_wiki` 刷新 Wiki，单独审阅差异。本次没有执行这些写入或验收命令。

```powershell
$env:PYTHONIOENCODING = 'utf-8'
ctest --test-dir "$env:TEMP\deck-a1-win32" -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Win32 Release failed' }
ctest --test-dir "$env:TEMP\deck-northgate-headless" -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Headless Release failed' }
```

**4. 画面及输入要走生产分支。** 同一包记录 GPU、驱动、窗口、帧率、seed、模式和相机。逐帧输出第 4 节的分层图、选灯 ID、视野、实际提交、脚点与逻辑变化。主控独立核对普通启动、遮挡、分块交界、旋转、双向楼梯、两索、四传送和换桌。保留帧时分布与最差连续帧，不能以平均值替代过界测试。

**5. 交付不能覆盖基线。** 按 `AGENTS.md:53–61,116–118`，部署前由普通用户复核资产可读性、差分精灵、清单和产物 SHA-256。第一章原始 `第一章河谷镇合模验收版/TownWalk.exe` 永久隔离，约定 SHA-256 为 `C905850B3AAB84EBAEFF419E0E49DA546F9EC7FE56A1EAF5DFC920491F4944E6`。新版使用独立试玩名。此值引自项目规范，本次没有读取该外部文件。

<a id="files"></a>

## 附录　审查快照索引

下表覆盖开头统计的 200 份文件，数字为物理行数。按相对路径（正斜杠、区分大小写）升序，对每个文件记录「路径、单个空格、文件原始字节的 SHA-256 小写十六进制、LF」，拼接后按 UTF-8 计算 SHA-256，得到 `11514b6ebc6a5927a3d618d4e3e47bcfe9fe4c0f71830e1054329ece798604fd`。它用于识别本次带有未提交改动的快照。换行转换也会改变摘要。

| 路径 | 文件与行数 |
|---|---|
| `core/` | `battle.cc` 304、`battle.h` 77、`record_file.h` 43、`tests.cc` 187 |
| `core/exploration/` | `chapter_map.cc` 225、`chapter_map_data.inc.in` 1、`exploration.cc` 437、`exploration.h` 226 |
| `chapter/` | `advisor.cc` 403、`advisor.h` 21、`bestiary.cc` 1331、`cards.cc` 201、`combat.cc` 675、`events.cc` 372 |
| `chapter/`（续） | `main.cc` 82、`map.cc` 72、`model.h` 337、`random.h` 27、`replay.cc` 245、`run.cc` 783 |
| `chapter/`（续） | `town.cc` 471、`valley.cc` 237、`valley.h` 31 |
| `solver/` | `course_backend.py` 32、`main.cc` 116、`solver.cc` 186、`solver.h` 43 |
| `view/` | `adventure_art.cc` 151、`adventure_art.h` 31、`battle_motion.h` 193、`battle_scene.cc` 740、`battle_scene.h` 10、`chapter_art.cc` 86 |
| `view/`（续） | `chapter_art.h` 8、`chapter_save.cc` 110、`chapter_save.h` 29、`chapter_scene.cc` 3109、`chapter_scene.h` 5、`combat_icons.h` 25 |
| `view/`（续） | `main.cc` 88、`menu_preferences.h` 36、`page_transition.h` 24、`pile_browser.h` 145、`ui.h` 100、`ui_geometry.cc` 36 |
| `view/`（续） | `ui_geometry.h` 11、`zipline_presentation.h` 144 |
| `view/hd2d/` | `block_stage.cc` 444、`block_stage.h` 75、`hd2d_post_process_pass.cc` 102、`hd2d_post_process_pass.h` 26、`hd2d_scene_base.cc` 408、`hd2d_scene_base.h` 77 |
| `view/hd2d/`（续） | `landmark_stage.cc` 285、`landmark_stage.h` 53、`pixel_standee_node.cc` 181、`pixel_standee_node.h` 50、`presentation_data.cc` 65、`presentation_data.h` 51 |
| `view/hd2d/`（续） | `preview.cc` 151、`preview.h` 13、`render_support.cc` 83、`render_support.h` 25、`terrain_stage.cc` 215、`terrain_stage.h` 28 |
| `view/hd2d/`（续） | `town_stage.cc` 358、`town_stage.h` 61 |
| `view/presentation3d/` | `atmosphere.h` 47、`diorama_map_scene_3d.cc` 580、`diorama_map_scene_3d.h` 59、`visual_registry.cc` 192、`visual_registry.h` 46、`world.cc` 1414 |
| `view/presentation3d/`（续） | `world.h` 60 |
| `tools/blender_valley/` | `architecture.py` 268、`build.py` 246、`check_streets.py` 63、`earth.py` 251、`export_exploration.py` 103、`export_street_town.py` 246 |
| `tools/blender_valley/`（续） | `forts.py` 213、`inspect_walk.py` 49、`landmarks.py` 342、`masonry.py` 456、`meshwork.py` 222、`nature.py` 211 |
| `tools/blender_valley/`（续） | `pixel.py` 224、`plan.py` 376、`review.html` 116、`review.py` 137、`shopfronts.py` 445、`streets.py` 187 |
| `tools/blender_valley/`（续） | `survey_exploration.py` 108、`survey_street_town.py` 331、`town_surface.py` 113、`valley_gltf.py` 52、`verify.py` 151、`west_quarter.py` 122 |
| `tools/` | `build_3d_assets.py` 1207、`build_landmark_masks.py` 52、`build_windows.cmd` 25、`export_illustrations.cjs` 75、`generate_town_staging.py` 351、`generate_wiki.py` 60 |
| `tools/`（续） | `model_spire_bosses.py` 198、`model_spire_fittings.py` 353、`model_spire_motion.py` 99、`model_spire_regions.py` 434、`model_spire_rooms.py` 267、`model_spire_town.py` 434 |
| `tools/`（续） | `package_windows.ps1` 61、`paint_dungeon_ground.py` 227、`prepare_sdk.py` 81、`snapshot_canyon_survey.py` 49、`verify_chapter.cmd` 26、`verify_solver.cmd` 16 |
| `tools/`（续） | `wiki_catalog.cc` 296 |
| `tools/valley/` | `buildings.py` 631、`finish.py` 209、`geometry.py` 244、`landscape.py` 474、`layout.py` 169、`settlement.py` 885 |
| `tools/wiki/` | `app.js` 205、`rules.json` 334、`style.css` 747、`template.html` 45 |
| `tests/` | `animation_quality.cc` 87、`chapter_gui.py` 304、`chapter_test.cc` 509、`chunk_streamer_test.cc` 220、`exploration_client_test.cc` 394、`exploration_gui.py` 78 |
| `tests/`（续） | `exploration_test.cc` 613、`game_window.py` 122、`gui_smoke.py` 84、`hd2d_frame_test.cc` 227、`solver_backend_test.py` 49、`solver_seed42.deckreplay` 12 |
| `tests/`（续） | `solver_test.cc` 45、`town_blockade_obj_test.cc` 42、`town_campaign_test.cc` 513、`town_overview_mouse_test.cc` 157、`town_overview_test.cc` 456、`valley_campaign_test.cc` 120 |
| `tests/`（续） | `window_resize.py` 73 |
| `tests/fixtures/` | `canyon_chunks_manifest.json` 10 |
| `scene/chapter1/Source/runtime/` | `backdrop_card_layer.h` 109、`blockade_obj.h` 95、`build.ps1` 58、`canyon_obj.h` 75、`canyon_render.h` 414、`canyon_scene.h` 1377 |
| `scene/chapter1/Source/runtime/`（续） | `canyon_shaders.h.in` 10、`canyon_survey.inc` 71、`canyon_walk_motion.h` 71、`canyon_walk_surface.h` 493、`chapter_backdrop.h` 34、`chapter_nav.h` 235 |
| `scene/chapter1/Source/runtime/`（续） | `chunk_streamer.h` 332、`demo.cc` 1863、`encounter.h` 305、`exploration_keys.h` 37、`exploration_motion.h` 21、`map_curtain.h` 41 |
| `scene/chapter1/Source/runtime/`（续） | `map_transition.h` 104、`market_render.h` 522、`town_camera.h` 101、`town_camera_rig.inc` 20、`town_hud.h` 30、`town_world.h` 920 |
| `scene/chapter1/Source/runtime/`（续） | `wartable.h` 1055、`wartable_geometry.h` 502、`wartable_layout.h` 337、`wartable_manifest.h` 63、`wartable_obj.h` 188、`wartable_ray.h` 15 |
| `scene/chapter1/Source/runtime/`（续） | `wartable_render.h` 618、`wartable_routes.h` 201、`wartable_weather.h` 88 |
| `scene/chapter1/Assets/` | `canyon_lens.frag` 43、`chapter_field.frag` 28、`lens.frag` 34、`lens.vert` 9、`market.frag` 270、`market.vert` 55 |
| `scene/chapter1/Assets/`（续） | `winter.frag` 172、`winter.vert` 45 |
| `./` | `CMakeLists.txt` 250、`README.md` 158、`AGENTS.md` 119 |
| `docs/` | `ARCHITECTURE_AND_ROADMAP.md` 117、`MAPS_CHAPTER1_AND_CHAPTER2.md` 112、`EXTENSION_GUIDE_BACKEND_AND_SOLVER.md` 258 |
| `assets/maps/` | `chapter1_legacy.json` 649、`chapter1_map.json` 589、`chapter1_streets_v4.json` 780、`chapter1_town.json` 1106、`chapter2_canyon.json` 98、`chapter3_forge.json` 1074 |
