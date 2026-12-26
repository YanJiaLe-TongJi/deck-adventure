# 三章实景运行时与回归手册

## 从河谷镇出发

便携版解压后运行 `DeckAdventure.exe`。选择「新的冒险」进入三章战役，选择「章节选择」可以用起始牌组直接进入指定章节。标题页用方向键或 W/S 移动，Enter 或空格确认，也可以用鼠标。探索时连按两次 Esc 放弃本局并返回标题。战斗中的 Esc 仍用于取消瞄准。

选择「局域网联机」会启动 `LAN/DeckAdventureLAN.exe`，退出联机客户端后恢复标题窗口。所有队员应使用同一个发布包。联机教程见 [Windows 局域网协作版](../coop/lan/README.md)。

单独体验无怪巡景时使用 `--demo`。进入两章的 25 号关口后，按 E 或点击屏幕下方的过关提示。第一章沿雪线北关进入雪林，第二章推开封印石扉进入矿廊。使用战役模式时，在打败每章首领并领取奖励后自动前往下一章。

Win32 的 `town_walk` 目标生成八份字节相同的程序。文件名前缀决定默认章节，`--chapter 1`、`--chapter 2`、`--chapter 3` 可以指定起点。

| 启动方式 | 起点与地图 | 特殊路线 |
| --- | --- | --- |
| `DeckAdventure.exe`、`DeckAdventure_三章完整试玩版.exe`、`TownWalk.exe` | 标题菜单 | `--menu` 显式进入标题 |
| `--demo` | 第一章河谷镇 V5，25 点、35 路 | 雪线北关通向第二章 |
| `GlacierWalk.exe` | 第二章雪岭冰关 V5，25 点、42 路 | 四段载人吊桥、两条单向滑索，封印石扉通向第三章 |
| `ForgeWalk.exe` | 第三章矮人熔炉地窟 V7，26 点、44 路 | 两条青蓝传送边、双向动力矿车、单向重力矿车 |
| `BattlePreview.exe` | 河谷镇首场战斗（种子 3） | 直接进入正常战斗，可继续探索 |
| `PotionPreview.exe` | 同一战斗，附带火焰、格挡和迅捷药水 | 仅供本机试玩，常规战役物品不变 |
| `RewardPreview.exe` | 自动打完首场战斗 | 直接体验战利品选牌 |
| `TownWalk.exe --legacy-town` | 传统 `MarketScene`，25 点、36 路 | 保留传统北关战役和原有回归命令 |

在仓库根目录运行以下 PowerShell 命令。

```powershell
$bin = Join-Path $PWD 'out/runtime-review/bin'
& "$bin\DeckAdventure_三章完整试玩版.exe" --seed 3
& "$bin\DeckAdventure_三章完整试玩版.exe" --combat --seed 3
& "$bin\GlacierWalk.exe" --seed 3
& "$bin\ForgeWalk.exe" --seed 3
& "$bin\TownWalk.exe" --legacy-town --seed 3
```

三章各自使用本地图的行动力、灾变和事件。`--combat` 在同一次运行中继承角色、卡组、遗物、药水、金币、随机数状态、战斗与移除次数。首领奖励和回复只结算一次。第三章首领结算后本次试玩结束。巡景允许用 F1、F2、F3 直接从各章起点重新浏览，战役和过场中禁用该功能。

可用 `--assets "D:\路径\验收包"` 指定包根，也可传其 `Assets` 目录。默认搜索程序附近、当前工作目录及相邻的章节包，最后读取启动程序旁的 UTF-8 `chapter-packages.txt`。CMake 依据 `TOWN_SURVEY_ASSETS`、`CANYON_SURVEY_ASSETS`、`FORGE_SURVEY_ASSETS` 生成该文件，一行一个包根。更换机器后重新配置路径。大场景、导航和作战桌模型留在各自的包里，保留第一章共享人物素材以及 `Resources/Assets/traveler_zipline.png`。

## 操作和移动判定

