"""Timber-frame terrace houses. Local -Y is the trading front and X spans the party walls."""
import math
from meshwork import Mesh,KEYS


def swatch(role,tone):
    return KEYS.index(role)*6+tone


def clay_roof(m,w,d,eave,peak,role,across=False):
    # Independent staggered pantiles with a rolled leading edge. The underlying
    # timber deck closes the eaves, including the half tiles at either end.
    breadth,run=(d,w) if across else (w,d)
    tone=m.rng.choice((0,1,2,5))
    def point(x,y,z):return (y,x,z) if across else (x,y,z)
    for side in (-1,1):
        def roof(t,y,offset=0):
            return point(side*breadth*.5*(1-t),y,eave+(peak-eave)*t+offset)
        m.solid([roof(0,-run/2),roof(0,run/2),roof(1,run/2),roof(1,-run/2)],(0,0,-.135),'beam')
        count=max(5,round(math.hypot(breadth*.5,peak-eave)/.45));cols=max(5,round(run/.43))
        for row in range(count):
            t=row/count;end=min(1,(row+1.08)/count)
            for col in range(-1,cols):
                a=max(-run/2,(col+.5*(row%2))*run/cols-run/2)+.006
                b=min(run/2,(col+1+.5*(row%2))*run/cols-run/2)-.006
                if b-a<.055:continue
                mid=(a+b)*.5;color=swatch(role,tone if m.rng.random()<.76 else m.rng.choice((0,1,2,5)))
                lip=[roof(t,a,.042),roof(t-.006,mid-.18*(b-a),.070),
                     roof(t-.012,mid+.16*(b-a),.074),roof(t+.005,b,.038)]
                high=[roof(end,a,.027),roof(end,mid-.18*(b-a),.051),
                      roof(end,mid+.16*(b-a),.055),roof(end,b,.023)]
                for k in range(3):
                    m.face([lip[k],lip[k+1],high[k+1],high[k]],color,(0,0,1))
                    low=[(x,y,z-.047) for x,y,z in lip[k:k+2]]
                    m.face([lip[k],lip[k+1],low[1],low[0]],color)
                m.face([lip[-1],high[-1],(high[-1][0],high[-1][1],high[-1][2]-.034),
                        (lip[-1][0],lip[-1][1],lip[-1][2]-.045)],color)
        for end in (-run/2,run/2):
            m.beam(roof(0,end,-.071),roof(1,end,-.040),.105,'oak',n=4)
    n=math.ceil(run/.44)
    for j in range(n):
        y0=run*(j/n-.5);y1=run*((j+1)/n-.5)
        m.beam(point(0,y0-.025,peak+.062),point(0,y1,peak+.066),.144,swatch(role,tone),.119,n=8)


def archway(m,x,y,width,spring):
    r=width*.5
    def point(t,rad,z,yy):return x+math.cos(t)*rad,yy,z+math.sin(t)*rad
    # An inset timber leaf with a separate stone reveal and a darker inner soffit.
    outline=[(x-r,y+.125,.06),(x+r,y+.125,.06)]+[point(i*math.pi/14,r,spring,y+.125) for i in range(15)]
    m.solid(outline,(0,.079,0),swatch('beam',0))
    for j in range(7):
        xx=(j-3)*width/7;top=spring+math.sqrt(max(0,r*r-xx*xx))
        m.box(x+xx,y+.098,.11,width/7-.015,.045,top-.15,swatch('oak',2 if j%3 else 0))
    for a in (.42,spring-.17):
        m.box(x-.03,y+.049,a,width*.82,.055,.064,'iron',bevel=.012)
    m.beam((x+r*.53,y+.032,.92),(x+r*.53,y-.028,.92),.055,'gold',n=8)
    for j in range(9):
        t0=j*math.pi/9+.009;t1=(j+1)*math.pi/9-.009
        band=.194+(.045 if j==4 else 0)
        m.solid([point(t0,r+.02,spring,y-.044),point(t0,r+band,spring,y-.044),
                 point(t1,r+band,spring,y-.044),point(t1,r+.02,spring,y-.044)],(0,.225,0),'ashlar')
    for i in range(4):
        for side in (-1,1):
            m.box(x+side*(r+.104),y+.039,.043+i*spring/4,.18,.23,spring/4-.012,'ashlar',bevel=.023)
    m.box(x,y+.04,.03,width+.49,.48,.11,'pavers',bevel=.035)


