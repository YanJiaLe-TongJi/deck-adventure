"""Build a relocatable Windows release from the three external chapter exports.

The native .exe embeds the battle scenes, cards, menu, sound and rules. Only
the exploration and war-table assets are loaded at runtime. Build with the
standard Python library, from any working directory. No source tree is edited.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import struct
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


REPO = Path(__file__).resolve().parents[2]
WORKSPACE = REPO.parent
CHAPTERS = ("第一章河谷镇合模验收版", "第二章雪岭冰关合模验收版", "第三章矮人熔炉地窟合模验收版")
ROOTS = ("Chapters/01", "Chapters/02", "Chapters/03")
NATIVE = WORKSPACE / "DeckAdventure_三章完整试玩版"
LAN = WORKSPACE / "DeckAdventure_局域网联机版"
EXE = "DeckAdventure.exe"
LAN_EXE = "DeckAdventureLAN.exe"
# Direct non-system imports in the Win32 Release build. Do not ship the entire
# Cocos SDK's unused networking, debug and audio DLLs.
DLLS = ("glew32.dll", "zlib1.dll", "msvcp140.dll", "msvcp140_2.dll", "vcruntime140.dll")
GAME_ROOT = "DeckAdventure"
X86, X64 = 0x14C, 0x8664


def check_binary(path: Path, expected: int) -> None:
    with path.open("rb") as stream:
        if stream.read(2) != b"MZ":
            raise ValueError(f"Expected a Windows binary: {path}")
        stream.seek(0x3C)
        stream.seek(struct.unpack("<I", stream.read(4))[0])
        if stream.read(6) != b"PE\0\0" + struct.pack("<H", expected):
            raise ValueError(f"Wrong Windows CPU architecture: {path}")


def read_manifest(path: Path):
    text = path.read_text(encoding="utf-8-sig")
    if re.search(r'[a-zA-Z]:[\\/]', text):
        raise ValueError(f"Machine-local path in {path}")
    return json.loads(text)


def chapter_files(root: Path, number: int) -> dict[str, Path]:
    """Follow the same mesh/texture references as the C++ loaders."""
    assets = (root / "Assets").resolve(strict=True)
    result: dict[str, Path] = {}

    def add(name: str) -> Path:
        rel = PurePosixPath(name)
        if rel.is_absolute() or ".." in rel.parts or ":" in name or "\\" in name:
            raise ValueError(f"Invalid asset name: {name}")
        if rel.suffix not in {".obj", ".mtl", ".png", ".bin", ".json"}:
            raise ValueError(f"Unexpected asset type: {name}")
        path = (assets / rel).resolve(strict=True)
        if not path.is_relative_to(assets) or not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or external asset: {path}")
        result[f"{ROOTS[number-1]}/Assets/{rel}"] = path
        return path

    def mesh(name: str) -> None:
        # canyon_obj.h derives the material name from the OBJ stem and looks
        # up each texture by basename in the chapter's textures directory.
        if not name.endswith(".obj"):
            raise ValueError(f"Invalid mesh {name}")
        add(name)
        mtl = add(name[:-4] + ".mtl")
        for line in mtl.read_text(encoding="utf-8-sig").splitlines():
            tokens = line.split()
            if tokens and tokens[0] in {"map_Kd", "map_d"}:
                add("textures/" + PurePosixPath(tokens[-1]).name)

    filename = "chunks.json" if number == 1 else "chunks_manifest.json"
    chunks = read_manifest(add(f"chunks/{filename}"))
    if chunks["chapter"] != number or len(chunks["chunks"]) != 5:
        raise ValueError(f"Wrong chapter export or incomplete chunks in {root}")
    for chunk in [*chunks["chunks"], chunks["backdrop_cards"]]:
        mesh("chunks/" + chunk["mesh"])
    for m in chunks["materials"].values():
        if m.get("texture"):
            add("textures/" + PurePosixPath(m["texture"]).name)
    for file in ("walk.bin", "height.bin", "region.bin", "floor_ao.png", "lights.json"):
        add("nav/" + file)
    for prop in read_manifest(add("anim/kinetic_props.json"))["props"]:
        mesh(prop["mesh"])

    if number == 1:
        # Shared traveler, guard and blockade art is found via chapter 1.
        add("anim/transition_anchors.json")
        for name in ("traveler", "traveler_zipline", "battle_goblin", "fire_strip"):
            add(name + ".png")
        for name in ("BARLOK", "GUARD", "HORN", "PATROL", "RAIDER", "SPIDER", "THROWER"):
            add(f"enemies/VALLEY_{name}.png")
        for name in ("bridge_collapse", "rubble_slide", "siege_wreckage", "spiked_barricade"):
            add(f"blockades/{name}.obj")
            add(f"blockades/{name}.png")
    elif number == 2:
        add("textures/pine_foliage.png")
        add("traveler_zipline.png")
        doors = read_manifest(add("anim/transition_doors.json"))
        mesh(doors["mesh_left"])
        mesh(doors["mesh_right"])
    else:
        for line in read_manifest(add("anim/minecart_lines.json"))["lines"]:
            mesh(line["cart_mesh"])

    # wartable_render.h loads OBJ and PNG directly, without reading MTL.
    table = read_manifest(add("wartable/wartable_manifest.json"))
    if len(table["nodes"]) != (26 if number == 3 else 25):
        raise ValueError(f"Incomplete war table: {root}")
    for item in table["assets"].values():
        add("wartable/" + item["obj"])
        add("wartable/" + item["texture"])
    for d in table["disasters"].values():
        add("wartable/" + d["decal"])
    # The renderer uses these aliases in addition to the manifest names.
    for decal in ("fire_aperture", "fire_burnhole_decal", "flood_stain_decal",
                  "raider_decal", "rubble_decal"):
        add(f"wartable/disasters/{decal}.png")
    weather = {1: (), 2: ("snowflake_particle", "wind_streak"),
               3: ("ember_particle", "spark_streak")}
    for layer in ("mist_puff", "mist_puff_1", "mist_puff_2", *weather[number]):
        add(f"wartable/{layer}.png")
    return result


def instructions(with_lan: bool) -> bytes:
    text = """卡组构筑冒险 | Windows 便携版

