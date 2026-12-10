"""Terrace walls, apple trees with load-bearing branches and fruit-drying machinery."""
import math,random
from functools import lru_cache
from stone import *
from farmstead import roof_tile,shutters
from landing_sets import crate,barrel
from rural_detail import boulder
from orchard_land import surface
from orchard_plan import lane
from layout import ROOT
FRUIT=['town/apple_bough'+str(i) for i in range(3)]
# Keep the picker's aisle open between the second and third rows.
TREES=[(38.6,-39.86),(42.10,-40.13),(45.53,-39.47),(48.49,-39.83),
       (37.96,-35.47),(41.11,-35.61),(44.34,-35.49),(47.50,-35.68),
       (39.28,-29.51),(42.82,-29.65),(46.31,-29.47),(49.24,-29.11)]
@lru_cache(None)
def opaque_rows(index):
    import bpy
    im=bpy.data.images.load(str(ROOT/'Assets'/(FRUIT[index]+'.png')),check_existing=True)
    width,height=im.size
    rgba=list(im.pixels[:]);active={};rects=[]
    for row in range(height+1):
        runs=[];start=None
        for col in range(width+1):
            hit=row<height and col<width and rgba[(width*row+col)*4+3]>.5
            if hit and start is None:start=col
            if not hit and start is not None:runs.append((start,col));start=None
        for span in list(active):
            if span not in runs:rects.append((*span,active.pop(span),row))
        for span in runs:active.setdefault(span,row)
    return [(l/width,r/width,b/height,t/height) for l,r,b,t in rects]
def leaves(index,cx,cy,base,width,height,yaw):
    # Exact occupied pixel runs receive and cast light. Clear texels never enter the shadow atlas.
    with frame(cx,cy,base,yaw):
        for l,r,b,t in opaque_rows(index):
            us=[(l,b),(r,b),(r,t),(l,t)]
            poly(FRUIT[index],[((u-.5)*width,0,v*height) for u,v in us],[(u,1-v) for u,v in us])
def tree(x,y,h,seed,dead=False):
    rng=random.Random(seed)
    with frame(x,y,surface(x,y),rng.uniform(-.28,.28),seed=seed):
        trunk=[(0,0,-.20),(.03,.015,h*.20),(-.09,.04,h*.37),(.01,.06,h*.56)]
        for i,(src,dst) in enumerate(zip(trunk,trunk[1:])):beam(src,dst,h*(.113-.018*i),h*(.105-.016*i),'beamwood')
        for i in range(4):
            angle=(i+.4)*math.tau/4+.39;dx=math.cos(angle);dy=math.sin(angle)
            beam((.03*dx,.03*dy,.21),(.36*dx,.28*dy,-.06),.115,.115,'beamwood')
        for j,(dx,dy,frac) in enumerate([(-.23,.03,.76),(.21,.10,.81),(-.06,.17,.93),(.06,-.13,.73)]):
            branch=(h*dx*.54,dy*h*.45,h*(frac-.21));tip=(dx*h,dy*h,h*frac)
            beam(trunk[2],branch,h*.065,h*.077,'beamwood')
            beam(branch,tip,.101,.115,'beamwood')
            if not dead or j==2:
                width=h*(.56+rng.random()*.13);high=width*.76
                leaves((j+seed)%3,tip[0],tip[1],tip[2]-.39*high,width,high,rng.uniform(-.43,.43))
            else:beam(tip,(tip[0]+.18,tip[1]-.14,tip[2]+.11),.058,.05,'soot')
        barrier(0,.03,.43,.41)
def orchard():
    group('164 Apple terraces / Gnarled branched trunks, individually painted fruit and pruned limbs')
    rng=random.Random(1018)
    for i,(x,y) in enumerate(TREES):tree(x,y,rng.uniform(2.37,3.15),1081+i*11,dead=i==4)
def wall_seg(x0,x1,y):
    rng=random.Random(round(-y*417));x=x0
    while x<x1-.02:
        w=min(x1-x,rng.uniform(.68,.94))
        if x1-x-w<.25:w=x1-x
        cx=x+w/2;lo=min(surface(cx,y-.41),surface(cx,y-.22))-.22;top=surface(cx,y+.50)+.11
        h=max(.24,top-lo);count=max(1,round(h/.36))
        for i in range(count):block(cx+(i%2)*.01,y,lo+i*h/count,w-.014,.48+.045*(1-i/count),h/count-.009,ASH)
        block(cx,y,lo+h,w-.009,.55,.105,BOND)
        x+=w
    barrier((x0+x1)/2,y,x1-x0,.50)
