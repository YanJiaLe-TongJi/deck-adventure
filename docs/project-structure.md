# 项目与文件结构

## 当前工作的入口

| 路径 | 内容 |
| --- | --- |
| [scene/chapter1](../scene/chapter1/) | 河谷镇探索试玩、建模输入、可复查的路网和碰撞验证 |
| [scene/chapter1/Source/layout](../scene/chapter1/Source/layout/) | 25 个地点的布局、地形、建筑、合模与导出脚本 |
| [scene/chapter1/Source/runtime](../scene/chapter1/Source/runtime/) | TownWalk 原生客户端，载入场地，处理移动、镜头、路口与集市遭遇 |
| [当前验收记录](reviews/river-town-2026-12-08/) | Blender 俯览、台地与桥台近景、几何和双向走测结果、下载校验值 |
| [版本下载](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/tag/river-town-ch1-2026-12-08) | Windows 试玩、Blender 整章模型、独立场地及取景参考 |

## 规则、客户端与工具

| 路径 | 职责 |
| --- | --- |
| [core](../core/) · [solver](../solver/) | 无头战斗、探索引擎与 Solver 适配 |
| [chapter](../chapter/) | 正式战役流程、卡牌、敌群、奖励、存档与回放 |
| [view](../view/) | Cocos2d-x 客户端与 HD-2D 表现 |
| [assets](../assets/) | 正式客户端使用的地图、图像、音效、场景和模型数据 |
| [art/hd2d/ch1_nodes](../art/hd2d/ch1_nodes/) | 按总图编号的裁片、近景与可离线打开的取景册 |
| [tools](../tools/) · [tests](../tests/) · [third_party](../third_party/) | 导出与打包工具、规则和运行验证、第三方依赖 |
| [docs](./) | [正式战役与探索规则](exploration.md)、[HD-2D 管线](hd2d.md)、[游戏 Wiki](wiki.html) 及历次交接 |
| `out/` · `dist/` | 本机构建、测试输出与便携包，在本地生成 |

## 本地工作区与历史

工作区顶层的 `README.md` 是本机入口。`第一章河谷镇合模验收版/` 是当前完整交付，保留原位置，`deck-adventure/` 是本仓库，`sts2-a10-solver/` 有独立的 Git 历史。`项目资料/` 保存最初的架构设计。`归档/README.md` 按旧目录名列出阶段试玩、历史模型和验收包。当前源码、主线验收证据和可下载版本各有独立入口。

早期河谷 3D 建模脚本见 [tools/blender_valley](../tools/blender_valley/)，开放素材出处见[素材说明](../art/chapter1/blender/素材来源.md)。当时的整图导出文件可用该流程生成。南门单点、分块草案与早期全图研究保存在本地归档。
