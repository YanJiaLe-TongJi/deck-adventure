"""Bind chapter encounters to the authored centre lines and the actual Blender walking surfaces."""

import json
from itertools import pairwise
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[2]
LANDMARKS = [
    ('start', '镇外三岔口', 'START', 'entrance'),
    ('barn', '战火牧场与谷仓', 'COMBAT', 'ash_raider'),
    ('wood', '渡船东岸', 'COMBAT', 'field_patrol'),
    ('dock', '河畔木码头', 'EVENT', 'lost_crate'),
    ('watergate', '西岸旧水门', 'COMBAT', 'bog_spider'),
    ('toll', '征粮哨卡与干草车', 'EVENT', 'hidden_miller'),
    ('bridge', '集市石桥西桥头', 'COMBAT', 'bridge_raiders'),
    ('south', '双塔南门', 'ELITE', 'gate_guard'),
    ('chapel', '残破石质小教堂', 'EVENT', 'dusty_shrine'),
    ('orchard', '果园坡道', 'COMBAT', 'orchard_spider'),
    ('eastgate', '果园石拱侧门', 'EVENT', 'untended_orchard'),
    ('post', '哨庭岗楼', 'COMBAT', 'east_patrol'),
    ('wheel', '河湾水车磨坊', 'EVENT', 'refuge'),
    ('homes', '西岸阶梯民居', 'COMBAT', 'poison_throwers'),
    ('mill', '断翼大风车', 'ELITE', 'shield_wardens'),
    ('market', '劫余集市', 'EVENT', 'salvage_market'),
    ('forge', '塌顶铁匠铺', 'EVENT', 'warm_anvil'),
    ('sTop', '广场大石阶', 'COMBAT', 'vanguard'),
    ('store', '东城仓街', 'COMBAT', 'town_raiders'),
    ('armory', '上城军械库', 'COMBAT', 'ash_ambush'),
    ('boss', '裂泉广场', 'BOSS', 'barlok'),
]
# Intermediate names join real pieces of street, bridge or staircase into one move.
ROUTES = [
    'start barn',
    'start toll',
    'start chapel',
    'barn wood',
    'wood dock',
    'dock watergate',
    'dock mill',
    'mill watergate',
    'watergate wheel',
    'wheel bridge',
    'wheel homes',
    'watergate wLo wMid homes',
    'homes wUp0 wUp1 wSq0 wSq1 bell boss',
    'toll south',
    'south market',
    'market forge',
    'forge stoneE bridge',
    'bridge steps sTop',
    'sTop boss',
    'market post',
    'forge post',
    'market store',
    'store post',
    'store eastgate',
    'orchard eastgate',
    'chapel orchard',
    'post gFoot gTop armory',
    'store armory',
    'armory highE highW siege boss',
]
# Place each removable obstruction on a unique physical stretch of its matching edge.
BLOCKS = {
    ('wood', 'dock'): ('willow_bridge_timber', '下游木桥', 0.44),
    ('forge', 'bridge'): ('stone_bridge_cart', '集市石桥', 0.52),
    ('bridge', 'sTop'): ('plaza_stair_barricade', '广场仪式阶', 0.62),
    ('watergate', 'homes'): ('river_wicket_rubble', '西岸下巷', 0.50),
    ('orchard', 'eastgate'): ('orchard_arch_gate', '东侧门道', 0.54),
}


def thin(points, tolerance=0.061):
    if len(points) <= 2:
        return list(points)
    diff = points[-1] - points[0]
    fractions = np.clip((points[1:-1] - points[0]) @ diff / max(diff @ diff, 1e-9), 0, 1)
    error = np.linalg.norm(points[1:-1] - points[0] - fractions[:, None] * diff, axis=1)
    index = int(np.argmax(error)) + 1
    if error[index - 1] <= tolerance:
        return [points[0], points[-1]]
    return thin(points[: index + 1], tolerance)[:-1] + thin(points[index:], tolerance)


