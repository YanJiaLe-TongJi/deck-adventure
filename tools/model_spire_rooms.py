"""Silhouette and dressing for the market, treasure vault and bivouac."""

from math import cos, sin, pi, tau
from model_spire_town import panel
from model_spire_regions import polar


def bottle(m, x, y, z, s, col):
    m.rings(
        [
            (y, 0.11 * s, 0.10 * s, x, z),
            (y + 0.08 * s, 0.15 * s, 0.14 * s, x, z),
            (y + 0.28 * s, 0.14 * s, 0.13 * s, x, z),
            (y + 0.34 * s, 0.057 * s, 0.056 * s, x, z),
            (y + 0.43 * s, 0.056 * s, 0.056 * s, x, z),
        ],
        col,
        sides=12,
        smooth=True,
    )
    m.rod((x, y + 0.415 * s, z), (x, y + 0.475 * s, z), 0.061 * s, 0.057 * s, "brass", sides=10)


def stall(m):
    # Textile panels sag between the ridge and their front rail. Split the hem into scallops.
    for x in (-2.03, 2.03):
        for z, y in [(-1.12, 2.91), (1.03, 2.45)]:
            m.rod((x, 0, z), (x, y + 0.16, z), 0.10, 0.076, "wood", sides=9)
            m.stone((x, y + 0.19, z), (0.13, 0.17, 0.13), "gold", sides=10)
    for z, y in [(-1.12, 2.91), (1.03, 2.45)]:
        m.rod((-2.14, y, z), (2.14, y, z), 0.07, 0.07, "brass")
    for i in range(10):
        a = -2.20 + i * 0.44
        b = a + 0.439
        col = "navy" if i % 2 else "teal"

        def p(x, t):
            return (
                x,
                2.94 - 0.47 * t - 0.19 * sin(pi * t) - 0.04 * (1 - (x / 2.2) ** 2),
                -1.20 + 2.38 * t,
            )

        for j in range(4):
            panel(
                m,
                [p(a, j / 4), p(b, j / 4), p(b, (j + 1) / 4), p(a, (j + 1) / 4)],
                (0, -0.028, 0),
                col,
                "indigo",
            )
        y = p((a + b) / 2, 1)[1]
        panel(
            m,
            [
                (a, y, 1.18),
                (b, y, 1.18),
                (b, y - 0.17, 1.18),
                ((a + b) / 2, y - 0.32, 1.18),
                (a, y - 0.17, 1.18),
            ],
            (0, 0, -0.04),
            col,
            "gold",
        )
        m.stone(((a + b) / 2, y - 0.32, 1.18), (0.047, 0.077, 0.047), "gold", sides=6)
    for x in (-1.66, 1.66):
        for z in (0.52, 1.38):
            m.box((x, 0.46, z), (0.093, 0.46, 0.093), "timber")
    m.box((0, 0.90, 0.93), (1.87, 0.10, 0.58), "wood")
    panel(
        m,
        [(-1.39, 1.012, 0.40), (1.32, 1.012, 0.40), (1.32, 1.012, 1.55), (-1.39, 1.012, 1.55)],
        (0, -0.032, 0),
        "burgundy",
        "gold",
    )
    panel(
        m,
        [(-1.39, 1.01, 1.54), (1.32, 1.01, 1.54), (1.32, 0.48, 1.54), (-1.39, 0.48, 1.54)],
        (0, 0, -0.03),
        "burgundy",
        "brass",
    )
    for j in range(6):
        bottle(
            m,
            0.57 + (j % 3) * 0.32,
            1.02,
            0.73 + (j // 3) * 0.36,
            0.70 + (j % 3) * 0.12,
            ("cyan", "violet", "coral", "sky", "teal", "ember")[j],
        )
    for j in range(3):
        m.box((-1.17, 1.075 + j * 0.108, 0.94), (0.33, 0.048, 0.23), ("navy", "wood", "gold")[j])
    for x in (-0.49, -0.15, 0.15):
        for j in range(3):
            m.rod(
                (x, 1.01 + j * 0.049, 1.22),
                (x, 1.055 + j * 0.049, 1.22),
                0.112,
                0.111,
                "gold",
                sides=12,
            )
    # Face, hood and hands of the merchant leaning over the counter.
    m.rings(
        [
            (0.03, 0.43, 0.33, -1.52, 1.46),
            (0.80, 0.36, 0.31, -1.52, 1.46),
            (1.38, 0.44, 0.30, -1.52, 1.48),
            (1.64, 0.23, 0.21, -1.50, 1.50),
        ],
        "indigo",
        sides=12,
    )
    m.stone((-1.50, 1.82, 1.55), (0.29, 0.31, 0.255), "navy", sides=11)
    m.stone((-1.51, 1.79, 1.735), (0.194, 0.168, 0.096), "sandstone", sides=10)
    for x in (-1.59, -1.43):
        m.stone((x, 1.83, 1.82), (0.035, 0.021, 0.020), "ink", sides=6)
    for x in (-1.80, -1.21):
        m.rod((x, 1.42, 1.49), (x, 1.12, 1.80), 0.16, 0.11, "indigo", sides=9)
        m.stone((x, 1.12, 1.85), (0.108, 0.092, 0.15), "sandstone", sides=8)


def chest(m):
    m.box((0, 0.16, 0), (1.47, 0.16, 0.89), "blue_stone")
    m.box((0, 0.36, 0), (1.31, 0.055, 0.79), "brass")
    for i in range(6):
        m.box(
            (-1.018 + i * 0.406, 0.79, 0), (0.199, 0.357, 0.66), "wood" if i % 2 else "roof_brown"
        )
    for y in (0.49, 1.09):
        m.box((0, y, 0), (1.25, 0.068, 0.70), "gold" if y > 1 else "brass")
    for x in (-1.13, -0.79, 0.79, 1.13):
        m.box((x, 0.81, 0), (0.052, 0.36, 0.689), "brass")
        for y in (0.59, 1.02):
            m.stone((x, y, 0.696), (0.038, 0.038, 0.02), "gold", sides=8)
    m.box((0, 0.84, 0.705), (0.155, 0.17, 0.043), "gold")
    m.stone((0, 0.87, 0.748), (0.045, 0.071, 0.017), "ink", sides=7)
    m.box((0, 1.135, 0), (1.09, 0.022, 0.57), "ink")
    for j in range(31):
        a = j * 2.39996
        d = (j / 31) ** 0.5
        x, z = 0.96 * d * cos(a), 0.48 * d * sin(a)
        h = 1.18 + 0.12 * (1 - d)
        m.rod(
            (x, h - 0.03, z),
            (x, h + 0.036, z),
            0.125,
            0.119,
            "gold" if j % 3 else "cream",
            sides=10,
        )
    m.stone((0.32, 1.29, 0.03), (0.15, 0.11, 0.12), "cyan", sides=6)


def lid(m):
    # Origin is the rear hinge line. The world animates this model independently.
    n = 12

    def p(x, t, lift=0):
        return (x, 0.45 * sin(t) + lift, 0.66 + 0.66 * cos(t))

    for i in range(n):
        a = pi * i / n
        b = pi * (i + 1) / n
        panel(
            m,
            [p(-1.22, a), p(1.22, a), p(1.22, b), p(-1.22, b)],
            (0, -0.055, 0),
            "wood" if i % 2 else "roof_brown",
            "timber",
        )
        for x in (-1.19, -0.79, 0.79, 1.19):
            panel(
                m,
                [
                    p(x - 0.047, a, 0.023),
                    p(x + 0.047, a, 0.023),
                    p(x + 0.047, b, 0.023),
                    p(x - 0.047, b, 0.023),
                ],
                (0, -0.014, 0),
                "gold",
                "brass",
            )
    # End caps cross the straight lower edge last.
    for side in (-1, 1):
        pts = [p(side * 1.22, pi * i / n) for i in range(n + 1)]
        panel(m, pts, (-side * 0.051, 0, 0), "wood", "brass")
    m.box((0, 0.007, 1.315), (1.23, 0.06, 0.045), "gold")


def firepit(m):
    m.stone((0, 0.09, 0), (0.92, 0.09, 0.85), "ink", sides=16)
    for i in range(13):
        a = tau * i / 13
        m.stone(
            polar(0.87, a, 0.18), (0.24, 0.17, 0.22), "rock" if i % 3 else "blue_stone", sides=8
        )
    for i in range(5):
        a = i * 1.24
        m.rod(polar(0.77, a, 0.20), polar(0.62, a + pi, 0.33), 0.13, 0.11, "timber", sides=9)
        m.rod(polar(0.54, a, 0.25), (0.03, 0.48, -0.03), 0.078, 0.058, "ember", sides=7)
    for i in range(9):
        a = tau * i / 9
        m.stone(polar(0.45, a, 0.32), (0.14, 0.085, 0.124), "ember" if i % 3 else "iron", sides=8)


def bivouac(m):
    for z in (-1.34, 1.34):
        for side in (-1, 1):
            m.rod((side * 1.27, 0.02, z), (0, 1.88, z), 0.064, 0.048, "wood", sides=7)
    m.rod((0, 1.83, -1.51), (0, 1.86, 1.51), 0.06, 0.06, "wood")
    for side in (-1, 1):
        for j in range(5):
            za = -1.40 + j * 0.56
            zb = za + 0.56
            for i in range(3):

                def pt(t, z):
                    return (side * 1.34 * t, 1.78 * (1 - t) + 0.09 - 0.13 * sin(pi * t), z)

                panel(
                    m,
                    [pt(i / 3, za), pt(i / 3, zb), pt((i + 1) / 3, zb), pt((i + 1) / 3, za)],
                    (0, -0.036, 0),
                    "roof_sage" if j % 3 else "moss",
                    "timber",
                )
    m.box((0, 0.09, 0.35), (0.45, 0.07, 1.16), "burgundy")
    m.rod((-0.46, 0.18, -0.55), (0.46, 0.18, -0.55), 0.19, 0.19, "wood", sides=12)
    for x in (-1.62, 1.62):
        m.rod((x, 0.02, 1.61), (x, 0.25, 1.61), 0.052, 0.048, "timber")
        m.rod((x, 0.19, 1.61), (x * 0.64, 0.53, 1.37), 0.021, 0.021, "sand")


def cookpot(m):
    for i in range(3):
        m.rod(polar(0.72, tau * i / 3, 0.02), (0, 1.80, 0), 0.047, 0.038, "iron")
    m.rod((0, 1.8, 0), (0, 1.17, 0), 0.025, 0.025, "brass")
    m.rings(
        [
            (0.57, 0.20, 0.20, 0, 0),
            (0.72, 0.41, 0.41, 0, 0),
            (0.94, 0.42, 0.42, 0, 0),
            (1.02, 0.34, 0.34, 0, 0),
        ],
        "iron",
        sides=12,
        smooth=True,
    )
    m.stone((0, 1.03, 0), (0.33, 0.056, 0.33), "steel", sides=12)
    for side in (-1, 1):
        m.rod((side * 0.35, 0.95, 0), (side * 0.25, 1.28, 0), 0.032, 0.028, "brass")
        m.rod((side * 0.25, 1.28, 0), (0, 1.31, 0), 0.029, 0.026, "brass")


ROOMS = {
    "merchant_stall": stall,
    "vault_chest": chest,
    "vault_lid": lid,
    "camp_hearth": firepit,
    "bivouac": bivouac,
    "cookpot": cookpot,
}
