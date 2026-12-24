"""Measure detached draw geometry after tessellation, across all five chunk boundaries."""
from collections import Counter, defaultdict
import json

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

from ch2_dressing import connected_faces, in_cavern, natural_gravel, soil_heights, stone_source
from ch2_stream_mesh import ATTRS, CHUNKS, INDEX, Packet, assemble
from ch2_uv import values


def saved_parts(scene):
    doc = json.loads(bpy.data.texts[INDEX].as_string())
    chunks = {name: Packet.read(scene.objects[name].data) for name, _, _ in CHUNKS}
    return [(home, rec, chunks[home].subset_range(span, rec['slots'], rec['attrs']))
            for rec in doc['sources'] for home, span in rec['parts']]


def thickness(points, tris):
    _, _, axes = np.linalg.svd(points-points.mean(0), full_matrices=False)
    normals = np.cross(tris[:, 1]-tris[:, 0], tris[:, 2]-tris[:, 0])
    normals /= np.maximum(np.linalg.norm(normals, axis=1)[:, None], 1.e-20)
    return np.ptp(points @ np.vstack((axes, normals[np.linalg.norm(normals, axis=1)>.5])).T, axis=0).min()


def scan_parts(entries):
    joined, spans = assemble([p for _, _, p in entries])
    mesh = joined.mesh('Dressing contact survey')
    mesh.calc_loop_triangles()
    tri = values(mesh.loop_triangles, 'vertices', 3, 'i')
    parent = values(mesh.loop_triangles, 'polygon_index', 1, 'i')
    bpy.data.meshes.remove(mesh)
    points = joined.co
    q = points[tri]
    source = np.repeat(np.arange(len(entries)), [span[3] for span in spans])
    roles = [r['props'].get('role') for _, r, _ in entries]
    names = [r['name'] for _, r, _ in entries]
    terrain = np.array([role == 'terrain' for role in roles])[source[parent]]
    ground = BVHTree.FromPolygons(points, tri[terrain], all_triangles=True)
    excluded = {'frost_grass', 'fire_strip', 'pine_card0', 'pine_card1', 'pine_card2'}
    solid = ~np.isin(joined.mat, [i for i, m in enumerate(joined.slots) if m in excluded])
    faces = np.flatnonzero(solid)
    # The OBJ duplicates points at UV and chunk boundaries. Count physical islands,
    # including T junctions and bodies that touch without sharing indices.
    _, ix = np.unique(np.rint(points*10000).astype('i'), axis=0, return_inverse=True)
    sizes = joined.sizes[solid]
    corners = ix.ravel()[joined.loops[np.repeat(solid, joined.sizes)]]
    keys = connected_faces(corners, np.cumsum(sizes)-sizes, sizes, int(ix.max())+1)
    _, groups = np.unique(keys, return_inverse=True)
    group = np.full(len(solid), -1, 'i')
    group[faces] = groups.ravel()
    order = np.argsort(groups.ravel(), kind='stable')
    islands = np.split(faces[order], np.flatnonzero(np.diff(groups.ravel()[order]))+1)
    first = np.array([fs[0] for fs in islands])
    by_source = [stone_source(n, r) for n, r in zip(names, roles)]
    lo = np.full((len(islands), 3), np.inf)
    hi = -lo.copy()
    verts = points[joined.loops]
    np.minimum.at(lo, groups.ravel(), np.minimum.reduceat(verts, joined.starts, axis=0)[solid])
    np.maximum.at(hi, groups.ravel(), np.maximum.reduceat(verts, joined.starts, axis=0)[solid])
    # The small-prop pass is independent of collection and material names.
    # A lantern, stone or piece of camp furniture must have an actual support chain.
    rock = np.array([k is not None for k in by_source])[source[first]]
    granite_face = np.array([n=='cliff_granite' for n in joined.slots])[joined.mat]
    granite_groups=np.zeros(len(islands),bool)
    np.logical_or.at(granite_groups,groups.ravel(),granite_face[faces])
    small = np.max(hi-lo, axis=1) <= 3.
    thin = np.bincount(groups.ravel()) <= 2
    tri_start = np.searchsorted(parent, np.arange(len(solid)+1))
    candidates = {}
    stats = Counter(scanned_polygons=len(solid), physical_components=len(islands))
    reasons = {}
    for g in np.flatnonzero(thin | rock | small | granite_groups):
        fs = islands[g]
        mineral = rock[g]
        if by_source[source[first[g]]] == 'mixed' or (not mineral and granite_groups[g]):
            mineral = natural_gravel({joined.slots[i] for i in np.unique(joined.mat[fs])})
        if not (mineral or thin[g] or small[g]):continue
        ts = np.concatenate([np.arange(tri_start[f], tri_start[f+1]) for f in fs])
        pts = points[np.unique(tri[ts])]
        sheet = thin[g] and thickness(pts.astype('d'), q[ts].astype('d')) < .08
        if not (mineral or sheet or small[g]):
            continue
        stats['thin_components'] += int(sheet)
        stats['rock_components'] += int(mineral)
        stats['small_prop_components'] += int(small[g])
        samples = np.vstack((pts, q[ts].mean(1)))
        heights = soil_heights(ground, samples[:, :2])
        gap = samples[:, 2] - heights
        # Sheet contact uses a 2 mm assembly tolerance. The measured limit for a
        # solid resting on another body is 5 cm. Embedded ornaments need no further support.
        tolerance = .002 if sheet else .05
        # A loose rock resting on a slope is tested at its lowest drawn vertex.
        # A high uphill corner never substitutes for the lowest physical toe.
        candidates_gap=gap
        if mineral:
            toes=pts[:,2]<=pts[:,2].min()+.0001
            candidates_gap=gap[:len(pts)][toes]
            stats['lowest_rock_vertices_tested']+=int(toes.sum())
        if np.isfinite(candidates_gap).any() and np.nanmin(candidates_gap) <= tolerance:
            continue
        candidates[int(g)] = ts
        reasons[int(g)] = ('thin_sheet' if sheet else 'rock' if mineral else 'small_prop', tolerance)
    bad = {}
    if candidates:
        tg = group[parent]
        active = set(candidates)
        others = np.flatnonzero(tg >= 0)
        considered = np.concatenate(list(candidates.values()))
        contact = BVHTree.FromPolygons(points, tri[others], all_triangles=True, epsilon=.001)
        probe = BVHTree.FromPolygons(points, tri[considered], all_triangles=True, epsilon=.001)
        neighbors = defaultdict(set)
        seated = set()
        for a, b in probe.overlap(contact):
            g, h = int(tg[considered[a]]), int(tg[others[b]])
            if h == g:
                continue
            if h in active:
                neighbors[h].add(g)
            else:
                seated.add(g)
        for g in active-seated:
            ts = candidates[g]
            # Small hardware has open ends and duplicate seam vertices. Include
            # edge and face samples so a lamp eye or a sheet bonded to a wall counts.
            t = q[ts]
            samples = np.vstack((points[np.unique(tri[ts])], t.mean(1),
                                 ((t+np.roll(t, 1, axis=1))*.5).reshape(-1, 3)))
            for point in samples:
                for _, _, face, _ in contact.find_nearest_range(point, reasons[g][1]):
                    h = int(tg[others[face]])
                    if h == g:
                        continue
                    if h not in active:
                        seated.add(g)
                        break
                    # g can rest on h at g's own contact tolerance. Only
                    # propagate an established support from h back to g.
                    neighbors[h].add(g)
        queue = list(seated)
        while queue:
            for g in neighbors[queue.pop()]-seated:
                seated.add(g)
                queue.append(g)
        bad = {g: reasons[g][0] for g in sorted(active-seated)}
    selected = defaultdict(list)
    findings = []
    for g, why in bad.items():
        fs = islands[g]
        for i in np.unique(source[fs]):
            matched = fs[source[fs] == i]
            selected[int(i)].extend((matched-spans[i][2]).tolist())
        i = source[fs[0]]
        findings.append(dict(kind=why, source=names[i], center_m=((lo[g]+hi[g])*.5).round(4).tolist(),
                             cavern=in_cavern(np.stack((lo[g,:2], hi[g,:2]))), polygons=len(fs)))
    stats.update({k: sum(f['kind'] == k for f in findings) for k in ('thin_sheet','rock','small_prop')})
    return dict(counts=dict(stats), findings=findings), selected


