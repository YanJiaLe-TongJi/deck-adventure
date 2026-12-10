"""Seat loose landscape geometry on the final, excavated height field in world metres."""
from collections import Counter, defaultdict
import math

import bpy
import numpy as np

from ch2_stream_mesh import Packet, assemble, world_points, to_local
from ch2_uv import values, paint_uvs


def in_cavern(xy):
    return bool(np.all(xy.max(0) >= (30, 26)) and np.all(xy.min(0) <= (58, 54)))


def connected_faces(corners, starts, sizes, point_count):
    """Connected components including faces meeting at a single welded corner."""
    labels = np.arange(point_count, dtype=np.int32)
    while True:
        before = labels
        face_min = np.minimum.reduceat(labels[corners], starts)
        labels = labels.copy()
        np.minimum.at(labels, corners, np.repeat(face_min, sizes))
        labels = labels[labels]
        if np.array_equal(labels, before):
            return labels[corners[starts]]


def islands(packet):
    key = connected_faces(packet.loops, packet.starts, packet.sizes, len(packet.co))
    order = np.argsort(key, kind='stable')
    return np.split(order, np.flatnonzero(np.diff(key[order])) + 1)


def ids_for(packet, faces):
    return np.unique(np.concatenate([packet.loops[s:s+n] for s, n in
                                     zip(packet.starts[faces], packet.sizes[faces])]))


def soil_heights(tree, xy):
    heights = []
    for x, y in xy:
        hit = tree.ray_cast((x, y, 150), (0, 0, -1), 500)[0]
        heights.append(hit.z if hit is not None else np.nan)
    return np.asarray(heights)


def walk_surface(scene):
    from ch2_coplanar import triangles
    from bake_ch2_nav import tree
    parts = [triangles(o.data, o.matrix_world) for o in scene.objects if o.get('role') in
             ('road', 'junction', 'winter_access', 'winter_steps', 'ford_treads', 'zip_station')]
    q = np.concatenate(parts)
    normal = np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])
    return tree(q[normal[:, 2] > .1*np.linalg.norm(normal, axis=1)])


def plant_bed(ground, deck, root):
    soil = soil_heights(ground, [root[:2]])[0]
    if np.isfinite(soil) and abs(soil-root[2]) <= .15:
        return soil
    foot = deck.ray_cast((*root[:2], root[2]+.16), (0, 0, -1), .42)[0]
    return foot.z if foot is not None else soil


def fit_plant_card(quad, root, soil, paving):
    """Bury both ends of a crossed card on a slope, retaining the planted centre."""
    base = root[2]+.072
    height = quad[2:,2].mean()-quad[:2,2].mean()
    on_soil = abs(soil_heights(soil, [root[:2]])[0]-base) < .012
    for _ in range(10):
        if on_soil:
            heights = soil_heights(soil, quad[:2,:2])
        else:
            hits = [paving.ray_cast((*xy,base+.32),(0,0,-1),.65)[0] for xy in quad[:2,:2]]
            heights = np.array([hit.z if hit is not None else np.nan for hit in hits])
        if np.isfinite(heights).all() and abs(heights.mean()-base) < .009:
            quad[:2,2] = root[2]+heights-heights.mean()
            quad[2:,2] = quad[1::-1,2]+height
            return quad
        quad[:,:2] = root[:2]+(quad[:,:2]-root[:2])*.72
    return None


def stone_source(name, role):
    if name.startswith(('Escarpment •', 'Frost-shattered', 'Granite • fluted')):
        return 'outcrop'
    if (name.startswith(('Alluvial shingle', 'Bearing sockets', 'Foundations • talus',
                         '21 • snowbound headwall', '04 • glacial erratics')) or role == 'shoulder_gravel'):
        return 'stone'
    if 'river gravel, coursing' in name or name.startswith('Glacial cobbles.'):
        return 'mixed'
    return None


def natural_gravel(materials):
    # Authored cobbles share a draw with ford treads, curb stones and the west stair.
    return bool(materials & {'cliff_granite', 'snow_drift'}) and materials <= {
        'cliff_granite', 'snow_drift', 'powder', 'windcrust', 'glacier_ice', 'ice_edge', 'ice_deep'}


