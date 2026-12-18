"""Bring the CC0 buildings in as rigid reusable meshes in the valley material library."""
import json
import math
import struct
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation
from meshwork import KEYS, PAINT, Mesh, place
from plan import xy
from earth import QUAYS

WARD='04 • Houses, guilds and market'
EAST='05 • Orchard, wicket and chapel'
FARM='06 • Mill and lower valley'
TEMPLATES='Construction library'
ASSETS=Path(__file__).resolve().parents[2]/'art/chapter1/blender/assets'
LIB={}
SWATCHES={'Wood':'beam','DarkWood':'beam','Wood_Side':'oak','Wood_Light':'boards',
          'Beige':'chalk','Plaster':'chalk','Windows':'glazing','RoofTiles':'roof',
          'RoofTiles_Red':'roof','Stone':'ashlar','Stone_':'rock','Stone_Dark':'rock',
          'Stone_Light':'ashlar','Metal':'iron','Bell':'gold','Green':'leaf',
          'Red':'wine','Hay':'straw','Wheat':'straw','Yellow':'straw','Gold':'gold',
          'Dirt':'earth','Fabric':'linen','Black':'iron'}


def read_asset(key):
    path=ASSETS/(key+'.glb');data=path.read_bytes()
    length=struct.unpack_from('<I',data,12)[0];j=json.loads(data[20:20+length])
    binary=memoryview(data)[28+length:]
    def attr(i):
        a=j['accessors'][i];v=j['bufferViews'][a['bufferView']]
        fmt={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1',5122:'<i2',5120:'i1'}[a['componentType']]
        n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]
        return np.ndarray((a['count'],n),fmt,binary,v.get('byteOffset',0)+a.get('byteOffset',0),
                          (v.get('byteStride',np.dtype(fmt).itemsize*n),np.dtype(fmt).itemsize))
    parts=[];swatch=None
    if key.startswith('kenney'):
        swatch=np.asarray(Image.open(ASSETS/'Textures/colormap.png').convert('RGB'))
        palette={k:np.array(list(bytes.fromhex(v[1][2]))) for k,v in PAINT.items()
                 if k in ('oak','beam','boards','straw','linen','wine','iron','ashlar','leaf','gold','glazing')}
    def visit(i,parent):
        node=j['nodes'][i]
        if 'matrix' in node:local=np.reshape(node['matrix'],(4,4),order='F')
        else:
            local=np.eye(4);local[:3,:3]=Rotation.from_quat(node.get('rotation',[0,0,0,1])).as_matrix()@np.diag(node.get('scale',[1,1,1]))
            local[:3,3]=node.get('translation',[0,0,0])
        transform=parent@local
        if 'mesh' in node:
            for prim in j['meshes'][node['mesh']]['primitives']:
                if prim.get('mode',4)!=4:continue
                pos=attr(prim['attributes']['POSITION'])@transform[:3,:3].T+transform[:3,3]
                pos=pos[:,[0,2,1]];pos[:,1]*=-1
                idx=attr(prim['indices']).reshape(-1,3)
                if np.linalg.det(transform[:3,:3])<0:idx=idx[:,::-1]
                label=j['materials'][prim.get('material',0)]['name']
                colors=None
                if swatch is not None and 'TEXCOORD_0' in prim['attributes']:
                    uv=attr(prim['attributes']['TEXCOORD_0'])[idx[:,0]]
                    rgb=swatch[np.clip((uv[:,1]*swatch.shape[0]).astype(int),0,swatch.shape[0]-1),
                               np.clip((uv[:,0]*swatch.shape[1]).astype(int),0,swatch.shape[1]-1)]
                    colors=[]
                    for c in rgb.astype(float):
                        if c.max()-c.min()<30:k='iron' if c.mean()<100 else 'linen'
                        elif c[0]>1.45*c[1] and 'stall' in key:k='wine'
                        else:k=min(palette,key=lambda k:np.linalg.norm((c-palette[k])*[.8,1,.7]))
                        colors.append(k)
                parts.append((pos,idx,label,colors))
        for child in node.get('children',[]):visit(child,transform)
    for i in j['scenes'][j.get('scene',0)]['nodes']:visit(i,np.eye(4))
    allpos=np.vstack([p[0] for p in parts]);lo,hi=allpos.min(0),allpos.max(0)
    extent=np.maximum(hi-lo,1.e-5);origin=(hi+lo)/2;origin[2]=lo[2]
    m=Mesh(sum(map(ord,key)))
    for pos,idx,label,colors in parts:
        p=(pos-origin)/extent;role=SWATCHES.get(label,'boards')
        if key in ('stable_04','market_stand_32') and 'RoofTiles' in label:role='tilegold'
        tile_tones=None
        if role in ('roof','tilegold'):
            from scipy.sparse import coo_matrix
            from scipy.sparse.csgraph import connected_components
            # Give each clay tile a single firing colour across its triangles.
            # UV splits in the downloaded GLBs need welding for this lookup only.
            _,inverse=np.unique(np.round(p,5),axis=0,return_inverse=True);shared=inverse[idx]
            edges=coo_matrix((np.ones(shared.size), (shared.ravel(),np.roll(shared,-1,axis=1).ravel())),shape=(inverse.max()+1,)*2)
            _,islands=connected_components(edges,directed=False);tile_tones=np.array([0,1,2,4,2,0])[islands[shared[:,0]]%6]
        for fi,tri in enumerate(idx):
            a=p[tri];cx,cy,cz=a.mean(0)
            variant=(round(cx*6)*2+round(cy*8)+round(cz*5)*3)%6
            if role in ('chalk','beam','boards','oak','glazing'):variant=2
            if tile_tones is not None:variant=int(tile_tones[fi])
            m.face(a,KEYS.index(colors[fi] if colors else role)*6+variant)
    proto=m.object('Library • '+key,TEMPLATES);LIB[key]=proto
    return proto