def masonry():
    group('165 Orchard masonry / Three bonded terrace fronts and crooked roadside kerb')
    for x0,x1,y in [(37.85,47.55,-41.78),(38.10,49.28,-37.26),(37.96,48.17,-31.29)]:
        wall_seg(x0,x1,y)
    from ferry_banks import fence
    fence([(54.23,-43.04),(54.81,-40.43),(54.77,-38.03)],surface)
    fence([(53.81,-33.14),(55.46,-29.95),(55.98,-27.12)],surface)
    inner=[(49.92,-43.56),(50.77,-41.48),(51.08,-39.74),(50.77,-37.67),(49.99,-35.26)]
    for a,b in zip(inner,inner[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy);n=math.ceil(length/.70)
        for j in range(n):
            t=(j+.5)/n;x=a[0]+t*dx;y=a[1]+t*dy
            with frame(x,y,surface(x,y),math.atan2(dy,dx)):
                block(0,0,-.14,length/n-.021,.31,.31 if j%5 else .23)
def press():
    group('166 Cider press / Oak screw, stave basket, juice board and weathered lean-to')
    x,y=44.36,-26.82
    with frame(x,y,surface(x,y),-.06,seed=1031):
        box(0,0,-.44,2.33,1.40,.50,BOND)
        for xx in (-.83,.84):beam((xx,0,.05),(xx,0,1.72),.20,.18)
        beam((-.97,0,1.57),(.99,0,1.57),.21,.22)
        beam((0,0,.79),(0,0,1.91),.14,.14,'iron')
        beam((-.66,-.08,1.87),(.66,.08,1.87),.083,.09)
        for j in range(8):
            a=j*math.tau/8
            beam((.13*math.cos(a),.13*math.sin(a),1.11+.044*j),(.13*math.cos(a+.8),.13*math.sin(a+.8),1.15+.044*j),.04,.041)
        for j in range(14):
            a=j*math.tau/14
            beam((.41*math.cos(a),.41*math.sin(a),.16),(.45*math.cos(a),.45*math.sin(a),.82),.155,.09,'staves')
        for z in (.26,.68):cylinder(0,0,z,[(0,.458),(.044,.458)],'wheelrim',14)
        box(0,0,.79,.69,.67,.10,'postwood');box(0,-.31,.09,1.18,1.12,.078,'postwood')
        barrel(1.15,-.63,.01,.23,.45);crate(-1.05,-.65,.03,.55);barrier(0,0,2.46,1.66)
def backdrop():
    group('167 East wall / Rubble-faced orchard enclosure and row of store cottages')
    # The two ends mark the footing of the east gate; its clear centre lines up with the upper lane.
    for a,b in [(34.28,51.66),(55.85,62.2)]:
        n=math.ceil((b-a)/1.22)
        for j in range(n):
            x=a+(b-a)*(j+.5)/n;y=-24.48;z=surface(x,y)
            with frame(x,y,z,seed=1060+j):
                box(0,0,-.49,(b-a)/n,.84,1.93,BOND)
                block(0,0,1.44,(b-a)/n-.012,.93,.16,LIME if j%4 else ASH)
                if j%4!=1:block(0,0,1.59,.65,.68,.31,BOND)
                if j%4==0:pier(0,-.08,-.15,.90,1.92)
        barrier((a+b)/2,-24.48,b-a,.92)
    for xa,xb in [(38.3,46.2),(46.44,51.6),(55.84,61.67)]:
        le=xb-xa
        for j in range(math.ceil(le/.78)):
            wid=le/math.ceil(le/.78);xx=xa+(j+.5)*wid;yy=-18.24
            with frame(xx,yy,surface(xx,yy),seed=881+j):
                box(0,0,-.34,wid,.53,1.38,BOND);block(0,0,1.04,wid-.014,.64,.15,ASH)
                if j%3!=1:block(0,0,1.18,.46,.49,.20,ASH)
    for i,(x,y,w,d,roof) in enumerate([(40.56,-22.52,3.50,2.43,'shingles'),(47.10,-22.33,3.09,2.32,'blueslate')]):
        with frame(x,y,surface(x,y)+1.02+.16*i,seed=1056+i):
            # Raised front storey is seen above the orchard wall from the southern road.
            box(0,0,-1.53,w,d,1.68,BOND)
            for j in range(3):block(-w*.4+j*.54,-d/2-.035,.16,.51,.21,.35,BOND)
            box(0,0,.15,w,d,.04,BOND);box(0,0,.19,w,d,1.64,'plaster')
            for xx in [-w/2,-.32,w/2]:beam((xx,-d/2-.035,.18),(xx,-d/2-.035,1.86),.105,.119)
            shutters(w*.22,-d/2-.06,.53);box(-w*.26,-d/2-.051,.16,.75,.11,1.27,'door')
            for side in (-1,1):
                beam((-w*.5,0,2.96),(-w*.5,side*d*.56,1.82),.11,.13)
                ps=[(-w*.56,0,2.96),(-w*.56,side*d*.59,1.81),(w*.56,side*d*.59,1.81),(w*.56,0,2.96)]
                roof_tile(ps if side<0 else ps[::-1],roof)
            for xx in [-w/2,w/2]:
                ps=[(xx,-d/2,1.80),(xx,0,2.96),(xx,d/2,1.80)]
                poly('plaster',ps if xx<0 else ps[::-1],[(0,1),(.5,0),(1,1)])
            box(-.82,.32,2.29,.45,.51,1.18,BOND);barrier(0,0,w,d);light(w*.23,-d/2-.25,1.08,.45)
LIME='town/limestone'
def verge():
    group('168 Orchard harvest / Split gathering crates, windfalls and winter grass')
    rng=random.Random(10091)
    for i,(x,y) in enumerate(TREES):
        for j in range(6):
            a=rng.random()*math.tau;r=rng.uniform(.35,.91);px=x+r*math.cos(a);py=y+r*math.sin(a)
            card('town/sedge',px,py,surface(px,py)-.03,.27+rng.random()*.24,.21+rng.random()*.15,.12*(i%3))
    for x,y in [(47.66,-33.83),(47.96,-34.33),(48.47,-34.11)]:
        crate(x,y,surface(x,y)-.03,.46)
        barrier(x,y,.43,.46)
    for i in range(12):
        x=56.7+rng.random()*5.9;y=-44.2+rng.random()*13.1
        boulder(x,y,surface(x,y)-.08,rng.uniform(.25,.59),rng.uniform(.21,.50),1099+i,True)