def rounded_stone(points, ground, depth, slots):
    """Two staggered rings and a snow crown, with every toe below its own ground sample."""
    xy = points[:, :2]
    center = (xy.min(0)+xy.max(0))*.5
    _, _, axes = np.linalg.svd(xy-center, full_matrices=False)
    if np.linalg.det(axes) < 0:
        axes[1] *= -1
    radii = np.maximum(.045, np.ptp((xy-center) @ axes.T, axis=0)*.45)
    angles = np.arange(7)*math.tau/7 + .33*math.sin(center @ [.73, .42])
    unit = np.column_stack((np.cos(angles), np.sin(angles)))
    border = center + (unit*radii) @ axes
    shoulder = center + ((unit*.74 + .10*np.roll(unit, 1, axis=0))*radii) @ axes
    support = soil_heights(ground, np.vstack((border, shoulder, center)))
    if not np.isfinite(support).all():
        return None
    h = np.clip(np.ptp(points[:, 2])*.55, .028, min(.65, max(.06, radii.min()*.67)))
    bottom = np.column_stack((border, support[:7]-depth))
    top = np.column_stack((shoulder, support[7:14]+h*(.57+.12*np.sin(angles*2))))
    crown = [*center, support[-1]+h]
    coords = np.asarray([*bottom, *top, crown], 'f')
    polys = []
    for j in range(7):
        k = (j+1) % 7
        polys.extend(((j, k, k+7, j+7), (j+7, k+7, 14)))
    polys.append(tuple(reversed(range(7))))
    side = next((s for s in ('cliff_granite', 'ancient_stone', 'glacier_ice', 'windcrust') if s in slots), slots[0])
    cap = next((s for s in ('snow_drift', 'powder', 'windcrust') if s in slots), side)
    materials = np.asarray([slots.index(s) for s in ([side, cap]*7+[side])], 'i')
    loops = np.concatenate(polys).astype('i')
    return Packet(coords, loops, np.array(list(map(len, polys)), 'i'), materials,
                  np.ones(len(polys), bool), np.zeros((len(loops), 2), 'f'), slots)


