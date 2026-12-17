"""Anatomy and regalia specific to the campaign's major encounters."""

from math import cos, sin, tau

from model_spire_town import panel


def sandworm(m, kind, theme, variation):
    # The rising body bends toward the viewer. Build a recessed maw instead of
    # capping the last ring of the body with a flat polygon.
    rings = [
        (-0.72, 0.18, -0.92, 0.31),
        (-0.58, 0.24, -0.64, 0.42),
        (-0.38, 0.38, -0.44, 0.52),
        (-0.26, 0.60, -0.27, 0.61),
        (-0.16, 0.86, -0.13, 0.67),
        (-0.06, 1.10, 0.04, 0.65),
        (0.04, 1.34, 0.23, 0.59),
    ]
    for i, (x, y, z, r) in enumerate(rings):
        bone = "Root" if i < 3 else "Chest"
        m.stone((x, y, z), (r, r * 0.65, r * 0.78), "wood" if i % 2 else "umber", bone, 13)
        m.rings(
            [
                (y - 0.11, r * 0.91, r * 0.76, x, z),
                (y + 0.012, r * 1.03, r * 0.83, x, z),
                (y + 0.103, r * 0.95, r * 0.78, x + 0.018, z + 0.018),
            ],
            "copper",
            bone,
            15,
        )
        for sign in (-1, 1):
            arm = "LegL" if sign < 0 else "LegR"
            m.rod(
                (x + sign * r * 0.77, y, z - 0.02),
                (x + sign * r * 1.21, y + 0.18, z - 0.19),
                0.095,
                0.009,
                "sand",
                arm if i < 2 else bone,
                7,
            )

    def rim(a, r, depth):
        return (
            0.04 + cos(a) * r,
            1.59 + sin(a) * r * 0.79 + depth * 0.61,
            0.39 - sin(a) * r * 0.61 + depth * 0.79,
        )

    for i in range(24):
        a = i * tau / 24
        b = (i + 1) * tau / 24
        joint = "Head"
        for outer, du, inner, dv, shade in [
            (0.72, 0, 0.62, 0.16, "copper"),
            (0.62, 0.16, 0.47, 0.12, "burgundy"),
            (0.47, 0.12, 0.33, -0.07, "red"),
            (0.33, -0.07, 0.07, -0.19, "ink"),
        ]:
            pts = [rim(a, outer, du), rim(b, outer, du), rim(b, inner, dv), rim(a, inner, dv)]
            m.face(pts, (0.04, 1.18, 0.11), shade, joint)
        for rr, dd, span in [(0.53, 0.15, 0.17), (0.37, 0.015, 0.105)]:
            m.rod(
                rim(a, rr, dd),
                rim(a + 0.065, rr - span, dd + 0.09),
                0.043,
                0.005,
                "ivory",
                joint,
                6,
            )
        if i % 3 == 0:
            jaw = "ArmL" if cos(a) < 0 else "ArmR"
            p = rim(a, 0.66, 0.02)
            m.rod(p, rim(a + 0.13, 0.91, 0.29), 0.101, 0.023, "brass", jaw, 7)
    m.stone((0.04, 1.45, 0.26), (0.20, 0.13, 0.15), "ink", "Head", 11)
    return [
        (0, 0.20, -0.58),
        (-0.16, 0.69, -0.17),
        (0.04, 1.36, 0.26),
        (-0.42, 1.60, 0.39),
        (0.49, 1.60, 0.39),
        (-0.64, 0.21, -0.75),
        (0.03, 0.21, -0.68),
    ]


