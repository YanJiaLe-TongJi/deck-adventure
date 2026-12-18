"""Build the complete Chapter 1 model, with the survey and encounter cameras.

Requires Python, NumPy, SciPy, Shapely 2.1+, Pillow and embreex.
Run from the repository root: python tools/valley/settlement.py art/chapter1/alpine-valley.glb
"""

import argparse
import math
import random
from pathlib import Path
from math import sin, cos, pi

from shapely.geometry import Point, Polygon, LineString, MultiPoint
from shapely.ops import unary_union

from buildings import assets, STONE, stair
from layout import Survey, TARGET, DIRECTION, HEIGHT
from finish import material_groups, ambient
from geometry import Scene, Solid
from landscape import (
    ground,
    curve,
    EDGE,
    WATER,
    WATERLINE,
    FIELD,
    ROADS,
    YARD,
    PAVED,
    LANES,
    MAIN_RIVER,
    BACKWATER,
    make_land,
    plaza_tiles,
)


def blob(m, x, y, z, rx, ry, rz, colors, seed):
    rng = random.Random(seed)
    rows = []
    for level, rad in [(-0.86, 0.47), (-0.42, 0.91), (0.24, 1), (0.77, 0.62)]:
        ring = []
        for i in range(8):
            a = 2 * pi * i / 8 + level * 0.36
            s = rad * rng.uniform(0.84, 1.15)
            ring.append(
                (
                    x + rx * s * cos(a),
                    y + ry * (level + rng.uniform(-0.10, 0.10)),
                    z + rz * s * sin(a),
                )
            )
        rows.append(ring)
    for k, row in enumerate(rows):
        for i in range(8):
            j = (i + 1) % 8
            if k == 0:
                m.face([(x, y - ry, z), row[i], row[j]], (x, y, z), colors[0])
            if k == 3:
                m.face(
                    [(x + 0.10 * rx, y + ry, z), row[i], row[j]], (x, y, z), rng.choice(colors[1:])
                )
            else:
                nxt = rows[k + 1]
                for tri in [[row[i], row[j], nxt[i]], [row[j], nxt[j], nxt[i]]]:
                    m.face(tri, (x, y, z), rng.choice(colors[:2] if k == 0 else colors))


def plants(scene):
    for kind in ("Orchard tree", "River willow", "Mountain fir"):
        scene.parts[kind] = m = Solid()
        if kind == "Mountain fir":
            m.rod((0, -0.3, 0), (0.08, 4.9, 0), 0.30, 0.09, "78614a")
            for i in range(4):
                lo = 0.62 + i * 1.02
                r = 1.65 - i * 0.28
                m.rings(
                    [
                        (lo, r * 0.60, r * 0.60, 0.04, 0),
                        (lo + 0.18, r, r, 0, 0),
                        (lo + 1.87, r * 0.045, r * 0.045, -0.08 * i, 0.04 * i),
                    ],
                    ("536b58", "607d5c", "70885e", "829969")[i],
                    sides=8,
                    angle=0.41 * i,
                )
            continue
        willow = kind == "River willow"
        m.rod((0, -0.45, 0), (0.19, 1.46, 0.1), 0.42, 0.32, "776144")
        m.rod((0.19, 1.46, 0.1), (-0.05, 3.49, 0), 0.32, 0.15, "876c46")
        colors = (
            ("798f4c", "8ba050", "9da857", "adb85e")
            if willow
            else ("69884f", "7b9851", "8ea44f", "9faf59")
        )
        for i in range(7):
            a = i * 2 * pi / 7
            rad = (1.3 if willow else 0.95) if i else 0.32
            x, z = rad * cos(a), rad * sin(a)
            h = 3.28 + (0.74 if i == 0 else 0.39 * sin(i * 2.7)) + (1.15 if willow else 0)
            m.rod((0.12, 1.35, 0.09), (x, h - 0.12, z), 0.17, 0.085, "8b7049")
            blob(m, x, h, z, 1.18, 1.52 if willow else 1.04, 1.13, colors, 92 + i)
            if willow:
                for j in range(7):
                    t = a - 1.03 + j * 0.34
                    end = (x + 0.86 * cos(t), h - 0.23, z + 0.86 * sin(t))
                    length = 1.1 + 0.85 * (0.5 + 0.5 * sin(j * 7 + i))
                    m.rings(
                        [
                            (
                                end[1] - length,
                                0.025,
                                0.035,
                                end[0] + 0.11 * cos(t),
                                end[2] + 0.11 * sin(t),
                            ),
                            (
                                end[1] - length * 0.47,
                                0.17,
                                0.20,
                                end[0] + 0.14 * cos(t),
                                end[2] + 0.14 * sin(t),
                            ),
                            (
                                end[1] + 0.33,
                                0.22,
                                0.25,
                                end[0] - 0.11 * cos(t),
                                end[2] - 0.11 * sin(t),
                            ),
                        ],
                        ("a8b651", "b2be57", "a2af50", "94a64f")[(i + j) % 4],
                        sides=5,
                    )
            else:
                for j in range(3):
                    t = a - 0.85 + 0.71 * j
                    m.stone(
                        (x + 1.04 * cos(t), h - 0.20 + 0.15 * (j % 2), z + 1.02 * sin(t)),
                        (0.13, 0.14, 0.13),
                        ("bb663f", "cb7846", "a85837")[(i + j) % 3],
                        sides=6,
                    )


