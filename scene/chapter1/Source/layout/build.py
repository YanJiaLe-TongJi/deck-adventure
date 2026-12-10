"""Build 25 editable town locations and the continuous Cocos2d-x stage from the same faces."""
import bpy,math,json,sys,struct,gc
from pathlib import Path
from collections import defaultdict
from mathutils import Vector,Matrix
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'roads'),str(HERE.parent/'shared')]
from layout import *
import terrace_terrain,terrace_walk,terrace_survey,miller_quay,stepped_houses
import bake,stone,existing,hydraulics,streets,civic,navigation,surface
import numpy as np
import lock_winch,malt_stair,west_details,west_earth,lock_gate,broken_sails
import ferry_banks,estuary,ferry_routes,ferry_bridge,landing_sets
import civic_detail,river_detail,ridgeline,east_bank,south_road,curtain_wall,field_edges,farmstead,rural_detail
out=ROOT/'Assets/nodes/town';out.mkdir(exist_ok=True)
bake.SPAN=155.;bake.RANGE=180.;bake.DEPTH_SIZE=1280
bake.CLIP.update(['road/ivy','road/pennon','road/fall','town/sedge','town/foamline','town/leaded_glass','town/rose','town/saint_face','honey','nodes/forge/standard','nodes/forge/hearth_fire','nodes/forge/foam','nodes/forge/plume'])
bake.CLIP.update('nodes/post/'+s for s in ('fir_broad','fir_tall','dry_grass','snow_brush','rime','treeline','valley','standard','guard_front'))
bake.CLIP.update(['town/south_wheat0','town/south_wheat1','town/orchard_tree'])
bake.NOCAST.update(bake.CLIP|{'town/current','town/millwater','town/pool','town/rapids','road/water'})
import apple_terraces,orchard_land,wayside_chapel,orchard_gate,stock_land,stock_houses,east_ward
bake.CLIP.update(apple_terraces.FRUIT)
bake.CLIP.add('town/hedge_bloom');bake.NOCAST.add('town/hedge_bloom')
chunks={site:defaultdict(list) for site in ORDER};lamps=defaultdict(list);sections=[]
for site in ['forge','post','bridge','sTop','market']:
    chunks[site]=existing.collect(site)
    cfg=json.loads(((ROOT/'Assets/market.json') if site=='market' else ROOT/'Assets/nodes'/site/'stage.json').read_text('utf8'))
    for i,(x,z,sy,p) in enumerate(cfg['fires']+cfg.get('extra_fires',[])):
        if site=='bridge' and i==0:x-=.10;sy+=1.90;z+=.52
        lamps['wheel' if site=='bridge' and i==0 else site].append((*local(site,x,-sy,z),p))
    if site=='market':lamps[site].append((*local(site,4.31,7.51,1.55),.60))
    print('Loaded',site,len(chunks[site]),flush=True)
def extend(site,fn):
    stone.mesh.FACES.clear();stone.walk.clear();stone.walls.clear();stone.lights.clear()
    fn()
    for group,faces in stone.mesh.FACES.items():
        for m,pts,uv in faces:
            poly=[(*p,*t) for p,t in zip(pts,uv)]
            if len(poly)>=3:chunks[site][group].extend((m,p) for p in existing.triangulate(poly))
    sections.append((site,fn.__name__,list(stone.walk),list(stone.walls)))
    lamps[site].extend(stone.lights)
for site,fn in [('bridge',hydraulics.make),('bridge',river_detail.riffle),('bridge',river_detail.shoreline),('market',streets.market_roads),('boss',streets.plaza_base),('high_chapel',streets.pilgrim_road),('boss',civic.fountain),('high_chapel',civic.belfry),('high_chapel',civic_detail.hill_details),('boss',civic_detail.fountain_details),('high_chapel',civic.surroundings),('high_chapel',ridgeline.ridge)]:extend(site,fn)
for owner in ('market','forge','post','south','toll','start','barn','wood'):
    extend(owner,lambda owner=owner:east_bank.ground(owner))
