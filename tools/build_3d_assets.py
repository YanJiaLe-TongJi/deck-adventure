"""Build the adventure's original faceted models from the art direction in registry.json.

The C3T meshes share a material atlas and use ten joints with blended skin weights.
Run from any directory. Only Python's standard library is required.
"""

import argparse
import itertools
import json
import math
import zlib
from pathlib import Path

from model_spire_bosses import details, sandworm
from model_spire_fittings import decorate
from model_spire_motion import PEOPLE, articulation, secondary, skin
from model_spire_regions import REGIONS
from model_spire_rooms import ROOMS
from model_spire_town import TOWN
from paint_dungeon_ground import boss_mosaic, material_atlas

RESOURCE = Path(__file__).resolve().parents[1] / "assets" / "3d"
COLORS = {
    "ink": "293447",
    "slate": "586477",
    "steel": "92a5ac",
    "silver": "c7d5d3",
    "ivory": "f6e4b9",
    "gold": "e6ac55",
    "brass": "ac7440",
    "umber": "614644",
    "burgundy": "793f51",
    "red": "c95b53",
    "coral": "ee8661",
    "orange": "f6a34d",
    "cyan": "72d9d4",
    "teal": "348687",
    "navy": "304963",
    "sky": "8db9d8",
    "plum": "6c537c",
    "violet": "a17eaf",
    "pink": "d8a0b5",
    "pale": "dfd2df",
    "pine": "39594f",
    "moss": "618060",
    "leaf": "a0b878",
    "lime": "ccdf90",
    "soil": "6e5550",
    "rock": "7f7778",
    "ash": "a69888",
    "sand": "c1b294",
    "indigo": "555a88",
    "copper": "ba7861",
    "cream": "f7d78e",
    "white": "ffedd5",
    "timber": "392d2a",
    "wood": "76513c",
    "plaster": "aa977d",
    "basalt": "414753",
    "masonry": "848080",
    "sandstone": "a89a89",
    "roof_blue": "505865",
    "roof_sage": "666b69",
    "roof_rust": "9b6049",
    "roof_brown": "694c47",
    "roof_red": "a8654c",
    "roof_dark": "484550",
    "brick": "8b6555",
    "iron": "4c5059",
    "window": "edb66d",
    "ember": "fdac4c",
    "bark": "59483c",
    "blue_stone": "68707b",
    "tile_umber": "875849",
    "tile_clay": "925e4d",
    "tile_blue": "515965",
    "tile_ash": "606773",
}
NAMES = tuple(COLORS)
ATLAS_COLUMNS = 1 << (len(COLORS) - 1).bit_length()
BONES = ("Root", "Chest", "Head", "ArmL", "ArmR", "LegL", "LegR", "TipL", "TipR", "Train")
PARENT = {
    "Chest": "Root",
    "Head": "Chest",
    "ArmL": "Chest",
    "ArmR": "Chest",
    "LegL": "Root",
    "LegR": "Root",
    "TipL": "ArmL",
    "TipR": "ArmR",
    "Train": "Chest",
}


def clean(x):
    rounded = round(x, 5)
    return int(rounded) if rounded == int(rounded) else rounded


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def plus(a, b):
    return tuple(x + y for x, y in zip(a, b))


def times(v, k):
    return tuple(x * k for x in v)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(v):
    return times(v, 1 / math.sqrt(sum(x * x for x in v)))


def matrix(v=(0, 0, 0)):
    return [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, *(clean(a) for a in v), 1]


def quat(x=0, y=0, z=0):
    sx, sy, sz = (math.sin(math.radians(a / 2)) for a in (x, y, z))
    cx, cy, cz = (math.cos(math.radians(a / 2)) for a in (x, y, z))
    return [
        clean(a)
        for a in (
            sx * cy * cz - cx * sy * sz,
            cx * sy * cz + sx * cy * sz,
            cx * cy * sz - sx * sy * cz,
            cx * cy * cz + sx * sy * sz,
        )
    ]