def place(scene, kind, name, x, z, angle=0, scale=1, y=None):
    scene.put(kind, name, x, ground(x, z) if y is None else y, z, angle, scale)


def fence(m, points):
    path = curve(points)
    n = max(1, round(path.length / 1.75))
    previous = None
    for i in range(n + 1):
        p = path.interpolate(i / n, normalized=True)
        x, z = p.x, p.y
        y = ground(x, z)
        m.box((x, y + 0.43, z), (0.102, 0.59, 0.103), "957047")
        m.rings(
            [(y + 1.02, 0.14, 0.14, x, z), (y + 1.16, 0.01, 0.01, x, z)],
            "bd925c",
            sides=4,
            angle=pi / 4,
        )
        if previous:
            for h in (0.36, 0.79):
                a, b, c = previous
                m.rod((a, b + h, c), (x, y + h, z), 0.084, 0.08, "b48b54", sides=5)
        previous = (x, y, z)


def docks(m):
    for i in range(28):
        x = -39.3 + (i - 13.5) * 0.30
        m.box((x, 1.43, 15.7), (0.145, 0.14, 1.78), "b78d5e" if i % 3 else "a97b4f")
    for x in (-43.05, -39.3, -35.55):
        for z in (14.05, 17.35):
            m.rod((x, -1.85, z), (x, 1.75, z), 0.20, 0.16, "866341")
    for x, z in [(-40, 15), (-39, 15), (-40, 16)]:
        m.box((x, 1.97, z), (0.43, 0.40, 0.39), "b5864d")
        for dx in (-0.33, 0.33):
            m.box((x + dx, 1.98, z + 0.40), (0.045, 0.36, 0.024), "d0a567")
    for x in (-42.1, -41.42):
        m.box((x, 3.05, 16.55), (0.10, 1.50, 0.14), "84603e")
    m.rod((-42.2, 4.57, 16.6), (-39.2, 4.95, 17.4), 0.14, 0.12, "a47a48")
    m.rod((-41.7, 3.49, 16.6), (-40.3, 4.77, 17.0), 0.11, 0.09, "946c41")
    m.rod((-39.38, 4.86, 17.39), (-39.38, 2.37, 17.39), 0.029, 0.029, "675944")
    for x, z in [(-39.38, 17.39), (-41.8, 15.9)]:
        y = 2.39 if x > -40 else 1.57
        m.rings(
            [(y, 0.27, 0.27, x, z), (y + 0.37, 0.35, 0.35, x, z), (y + 0.71, 0.28, 0.28, x, z)],
            "ab8152",
            sides=12,
        )
        for dy in (0.16, 0.55):
            m.rings(
                [(y + dy, 0.335, 0.335, x, z), (y + dy + 0.045, 0.338, 0.338, x, z)],
                "655e52",
                sides=12,
            )


