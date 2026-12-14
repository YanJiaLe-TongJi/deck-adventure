"""Survey TownWalk's shipped grids and generate (or check) the 25 battle layouts."""
from __future__ import annotations

import argparse
import itertools
import json
import math
import re
import struct
from pathlib import Path


ZONES = [
    ("W1_river_flood", "barn wood dock mill", "洪水冲毁木桥", "桥断", "bridge_collapse"),
    ("W1b_dock_mill", "wood dock mill", "洪水冲毁木桥", "桥断", "bridge_collapse"),
    ("W2_west_slide", "watergate wheel homes", "山崖塌方埋路", "塌方", "rubble_slide"),
    ("C1_south_barricade", "toll south", "魔军重兵封门", "封门", "spiked_barricade"),
    ("E1_orchard_wall", "chapel orchard eastgate", "东墙坍塌封道", "墙塌", "rubble_slide"),
    ("E1b_orchard_gate", "orchard eastgate", "东墙坍塌封道", "墙塌", "rubble_slide"),
    ("C2_bridge_fire", "bridge forge", "石桥垮塌失火", "桥毁", "bridge_collapse"),
    ("E2_store_curfew", "post store", "魔军栅栏封街", "封街", "spiked_barricade"),
    ("U1_viaduct_collapse", "viaduct falls", "高架拱桥垮塌", "桥断", "bridge_collapse"),
    ("U2_plaza_ruins", "sTop boss high_chapel", "攻城残骸封阶", "残骸", "siege_wreckage"),
]

ROOT = Path(__file__).resolve().parents[1]
RIG = [tuple(map(float, row.split(","))) for row in re.findall(
    r"^TOWN_CAMERA\((.*)\)", (ROOT / "scene/chapter1/Source/runtime/town_camera_rig.inc")
    .read_text(encoding="utf8"), re.MULTILINE)]


def exploration_camera(foot, height, turn=0):
    """TownWalk exploration framing, including the shared district offsets."""
    def weight(centre, inner, outer):
        t = max(0, min(1, (outer - math.dist(foot, centre)) / (outer - inner)))
        return t*t*(3 - 2*t)

    wide = weight((-16.65, 18.3), 7.5, 17.5)
    x, y, z = foot[0], height + 1.30, -foot[1] - 1.50
    x += (-16.65 - x) * wide * .25
    z += (-19 - z) * wide * .30
    yaw, pitch, distance = turn + 4*(1-wide), 24+5*wide, 25+9.3*wide
    for cx, cy, inner, outer, dx, dy, dz, d, p, a in RIG:
        w = weight((cx, cy), inner, outer)
        x, y, z = x+dx*w, y+dy*w, z+dz*w
        yaw, pitch, distance = yaw+a*w, pitch+p*w, distance+d*w
    return dict(focus=(x, y, z), yaw=yaw, pitch=pitch, distance=distance)


def camera_axes(camera):
    yaw, pitch = (math.radians(camera[k]) for k in ("yaw", "pitch"))
    return ((math.sin(yaw)*math.cos(pitch), math.sin(pitch), math.cos(yaw)*math.cos(pitch)),
            (math.cos(yaw), 0, -math.sin(yaw)),
            (-math.sin(yaw)*math.sin(pitch), math.cos(pitch), -math.cos(yaw)*math.sin(pitch)))


def combat_pan(camera, spots):
    _, right, _ = camera_axes(camera)
    x, _, z = camera["focus"]
    cx, cy = (sum(v)/len(v) for v in zip(*spots))
    lateral = max(-1.45, min(1.45, (cx-x)*right[0] + (-cy-z)*right[2]))
    return lateral*right[0] - 1.15*right[2], lateral*right[2] + 1.15*right[0]


def framed(camera, spots, heights):
    back, right, up = camera_axes(camera)

    def project(foot, h):
        rel = [a-b for a,b in zip((foot[0], h, -foot[1]), camera["focus"])]
        depth = camera["distance"] - sum(a*b for a,b in zip(rel,back))
        div = depth * math.tan(math.radians(12))  # 24-degree vertical FOV.
        return (480 + 270*sum(a*b for a,b in zip(rel,right))/div,
                270 + 270*sum(a*b for a,b in zip(rel,up))/div)

    feet = [project(p, h) for p, h in zip(spots, heights)]
    for (x, y), p, h in zip(feet, spots, heights):
        # Bottom hand/status panel ends at y=139. Leave margins for body width and intent UI.
        if not (72 < x < 888 and 151 < y < 390 and project(p, h+2.24)[1] < 463):
            return False
    return all(abs(a[0]-b[0]) > 25 for a,b in itertools.combinations(feet, 2))


