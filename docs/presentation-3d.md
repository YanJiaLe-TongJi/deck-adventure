# 联机卡组构筑冒险的 3D 美术与客户端表现层重构方案

**先打通两条能验收的操作。** 第一条是在训练场打出「施毒」，敌人头顶立即由「攻击 5」变为「防御 4」，紫色毒雾随后抵达。第二条是在章节奖励中选牌，走进真实可达的一条岔路，读档后抵达同一房间。前者验证规则与演出可以不同步，后者验证新地图沿用了原来的冒险进度。两条操作跑通后，团队就可以独立更换模型、制作动作和拼装场景。

工程基线为 **Cocos2d-x 4.0、C++17、Windows x86/MSVC 图形客户端、640×360 逻辑画布**。下文的新增类、JSON、画面参数和性能预算均为实施设计。课程验收覆盖单人冒险与双人局域网战斗，单机章节和双人战斗分别接入已有规则入口。[工程构建](../CMakeLists.txt) · [客户端入口](../view/main.cc) · [项目现有架构设计](<../../联机卡组构筑冒险-技术架构与框架设计.md>)

**本次交付为单人版。** Windows 客户端采用约 51° 的斜俯视镜头和 38° 的垂直视场角。角色默认为小比例，紧凑手牌悬停后展开。四个地区各有战斗、首领和岔路布局。密林采用树冠与林间空地，暗港采用船坞和栈桥，巢穴采用虫卵与甲壳拱门，荣耀采用鎏金雕像与柱廊。商店、宝箱、营火均可点击实体进入交互。模型使用十关节蒙皮和插值动画，场景使用方向光、局部点光和按网格轮廓投向地面的阴影。模型以 Cocos 原生 C3T 打包。当前实现入口见[世界与拾取](../view/presentation3d/world.cc)、[模型与动作注册表](../assets/3d/registry.json)和[地区与房间布局](../assets/3d/stages.json)。下文保留后续双人接入设计。


## 1. 重构影响边界与分层架构

### 1.1 在现有工程的哪个位置接入

| 运行路径 | 已有接口和可观察事实 | 表现层接入点 |
|---|---|---|
| 训练场与课程 Solver | `deck::Apply(State&, Action)` 返回 `StepResult{ok, error, events}`，其中 `events` 是有序字符串。状态含牌实例 ID、能量、毒层和意图数值。`course_solver` 链接 `battle_core` | 在训练场原有提交处保留一次 `Apply`，读取提交前后状态和原始日志。`--training` 和 Solver 回放走同一渲染入口 |
| 单机章节 | `act::Execute(Run&, Input, vector<int>*)` 处理出牌、喝药、回合结束、选路和选项。`Fight::foes` 支持多敌，伤害输出可按槽位累计。`act::IntentText`、`Cost`、`Choices` 等已有答案 | 从 `ChapterScene` 现有 `Do` 和奖励选择入口提取提交适配器，沿用成功后的 `ChapterSave::Record`、回放时免记录与写档失败提示。写档失败保留已提交结果。`Record` 已追加内存日志，重试时刷新已有记录并补办所需进度写入，避免重复追加动作 |
| 双人局域网 | 依项目说明接已有联机框架。工作区能核对到房主串行提交、按座位投影、`Committed/Rejected` 和 `PreviewSeen` 的架构约定。当前检出目录中的 LAN 源码和构建目标仍待联调时对照 | 客户端适配真实房间入口、回包字段和座位 ID，映射到同一种只读更新。白盒阶段用录包或内存会话并行开发，双机实测单列为 Stage 1 出口 |
| 资源与构建 | `DECK_BUILD_GAME=OFF` 时无头库可独立构建。原客户端的 `Paint/Redraw` 会重建部分 2D 节点 | 将新文件置于 `view/presentation3d/`，资源置于 `assets/3d/` 并在图形目标下复制到 `Resources/3d/`。把长期存在的世界、头标、特效节点移到独立根，只在 HUD 子树内重绘手牌或弹窗 |

[训练场 Core](../core/battle.h) · [章节模型](../chapter/model.h) · [章节统一输入](../chapter/advisor.h) · [章节提交与奖励](../view/chapter_scene.cc) · [训练场视图](../view/battle_scene.cc)

### 1.2 依赖方向与数据契约

下图实线表示调用或读取依赖，虚线表示提交后发布的数据。Cocos 类型、模型路径、动画时间和播放回调的所有者都在客户端一侧。

```mermaid
flowchart LR
  subgraph Rules["已有规则与会话"]
    Solver["course_solver / 无头回放"] --> Core["deck::State / Apply"]
    Run["act::Run / Execute"]
    Net["已有 LAN 房主 / 座位会话"] --> RulesHost["房主已有战斗规则入口"]
  end
  subgraph View["客户端"]
    UI["手牌 / 目标 / 路标"] --> Port["IViewSession"]
    Port --> Train["训练适配器"]
    Port --> Chapter["章节适配器"]
    Port --> Multi["联机适配器"]
    Train --> Core
    Chapter --> Run
    Multi --> Net
    Port -.->|只读快照与有序事实| Presenter["BattlePresenter"]
    Presenter --> HUD["HUD / 意图 / 合法输入"]
    Presenter --> Q["VisualCommandQueue"]
    Q --> Actors["Actor3DNode / VFX"]
    Q --> Registry["VisualRegistry"]
    Actors --> Registry
    Chapter -.->|当前可达出口| Fork["ForkPresenter"]
    Fork --> UI
  end
```

会话适配器在一次成功提交后产生一个值对象。快照提供「此刻是什么」，事件提供「刚刚发生过什么」，注册表提供「用什么画」。快照只带本座位可见的手牌、公共角色状态、意图、合法操作和阶段。网络线程把完整更新移交主线程。向渲染器传快照副本或 `shared_ptr<const …>`，禁止保留可变 `Run&` 或指向 `foes` 元素的裸指针。只读更新结构与引擎分开，便于用录制数据测试。

