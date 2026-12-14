"""Static, Y-up chapter scenery. Reuse the game's solid modelling primitives."""

import json
import math
import struct
import sys
from functools import lru_cache
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from build_3d_assets import COLORS, Mesh, cross, sub


PALETTE = dict(
    COLORS,
    plaster="f1d4a2",
    timber="694635",
    wood="986540",
    basalt="82796d",
    sandstone="c4ad91",
    window="655747",
    roof_red="bb6241",
    roof_rust="c8764d",
    tile_umber="a95038",
    tile_clay="c98151",
    roof_blue="ba6541",
    tile_blue="c17549",
    tile_ash="b66946",
    roof_sage="aa6a45",
    roof_brown="965b40",
)


@lru_cache(None)
def linear(color):
    rgb = bytes.fromhex(PALETTE.get(color, color))
    return tuple(
        round(65535 * (c / 255 / 12.92 if c <= 10 else ((c / 255 + 0.055) / 1.055) ** 2.4))
        for c in rgb
    ) + (65535,)


class Solid(Mesh):
    def __init__(self):
        self.vertices = []
        self.indices = []
        self.lookup = {}
        self.charted = False

    def face(self, points, center, color, bone=None, smooth_normals=None, chart=None):
        points = [tuple(p) for p in points]
        n = cross(sub(points[1], points[0]), sub(points[2], points[0]))
        length = math.hypot(*n)
        if length < 1e-10:
            return
        n = tuple(c / length for c in n)
        if sum(v * w for v, w in zip(n, sub(points[0], center))) < 0:
            points.reverse()
            n = tuple(-c for c in n)
        ids = []
        for p in points:
            key = (p, tuple(smooth_normals[p]) if smooth_normals else n, linear(color))
            if key not in self.lookup:
                self.lookup[key] = len(self.vertices)
                self.vertices.append(key)
            ids.append(self.lookup[key])
        for i in range(1, len(ids) - 1):
            self.indices.extend((ids[0], ids[i], ids[i + 1]))

    def top(self, points, color):
        p = points[0]
        self.face(points, (p[0], p[1] - 1, p[2]), color)

    def prism(self, top, offset, color, side=None):
        bottom = [tuple(a + b for a, b in zip(p, offset)) for p in top]
        center = tuple(np.mean(top + bottom, axis=0))
        self.face(top, center, color)
        self.face(bottom, center, side or color)
        for i in range(len(top)):
            j = (i + 1) % len(top)
            self.face([top[i], top[j], bottom[j], bottom[i]], center, side or color)


