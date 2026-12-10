"""Bake one shared sole, height and district raster from the actual walk surfaces."""
import json,struct,math
import numpy as np
from layout import ROOT,ORIGINS,ORDER,HUB,PORTS,LINES
STEP=.065;WEST=-66.25;SOUTH=-70.80
W,H=1992,2000
X,Y=np.meshgrid(WEST+np.arange(W)*STEP,SOUTH+np.arange(H)*STEP)
def bounds(pts,pad=0):
    x,y=np.min(pts,axis=0)[:2]-pad;u,v=np.max(pts,axis=0)[:2]+pad
    return np.s_[max(0,int(math.floor((y-SOUTH)/STEP))):min(H,int(math.ceil((v-SOUTH)/STEP))+1),
                 max(0,int(math.floor((x-WEST)/STEP))):min(W,int(math.ceil((u-WEST)/STEP))+1)]
def triangle(tri,action):
    a,b,c=np.asarray(tri);q=bounds(tri);xs=X[q]-a[0];ys=Y[q]-a[1];u=b-a;v=c-a
    det=u[0]*v[1]-u[1]*v[0]
    if abs(det)<.000001:return
    s=(xs*v[1]-ys*v[0])/det;t=(u[0]*ys-u[1]*xs)/det
    inside=(s>=-.00002)&(t>=-.00002)&(s+t<=1.00002)
    action(q,inside,a[2]+s*u[2]+t*v[2])
def wall(poly,cells):
    q=bounds(poly,.22);xs=X[q];ys=Y[q];inside=np.zeros(xs.shape,bool);edge=inside.copy()
    for (x,y),(u,v) in zip(poly,poly[1:]+poly[:1]):
        dx=u-x;dy=v-y;length=dx*dx+dy*dy
        if length<1.e-9:continue
        t=np.clip(((xs-x)*dx+(ys-y)*dy)/length,0,1)
        edge|=(xs-x-t*dx)**2+(ys-y-t*dy)**2<.182**2
        if abs(dy)>1.e-8:inside^=((y>ys)!=(v>ys))&(xs<x+(ys-y)*dx/dy)
    cells[q]&=~(inside|edge)
