# 第一、二章 3D 地图技术规范与资产管线说明

本文档详细记录已落地的**第一章（河谷镇）**与**第二章（大冰峡要塞）**的地图拓扑、空间坐标协议、分块流式加载、导航与光照烘焙格式、3D 作战桌规范，并为后续**第三章地图制作**与小组成员接入事件/敌人提供精确依据。

---

## 一、两章地图核心参数总览

| 指标 | 第一章：河谷镇 · 雪线北关 | 第二章：凛冬雪岭 · 大冰峡要塞 |
| --- | --- | --- |
| **地图配置 JSON** | `assets/maps/chapter1_town.json`（`FirstChapterMap()`） | `assets/maps/chapter2_canyon.json`（`SecondChapterMap()`） |
| **节点总数** | 25 个地点（编号 01–25） | 25 个地点（编号 01–25） |
| **道路拓扑** | 36 条双向街道（三线环城，自由分叉汇合） | **40 条双向道路 + 2 条高→低单向滑索**（狭长 S 型双线冰峡） |
| **初始行动点（AP）** | 10（超时触发 Tier 1 警戒 / Tier 2 封锁 / Tier 3 追击） | 10（同三阶超时警戒与追击规则） |
| **灾变封锁机制** | 每局随机封锁 6–8 节点（常为 7 节点），200 种子 0 死锁 | 每局随机封锁 6–8 节点（200 种子有向图验证：6/7/8 分布 30/168/2，0 死锁） |
| **海拔落差（Blender Z）** | `0 m ～ 9 m` | **`0 m ～ 32 m`**（左低冰河 0–13 m vs 右高绝壁 9–31 m） |
| **3D 网格组织方式** | 单整章合模 `stage.mesh` + 25 处节点顶点组 | **5 个空间流式分块 OBJ**（`Chunk_01..05`）+ 独立远景山幕 `Backdrop_Cards`（168 面） |
| **总三角面数** | 整章优化像素风合模 | **`<= 500,000` 三角面**（每块 78k–117k，共面重叠 `0`） |
| **连续导航网格** | `walk.bin / height.bin / region.bin` | `1361 × 1234`、`step = 0.09 m`、`~400,359` 可走格、全图相邻最大高差 `<= 0.32 m` |
| **物理暖光与阴影** | `floor_ao.png` + 动态热源 + 太阳深度阴影 | `1024 × 1024` `floor_ao.png` + **159 盏物理暖光**（实时绑定最近 24 盏 `u_fireA..X`） |
| **3D 作战桌主题** | `theme: "warm_town"`（暖木桌、烛灯、羽毛笔、烧穿羊皮纸/洪水/坍塌模型） | `theme: "alpine_winter"`（寒霜铁箍松木桌、双防风灯、128 飘雪 + 24 狂风粒子 + 冰蓝寒雾） |
| **运行时默认模式** | 完整肉鸽战役（含战斗与封锁） | 默认自由巡景无怪模式（便于验收；加 `--combat` 启用完整肉鸽战斗与封锁） |

---

## 二、第一章地图说明：河谷镇 · 雪线北关

- **配置文件**：[assets/maps/chapter1_town.json](assets/maps/chapter1_town.json)
- **内容绑定**：[chapter/town.cc](chapter/town.cc)（25 区生态分配：`Sanctuary` 圣所 / `Workshop` 工坊 / `Supply` 补给 / `Defense` 防线 / `Trial` 试炼）

### 空间结构与路线特点
- **起点**：`01 start`（镇外三岔口），由此展开三条主轴：
  1. **西线（河岸线）**：经农仓、伐木场、渡口码头、水闸、断桥与水车坊向北蜿蜒；
  2. **中线（主城轴）**：经征粮哨卡、南城门、民居区、集市广场、铁匠铺与军械库直插北关；
  3. **东线（山坡线）**：经残破小教堂、果园小径、东门、岗哨、高地钟楼与高架桥绕行高地。
