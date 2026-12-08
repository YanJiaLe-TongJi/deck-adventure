"""Continuous cutaway terrain; road and river boundaries are part of the ground mesh."""

import math
import random
from functools import lru_cache
from math import sin, cos, pi

import numpy as np
from scipy.interpolate import make_interp_spline
from shapely import constrained_delaunay_triangles, get_parts
from shapely.affinity import scale
from shapely.geometry import Point, Polygon, LineString
from shapely.ops import unary_union

from buildings import STONE


def curve(points):
    coords = np.array(points)
    dist = np.r_[0, np.cumsum(np.linalg.norm(np.diff(coords, axis=0), axis=1))]
    return LineString(
        make_interp_spline(dist, coords, k=min(2, len(points) - 1))(
            np.linspace(0, dist[-1], max(3, round(dist[-1] / 1.25)))
        )
    )


def oval(x, z, rx, rz):
    return scale(Point(x, z).buffer(1, quad_segs=15), rx, rz, origin=(x, z))


EDGE = Polygon(
    [
        (-8, 48),
        (-23, 45),
        (-32, 41),
        (-42, 35),
        (-46, 26),
        (-44, 14),
        (-48, 4),
        (-47, -11),
        (-45, -24),
        (-41, -34),
        (-38, -42),
        (-30, -48),
        (-21, -51),
        (-9, -53),
        (1, -55),
        (10, -60),
        (21, -65),
        (29, -64),
        (37, -58),
        (42, -50),
        (43, -36),
        (43, -25),
        (46, -16),
        (44, -7),
        (47, 2),
        (45, 15),
        (42, 25),
        (37, 33),
        (29, 39),
        (18, 42),
        (9, 47),
        (2, 50),
    ]
)
MAIN_RIVER = curve(
    [
        (-35.8, -32),
        (-35.7, -25),
        (-35, -16),
        (-34, -5),
        (-30, 2),
        (-24, 6.7),
        (-14, 8),
        (-4, 7.9),
        (4, 7.1),
        (12, 6.0),
        (19, 5.6),
    ]
)
BACKWATER = curve([(-54, 28), (-45, 24), (-37, 20), (-32, 16), (-28, 12), (-24, 6.7)])
WATER = unary_union([MAIN_RIVER.buffer(2.88, quad_segs=4), BACKWATER.buffer(1.35, quad_segs=4)])
WATERLINE = WATER.boundary
PAVED = oval(10.4, -31.5, 13.6, 9.0)
YARD = oval(-0.4, 22.8, 10.6, 6.9)
TOWN = Polygon(
    [
        (-31, -1),
        (-26, -1),
        (-21, -3.4),
        (-16, 0.2),
        (-8, 0.7),
        (0, 0.4),
        (11, 0.2),
        (19, -0.4),
        (26, -5.5),
        (32, -11.5),
        (36, -16.5),
        (34, -26),
        (32, -37),
        (24, -41.8),
        (15, -42),
        (-1, -38.5),
        (-12, -36),
        (-20, -28),
        (-29, -18),
        (-32, -10),
    ]
)
FIELD = Polygon(
    [
        (-29, 30),
        (-24, 24.6),
        (-16, 24.4),
        (-11, 26.7),
        (-10.3, 31.6),
        (-13.4, 34.0),
        (-22, 34.2),
        (-27.6, 33),
    ]
)
# The three approaches meet again inside the settlement, with two lateral streets.
LANES = [
    (
        4.1,
        [
            (0, 50),
            (0, 43),
            (0.8, 34),
            (3.5, 28),
            (3.3, 20),
            (3, 12.8),
            (3, 1.4),
            (3, -3),
            (4.3, -9.0),
            (6.7, -14.5),
            (6.5, -19),
            (8, -23),
            (9, -26),
            (10.4, -31.5),
        ],
    ),
    (
        2.9,
        [
            (0, 43),
            (-8, 39),
            (-18, 37),
            (-27, 36),
            (-34, 31),
            (-36.8, 25.4),
            (-37, 20),
            (-37.2, 14.7),
            (-32.7, 10.8),
            (-27.8, 7.0),
            (-24.9, 1.4),
            (-24, -5.0),
            (-22, -12),
            (-17, -17.4),
            (-13, -22),
            (-7, -25.5),
            (-1, -28),
            (4, -30),
            (10.4, -31.5),
        ],
    ),
    (
        3.2,
        [
            (0.8, 34),
            (11, 33),
            (19, 29.7),
            (29, 25),
            (34.1, 19),
            (36, 11),
            (35.5, 1.8),
            (35, -4.4),
            (32, -10),
            (29, -15.6),
            (27.6, -21.5),
            (25, -26),
            (21, -29),
            (10.4, -31.5),
        ],
    ),
    (2.15, [(-24, -5), (-17, -5.9), (-10, -9.5), (-3, -9), (4.3, -9)]),
    (2.25, [(6.7, -14.5), (12, -16), (18, -16.1), (23, -15.2), (29, -15.6)]),
    (
        2.55,
        [
            (10.4, -31.5),
            (16.5, -35),
            (20, -40.6),
            (20.8, -45.6),
            (18.2, -49.6),
            (19, -55),
            (23, -60),
            (28, -66),
        ],
    ),
    (
        2.2,
        [
            (11, 33),
            (14.8, 26),
            (14.0, 20),
            (13.8, 16),
            (19.2, 12.4),
            (22.7, 7.6),
            (23.2, 3.0),
            (21.5, -1.6),
            (20.6, -6),
            (23, -15.2),
        ],
    ),
]
ROADS = unary_union([curve(pts).buffer(w / 2, quad_segs=4) for w, pts in LANES] + [YARD])


