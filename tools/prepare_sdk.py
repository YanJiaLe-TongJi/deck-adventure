"""Prepare the pinned Windows Cocos2d-x SDK. Uses only Python's standard library."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import shutil
import tarfile
import tempfile
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1]
ARCHIVES = (
    ("cocos.tar.gz", "https://codeload.github.com/cocos2d/cocos2d-x/tar.gz/refs/tags/cocos2d-x-4.0", "b6e5a6d7036fec2c7031c10ba7d56901eef018a20b406a84f09a28435655c332"),
    ("extern.tar.gz", "https://codeload.github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tar.gz/refs/tags/metal-support-22", "bdf40ff4512770da707abd1a5b75da3d33f56faaccd9c122e4420f721249f408"),
)


def obtain(cache, name, url, digest):
    path = cache / name
    if not path.exists():
        with tempfile.NamedTemporaryFile(dir=cache, delete=False) as tmp:
            partial = Path(tmp.name)
            try:
                with urlopen(url, timeout=90) as source:
                    shutil.copyfileobj(source, tmp)
            except BaseException:
                tmp.close()
                partial.unlink(missing_ok=True)
                raise
        partial.replace(path)
    with path.open("rb") as source:
        actual = hashlib.file_digest(source, "sha256").hexdigest()
    if actual != digest:
        raise SystemExit(f"SHA-256 mismatch for {path}. Expected {digest}, received {actual}.")
    return path


def unpack(archive, root, engine):
    # Import regular source/library files only. Ignore links and samples for other platforms.
    with tarfile.open(archive, "r|gz") as data:
        for member in data:
            parts = PurePosixPath(member.name).parts[1:]
            if not member.isfile() or not parts or ".." in parts:
                continue
            if engine and parts[0] not in {"cocos", "cmake", "external", "extensions", "licenses", "LICENSE", "AUTHORS"}:
                continue
            if not engine and any(p in {"android", "ios", "linux", "mac", "tvos", "fbx-conv"} for p in parts):
                continue
            dest = root.joinpath(*parts).resolve()
            if not dest.is_relative_to(root):
                raise SystemExit("Invalid archive path")
            dest.parent.mkdir(parents=True, exist_ok=True)
            with data.extractfile(member) as source, dest.open("wb") as output:
                shutil.copyfileobj(source, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "third_party/cocos2d-x")
    parser.add_argument("--cache", type=Path, default=ROOT / "third_party/cache")
    args = parser.parse_args()
    root = args.output.resolve()
    marker = root / ".deck-sdk-ready"
    if marker.is_file() and marker.read_text().strip() == "4.0-metal-support-22-v1":
        print(root)
        return
    root.parent.mkdir(parents=True, exist_ok=True)
    args.cache.mkdir(parents=True, exist_ok=True)
    if root.exists():
        raise SystemExit(f"Choose a fresh SDK directory: {root}")
    archives = [obtain(args.cache, *entry) for entry in ARCHIVES]
    with tempfile.TemporaryDirectory(dir=root.parent) as temp:
        stage = Path(temp).resolve() / "sdk"
        unpack(archives[0], stage, True)
        unpack(archives[1], stage / "external", False)
        (stage / ".deck-sdk-ready").write_text("4.0-metal-support-22-v1")
        stage.rename(root)
    print(root)


if __name__ == "__main__":
    main()
