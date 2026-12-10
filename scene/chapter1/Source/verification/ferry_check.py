"""Sample exported faces against the shared walking grid at both landings."""
import json,struct,sys
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'Source/layout'))
import ferry_survey as s
import west_survey as west
d=root/'Assets/nodes/town';data=(d/'stage.mesh').read_bytes()
w,h,x0,y0,step=struct.unpack_from('<2i3f',(d/'height.bin').read_bytes())
heights=np.fromfile(d/'height.bin','<f4',offset=20).reshape(h,w)
access=np.fromfile(d/'walk.bin','u1',offset=20).reshape(h,w)
def cell(x,y):return round((y-y0)/step),round((x-x0)/step)
def surface_index(materials):
    faces=[]
    for batch in json.loads((d/'stage.json').read_text('utf8'))['batches']:
        if batch['site'] not in ('wood','dock') or batch['material'] not in materials:continue
        n=batch['vertices'];o=batch['offset']
        vs=np.frombuffer(data,'<f4',n*8,o).reshape(-1,8)
        ix=np.frombuffer(data,'<u2',batch['indices'],o+n*32).reshape(-1,3)
        v=vs[:,[0,2,1]].copy();v[:,1]*=-1
        if batch['material']=='town/ferry_quay':
            assert np.max(np.abs(vs[:,6]-(v[:,0]-west.ATLAS_X)/west.ATLAS_SIZE))<1e-5
            assert np.max(np.abs(vs[:,7]-(west.ATLAS_N-v[:,1])/west.ATLAS_SIZE))<1e-5
        faces.append(v[ix])
    tris=np.concatenate(faces).astype('f8')
    a=tris[:,0];b=tris[:,1]-a;c=tris[:,2]-a
    cross=np.cross(b,c);good=cross[:,2]>.68*np.linalg.norm(cross,axis=1)
    a,b,c=a[good],b[good],c[good];det=cross[good,2]
    def cast(x,y):
        i=x-a[:,0];j=y-a[:,1]
        u=(i*c[:,1]-j*c[:,0])/det;v=(b[:,0]*j-b[:,1]*i)/det
        m=(u>1e-7)&(v>1e-7)&(u+v<1-1e-7)
        return a[m,2]+u[m]*b[m,2]+v[m]*c[m,2]
    return cast
bed=surface_index({'town/grain_road','town/ferry_quay','road/axle_oak','road/causeway'})
water=surface_index({'town/current'})
points=[]
# Probe immediately either side of every board join and abutment, centre and shoulders.
for k in range(61):
    seam=s.WEST+k*.25
    for delta in (-.029,.029):
        x=seam+delta
        for dy in (-.86,.031,.83):
            z=s.deck(max(s.WEST,min(x,s.EAST)))
            points.append((x,s.axis(x)+dy,z))
# Check the lower pier and nine separate horizontal treads.
for i in range(9):
    for offset in (.11,.249):
        x=s.STAIR[0]+.36*i+offset
        for y in (-43.84,-43.37,-42.90):
            points.append((x,y,s.QUAY-.16*(i+1)))
for x in (-20.70,-19.91,-18.47,-17.31,-16.38):
    points.append((x,-42.82,s.LOW))
worst=0.
for x,y,z in points:
    hits=bed(x,y);near=hits[abs(hits-z)<.016]
    assert len(near)==1,(x,y,z,'rendered caps',hits)
    ij=cell(x,y);assert access[ij],('blocked',x,y)
    err=abs(float(heights[ij])-float(near[0]));worst=max(worst,err)
    assert err<.003,(x,y,'collision/render error',err)
count=0
for x in (-17.75,-16.45,-14.15,-12.91,-10.51):
    for y in (-39.23,-40.42,-41.52):
        z=water(x,y);assert len(z)==1 and abs(z[0]-s.water(y))<.002,(x,y,z)
        count+=1
for x,y in [(-14.2,-45.82),(-12.07,-37.21),(-15.6,-42.8),(-14.58,-34.21)]:
    assert not access[cell(x,y)],('unprotected deep water',x,y)
print(f'{len(points)} single rendered caps match the walk grid across both abutments, 60 bridge boards, nine steps and the berth. Max error {worst:.4f} m. {count} water-level probes and four deep-water exclusions passed.')