def bake_nav(out,sections,field_receivers,terrain_faces,north_receivers):
    cells=np.zeros((H,W),bool);height=np.zeros((H,W),np.float32);region=np.zeros((H,W),np.uint8)
    for site in ['forge','bridge','post','market','sTop']:
        ox,oy,oz=ORIGINS[site];folder=ROOT/'Assets/nodes'/site
        data=(folder/'walk.bin').read_bytes();w,h,x,y,step=struct.unpack_from('<2i3f',data)
        old=np.frombuffer(data,np.uint8,offset=20).reshape(h,w)
        lx=X-ox;ly=Y-oy;i=np.rint((lx-x)/step).astype(int);j=np.rint((ly-y)/step).astype(int)
        good=(i>=0)&(i<w)&(j>=0)&(j<h);mask=good.copy();mask[good]=old[j[good],i[good]]>0
        if site=='market':mask&=(X>=12.3)&(Y<6.42)
        if site=='forge':mask&=~((X>12.30)&(Y<6.42))
        if site=='sTop':mask&=Y<9.595
        cfg=json.loads(((ROOT/'Assets/market.json') if site=='market' else (folder/'stage.json')).read_text('utf8'))
        land=np.full((H,W),oz,np.float32)
        for x0,y0,x1,y1,*params in cfg.get('walk_surfaces',[])+cfg.get('walk_slopes',[]):
            hit=(lx>=x0)&(lx<=x1)&(ly>=y0)&(ly<=y1)
            if len(params)==1:land[hit]=np.maximum(land[hit],params[0]+oz)
            else:land[hit]=np.maximum(land[hit],params[0]+oz+(lx[hit]-x0)*params[1]+(ly[hit]-y0)*params[2])
        def add(q,m,z):land[q][m]=np.maximum(land[q][m],z[m])
        for tri in cfg.get('walk_triangles',[]):triangle(np.array(tri)+[ox,oy,oz],add)
        height[mask]=land[mask];region[mask]=ORDER.index(site)+1;cells|=mask
    old=cells.copy()
    for site,section,triangles,walls in sections:
        def add(q,m,z):
            xx=X[q];yy=Y[q];rid=ORDER.index(site)+1
            if section=='market_roads':
                rid=np.where(yy<3,np.where(xx<11.48,3,1),np.where(xx<16.75,2,1))
            if site=='south' and section=='route':
                rid=np.where(yy< -30.50,ORDER.index('toll')+1,np.where(yy< -15.60,ORDER.index('south')+1,1))
            if site=='start' and section=='routes':
                rid=np.where(yy>=-45.50,ORDER.index('toll')+1,
                             np.where(xx>=12.20,ORDER.index('start')+1,ORDER.index('barn')+1))
            if section=='east_approach':rid=np.where(yy< -48.,ORDER.index('barn')+1,ORDER.index('wood')+1)
            if section=='pilgrim_road':
                eastern=xx>-14.
                rid=np.where(eastern,np.where(yy<22.3,5,7),np.where(yy<29.8,6,7))
            if section=='plaza_base':rid=np.where(yy<10.55,5,6)
            region[q][m]=rid if np.isscalar(rid) else rid[m]
            height[q][m]=z[m];cells[q][m]=True
        for tri in triangles:triangle(tri,add)
    # Walkability stays authored. Grade only existing east-bank soles; physical stair
    # treads, interior workshop floors and raised ward elevations take precedence.
    forge_grade=.48+.18*np.clip(Y-2.20,0.,5.)
    market_grade=.48+.505*np.clip((Y-.16)/2.99,0,1)+.395*np.clip((Y-3.15)/4.19,0,1)
    amount=np.clip((X-13.)/4.4,0,1)
    east=forge_grade+(market_grade-forge_grade)*amount
    ground=cells & ((region==1)|(region==2)|(region==3)) & (height<=np.maximum(forge_grade,1.006)+.035)
    upper=(X>=17.61)&(X<=20.79)&(Y>=.18)&(Y<3.15)
    ground &= ~upper
    height[ground]=east[ground]
    # The footprint defines where to walk. Pick the height from the triangles
    # that also enter the draw mesh, while preserving the indoor stoop and sill.
    elevated=np.zeros_like(cells)
    def record(q,m,z):elevated[q]|=m
    for site,section,floors,_ in sections:
        if site=='barn' and section=='barn':
            for tri in floors:triangle(tri,record)
    def snap(q,m,z):
        hit=m & cells[q] & ~elevated[q]
        height[q][hit]=z[hit]
    for tri in field_receivers:triangle(tri,snap)
    # Sample new lanes from rendered faces, retaining decks, steps and upper ward floors.
    def hill_snap(q,m,z):
        ids=region[q];xx=X[q];yy=Y[q]
        valid=(ids==ORDER.index('wheel')+1)|(ids==ORDER.index('homes')+1)|(ids==ORDER.index('watergate')+1)|(ids==ORDER.index('mill')+1)
        valid|=(ids==ORDER.index('bridge')+1)&(xx<-18.89)&(yy<-1.03)
        use=m&valid&cells[q]
        height[q][use]=z[use]
    for tri in terrain_faces:triangle(tri,hill_snap)
    # The west abutment is a horizontal masonry deck. Both authored lane skirts
    # overlap its footprint when they end at the stone sill, so resample the deck here.
    approach=cells & (X>=-18.90)&(X<=-17.50)&(Y>=-4.10)&(Y<=-1.05)
    from terrace_plan import BRIDGE
    height[approach]=BRIDGE[2]
    def upper_snap(q,m,z):
        xx=X[q];yy=Y[q]
        use=m&cells[q]&(yy>22.08)&(yy<61)&(xx>-14)&(xx<47)
        height[q][use]=z[use]
    for tri in north_receivers:triangle(tri,upper_snap)
    crown=cells&(X>=-.60)&(X<=18.60)&(Y>=30.86)&(Y<=35.10)
    height[crown]=4.66
    safe=cells.copy()
    for dx,dy in [(3,0),(-3,0),(0,3),(0,-3),(2,2),(-2,-2),(-2,2),(2,-2)]:safe&=np.roll(cells,(dy,dx),axis=(0,1))
    cells=old|safe
    for _,_,_,walls in sections:
        for p in walls:wall(p,cells)
    # At the shared promenade crossing, the current district persists until the
    # walker leaves by one of the four actual street mouths.
    junction=(X> -8.8)&(X< -3.8)&(Y>22.70)&(Y<27.05)
    region[junction]=0
    # The warehouse lane and the market approach cross below the upper court.
    # Keep the incoming district until the walker leaves this shared crossing.
    region[(X>31.4)&(X<38.4)&(Y>23.0)&(Y<27.45)]=0
    from watch_access import relocate
    relocate(cells,height,region,X,Y)
    cells[0]=cells[-1]=False;cells[:,0]=cells[:,-1]=False;region[~cells]=0
    head=struct.pack('<2i3f',W,H,WEST,SOUTH,STEP)
    (out/'walk.bin').write_bytes(head+cells.astype(np.uint8).tobytes())
    (out/'height.bin').write_bytes(head+height.astype('<f4').tobytes());(out/'region.bin').write_bytes(region.tobytes())
    data=json.loads((ROOT/'Source/layout/chapter-one.json').read_text('utf-8-sig'))
    data['nodes']=[next(n for n in data['nodes'] if n['id']==site) for site in ORDER]
    data['edges']=[e for e in data['edges'] if (e['a'],e['b']) in LINES or (e['b'],e['a']) in LINES]
    assert len(data['edges'])==len(LINES)
    for node in data['nodes']:
        site=node['id'];node['hub']=HUB[site];ports=[]
        for p in node['ports']:
            dest=p['to'];k=(site,dest);rev=False
            if k not in LINES:k=(dest,site);rev=True
            if k not in LINES:continue
            pts=LINES[k][::-1] if rev else LINES[k]
            d=np.array(pts[-1])-pts[0];d=d/np.linalg.norm(d)
            p.update(at=PORTS[k],arrival=pts[0],direction=list(d),half_width=1.,route=pts+[HUB[dest]])
            ports.append(p)
        node['ports']=ports
    (ROOT/'Assets/chapter.json').write_text(json.dumps(data,ensure_ascii=False,indent=1),'utf8')
    print('NAV',int(cells.sum()),flush=True)