def prune_packets(parcels, owners):
    cleared = []
    for _ in range(8):
        refs = [(k, j) for k, packets in enumerate(parcels) for j in range(len(packets))]
        entries = [(CHUNKS[k][0], owners[k][j][0], parcels[k][j]) for k, j in refs]
        survey, bad = scan_parts(entries)
        if not bad:
            return dict(removed=cleared, final=survey['counts'])
        cleared.extend(survey['findings'])
        for i in sorted(bad, reverse=True):
            k, j = refs[i]
            p = parcels[k][j]
            keep = np.ones(len(p.sizes), bool)
            keep[bad[i]] = False
            if not keep.any():
                parcels[k].pop(j)
                owners[k].pop(j)
                continue
            # Keep original vertex ids for named groups, rig sockets and local-space
            # roundoff restoration. Only the unused face loops leave the export.
            use = np.repeat(keep, p.sizes)
            attrs = {key: a if ATTRS[key][0]=='POINT' else a[keep] for key, a in p.attrs.items()}
            rec = owners[k][j][0]
            parcels[k][j] = Packet(p.co, p.loops[use], p.sizes[keep], p.mat[keep], p.smooth[keep],
                                   p.uv[use], p.slots, attrs, p.normals[use] if p.normals is not None else None)
            if 'alias_faces' in rec:
                rec['alias_faces'] = {key: np.flatnonzero(p.mat[keep] == int(key)).tolist() for key in rec['alias_faces']}
        print('Removed unsupported components', dict(Counter(f['kind'] for f in survey['findings'])), flush=True)
    raise ValueError('Unresolved contact dependency after removing floating geometry')


