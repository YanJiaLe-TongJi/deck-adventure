# HD-2D 第一阶段 · 定调与渲染接入

连续场地的制作顺序、路基接缝、材质尺度和实机验收见[第一章场地建模交接](chapter1-modeling-handoff.md)。

## 第一章地点取景册

双击取景册中的地图编号，可以并排查看总览原图裁片和对应的 1672 × 941 像素近景。每处的裁框使用 1536 × 1024 原图的左上角坐标，右边界和下边界为开区间。生成输入取自无标记原图，编号保存在单独的定位图里。画面参考初代实机中清晰的中景地面、立牌轮廓和局部暖光。[取景册](../art/hd2d/ch1_nodes/index.html) · [裁框与逐点生图提示](../art/hd2d/ch1_nodes/nodes.json) · [Square Enix 的 HD-2D 画面](https://www.jp.square-enix.com/octopathtraveler/about/)

前 21 处对应当前章节的节点键。22 至 25 为上城断钟楼、高架拱桥、雪融瀑口和雪线北关的扩展概念。取景册默认打开 06 征粮哨卡，可以沿相邻地标按钮进入 08 双塔南门，再进入 16 劫余集市。

正式单人冒险使用同一套 21 处取景。总览选点预览本地近景，确认相邻地标时由章节的移动指令结算一步。处理完节点后，点近景里的路口可直接移动。M 切换队伍近景与总览。场景把运行时的封路状态、警戒和追击路径投到相应取景上，旧版河谷存档继续使用其自带的地形布局。

运行时原画按最近邻采样至 640 × 360。每个地点的材质遮罩分别记录流水、瀑布和发光区。火舌以 12 帧节拍偏移，水面与窗灯使用独立的时间函数。修改取景的水域多边形或灯火位置后，运行 `python tools/build_landmark_masks.py` 重新烘焙遮罩。[路口与战斗落脚点](../assets/hd2d/locations/landmarks.json) · [水域与灯火取样区](../assets/hd2d/locations/fx_zones.json)

第一章以雪山下的沦陷小镇为舞台。沙盘从断翼风车、麦田与木桥开始，经铁匠铺和石桥爬升到镇中心广场，红旗城门连接雪山方向。战场取自同一座广场，左侧两人的法杖和剑盾各占一条轮廓线，右侧用灰烬督军的宽肩与小哥布林的矮小身形读出敌方编队。

| 验收图 | 原图尺寸 | 看图时核对 |
|---|---:|---|
| [第一章沙盘](../art/hd2d/HD2D_Ch1_DioramaMap.png) | 1536 × 1024 | 河谷、桥与台地的层次，铁匠铺和城门的火光，中央路网的焦内像素 |
| [第一章广场战斗](../art/hd2d/HD2D_Ch1_BattleScene.png) | 1672 × 941 | 左二右二的独立剪影、脚底投影、喷泉前的交战空间与画面上下端的虚化 |

构图按 25 个无标号目的地的规模委托。当前检出的章节配置为 **21 个地标、29 条无向边、10 点初始行动力**。运行时直接遍历配置，主机关路结果按边索引传入。GPU 回归另用一张 25 节点的图逐点检验拾取。正式冒险的实际地标数以章节数据为准。[第一章配置](../assets/maps/chapter1_map.json)

## 运行技术预览

项目使用 **Cocos2d-x 4.0、C++17、Windows x86/MSVC 和 OpenGL**。在仓库根目录运行以下命令，首个参数填写本机 4.0 SDK 路径。已有 SDK 放在 `third_party/cocos2d-x` 时可省略构建参数。

```powershell
.\tools\build_windows.cmd C:\dev\cocos2d-x-4.0 .\build\windows
.\build\windows\deck_game.exe --hd2d-preview
ctest --test-dir .\build\windows -R hd2d_framebuffer -V
```

预览使用四面带镂空的双色帧军旗作调试纸片，可看清遮挡、像素边缘和贴地阴影。点击右方军旗选敌，空格依次播放五种动作。`1`、`2` 切换英雄人数，`T` 依次进入黄昏、戒严、追击并返回正常。戒严触发一次文字提示和项目已有警报音。常规游戏仍从原菜单进入，正式像素角色、建筑、地图美术和最终龙吼音效留待定调验收后接入。[预览场景](../view/hd2d/preview.cc)

帧缓冲测试把一张开孔红片放在绿片前面，并让绿片最后提交。孔内读到 RGB(42, 216, 75)，实心处读到 RGB(200, 49, 43)。转入戒严后孔内变为 RGB(41, 94, 32)，独立 HUD 色块两次均为 RGB(35, 170, 248)。另用满屏单像素黑白条纹测焦带，红通道相邻像素的亮度差在中心为 222，在上下边缘均为 0。测试还覆盖单体闪白、窗口黑边、已配置的道路、种子断路与 25 个节点的投影拾取。[回归源码](../tests/hd2d_frame_test.cc)

## 分层与时序

```mermaid
flowchart TD
    Host["单机控制器 / LAN 已提交的主机状态"] --> Snap["只读 BattleSnapshot / MapSnapshot"]
    Host --> Events["已排序 BattleEvent / MapEvent"]
    Snap --> Scene["HD2DSceneBase"]
    Events --> Scene
    Scene --> World["USER1 透视 · 战斗 35° / 沙盘 45°"]
    World --> Solid["地形、道路、裁切纸片 · 深度测试 + 写入"]
    Solid --> Soft["阴影、光晕、残影、粒子 · 深度测试"]
    Soft --> RT["RenderTexture · RGBA8888 + D24S8"]
    RT --> Post["移轴焦带 → 三段色调 → 柔暗角"]
    Post --> Default["DEFAULT 正交 · 铺满逻辑画布"]
    Snap --> Hud["手牌、能量、日志、行动力、血条与当下意图"]
    World -->|"projectGL 头顶坐标"| Hud
    Default --> Screen["最终画面"]
    Hud --> Screen
    Input["HUD 放行的触点"] -->|"unprojectGL 近远点"| Pick["Ray × 世界 AABB"]
    Pick -->|"稳定 ID"| Host
```

| 通道 | 渲染状态与实现 |
|---|---|
| 世界 | 相机沿 +Z 看向焦点，Y 向上。垂直视野为 36°，相机位置决定 30°–45° 的俯角。USER1 深度为 −1，DEFAULT 为 0。当前项目使用 640 × 360 逻辑画布和 SHOW_ALL。 |
| 实心轮廓 | 地表开启 REPEAT 和 NEAREST，独立帧条开启 CLAMP 和 NEAREST。`WorldSprite` 以 `FLAGS_RENDER_AS_3D` 提交，纸片标记为不透明 3D 命令，global Z 为 0。该队列启用深度测试和写入。片元先执行 `if (texColor.a < 0.5) discard;`，存活像素输出 alpha 1。`u_flashColor.a` 表示闪白强度，每个实体独享 ProgramState。 |
| 半透明层 | 椭圆脚影由径向贴图压扁并转到地面切平面，沿法线抬高 0.012 世界单位。光晕使用 `BlendFunc::ADDITIVE`，雪和余烬使用 `ParticleSystemQuad`。这些命令进入从远到近的透明 3D 队列，读取已有深度，关闭深度写入。 |
| 世界捕获 | 在引擎正在遍历 USER1 时执行 `beginWithClear(..., 1.f)`，保留该相机的矩阵。绑定、清屏和解绑由引擎排入 global Z=0，中间用独立的 `GroupCommand` 包住世界绘制，让 3D 队列的排序限于已绑定的目标内。颜色、深度和视口在结束时恢复。 |
| 后处理 | 中央约 41% 屏高保持一个最近邻采样，上下边缘用 `smoothstep` 逐渐混入归一化九点核。720 像素捕获高度的最大偏移为 4.5 texel。四角单独渐暗。窗口、DPI 或长宽比变化时，按相机有效视口调整捕获尺寸，取实际分配纹理的 texel 大小。保留引擎对 OpenGL 目标纹理的 Y 翻转。 |
| 高清界面 | DEFAULT 先画全屏输出，再画 HUD。血条取经待机、倾角和冲刺变换后的头顶世界坐标，并在每次正交绘制前调用 `projectGL`。状态更新读取当前快照，攻击、盾牌和法术意图图标随快照立即刷新，伤害演出可随后播放。字体复用项目现有双倍分辨率栅格化。 |

上述排序和透视投影均对应 4.0 标签的实现。[引擎队列](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/renderer/CCRenderer.cpp) · [RenderTexture 实现](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/2d/CCRenderTexture.cpp) · [Camera 实现](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/2d/CCCamera.cpp)

## 工程入口

| 模块 | 完整源文件 |
|---|---|
| 双相机、屏幕拾取、HUD 与只读绑定 | [HD2DSceneBase 头文件](../view/hd2d/hd2d_scene_base.h) · [实现](../view/hd2d/hd2d_scene_base.cc) · [快照与事件](../view/hd2d/presentation_data.h) · [已有训练后端适配](../view/hd2d/presentation_data.cc) |
| 像素纸片与独立材质 | [PixelStandeeNode 头文件](../view/hd2d/pixel_standee_node.h) · [实现](../view/hd2d/pixel_standee_node.cc) · [队列与采样器](../view/hd2d/render_support.cc) · [纸片顶点着色器](../assets/hd2d/shaders/hd2d_standee.vert) · [纸片片元着色器](../assets/hd2d/shaders/hd2d_standee.frag) |
| 地形、路面、光晕与粒子 | [舞台接口](../view/hd2d/terrain_stage.h) · [程序化网格与氛围实现](../view/hd2d/terrain_stage.cc) |
| 世界捕获与滤镜 | [HD2DPostProcessPass 头文件](../view/hd2d/hd2d_post_process_pass.h) · [实现](../view/hd2d/hd2d_post_process_pass.cc) · [全屏顶点着色器](../assets/hd2d/shaders/hd2d_postprocess.vert) · [全屏片元着色器](../assets/hd2d/shaders/hd2d_postprocess.frag) |
| 构建与验收 | [CMake 目标 deck_hd2d](../CMakeLists.txt) · [真实帧缓冲回归](../tests/hd2d_frame_test.cc) |

### 地形、建筑与交互

1. 按章加载独立的枯草、泥路、石砖、水流、积雪与黑曜石瓦片。`AddTerrain({xz, bottom_y, near_y, far_y}, tile)` 生成带侧壁的台地。前后顶高相等生成方块，两端高度相异生成斜坡。河道可下沉一层，石桥和城墙顶面另加平台。桥坡转折处在现有美术路径上留折点。
2. 调用 `BuildMap(config, node_art, block_art, road_tile, width)`。`node_art` 按节点 key 或内容返回建筑、美术地标或底标。`block_art` 按边的 `roadblock_prop_id` 返回木拒马或石堆。路面沿 `config.Road(from, to)` 的弯点生成连续三角条带，UV 沿道路实长重复。无玩法 ID 的民居、树木和火盆用 `AddWorldNode` 挂载。
3. `Plant` 采样 XZ 处最高的已登记台地，按该面的高度与法线落脚。在沿用已烘焙场景坐标且该处未登记台地时，它使用配置的脚底高度。多层重叠且指定走桥下时，直接用 `SetGround(foot, normal)` 指定承托面。
4. 每次权威快照更新后调用 `SetMapSnapshot(ReadMap(engine))`，每条边的路障可见性来自同索引的 `blocked`。房主控制器把已取出的事件传给 `ConsumeMapEvents(events)`。点击用 `Pick(touch->getLocation(), PickKind::kMapNode)` 或 `kActor`，在近、远裁剪面间的候选 AABB 中选最近命中，返回的 ID 交给控制器判定合法行动。AABB 覆盖整张纸片，镂空也可点中该实体。
5. 战斗用稳定实体 ID 注册 `AddPiece`，`BattleSlot(true, slot, count)` 提供单人及双人左阵位置，敌人使用右阵位置。较宽的古龙可给单独的右侧脚点或稍拉远相机，脚底阴影随宽度缩放。保留两人近远错位和近景敌人的轮廓空间。

台地和路面都提供表面法线。`SetStageLight(sky, sun)` 分别控制环境光和斜射主光。对焦带内的主火盆调用 `MakeBrazierGlow(radial, position, diameter, true)`，会增加一盏照亮地形的暖色点光。远处窗户使用默认的加色贴片。纸片用 `SetAmbient` 给整张原画染色，保留像素画师画出的面部明暗。

下例是已有训练场的一次只读提交。控制器在 Cocos 主线程交付同一步的前后快照、已接受的动作和执行结果。训练 Core 目前返回有序中文日志，适配器从已提交动作与状态提取动作类型、命中和意图。章节与 LAN 控制器可直接构造同一 `BattleSnapshot` 和 `BattleEvent`。

```cpp
void PresentTrainingStep(arena::hd2d::HD2DSceneBase& scene,
                         const deck::State& before, const deck::Action& action,
                         const deck::StepResult& accepted, const deck::State& after) {
  if (!accepted.ok) return;
  scene.SetBattleSnapshot(arena::hd2d::ReadBattle(after));
  scene.QueueBattle(arena::hd2d::ReadBattleEvent(before, action, accepted, after));
}
```

两台客户端按主机提交顺序消费事件，同一提交只投递一次。断线恢复时用最新全量快照重建场景。手牌和能量字段填写当前座位可见的数据。此处的 C++ 接口和预览覆盖双英雄编队，网络传输与双机端到端验证属于会话层。

### 五套动作与三段超时

| 动作原型 | 卡牌或事件映射 | 动效 |
|---|---|---|
| Strike | 普通斩击、啄击 | 朝目标短前冲后归位 |
| Rush | 突刺、重击 | 长前冲，留一张短暂透明残影 |
| Guard | 格挡、架盾 | 冷蓝护罩在角色前方展开 |
| Cast | 毒、火、冰等施法 | 施法光环扩大，可叠加命中反馈 |
| Rally | 强化、战吼、蓄力 | 纸片略微腾起，暖色光环扩散 |

命中闪白、水平震动与上述动作独立，可叠加。待机帧在同一纹理内每 0.24 秒换一格，每个角色保留各自的 `u_ambientTint` 和 `u_flashColor`。

章节控制器可把已有 `CardAction(id).action` 交给 `MotionFromActionTag`。斩击、格挡、强化标签分别进入 Strike、Guard、Rally，既有法术和技能标签进入 Cast，需要长前冲的动作可传 Rush。群攻用同一个 `BattleEvent`，把其余命中实体的 ID 放入 `other_impacts`，来源只做一次动作。[项目卡牌视觉注册表](../assets/3d/registry.json) · [标签适配](../view/hd2d/presentation_data.cc)

| 权威状态 | 画面与 HUD | 一次性事件 |
|---|---|---|
| 尚有行动力或恰好用完第 10 步 | 冷灰蓝天光、HUD 显示实际 AP | 无 |
| 第 11 步，Tier 1 | 过渡至压抑黄昏，显示黄昏警戒 | 读取现有档位事件 |
| 第 12 步，Tier 2 | 渐变至暗红戒严，保留火光和高清 HUD | `BossRoarCutsceneEvent` 触发首领动作与 `on_boss_roar` 回调 |
| 第 13 步，Tier 3 | 沿用暗红色调，HUD 显示追击 | 控制器处理已有截击和入战事件 |

## 像素资产统一制作规格

**源图密度定为 32 个源像素／世界单位。** 下表的尺寸均为单帧原画布，朝向以相机在 +Z 侧为准。场景气氛来自环境染色与光晕，原画使用中性底色，石砖、甲片、衣褶都在同一像素尺度上交代明暗。

| 类别 | 单帧画布 | 世界尺寸（宽 × 高或地面宽 × 深） | 交付要求 |
|---|---|---|---|
| 枯草、泥路、石砖、水流、积雪、黑曜石 | 32 × 32 px | 1 × 1 | 独立可双向平铺的 POT 纹理，四边接缝在 3 × 3 预览中核对。跨两格的大纹样可用 64 × 64，平铺周期设 2 单位 |
| 冒险者、普通人形敌人 | 48 × 64 px | 1.5 × 2 | 2–4 帧待机，剑盾与法杖各自完整收进画布 |
| 哥布林等小怪 | 32 × 48 px | 1 × 1.5 | 2–4 帧，武器尖端与耳朵至少保留一簇可辨像素 |
| 灰烬督军 | 96 × 128 px | 3 × 4 | 2–4 帧，红披风、肩甲与熔刃构成三个大色块 |
| 第三章熔岩古龙 | 256 × 192 px | 8 × 6 | 2–4 帧，预留翼尖、尾端与角的安全边，双翼间的负空间保留透明 |
| 民居、铁匠铺 | 96 × 96 或 128 × 128 px | 3 × 3 或 4 × 4 | 固定正面或三分之二立面，窗灯分离 |
| 风车、教堂、双塔城门 | 160 × 192 或 192 × 160 px | 5 × 6 或 6 × 5 | 单帧主立面，断翼、窗孔和穿门洞留透明。旗帜可独立成件 |
| 树木、木拒马、坍塌石堆 | 树 64 × 96、路障 64 × 32 px | 树 2 × 3、路障 2 × 1 | 树根或路障承重点对齐底部，路障按边 ID 单独开关 |

**抠图与导入。** 母版优先直接交透明 RGBA PNG。需要纯色抠图时，背景统一为 sRGB `#FF00FF`，边缘与内部孔洞使用完全相同的纯色，前景调色板保留该色给色键。导出时将所有精确键色像素置为 alpha 0，主体像素置为 alpha 255，再逐像素清除杂边。在黑、白和冷蓝底上各检查一次翅膀、刀锋、窗口。软阴影、火光、烟雾单独交付。

**帧条与锚点。** 帧条左到右排列，每格尺寸相同，导出关闭裁剪与旋转。左右和上方至少留 2 px 透明余量，双脚或建筑承重点对齐画布下沿的中心基准线。整条的宽度等于单帧宽度乘帧数。只在导出预览大图时作整数倍最近邻放大，游戏始终读取原始分辨率。建筑暖窗可在窗心挂径向贴片。火盆与飘雪发射器分别放在近、中、远景所需的世界 Z 位置。

| 章节 | 地表与立牌 | 环境、暖光与粒子 |
|---|---|---|
| 一 · 沦陷小镇 | 枯麦、泥路、冷石广场，断翼风车、教堂、双塔城门 | 灰蓝暮色，零散炉窗与余烬 |
| 二 · 雪山哨站 | 积雪台阶、结冰石墙，城堡立面与铁火盆 | 冷蓝风雪，隘口分层降雪，少量橙红火光 |
| 三 · 山腹龙巢 | 黑曜石台地、熔岩河床，矮人古堡、巨型古龙 | 冷黑底色，炽橙熔岩表面与加色光晕，向上漂移的火星 |

<details>
<summary>两张概念图的生成提示词原文</summary>

本轮使用内置 imagegen。该接口未返回可核验的模型版本标识。图一的重绘输入为用户提供的第一章 3D 地图，图二独立生成。

**HD2D_Ch1_DioramaMap**

```text
Use case: stylized-concept. Repaint the supplied Chapter I map as a landscape HD-2D pixel-art game diorama for art-direction review. Preserve the visual geography of this reference: snowy mountain ridge at the rear, chilly river carving a diagonal gorge with two bridges, perched ruined church and square, central roads and occupied double-tower red-banner gate, lower-left broken-sail windmill and lower-right yellow wheat fields. Camera looks down at 45 degrees, full large three-tier miniature stage, dark steel blue void at edges. Replace the realistic models with visibly FLAT upright hand-pixelled sprite cutouts on simple chunky 3D stone terraces and slopes, nearest-neighbor repeat tiles for mud road, stubble, brick and water. Authentic Octopath Traveler HD-2D, deliberately visible square pixel clusters and stepped building silhouettes, directional tiny pixel shading. Burned roofs, smithy forge, shattered dwellings, wooden chevaux-de-frise closing a couple of paths. A winding non-grid network of paths connects 25 unlabelled diegetic destinations in the town/farms (crossroads, tiny courts or landmarks), loosely spaced into five areas of five. Readable negative space between districts. Beautiful war-darkened cold grey-blue dusk, sparse fiery amber brazier/window light pooling on wet cobbles; a sharply focused mid band, unmistakable optical tilt shift at very top and bottom. A still from a playable game. No labels, numbers, circular map icons, HUD, type, border, inset, watermark, characters posing for camera, smooth sculpted buildings or painterly brushstrokes. Wide landscape.
```

**HD2D_Ch1_BattleScene**

```text
Use case: stylized-concept. Wide landscape 16:9 art-director keyframe for an Octopath Traveler-style HD-2D turn-based game, inside the occupied snowy valley town's brick plaza at cold blue dusk. FIXED 34-degree elevated perspective from the front, looking down onto the ground; clear broad horizontal battle lane. Flat upright 2D pixel sprites, artisanal chunky square pixel clusters, stepped silhouettes, limited palette sprite shading, crisp pixels with no smooth anatomy, on a genuine simple 3D cobblestone floor with sharp pixel tiles. Four combatants total, all full body and grounded with distinct dark elliptical contact shadows. On the left a sword-and-shield adventurer in worn blue cloak in the forward lane and an ember-staff spellcaster in a plum hood behind and above them, both facing RIGHT. On the right a massive ash-black armored Ash Warlord facing LEFT, a tattered red war mantle, chunky iron pauldrons and a broad ember-split blade; one small green goblin infantry sprite with a short spear next to him at a separate depth, unobstructed. The ash warlord is about twice hero height. Stagger lanes so all four silhouettes and weapons read, breathing room through the center. Midground broken stone fountain with dry/mossy shallow basin, recessed flames in iron braziers, warmer side light and puddle reflections, damaged stone church and occupied red-banner gate silhouettes, dreamy cool-blue distance. Distinct miniature tilt-shift near bottom and far top, razor-sharp actor focus band, organic amber glows and a few embers. Compose as an iconic single gameplay frame, rich blocky pixel art akin to a highly crafted 16-bit sprite on a tilting 3D stage. No text, UI, cards, names, health bars, logos, photographer frames, extra people, fully 3D characters, drawn smooth linework, painted illustration or plastic miniatures.
```

</details>
