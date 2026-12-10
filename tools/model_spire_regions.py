"""Hand-built environment kits for the four regions, in metres around ground zero."""

from math import cos, sin, pi, tau
from random import Random

from model_spire_town import panel


def polar(radius, angle, y, x=0, z=0):
    return (x + radius * cos(angle), y, z + radius * sin(angle))


def leaf(m, stem, tip, width, color):
    x, y, z = stem
    a, b, c = tip
    dx, dz = a - x, c - z
    length = max(0.001, (dx * dx + dz * dz) ** 0.5)
    nx, nz = -dz * width / length, dx * width / length
    mid = (x + 0.47 * dx, y + 0.64 * (b - y) + width * 0.35, z + 0.47 * dz)
    spine = (mid[0], mid[1] + width * 0.42, mid[2])
    left = (mid[0] + nx, mid[1], mid[2] + nz)
    right = (mid[0] - nx, mid[1], mid[2] - nz)
    lower = (mid[0], mid[1] - 0.50 * width, mid[2])
    for p, q in [(stem, left), (left, tip), (tip, right), (right, stem)]:
        m.face([p, q, spine], lower, color, "Root")
        m.face(
            [q, p, lower],
            spine,
            "pine" if color in {"moss", "leaf", "pine", "lime", "teal"} else color,
            "Root",
        )


def elder(m, seed=82):
    r = Random(seed)
    x, z = 0, 0
    bark = "bark" if seed == 82 else "timber"
    m.rings(
        [
            (-0.09, 0.82, 0.75, x, z),
            (0.48, 0.60, 0.49, x + 0.13, z),
            (1.36, 0.43, 0.48, x - 0.13, z + 0.10),
            (2.25, 0.48, 0.40, x - 0.24, z),
            (3.14, 0.29, 0.32, x + 0.03, z - 0.03),
            (3.91, 0.17, 0.19, x + 0.18, z - 0.13),
        ],
        bark,
        sides=12,
    )
    for i in range(10):
        a = i * tau / 10 + r.uniform(-0.17, 0.17)
        foot = polar(r.uniform(0.7, 1.13), a, 0.16)
        tip = polar(r.uniform(1.38, 2.21), a + 0.1, 0.035)
        m.rod(polar(0.36, a, 1.14), foot, 0.26, 0.21, bark, sides=8)
        m.rod(foot, tip, 0.205, 0.035, "moss" if i % 4 == 0 else bark, sides=8)
    for i in range(8):
        a = i * 2.39 + r.uniform(-0.18, 0.18)
        y = 2.02 + i * 0.22
        fork = polar(0.86, a, y + 0.62)
        crown = polar(1.55 if i < 6 else 0.86, a + 0.22, y + 1.26)
        m.rod((-0.12, y, -0.03), fork, 0.256 - i * 0.012, 0.145, bark, sides=8)
        m.rod(fork, crown, 0.16, 0.08, bark, sides=8)
        # Large off-centre boughs, overlapping leaf clusters and hanging fronds.
        cx, cy, cz = crown
        for j in range(4):
            ang = a + j * 2.07
            bx = cx + (0.62 if j else 0) * cos(ang)
            bz = cz + (0.62 if j else 0) * sin(ang)
            by = cy + r.uniform(-0.2, 0.23)
            color = (
                ("pine", "moss", "pine", "leaf")[j]
                if seed == 82
                else ("pine", "moss", "leaf", "moss")[j]
            )
            width = 0.84 + r.random() * 0.25
            ht = 0.45 + r.random() * 0.18
            m.rings(
                [
                    (by - ht * 0.87, width * 0.28, 0.26, bx, bz),
                    (by - ht * 0.59, width * 0.72, 0.62, bx - 0.045, bz),
                    (by - ht * 0.18, width, 0.87, bx, bz + 0.079),
                    (by + ht * 0.27, width * 0.94, 0.78, bx + 0.10, bz + 0.063),
                    (by + ht * 0.68, width * 0.71, 0.64, bx + 0.14, bz - 0.07),
                    (by + ht * 0.94, width * 0.34, 0.31, bx + 0.12, bz - 0.10),
                    (by + ht, width * 0.13, 0.12, bx + 0.11, bz - 0.10),
                ],
                color,
                sides=13,
                smooth=True,
            )
            for k in range(4):
                d = ang + k * 1.55
                leaf(
                    m,
                    polar(0.30, d, by + 0.22, bx, bz),
                    polar(1.12, d, by - 0.11, bx, bz),
                    0.23,
                    "leaf" if k == 1 and j == 2 else color,
                )
        if i % 2 == 0:
            last = crown
            for j in range(5):
                p = (cx + 0.10 * sin(j * 1.35), cy - (j + 1) * 0.28, cz + 0.09 * cos(j * 0.9))
                m.rod(last, p, 0.037, 0.031, "moss", sides=5)
                if j % 2 == 0:
                    leaf(m, p, (p[0] + 0.21, p[1] - 0.23, p[2] + 0.12), 0.08, "leaf")
                last = p