def install(scene):
    plants(scene)
    assets(scene)
    m = scene.world("Fences and landing")
    docks(m)
    for path in [
        [(-29, 29.8), (-24, 24.4), (-16, 24.1), (-11.1, 26.3)],
        [(-10.3, 31.6), (-13.3, 34.4), (-22, 34.7), (-27.7, 33.5), (-29, 32)],
        [(-9.1, 25.3), (-8.2, 27.0), (-6.6, 28.3)],
        [(6.4, 18), (9.0, 17.3), (11.2, 17.2)],
        [(9.8, 28.5), (13, 27.5), (16, 26.8)],
        [(20.3, 24), (25.5, 22.5), (29.1, 19.8)],
        [(29, 18), (30.5, 13.4), (30.9, 10)],
        [(17.9, 23.8), (16.5, 19), (15.5, 16)],
    ]:
        fence(m, path)
    for kind, name, x, z, angle, s, y in [
        ("Ochre sail mill", "Windmill at the cart yard", -9.1, 18.2, 21, 1.48, None),
        ("Hay wagon", "Hay wagon beside the mill", -3.4, 18.1, 68, 1.13, None),
        ("Single arch bridge", "Traders stone bridge", 3, 7.1, 0, (1.13, 1, 1.03), 1.42),
        ("Footbridge", "Farm to western landing", -37.0, 20.3, 2, (1.0, 1, 1.10), 1.44),
        ("Footbridge", "Landing to granary street", -28.2, 5.9, -39, (1.05, 1, 1.16), 1.5),
        ("Banner gate", "South market gate", 3, -2.1, 11, 1.25, None),
        ("Postern", "East orchard postern", 32, -10, 27, 0.84, None),
        ("Postern", "Market lane wicket", 21.5, -1.6, -8, 0.64, None),
        ("Roadside chapel", "Ruined orchard chapel", 26.2, 28, -17, 1.14, None),
        ("Village gatepost", "Left entry marker", -2.85, 43.2, 7, 1.10, None),
        ("Village gatepost", "Right entry marker", 2.85, 43.2, 7, 1.10, None),
        ("Snow pass gate", "Pass gate to the snowy mountain", 20, -40.5, 12, 1.16, 7.45),
        ("Broken fountain", "Fountain at the west rim", 3.0, -34.3, 8, 1.10, 7.52),
        ("Occupation standard", "West occupation standard", 7.5, -38.1, -3, 1, 7.51),
        ("Occupation standard", "East occupation standard", 12.3, -39.8, 5, 0.98, 7.51),
        ("Abandoned cart", "Abandoned wagon at the barricade", 12.9, -36.8, -62, 1.08, 7.53),
        ("Broken hoarding", "Burned barricade between the standards", 9.7, -38.0, 4, 1.10, 7.52),
        ("Cooper and carrier goods", "Abandoned boxes by rear wall", 6.8, -37.2, 22, 0.86, 7.51),
        ("Iron brazier", "West brazier", 5.8, -38.0, 0, 0.83, 7.52),
        ("Iron brazier", "Pass brazier", 21, -36.8, 0, 0.83, 7.52),
        ("Wine awning", "Market dyer", 1, -13.2, -27, 1, None),
        ("Linen awning", "Market baker", 10.2, -12.0, 20, 0.95, None),
        ("Linen awning", "Upper cloth market", 1.9, -19.1, -25, 1.04, None),
        ("Wine awning", "Lower market booth", -3.4, -10.9, -29, 0.87, None),
        ("Linen awning", "Granary street booth", -18.4, -9.0, -24, 0.86, None),
        ("Warehouse arch", "Passage from granaries into the market", -14.8, -7.2, -37, 0.93, None),
        ("Wine awning", "Orchard quarter stall", 19, -19.05, 0, 0.83, None),
    ]:
        place(scene, kind, name, x, z, angle, s, y)
    for i, (x, z, ang) in enumerate(
        [
            (-34, 12.0, 35),
            (-39.7, 11.1, 5),
            (-21.3, -7.4, 35),
            (-16.3, -10, 12),
            (-2.9, -12.2, 0),
            (2.6, -18.6, 22),
            (18.8, -17.4, -16),
            (11.6, -7.8, 6),
            (-8.2, -3.8, -8),
            (1.4, -5.8, 14),
        ]
    ):
        place(scene, "Cooper and carrier goods", "Delivery goods " + str(i + 1), x, z, ang, 0.83)
    # House foundations reach down the sloping streets, preserving level doors.
    dwellings = [
        (-40, 12, 6, 1.23),
        (-42.0, 7.6, -12, 1.20),
        (-33.1, 14.1, 19, 1.08),
        (-32, -2.5, -34, 1.23),
        (-30, -9.0, -45, 1.13),
        (-27, -14, -36, 1.30),
        (-22, -18.8, -36, 1.17),
        (-18.6, -24.3, -38, 1.20),
        (-14.2, -28.4, -23, 1.22),
        (-9, -31.1, 6, 1.17),
        (-4.3, -35, -5, 1.12),
        (-8.7, -20.6, 17, 1.23),
        (-15, -13, 18, 1.26),
        (-19.1, -2.2, -5, 1.13),
        (-12.6, -4.1, -6, 1.17),
        (-6, -3.3, 8, 1.12),
        (-5.9, -14, -13, 1.27),
        (-3, -22.4, -16, 1.19),
        (11.7, -3.1, 13, 1.22),
        (17.7, -4.25, -14, 1.15),
        (22.4, -8.5, 23, 1.24),
        (13.1, -10.0, 17, 1.18),
        (15.3, -21.0, -12, 1.12),
        (21.1, -23.0, 8, 1.08),
        (33.8, -18.4, 27, 1.20),
        (32, -25.4, 21, 1.17),
        (28.6, -30.9, 15, 1.22),
        (28.6, -36.2, -12, 1.05),
        (-11.2, -35.1, 7, 1.12),
        (-26.9, -20.1, -40, 1.10),
        (-20, -29, -14, 1.12),
        (-15.9, -33.1, -8, 1.02),
        (-10, -24.9, -20, 0.92),
        (-0.8, -5.0, 30, 0.91),
        (8.1, -5.8, -11, 0.91),
        (24.8, -12.5, -18, 0.99),
        (31.3, -33.7, 19, 0.90),
    ]
    for i, (x, z, angle, s) in enumerate(dwellings):
        inn = i % 4 == 0
        kind = (
            "Wharf granary"
            if i < 3
            else "Gabled guild house"
            if i % 7 == 3
            else "Timber inn"
            if inn
            else "Farmhouse"
        )
        s *= 1.33 if i > 2 else 1.48
        y = ground(x, z) + 0.02
        place(scene, kind, "Dwelling %02d" % (i + 1), x, z, angle, s, y)
    # Wall segments follow the terrain and end at the openings, leaving streets traversable.
    for start, end in [
        [(-17, -0.3), (-2.12, -2.35)],
        [(8.15, -2.41), (18.9, -1.7)],
        [(24.1, -2.4), (28.9, -8.7)],
        [(-4.1, -37.0), (1, -40.5)],
        [(1, -40.5), (15.3, -41.15)],
        [(24.7, -40.4), (30, -37.6)],
    ]:
        dx, dz = end[0] - start[0], end[1] - start[1]
        length = math.hypot(dx, dz)
        n = math.ceil(length / 5.1)
        for i in range(n):
            f = (i + 0.5) / n
            x, z = start[0] + dx * f, start[1] + dz * f
            place(
                scene,
                "Curtain wall",
                "Fortification",
                x,
                z,
                -math.degrees(math.atan2(dz, dx)),
                (length / n / 5, 0.82 if z < -35 else 0.86, 1),
            )
    for x, z, s in [
        (-32, 15, 0.88),
        (-41, 22, 0.87),
        (-18, 11.6, 1.11),
        (-32, -14, 0.99),
        (-36, -4, 0.86),
    ]:
        place(scene, "River willow", "Bankside willow", x, z, x * 6, s * 1.23)
    for j in range(3):
        for i in range(3):
            x = 18 + i * 4.6 + j * 0.78
            z = 13 + j * 3.85 + sin(i * 2 + j) * 0.55
            place(
                scene, "Orchard tree", "Orchard row", x, z, i * 61 + j * 29, 0.81 + 0.1 * sin(i + j)
            )
    for name, x, z, ang, w, l, h in [
        ("Broad market steps", 9.2, -22.5, 5, 4.35, 3.7, 1.74),
        ("West terrace steps", -3.2, -30.8, -79, 2.8, 2.9, 1.5),
        ("Orchard terrace steps", 23.1, -28.0, 69, 2.5, 2.7, 1.48),
    ]:
        scene.parts[name] = steps = Solid()
        stair(steps, w, l, h)
        place(scene, name, name, x, z, ang, 1, 7.50 - h)
    curb = scene.world("Stepped lanes and retaining walls")
    for pts in [
        [(-30.0, -1.8), (-27.6, -6.0), (-26.8, -9.0)],
        [(-24.9, -14), (-19, -18.8), (-16.3, -22.1)],
        [(-15.0, -23.8), (-10.0, -27.5), (-6.8, -29.0)],
        [(25, -22.9), (28, -18), (29, -16.6)],
        [(-15.9, -5.45), (-12.1, -6.4), (-8.4, -8.0)],
    ]:
        line = curve(pts)
        count = math.ceil(line.length / 0.87)
        for j in range(count):
            pa = line.interpolate(j / count, normalized=True)
            pb = line.interpolate((j + 1) / count, normalized=True)
            dx, dz = pb.x - pa.x, pb.y - pa.y
            n = math.hypot(dx, dz)
            u, v = -0.23 * dz / n, 0.23 * dx / n
            for k in range(2):
                top = [
                    (p.x + t * u, ground(p.x, p.y) + 0.42 + k * 0.29, p.y + t * v)
                    for p, t in [(pa, 1), (pb, 1), (pb, -1), (pa, -1)]
                ]
                curb.prism(top, (0, -0.35 if k else -0.65, 0), STONE[(j + k) % 5])
    rng = random.Random(2154)
    for i in range(260):
        x, z = rng.uniform(-45, 45), rng.uniform(-52, 39)
        if not EDGE.buffer(-1.1).contains(Point(x, z)):
            continue
        y = ground(x, z)
        alpine = z < -34 and (x < -14 or z < -44 or x > 31) and 7.7 < y < 10.8
        edge = abs(x) > 37 and z < 32 and z > -34 and y > 0.8
        if not (alpine or edge) or ROADS.distance(Point(x, z)) < 2.5:
            continue
        if any(math.hypot(x - a, z - b) < 3.1 for a, b, _, _ in dwellings):
            continue
        place(
            scene, "Mountain fir", "Foothill fir", x, z, rng.randrange(360), rng.uniform(0.60, 1.2)
        )