- **终点**：`25 northgate`（雪线北关城门，击败灰烬督军·巴洛克后通往第二章雪岭冰峡）。
- **已接入玩法**：
  - 全部 25 区均按生态自动生成驻军、事件、补给与精英强点；
  - 玩家持有遗物「斥候望远镜（`Relic::ScoutGlass`）」可在地图上揭示已侦察地区的敌群与奖励情报；
  - 战斗在探索俯视角下就地推镜开打（注：部分街区的敌人实地站位坐标后续可继续微调，见 `tools/generate_town_staging.py`）。

---

## 三、第二章地图说明：凛冬雪岭 · 大冰峡要塞

- **配置文件**：[assets/maps/chapter2_canyon.json](assets/maps/chapter2_canyon.json)
- **Blender 工程与脚本**：位于验收交付目录 `第二章雪岭冰关合模验收版/Source/layout/`（含 `chapter-two.json`、`optimize_ch2.py`、`export_ch2_chunks.py`、`bake_ch2_nav.py`）
- **概念图与 25 节点图鉴**：[art/hd2d/HD2D_Ch2_DioramaMap.png](art/hd2d/HD2D_Ch2_DioramaMap.png) · [art/hd2d/ch2_nodes/overview_nodes.png](art/hd2d/ch2_nodes/overview_nodes.png)

### 空间拓扑与双线架构（5 个流式分块）

| 分块（Chunk） | 归属节点（编号 · `key` · 名称 · 海拔 Z） | 地形与战术定位 |
| --- | --- | --- |
| **Chunk 01** `chunk_01_valley.obj` | `01 start` 雪线谷口哨碑 (`0.0m`) · `02 ice_floes` 冻河碎冰滩 (`0.5m`) · `04 boulder_bank` 冰碛巨石岸 (`1.5m`) · `05 frozen_falls` 冻结冰瀑湾 (`2.5m`) · `08 ice_bridge` 低桥冰河关 (`2.2m`) · `09 chain_gate` 铁链栈道关 (`4.5m`) · `10 crevasse_flats` 裂隙冰原 (`5.0m`) | **A 线低谷河岸段**：海拔最低、道路宽阔、经 `08` 低桥衔接右岸绝壁，在 `09` 承接下段单向滑索 |
| **Chunk 02** `chunk_02_lowercliff.obj` | `03 cliff_stairs` 绝壁攀登石梯 (`9.0m`) · `06 lower_trestle` 下层悬崖木栈 (`14.5m`) · `07 wind_tower` 风啸瞭望哨 (`15.5m`) · `12 cliff_rope_bridge` 绝壁索桥台 (`15.0m`) | **B 线绝壁爬升段**：快速拔高至 15 m 悬崖木栈与风哨防线，视野险峻 |
| **Chunk 03** `chunk_03_midchasm.obj` | `11 rock_gallery` 崖壁凿岩窄廊 (`21.0m`) · `13 shipwreck_cave` 古沉船冰窟 (`7.0m`) · `14 gorge_pass` 峡谷隘口 (`8.5m`) · `15 canyon_bridge` 铁链大索桥 (`17.5m`) | **中段深渊交汇区**：长跨度悬空铁链索桥 `15` 横跨东西两岸；`11` 为下段滑索发射台 |
| **Chunk 04** `chunk_04_icedamwall.obj` | `16 upper_trestle` 第二高崖栈道 (`26.5m`) · `17 cliff_camp` 魔军崖顶营寨 (`27.5m`) · `18 ice_dam` 冰坝水门关 (`13.0m`) · `20 fortress_wall` 冰峡要塞城墙 (`24.0m`) | **高危防线与水门枢纽**：`16` 为上段滑索发射台、`18` 为着陆点兼宽阔石阶水门关、`20` 扼守通往山顶的城墙咽喉 |
| **Chunk 05** `chunk_05_summit.obj` | `19 east_iron_gate` 东侧穹顶侧堡 (`29.5m`, `hard`) · `21 chasm_viaduct` 深渊高架石桥 (`26.5m`) · `22 west_shrine` 西崖旧祭坛 (`25.0m`) · `23 demon_keep` 魔军中枢主堡 (`30.5m`, `elite`) · `24 summit_arcade` 北侧尖顶侧堡 (`30.8m`, `normal`) · `25 summit_cavern` 山体巨洞封印门 (`32.0m`, `boss`) | **山顶三联穿堡终局区**：三条攻顶路线必须分别穿过并排相连的**北侧堡 `24`（普通）/ 中央双铁闸主堡 `23`（精英）/ 南侧穹顶堡 `19`（高难）**穿堡拱洞，最终汇入山体巨洞封印门 `25` |