def ferns(m):
    r = Random(15)
    for x, z, h in [(-0.57, 0.32, 0.82), (0.35, -0.18, 1.19), (0.44, 0.63, 0.57)]:
        for j in range(7):
            a = tau * j / 7 + r.random() * 0.17
            for k in range(1, 7):
                t = k / 7

                def point(s):
                    return polar(h * s, a, h * (0.12 + 1.57 * s - 1.24 * s * s), x, z)

                p = point(t)
                m.rod(point((k - 1) / 7), p, 0.020, 0.013, "moss", sides=5)
                for side in (-1, 1):
                    b = a + side * 0.90
                    leaf(
                        m,
                        p,
                        polar(h * (0.38 * (1 - t) + 0.08), b, p[1] + 0.07, p[0], p[2]),
                        0.047 * h * (1.35 - t),
                        "leaf" if k > 3 else "moss",
                    )


def nurse_log(m):
    m.rod((-1.8, 0.36, -0.28), (1.42, 0.34, 0.32), 0.48, 0.36, "bark", sides=14)
    m.rod((1.42, 0.34, 0.32), (1.44, 0.34, 0.325), 0.32, 0.315, "wood", sides=14)
    m.rod((1.441, 0.34, 0.325), (1.445, 0.34, 0.326), 0.18, 0.18, "soil", sides=12)
    for i in range(7):
        x = -1.37 + i * 0.37
        m.stone((x, 0.62, 0.07 * sin(i)), (0.26, 0.15, 0.32), "moss", sides=8)
        if i % 2 == 0:
            m.rod((x, 0.67, 0), (x - 0.14, 0.96, 0.12), 0.052, 0.035, "ivory")
            m.stone((x - 0.14, 0.97, 0.12), (0.15, 0.071, 0.14), "copper", sides=9)


def wharf(m):
    # Continuous boarded platform, with joists, uneven ends, treenails and bollards.
    r = Random(43)
    for i in range(22):
        z = -3.86 + i * 0.365
        seam = r.uniform(-1.95, 1.95)
        for a, b in [
            (-4.28 + r.uniform(-0.13, 0.13), seam - 0.013),
            (seam + 0.013, 4.28 + r.uniform(-0.13, 0.13)),
        ]:
            m.box(
                ((a + b) / 2, -0.087, z),
                ((b - a) / 2, 0.071, 0.176),
                r.choice(("wood", "roof_brown", "bark", "soil")),
            )
        for x in (-3.95, 3.96):
            m.stone((x, -0.01, z), (0.046, 0.012, 0.046), "iron", sides=6)
    for x in (-4.05, 4.05):
        m.box((x, -0.28, 0), (0.14, 0.13, 4.07), "timber")
        for z in (-3.75, 3.75):
            m.rod((x, -0.55, z), (x, 0.49, z), 0.19, 0.16, "timber", sides=10)
            for y in (0.23, 0.36):
                m.rod((x, y, z), (x, y + 0.046, z), 0.177, 0.177, "sand", sides=10)


