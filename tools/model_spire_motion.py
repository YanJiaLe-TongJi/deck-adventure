"""Continuous secondary motion, in bind-pose coordinates and normalized take time."""

from math import sin, cos, tau, pi


PEOPLE = {"hero", "ally", "knight", "mage", "bandit", "queen", "golem"}


def articulation(kind, pivots):
    sx, sy, sz = pivots[4]
    if kind in PEOPLE:
        hand = (sx + 0.065, sy - 0.245, sz + 0.058)
        train = (0, 1.17, -0.245)
    else:
        hand = (sx + 0.18, sy + (0.13 if kind in {"bird", "fish"} else -0.14), sz)
        train = (0, pivots[1][1], -0.28)
    return [*pivots, (-hand[0], hand[1], hand[2]), hand, train]


def skin(point, joint, kind):
    x, y, z = point
    # A blended edge on cloth, tails and feathers keeps the joint continuous.
    if joint == "Chest" and kind in PEOPLE and z < -0.17:
        return "Train", max(0, min(0.94, (1.27 - y) * 1.5)) * min(1, (-z - 0.17) * 12)
    if joint in ("Root", "Chest") and kind in {"fish", "slug", "bird", "ghost"} and z < -0.27:
        return "Train", min(0.97, (-z - 0.27) * 2.8)
    if joint in ("ArmL", "ArmR"):
        if kind in {"bird", "fish"}:
            return "Tip" + joint[-1], max(0, min(0.98, (abs(x) - 0.43) * 2.6))
        if kind in PEOPLE:
            return "Tip" + joint[-1], max(0, min(1, (1.19 - y) * 6))
    return joint, 0


def secondary(kind, variation, action, bone, t):
    """Rotations in degrees, offsets as a proportion of authored body size."""
    phase = tau * t
    sway = sin(phase)
    breath = sin(phase - 0.45) + 0.19 * sin(2 * phase - 0.9)
    late = sin(phase - 0.95)
    side = -1 if bone.endswith("L") else 1
    heavy = kind in {"golem", "titan", "ship", "hourglass"}
    flow = kind in {"leaf_slime", "twig_slime", "slug", "fish", "ghost", "sandworm"}
    flying = kind in {"bird", "ghost"}
    offset, rot, scale = (0, 0, 0), (0, 0, 0), (1, 1, 1)
    if action == "Idle":
        strength = 0.78 + 0.36 * variation
        if bone == "Root":
            lift = 0.081 if flying else 0.029 if flow else 0.010 if heavy else 0.016
            offset = (0.014 * sway * strength, lift * breath, 0.006 * late)
            rot = ((1.8 if flow else 0.6) * late, 1.3 * sway, 0.9 * breath)
        elif bone == "Chest":
            rot = ((3 if heavy else 5) * breath, (2 if heavy else 4) * sway, 1.5 * late)
            stretch = (0.061 if flow else 0.026 if kind == "fungus" else 0.014) * breath
            scale = (1 - stretch * 0.42, 1 + stretch, 1 - stretch * 0.33)
        elif bone == "Head":
            glance = 0.68 * sin(phase + 0.58) + 0.32 * sin(2 * phase - 1.07)
            rot = (-3.6 * late, (4 if heavy else 8) * glance, 2.2 * sway)
        elif bone.startswith("Arm"):
            beat = sin(phase - 0.5 + side * 0.29)
            rot = (-4 * late, side * 3 * beat, side * (15 if kind == "bird" else 5) * beat)
        elif bone.startswith("Tip"):
            beat = sin(phase - 1.05 + side * 0.3)
            rot = (-4 * beat, side * 3 * late, side * (13 if flying else 4) * beat)
        elif bone == "Train":
            rot = (5 * late, (13 if flow else 6) * sin(phase - 1.25), 3 * sway)
        elif bone.startswith("Leg"):
            rot = (-1.2 * breath, side * 0.7 * late, side * 1.1 * sway)
    else:
        peak = sin(pi * t)
        trail = sin(2 * pi * t - 0.6) * peak
        if bone == "Train":
            rot = ((13 if action == "Walk" else 20) * trail, -15 * sway * peak, 5 * peak)
        elif bone.startswith("Tip"):
            reach = {
                "MeleeAttack": 32,
                "RangedOrMagicAttack": 23,
                "Defend": 21,
                "Hit": 15,
                "SkillCast": 18,
                "BuffPower": 23,
                "Walk": 12,
                "Victory": 14,
            }.get(action, 8)
            rot = (-reach * trail, side * 5 * peak, side * 10 * peak)
        elif bone == "Head" and action not in ("Hit", "Death"):
            rot = (
                -6 * trail,
                7 * peak * (1 if action == "MeleeAttack" else -0.55),
                3 * sway * peak,
            )
        elif bone.startswith("Leg") and action not in ("Walk", "Death"):
            rot = ((-12 if side < 0 else 8) * peak, side * 5 * peak, -side * 4.5 * peak)
        if bone == "Root" and action == "MeleeAttack":
            offset = (0, -0.055 * peak, 0.115 * (-sway) * peak)
        if kind in {"leaf_slime", "twig_slime", "fungus"} and bone == "Chest" and action != "Death":
            h = 0.09 * sway * peak
            scale = (1 - h * 0.50, 1 + h, 1 - h * 0.50)
    return offset, rot, scale