def model(key,name,group,pos,scale,deg=0):
    ob=place(LIB.get(key) or read_asset(key),name,group,pos,deg,scale)
    ob['source_asset']=key;return ob


def street_house(lot,group,style):
    """A long street-facing eave, a plaster gable and timber bays typical of the concept."""
    from forts import tile_roof
    w,d,h=[lot[k] for k in ('w','d','h')];m=Mesh(sum(map(ord,lot['name'])))
    ww,dd=w*.87,d*.85;eave=h*.64;fy=-dd/2;edge=ww/2;ridge=h-eave
    open_hall=style=='workshop'
    body=dd*.66 if open_hall else dd;cy=(dd-body)/2
    m.box(0,cy,-.22,ww,body,.88,'ashlar',bevel=.09)
    m.box(0,cy,.61,ww-.08,body-.08,eave-.55,'chalk',bevel=.04)
    for side in (-1,1):
        xx=side*(edge-.045)
        m.solid([(xx,-dd/2,eave),(xx,dd/2,eave),(xx,0,h-.08)],(-side*.16,0,0),'chalk')
        for sy in (-1,1):
            m.beam((xx+side*.07,sy*(dd/2-.04),eave),(xx+side*.07,0,h-.05),.104,'beam',n=4)
            m.beam((xx+side*.06,sy*dd*.33,eave+.04),(xx+side*.06,0,h-.55),.075,'oak',n=4)
        m.box(xx,0,eave+.01,.19,.16,ridge-.09,'beam')
        m.box(xx,0,eave-.08,.20,dd,.17,'oak')
    bays=max(2,round(ww/1.96));back=cy-body/2
    def window(x,y,z,sz,face=-1):
        m.box(x,y,z,sz,.13,sz*1.33,'beam',bevel=.034)
        m.box(x,y+face*.062,z+.061,sz*.78,.10,sz*1.10,'glazing',bevel=.018)
        m.box(x,y+face*.124,z+.079,.05,.07,sz*1.12,'boards')
        m.box(x,y+face*.118,z+sz*.62,sz*.82,.07,.064,'boards')
        m.box(x,y+face*.03,z-.055,sz+.22,.25,.12,'ashlar',bevel=.025)
        for s in (-1,1):
            m.box(x+s*sz*.69,y,z+.07,sz*.26,.12,sz*1.06,'oak',bevel=.02)
            for hh in (.23,.83):m.box(x+s*sz*.69,y+face*.073,z+hh*sz,sz*.24,.038,.042,'iron')
            for j in range(3):
                m.box(x+s*sz*.69,y+face*.069,z+(.31+j*.17)*sz,sz*.23,.035,.037,'boards',bevel=.009)
    for j in range(bays+1):
        x=ww*(j/bays-.5)
        m.box(x,back,.30,.17,.22,eave-.30,'beam',bevel=.02)
        m.box(x,dd/2,.36,.16,.20,eave-.35,'beam',bevel=.02)
        if open_hall:
            m.box(x,fy,-.12,.23,.25,eave+.14,'oak',bevel=.026)
            m.beam((x,fy,eave-.77),(x,fy+.67,eave-.09),.11,'oak',n=4)
        if j<bays:
            mid=x+ww/bays/2
            if j==bays//2:
                m.box(mid,back-.04,.07,.94,.17,1.65,'beam',bevel=.048)
                m.box(mid,back-.13,.08,.73,.14,1.47,'oak',bevel=.042)
                m.box(mid,back-.16,.03,1.12,.55,.13,'ashlar',bevel=.036)
                for strip in range(4):
                    m.box(mid+(strip-1.5)*.156,back-.212,.18,.14,.033,1.29,'boards',bevel=.011)
                m.beam((mid+.21,back-.204,.83),(mid+.21,back-.283,.83),.048,'gold',n=7)
                for k in (.41,1.18):m.box(mid,back-.21,k,.71,.055,.052,'iron')
            elif not open_hall:window(mid,back-.03,1.02,.60)
            if eave>3.6:window(mid,back-.03,eave-1.12,.54)
            window(mid,dd/2+.022,1.06,.54,1)
            if j%2==0 and eave>3.32:
                m.beam((x+.13,dd/2+.074,eave-.97),(mid+.43,dd/2+.074,eave-.17),.081,'oak',n=4)
            if j%2==0 and open_hall:
                m.beam((x+.10,fy,eave-.9),(x+.85,fy,eave-.07),.10,'oak',n=4)
    m.box(0,fy,eave-.14,ww+.14,.23,.23,'beam')
    m.box(0,dd/2,eave-.14,ww+.12,.24,.23,'beam')
    for sign in (-1,1):
        xx=sign*edge
        for yy in (-dd*.43,dd*.43):m.box(xx,yy,.33,.19,.18,eave-.31,'beam',bevel=.021)
        m.box(xx,0,eave*.48,.18,dd,.15,'oak')
        m.beam((xx+sign*.06,-dd*.41,eave*.48),(xx+sign*.06,-dd*.04,eave-.16),.085,'oak',n=4)
        m.beam((xx+sign*.06,dd*.41,eave*.48),(xx+sign*.06,dd*.04,eave-.16),.085,'oak',n=4)
    if eave>3.5:m.box(0,back,2.09,ww,.18,.17,'oak')
    if open_hall:
        for i in range(3):
            m.box(-ww*.24+i*.55,fy+.46,.04,.52,.56,.48,'boards',bevel=.035)
        m.box(ww*.26,fy+.30,.03,.70,.69,.48,'oak',bevel=.068)
        m.box(ww*.26,fy+.30,.48,1.07,.48,.28,'iron',bevel=.06)
    if lot['name']=='Smithy and bellows':
        x=-ww*.23;y=back-.31
        m.box(x,y,.02,1.56,.88,.51,'rock',bevel=.08)
        for side in (-1,1):m.box(x+side*.64,y,.46,.24,.83,.69,'ashlar',bevel=.039)
        m.box(x,y+.29,.49,1.09,.29,.71,'ink',bevel=.035)
        for j in range(7):
            xx=x+(j%4-1.5)*.19;yy=y-.08-.15*(j//4)
            m.rock(xx,yy,.66,.15,.12,.13,'ember',6)
        m.box(x,y,1.14,1.55,.87,.20,'ashlar',bevel=.05)
        m.lathe(x,y,[(1.34,.71,.40),(2.09,.32,.25),(eave+.58,.30,.24)],'rock',8)
        m.box(x,y,eave+.54,.69,.58,.19,'ashlar',bevel=.04)
    tile_roof(m,w,d,eave,ridge,paint='tilegold' if style=='straw tile' else 'roof')
    for s in (-1,1):
        m.box(0,s*(d/2-.06),eave-.18,w,.15,.16,'beam')
        # Iron straps hold the rain channel between the eaves and timber corbels.
        m.beam((-w*.49,s*d*.50,eave-.095),(w*.49,s*d*.50,eave-.095),.070,'iron',n=8)
        for cut in (-.38,-.16,.16,.38):m.box(w*cut,s*d*.50,eave-.18,.052,.168,.12,'iron',bevel=.014)
        for k in range(max(4,round(w/.65))):
            xx=(k/(max(4,round(w/.65))-1)-.5)*(ww-.20)
            m.beam((xx,s*(dd/2-.08),eave-.25),(xx,s*(d/2+.015),eave-.13),.080,'oak',n=4)
    if not open_hall:
        x=w*.26;y=dd*.14
        m.box(x,y,eave+.66,.57,.60,h-eave-.16,'ashlar',bevel=.041)
        m.box(x,y,h+.46,.72,.74,.23,'ashlar',bevel=.045)
        m.box(x,y,h+.68,.46,.48,.04,'ink',bevel=.015)
        for k in range(4):
            m.box(x,y,h-.53+k*.30,.61,.64,.263,'ashlar',bevel=.029)
    lx=ww*.31
    m.beam((lx,fy,eave*.55+.44),(lx,fy-.44,eave*.55+.52),.053,'iron')
    m.beam((lx,fy-.42,eave*.55+.52),(lx,fy-.42,eave*.55+.25),.025,'iron')
    m.lathe(lx,fy-.42,[(eave*.55-.16,.135,.135),(eave*.55-.13,.22,.22),
                       (eave*.55+.17,.18,.18)],'gold',6)
    m.lathe(lx,fy-.42,[(eave*.55+.16,.235,.235),(eave*.55+.26,.072,.072)],'iron',6)
    for k in range(4):
        xx=lx+math.cos(math.pi*k/2)*.17;yy=fy-.42+math.sin(math.pi*k/2)*.17
        m.beam((xx,yy,eave*.55-.14),(xx,yy,eave*.55+.17),.019,'iron',n=4)
    if not open_hall:
        px=-ww*.31;py=back-.145
        m.box(px,py,.91,.79,.28,.17,'oak',bevel=.023)
        for i in range(9):
            xx=px+m.rng.uniform(-.33,.33);yy=py+m.rng.uniform(-.10,.10)
            m.rock(xx,yy,1.12,.11,.085,.091,'leaf',6)
            if i%2==0:m.rock(xx,yy,1.20,.061,.050,.048,'flowers',6)
    ob=m.object(lot['name'],group);ob.location=(lot['x'],lot['y'],lot['z']+.10)
    ob.rotation_euler.z=math.radians(lot['angle'])


def buildings(city):
    from shopfronts import trade_house,party_walls
    foot=Mesh(8912)
    local={'Wharf weigh house':'longhouse','Landing granary':'workshop','Quayside chandlery':'workshop',
           'Quayside malt house':'straw tile','Riverside dyer':'longhouse','House of the weavers':'longhouse',
           'Upper river inn':'longhouse','Watch stair cottage':'longhouse','Turners hall':'longhouse',
           'Sacks and measures':'workshop','Southwest storehouse':'straw tile','Porters cottage':'longhouse',
           'Smithy and bellows':'workshop','Orchard traders':'longhouse','High mountain house':'longhouse'}
    for lot in city.lots:
        name=lot['name'];x,y,z,w,d,h=(lot[k] for k in ('x','y','z','w','d','h'))
        angle=lot['angle'];grp=QUAYS if name.startswith(('Wharf','Landing','Western net','Quayside')) else WARD
        # The foundations pass below the flattened terrain all the way around the lot.
        if lot.get('west'):foot.box(x,y,z-.84,w*.96,d*.94,.94,'ashlar',math.radians(angle),.085)
        else:foot.box(x,y,z-.68,w*.84,d*.84,.82,'ashlar',math.radians(angle),.07)
        if 'trade' in lot:
            trade_house(lot,grp);continue
        if name in local:
            street_house(lot,grp,local[name]);continue
        model(lot['asset'],name,grp,(x,y,z+.11),(w,d,h),angle)
        if lot['asset'] in ('house_01','inn_08','house_05') and len(name)%3!=1:
            a=math.radians(angle);ox=.23*w;oy=.11*d
            model('kenney_chimney',name+' • chimney',grp,(x+ox*math.cos(a)-oy*math.sin(a),
                  y+ox*math.sin(a)+oy*math.cos(a),z+h*.62),(.72,.72,h*.40),angle)
    foot.object('Stepped house foundations',WARD)
    party_walls(city.lots,WARD)
    props=[
      ('market_stand_32','Covered bread stall',663,449,3.5,2.4,3.10,-13),
      ('cart_34','Abandoned plaza wagon',1091,177,3.45,1.95,2.27,-24),
      ('well_24','Market yard well',1031,467,2.15,1.8,2.5,-12)]
    for key,name,u,v,w,d,h,deg in props:
        slot=city.slot(*xy(u,v),w,d,deg)
        if slot:
            x,y=slot;model(key,name,WARD if v<520 else FARM,(x,y,city.level(x,y)+.006),(w,d,h),deg)
    import random
    from shapely.geometry import Point
    from shapely.ops import nearest_points
    from plan import MARKET_COURT
    r=random.Random(193)
    for k,(u,v) in enumerate([(201,671),(172,688),(132,716),(273,659),(370,458),(550,493),(651,517),
                      (811,438),(844,391),(890,377),(927,443),(1072,180),(961,165),(694,449)]):
        x,y=xy(u,v)
        at=Point(x,y)
        if MARKET_COURT.covers(at):
            shop=min(city.lots,key=lambda l:l['foot'].distance(at))
            wall=nearest_points(shop['foot'],at)[0];dx,dy=x-wall.x,y-wall.y;le=math.hypot(dx,dy)
            if le>.001:x,y=wall.x+dx/le*.88,wall.y+dy/le*.88
        for i in range(r.randint(2,5)):
            key=r.choice(['barrel_23','crate_26','bags_21','bag_open_31'])
            slot=city.slot(x+(i%3)*.9,y+(i//3)*.84,.86,.78,0)
            if not slot:continue
            xx,yy=slot;h=r.uniform(.76,1.12)
            model(key,'Stores • '+str(k)+'-'+str(i),QUAYS if u<400 else WARD,
                  (xx,yy,city.level(xx,yy)+.005),(.86,.78,h),r.randrange(-30,31))