class Mesh:
    def __init__(self, charted=False):
        self.charted = charted
        self.vertices = []
        self.indices = []
        self.lookup = {}

    def face(self, points, center, color, bone, smooth_normals=None, chart=None):
        normal = cross(sub(points[1], points[0]), sub(points[2], points[0]))
        if sum(a * b for a, b in zip(normal, sub(points[0], center))) < 0:
            points = list(reversed(points))
            normal = times(normal, -1)
        normal = unit(normal)
        # Projects every face into its own padded swatch. Texture coordinates vary
        # across the surface, allowing grain, abrasion and cloth weave to render.
        axis = max(range(3), key=lambda i: abs(normal[i]))
        a, b = ((2, 1), (0, 2), (0, 1))[axis]
        left, bottom = min(p[a] for p in points), min(p[b] for p in points)
        width = max(1e-6, max(p[a] for p in points) - left)
        height = max(1e-6, max(p[b] for p in points) - bottom)
        slot = NAMES.index(color)
        indices = []
        for point in points:
            u, t = (
                chart[point] if chart else ((point[a] - left) / width, (point[b] - bottom) / height)
            )
            u = (slot + 0.09 + 0.82 * u) / ATLAS_COLUMNS
            t = 0.07 + 0.86 * t
            v = (point, smooth_normals[point] if smooth_normals else normal, (u, t), bone)
            if v not in self.lookup:
                self.lookup[v] = len(self.vertices)
                self.vertices.append(v)
            indices.append(self.lookup[v])
        for i in range(1, len(points) - 1):
            self.indices.extend((indices[0], indices[i], indices[i + 1]))

    def rings(self, slices, color, bone="Root", sides=7, angle=0.15, smooth=False):
        # Every slice is (height, x-radius, z-radius, center-x, center-z).
        rings = [
            [
                (
                    x + rx * math.cos(angle + i * math.tau / sides),
                    y,
                    z + rz * math.sin(angle + i * math.tau / sides),
                )
                for i in range(sides)
            ]
            for y, rx, rz, x, z in slices
        ]
        center = tuple(
            sum(p[k] for ring in rings for p in ring) / (len(rings) * sides) for k in range(3)
        )
        self.face(rings[0], center, color, bone)
        self.face(rings[-1], center, color, bone)
        normals = {}
        if smooth:
            for j, ring in enumerate(rings):
                higher = rings[min(j + 1, len(rings) - 1)]
                lower = rings[max(0, j - 1)]
                for i, p in enumerate(ring):
                    upward = sub(higher[i], lower[i])
                    tangent = sub(ring[(i + 1) % sides], ring[(i - 1) % sides])
                    normals[p] = unit(cross(upward, tangent))
        for low, high in itertools.pairwise(rings):
            for i in range(sides):
                j = (i + 1) % sides
                pts = [low[i], low[j], high[j], high[i]]
                chart = None
                if self.charted:
                    # One continuous cylindrical chart; duplicate only the seam vertices.
                    lo = (low[i][1] - rings[0][0][1]) / (rings[-1][0][1] - rings[0][0][1] or 1)
                    hi = (high[i][1] - rings[0][0][1]) / (rings[-1][0][1] - rings[0][0][1] or 1)
                    chart = dict(
                        zip(
                            pts,
                            [
                                (i / sides, lo),
                                ((i + 1) / sides, lo),
                                ((i + 1) / sides, hi),
                                (i / sides, hi),
                            ],
                        )
                    )
                self.face(pts, center, color, bone, normals, chart)

    def stone(self, pos, radii, color, bone="Root", sides=7):
        x, y, z = pos
        a, b, c = radii
        self.rings(
            [
                (y - b, 0.44 * a, 0.44 * c, x, z),
                (y - 0.3 * b, a, c, x, z),
                (y + 0.48 * b, 0.86 * a, 0.86 * c, x, z),
                (y + b, 0.36 * a, 0.36 * c, x, z),
            ],
            color,
            bone,
            sides,
        )

    def rod(self, a, b, radius_a, radius_b, color, bone="Root", sides=6):
        axis = unit(sub(b, a))
        side = unit(cross(axis, (0, 0, 1) if abs(axis[2]) < 0.9 else (1, 0, 0)))
        front = cross(axis, side)
        rings = []
        for center, radius in ((a, radius_a), (b, radius_b)):
            ring = []
            for i in range(sides):
                angle = i * math.tau / sides
                ring.append(
                    plus(
                        center,
                        plus(
                            times(side, radius * math.cos(angle)),
                            times(front, radius * math.sin(angle)),
                        ),
                    )
                )
            rings.append(ring)
        middle = times(plus(a, b), 0.5)
        self.face(rings[0], middle, color, bone)
        self.face(rings[1], middle, color, bone)
        for i in range(sides):
            j = (i + 1) % sides
            self.face([rings[0][i], rings[0][j], rings[1][j], rings[1][i]], middle, color, bone)

    def box(self, pos, half, color, bone="Root"):
        x, y, z = pos
        a, b, c = half
        points = [
            (x + i * a, y + j * b, z + k * c) for k in (-1, 1) for j in (-1, 1) for i in (-1, 1)
        ]
        for face in (
            (0, 1, 3, 2),
            (4, 5, 7, 6),
            (0, 1, 5, 4),
            (2, 3, 7, 6),
            (0, 2, 6, 4),
            (1, 3, 7, 5),
        ):
            self.face([points[i] for i in face], pos, color, bone)