def details(m, species):
    if species == "QUEEN":
        # Continuous flared silk, overlapping embroidered panels and a high openwork crown.
        m.rings(
            [
                (0.10, 0.44, 0.38, 0, -0.05),
                (0.22, 0.51, 0.41, 0, -0.06),
                (0.64, 0.38, 0.31, 0, -0.06),
                (0.94, 0.26, 0.22, 0, -0.04),
            ],
            "burgundy",
            "Chest",
            16,
        )
        for j in range(12):
            a = j * tau / 12
            top = (0.26 * cos(a), 0.90, 0.21 * sin(a) - 0.04)
            hem = (0.48 * cos(a + 0.08), 0.18, 0.39 * sin(a + 0.08) - 0.06)
            m.rod(top, hem, 0.022, 0.015, "gold", "Chest", 6)
            m.stone(hem, (0.034, 0.045, 0.029), "gold", "Chest", 7)
        for j in range(8):
            a = j * tau / 8
            x, z = 0.25 * cos(a), 0.235 * sin(a)
            top = (x * 1.32, 2.05 + 0.12 * (j % 2 == 0), z * 1.32)
            m.rod((x, 1.77, z), top, 0.049, 0.019, "gold", "Head", 7)
            m.stone(top, (0.043, 0.074, 0.042), "cyan" if j % 2 else "ivory", "Head", 7)
        m.rings([(1.72, 0.26, 0.25, 0, 0), (1.79, 0.26, 0.25, 0, 0)], "gold", "Head", 14)
        a = (0.48, 0.92, 0.20)
        m.rod(a, (0.65, 1.30, 0.27), 0.041, 0.03, "brass", "TipR", 7)
        for j in (-1, 1):
            p = (0.65 + j * 0.25, 1.30, 0.27 + j * 0.10)
            m.rod((0.65, 1.30, 0.27), p, 0.035, 0.029, "gold", "TipR", 6)
            m.rod(p, (p[0] + j * 0.04, 0.70, p[2] + 0.035), 0.008, 0.009, "cream", "TipR", 5)
    elif species in {"CEREMONIAL_BEAST", "KNOWLEDGE_DEMON", "LAGAVULIN_MATRIARCH"}:
        high = 1.22 if species == "CEREMONIAL_BEAST" or species == "LAGAVULIN_MATRIARCH" else 1.70
        for side in (-1, 1):
            a = (side * 0.20, high, 0.15)
            for j in range(4):
                p = (side * (0.35 + 0.10 * j), high + 0.16 + j * 0.092, 0.09 - j * 0.12)
                m.rod(a, p, 0.105 - j * 0.016, 0.096 - j * 0.02, "ivory", "Head", 9)
                if j in (1, 2):
                    m.rod(
                        p,
                        (p[0] + side * 0.09, p[1] + 0.20, p[2] + 0.04),
                        0.048,
                        0.008,
                        "gold",
                        "Head",
                        7,
                    )
                a = p
        if species == "LAGAVULIN_MATRIARCH":
            for j in range(18):
                a = j * 0.54
                r = 0.09 + 0.021 * j
                m.stone(
                    (r * cos(a), 1.15 + 0.18 * cos(a), -0.19 + r * sin(a)),
                    (0.12, 0.074, 0.11),
                    "sandstone",
                    "Chest",
                    8,
                )
    elif species in {"CRUSHER", "ROCKET"}:
        for side, joint in [(-1, "ArmL"), (1, "ArmR")]:
            scale = 1.25 if (side < 0) == (species == "CRUSHER") else 0.78
            x = side * (0.52 + 0.15 * scale)
            m.stone(
                (x, 0.58, 0.41), (0.19 * scale, 0.20 * scale, 0.25 * scale), "copper", joint, 11
            )
            for k in [-1, 1]:
                a = (x + k * 0.14 * scale, 0.6, 0.51)
                b = (x + k * 0.22 * scale, 0.71, 0.71)
                c = (x + k * 0.09 * scale, 0.77, 0.89)
                m.rod(a, b, 0.10 * scale, 0.067 * scale, "coral", joint, 8)
                m.rod(b, c, 0.065 * scale, 0.009, "cream", joint, 7)
    elif species == "SOUL_FYSH":
        for side, joint in [(-1, "ArmL"), (1, "ArmR")]:
            for j in range(5):
                p = (side * 0.33, 0.8 + j * 0.032, -0.03 - j * 0.066)
                q = (side * (0.94 - j * 0.035), 1.20 - j * 0.06, -0.09 - j * 0.19)
                panel(
                    m,
                    [p, q, (q[0] - 0.08 * side, q[1] - 0.12, q[2] - 0.06)],
                    (0, -0.019, 0),
                    "cyan",
                    "sky",
                    joint,
                )
        m.rod((0, 1.04, 0.47), (0.12, 1.39, 0.67), 0.032, 0.019, "teal", "Head", 8)
        m.stone((0.12, 1.38, 0.70), (0.069, 0.08, 0.068), "cream", "Head", 10)
    elif species == "TEST_SUBJECT":
        for j in range(3):
            x = -0.35 + j * 0.34
            m.rod((x, 0.94, -0.24), (x + 0.07, 1.48, -0.37), 0.087, 0.086, "steel", "Chest", 9)
            m.rod(
                (x + 0.02, 1.05, -0.27), (x + 0.045, 1.36, -0.34), 0.097, 0.099, "lime", "Chest", 9
            )
        for sign in [-1, 1]:
            for j in range(4):
                a = (sign * 0.38, 0.82 + j * 0.06, 0.18 - j * 0.04)
                m.rod(
                    a,
                    (a[0] + 0.06 * sign, a[1] + 0.04, a[2] + 0.07),
                    0.017,
                    0.015,
                    "ivory",
                    "Chest",
                    6,
                )
