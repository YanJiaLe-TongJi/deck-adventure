"""Run in Blender before painting the west terrain if the original forged river bluff changes."""
from pathlib import Path
import sys,json
import bpy
from mathutils import Vector
here=Path(__file__).resolve().parent
sys.path[:0]=[str(here),str(here.parent/'roads'),str(here.parent/'shared')]
from layout import ROOT,ORIGINS
from existing import rocky
from surface import rectangle
bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source/inputs/RiverForge.blend'))
outline=[];legs=[];delta=Vector(ORIGINS['forge'])
for obj in bpy.context.scene.objects:
    if obj.type!='MESH' or not obj.users_collection[0].name.startswith('22'):continue
    mesh=obj.data
    points=[tuple(obj.matrix_world@v.co+delta) for v in mesh.vertices]
    uv=mesh.uv_layers.active.data
    for face in mesh.polygons:
        vs=[points[mesh.loops[i].vertex_index]+(uv[i].uv.x,1-uv[i].uv.y) for i in face.loop_indices]
        if min(p[0] for p in vs)<-48 and min(p[1] for p in vs)<19 and max(p[1] for p in vs)>-20.01:
            outline.extend(rocky(vs))
        if min(p[1] for p in vs)>=-20 or max(p[1] for p in vs)<-20:continue
        mat=obj.material_slots[face.material_index].name
        for poly in (face for part in rectangle(vs,-26.1,-15.75,-8.48,-1.04,False) for face in rocky(part)):
            meet=[]
            for a,b in zip(poly,poly[1:]+poly[:1]):
                if (a[1]<-20)!=(b[1]<-20):
                    t=(-20-a[1])/(b[1]-a[1])
                    meet.append([round(a[k]+(b[k]-a[k])*t,6) for k in (0,2,3,4)])
            if len(meet)==2 and abs(meet[0][0]-meet[1][0])>1e-5:legs.append([mat,*sorted(meet)])
legs.sort(key=lambda row:row[1][0])
assert legs and legs[0][1][0]<-45 and legs[-1][2][0]>-11
path=here/'west-crest.json';data=json.dumps(legs,separators=(',',':'))
if not path.exists() or path.read_text()!=data:path.write_text(data,'utf8')
print('Measured',len(legs),'original rock segments')


# Extend the western return to the same actual boundary. Include every original
# vertex station so interpolation along the edge is exact even at a turn.
stations=sorted({-20.,18.}|{round(v[1],6) for poly in outline for v in poly if -20<v[1]<18}|set(range(-19,18)))
edge=[]
for y in stations:
    hits=[]
    for poly in outline:
        for a,b in zip(poly,poly[1:]+poly[:1]):
            if min(a[1],b[1])-1.e-6<=y<=max(a[1],b[1])+1.e-6 and abs(b[1]-a[1])>1.e-8:
                t=max(0,min(1,(y-a[1])/(b[1]-a[1])))
                hits.append((a[0]+t*(b[0]-a[0]),a[2]+t*(b[2]-a[2])))
    if not hits:continue
    x=min(v[0] for v in hits);z=max(h for u,h in hits if abs(u-x)<1.e-4)
    if edge and abs(edge[-1][1]-y)<.00002:continue
    edge.append([round(x,6),y,round(z,6)])
assert min(row[0] for row in edge)<-53 and edge[0][1]==-20 and edge[-1][1]==18
(here/'west-return.json').write_text(json.dumps(edge,separators=(',',':')),'utf8')
print('Western return',len(edge),'stations',edge[0],edge[-1])
