"""Blender -b Review/Chapter02_GlacierCanyon.blend -P Source/layout/export_ch2_chunks.py"""
import hashlib
import json
from pathlib import Path
import re
import sys

import bpy
import numpy as np
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.dont_write_bytecode=True
sys.path.insert(0,str(HERE))
from ch2_stream_mesh import CHUNKS
from ch2_residency import node_visibility
from ch2_coplanar import exact_duplicates,operations
from ch2_uv import values
from optimize_ch2 import BASELINE

OUT=ROOT/'Assets/chunks'
MASTER=ROOT/'Review/Chapter02_GlacierCanyon.blend'


def axes(xyz):
    return np.column_stack((xyz[:,0],xyz[:,2],-xyz[:,1]))


def adjacency(layout):
    home={n['id']:i+1 for i,(_,_,ids) in enumerate(CHUNKS) for n in layout['nodes'] if n['number'] in ids}
    near={i:set() for i in home.values()}
    for edge in layout['edges']:
        a,b=home[edge['from']],home[edge['to']]
        if a!=b:near[a].add(b);near[b].add(a)
    return {i:sorted(v) for i,v in near.items()}


def mat_id(m):
    # Leave OBJ/MTL tokens in ASCII for mobile importers.
    return re.sub(r'[^A-Za-z0-9_]+','_',m.name).strip('_')+'_'+hashlib.sha1(m.name.encode()).hexdigest()[:6]


def write_materials(path,materials):
    options={}
    with path.open('w',encoding='ascii',newline='\n') as out:
        for m in materials:
            token=mat_id(m)
            shader=m.node_tree.nodes.get('Principled BSDF')
            image=next((n.image for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image),None)
            c=shader.inputs['Base Color']
            rgb=[1.]*3 if image else list(c.default_value)[:3]
            tile='../textures/'+image.name if image else None
            masked='alpha_cutoff' in m
            translucent=shader.inputs['Alpha'].is_linked and not masked
            out.write(f'newmtl {token}\nKd '+' '.join(f'{v:.6g}' for v in rgb)+'\nKs 0.03 0.03 0.03\nNs 4\nillum 2\n')
            strength=shader.inputs['Emission Strength'].default_value
            emission=[strength]*3 if shader.inputs['Emission Color'].is_linked else [
                v*strength for v in list(shader.inputs['Emission Color'].default_value)[:3]]
            out.write('Ke '+' '.join(f'{v:.6g}' for v in emission)+'\n')
            out.write('d 0.30\n' if m.name=='mist_ribbon' else 'd 1\n')
            if tile:
                out.write('map_Kd '+tile+'\n')
                if any(emission) and shader.inputs['Emission Color'].is_linked:out.write('map_Ke '+tile+'\n')
                if masked or translucent:out.write('map_d '+tile+'\n')
            out.write('\n')
            options[token]=dict(material=m.name,texture=tile,alpha_mode='MASK' if masked else 'BLEND' if translucent else 'OPAQUE',
                                alpha_channel='A' if translucent or masked else None,
                                alpha_cutoff=.5 if masked else None,double_sided=bool(masked or translucent),
                                wrap='clamp' if m.name.startswith('pine_card') or m.name in
                                ('frost_grass','snow_shrub','icicle_fringe','fire_strip') else 'repeat')
            if m.name=='fire_strip':
                options[token]['animation']=dict(axis='u',frames=6,fps=8,uv='((u + frame) / 6, v)',emissive=True)
    return options


def write_obj(ob,stem):
    mesh=ob.data;mesh.calc_loop_triangles()
    xyz=values(mesh.vertices,'co',3,'f')
    if not ob.matrix_world.is_identity:raise ValueError('Chunk coordinates must be world space')
    cocos=axes(xyz)
    tri=values(mesh.loop_triangles,'vertices',3,'i');loops=values(mesh.loop_triangles,'loops',3,'i')
    repeated=exact_duplicates(xyz[tri])
    if repeated:raise ValueError(f'{ob.name} contains {repeated} coincident triangles')
    face=values(mesh.loop_triangles,'polygon_index',1,'i')
    material=values(mesh.polygons,'material_index',1,'i')[face]
    opaque=np.array([not m.get('card_texture') for m in mesh.materials])[material]
    q=xyz[tri].astype('d')
    _,pairs,_,broad=operations(q,np.zeros(len(q),'i'))
    opaque_pairs=sum(bool(opaque[a] and opaque[b]) for a,b in pairs)
    if len(pairs) and ob.name!='Backdrop_Cards':
        raise ValueError(f'{ob.name} contains {len(pairs)} overlapping triangle pairs')
    uv,ui=np.unique(values(mesh.uv_layers.active.uv,'vector',2,'f'),axis=0,return_inverse=True)
    normals,ni=np.unique(axes(values(mesh.corner_normals,'vector',3,'f')).round(6),axis=0,return_inverse=True)
    f=OUT/(stem+'.obj');mtl=f.with_suffix('.mtl')
    used=np.unique(material)
    options=write_materials(mtl,[mesh.materials[i] for i in used]);ui=ui.ravel();ni=ni.ravel()
    with f.open('w',encoding='ascii',newline='\n',buffering=1<<20) as out:
        out.write(f'# Chapter 02 | metres | X east, Y up, -Z north\nmtllib {mtl.name}\no {stem}\n')
        np.savetxt(out,cocos,fmt='v %.9g %.9g %.9g')
        np.savetxt(out,uv,fmt='vt %.9g %.9g')
        np.savetxt(out,normals,fmt='vn %.7g %.7g %.7g')
        for i in used:
            mask=material==i
            out.write(f'usemtl {mat_id(mesh.materials[i])}\n')
            corners=np.stack((tri[mask],ui[loops[mask]],ni[loops[mask]]),axis=2)+1
            np.savetxt(out,corners.reshape(-1,9),fmt='f %d/%d/%d %d/%d/%d %d/%d/%d')
    return dict(mesh=f.name,mtl=mtl.name,triangles=len(tri),bytes=f.stat().st_size,
                mtl_bytes=mtl.stat().st_size,sha256=hashlib.sha256(f.read_bytes()).hexdigest(),
                aabb_min={'blender_m':xyz.min(axis=0).tolist(),'cocos_m':cocos.min(axis=0).tolist()},
                aabb_max={'blender_m':xyz.max(axis=0).tolist(),'cocos_m':cocos.max(axis=0).tolist()},
                material_slots=list(options),isolated_coincident_corners=repeated,
                coplanar_audit=dict(projected_box_candidates=broad,opaque_overlap_pairs=opaque_pairs,
                                    all_material_overlap_pairs=len(pairs))),options