def formation_ok(spots, heights, turn, scene=None):
    poses = []
    base = exploration_camera(spots[0], heights[0], turn)
    base["focus"] = (spots[0][0], heights[0]+.45, -spots[0][1])
    for blend in (0, .5, 1):
        x, y, z = base["focus"]
        dx, dz = combat_pan(base, spots)
        camera = dict(base, focus=(x+blend*dx, y, z+blend*dz))
        if not framed(camera, spots, heights):
            return False
        poses.append(camera)
    return scene is None or all(scene.visible(c, spots, heights) for c in poses)


class Survey:
    def __init__(self, root):
        self.nodes = json.loads((root / "chapter.json").read_text(encoding="utf8"))["nodes"]
        self.district = {n["id"]: i for i, n in enumerate(self.nodes, 1)}
        self.nodes.sort(key=lambda n: n["number"])
        base = root / "nodes/town"
        walk = (base / "walk.bin").read_bytes()
        self.walk = memoryview(walk)[20:]
        self.regions = (base / "region.bin").read_bytes()
        self.height = (base / "height.bin").read_bytes()
        self.w, self.h, self.x, self.y, self.step = struct.unpack_from("<iifff", walk)
        self.hw, self.hh, self.hx, self.hy, self.hs = struct.unpack_from("<iifff", self.height)
        assert len(self.walk) == len(self.regions) == self.w * self.h

    def index(self, p):
        x, y = (math.floor((v - lo) / self.step + .5) for v, lo in zip(p, (self.x, self.y)))
        return y * self.w + x if 0 <= x < self.w and 0 <= y < self.h else -1

    def legal(self, p, district):
        i = self.index(p)
        return i >= 0 and self.walk[i] and self.regions[i] == district

    def ground(self, p):
        x, y = (math.floor((v - lo) / self.hs + .5) for v, lo in zip(p, (self.hx, self.hy)))
        x, y = min(max(x, 0), self.hw - 1), min(max(y, 0), self.hh - 1)
        return struct.unpack_from("<f", self.height, 20 + 4 * (y * self.hw + x))[0]

    def safe(self, p, district):
        h = self.ground(p)
        return self.legal(p, district) and all(
            self.legal(q, district) and abs(self.ground(q) - h) < .16
            for dx, dy in ((.35, 0), (-.35, 0), (0, .35), (0, -.35))
            for q in ((p[0] + dx, p[1] + dy),)
        )

    def clear(self, a, b, district):
        count = max(1, math.ceil(math.dist(a, b) / .07))
        h = self.ground(a)
        for i in range(1, count + 1):
            p = tuple(v + (w - v) * i / count for v, w in zip(a, b))
            if not self.legal(p, district):
                return False
            new = self.ground(p)
            if abs(new - h) > .185:
                return False
            h = new
        return True

    def stage(self, node, sightlines):
        district, hub = self.district[node["id"]], node["hub"]
        # Prefer the hub and broad front-facing pockets, but rotate to fit narrower streets.
        candidates = sorted(itertools.product(range(-21, 22), repeat=2), key=lambda p: sum(v*v for v in p))
        best = None
        for dx, dy in candidates:
            penalty = math.hypot(dx, dy) * .22
            if best and penalty > best[0]:
                break
            origin = (hub[0] + dx * .58, hub[1] + dy * .58)
            for yaw, scale, narrow in itertools.product(
                    (0, 25, -25, 50, -50, 65, -65, 75, -75, 85, -85, 95, -95,
                     105, -105, 120, -120, 135, -135, 150, -150, 180), (1, .87, .75, .65), (False, True)):
                    cosine, sine = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
                    def at(x, y):
                        return tuple(round(v, 3) for v in
                                     (origin[0] + scale * (x*cosine - y*sine),
                                      origin[1] + scale * (x*sine + y*cosine)))

                    layout = ((-2.45, 0), (.18, -.12), (3.05, .08), (1.61,.22)) if narrow else (
                              (-2.35, -.06), (.68, -.42), (2.51, .20), (1.43, 1.63))
                    spots = [at(x,y) for x,y in layout]
                    if min(math.dist(spots[0], p) for p in spots[1:]) < 1.85 or min(
                            math.dist(a,b) for a,b in itertools.combinations(spots[1:], 2)) < 1.12:
                        continue
                    if not all(self.safe(p, district) for p in spots):
                        continue
                    landmark = next((p for x,y in ((2.89,2.65), (3.85,.35), (.44,2.55),
                                     (3.85,-.3), (3.16,-1.32), (1.1,-2.0))
                                     for p in (at(x,y),) if self.safe(p,district)
                                     and self.clear(spots[0], p, district)), None)
                    if landmark is None:
                        continue
                    spots.append(landmark)
                    heights = list(map(self.ground, spots))
                    if max(heights) - min(heights) > .72 or not all(
                            self.clear(spots[0], p, district) for p in spots[1:]):
                        continue
                    # Ground clearance on the viewing side discourages a camera behind a wall.
                    approach = sum(not self.legal(at(x, y), district)
                                   for x in (-2, 0, 2) for y in (-2., -3., -4.))
                    score = penalty + approach * .37 + abs(yaw) / 165 + (1-scale)*4 + narrow*1.5
                    if best is not None and score >= best[0]:
                        continue
                    for turn in (0, -12, 12, -24, 24, -36, 36, -48, 48, -60, 60):
                        merit = score + abs(turn)*.037
                        if best is not None and merit >= best[0]:
                            continue
                        if formation_ok(spots[:4], heights[:4], turn, sightlines):
                            best = (merit, spots, turn)
                            break
        if best is None:
            raise ValueError(f"No staging area in {node['id']}")
        _, spots, turn = best
        return dict(hero_spot=spots[0], landmark_spot=spots[4], enemy_spots=spots[1:4],
                    view_turn=turn)