def skiff(m):
    # Planked V-section hull, raised bow and stern, seats, oar and a coiled rope.
    cross = [
        (-2.31, 0.12, 0.80),
        (-1.70, 0.61, 0.61),
        (-0.72, 0.82, 0.48),
        (0.65, 0.80, 0.48),
        (1.62, 0.59, 0.60),
        (2.24, 0.10, 0.94),
    ]
    for side in (-1, 1):
        for (za, wa, ha), (zb, wb, hb) in zip(cross, cross[1:]):
            for j in range(4):

                def plank(z, w, h, k):
                    t = k / 4
                    return (side * w * (0.24 + 0.76 * t), 0.04 + h * t, z)

                pts = [
                    plank(za, wa, ha, j),
                    plank(zb, wb, hb, j),
                    plank(zb, wb, hb, j + 1),
                    plank(za, wa, ha, j + 1),
                ]
                panel(
                    m, pts, (-side * 0.052, 0.013, 0), "wood" if j % 2 else "roof_brown", "timber"
                )
            m.rod(
                (side * wa, ha + 0.04, za),
                (side * wb, hb + 0.04, zb),
                0.060,
                0.056,
                "sandstone",
                sides=7,
            )
    m.box((0, 0.211, -0.02), (0.42, 0.07, 1.60), "timber")
    for z in (-1.06, -0.05, 1.02):
        m.box((0, 0.42, z), (0.62, 0.05, 0.115), "wood")
    m.rod((-0.77, 0.52, -1.35), (0.62, 0.56, 1.14), 0.036, 0.035, "sandstone")
    leaf(m, (0.52, 0.56, 0.96), (0.88, 0.54, 1.77), 0.108, "wood")


def crane(m):
    m.box((0, 0.17, 0), (0.71, 0.17, 0.62), "basalt")
    m.rod((0, 0.28, 0), (0, 3.56, 0), 0.27, 0.20, "timber", sides=9)
    m.rod((-0.56, 2.92, 0), (1.96, 3.72, 0), 0.19, 0.135, "wood", sides=8)
    m.rod((0.03, 1.60, 0), (1.13, 3.45, 0), 0.143, 0.125, "wood", sides=8)
    m.rod((-0.15, 1.22, -0.35), (-0.15, 1.22, 0.36), 0.40, 0.40, "wood", sides=14)
    for z in (-0.31, -0.16, 0.0, 0.16, 0.31):
        m.rod((-0.15, 1.22, z), (-0.15, 1.22, z + 0.036), 0.41, 0.41, "sandstone", sides=14)
    m.rod((-0.2, 1.26, 0.25), (1.84, 3.77, 0.06), 0.034, 0.034, "sand")
    m.rod((1.83, 3.73, 0.06), (1.83, 1.04, 0.06), 0.031, 0.031, "sand")
    m.box((1.83, 0.85, 0.06), (0.38, 0.22, 0.33), "wood")
    for d in (-0.25, 0.25):
        m.box((1.83 + d, 0.86, 0.06), (0.035, 0.24, 0.35), "iron")


def rib(m):
    for side in (-1, 1):
        last = (side * 1.86, 0.02, 0.17)
        for i in range(1, 9):
            a = i * pi / 17
            p = (side * 1.86 * cos(a), 3.72 * sin(a), 0.17 - 0.58 * sin(a) + 0.15 * cos(2 * a))
            ra = 0.32 - 0.023 * (i - 1)
            m.rod(last, p, ra, ra - 0.024, "plum" if i % 2 else "burgundy", sides=11)
            m.stone(last, (ra * 1.26, ra * 0.85, ra * 1.3), "copper", sides=9)
            if i % 2 == 0:
                m.rod(
                    last,
                    (last[0] * 1.17, last[1] + 0.56, last[2] - 0.20),
                    0.16,
                    0.015,
                    "pink",
                    sides=7,
                )
            last = p
    m.stone((0, 3.73, -0.52), (0.29, 0.29, 0.33), "cream", sides=11)


