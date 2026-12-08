"""True through arches, tower roofs, crenellated walls and stair flights."""
import math
from shapely.geometry import Point
from meshwork import Mesh, KEYS
from plan import NODES, LINKS, xy
from earth import CIVIC
from architecture import EAST

GATES={}


def brick_foot(m,x,z,w,d,h,y=0):
    rows=max(1,round(h/.56))
    for i in range(rows):
        n=max(1,round(w/.76)+(i%2 if w>1.1 else 0));ww=w/n
        for j in range(n):
            m.box(x-w/2+(j+.5)*ww,y,z+i*h/rows,ww-.018,d+(i%3)*.024,h/rows-.014,'ashlar',bevel=.037)


def arch(m,r,spring,d,band,*,bottom=0,top=None,jamb=.64,gothic=False,exposed=False):
    """Radial wedge stones and spandrels surround an aperture open across its full depth."""
    half=r+band;top=top or spring+r+band+.24
    for s in (-1,1):
        brick_foot(m,s*(r+(band+jamb)/2),bottom,band+jamb,d,spring-bottom)
        brick_foot(m,s*(half+jamb/2),spring,jamb,d,.52 if exposed else top-spring)
    seg=13 if not gothic else 16
    def pt(a,rad):
        xx=rad*math.cos(a);zz=rad*math.sin(a)
        return xx,spring+zz+(.38*rad*(1-abs(math.cos(a))) if gothic else 0)
    for i in range(seg):
        a=i*math.pi/seg;b=(i+1)*math.pi/seg
        i0,i1=pt(a+.005,r),pt(b-.005,r)
        o0,o1=pt(a+.003,r+band*(1.15 if i==seg//2 else 1)),pt(b-.003,r+band*(1.15 if i==seg//2 else 1))
        spr=[(x,-d/2-.055,z) for x,z in (i0,o0,o1,i1)]
        m.solid(spr,(0,d+.11,0),'ashlar')
        if not exposed and top>max(o0[1],o1[1])+.012:
            m.solid([(o0[0],-d*.48,o0[1]),(o1[0],-d*.48,o1[1]),
                     (o1[0],-d*.48,top),(o0[0],-d*.48,top)],(0,d*.96,0),'ashlar')
    return half+jamb


def tile_roof(m,w,d,eave,rise,hip=False,paint='roof'):
    if hip:
        p=[(-w/2,-d/2,eave),(w/2,-d/2,eave),(w/2,d/2,eave),(-w/2,d/2,eave)]
        ridge=max(0,w/2-d/2)
        ends=[(-ridge,0,eave+rise),(ridge,0,eave+rise)]
        for a,b,rs in [(0,1,[ends[1],ends[0]]),(1,2,[ends[1]]),(2,3,[ends[0],ends[1]]),(3,0,[ends[0]])]:
            face=[p[a],p[b]]+rs
            m.solid(face,(0,0,-.14),'roof','beam')
            aa,bb=p[a],p[b];ap,bp=rs[-1],rs[0]
            def position(t,s,h):
                return tuple((1-s)*((1-t)*aa[k]+t*ap[k])+s*((1-t)*bb[k]+t*bp[k])+(h if k==2 else 0) for k in range(3))
            rows=7
            for j in range(rows):
                lo=j/rows;hi=min(.99,(j+1.05)/rows);cols=max(2,round(math.dist(aa,bb)*(1-lo)/.48))
                for k in range(cols):
                    s0=k/cols+.003;s1=(k+1)/cols-.003
                    m.solid([position(lo,s0,.063),position(lo,s1,.063),
                             position(hi,s1,.043),position(hi,s0,.043)],(0,0,-.049),paint)
        m.beam((0,0,eave+rise),(0,0,eave+rise+.37),.07,'gold',.028)
    else:
        for sign in (-1,1):
            m.solid([(-w/2,sign*d/2,eave),(w/2,sign*d/2,eave),(w/2,0,eave+rise),
                     (-w/2,0,eave+rise)],(0,0,-.16),paint,'beam')
            rows=max(3,round(d*.75));cols=max(4,round(w/.51))
            for j in range(rows):
                t0=j/rows;t1=min(1,(j+1.14)/rows)
                for k in range(-1,cols):
                    x0=max(-w/2,-w/2+(k+.5*(j%2))*w/cols)+.006
                    x1=min(w/2,-w/2+(k+1+.5*(j%2))*w/cols)-.006
                    if x1-x0<.04:continue
                    y0=sign*d/2*(1-t0);y1=sign*d/2*(1-t1)
                    z0=eave+rise*t0+.08;z1=eave+rise*t1+.048
                    lip=(x1-x0)*.09
                    m.solid([(x0,y0+sign*.025,z0+.005),(x0+lip,y0+sign*.054,z0),
                             (x1-lip,y0+sign*.054,z0),(x1,y0+sign*.025,z0+.005),
                             (x1,y1,z1),(x0,y1,z1)],(0,0,-.067),paint)
        count=max(3,math.ceil(w/.46));z=eave+rise+.055
        for j in range(count):
            a=(j/count-.5)*w-.044;b=((j+1)/count-.5)*w+.018
            for k in range(7):
                lo,hi=k*math.pi/7,(k+1)*math.pi/7
                def ridge(x,r,t):return x,r*math.cos(t),z+r*math.sin(t)
                tone=KEYS.index(paint)*6+(j%3)
                m.solid([ridge(a,.16,lo),ridge(b,.138,lo),ridge(b,.138,hi),ridge(a,.16,hi)],(0,0,-.043),tone)


def pennant(m,x,y,z,w,h):
    m.beam((x-w*.68,y,z),(x+w*.68,y,z),.075,'oak')
    for k in range(10):
        a=-.5+k/10;b=a+.1
        def p(t,bottom):
            v=(.94-.24*abs(t)*2+.05*math.cos(t*12)) if bottom else .022
            return (x+w*t,y+.095*math.sin(14*t+v*1.7),z-v*h)
        m.solid([p(a,False),p(b,False),p(b,True),p(a,True)],(0,.032,0),'wine')


def gate(city,node,approach,kind):
    cx,cy=xy(*NODES[node]);ax,ay=xy(*NODES[approach]);rot=math.atan2(ax-cx,cy-ay)
    if kind=='pass':rot=math.radians(-12)
    if kind=='inner':rot=math.radians(-8)
    z=city.level(cx,cy);m=Mesh(len(node)*201)
    double=kind in ('main','pass')
    if double:r,spring,d,band,jamb=(2.03,2.34,2.18,.58,.48)
    elif kind=='house':r,spring,d,band,jamb=(1.54,1.68,2.12,.40,.47)
    elif kind=='inner':r,spring,d,band,jamb=(1.03,1.66,1.83,.32,.41)
    elif kind=='open':r,spring,d,band,jamb=(1.31,2.14,1.32,.39,.43)
    else:r,spring,d,band,jamb=(1.38,1.52,1.13,.33,.38)
    top=spring+r+band+.23
    hw=arch(m,r,spring,d,band,top=top,jamb=jamb,exposed=kind=='open')
    if kind!='open':m.box(0,0,top-.03,2*hw+.12,d+.13,.21,'ashlar',bevel=.06)
    else:
        for s in (-1,1):
            m.box(s*(hw-.22),0,spring+.48,.57,d+.15,.20,'ashlar',bevel=.06)
            m.box(s*(r+.22),0,spring-.08,.57,d+.18,.19,'ashlar',bevel=.05)
    if double:
        for s in (-1,1):
            dx=s*(hw+1.45);tower=Mesh(130+int(s));wide=3.22;depth=3.65
            for j in range(13):
                ww=wide*(1.09 if j<2 else 1)
                tower.box(0,0,-.48+j*.57,ww,depth+(ww-wide),.56,'ashlar',bevel=.055)
                for sign in (-1,1):
                    for k in range(3+(j%2)):
                        n=3+j%2
                        tower.box(-ww/2+(k+.5)*ww/n,sign*depth*.502,-.45+j*.57,
                                  ww/n-.036,.13,.53,'ashlar',bevel=.026)
            tower.box(0,0,6.82,3.63,3.99,.32,'ashlar',bevel=.08)
            for j in (-.65,.65):
                tower.box(j,-1.88,5.57,.23,.14,.70,'ink',bevel=.04)
            tower.box(0,0,7.12,3.23,3.62,.76,'chalk',bevel=.06)
            for j in (-.8,.8):tower.box(j,-1.83,7.28,.34,.10,.44,'ink')
            tile_roof(tower,4.0,4.25,7.92,2.0,True)
            if kind=='main':pennant(tower,0,-depth/2-.18,5.2,1.56,3.17)
            m.append(tower,(dx,0,0))
        hw+=3.10
        for j in (-2,-1,0,1,2):m.box(j*.90,0,top+.16,.56,d*.9,.48,'ashlar',bevel=.045)
    elif kind in ('house','inner'):
        attic=1.43 if kind=='house' else .87
        m.box(0,0,top+.16,2*hw-.12,d-.10,attic,'chalk',bevel=.035)
        for s in (-1,1):
            m.box(s*(hw-.17),-d/2,top+.12,.15,.18,attic+.06,'beam')
            m.box(s*.80,-d/2,top+.44,.30,.14,attic*.43,'glazing',bevel=.03)
            m.box(s*.80,-d/2-.05,top+.46,.48,.21,.105,'oak',bevel=.018)
            m.solid([(s*(hw-.05),-d/2,top+attic+.11),(s*(hw-.05),d/2,top+attic+.11),
                     (s*(hw-.05),0,top+attic+1.55)],(-s*.14,0,0),'chalk')
            if kind=='inner':
                # Door leaves are parked against the inside of each jamb.
                m.box(s*(r-.04),.33,.01,.09,1.04,1.81,'oak',bevel=.028)
                for hh in (.43,1.29):m.box(s*(r-.082),.33,hh,.06,.98,.072,'iron')
        m.box(0,-d/2,top+.16,2*hw,.13,.16,'beam')
        m.box(0,-d/2,top+attic,2*hw,.16,.16,'beam')
        tile_roof(m,2*hw+.60,d+1.10,top+attic+.20,1.55 if kind=='house' else 1.20)
    elif kind=='cross':tile_roof(m,2*hw+.36,d+.72,top+.25,.78)
    ob=m.object({'small_arch':'Orchard • open low-wall wicket','tower_gate':'Orchard • tiled upper gatehouse',
       'orchard_inner':'Orchard • inner ward gate and opened oak doors',
       'main_gate':'Stone bridge • twin-tower town gate','pass_gate':'Snow pass • twin-tower gate',
       'west_wicket':'West ward • covered cross-street arch'}[node],EAST if node in ('small_arch','tower_gate','orchard_inner') else CIVIC)
    ob.location=(cx,cy,z);ob.rotation_euler.z=rot;ob['through_width_m']=2*r
    GATES[node]=dict(pos=(cx,cy,z),rot=rot,hw=hw,r=r,spring=spring,depth=d)


def socket(node,side):
    a=GATES[node];x,y,z=a['pos'];w=a['hw']*side
    return x+w*math.cos(a['rot']),y+w*math.sin(a['rot'])


def wallpath(m,city,points,h=.97,width=.72,crenels=False):
    from west_quarter import ALLEY,UPPER_LINK
    pts=[xy(*p) if not isinstance(p[0],str) else socket(*p) for p in points]
    # Each road centerline owns a continuous corridor, including at cross streets.
    for a,b in zip(pts,pts[1:]):
        dx,dy=b[0]-a[0],b[1]-a[1];dist=math.hypot(dx,dy);n=max(1,round(dist/.93))
        ang=math.atan2(dy,dx);rows=max(2,round(h/.51))
        def open_street(x,y):
            point=Point(x,y);margin=width*.5+dist/n*.5+.17
            return (UPPER_LINK.distance(point)<.71+margin or ALLEY.distance(point)<.84+margin or
                    any(line.distance(point)<w*.43 for _,_,w,line in LINKS))
        for i in range(n):
            t=(i+.5)/n;x=a[0]+t*dx;y=a[1]+t*dy
            if open_street(x,y):continue
            z=city.level(x,y)
            m.box(x,y,z-.6,dist/n+.038,width*.88,h+.59,'ashlar',ang)
            for j in range(rows):
                tt=(i+.50+.24*(j%2))/n
                xx=a[0]+tt*dx;yy=a[1]+tt*dy
                m.box(xx,yy,z+j*h/rows-.01,dist/n-.021,width+(j%3)*.024,h/rows-.018,'ashlar',ang,.038)
            m.box(x,y,z+h-.012,dist/n+.025,width+.16,.145,'ashlar',ang,.045)
            if crenels and i%2==0:m.box(x,y,z+h+.10,dist/n*.73,width+.04,.40,'ashlar',ang,.04)


def fortifications(city):
    for node,approach,kind in [('small_arch','orchard_lane','open'),('tower_gate','upper_orchard_steps','house'),
        ('orchard_inner','tower_gate','inner'),
        ('main_gate','bridge_head','main'),('pass_gate','square','pass'),('west_wicket','grain_hall','cross')]:
        gate(city,node,approach,kind)
    m=Mesh(18344)
    for pts,h,w,c in [
        ([(359,507),(401,477),(464,478),(498,485)],2.05,1,True),
        ([(498,485),(502,523),(616,548),(672,562),('main_gate',-1)],2.45,1.12,True),
        ([('main_gate',1),(914,556),(937,548),('small_arch',-1)],2.0,.99,True),
        ([('small_arch',1),(1015,529),(1094,497),(1155,461),(1199,435)],1.38,.84,False),
        ([('small_arch',1),(1009,581),(1032,607),(1082,624),(1151,631),(1191,613)],.90,.66,False),
        ([(1136,337),(1176,357),(1190,382),(1229,401),('tower_gate',-1)],2.50,1.02,True),
        ([('tower_gate',1),(1355,441),(1386,454)],2.18,.98,True),
        ([(1182,328),(1210,344),('orchard_inner',-1)],1.44,.79,False),
        ([('orchard_inner',1),(1273,359),(1286,364)],1.08,.71,False),
        ([(516,397),(549,394),('west_wicket',-1)],2.0,.9,True),
        ([('west_wicket',1),(683,432),(718,443)],2.30,1.0,True),
        ([(806,207),(832,172),(875,151),(913,142)],2.3,1.04,True),
        ([('pass_gate',1),(1225,181),(1265,218),(1325,237),(1366,259)],2.30,1.02,True),
        ([(1161,740),(1193,762),(1277,771),(1357,721)],.65,.62,False)]:
        wallpath(m,city,pts,h,w,c)
    m.object('Coursed town walls and orchard terraces',CIVIC)