def prepare_dressing(scene, ground):
    from ch2_landscape_lod import replace_mesh
    deck = walk_surface(scene)
    totals = defaultdict(Counter)
    region = defaultdict(Counter)
    for ob in list(scene.objects):
        role = ob.get('role')
        kind = stone_source(ob.name, role)
        cave_flanks = ob.name=='25 • landmark fabric'
        if not kind and role != 'winter_plants' and not cave_flanks:
            continue
        p = Packet.read(ob.data)
        xyz = world_points(p.co, ob.matrix_world)
        name = ob.name
        def count(action, local):
            totals[name][action] += 1
            if local:
                region[name][action] += 1
        if cave_flanks:
            # The irregular arch, winch, slats and braziers share this source mesh.
            # Only the eight separate snow-capped boulders have this material set.
            for fs in islands(p):
                if {p.slots[i] for i in p.mat[fs]}!={'cliff_granite','windcrust','powder'}:continue
                ids=ids_for(p,fs);q=xyz[ids].copy()
                height=np.ptp(q[:,2]);t=(q[:,2]-q[:,2].min())/max(.001,height)
                toe=t<.12
                q[toe,2]=np.minimum(q[toe,2],soil_heights(ground,q[toe,:2])-.46)
                q[:,2]-=.20*height*t*t
                crown=np.clip((t-.7)/.3,0,1)[:,None]
                q[:,:2]+=(q[:,:2].mean(0)-q[:,:2])*.16*crown
                xyz[ids]=q;p.smooth[fs]=True
                count('rounded_cave_buttress',True)
            ob.data.vertices.foreach_set('co',to_local(xyz,ob.matrix_world).ravel())
            ob.data.polygons.foreach_set('use_smooth',p.smooth)
            ob.data.update();paint_uvs(ob)
            continue
        if role == 'winter_plants':
            keep=np.ones(len(p.sizes),bool)
            for f in range(0, len(p.sizes), 2):
                ids = ids_for(p, [f, f+1])
                root = xyz[p.loops[p.starts[f]:p.starts[f]+2]].mean(0)
                z = plant_bed(ground, deck, root)
                if not np.isfinite(z):
                    raise ValueError(f'No planting bed for {name} at {root}')
                xyz[ids, 2] += z-.072-root[2]
                root[2]=z-.072
                for k in (f,f+1):
                    corners=p.loops[p.starts[k]:p.starts[k]+4]
                    card=fit_plant_card(xyz[corners].copy(),root,ground,deck)
                    if card is None:
                        keep[f:f+2]=False
                        break
                    xyz[corners]=card
                count('planted' if keep[f] else 'removed_unseated_clump', in_cavern(root[None, :2]))
            p.co=to_local(xyz,ob.matrix_world)
            replace_mesh(ob,p if keep.all() else p.select(keep),False)
            continue
        keep = np.ones(len(p.sizes), bool)
        additions = []
        for fs in islands(p):
            if kind == 'mixed' and not natural_gravel({p.slots[i] for i in p.mat[fs]}):
                continue
            ids = ids_for(p, fs)
            q = xyz[ids].astype('d')
            local = in_cavern(q[:, :2])
            bed = soil_heights(ground, q[:, :2])
            if not np.isfinite(bed).all():
                raise ValueError(f'Stone outside surveyed terrain: {name} at {q.mean(0)}')
            gap = q[:, 2]-bed
            if local and kind == 'outcrop':
                # The fins and open strips intersect the formerly excavated summit apron.
                # Remove the whole component, including polygons crossing the survey box.
                keep[fs] = False
                count('removed_outcrop', local)
                continue
            if kind == 'outcrop':
                if gap.min() > .05 or (len(fs) <= 2 and gap.min() > -.06):
                    keep[fs] = False
                    count('removed_detached_outcrop', local)
                continue
            if gap.max() < -.065:
                keep[fs] = False
                count('removed_buried_gravel', local)
                continue
            depth = float(np.clip(.13*np.ptp(q[:, :2],axis=0).max(), .070, .22))
            # An absent bottom ring is a decimator artefact. Replace the remaining cap
            # rather than simply pushing a free triangle lower in the air.
            if local or len(fs) <= 3:
                keep[fs] = False
                stone = rounded_stone(q, ground, depth, p.slots)
                if stone is None:
                    raise ValueError('Open rock bed')
                # Never grow a replacement up through a physical walking surface.
                xy = stone.co[:, :2]
                deck_z = soil_heights(deck, xy)
                if np.any(np.isfinite(deck_z) & (stone.co[:, 2] >= deck_z-.12) &
                          (stone.co[:, 2] <= deck_z+2.25)):
                    count('removed_road_gravel', local)
                    continue
                stone.co = to_local(stone.co, ob.matrix_world)
                if 'fitting_station' in p.attrs:
                    stone.attrs['fitting_station'] = np.full(len(stone.sizes), p.attrs['fitting_station'][fs[0]], 'i')
                additions.append(stone)
                count('rounded_and_seated', local)
                continue
            # Lower the complete piece and conform its bottom ring to the slope;
            # the crown keeps the silhouette and can never rise into a stair.
            toe = q[:, 2] <= q[:, 2].min()+max(.003, .12*np.ptp(q[:, 2]))
            shift = max(0., float(np.min(gap[toe])) + depth)
            xyz[ids, 2] -= shift
            xyz[ids[toe], 2] = np.minimum(xyz[ids[toe], 2], bed[toe]-depth)
            count('seated', local)
        p.co = to_local(xyz, ob.matrix_world)
        parts = ([p.select(keep)] if keep.any() else []) + additions
        if not parts:
            bpy.data.objects.remove(ob, do_unlink=True)
            continue
        result = assemble(parts, p.slots)[0] if len(parts) > 1 else parts[0]
        replace_mesh(ob, result, False)
        paint_uvs(ob)
    return dict(sources=dict(totals), cavern=dict(region))
