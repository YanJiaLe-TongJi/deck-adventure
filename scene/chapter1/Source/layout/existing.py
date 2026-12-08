"""Extract each original building once, clip land ownership and retain its authored UVs."""
import bpy, math
import east_bank
from collections import defaultdict
from mathutils import Vector,geometry
from mathutils.bvhtree import BVHTree
from surface import clip,rectangle
from layout import ROOT,ORIGINS,NAMES
original_rock=None

def civic_grade(x,y,z):
    # Shoulder of the river rock grades into the foundations of the civic terrace.
    radial=math.hypot(x+16.65,y-19.)
    d=max(0.,radial-10.40)
    h=2.71+.47*d+.063*d*d
    d=math.hypot(max(-23.3-x,0.,x+8.9),max(30.1-y,0.,y-43.2))
    land=min(z,h,3.52+.39*d+.075*d*d)
    # Cut the two graded roads into the original hillside including the shoulders.
    if -23<x<-2 and 7.1<y<35.6:
        from layout import LINES
        paths=[(LINES['sTop','high_chapel'],(3.015,3.05,3.16,3.23,3.38,3.59,3.78,3.90),1.12),
            ([(-18.35,27.58),(-18.02,29.44),(-17.86,31.12),(-17.70,32.87),(-17.67,33.58)],(3.021,3.15,3.45,3.90,3.91),1.65)]
        for pts,levels,width in paths:
            for i,(a,b) in enumerate(zip(pts,pts[1:])):
                dx=b[0]-a[0];dy=b[1]-a[1];t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
                gap=max(0.,math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)-width)
                bed=levels[i]+(levels[i+1]-levels[i])*t-.27
                land=min(land,bed+gap*.43+gap*gap*.13)
    if y>46:
        fade=min(1.,(y-46)/20)
        land-=fade*fade*(5.2+1.2*math.sin(x*.16+y*.10))
    return land

def triangulate(poly):
    if len(poly)<=3:return [poly]
    points=[Vector(v[:3]) for v in poly]
    n=geometry.normal(points);idx=max(range(3),key=lambda k:abs(n[k]))
    i,j=((1,2),(2,0),(0,1))[idx];turns=set()
    for k in range(len(poly)):
        a,b,c=poly[k-2],poly[k-1],poly[k]
        v=(b[i]-a[i])*(c[j]-b[j])-(b[j]-a[j])*(c[i]-b[i])
        if abs(v)>1e-8:turns.add(v>0)
    if len(turns)<2:return [poly]
    return [[poly[k] for k in t] for t in geometry.tessellate_polygon([points])]

def rocky(poly):
    stack=[t for p in triangulate(poly) for t in ([p] if len(p)==3 else [[p[0],p[i],p[i+1]] for i in range(1,len(p)-1)])]
    while stack:
        vs=stack.pop();pairs=[(i,(i+1)%3) for i in range(3)]
        i,j=max(pairs,key=lambda k:math.dist(vs[k[0]][:2],vs[k[1]][:2]))
        if math.dist(vs[i][:2],vs[j][:2])>2.1 and max(v[1] for v in vs)>1.1 and min(v[1] for v in vs)<49 and min(v[0] for v in vs)<-4:
            mid=tuple((a+b)/2 for a,b in zip(vs[i],vs[j]));k=3-i-j
            stack.extend([[vs[i],mid,vs[k]],[mid,vs[j],vs[k]]]);continue
        yield [(x,y,civic_grade(x,y,z),u,v) for x,y,z,u,v in vs]