### 两条单向滑索物理坐标契约（必须保持 3D 缆绳与运行时完全一致）

| 滑索 ID | 拓扑边 | Blender 高端发射点 `(x, y, z)` | Cocos 高端 `(x, y, z)` | Blender 低端落点 `(x, y, z)` | Cocos 低端 `(x, y, z)` | 净落差 |
| --- | --- | --- | --- | --- | --- | --- |
| `zipline_lower` | `11 rock_gallery ──▶ 09 chain_gate` | `(29.25, -4.85, 22.82)` | `(29.25, 22.82, 4.85)` | `(-26.75, -21.15, 5.16)` | `(-26.75, 5.16, 21.15)` | `17.66 m` |
| `zipline_upper` | `16 upper_trestle ──▶ 18 ice_dam` | `(23.90, 19.35, 28.32)` | `(23.90, 28.32, -19.35)` | `(-23.45, 18.65, 13.66)` | `(-23.45, 13.66, -18.65)` | `14.66 m` |

---

## 四、引擎核心资产与二进制接口规范

### 1. 坐标系换算（Blender ↔ Cocos2d-x）
- Blender 采用 Z-up 右手系 `(X_east, Y_north, Z_up)`；
- Cocos2d-x 3D 采用 Y-up 右手系 `(X_east, Y_up, Z_south)`：
  ```text
  Cocos(x, y, z)   = ( Blender.x,  Blender.z, -Blender.y )
  Blender(x, y, z) = ( Cocos.x,   -Cocos.z,    Cocos.y   )
  ```
- 所有导出的分块 OBJ 顶点均已处于世界空间（加载时使用单位矩阵 `Mat4::IDENTITY`），贴图采样强制 `NEAREST`（像素风锐利边缘）。

### 2. 连续导航与光照烘焙协议（`Assets/nav/`）
- **`walk.bin` / `height.bin` / `region.bin`**：统一采用 20 字节小端文件头 `struct Header { int32 w, h; float west, south, step; }`（Python `struct.pack('<2i3f', ...)`）：
  - `walk.bin`：`w * h` 字节 `uint8`（`1` 可走，`0` 阻挡），网格按 `row 0 = south` 排列，索引公式 `ix = round((bx - west) / step)`、`iy = round((by - south) / step)`；
  - `height.bin`：`w * h` 个 `float32 LE`（Blender Z / Cocos Y 地面精确高度），运行时采用**安全双线性插值**（仅对高差 `<= 0.48 m` 的相邻可走格加权）保证楼梯丝滑升降；
  - `region.bin`：`w * h` 字节 `uint8`（`1..25` 对应 1-based 节点编号，用于无感跨区结算 AP 与触发遭遇）；
- **`floor_ao.png`**：`1024 × 1024` 烘焙环境光遮蔽贴图（PNG 第 0 行为北端），覆盖区间与 `walk.bin` 矩形完全一致；
- **`lights.json`**：场景全部物理暖光源列表，渲染器每帧按距角色距离动态选取最近的 **24 盏**传入 Shader uniform `u_fireA..u_fireX`。

