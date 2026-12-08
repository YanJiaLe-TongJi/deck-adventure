"""A single surveyed river section, shared by the west abutment and the garrison terrace."""
import math
from collections import defaultdict
from functools import lru_cache
from catchment import banks
from surface import rectangle,signed_area
from north_plan import COURT
import north_grade as grade

L,B,R,T=(-4.6,22.08,46.85,57.90)
ROCK='road/gneiss'
WET='road/wet_lip'
ATLAS='town/north_lanes'

def ramp(y):
    return 2.46+(COURT-2.46)*grade.ease((y-B)/(29.75-B))

def fraction(v,a,b):
    return grade.ease((v-a)/(b-a))

def replace_river_section(chunks,floors,ground,deck_tree):
    from north_ground import tree,ray,owner
    old=tree(ground)
    @lru_cache(None)
    def prior(x,y):
        return ray(old,x,y)
    def west_height(x,y):
        h=prior(x,y)
        if h is None:h=grade.sculpt(x,y,1.2)
        d,z=grade.section(round(x,5),round(y,5))
        w=grade.ease(1-max(0.,d)/3.)
        return h+(z-h)*w if d<3. else h
    def east_height(x,y):
        oldz=prior(x,y)
        if oldz is None:oldz=2.46
        full=ramp(y)
        strength=fraction(y,T,T-7.0)*fraction(x,R,R-2.5)
        if y>B and y<25 and x>43:
            from stock_land import surface
            oldz+=(surface(x,B)-oldz)*(1-fraction(y,B,25.0))
        return oldz+(full-oldz)*strength

    # Remove the original terrain inside the work boundary. Source triangles on both
    # sides use their interpolated UVs outside the trench. Keep vertical cliff faces
    # from the old southern terrace only to the south of the new cut.
    for site,groups in chunks.items():
        for label,faces in list(groups.items()):
            if label.startswith(('60 Joined east bank / Guard terrace','22 ')):
                groups[label]=[(m,v) for m,face in faces for v in rectangle(face,L,B,R,T,False)
                               if len(v)>=3] if any(any(L<p[0]<R and B<p[1]<T for p in vs) for m,vs in faces) else faces

    boundary=defaultdict(list)
    def save_boundary(face):
        for a,b in zip(face,face[1:]+face[:1]):
            for axis,side in [(0,L),(0,R),(1,B),(1,T)]:
                if abs(a[axis]-side)<.00001 and abs(b[axis]-side)<.00001 and abs(a[1-axis]-b[1-axis])>.00001:
                    boundary[axis,side].append((a,b))
    for site,faces in floors.items():
        keep=[]
        for m,face in faces:
            if max(v[0] for v in face)<=L or min(v[0] for v in face)>=R or max(v[1] for v in face)<=B or min(v[1] for v in face)>=T:
                keep.append((m,face));continue
            for v in rectangle(face,L,B,R,T,False):
                if abs(signed_area(v,0,1))>1e-8:
                    save_boundary(v);keep.extend((m,[v[0],v[j],v[j+1]]) for j in range(1,len(v)-1))
        floors[site]=keep
    # A face exactly on a construction station can have been kept instead of clipped.
    for faces in floors.values():
        for m,face in faces:save_boundary(face)
    for groups in chunks.values():
        for label,faces in groups.items():
            if label.startswith(('01 ','22 ','60 ','176 ','178 ')):
                for m,face in faces:
                    if max(v[1] for v in face)>=B-.001 and min(v[1] for v in face)<=B+.001:save_boundary(face)

    def add(tri,m,region=None):
        x,y,z=tri[0]
        if m==ATLAS: coords=[grade.uv(a,b) for a,b,_ in tri]
        elif m=='setts':coords=[(a/2.12,-b/2.12) for a,b,_ in tri]
        else:
            a,b,c=tri
            normal=((b[1]-a[1])*(c[2]-a[2])-(b[2]-a[2])*(c[1]-a[1]),
                    (b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2]),
                    (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]))
            direction=max(range(3),key=lambda i:abs(normal[i]))
            ij=((1,2),(0,2),(0,1))[direction]
            coords=[(v[ij[0]]/2.67,-v[ij[1]]/2.67) for v in tri]
        poly=[(*v,*uv) for v,uv in zip(tri,coords)]
        site=region or owner(sum(v[0] for v in tri)/3,sum(v[1] for v in tri)/3)
        floors[site].append((m,poly))
    def hrow(y):
        east,west=banks(y)
        atbridge=fraction(y,27.3,30.86)*fraction(y,39.8,35.10)
        eastlip=(1-atbridge)*(east+1.05)+atbridge*18.60
        eastlip+= (6.1-eastlip)*(1-fraction(y,B,29.0))
        westlip=west-1.25
        if y>46.0:
            westlip=max(westlip,westlip+(6.65+.24*(y-48)-westlip)*fraction(y,46.,48.))
        # West shoulder splits at the north end for the two alpine paths.
        bridge_lip=-.60+2.72*fraction(y,34.25,35.10)
        westlip=(1-atbridge)*westlip+atbridge*bridge_lip
        # The two sides meet the original water polygon below its visible surface.
        if y>48.:
            # The upper cataract occupies the central valley. Its bed comes up
            # at the foot of each waterfall; keep the underlying channel submerged.
            eastlip=max(eastlip,east+.8)
        wtoe=max(westlip+.74,west+.45)
        etoe=min(eastlip-.74,east-.48)
        def wz(x):
            return west_height(x,y)
        wl=wz(westlip)
        wl+=atbridge*(COURT-wl)
        el=east_height(eastlip,y)
        rows=[];material=[]
        def push(x,z,mat):
            rows.append((x,y,z));material.append(mat)
        def shelf(a,b,n,func,mat):
            for i in range(n+1):
                if i==0 and rows:continue
                x=a+(b-a)*i/n;push(x,func(x),mat)
        def wtop(x):
            h=wz(x)
            back=grade.ease(1-(westlip-x)/1.68)
            if westlip-x>0:back*=fraction(x,L,L+.7)
            return h+(wl-h)*back
        shelf(L,westlip,18,wtop,ATLAS)
        def rock(tox,fromz,toz,split,side):
            fromx=rows[-1][0]
            for i in range(1,split+1):
                f=i/split
                ledge=.21*math.sin(f*math.pi)*math.sin(y*1.14+f*7+side)
                push(fromx+(tox-fromx)*f,fromz+(toz-fromz)*f+ledge,ROCK if (fromz+toz)/2>-.8 else WET)
        rock(wtoe,wl,-2.0,5,1)
        shelf(wtoe,etoe,9,lambda x:-2.0-.9*math.sin(math.pi*(x-wtoe)/(etoe-wtoe)),WET)
        rock(eastlip,-2.0,el,5,-1)
        shelf(eastlip,R,55,lambda x:east_height(x,y),ATLAS)
        # The masonry deck owns the entire crown. Recess the supporting rock up to
        # its soffit inside the footprint, preserving an actual contact at each sill.
        return rows,material
    ys=sorted({B,T,30.86,35.10,29.75,34.25,*[n*.32 for n in range(math.ceil(B/.32),math.ceil(T/.32))]})
    edge_lines=defaultdict(list)
    last=None
    for y in ys:
        row,materials=hrow(y)
        if last:
            for j in range(len(row)-1):
                face=[last[j],last[j+1],row[j+1],row[j]];m=materials[j+1]
                # Clip on the underside of the bridge. The bridge already supplies all top faces here.
                for t in ([face[0],face[1],face[2]],[face[0],face[2],face[3]]):
                    if min(v[1] for v in t)>=30.86-1e-6 and max(v[1] for v in t)<=35.10+1e-6 and max(v[0] for v in t)>-.60 and min(v[0] for v in t)<18.60:
                        outside=rectangle(t,*grade.DECK,False);inside=rectangle(t,*grade.DECK,True)
                        for part in outside:
                            for i in range(1,len(part)-1):
                                tri=[part[0],part[i],part[i+1]]
                                if abs(signed_area(tri,0,1))>1e-8:add(tri,m)
                        for part in inside:
                            for i in range(1,len(part)-1):
                                tri=[(x,y,min(z,COURT-.30)) for x,y,z in (part[0],part[i],part[i+1])]
                                if abs(signed_area(tri,0,1))>1e-8:add(tri,m)
                    else:add(t,m)
            for k,side in [(0,L),(-1,R)]:edge_lines[0,side].append((last[k],row[k]))
        if y in (B,T):edge_lines[1,y]=list(zip(row,row[1:]))
        last=row
    # Connect the exact old and new silhouettes. Split both polylines at every
    # station of their common edge; a long triangle must not skip the old rim's corners.
    for (axis,side),edges in edge_lines.items():
        other=1-axis
        for a,b in edges:
            lo,hi=sorted((a[other],b[other]))
            if hi-lo<1.e-8:continue
            signd=-1 if (axis,side) in ((0,L),(1,T)) else 1
            spans=[];keys={lo,hi}
            for u,v in boundary[axis,side]:
                s,e=sorted((u[other],v[other]));left=max(lo,s);right=min(hi,e)
                if right-left>1e-7:spans.append((u,v,s,e));keys.update((left,right))
            keys=sorted(keys)
            def at(p,r,k):
                f=(k-p[other])/(r[other]-p[other])
                return tuple(p[i]+f*(r[i]-p[i]) for i in range(3))
            for k,h in zip(keys,keys[1:]):
                if h-k<1e-7:continue
                near=[(u,v) for u,v,s,e in spans if s<=(k+h)/2<=e]
                v0,v1=at(a,b,k),at(a,b,h)
                if near:
                    u,v=max(near,key=lambda e:at(*e,(k+h)/2)[2])
                    u0,u1=at(u,v,k),at(u,v,h)
                else:u0,u1=(*v0[:2],-5.65),(*v1[:2],-5.65)
                if max(abs(v0[2]-u0[2]),abs(v1[2]-u1[2]))<.0001:continue
                ps=[v0,v1,u1,u0];ps=ps if signd>0 else ps[::-1]
                for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):add(tri,ROCK)
    return [face for faces in floors.values() for m,face in faces if abs(signed_area(face,0,1))>1e-8]

