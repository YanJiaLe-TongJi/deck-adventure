# 铁甲战士 · 三章登塔

铁甲从密林或暗港出发，第 17 层击败首领后进入巢穴，第 33 层进入荣耀，第 48 层决战。同一副牌贯穿整局。可以全程自己玩，也可以观看 Solver 从相同开局算出的胜线。

## 游戏档案

[打开离线游戏 Wiki](docs/wiki.html)。可按分类、稀有度或地区查找条目，也可用搜索框输入牌名、效果、招式或敌人标识。条目之间可以直接跳转。机制手册列出回合结算、问号房生成、战后奖励和跨章规则。便携包内的同一份档案位于 `docs/wiki.html`。

### 更新档案

在配置好 Python 3 的 CMake 构建目录中运行 `cmake --build 构建目录 --target update_wiki --config Release`，将新生成的单文件 HTML 更新到 `docs/wiki.html` 后随游戏改动一同提交。常规构建会在构建目录生成最新的 `wiki.html`，打包取用这一份。测试 `wiki_is_current` 会检查仓库内的 HTML 与构建产物是否一致。

卡牌、敌人、编队、事件选项、遗物和药水由 `tools/wiki_catalog.cc` 直接读取游戏规则库。连续事件页根据实际可跳转的分支展开。修改结算或抽取规则时也要核对 `tools/wiki/rules.json` 中的中文解释；页面样式和交互在 `tools/wiki/` 内维护。

## 开始游戏

![登塔之旅的实际主菜单](docs/title-menu.png)

解压整个 Windows 便携包，双击 `deck_game.exe`。源码工作区里的本版入口是 `dist/campaign/windows/deck_game.exe`。主菜单默认是密林、种子 42。窗口可拖拽调整大小或最大化。切换房间、行囊或训练场时，像素石门合拢再打开；出牌和切换目标可连续操作。

1. 点「开始新冒险」并领取赠礼。在地图上点亮起的下一层节点，战斗中先点敌人，再点手牌。空格结束回合。
2. 胜利后查看三张候选牌的稀有度，取一张或跳过。按 `D` 可看牌组，按 `I` 可看当前目标或地图首领的机制。在商店用「下一页」查看遗物、药水和删牌服务。
3. 前两章首领掉落三张金色候选牌。选牌或跳过后进入下一章，回复全部生命，携带原有牌组、金币、遗物与药水。
4. 菜单里的「胜线回放」可以先看完整一局。`P` 暂停，空格单步推进。自己玩时，按一次 `H` 会执行一步建议。

每个有效操作都会自动保存。关闭再开，点主菜单中标有楼层的「继续冒险」即可。三章版的存档是 `%LOCALAPPDATA%/DeckAdventure/campaign-v2.save`。旧版第一章的进度可用原来的程序继续。

## 验收

| 看什么 | 怎么操作 | 可见结果 |
|---|---|---|
| 第一次选牌 | 在密林 42 手动打赢第一场普通战 | 三张候选均为普通或罕见，行囊会记住实际拿走的牌 |
| 商店 | 走进商人节点，翻看三页货物，购买一项 | 一张职业牌标为半价，购买后金币扣减、货位售出。删牌基础价从 75 金起，下次 100 金 |
| 跨章 | 在菜单播放密林 42 的胜线 | 经过第 17、33 层首领和两次跨章赠礼，第 48 层显示「三章通关」 |
| 存档 | 在巢穴或荣耀的一场战斗中关窗重开 | 回到原房间，保留手牌、敌方生命、金币和当前回合 |
| 六组整局复验 | 双击 `verify_chapter.cmd` | 每个开局先现场求解，再启动独立进程逐步回放。六局覆盖十二种首领，最后输出 PASS |

三章版按原作单人进阶 0 设计。地图使用本项目的种子生成，素材为占位像素画，职业卡池和遗物池经过精选。详细规则、资料来源和还原程度见[三章机制说明](docs/campaign.md)。

## 构建与测试

Windows 客户端使用 C++17 和 Cocos2d-x。运行 `tools/build_windows.cmd SDK目录 构建目录` 构建客户端并运行测试，随后用 `tools/package_windows.ps1 -BuildDir 构建目录 -SdkDir SDK目录` 打包。依赖获取方式见[依赖说明](third_party/README.md)。

纯规则与 Solver 可独立构建。三章命令行沿用 `deck_act1` 名称。主菜单的「单场训练」仍可用于课程演示。[单场战斗说明](docs/training.md)

```shell
cmake -S . -B build/headless -DDECK_BUILD_GAME=OFF
cmake --build build/headless --config Release
ctest --test-dir build/headless -C Release --output-on-failure
```

```powershell
.\deck_act1.exe solve 42 grove grove-42.campaign
.\deck_act1.exe replay grove-42.campaign
```
