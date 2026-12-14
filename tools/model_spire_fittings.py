"""Articulated armor, cloth folds, shells, feathers and biological surface details."""

import math

from model_spire_town import panel


def cloak(m, cloth, hem, spread):
    # A pleated back hangs from the gorget. The hem divides into individual tails.
    rows = []
    for tier, (width, y, z) in enumerate(
        (
            (0.24, 1.43, -0.15),
            (0.38, 1.19, -0.26),
            (0.40, 0.85, -0.32),
            (0.46 * spread, 0.39, -0.38),
        )
    ):
        row = []
        for i in range(9):
            u = (i - 4) / 4
            fold = (1 if i % 2 == 0 else -1) * (0.026 + tier * 0.010)
            tip = y + ((0.07 if i % 2 else -0.07) + 0.045 * u if tier == 3 else 0)
            row.append((u * width, tip, z + fold + 0.07 * u * u))
        rows.append(row)
    for lower, upper in zip(rows[1:], rows):
        for i in range(8):
            pts = [upper[i], upper[i + 1], lower[i + 1], lower[i]]
            panel(m, pts, (0, 0, 0.018), cloth, hem, "Chest")
    for side in (0, 8):
        for j in range(3):
            m.rod(rows[j][side], rows[j + 1][side], 0.020, 0.019, hem, "Chest", 5)


def armor(m, kind, theme, variation):
    dark, base, accent = theme
    knight = kind in ("hero", "knight")
    caster = kind in ("mage", "ally", "queen")
    heavy = kind == "golem"
    if not heavy:
        cloak(m, base if knight or caster else dark, "brass", 1 if caster else 0.90)
    for sign, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
        sx = sign * (0.44 if heavy else 0.37)
        m.rings(
            [(1.25, 0.17, 0.17, sx, 0), (1.28, 0.204, 0.207, sx, 0), (1.315, 0.198, 0.204, sx, 0)],
            "brass" if knight or heavy else dark,
            arm,
            10,
        )
        m.stone((sx + sign * 0.045, 1.11, 0.064), (0.093, 0.10, 0.105), dark, arm, 8)
        m.rings(
            [
                (0.91, 0.111, 0.115, sx + sign * 0.09, 0.08),
                (0.96, 0.131, 0.124, sx + sign * 0.08, 0.07),
                (1.06, 0.105, 0.112, sx + sign * 0.06, 0.055),
            ],
            "steel" if knight else accent,
            arm,
            9,
        )
        m.stone((sign * 0.19, 0.53, 0.06), (0.14, 0.13, 0.14), "iron" if knight else dark, leg, 9)
        if knight or heavy:
            m.stone((sign * 0.19, 0.54, 0.152), (0.094, 0.101, 0.051), "steel", leg, 8)
            m.rings(
                [
                    (0.225, 0.119, 0.132, sign * 0.226, 0.04),
                    (0.26, 0.124, 0.14, sign * 0.225, 0.04),
                    (0.38, 0.110, 0.13, sign * 0.211, 0.035),
                ],
                "steel",
                leg,
                9,
            )
            m.stone(
                (sx, 1.395, 0.10), (0.119, 0.084, 0.118), "silver" if knight else "brass", arm, 8
            )
        else:
            m.rings(
                [(0.24, 0.12, 0.127, sign * 0.222, 0.04), (0.29, 0.123, 0.131, sign * 0.22, 0.04)],
                "wood",
                leg,
                8,
            )
    if knight:
        # Nose guard, articulated cheeks and a trailing plume read from the high camera.
        m.rings([(1.67, 0.269, 0.238, 0, 0), (1.70, 0.275, 0.243, 0, 0)], "brass", "Head", 14)
        for sign in (-1, 1):
            panel(
                m,
                [
                    (sign * 0.09, 1.68, 0.23),
                    (sign * 0.215, 1.655, 0.153),
                    (sign * 0.216, 1.48, 0.12),
                    (sign * 0.12, 1.52, 0.218),
                ],
                (0, 0, -0.026),
                "steel",
                "iron",
                "Head",
            )
            m.rod(
                (sign * 0.204, 1.65, 0.107),
                (sign * 0.252, 1.78, -0.014),
                0.031,
                0.022,
                "gold",
                "Head",
                6,
            )
        panel(
            m,
            [
                (-0.032, 1.71, 0.246),
                (0.032, 1.71, 0.246),
                (0.036, 1.56, 0.253),
                (0, 1.51, 0.247),
                (-0.035, 1.56, 0.252),
            ],
            (0, 0, -0.024),
            "silver",
            "iron",
            "Head",
        )
        for i in range(5):
            z = -0.048 - i * 0.051
            y = 1.90 - i * 0.013
            m.rod(
                (0, y, z),
                (0.02, y + 0.13 - i * 0.012, z - 0.125),
                0.064 - i * 0.005,
                0.014,
                base,
                "Head",
                7,
            )
        # Overlapping segmented plates follow the shape of the breastplate.
        for i in range(3):
            y = 0.94 + 0.106 * i
            m.rings(
                [
                    (y, 0.266 + i * 0.032, 0.203 + i * 0.010, 0, 0.013),
                    (y + 0.074, 0.278 + i * 0.032, 0.218 + i * 0.009, 0, 0.012),
                ],
                "iron" if i == 0 else "steel",
                "Chest",
                11,
            )
        m.rod((-0.26, 1.38, 0.13), (0.20, 0.86, 0.23), 0.046, 0.043, "wood", "Chest", 5)
        m.stone((-0.22, 1.34, 0.17), (0.055, 0.054, 0.037), "gold", "Chest", 6)
        for i in range(6):
            a = i * math.tau / 6
            m.stone(
                (0.49 + 0.142 * math.cos(a), 0.916 + 0.234 * math.sin(a), 0.222),
                (0.024, 0.025, 0.014),
                "gold",
                "TipR",
                6,
            )
    elif heavy:
        # The training guardian carries a properly weighted hammer head.
        m.rod((-0.56, 0.70, 0.155), (-0.52, 1.42, 0.30), 0.048, 0.053, "timber", "ArmL", 8)
        m.box((-0.53, 1.47, 0.31), (0.20, 0.12, 0.13), "iron", "ArmL")
        for x in (-0.71, -0.35):
            m.box((x, 1.47, 0.31), (0.055, 0.14, 0.154), "brass", "ArmL")
        for i in range(3):
            m.box((0, 1.38 - i * 0.052, 0.24), (0.112 - i * 0.012, 0.009, 0.012), "iron", "Chest")
        for sign in (-1, 1):
            m.stone((sign * 0.244, 1.72, 0.096), (0.072, 0.085, 0.069), "brass", "Head", 7)
    elif caster:
        for i in range(8):
            a = i * math.tau / 8
            x, z = 0.29 * math.cos(a), 0.23 * math.sin(a)
            panel(
                m,
                [(x - 0.052, 1.36, z), (x + 0.052, 1.36, z), (x * 1.05, 1.22, z * 1.12)],
                (0, -0.012, 0),
                "brass",
                dark,
                "Chest",
            )
        for i in range(3):
            m.rings(
                [
                    (1.72 + i * 0.045, 0.064, 0.064, -0.50, 0.16),
                    (1.745 + i * 0.045, 0.061, 0.061, -0.5, 0.16),
                ],
                "gold",
                "ArmL",
                8,
            )
    else:
        m.rod((-0.27, 1.34, 0.14), (0.18, 0.82, 0.22), 0.039, 0.042, "wood", "Chest", 5)
        m.stone((-0.19, 0.81, 0.21), (0.091, 0.082, 0.061), "brass", "Chest", 7)


