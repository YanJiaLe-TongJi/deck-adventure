"""Landmarks seen both from the chapter board and at encounter scale."""

import math
from math import sin, cos, pi

from geometry import Solid
from model_spire_town import house, roof, dress_window

STONE = ("b7a58e", "cbb79b", "c0af98", "d2bda2", "bcaa93")
RED = ("af593a", "ce7950", "b56543", "c16a44")


def blockwall(m, x, z, w, h, d, rows=4, crenels=True):
    m.box(
        (x, h / 2 - 0.19, z),
        (max(0.05, w / 2 - 0.13), h / 2 + 0.15, max(0.05, d / 2 - 0.14)),
        "a59886",
    )
    step = h / rows
    for j in range(rows):
        count = max(2, round(w / 1.13))
        for i in range(-1, count):
            l = max(0, (i + (j % 2) * 0.5) * w / count)
            r = min(w, (i + 1 + (j % 2) * 0.5) * w / count)
            if r - l > 0.1:
                m.box(
                    (x - w / 2 + (r + l) / 2, (j + 0.5) * step, z),
                    ((r - l) / 2 - 0.013, step / 2 - 0.018, d / 2 + 0.035),
                    STONE[(i * 7 + j * 3) % len(STONE)],
                )
    m.box((x, h + 0.06, z), (w / 2 + 0.07, 0.11, d / 2 + 0.09), "d6c2a4")
    if d > 1.6:
        for side in (-1, 1):
            for j in range(rows):
                count = max(2, round(d / 0.92))
                for i in range(-1, count):
                    lo = max(0, (i + (j % 2) * 0.5) * d / count)
                    hi = min(d, (i + 1 + (j % 2) * 0.5) * d / count)
                    if hi - lo > 0.10:
                        m.box(
                            (
                                x + side * (w / 2 + 0.026),
                                step * (j + 0.5),
                                z - d / 2 + (lo + hi) / 2,
                            ),
                            (0.043, step / 2 - 0.017, (hi - lo) / 2 - 0.016),
                            STONE[(i + j * 3) % 5],
                        )
    if crenels:
        for i in range(max(1, round(w / 1.65))):
            m.box((x - w / 2 + 0.5 + i * 1.65, h + 0.47, z), (0.36, 0.35, d / 2), "bbaa95")


def arch(m, radius, spring, outer, top, depth):
    """A true through-opening, voussoirs with a continuous soffit."""
    for i in range(15):
        a, b = pi * i / 15, pi * (i + 1) / 15

        def ring(r, u, z):
            return (r * cos(u), spring + r * sin(u), z)

        top_face = [
            ring(radius, a, depth / 2),
            ring(outer, a, depth / 2),
            ring(outer, b, depth / 2),
            ring(radius, b, depth / 2),
        ]
        m.prism(top_face, (0, 0, -depth), STONE[(i * 7) % 5])
        v, w = ring(outer, a, depth / 2 - 0.055), ring(outer, b, depth / 2 - 0.055)
        m.prism([v, (v[0], top, v[2]), (w[0], top, w[2]), w], (0, 0, -depth + 0.11), "b5a48f")
    for side in (-1, 1):
        for j in range(3):
            m.box(
                (side * (radius + outer) / 2, spring * (j + 0.5) / 3, 0),
                ((outer - radius) / 2, spring / 6, depth / 2),
                STONE[(j + 1) % 5],
            )


def banner(m, x, y, z, w, drop):
    m.rod((x - w * 0.72, y + 0.12, z), (x + w * 0.72, y + 0.12, z), 0.078, 0.078, "a77945")
    for i in range(6):

        def p(j, lower):
            u = j / 6
            return (
                x + (u - 0.5) * w,
                y - (drop * (0.8 + 0.2 * abs(2 * u - 1)) + (0.15 if j == 4 else 0) if lower else 0),
                z + 0.11 * sin(u * pi * 3),
            )

        m.prism(
            [p(i, False), p(i + 1, False), p(i + 1, True), p(i, True)],
            (0, 0, -0.035),
            ("8e3140", "9f3b46", "ad4550", "98333f", "842b3a", "a23b46")[i],
        )