def run():
    if not bpy.data.filepath:bpy.ops.wm.open_mainfile(filepath=str(MASTER))
    scene=bpy.context.scene
    if scene.get('polish_wave')!=3:raise ValueError('Open the optimized chapter master')
    if 'terrain_territories' in scene:
        from ch2_dress_audit import saved_parts,scan_parts
        from ch2_seam_audit import require_survey
        audit,_=scan_parts(saved_parts(scene))
        if audit['findings']:raise ValueError(f"Unsupported geometry before OBJ export: {audit['findings'][:6]}")
        survey=require_survey(scene,json.loads((HERE/'chapter-two.json').read_text('utf8')))
    OUT.mkdir(parents=True,exist_ok=True)
    layout=json.loads((HERE/'chapter-two.json').read_text('utf8'));near=adjacency(layout)
    chunks=[];materials={}
    for i,(name,stem,ids) in enumerate(CHUNKS,1):
        blob,opts=write_obj(scene.objects[name],stem);materials.update(opts)
        chunks.append(dict(id=i,name=name,nodes=[dict(number=n['number'],key=n['id'],blender_m=n['world_xyz_m'],
            cocos_m=axes(np.array([n['world_xyz_m']]))[0].tolist()) for n in layout['nodes'] if n['number'] in ids],
                           adjacent_chunks=near[i],**blob))
    back,opts=write_obj(scene.objects['Backdrop_Cards'],'backdrop_cards');materials.update(opts)
    total=sum(x['triangles'] for x in chunks)+back['triangles']
    local=sum((ROOT/'Models'/n['blend']).stat().st_size for n in layout['nodes'])
    file=Path(bpy.data.filepath)
    after=dict(total_triangles=total,renderable_mesh_objects=len(chunks)+1,
               all_mesh_objects=sum(o.type=='MESH' for o in scene.objects),scene_objects=len(scene.objects),
               master_bytes=file.stat().st_size,models_bytes=local,
               obj_bytes=sum(x['bytes'] for x in [*chunks,back]),mtl_bytes=sum(x['mtl_bytes'] for x in [*chunks,back]))
    manifest=dict(version=1,chapter=2,units='metres',mesh_axes='Cocos (Blender X, Blender Z, -Blender Y); right handed',
        transforms='Vertices are in world space. Load all chunks at the identity transform.',
        texture_filter={'min':'NEAREST','mag':'NEAREST'},
        residency='Use player position and chunk world AABBs intersecting the expanded camera frustum. The node table lists legacy prefetch hints. Draw the backdrop independently.',
        node_visible_chunks={str(n):sorted(k+1 for k in ks) for n,ks in node_visibility(layout).items()},
        source_master_sha256=hashlib.sha256(file.read_bytes()).hexdigest(),chunks=chunks,backdrop_cards=back,materials=materials,
        budget_summary={'before':BASELINE,'after':after,'triangle_reduction_fraction':1-total/BASELINE['total_triangles']})
    if 'terrain_territories' in scene:
        seam=survey['seams']
        manifest['terrain_partition']=dict(tile_size_m=seam['tile_pitch_m'],regions_per_chunk=seam['connected_regions_per_chunk'],
                shared_interchunk_edges=seam['interchunk_edges'],maximum_seam_error_m=seam['seam_height_difference_m'])
    import struct
    nav=ROOT/'Assets/nav'
    if (nav/'walk.bin').is_file():
        with (nav/'walk.bin').open('rb') as f:w,h,x,y,step=struct.unpack('<2i3f',f.read(20))
        manifest['navigation']=dict(directory='../nav/',files=['walk.bin','height.bin','region.bin','floor_ao.png','lights.json'],
            header='<2i3f',payload={'walk':'uint8','height':'float32 LE','region':'uint8'},size=[w,h],
            step_m=step,origin_blender_m=[x,y],bounds_blender_xy_m=[x,y,x+w*step,y+h*step],
            grid='row 0 south; index = round((worldXY - origin) / step)',player_radius_m=.22,
            ao=dict(size=[1024,1024],png_row_0='north',uv='(worldXY-origin)/(size*step)',sampler='u_floorAO'),
            lights=dict(max_active=24,select='nearest visible physical fixtures',uniforms='u_fireA..u_fireX'))
    (OUT/'chunks_manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
    print('Exported',len(chunks),'chunks and backdrop;',total,'triangles',flush=True)


if __name__=='__main__':run()
