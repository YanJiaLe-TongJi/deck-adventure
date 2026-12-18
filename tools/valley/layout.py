"""Register the ground plan against the approved 1448 × 1086 chapter elevation.

Each survey point names a model feature and its contact point on the painted board.
The two screen coordinates constrain the horizontal plane, retaining modeled heights.
"""

import math
import numpy as np
from scipy.interpolate import RBFInterpolator
from landscape import ground

TARGET = np.array([0.0, 4.0, 0.0])
DIRECTION = np.array([0.34, 0.77, 1.0])
HEIGHT = 78.0
WIDTH = HEIGHT * 4 / 3

# Source X,Z; image u,v; optional explicit contact elevation for constructed surfaces.
SURVEY = [
    ((0, 43), (692, 952)),
    ((-20, 29), (360, 832)),
    ((-9.1, 18.2), (535, 743)),
    ((3, 7.1), (745, 648), 1.90),
    ((3, -2.1), (814, 555)),
    ((26.2, 28), (1256, 713)),
    ((23, 17), (1132, 549)),
    ((32, -10), (1282, 422)),
    ((-39.3, 15.7), (183, 685), 1.43),
    ((-37, 20.3), (148, 769), 1.44),
    ((-28.2, 5.9), (323, 529), 1.5),
    ((5, -14.5), (865, 396)),
    ((3, -34.3), (899, 197), 7.52),
    ((10.4, -31.5), (1024, 229), 7.52),
    ((20, -40.5), (1152, 159), 7.50),
    ((9, -22.5), (962, 292), 7.48),
    ((-22, -12), (509, 403)),
    ((-13, -22), (654, 303)),
    ((-42, 35), (45, 868)),
    ((-44, 14), (47, 618)),
    ((-47, -11), (213, 403)),
    ((-41, -34), (415, 221)),
    ((-32, -38), (511, 197)),
    ((-22, -46), (692, 120)),
    ((-9, -48), (842, 48)),
    ((1, -50), (993, 38)),
    ((29, -51), (1219, 72)),
    ((37, -44), (1330, 146)),
    ((45, 15), (1418, 665)),
    ((37, 33), (1330, 850)),
    ((18, 42), (1058, 940)),
    ((-23, 45), (290, 953)),
    ((0, 50), (626, 1024)),
    ((43, -36), (1410, 295)),
]