class ActorMesh(Mesh):
    def __init__(self, kind, variation):
        super().__init__(charted=True)
        self.kind = kind
        self.variation = variation

    def rings(self, slices, color, bone="Root", sides=7, angle=0.15, smooth=False):
        # Keep intentional triangular/quadrangular edges on crystal and blade faces.
        curved = sides >= 6
        super().rings(
            slices,
            color,
            bone,
            sides + max(4, sides // 2) if curved else sides,
            angle,
            smooth or curved,
        )

    def stone(self, pos, radii, color, bone="Root", sides=7):
        if sides < 6:
            return super().stone(pos, radii, color, bone, sides)
        x, y, z = pos
        a, b, c = radii
        slices = [
            (y + b * math.sin(t), a * math.cos(t), c * math.cos(t), x, z)
            for t in (-1.48, -1.18, -0.77, -0.37, 0.06, 0.47, 0.87, 1.23, 1.48)
        ]
        self.rings(slices, color, bone, sides, smooth=True)

    def rod(self, a, b, radius_a, radius_b, color, bone="Root", sides=6):
        super().rod(a, b, radius_a, radius_b, color, bone, sides + 3 if sides >= 6 else sides)


def tooling(m, kind, theme):
    dark, base, light = theme
    if kind in PEOPLE:
        # Embossed metal gorget, fluted breastplate and articulated gauntlet fingers.
        m.rings(
            [
                (1.32, 0.26, 0.19, 0, 0.01),
                (1.38, 0.26, 0.195, 0, 0.01),
                (1.415, 0.201, 0.15, 0, 0.01),
            ],
            "brass" if kind in {"hero", "knight", "golem"} else dark,
            "Chest",
            14,
        )
        for sign in (-1, 1):
            for i in range(3):
                a = (sign * (0.24 - i * 0.021), 1.285 - i * 0.075, 0.15 + i * 0.011)
                b = (sign * 0.034, 1.19 - i * 0.07, 0.251 - i * 0.009)
                m.rod(a, b, 0.020, 0.011, "silver" if kind == "hero" else light, "Chest", 6)
            if kind in {"hero", "knight", "bandit", "golem"}:
                for i in range(3):
                    x = sign * (0.45 + i * 0.029)
                    m.stone(
                        (x, 0.824, 0.133 - i * 0.010),
                        (0.020, 0.065, 0.025),
                        "steel",
                        "TipL" if sign < 0 else "TipR",
                        6,
                    )
        if kind in {"hero", "knight"}:
            for sign in (-1, 1):
                m.rod(
                    (sign * 0.13, 1.785, 0.156),
                    (sign * 0.039, 1.69, 0.24),
                    0.031,
                    0.014,
                    "gold",
                    "Head",
                    7,
                )
                for j in range(3):
                    x = sign * (0.084 + j * 0.037)
                    m.rod(
                        (x, 1.636, 0.236 - j * 0.012),
                        (x, 1.604, 0.239 - j * 0.011),
                        0.013,
                        0.009,
                        "ink",
                        "Head",
                        5,
                    )
    elif kind not in {"ship", "hourglass", "leaf_slime", "twig_slime"}:
        # Layered dorsal ridges and ear/antenna filaments catch the high-angle rim light.
        for sign in (-1, 1):
            for j in range(4):
                z = 0.08 - j * 0.125
                m.stone(
                    (sign * (0.237 + 0.030 * math.sin(j)), 0.971 + 0.025 * math.cos(j), z),
                    (0.084, 0.061 + j * 0.002, 0.100),
                    light if j == 0 else base,
                    "Chest",
                    7,
                )
            if kind in {"scarab", "titan", "slug", "fungus"}:
                a = (sign * 0.18, 1.02, 0.48)
                b = (sign * 0.31, 1.29, 0.52)
                tip = (sign * 0.47, 1.38, 0.65)
                m.rod(a, b, 0.031, 0.023, dark, "Head", 8)
                m.rod(b, tip, 0.022, 0.008, light, "Head", 7)


def humanoid(mesh, family, theme, variant):
    dark, base, light = theme
    staff = family in {"mage", "ally", "queen"}
    iron = family in {"hero", "knight", "golem"}
    broad = 1.18 if family == "golem" else 1
    body = [
        (0.68, 0.22, 0.18, 0, 0),
        (0.82, 0.28, 0.22, 0, 0),
        (1.34, 0.38 * broad, 0.24, 0, 0),
        (1.45, 0.23, 0.17, 0, 0),
    ]
    mesh.rings(body, base, "Chest", 12)
    mesh.rings(
        [(0.73, 0.30, 0.23, 0, 0), (0.82, 0.28, 0.21, 0, 0), (0.87, 0.26, 0.2, 0, 0)], dark, "Chest"
    )
    mesh.box((0, 0.82, 0.225), (0.064, 0.052, 0.02), "gold", "Chest")
    for side, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
        x = side * 0.23
        mesh.rod((x * 0.7, 0.75, 0), (x, 0.26, 0.025), 0.13, 0.1, dark, leg)
        mesh.stone((x, 0.15, 0.06), (0.15, 0.15, 0.21), "slate" if iron else dark, leg)
        x = side * 0.37 * broad
        mesh.rod((x, 1.28, 0), (x + side * 0.10, 0.83, 0.09), 0.12, 0.095, dark, arm)
        mesh.stone((x, 1.34, 0), (0.19, 0.17, 0.21), light if iron else base, arm)
        mesh.stone((x + side * 0.10, 0.85, 0.1), (0.12, 0.12, 0.12), light, arm)
    mesh.stone((0, 1.61, 0.025), (0.25, 0.27, 0.22), dark, "Head", 8)
    if family == "golem":
        mesh.rings([(1.54, 0.29, 0.24, 0, 0), (1.85, 0.25, 0.21, 0, 0)], base, "Head", 5)
        mesh.stone((0, 1.68, 0.21), (0.10, 0.095, 0.042), "cyan", "Head", 4)
        mesh.stone((0, 1.18, 0.22), (0.14, 0.18, 0.05), light, "Chest", 4)
    elif staff:
        mesh.rings(
            [
                (1.58, 0.29, 0.27, 0, 0),
                (1.81, 0.24, 0.21, 0, -0.03),
                (2.03, 0.035, 0.03, 0.05, -0.10),
            ],
            base,
            "Head",
            7,
        )
        mesh.box((0, 1.56, 0.213), (0.145, 0.058, 0.023), "ink", "Head")
        for sign in (-1, 1):
            mesh.box((sign * 0.065, 1.57, 0.239), (0.028, 0.014, 0.01), "cyan", "Head")
        mesh.rod((-0.5, 0.17, 0.16), (-0.5, 1.88, 0.16), 0.032, 0.044, "brass", "TipL")
        mesh.stone((-0.5, 1.96, 0.16), (0.106, 0.17, 0.105), light, "TipL", 5)
        mesh.rings(
            [
                (0.38, 0.39, 0.28, 0, -0.05),
                (0.78, 0.26, 0.18, 0, -0.07),
                (1.35, 0.24, 0.15, 0, -0.08),
            ],
            base,
            "Chest",
        )
        if family == "queen":
            for n in range(5):
                a = math.tau * n / 5
                x, z = 0.24 * math.cos(a), 0.24 * math.sin(a)
                mesh.rod(
                    (x, 1.76, z),
                    (x * 1.30, 2.06 + 0.06 * math.cos(2 * a), z * 1.30),
                    0.065,
                    0.012,
                    "gold",
                    "Head",
                    4,
                )
    else:
        mesh.rings(
            [(1.62, 0.265, 0.24, 0, 0), (1.79, 0.245, 0.205, 0, 0), (1.88, 0.12, 0.11, 0, -0.02)],
            "steel" if iron else base,
            "Head",
            8,
        )
        mesh.box((0, 1.63, 0.22), (0.183, 0.047, 0.022), "ink", "Head")
        mesh.box((0, 1.64, 0.248), (0.095, 0.014, 0.01), light, "Head")
        crest = 0.22 if iron else 0.12
        mesh.rod((0, 1.83, -0.05), (0, 1.85 + crest, -0.12), 0.094, 0.022, base, "Head", 5)
        mesh.rings(
            [
                (0.48, 0.31, 0.11, 0, -0.22),
                (0.96, 0.28, 0.09, 0, -0.24),
                (1.39, 0.30, 0.085, 0, -0.14),
            ],
            base,
            "Chest",
            5,
        )
        mesh.stone((0.49, 0.91, 0.17), (0.22, 0.32, 0.07), base, "TipR", 6)
        mesh.stone((0.49, 0.94, 0.24), (0.105, 0.16, 0.025), "gold", "TipR", 4)
        mesh.rod((-0.49, 0.78, 0.13), (-0.56, 1.03, 0.21), 0.038, 0.038, "umber", "TipL")
        mesh.rod((-0.58, 1.00, 0.22), (-0.46, 1.01, 0.22), 0.045, 0.045, "gold", "TipL")
        mesh.rod(
            (-0.52, 1.01, 0.22),
            (-0.65, 1.69 + variant * 0.13, 0.43),
            0.081,
            0.012,
            "silver",
            "TipL",
            4,
        )
    return [
        (0, 0.67, 0),
        (0, 0.83, 0),
        (0, 1.45, 0),
        (-0.36 * broad, 1.32, 0),
        (0.36 * broad, 1.32, 0),
        (-0.17, 0.73, 0),
        (0.17, 0.73, 0),
    ]


def creature(mesh, family, theme, variant):
    dark, base, light = theme
    is_bird = family == "bird"
    slug = family in {"slug", "fish"}
    fungus = family == "fungus"
    ghost = family == "ghost"
    armored = family in {"scarab", "titan"}
    width = 0.54 if armored else 0.43
    head_y = 1.1 if is_bird or ghost else 0.84
    head_z = 0.20 if fungus or ghost else 0.45
    mesh.stone((0, 0.68, 0), (width, 0.47, 0.61), base, "Chest", 8)
    mesh.stone((0, head_y, head_z), (0.31, 0.30, 0.29), light if armored else base, "Head", 7)
    if ghost:
        mesh.rings(
            [
                (0.08, 0.10, 0.09, 0.14, -0.16),
                (0.53, 0.39, 0.25, 0, -0.04),
                (1.18, 0.41, 0.31, 0, 0),
                (1.51, 0.08, 0.08, -0.06, -0.02),
            ],
            base,
            "Chest",
        )
        mesh.stone((0, 1.07, 0.32), (0.20, 0.15, 0.075), dark, "Head", 6)
    if fungus:
        mesh.rings(
            [
                (1.03, 0.57, 0.49, 0, 0.10),
                (1.14, 0.66, 0.52, 0, 0.10),
                (1.44, 0.29, 0.28, 0, 0.08),
                (1.50, 0.08, 0.08, -0.035, 0.08),
            ],
            light,
            "Head",
            9,
        )
        for x, z in ((-0.24, 0.23), (0.25, 0.13), (0.08, -0.12)):
            mesh.stone((x, 1.35, z), (0.08, 0.045, 0.07), "ivory", "Head", 5)
    if armored:
        mesh.rings(
            [
                (0.66, width + 0.04, 0.59, 0, -0.08),
                (0.88, width + 0.13, 0.65, 0, -0.09),
                (1.12, 0.38, 0.45, 0, -0.11),
                (1.21, 0.14, 0.17, 0, -0.03),
            ],
            dark,
            "Chest",
            8,
        )
        for z in (-0.41, -0.08, 0.22):
            mesh.rod(
                (0, 0.95, z), (0, 1.32 + variant * 0.17, z - 0.09), 0.13, 0.013, light, "Chest", 5
            )
    if slug:
        for i in range(3):
            mesh.stone(
                (0, 0.46 - i * 0.09, -0.49 - i * 0.20),
                (0.35 - i * 0.075, 0.30 - i * 0.06, 0.35),
                base,
                "Root",
            )
        mesh.rod((0, 0.45, -0.69), (0, 0.83, -1.10), 0.14, 0.02, light, "Root", 5)
    for sign, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
        if is_bird or family == "fish":
            mesh.rod(
                (sign * 0.23, 0.91, 0),
                (sign * 0.86, 1.05 + variant * 0.23, -0.12),
                0.22,
                0.018,
                light,
                arm,
                4,
            )
            mesh.rod(
                (sign * 0.33, 0.85, -0.05), (sign * 0.68, 0.77, -0.35), 0.11, 0.015, dark, arm, 4
            )
        else:
            knee = (sign * (width + 0.18), 0.46, 0.20)
            mesh.rod((sign * width * 0.64, 0.72, 0.17), knee, 0.12, 0.085, base, arm)
            mesh.rod(knee, (sign * (width + 0.05), 0.08, 0.41), 0.085, 0.018, light, arm, 5)
        mesh.rod((sign * 0.28, 0.51, -0.24), (sign * 0.37, 0.11, -0.28), 0.13, 0.066, dark, leg)
        mesh.stone((sign * 0.37, 0.08, -0.19), (0.14, 0.08, 0.2), light, leg, 6)
        if armored or slug:
            mesh.rod(
                (sign * 0.20, head_y + 0.16, head_z + 0.11),
                (sign * 0.34, head_y + 0.51 + variant * 0.11, head_z + 0.09),
                0.08,
                0.013,
                "ivory",
                "Head",
                5,
            )
        eye = (sign * 0.142, head_y + 0.055, head_z + 0.25)
        mesh.stone(eye, (0.075, 0.064, 0.049), "ink", "Head", 6)
        mesh.stone(plus(eye, (0, 0.006, 0.033)), (0.031, 0.034, 0.022), "cream", "Head", 5)
    if is_bird:
        mesh.rod(
            (0, head_y - 0.03, head_z + 0.20),
            (0, head_y - 0.1, head_z + 0.51),
            0.115,
            0.007,
            "gold",
            "Head",
            4,
        )
        mesh.rod((0, 1.27, 0.20), (0, 1.56, -0.06), 0.1, 0.014, light, "Head", 5)
    else:
        mesh.stone((0, head_y - 0.09, head_z + 0.23), (0.16, 0.05, 0.05), dark, "Head")
    return [
        (0, 0.48, 0),
        (0, 0.64, 0),
        (0, head_y - 0.18, head_z * 0.75),
        (-0.29, 0.76, 0.03),
        (0.29, 0.76, 0.03),
        (-0.25, 0.48, -0.23),
        (0.25, 0.48, -0.23),
    ]


def slime(mesh, family, theme, variant):
    dark, base, light = theme
    # Low, unbroken belly and an asymmetrical crown distinguish these from jointed crawlers.
    mesh.rings(
        [
            (0, 0.47, 0.38, 0, 0),
            (0.10, 0.61, 0.47, -0.02, 0),
            (0.39, 0.59, 0.46, 0, 0.01),
            (0.68, 0.40, 0.34, 0.06, -0.035),
            (0.78, 0.18, 0.16, 0.10, -0.06),
        ],
        base,
        "Chest",
        18,
        smooth=True,
    )
    mesh.rings(
        [(0.015, 0.47, 0.38, 0, 0), (0.093, 0.615, 0.47, -0.02, 0), (0.15, 0.59, 0.455, -0.02, 0)],
        dark,
        "Root",
        10,
    )
    for sign, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
        mesh.stone((sign * 0.52, 0.18, 0.08), (0.17, 0.15, 0.20), base, arm)
        mesh.stone((sign * 0.28, 0.08, -0.27), (0.25, 0.08, 0.23), dark, leg)
        mesh.stone((sign * 0.145, 0.48, 0.39), (0.076, 0.082, 0.039), "ink", "Head", 7)
        mesh.stone((sign * 0.145 - 0.013, 0.506, 0.421), (0.025, 0.027, 0.012), "cream", "Head", 5)
        mesh.stone((sign * 0.30, 0.31, 0.337), (0.058, 0.027, 0.025), light, "Head", 6)
    mesh.stone((0.02, 0.31, 0.447), (0.063, 0.026, 0.014), dark, "Head", 6)
    mesh.stone((-0.22, 0.58, 0.24), (0.10, 0.035, 0.044), light, "Head", 7)
    if family == "leaf_slime":
        mesh.rod((0.075, 0.71, -0.03), (0.13, 0.99, -0.04), 0.035, 0.023, "moss", "Head", 5)
        mesh.rod(
            (0.09, 0.88, -0.03),
            (-0.18, 1.06 + variant * 0.09, -0.07),
            0.088,
            0.009,
            "leaf",
            "Head",
            4,
        )
        mesh.rod((0.13, 0.96, -0.04), (0.38, 1.08, -0.10), 0.10, 0.009, light, "Head", 4)
    else:
        mesh.rod((0.07, 0.71, -0.01), (0.17, 1.21, -0.09), 0.073, 0.018, "umber", "Head", 5)
        mesh.rod(
            (0.14, 0.97, -0.06),
            (-0.08, 1.13 + variant * 0.12, -0.05),
            0.047,
            0.014,
            "brass",
            "Head",
            5,
        )
        mesh.rod((0.14, 0.92, -0.05), (0.38, 1.08, -0.10), 0.038, 0.012, "brass", "Head", 5)
    return [
        (0, 0.24, 0),
        (0, 0.39, 0),
        (0, 0.58, 0.12),
        (-0.40, 0.28, 0.03),
        (0.40, 0.28, 0.03),
        (-0.24, 0.17, -0.18),
        (0.24, 0.17, -0.18),
    ]


def artifact(mesh, family, theme, variant):
    dark, base, light = theme
    if family == "ship":
        mesh.rings(
            [(0.06, 0.13, 0.42, 0, 0), (0.46, 0.43, 0.85, 0, 0), (0.66, 0.45, 0.91, 0, 0.02)],
            dark,
            "Root",
            8,
        )
        mesh.rings([(0.60, 0.46, 0.91, 0, 0.02), (0.68, 0.46, 0.91, 0, 0.02)], "brass", "Chest", 8)
        mesh.rod((0, 0.64, 0), (0, 1.94, 0), 0.065, 0.041, "umber", "Chest")
        mesh.rod((-0.47, 1.68, 0), (0.47, 1.68, 0), 0.045, 0.045, "gold", "Head")
        mesh.rings(
            [(1.07, 0.36, 0.06, 0, 0.02), (1.31, 0.43, 0.13, 0, 0.07), (1.65, 0.43, 0.05, 0, 0)],
            light,
            "Head",
            6,
        )
        for sign, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
            for z, joint in ((0.32, arm), (-0.35, leg)):
                mesh.rod(
                    (sign * 0.32, 0.59, z), (sign * 0.72, 0.28, z - 0.19), 0.050, 0.083, base, joint
                )
    else:
        mesh.rings(
            [(0, 0.44, 0.42, 0, 0), (0.17, 0.48, 0.45, 0, 0), (0.24, 0.38, 0.37, 0, 0)],
            dark,
            "Root",
            8,
        )
        mesh.rings(
            [(0.26, 0.35, 0.34, 0, 0), (0.87, 0.085, 0.08, 0, 0), (1.51, 0.35, 0.34, 0, 0)],
            light,
            "Chest",
            8,
        )
        mesh.rings([(1.50, 0.44, 0.42, 0, 0), (1.67, 0.48, 0.45, 0, 0)], dark, "Head", 8)
        mesh.stone((0, 1.75, 0), (0.17, 0.13, 0.15), "gold", "Head", 5)
        for sign, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
            for z, joint in ((0.22, arm), (-0.22, leg)):
                mesh.rod((sign * 0.32, 0.18, z), (sign * 0.32, 1.55, z), 0.05, 0.05, base, joint)
        mesh.stone((0, 0.32, 0.015), (0.23, 0.13, 0.21), "cream", "Chest")
    return [
        (0, 0.26, 0),
        (0, 0.65, 0),
        (0, 1.51, 0),
        (-0.30, 0.61, 0.2),
        (0.30, 0.61, 0.2),
        (-0.30, 0.48, -0.2),
        (0.30, 0.48, -0.2),
    ]


def environment(name):
    m = Mesh(charted=name in REGIONS or name in ROOMS)
    if name in REGIONS:
        REGIONS[name](m)
    elif name in ROOMS:
        ROOMS[name](m)
    elif name == "region_floor":
        m.box((0, -0.015, 0), (0.5, 0.015, 0.5), "soil")
    elif name in TOWN:
        TOWN[name](m)
    elif name in ("road", "lane", "arena"):
        # Build individual cross sections, allowing soil to appear between the
        # broken margins. A straight capped rectangle reads as a floating slab.
        along_x = name == "arena"
        count = 38 if along_x else (14 if name == "lane" else 8)
        depth = 0.040 if along_x else 0.025

        def vertex(w, y, t):
            return (t, y, w) if along_x else (w, y, t)

        def breadth(index, side):
            if index in (0, count):
                return 0.452
            return (
                0.443
                + 0.031 * math.sin(index * 1.9 + side * 1.4)
                + 0.018 * math.cos(index * 0.9 + side * 3.0)
            )

        for i in range(count):
            t0, t1 = i / count - 0.5, (i + 1) / count - 0.5
            sides = [
                [vertex(s * breadth(i, s), 0, t0), vertex(s * breadth(i + 1, s), 0, t1)]
                for s in (-1, 1)
            ]
            a, b = sides
            m.face([a[0], a[1], b[1], b[0]], (0, -depth, (t0 + t1) * 0.5), "masonry", "Root")
            for s, (v0, v1) in zip((-1, 1), sides):
                v2, v3 = plus(v1, (0, -depth, 0)), plus(v0, (0, -depth, 0))
                m.face([v0, v1, v2, v3], vertex(0, -depth * 0.5, (t0 + t1) * 0.5), "soil", "Root")
                if (i + s) % 3 == 0:
                    center = vertex(s * 0.482, -0.010, (t0 + t1) * 0.5)
                    # Size in normalized UV space compensates for a long stretched street.
                    radii = (0.006, 0.011, 0.013) if along_x else (0.012, 0.010, 0.018)
                    m.stone(center, radii, "masonry", sides=5)
    elif name in ("floor", "dais", "junction"):
        # Cut the outline in model space. All modules keep the original pick footprint.
        cut_x, cut_z = (0.09, 0.025) if name == "road" else (0.032, 0.095)
        if name == "junction":
            cut_x, cut_z = 0.26, 0.26
        corners = [
            (-0.5 + cut_x, -0.5),
            (0.5 - cut_x, -0.5),
            (0.5, -0.5 + cut_z),
            (0.5, 0.5 - cut_z),
            (0.5 - cut_x, 0.5),
            (-0.5 + cut_x, 0.5),
            (-0.5, 0.5 - cut_z),
            (-0.5, -0.5 + cut_z),
        ]
        depth = {"dais": 0.34, "junction": 0.024, "road": 0.052}.get(name, 0.13)
        base = [(x, -depth, z) for x, z in corners]
        bevel = [(x, -0.014, z) for x, z in corners]
        top = [(x * 0.994, 0, z * 0.994) for x, z in corners]
        inside = (0, -depth / 2, 0)
        m.face(top, inside, "slate", "Root")
        m.face(base, inside, "ink", "Root")
        for i in range(len(corners)):
            j = (i + 1) % len(corners)
            m.face([base[i], base[j], bevel[j], bevel[i]], inside, "slate", "Root")
            m.face([bevel[i], bevel[j], top[j], top[i]], inside, "rock", "Root")
    elif name == "wall":
        for i in range(3):
            m.box(
                (0, 0.19 + i * 0.38, 0),
                (0.61 - i * 0.017, 0.184, 0.21 - i * 0.012),
                "rock" if i % 2 else "slate",
            )
        m.box((0, 1.18, 0), (0.66, 0.075, 0.24), "ash")
    elif name == "pillar":
        m.rings(
            [
                (0, 0.52, 0.52, 0, 0),
                (0.22, 0.56, 0.56, 0, 0),
                (0.4, 0.37, 0.37, 0, 0),
                (2.50, 0.29, 0.29, 0, 0),
                (2.68, 0.43, 0.43, 0, 0),
                (2.83, 0.49, 0.49, 0, 0),
            ],
            "slate",
            sides=8,
        )
        for y, r in ((0.40, 0.39), (2.61, 0.44), (2.83, 0.47)):
            m.rings([(y, r, r, 0, 0), (y + 0.09, r, r, 0, 0)], "brass", sides=8)
    elif name == "torch":
        m.rod((0, 0, 0), (0, 0.24, 0), 0.28, 0.21, "slate")
        m.rod((0, 0.22, 0), (0, 1.30, 0), 0.11, 0.085, "umber")
        m.rings([(1.22, 0.13, 0.13, 0, 0), (1.40, 0.26, 0.26, 0, 0)], "brass")
        m.rings(
            [(1.36, 0.17, 0.17, 0, 0), (1.51, 0.20, 0.17, 0, 0), (1.86, 0.014, 0.014, 0.065, 0)],
            "orange",
        )
        m.rod((0, 1.36, 0.10), (-0.04, 1.68, 0.10), 0.11, 0.008, "cream")
    elif name == "tree":
        m.rod((0, 0, 0), (0.08, 1.92, 0), 0.22, 0.10, "umber")
        for y, dx, dz, r in (
            (1.65, -0.46, 0.1, 0.65),
            (2.05, 0.5, 0, 0.64),
            (2.52, -0.14, -0.02, 0.74),
        ):
            m.rod((0, y - 0.55, 0), (dx, y, dz), 0.10, 0.07, "soil")
            m.stone((dx, y + 0.18, dz), (r, r * 0.9, r * 0.82), "moss" if dx > 0 else "pine")
        m.stone((-0.1, 3.02, -0.06), (0.50, 0.4, 0.42), "leaf")
    elif name == "gate":
        for x in (-1.04, 1.04):
            m.box((x, 1.32, 0), (0.25, 1.32, 0.32), "slate")
            for y in (0.19, 2.49):
                m.box((x, y, 0), (0.32, 0.12, 0.36), "ash")
            m.rod((x, 2.60, 0), (0.48 * x, 3.05, 0), 0.27, 0.23, "rock", 5)
        m.box((0, 3.0, 0), (0.58, 0.205, 0.27), "rock")
        m.stone((0, 3.20, 0.04), (0.23, 0.31, 0.17), "gold", sides=4)
    elif name == "sign":
        m.rod((0, 0, 0), (0, 1.59, 0), 0.09, 0.067, "umber")
        m.box((0, 1.22, 0), (0.36, 0.13, 0.09), "brass")
        m.box((0, 1.22, 0.094), (0.30, 0.084, 0.018), "teal")
        m.stone((0, 1.62, 0), (0.12, 0.12, 0.10), "gold", sides=4)
    elif name == "crystal":
        for x, z, h in ((0, 0, 1.53), (-0.24, 0.04, 0.85), (0.22, -0.04, 1.06)):
            m.rings(
                [
                    (0, 0.13, 0.15, x, z),
                    (0.65 * h, 0.16, 0.18, x, z),
                    (h, 0.014, 0.014, x + 0.055, z),
                ],
                "cyan" if x == 0 else "teal",
                sides=5,
            )
    elif name == "steps":
        for i in range(3):
            height = 0.08 * (i + 1)
            m.box((0, height, -0.14 * i), (0.60, height, 0.48 - 0.14 * i), "slate")
            for j in range(4):
                x = -0.45 + j * 0.30
                m.box(
                    (x, height * 2 + 0.007, -0.14 * i),
                    (0.148, 0.007, 0.478 - 0.14 * i),
                    "rock" if (i + j) % 3 else "steel",
                )
    elif name == "ferns":
        for i in range(9):
            a = math.tau * i / 9
            x, z = 0.40 * math.cos(a), 0.31 * math.sin(a)
            h = 0.24 + 0.09 * (i % 3)
            m.rod(
                (x * 0.19, 0, z * 0.19),
                (x, h, z),
                0.065,
                0.006,
                "moss" if i % 3 else "leaf",
                sides=3,
            )
            m.rod(
                (x * 0.24, 0.035, z * 0.24),
                (x * 0.57, h * 0.91, z * 0.57),
                0.053,
                0.005,
                "pine",
                sides=3,
            )
    elif name == "banner":
        m.rod((0, 0, 0), (0, 2.6, 0), 0.085, 0.067, "slate")
        m.rod((-0.44, 2.49, 0), (0.44, 2.49, 0), 0.055, 0.055, "brass")
        m.rings(
            [
                (1.10, 0.015, 0.015, 0, 0.07),
                (1.41, 0.32, 0.045, 0, 0.07),
                (2.43, 0.32, 0.042, 0, 0.07),
            ],
            "burgundy",
            sides=4,
        )
        m.stone((0, 1.92, 0.105), (0.112, 0.25, 0.039), "gold", sides=4)
    elif name == "rock":
        m.stone((0, 0.32, 0), (0.58, 0.32, 0.4), "rock", sides=6)
        m.stone((0.39, 0.15, 0.12), (0.27, 0.15, 0.30), "slate")
    elif name == "ring":
        for i in range(40):
            a, b = i * math.tau / 40, (i + 1) * math.tau / 40
            quad = [
                (r * math.cos(t), 0, r * math.sin(t))
                for r, t in ((0.47, a), (0.50, a), (0.5, b), (0.47, b))
            ]
            m.face(quad, (0, -1, 0), "white", "Root")
    else:
        raise ValueError(f"Unknown prop {name}")
    return m


def bone_motion(action, bone, t, size):
    wave = math.sin(t * math.tau)
    peak = math.sin(t * math.pi)
    side = -1 if bone.endswith("L") else 1
    offset = (0, 0, 0)
    rot = (0, 0, 0)
    if action == "Idle":
        if bone == "Chest":
            rot = (2 * wave, 3 * wave, 0)
            offset = (0, 0.025 * wave * size, 0)
        elif bone.startswith("Arm"):
            rot = (-3 * wave, 0, side * 2 * wave)
    elif action == "Walk":
        if bone.startswith(("Arm", "Leg")):
            rot = (side * wave * (28 if bone.startswith("Leg") else -22), 0, 0)
        if bone == "Root":
            offset = (0, 0.045 * abs(wave) * size, 0)
    elif action == "Death":
        if bone == "Root":
            rot = (-71 * t, 0, 14 * t)
            offset = (0, -0.35 * t * size, 0)
        elif bone.startswith("Arm"):
            rot = (18 * t, 0, -side * 28 * t)
        elif bone == "Head":
            rot = (29 * t, 0, 0)
    elif action == "Hit":
        if bone in ("Head", "Chest"):
            rot = (-25 * peak, 7 * peak, 3 * peak)
        if bone.startswith("Arm"):
            rot = (-32 * peak, 0, -side * 15 * peak)
    elif action == "MeleeAttack":
        # Two different twisting poses create a visible backswing then contact.
        wind = max(0, math.sin(t * math.tau))
        strike = max(0, -math.sin(t * math.tau))
        if bone == "Chest":
            rot = (-12 * wind + 22 * strike, -32 * wind + 36 * strike, 0)
        if bone == "ArmL":
            rot = (-80 * wind + 68 * strike, 23 * wind, -20 * wind + 34 * strike)
        if bone == "ArmR":
            rot = (-22 * wind + 16 * strike, 0, 13 * peak)
    elif action == "RangedOrMagicAttack":
        if bone == "Chest":
            rot = (12 * peak, -28 * peak, 0)
        if bone.startswith("Arm"):
            rot = (-75 * peak, side * 9 * peak, side * 10 * peak)
    elif action == "Defend":
        if bone == "Chest":
            rot = (19 * peak, 20 * peak, 0)
        if bone.startswith("Arm"):
            rot = (-58 * peak, side * 26 * peak, -side * 21 * peak)
        if bone == "Root":
            offset = (0, -0.115 * peak * size, 0)
    elif action in ("BuffPower", "Victory", "SkillCast"):
        if bone.startswith("Arm"):
            elevation = {"BuffPower": 80, "Victory": 111, "SkillCast": 38}[action]
            rot = (-28 * peak, 0, side * elevation * peak)
        if bone == "Chest":
            rot = (-16 * peak, 16 * wave if action == "SkillCast" else 0, 0)
        if bone == "Root":
            offset = (0, 0.068 * peak * size, 0)
    return offset, rot


def animation(name, duration, local, factor, mesh):
    tracks = []
    for bone in BONES:
        keys = []
        intervals = max(4, round(duration * (60 if name == "Idle" else 30)))
        for i in range(intervals + 1):
            t = i / intervals
            shift, rotation = bone_motion(name, bone, t, factor)
            delta, angles, scale = secondary(mesh.kind, mesh.variation, name, bone, t)
            keys.append(
                {
                    "keytime": clean(t),
                    "rotation": quat(*plus(rotation, angles)),
                    "translation": [
                        clean(x) for x in plus(plus(local[bone], shift), times(delta, factor))
                    ],
                    "scale": [clean(x) for x in scale],
                }
            )
        if all(
            (k["rotation"], k["translation"], k["scale"])
            == (keys[0]["rotation"], keys[0]["translation"], keys[0]["scale"])
            for k in keys
        ):
            keys = [keys[0], keys[-1]]
        tracks.append({"boneId": bone, "keyframes": keys})
    return {"id": name, "length": duration, "bones": tracks}


def bundle(mesh, texture, size=1, pivots=None, clips=None, planar_uv=False):
    channels = [("POSITION", 3), ("NORMAL", 3), ("TEX_COORD", 2)]
    if pivots:
        channels += [("BLEND_WEIGHT", 4), ("BLEND_INDEX", 4)]
    attribs = [
        {"size": s, "type": "GL_FLOAT", "attribute": "VERTEX_ATTRIB_" + name}
        for name, s in channels
    ]
    vertices = []
    for point, normal, uv, bone in mesh.vertices:
        if texture in ("region_materials.jpg", "figure_materials.jpg"):
            col, face_u = divmod(uv[0] * ATLAS_COLUMNS, 1)
            slot = int(col)
            uv = ((slot % 8 + face_u) / 8, 1 - (slot // 8 + 1 - uv[1]) / 8)
        if planar_uv:
            uv = (point[0] + 0.5, point[2] + 0.5) if normal[1] > 0.68 else (0.012, 0.014)
            if planar_uv == "region_floor":
                uv = tuple(c * 8 for c in uv)
            if planar_uv in ("road", "junction"):
                # Short dynamic pieces occupy one square of the longer lane image.
                uv = (uv[0], 0.30 + uv[1] / 3)
        vertices.extend(clean(v) for v in (*times(point, size), *normal, *uv))
        if pivots:
            other, mix = skin(point, bone, mesh.kind)
            vertices.extend(
                (clean(1 - mix), clean(mix), 0, 0, BONES.index(bone), BONES.index(other), 0, 0)
            )
    data = {
        "attributes": attribs,
        "vertices": vertices,
        "parts": [{"id": "surface", "type": "TRIANGLES", "indices": mesh.indices}],
    }
    part = {"meshpartid": "surface", "materialid": "atlas", "uvMapping": [[0]]}
    nodes = [{"id": "Figure", "skeleton": False, "transform": matrix(), "parts": [part]}]
    animations = []
    if pivots:
        world = {bone: times(p, size) for bone, p in zip(BONES, pivots)}
        local = {
            bone: sub(p, world[PARENT[bone]]) if bone in PARENT else p for bone, p in world.items()
        }
        joints = {
            bone: {"id": bone, "skeleton": True, "transform": matrix(local[bone])} for bone in BONES
        }
        for child, parent in PARENT.items():
            joints[parent].setdefault("children", []).append(joints[child])
        nodes.append(joints["Root"])
        part["bones"] = [
            {"node": bone, "transform": matrix(times(world[bone], -1))} for bone in BONES
        ]
        for k, c in clips.items():
            duration = c["duration"]
            if k == "Idle":
                cadence = 1.44 if mesh.kind in {"golem", "ship", "titan", "hourglass"} else 1.08
                duration = round(duration * cadence * (0.94 + 0.19 * mesh.variation), 4)
            take = animation(k, duration, local, size, mesh)
            take["id"] = c.get("take", k)
            animations.append(take)
    material = {
        "id": "atlas",
        "ambient": [1, 1, 1],
        "diffuse": [1, 1, 1],
        "emissive": [0, 0, 0],
        "opacity": 1,
        "specular": [0, 0, 0],
        "shininess": 1,
        "textures": [
            {
                "id": "palette",
                "filename": texture,
                "type": "DIFFUSE",
                "wrapModeU": "CLAMP",
                "wrapModeV": "CLAMP",
            }
        ],
    }
    result = {
        "version": "0.3",
        "id": "",
        "meshes": [data],
        "materials": [material],
        "nodes": nodes,
        "animations": animations,
    }
    return json.dumps(result, separators=(",", ":")).encode("ascii") + b"\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check", action="store_true", help="verify tracked files against their source"
    )
    args = parser.parse_args()
    registry = json.loads((RESOURCE / "registry.json").read_text(encoding="utf-8"))

    def emit(path, data):
        if args.check:
            if not path.is_file() or path.read_bytes() != data:
                raise SystemExit(f"Model output is stale: {path}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

    for kind in ("actors", "props"):
        emit(RESOURCE / kind / "palette.png", material_atlas(COLORS, ATLAS_COLUMNS))
    for actor_id, spec in registry["actors"].items():
        if "style" not in spec:  # Imported FBX/C3B assets are maintained by their artist.
            continue
        kind = spec["style"]
        if kind in ("hero", "ally", "bandit", "knight", "golem", "mage", "queen"):
            builder = humanoid
        elif kind == "sandworm":
            builder = sandworm
        elif kind in ("ship", "hourglass"):
            builder = artifact
        elif kind in ("leaf_slime", "twig_slime"):
            builder = slime
        else:
            builder = creature
        variant = (zlib.crc32(actor_id.encode()) % 101) / 100.0
        mesh = ActorMesh(kind, variant)
        theme = registry["palettes"][spec["palette"]]
        pivots = articulation(kind, builder(mesh, kind, theme, variant))
        if kind != "sandworm":
            decorate(mesh, kind, theme, variant, actor_id)
            tooling(mesh, kind, theme)
        details(mesh, actor_id)
        extent = max(v[0][1] for v in mesh.vertices)
        clips = {
            k: {**clip, **spec.get("clips", {}).get(k, {})} for k, clip in registry["clips"].items()
        }
        emit(
            RESOURCE.parent / spec["model"],
            bundle(mesh, "figure_materials.jpg", spec["height"] / extent, pivots, clips),
        )
    for key, path in registry["props"].items():
        if key in ("floor", "road", "lane", "arena", "junction", "dais", "region_floor"):
            external = {
                "floor": "earth_albedo.png",
                "region_floor": "grove_ground.jpg",
                "arena": "courtyard_albedo.png",
                "road": "lane_albedo.png",
                "lane": "lane_albedo.png",
                "junction": "lane_albedo.png",
            }
            texture = external.get(key, key + ".png")
            if key in external:
                if not (RESOURCE / "props" / texture).is_file():
                    raise FileNotFoundError(f"Missing landscape texture: {texture}")
            else:
                emit(RESOURCE / "props" / texture, boss_mosaic())
            emit(RESOURCE.parent / path, bundle(environment(key), texture, planar_uv=key))
        elif (
            key in TOWN
            or key in REGIONS
            or key in ROOMS
            or key
            in (
                "pillar",
                "torch",
                "tree",
                "gate",
                "sign",
                "crystal",
                "steps",
                "rock",
                "wall",
                "ring",
                "ferns",
                "banner",
            )
        ):
            texture = "region_materials.jpg" if key in REGIONS or key in ROOMS else "palette.png"
            emit(RESOURCE.parent / path, bundle(environment(key), texture))
        elif not (RESOURCE.parent / path).is_file():
            raise FileNotFoundError(f"Missing imported prop {key}: {path}")
    print(
        f"{len(registry['actors'])} actors, {len(registry['clips'])} takes per actor, "
        f"{len(registry['props'])} architectural modules"
    )


if __name__ == "__main__":
    main()