def gate(m, towers=True, flags=True):
    arch(m, 1.82, 1.65, 2.37, 4.48, 1.55)
    for side in (-1, 1):
        x = side * 3.25
        blockwall(m, x, 0, 2.13, 5.6 if towers else 4.5, 2.28, 8, False)
        h = 5.6 if towers else 4.5
        m.box((x, h + 0.20, 0), (1.18, 0.14, 1.26), "d0ba98")
        if towers:
            for j in range(5):
                y, rad = h + 0.32 + j * 0.31, 1.81 - j * 0.32
                m.rings(
                    [(y, rad, rad, x, 0), (y + 0.32, rad - 0.36, rad - 0.36, x, 0)],
                    RED[(j + 1) % 4],
                    sides=4,
                    angle=pi / 4,
                )
            for z in [-1.18, 1.18]:
                m.box((x, h - 1.0, z), (0.14, 0.42, 0.025), "554d4b")
            if flags:
                banner(m, x, 3.67, 1.21, 1.05, 2.20)
    for i in range(7):
        xx = (i - 3) * 0.64
        for j in range(2):
            z = 0.76
            yy = 4.32 - j * 0.31
            if yy - 0.15 > 1.65 + math.sqrt(max(0, 2.37**2 - xx**2)):
                m.box((xx, yy, z), (0.31, 0.145, 0.035), STONE[(i + j) % 5])


