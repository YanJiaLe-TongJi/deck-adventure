# AGENTS.md — 多模型协同开发与工程验收工作流规范

本文档沉淀了 **Deck Adventure（卡组构筑冒险）** 在第一、二章开发与多次实机打磨中验证成熟的多 Agent 分工工作流、文件隔离规则、质量门禁与 Windows 环境防雷规范。**后续第三章（矮人熔炉地窟）地图开发以及小组成员接入新角色/卡牌/敌人/遗物/事件/UI/联机时，所有 Agent 与协作者均须严格遵循本规范。**

---

## 一、多角色分工体系（Division of Labor）

本项目采用 **「主控架构验收 + 双专家并行执行」** 的三方分工模式：

| 角色 | 建议模型 / 工具 | 核心职责 | 允许修改的工作区 |
| --- | --- | --- | --- |
| **1. 主控架构师与质量门禁** | **User + Antigravity（Gemini）** | 需求拆解与拍板、关卡拓扑与视觉风格把关、制定跨端接口契约（JSON/坐标系/Manifest/Shader）、拆解并行子任务、**独立复验（`ctest` + 肉眼审图）**、最终可执行文件部署与 Git 仓库维护 | 全局只读调研 + 文档/脚本协调 + 最终合模部署与 Git 推送 |
| **2. C++ 引擎、运行时与测试专家** | **Codex CLI (`0.177.1`) · `gpt-6.3-astra`**<br>（架构审查：`max`；全量精修：`persistent`） | 纯 C++17 核心规则（`core/`、`chapter/`、`solver/`）、Cocos2d-x 4.0 OpenGL 渲染/着色器/镜头/UI（`view/`、`scene/chapter1/Source/runtime/`）、自动化测试（Win32 & Headless）、离线 Wiki 同步与 Release 编译 | **仅限** `D:\杀戮尖塔2\deck-adventure\` 与 `%TEMP%` 构建目录（**严禁**修改外部合模验收资产包） |
| **3. 概念美术与 Blender 3D 建模专家** | **Codex CLI (`0.177.1`) · `gpt-6.3-astra`**<br>（概念图：`medium`；深度建模与精修：`persistent` / `max`） | 关卡概念图与节点逐点对齐标注、Blender 5.x（`D:\blender\blender.exe`）体块与精模建造、去网格化与道路自然衔接、5-Chunk 分块面数优化、共面 Z-fighting 清零、导航与光照烘焙（`walk.bin / height.bin / region.bin / floor_ao.png / lights.json`）、章节专属 3D 实体作战桌建模 | **仅限**当前章节独立合模验收目录（如 `D:\杀戮尖塔2\第三章矮人熔炉地窟合模验收版\`）与 `%TEMP%`（**严禁**修改 `deck-adventure/` 或历史已验收基线 `TownWalk.exe`） |

> **并行铁律**：只要 `gpt-6.2-sol` 与 `gpt-6.2-astra` 并行运行，必须通过 Codex CLI 的 `-C` 与 `--add-dir` 参数实施**物理级写权限隔离**——绝不允许两个并发 Agent 同时写入同一目录或同一文件。

---

## 二、标准章节 6 阶段开发流水线（直接复用于第三章）

每开发一张新章节大地图（或大型版本迭代），按以下 **6 个顺序阶段**推进，阶段间由主控把关、阶段内尽量双线并行：

### Stage 1 · 拓扑锁定与概念图对齐（SSOT）
1. **先敲定 25 节点拓扑**：设计差异化空间结构与特色机制（如第二章的双线高差 + 2 条高→低单向滑索 + 三联穿堡群；第三章规划为多层矿洞/熔炉 + 矿车/升降机机关），明确 **7 节点随机灾变封锁区组合**，并在无渲染测试中跑通 **200-seed 0 死锁连通性验证**。
2. **概念图 1:1 对齐**：由 `gpt-6.2-astra (medium)` 出概念总图与节点特写，在 100px 网格上实测 25 节点像素坐标与全部连线，确保 **0 视觉交叉边**，随后冻结单一事实源（SSOT）：
   - `assets/maps/chapterN_*.json`（供 C++ `core/exploration` 读取）
   - `Source/layout/chapter-N.json` 与 `Source/建模交接_第N章.md`（供 Blender 建模读取）

### Stage 2 · Blender 体块建造与核心地标拍板
- `gpt-6.2-astra (max)` 按 SSOT 坐标构建全图体块与关键建筑（关隘、堡垒穿行拱洞、跨峡桥梁、机关锚点等），跑 `blockout_check.py` 验证所有拱洞净空与道路连通，渲染俯视总览 + 关键地标立面图，**经用户确认空间格局后再进入精修**。

### Stage 3 · 去网格化、性能优化与 HD-2D 烘焙
- **视觉质感**：去除圆盘节点“网格感”；道路/广场下底地形统一下压 `>= 0.20 m`；路缘铺设起伏雪埂/碎石/挡土石墙与斜撑木架；清零所有孤立悬空岩片、浮空草灌与火盆。
- **性能与零闪烁红线**：
  - 严格导出 **6 个可渲染对象**（5 个空间分块 `Chunk_01..05` + 轻量 `Backdrop_Cards`），总三角面数 **`<= 520,000`**（每块 `60k–125k`）；
  - 5 个分块的 `isolated_coincident_corners == 0`、块内与跨块近共面重叠 `== 0`、跨块共享边错高 `== 0`、无棋盘格孤岛瓦片。
- **导航与光照烘焙**：直接写入 `Assets/nav/{walk.bin, height.bin, region.bin, floor_ao.png, lights.json}`，自动校验 25/25 节点 8 邻域连通、全道路双向 0 断点、全图可走格相邻最大高差 `<= 0.35 m`。

### Stage 4 · 章节专属 3D 实体作战桌
- `gpt-6.2-astra (max)` 按 `wartable_manifest.json` v6 协议产出本章节气候特征的 3D 作战桌（桌面与道具、开卷羊皮纸、25 处独立微缩建筑模型、4 类灾变 3D 废墟含烧穿羊皮纸、体积云雾及天气粒子贴图），保持与第一章/第二章运行时 100% 协议兼容。

### Stage 5 · C++ 运行时并行接入与 HD-2D 视觉对齐
- `gpt-6.2-sol (high)` 负责接入完整 HD-2D 渲染与操作标准：
  - **镜头与景深**：`24°` 长焦、`near = 2.5 m`、`33.5 m` 宽阔跟随距离、离屏线性深度 FBO + 16-tap 远景散景虚化 + 暖光泛光 + 暗角；
  - **光照与阴影**：`floor_ao.png` + 最近 24 盏动态闪烁暖光（`u_fireA..u_fireX`）+ `travellerShadow()`；
  - **遮挡透视**：建筑/墙壁遮挡角色时触发 `GL_GREATER` + `depthWrite = false` + 分通道混色（RGB 混色、Alpha `ZERO/ONE` 保护线性深度）暖金描边透视；
  - **流式分块**：保留 `ChunkStreamer` 图论驻留契约，同时在实时交互中启用 `UpdateForView` 空间视野补载杜绝跨块缺背景；
  - **操作与演出**：`Shift` 2 倍速、`Q/E` 阻尼转向、双线性楼梯高度与斜向贴墙滑动、坡度感知楼梯动画、差分动作精灵（如双手抓滑杆 `traveler_zipline.png`）、作战桌 `F` 快速移动；
  - **巡景先行**：新章默认支持无怪自由巡景模式（`TravelMode::kScenicRoam`）供用户先纯逛验收场景，同时保留 `--combat` 随时开启完整肉鸽规则。

### Stage 6 · 主控独立合模验收、部署与 Git 同步
每次双线收敛后，**必须由主控独立执行**以下全部验收门禁，严禁仅凭子 Agent 汇报放行：
1. **权限与文件完整度检查**：用普通用户 Python 脚本文本/二进制试读 `Assets/`、`Assets/chunks/`、`Assets/nav/`、`Assets/textures/` 全部文件，确认 `UNREADABLE_FILES == 0`；核对差分精灵（如 `traveler_zipline.png`）已同步复制到各验收包 `Assets/`。
2. **肉眼审图**：亲自查看 Blender 修复验收图与实时 OpenGL 引擎截屏（含探索、景深、滑索/机关与边界视图）。
3. **双套自动化测试全量通过**：
   - Win32 Release 完整套件：`ctest --test-dir "$env:TEMP\deck-a1-win32" -C Release --output-on-failure`（当前 **25/25 PASS**）
   - Headless 完整套件：`ctest --test-dir "$env:TEMP\deck-northgate-headless" -C Release --output-on-failure`（当前 **18/18 PASS**）
4. **可执行文件部署与基线保护**：部署最新二进制到各章试玩版并核对 SHA-256 一致；核验第一章原始基线 `TownWalk.exe` 未被覆盖。
5. **文档/Wiki 同步与提交推送**：若改动游戏内容，执行 `--target update_wiki` 保证 `wiki_is_current` 通过，再干净推送远端。

---

## 三、本地 Codex CLI 标准调用模板（Windows PowerShell 5.1）

```powershell
# 示例：启动 gpt-6.3-astra（使用 WindowsApps 内置 codex-cli 0.177.1，严格限定可写目录）
@'
import os, subprocess, sys