- WASD 或方向键移动，Shift 加速，Q / E 平滑转向。靠近交互点时 E 优先互动。巡景按 F1 / F2 / F3 切章。
- M 打开或关闭作战桌。R 在 70° 俯视和 45° 斜视间切换。按 F 切换快速移动，然后选择合法目标。Tab 查看路标。快速移动沿用合法邻接、封锁、行动力和遭遇检查。
- 雪岭仅可从高处按 E 或点击滑索提示出发，2.65 秒后落地。地窟走入阵台后查看颜色和目标名。单出口按 E 或点击，双出口按 1 / 2 或点击目标按钮。
- 三章常规跟随从南向北，偏航 0°、俯角 24°、距离 33.5 米。只有 25 号祭坛在靠近时把距离平滑拉到 39 米。手动 Q / E 在两侧各可转 30°。滑索拉远 7 米，矿车拉远 4 米。
- 通过 05 或 14 到达 26 号秘锻玄金密库后，按 S 走出亭顶，按住 R 俯瞰脚下的熔池。镜头用 0.72 秒转到 69°，松开回到正面跟随视角。只有密库实景启用这项操作，作战桌的 R 仍切换两档桌面视角。
- 青蓝传送阵仅连接 05 ↔ 26 ↔ 14，05 和 14 之间须经密库。单次特殊移动在巡景消耗 0 AP、战役消耗 1 AP。按住传送键不会连跳。
- 走到站台 4.2 米内，按 E 或点击乘车提示。08 ↔ 19 蒸汽动力矿车全长约 84.59 米，单程 4.39 秒。11 → 22 重力矿车全长约 58.07 米，下坡加速、进站制动，行驶 3.61 秒。上下车分别另计 0.28 秒。22 号终点禁止逆行。作战桌用青铜双轨和下行箭头表示两种矿车。平面图、普通乘坐和桌面快速移动共用方向、站台、封锁和行动力检查。
- 传送出发前预检本地阵台、目标脚点、周围支撑和出口，预热源块、目标块及开放出口。淡出 0.25 秒后在全黑帧复验，成功才提交并重置脚点、镜头、对焦与灯位，再淡入 0.25 秒并显示组色到达环。
- 点击路径与手动步进共用支撑、路障和对角约束。传统河谷镇允许在同一条路上绕开烘焙后被占用的折点，须精确到达原中心且只跨区一次。三章统一客户端先按只读导航表面预演，再对原状态指纹提交一次移动。矿车、滑索与传送边均不生成地面。

三章步速按支撑面上的三维路程计算。常速每秒 6.4 米，传统河谷镇每秒 2.65 米，Shift 加倍。手动步进先采样再提交，遇到超出预算的末步，先按坡度缩短水平投影，再根据实际地面高度收紧步长。路径预检记录沿途的支撑点，避免用两端的直线距离为整段台阶计时。步频使用实走路程，平滑后的精灵高度只参与显示。

## 三章战斗站位

在 `scene/chapter1/Source/runtime/battle_positions.inc` 按章节和地图节点 ID 查找构图。同名 ID 可以跨章复用。河谷镇 25 点、雪岭冰关 25 点、矮人熔炉地窟 26 点，每点依次记录单敌、双敌和三敌阵型，共 228 组。起点、事件等位置也有预留坐标，战役仍按原有规则生成遭遇。

每行依次为镜头偏航角、俯角、距离、角色缩放、注视点及角色脚点。角度用度，位置用 Cocos 世界坐标（米），Y 轴向上。脚点顺序是玩家、敌方第 1 至第 3 槽。根据开战时的敌方槽位数取整组，死亡不重排。新地图没有配置或遭遇超过三敌时沿用地面自动排布。

开战后镜头在 0.36 秒内略微推近。立绘和接触阴影跟随吊桥，血条与点选范围按实际角色位置投影。挡住立绘的随机路障仅在战斗期间隐藏模型。战斗结束后恢复探索镜头，探索坐标、道路通行与存档不变。密库的双敌和三敌阵型同时缩短镜头距离并缩放角色，使双方留在两根柱子之间。

### 复查单个节点和全章