extend('market',east_bank.streetside)
extend('south',south_road.gate)
extend('south',curtain_wall.connect)
extend('toll',south_road.levy)
extend('south',south_road.route)
extend('start',field_edges.routes)
extend('start',farmstead.fork)
extend('start',field_edges.east_fields)
extend('barn',farmstead.barn)
extend('barn',field_edges.west_fields)
for site in ('barn','wood','dock','watergate','mill'):
    extend(site,lambda site=site:estuary.make(site))
for site in ('dock','watergate','mill'):
    extend(site,lambda site=site:west_earth.approaches(site))
extend('wood',ferry_routes.east_approach)
extend('dock',ferry_routes.west_approach)
for site in ('wood','dock'):
    extend(site,lambda site=site:ferry_bridge.crossing(site))
extend('dock',ferry_bridge.steps_and_berth)
extend('wood',landing_sets.ferry_office)
extend('dock',landing_sets.freight_house)
extend('dock',landing_sets.skiff)
for site in ('wood','dock'):
    extend(site,lambda site=site:ferry_banks.shore_detail(site))
extend('dock',ferry_banks.crane)
extend('watergate',lock_gate.build)
extend('mill',broken_sails.mill)
extend('mill',west_details.mill)
extend('mill',west_earth.outer_return)
extend('mill',malt_stair.build)
extend('watergate',west_details.gate)
extend('watergate',lock_winch.build)
extend('start',rural_detail.fork_verge)
extend('barn',rural_detail.pasture)
if '--terrace-survey' in sys.argv:
    terrace_survey.capture(chunks);sys.exit(0)
terrain_faces=terrace_terrain.rebuild(chunks)
# The working mill seen from the bridge is exactly the same building, drive and stream.
for group in list(chunks['bridge']):
    if group.startswith(('51 ','52 ','53 ','54 ','38 ')):
        chunks['wheel'][group].extend(chunks['bridge'].pop(group))
for site in ('watergate','wheel','homes','bridge','boss'):
    extend(site,lambda site=site:terrace_walk.roads(site))
for site in ('wheel','homes'):
    extend(site,lambda site=site:terrace_walk.stair(site))
extend('wheel',miller_quay.workshop)
for fn in (stepped_houses.lower,stepped_houses.upper,stepped_houses.burnt,stepped_houses.details):
    extend('homes',fn)
for site in ('start','chapel','orchard'):
    extend(site,lambda site=site:orchard_land.ground(site))
    extend(site,lambda site=site:orchard_land.routes(site))
for fn in (wayside_chapel.gable,wayside_chapel.sanctuary,wayside_chapel.walls):
    extend('chapel',fn)
for fn in (apple_terraces.orchard,apple_terraces.masonry,apple_terraces.press,apple_terraces.verge,orchard_gate.hedge):
    extend('orchard',fn)
for fn in (apple_terraces.backdrop,orchard_gate.gateway,orchard_gate.guardhouse,east_ward.rampart,east_ward.gate_back):
    extend('eastgate',fn)
for owner in ('orchard','market','store','eastgate'):
    extend(owner,lambda owner=owner:stock_land.ground(owner))
for owner in ('orchard','market','post','store','eastgate'):
    extend(owner,lambda owner=owner:stock_land.paths(owner))
for fn in (stock_land.masonry_stair,stock_houses.steps,stock_houses.hall,stock_houses.timber_bay,
           stock_houses.cooper,stock_houses.forecourt,east_ward.upper_street,east_ward.roadside):
    extend('store',fn)
import north_ground,north_forts,north_bridge,north_falls
import north_uplands,pass_camp,alpine_horizon
bake.NOCAST.add('town/cascade')
if '--north-survey' in sys.argv:
    north_ground.survey(chunks);sys.exit(0)
