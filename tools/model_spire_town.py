"""Original modular hill-town architecture, assembled in stages.json."""

import math
import random


def panel(m, surface, offset, face, edge, bone="Root"):
    """Give a polygon a visible edge so a light source catches its silhouette."""
    back = [tuple(a + b for a, b in zip(p, offset)) for p in surface]
    center = tuple(sum(p[i] for p in surface + back) / (len(surface) * 2) for i in range(3))
    m.face(surface, center, face, bone)
    m.face(back, center, edge, bone)
    for i in range(len(surface)):
        j = (i + 1) % len(surface)
        m.face([surface[i], surface[j], back[j], back[i]], center, edge, bone)


def dress_window(m, x, y, z, width=0.61, height=0.72):
    # Warm panes and real mullions remain legible at diorama scale.
    m.box((x, y, z), (width * 0.58, height * 0.59, 0.054), "timber")
    m.box((x, y, z + 0.058), (width * 0.45, height * 0.46, 0.025), "window")
    m.box((x, y, z + 0.095), (0.036, height * 0.49, 0.020), "timber")
    m.box((x, y, z + 0.097), (width * 0.47, 0.032, 0.021), "timber")
    m.box((x, y - height * 0.60, z + 0.06), (width * 0.67, 0.063, 0.13), "sandstone")
    for side in (-1, 1):
        m.box(
            (x + side * width * 0.65, y, z + 0.038), (width * 0.095, height * 0.45, 0.034), "wood"
        )


def roof(m, x, y, z, radius_x, radius_z, rise, tile_colors, rows=5):
    rng = random.Random(int((x + 18) * 371 + (z + 17) * 281 + rows * 31))
    for sign in (-1, 1):

        def point(u, v, lift=0, slope_side=sign):
            return (x + slope_side * radius_x * u, y + rise * (1 - u) + lift, z + radius_z * v)

        panel(
            m,
            [point(0, -1), point(1, -1), point(1, 1), point(0, 1)],
            (0, -0.105, 0),
            tile_colors[1],
            "timber",
        )
        for i in range(rows):
            inner = max(0, i / rows - 0.011)
            outer = min(1, (i + 1) / rows + 0.028)
            count = max(6, round(radius_z * 6))
            shift = 0.5 if i % 2 else 0
            for j in range(-1, count + 1):
                left = max(-1, 2 * (j + shift) / count - 1)
                right = min(1, 2 * (j + 1 + shift) / count - 1)
                if right - left < 0.035:
                    continue
                left += 0.003
                right -= 0.003
                lip = rng.uniform(0.018, 0.034) + 0.015 * (1 - outer)
                surface = [
                    point(inner, left, 0.014),
                    point(inner, right, 0.014),
                    point(outer - 0.011, right, lip),
                    point(outer, right - 0.014, lip),
                    point(outer, left + 0.013, lip),
                    point(outer - 0.013, left, lip),
                ]
                panel(m, surface, (0, -0.027, 0), rng.choice(tile_colors), tile_colors[1])
        m.rod(point(1, -1.03, -0.055), point(1, 1.03, -0.055), 0.066, 0.066, "wood", sides=5)
    for face in (-1, 1):
        zz = z + face * (radius_z - 0.065)
        panel(
            m,
            [
                (x - radius_x * 0.92, y - 0.015, zz),
                (x + radius_x * 0.92, y - 0.015, zz),
                (x, y + rise - 0.095, zz),
            ],
            (0, 0, -face * 0.12),
            "plaster",
            "wood",
        )
        for side in (-1, 1):
            m.rod(
                (x + side * radius_x * 0.95, y, zz + face * 0.075),
                (x, y + rise - 0.045, zz + face * 0.075),
                0.076,
                0.066,
                "timber",
                sides=5,
            )
        m.box((x, y + rise * 0.44, zz + face * 0.07), (0.048, rise * 0.44, 0.04), "wood")
    m.rod(
        (x, y + rise + 0.045, z - radius_z * 1.02),
        (x, y + rise + 0.045, z + radius_z * 1.02),
        0.092,
        0.091,
        tile_colors[0],
        sides=8,
    )


