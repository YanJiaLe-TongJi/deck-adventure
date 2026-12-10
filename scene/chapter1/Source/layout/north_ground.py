"""Regrade the original two riverbanks, keep the bridge crown and river as independent surfaces."""
import math
from collections import defaultdict
from functools import lru_cache
import numpy as np
from mathutils.bvhtree import BVHTree
from surface import rectangle,signed_area
from terrace_terrain import strips,edges
from stone import *
from layout import ROOT
from field_edges import walk_strip
import north_grade as g
import north_plan as p
from north_bridge import DECK as ZDECK
GROUP='188 Upper catchment / Joined bank, paved crossings and alpine path'
ATLAS='town/north_lanes'
def relevant(k):return k.startswith(('22 ','60 Joined east bank / Paved courts'))
def in_bounds(face,rect):
    l,b,r,t=rect
    return not (max(v[0] for v in face)<=l or min(v[0] for v in face)>=r or max(v[1] for v in face)<=b or min(v[1] for v in face)>=t)
def survey(chunks):
    labels=[];faces=[];ids=[]
    for groups in chunks.values():
        for k,polys in groups.items():
            if not relevant(k):continue
            for mat,vs in polys:
                if not in_bounds(vs,g.RECT) or abs(signed_area(vs,0,1))<.00001:continue
                if mat not in labels:labels.append(mat)
                for j in range(1,len(vs)-1):faces.append([vs[0],vs[j],vs[j+1]]);ids.append(labels.index(mat))
    np.savez_compressed(ROOT/'Source/layout/north-survey.npz',faces=np.array(faces,'f4'),ids=np.array(ids,'u1'),labels=labels)
def tree(tris):
    pts=[v[:3] for tri in tris for v in tri]
    return BVHTree.FromPolygons(pts,[(i,i+1,i+2) for i in range(0,len(pts),3)],all_triangles=True) if pts else None
def ray(obj,x,y):
    if obj is None:return None
    v=obj.ray_cast((x,y,40),(0,0,-1),62)[0]
    return None if v is None else v.z
def water_level(x,y):
    v=ray(water_tree,x,y)
    if v is None:raise ValueError(('upper river channel absent',x,y))
    return v
def owner(x,y):
    if x>13. and y<39:return 'armory'
    if y<36.7:return 'viaduct'
    if (x+6.75)**2+(y-47.13)**2 < (x-4.05)**2+(y-50.35)**2:return 'northgate'
    return 'falls'
@lru_cache(65000)
def land_z(x,y):
    x,y=float(x),float(y)
    if g.distance(x,y,g.DECK)<=.00002:return ZDECK
    if x>5. and x<=38.20 and 11.56<=y<=22.08:return 2.46
    if y<22.08 and x>=30.:
        from stock_land import surface
        return surface(x,y)
    top=ray(existing_deck,x,y);base=ray(land_tree,x,y)
    if top is not None and (base is None or top>base-.008):return top
    if base is not None:return base
    if y<=22.08:return 3.0 if x<0 else 2.46
    raise ValueError(('bare route',x,y))
def physical_road(edge):
    road=p.ROADS[edge];first={('store','armory'):9,('post','armory'):0,('boss','armory'):3,('high_chapel','northgate'):3}.get(edge,0)
    return road,first
def lower_ward_approach():
    from stone import barrier
    walk_strip([(x,y,1.34) for x,y,z in p.approach],land_z)
    # The real tower, stairs, pickets and canvas now stand in the upper courtyard.
    for x,y,w,d in [(35.46,33.69,3.1,3.35),(39.1,34.05,4.45,1.18),(42.0,32.50,9.10,.42),(41.15,36.80,6.68,3.40)]:
        barrier(x,y,w,d)

