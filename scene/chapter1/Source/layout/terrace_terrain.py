"""Regrade surveyed receiver faces, preserving the actual surface outside each cut."""
import math
from collections import defaultdict
from surface import clip,rectangle,border,subtract,signed_area
import terrace_plan as plan
from terrace_survey import source,X0,Y0,X1,Y1
MAT='town/terrace_lanes'
GROUP='147 West bank / Joined mill yard, hillside lanes and residential shelves'
def edges(lo,hi,extra):
    return sorted({lo,hi,*[i*.60 for i in range(math.ceil(lo/.60),math.floor(hi/.60)+1)],*[v for v in extra if lo<v<hi]})
def strips(ps,lines,axis):
    lo=min(v[axis] for v in ps);hi=max(v[axis] for v in ps)
    for a,b in zip(lines,lines[1:]):
        if b<=lo+1e-7 or a>=hi-1e-7:continue
        sub=clip(clip(ps,lambda p:p[axis]-a),lambda p:b-p[axis])
        if len(sub)>=3:yield sub
RECEIVER=None
def floor_at(x,y):
    co=RECEIVER.ray_cast((x,y,24.),(0.,0.,-1.),48.)[0]
    if co is None:raise ValueError(('Outside surveyed hillside',x,y))
    return co.z

def rebuild(chunks):
    xs=[-18.90,-18.35];ys=[-4.12,-1.04,-20.0]
    stair=[]
    for cx,foot,w,run,lo,rise,n in plan.STAIRS.values():
        xs.extend([cx-w/2,cx+w/2]);ys.extend([foot,foot+n*run])
        stair.append((cx-w/2,foot,cx+w/2,foot+n*run))
    xs=edges(X0,X1,xs);ys=edges(Y0,Y1,ys)
    ring=[(-16.65+10.10*math.cos(i*math.tau/96),19.+10.10*math.sin(i*math.tau/96)) for i in range(96)]
    disk=border(ring,0,1)
    roofs=defaultdict(list);height_faces=[]
    for site,groups in chunks.items():
        for group,faces in list(groups.items()):
            if not source(site,group):continue
            keep=[]
            for mat,vs in faces:
                if max(p[0] for p in vs)<=X0 or min(p[0] for p in vs)>=X1 or max(p[1] for p in vs)<=Y0 or min(p[1] for p in vs)>=Y1:
                    keep.append((mat,vs));continue
                inside=rectangle(vs,X0,Y0,X1,Y1,True)
                if not inside or abs(signed_area(vs,0,1))<1e-7:
                    keep.append((mat,vs));continue
                keep.extend((mat,ps) for ps in rectangle(vs,X0,Y0,X1,Y1,False))
                for piece in inside:
                    for stripe in strips(piece,xs,0):
                        for cell in strips(stripe,ys,1):
                            if abs(signed_area(cell,0,1))<1.e-7:continue
                            x=sum(p[0] for p in cell)/len(cell);y=sum(p[1] for p in cell)/len(cell)
                            if any(a<x<c and b<y<d for a,b,c,d in stair):continue
                            if -18.90<x<-18.35 and -4.12<y<-1.04:continue
                            west_port=-28.6<x<-24.8 and 14.0<y<17.4
                            parts=subtract(cell,disk,0,1) if west_port else [cell]
                            owner=('homes' if x < -28.0 and y>-16 or (west_port and x<-26.1) else 'wheel' if y>-18.9 and y<0 and x>=-28. and x<-12.3 else site)
                            for ps in parts:
                                verts=[]
                                for a,b,z,*_ in ps:
                                    h=plan.deform(a,b,z)
                                    if west_port and abs(math.hypot(a+16.65,b-19)-10.1)<.053:h=3.
                                    if abs(a+18.9)<.0001 and -4.121<b<-1.039:h=.48
                                    verts.append((a,b,h,(a+49)/40.,(22-b)/48.))
                                for j in range(1,len(verts)-1):
                                    tri=[verts[0],verts[j],verts[j+1]]
                                    if abs(signed_area(tri,0,1))<1.e-7:continue
                                    roofs[owner].append((MAT,tri))
                                    # Do not project existing bridge/plaza characters through their decks.
                                    if not plan.in_disc(x,y) and not plan.bridge_cap(x,y):height_faces.append([p[:3] for p in tri])
            groups[group]=keep
    for owner,fs in roofs.items():chunks[owner][GROUP].extend(fs)
    from mathutils.bvhtree import BVHTree
    global RECEIVER
    vertices=[p for tri in height_faces for p in tri]
    RECEIVER=BVHTree.FromPolygons(vertices,[(i,i+1,i+2) for i in range(0,len(vertices),3)],all_triangles=True)
    return height_faces

