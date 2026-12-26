# Windows 局域网协作版

[开房与加入](先读我.txt)适用于分发包。2–4 人使用同一份 DeckAdventureLAN.exe。仅限队友互信、允许设备互访的局域网，连接使用明文 IPv4。首次运行不要求管理员权限。没有公共服务器，也不自动设置防火墙。

## 一张牌从拖动到结算

1. 每台电脑运行桌面入口 desktop.py。创建房间时，本机创建 Host，固定拿到 0 号席位。其他电脑创建 Guest，使用地址、端口与房间码加入。discovery.py 的 UDP 查询只返回游戏端口，不携带房间码和座位凭证。可以关闭房间发现或直接粘贴邀请。
2. 房主点开始后，只有房主电脑运行 deck_lan_engine.exe。在同一把房间锁内处理本机与远程操作。Guest 只可提交本人动作。房主独占开局与离线代行权限。座位、序号、动作票据分别用于识别发送者、处理重发与判断过期操作。
3. 进入战斗时，每台电脑启动自己的 deck_lan_battle.exe。native/main.cc 处理输入，battle.py 使用本机管道传递消息。客户端读取自己的可见视图，保留本地原生选牌、瞄准与拖拽。确认出牌时先向房主提交请求。
4. 房主按接收顺序为合法出牌编号。入列后先预留手牌和能量，等轮到这张牌再调用规则引擎。屏幕中央绘制前八张牌，中心横坐标固定为逻辑宽度的一半。每份视图携带队列及最近一条结算结果。
5. 规则侧 coop/rules/session.cc 更新出牌者的手牌和能量，PublishFoes 同步敌人。所有存活玩家结束时，FinishRound 只执行一次。房主按席位生成视图。客户端拿到确认的动作和新状态后再播放移牌、补牌与换轮动画。
6. native/adapt.py 从原版 encounter.h 等头文件生成构建目录内的联机适配代码，直接包含原版 battle_hand.h、battle_cards.h、battle_aim.h、battle_trail.h 和 hand_motion.h。适配点变化会触发构建错误，防止无意套用失效的替换。两种客户端共用原有手牌动画源码。

## 独立的二维战斗场景

单人战役在进入战斗时暂停立体地图的绘制，退出奖励后回到原地。联机玩家继续通过投票选路。两者共用仓库内的 `scene/battle2d/arena.h`，按章节号与节点号读取内嵌像素背景。76 幅背景分属河谷镇 25 处、雪岭冰关 25 处和矮人熔炉地窟 26 处。不同敌人数只改变站位。联机时左上角纵向排列全队状态，本机玩家靠近画面中线，队友在后排压暗。

`scene/battle2d/animation.h` 按命中时间驱动图集。每个角色有三行，每行 8 帧，每格 192×192，脚底锚点为 (96,160)。待机循环 1.20 秒，攻击 0.40 秒，受击 0.32 秒。各席位有独立待机相位。剑士的脸和胸甲朝向镜头，剑指向右侧敌人。围巾尾部单独绘制在全队身后，让后排角色突进时也能看清脸。房主确认攻击效果后，出牌人挥击，目标在第 4 帧前开始后仰。敌方行动沿用上一轮预告的目标，多段伤害分开表现。动画只读规则结果。原图、Piskel 动作工程和重绘脚本见 [像素源文件](../../art/battle2d/)。

## 断线与退出

每个桌面会话定期请求最新版本。队友断开约 15 秒后变成离线，房主可以代行一步。原客户端在短时失联后会尝试恢复，恢复后禁止代行。程序退出会丢失仅存内存中的凭证。房主解散时通知在线队员并停止监听，房主故障不会自动转移给其他人。该版本不做跨局存档。

## 当前工作区的构建

使用 Windows x64、Python 3.13、Pillow、psutil、PyInstaller、MSVC x86、CMake、Ninja、本项目的 Cocos2d-x 4.0 SDK 和原有三章资源。以下命令在仓库根目录执行，使用已配置的 out/battle-ui/build 和 out/coop/static。前者为 Release 的 Win32 游戏构建，后者为使用静态 MSVC 运行库的规则构建。

```powershell
. ./out/battle-ui/env.ps1
cmake --build out/coop/static --target deck_lan_engine
cmake --build out/battle-ui/build --target deck_lan_battle town_walk
python -B coop/lan/scene/export.py
python -B coop/lan/desktop.py
```

校验脚本检查每个节点的图层和所有动作帧。二进制直接内嵌 assets/battle2d 下的图像。打包脚本按白名单收集原生客户端、规则引擎、DLL、原素材和授权说明。通过冻结程序的四窗口测试后才生成交付压缩包。本工作区使用独立的打包环境，避免系统 site-packages 干扰。

```powershell
$env:PYTHONPATH="$PWD;$PWD/out/coop/packaging"
& ./out/lan/isolated/Scripts/python.exe -B coop/lan/package.py
```

## 验证

```powershell
python -B -m unittest coop.lan.test_desktop coop.lan.net.test_transport
python -B coop/lan/acceptance/smoke.py out/coop/static/deck_lan_engine.exe --heartbeat
python -B coop/lan/desktop.py --self-test
ctest --test-dir out/battle-ui/headless --output-on-failure
```

smoke.py 会分别启动 2、3、4 个独立进程，并断言越权请求被拒绝、动作重传不会重复生效、队友断开和恢复、房主退出。传入 --bind 和本机局域网 IPv4 可验证在指定网卡地址上的直连。桌面自测创建四个离屏窗口和四个原生战斗进程，经由游戏实际的拖拽与目标命中逻辑完成投票、八张打击的入列、逐张扣血、两名敌人反击及换轮。冻结后的程序也支持 --self-test。以上均属于本机测试。

跨设备验收时，让房主和队友分别运行同一版本。先用查找房间加入，再开一局、用邀请加入。对照先读我.txt 中的种子 42 案例检查手牌、敌人生命和回合。最后短时中断队友的连接，核对代行、恢复和房主解散。校园网或访客网络可能禁止终端互访。