def stone_bridge(m):
    span, width = 6.4, 4.25

    # Springing, arch crown and cambered road use the same longitudinal stations.
    def height(z):
        return 0.075 + 1.45 * (1 - (z / span) ** 2) + 0.66 * (1 - z / span) / 2

    def underside(z):
        return -2.34 + 3.32 * math.sqrt(max(0, 1 - (z / span) ** 2))

    for i in range(24):
        a, b = -span + 2 * span * i / 24, -span + 2 * span * (i + 1) / 24
        poly = [
            (width / 2, height(a) - 0.105, a),
            (width / 2, height(b) - 0.105, b),
            (width / 2, underside(b), b),
            (width / 2, underside(a), a),
        ]
        m.prism(poly, (-width, 0, 0), STONE[i % 5], "9c9588")
        for s in (-1, 1):
            x = s * (width / 2 + 0.035)
            m.prism(
                [
                    (x, underside(a), a),
                    (x, underside(b), b),
                    (x, underside(b) + 0.37, b),
                    (x, underside(a) + 0.37, a),
                ],
                (-s * 0.08, 0, 0),
                STONE[(i + 2) % 5],
            )
            top = [(x, height(v) + 0.64, v) for v in (a, b)]
            m.prism(
                [top[0], top[1], (x - s * 0.29, top[1][1], b), (x - s * 0.29, top[0][1], a)],
                (0, -0.64, 0),
                STONE[(i // 2) % 5],
            )
        for j in range(-1, 5):
            l = max(-1.85, -1.85 + 3.7 * (j + 0.5 * (i % 2)) / 4) + 0.012
            r = min(1.85, -1.85 + 3.7 * (j + 1 + 0.5 * (i % 2)) / 4) - 0.012
            if r <= l:
                continue
            pts = [
                (l, height(a) + 0.045, a + 0.011),
                (r, height(a) + 0.045, a + 0.011),
                (r, height(b) + 0.045, b - 0.011),
                (l, height(b) + 0.045, b - 0.011),
            ]
            m.prism(
                pts,
                (0, -0.15, 0),
                ("cbbda7", "cfbfa9", "c8baa5", "cdbfaa")[(i * 3 + j) % 4],
                "b4a58f",
            )
    for z in (-span + 0.32, span - 0.32):
        for x in (-width / 2, width / 2):
            m.box((x, height(z) + 0.47, z), (0.26, 0.51, 0.27), "c8b6a0")
            m.box((x, height(z) + 1.02, z), (0.29, 0.07, 0.30), "d4c2a6")


def timber_bridge(m):
    for x in (-1.05, 1.05):
        m.box((x, -0.14, 0), (0.14, 0.18, 4.85), "785539")
        for z in (-4.55, -2.25, 0, 2.25, 4.55):
            m.box((x, 0.15, z), (0.13, 1.00, 0.13), "8d6442")
        for y in (0.50, 0.91):
            m.box((x, y, 0), (0.075, 0.075, 4.65), "b98d57")
    for i in range(28):
        m.box(
            (0, 0.075, (i - 13.5) * 0.35),
            (1.25, 0.09, 0.169),
            ("aa7b4a", "ba8b56", "ac8150")[i % 3],
        )


def mill(m):
    m.rings(
        [(-0.28, 2.46, 2.46, 0, 0), (0.25, 2.46, 2.46, 0, 0), (1.55, 2.18, 2.18, 0, 0)],
        "ada08a",
        sides=16,
    )
    for j in range(3):
        for i in range(16):
            a, b = (i + j * 0.5) * pi / 8, (i + 1 + j * 0.5) * pi / 8
            r = 2.53 - j * 0.085
            m.prism(
                [(r * cos(t), 0.13 + j * 0.46, r * sin(t)) for t in (a, b)]
                + [((r - 0.06) * cos(t), 0.56 + j * 0.46, (r - 0.06) * sin(t)) for t in (b, a)],
                (-0.075 * cos((a + b) / 2), 0, -0.075 * sin((a + b) / 2)),
                STONE[(i + j) % 5],
            )
    m.rings(
        [(1.4, 2.24, 2.24, 0, 0), (5.9, 1.68, 1.68, 0, 0), (7.1, 1.56, 1.56, 0, 0)],
        "efdbab",
        sides=20,
    )
    for j in range(5):
        y = 7.02 + j * 0.26
        r = 1.89 - j * 0.33
        m.rings(
            [(y, r, r, 0, 0), (y + 0.08, r, r, 0, 0), (y + 0.31, r - 0.40, r - 0.40, 0, 0)],
            RED[(j + 1) % 4],
            sides=16,
        )
    m.rod((0, 8.32, 0), (0, 8.61, 0), 0.09, 0.018, "987449")
    # A recessed plank door and its rounded stone surround follow the tower's curve.
    for i in range(7):
        x = (i - 3) * 0.125
        z = math.sqrt(2.43**2 - x * x)
        h = 1.06 + 0.28 * math.sqrt(max(0, 1 - (x / 0.49) ** 2))
        m.box((x, h / 2, z), (0.059, h / 2, 0.085), "805e40" if i % 2 else "8a6644")
    for j in range(3):
        for sign in (-1, 1):
            m.box((sign * 0.53, 0.17 + j * 0.32, 2.38), (0.10, 0.157, 0.14), STONE[j])
    for i in range(9):
        a, b = i * pi / 9, (i + 1) * pi / 9
        m.prism(
            [
                (r * cos(t), 0.95 + r * sin(t), 2.49)
                for r, t in [(0.44, a), (0.65, a), (0.65, b), (0.44, b)]
            ],
            (0, 0, -0.18),
            STONE[i % 5],
        )
    m.box((0, 0.06, 2.60), (0.65, 0.085, 0.27), "c9b292")
    for x, y, z in [(-0.68, 3.05, 1.90), (0.49, 4.70, 1.75)]:
        m.box((x, y, z - 0.026), (0.30, 0.43, 0.09), "d8bb8d")
        m.box((x, y, z), (0.23, 0.34, 0.08), "544a42")
        m.box((x, y - 0.35, z + 0.04), (0.3, 0.045, 0.11), "c3a47d")
    for i in range(32):
        a = i * 2.4 + 0.2
        y = 1.86 + (i * 0.713) % 4.88
        r = 2.24 - (y - 1.4) * 0.121 + 0.003
        w = 0.06 + 0.055 * (i % 3)
        h = 0.08 + 0.035 * (i % 2)

        def chip(u, v):
            return (
                (r - v * 0.12 + 0.016) * cos(a + u / r),
                y + v,
                (r - v * 0.12 + 0.016) * sin(a + u / r),
            )

        m.face(
            [
                chip(-w, 0),
                chip(-w * 0.2, h),
                chip(w * 0.9, h * 0.62),
                chip(w, 0),
                chip(-w * 0.14, -h * 0.5),
            ],
            (0, y, 0),
            "dbbd90" if i % 3 else "dec698",
        )
    hub = (0, 5.98, 1.98)
    m.rod((0, 5.98, 1.24), (0, 5.98, 2.51), 0.32, 0.37, "7c5739", sides=12)
    for k in range(4):
        a = pi / 4 + k * pi / 2

        def p(t, s, depth=0):
            return (
                cos(a) * t - sin(a) * s,
                hub[1] + sin(a) * t + cos(a) * s,
                hub[2] + depth + s * 0.13,
            )

        m.rod(p(0.15, 0, 0.12), p(4.75, 0, 0.12), 0.13, 0.077, "815635")
        for i in range(5):
            t = 1.08 + i * 0.68
            m.prism(
                [p(t, 0.07), p(t + 0.68, 0.07), p(t + 0.68, 1.04), p(t, 1.01)],
                (0, 0, -0.06),
                ("efbd65", "eab45d", "f1c673")[i % 3],
            )
            m.rod(p(t, 0, 0.075), p(t, 1.12, 0.075), 0.033, 0.033, "ad7944", sides=5)
        m.rod(p(1.08, 1.05), p(4.55, 1.05), 0.05, 0.05, "b88a50")
    m.rod((0, 5.98, 2.42), (0, 5.98, 2.60), 0.30, 0.19, "c08a47", sides=12)


def cart(m, loaded):
    for x in (-0.85, 0.85):
        for z in (-0.72, 0.72):
            for i in range(12):
                a, b = i * pi / 6, (i + 1) * pi / 6

                def pt(t, r):
                    return (x, 0.66 + r * cos(t), z + r * sin(t))

                m.rod(pt(a, 0.62), pt(b, 0.62), 0.075, 0.075, "795232", sides=5)
                if i % 2 == 0:
                    m.rod(pt(a, 0.07), pt(a, 0.60), 0.045, 0.041, "b88c50")
            m.rod((x - 0.13, 0.66, z), (x + 0.13, 0.66, z), 0.14, 0.14, "766553")
        m.box((x * 0.85, 1.16, 0), (0.07, 0.31, 1.35), "ac7a45")
        m.rod((x * 0.78, 0.76, 1.06), (x * 0.65, 0.40, 2.65), 0.08, 0.07, "946539")
    m.box((0, 0.86, 0), (0.81, 0.14, 1.32), "8a613d")
    if loaded:
        for x, z, y in [
            (-0.38, -0.56, 1.48),
            (0.36, -0.50, 1.48),
            (-0.35, 0.50, 1.48),
            (0.35, 0.53, 1.48),
            (0, -0.18, 2.0),
        ]:
            m.rings(
                [
                    (y - 0.35, 0.46, 0.59, x, z),
                    (y - 0.25, 0.56, 0.66, x, z),
                    (y + 0.26, 0.55, 0.65, x, z),
                    (y + 0.36, 0.46, 0.57, x, z),
                ],
                ("e3b357", "e9bf68")[int(z > 0)],
                sides=8,
                angle=pi / 8,
            )
            for zz in (-0.25, 0.25):
                m.box((x, y + 0.355, z + zz), (0.40, 0.020, 0.027), "a88448")


def fountain(m):
    m.rings(
        [(-0.14, 2.65, 2.65, 0, 0), (0.13, 2.65, 2.65, 0, 0), (0.27, 2.4, 2.4, 0, 0)],
        "a49682",
        sides=10,
    )
    m.rings([(0.24, 2.23, 2.23, 0, 0), (0.50, 2.23, 2.23, 0, 0)], "579f9a", sides=10)
    for j in range(2):
        for i in range(20):
            if j and i in (2, 3, 6):
                continue
            a, b = (i + j * 0.5) * pi / 10, (i + 1 + j * 0.5) * pi / 10
            m.prism(
                [
                    (r * cos(t), 0.56 + j * 0.39, r * sin(t))
                    for r, t in [(2.53, a), (2.53, b), (2.06, b), (2.06, a)]
                ],
                (0, -0.38, 0),
                STONE[(i + j) % 5],
            )
    for i, (x, r, h) in enumerate(
        [(0, 0.70, 0.52), (0, 0.50, 0.58), (0.06, 0.46, 0.56), (-0.06, 0.39, 0.49)]
    ):
        y = 0.48 + [0.0, 0.52, 1.10, 1.66][i]
        m.rings([(y, r, r, x, 0), (y + h, r * 0.94, r * 0.94, x, 0.04)], STONE[i], sides=7)
    m.stone((1.65, 0.7, 1.8), (0.5, 0.28, 0.26), "c3ae93")
    for x, y, z, r in [
        (-0.20, 2.64, 0.04, 0.38),
        (-0.19, 3.08, 0, 0.32),
        (0.28, 2.58, -0.21, 0.23),
        (-0.10, 0.46, -1.62, 0.42),
        (0.79, 0.52, 1.44, 0.29),
    ]:
        m.stone((x, y, z), (r, r * 0.91, r * 0.81), "b7a68f", sides=7)


def stall(m, red):
    for x in (-1.43, 1.43):
        for z in (-0.73, 0.73):
            m.rod((x, 0, z), (x, 2.4 - z * 0.35, z), 0.095, 0.085, "86603f")
    for i in range(7):
        x = -1.65 + i * 3.3 / 7
        color = ("a64e49" if red else "c8a065") if i % 2 == 0 else "eed19b"
        m.prism(
            [
                (x, 2.83, -0.98),
                (x + 3.3 / 7, 2.83, -0.98),
                (x + 3.3 / 7, 2.12, 1.02),
                (x, 2.12, 1.02),
            ],
            (0, -0.10, 0),
            color,
        )
        m.box((x + 1.65 / 7, 2.0, 1.02), (1.65 / 7, 0.11, 0.045), color)
    m.box((0, 0.68, 0.32), (1.33, 0.45, 0.47), "976c46")
    for x in (-0.89, 0, 0.89):
        m.box((x, 1.20, 0.32), (0.35, 0.12, 0.36), "b68752")
        for j in range(3):
            m.stone(
                (x - 0.17 + 0.16 * j, 1.38, 0.35),
                (0.105, 0.10, 0.105),
                "ae783a" if red else "8a994f",
            )


def granary(m):
    house(m, True)
    # Projecting loading loft, hoist and slatted porch face the landing.
    for x in (-1.31, 1.31):
        m.rod((x, -0.12, 2.30), (x, 1.91, 2.30), 0.095, 0.09, "805737")
    for x in (-1.42, 1.42):
        m.rod((x, 1.84, 2.27), (x, 2.41, 1.12), 0.10, 0.09, "805737")
    m.prism(
        [(-1.54, 2.42, 1.10), (1.54, 2.42, 1.10), (1.54, 1.93, 2.68), (-1.54, 1.93, 2.68)],
        (0, -0.11, 0),
        "bc8856",
        "825b3d",
    )
    for i in range(3):
        x = -0.85 + i * 0.80
        m.box((x, 0.38, 1.84), (0.36, 0.38, 0.38), "be935a")
        for xx in (-0.29, 0.29):
            m.box((x + xx, 0.38, 2.23), (0.043, 0.37, 0.025), "dfb77a")


def twin_house(m):
    house(m, True)
    x, z = 1.43, -0.21
    m.box((x, 1.01, z), (0.72, 1.01, 0.83), "dfc696")
    for a in (-0.67, 0.68):
        m.box((x + a, 1.01, z + 0.83), (0.061, 1.02, 0.08), "73503a")
    roof(m, x, 2.04, z, 0.91, 0.99, 0.78, ("c47949", "a7593e", "ca8153"), rows=4)
    dress_window(m, x, 1.12, z + 0.86, 0.51, 0.60)


def gable_joinery(m, large):
    w, d, eave, rise = (1.58, 1.14, 2.19, 1.23) if large else (1.28, 1.07, 1.82, 1.05)
    for side in [-1, 1]:
        zz = side * (d + 0.24)
        m.box((0, eave + 0.04, zz), (w + 0.035, 0.063, 0.045), "7c533b")
        m.box((0, eave + rise * 0.48, zz), (0.050, rise * 0.47, 0.047), "7d563c")
        for hand in [-1, 1]:
            m.rod(
                (hand * w * 0.88, eave + 0.09, zz),
                (hand * 0.14, eave + rise * 0.77, zz),
                0.053,
                0.044,
                "80573e",
                sides=4,
            )
            m.rod(
                (hand * w * 0.59, eave + 0.09, zz),
                (hand * w * 0.59, eave + rise * 0.39, zz),
                0.054,
                0.054,
                "8b6041",
                sides=4,
            )
        m.box((0, eave + rise * 0.37, zz + side * 0.055), (0.189, 0.209, 0.04), "694e40")
        m.box((0, eave + rise * 0.37, zz + side * 0.098), (0.145, 0.165, 0.014), "a59479")
        m.box((0, eave + rise * 0.37, zz + side * 0.12), (0.022, 0.168, 0.017), "6d4d35")
        m.box((0, eave + rise * 0.18, zz + side * 0.10), (0.238, 0.036, 0.085), "ad8b66")
    for hand in [-1, 1]:
        for h in (0.61, 1.02):
            m.box((hand * (w + 0.03), h, -d * 0.72), (0.06, 0.038, 0.22), "a78968")
    for x in (-0.41, 0.06):
        m.box((x, 0.76, d + 0.20), (0.024, 0.31, 0.022), "9c764e")


def boarded_hoarding(m):
    for x in (-1.2, 1.2):
        m.rod((x - 0.38, 0, 0.29), (x + 0.22, 1.54, -0.23), 0.12, 0.095, "745437")
        m.rod((x + 0.33, 0, -0.39), (x - 0.22, 1.48, 0.27), 0.11, 0.09, "89613e")
    for i in range(5):
        z = -0.42 + i * 0.20
        m.rod(
            (-1.7 + 0.12 * i, 0.30 + 0.21 * i, z),
            (1.42, 0.43 + 0.22 * i, z + 0.18),
            0.12,
            0.09,
            ("936840", "a67949", "806040")[i % 3],
            sides=5,
        )
    m.box((1.83, 0.36, 0.44), (0.45, 0.36, 0.38), "b28753")
    m.box((1.83, 0.74, 0.44), (0.48, 0.045, 0.41), "c49a63")


def supplies(m):
    for x, z, size in [(-0.66, 0, 0.54), (0.34, -0.31, 0.52), (-0.76, -0.51, 0.43)]:
        m.box((x, size, z), (size, size, size * 0.78), "ae8251")
        for j in (-1, 1):
            m.box((x + j * size * 0.76, size, z + size * 0.80), (0.045, size, 0.025), "cca16b")
        m.rod(
            (x - size * 0.8, 0.10, z + size * 0.87),
            (x + size * 0.8, 1.87 * size, z + size * 0.87),
            0.040,
            0.040,
            "cea56c",
            sides=4,
        )
    for x, z in [(0.72, 0.59), (0.13, 0.61)]:
        for y, r, s in [
            (0, 0.28, 0.33),
            (0.18, 0.33, 0.37),
            (0.47, 0.37, 0.33),
            (0.68, 0.33, 0.28),
        ]:
            m.rings([(y, r, r, x, z), (y + 0.20, s, s, x, z)], "a67e52", sides=12)
        for y, r in [(0.14, 0.32), (0.65, 0.34)]:
            m.rings(
                [(y, r + 0.018, r + 0.018, x, z), (y + 0.05, r + 0.018, r + 0.018, x, z)],
                "6f6759",
                sides=12,
            )


def stair(m, w, length, height):
    count = max(3, round(height / 0.23))
    for i in range(count):
        z = (i + 0.5) * length / count
        top = height * (1 - i / count)
        for j in range(4):
            x = w * ((j + 0.5) / 4 - 0.5)
            m.box(
                (x, top / 2 - 0.05, z),
                (w / 8 - 0.006, top / 2 + 0.05, length / count / 2),
                STONE[(i + j * 7) % 5],
            )
        for s in (-1, 1):
            m.box(
                (s * (w / 2 + 0.17), top / 2 + 0.12, z),
                (0.17, top / 2 + 0.30, length / count / 2),
                STONE[(i + 3) % 5],
            )


def assets(scene):
    for name, fn in [
        ("Farmhouse", lambda m: house(m)),
        ("Timber inn", lambda m: house(m, True)),
        ("Wharf granary", granary),
        ("Gabled guild house", twin_house),
        ("Banner gate", gate),
        ("Snow pass gate", lambda m: gate(m, True, False)),
        ("Postern", lambda m: gate(m, False)),
        ("Single arch bridge", stone_bridge),
        ("Footbridge", timber_bridge),
        ("Ochre sail mill", mill),
        ("Hay wagon", lambda m: cart(m, True)),
        ("Abandoned cart", lambda m: cart(m, False)),
        ("Broken fountain", fountain),
        ("Wine awning", lambda m: stall(m, True)),
        ("Linen awning", lambda m: stall(m, False)),
        ("Broken hoarding", boarded_hoarding),
        ("Cooper and carrier goods", supplies),
    ]:
        scene.parts[name] = m = Solid()
        fn(m)
        if name in ("Farmhouse", "Timber inn", "Wharf granary", "Gabled guild house"):
            gable_joinery(m, name != "Farmhouse")
    scene.parts["Curtain wall"] = m = Solid()
    blockwall(m, 0, 0, 5, 2.55, 0.73)
    scene.parts["Warehouse arch"] = m = Solid()
    arch(m, 1.12, 0.94, 1.52, 2.59, 1.1)
    for side in (-1, 1):
        blockwall(m, side * 2.1, 0, 1.21, 2.50, 1.1, 4, False)
    scene.parts["Roadside chapel"] = m = Solid()
    arch(m, 1.22, 0.85, 1.68, 3.04, 0.79)
    for x in (-1.85, 1.85):
        blockwall(m, x, -1.1, 0.61, 2.75 if x < 0 else 1.71, 2.99, 4, False)
    for i in range(4):
        m.box((-1.25 + i * 0.37, 3.18 + i * 0.24, 0), (0.24, 0.27, 0.34), STONE[i])
    for side in (-1, 1):
        for j in range(3):
            m.box((side * 1.93, 0.28 + j * 0.43, -2.78), (0.28, 0.21, 0.33), STONE[j + 1])
        for i in range(4):
            m.box((side * 2.16, 0.26, -1.15 + i * 0.71), (0.25, 0.27, 0.32), STONE[i])
    for i in range(3):
        m.rod(
            (1.87, 1.74, -2.33 + i * 0.67),
            (0.31, 2.94 - i * 0.16, -2.38 + i * 0.67),
            0.11,
            0.08,
            "805e40",
            sides=5,
        )
    m.box((0.25, 0.24, -2.7), (1.34, 0.24, 0.31), "b8aa94")
    for i in range(9):
        a = i * 0.77
        m.stone((2.03 * cos(a), 0.17, 1.43 * sin(a) - 0.6), (0.26, 0.21, 0.29), STONE[i % 5])
    scene.parts["Occupation standard"] = m = Solid()
    m.rod((0, 0, 0), (0, 5.3, 0), 0.14, 0.10, "765236")
    banner(m, 0, 5.12, 0.15, 1.88, 3.12)
    scene.parts["Village gatepost"] = m = Solid()
    for j in range(4):
        r = 0.56 - j * 0.045
        m.box((0, 0.30 + j * 0.53, 0), (r, 0.265, r), STONE[j])
    m.box((0, 2.17, 0), (0.49, 0.12, 0.49), "ddc6a6")
    m.rod((0.1, 2.2, 0), (0.1, 4.30, 0), 0.071, 0.055, "845b3b")
    banner(m, 0.10, 4.20, 0.13, 0.78, 1.51)
    scene.parts["Iron brazier"] = m = Solid()
    for i in range(3):
        a = i * 2 * pi / 3
        m.rod(
            (0.61 * cos(a), 0, 0.61 * sin(a)),
            (0.37 * cos(a), 0.94, 0.37 * sin(a)),
            0.08,
            0.07,
            "514e4a",
        )
    m.rings(
        [(0.75, 0.36, 0.36, 0, 0), (1.19, 0.70, 0.70, 0, 0), (1.26, 0.71, 0.71, 0, 0)],
        "5f5450",
        sides=10,
    )
    for i in range(7):
        a = i * 2 * pi / 7
        m.rings(
            [
                (1.24, 0.21, 0.21, 0.31 * cos(a), 0.31 * sin(a)),
                (1.53, 0.17, 0.15, 0.32 * cos(a), 0.31 * sin(a)),
                (1.76 + (i % 3) * 0.14, 0.025, 0.025, 0.29 * cos(a) + 0.07, 0.32 * sin(a)),
            ],
            ("ec9945", "ffc564", "de7738")[i % 3],
            sides=5,
        )