codex_exe = r"C:\Program Files\WindowsApps\OpenAI.Codex_26.1209.2770.0_x64__2p2nqsd0c76g0\app\resources\codex.exe"
prompt_file = r"<prompt_md_path>"
report_file = r"D:\杀戮尖塔2\deck-adventure\out\astra63_report.md"
log_file    = r"D:\杀戮尖塔2\deck-adventure\out\astra63_stdout.log"

with open(prompt_file, "rb") as f:
    prompt_bytes = f.read()

cmd = [
    codex_exe, "exec", "--skip-git-repo-check",
    "-m", "gpt-6.3-astra",
    "-c", 'model_reasoning_effort="persistent"',
    "-c", 'approval_policy="never"',
    "-C", r"D:\杀戮尖塔2\deck-adventure",
    "--add-dir", os.environ["TEMP"],
    "-s", "workspace-write",
    "--color", "never",
    "-o", report_file,
    "-"
]
env = os.environ.copy()
env["PYTHONIOENCODING"] = "utf-8"
with open(log_file, "wb") as lf:
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=lf, stderr=subprocess.STDOUT, env=env)
    p.stdin.write(prompt_bytes); p.stdin.close()
    sys.exit(p.wait())
'@ | python -
```

- **深度代码审查**时将 `model_reasoning_effort` 设为 `"max"`；**全量精修/多章建模**设为 `"persistent"`；**-C** 与 **--add-dir** 始终严格实施目录写隔离。

---

## 四、Windows 环境踩坑与防雷红线

1. **严禁给 Codex 传 `--add-dir D:\blender`**：Windows ACL 刷新会触发 `helper_unknown_error: setup refresh had errors`；无需添加该参数即可直接调用 `D:\blender\blender.exe`。
2. **严禁将 `-o` 输出到含重解析点（reparse point）的路径**（例如 `C:\Users\Administrator\.gemini\...`），否则 Codex CLI 会拒绝写入；请统一写到 `deck-adventure\out\` 或章节目录 `Review\`。
3. **严禁在 `%TEMP%` 生成资产后再 `Path.replace` / 移动到 `Assets/nav/` 或 `Assets/chunks/`**：Windows 沙箱进程在 `%TEMP%` 创建的文件会继承受限 `CodexSandboxUsers` NTFS DACL，移动进目标目录后普通进程和 `ctest` 会报 `PermissionError / Access is denied`。所有导出与烘焙脚本必须**直接在目标目录打开写入**；若误触权限锁，可在普通用户 PowerShell 中重命名旧目录后直接重新执行 `D:\blender\blender.exe -b --factory-startup --python-exit-code 1 -P Source\layout\bake_chN_nav.py`。
4. **PowerShell 5.1 语法约束**：本机 Shell 为 Windows PowerShell 5.1，禁止使用 `&&` 或 `||`，使用 `;` 并显式检查 `$LASTEXITCODE`；Python 子进程统一注入 `PYTHONIOENCODING=utf-8`。
5. **Git 远端代理与大包推送**：若本机开启系统代理（如 `127.0.0.1:7897`），推送时显式传 `-c http.proxy=http://127.0.0.1:7897 -c https.proxy=http://127.0.0.1:7897 -c http.version=HTTP/1.1 -c http.postBuffer=262144000`；单次推送增量建议控制在 `<= 45 MB` 以内防止代理断开连接。

