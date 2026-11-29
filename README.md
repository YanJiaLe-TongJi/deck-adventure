# 联机卡组构筑冒险 · 第一场战斗

这一版交付一场可手动游玩、可自动求解的像素卡牌战斗。打开游戏与启动 Solver 使用相同的 C++ 规则和固定开局（种子 `42`）。本里程碑的范围是单场战斗，章节地图和双人合作排在后续里程碑。

## 三分钟验收

1. 从 Windows 验收包打开 **`deck_game.exe`**。你有 12 点生命、2 点能量，敌人有 18 点生命，起手从左到右是施毒、防御、打击。敌人起初准备攻击 5。
2. **手动打。** 点击第一张牌，看能量由 2 变 1、敌人中毒 3、我方护盾加 1，敌人意图改为防御 4。点击其他手牌继续。点“结束回合”先看毒发和最终意图，再点“执行敌方行动”。胜负后可用 `R` 重开同一局。
3. **看 Solver 打。** 按 `S` 从同一个初始局面搜索。在回放中按空格逐步推进，进度共 9 步。第 3 回合以 12/12 生命获胜。回放显示下一步，方便与自己出牌的结果比较。
4. **独立核验。** 双击验收包里的 **`verify_solver.cmd`**。它先新开进程找胜线，再用另一个进程读回录制，核对每一步，最后显示 `PASS` 和文件路径。

想按一遍已验证的手动胜线，可先按 `R`。数字代表**当时从左到右的手牌位置**，出牌后余牌会左移。

| 回合 | 依次按键 | 应看到 |
|---|---|---|
| 1 | `1`、`2`、空格、空格 | 施毒、打击、结束、敌人行动。第 2 回合开始时敌人 11 血、4 盾 |
| 2 | `3`、空格、空格 | 再次施毒。第 3 回合开始时敌人 6 血、4 盾 |
| 3 | `2`、空格 | 中毒击败敌人，玩家生命 12、护盾 1 |

完整操作支持鼠标，也可用 `1–3` 出牌、空格或 Enter 推进、`↑↓` 翻阅日志、`R` 重开、`S` 启动求解。只结束回合也能验证失败界面。

![固定开局的实际游戏画面](docs/battle.png)

## 玩法与规则

- 每回合抽 3 张、回满 2 点能量。打击、防御、施毒各费 1 点，对应 4 点伤害、4 点护盾、3 层中毒。试剂瓶在打出施毒牌后给持有者 1 点护盾。
- 直接伤害先扣盾。己方下回合开始清空护盾。敌方回合开始按中毒层数绕盾扣血，随后层数减 1。敌人有毒时意图为防御 4，无毒时为攻击 5，卡牌结清后立即刷新。
- 手牌打出或回合结束后进入弃牌堆。抽牌时才在有需要时重洗弃牌堆，两堆都空即停。能量、目标或卡牌归属非法时返回错误，指令不会消耗资源。
- 玩家胜负由 HP 判定。用于搜索的卡牌有固定实例 ID，手牌位置可变化。相同种子和动作序列必须得到相同牌序和状态指纹。

## 在命令行验收

在 Windows 验收包目录打开 PowerShell。

```powershell
.\deck_solver.exe solve --seed 42 --out .\my-win.deckreplay
.\deck_solver.exe replay .\my-win.deckreplay --trace
```

默认开局的结果应为 `won=true`、`steps=9`、`expanded=434`（搜索输出）。开局指纹是 `9c56c271edc1badc`，胜利终局指纹是 `b2530a429954a38d`。复制录制并改动一行 `STEP` 的指纹后，重放应在对应步骤报错并返回非零退出码。也可改 `--seed` 搜索其他开局，或用 `--max-nodes` 设置节点预算。预算耗尽表示这次未找到胜线。

## 从源码构建

Windows 图形版本使用 Cocos2d-x 4.0 和 x86 官方依赖。安装 Visual Studio 的“使用 C++ 的桌面开发”、Windows SDK、CMake/Ninja 工具，以及 Python 3.11 或更高版本。以下命令在仓库根目录运行。首次准备 SDK 需要访问 GitHub。

```powershell
python tools/prepare_sdk.py
.\tools\build_windows.cmd
.\build\windows\deck_game.exe
.\tools\package_windows.ps1 -BuildDir build/windows -SdkDir third_party/cocos2d-x
```

`build_windows.cmd` 自动选择 x86 MSVC 工具链，编译程序并执行 CTest。若 SDK 与构建缓存另存，可将这两个目录依次传给脚本。打包脚本生成 `dist/windows/`，分发或移动时保留整个目录，以便程序找到 DLL 和许可文件。

仅构建无头程序时需要 C++17 编译器、CMake 3.20+。Python 用于执行后端契约测试。图形 SDK 仅在开启 `DECK_BUILD_GAME` 时加载。

```shell
cmake -S . -B build/headless -DDECK_BUILD_GAME=OFF -DBUILD_TESTING=ON
cmake --build build/headless --config Release
ctest --test-dir build/headless -C Release --output-on-failure
```

## 工程边界与 Solver 接入

| 模块 | 负责的行为 |
|---|---|
| `core/` | 创建固定种子的战斗，枚举合法动作，执行动作、产生事件，计算包含牌区、随机状态和资源的状态指纹。可单独构建为静态库 |
| `view/` | Cocos2d-x 手动操作、像素画面、中文日志、胜负与逐步回放 |
| `solver/` | 基于真实后继状态的广度优先搜索、胜线录制/核验、命令行和 Python 后端 |
| `tests/` 与 `core/tests.cc` | 核心边界、搜索、录制损坏检测、固定胜线、Python 调用和中文路径 |
| `tools/`、`third_party/` | SDK 获取、构建与 Windows 验收包。第三方与团队代码分开存放 |

已有 Python Solver 可以将本工程的 `solver/` 加入模块搜索路径，再使用以下接口。每次 `replay` 从头建立战斗并检查录制，原版游戏的程序集和存档格式独立于这个课程规则集。

```python
from pathlib import Path
from course_backend import CourseBackend

backend = CourseBackend(Path("dist/windows/deck_solver.exe"))
win = backend.solve(42, Path("winning.deckreplay"))
check = backend.replay(Path("winning.deckreplay"))
assert check["won"] and win["final"] == check["final"]
```

团队维护说明见[开发与测试记录](docs/development.md)，依赖来源见[第三方说明](third_party/README.md)。