```cpp
// 建议的客户端接口，示意类型均为值类型。Snapshot、Update 不含 cocos2d 类型。
struct CommittedUpdate {
  BattleId battle_id;
  uint64_t revision;
  std::optional<RequestKey> acknowledgment;  // 战斗、座位与请求 ID。系统推进可为空
  std::shared_ptr<const PlayerSnapshot> snapshot;
  std::vector<BattleEvent> events;  // 本次提交中对本座位可见的事实
  std::vector<std::string> log_lines;
};

class IViewSession {
 public:
  virtual ~IViewSession() = default;
  virtual void Submit(const InputRequest& request) = 0;
  virtual void RequestSnapshot(BattleId battle_id) = 0;
  virtual void Drain(SessionObserver& observer) = 0;  // 主线程收提交、拒绝或全量快照
};

class BattlePresenter final : public SessionObserver {
 public:
  void OnCommitted(const CommittedUpdate& update) override;
  void OnRejected(const RejectedInput& error) override;
  void OnSnapshot(const SnapshotUpdate& update) override;
};
```

每个表现事件带 `battle_id、revision、ordinal、kind、source、targets`，有可靠数据时附带 `before/after、amount、cause_id`。若已有类型化 `BattleEvent`，适配字段并保留原始顺序与因果关系。训练场的字符串直接进入日志。本地适配器复制出牌前的牌种、来源、目标，成功后比对公开状态，生成诸如「毒层 0→3」「意图 攻击 5→防御 4」的事实。章节 `enemy_damage[i]` 为该槽本次累计的生命伤害，`-1` 表示未命中，`0` 表示命中但无生命损失。缺少逐击来源时只做一次合计表现，未知来源的变化用目标反馈。不从中文日志反推伤害顺序。重载或加入时收到的全量视图直接建场，无历史攻击演出。[训练场结算](../core/battle.cc) · [章节伤害与变形](../chapter/combat.cc)

**实例与种类分开。** 联机使用房主实体 ID 和牌实例 ID。章节输入用手牌下标，因此拖起时绑定本地版本，松手时同版本、同槽位、同张牌且合法才提交。章节敌人的显示键由战斗代次、槽位、占用代次组成。在分裂替换、物种变化或形态变化时重绑模型/头标并使旧回调失效。追加同种敌人各有独立槽位。新卡、敌人、Buff 或遗物沿各自内容目录注册规则后，只需补视觉绑定。同一份战斗场景代码即可使用。

## 2. 双相机、固定构图与 3D 拾取

### 2.1 渲染次序

两台相机共用整张设计画布和同一个屏幕目标。世界相机先画不透明地形和角色，再画透明特效。场景自带相机绘制 2D HUD，能直接复用现有手牌和输入坐标。

| 相机 | 可见节点与顺序 | 颜色、深度和输入 |
|---|---|---|
| `USER1` 透视，depth = −1 | `world_root` 下的低模场地、角色、贴地环、世界特效 | 用不透明背景色和远端深度开始。实体开深度测试/写入。半透明特效测深度、关深度写入 |
| `DEFAULT` 正交，depth = 0 | `hud_root` 下依次为头标和飘字、手牌/能量、日志、菜单与联机弹窗 | 只清深度，保留世界颜色。常规 UI 采用 2D 绘制顺序。模态弹窗优先捕获输入 |

```cpp
// 在创建 Scene 前设置 Director 的默认投影，再显式添加世界相机。
director->setProjection(cocos2d::Director::Projection::_2D);
auto* scene = cocos2d::Scene::create();
const auto size = director->getWinSize();
auto* world = cocos2d::Camera::createPerspective(
    40.0f, size.width / size.height, 0.2f, 80.0f);
world->setCameraFlag(cocos2d::CameraFlag::USER1);
world->setDepth(-1);
world->setBackgroundBrush(cocos2d::CameraBackgroundBrush::createColorBrush(
    cocos2d::Color4F(0.10f, 0.13f, 0.16f, 1.0f), 1.0f));
scene->addChild(world);

auto* hud = scene->getDefaultCamera();
hud->setDepth(0);
hud->setBackgroundBrush(cocos2d::CameraBackgroundBrush::createDepthBrush(1.0f));
world_root->setCameraMask(static_cast<unsigned short>(cocos2d::CameraFlag::USER1), true);
hud_root->setCameraMask(static_cast<unsigned short>(cocos2d::CameraFlag::DEFAULT), true);
```

