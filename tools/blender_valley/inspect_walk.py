"""Trace a standing traveler's center through the four authored approaches in the saved model."""
import json
import math
import sys
from pathlib import Path

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here))
import build
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from plan import LINKS,ROUTES,uv


def inspect():
    bpy.ops.wm.open_mainfile(filepath=str(build.BLEND))
    scene=bpy.context.scene;deps=bpy.context.evaluated_depsgraph_get()
    base=BVHTree.FromObject(bpy.data.objects['Valley relief • solid cutaway'],deps)
    paths={(a,b):p for a,b,w,p in LINKS}
    bridge_names={'bridge_foot':'Mill bridge • stone barrel vault','lower_bridge':'Timber crossing • lower_bridge',
                  'west_steps':'Timber crossing • west_steps'}
    def floor(p,bridge):
        pos=Vector((p.x,p.y,80));down=Vector((0,0,-1));height=base.ray_cast(pos,down,120)[0].z
        if bridge:
            hit,pt,_,_=bridge.ray_cast(bridge.matrix_world.inverted()@pos,down)
            if hit:height=max(height,(bridge.matrix_world@pt).z)
        return Vector((p.x,p.y,height+1.18))
    reports={}
    for r,nodes in ROUTES.items():
        obstacles=[];dist=0
        for a,b in zip(nodes,nodes[1:]):
            p=paths[a,b];bridge=bpy.data.objects.get(bridge_names.get(a,''));n=math.ceil(p.length/.35)
            start=floor(p.interpolate(0),bridge)
            for i in range(1,n+1):
                end=floor(p.interpolate(i/n,normalized=True),bridge);v=end-start
                hit,pt,_,_,ob,_=scene.ray_cast(deps,start,v.normalized(),distance=v.length)
                if hit:
                    desc=f'{a} — {b} / {ob.name}'
                    if desc not in obstacles:obstacles.append(desc)
                    print('Intersection',r,a,b,tuple(round(q,1) for q in uv(pt.x,pt.y)),round(start.z,2),round(end.z,2),round(pt.z,2))
                dist+=v.length;start=end
        reports[r]={'length_m':round(dist,1),'hits':obstacles}
    print('VALLEY WALK',json.dumps(reports,ensure_ascii=True))
    (build.OUT/'walk-survey.json').write_text(json.dumps(reports,ensure_ascii=False,indent=2),encoding='utf8')
    if any(route['hits'] for route in reports.values()):raise RuntimeError('A modeled obstacle intersects a surveyed route')


if __name__=='__main__':inspect()