def ground_details(scene):
    rng = random.Random(1982)
    m = scene.world("Fields and verges")
    for row in range(12):
        z = 24.7 + row * 0.82
        for j in range(36):
            x = -30 + j * 0.58 + 0.20 * (row % 2)
            if not FIELD.buffer(-0.35).contains(Point(x, z)):
                continue
            y = ground(x, z)
            for k in range(4):
                dx, dz = rng.uniform(-0.22, 0.22), rng.uniform(-0.26, 0.26)
                h = rng.uniform(0.49, 0.82)
                t = (x + dx + 0.12, y + h, z + dz)
                m.rod((x + dx, y - 0.065, z + dz), t, 0.025, 0.021, "b79a47", sides=3)
                m.rod(
                    t,
                    (t[0] + 0.13, t[1] + 0.24, t[2]),
                    0.068,
                    0.014,
                    rng.choice(("e4b952", "eabe64", "dbaa44")),
                    sides=5,
                )
            for k in range(3):
                dx, dz = rng.uniform(-0.19, 0.19), rng.uniform(-0.2, 0.2)
                head = (x + dx, y + rng.uniform(0.49, 0.68), z + dz)
                m.rod(
                    head,
                    (head[0] + 0.105, head[1] + 0.34, head[2] + 0.025),
                    0.11,
                    0.029,
                    rng.choice(("f0be58", "e6ac46", "eabd56", "edc661")),
                    sides=5,
                )
    for i in range(2900):
        x, z = rng.uniform(-45, 45), rng.uniform(-48, 46)
        p = Point(x, z)
        if not EDGE.covers(p) or FIELD.covers(p) or z < -2 and abs(x) < 28:
            continue
        y = ground(x, z)
        if y < 0.13 or y > 12 or ROADS.distance(p) < 0.49:
            continue
        if rng.random() < 0.68 and ROADS.distance(p) > 2:
            continue
        color = rng.choice(("8d9c50", "a6a957", "94a155", "b4b86b", "839550"))
        for j in range(3):
            a = rng.uniform(0, pi * 2)
            xo, zo = x + sin(a) * 0.13, z + cos(a) * 0.13
            wx, wz = 0.075 * cos(a), -0.075 * sin(a)
            m.prism(
                [
                    (xo - wx, y - 0.04, zo - wz),
                    (xo + wx, y - 0.04, zo + wz),
                    (xo + 0.17 * sin(a), y + rng.uniform(0.18, 0.40), zo + 0.17 * cos(a)),
                ],
                (0.01, -0.006, 0.01),
                color,
            )
    for i in range(690):
        x, z = rng.uniform(-46, 45), rng.uniform(-47, 45)
        p = Point(x, z)
        if not EDGE.buffer(-0.5).covers(p) or ROADS.distance(p) < 0.55:
            continue
        d = WATERLINE.distance(p)
        if d > 1.42 and (z > -38 or rng.random() < 0.48):
            continue
        y = ground(x, z)
        if y > 14 or y < -0.85:
            continue
        r = rng.uniform(0.17, 0.89)
        m.stone(
            (x, y - 0.1 * r, z),
            (r, 0.62 * r, r * rng.uniform(0.6, 1.1)),
            rng.choice(STONE),
            sides=6,
        )
    plaza_tiles(scene.world("Radial plaza paving"))
    accents = scene.world("Street cobbles and cart ruts")
    for w, pts in LANES[:5]:
        line = curve(pts)
        for i in range(int(line.length * 2.1)):
            d = (i + 0.32) / 2.1
            c = line.interpolate(d)
            pre = line.interpolate(max(0, d - 0.15))
            post = line.interpolate(d + 0.15)
            dx, dz = post.x - pre.x, post.y - pre.y
            n = math.hypot(dx, dz) or 1
            ux, uz = -dz / n, dx / n
            v = (i % 2 - 0.5) * w * 0.63 + rng.uniform(-0.18, 0.18)
            x, z = c.x + v * ux, c.y + v * uz
            if z > 0 or WATER.distance(Point(x, z)) < 1.5 or PAVED.distance(Point(x, z)) < 0.15:
                continue
            a, b = rng.uniform(0.17, 0.36), rng.uniform(0.10, 0.18)
            quad = [
                (x + s * a * ux + t * b * dx / n, z + s * a * uz + t * b * dz / n)
                for s, t in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
            ]
            accents.top([(xx, ground(xx, zz) + 0.045, zz) for xx, zz in quad], rng.choice(STONE))
    for r in (6.4, 7.45):
        for i in range(34):
            a, b = (0.025 * i + 0.035) * pi, (0.025 * i + 0.058) * pi
            quad = [
                (-0.4 + rad * cos(t), 22.2 + rad * 0.55 * sin(t))
                for rad, t in [(r, a), (r, b), (r + 0.083, b), (r + 0.083, a)]
            ]
            accents.top([(x, ground(x, z) + 0.031, z) for x, z in quad], "cc9f66")