def collect(site):
    global original_rock
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source/inputs'/(NAMES[site]+'.blend')))
    origins=ORIGINS[site];out=defaultdict(list)
    for obj in bpy.context.scene.objects:
        if obj.type!='MESH':continue
        coll=obj.users_collection[0].name;k=coll[:2];name=obj.name
        if site=='forge' and k not in ('01','02','03','04','05','06','07','08','09','11','12','20','21','22','23','24'):continue
        if site=='post' and k not in ('01','02','03','04','05','06','07','08','09','10','11','12','14'):continue
        if site=='bridge' and k not in ('30','31','32','51'):continue
        if site=='sTop' and k not in ('40','41','42','43','44','48'):continue
        if site=='market' and (coll in ('Distance','Actors') or name.startswith('High street')):continue
        if site=='market' and name in ('War-scarred approach','South gate approach piers'):continue
        if site=='post' and name=='Alpine horizon':continue
        if site=='forge' and name=='Distant winter skyline':continue
        extra=4.60 if site=='market' and name=='West alley' else 0.
        delta=Vector((origins[0],origins[1]+extra,origins[2]))
        if site=='bridge' and k=='51':delta+=Vector((-.10,-1.90,.52))
        if site=='post' and name=='Foreground spruce and broken fence':
            delta+=Vector((6.35,1.15,.28))
        if site=='post' and k in ('04','05','06','09'):
            from watch_access import SHIFT
            delta+=Vector(SHIFT)
        mesh=obj.data
        pts=[tuple(obj.matrix_world@v.co+delta) for v in mesh.vertices]
        if site=='forge' and k=='22':
            original_rock=BVHTree.FromPolygons(pts,[list(f.vertices) for f in mesh.polygons])
        uv=mesh.uv_layers.active.data
        for f in mesh.polygons:
            mat=obj.material_slots[f.material_index].name
            vs=[pts[mesh.loops[i].vertex_index]+(uv[i].uv.x,1-uv[i].uv.y) for i in f.loop_indices]
            if any(not math.isfinite(t) for v in vs for t in v):continue
            faces=[vs];cx=sum(v[0] for v in vs)/len(vs);cy=sum(v[1] for v in vs)/len(vs)
            if site=='forge':
                if k=='01' and 'Cobble' in name:continue
                if k=='20' and mat=='road/causeway':continue
                if k=='20' and 'curb' in name:
                    rx=cx-7.77;ry=cy-8.46;station=.8*rx+.6*ry
                    from joins import lane_l
                    if -.6*rx+.8*ry<lane_l(station):continue
                if mat=='nodes/forge/run':
                    mat='town/current';flow=[(x,y,z,x/2.56,-y/2.80) for x,y,z,u,v in vs]
                    faces=[clip(flow,lambda v:v[1]+4.58),clip(flow,lambda v:-6.43-v[1])]
                elif k=='01' and mat=='road/fall' and -6.5<cy<-4.5:continue
                elif mat=='nodes/forge/foam' and cy<-3:continue
                elif k=='22':
                    # A new alluvial apron reaches under the water instead of
                    # leaving the former rectangular mill bench in the river.
                    faces=[r for p in rectangle(vs,-26.1,-15.75,-8.48,-1.04,False) for r in rocky(p)]
                elif k in ('23','24'):
                    if -45<cx<-12.1 and -20<cy<20.6:
                        from terrace_plan import influence
                        if influence(round(cx,4),round(cy,4))[0]>.13:continue
                    if -26.25<cx<-8.45 and -15.78<cy<-1.00:continue
                    if civic_grade(cx,cy,min(p[2] for p in vs))<min(p[2] for p in vs)-.10:continue
            elif site=='post' and name=='Lower market road':
                continue
            elif site=='post' and mat=='nodes/post/yard':
                mat=east_bank.MAT
                faces=[[(x,y,z,*east_bank.uv(x,y)) for x,y,z,u,v in vs]]
            elif site=='market' and name=='North alley landing':
                faces=[clip(vs,lambda p:3.15-p[1])]
                if mat=='setts':
                    mat=east_bank.MAT
                    faces=[[(x,y,z,*east_bank.uv(x,y)) for x,y,z,u,v in ps] for ps in faces]
            elif site=='sTop' and (k=='42' or k=='43'):
                faces=[clip(vs,lambda p:9.59-p[1])]
            elif site=='market' and coll=='Ground':
                if name=='Market paving' and mat=='setts':continue
                faces=rectangle(vs,12.30,-19.3,37.0,6.41,True)
                # The burnt paving is a genuine transparent decal above all
                # paving. Make its depth deterministic all the way to the horizon.
                if mat=='raid_ground':faces=[[(x,y,.524,u,v) for x,y,z,u,v in vlist] for vlist in faces]
            if site=='forge' and k=='22':
                faces=[clip(piece,lambda p:p[1]+20) for piece in faces]
            for poly in faces:
                if len(poly)>=3:
                    for piece in triangulate(poly):out[coll+' / '+name].append((mat,piece))
    return out