def clutch(m):
    for x, z, k in [
        (-0.44, 0.12, 0.78),
        (0.30, -0.21, 1),
        (0.43, 0.46, 0.55),
        (-0.03, 0.61, 0.45),
        (-0.68, -0.43, 0.53),
    ]:
        m.rings(
            [
                (0.02, 0.39 * k, 0.36 * k, x, z),
                (0.39 * k, 0.47 * k, 0.43 * k, x, z),
                (0.81 * k, 0.37 * k, 0.33 * k, x, z),
                (1.13 * k, 0.19 * k, 0.17 * k, x, z),
                (1.24 * k, 0.045 * k, 0.05 * k, x, z),
            ],
            "orange",
            sides=13,
            smooth=True,
        )
        for j in range(5):
            a = j * tau / 5 + 0.28
            m.rod(
                polar(0.4 * k, a, 0.07, x, z),
                polar(0.39 * k, a + 0.22, 0.66 * k, x, z),
                0.070 * k,
                0.043 * k,
                "burgundy",
            )
            m.rod(
                polar(0.39 * k, a + 0.22, 0.66 * k, x, z),
                polar(0.21 * k, a + 0.33, 1.03 * k, x, z),
                0.045 * k,
                0.009 * k,
                "copper",
            )


def spire(m):
    for x, z, h in [(0, 0, 3.6), (-0.64, 0.14, 1.95), (0.55, -0.23, 2.58), (0.41, 0.55, 1.17)]:
        m.rings(
            [
                (0, 0.46, 0.41, x, z),
                (0.21, 0.56, 0.48, x, z),
                (0.40 * h, 0.37, 0.31, x + 0.07, z),
                (0.7 * h, 0.31, 0.26, x + 0.12, z - 0.17),
                (h, 0.035, 0.04, x + 0.34, z - 0.26),
            ],
            "plum",
            sides=7,
        )
        for i in range(3):
            m.rod(
                (x + 0.27, 0.20 * h + i * 0.13 * h, z + 0.14),
                (x + 0.30, 0.28 * h + i * 0.13 * h, z + 0.11),
                0.074,
                0.028,
                "orange",
            )


def column(m):
    for y, w, h, col in [
        (0.10, 0.72, 0.10, "blue_stone"),
        (0.27, 0.62, 0.08, "sandstone"),
        (0.42, 0.49, 0.07, "gold"),
    ]:
        m.box((0, y, 0), (w, h, w), col)
    m.rings(
        [
            (0.45, 0.44, 0.44, 0, 0),
            (0.63, 0.42, 0.42, 0, 0),
            (3.02, 0.34, 0.34, 0, 0),
            (3.19, 0.43, 0.43, 0, 0),
        ],
        "ivory",
        sides=16,
    )
    for i in range(12):
        a = i * tau / 12
        m.rod(polar(0.403, a, 0.65), polar(0.322, a, 3.02), 0.052, 0.042, "sandstone", sides=6)
    for y, w, col in [(3.12, 0.48, "gold"), (3.26, 0.58, "ivory"), (3.4, 0.66, "sandstone")]:
        m.box((0, y, 0), (w, 0.077, w), col)