def smooth(t):
    t = max(0, min(1, t))
    return t * t * (3 - 2 * t)


def dry_height(x, z):
    town = 5.7 * smooth((1 - z) / 34)
    rise = 1.7 * math.exp(-(((x - 27) / 11) ** 2) - ((z - 15) / 12) ** 2)
    roll = (
        0.36 * sin(x * 0.27 + z * 0.12) + 0.30 * cos(z * 0.31 - x * 0.09) + 0.14 * sin(0.50 * x)
    ) * (0.16 + 0.84 * smooth((abs(x + 1) + abs(z - 24) - 10) / 12))
    base = 1.42 + town + rise + roll
    # The plaza has a raised masonry edge and paved stairs on three approaches.
    plaza = ((x - 10.4) / 14.2) ** 2 + ((z + 31.5) / 9.6) ** 2
    base = 6.05 + (base - 6.05) * smooth((plaza - 1.0) / 0.55)
    if z < -34:
        rear = smooth((-z - 34) / 5.3) * (1 - smooth((abs(x - 14) - 12) / 6))
        base += (7.48 - base) * rear
    # Valleys between the angular summits remain physically open above the exit.
    peaks = [
        (-32, -38, 11, 15, 13),
        (-22, -46, 15, 13, 10),
        (-9, -48, 20, 15, 12),
        (1, -50, 15, 12, 12),
        (9, -51, 12, 9, 9),
        (29, -51, 17, 12, 12),
        (37, -44, 14, 10, 12),
        (30, -60, 13, 9, 8),
        (14, -59, 10, 9, 8),
    ]
    peak = 0
    for cx, cz, h, rx, rz in peaks:
        dx, dz = (x - cx) / rx, (z - cz) / rz
        d = math.hypot(dx, dz)
        a = math.atan2(dz, dx)
        peak = max(
            peak, h * max(0, 1 - d * (0.90 + 0.15 * sin(3 * a + 0.4) + 0.11 * sin(5 * a + 1.1)))
        )
    return base + 0.49 * peak * smooth((-z - 39.4) / 5.6)


@lru_cache(maxsize=200000)
def ground(x, z):
    p = Point(x, z)
    d = WATERLINE.distance(p) if WATER.contains(p) else WATER.distance(p)
    if WATER.contains(p):
        return -0.50 - min(1.12, d * 0.69)
    return -0.50 + (dry_height(x, z) + 0.50) * smooth(d / 1.48)


def triangles(shape):
    if shape.is_empty or shape.area < 1e-7:
        return
    if shape.geom_type != "Polygon":
        if hasattr(shape, "geoms"):
            for part in shape.geoms:
                yield from triangles(part)
        return
    if len(shape.exterior.coords) == 4 and not shape.interiors:
        yield list(shape.exterior.coords)[:3]
    else:
        for tri in get_parts(constrained_delaunay_triangles(shape)):
            if tri.area > 1e-7:
                yield list(tri.exterior.coords)[:3]


