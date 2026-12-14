"""Convex face clipping keeps the interpolated pixel UVs on every new vertex."""
from collections import defaultdict
import math
from mathutils import Vector

def clip(poly, dist, eps=0.):
    if not poly:return []
    out=[];a=poly[-1];d=dist(a)-eps
    for b in poly:
        e=dist(b)-eps
        if (e>=0)!=(d>=0):
            t=d/(d-e);out.append(tuple(x+(y-x)*t for x,y in zip(a,b)))
        if e>=0:out.append(b)
        a=b;d=e
    return out

def rectangle(vs,l,b,r,t,inside):
    result=[];candidate=vs
    for axis,sign,at in [(0,1,l),(0,-1,-r),(1,1,b),(1,-1,-t)]:
        if len(candidate)<3:break
        if not inside:
            outer=clip(candidate,lambda v:at-sign*v[axis])
            if len(outer)>=3:result.append(outer)
        candidate=clip(candidate,lambda v:sign*v[axis]-at)
    return ([candidate] if len(candidate)>=3 else []) if inside else result

def signed_area(p,i,j):
    a=p[-1];total=0.
    for b in p:
        total+=a[i]*b[j]-a[j]*b[i];a=b
    return total*.5

def border(vs,i,j):
    sign=1 if signed_area(vs,i,j)>=0 else -1
    return [(sign*(b[i]-a[i]),sign*(b[j]-a[j]),a[i],a[j]) for a,b in zip(vs,vs[1:]+vs[:1])]

def subtract(p,edges,i,j):
    inter=p
    def dist(edge,v):
        dx,dy,x,y=edge
        return dx*(v[j]-y)-dy*(v[i]-x)
    for e in edges:
        inter=clip(inter,lambda v:dist(e,v))
        if len(inter)<3:return [p]
    if abs(signed_area(inter,i,j))<.000001:return [p]
    if abs(abs(signed_area(inter,i,j))-abs(signed_area(p,i,j)))<.000001:return []
    inner=p;out=[]
    for e in edges:
        part=clip(inner,lambda v:-dist(e,v))
        if len(part)>=3 and abs(signed_area(part,i,j))>1.e-7:out.append(part)
        inner=clip(inner,lambda v:dist(e,v))
        if len(inner)<3:break
    return out

def clean(chunks,masked):
    entries=[];counts=defaultdict(int)
    for site,groups in chunks.items():
        for group,faces in groups.items():
            for mat,vs in faces:
                if len(vs)<3:continue
                a=Vector(vs[0][:3]);n=Vector((0.,0.,0.))
                for k in range(1,len(vs)-1):n+=(Vector(vs[k][:3])-a).cross(Vector(vs[k+1][:3])-a)
                if n.length_squared<1e-13:continue
                n.normalize();ax=max(range(3),key=lambda k:abs(n[k]))
                if n[ax]<0:n.negate()
                i,j=((1,2),(2,0),(0,1))[ax]
                key=tuple(round(n[k]*3500) for k in range(3))+(round(n.dot(a)*1600),)
                # Opaque dress stones own their bed. Intentional transparent
                # decals and moving parts are on distinct, physically offset planes.
                moving=('Rotor' in group)
                if mat in masked or moving:key=(key,group,mat)
                area=abs(signed_area(vs,i,j))
                entries.append((area,site,group,mat,key,i,j,vs))
    occupied=defaultdict(lambda:defaultdict(list));edges=[];cleaned={site:defaultdict(list) for site in chunks}
    for _,site,g,mat,key,i,j,vs in sorted(entries,key=lambda e:e[0]):
        grid=occupied[key];xmin=min(v[i] for v in vs);xmax=max(v[i] for v in vs);ymin=min(v[j] for v in vs);ymax=max(v[j] for v in vs)
        cells=[(u,v) for u in range(math.floor(xmin/2),math.floor(xmax/2)+1) for v in range(math.floor(ymin/2),math.floor(ymax/2)+1)]
        parts=[vs]
        for index in set(index for cell in cells for index in grid[cell]):
            x0,y0,x1,y1,ed=edges[index]
            if min(x1,xmax)-max(x0,xmin)<.00001 or min(y1,ymax)-max(y0,ymin)<.00001:continue
            parts=[piece for sub in parts for piece in subtract(sub,ed,i,j)]
            if not parts:break
        if len(parts)!=1 or parts[0] is not vs:counts[site]+=1
        if not parts:continue
        for part in parts:cleaned[site][g].append((mat,part))
        index=len(edges);edges.append((xmin,ymin,xmax,ymax,border(vs,i,j)))
        for cell in cells:grid[cell].append(index)
    return cleaned,dict(counts)