north_ground.rebuild(chunks)
extend('viaduct',north_bridge.bridge)
extend('armory',north_forts.armory)
extend('post',north_ground.lower_ward_approach)
extend('northgate',north_forts.pass_gate)
extend('northgate',pass_camp.build)
extend('falls',north_falls.water)
extend('falls',north_falls.overlook)
extend('falls',alpine_horizon.highlands)
extend('northgate',north_uplands.firs)
for site in ('post','store','boss','high_chapel','armory','viaduct','northgate','falls'):
    extend(site,lambda site=site:north_ground.paths(site))

def field_receivers():
    for owner in ('orchard','market','store','eastgate'):
        for mat,face in chunks[owner][stock_land.GROUP]:yield [p[:3] for p in face]
    for owner in ('start','chapel','orchard'):
        for mat,face in chunks[owner]['159 Southeast foundation / Surveyed stone lane and stepped fruit terraces']:
            yield [v[:3] for v in face]
    for site in ('start','barn','toll','wood'):
        bed=chunks[site]['60 Joined east bank / Paved courts, lanes and earthen shoulders']
        for material,face in bed:
            if material=='town/grain_road' and min(vertex[1] for vertex in face)<-41:
                yield [v[:3] for v in face]
def all_receivers():
    yield from field_receivers()
    for site in ('dock','barn','watergate','mill'):
        for mat,face in chunks[site]['132 Western bank / Surveyed roadbed and inhabited river terrace']:
            if mat=='town/ferry_quay':
                for j in range(1,len(face)-1):yield [face[k][:3] for k in (0,j,j+1)]