class Sightlines:
    """Opaque world triangles used to reject camera angles behind walls or roofs."""
    def __init__(self, root):
        import numpy as np

        self.np = np
        stage = root / "nodes/town"
        mesh = (stage / "stage.mesh").read_bytes()
        batches = json.loads((stage / "stage.json").read_text(encoding="utf8"))["batches"]
        masked = ("wheat", "fir_", "banner", "shrub", "grass", "fire", "lamp", "bough",
                  "penno", "foam", "sedge", "glass", "ridge", "guard_front", "treeline",
                  "valley", "saint_face", "standard", "ivy", "coals", "sail_linen", "wick")
        triangles = []
        for b in batches:
            if b.get("roof") or b.get("cutaway") or any(k in b["material"] for k in masked):
                continue
            vertices = np.frombuffer(mesh, "<f4", b["vertices"]*8, b["offset"]).reshape(-1, 8)[:, :3]
            indices = np.frombuffer(mesh, "<u2", b["indices"],
                                    b["offset"]+32*b["vertices"]).reshape(-1, 3)
            triangles.append(vertices[indices])
        self.tri = np.concatenate(triangles)
        self.lo = self.tri.min(axis=1)
        self.hi = self.tri.max(axis=1)

    def focus_district(self, hub):
        centre = self.np.array([hub[0], -hub[1]])
        select = self.np.all((self.lo[:, (0,2)] <= centre+65) &
                             (self.hi[:, (0,2)] >= centre-65), axis=1)
        self.local, self.low, self.high = self.tri[select], self.lo[select], self.hi[select]

    def visible(self, camera, spots, heights):
        np = self.np
        back, right, _ = camera_axes(camera)
        back, right = np.array(back), np.array(right)
        eye = np.array(camera["focus"]) + camera["distance"] * back
        for foot, ground in zip(spots, heights):
            # Test the column and both sides of the lower body and torso.
            for x, y in ((0, .26), (0, .74), (0, 1.24), (0, 1.58),
                         (-.40, .32), (.40, .32), (-.40, .74), (.40, .74),
                         (-.40, 1.24), (.40, 1.24)):
                target = np.array([foot[0], ground+y, -foot[1]]) + x * right
                delta = target-eye
                select = np.all((self.low <= np.maximum(target,eye)) &
                                (self.high >= np.minimum(target,eye)),axis=1)
                tri = self.local[select]
                a,b = tri[:,1]-tri[:,0], tri[:,2]-tri[:,0]
                h = np.cross(delta,b)
                det = np.sum(a*h,axis=1)
                det[np.abs(det)<1e-7] = np.nan
                s = eye-tri[:,0]
                u = np.sum(s*h,axis=1)/det
                q = np.cross(s,a)
                v = np.sum(delta*q,axis=1)/det
                t = np.sum(b*q,axis=1)/det
                if np.any((u>=0) & (v>=0) & (u+v<=1) & (t>.005) & (t<.98)):
                    return False
        return True


