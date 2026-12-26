"""Reproducible file selection for the stand-alone 64-bit Windows client."""
from pathlib import Path
import argparse
import importlib.metadata
import os
import shutil
import subprocess
import sys
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[2]
if __name__ == "__main__":
    sys.path.insert(0, str(ROOT))

from PIL import Image, ImageOps
ART = {"cards.png": "assets/adventure/cards.png",
       "player.png": "assets/battle2d/actors/traveler.png",
       "chime.wav": "assets/menu/select.wav"}

OUT = ROOT / "out/lan"
DEFAULT_ENGINE = ROOT / "out/coop/static/deck_lan_engine.exe"
DEFAULT_BATTLE = ROOT / "out/battle-ui/build/deck_lan_battle.exe"
LAUNCHER = "DeckAdventureLAN.exe"


def prepare():
    dst = OUT / "client-art"
    dst.mkdir(parents=True, exist_ok=True)
    for name, source in ART.items():
        src, dest = ROOT / source, dst / Path(name).name
        if not dest.exists() or src.stat().st_mtime_ns != dest.stat().st_mtime_ns:
            shutil.copy2(src, dest)
    icon = dst / "lan.ico"
    if not icon.exists() or icon.stat().st_mtime < (dst / "player.png").stat().st_mtime:
        with Image.open(dst / "player.png") as player:
            ImageOps.pad(player.convert("RGBA"), (128, 128), Image.Resampling.NEAREST).save(icon)
    return dst


def build(engine):
    if not engine.is_file() or engine.name != "deck_lan_engine.exe":
        raise FileNotFoundError("Build deck_lan_engine.exe first")
    dlls = ("glew32.dll", "zlib1.dll", "msvcp140.dll", "vcruntime140.dll")
    native_files = [DEFAULT_BATTLE]
    for dll in dlls:
        candidates = [DEFAULT_BATTLE.parent/dll, ROOT.parent/"DeckAdventure_三章完整试玩版"/dll]
        native_files.append(next(path for path in candidates if path.exists()))
    art = prepare()
    subprocess.run([sys.executable, "-m", "PyInstaller", "--noconfirm", "--onefile", "--windowed",
                    "--name", Path(LAUNCHER).stem, "--paths", str(ROOT),
                    "--workpath", str(OUT/"work"), "--distpath", str(OUT/"dist"),
                    "--specpath", str(OUT), "--icon", str(art/"lan.ico"),
                    "--add-data", f"{engine.resolve()}{os.pathsep}.",
                    *[arg for src in native_files for arg in ("--add-data", f"{src}{os.pathsep}native")],
                    *[arg for name in [*ART, "lan.ico"]
                      for arg in ("--add-data", f"{art/name}{os.pathsep}art")],
                    "--exclude-module", "coop.lan.package", "--exclude-module", "numpy",
                    "--exclude-module", "matplotlib", "--exclude-module", "unittest",
                    str(ROOT/"coop/lan/desktop.py")], check=True, cwd=ROOT)


def package(dest):
    exe = OUT / "dist" / LAUNCHER
    subprocess.run([str(exe), "--self-test"], timeout=70, check=True, cwd=OUT)
    files = {LAUNCHER: exe, "先读我.txt": ROOT / "coop/lan/先读我.txt"}
    for label, name in (("Python", "LICENSE.txt"), ("Tcl-Tk", "tcl/tk8.6/license.terms"),
                        ("Tcl", "tcl/tcl8.6/license.terms")):
        source = Path(sys.base_prefix) / name
        if label == "Tcl" and not source.is_file():
            continue  # The Windows CPython install only includes the common Tk license.
        files[f"licenses/{label}.txt"] = source
    for license in (ROOT/"out/battle-ui/sdk/licenses").glob("*.txt"):
        files["licenses/cocos2d-x/" + license.name] = license
    for module in ("Pillow", "psutil", "pyinstaller"):
        d = importlib.metadata.distribution(module)
        for path in d.files:
            if path.name.lower() in ("license", "license.txt", "copying.txt"):
                files[f"licenses/{module}.txt"] = d.locate_file(path)
                break
    for name, src in files.items():
        (dest / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dest / name)
    archive = dest.with_suffix(".zip")
    with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=6) as z:
        for name in files:
            z.write(dest / name, f"{dest.name}/{name}")
    with ZipFile(archive) as z:
        bad = z.testzip()
        if bad:
            raise ValueError(bad)
        print(archive, len(z.namelist()), archive.stat().st_size)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--dest", type=Path, default=ROOT.parent/"DeckAdventure_局域网联机版")
    parser.add_argument("--engine", type=Path, default=DEFAULT_ENGINE)
    parser.add_argument("--only-package", action="store_true")
    args = parser.parse_args()
    if not args.only_package:
        build(args.engine)
    package(args.dest.resolve())