def effigy(m):
    m.box((0, 0.16, 0), (0.84, 0.16, 0.70), "blue_stone")
    m.box((0, 0.40, 0), (0.72, 0.09, 0.59), "gold")
    m.rings(
        [
            (0.48, 0.61, 0.44, 0, 0),
            (1.64, 0.38, 0.36, 0, 0),
            (2.50, 0.54, 0.34, 0, 0),
            (2.7, 0.28, 0.23, 0, 0),
        ],
        "sandstone",
        sides=12,
    )
    m.stone((0, 2.95, 0.04), (0.34, 0.43, 0.30), "ivory", sides=12)
    for side in (-1, 1):
        m.rod((side * 0.44, 2.5, 0.10), (side * 0.63, 1.94, 0.17), 0.19, 0.13, "ivory")
        m.rod((side * 0.63, 1.94, 0.17), (side * 0.44, 2.06, 0.42), 0.13, 0.11, "ivory")
        for j in range(6):
            a = (side * 0.37, 2.4 - j * 0.077, -0.22)
            b = (side * (1.64 - 0.10 * j), 3.64 - j * 0.245, -0.63 + j * 0.065)
            leaf(m, a, b, 0.165, "gold" if j in (0, 5) else "ivory")
    m.rod((-0.45, 0.53, 0.44), (-0.45, 2.85, 0.44), 0.052, 0.050, "gold")


def lantern_caps(m):
    for x, z, h in [
        (-0.39, 0.12, 0.71),
        (0.13, -0.22, 1.20),
        (0.41, 0.27, 0.53),
        (-0.13, 0.45, 0.40),
    ]:
        m.rings(
            [
                (0.01, 0.12, 0.15, x, z),
                (0.39 * h, 0.113, 0.105, x - 0.04, z),
                (0.77 * h, 0.09, 0.10, x + 0.035, z),
            ],
            "ivory",
            sides=9,
            smooth=True,
        )
        m.rings(
            [
                (0.69 * h, 0.40 * h, 0.34 * h, x, z),
                (0.76 * h, 0.47 * h, 0.41 * h, x, z),
                (0.94 * h, 0.29 * h, 0.25 * h, x - 0.025, z),
                (h, 0.09 * h, 0.09 * h, x - 0.04, z),
            ],
            "cream",
            sides=13,
            smooth=True,
        )
        for k in range(6):
            a = k * tau / 6
            m.rod(
                polar(0.11 * h, a, 0.74 * h, x, z),
                polar(0.43 * h, a, 0.74 * h, x, z),
                0.019,
                0.009,
                "copper",
                sides=5,
            )


def lamp(m):
    m.rings(
        [(0.02, 0.32, 0.32, 0, 0), (0.19, 0.34, 0.34, 0, 0), (0.32, 0.18, 0.18, 0, 0)],
        "rock",
        sides=10,
    )
    m.rod((0, 0.28, 0), (0, 2.11, 0), 0.092, 0.073, "wood", sides=10)
    m.rod((-0.14, 2.08, 0), (0.59, 2.27, 0), 0.087, 0.067, "wood", sides=8)
    m.rod((0.54, 2.24, 0), (0.54, 1.97, 0), 0.031, 0.029, "brass")
    for y, ra, rb, col in [
        (1.32, 0.16, 0.22, "iron"),
        (1.40, 0.18, 0.20, "ember"),
        (1.80, 0.23, 0.10, "brass"),
    ]:
        m.rod((0.54, y, 0), (0.54, y + (0.38 if col == "ember" else 0.12), 0), ra, rb, col, sides=8)
    for i in range(4):
        a = tau * i / 4 + pi / 4
        m.rod(polar(0.19, a, 1.4, 0.54), polar(0.22, a, 1.81, 0.54), 0.022, 0.019, "iron")


REGIONS = {
    "elder": elder,
    "grove_crown": lambda m: elder(m, 37),
    "feather_ferns": ferns,
    "nurse_log": nurse_log,
    "wharf": wharf,
    "skiff": skiff,
    "dock_crane": crane,
    "hive_rib": rib,
    "hive_clutch": clutch,
    "chitin_spire": spire,
    "fluted_column": column,
    "winged_effigy": effigy,
    "lantern_caps": lantern_caps,
    "storm_lamp": lamp,
}