def house(m, inn=False):
    w = 1.58 if inn else 1.28
    d = 1.14 if inn else 1.07
    eave = 2.19 if inn else 1.82
    floor = 0.32
    m.box((0, 0.13, 0), (w + 0.16, 0.13, d + 0.12), "basalt")
    m.box((0, 0.28, 0), (w + 0.07, 0.085, d + 0.055), "sandstone")
    m.box((0, (floor + eave) * 0.5, 0), (w, (eave - floor) * 0.5, d), "plaster")
    for side in (-1, 1):
        for x in (-w, -w * 0.53, 0, w * 0.53, w):
            m.box(
                (x, (eave + floor) * 0.5, side * (d + 0.021)),
                (0.065, (eave - floor) * 0.5, 0.060),
                "timber",
            )
        for y in (floor + 0.10, eave - 0.015, eave * 0.63):
            m.box((0, y, side * (d + 0.035)), (w + 0.05, 0.065, 0.069), "wood")
        for z in (-d, -d * 0.23, d * 0.39, d):
            m.box(
                (side * (w + 0.021), (floor + eave) * 0.5, z),
                (0.063, (eave - floor) * 0.5, 0.061),
                "timber",
            )
        m.rod(
            (side * (w + 0.042), floor + 0.12, -d + 0.12),
            (side * (w + 0.042), eave - 0.06, -d * 0.22),
            0.062,
            0.062,
            "wood",
            sides=4,
        )
        for zz in (-d * 0.34, d * 0.47):
            m.box((side * (w + 0.067), eave * 0.64, zz), (0.035, 0.29, 0.19), "timber")
            m.box((side * (w + 0.105), eave * 0.64, zz), (0.018, 0.23, 0.135), "window")
            m.box((side * (w + 0.13), eave * 0.64, zz), (0.014, 0.027, 0.149), "wood")
    m.box((-0.18, 0.89, d + 0.088), (0.26, 0.56, 0.059), "timber")
    m.box((-0.18, 0.87, d + 0.152), (0.215, 0.47, 0.022), "wood")
    m.box((-0.18, 0.89, d + 0.175), (0.18, 0.033, 0.015), "iron")
    m.box((-0.18, 0.34, d + 0.17), (0.38, 0.075, 0.22), "sandstone")
    dress_window(m, 0.66, eave * 0.68, d + 0.075, 0.49, 0.61)
    if inn:
        dress_window(m, -1.02, 1.59, d + 0.063, 0.46, 0.54)
    tiles = (
        ("roof_red", "tile_umber", "roof_rust", "tile_clay")
        if inn
        else ("roof_blue", "tile_blue", "tile_ash", "roof_blue")
    )
    roof(m, 0, eave + 0.02, 0, w + 0.23, d + 0.28, 1.23 if inn else 1.05, tiles)
    # An attached porch creates an irregular footprint and an inhabited front.
    for x in (-0.80, 0.31):
        m.rod((x, 0.17, d + 0.63), (x, eave * 0.75, d + 0.63), 0.056, 0.049, "timber", sides=6)
    panel(
        m,
        [
            (-0.92, eave * 0.75, d + 0.78),
            (0.44, eave * 0.75, d + 0.78),
            (0.44, eave * 0.87, d + 0.08),
            (-0.92, eave * 0.87, d + 0.08),
        ],
        (0, -0.045, 0),
        "roof_sage" if not inn else "roof_brown",
        "wood",
    )
    chimney_x, chimney_z = w * 0.48, -d * 0.40
    for i in range(4):
        m.box(
            (chimney_x, eave + 0.54 + i * 0.225, chimney_z),
            (0.19, 0.117, 0.15),
            "brick" if i % 2 else "roof_rust",
        )
    m.box((chimney_x, eave + 1.42, chimney_z), (0.238, 0.07, 0.20), "sandstone")
    m.box((chimney_x, eave + 1.495, chimney_z), (0.15, 0.012, 0.12), "ink")
    if inn:
        m.rod(
            (-w + 0.08, eave * 0.89, d + 0.12),
            (-w + 0.08, eave * 0.89, d + 0.77),
            0.046,
            0.046,
            "iron",
        )
        m.box((-w + 0.08, eave * 0.70, d + 0.69), (0.22, 0.20, 0.06), "wood")
        m.stone((-w + 0.08, eave * 0.7, d + 0.76), (0.095, 0.106, 0.025), "gold", sides=4)


def masonry_wedge(m, a, b, radius, thickness, low, high, color):
    def at(angle, r, y):
        return (r * math.cos(angle), y, r * math.sin(angle))

    top = [
        at(a, radius, high),
        at(b, radius, high),
        at(b, radius - thickness, high),
        at(a, radius - thickness, high),
    ]
    panel(m, top, (0, low - high, 0), color, color)


