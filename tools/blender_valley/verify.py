"""Check the surveyed composition and the physical openings before saving the Blender file."""
import json
import math
import bpy
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view
from forts import GATES
from plan import ROUTES, LINKS, NODES, STAIRS, PLAZA_Z, xy


def survey(out,city):
    scene=bpy.context.scene;cam=bpy.data.objects['Camera M']
    deps=bpy.context.evaluated_depsgraph_get();report={'gate_checks':{},'routes':{}}
    for name,config in GATES.items():
        pos=config['pos'];rot=config['rot'];r=config['r'];dep=config['depth']
        x,y,z=pos;q=world_to_camera_view(scene,cam,Vector(pos));ref=NODES[name]
        px=(round(q.x*1448,1),round((1-q.y)*1086,1))
        delta=math.dist(ref,px)
        ob=next(ob for ob in scene.objects if ob.get('through_width_m') and
                (ob.location-Vector(pos)).length<.01)
        portal=ob.evaluated_get(deps);clear=0;blocked=[]
        for w in (-.65,0,.65):
            for h in (.72,1.26,1.70):
                origin=Vector((w,-dep/2-.12,h));length=dep+.24
                assert not portal.ray_cast(origin,Vector((0,1,0)),distance=length)[0],(name,'closed portal')
                start=ob.matrix_world@origin;direction=Vector((-math.sin(rot),math.cos(rot),0))
                ray=scene.ray_cast(deps,start,direction,distance=length)
                if ray[0]:blocked.append(ray[4].name)
                else:clear+=1
        for w in (-1,1):
            assert portal.ray_cast(Vector((w*(r+.16),-dep/2-.4,1.03)),Vector((0,1,0)),distance=dep+1)[0],(name,'missing jamb')
        assert delta<10,(name,px,ref)
        assert clear==9,(name,'approach obstructed',blocked)
        report['gate_checks'][name]={'reference_px':ref,'render_px':px,'delta_px':round(delta,2),
             'opening_width_m':2*r,'unobstructed_rays':clear}
    edges={(a,b) for a,b,w,l in LINKS}
    for route,names in ROUTES.items():
        assert all((a,b) in edges for a,b in zip(names,names[1:]))
        report['routes'][route]=len(names)
    report['stairs']={}
    stair=next(o for o in scene.objects if o.name.startswith('Town ascent • flights'))
    for s in STAIRS:
        heights=[]
        for a,b,h,landing in s.treads():
            point=s.path.interpolate((a+b)/2,normalized=True)
            left=s.path.interpolate(max(0,(a+b)/2-.003),normalized=True)
            dx,dy=point.x-left.x,point.y-left.y;mag=math.hypot(dx,dy) or 1
            origin=Vector((point.x-.106*dy/mag,point.y+.106*dx/mag,h+1.25))
            hit,pt,_,_=stair.ray_cast(origin,Vector((0,0,-1)),distance=1.6)
            assert hit and abs(pt.z-h-.099)<.035,(s.name,'missing tread',a,b,h,pt)
            world=scene.ray_cast(deps,origin,Vector((0,0,-1)),distance=1.6)
            assert world[0] and abs(world[1].z-pt.z)<.06,(s.name,'covered tread',a,b,world[4])
            heights.append(round(pt.z,3))
        report['stairs'][s.name]={'risers':s.n1+s.n2,'rise_m':round(s.high-s.low,3),
                                  'intermediate_landing_m':round((s.end_landing-s.start_landing)*s.length,3),
                                  'tread_heights_m':heights}
    terrain=bpy.data.objects['Valley relief • solid cutaway'];x,y=xy(535,746)
    hit,pt,_,_=terrain.ray_cast(Vector((x,y,90)),Vector((0,0,-1)))
    assert hit
    report['relief']={'mill_ground_m':round(pt.z,3),'plaza_ground_m':PLAZA_Z,
                      'mill_to_plaza_m':round(PLAZA_Z-pt.z,3)}
    from plan import RIVER
    stream=bpy.data.objects['Glacial stream and harbour channel'];depths=[]
    for i in range(1,60):
        p=RIVER.interpolate(i/60,normalized=True);start=Vector((p.x,p.y,90));direction=Vector((0,0,-1))
        hit,actual,_,_=stream.ray_cast(start,direction);hitbed,bed,_,_=terrain.ray_cast(start,direction)
        assert hit and hitbed and actual.z>bed.z+.08,('buried river',i)
        depths.append(actual.z-bed.z)
    report['stream']={'samples':len(depths),'minimum_water_depth_m':round(min(depths),3)}
    # Exported glTF uses these UVs directly. Adjacent road polygons must agree at every shared world point.
    from town_surface import SURFACES
    mesh=terrain.data;uv_data=mesh.uv_layers.active.data;max_error=0.;inspected=0
    for role in ('lane','court'):
        name,tile,yaw=SURFACES[role];slot=mesh.materials.find(name);assert slot>=0
        c=math.cos(math.radians(yaw));s=math.sin(math.radians(yaw))
        for face in mesh.polygons:
            if face.material_index!=slot:continue
            for i in face.loop_indices:
                p=mesh.vertices[mesh.loops[i].vertex_index].co;tuv=uv_data[i].uv
                max_error=max(max_error,abs(tuv.x-(p.x*c-p.y*s)/tile),abs(tuv.y-(p.x*s+p.y*c)/tile));inspected+=1
    assert max_error<.00003 and inspected>300
    report['town_uvs']={'corners_checked':inspected,'max_error':max_error}
    from collections import Counter
    from west_quarter import STREET,ALLEY,at
    foundation=next(o for o in scene.objects if o.get('structural_core'))
    use=Counter(loop.edge_index for loop in foundation.data.loops)
    borders=sum(use[edge.index]!=2 for edge in foundation.data.edges)
    assert borders==0,('open plaza foundation',borders)
    report['plaza_foundation']={'edge_uses_other_than_two':borders,'wall_foot_m':foundation['foundation_base_m'],
                                'mortar_bed_m':foundation['upper_finish_m']}
    from plan import MARKET_COURT,MARKET_DISTRICT,MARKET_Z,STAIR_AREA,EDGE_LINES
    from shapely.geometry import Point
    import numpy as np
    market=MARKET_COURT.buffer(-.16).difference(STAIR_AREA.buffer(.9))
    xmin,ymin,xmax,ymax=market.bounds;levels=[]
    for xx in np.arange(xmin,xmax,.57):
        for yy in np.arange(ymin,ymax,.57):
            if not market.contains(Point(xx,yy)):continue
            hit,ground,_,_=terrain.ray_cast(Vector((xx,yy,60)),Vector((0,0,-1)))
            assert hit
            levels.append(ground.z)
    assert len(levels)>650 and max(abs(z-MARKET_Z) for z in levels)<.035,('market plane',min(levels),max(levels))
    inside=[l for l in city.lots if not l.get('west') and MARKET_DISTRICT.covers(Point(l['x'],l['y']))]
    assert len(inside)>=8 and all(abs(l['z']-MARKET_Z)<.04 for l in inside),[(l['name'],l['z']) for l in inside]
    assert all(l['foot'].intersection(MARKET_COURT).area<.02 for l in city.lots), 'house in public market'
    arrival=['main_gate','weigh_house','cloth_market','upper_market','grand_stair']
    walk=sum(EDGE_LINES[a,b].length for a,b in zip(arrival[:3],arrival[1:4]))
    last=EDGE_LINES['upper_market','grand_stair'];walk+=last.project(STAIRS[0].path.interpolate(0))
    report['level_market']={'plan_area_m2':round(MARKET_COURT.area,2),'ground_samples':len(levels),
        'base_min_m':round(min(levels),4),'base_max_m':round(max(levels),4),'gate_to_stair_m':round(walk,2),
        'houses_on_market_level':[l['name'] for l in inside],'rise_to_plaza_m':round(PLAZA_Z-MARKET_Z,2)}
    report['west_frontages']={}
    for lot in city.west.lots:
        rad=math.radians(lot['angle']);c,s=math.cos(rad),math.sin(rad)
        gaps=[]
        for u in (-.425,0,.425):
            for v in (-.425,0,.425):
                x=lot['x']+u*lot['w']*c-v*lot['d']*s;y=lot['y']+u*lot['w']*s+v*lot['d']*c
                hit,pt,_,_=terrain.ray_cast(Vector((x,y,80)),Vector((0,0,-1)))
                assert hit,(lot['name'],'missing ground')
                gaps.append(abs(pt.z-lot['z']))
        road=ALLEY if lot['upper'] else STREET;x,y=at(road,lot['station'],lot['side']*(.76 if lot['upper'] else 1.57))
        hit,pt,_,_=terrain.ray_cast(Vector((x,y,80)),Vector((0,0,-1)))
        assert hit
        rise=lot['z']+.117-(pt.z+.06)
        assert max(gaps)<.13,(lot['name'],'foundation corner gap',gaps)
        assert abs(rise)<.77,(lot['name'],'door sill above street',rise)
        report['west_frontages'][lot['name']]={'bearing_error_m':round(max(gaps),3),'sill_to_sidewalk_m':round(rise,3)}
    rows={}
    for lot in city.west.lots:rows.setdefault(lot['block'],[]).append(lot)
    joints=[a['foot'].distance(b['foot']) for row in rows.values() for a,b in zip(row,row[1:])]
    actual=sum(ob.get('party_wall_count',0) for ob in scene.objects)
    assert len(joints)==actual and max(joints)<.13
    highest=[l['z'] for l in city.west.lots if l['upper']]
    wings=[l for l in city.lots if l.get('attached')]
    assert len(highest)==4 and min(highest)>MARKET_Z+5.35 and len(wings)>=5
    for l in wings:
        owner=next(h for h in city.lots if h['name']==l['attached'])
        from streets import outline
        wall=outline(owner['x'],owner['y'],owner['w'],owner['d'],owner['angle'])
        assert .055<wall.distance(l['foot'])<.10 and not MARKET_COURT.intersects(l['foot']),l['name']
    report['hillside_blocks']={'houses':sum(map(len,rows.values())),'shared_fire_walls':actual,
        'highest_row_bases_m':[round(z,2) for z in highest],
        'market_annexes':[l['name'] for l in wings]}
    report['packed_images']=sum(bool(i.packed_files) for i in bpy.data.images if i.type=='IMAGE')
    assert report['packed_images']>=10
    report['objects']=len(scene.objects)
    report['triangles_unique']=sum(sum(max(0,len(p.vertices)-2) for p in m.polygons)
                                   for m in {o.data for o in scene.objects if o.type=='MESH'})
    (out/'survey.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print('VALLEY | Validated',report,flush=True)