def make_land(scene):
    grass = scene.world("Terrain and cutaway")
    water = scene.world("Glacial water")
    rng = random.Random(4581)
    layers = []
    remaining = EDGE
    for name, p in [
        ("water", WATER),
        ("shore", WATER.buffer(0.65)),
        ("bank", WATER.buffer(1.45)),
        ("square", PAVED),
        ("tracks", ROADS),
        ("verge", ROADS.buffer(0.37)),
        ("town", TOWN),
        ("grain", FIELD),
    ]:
        layers.append((name, remaining.intersection(p)))
        remaining = remaining.difference(p)
    layers.append(("grass", remaining))
    for _, p in layers:
        assert p.is_valid
    grasscols = ("989f58", "99a85b", "98a65a", "9eaa59", "93a358")
    trackcols = ("dcb477", "dfb77d", "d8ae73", "dbb478")
    rockcols = ("898495", "948fa0", "8e8794", "807e91")
    snowcols = ("e1e7ee", "edf0f1", "d8e1eb", "e7ebef")
    edge_points = set(EDGE.exterior.coords)
    points = {}
    for j in range(63):
        for i in range(51):
            points[i, j] = (
                -52 + i * 2.12 + 0.63 * (j % 2) + rng.uniform(-0.48, 0.48),
                -69 + j * 2.05 + rng.uniform(-0.46, 0.46),
            )
    for j in range(62):
        for i in range(50):
            a, b, c, d = (points[k] for k in [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)])
            for corners in ((a, b, c), (a, c, d)):
                cell = Polygon(corners)
                if not EDGE.intersects(cell):
                    continue
                for role, area in layers:
                    if not area.intersects(cell):
                        continue
                    for tri in triangles(cell if area.covers(cell) else cell.intersection(area)):
                        pts = [(x, ground(x, z), z) for x, z in tri]
                        x = sum(p[0] for p in pts) / 3
                        y = sum(p[1] for p in pts) / 3
                        z = sum(p[2] for p in pts) / 3
                        for tx, tz in tri:
                            if EDGE.exterior.distance(Point(tx, tz)) < 1e-7:
                                edge_points.add((tx, tz))
                        if role == "water":
                            grass.top(pts, "507e79")
                            shallow = WATERLINE.distance(Point(x, z)) < 0.82
                            water.top(
                                [(tx, -0.34, tz) for tx, _, tz in pts],
                                rng.choice(
                                    ("74b5ac", "7bbab0", "80bcb1")
                                    if shallow
                                    else ("4f9d9c", "55a3a0", "549f9e", "539e9f")
                                ),
                            )
                        elif role == "square":
                            grass.top(pts, "a69686")
                        elif role == "tracks":
                            grass.top(
                                pts,
                                rng.choice(("c2c8cc", "cdd0d0", "c2c6c6"))
                                if z < -41.5
                                else rng.choice(trackcols)
                                if z > 1
                                else rng.choice(("c4b6a0", "c7b8a2", "c3b39d")),
                            )
                        elif role == "verge":
                            grass.top(
                                pts,
                                rng.choice(("c5ab74", "c2a975", "c3af7c")) if z > 0 else "b1a38e",
                            )
                        elif role == "town":
                            grass.top(pts, rng.choice(("aea58e", "b1a58d", "afa38d", "b2a891")))
                        elif role == "shore":
                            grass.top(pts, rng.choice(("a9a591", "a7a48b", "b4ad98")))
                        elif role == "bank":
                            grass.top(pts, rng.choice(("97a568", "a4aa70", "9da772")))
                        elif role == "grain":
                            grass.top(pts, "dcaa54")
                        else:
                            if y > 11.0 + 0.55 * sin(x * 0.6) + 0.68 * cos(
                                z * 0.5
                            ) or z < -48 + 0.8 * sin(x * 0.9):
                                colors = snowcols
                            elif y > 8.9 + 0.65 * sin(x * 0.4):
                                colors = rockcols
                            elif y < 0.30:
                                colors = ("a69f84", "a3a187", "b1aa8c")
                            else:
                                colors = grasscols
                            grass.top(pts, rng.choice(colors))
    # Reuse the actual top-edge intersection vertices so the faceted skirt meets the surface.
    line = EDGE.exterior
    ring = []
    for p in sorted(edge_points, key=lambda p: line.project(Point(p))):
        if not ring or math.dist(p, ring[-1]) > 1e-5:
            ring.append(p)
    lower = []
    for x, z in ring:
        ground_y = ground(x, z)
        lower.append(
            [
                (x, ground_y, z),
                (x * 1.002, ground_y - 0.35, z * 1.002),
                (x * 0.993, -1.72 + 0.22 * sin(0.39 * x + 0.31 * z), z * 0.993),
                (x * 0.959, -4.6 + 0.30 * sin(0.31 * x - 0.18 * z), z * 0.959),
                (x * 0.945, -5.60, z * 0.945),
            ]
        )
    for i, col in enumerate(lower):
        nxt = lower[(i + 1) % len(lower)]
        for j, colors in enumerate(
            [
                ("9c9a59", "989457"),
                ("a48460", "b39268", "a98e66"),
                ("8c7364", "967c6a", "9e826d"),
                ("7e6a61", "897364"),
            ]
        ):
            for tri in ([col[j], nxt[j], col[j + 1]], [nxt[j], nxt[j + 1], col[j + 1]]):
                grass.face(tri, (0, tri[0][1], 0), rng.choice(colors))
    for tri in triangles(Polygon([(col[-1][0], col[-1][2]) for col in lower])):
        grass.face([(x, -5.6, z) for x, z in tri], (0, -4, 0), "796957")