def battle_framing(scene, deps, named, nodes, floor):
    # These are the feet of the solo hero, a single foe, and both slots of a two-foe
    # formation in World3D::Arrange, in the game's 640 x 360 design coordinates.
    feet = [(194, 162), (431, 200), (363, 200), (465, 229)]
    probes = [(x + dx, y + dy) for x, y in feet for dx, dy in [(0, 0), (-5, 0), (5, 0), (0, -4)]]
    roads = np.vstack(list(named.values()))[:, :2]
    field = np.tan(np.deg2rad(19))
    allowed = {
        '河谷岩体 · 共边地表',
        '下游木桥',
        '集市石桥',
        '上城三券高桥',
        '广场仪式阶',
        '军台石阶',
        '西街一级石阶',
        '西街二级石阶',
        '钟楼侧阶',
    }
    prefixes = ('裂泉广场', '门洞 ·', '车辙', '耕地 ·', '外围田野 ·')
    gate = bpy.data.objects['双塔南正门']
    corners = np.array([gate.matrix_world @ Vector(pt) for pt in gate.bound_box])
    arch = (corners.min(axis=0) + corners.max(axis=0)) * 0.5

    def game(v):
        return [round(float(n), 3) for n in (v[0], v[2], -v[1])]

    for node in nodes:
        x, _, minus_y = node['position']
        anchor = np.array([x, -minus_y])
        # Stage the gate guard on the carriage approach, with both towers behind him.
        gate_guard = node['id'] == 'south'
        preferred = anchor + ([-1.2, -3.5] if gate_guard else np.zeros(2))
        places = [preferred]
        if gate_guard:
            places.extend(
                preferred + [dx, dy] for dx in (-7, -4, -2, 0, 2, 4, 7) for dy in (-5, -2, 0, 2, 4)
            )
        for q in roads[np.argsort(np.linalg.norm(roads - preferred, axis=1))]:
            if np.linalg.norm(q - preferred) > 11:
                break
            if all(np.linalg.norm(q - v) > 1.55 for v in places):
                places.append(q)
        best = None
        for q in places:
            ground = floor(q, optional=True)
            if ground is None:
                continue
            focus = np.array([*q, ground[1] - 0.085])
            for yaw in (0, -22, 22, -44, 44, -67, 67, -90, 90):
                a = np.deg2rad(yaw)
                back = np.array([np.sin(a) * 0.65, -np.cos(a) * 0.65, 0.76])
                back /= np.linalg.norm(back)
                right = np.array([np.cos(a), np.sin(a), 0])
                up = np.cross(back, right)
                for distance in (36.0, 30.0, 25.0) if gate_guard else (30.0, 25.0):
                    cost = (
                        np.linalg.norm(q - preferred) * 0.24
                        + abs(yaw) * 0.013
                        + (30 - distance) * 0.065
                    )
                    eye = focus + back * distance
                    if gate_guard:
                        delta = arch - eye
                        depth = -np.dot(delta, back) * field
                        sx = 0.5 + 0.5 * np.dot(delta, right) / (depth * 16 / 9)
                        sy = 0.5 + 0.5 * np.dot(delta, up) / depth
                        cost += 4 * abs(sy - 0.77) + 60 * max(0, sy - 0.87) + 6 * abs(sx - 0.52)
                    if best and cost >= best[0]:
                        continue
                    heights = []
                    for px, py in probes:
                        d = (
                            -back
                            + right * ((px - 320) / 180 * field)
                            + up * ((py - 180) / 180 * field)
                        )
                        hit, pt, normal, _, obj, _ = scene.ray_cast(
                            deps, Vector(eye), Vector(d).normalized(), distance=100
                        )
                        if (
                            not hit
                            or (obj.name not in allowed and not obj.name.startswith(prefixes))
                            or normal.z < 0.76
                        ):
                            cost += 9
                        else:
                            heights.append(pt.z)
                        if best and cost >= best[0]:
                            break
                    if best and cost >= best[0]:
                        continue
                    if heights:
                        cost += (max(heights) - min(heights)) * 0.45
                    if best is None or cost < best[0]:
                        best = cost, eye, focus
        _, eye, focus = best
        node['battle_camera'] = {'eye': game(eye), 'focus': game(focus)}