def monster(m, kind, theme, variation, species):
    dark, base, bright = theme
    if kind in ("leaf_slime", "twig_slime"):
        # Tiny surface inclusions and tapered, ribbed leaf blades on the crown.
        for x, y, z, size in (
            (-0.25, 0.50, 0.326, 0.034),
            (0.25, 0.42, 0.36, 0.035),
            (-0.32, 0.26, 0.321, 0.045),
            (0.12, 0.62, 0.277, 0.029),
        ):
            m.stone((x, y, z), (size, size * 0.71, size * 0.39), bright, "Chest", 8)
        if kind == "leaf_slime":
            for s in (-1, 1):
                vein = [
                    (0.13, 0.96, -0.03),
                    (0.13 + s * 0.16, 1.045, -0.048),
                    (0.13 + s * 0.40, 1.13, -0.086),
                ]
                p = [
                    vein[0],
                    (0.13 + s * 0.13, 1.12, -0.084),
                    vein[2],
                    (0.13 + s * 0.21, 1.009, -0.02),
                ]
                panel(m, p, (0, -0.021, 0), "leaf", "moss", "Head")
                m.rod(vein[0], vein[1], 0.018, 0.012, "lime", "Head", 5)
                m.rod(vein[1], vein[2], 0.012, 0.004, "lime", "Head", 5)
        return
    if kind in ("ship", "hourglass"):
        for sign, arm in ((-1, "ArmL"), (1, "ArmR")):
            for j in range(4):
                if kind == "ship":
                    m.stone(
                        (sign * (0.38 - 0.04 * abs(j - 1.5)), 0.50, (j - 1.5) * 0.34),
                        (0.065, 0.078, 0.092),
                        "gold",
                        arm,
                        8,
                    )
                else:
                    x = sign * 0.32
                    m.rings(
                        [
                            (0.28 + j * 0.34, 0.082, 0.082, x, 0.22),
                            (0.32 + j * 0.34, 0.081, 0.081, x, 0.22),
                        ],
                        "gold",
                        arm,
                        8,
                    )
        return
    if kind in ("scarab", "titan", "toad", "slug"):
        for side, arm, leg in ((-1, "ArmL", "LegL"), (1, "ArmR", "LegR")):
            wide = 0.54 if kind in ("scarab", "titan") else 0.43
            m.stone((side * (wide + 0.17), 0.46, 0.20), (0.115, 0.11, 0.12), dark, arm, 8)
            m.stone((side * 0.34, 0.23, -0.26), (0.097, 0.112, 0.105), dark, leg, 8)
            for finger in range(3):
                x = side * (wide + 0.055) + 0.045 * (finger - 1)
                m.rod(
                    (x, 0.12, 0.37),
                    (x + 0.030 * (finger - 1), 0.044, 0.53 + 0.025 * (1 - abs(finger - 1))),
                    0.041,
                    0.007,
                    "ivory",
                    arm,
                    5,
                )
    if kind in ("titan", "scarab"):
        for side in (-1, 1):
            for i in range(4):
                z = -0.50 + i * 0.24
                # Individual scutes overlap behind the three dorsal spines.
                m.stone(
                    (side * (0.29 + 0.035 * math.sin(i)), 0.955, z),
                    (0.25, 0.107, 0.175),
                    base if i % 2 else dark,
                    "Chest",
                    8,
                )
            a = (side * 0.24, 0.86, 0.59)
            b = (side * 0.37, 0.71, 0.77)
            c = (side * 0.45, 0.88 if kind == "titan" else 0.78, 0.89 + variation * 0.07)
            m.rod(a, b, 0.09, 0.063, "ivory", "Head", 8)
            m.rod(b, c, 0.064, 0.007, "cream", "Head", 8)
    elif kind in ("bird", "fish"):
        for sign, arm in ((-1, "ArmL"), (1, "ArmR")):
            for i in range(5):
                start = (sign * (0.28 + i * 0.045), 0.90 + i * 0.022, -0.05 - i * 0.055)
                end = (sign * (0.66 + i * 0.049), 0.87 + 0.05 * i, -0.42 + i * 0.04)
                m.rod(start, end, 0.093 - i * 0.006, 0.006, bright if i % 2 else dark, arm, 5)
    elif kind == "fungus":
        for i in range(16):
            a = i * math.tau / 16
            m.rod(
                (0.19 * math.cos(a), 1.12, 0.10 + 0.15 * math.sin(a)),
                (0.58 * math.cos(a), 1.078, 0.10 + 0.43 * math.sin(a)),
                0.029,
                0.012,
                "ivory",
                "Head",
                5,
            )
    elif kind == "ghost":
        for i in range(6):
            a = i * math.tau / 6
            x, z = math.cos(a), math.sin(a)
            m.rod(
                (0.29 * x, 0.76, 0.22 * z),
                (0.46 * x, 0.27, 0.34 * z),
                0.082,
                0.017,
                dark,
                "Chest",
                6,
            )
            m.rod(
                (0.46 * x, 0.28, 0.34 * z),
                (0.36 * x, 0.14, 0.46 * z),
                0.03,
                0.006,
                bright,
                "Chest",
                5,
            )
    elif kind == "slug":
        for i in range(4):
            m.stone(
                (0, 0.72 - i * 0.095, -0.33 - i * 0.15),
                (0.27 - i * 0.045, 0.090, 0.112),
                bright if i % 2 else dark,
                "Root",
                8,
            )
    else:
        for i in range(7):
            a = i * math.tau / 7
            m.stone(
                (0.30 * math.cos(a), 1.05 - 0.15 * abs(math.sin(a)), 0.39 * math.sin(a)),
                (0.068, 0.052, 0.073),
                bright,
                "Chest",
                7,
            )
    if species == "TWO_TAILED_RAT":
        for s in (-1, 1):
            m.stone((s * 0.21, 1.08, 0.40), (0.12, 0.15, 0.048), bright, "Head", 10)
            a = (s * 0.18, 0.48, -0.54)
            b = (s * 0.39, 0.31, -0.86)
            c = (s * 0.53, 0.52, -1.12)
            m.rod(a, b, 0.063, 0.042, bright, "Root", 7)
            m.rod(b, c, 0.042, 0.008, bright, "Root", 7)


def decorate(mesh, kind, theme, variation, species):
    if kind in ("hero", "ally", "bandit", "knight", "golem", "mage", "queen"):
        armor(mesh, kind, theme, variation)
    else:
        monster(mesh, kind, theme, variation, species)