def plaza_tiles(m):
    rng = random.Random(617)
    cx, cz = 10.4, -31.5
    mats = ("cbbba9", "d2bdac", "c7b5a6", "d0c0ae", "cdb8a8", "d7c4b1")
    # The terrace is a single solid including the entire perimeter and undercroft.
    outer = [
        (cx + 13.62 * cos(i * pi / 60), 7.484, cz + 9.01 * sin(i * pi / 60)) for i in range(120)
    ]
    m.prism(outer, (0, -2.60, 0), "ad9c8d", "9a8b7d")
    for lo, hi in [(34, 75), (108, 156), (-30, 3)]:
        count = round((hi - lo) / 3.8)
        for j in range(3):
            for i in range(count):
                a, b = map(
                    math.radians,
                    (lo + (hi - lo) * (i + 0.012) / count, lo + (hi - lo) * (i + 0.988) / count),
                )
                y = 7.78 + 0.28 * j
                corners = [
                    (cx + rx * cos(t), y, cz + rz * sin(t))
                    for rx, rz, t in [
                        (13.56, 9.0, a),
                        (13.56, 9.0, b),
                        (13.04, 8.48, b),
                        (13.04, 8.48, a),
                    ]
                ]
                m.prism(corners, (0, -0.266, 0), STONE[(i + j * 3) % 5])
                if j == 2 and i % 4 == 0:
                    m.prism([(x, y + 0.29, z) for x, _, z in corners], (0, -0.29, 0), "d1bea5")
    for j in range(3):
        for i in range(78):
            a, b = (i + j * 0.5) * 2 * pi / 78, (i + 1 + j * 0.5) * 2 * pi / 78
            top = 7.47 - j * 0.42
            pts = [
                (cx + 13.70 * cos(a), top, cz + 9.09 * sin(a)),
                (cx + 13.70 * cos(b), top, cz + 9.09 * sin(b)),
                (cx + 13.46 * cos(b), top, cz + 8.85 * sin(b)),
                (cx + 13.46 * cos(a), top, cz + 8.85 * sin(a)),
            ]
            m.prism(pts, (0, -0.406, 0), STONE[(i * 3 + j) % 5])
    for row in range(17):
        a, b = row / 17, (row + 1) / 17
        count = max(8, round(b * 83))
        for i in range(count):
            lo, hi = (
                (i + row * 0.31 + 0.023) * 2 * pi / count,
                (i + 1 + row * 0.31 - 0.023) * 2 * pi / count,
            )

            def p(r, t):
                return (cx + 13.48 * r * cos(t), 7.51, cz + 8.87 * r * sin(t))

            poly = [p(a + 0.0013, lo), p(b - 0.0013, lo), p(b - 0.0013, hi), p(a + 0.0013, hi)]
            m.top(poly, rng.choice(mats))