def watchtower(m):
    m.rings(
        [
            (0, 1.37, 1.37, 0, 0),
            (0.26, 1.38, 1.38, 0, 0),
            (0.48, 1.15, 1.15, 0, 0),
            (2.47, 1.03, 1.03, 0, 0),
            (2.69, 1.25, 1.25, 0, 0),
            (2.97, 1.29, 1.29, 0, 0),
        ],
        "basalt",
        sides=16,
    )
    stone = ("masonry", "masonry", "sandstone", "rock", "blue_stone")
    rng = random.Random(217)
    for j in range(7):
        y = 0.40 + j * 0.349
        r = 1.19 - j * 0.020 if j < 6 else 1.29
        for i in range(15):
            a = (i + (j % 2) * 0.5) * math.tau / 15
            masonry_wedge(
                m, a + 0.010, a + math.tau / 15 - 0.009, r, 0.105, y, y + 0.331, rng.choice(stone)
            )
    for i in range(12):
        a = i * math.tau / 12
        masonry_wedge(
            m, a + 0.025, a + 0.368, 1.31, 0.24, 2.86, 3.28, "sandstone" if i % 4 else "masonry"
        )
    for i in range(6):
        a = i * math.tau / 6 + 0.31
        for y in (1.17, 2.04):
            point = (1.13 * math.cos(a), y, 1.13 * math.sin(a))
            m.rod(
                (point[0], y - 0.135, point[2]),
                (point[0], y + 0.14, point[2]),
                0.065,
                0.045,
                "ink",
                sides=5,
            )
    m.rings([(2.93, 0.88, 0.88, 0, 0), (3.02, 0.86, 0.86, 0, 0)], "wood", sides=12)
    m.rod((0, 2.96, 0), (0, 4.12, 0), 0.07, 0.042, "timber")
    panel(
        m,
        [(0.035, 4.08, 0), (0.77, 3.94, -0.09), (0.51, 3.79, -0.07), (0.065, 3.69, 0)],
        (0, 0, -0.035),
        "burgundy",
        "red",
    )


def ruined_wall(m):
    rng = random.Random(59)
    for row in range(5):
        for col in range(6):
            if row >= 3 and ((col == 2) or (col == 3 and row == 4)):
                continue
            x = (col - 2.5) * 0.57 + (row % 2) * 0.14
            width = 0.274 + rng.uniform(-0.016, 0.011)
            m.box(
                (x, 0.188 + row * 0.36, 0),
                (width, 0.174, 0.27 + rng.uniform(-0.02, 0.02)),
                rng.choice(("masonry", "blue_stone", "sandstone", "masonry")),
            )
    for x in (-1.43, -0.40, 0.75, 1.56):
        m.box((x, 1.92, 0), (0.192, 0.150, 0.29), "sandstone")
    for x, z, r in ((-0.23, 0.59, 0.23), (0.35, -0.46, 0.16), (0.31, 0.32, 0.21)):
        m.stone((x, 0.12, z), (r, 0.12, r * 0.8), "blue_stone", sides=5)


def dead_tree(m):
    # Each fork tapers independently; cast shadows retain the forked silhouette.
    nodes = [
        ((0, 0, 0), (0.04, 0.61, -0.03), 0.24, 0.177),
        ((0.04, 0.61, -0.03), (-0.11, 1.51, 0.05), 0.177, 0.132),
        ((-0.11, 1.51, 0.05), (0.14, 2.24, -0.09), 0.132, 0.083),
        ((0.14, 2.24, -0.09), (0.03, 3.0, -0.16), 0.083, 0.020),
        ((-0.05, 1.11, 0.02), (-0.65, 1.53, 0.10), 0.128, 0.080),
        ((-0.65, 1.53, 0.10), (-1.08, 2.14, 0.32), 0.08, 0.024),
        ((-0.71, 1.62, 0.14), (-1.10, 1.72, -0.12), 0.058, 0.010),
        ((-0.12, 1.45, 0.05), (0.55, 1.71, 0.32), 0.102, 0.066),
        ((0.55, 1.71, 0.32), (0.91, 2.28, 0.42), 0.066, 0.015),
        ((0.57, 1.74, 0.33), (0.47, 2.24, 0.77), 0.054, 0.010),
        ((0.12, 2.19, -0.09), (0.44, 2.48, -0.56), 0.081, 0.046),
        ((0.44, 2.48, -0.56), (0.63, 3.02, -0.58), 0.046, 0.009),
        ((0.06, 2.71, -0.15), (-0.21, 2.93, -0.42), 0.047, 0.008),
    ]
    for a, b, low, high in nodes:
        m.rod(a, b, low, high, "bark", sides=7)
    for i in range(6):
        a = i * math.tau / 6 + 0.15
        m.rod(
            (0.12 * math.cos(a), 0.30, 0.12 * math.sin(a)),
            (0.49 * math.cos(a), 0.027, 0.49 * math.sin(a)),
            0.100,
            0.030,
            "timber",
            sides=5,
        )


