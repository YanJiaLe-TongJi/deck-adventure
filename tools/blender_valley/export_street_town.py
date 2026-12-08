"""Export the approved street-town .blend to the game's VLY2 meshes. Run in Blender background mode."""

import math
import struct
from collections import defaultdict
from pathlib import Path

import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
DEST = ROOT / 'assets/3d/valley/street-town'
LAND = DEST / 'landscape'
ATLAS = 'Game bake'
WORLD_UP = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], dtype=float)
PACKED = np.dtype([('position', '<i2', 3), ('normal', 'i1', 3), ('uv', '<i4', 2)])


def read(items, prop, size, dtype=float):
    data = np.empty((len(items), size), np.float32 if dtype is float else np.int32)
    items.foreach_get(prop, data.ravel())
    return data


class Batches:
    def __init__(self):
        self.rows = defaultdict(list)

    def add(self, material, position, normal, uv):
        if not len(position):
            return
        texture = np.array(uv).reshape(-1, 2).copy()
        texture[:, 1] = 1 - texture[:, 1]
        rows = np.empty(len(texture), dtype=PACKED)
        rows['position'] = np.rint(position.reshape(-1, 3) * 128)
        rows['normal'] = np.rint(normal.reshape(-1, 3) * 124)
        rows['uv'] = np.rint(texture * 65536)
        self.rows[material].append(rows)

    def write(self, path):
        chunks = []
        for slot, items in sorted(self.rows.items()):
            rows = np.concatenate(items)
            for start in range(0, len(rows), 65535):
                unique, indices = np.unique(rows[start : start + 65535], return_inverse=True)
                chunks.append(
                    struct.pack('<III', slot, len(unique), indices.size)
                    + unique.tobytes()
                    + indices.astype('<u2').tobytes()
                )
        assert chunks and len(chunks) <= 512
        path.write_bytes(b'VLY2' + struct.pack('<I', len(chunks)) + b''.join(chunks))
        print(
            path.name,
            len(chunks),
            'batches,',
            sum(sum(map(len, v)) for v in self.rows.values()) // 3,
            'triangles',
            flush=True,
        )


def export_object(batch, obj, get_slot, uv_name=None):
    me = obj.data
    me.calc_loop_triangles()
    tri = read(me.loop_triangles, 'loops', 3, int)
    vi = read(me.loops, 'vertex_index', 1, int).ravel()
    transform = WORLD_UP @ np.array(obj.matrix_world)[:3, :]
    xyz = read(me.vertices, 'co', 3) @ transform[:, :3].T + transform[:, 3]
    assert np.max(abs(xyz)) < 255, obj.name
    norms = read(me.corner_normals, 'vector', 3) @ np.linalg.inv(transform[:, :3])
    norms /= np.maximum(np.linalg.norm(norms, axis=1, keepdims=True), 1e-8)
    uv = me.uv_layers.get(uv_name) if uv_name else me.uv_layers.active
    st = read(uv.uv, 'vector', 2) if uv else np.zeros((len(me.loops), 2))
    materials = read(me.loop_triangles, 'material_index', 1, int).ravel()
    for index in np.unique(materials):
        slot, constant_uv = get_slot(obj, int(index))
        loops = tri[materials == index].reshape(-1)
        coords = st[loops] if constant_uv is None else np.tile(constant_uv, (len(loops), 1))
        batch.add(slot, xyz[vi[loops]], norms[loops], coords)


def activate(objects):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def relief_uvs(obj):
    # The land surface, the four cutaway rings and the bottom cap share vertices.
    # Reserve a separate UV strip for each ring so vertical cliff faces keep their colour.
    me = obj.data
    v = read(me.vertices, 'co', 3)
    loop_vertices = read(me.loops, 'vertex_index', 1, int).ravel().reshape(-1, 3)
    points = v[loop_vertices]
    bottom = np.isclose(points[:, :, 2], v[:, 2].min(), atol=0.002).all(axis=1)
    ring = int(bottom.sum())
    count = len(points) - 9 * ring
    assert count > 0 and ring >= 3 and bottom[-ring:].all()
    uv = np.zeros((len(points), 3, 2))
    xy = points[:count, :, :2]
    unit = (xy - xy.min(axis=(0, 1))) / np.ptp(xy, axis=(0, 1))
    uv[:count] = unit * [0.986, 0.866] + [0.007, 0.125]
    s = np.linspace(0.006, 0.994, ring + 1)
    for level in range(4):
        off = count + 2 * ring * level
        top, lower = 0.109 - level * 0.021, 0.109 - (level + 1) * 0.021
        for offset, xs, ys in [
            (0, (s[:-1], s[:-1], s[1:]), (top, lower, top)),
            (ring, (s[:-1], s[1:], s[1:]), (lower, lower, top)),
        ]:
            uv[off + offset : off + offset + ring, :, 0] = np.column_stack(xs)
            uv[off + offset : off + offset + ring, :, 1] = ys
    # The underside is flat. Preserve its triangle fan with a small planar projection.
    base = points[-ring:, :, :2]
    uv[-ring:] = (base - base.min(axis=(0, 1))) / np.ptp(base, axis=(0, 1)) * [0.45, 0.014] + [
        0.27,
        0.002,
    ]
    uv_layer = me.uv_layers.new(name=ATLAS)
    uv_layer.uv.foreach_set('vector', np.ascontiguousarray(uv, dtype='f').ravel())