def main():
    scene = bpy.context.scene
    guides_collection = next(c for c in scene.collection.children if c.name.startswith('04'))
    guides_collection.hide_viewport = False
    bpy.context.view_layer.update()
    curve_objects = [o for o in scene.objects if o.type == 'CURVE' and o.name.endswith(' · 中线')]
    guides = {
        o.name: np.array(o.matrix_world.translation) for o in scene.objects if o.type == 'EMPTY'
    }
    # The named landings which are not gameplay encounters are encoded by shared curve endpoints.
    internal = {
        'stoneE': (-10.8, 2.8),
        'sTop': (-29.2, 11.55),
        'gFoot': (28.3, 9.4),
        'gTop': (29.1, 18.6),
        'highE': (10.1, 19.75),
        'highW': (-9.9, 20),
        'wLo': (-53.3, -11.4),
        'wMid': (-52, -6.8),
        'wUp0': (-47.8, 0),
        'wUp1': (-48.3, 4.2),
        'wSq0': (-52.5, 7),
        'wSq1': (-51.4, 13),
    }
    controls = {**{k: v[:2] for k, v in guides.items()}, **internal}

    def endpoint(point):
        return next((k for k, v in controls.items() if np.linalg.norm(point - v) < 0.025), None)

    scene_paths = {}
    named = {}
    for obj in curve_objects:
        p = np.array(
            [list(obj.matrix_world @ Vector(n.co[:3])) for n in obj.data.splines[0].points]
        )
        name = obj.name.removesuffix(' · 中线')
        named[name] = p
        a, b = endpoint(p[0, :2]), endpoint(p[-1, :2])
        if a and b:
            scene_paths[a, b] = p
            scene_paths[b, a] = p[::-1]

    surface_names = {
        '河谷岩体 · 共边地表',
        '集市石桥',
        '下游木桥',
        '上城三券高桥',
        '广场仪式阶',
        '军台石阶',
        '西街一级石阶',
        '西街二级石阶',
        '钟楼侧阶',
    }
    deps = bpy.context.evaluated_depsgraph_get()
    bvhs = [BVHTree.FromObject(bpy.data.objects[k], deps) for k in surface_names]

    def sample(xy, optional=False):
        x, y = xy
        hits = [tree.ray_cast(Vector((x, y, 80)), Vector((0, 0, -1)))[0] for tree in bvhs]
        z = max((v.z for v in hits if v is not None), default=None)
        if z is None:
            if optional:
                return None
            raise ValueError(f'No walking surface at {xy}')
        return np.array([x, z + 0.085, -y])

    def measure(points):
        return np.r_[0, np.cumsum(np.linalg.norm(np.diff(points[:, :2], axis=0), axis=1))]

    def interp(points, distances, at):
        return np.column_stack([np.interp(at, distances, points[:, axis]) for axis in range(3)])

    # Stage the south-gate encounter at the front of the arch so the token is visible.
    approach = scene_paths['toll', 'south']
    s = measure(approach)
    split = s[-1] - 4.1
    gate = interp(approach, s, [split])[0]
    inside = np.vstack([gate, approach[s > split], scene_paths['south', 'market'][1:]])
    scene_paths['toll', 'south'] = np.vstack([approach[s < split], gate])
    scene_paths['south', 'market'] = inside
    controls['south'] = gate[:2]
    fmt = lambda p: [round(float(n), 3) for n in p]

    nodes = [
        {
            'id': key,
            'name': name,
            'kind': kind,
            'content': content,
            'position': fmt(sample(controls[key])),
            'offset': [0, 0, 0],
        }
        for key, name, kind, content in LANDMARKS
    ]
    battle_framing(scene, deps, named, nodes, sample)
    edges = []
    for route in ROUTES:
        stops = route.split()
        a, b = stops[0], stops[-1]
        segments = [scene_paths[left, right] for left, right in pairwise(stops)]
        path = np.vstack([segments[0], *[p[1:] for p in segments[1:]]])
        s = measure(path)
        coords = interp(path, s, np.linspace(0, s[-1], max(3, int(s[-1] / 0.25) + 1)))
        samples = np.array([sample(q[:2]) for q in coords])
        edge = dict(
            **{'from': a, 'to': b},
            breakable=(a, b) in BLOCKS,
            bends=[fmt(q) for q in thin(samples)[1:-1]],
        )
        if edge['breakable']:
            prop, road, t = BLOCKS[a, b]
            pts = named[road]
            d = measure(pts)
            edge.update(
                roadblock_prop_id=prop,
                roadblock_position=fmt(sample(interp(pts, d, [d[-1] * t])[0, :2])),
            )
        edges.append(edge)

    legacy = json.loads((ROOT / 'assets/maps/chapter1_legacy.json').read_text('utf-8'))
    doc = {
        'id': 'river_town_streets',
        'name': '雪山脚下的沦陷河谷镇',
        'scenery': '3d/valley/street-town/town.mesh',
        'baked_scenery': '3d/valley/street-town/landscape/ground.mesh',
        'boss_visual': legacy['boss_visual'],
        'initial_ap': legacy['initial_ap'],
        'blocked_count': legacy['blocked_count'],
        'overtime': legacy['overtime'],
        'nodes': nodes,
        'edges': edges,
    }
    # Keep individual high-density curves reasonably compact in the embedded MSVC string literals.
    text = json.dumps(doc, ensure_ascii=False, indent=2)
    import re

    text = re.sub(r'\[\s+(-?[\d.]+),\s+(-?[\d.]+),\s+(-?[\d.]+)\s+\]', r'[\1, \2, \3]', text)
    (ROOT / 'assets/maps/chapter1_map.json').write_text(text + '\n', 'utf-8')
    print('Surveyed', len(nodes), 'encounters and', len(edges), 'roads')


if __name__ == '__main__':
    main()