def window(m,x,y,z,w,h,face=-1,shutters=False):
    def band(xx,offset,zz,ww,depth,hh,material):
        m.box(x+xx,y+face*offset,z+zz,ww,depth,hh,material,bevel=.014)
    band(0,.020,0,w+.16,.15,h+.12,'beam')
    band(0,.101,.09,w-.06,.065,h-.07,'glazing')
    band(0,.154,.081,.055,.046,h-.02,'boards')
    band(0,.154,h*.51,w-.01,.046,.062,'boards')
    band(0,.053,-.074,w+.36,.30,.105,'ashlar')
    band(0,.072,h+.094,w+.24,.24,.080,'oak')
    if shutters:
        for sg in (-1,1):
            xx=sg*w*.68;band(xx,.018,.05,w*.26,.092,h*.93,'oak')
            for level in (.18,.66):band(xx,.070,h*level,w*.26,.043,.039,'iron')
            for i in range(4):band(xx,.072,h*(.29+i*.10),w*.235,.030,.033,'boards')


def cloth_canopy(m,x,y,z,w,reach,role):
    def loc(j,t):
        return (x+w*(j/7-.5),y-reach*t,z-.24*t-.13*math.sin(t*math.pi))
    for j in range(7):
        mat=swatch(role if j%3!=1 else 'linen',2)
        for k in range(4):
            t=k/4;u=(k+1)/4
            m.solid([loc(j,t),loc(j+1,t),loc(j+1,u),loc(j,u)],(0,0,-.029),mat)
        a,b=loc(j,1),loc(j+1,1);mid=(a[0]+b[0])*.5
        m.solid([a,b,(b[0],b[1],b[2]-.11),(mid,b[1],b[2]-.19),(a[0],a[1],a[2]-.11)],(0,.027,0),mat)
    for sg in (-1,1):
        xx=x+sg*(w*.5-.065)
        m.beam((xx,y,z-.66),(xx,y-reach,z-.25),.047,'iron',n=6)
    m.beam(loc(0,1),loc(7,1),.047,'oak',n=6)


def vessel(m,x,y,z,r,h,paint):
    m.lathe(x,y,[(z,.62*r,.62*r),(z+h*.15,r*.92,r*.92),(z+h*.53,r,r),
                 (z+h*.79,r*.76,r*.76),(z+h*.94,r*.54,r*.54),(z+h,r*.62,r*.62)],paint,10)
    m.lathe(x,y,[(z+h+.002,r*.45,r*.45),(z+h+.009,r*.45,r*.45)],'ink',10)


def wheel(m,x,y,z,r):
    n=12;p=[(x+r*math.cos(i*math.tau/n),y,z+r*math.sin(i*math.tau/n)) for i in range(n)]
    for j in range(n):
        m.beam(p[j],p[(j+1)%n],r*.096,'oak',n=5)
        if j%2==0:m.beam((x,y,z),p[j],r*.051,'boards',n=4)
    m.beam((x,y-.063,z),(x,y+.065,z),r*.17,'iron',n=8)