def paths(site):
    for edge,road in p.ROADS.items():
        if site not in edge:continue
        road,first=physical_road(edge);cut=p.CUT[edge]
        segment=road[first:cut+1] if site==edge[0] else road[cut:]
        width=.66 if edge==('boss','armory') else 1.05
        walk_strip([(x,y,width) for x,y,z in segment],land_z)
        for x,y,z in (segment[0],segment[-1]):
            for j in range(16):
                ps=[(x,y)]+[(x+width*math.cos(i*math.tau/16),y+width*math.sin(i*math.tau/16)) for i in (j,j+1)]
                walk.append([(a,b,land_z(a,b)) for a,b in ps])
def rebuild(chunks):
    global land_tree,existing_deck,water_tree,receivers
    # These provisional backdrops occupied the new playing area, including a forest billboard across the pass.
    for own,groups in chunks.items():
        for label,faces in list(groups.items()):
            if own=='post' and ('Descending forest bank' in label or 'Fir bank' in label):
                groups[label]=[]
            if own in ('forge','high_chapel') and label.startswith(('23 ','24 ','87 ','91 ')):
                groups[label]=[(m,vs) for m,vs in faces if not (sum(p[0] for p in vs)/len(vs)>-16 and sum(p[1] for p in vs)/len(vs)>24.2)]
    existing=[];waters=[]
    for site,groups in chunks.items():
        for k,polys in groups.items():
            for mat,vs in polys:
                if max(v[1] for v in vs)<18:continue
                if k.startswith(('64 Pilgrim walk / Buttressed','80 Bell close / Stone court','70 Circular civic terrace')) and mat in (PAVE,'setts','road/brass_stone','road/deep_slate') or (k.startswith('01 ') and mat in ('road/water','town/current','nodes/forge/river','nodes/forge/water')):
                    dest=waters if k.startswith('01 ') else existing
                    for j in range(1,len(vs)-1):
                        tri=[vs[0],vs[j],vs[j+1]]
                        if abs(signed_area(tri,0,1))>.000001:dest.append(tri)
    existing_deck=tree(existing);water_tree=tree(waters)
    l,b,r,t=g.RECT;dl,db,dr,dt=g.DECK
    xx=edges(l,r,[dl,dr]);yy=edges(b,t,[db,dt])
    ground=[];floors=defaultdict(list)
    for site,groups in chunks.items():
        for label,polys in list(groups.items()):
            if not relevant(label):continue
            keep=[]
            for mat,vs in polys:
                if abs(signed_area(vs,0,1))<.000001 or not in_bounds(vs,g.RECT):keep.append((mat,vs));continue
                keep.extend((mat,ps) for ps in rectangle(vs,*g.RECT,False))
                for part in rectangle(vs,*g.RECT,True):
                    for strip in strips(part,xx,0):
                        for cell in strips(strip,yy,1):
                            if abs(signed_area(cell,0,1))<.0000001:continue
                            mx=sum(v[0] for v in cell)/len(cell);my=sum(v[1] for v in cell)/len(cell)
                            if dl<mx<dr and db<my<dt:
                                # Original bank is solid under both abutments but never competes with the deck.
                                vs2=[(x,y,min(z,ZDECK-.36),u,v) for x,y,z,u,v in cell];m=mat
                            else:
                                vs2=[];m=ATLAS
                                for x,y,z,u,v in cell:
                                    h=g.sculpt(x,y,z);old=ray(existing_deck,x,y)
                                    if old is not None:h=min(h,old-.075)
                                    vs2.append((x,y,h,*g.uv(x,y)))
                            for j in range(1,len(vs2)-1):
                                tri=[vs2[0],vs2[j],vs2[j+1]]
                                if abs(signed_area(tri,0,1))<1e-9:continue
                                floors[owner(mx,my)].append((m,tri));ground.append(tri)
            groups[label]=keep
    from upper_court import replace_river_section
    ground=replace_river_section(chunks,floors,ground,existing_deck)
    for site,fs in floors.items():chunks[site][GROUP].extend(fs)
    land_tree=tree(ground)
    receivers=[[p[:3] for p in tri] for tri in ground]+[[p[:3] for p in tri] for tri in existing if in_bounds(tri,g.RECT)]
    # Keep deep river water under the upstream cataract; the new tongue meets its original altitude.
    return ground

