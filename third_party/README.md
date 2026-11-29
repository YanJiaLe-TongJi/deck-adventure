# 第三方依赖与资源

| 依赖 | 用途 | 获取与许可 |
|---|---|---|
| Cocos2d-x 4.0 | Windows 图形窗口、场景、输入、渲染 | 官方标签 `cocos2d-x-4.0`，MIT。[上游源码](https://github.com/cocos2d/cocos2d-x/tree/cocos2d-x-4.0) |
| Cocos2d-x 第三方二进制包 | 图形引擎在 Win32 使用的图像、字体等库 | 引擎 `external/config.json` 指定 `metal-support-22`。各库适用各自许可。[上游依赖](https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/metal-support-22) |
| Microsoft Visual C++ x86 运行库 | 运行 MSVC 编译的 Windows 程序 | 通过 Visual Studio 官方可再发行运行库目录随本机验收包提供。[Microsoft 部署说明](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files) |

`tools/prepare_sdk.py` 按锁定摘要校验下载包，在指定目录准备 SDK。依赖源码、下载缓存和构建产物通过 `.gitignore` 与团队源码隔离。图形验收包中保留上游许可文本。战斗核心、搜索和回放均只使用 C++ 标准库。Python 后端与测试只使用 Python 标准库。

占位像素图形由本项目代码绘制，中文字体在运行时使用 Windows 提供的字体，仓库中不分发系统字体文件。