### 3. 分块流式加载与空间视锥补载（`chunk_streamer.h` + `town_world.h`）
- `Assets/chunks/chunks_manifest.json` 声明 5 个分块与 `backdrop_cards.obj` 的路径、节点归属、世界 AABB 与邻接关系；
- **图论驻留层（`ChunkStreamer`）**：用于确定性内存预算与自动化基准校验（25 站平均加载 2 块，最多 4 块）；
- **实时空间视锥补载层（`CanyonWorld::UpdateForView`）**：实机自由漫游与滑索时，在图论邻域基础上额外点亮所有节点距角色/相机目标 `<= 54 m` 或外扩 AABB 进入视野半径 `48 m` 的分块（GPU 缓冲均已预热，切换 0 IO、0 分配），确保跨边界与 `Q/E` 旋转时背景 100% 完整无方洞。

### 4. 3D 实体作战桌资产规范（`Assets/wartable/wartable_manifest.json` v6）
- 字段 `theme` 区分章节气候与视觉主题（`"warm_town"` / `"alpine_winter"`，第三章可扩展 `"molten_forge"`）；
- 必须包含：`desk`（桌面与道具）、`scroll`（展开卷轴与地图底画）、25 处独立 `landmarks` 微缩模型、4 类 `disasters` 灾变微缩模型（含火焰烧穿/坍塌/冰封/洪水）、`fog_puffs` 体积云雾片，以及可选天气粒子贴图（如 `snowflake_particle.png`、`wind_streak.png`）。

### 5. 角色精灵与遮挡透视规范（`Assets/traveler*.png`）
- 行走精灵 `traveler.png`：`192 × 200` RGBA（4×4 网格，每帧 `48 × 50` px；Row 0 朝前 / Row 1 朝左 / Row 2 朝右 / Row 3 朝后）；
- 滑索差分精灵 `traveler_zipline.png`：`192 × 200` RGBA（同 4×4 网格；Row 0 起跳抓杆 / Row 1 双手抓杆左滑 / Row 2 右滑镜像 / Row 3 制动松手落地；木滑杆锚点位于帧顶向下 `y = 5/50`）；
- **遮挡透视机制**：`hero_xray_` 使用 `depthTest = true` + `CompareFunction::GREATER` + `depthWrite = false` + 分通道混色（RGB `SRC_ALPHA / ONE_MINUS_SRC_ALPHA`，Alpha `ZERO / ONE` 保护 FBO 线性深度），自动兼容任意角色精灵图集。

---

## 五、第三章地图开发复用 Checklist（零阻力接入引擎）

第三章「山体内部 · 矮人熔炉地窟」完成建模后，只需按以下清单交付即可直接接入现有运行时：

1. [ ] 编写 `assets/maps/chapter3_forge.json`（25 节点、含单向机关边/熔岩封锁区 `blockade_zones`），在 `CMakeLists.txt` 嵌入并通过 **200-seed 0 死锁测试**；
2. [ ] 按 `<= 520,000` 三角面、5 个空间分块 + `Backdrop_Cards`、`isolated_coincident_corners == 0` 导出 `Assets/chunks/` 与 `chunks_manifest.json`；
3. [ ] 烘焙 `Assets/nav/{walk.bin, height.bin, region.bin, floor_ao.png, lights.json}`，确认全图 25/25 节点连通、最大相邻可走格高差 `<= 0.35 m`；
4. [ ] 制作熔炉主题 3D 作战桌并导出 `Assets/wartable/wartable_manifest.json`（`theme: "molten_forge"`，扩展 `wartable_weather.h` 火星余烬粒子）；
5. [ ] 在 `demo.cc` 中注册 `--chapter 3` 入口与对应材质着色器参数（暖熔岩光 + 热浪远景虚化），复用 `CanyonScene` 整套 HD-2D 管线。