class Survey:
    def __init__(self):
        eye = DIRECTION / np.linalg.norm(DIRECTION)
        right = np.cross([0, 1, 0], eye)
        right /= np.linalg.norm(right)
        up = np.cross(eye, right)
        axes = np.stack((right, up))
        positions, offsets = [], []
        for original, (u, v), *elevation in SURVEY:
            x, z = original
            y = elevation[0] if elevation else ground(x, z)
            screen = np.array([(u / 1448 - 0.5) * WIDTH, (0.5 - v / 1086) * HEIGHT])
            mapped = np.linalg.solve(axes[:, [0, 2]], screen + axes @ TARGET - axes[:, 1] * y)
            positions.append(original)
            offsets.append(mapped - original)
        self.field = RBFInterpolator(positions, offsets, smoothing=37, kernel="thin_plate_spline")

    def move(self, points):
        points = np.asarray(points, dtype=float).reshape(-1, 2)
        return points + self.field(points)

    def pass_grade(self, original, mapped):
        """Carve a level apron beneath both towers, then let the trail climb behind the arch."""
        center = self.move([[20, -40.5]])[0]
        offset = mapped - center
        yaw = math.radians(32)
        across = offset @ np.array([math.cos(yaw), -math.sin(yaw)])
        along = offset @ np.array([math.sin(yaw), math.cos(yaw)])
        outside = np.maximum.reduce(
            [abs(across) - 5.6, along - 3.8, -along - 10.2, np.zeros(len(along))]
        )
        t = np.clip(1 - outside / 3.5, 0, 1)
        weight = t * t * (3 - 2 * t)
        delta = np.zeros(len(mapped))
        near = weight > 0
        base = np.array([ground(x, z) for x, z in original[near]])
        delta[near] = weight[near] * (7.47 + 0.15 * np.maximum(-along[near] - 2.1, 0) - base)
        return delta

    def sculpt(self, mesh, grade):
        pos, normals, colors = zip(*mesh.vertices)
        p = np.array(pos)
        # A solid vertical face shares the same planar samples at every height.
        unique, inverse = np.unique(p[:, [0, 2]], axis=0, return_inverse=True)
        mapped = self.move(unique)
        p[:, [0, 2]] = mapped[inverse]
        dx = (self.move(unique + [0.012, 0]) - mapped) / 0.012
        dz = (self.move(unique + [0, 0.012]) - mapped) / 0.012
        n = np.array(normals)
        ox, oz = n[:, 0].copy(), n[:, 2].copy()
        det = (dx[:, 0] * dz[:, 1] - dx[:, 1] * dz[:, 0])[inverse]
        if np.any(det <= 0):
            raise ValueError("The registered terrain folded across a survey point")
        n[:, 0] = (dz[inverse, 1] * ox - dx[inverse, 1] * oz) / det
        n[:, 2] = (-dz[inverse, 0] * ox + dx[inverse, 0] * oz) / det
        if grade:
            delta = self.pass_grade(unique, mapped)
            p[:, 1] += delta[inverse]
            sy = (self.pass_grade(unique + [0.012, 0], mapped + dx * 0.012) - delta) / 0.012
            sz = (self.pass_grade(unique + [0, 0.012], mapped + dz * 0.012) - delta) / 0.012
            n[:, 0] -= n[:, 1] * (dz[inverse, 1] * sy[inverse] - dx[inverse, 1] * sz[inverse]) / det
            n[:, 2] -= (
                n[:, 1] * (-dz[inverse, 0] * sy[inverse] + dx[inverse, 0] * sz[inverse]) / det
            )
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        mesh.vertices = list(zip(p, n, colors))

    def apply(self, scene):
        # Bridges must meet their abutments at both ends, even on a curved bank.
        # Transform their vertices, stairs and continuous curtain walls with the terrain.
        from geometry import Solid

        for node in scene.nodes:
            name = node.get("mesh", "")
            if (
                name not in ("Footbridge", "Single arch bridge", "Curtain wall")
                and "steps" not in name
            ):
                continue
            src = scene.parts[name]
            copy = Solid()
            key = "Built " + str(len(scene.worlds)) + " " + node["name"]
            yaw = 2 * math.atan2(node["rotation"][1], node["rotation"][3])
            c, s = math.cos(yaw), math.sin(yaw)
            rotation = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
            p, n, col = zip(*src.vertices)
            p = (np.array(p) * node["scale"]) @ rotation.T + node["translation"]
            n = (np.array(n) / node["scale"]) @ rotation.T
            n /= np.linalg.norm(n, axis=1, keepdims=True)
            copy.vertices = list(zip(p, n, col))
            copy.indices = src.indices
            scene.parts[key] = copy
            scene.worlds.append(key)
            node.update(mesh=key, translation=[0, 0, 0], rotation=[0, 0, 0, 1], scale=[1, 1, 1])
        used = {n.get("mesh") for n in scene.nodes}
        scene.parts = {k: v for k, v in scene.parts.items() if k in used}
        for name in scene.worlds:
            self.sculpt(
                scene.parts[name], name not in ("Radial plaza paving",) and "steps" not in name
            )
        for node in scene.nodes:
            name = node.get("mesh")
            if not name or name in scene.worlds:
                continue
            x, y, z = node["translation"]
            new = self.move([[x, z]])[0]
            node["translation"] = [new[0], y, new[1]]
            if name in ("Mountain fir", "Farmhouse", "Gabled guild house", "Timber inn"):
                node["translation"][1] += self.pass_grade(np.array([[x, z]]), new[None, :])[0]
            yaw = 2 * math.atan2(node["rotation"][1], node["rotation"][3])
            forward = np.array([math.sin(yaw), math.cos(yaw)])
            along = self.move([[x + 0.03 * forward[0], z + 0.03 * forward[1]]])[0] - new
            angle = math.atan2(along[0], along[1]) / 2
            node["rotation"] = [0, math.sin(angle), 0, math.cos(angle)]