上例中的两个根均为 `scene` 的子节点，相机独立挂在 `scene` 下。递归设掩码作用于当前子树，新挂的装备、粒子、路标应由挂载函数再次设置对应掩码。`Camera::setDepth` 是相机之间的顺序，网格遮挡交给深度缓冲，同一 HUD 内的叠放交给节点顺序。将旧 HUD 里的全屏实色背景移到世界相机，否则 3D 场景会被覆盖。[4.0 相机实现](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/2d/CCCamera.cpp#L179-L231) · [场景按相机绘制](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/2d/CCScene.cpp#L149-L204) · [清屏画刷](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/2d/CCCameraBackgroundBrush.cpp#L171-L202)

### 2.2 机位与多分辨率

世界约定 X 向右、Y 向上、地面为 XZ 平面，镜头从 +Z 看向场地。设构图中心为 `C`，初始俯角 35°、垂直视场角 40°、偏航 0°。在 640×360 逻辑坐标中，可先给底部手牌留 112 点、顶部信息栏留 32 点，角色脚底到头标顶端均须落入剩余区域。地面允许延伸到 HUD 后方。

1. 为本场最大编队建立包围体，包含两位玩家、首领侧翼、动作最大位移和头标锚点。取包围球半径 `R`，画幅比 `a=W/H`，水平视场角 `h=2·atan(a·tan(v/2))`。初始距离 `D=1.1·R/sin(min(h,v)/2)`，三角函数使用弧度。设 `eye=C+D·(0,sin(35°),cos(35°))`，调用 `setPosition3D(eye)`、`lookAt(C,{0,1,0})`。
2. 投影实体边界与头标的实际屏幕矩形，沿镜头平面的上/右方向同时调整 `eye` 和 `lookAt`，使队伍投影落在可用区域中央，保留角色真实站位，逐步后退直到左右间距、脚底、头标全通过。只按球估算无法保证角色避开手牌。`near=0.2、far=80` 是米制小场地起点，按最近角色、最远门楼复核裁剪范围。
3. 保留 `640×360 SHOW_ALL`。宽屏或窄窗以实际游戏 viewport 对应的画幅比取景，两侧或上下黑边不参与拾取。窗口大小变化后更新 HUD 安全区、投影与拾取缓存。若改设计画幅，再更新或重建透视投影矩阵。微震默认关闭，启用时仅短暂移动世界镜头，使用同一帧镜头矩阵做投影与拾取。拖牌期间关闭震动。[当前窗口设置](../view/main.cc) · [窗口与黑边回归用例](../tests/window_resize.py)

### 2.3 从指针到实体，从头顶到 UI

统一使用**左下原点的设计坐标**。在当前 Windows 客户端，触摸使用 `Touch::getLocation()`，鼠标悬停使用现有 `getCursorX/Y()`。二者都可走 `unprojectGL`。使用 `Camera::unproject` 时，其输入采用左上原点，故只翻转一次 Y。近、远点的深度分别为 0、1。输入来自原生窗口像素时，先按窗口的实际 viewport 原点和缩放映射到设计坐标。[投影与反投影实现](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/2d/CCCamera.cpp#L234-L315) · [桌面鼠标坐标变换](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/platform/desktop/CCGLViewImpl-desktop.cpp#L657-L695)

```cpp
// gl_point 已通过画布边界、模态 HUD 和输入状态检查。
const auto near_point = camera.unprojectGL({gl_point.x, gl_point.y, 0.0f});
const auto far_point = camera.unprojectGL({gl_point.x, gl_point.y, 1.0f});
const auto segment = far_point - near_point;
const cocos2d::Ray ray(near_point, segment);
float nearest = segment.length();
std::optional<PickId> result;
for (const auto& proxy : eligible_proxies) {
  float distance = 0.0f;
  if (ray.intersects(proxy.world_bounds, &distance) &&
      distance >= 0.0f && distance < nearest) {
    nearest = distance;
    result = proxy.id;
  }
}
```

- **出牌与选路。** 使用稳定的躯干代理盒或路口入口盒，按权威合法目标过滤。`Sprite3D::getAABB()` 已在世界空间。自定义局部盒则变换八个角再求世界盒。悬停只描边，松手按当前版本再校验。群攻高亮全部合法目标，自身/无目标牌走手牌确认。点击路牌文字与地面入口交给同一 `RouteChoice`。桌面只由一种点击事件提交，鼠标移动单独做悬停。道具、刀光、尸体不注册为目标。[射线与 AABB](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/3d/CCRay.cpp#L33-L70) · [Sprite3D 包围盒](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/3d/CCSprite3D.cpp#L789-L819)
- **头标与飘字。** 在模型根下配置稳定头顶偏移，必要时绑定头骨插槽并平滑 Idle 抖动。每帧先更新角色和镜头，再取得世界锚点。对 `VP·(world,1)` 检查 `w>0` 和裁剪范围，随后 `world_camera->projectGL(world_anchor)`，最后 `hud_root->convertToNodeSpace(point)`。数字字号保持固定。头标碰撞时按屏幕 Y 分行，并用短引线指回原目标。飘字在命中时记录世界起点，尸体释放后仍能完成上浮。
- **BillBoard 的使用范围。** 世界中的火焰、箭头或毒云适合用 BillBoard，能随深度被角色遮挡。血量、护盾数、毒层、「攻击 5×2」等意图使用投影后的 2D 图标和文字，能独立排版、接受悬停并避开遮挡。攻击用剑形、防御用盾形、毒用滴形，同时显示数字。选中目标提供名称与完整效果说明。
- **手牌和日志。** 底部按手牌顺序浅扇排布，费用角标始终外露。悬停或键盘选牌后抬高当前卡，显示本回合实际费用、完整效果和能量余额。合法单体目标亮环，落牌前可在已允许预览的状态副本上查询预计结果，联机只使用会话公开的预览。侧边日志默认收起成最近一行，可展开、滚动和查看出牌者。拒绝原因同时出现在当前卡旁，避免在历史日志中寻找。

## 3. 角色骨骼、动作原型与双人站位

### 3.1 用五类动作覆盖卡牌

| `ActionAnimType`（即 `AnimArchetype`） | 玩家或敌人的动作 | 叠加效果与目标 |
|---|---|---|
| `MeleeAttack` | 前踏、斩击、爪击 | 短刀光，命中点在目标躯干。群攻只做一次挥击 |
| `RangedOrMagicAttack` | 举弓、投射、远程法术攻击 | 发射弹体，飞行终点取已提交的目标。权威命中到达表现时间再播落点 |
| `Defend` | 举盾、格挡、缩壳 | 自身或受益者亮起盾环，数值来自护盾事实 |
| `SkillCast` | 施毒、抽牌、辅助施法 | 可选毒雾或手部光点。抽牌反馈落在手牌区 |
| `BuffPower` | 强化、蓄力、变形预备 | 脚下脉冲、状态图标。切换形态时再换目标模型或材质 |

`Idle、Hit、Death、Walk、Victory` 是角色生命周期动作，可独立绑定。每个新角色、普通怪和首领各拥有模型与骨架配置。形态可以复用骨架。卡牌只绑定动作原型与可选 `VfxType`，敌方用 `物种 + 招式 ID` 优先匹配，再用公开意图类别回退。**公布「意图将攻击」只换头标。收到「已执行攻击」才驱动模型。** 章节端直接用 `IntentText(fight, foe)` 填文字。接口若只给文字而缺少可靠的招式 ID，则用通用意图符号配准确文字。不要复制怪物决策代码或把本地化文本当键。[章节敌人定义](../chapter/bestiary.cc) · [章节意图计算](../chapter/combat.cc)

### 3.2 注册表和模型配置样例

下面是一份可解析的示例。帧号是导出时间线从零开始的边界，`impactFrame` 是该时间线的绝对帧号。路径和素材均为拟建资源。`training.card` 的整数 `0/1/2` 对应当前 `deck::CardKind`。只有枚举的旧目录按规则版本校验数值映射，有稳定字符串的目录直接用原 ID。升级牌优先沿用基础牌的动作。每条绑定作为内容文件随角色或卡牌注册，读取时合并检查重复键。

```json
{
  "schemaVersion": 1,
  "legacyCatalogs": { "training.card": "smoke-battle-1" },
  "cards": [
    { "catalog": "training.card", "key": 0, "action": "MeleeAttack", "vfx": "slash" },
    { "catalog": "training.card", "key": 1, "action": "Defend", "vfx": "shield" },
    { "catalog": "training.card", "key": 2, "action": "SkillCast", "vfx": "venom" }
  ],
  "moves": [
    { "actor": "ASSASSIN_RUBY_RAIDER", "move": "KILLSHOT", "action": "RangedOrMagicAttack", "vfx": "bolt" }
  ],
  "statuses": { "poison": { "icon": "3d/ui/poison.png", "showStacks": true } },
  "relics": { "training.vial": { "icon": "3d/ui/vial.png", "pulseOnTrigger": true } },
  "vfx": {
    "slash": { "kind": "arc", "anchor": "targetChest" },
    "shield": { "kind": "ring", "anchor": "beneficiary" },
    "venom": { "kind": "puff", "anchor": "targetChest" },
    "bolt": { "kind": "projectile", "from": "sourceHand", "to": "targetChest" }
  },
  "actors": {
    "training.hero": {
      "model": "3d/actors/warden.c3b",
      "take": "timeline",
      "fps": 30,
      "headOffset": [0.0, 1.95, 0.0],
      "pickHalfExtents": [0.38, 0.8, 0.32],
      "clips": {
        "Idle": [0, 30], "Walk": [30, 54], "Hit": [54, 64],
        "Death": [64, 94], "Victory": [94, 118],
        "MeleeAttack": [118, 136], "Defend": [136, 151],
        "SkillCast": [151, 172], "BuffPower": [172, 196],
        "RangedOrMagicAttack": [196, 217]
      },
      "impactFrame": { "MeleeAttack": 127, "Defend": 142, "SkillCast": 160,
                       "BuffPower": 185, "RangedOrMagicAttack": 204 }
    },
    "ASSASSIN_RUBY_RAIDER": {
      "model": "3d/actors/ruby_raider.c3b",
      "take": "timeline",
      "fps": 30,
      "headOffset": [0.0, 1.65, 0.0],
      "pickHalfExtents": [0.36, 0.72, 0.30],
      "clips": { "Idle": [0, 30], "Hit": [30, 39], "Death": [39, 63],
                 "Walk": [63, 87], "RangedOrMagicAttack": [87, 106] },
      "impactFrame": { "RangedOrMagicAttack": 95 }
    }
  }
}
```

`VisualRegistry::Resolve(source_model, action, vfx)` 返回模型资源、片段、释放/命中标记与特效模板。分离文件的片段可以用 `{file, take}` 替换帧区间，导出时使用同一骨架和绑定姿势。校验 `fps > 0`、`start < end`、素材时长、`start ≤ impactFrame < end`、模型路径大小写与交叉引用。标记在片段中的秒数为 `(impactFrame − startFrame) / fps`。缺少某个动作时依次使用该模型的通用施展姿势、轻微前倾。缺模型用可拾取的占位体，缺 VFX 仍显示目标和数值。记录缺失配置的完整键供 TA 修复。新增 VFX 行为可以在 VFX 工厂注册实现，注册表扩内容时无须改 `BattleScene`。

### 3.3 播放器和打断规则

```cpp
enum class AnimArchetype {
  kMeleeAttack, kRangedOrMagicAttack, kDefend, kSkillCast, kBuffPower
};

class Actor3DNode final : public cocos2d::Node {
 public:
  void PlayAction(const ResolvedAction& action, PlaybackToken token);
  void ReactToHit(const HitCue& hit);
  void PlayDeath(PlaybackToken token);
  void Settle(const ActorSnapshot& actor);  // 跳过或重同步后落到目标姿态
  cocos2d::Vec3 HeadWorldPosition() const;

 private:
  cocos2d::Sprite3D* model_ = nullptr;  // 随本节点的子树存活
  ActorAnimState state_ = ActorAnimState::kIdle;
  uint64_t generation_ = 0;
};

// 共享的是曲线。每个角色、每次播放都有自己的可变 action。
auto* curves = cocos2d::Animation3D::create(clip.file, clip.take);
if (curves != nullptr) {
  auto* action = cocos2d::Animate3D::createWithFrames(
      curves, clip.start_frame, clip.end_frame, clip.fps);
  if (action != nullptr) {
    model_->runAction(action);
    return;
  }
}
PlayFallbackPose();
```

- **平时。** `Actor3DNode` 定位在阵型脚点。子节点负责冲锋/后退偏移，`Sprite3D` 播原地骨骼片段。`Idle` 循环。前摇→释放/命中→收招后返回 Idle。以 `(end−start)/fps` 定时，新旧片段短暂重叠做约 0.1 秒过渡，确认已交接后移除旧循环。跑步、跳过或多次受击后都把位移子节点归零。[Animate3D 切段与混合实现](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/3d/CCAnimate3D.cpp) · [Animation3D 资源接口](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/3d/CCAnimation3D.h#L36-L67)
- **受击。** Idle、走位和收招可被 Hit 短暂打断。已提交动作的释放点由队列持有。施展者同期受击时可以闪白和侧倾，避免打断动作后丢掉已确认的目标特效。连续命中缩短或合并姿态，数值沿用同一批事实。
- **死亡。** 快照确认死亡立即移出合法目标，旧模型临时保留。队列到达致死事实时进入 Death，递增 `generation`，阻止旧动作完成回调重启 Idle。Death 片尾导出两帧一致的倒地姿势，停留期间循环该静止片尾或替换同姿态静态模型。切场、复活或同槽位换形时检查代次并回收旧节点。
- **双人站位。** 以米为单位从 `(x,z)` 排起，单人 `(−2.8,0)`，双人 P1 `(−3.1,+0.9)`、P2 `(−2.4,−1.0)`。敌方占场地右侧两列，前后错位，首领优先居中并按底盘半径为随从预留侧翼。召唤追加时先用空槽，再扩大编队并重算取景。两端固定座位方向，P1 蓝圆环、P2 金菱环，再加 P1/P2 文字。行动者亮起脚环，目标出现同形标记，HUD 显示「P2 打出施毒 → 守卫」。只使用已公开的牌名与行动目标。色弱或关闭粒子时仍能看清归属。

## 4. 从战斗事件到 3D 演出队列

### 4.1 同一笔提交，两个显示时刻

```mermaid
sequenceDiagram
  participant P as 玩家或队友
  participant S as 本地会话或房主
  participant H as 最新快照与 HUD
  participant Q as VisualCommandQueue
  participant A as 角色与特效
  P->>S: 提交牌、来源、目标及观测版本
  alt 合法
    S->>S: 一次性结算规则并提交
    S-->>H: 发给本座位的快照、事件、日志
    H->>H: 同帧更新费用、生命、意图和可操作目标
    H->>Q: 按版本和事件序号编排
    Q->>A: 出牌者起手或冲锋
    Q->>A: 释放及命中标记
    par 同一次命中的不同表现
      A->>A: 刀光或弹体落点、伤害飘字
    and
      A->>A: 目标受击、血条变化残影
    end
    Q->>A: 收招、死亡定格或回到待机
  else 被拒绝
    S-->>H: 拒绝原因及当前可见状态
    H-->>P: 卡牌回位、文字提示、允许重新选定
  end
```

**权威 HUD 立即刷新，命中动画只表现已经发生的变化。** 生命条实心部分、精确生命值、护盾、毒层、能量、手牌、意图和合法目标在接受新快照后的第一帧更新。旧血量可留一条浅色残影，到命中标记再收缩。旧演出完成时不得把实心条或意图写回旧值。队列仍在播放第一张牌时，第二张牌的意图和目标已可正确显示。伤害飘字来自该事件的金额，结束时读取最新快照，避免误把两次伤害合算。

**训练场验收样例。** 以有施毒、能量充足、敌人无毒且持有试剂瓶的状态开始。提交后手牌移出、能量减 1，敌人毒层 0→3，持有者加 1 护盾，意图「攻击 5」→「防御 4」。有因果事件时让试剂瓶随触发闪一下。只有文字日志和状态差值时，原样显示遗物日志并表现已知护盾增量。毒雾入场当下不飘生命伤害，后续真实扣血再飘。此例可以分别验证合计、意图和延时特效的语义。[核心规则](../core/battle.cc)

### 4.2 排队、跳过与联机

1. **接收。** 主线程按战斗标识和权威版本接收。正常提交先去重再发布快照、日志和一次演出。新战斗或读档建立新代次。权威 revision 跳号时挂起后续增量（按座位过滤后，全局事件号允许出现空档），使用会话提供的重同步入口取最新快照及日志尾部，按快照重建。完整快照本身不重播旧特效。
2. **编排。** 一次提交是一组指令。同组按原因组织 `起手 → 释放 → 命中 → 收招`。同一次群攻的不同目标并行，同一目标的独立伤害依已有序号串行。中毒跳伤、反伤、遗物等作为各自的事实处理，无法确定因果时给目标做一次合计反馈。远程的释放标记发弹，落点标记才抖动目标。受击与状态环可并行。回合结束和奖励弹层是演出边界，只接收可用输入阶段对应的命令。
3. **连续出牌。** 单机上一笔结算成功后可立刻接下一笔。联机每座位最多一笔未确认。等待期间只显示选中牌、箭头和「等待房主」。若队友先击倒目标、版本已过期或能量不足，撤销瞄准、卡牌回位并显示具体拒绝原因。章节仅返回 `false` 时给「当前无法打出，请检查费用、目标或回合」，避免猜测原因。等待确认与等待动画使用独立标志。
4. **加速与跳过。** 动画、移动、弹体和标记使用同一表现时钟，按 `上次时间 < 标记 ≤ 本次时间` 只触发一次，零时刻标记在组启动时触发。1×/2× 都不借用规则时钟。积压优先收短收招和重复受击。跳过或切场递增播放代次，销毁弹体、恢复阵型、按最新快照收拢生死与头标，保留日志。回调只持实体键与代次。已提交命令、存档和奖励不会被再次执行。
5. **双机同步。** 房主与客机都消费各自的 `Committed`，按相同公共事件顺序表现。出牌者、目标、结果一致即可，两端播放速度可独立。`(battle_id, revision, ordinal)` 去重，`request_id` 专供匹配应答。重复确认释放对应等待态但不再播特效。只给本地玩家完整手牌，队友 HUD 使用会话公开的资源和动作。若协议有 `EnemyPreview/PreviewSeen`，实际绘出该版本锁定意图一帧后确认，跳过也保留这一帧。章节的 `EndTurn` 遵循已有整体提交语义。掉线按已有房间策略结算或回大厅，恢复能力以现有会话为准。

下面的 Presenter 在主线程处理普通提交。`Classify` 识别当前战斗、重复应答和权威版本缺口。全量视图由 `OnSnapshot` 处理，直接取消旧队列、重建节点并刷新 HUD。

```cpp
void BattlePresenter::OnCommitted(const CommittedUpdate& update) {
  input_.ResolveAcknowledgment(update);  // 按战斗、座位与请求 ID 匹配
  const auto order = revisions_.Classify(update.battle_id, update.revision);
  if (order == UpdateOrder::kOldOrDuplicate) return;
  if (order == UpdateOrder::kNeedsSnapshot) {
    session_.RequestSnapshot(update.battle_id);
    return;
  }
  revisions_.Accept(update.battle_id, update.revision);
  latest_ = update.snapshot;
  hud_.Bind(*latest_);
  targets_.BindLegalTargets(*latest_);
  journal_.Append(update.log_lines);
  queue_.Enqueue(translator_.BuildGroup(update.events, registry_));
}
```

工程上让 `VisualCommandQueue` 只持 `ActorDirectory、VfxPool、VisualClock`。`IViewSession` 只注入输入控制器与 Presenter，会话结果先发布到 HUD，再将表现指令交队列。这样改成瞬播、慢播或更换某个模型，都能用同一个 Solver 录制逐步比对状态。[原联机会话与意图确认设计](<../../联机卡组构筑冒险-技术架构与框架设计.md>)

## 5. 由章节数据生成 3D 岔路口

### 5.1 从地图边到可点击的路

每次进入 `Screen::Map`，唯一的出口清单取自 `act::Reachable(run)`。在普通楼层，它来自当前节点的 `next`。开局返回首行所有存在的列。首领门由规则返回中央列。房间身份保留后端列号，屏幕上「左、中、右」只是展示槽。路牌只显示已知房型，未知房保持「？」直到 `Travel` 解析出实际房间。[地图生成器](../chapter/map.cc) · [可达列与房间进入](../chapter/run.cc)

```cpp
std::vector<RouteChoice> BuildExits(const act::Run& run) {
  std::vector<RouteChoice> exits;
  const int next_row = run.row + 1;
  const int rows = act::Rows(run.region);
  for (const int column : act::Reachable(run)) {
    const auto room = next_row >= rows ? act::Room::Boss
                                       : run.map[next_row][column].room;
    exits.push_back({run.stage, next_row, column, room});
  }
  return exits;
}

// 左路可能对应后端第 4 列。与录制格式一致，提交的总是实际列号。
const act::Input request{act::Input::Route, selected.column};
chapter_session.SubmitIfCurrent(view_revision, request);
```

| 合法出口数量 | 3D 几何与交互 |
|---|---|
| 1 | 在中央放直道或首领门，显示对应路标，收到玩家确认后行走 |
| 2 / 3 | 按列号从左到右拼左右或左中右道路，地面从同一段共用入口向不同端点延伸。各路有独立路标、拾取盒、角色行走路径 |
| 4–7（章节入口可能出现） | 入口广场使用分组展示，每组最多三条实体路。HUD 显示「路线 1–3 / 共 5 条」及前后切换。切换组只重绘路段与标牌。固定排序、每列唯一，当前选项始终显示其完整房型 |
| 0 | 按 `run.screen` 切换当前房间、结算或恢复画面。若确在 Map 且无出口，显示地图数据异常并保留读档/返回入口 |

HUD 右上显示章节、区域、`act::Floor(run)` 与章内进度。章内地图层数取 `Rows(region)`，开局和首领使用各自的标签。普通节点数与总楼层使用不同口径。相邻两条同房型道路可以显示对应列号或方向以便区分。普通战用交叉剑、精英用角盔、首领用门冠、未知用问号，休息/商店/宝藏各用图案和文字。现有战斗内的「地图」按钮改为只读的章节进度与已走房间摘要，保持整章的路线选择都在 3D 场景中完成。

**一次确认只提交一次。** 点击入口或悬浮标签先高亮同一条路并显示房型。确认时复核当前版本和可达列，调用原 `Execute → Travel` 并走成功后的记录流程。接受后取选中道路自己的曲线路标，让角色面向切线播放原地 Walk，父节点沿路移动，最后轻推镜头并淡出。过渡完成只挂载已提交 `run.screen` 对应的房间。跳过转场、双击、窗口失焦再返回或中途读档，都从最新提交恢复。提交失败保持可选并提示。战后选牌同理，先提交 `Input::Option` 并记录，再播放飞入牌组，已有「跳过奖励」也走原选项。[当前选牌及存档实现](../view/chapter_scene.cc) · [统一命令分派](../chapter/advisor.cc)

### 5.2 单人和联机流程

```mermaid
flowchart TD
  Menu["主菜单"] --> Select["3D 选角展示与模式选择"]
  Select --> Start["单人开局 / 章节初始选项"]
  Start --> Fork["3D 岔路口与章节进度"]
  Fork --> Walk["确认后沿所选道路行走并转场"]
  Walk --> Fight["普通或精英 3D 战斗"]
  Walk --> Room["事件 / 休息 / 商店 / 宝藏"]
  Room -->|按实际 screen 返回| Fork
  Room -->|事件触发战斗| Fight
  Walk --> Boss["3D 首领战"]
  Fight -->|胜利奖励| Reward["战后选牌叠加层 / 可跳过"]
  Reward -->|普通战后| Fork
  Boss -->|前两章| Reward
  Reward -->|首领奖励后进入下一章| Start
  Boss -->|需挑战第二首领| Fork
  Boss -->|最终胜利| Result["胜负结算"]
  Boss -->|失败| Result
  Fight -->|失败| Result
  Select --> Lobby["双人局域网大厅 / 两席准备"]
  Lobby --> Coop["双人 3D 战斗"]
  Coop -->|房主确认终局| Result
  Result --> Menu
```

选角页的角色清单与可用模式来自对应会话。当前章节的开始房、奖励、事件选牌、训练事件直接回地图和进阶双首领都依 `run.screen、stage、encounter` 派发。图中展示主要路径。奖励层保留战场背景，确认后用最新场景快照装载下一站。两个玩家同屏合作战斗从 LAN 大厅进入，退出时按房间会话返回大厅或主菜单。

### 5.3 用同一组组件搭出三种场景

建议首批制作地砖、直路、弯路、台阶、断柱、墙段、门框、路牌、火盆和岩石十种组件。每件定义脚底枢轴、网格步长、材质与挂点。布局 JSON 记录摆件及可用插槽。运行时把该场的角色或合法路线绑定到插槽。道路与标牌的朝向、碰撞盒和行走路径共享同一局部变换，避免画面上走左路而模型拐右。

| 场景 | 拼装与灯光 | 读图优先级 |
|---|---|---|
| 普通战 | 石砖长台、断柱只放背面、低饱和青灰环境光配暖色主光 | 角色轮廓及目标脚环完整。前景只放低矮岩石 |
| 岔路口 | 直路接弯路或中央道，末端立不同形状的路牌。火盆标出入口，远处用雾色背景分层 | 悬浮房型名位于各路上方。空槽不放发光路标或拾取盒 |
| 首领战 | 相同台阶和门框叠出后方高台、两侧断柱成对、冷紫远景配琥珀边光 | 放大首领轮廓并留出随从空间，压低背景明度。主要攻击圈不与装饰重色 |

```json
{
  "id": "ruin_fork_3",
  "unit": "m",
  "ambientRgb": [76, 84, 96],
  "keyLight": { "direction": [-0.45, -0.8, -0.35], "rgb": [242, 213, 161] },
  "props": [
    { "mesh": "3d/env/stone_floor.c3b", "xyz": [0, -0.05, 0], "yawDeg": 0 },
    { "mesh": "3d/env/pillar.c3b", "xyz": [-4, 0, -3], "yawDeg": 15 }
  ],
  "routeSlots": [
    { "name": "left", "mesh": "3d/env/road_curve.c3b", "yawDeg": 32,
      "pathLocal": [[0,0,1], [0,0,-0.6], [-0.5,0,-2.8]], "signLocal": [-1.1,0,-2.8] },
    { "name": "center", "mesh": "3d/env/road_straight.c3b", "yawDeg": 0,
      "pathLocal": [[0,0,1], [0,0,-0.6], [0,0,-3.2]], "signLocal": [0.5,0,-3.2] },
    { "name": "right", "mesh": "3d/env/road_curve_right.c3b", "yawDeg": -32,
      "pathLocal": [[0,0,1], [0,0,-0.6], [0.5,0,-2.8]], "signLocal": [1.1,0,-2.8] }
  ]
}
```

## 6. Cocos2d-x 资产制作、导出与运行预算

**先做一份校准资产。** 一个高 1 米的标尺、一名高约 1.8 米的角色、一个不对称肩甲和一段原地挥击，能同时暴露单位、左右手、贴图方向、绑定姿势和命中帧偏差。让程序与 TA 在目标机器打开同一个 `.c3b` 并确认五项结果，再批量导出。

1. **建模与骨架。** Blender 中统一米制、足底中心原点、角色面向基准轴。在绑定前统一网格与骨架的旋转/缩放，避免负缩放。轮廓用大块面和硬边建立，脸、武器尖端、盾牌外缘用明度区分。导出目标约定为 Y 向上、−Z 向前，所有轴和单位转换只做一次，用带前向箭头的校准资产测引擎实际结果。步行动画保留脚步、去根位移。位移由场景槽位控制。[Blender FBX 选项](https://docs.blender.org/manual/en/4.2/addons/import_export/scene_fbx.html)
2. **烘焙与转换。** 每个角色 FBX 一个骨架，清掉控制骨、辅助物、摄像机和额外叶骨，保留已烘焙的变形结果。统一 30 fps，将所选动作烘焙为有名 take 或连续时间线，边界按导出后首帧归零。FBX 附至少一张漫反射贴图，纯色块角色也可用小色板。使用能生成 Cocos 格式的 `fbx-conv -a warden.fbx`，检查 `warden.c3t` 的骨名、材质、时长和路径，运行包使用 `warden.c3b`。静态 OBJ 连同 MTL 和贴图可用于白盒。官方转换工具文档给出单网格顶点数或索引数各最多 32767，超出按材质或空间拆网格。[Cocos2d-x 4.0 转换工具与格式](https://docs.cocos2d-x.org/cocos2d-x/v4/en/3d/tools.html)
3. **制作预算。** 首轮普通角色约 800–2,500 三角面、最多 24 根变形骨。首领约 2,500–5,000 三角面、最多 32 根。每顶点最多四个有效权重，由大到小排序并归一化。角色首选 1 个主材质，色板或 256–512 像素漫反射贴图，环境按套共用图集。4.0 内置带光照蒙皮着色器的每次绘制调色板声明为 60 关节，每关节占 3 个 `vec4`。项目预算需在两台验收机器验证着色器链接、灯光与真实变形。[4.0 蒙皮着色器](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/cocos/renderer/shaders/3D_positionNormalTexture.vert#L145-L159)
4. **材质与资源。** 导出三角化网格、法线、UV 与外置贴图，将 Blender 节点材质烘成基础颜色。场地用 `AmbientLight + DirectionLight`，法线错误或光源与物体的 LightFlag/LightMask 不匹配会造成黑面。地面用烘焙暗角和贴地软影，火把用自发光色块。首轮用同色远景模拟雾。确需深度雾时只给世界材质加雾，保证 HUD 色值。毒雾/护盾控制交叉透明层，深度测试开、写入关，先画不透明、再按远近画透明。重叠严重的罩体换短弧或贴地环。地表贴花微抬，避免闪烁。
5. **导入来源。** Blender 自制角色和首领骨架是可独立完成的路径。环境件可从 Kenney 的免费资产包中挑选，记录包名、来源、随包许可和修改。具备适用 Adobe 账号时可用 Mixamo 为双足人形获取基础动作，再统一重定向、裁剪与烘焙。Adobe FAQ 列有中国国家/地区代码账号的可用性限制。非人形爬行、分裂、倒地优先用 Blender 自制短动作。[Kenney 资源说明](https://kenney.nl/support) · [Adobe Mixamo FAQ](https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html)
6. **打包与性能。** 统一小写 ASCII 相对路径和 `/`，在 `Resources` 下按 `3d/actors、env、fx、ui` 放置，逐个校验材质引用大小写。建场时预热本场模型、曲线和贴图。共用 `Animation3D`，每个实例独立创建 `Sprite3D/Animate3D`。静态地形按材质合批或离线合并，毒云、飘字、地环走对象池。切回大厅释放本场对象与无用缓存，控制 Win32 进程峰值。冻结转换器版本与校准文件，让发布包可以在干净目录加载。[当前 Windows 打包脚本](../tools/package_windows.ps1)

## 7. 三阶段路线与四人并行分工

| 阶段 | 工程与美术交付 | 进入下一阶段前的验收 |
|---|---|---|
| **Stage 1 · 白盒走通** | 引入会话适配、双相机、白盒角色和三类场地占位。先跑训练场头标和选敌，再接章节存档、领奖、岔路、首领与双人房间 | 单机从菜单到奖励、合法岔路与首领能走通，原录制仍可回放。两台机器各持本座位手牌，能分别出牌、看见队友和目标，并收到合法/非法结果。白盒回包夹具通过之后仍须完成真实 LAN 联调 |
| **Stage 2 · 动作与数据绑定** | 一名玩家模型、一只敌人和首领先定标。补两席可辨识角色、五个原型、Idle/Walk/Hit/Death、通用 VFX 和按版本排队。配置覆盖余下内容或显式回退 | 同种卡换角色能复用原型。给新卡、敌人、状态、遗物增加绑定时无需改战斗场景。验收施毒改意图、合计与逐击、死亡打断、群攻与快速连续出牌 |
| **Stage 3 · 正式场景与打磨** | 替换三套模块化环境、首领登场、摄像机微反馈、头标避让和手牌排布。道具和远景按目标机器帧时间取舍 | 两台验收机的发布包加载完整。在最大编队、全屏毒雾和持续出牌情况下，检查中文数值、P1/P2、敌方意图、目标与岔路标牌可读，并记录实际耗时与画面 |

**四人可以从同一份白盒输入并行。** A 负责本地/联机会话适配、快照、队列与回放一致性，先给一份「施毒＋意图变化」更新和一份双机授权回包。B 负责相机、阵型、世界拾取、HUD 投影与手牌输入，消费 A 的数据和 C 的头顶/脚底尺寸。C（TA）负责校准体、角色骨架、五类动作、注册表和 VFX，先交一名角色的一次挥击。D 负责章节/选路展示、场景组件和打包，先用 A 的路线投影交付一次「选牌→选路→入房」。A 与 D 共同接原有记录入口，确保一次输入只落盘一次。联机验收由 A、B 各执一台机器。

| 回归检查 | 操作与判定 |
|---|---|
| 无头与回放 | 在 `DECK_BUILD_GAME=OFF` 的现有构建目录执行 `ctest -C Release --output-on-failure`（多配置时选择实际构建的配置），覆盖 `battle_rules、first_act、solver_replay、python_solver_backend` 等。将同 seed、同动作序列的逐步指纹与原回放对齐。动画正常/加速/跳过三次结果一致。[已有测试入口](../CMakeLists.txt) · [Solver 录制样本](../tests/solver_seed42.deckreplay) |
| 权威 HUD | 施毒后下一帧应显示防御 4、毒层 3、试剂瓶加盾与正确剩余能量。逐个检查同回合的意图变化。队列未清空时再出牌，确认旧命中只改残影。点击无效对象、欠费、无操作权均有可见提示 |
| 拾取与投影 | 640×360、1280×720、4:3、超宽窗及 125%/150% DPI 下，测头顶、脚底、重叠前后目标、投影路牌、黑边和被菜单覆盖的入口。将已知世界点投影后反射线通过该点。首轮容差目标为 1 个逻辑点 |
| 地图与存档 | 取含单出口、双/三岔、首行多出口、同房型两路、未知房、首领门和进阶第二首领的存档。逐项对照显示列集合与 `Reachable`。选牌/跳过、切分组、双击、转场读档后路径和指纹正确 |
| 双人战斗 | 房主与客机显示相同的公共生命、毒、意图及终局。各自手牌对照房主的座位投影。验证同时出牌、旧版本、重复确认、队友击杀已瞄准目标、快慢两种播放速度、缺版本与离房 |
| 画面预算 | 在较慢的验收机、1280×720 发布包上记录双人＋首领／多敌／召唤和特效峰值。以 60 fps、95 分位帧时 ≤16.7 ms 为首轮目标，另记 draw calls、三角面、首次进场耗时、切场峰值内存。超预算先减少透明重叠、合并静态网格、复用粒子，再调整角色网格。实测值填入验收记录 |

答辩演示可以按「P2 出牌与目标圈 → 意图立即更新 → 跳过演出仍与权威状态一致 → 单机奖励与真实岔路 → 复盘到同一房间」的顺序。展示一次改 JSON 后同一张牌换用另一角色的动画，即可同时说明 View 与 Core 的边界、接口多态和美术复用成本。