def polygon(pin, others):
    # Clip the entire map by each bisector. Adjacent cells reuse the same Voronoi edge.
    poly = [(0, 0), (1536, 0), (1536, 1024), (0, 1024)]
    for other in others:
        if pin == other:
            continue
        x, y = (b-a for a, b in zip(pin, other))
        limit = sum((a+b)*(b-a)*.5 for a, b in zip(pin, other))
        def side(p):
            return p[0]*x + p[1]*y - limit
        clipped = []
        for a, b in zip(poly, poly[1:] + poly[:1]):
            sa, sb = side(a), side(b)
            if sa <= 0:
                clipped.append(a)
            if (sa < 0 < sb) or (sb < 0 < sa):
                t = sa / (sa-sb)
                clipped.append(tuple(v + (w-v)*t for v, w in zip(a, b)))
        poly = clipped
    return [tuple(round(v, 3) for v in p) for p in poly]


def check(survey, scene, node):
    st = node["battle_staging"]
    hero, *enemies, landmark = [st["hero_spot"], *st["enemy_spots"], st["landmark_spot"]]
    district = survey.district[node["id"]]
    assert len(enemies) == 3 and all(survey.safe(p, district) for p in [hero, *enemies, landmark]), node["id"]
    assert all(1.85 <= math.dist(hero, e) <= 5.6 for e in enemies), node["id"]
    assert all(math.dist(a, b) >= 1.12 for a, b in itertools.combinations(enemies, 2)), node["id"]
    assert all(survey.clear(hero, p, district) for p in [*enemies, landmark]), node["id"]
    assert formation_ok([hero, *enemies], [survey.ground(p) for p in [hero, *enemies]],
                        st["view_turn"]), node["id"]
    poly = node["region_polygon"]
    assert len(poly) >= 3
    for a, b in zip(poly, poly[1:] + poly[:1]):
        assert (b[0]-a[0])*(scene["pin"][1]-a[1]) - (b[1]-a[1])*(scene["pin"][0]-a[0]) >= 0
    return sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(poly, poly[1:] + poly[:1]))*.5


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("assets", type=Path, help="Path to the acceptance package's Assets directory")
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--visibility", action="store_true", help="Ray test against opaque meshes (NumPy)")
    args = parser.parse_args()
    path = ROOT / "assets/maps/chapter1_town.json"
    data = json.loads(path.read_text(encoding="utf8"))
    survey = Survey(args.assets)
    rays = Sightlines(args.assets) if args.write or args.visibility else None
    assert len(survey.nodes) == len(data["nodes"]) == 25
    area = 0
    for scene, node in zip(survey.nodes, data["nodes"]):
        assert scene["id"] == node["id"]
        if rays:
            rays.focus_district(scene["hub"])
        st = node["battle_staging"]
        spots = [st["hero_spot"], *st["enemy_spots"]]
        heights = list(map(survey.ground, spots))
        if args.write:
            turns = (0, -12, 12, -24, 24)
            turn = next((t for t in turns if formation_ok(spots, heights, t, rays)), None)
            if turn is None:
                print("Resurveying", node["id"], flush=True)
                node["battle_staging"] = survey.stage(scene, rays)
            else:
                st["view_turn"] = turn
            node["battle_staging"].pop("battle_camera", None)
            node["region_polygon"] = polygon(scene["pin"], [n["pin"] for n in survey.nodes])
        elif rays:
            assert formation_ok(spots, heights, st["view_turn"], rays), node["id"]
        area += check(survey, scene, node)
    assert abs(area - 1536*1024) < 2, area
    if args.write:
        data["blocked_count"] = 0
        data["blockade_zones"] = [
            dict(id=key, family=re.match(r"[A-Z]\d+", key)[0], nodes=members.split(),
                 reason=reason, badge=badge, kind=kind)
            for key, members, reason, badge, kind in ZONES
        ]
        content = json.dumps(data, ensure_ascii=False, indent=2)
        content = re.sub(r"\[\s*([^\[\]{}]+?)\s*\]",
                         lambda m: "["+" ".join(m[1].split())+"]", content)
        path.write_text(content + "\n", encoding="utf8")
    print("PASS 25 districts: walk clearance, height, formation, camera and polygon coverage")
    if rays:
        print("PASS 25 exploration camera sightlines against opaque town meshes and hand-safe framing")


if __name__ == "__main__":
    main()