def clean_draws(scene):
    """Cut only after final card seating. Rebuild editable spans and apron group weights."""
    doc = bpy.data.texts[INDEX]
    index = json.loads(doc.as_string())
    parcels=[];owners=[];bindings={}
    for home, _, _ in CHUNKS:
        ob=scene.objects[home]
        p=Packet.read(ob.data)
        spans=sorted((s[2],s,r) for r in index['sources'] for k,s in r['parts'] if k==home)
        parcels.append([]);owners.append([])
        for _,span,rec in spans:
            parcels[-1].append(p.subset_range(span,rec['slots'],rec['attrs']))
            owners[-1].append((rec,None))
            bindings[home,rec['name']]=[ob.vertex_groups[g.group].name for g in ob.data.vertices[span[0]].groups]
    result=prune_packets(parcels,owners)
    if result['removed']:
        for rec in index['sources']:rec['parts']=[]
        for (home,_,_),parts,meta in zip(CHUNKS,parcels,owners):
            ob=scene.objects[home];old=ob.data
            joined,ranges=assemble(parts)
            ob.data=joined.mesh(home)
            bpy.data.meshes.remove(old)
            for span,(rec,_) in zip(ranges,meta):
                rec['parts'].append((home,span))
                for key in bindings[home,rec['name']]:
                    vg=ob.vertex_groups.get(key) or ob.vertex_groups.new(name=key)
                    vg.add(list(range(span[0],span[0]+span[1])),1.,'REPLACE')
        index['sources']=[r for r in index['sources'] if r['parts']]
        doc.clear();doc.write(json.dumps(index,ensure_ascii=False,separators=(',',':')))
    scene['dressing_cleanup']=json.dumps(result,ensure_ascii=False,separators=(',',':'))
    return result
