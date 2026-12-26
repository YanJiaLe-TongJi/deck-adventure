"""Bundle a frozen launcher, a Release C++ server and the eight public assets."""
import argparse
import shutil
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

from server.gateway import ART

COOP = Path(__file__).resolve().parent
ROOT = COOP.parent


def package(dest, launcher, engine):
    files = {
        "DeckAdventureCoop.exe": launcher,
        "deck_coop_engine.exe": engine,
        "联机说明.md": COOP / "server" / "README.md",
        **{f"web/{p.name}": p for p in (COOP / "web").iterdir()
           if p.suffix in (".js", ".css", ".html")},
        **{f"web/{path}": ROOT / asset for path, asset in ART.items()},
    }
    for target, name in (("Python", "LICENSE.txt"), ("Tcl", "tcl/tcl8.6/license.terms"),
                         ("Tk", "tcl/tk8.6/license.terms")):
        license_path = Path(sys.base_prefix) / name
        if license_path.exists():
            files[f"licenses/{target}.txt"] = license_path
    for path in files.values():
        if not path.is_file():
            raise FileNotFoundError(path)
    dest.mkdir(parents=True, exist_ok=True)
    for relative, path in files.items():
        (dest / relative).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, dest / relative)
    guide = "先读我.txt"
    (dest / guide).write_text(
        "卡组构筑冒险    2–4 人联机版\n\n"
        "1. 完整解压后，房主双击 DeckAdventureCoop.exe，保持窗口开启。\n"
        "2. 本机演示用默认模式。多人同网选择可信局域网，异地联机选择互联网 HTTPS，"
        "需要公网可访问的服务器、域名与证书，也可用已有的 HTTPS 反向代理。详见联机说明.md。\n"
        "3. 点击启动，浏览器中创建房间。把游戏地址、房间码和约定的口令分给队友。"
        "队友用浏览器加入，无需安装。请勿把 127.0.0.1 发给异地玩家。\n"
        "4. 单机模拟四人时，用四个新标签页分别打开地址，不要复制已登录的标签页。"
        "房主选第一章，种子填 42。四人都投票到“征粮哨卡与干草车”，"
        "任意一人点“挑战守军”。四人各对第一名敌人使用一次“打击”，可复现答辩样本。\n\n"
        "一起投票走到同一节点，团队共用行动力。每人独立持有牌、能量与奖励。"
        "战斗中可以同时操作，所有存活队员结束后敌方行动。\n"
        "断线可在原标签页刷新。及时返回房间，房主可为离线队员代操作。"
        "关闭服务会清除所有房间。\n", encoding="utf-8-sig")
    archive = dest.parent / (dest.name + ".zip")
    # Whitelist the output explicitly. Never publish saved certificates or local logs.
    with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=6) as z:
        for relative in [guide, *sorted(files)]:
            z.write(dest / relative, f"{dest.name}/{relative}")
    with ZipFile(archive) as z:
        bad = z.testzip()
        if bad:
            raise ValueError(bad)
        print(archive, len(z.namelist()), archive.stat().st_size)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("dest", type=Path)
    cli.add_argument("--launcher", type=Path, default=ROOT / "out/coop/dist/DeckAdventureCoop.exe")
    cli.add_argument("--engine", type=Path, default=ROOT / "out/coop/static/deck_coop_engine.exe")
    args = cli.parse_args()
    package(args.dest.resolve(), args.launcher, args.engine)