---

## 五、不可逾越的项目契约红线

- **绝不覆盖第一章原始基线**：`D:\杀戮尖塔2\第一章河谷镇合模验收版\TownWalk.exe`（SHA-256 `C905850B3AAB84EBAEFF419E0E49DA546F9EC7FE56A1EAF5DFC920491F4944E6`）永久保持原样；肉鸽更新版统一部署为 `TownWalk_北关肉鸽版.exe` 与各章独立命名试玩版（如 `GlacierWalk_第二章雪岭试玩版.exe`）。
- **绝不破坏既有契约**：第一章 36 条道路与肉鸽规则、`ChunkStreamer` 图论驻留统计、Headless `exploration_core` / `chapter` / `deck_solver` / `deck_act1` 与 `wiki_is_current` 必须始终保持 100% 通过。
- **绝不把构建垃圾与超大工程原稿提交进 Git**：`build*/`、`out/`、`dist/`、`.blend` 原稿、`*.obj`/`*.bin` 大型合模交付包一律由 `.gitignore` 排除，仅提交源码、轻量化脚本/清单、地图 JSON、精灵图集与交接文档。
- **小组成员扩展内容分工入口**：新增角色、卡牌、敌人、遗物、药水、事件与 Solver 用法，详见 [docs/EXTENSION_GUIDE_BACKEND_AND_SOLVER.md](docs/EXTENSION_GUIDE_BACKEND_AND_SOLVER.md) 与 [docs/ARCHITECTURE_AND_ROADMAP.md](docs/ARCHITECTURE_AND_ROADMAP.md)。
