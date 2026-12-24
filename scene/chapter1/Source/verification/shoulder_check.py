"""Test the exported ground on each side of the former rectangular cuts."""
import json
import struct
from pathlib import Path
import numpy as np

root=Path(__file__).resolve().parents[2]
path=root/'Assets/nodes/town'
data=(path/'stage.mesh').read_bytes()
batches=json.loads((path/'stage.json').read_text('utf8'))['batches']
surfaces=[]
for b in batches:
    if b['material'] not in ('town/east_paving','town/orchard_lane','town/east_street'):continue
    n=b['vertices'];offset=b['offset']
    v=np.frombuffer(data,'<f4',n*8,offset).reshape(-1,8)
    ind=np.frombuffer(data,'<u2',b['indices'],offset+n*32).reshape(-1,3)
    world=v[:,[0,2,1]].copy();world[:,1]*=-1
    expected=np.stack(((world[:,0]+12)/80,(52-world[:,1])/80),axis=1)
    if b['material']=='town/orchard_lane':expected=np.stack(((world[:,0]-32)/40,(-12-world[:,1])/52),axis=1)
    if b['material']=='town/east_street':expected=np.stack(((world[:,0]-28)/42,(24-world[:,1])/52),axis=1)
    assert np.max(abs(v[:,6:]-expected))<2e-5,'District-local paving coordinates found'
    surfaces.append(world[ind])
tri=np.concatenate(surfaces).astype(np.float64)
a=tri[:,0];b=tri[:,1]-a;c=tri[:,2]-a
det=b[:,0]*c[:,1]-c[:,0]*b[:,1]
det[abs(det)<1e-9]=np.nan
def floor(x,y):
    dx=x-a[:,0];dy=y-a[:,1]
    u=(dx*c[:,1]-dy*c[:,0])/det;v=(b[:,0]*dy-b[:,1]*dx)/det
    hit=(u>=-1e-7)&(v>=-1e-7)&(u+v<1.0000001)
    assert hit.any(),('bare ground',x,y)
    return np.max((a[:,2]+u*b[:,2]+v*c[:,2])[hit])
count=0;worst=0
for horizontal,coordinate,interval in [(True,6.41,(15.1,44.2)),(True,7.34,(8.7,46.6)),
                                    (False,12.30,(-12.1,6.39)),(False,37.,(-16.4,10.6)),
                                    (True,3.15,(18.03,20.69))]:
    for along in np.linspace(*interval,73):
        p=(along,coordinate) if horizontal else (coordinate,along)
        e=(0,.012) if horizontal else (.012,0)
        if p[0]>=30 and p[1]>=-16:
            # Either side may be a sloping bank. Extrapolate the actual triangles to the seam.
            limits=[2*floor(p[0]+s*e[0]*.03,p[1]+s*e[1]*.03)-floor(p[0]+s*e[0]*.06,p[1]+s*e[1]*.06) for s in (-1,1)]
            dz=abs(limits[1]-limits[0])
        else:
            dz=abs(floor(p[0]+e[0],p[1]+e[1])-floor(p[0]-e[0],p[1]-e[1]))
        assert dz<.012,(p,dz)
        worst=max(worst,dz);count+=1
print(f'{count} cross-sections, both shoulders covered, largest height difference (new sloping terrain compared at its common edge): {worst:.4f} m')