`battle_positions` 对三章逐点检查镜头推进的起始、中间和结束帧，校验左右顺序、手牌区、头顶留白和攻击间距。原生检查用固定阵容逐个渲染单敌首领、双敌卫队及带蜘蛛的三敌阵型，核对导航地面、敌人点击区域和探索坐标。截图中的怪物只用于验收。文件名 `08-2.png` 表示本章第 8 个节点的双敌构图。

```powershell
ctest --test-dir "$win32" -C Release -R '^battle_positions$' --output-on-failure
foreach ($chapter in 1, 2, 3) {
    $dir = Join-Path $win32 "battle-staging/ch$chapter"
    $arguments = "--chapter $chapter --seed 3 --battle-staging-checks `"$dir`""
    $process = Start-Process -FilePath "$win32\TownWalk.exe" -ArgumentList $arguments -WorkingDirectory $win32 -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "第 $chapter 章站位检查失败，详见 $dir" }
    Get-Content -LiteralPath "$dir\verification.txt" -Tail 1
}
```

## 战斗中的牌堆和药水

点击左下角抽牌堆或右下角弃牌堆可查看牌面。悬停放大，超过十张时可用滚轮、左右方向键或翻页按钮。点击“返回战斗”、按 Esc 或点右键关闭。查看时数字键和结束回合快捷键暂停生效。

- `combat_ui::PileSnapshot` 在每次打开抽牌堆时复制 `Fight::draw`，用界面独立的随机数打乱副本，翻页保留次序。游戏的随机数、存档和下一张抽牌都不变。
- 弃牌堆按 `Fight::discard` 的追加顺序排列，最早进入的编号为 1。保留重复牌及升级状态。消耗牌不会出现在弃牌堆。
- 点击右上角药水查看效果和对象。火焰药水可点敌人、用面板箭头或左右方向键切换。爆炸药水作用于全体敌人。其余药水默认给自己。只有点击“确认使用”才生效。按 Esc、右键或“取消”可收起。

### 接入队友目标

在创建 `BattleStage` 后调用 `SetPotionParty`，传入 [PotionParty](../scene/chapter1/Source/runtime/battle_actions.h)。新章节创建战斗界面后可重新绑定。单机留空。

| 回调 | 约定 |
| --- | --- |
| `eligible(potion)` | 提供本瓶药水当前可选队友的稳定 ID 和显示名。仅增益类药水查询。打开菜单时列出，确认时按 ID 再校验。 |
| `use_on_ally(run, use)` | 接收药水槽位、药水种类、回合及所选队友。由多人模块负责扣瓶、效果和状态同步。成功返回 true，失败保留原状态并返回 false。 |

确认前若回合、药水种类或队友资格已变，会丢弃请求。队友请求失败不改投自己。当前只提供选择和派发接口，联机同步仍由后续模块实现。

`battle_hand_motion` 覆盖展示顺序、失效目标和重复确认。`battle_ui_native` 通过 GLFW 输入复验牌堆、快捷键隔离、药水确认与取消，并模拟队友请求被拒绝的场景。

## 过场与资源寿命

北关读取 `Assets/anim/transition_anchors.json`，从当前脚点接入门槛和雪林的三维折线，按累计距离采样 3.6 秒。封印门读取 `Assets/anim/transition_doors.json`，使用铰链局部 OBJ。4.2 秒过场内两扇门用 2.8 秒转至 ±78°，超过 62° 后才可穿越。

过场期间后台线程只解析下一章的地形数据。全屏遮罩遮住切换帧后，主线程释放旧场景、清理纹理与路径缓存、加载新世界、显示章节标题。切章测试会检查旧场景寿命、末帧遮罩、脚点误差和加载耗时。外部验收包保持只读。

## 规则和存档

- 读档结果为 `kMissing`、`kCorruptOrIncompatible` 或 `kOk`。主档无法读取、已损坏、版本不符或仅有手动备份时，均须确认覆盖。候选档在同一目录落盘并回读，通过后再执行替换。成功建立新局后才清理上一局的 checkpoint。
- `CAMPAIGN 2` 至 `5` 保留各自的字段顺序和旧图回退。河谷镇 V5、雪岭、地窟与巡景用 `CAMPAIGN 6` 显式保存种子、起始区域、进阶、地图 ID、模式、角色、内容修订、规则键和初始指纹。读档逐动作核验，已移除 2,600 步恢复截断。
- 河谷镇 V5 采用 `chapter-one-v5.json` 的实测位置和地图针，删除 `sTop` 与 `high_chapel` 之间的旧路。原镇与 V5 文件均提供 10 组封锁区，第二章提供 16 组。
- 封锁区内部只沿实体道路检查连通性。第三章对每个抽签组合执行正反向搜索，抵达首领后不再向外扩展，保证首领前每个开放点都能往返，且 25、26 同时可达。V6 保留 267 个合法组合。旧地窟回放按旧地图和旧规则键恢复。
- 回归锁定第一章 `53fa8d7f2d6a08f5`、旧版第一章 `b580beb387e7443c`、河谷镇 `aa085bf9a221d903`、雪岭 `c342c0f246eb6bd6` 及旧街区 `329f7d5d2840f203`。

## 渲染与资产交接

`scene/chapter1/Assets` 中的 10 份运行时着色器由 CMake 生成头文件。改动源文件会触发重新配置。使用 `embedded_shader_sources` 校验逐字节一致性。外部包里的历史 GLSL 副本不参与这条编译链。

河谷镇 V5 使用 `chunks/chunks.json`，雪岭和地窟使用 `chunks/chunks_manifest.json`。三章共用 `Assets/nav/`、24 盏近场灯光、六帧火焰与 `Assets/anim/kinetic_props.json`，各有 8、20、12 件动态物件。河谷镇提供流动水面和暮色流萤，雪岭提供雪粒和风痕，地窟提供熔岩反光、蒸汽和火星。

传统河谷镇从 `Assets/nodes/town/stage.json` 的 `light` 读取 AO。请保留以下约定。

| 字段 | 单位及约束 |
| --- | --- |
| `floor_ao_bounds` | 四个有限数，依次为西边、南边、宽、高，单位米，以纹理边界为准，宽高须为正 |
| `floor_ao_rows` | `south_to_north` 或 `north_to_south` |
| `floor_ao_channels.gb` | 支持 `receiver metres = uint16_be * 64/65535 - 16`。R 为环境可见度，G/B 分别存储接收面高度高、低字节。单通道包配合导航高度场使用 |

采样超界时回到中性可见度。根据当前表面距支撑面的高度差和法线衰减 AO。若 RGB 烘焙与导航的范围、宽高和行序可逐格对齐，会在上传前按当前导航校正可行走位置的 GB 高度编码。原始 R、无效码和非行走面保持不动，源文件只读。旧版 38 米局部图只有在清单、网格、高度、通行掩码、补图和范围匹配时才会使用内嵌全镇补图。未知旧包在原有局部范围内采样。两份兼容补图放在 `scene/chapter1/Assets/town/receiver_ao*.{json,png}`。维护时用 Blender 后台执行 `scene/chapter1/Source/layout/bake_town_receiver.py`，在 `--` 后传只读旧包的 Assets 路径。它直接写仓库内的 `receiver_ao.png` 和同名清单，当前包已带全图范围时无需运行。

三章使用实际网格投影范围生成正交阴影。地窟按材质语义区分赤岩、金属、熔岩面、炉体、火焰卡片和阵台。岩石和熔岩保留几何。地窟远景使用洞壁幕布，缺少专用图时生成分层洞壁。24 盏局部光按距离维护，切换保留滞回和渐变。

### 第三章熔炉

地窟专属逻辑由 `ChapterProfile::Forge()` 和 `u_chapterTheme > 2.5` 控制。世界坐标以米为单位，Y 轴向上。中央池位于 26 号密库下方，XZ 约为 (0, −6.9)，底光沿 17、24、25 号节点下方的深槽延伸。改动河床、炉口、烟囱或阵台时，联查以下字段。

| 来源 | 运行时处理 |
| --- | --- |
| OBJ 的材质名与 `map_Kd` 文件名 | 支持 `ch3_` 前缀和导出后缀。熔池、倾泻口、细流和渣壳进入材质 17，分别按 `molten_lava`、`lava_chute`、`thin_tap`、`slag_crust` 选择采样。保留熔池平铺 UV 和倾泻口沿落差方向的 V。 |
| `flame_card` 与 `fire_strip.png` | 材质 12，每张牌铺满 0 到 1 的 UV，横向等宽六帧，每秒 9 帧。同一火盆的交叉牌共享动画相位。优先读取章节贴图，兼容包内和共享的 `Assets/fire_strip.png`。程序目录下的 `Resources/Assets` 随构建携带图集。 |
| `nav/lights.json` | `cocos` 是 Y 朝上的三维坐标。`mine_lamp`、`brazier`、`hearth` 提供局部光晕锚点。反射光与连续底光叠加时降低权重。`portal` 由开放线路和组色单独驱动。 |
| `chunks_manifest.json` 的阵台及实际封锁边 | 保留至少一个出口的阵台播放双环和上升光点。全部出口封锁后停止发光，压暗镶嵌，留下暗烟。阵台状态与当前是否能操作独立，在远处也可辨认。 |
| `forge_atmosphere.h` 的烟口偏移 | 相对 08、09、15、20、26 的锚点布置，烟雾和发光粒子分别批绘。开启深度测试，禁写深度，Alpha 混合使用 ZERO / ONE。 |

旧导出缺少熔池时，兼容逻辑仅复用两处已知旧池底的平面。已有新熔岩面时优先保留美术几何。缺少熔岩贴图时在内存中生成平铺裂纹。缺失个别火焰牌时，仅在未匹配的火盆或炉口补火。新版灯位标记在火苗高度的 48% 处，引擎从灯位向下查找最近的炭床，用高度差推算火片尺寸和底边。全部回退仅作用于渲染，不写烘焙文件。

地窟 V7 的作战桌沿用 v6 清单格式。客户端按 `map.raster_size` 把 `minecart_lines[].rail_points_px` 转成桌面坐标，选中高亮和快速移动的棋子共用这条轨迹。羊皮纸已有轨道和方向标记。旧清单没有可用轨迹时，客户端仍绘制立体双轨与枕木。

### 雪岭吊桥与地窟机械件

雪岭 V5 的四段悬索桥以 `pendulum` 导出。`bridge_span` 使用 `start_cocos`、`end_cocos`、`half_width_m` 和 `edge_id`。支持 `pivot_cocos`、`axis_cocos` 和 `period_seconds` 别名。旧摆件缺少跨度时沿用刚体摆动。桥面升沉振幅取可选 `amplitude_m` 的 55%，周期取滚转周期的 72%。

角色进入跨度、到中线的水平距离不超过半宽加 0.5 米时，载荷在 0.35 秒内升至满值。满载时风摆角放大 45%，叠加随脚步变化的轻微摆动，跨中下沉 8.5 厘米。桥头按实际木板斜接边固定。脚底和接触阴影使用变形后的木板高度，导航与规则仍使用原始烘焙数据。

地窟在启动时读取可选的 `Assets/anim/kinetic_props.json`。旧包缺少该文件时跳过机械层。清单的 `props` 每项指定唯一 `id`、节点键 `node`、与分块清单一致的 `chunk`、相对 Assets 的 `mesh`、枢轴 `pivot` 和 `motion`。动态 OBJ 的顶点使用相对枢轴的局部坐标，`pivot` 和 `strike_spark_cocos` 使用 Cocos 世界坐标。每个 OBJ 配套同名 MTL，贴图仍在 `Assets/textures`。静态分块需剔除已经拆分的可动网格，防止残影。所有部件共用冬景着色器的地窟材质、近场灯光、AO、金属高光和线性深度。刚体变换的旋转部分同时作用于法线。分块按每帧变换后的包围盒裁剪机械件，保留原图论驻留统计。

| 运动 | 参数与时序 |
| --- | --- |
| `rotate` | `axis` 为转轴，`speed_deg_per_sec` 带方向，`phase_deg` 为初始角度。 |
| `crank_translate` | 与驱动轮共享转速和初相，沿 `axis` 和 `axis2` 的圆周平动，半径为 `radius_m`。 |
| `hammer_strike` | `period_sec` 以秒为单位，`phase` 以周期为单位。沿 `axis` 抬起 `amplitude_m` 米。周期的 56% 蓄力、12% 保压、10% 加速下落、7% 回弹、15% 压砧。越过 78% 时在 `strike_spark_cocos` 发射 32 粒火花并闪光 0.18 秒。 |
| `pendulum` | 绕悬点和指定轴正弦摆动，`amplitude_deg` 指定幅度，`period_sec` 指定周期，`phase` 以弧度为单位。 |
| `bob_rotate` | Y 轴正弦升降叠加自转。升降用 `amplitude_m`、`period_sec` 和弧度 `phase`，自转用 `speed_deg_per_sec` 和 `phase_deg`。 |

### 景深与分块

三个实景使用角色胸口在相机前向上的深度平滑对焦，传送切镜时重置。后处理按双轴纹素与有效区域采样，分离近远景，限制亮部跨深度扩散。遮挡描边使用 GREATER、关闭深度写入，混色时保持 Alpha 的线性深度。每个未完成的描边提交独立持有变换、纹理、帧和待恢复的状态。

`ChunkStreamer` 的图论统计保持原有语义。渲染器另外按实际几何重排空间批次，以分块及批次世界包围盒、扩张视锥、过渡钉住和 0.20 秒退出滞回决定提交。五个分块的几何预先上传，主要节省每帧提交和绘制工作，显存不随离开分块立即回收。查看日志时分别读取 `chunks` 和 `drawn_chunks`，以及 `triangles` 和 `drawn_triangles`。帧间隔含刷新节奏影响，不能用作纯 GPU 耗时。

## 复验

先在各自的 MSVC 环境中生成 Release 构建。Headless 使用 x64，Win32 的 Cocos2d-x 4.0 依赖使用 x86。将三个 `*_SURVEY_ASSETS` 指向对应包的 Assets，以注册导出物与实机测试。完整验收还需要 Python 和 NumPy。以下命令适用于已分别配置的两个构建树。

```powershell
$env:PYTHONIOENCODING = 'utf-8'
$headless = Join-Path $env:TEMP 'deck-northgate-headless'
$win32 = Join-Path $env:TEMP 'deck-a1-win32'
cmake --build "$headless" --config Release --target update_wiki
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
foreach ($build in @($headless, $win32)) {
    cmake --build "$build" --config Release
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    ctest --test-dir "$build" -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
```

- `unified_native_demo` 在指定地标放置巡景角色，再通过交互输入实测两道关口、矿车乘降与桌面快速移动，高清截图和日志写入 `out/runtime-review/screens/unified-demo/`。`unified_native_campaign` 使用种子 3 从首章连续战斗到第三章首领，逐动作比对规则指纹。`unified_native_shortcuts` 执行 F2 → F3 → F1 并检查起点、镜头与 GL 状态。
- `kinetic_props` 和 `kinetic_props_canyon_manifest` 校验兼容性、四段桥的受力与木板接触。`canyon_native_kinetics` 通过 D 键走到 15 → 11 桥中段，在相同机位和步态下比较相反摆动相位的颜色与深度。`canyon_native_streaming` 另查断冰木石桥（`ice_bridge`）三个视角的饱和深度像素。
- `minecart_traversal` 和 `minecart_forge_manifest` 覆盖轨线弧长、上下车、行驶方向、制动及真实清单。V7 逐段核对轨道并采样车身朝向，动力线俯仰角绝对值不超过 20°，重力线在 −26° 至 0° 之间。
- `campaign_save_integrity`、`campaign_v6_write`、`campaign_v6_restore`、`mesh_batch_integrity`、`campaign_advisor_reachability` 和 `forge_exhaustive_blockades` 覆盖坏档、长局、跨进程恢复、网格长度、空路径和封锁组合。
- `town_survey_navigation` 检查 36 路双向所有脚点。三章 `*_traversal_preflight` 使用真实烘焙数据校验站台、道路与移动事务。
- `forge_native_scenic`、`forge_native_combat`、`forge_native_autodetect`、`forge_native_campaign` 覆盖 E、数字键、点击、单出口、封锁、作战桌及开局至首领结算。
- `forge_atmosphere_contracts` 检查 200 个种子的阵台、旧熔池回退与火片相位。`forge_native_materials` 用浮点 FBO 实测亮芯、暗壳、流动、反光、封锁和六帧取样。`forge_native_atmosphere` 在 14 个机位固定世界、相机和不透明火焰，单独开关并推进半透明特效，逐像素比较线性深度。
- `*_native_streaming` 在节点的三个视角和道路、机关途中，对照全量绘制和裁剪绘制的 RGBA 字节。使用不同清屏颜色检查裸露背景。每轮结果和截图在构建树的 `*-native-*` 目录，实测范围以 `verification.txt` 为准。
- `lens_native_depth_and_bokeh` 测量圆形散景、亮暗分层与描边，`world_pass_native_lifetime` 检查延迟绘制、重复入队、Alpha、状态恢复和缩放。雪岭原生测试覆盖实际英雄的可见与遮挡两种情况。

`surface_speed_3d` 覆盖 10、30、60、144 Hz，正反坡、平地及 Shift。原生 `--kinetic-checks` 实际推进 06 → 02 楼梯并记录速度。带机械清单的包另拍 09、10、11、22 号在 0 和 0.8 秒的帧。保持其他物体、光照与环境粒子静止，验证运动物体的 RGB 与前景深度改变。固定锤头姿态，单独开关冲击特效，验证闪光与火花均改变 RGB 且不改写 Alpha。

第三章巡景可独立导出审图对和连续帧。`--atmosphere-checks` 输出 42 张 1920 × 1080 PNG。每对截图相隔 0.72 秒，文件名末尾的 `left`、`right` 对应另外两档转向。密库的 `overlook` 与 `overlook-b` 由实际步行和 R 键触发，另查深处的熔池亮像素与全量绘制一致性。`--capture-walk` 以每秒 30 帧输出 900 张 1280 × 720 PNG。第 23 秒按 E 从 05 传到 26，第 24.5 秒按 S 走向岛边，第 25.3 秒按住 R 俯瞰熔池，第 28.8 秒松开。

```powershell
& "$win32\ForgeWalk.exe" --seed 3 --kinetic-checks "$win32\forge-native-kinetics"
& "$win32\ForgeWalk.exe" --seed 3 --atmosphere-checks "$win32\forge-native-atmosphere"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$win32\ForgeWalk.exe" --seed 3 --capture-walk "$env:TEMP\forge-reel"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
```

## 制作 Windows 便携包

先构建 Win32 的 `town_walk` 目标与[独立联机版](../coop/lan/README.md)。打包脚本需要三章已烘焙的资源、Win32 运行库和完整联机目录。`--chapters` 的三个参数分别指向含 `Assets` 的章节目录，`--dll-dir` 指向运行库目录。已按工作区默认位置布置时可省略。

```powershell
python -X utf8 tools/release_windows/package.py --exe out/battle-ui/build/DeckAdventure.exe --output out/DeckAdventure-Windows.zip
```

脚本按清单选择地图、作战桌、动作、特效和许可证。`chapter-packages.txt` 中的相对路径以程序所在目录为准。验收时把完整 ZIP 解压到另一目录，从不同工作目录运行以下命令。`--menu-checks` 会遍历菜单、进入战役、检查两次 Esc 返回标题，并输出截图与 `verification.txt`。在检查目录预先创建空文件 `chapter2` 或 `chapter3` 可切换入口，创建 `lan` 可通过菜单运行联机版自检。

```powershell
& "$package/DeckAdventure.exe" --seed 3 --menu-checks "$checks/menu"
& "$package/DeckAdventure.exe" --demo --combat --seed 3 --journey-checks "$checks/campaign"
& "$package/LAN/DeckAdventureLAN.exe" --self-test
```
