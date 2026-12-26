# 三章战场与角色动作

## 预览

直接打开交付目录里的《战场与动作图鉴.html》。点选角色后可以单独播放待机、攻击或受击，选择「双方交手」会先演示选中角色，再演示对方。点下方任意一帧会暂停播放。空格继续，左右方向键逐帧查看。场景和对手可自由组合，实际游戏仍由节点的原有规则决定敌人和奖励。

## 可继续编辑的像素工程

使用 Piskel 的导入功能打开 `editor` 下的任意一个 `.piskel` 文件。每个战场有三层，每个动作有八个独立的帧。背景文件夹 1、2、3 对应河谷镇、雪岭冰关和矮人熔炉地窟。文件名沿用地图数据中的零基节点编号。例如 `1/5.piskel` 是第一章的征粮哨卡与干草车。

动作源文件都在 `editor/motion`。末尾的 `-idle`、`-attack`、`-hurt` 分别是待机、攻击和受击。每格 192 × 192 像素，脚底锚点位于 (96, 160)。动作行的运行时长度分别是 1.20、0.40、0.32 秒。Piskel 的待机预览使用最接近的整数帧率 7 fps。游戏和图鉴按 1.20 秒精确循环。

| 文件前缀 | 角色 | 主要动作 |
| --- | --- | --- |
| traveler | 旅行剑士 | 屈膝蓄力、踏步斩击和收剑 |
| VALLEY_RAIDER | 烬鳞劫掠者 | 刀盾错开，挥刃劈砍 |
| VALLEY_PATROL | 掠夺巡逻兵 | 双手运戟，转身横扫 |
| VALLEY_GUARD | 持盾铁卫 | 压低重心，举盾前撞 |
| VALLEY_SPIDER | 腐沼毒蛛 | 蜷腿、蹬地、扑咬、落地 |
| VALLEY_THROWER | 毒瓶投掷手 | 举瓶、前掷、甩臂收回 |
| VALLEY_HORN | 烬旗号角手 | 旗面摆动，仰身吹号 |
| VALLEY_BARLOK | 灰烬督军·巴洛克 | 抬斧过肩，巨斧纵劈 |
| ICE_WOLF | 霜脊雪狼 | 蓄力扑咬 |
| ICE_OWL | 冰翼枭 | 展翼俯冲 |
| ICE_GOLEM | 裂冰魔像 | 举拳砸地 |
| ICE_LANCER | 雪岭枪卫 | 长枪突刺 |
| ICE_WARDEN | 霜牙门兽 | 俯身冲锋，守卫熔炉大门 |
| FORGE_IMP | 炉渣小鬼 | 抛掷火星 |
| FORGE_BEETLE | 赤铜甲虫 | 挺身冲撞 |
| FORGE_SMITH | 熔铁锻工 | 抡锤重击 |
| FORGE_SENTINEL | 熔炉重卫 | 重装突击 |
| FORGE_DRAGON | 烬冠火龙 | 伸颈吐息 |

## 剑士的朝向

三组动作都以剑士的右前侧视图入画，胸甲朝向镜头，目光和出剑方向朝向画面右侧。`swordsman-face.cjs` 逐格绘制脸和发型，待机、斩击、受击各用一套表情。头部以整像素跟随颈部移动，避免转动时五官错位。`swordsman.cjs` 绘制围巾、正面铠甲、腰带、护膝和靴子。`hero-motion.cjs` 负责各帧动作，使用原 `scene/chapter1/Assets/battle_traveler.png` 的手套、衣袖和部分裤腿像素。原文件只作为细节来源。启动器使用从待机第一帧导出的新剑士图像。改变姿势时保持脚底锚点不动，左侧队员均使用同一份朝右的图集。

## 在源码目录重建

游戏使用 `assets/battle2d/{1,2,3}` 中的 320 × 180 背景和 `assets/battle2d/motion` 下的怪物图集。普通图集为 1536 × 576 像素，三行依次是待机、攻击和受击，帧序从左至右。