def merchandise(m,trade,x,y,w):
    desk=.78
    for pos in (-.40*w,.40*w):m.box(x+pos,y,.02,.105,.43,desk,'beam')
    m.box(x,y,desk,w,.54,.095,'boards',bevel=.027)
    m.box(x,y+.21,.34,w,.09,.17,'oak')
    top=desk+.103
    if trade in ('cloth','dye','weaver','leather','books'):
        for i in range(5):
            xx=x+(i-2)*w*.17;col=('wine','sail','willow','linen','glazing')[i]
            if trade=='books':
                for j in range(2+i%2):
                    m.box(xx,y,top+j*.061,w*.14,.33,.052,col,(i%3-1)*.08,.014)
            else:
                m.beam((xx,y+.22,top+.091),(xx,y-.228,top+.091),min(.119,w*.075),col,n=10)
                m.beam((xx,y-.201,top+.091),(xx,y-.239,top+.091),.048,'boards',n=8)
    elif trade in ('malt','grain','baker','chandler','inn','guild','herbs'):
        for i in range(3):
            xx=x+(i-1)*w*.29;rr=min(.185,w*.115)
            if trade in ('baker','grain','malt'):
                m.lathe(xx,y,[(top,rr*.67,rr*.67),(top+.17,rr,rr),(top+.22,rr*.97,rr*.97)],'oak',11)
                for j in range(5):
                    ang=j*2.40;m.rock(xx+.09*math.cos(ang),y+.089*math.sin(ang),top+.229,.090,.062,.067,'straw',7)
            elif trade=='herbs':
                vessel(m,xx,y,top,rr*.70,.29+.074*(i%2),('glazing','willow','ashlar')[i])
                if i==1:
                    for k in range(4):
                        ang=k*2.40;px=xx+.095*math.cos(ang);py=y+.095*math.sin(ang)
                        m.beam((xx,y,top+.35),(px,py,top+.53),.016,'oak',n=4)
                        m.rock(px,py,top+.55,.063,.042,.065,'leaf',6)
            else:vessel(m,xx,y,top,rr,.33+.055*(i%2),'ashlar' if i==1 else 'roof')
    elif trade=='scales':
        m.lathe(x,y,[(top,.20,.16),(top+.07,.16,.12)],'iron',8)
        m.beam((x,y,top+.04),(x,y,top+.69),.038,'gold',n=8)
        m.beam((x-w*.29,y,top+.56),(x+w*.29,y,top+.62),.032,'gold')
        for side in (-1,1):
            xx=x+side*w*.27
            for d in (-.10,.10):m.beam((xx,y,top+.58),(xx+d,y,top+.27),.014,'iron',n=4)
            m.lathe(xx,y,[(top+.24,.061,.061),(top+.27,.137,.137)],'gold',9)
    elif trade in ('wheel','cooper','hoist'):
        wheel(m,x,y-.29,top+.23,min(.33,w*.17))
        vessel(m,x+w*.28,y,top,.14,.26,'oak')
    else:
        for j in range(4):
            xx=x+(j-1.5)*w*.19
            m.beam((xx,y+.18,top+.035),(xx,y-.15,top+.035),.038,'oak',n=5)
            m.box(xx,y-.14,top+.030,.040,.21,.047,'iron',bevel=.010)


def forge(m,x,y):
    m.box(x,y,.02,1.38,.93,.58,'rock',bevel=.068)
    for sg in (-1,1):m.box(x+sg*.53,y,.57,.23,.85,.61,'ashlar',bevel=.034)
    m.box(x,y+.32,.57,1.05,.18,.58,'ink')
    for k in range(12):
        m.rock(x+m.rng.uniform(-.4,.4),y+m.rng.uniform(-.25,.23),.68,.105,.10,.085,'ember' if k%3 else 'ink',6)
    m.box(x,y,1.16,1.47,.97,.18,'ashlar',bevel=.044)
    m.lathe(x,y,[(1.34,.74,.48),(2.04,.34,.28),(2.87,.30,.24)],'rock',8)
    ax=x+1.31;m.lathe(ax,y,[(.02,.30,.27),(.48,.25,.23)],'oak',9)
    m.box(ax,y,.50,.53,.34,.15,'iron',bevel=.038)
    m.solid([(ax-.52,y-.13,.77),(ax+.43,y-.13,.77),(ax+.39,y-.13,.63),(ax-.22,y-.13,.59)],(0,.26,0),'iron')
    for i in range(3):
        px=x-.83-i*.12
        m.beam((px,y,.08),(px+.20,y+.02,1.35-i*.12),.035,'oak',n=5)


