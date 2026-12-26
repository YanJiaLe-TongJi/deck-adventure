"""Audit the shared native resources against their editable pixel projects."""
import base64
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
IMAGES = ROOT / "assets" / "battle2d"
SOURCES = ROOT / "art" / "battle2d" / "editor"
MAPS = ("chapter1_town_v5", "chapter2_canyon", "chapter3_forge")
MODELS = ("traveler", "VALLEY_RAIDER", "VALLEY_PATROL", "VALLEY_GUARD",
          "VALLEY_HORN", "VALLEY_SPIDER", "VALLEY_THROWER", "VALLEY_BARLOK",
          "ICE_WOLF", "ICE_OWL", "ICE_GOLEM", "ICE_LANCER", "ICE_WARDEN",
          "FORGE_IMP", "FORGE_BEETLE", "FORGE_SMITH", "FORGE_SENTINEL", "FORGE_DRAGON")


def require(condition, why):
    if not condition:
        raise ValueError(str(why))


def read(path, size):
    with Image.open(path) as img:
        require(img.size == size and img.mode == "RGBA", path)
        return img.tobytes()


def project(path, size, frames):
    doc = json.loads(path.read_text(encoding="utf-8"))["piskel"]
    require((doc["width"], doc["height"]) == size, path)
    for text in doc["layers"]:
        layer = json.loads(text)
        require(layer["frameCount"] == frames and len(layer["chunks"]) == 1, path)
        chunk = layer["chunks"][0]
        require(chunk["layout"] == [[k] for k in range(frames)], path)
        png = base64.b64decode(chunk["base64PNG"].split(",")[1], validate=True)
        yield read(BytesIO(png), (size[0] * frames, size[1]))


def audit():
    unique = set()
    for chapter, map_name in enumerate(MAPS, 1):
        data = ROOT / "assets" / "maps" / (map_name + ".json")
        nodes = json.loads(data.read_text(encoding="utf-8-sig"))["nodes"]
        require(len(nodes) == (26 if chapter == 3 else 25), data)
        for i, node in enumerate(nodes):
            path = Path(str(chapter)) / str(i)
            size = 320, 180
            png = read(IMAGES / path.with_suffix(".png"), size)
            layers = list(project(SOURCES / path.with_suffix(".piskel"), size, 1))
            require(len(layers) >= 2 and min(png[3::4]) == 255, node["name"])
            # Binary alpha. The highest occupied pixel wins in the editor.
            for pos in range(3, len(png), 4):
                for layer in reversed(layers):
                    if layer[pos]:
                        require(layer[pos-3:pos+1] == png[pos-3:pos+1], path)
                        break
                else:
                    raise ValueError(f"Empty background in {path}")
            unique.add(sha256(png).digest())
    require(len(unique) == 76, "Repeated background")
    print("PASS 76 unique node backgrounds and source layers")

    for name in MODELS:
        with Image.open(IMAGES / "actors" / (name + ".png")) as portrait:
            require(portrait.mode == "RGBA" and portrait.getbbox(), name)
        png = read(IMAGES / "motion" / (name + ".png"), (1536, 576))
        planes = read(IMAGES / "layers/traveler.png", (1536, 1152)) if name == "traveler" else None
        for row, move in enumerate(("idle", "attack", "hurt")):
            path = SOURCES / "motion" / f"{name}-{move}.piskel"
            strips = list(project(path, (192, 192), 8))
            n = 1536 * 192 * 4
            strip = png[n*row:n*(row+1)]
            if planes is None:
                require(strips == [strip], path)
            else:
                scarf, body = strips
                require(body == planes[row*n:(row+1)*n], path)
                require(scarf == planes[(row+3)*n:(row+4)*n], path)
                for i in range(0, n, 4):
                    layer = body if body[i+3] else scarf
                    require(layer[i:i+4] == strip[i:i+4], path)
            poses = set()
            for k in range(8):
                pitch = 1536 * 4
                pixels = b"".join(strip[pitch*y+768*k:pitch*y+768*(k+1)] for y in range(192))
                alpha = pixels[3::4]
                if name == "traveler":
                    require(max(i // 192 for i, value in enumerate(alpha) if value) == 159,
                            f"{path} foot pivot drifts on frame {k}")
                    if row == k == 0:
                        portrait = read(IMAGES / "actors/traveler.png", (94, 106))
                        start = 49 * 4
                        chest = b"".join(pixels[y*768+start:y*768+start+94*4]
                                         for y in range(54, 160))
                        require(chest == portrait, "Launcher and idle portrait differ")
                require(255 in alpha and not any(alpha[:192] + alpha[-192:]), path)
                require(not any(alpha[::192] + alpha[191::192]), path)
                poses.add(sha256(pixels).digest())
            require(len(poses) == 8, f"{path} repeats a frame")
        print("PASS", name, "24 frames, no clipped edges")


if __name__ == "__main__":
    audit()
