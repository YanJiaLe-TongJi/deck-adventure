# 第一章 · 河谷镇

从堰顶铁匠铺出生，WASD 或方向键移动。M 打开总图并点击相邻地点，角色会沿实路前往。Tab 切换路口标记，Q/E 转向，H 显隐界面。靠近集市哥布林后按 A/B 对比两版战斗背景，Esc 返回。试玩和模型在[本版发布页](https://github.com/YanJiaLe-TongJi/deck-adventure/releases/tag/river-town-ch1-2026-12-08)。

## 文件与建模

- [25 地点布局与邻接关系](Source/layout/chapter-one.json)按缩略图编号；[交接记录](Source/建模交接.md)列出逐点入口与复查位置。旧交接中提到的 `Preview/` 指完整本地交付目录。
- [Source/inputs](Source/inputs/) 保留已有街区的 Blender 输入，[Source/layout](Source/layout/)、[Source/roads](Source/roads/) 和 [Source/shared](Source/shared/) 构建街区、道路与可走面。[Assets](Assets/) 提供输入的材质、着色器、独立场地数据。[Reference](Reference/) 保存生成脚本需要的材料参考。
- 下载整章文件可直接旋转、选择网格、按地点顶点组选区。相机 02 看桥梁—军械库—岗楼，相机 03 看桥底，相机 04 看下院接坡。
- 独立场地包按原始 `Models/`、`Reference/` 层级解压到本目录。只运行试玩时，单独解压 Windows 包即可。

## 构建与复核

从本目录运行以下命令，使用带 Python 与 NumPy 的 Blender（验收版本 5.3）。构建会写入 `Models/`、`Review/` 与 `Assets/nodes/town/`。请在独立检出目录生成，以保留手动保存的模型版本。

```powershell
blender --background --python-exit-code 1 --python Source/layout/build.py
blender --background --python-exit-code 1 --python Source/layout/chapter_assembly.py
blender --background --python-exit-code 1 --python Source/verification/assembled_chapter.py
```

[原生构建脚本](Source/runtime/build.ps1)使用仓库的 Win32 Ninja Release 构建目录（包含 `hd2d_frame_test`、`battle_core` 和 Cocos2d-x）。向脚本传 `-EngineBuild`、`-VsRoot`、`-GamePackage`，后者应包含依赖 DLL 与 `licenses/*.txt`。直接复查发布的试玩，可在已解压的试玩目录执行 `.\TownWalk.exe --road-checks 指定输出目录`。各平台的第三方许可在 [Licenses](Licenses/)。

[本次验收截图与核对值](../../docs/reviews/river-town-2026-12-08/)。