def verges(scene):
    rng = random.Random(191)
    m = scene.world("Bank boulders and shale")
    foam = scene.world("River currents")
    foliage = scene.world("Hedgerows and wildflowers")
    falls = scene.world("Alpine cascade")
    # Two bedrock ledges carry the stream down from the snowmelt channel.
    for start, end, upper, lower in [(1.5, 9.2, 5.15, 2.48), (9.2, 18.4, 2.48, -0.325)]:
        for j in range(20):
            a, b = j / 20, (j + 1) / 20

            def cascade_point(t, off):
                dist = start + (end - start) * t
                p = MAIN_RIVER.interpolate(dist)
                q = MAIN_RIVER.interpolate(dist + 0.1)
                dx, dz = q.x - p.x, q.y - p.y
                n = math.hypot(dx, dz)
                level = upper + (lower - upper) * (
                    0.11 * t + 0.89 * min(1, max(0, (t - 0.62) / 0.29))
                )
                return (p.x - dz / n * off, level, p.y + dx / n * off)

            for i in range(7):
                u, v = (i - 3.5) * 0.51, (i - 2.5) * 0.51
                surface = [
                    cascade_point(a, u),
                    cascade_point(a, v),
                    cascade_point(b, v),
                    cascade_point(b, u),
                ]
                color = (
                    ("95cccb", "c1ded9", "a9d8d3", "deebe2")[i % 4]
                    if j > 11
                    else ("72b1ae", "79b7b0")[i % 2]
                )
                falls.prism(surface, (0, -0.44, 0), color, "8a9990")
                if i in (0, 6) and j % 3 == 0:
                    x, y, z = surface[i // 6]
                    m.stone((x, y - 0.24, z), (0.68, 0.45, 0.77), STONE[(i + j) % 5], sides=7)
    source = MAIN_RIVER.interpolate(1.42)
    for i in range(11):
        a = pi + i * pi / 10
        x, z = source.x + 2.3 * cos(a), source.y + 1.65 * sin(a)
        m.stone(
            (x, 4.60 + 0.30 * sin(i * 2.0), z),
            (0.95, 0.83, 1.08),
            ("9b9a9a", "aaa59c", "a3a29d")[i % 3],
            sides=7,
        )
    paths = [(MAIN_RIVER, 2.88), (BACKWATER, 1.35)]
    for channel, width in paths:
        for side in (-1, 1):
            for i in range(round(channel.length * 1.18)):
                d = min(channel.length, i / 1.18 + rng.uniform(-0.18, 0.18))
                if d < 0.1:
                    continue
                p = channel.interpolate(d)
                p0, p1 = (
                    channel.interpolate(max(0, d - 0.1)),
                    channel.interpolate(min(channel.length, d + 0.1)),
                )
                dx, dz = p1.x - p0.x, p1.y - p0.y
                norm = math.hypot(dx, dz) or 1
                dx, dz = dx / norm, dz / norm
                u = side * (width + rng.uniform(-0.20, 0.80))
                x, z = p.x - dz * u, p.y + dx * u
                pt = Point(x, z)
                if not EDGE.buffer(-0.62).contains(pt) or ROADS.distance(pt) < 0.85:
                    continue
                r = rng.uniform(0.41, 1.30)
                y = ground(x, z)
                m.stone(
                    (x, y + r * 0.04, z),
                    (r, r * rng.uniform(0.54, 0.83), r * rng.uniform(0.61, 1.0)),
                    rng.choice(("a79d90", "ada698", "a69e94", "bfb2a0", "a3a1a0", "c0b5a1")),
                    sides=6 + i % 3,
                )
                if i % 3 == 0:
                    px, pz = x - dx * r * 0.82, z - dz * r * 0.82
                    m.stone(
                        (px, ground(px, pz) + 0.05, pz),
                        (r * 0.43, r * 0.34, r * 0.49),
                        "aaa299",
                        sides=6,
                    )
                if i % 2 == 0:
                    u = side * (width - rng.uniform(0.3, 0.82))
                    cx, cz = p.x - dz * u, p.y + dx * u
                    length = rng.uniform(0.3, 1.14)
                    thick = rng.uniform(0.032, 0.096)
                    foam.top(
                        [
                            (cx - dx * length, -0.312, cz - dz * length),
                            (cx - dz * thick, -0.309, cz + dx * thick),
                            (cx + dx * length, -0.312, cz + dz * length),
                            (cx + dz * thick, -0.309, cz - dx * thick),
                        ],
                        rng.choice(("bbd8cb", "9fcfc4", "b3d7ce")),
                    )
    green = ("728944", "829c49", "97a949", "a5b357")

    def bush(x, z, r, seed):
        y = ground(x, z)
        blob(foliage, x, y + 0.42 * r, z, r, r * 0.76, r * 0.81, green, seed)
        if seed % 3 == 0:
            blob(
                foliage,
                x + 0.9 * r,
                y + 0.32 * r,
                z + 0.22 * r,
                0.63 * r,
                0.51 * r,
                0.56 * r,
                green,
                seed + 1,
            )

    for pts in [
        [(-9.6, 23.4), (-11.1, 20.8), (-11.5, 16.1), (-8.6, 13)],
        [(-4.1, 14.8), (-1.2, 14.1), (0.5, 13.2)],
        [(6.6, 13.7), (10.6, 14.4), (14.3, 12)],
        [(-29, 31), (-27, 34.1), (-22, 35.1)],
        [(-20, 22.4), (-13, 22.8)],
        [(16.8, 27.5), (20.2, 25.1), (26, 23)],
        [(14, 16), (15.4, 12), (18, 10.2)],
        [(29.9, 18.4), (31.4, 14), (32.1, 10)],
        [(25.6, 29.6), (28.9, 28.3)],
        [(-39.0, -13), (-38, -8), (-37, -5)],
        [(6.9, -0.4), (11.2, -0.4), (16, -1.2)],
    ]:
        line = curve(pts)
        for i in range(int(line.length * 1.13)):
            if rng.random() < 0.16:
                continue
            p = line.interpolate(i / 1.13)
            bush(p.x, p.y, rng.uniform(0.38, 0.93), rng.randrange(99999))
    for i in range(330):
        x, z = rng.uniform(-45, 45), rng.uniform(-43, 45)
        p = Point(x, z)
        if not EDGE.buffer(-1.4).contains(p) or WATER.distance(p) < 1.6 or ROADS.distance(p) < 1.05:
            continue
        if z <= 0 and -29 < x < 34 or FIELD.distance(p) < 0.5:
            continue
        if rng.random() < 0.45:
            bush(x, z, rng.uniform(0.38, 0.92), rng.randrange(99999))
        else:
            r = rng.uniform(0.31, 1.25)
            m.stone(
                (x, ground(x, z) + 0.09, z), (r, r * 0.57, r * 0.85), rng.choice(STONE), sides=7
            )
    # Groups of meadow daisies, dusty stones and small exposed clods break up the yard surface.
    for i in range(660):
        x, z = rng.uniform(-12, 12), rng.uniform(13, 31)
        p = Point(x, z)
        if not YARD.contains(p):
            continue
        y = ground(x, z)
        r = rng.uniform(0.028, 0.115) * (1.4 if YARD.boundary.distance(p) < 1.1 else 0.66)
        m.stone(
            (x, y + 0.028, z),
            (r, 0.31 * r, r * 0.66),
            rng.choice(("d6b681", "e8c997", "c9a779")),
            sides=5,
        )
    for i in range(185):
        x, z = rng.uniform(-37, 34), rng.uniform(10, 42)
        p = Point(x, z)
        if (
            not EDGE.buffer(-0.7).contains(p)
            or ROADS.distance(p) < 0.55
            or WATER.distance(p) < 1
            or FIELD.distance(p) < 0.4
        ):
            continue
        for j in range(4):
            a, b = x + rng.uniform(-0.33, 0.33), z + rng.uniform(-0.31, 0.31)
            y = ground(a, b)
            h = rng.uniform(0.12, 0.25)
            foliage.rod((a, y - 0.015, b), (a + 0.015, y + h, b), 0.015, 0.011, "6f884f", sides=3)
            foliage.stone(
                (a + 0.015, y + h, b),
                (0.065, 0.03, 0.065),
                "f1deb0" if i % 4 else "eac565",
                sides=5,
            )


def settle_houses(scene, survey):
    """Seat rigid house footprints on the registered terrain and keep street entrances open."""
    import numpy as np
    from embreex.rtcore_scene import EmbreeScene
    from embreex.mesh_construction import TriangleMesh

    terrain = scene.parts["Terrain and cutaway"]
    rays = EmbreeScene()
    terrain_geometry = TriangleMesh(
        rays,
        np.asarray([v[0] for v in terrain.vertices], dtype="f"),
        np.asarray(terrain.indices, "i").reshape(-1, 3),
    )

    def heights(xz):
        p = np.asarray(xz)
        origins = np.column_stack((p[:, 0], np.full(len(p), 55.0), p[:, 1])).astype("f")
        ds = np.tile([0, -1, 0], (len(p), 1)).astype("f")
        return 55 - rays.run(origins, ds, np.full(len(ds), 69, "f"), query="DISTANCE")

    excluded = [Polygon(survey.move(list(PAVED.exterior.coords))).buffer(0.42)]
    for w, pts in LANES:
        excluded.append(
            LineString(survey.move(list(curve(pts).coords))).buffer(min(1.12, w * 0.38))
        )
    for node in scene.nodes:
        key = node.get("mesh", "")
        if key.startswith("Built ") and any(s in key for s in ("Fortification", "steps", "bridge")):
            excluded.append(
                MultiPoint(
                    [(p[0], p[2]) for p, _, _ in scene.parts[key].vertices]
                ).convex_hull.buffer(0.10)
            )
        if key in (
            "Wine awning",
            "Linen awning",
            "Banner gate",
            "Postern",
            "Warehouse arch",
            "Snow pass gate",
        ):
            x, _, z = node["translation"]
            a = 2 * math.atan2(node["rotation"][1], node["rotation"][3])
            w = (1.70 if "awning" in key else 4.27 if key != "Warehouse arch" else 2.70) * node[
                "scale"
            ][0]
            d = (1.10 if "awning" in key else 1.20) * node["scale"][2]
            excluded.append(
                Polygon(
                    [
                        (x + u * cos(a) + v * sin(a), z - u * sin(a) + v * cos(a))
                        for u, v in [(-w, -d), (w, -d), (w, d), (-w, d)]
                    ]
                )
            )
    blockers = unary_union(excluded)
    footprints = []
    plinth = scene.world("Fitted stone foundations")
    shifts = [(0, 0)] + [
        (r * cos(i * pi / 8), r * sin(i * pi / 8))
        for r in (0.58, 1.22, 1.93, 2.79, 3.84, 4.78, 5.70)
        for i in range(16)
    ]
    remove = []
    for node in scene.nodes:
        if not node["name"].startswith("Dwelling"):
            continue
        kind = node["mesh"]
        width, depth = (1.31, 1.10) if kind == "Farmhouse" else (1.59, 1.16)
        right = 2.15 if kind == "Gabled guild house" else width
        front = depth + (0.76 if kind == "Wharf granary" else 0.33)
        x, _, z = node["translation"]
        factor = node["scale"][0]
        a = 2 * math.atan2(node["rotation"][1], node["rotation"][3])
        offset = (
            np.array(
                [
                    (u * cos(a) + v * sin(a), -u * sin(a) + v * cos(a))
                    for u, v in [(-width, -depth), (right, -depth), (right, front), (-width, front)]
                ]
            )
            * factor
        )
        occupied = unary_union([blockers, *footprints])
        best = None
        for dx, dz in shifts:
            center = np.array([x + dx, z + dz])
            corners = center + offset
            footprint = Polygon(corners)
            hit = heights([center, *corners])
            overlap = footprint.intersection(occupied).area
            slope = max(hit) - min(hit)
            if min(hit) < 0.20 or slope > 2.35:
                continue
            score = overlap * 15 + max(0, slope - 1.04) * 4.4 + 0.14 * math.hypot(dx, dz)
            if best is None or score < best[0]:
                best = (score, center, footprint, hit)
            if overlap < 0.012 and slope < 1.04:
                break
        if best is None or best[0] > 15:
            remove.append(node)
            continue
        _, (x, z), foot, hit = best
        y = float(max(hit[0], np.percentile(hit, 70))) - 0.04
        node["translation"] = [x, y, z]
        footprints.append(foot.buffer(0.10))
        foundation = foot.buffer(-0.09, join_style="mitre")
        top = [(px, y + 0.013, pz) for px, pz in list(foundation.exterior.coords)[:-1]]
        plinth.prism(top, (0, min(-0.15, float(min(hit)) - y - 0.24), 0), "a89b88", "9a8d7b")
    for node in remove:
        scene.nodes.remove(node)
    for node in scene.nodes:
        if node.get("mesh") in ("Mountain fir", "River willow", "Orchard tree"):
            x, _, z = node["translation"]
            node["translation"][1] = float(heights([(x, z)])[0]) - 0.085


def chimney_smoke(scene):
    haze = scene.world("Chimney smoke")
    houses = [
        n for n in scene.nodes if n["name"].startswith("Dwelling") and n["translation"][2] < 3
    ]
    if not houses:
        return
    for tx, tz in [(-8, -14), (9, -30)]:
        node = min(
            houses, key=lambda n: math.hypot(n["translation"][0] - tx, n["translation"][2] - tz)
        )
        x, y, z = node["translation"]
        s = node["scale"][0]
        a = 2 * math.atan2(node["rotation"][1], node["rotation"][3])
        big = node["mesh"] != "Farmhouse"
        dx = (1.58 if big else 1.28) * 0.48 * s
        dz = -0.44 * s
        x += dx * cos(a) + dz * sin(a)
        z += -dx * sin(a) + dz * cos(a)
        y += (3.68 if big else 3.31) * s
        for i in range(6):
            radius = 0.23 + i * 0.10
            blob(
                haze,
                x + 0.12 * i + 0.042 * i * i,
                y + i * 0.48,
                z - 0.11 * i,
                radius,
                radius * 0.80,
                radius * 0.74,
                ("a6a7aa", "b1b1b1", "bbbbba", "c3c3c1"),
                41 + i,
            )


VIEWS = [
    ("1-M Valley", TARGET, DIRECTION, HEIGHT, 4 / 3),
    ("1-A Mill yard", (4.80, 4.53, 20.05), (0.382, 0.573, 0.725), 23, 16 / 9),
    ("1-B Upper square", (8.18, 9.0, -39.5), (0.1046, 0.6832, 0.7227), 21.0, 16 / 9),
    ("West landing", (-32, 2, 11), (23, 37, 41), 24, 16 / 9),
    ("Eastern orchard", (29, 2.2, 16), (17, 42, 39), 28, 16 / 9),
    ("Market streets", (1.8, 4.8, -13.6), (15, 45, 40), 26, 16 / 9),
]


def build(output):
    scene = Scene()
    make_land(scene)
    install(scene)
    ground_details(scene)
    verges(scene)
    survey = Survey()
    survey.apply(scene)
    settle_houses(scene, survey)
    chimney_smoke(scene)
    material_groups(scene)
    ambient(scene)
    for i, (name, target, direction, span, aspect) in enumerate(VIEWS):
        if i > 2:
            new = survey.move([[target[0], target[2]]])[0]
            target = (new[0], target[1], new[1])
        scene.camera(name, target, direction, span, aspect, (44.15, 31.6) if i == 1 else None)
    scene.save(output)
    print(f"{len(scene.parts)} meshes, {len(scene.nodes)} nodes, {output.stat().st_size:,} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    build(parser.parse_args().output)