def oriel(m,x,y,z,width,height,cloth):
    # Five sides of an oak window bay catch both the sun and the cool skylight.
    pts=[(-.50,.01),(-.50,-.16),(-.34,-.38),(.34,-.38),(.50,-.16),(.50,.01)]
    def p(i,level):return x+pts[i][0]*width,y+pts[i][1],z+level
    m.solid([p(i,0) for i in range(6)],(0,0,-.12),'oak')
    m.solid([p(i,height) for i in range(6)],(0,0,.105),'oak')
    for i in range(5):
        m.face([p(i,.013),p(i+1,.013),p(i+1,height-.016),p(i,height-.016)],swatch('glazing',4))
        m.beam(p(i,.0),p(i,height),.042,'beam',n=4)
        m.beam(p(i,height*.56),p(i+1,height*.56),.036,'boards',n=4)
    for frac in (-.14,.14):m.box(x+width*frac,y-.397,z,.046,.048,height,'boards')
    m.solid([(x-width*.59,y+.04,z+height+.29),(x+width*.59,y+.04,z+height+.29),
             (x+width*.46,y-.47,z+height+.105),(x-width*.46,y-.47,z+height+.105)],(0,0,-.071),cloth)
    for sg in (-1,1):
        xx=x+sg*width*.30
        m.beam((xx,y-.008,z-.40),(xx,y-.327,z-.08),.079,'oak',n=4)


def hoist(m,x,y,z,reach):
    m.beam((x,y+.10,z),(x,y-reach,z+.09),.084,'oak',n=4)
    m.beam((x,y+.03,z-.56),(x,y-.68*reach,z+.04),.075,'beam',n=4)
    cy=y-reach+.08;cz=z-.07
    m.beam((x-.078,cy,cz),(x+.078,cy,cz),.118,'iron',n=9)
    m.beam((x,cy-.086,cz),(x,cy-.086,cz-.72),.018,'straw',n=5)
    m.beam((x,cy-.086,cz-.72),(x+.06,cy-.07,cz-.78),.023,'iron',n=6)


def house_details(m,lot,front,floor):
    w,d=lot['w'],lot['d'];trade=lot['trade']
    if trade in ('weaver','dye'):
        xx=w*.15;z=floor+.075
        for sg in (-1,1):
            m.beam((xx+sg*.71,front+.23,z-.33),(xx+sg*.71,front-.29,z+.02),.069,'oak',n=4)
        m.beam((xx-.78,front-.26,z+.04),(xx+.78,front-.26,z+.04),.052,'oak',n=6)
        for j,paint in enumerate(('glazing','wine','sail')):
            x0=xx+(j-1)*.445;bottom=z-.52-(.16 if j==1 else 0)
            for k in range(3):
                a=x0-.188+k*.125;b=a+.125
                m.solid([(a,front-.273,z+.07),(b,front-.273,z+.07),
                         (b,front-.27-.033*math.sin((k+1)*2),bottom+.025*(k%2)),
                         (a,front-.27-.033*math.sin(k*2),bottom+.025*((k+1)%2))],(0,.028,0),swatch(paint,1))
        if trade=='dye':
            px=w*.37;py=front+.17
            m.lathe(px,py,[(.01,.25,.25),(.16,.30,.30),(.53,.32,.32)],'boards',12)
            for zz in (.13,.47):m.lathe(px,py,[(zz,.32,.32),(zz+.041,.32,.32)],'iron',12)
            m.lathe(px,py,[(.53,.263,.263),(.537,.263,.263)],'glazing',12)
    if trade in ('guild','baker','herbs','chandler'):
        xx=w*.24;z=floor+.11;yy=front+.07
        m.box(xx,yy,z-.22,w*.28,.29,.22,'oak',bevel=.023)
        for k in range(12):
            px=xx+(k/11-.5)*w*.255;py=yy+m.rng.uniform(-.085,.083)
            m.rock(px,py,z+.038,.103,.09,.128,'leaf' if k%3 else 'willow',6)
            if k%2==0:m.rock(px,py-.013,z+.135,.045,.035,.052,'flowers',6)
    sg=lot.get('end_wall')
    if sg and w>4:
        xx=sg*(w*.5-.035)
        for j in range(3):
            cy=(j-1)*d*.22
            m.box(xx,cy,.3,.12,.112,max(.55,floor-.29),'oak')
        m.beam((xx,0,.43),(xx,d*.39,floor-.08),.068,'beam',n=4)
        if trade in ('baker','inn','chandler','malt'):
            cy=d*.08;cz=floor+.48
            m.box(xx+sg*.053,cy,cz,.105,.83,.87,'beam',bevel=.026)
            m.box(xx+sg*.11,cy,cz+.081,.049,.69,.71,'glazing',bevel=.012)
            m.box(xx+sg*.14,cy,cz+.079,.043,.053,.74,'boards')
            m.box(xx+sg*.14,cy,cz+.41,.043,.71,.055,'boards')
            m.box(xx+sg*.07,cy,cz-.047,.27,.97,.092,'ashlar',bevel=.02)


