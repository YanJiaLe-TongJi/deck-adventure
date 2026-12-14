"""Walkability, lane UVs and district interfaces in the delivered game files."""
import json, math, struct, sys
from collections import defaultdict
from pathlib import Path
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'Source/layout'))
import orchard_plan as plan
folder=root/'Assets/nodes/town';assets=root/'Assets'
buf=(folder/'height.bin').read_bytes();W,H,x0,y0,step=struct.unpack_from('<2i3f',buf)
height=np.frombuffer(buf,'<f4',offset=20).reshape(H,W)
walk=np.fromfile(folder/'walk.bin','u1',offset=20).reshape(H,W)
header=json.loads((folder/'stage.json').read_text('utf8'));raw=(folder/'stage.mesh').read_bytes()
beds={'town/orchard_lane','town/east_paving','town/grain_road','town/east_street'};buckets=defaultdict(list)
for batch in header['batches']:
    if batch['material'] not in beds:continue
    n=batch['vertices'];off=batch['offset'];m=batch['material']
    v=np.frombuffer(raw,'<f4',n*8,off).reshape(-1,8)
    ix=np.frombuffer(raw,'<u2',batch['indices'],off+n*32).reshape(-1,3)
    pts=v[:,[0,2,1]].copy();pts[:,1]*=-1
    if m=='town/orchard_lane':
        uv=np.stack(((pts[:,0]-32)/40,(-12-pts[:,1])/52),axis=1)
        assert np.abs(v[:,6:]-uv).max()<2e-5,'Lane atlas drifts across district origins'
    for tri in pts[ix].astype('f8'):
        a,b,c=tri;ab=b-a;ac=c-a;den=ab[0]*ac[1]-ab[1]*ac[0]
        if den<1e-9:continue
        ll=tri[:,:2].min(axis=0);hh=tri[:,:2].max(axis=0)
        if hh[0]<18 or ll[0]>68 or hh[1]<-61 or ll[1]>-15:continue
        for i in range(math.floor(ll[0]),math.floor(hh[0])+1):
            for j in range(math.floor(ll[1]),math.floor(hh[1])+1):buckets[i,j].append((a,ab,ac,den,m))
def hit(x,y):
    layers=[]
    for a,b,c,det,m in buckets[math.floor(x),math.floor(y)]:
        xx=x-a[0];yy=y-a[1];u=(xx*c[1]-yy*c[0])/det;v=(b[0]*yy-b[1]*xx)/det
        if min(u,v,1-u-v)>1e-8:layers.append((a[2]+u*b[2]+v*c[2],m))
    assert len(layers)==1,('hole or doubled land',x,y,layers);return layers[0]
def ij(x,y):return round((y-y0)/step),round((x-x0)/step)
probes=0;sole=0;error=0.
for road in [plan.APPROACH,plan.RISE,plan.INTERIOR,plan.UPPER,plan.PICK,plan.COURT]:
    for a,b in zip(road,road[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy)
        for t in (.121,.283,.461,.679,.853):
            for side in (-1.33,-.39,.017,.46,1.42):
                x=a[0]+t*dx+side*dy/length;y=a[1]+t*dy-side*dx/length
                z,m=hit(x,y);probes+=1;j,i=ij(x,y)
                if side==.017:assert walk[j,i],('road centre blocked',x,y)
                if walk[j,i]:
                    # Evaluate the actual triangle at the character's stored sole sample.
                    h=hit(x0+i*step,y0+j*step)[0];e=abs(h-height[j,i]);error=max(error,e);sole+=1
                    assert e<.004,(x,y,height[j,i],h)
cross=0;gap=0.
for coord,t0,t1,along_x in [(-60.,34.4,67.6,True),(-16.,34.4,67.6,True),(34.,-59.6,-16.4,False)]:
    for t in np.linspace(t0+.0241,t1-.0283,75):
        pts=[(t,coord+k) if along_x else (coord+k,t) for k in (-.0127,.0127)]
        (z1,m1),(z2,m2)=[hit(*p) for p in pts]
        if along_x and coord==-16.:assert m1==m2=='town/east_street',(pts,m1,m2)
        elif not along_x and t>=-26:assert (m1,m2)==('town/east_paving','town/east_street'),(pts,m1,m2)
        else:assert m1!=m2 and 'town/orchard_lane' in (m1,m2),(pts,m1,m2)
        if m1==m2=='town/east_street':
            # The new bluff has real relief. Compare the two one-sided limits at the join.
            inner=[(t,coord+k) for k in (-.00037,.00037)]
            outer=[(t,coord+k) for k in (-.00074,.00074)]
            z1,z2=[2*hit(*near)[0]-hit(*far)[0] for near,far in zip(inner,outer)]
        g=abs(z1-z2);assert g<.014,(pts,z1,z2);gap=max(gap,g);cross+=1
# Compare unchanged texels at both atlas borders by sampling at the *new* texel centre.
textures={m:np.asarray(Image.open(assets/(m+'.png')).convert('RGB')) for m in beds}
def select(m,u,v):
    im=textures[m];h,w=im.shape[:2];return im[math.floor(v*h)%h,math.floor(u*w)%w]
pigment=0
for x,y in [(34.023,yy) for yy in np.arange(-58.74,-16.91,.31)]+[(xx,yy) for yy in (-59.88,-16.1) for xx in np.arange(34.14,67.73,.46)]:
    u,v=plan.pos_uv(x,y);tile=textures['town/orchard_lane'];h,w=tile.shape[:2]
    X=32+(math.floor(u*w)+.5)*40/w;Y=-12-(math.floor(v*h)+.5)*52/h
    base='town/grain_road' if Y< -28 else 'town/east_paving'
    assert np.array_equal(select('town/orchard_lane',u,v),select(base,(X+12)/80,(52-Y)/80-int(Y<-28))),('atlas seam',x,y)
    pigment+=1
sill=height[ij(53.74,-25.13)];foot=height[ij(*plan.CHAPEL)]
assert sill-foot>3.2 and all(walk[ij(*xy)] for xy in [(44.20,-45.45),(44.16,-43.75),(53.755,-24.48),(53.79,-22.42)])
print(f'{probes} centreline and shoulder probes, {sole} playable sole samples, maximum height error {error:.4f} m.')
print(f'{cross} earthwork cross-sections; largest measured difference {gap:.4f} m (one-sided limits on the new bluff). {pigment} orchard edge texels match the previous material exactly.')
print(f'Chapel approach to east gate sill rises {sill-foot:.3f} m. Both the chapel entrance and the orchard gate are traversable.')

