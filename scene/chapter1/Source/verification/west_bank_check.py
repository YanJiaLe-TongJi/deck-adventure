"""Measure the new river route and the actual imported hillside on opposite sides of the cut."""
from pathlib import Path
import json,sys,struct,math
import numpy as np
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'Source/layout'))
import west_survey as s
from west_crest import PROFILE
out=root/'Assets/nodes/town';raw=(out/'stage.mesh').read_bytes()
hbuf=(out/'height.bin').read_bytes();W,H,x0,y0,dx=struct.unpack_from('<2i3f',hbuf)
height=np.frombuffer(hbuf,'<f4',offset=20).reshape(H,W)
access=np.fromfile(out/'walk.bin','u1',offset=20).reshape(H,W)
def cell(x,y):return (round((y-y0)/dx),round((x-x0)/dx))
groups={'roads':[],'crest':[],'stair':[]}
for item in json.loads((out/'stage.json').read_text())['batches']:
    if item['material'] in ('town/ferry_quay','town/terrace_lanes'):groupset=['roads','crest']
    elif item['site']=='mill' and item['material']=='road/causeway':groupset=['stair']
    elif item['site']=='forge' and item['material'] in ('road/frost_verge','road/gneiss','road/wet_lip'):groupset=['crest']
    else:continue
    n=item['vertices'];p=item['offset'];v=np.frombuffer(raw,'<f4',n*8,p).reshape(-1,8)
    ix=np.frombuffer(raw,'<u2',item['indices'],p+n*32).reshape(-1,3)
    xyz=v[:,[0,2,1]].copy();xyz[:,1]*=-1;t=xyz[ix].astype('f8')
    for key in groupset:
        test=(t[:,:,1].min(axis=1)<-19.94)&(t[:,:,1].max(axis=1)>-20.06) if key=='crest' else np.full(len(t),True)
        groups[key].append(t[test])
def sampler(tris):
    t=np.concatenate(tris);a=t[:,0];b=t[:,1]-a;c=t[:,2]-a;den=b[:,0]*c[:,1]-c[:,0]*b[:,1]
    m=den>1.e-9;a,b,c,den=a[m],b[m],c[m],den[m]
    def hit(x,y):
        i=x-a[:,0];j=y-a[:,1];u=(i*c[:,1]-j*c[:,0])/den;v=(b[:,0]*j-b[:,1]*i)/den
        m=(u>1.e-7)&(v>1.e-7)&(u+v<.9999999)
        return a[m,2]+u[m]*b[m,2]+v[m]*c[m,2]
    return hit
road=sampler(groups['roads']);crest=sampler(groups['crest'])
sampled=grounded=0;worst=0
for edge,parts in s.ROADS.items():
    for a,b in zip(parts,parts[1:]):
        vx=b[0]-a[0];vy=b[1]-a[1];l=math.hypot(vx,vy)
        for t in (.12,.29,.48,.65,.87):
            for side in (-.72,-.32,0,.32,.72):
                x=a[0]+t*vx+vy/l*side;y=a[1]+t*vy-vx/l*side;j,i=cell(x,y)
                caps=road(x,y);assert len(caps)==1,(edge,x,y,'pavement caps',caps)
                sampled+=1
                if side==0:assert access[j,i],('road centre obstructed',edge,x,y)
                if access[j,i]:
                    err=abs(float(height[j,i])-caps[0]);worst=max(worst,err)
                    assert err<.024,(x,y,edge,err)
                    grounded+=1
gx,gy=s.GATE
for x,y in [(gx,gy),(gx,gy-.64),(gx,gy+.64),(gx-.73,gy+.31),(gx+.73,gy-.31)]:
    assert access[cell(x,y)],('vault clearance',x,y)
for x,y in [(gx-1.67,gy),(gx+1.67,gy),s.TOWER,s.MILL_HOUSE,s.GATE_HOUSE]:
    assert not access[cell(x,y)],('masonry or building cannot be entered',x,y)
measure=0;slope_error=0.
for _,a,b in PROFILE:
    if b[0]>-10.39:continue
    for t in (.19,.43,.76):
        x=a[0]+(b[0]-a[0])*t
        p=crest(x,-20.0127);q=crest(x,-19.9873)
        assert len(p)==1 and len(q)==1,('missing or duplicate uphill surface',x,p,q)
        gap=abs(p[0]-q[0]);slope_error=max(slope_error,gap);measure+=1
        assert gap<.049,(x,p,q)
print(f'{sampled} road centre/shoulder render probes across three roads; {grounded} accessible foot heights, max error {worst:.4f} m. Gate threshold and masonry collision checks passed.')
print(f'{measure} cross-sections through the upstream bluff, each side has one rendered cap; maximum height difference across 25.4 mm: {slope_error:.4f} m.')


steps=sampler(groups['stair']);x0_stair,yfoot,width,run,z0,rise,count=s.STAIR
for k in range(count):
    z=z0+(k+1)*rise
    for t in (.17,.43,.81):
        for shift in (-.48,.06,.46):
            x=x0_stair+shift;y=yfoot+run*(k+t)
            tread=steps(x,y);assert len(tread)==1 and abs(tread[0]-z)<.002,(k,tread)
            assert not len(road(x,y)),('terrain through tread',k,x,y)
            j,i=cell(x,y);assert access[j,i] and abs(height[j,i]-z)<.004
for y in [yfoot-.035,yfoot+count*run+.035]:
    caps=road(x0_stair+.035,y);assert len(caps)==1 and abs(caps[0]-(z0 if y<yfoot else z0+count*rise))<.012
print('54 checks on the mill stair: exactly one visible tread, no earth through the stone, correct sole height and two continuous landings.')