def bake(objects, size, slot):
    activate(objects)
    if len(objects) == 1:
        relief_uvs(objects[0])
    else:
        # Multi-object edit mode packs every receiver into one nonoverlapping sheet.
        for obj in objects:
            obj.data.uv_layers.new(name=ATLAS)
            obj.data.uv_layers.active = obj.data.uv_layers[ATLAS]
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(68), island_margin=0.0018)
        bpy.ops.object.mode_set(mode='OBJECT')
    img = bpy.data.images.new('Game atlas ' + str(slot), width=size, height=size, alpha=False)
    mats = {mat for obj in objects for mat in obj.data.materials if mat}
    targets = []
    for mat in mats:
        nt = mat.node_tree
        for node in list(nt.nodes):
            if node.type == 'TEX_COORD' and node.outputs['UV'].is_linked:
                source = nt.nodes.new('ShaderNodeUVMap')
                source.uv_map = '米制铺装'
                for link in list(node.outputs['UV'].links):
                    nt.links.new(source.outputs['UV'], link.to_socket)
        target = nt.nodes.new('ShaderNodeTexImage')
        target.image = img
        nt.nodes.active = target
        targets.append((nt, target))
    bpy.ops.object.bake(
        type='COMBINED',
        uv_layer=ATLAS,
        margin=6,
        margin_type='EXTEND',
        pass_filter={'DIRECT', 'INDIRECT', 'DIFFUSE', 'GLOSSY', 'EMIT'},
    )
    img.save_render(str(LAND / f'material-{slot}.png'), scene=bpy.context.scene)
    for nt, target in targets:
        nt.nodes.remove(target)
    print('Baked', slot, size, len(objects), flush=True)


def main():
    DEST.mkdir(parents=True, exist_ok=True)
    LAND.mkdir(exist_ok=True)
    scene = bpy.context.scene
    groups = list(scene.collection.children)
    terrain = bpy.data.objects['河谷岩体 · 共边地表']
    receivers = [o for c in groups[:3] for o in c.objects if o.type == 'MESH' and o != terrain]
    town = next(c for c in groups if c.name.startswith('06'))
    buildings = [o for o in town.all_objects if o.type == 'MESH']
    assert len(buildings) > 150 and len(receivers) > 20
    bpy.context.view_layer.update()
    layer = Batches()
    swatches = {}

    def material_slot(ob, index):
        mat = ob.data.materials[index]
        if 'Tripo 编号' in ob:
            return int(ob['Tripo 编号']), None
        if mat not in swatches:
            swatches[mat] = len(swatches)
        return 0, ((swatches[mat] + 0.5) / 16, 0.5)

    for obj in buildings:
        export_object(layer, obj, material_slot)
    layer.write(DEST / 'town.mesh')
    palette = bpy.data.images.new('Game details', width=16, height=16, alpha=False)
    rgb = np.ones((16, 16, 4), 'f')
    for mat, index in swatches.items():
        assert index < 16
        rgb[:, index, :3] = mat.diffuse_color[:3]
    palette.pixels.foreach_set(rgb.ravel())
    palette.filepath_raw = str(DEST / 'material-0.png')
    palette.file_format = 'PNG'
    palette.save()
    for key in sorted({o['Tripo 编号'] for o in buildings if 'Tripo 编号' in o}):
        img = next(im for im in bpy.data.images if im.name.startswith(f'Tripo_{key:02d}_'))
        size = min(
            max(img.size),
            2048
            if key in (1, 2, 3, 4, 6, 7, 14, 16, 18, 20, 24, 25)
            else 512
            if key in (22, 32, 37, 38, 39, 40, 41, 42, 43, 44, 46, 48, 49, 50)
            else 1024,
        )
        size = 2 ** int(math.log2(size))
        dest = DEST / f'material-{key}.jpg'
        if tuple(img.size) == (size, size) and bytes(img.packed_file.data[:2]) == b'\xff\xd8':
            dest.write_bytes(img.packed_file.data)
        else:
            img.scale(size, size)
            img.filepath_raw = str(dest)
            img.file_format = 'JPEG'
            img.save()
    # Keep the studio plane out of the model. It can still bounce light into the bake.
    scene.render.engine = 'CYCLES'
    prefs = bpy.context.preferences.addons['cycles'].preferences
    for backend in ('OPTIX', 'CUDA'):
        try:
            prefs.compute_device_type = backend
            prefs.get_devices()
            if any(d.type == backend for d in prefs.devices):
                for dev in prefs.devices:
                    dev.use = dev.type == backend
                scene.cycles.device = 'GPU'
                break
        except (RuntimeError, TypeError):
            pass
    scene.cycles.samples = 12
    scene.cycles.max_bounces = 4
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGB'
    bake([terrain], 4096, 0)
    bake(receivers, 2048, 1)
    landscape = Batches()
    for obj in [terrain, *receivers]:
        export_object(landscape, obj, lambda surface, _: (int(surface != terrain), None), ATLAS)
    landscape.write(LAND / 'ground.mesh')


if __name__ == '__main__':
    main()