剑士的 Piskel 工程有两层。游戏读取 `assets/battle2d/layers/traveler.png`，上半幅为剑士本体，下半幅为飘动的围巾尾部，两部分各占 1536 × 576。所有剑士的围巾尾部先绘制，以免挡住后排队友的脸。图鉴使用 `assets/battle2d/motion/traveler.png` 的合成版，启动器使用 `assets/battle2d/actors/traveler.png` 的待机首帧。运行 CMake 构建后，Windows 资源编译器把 PNG 嵌入两个客户端。编辑工程前请先另存，以下重绘命令会用脚本定义覆盖对应导出物和工程。

在仓库根目录运行。重绘需要 Node.js、pngjs、playwright 和 Edge。编辑器脚本打开 Piskel 后先切断网页网络，再把本地像素写入项目。可设置 PISKEL_EDITOR 和 PISKEL_BROWSER 指向本地编辑器和浏览器。校验需要 Python 和 Pillow。

```powershell
node art/battle2d/piskel.cjs
node art/battle2d/hero-motion.cjs
node art/battle2d/creature-motion.cjs
node art/battle2d/heavy-motion.cjs
node art/battle2d/export-motion.cjs
node art/battle2d/snow-enemies.cjs
node art/battle2d/forge-enemies.cjs
python -B coop/lan/scene/export.py
node art/battle2d/gallery.cjs
```

图鉴直接读取最终 PNG，默认生成到 `out/lan/pixelqa/viewer`。手工调整过图集时，只需重新生成图鉴。原生战斗的动作轨道、独立站位和资源清单位于 `scene/battle2d`。

## 命中与战斗音效

战斗窗口按 F8 切换本机音效。图鉴展示原始动作帧，命中光效、音效和数字由两个 Windows 客户端运行时叠加。

- 单人战斗在出牌成功后触发，联机战斗以房主发回的结算序号为准。队列准入、重复回执、瞄准、撤销和能量不足都不会触发挥剑。
- `scene/battle2d/animation.h` 控制角色帧停顿。普通命中停留 52 毫秒，重击停留 82 毫秒。手牌、目标判定和房主结算时钟继续推进。
- `scene/battle2d/arena.h` 读取实际生命和格挡变化，`impact.h` 绘制刀光、火星、盾片与跳字。多段牌分次命中，最后显示本次出牌对该目标的实际总伤害。蓝色数字为格挡。
- `scene/battle2d/audio/` 包含合成器、WinMM 输出和回放混音器。十二组音色在本机生成，客户端不需要外部音频文件。无输出设备时游戏仍可正常运行。
- 霜牙门兽的 24 帧动作由眼、鼻、口和胸锁四个锚点驱动冰雾与冷光。移动锚点时同步更新 scene/battle2d/warden_frost.h。蓄力后生出冰盾，击穿时碎裂，未击穿时扑向实际攻击目标。图鉴只展示动作。
- 烬冠火龙的战斗图集有 24 帧。若改动龙头或胸甲的位置，请同步更新 `scene/battle2d/dragon_fire.h` 中各帧的眼睛、口腔和胸口锚点。实机按敌人的意图播放吸气、蓄焰、三段吐息和打断效果。图鉴展示源图集中的动作。
- 运行 `--chapter 3 --seed 3 --battle-staging-checks <目录>` 前，建一个空的 `dragon` 子目录可验证三段吐息总共扣除 18 点生命。在同级建 `record` 子目录可逐帧导出 6.5 秒实机画面与音效时间表。在独立的另一轮测试里改建 `interrupt` 子目录，会用两张打击检验 12 点伤害能否使吐息失效。
- 运行 `--chapter 2 --seed 42 --battle-staging-checks <目录>` 前，在独立检查目录里建空的 `frames` 子目录，会按 60 帧每秒导出固定手牌的破盾、双击、防御、格挡和重击演示。建 `poses` 子目录可检查 17 种敌人。建 `boss` 子目录可检查当章首领。三种检查请使用独立目录。
- 使用 `--chapter 2 --seed 3 --boss-preview` 直接挑战霜牙门兽。改用 `--chapter 3 --seed 3 --boss-preview` 可挑战烬冠火龙。预览会自动走到首领节点，交由玩家从第一回合开始操作。
- 自动测试不向扬声器播放。录制时会同步写入 `impact.tsv`。使用 C++17 编译 `scene/battle2d/audio/mix.cc`，再运行 `mix.exe impact.tsv impact.wav 5.68333333`，可用与客户端相同的混音器还原这段 341 帧录制的双声道音轨。
