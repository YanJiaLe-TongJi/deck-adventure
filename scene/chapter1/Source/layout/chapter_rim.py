"""Trim the unplayable outer scenery at a common boundary and expose a solid rock section."""
import math
from collections import defaultdict
from functools import lru_cache
from surface import clip,signed_area

OUTLINE=[(-24,-65),(-6,-69),(19,-70),(43,-65),(58,-53),(62,-30),(63,-6),(60,26),
         (51,52),(35,76),(21,80),(-8,80),(-28,76),(-34,62),(-40,43),(-45,26),
         (-49,12),(-53,-14),(-52,-36),(-41,-54)]
SEG=list(zip(OUTLINE,OUTLINE[1:]+OUTLINE[:1]))
LABEL='220 Diorama / River-valley rock section'
BASE=-11.60
def finish(chunks,masked):
    planes=[]
    for (a,b),(c,d) in SEG:
        ds=math.hypot(c-a,d-b);planes.append(((b-d)/ds,(c-a)/ds,a,b))
    @lru_cache(160000)
    def signed(x,y):
        return tuple(nx*(x-a)+ny*(y-b) for nx,ny,a,b in planes)
    profiles=defaultdict(list)
    for site,groups in chunks.items():
        for group,fs in list(groups.items()):
            if group.startswith('90 '):
                # These camera-facing paintings stay available to the native explorer.
                groups[group]=[(mat,vs) for mat,vs in fs if mat!='road/frost_verge']
                continue
            kept=[]
            for mat,vs in fs:
                distances=[signed(v[0],v[1]) for v in vs]
                if all(min(d)>.00001 for d in distances):
                    kept.append((mat,vs));continue
                ps=vs;cut=[]
                for i,(nx,ny,a,b) in enumerate(planes):
                    if all(v[i]>.00001 for v in distances):continue
                    if all(v[i]<-.00001 for v in distances):ps=[];break
                    ps=clip(ps,lambda p:nx*(p[0]-a)+ny*(p[1]-b))
                    if len(ps)<3:break
                    cut.append(i)
                if len(ps)<3:continue
                kept.append((mat,ps))
                if mat in masked or abs(signed_area(ps,0,1))<1.e-9:continue
                for i in cut:
                    nx,ny,ox,oy=planes[i]
                    for u,v in zip(ps,ps[1:]+ps[:1]):
                        if max(abs(nx*(pt[0]-ox)+ny*(pt[1]-oy)) for pt in (u,v))>.00005:continue
                        A=ny*(u[0]-ox)-nx*(u[1]-oy);B=ny*(v[0]-ox)-nx*(v[1]-oy)
                        if B<A:A,B=B,A;u,v=v,u
                        if B>A+.00004:profiles[i].append((A,B,u[2],v[2],site))
            groups[group]=kept
    for i,((x,y),(tx,ty)) in enumerate(SEG):
        length=math.hypot(tx-x,ty-y);dx=(tx-x)/length;dy=(ty-y)/length
        spans=profiles[i]
        stations=sorted({0.,length,*[min(length,max(0.,p[j])) for p in spans for j in (0,1)],
                         *[j*.9 for j in range(1,math.ceil(length/.9))]})
        for t,u in zip(stations,stations[1:]):
            if u-t<.00004:continue
            mid=(t+u)*.5;touch=[sp for sp in spans if sp[0]-.00001<mid<sp[1]+.00001]
            def h(sp,k):return sp[2]+(sp[3]-sp[2])*(k-sp[0])/(sp[1]-sp[0])
            if touch:
                sp=max(touch,key=lambda p:h(p,mid));z0,z1=h(sp,t),h(sp,u);site=sp[4]
            else:
                site='high_chapel';z0=z1=BASE+.6
            def pt(k,top,f):
                xx=x+k*dx;yy=y+k*dy;z=top+f*(BASE-top)
                return xx,yy,z,(i*4.62+k)/3.8,-z/3.6
            for v0,v1,mat in [(0.,.25,'road/gneiss'),(.25,.78,'road/gneiss'),(.78,1.,'road/wet_lip')]:
                ps=[pt(t,z0,v0),pt(t,z0,v1),pt(u,z1,v1),pt(u,z1,v0)]
                chunks[site][LABEL].append((mat,ps))
        ps=[(a,b,BASE,a/3.8,-b/3.8) for a,b in [(0,0),(tx,ty),(x,y)]]
        chunks['high_chapel'][LABEL].append(('road/wet_lip',ps))