navigation.bake_nav(out,sections,all_receivers(),terrain_faces,north_ground.receivers)
if '--nav-only' in sys.argv:sys.exit(0)
import chapter_rim
chapter_rim.finish(chunks,bake.CLIP)
print('Resolving coincident planes',sum(len(v) for groups in chunks.values() for v in groups.values()),flush=True)
chunks,fixed=surface.clean(chunks,bake.CLIP);gc.collect();print('Resolved:',fixed,flush=True)
pivot=local('bridge',*hydraulics.WHEEL)
axis=(math.sin(hydraulics.ANGLE),-math.cos(hydraulics.ANGLE),0)
def editor(site,objects):
    scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24
    scene.render.resolution_x=1920;scene.render.resolution_y=1080;scene.render.resolution_percentage=100;scene.render.fps=24
    scene.world=bpy.data.worlds.new('Mountain dusk');scene.world.use_nodes=True
    sky=scene.world.node_tree.nodes.get('Background');sky.inputs[0].default_value=(.38,.46,.62,1);sky.inputs[1].default_value=.66
    cam=bpy.data.cameras.new('Street perspective');cam.lens=50;cam.clip_end=180
    obj=bpy.data.objects.new(cam.name,cam);scene.collection.objects.link(obj)
    tx,ty=HUB[site];tz=ORIGINS[site][2]+1.75
    if site=='barn':tx,ty,tz=2.4,-51.2,1.22
    if site=='wheel':tx,ty,tz=-15.92,-8.62,-.37
    if site=='homes':tx,ty,tz=-34.50,4.25,3.39
    if site=='chapel':tx,ty,tz=43.85,-45.85,1.66
    if site=='orchard':tx,ty,tz=48.07,-32.30,3.08
    if site=='post':tx,ty,tz=35.6,32.1,6.1
    if site=='armory':tx,ty,tz=25.,31.92,6.32
    if site=='viaduct':tx,ty,tz=8.86,32.78,3.25
    if site=='falls':tx,ty,tz=10.2,54.55,5.75
    if site=='northgate':tx,ty,tz=-6.75,49.0,7.2
    if site=='eastgate':tx,ty,tz=53.80,-23.31,4.74
    if site=='store':tx,ty,tz=44.22,3.13,3.08
    if site=='watergate':tx,ty,tz=-20.15,-27.36,1.80
    if site=='mill':tx,ty,tz=-41.5,-30.30,3.05
    if site=='wood':tx,ty,tz=-5.8,-38.4,1.25
    if site=='dock':tx,ty,tz=-23.7,-39.5,1.10
    if site=='start':tx,ty,tz=22.0,-54.3,1.22
    if site=='boss':tx,ty,tz=(*streets.CENTER,4.5)
    if site=='high_chapel':tx,ty,tz=(-16.8,38.1,6.9)
    d=36 if site=='boss' else 26.;p=math.radians(24);target=Vector((tx,ty+1.,tz))
    obj.location=target+Vector((.045,-math.cos(p),math.sin(p)))*d;obj.rotation_euler=(target-obj.location).to_track_quat('-Z','Y').to_euler();scene.camera=obj
    sun=bpy.data.lights.new('Raking late light','SUN');sun.energy=2.45;sun.color=(1,.84,.68);sun.angle=.045
    ob=bpy.data.objects.new(sun.name,sun);scene.collection.objects.link(ob);ob.rotation_euler=(-bake.KEY).to_track_quat('-Z','Y').to_euler()
    for j,(x,y,z,power) in enumerate(lamps[site]):
        l=bpy.data.lights.new('Practical '+str(j+1),'POINT');l.color=(1,.40,.11);l.energy=power*145;l.shadow_soft_size=.28
        ob=bpy.data.objects.new(l.name,l);scene.collection.objects.link(ob);ob.location=(x,y,z)
    for g,ob in objects.items():
        if 'Rotor' not in g:continue
        ob.data.transform(Matrix.Translation(-Vector(pivot)));ob.location=pivot;ob.rotation_mode='AXIS_ANGLE';ob.rotation_axis_angle=(0,*axis)
        ob.driver_add('rotation_axis_angle',0).driver.expression=f'frame*{hydraulics.OMEGA/24:.9f}'
    for mat,frames,speed in [('town/current',1,.95/2.80),('town/millwater',1,.98/2.15),('nodes/forge/plume',8,7),('nodes/forge/hearth_fire',4,7)]:
        m=bpy.data.materials.get(mat)
        if not m:continue
        nodes=m.node_tree.nodes;links=m.node_tree.links;tex=next(n for n in nodes if n.type=='TEX_IMAGE')
        uv=nodes.new('ShaderNodeTexCoord');mp=nodes.new('ShaderNodeMapping');mp.inputs['Scale'].default_value=(1./frames,1,1)
        links.new(uv.outputs['UV'],mp.inputs[0]);links.new(mp.outputs[0],tex.inputs[0])
        mp.inputs['Location'].driver_add('default_value',0 if frames>1 else 1).driver.expression=(f'(floor(frame*{speed}/24)%{frames})/{frames}' if frames>1 else f'frame*{speed/24}')
    for im in bpy.data.images:
        if im.source=='FILE' and not im.packed_file:im.pack()
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            area.spaces.active.region_3d.view_perspective='CAMERA';area.spaces.active.shading.color_type='TEXTURE';area.spaces.active.overlay.show_overlays=False
    scene['map_id']=site;scene['world_metres']=True;scene.frame_set(1);bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Models'/(NAMES[site]+'.blend')),compress=True)