def smithy(lot,group):
    w,d,h=(lot[k] for k in ('w','d','h'));m=Mesh(18238);front=-d/2;rear=d*.49
    partition=d*.035;peak=h*.96;eave=h*.66
    m.box(0,(partition+rear)*.5,-.21,w*.91,rear-partition,.82,'ashlar',bevel=.058)
    m.box(0,(partition+rear)*.5,.58,w*.90,rear-partition,eave-.53,'chalk',bevel=.040)
    for xx in (-w*.44,-w*.14,w*.16,w*.44):
        m.box(xx,partition,.33,.20,.22,eave-.31,'beam',bevel=.018)
    for xx in (-w*.44,w*.44):
        m.solid([(xx,partition,eave),(xx,rear,eave),(xx,(partition+rear)*.5,peak)],(-math.copysign(.12,xx),0,0),'chalk')
    roof=Mesh(321);clay_roof(roof,w*.96,rear-partition+.24,eave,peak,'roof',True)
    m.append(roof,(0,(partition+rear)*.5,0))
    for x in (-w*.28,w*.25):window(m,x,partition-.058,eave-.94,.84,.62,shutters=True)
    # The blacksmith works under a separate street-facing, open timber porch.
    cx=w*.026;span=w*.87;depth=d*.48;cy=front+depth*.5+.04;ledge=2.52;apex=3.98
    roof=Mesh(943);clay_roof(roof,span,depth+.10,ledge,apex,'roof')
    m.append(roof,(cx,cy,0))
    for yy in (front+.16,partition-.06):
        for side in (-1,1):
            xx=cx+side*(span*.5-.18)
            m.box(xx,yy,-.04,.24,.27,.21,'ashlar',bevel=.025)
            m.box(xx,yy,.14,.16,.17,ledge-.16,'oak',bevel=.018)
            m.beam((xx,yy,ledge-.62),(xx-side*.66,yy,ledge-.09),.081,'oak',n=4)
            m.beam((xx,yy,ledge-.05),(cx,yy,apex-.08),.114,'beam',n=4)
        m.box(cx,yy,ledge-.095,span-.19,.17,.17,'beam')
        m.box(cx,yy,ledge-.023,.14,.15,apex-ledge,'oak')
    forge(m,cx-.69,front+depth*.64)
    # Separate bellows, cooling tub and smithing stock are visible in the open bay.
    bx=cx-1.91;by=front+depth*.63
    for j in range(3):
        m.lathe(bx,by,[(.29+j*.09,.44,.27),(.34+j*.09,.50,.29),(.38+j*.09,.43,.25)],'wine' if j%2 else 'beam',8)
    m.beam((bx+.08,by,.50),(bx+.78,by,.64),.082,'iron',.047,n=7)
    vessel(m,cx+span*.37,front+.62,.03,.33,.60,'oak')
    for j in range(5):
        px=cx+span*.31+j*.076
        m.beam((px,partition-.50,.05),(px-.13,partition-.12,1.23+.13*(j%3)),.049,'iron',n=5)
    px=-w*.30;py=d*.28
    m.box(px,py,eave-.035,.68,.65,peak-eave+.66,'rock',bevel=.05)
    m.box(px,py,peak+.59,.82,.81,.19,'ashlar',bevel=.04)
    m.box(px,py,peak+.772,.49,.47,.023,'ink')
    ob=m.object(lot['name'],group);ob.location=(lot['x'],lot['y'],lot['z']+.10)
    ob.rotation_euler.z=math.radians(lot['angle']);ob['town_house']=True;ob['trade']='forge'
    hearth=Mesh(437)
    for j in range(10):
        t=j*2.40;r=.31*math.sqrt(j/10)
        x=cx-.69+math.cos(t)*r;y=front+depth*.64+math.sin(t)*r*.5-.11
        hearth.rock(x,y,.753,.105,.074,.084,'ember',7)
        if j%3==1:
            hearth.lathe(x,y,[(.78,.091,.065),(.84,.109,.066),(1.01+.045*(j%2),.018,.016)],'ember',7)
    glow=hearth.object('Smithy • glowing coals',group);glow.parent=ob
    mat=glow.data.materials[0].copy();mat.name='Smithy • hot coals';shader=mat.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Emission Color'].default_value=(1,.205,.027,1);shader.inputs['Emission Strength'].default_value=3.0
    glow.data.materials[0]=mat
    return ob


