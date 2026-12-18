"""Hand-painted tile materials and short-range ambient occlusion for the portable model."""

import io

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter

from geometry import linear

TILES = (
    "Plaster and timber",
    "Cart track",
    "Pasture",
    "Town paving",
    "Dressed stone",
    "River water",
    "Smoke",
)
TILE_SCALE = (0.83, 0.31, 0.45, 0.38, 0.68, 0.28, 0.40)


def periodic_tile(rng, role):
    size = 512
    if role == 3:
        img = Image.new("L", (size, size), 175)
        pen = ImageDraw.Draw(img)
        for row in range(-1, 9):
            y = int(row * size / 8)
            for i in range(-1, 9):
                x = int((i + 0.5 * (row % 2)) * size / 7)
                w = int(size / 7)
                h = int(size / 8)
                c = 227 + int(rng.integers(0, 22))
                poly = [
                    (x + 4, y + 2),
                    (x + w - 5, y + 2),
                    (x + w - 1, y + 6),
                    (x + w - 2, y + h - 6),
                    (x + w - 6, y + h - 2),
                    (x + 5, y + h - 2),
                    (x + 1, y + h - 6),
                    (x + 1, y + 7),
                ]
                pen.polygon(poly, fill=c)
                pen.line(poly[:3], fill=min(255, c + 10), width=2)
        return img
    noise = rng.normal(0, 1, (size, size))

    def band(sigma):
        b = gaussian_filter(noise, sigma, mode="wrap")
        return b / max(1e-8, b.std())

    amp = (2.4, 3.7, 4.8, 0, 3.5, 3.3, 1.0)[role]
    val = np.clip(239 + amp * (0.55 * band(18) + 0.29 * band(6) + 0.15 * band(0.9)), 205, 255)
    img = Image.fromarray(val.astype("uint8"))
    pen = ImageDraw.Draw(img)
    if role in (0, 1, 2, 4, 5):
        count = (90, 205, 850, 0, 175, 58)[role]
        for _ in range(count):
            x, y = rng.integers(0, size, 2)
            length = int(rng.integers(3, 14 if role == 2 else 9))
            if role == 5:
                length *= 4
            color = int(rng.integers(214, 252))
            dx = length if role != 2 else length // 3
            for ox in (0, -size):
                for oy in (0, -size):
                    pen.polygon(
                        [
                            (x + ox, y + oy),
                            (x + ox + dx // 2, y + oy - 1),
                            (x + ox + dx, y + oy + 1),
                            (x + ox + dx // 3, y + oy + (length if role == 2 else 2)),
                        ],
                        fill=color,
                    )
    return img


def texture_bytes():
    rng = np.random.default_rng(24129)
    out = []
    for i in range(len(TILES)):
        buf = io.BytesIO()
        periodic_tile(rng, i).convert("RGB").save(buf, format="PNG", optimize=True)
        out.append(buf.getvalue())
    return out


def material_groups(scene):
    grass = {
        linear(c)
        for c in ("989f58", "99a85b", "98a65a", "9eaa59", "93a358", "97a568", "a4aa70", "9da772")
    }
    tracks = {
        linear(c) for c in ("dcb477", "dfb77d", "d8ae73", "dbb478", "c5ab74", "c2a975", "c3af7c")
    }
    town = {
        linear(c) for c in ("aea58e", "b1a58d", "afa38d", "b2a891", "c4b6a0", "c7b8a2", "c3b39d")
    }
    for name, m in scene.parts.items():
        if name == "Terrain and cutaway":
            m.groups = np.array(
                [
                    1 if c in tracks else 2 if c in grass else 3 if c in town else 4
                    for _, _, c in m.vertices
                ],
                dtype="u1",
            )
        else:
            role = (
                6
                if name == "Chimney smoke"
                else 5
                if name in ("Glacial water", "River currents", "Alpine cascade")
                else 4
                if any(
                    k in name.lower()
                    for k in (
                        "gate",
                        "chapel",
                        "fountain",
                        "bridge",
                        "wall",
                        "boulder",
                        "paving",
                        "steps",
                        "fortification",
                    )
                )
                else 0
            )
            m.groups = np.full(len(m.vertices), role, dtype="u1")


def ambient(scene):
    from embreex.rtcore_scene import EmbreeScene
    from embreex.mesh_construction import TriangleMesh
    from scipy.spatial.transform import Rotation

    ray_scene = EmbreeScene()
    placed = {}
    geometries = []
    for node in scene.nodes:
        name = node.get("mesh")
        if not name:
            continue
        mesh = scene.parts[name]
        if name == "Chimney smoke":
            continue
        if name not in placed:
            placed[name] = []
        p, n, _ = zip(*mesh.vertices)
        rot = Rotation.from_quat(node["rotation"]).as_matrix()
        xyz = np.asarray(p) * node["scale"] @ rot.T + node["translation"]
        normals = (np.asarray(n) / node["scale"]) @ rot.T
        normals /= np.linalg.norm(normals, axis=1, keepdims=True)
        placed[name].append((xyz, normals))
        geometries.append(
            TriangleMesh(ray_scene, xyz.astype("f"), np.asarray(mesh.indices, "i").reshape(-1, 3))
        )
    for name, instances in placed.items():
        mesh = scene.parts[name]
        # Repeated houses share their local eave and joinery shading. The receiving
        # terrain still sees all instances when baking the contact around their bases.
        p, n = instances[len(instances) // 2]
        tris = np.asarray(mesh.indices, dtype=np.int32).reshape(-1, 3)
        centers = p[tris].mean(axis=1)
        inner = np.zeros_like(p)
        for corner in range(3):
            np.add.at(inner, tris[:, corner], centers)
        inner /= np.bincount(tris.ravel(), minlength=len(p)).clip(1)[:, None]
        # Corners touching a mullion or the edge of a sail cannot represent
        # the exposure of its whole face. Sample just inside that face.
        origin = np.ascontiguousarray(0.76 * p + 0.24 * inner + n * 0.085, dtype="f")
        ao = np.zeros(len(p))
        weight = np.zeros(len(p))
        for i in range(28):
            y = 1 - 2 * (i + 0.5) / 28
            r = np.sqrt(1 - y * y)
            phi = 2.399963 * i
            d = np.array([r * np.cos(phi), y, r * np.sin(phi)], "f")
            w = np.maximum(n @ d, 0) * (1.25 if y > 0 else 0.6)
            mask = w > 0.02
            if not mask.any():
                continue
            dirs = np.tile(d, (mask.sum(), 1))
            far = 3.3
            hit = ray_scene.run(origin[mask], dirs, np.full(len(dirs), far, "f"), query="DISTANCE")
            ao[mask] += w[mask] * np.where(hit > 0.085, np.maximum(0, 1 - hit / far) ** 1.3, 0)
            weight[mask] += w[mask]
        limit = 0.55 if name in scene.worlds else 0.42
        shade = 1 - np.minimum(limit, 0.84 * ao / np.maximum(weight, 0.01))
        p, n, c = zip(*mesh.vertices)
        colors = np.array(c, dtype=float)
        # Preserve the ochre cloth, warm paving and glacial blues at miniature scale.
        rgb = colors[:, :3]
        lum = rgb @ np.array([0.2126, 0.7152, 0.0722])
        chroma = 1.20 if name in scene.worlds else 1.16
        rgb[:] = np.clip(lum[:, None] + (rgb - lum[:, None]) * chroma, 0, 65535)
        if name == "Radial plaza paving":
            rgb *= np.array([1.065, 0.935, 0.985])
        elif name == "Glacial water":
            rgb *= np.array([0.84, 1.04, 1.12])
        elif name == "Fields and verges":
            rgb *= np.array([1.14, 1.035, 0.86])
        colors[:, :3] *= np.column_stack([shade**1.12, shade, shade**0.84])
        mesh.vertices = list(zip(p, n, colors.clip(0, 65535).round().astype("uint16")))
