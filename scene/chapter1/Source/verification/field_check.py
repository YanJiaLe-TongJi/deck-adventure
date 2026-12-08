"""Measure ground continuity, collision and terrain height along the farm road."""
from pathlib import Path
import json,struct,sys,math
import numpy as np

root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'Source/layout'))
import lowfields
folder=root/'Assets/nodes/town'
meta=json.loads((folder/'stage.json').read_text('utf8'))
data=(folder/'stage.mesh').read_bytes()
walk=(folder/'walk.bin').read_bytes()
w,h,west,south,pitch=struct.unpack_from('<2i3f',walk)
access=np.frombuffer(walk,'u1',offset=20).reshape(h,w)
heights=np.fromfile(folder/'height.bin','<f4',offset=20).reshape(h,w)
registered=[]
for batch in meta['batches']:
    if batch['material']!='town/grain_road':continue
    size=batch['vertices'];offset=batch['offset']
    v=np.frombuffer(data,'<f4',count=size*8,offset=offset).reshape(-1,8)
    idx=np.frombuffer(data,'<u2',count=batch['indices'],offset=offset+size*32).reshape(-1,3)
    pts=v[:,[0,2,1]].copy();pts[:,1]*=-1
    expected=np.stack(((pts[:,0]+12)/80,(-28-pts[:,1])/80),axis=1)
    assert np.max(abs(v[:,6:]-expected))<2e-5,'Discontinuous field texture coordinates'
    registered.append(pts[idx])
tri=np.concatenate(registered).astype('f8')
a=tri[:,0];b=tri[:,1]-a;c=tri[:,2]-a
det=b[:,0]*c[:,1]-c[:,0]*b[:,1]
det[abs(det)<1.e-10]=np.nan
def floor(x,y):
    px=x-a[:,0];py=y-a[:,1]
    u=(px*c[:,1]-py*c[:,0])/det;v=(b[:,0]*py-b[:,1]*px)/det
    hits=(u>-.000001)&(v>-.000001)&(u+v<1.000001)
    assert hits.any(),('Missing roadbed or shoulder',x,y)
    z=a[hits,2]+u[hits]*b[hits,2]+v[hits]*c[hits,2]
    assert np.ptp(z)<.007,('Doubled road cap',x,y,z)
    return float(np.max(z))
count=0;cross=0;largest=0.
for path in [lowfields.TO_BARN,lowfields.TO_LEVY]:
    for p,q in zip(path,path[1:]):
        dx=q[0]-p[0];dy=q[1]-p[1];length=math.hypot(dx,dy)
        for t in np.linspace(.027,.973,max(5,round(length*4))):
            xx=p[0]+t*dx;yy=p[1]+t*dy
            for offset in [-2.49,-1.03,0.,1.03,2.49]:
                x=xx+dy/length*offset;y=yy-dx/length*offset;z=floor(x,y)
                i=int(round((x-west)/pitch));j=int(round((y-south)/pitch))
                if abs(offset)<1.10:
                    assert access[j,i],('Walk lane obstructed',x,y)
                    err=abs(heights[j,i]-z);assert err<.026,('Floating traveller',x,y,z,heights[j,i])
                    largest=max(largest,err);cross+=1
                count+=1
angle=math.radians(-16)
def barn_sample(x,y):
    px=lowfields.BARN[0]+math.cos(angle)*x-math.sin(angle)*y
    py=lowfields.BARN[1]+math.sin(angle)*x+math.cos(angle)*y
    i=round((px-west)/pitch);j=round((py-south)/pitch)
    return bool(access[j,i]),float(heights[j,i])
for y,z in [(-2.39,0),(-2.10,.142),(-1.81,.284),(-1.51,.426),(-.91,.428)]:
    for x in [-.38,.085,.57]:
        free,h=barn_sample(x,y);assert free and abs(h-lowfields.BARN_HEIGHT-z)<.026,(x,y,free,h)
for x,y in [(-1.76,-1.50),(1.88,-1.50),(0,1.50),(2.50,.14)]:
    assert not barn_sample(x,y)[0],('Walk through barn wall',x,y)
print(f'{count} field bed/shoulder samples, {cross} walk-height matches, maximum error {largest:.4f} m. Three stair treads, open doorway and four solid walls confirmed.')