def eave_front(lot):
    return lot['w']>3.8 and (lot['trade'] in ('malt','cloth','inn','baker') or lot['name']=='Watch stair cottage')


def trade_house(lot,group):
    name=lot['name'];trade=lot['trade'];m=Mesh(sum(map(ord,name))*73)
    if trade=='forge':return smithy(lot,group)
    w,d,h=(lot[k] for k in ('w','d','h'));half=w/2
    eave=h*(.635 if h>5.45 else .61);floor=min(2.23,eave*.61)
    front=-d/2;rear=d/2-.15
    # The cut-back shop and the jettied upper story both lie inside the surveyed roof envelope.
    inset=min(.85,d*.215)
    y=front+inset;upper=front+.22;back=rear-.02
    timber=swatch('beam',m.rng.choice((0,1,3)));plaster=swatch('chalk',m.rng.choice((0,1,2,4)))
    m.box(0,(y+back)/2,-.19,w-.12,back-y,.61,'ashlar',bevel=.048)
    m.box(0,(y+back)/2,.40,w-.16,back-y,floor-.35,plaster,bevel=.030)
    m.box(0,(upper+back)/2,floor,w-.105,back-upper,eave-floor+.02,plaster,bevel=.030)
    for yy in (upper,back):
        m.box(0,yy,floor-.102,w-.049,.15,.216,timber,bevel=.022)
        m.box(0,yy,eave-.145,w-.050,.16,.16,timber)
    step_face=front+.05;door_w=min(1.04,w*.213);door_x=-w*.265
    archway(m,door_x,y-.185,door_w,min(1.37,floor-.56))
    bays=max(2,round(w/1.9));span=w-.27
    for k in range(bays+1):
        xx=span*(k/bays-.5)
        m.box(xx,y-.023,.14,.147,.18,max(.20,floor-.14),timber,bevel=.018)
        for yy in (upper-.022,back+.012):
            m.box(xx,yy,floor-.055,.16,.14,eave-floor+.06,timber,bevel=.015)
        m.beam((xx,y-.085,floor-.53),(xx,upper-.025,floor-.091),.087,'oak',n=4)
        if k<bays and eave-floor>.84:
            mid=xx+span/(2*bays);ww=min(.83,span/bays*.43);hh=min(1.01,eave-floor-.30)
            bay=trade in ('inn','guild','weaver','books','chandler','scales') and k==(bays-1)//2
            if bay:oriel(m,mid,upper-.053,floor+.18,min(1.42,span/bays*.78),hh,swatch('roof',1))
            else:window(m,mid,upper-.041,floor+.19,ww,hh,shutters=w>3.9)
            if k%2==0:window(m,mid,back+.051,floor+.19,ww*.80,hh,face=1)
    for sg in (-1,1):
        xx=sg*(half-.069)
        m.box(xx,(y+back)/2,floor-.04,.13,back-y,.14,timber)
        for yy in (y,back):m.box(xx,yy,.34,.15,.15,floor-.33,timber)
        m.beam((xx,y+.12,floor+.10),(xx,(y+back)*.5,eave-.13),.071,timber,n=4)
    across=eave_front(lot)
    if across:
        for side in (-1,1):
            xx=side*(half-.081)
            m.solid([(xx,front+.10,eave),(xx,rear,eave),(xx,0,h-.04)],(-side*.13,0,0),plaster)
        # A street-facing dormer breaks the long eave.
        dw=min(1.65,w*.37);dz=eave+.27;rise=.80;off=-w*.13;fy=front+.27
        m.box(off,fy+.51,eave-.06,dw,1.02,.54,plaster)
        m.solid([(off-dw/2,fy,dz+.20),(off+dw/2,fy,dz+.20),(off,fy,dz+rise)],(0,.87,0),plaster)
        for side in (-1,1):
            m.solid([(off+side*dw*.57,fy-.10,dz+.16),(off+side*dw*.57,fy+1.05,dz+.16),
                     (off,fy+1.05,dz+rise+.12),(off,fy-.10,dz+rise+.12)],(0,0,-.09),'roof')
            m.beam((off+side*dw*.57,fy-.096,dz+.11),(off,fy-.096,dz+rise+.08),.067,'oak',n=4)
        window(m,off,fy-.024,eave+.025,dw*.36,.56)
    else:
        for yy,face in ((upper,-1),(back,1)):
            m.solid([(-half+.066,yy,eave-.045),(half-.066,yy,eave-.045),(0,yy,h-.062)],(0,-face*.12,0),plaster)
            yf=yy+face*.069
            m.box(0,yf,eave-.019,.155,.135,h-eave-.15,timber)
            for side in (-1,1):
                m.beam((side*(half-.10),yf,eave),(0,yf,h-.08),.097,timber,n=4)
                m.beam((side*half*.63,yf,eave+.035),(side*half*.21,yf,eave+(h-eave)*.62),.071,timber,n=4)
            if face<0 and h-eave>1.42:
                window(m,0,yf,eave+.14,min(.68,w*.15),min(.77,(h-eave)*.35))
                if trade in ('hoist','cooper','grain','guild'):
                    hoist(m,0,yf-.02,eave+(h-eave)*.78,.55)
                elif trade in ('weaver','books','scales'):
                    for sg in (-1,1):
                        for j in range(4):
                            t=j/4;u=(j+1)/4
                            def scroll(t):
                                return (sg*half*(.79-.62*t),yf-.026,eave+.09+(h-eave)*(.04+.49*t*t))
                            m.beam(scroll(t),scroll(u),.058,'oak',n=5)
    role='tilegold' if trade in ('malt','baker') and name not in ('Sacks and measures','Cross street bakehouse') else 'roof'
    clay_roof(m,w-.04,d-.04,eave,h,role,across)
    cx=w*.255;cy=d*.155;roof_z=eave+(h-eave)*(1-abs(2*cy/d if across else 2*cx/w))
    if trade not in ('cutler','grain','cloth'):
        end=max(roof_z+.79,h+.19);n=max(3,round((end-roof_z+.28)/.22))
        for j in range(n):
            zz=roof_z-.28+(end-roof_z+.28)*j/n;hh=(end-roof_z+.28)/n
            m.box(cx,cy,zz,.47,.49,hh-.009,'ashlar',bevel=.019)
        m.box(cx,cy,end-.033,.59,.60,.102,'ashlar',bevel=.018)
        m.box(cx,cy,end+.072,.36,.38,.028,'ink')
        for side in (-1,1):
            m.box(cx+side*.234,cy,end+.072,.095,.58,.095,'ashlar',bevel=.015)
            m.box(cx,cy+side*.24,end+.072,.405,.088,.095,'ashlar',bevel=.014)
    mid=w*.207;wares=w*.45
    m.box(mid,y-.042,.79,wares+.18,.15,min(.89,floor-.81),timber,bevel=.028)
    m.box(mid,y-.116,.88,wares-.065,.045,min(.69,floor-.90),'ink')
    if name=='Watch stair cottage':
        window(m,mid,y-.075,.82,min(.78,wares*.65),.84,shutters=True)
        vessel(m,w*.36,front+.18,.015,.19,.44,'roof')
    else:merchandise(m,trade,mid,y-.296,wares)
    if trade in ('dye','weaver','cloth','baker','scales','wheel','chandler'):
        cloth_canopy(m,mid,y-.029,floor+.054,min(w*.59,wares+.46),min(.76,inset-.045),
                    'wine' if trade in ('dye','cloth') else 'sail' if trade in ('baker','wheel') else 'glazing')
    if trade in ('wheel','cooper'):wheel(m,w*.36,step_face+.09,.44,.43)
    house_details(m,lot,front,floor)
    if trade in ('guild','inn','baker','hoist','forge'):
        sx=-w*.36
        m.beam((sx,upper,floor+.53),(sx,front+.028,floor+.53),.047,'iron',n=6)
        m.beam((sx,front+.045,floor+.53),(sx,front+.045,floor+.25),.022,'iron',n=5)
        m.box(sx,front+.07,floor-.10,.42,.093,.39,'oak',bevel=.04)
        m.lathe(sx,front+.042,[(floor+.02,.095,.095),(floor+.11,.096,.096)],'gold',8)
    ob=m.object(name,group);ob.location=(lot['x'],lot['y'],lot['z']+.10)
    ob.rotation_euler.z=math.radians(lot['angle']);ob['town_house']=True;ob['trade']=trade
    if 'block' in lot:ob['street_block']=lot['block']
    if 'attached' in lot:ob['adjoins']=lot['attached']
    return ob