points=[];triangles=[];batches=defaultdict(list)
for site in ORDER:
    bpy.ops.wm.read_factory_settings(use_empty=True);bake.MAT.clear();objects={}
    for group,faces in chunks.pop(site).items():
        fs=[]
        for mat,vs in faces:
            # Clipping at a corner occasionally inserts the same endpoint twice.
            ps=[v for k,v in enumerate(vs) if math.dist(v[:3],vs[k-1][:3])>1.e-6]
            if len(ps)>2:fs.append((mat,[v[:3] for v in ps],[v[3:] for v in ps]))
        if not fs:continue
        obj=bake.geometry_object(group,fs);objects[group]=obj
        roof=2 if ((site=='forge' and group.startswith('03 ')) or (site=='south' and group.startswith(('92 ','93 '))) or (site=='barn' and group.startswith('103 '))) else 0
        for f,(m,ps,uv) in zip(obj.data.polygons,fs):
            ai='Rotor' in group
            pools=batches[(site,m,ai,roof)]
            if not pools or len(pools[-1][0])+len(ps)>62800:pools.append(([],[]))
            vbuf,ibuf=pools[-1];idx=len(vbuf);n=bake.game(f.normal)
            vbuf.extend([(*bake.game(v),*n,*t) for v,t in zip(ps,uv)])
            for k in range(1,len(ps)-1):ibuf.extend((idx,idx+k,idx+k+1))
            if m in bake.NOCAST or ai or group.startswith('90 '):continue
            idx=len(points);points.extend(ps);triangles.extend((idx,idx+k,idx+k+1) for k in range(1,len(ps)-1))
    editor(site,objects);print('Packed',NAMES[site],len(objects),flush=True)
# One tree for all vertex contact shading and the directional shadow atlas.
from mathutils.bvhtree import BVHTree
tree=BVHTree.FromPolygons(points,triangles,all_triangles=True)
cache={}
def shade(v):
    key=tuple(round(a*80) for a in v[:6])
    if key not in cache:
        pt=Vector((v[0],-v[2],v[1]));n=Vector((v[3],-v[5],v[4])).normalized();side=n.cross(Vector((0,0,1)) if abs(n.z)<.88 else Vector((0,1,0))).normalized();up=n.cross(side)
        ao=0
        for x,y,z in ((.48,.36,.80),(-.72,.23,.66),(.22,-.81,.54),(.19,.78,.60)):
            h=tree.ray_cast(pt+n*.047,(n*z+side*x+up*y).normalized(),1.95)[3]
            if h is not None:ao+=1.-h/1.95
        cache[key]=1.-.145*ao
    return cache[key]
manifest=[]
with (out/'stage.mesh').open('wb') as fp:
    for (site,mat,rotor,roof),pools in sorted(batches.items()):
        for vs,ids in pools:
            item=dict(material=mat,site=site,offset=fp.tell(),vertices=len(vs),indices=len(ids))
            if rotor:item.update(pivot=bake.game(pivot),speed=hydraulics.OMEGA,axis=bake.game(axis))
            if roof:item['cutaway']=roof
            manifest.append(item)
            if not rotor and mat not in bake.NOCAST:
                for i,v in enumerate(vs):
                    ao=shade(v);vs[i]=(*v[:3],*(a*ao for a in v[3:6]),*v[6:])
            fp.write(np.asarray(vs,dtype='<f4').tobytes());fp.write(np.asarray(ids,dtype='<u2').tobytes())
print('Baking directional depth',flush=True);bake.lightmaps(points,triangles,out)
all_lamps=list({tuple(round(z,3) for z in l):l for ll in lamps.values() for l in ll}.values())
def gamelamp(l):return (*bake.game(l[:3]),l[3])
market=json.loads((ROOT/'Assets/market.json').read_text('utf8'));enc=market['encounter']
enc['feet']=local('market',*enc['feet'])[:2];enc['battle_focus']=local('market',*enc['battle_focus'])
meta=dict(format=3,batches=manifest,light=dict(atlas_span=bake.SPAN,depth_range=bake.RANGE,atlas_size=bake.DEPTH_SIZE,key=bake.game(bake.KEY),u=bake.game(bake.U),v=bake.game(bake.V)),fires=[gamelamp(l) for l in all_lamps[:2]],lights=[gamelamp(l) for l in all_lamps],encounter=enc,walk_surfaces=[],camera=dict(yaw_deg=0,pitch_deg=24.,distance=25.5,focus=[0,0,1.4]),resolved_faces=fixed)
(out/'stage.json').write_text(json.dumps(meta,separators=(',',':')),'utf8')
print('Built',len(manifest),'batches,',sum(b['indices']//3 for b in manifest),'triangles',flush=True)