class Scene:
    def __init__(self):
        self.parts = {}
        self.nodes = []
        self.cameras = []
        self.worlds = []

    def put(self, kind, name, x, y, z, angle=0, scale=1):
        if isinstance(scale, (int, float)):
            scale = (scale,) * 3
        a = math.radians(angle) / 2
        self.nodes.append(
            dict(
                name=name,
                mesh=kind,
                translation=[x, y, z],
                rotation=[0, math.sin(a), 0, math.cos(a)],
                scale=list(scale),
            )
        )

    def world(self, name):
        self.parts[name] = solid = Solid()
        self.worlds.append(name)
        self.put(name, name, 0, 0, 0)
        return solid

    def camera(self, name, target, direction, height, aspect, lens=None):
        z = np.array(direction, dtype=float)
        z /= np.linalg.norm(z)
        x = np.cross([0, 1, 0], z)
        x /= np.linalg.norm(x)
        y = np.cross(z, x)
        self.nodes.append(
            dict(
                name=name,
                camera=len(self.cameras),
                translation=(np.array(target) + z * (lens[0] if lens else 120)).tolist(),
                rotation=Rotation.from_matrix(np.column_stack([x, y, z])).as_quat().tolist(),
                extras=dict(target=list(target), height=height),
            )
        )
        if lens:
            self.cameras.append(
                dict(
                    name=name,
                    type="perspective",
                    perspective=dict(
                        aspectRatio=aspect, yfov=math.radians(lens[1]), znear=0.12, zfar=400
                    ),
                )
            )
        else:
            self.cameras.append(
                dict(
                    name=name,
                    type="orthographic",
                    orthographic=dict(
                        xmag=height * aspect / 2, ymag=height / 2, znear=0.1, zfar=400
                    ),
                )
            )

    def save(self, path):
        binary = bytearray()
        views, accessors, meshes = [], [], []

        def accessor(array, component, kind, target, bounds=False, normalized=False):
            binary.extend(bytes(-len(binary) % 4))
            index = len(views)
            views.append(
                dict(buffer=0, byteOffset=len(binary), byteLength=array.nbytes, target=target)
            )
            binary.extend(array.tobytes())
            info = dict(bufferView=index, componentType=component, type=kind, count=len(array))
            if bounds:
                info.update(min=array.min(0).tolist(), max=array.max(0).tolist())
            if normalized:
                info["normalized"] = True
            accessors.append(info)
            return len(accessors) - 1

        names = list(self.parts)
        from finish import TILES, TILE_SCALE, texture_bytes

        for name, m in self.parts.items():
            p, n, c = zip(*m.vertices)
            p = np.asarray(p, dtype="<f4")
            axis = np.abs(n).argmax(axis=1)
            uv = np.column_stack(
                [np.where(axis == 0, p[:, 2], p[:, 0]), np.where(axis == 1, p[:, 2], p[:, 1])]
            )
            uv *= np.asarray(TILE_SCALE)[m.groups, None]
            attrs = dict(
                POSITION=accessor(p, 5126, "VEC3", 34962, True),
                NORMAL=accessor(np.asarray(n, "<f4"), 5126, "VEC3", 34962),
                TEXCOORD_0=accessor(uv.astype("<f4"), 5126, "VEC2", 34962),
                COLOR_0=accessor(np.asarray(c, "<u2"), 5123, "VEC4", 34962, normalized=True),
            )
            small = len(p) <= 65535
            tris = np.asarray(m.indices, "<u2" if small else "<u4").reshape(-1, 3)
            groups = m.groups[tris[:, 0]]
            primitives = []
            for material in np.unique(groups):
                idx = accessor(
                    tris[groups == material].ravel(), 5123 if small else 5125, "SCALAR", 34963
                )
                primitives.append(dict(attributes=attrs, indices=idx, material=int(material)))
            meshes.append(dict(name=name, primitives=primitives))
        nodes = [dict(n, mesh=names.index(n["mesh"])) if "mesh" in n else n for n in self.nodes]
        materials = [
            dict(
                name=name,
                pbrMetallicRoughness=dict(
                    metallicFactor=0,
                    roughnessFactor=0.42 if i == 5 else 0.88,
                    baseColorTexture=dict(index=i),
                ),
            )
            for i, name in enumerate(TILES)
        ]
        materials[-1]["alphaMode"] = "BLEND"
        materials[-1]["pbrMetallicRoughness"]["baseColorFactor"] = [1, 1, 1, 0.29]
        images = []
        for name, data in zip(TILES, texture_bytes()):
            binary.extend(bytes(-len(binary) % 4))
            images.append(dict(name=name, bufferView=len(views), mimeType="image/png"))
            views.append(dict(buffer=0, byteOffset=len(binary), byteLength=len(data)))
            binary.extend(data)
        scene = dict(
            asset=dict(version="2.0", generator="Deck Adventure · Alpine valley"),
            scene=0,
            scenes=[dict(name="Pastures and the occupied town", nodes=list(range(len(nodes))))],
            nodes=nodes,
            meshes=meshes,
            materials=materials,
            cameras=self.cameras,
            images=images,
            textures=[dict(source=i, sampler=0) for i in range(len(images))],
            samplers=[dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=10497)],
            buffers=[dict(byteLength=len(binary))],
            bufferViews=views,
            accessors=accessors,
        )
        header = json.dumps(
            scene, ensure_ascii=False, separators=(",", ":"), allow_nan=False
        ).encode()
        header += b" " * (-len(header) % 4)
        binary.extend(bytes(-len(binary) % 4))
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(
            struct.pack(
                "<4sIIII", b"glTF", 2, 28 + len(header) + len(binary), len(header), 0x4E4F534A
            )
            + header
            + struct.pack("<II", len(binary), 0x004E4942)
            + binary
        )
