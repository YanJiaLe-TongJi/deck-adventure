# 第二章：凛冬雪岭 · 大冰峡要塞（建模脚本、拓扑规范与分块清单）

本目录收录第二章 3D 场景的轻量级构建脚本、校验脚本、建模交接规范与清单元数据（总计 < 1 MB）；大型二进制产出（`Chapter02_GlacierCanyon.blend`、5 组分块 `.obj`/`.mtl`、像素贴图集、`walk.bin / height.bin / region.bin / floor_ao.png` 与 3D 作战桌 `.obj`）随版本发布包单独分发至同级目录 `../第二章雪岭冰关合模验收版/`。

## 目录结构

- `Source/建模交接_第二章.md`：第二章 HD-2D 美术与建模验收交接规范
- `Source/layout/chapter-two.json`：25 节点世界坐标、40 条双向道、2 条高→低单向滑索与三联穿堡群的单一事实源
- `Source/layout/*.py`：Blender 5.x 自动化建模、去网格化、面数优化（`optimize_ch2.py`）、5-Chunk 分块导出（`export_ch2_chunks.py`）与导航/光照烘焙（`bake_ch2_nav.py`）脚本
- `Source/verification/*.py`：体块验收、跨块接缝与共面闪烁扫描、25 节点视线零漏幕审计与导航回读校验脚本
- `Assets/chunks/chunks_manifest.json`：5 分块 + 168 面 `Backdrop_Cards` 运行时流式清单（总面数 502,285，共面重叠 0）
- `Assets/wartable/wartable_manifest.json`：`alpine_winter` 主题 3D 作战桌清单（25 微缩建筑 + 4 冬季灾变 + 寒雾 + 飘雪/狂风粒子）
- `Assets/nav/lights.json`：159 盏物理暖光位置与强度配置（运行时动态绑定最近 24 盏 `u_fireA..u_fireX`）

完整地图说明、坐标轴向与第三章复用清单请参阅 [../../docs/MAPS_CHAPTER1_AND_CHAPTER2.md](../../docs/MAPS_CHAPTER1_AND_CHAPTER2.md)。
