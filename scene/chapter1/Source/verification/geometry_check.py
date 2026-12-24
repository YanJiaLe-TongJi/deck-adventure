"""Check the exported street decks and the wheel against the exported flow tangent."""
from pathlib import Path
import sys,math,json,struct
import numpy as np
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'Source/layout'))
from layout import PORTS,ORIGINS
out=root/'Assets/nodes/town';meta=json.loads((out/'stage.json').read_text('utf8'))
mesh=(out/'stage.mesh').read_bytes();road=[];race=[];rot=[]
for b in meta['batches']:
    n=b['vertices'];v=np.frombuffer(mesh,'<f4',count=n*8,offset=b['offset']).reshape(-1,8);indices=np.frombuffer(mesh,'<u2',count=b['indices'],offset=b['offset']+n*32).reshape(-1,3)
    if b['material']=='town/millwater' and b['site']=='wheel':race.extend(v.tolist())
    if 'axis' in b:rot.append((b,v))
    if b['material'] not in ['town/north_lanes','town/east_street','town/orchard_lane','town/terrace_lanes','town/grain_road','town/ferry_quay','road/axle_oak','town/east_paving','nodes/forge/paving','road/flagstone','road/causeway','town/courtstone','road/ashlars','road/deep_slate','road/brass_stone','setts','town/abbey_setts','road/bond','road/slate','road']:continue
    pts=v[:,:3].astype('f8');t=pts[indices];nrm=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);t=t[nrm[:,1]>.68*np.linalg.norm(nrm,axis=1)]
    if len(t):road.append(t)
t=np.concatenate(road)
hbuf=(out/'height.bin').read_bytes();w,h,x0,y0,st=struct.unpack_from('<2i3f',hbuf);height=np.frombuffer(hbuf,'<f4',offset=20).reshape(h,w)
def layers(x,y):
    uv=t[:,:,[0,2]];point=np.array([x,-y]);a=uv[:,0];d=uv[:,1]-a;e=uv[:,2]-a;p=point-a
    cross=lambda a,b:a[:,0]*b[:,1]-a[:,1]*b[:,0]
    den=cross(d,e);den[abs(den)<1.e-11]=np.nan
    u=cross(p,e)/den;v=cross(d,p)/den
    g=(u>.00001)&(v>.00001)&(u+v<.99999)
    return np.sort((t[:,0,1]+u*(t[:,1,1]-t[:,0,1])+v*(t[:,2,1]-t[:,0,1]))[g])
count=0;missing=[];overlap=[]
for edge,pt in PORTS.items():
    for dx,dy in [(0.073,.037),(-.117,.092),(.213,-.113),(-.305,.089),(.24,.181)]:
        x=pt[0]+dx;y=pt[1]+dy;z=height[round((y-y0)/st),round((x-x0)/st)]
        near=layers(x,y);near=near[np.abs(near-z)<.065]
        if not len(near):missing.append((edge,x,y,float(z)))
        if len(near)>1 and np.min(np.diff(near))<.004:overlap.append((edge,x,y,near))
        count+=1
print('Walk deck probes',count,'no ground',missing,'coincident',overlap);assert not missing and not overlap
rv=np.array(race);sections=[]
for v in np.unique(rv[:,7]):
    row=rv[rv[:,7]==v,:3];lo=np.min(row,axis=0);hi=np.max(row,axis=0);sections.append((lo+hi)/2)
sections=np.array(sections);assert len(sections)==12 and np.all(np.diff(sections[:,1])<0)
b=rot[0][0];pivot=np.array(b['pivot']);ax=np.array(b['axis']);rate=b['speed'];assert all(p['pivot']==b['pivot'] and p['axis']==b['axis'] and p['speed']==rate for p,v in rot)
tip=np.concatenate([v[:,:3] for p,v in rot]);bottom=tip[:,1].min()
k=np.argmin(np.linalg.norm((sections-pivot)[:,[0,2]],axis=1));water=sections[k,1];r=1.39
through=sections[k+1]-sections[k-1];through[1]=0;through/=np.linalg.norm(through)
motion=np.cross(ax,[0,-r,0])*rate;speed=np.linalg.norm(motion);agreement=np.dot(through,motion)/speed
assert .1<water-bottom<.55 and agreement>.997 and .65<speed/.98<.86
assert 'rate*u_time' in (root/'Assets/market.frag').read_text()
print('Water intake and tail level',*[round(p,3) for p in sections[[0,-1],1]],'blade depth',round(water-bottom,3),'tangential speed',round(speed,3),'cosine downstream',round(agreement,6))
