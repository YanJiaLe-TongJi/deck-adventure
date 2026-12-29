# Deck Adventure · 卡组构筑冒险

一款结合 3D 探索与像素回合制战斗的 Roguelike 卡组构筑游戏。从河谷镇出发，穿过雪岭冰关，深入矮人熔炉。你可以独自带着一副牌走完三章，也可以和队友在局域网里投票选路、配合出牌。

**[下载 Windows 便携版 v0.3.0](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/download/v0.3.0/DeckAdventure-v0.3.0-Windows.zip)** · [最新版本与更新记录](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/latest) · [联机指南](coop/lan/先读我.txt) · [构建与测试](#构建与测试)

![Deck Adventure 标题菜单与篝火](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/download/v0.3.0/DeckAdventure-title.png)

## 开始游戏

推荐使用 64 位 Windows 10 或 11。完整解压 `DeckAdventure-v0.3.0-Windows.zip`，双击 **`DeckAdventure.exe`**。压缩包已包含三章地图、运行库和联机客户端，请保留 `Chapters`、`LAN` 和 `chapter-packages.txt` 的相对位置。

| 标题菜单 | 玩法 |
| --- | --- |
| 新的冒险 | 从河谷镇开始。击败首领并领取奖励后，带着卡组、遗物、药水和金币进入下一章。 |
| 章节选择 | 使用初始牌组，从任意一章开始。 |
| 局域网联机 | 启动独立的 Windows 客户端，供 2–4 人组队。 |

> 探索时连按两次 `Esc` 会放弃本局并返回标题，当前进度不会保留。

## 三章战役

v0.3.0 包含 **76 个地点、40 种卡牌、17 种敌人和 66 个事件配置**。每章都有独立的作战桌。展开地图查看封锁路段和可达地点，再决定如何花掉有限的行动力。快速移动同样受路线方向、封锁和行动力限制。

| 章节 | 地点数 | 路线与机关 |
| --- | ---: | --- |
| 河谷镇 | 25 | 在街巷间绕开封锁，前往雪线北关。 |
| 雪岭冰关 | 25 | 经吊桥跨越冰峡，或从高处沿单向滑索下行。 |
| 矮人熔炉 | 26 | 搭乘双向动力矿车或单向重力矿车，借传送阵进入秘锻玄金密库。 |

战斗背景随所在地点变化。留意敌人的行动意图，才能抓住反击时机。霜牙门兽准备冲锋时，击破冰盾就能阻止它。烬冠火龙准备吐息时，集中攻击、造成足够伤害就能打断喷火。

## 局域网协作

1. 所有人连接同一个可信局域网，使用同一版本，选择「局域网联机」。
2. 房主选择「创建房间」，选好队友能访问的网卡地址，点击「复制邀请」并发给队友。
3. 队友选择「加入房间」，粘贴完整邀请并连接。全员到齐后，房主选择起始章节和地图种子，点击「开始冒险」。

全队投票选路，共用行动力。每人有自己的手牌、能量和奖励，可以同时出牌。系统按房主收到卡牌的顺序逐张结算，所有存活队员结束回合后敌方行动。**房主退出会解散房间。**

v0.3.0 的四人联机已在同一台电脑上通过多客户端测试，跨设备连接仍待实测。连接失败时请参阅[开房、加入与故障排查](coop/lan/先读我.txt)。

## 常用操作

| 场景 | 操作 |
| --- | --- |
| 探索 | `WASD` 或方向键移动，按住 `Shift` 加速，`Q` / `E` 转向，靠近地标时 `E` 优先互动。 |
| 作战桌 | `M` 展开或收起，`R` 切换视角，`F` 切换快速移动。 |
| 战斗 | 拖动手牌瞄准，右键取消，空格结束回合，`F8` 切换战斗音效。 |

只想逛地图时，在游戏目录打开 PowerShell，运行 `.\DeckAdventure.exe --demo`。巡景模式下可用 `F1` / `F2` / `F3` 切换章节。

## 构建与测试

本项目是 2026 年《程序设计范式》课程期末作品。游戏规则、探索、战斗求解与回放使用 C++17 实现，可独立于图形客户端运行。

### 规则引擎与求解器

准备 CMake 3.20 及以上版本、支持 C++17 的编译器和 Python 3。在仓库根目录运行以下命令，无需安装 Cocos2d-x。

```sh
cmake -S . -B build/headless -DDECK_BUILD_GAME=OFF -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/headless --config Release
ctest --test-dir build/headless -C Release --output-on-failure
```

`deck_solver` 搜索单场战斗的获胜出牌序列，`deck_act1` 推演整章路线。下面的示例使用相同种子生成并校验各自的回放。

```sh
cd build/headless
./deck_solver solve --seed 42 --out win42.deckreplay
./deck_solver replay win42.deckreplay --trace
./deck_act1 solve 42 town town42.act1 0
./deck_act1 replay town42.act1
```

使用 Visual Studio 多配置生成器时，在 `build/headless/Release` 中运行对应的 `.exe`。

### Windows 图形客户端

安装 Visual Studio 的 C++ 桌面开发工具和 CMake 工具，在仓库根目录用 PowerShell 运行以下命令。构建脚本会使用 x86 MSVC 和 Ninja 编译 Win32 客户端并运行测试。

```powershell
python tools/prepare_sdk.py
.\tools\build_windows.cmd
```

完整运行还需要三章场景资源。请按[三章运行与打包手册](docs/THREE_CHAPTER_RUNTIME.md)配置 `chapter-packages.txt`。联机客户端有单独的[构建与验证步骤](coop/lan/README.md)。

### 开发资料

- [探索规则](docs/exploration.md)和[三章运行手册](docs/THREE_CHAPTER_RUNTIME.md)介绍地图、移动、关卡切换与回归测试。
- [内容扩展与求解器指南](docs/EXTENSION_GUIDE_BACKEND_AND_SOLVER.md)介绍卡牌、敌人、事件和求解器接口。
- [离线中文 Wiki](docs/wiki.html)可下载后用浏览器打开。修改游戏内容后，运行 `cmake --build build/headless --target update_wiki --config Release` 刷新图鉴。
- [第三方依赖与资源](third_party/README.md)列出引擎、素材来源和许可。