def brazier(m):
    m.rings(
        [
            (0, 0.44, 0.44, 0, 0),
            (0.12, 0.47, 0.47, 0, 0),
            (0.26, 0.34, 0.34, 0, 0),
            (0.77, 0.21, 0.21, 0, 0),
        ],
        "basalt",
        sides=10,
    )
    m.rings(
        [
            (0.70, 0.20, 0.20, 0, 0),
            (0.83, 0.30, 0.30, 0, 0),
            (1.05, 0.47, 0.47, 0, 0),
            (1.14, 0.46, 0.46, 0, 0),
        ],
        "iron",
        sides=12,
    )
    for i in range(6):
        a = i * math.tau / 6
        m.rod(
            (0.23 * math.cos(a), 0.77, 0.23 * math.sin(a)),
            (0.44 * math.cos(a), 1.20, 0.44 * math.sin(a)),
            0.037,
            0.026,
            "brass",
            sides=5,
        )
    m.rings([(1.13, 0.37, 0.37, 0, 0), (1.20, 0.34, 0.34, 0, 0)], "ember", sides=11)
    for x, z, h, c in (
        (0, 0, 0.78, "orange"),
        (-0.16, 0.08, 0.45, "cream"),
        (0.14, 0.03, 0.52, "gold"),
        (-0.03, 0.19, 0.36, "window"),
        (0.08, -0.15, 0.43, "coral"),
    ):
        m.rings(
            [
                (1.16, 0.14, 0.13, x, z),
                (1.28, 0.16, 0.14, x, z),
                (1.16 + h, 0.009, 0.009, x - 0.08, z + 0.02),
            ],
            c,
            sides=7,
        )


def rubble(m):
    rng = random.Random(81)
    for i in range(13):
        x, z = rng.uniform(-0.87, 0.87), rng.uniform(-0.5, 0.5)
        r = rng.uniform(0.10, 0.29)
        m.stone(
            (x, r * 0.38, z),
            (r, r * 0.45, r * rng.uniform(0.60, 1.02)),
            rng.choice(("rock", "masonry", "blue_stone", "slate")),
            sides=6,
        )


def supply_yard(m):
    """Provisioner's barrels and a braced crate, grouped against a house wall."""
    for x, z, r, h in ((-0.39, 0.02, 0.29, 0.72), (0.05, -0.30, 0.25, 0.61)):
        m.rings(
            [
                (0, r * 0.83, r * 0.83, x, z),
                (0.12 * h, r * 0.94, r * 0.94, x, z),
                (0.50 * h, r, r, x, z),
                (0.89 * h, r * 0.94, r * 0.94, x, z),
                (h, r * 0.83, r * 0.83, x, z),
            ],
            "wood",
            sides=12,
        )
        for y, k in ((0.17, 0.972), (0.72, 0.997)):
            m.rings(
                [(y * h, r * k, r * k, x, z), ((y + 0.07) * h, r * k, r * k, x, z)],
                "iron",
                sides=12,
            )
        for i in (-1, 0, 1):
            m.box(
                (x + i * r * 0.40, h + 0.007, z),
                (0.007, 0.007, r * (0.76 if i else 0.83)),
                "timber",
            )
    x, z = 0.38, 0.13
    m.box((x, 0.27, z), (0.28, 0.27, 0.23), "wood")
    for side in (-1, 1):
        for y in (0.055, 0.49):
            m.box((x, y, z + side * 0.242), (0.301, 0.045, 0.025), "timber")
        m.rod(
            (x - 0.24, 0.10, z + side * 0.25),
            (x + 0.24, 0.44, z + side * 0.25),
            0.045,
            0.045,
            "brass",
            sides=4,
        )
    m.stone((-0.08, 0.14, 0.35), (0.20, 0.14, 0.18), "sand", sides=8)
    m.rod((-0.08, 0.24, 0.35), (-0.06, 0.32, 0.35), 0.044, 0.019, "wood", sides=6)


def yard_fence(m):
    for x, h in ((-1.02, 0.80), (-0.06, 0.73), (0.98, 0.85)):
        m.rod((x, 0, 0), (x + 0.03, h, 0), 0.086, 0.069, "timber", sides=5)
        m.rod((x + 0.03, h - 0.02, 0), (x + 0.01, h + 0.14, 0), 0.076, 0.014, "wood", sides=5)
    for y in (0.26, 0.55):
        m.rod((-1.12, y, 0.04), (1.12, y + 0.046, 0.04), 0.060, 0.050, "wood", sides=5)
    for i in range(8):
        x = -0.92 + i * 0.244
        z = 0.14 + 0.03 * math.sin(3 * i)
        m.rod(
            (x, 0.006, z),
            (x + 0.075, 0.20 + 0.07 * math.cos(i), z + 0.035),
            0.025,
            0.004,
            "moss",
            sides=3,
        )


TOWN = {
    "cottage": lambda m: house(m),
    "inn": lambda m: house(m, True),
    "tower": watchtower,
    "ruin_wall": ruined_wall,
    "dead_tree": dead_tree,
    "brazier": brazier,
    "rubble": rubble,
    "supplies": supply_yard,
    "fence": yard_fence,
}
