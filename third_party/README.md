# 第三方依赖与资源

| 依赖 | 用途 | 获取与许可 |
|---|---|---|
| RapidJSON | 独立 C++ 探索库解析章节 JSON，以头文件形式随源码提供 | SDK 同版本的解析器，包含 MIT 许可和第三方头文件声明。[许可](rapidjson/LICENSE) |
| 河谷小镇建筑与道具 | 第一章沙盘运行时地形使用原 Blender 场景内的房屋、货摊、货箱和烟囱 | Quaternius 的 Medieval Village Pack 与 Kenney 的 Fantasy Town Kit，均为 CC0。[原模型与素材记录](../art/chapter1/blender/素材来源.md) |
| Cocos2d-x 4.0 | Windows 图形窗口、场景、输入、渲染 | 官方标签 `cocos2d-x-4.0`，MIT。[上游源码](https://github.com/cocos2d/cocos2d-x/tree/cocos2d-x-4.0) |
| Cocos2d-x 第三方二进制包 | 图形引擎在 Win32 使用的图像、字体等库 | 引擎 `external/config.json` 指定 `metal-support-22`。各库适用各自许可。[上游依赖](https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/metal-support-22) |
| Microsoft Visual C++ x86 运行库 | 运行 MSVC 编译的 Windows 程序 | 通过 Visual Studio 官方可再发行运行库目录随本机验收包提供。[Microsoft 部署说明](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files) |

`tools/prepare_sdk.py` 按锁定摘要校验下载包，在指定目录准备 SDK。依赖源码、下载缓存和构建产物通过 `.gitignore` 与团队源码隔离。图形验收包中保留上游许可文本。战斗核心、搜索和回放均只使用 C++ 标准库。Python 后端与测试只使用 Python 标准库。

角色、建筑、骨骼动作和场景布局由仓库内的 3D 资源生成器制作。泥土地面和战场铺石的底色贴图使用内置 ImageGen 生成，运行时由场景灯光着色。中文字体取自本机 Windows。

<details><summary>地面贴图与生成提示词</summary>

[`earth_albedo.png`](../assets/3d/props/earth_albedo.png)

> Use case: stylized-concept. Create the actual BASE COLOR ground material for the broad flat terrain underneath an isometric 3D medieval hamlet. Perfectly orthographic top-down, square, flat seamless-looking ground texture, fills all four edges. Covers about 35 metres of terrain; natural muted warm brown packed earth, umber loam, patches of dull dark olive and moss, deposits of gray shale and flat small stones, curved erosion streaks, warm-gray exposed rock, subtle mottled meadow grass tufts. Restrained gorgeous painterly strategy game surface, detailed worn facets, broad organic areas of color. Rich warm middle values, subtle occlusion only in crevices, evenly lit albedo so actual dynamic torch and sunlight can illuminate it. Almost all objects are much smaller than one percent of canvas area. No named focal point, no roads, no paving, no buildings, no trees casting shadows, no hill perspective, no map, no units, no silhouettes, no lettering or borders. This is one continuous material a game artist can UV-map directly. Keep the central area much calmer than the corners.

[`courtyard_albedo.png`](../assets/3d/props/courtyard_albedo.png)

> Use case: stylized-concept. Game production texture, horizontal 3:1 panoramic (as wide as supported). Perfectly orthographic TOP-DOWN color/albedo scan of an old medieval cobbled village courtyard, filling all edges of the bitmap. 27 to 35 small paving stones across, about 9 to 12 rows high; individual stone size quite small. Irregular worn rounded flat fieldstones and hand-hewn pavers laid by masons, uneven staggered running bond in the center, some relaid or broken at diagonals. Worn warm gray limestone and muted tawny sandstone; sparse moss in earthen seams; some stones have cold bluish slate undertones. Painterly professional high-fidelity stylized 3D strategy-game material, softly chipped bevels and subtle occlusion inside cracks. Low contrast middle values, color variety across stones, no neon. Restrained broad variations distinct at distance. Uniform soft neutral lighting, no directional scene light, no vignette, no border, no grass border, no ornaments, no props, no gutters, no people, no lettering. A complete material that a game artist can map to a street surface. It will be lit in the actual renderer under warm firelight and blue sky fill.

[`lane_albedo.png`](../assets/3d/props/lane_albedo.png)

> Use case: stylized-concept. A production ALBEDO TEXTURE TILE for one narrow medieval lane segment in a 3D game. Tall 1:3 portrait. 100% orthographic looking straight down; NO perspective. The lane extends vertically uninterrupted from the top to bottom edge and connects to another copy. In the middle two-thirds, densely set irregular rounded, worn cobblestones in warm brown-gray, tan limestone, and cooler slate. About six small stones across the width, perhaps eighteen rows along the length. The outside one-sixth along each vertical edge blends gradually into warm dark ochre dirt and moss, stones crumbling and intermittently buried in dusty earth along both margins. Worn uneven surfaces, subtle bevel, some fine cracks; visually small-scale, hand painted and richly textured. Keep stone highlights subdued: stones should read dusty tawny-grey, close to earth tone. Uniform soft lighting to be relit in game, NO long shadows or golden highlights. NO borders, NO art framing, NO brick road markings, NO shadows of trees, NO barricades, NO text. Fill every pixel. Make both short edges match in color, size and density.

</details>