def party_walls(lots,group):
    # One fire wall and one rainwater head belong to each pair, even when their
    # floors differ by a few courses. The top follows the lower of the two roofs.
    blocks={}
    for lot in lots:
        if lot.get('west'):blocks.setdefault(lot['block'],[]).append(lot)
    for block,plots in blocks.items():
        if len(plots)<2:continue
        m=Mesh(sum(map(ord,block)))
        for left,right in zip(plots,plots[1:]):
            a=math.radians(left['angle']);c,s=math.cos(a),math.sin(a);d=left['d']
            cx=left['x']+c*(left['w']/2+.035);cy=left['y']+s*(left['w']/2+.035)
            def xyz(x,y,z):return cx+x*c-y*s,cy+x*s+y*c,z
            def top(l,y):
                h=l['h'];e=h*(.635 if h>5.45 else .61)
                across=eave_front(l)
                return l['z']+.10+e+((h-e)*(1-min(1,abs(y)*2/d)) if across else 0)
            base=min(left['z'],right['z'])-.31;parts=math.ceil(d/.50)
            for k in range(parts):
                y0=d*(k/parts-.5)+.085;y1=d*((k+1)/parts-.5)+.085
                y0=min(y0,d*.5-.09);y1=min(y1,d*.5-.09)
                if y1<=y0:continue
                z0=min(top(left,y0),top(right,y0))+.055;z1=min(top(left,y1),top(right,y1))+.055
                m.solid([xyz(-.12,y0,base),xyz(-.12,y1,base),xyz(-.12,y1,z1),xyz(-.12,y0,z0)],
                        (.24*c,.24*s,0),swatch('ashlar',2))
                m.solid([xyz(-.156,y0+.006,z0+.06),xyz(.156,y0+.006,z0+.06),
                         xyz(.156,y1-.006,z1+.06),xyz(-.156,y1-.006,z1+.06)],(0,0,-.083),'ashlar')
            yf=-d*.5+.10;z=min(top(left,yf),top(right,yf))
            m.beam(xyz(0,yf-.072,base+.35),xyz(0,yf-.072,z-.13),.054,'iron',n=8)
            m.beam(xyz(0,yf-.072,z-.20),xyz(0,yf-.072,z+.04),.055,'iron',.103,n=8)
        ob=m.object(block+' • shared fire walls and rain heads',group)
        ob['party_wall_count']=len(plots)-1