请先完整解压 ZIP，再打开 DeckAdventure 文件夹，双击 DeckAdventure.exe。
移动游戏时请复制整个文件夹，保留 Chapters 和 chapter-packages.txt。

从“新的冒险”开始，依次穿过河谷镇、雪岭冰关和矮人熔炉。
想单独体验某一章，请用“章节选择”。菜单里还可以查看“操作说明”或选择“退出游戏”。

菜单可用鼠标点击，也可用上、下方向键选择并按 Enter 确认。
探索时用 WASD 或方向键移动，按住 Shift 加速，按 E 与当前地标互动。
按 M 打开作战桌，按 Tab 查看路线。探索时连按两次 Esc 会结束本局并返回标题，当前进度不会保留。
战斗时把手牌拖向敌人，右键取消目标，空格结束回合，F8 切换战斗音效。
"""
    if with_lan:
        text += """
局域网联机（2–4 台 Windows 64 位电脑）
所有玩家使用同一版游戏并连接同一个可信局域网。在菜单中选“局域网联机”。
由一人创建房间，其他人使用房主分享的邀请加入，全员就绪后由房主开始冒险。
也可以直接运行 LAN\\DeckAdventureLAN.exe。连接步骤和常见问题见 LAN\\先读我.txt。
"""
    return text.replace("\n", "\r\n").encode("utf-8-sig")


def collect(args) -> dict[str, Path | bytes]:
    check_binary(args.exe, X86)
    files: dict[str, Path | bytes] = {
        EXE: args.exe,
        "chapter-packages.txt": ("\r\n".join(ROOTS) + "\r\n").encode(),
        "README.txt": args.readme if args.readme else instructions(args.lan is not None),
    }
    for number, chapter in enumerate(args.chapters, start=1):
        files.update(chapter_files(chapter, number))
    for name in DLLS:
        # Some local game installations rely on a machine-wide MSVC math DLL.
        # Supply the x86 redistributable alongside the x86 game, never System32's x64 DLL.
        locations = [args.dll_dir, args.exe.parent]
        if name.startswith(("msvcp", "vcruntime")):
            if args.redist:
                locations.insert(0, args.redist)
            if os.environ.get("SystemRoot"):
                locations.append(Path(os.environ["SystemRoot"]) / "SysWOW64")
        path = next((folder / name for folder in locations if (folder / name).is_file()), None)
        if path is None:
            raise FileNotFoundError(f"Missing {name}, specify --dll-dir or --redist with x86 DLLs")
        check_binary(path, X86)
        files[name] = path

    licenses = args.chapters[0] / "Licenses"
    for path in licenses.glob("LICENSE_*.txt"):
        files[f"licenses/cocos2d-x/{path.name}"] = path
    if "licenses/cocos2d-x/LICENSE_cocos2d-x.txt" not in files:
        raise FileNotFoundError(f"Missing Cocos2d-x licenses in {licenses}")
    if args.lan:
        check_binary(args.lan / LAN_EXE, X64)
        for name in (LAN_EXE, "先读我.txt", "licenses/Python.txt", "licenses/Tcl-Tk.txt",
                     "licenses/Pillow.txt", "licenses/psutil.txt", "licenses/pyinstaller.txt"):
            files["LAN/" + name] = args.lan / name
        for path in (args.lan / "licenses/cocos2d-x").glob("LICENSE_*.txt"):
            files[f"LAN/licenses/cocos2d-x/{path.name}"] = path
        if (args.lan / "licenses/Tcl.txt").is_file():
            files["LAN/licenses/Tcl.txt"] = args.lan / "licenses/Tcl.txt"

    if len({n.casefold() for n in files}) != len(files):
        raise ValueError("Conflicting filenames for Windows")
    for source in files.values():
        if isinstance(source, Path) and (not source.is_file() or not source.stat().st_size):
            raise FileNotFoundError(source)
    return files


def build(files: dict[str, Path | bytes], output: Path) -> None:
    # Keep a previously verified ZIP intact if reading or compression fails.
    if output.suffix.lower() != ".zip":
        raise ValueError("Output must be a .zip file")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as f:
        part = Path(f.name)
    try:
        with ZipFile(part, "w", ZIP_DEFLATED, compresslevel=6) as z:
            for name, source in sorted(files.items()):
                item = ZipInfo(f"{GAME_ROOT}/{name}", (2020, 1, 1, 0, 0, 0))
                item.create_system = 0
                item.external_attr = 0x20
                data = source.read_bytes() if isinstance(source, Path) else source
                z.writestr(item, data, compress_type=ZIP_DEFLATED, compresslevel=6)
        with ZipFile(part) as z:
            if z.testzip() is not None or len(z.namelist()) != len(files):
                raise ValueError("Incomplete or corrupt archive")
        digest = hashlib.sha256()
        with part.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(block)
        part.replace(output)
        print(f"{output} ({output.stat().st_size:,} bytes)\nSHA256 {digest.hexdigest()}")
    finally:
        part.unlink(missing_ok=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--exe", type=Path, required=True, help="Compiled Win32 menu executable")
    cli.add_argument("--output", type=Path, default=REPO / "out/menu-pack/DeckAdventure-Windows.zip")
    cli.add_argument("--chapters", type=Path, nargs=3, metavar=("TOWN", "ICE", "FORGE"),
                     default=[WORKSPACE / name for name in CHAPTERS], help="Roots containing Assets/")
    cli.add_argument("--dll-dir", type=Path, default=NATIVE, help="Folder of Win32 game DLLs")
    cli.add_argument("--redist", type=Path, help="Override the MSVC x86 redistributable folder")
    lan = cli.add_mutually_exclusive_group()
    lan.add_argument("--lan", type=Path, default=LAN, help="Unpacked stand-alone LAN client")
    lan.add_argument("--no-lan", action="store_const", dest="lan", const=None)
    cli.add_argument("--readme", type=Path, help="Optional custom README.txt")
    cli.add_argument("--list", action="store_true", help="Validate and list files without creating a ZIP")
    args = cli.parse_args()
    files = collect(args)
    total = sum(src.stat().st_size if isinstance(src, Path) else len(src) for src in files.values())
    print(f"{len(files)} files, {total:,} bytes unpacked")
    if args.list:
        print(*sorted(files), sep="\n")
    else:
        build(files, args.output.resolve())


if __name__ == "__main__":
    main()
