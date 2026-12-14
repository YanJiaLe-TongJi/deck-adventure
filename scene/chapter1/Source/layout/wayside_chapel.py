"""Roofless wayside chapel: pierced gable and oculus, sheltered votive fire and fallen nave."""
from stone import *
from joins import arch_section
from surface import clip,border,subtract,signed_area
from farmstead import roof_tile
from landing_sets import barrel,crate
from granary import sack
from orchard_plan import FACADE,CHURCH_Z
from orchard_land import surface

LIME='town/limestone'
def opening(cx,base,spring,r,rz):
    return [(cx-r,base),(cx+r,base)]+[(cx+r*math.cos(i*math.pi/16),spring+rz*math.sin(i*math.pi/16)) for i in range(17)]
def prism(face,depth,mat,cell,offset):
    u,v=(cell%4+.04)/4,(cell//4+.04)/4
    xmin=min(x for x,z in face);xmax=max(x for x,z in face)
    zmin=min(z for x,z in face);zmax=max(z for x,z in face)
    uv=[(u+.216*(x-xmin)/max(.02,xmax-xmin),v+.211*(zmax-z)/max(.02,zmax-zmin)) for x,z in face]
    loops=[[(x,y,z) for x,z in face] for y in (offset-depth/2,offset+depth/2)]
    poly(mat,loops[0],uv);poly(mat,loops[1][::-1],uv[::-1])
    for i,j in zip(range(len(face)),list(range(1,len(face)))+[0]):
        poly(BOND,[loops[0][j],loops[0][i],loops[1][i],loops[1][j]],[(0,.27),(.58,.27),(.58,0),(0,0)])
def gable():
    group('161 Wayside chapel / Stepped limestone gable, open door, paired lancets and oculus')
    cuts=[opening(0,-.8,1.48,.81,.84),opening(-.52,2.80,3.57,.315,.38),opening(.52,2.80,3.57,.315,.38),
          [(.215*math.cos(i*math.tau/20),4.54+.215*math.sin(i*math.tau/20)) for i in range(20)]]
    edges=[border(h,0,1) for h in cuts];rng=random.Random(9069)
    # A decreasing span leaves the small stair-step silhouette in the concept crop.
    widths=[2.,2.,2.,2.,1.97,1.96,1.88,1.82,1.72,1.63,1.56,1.54,1.44,1.30,1.07,.87,.62,.38]
    with frame(*FACADE,CHURCH_Z,seed=907):
        for j,half in enumerate(widths):
            z=-.35+j*.30;x=-half
            # Recess the rubble bedding behind the dress stones. Mortar joints
            # transmit no sky light; the door, both lancets and the oculus do.
            bed=[[(-half+.012,z), (half-.012,z), (half-.012,z+.30), (-half+.012,z+.30)]]
            for boundary in edges:
                bed=[piece for face in bed for piece in subtract(face,boundary,0,1)]
            for face in bed:prism(face,.48,BOND,3,0.)
            while x<half-.016:
                step=min(half-x,rng.uniform(.51,.79) if x>-half+.01 else (.40 if j%2 else .73))
                if half-x-step<.23:step=half-x
                face=[(x+.005,z+.003),(x+step-.005,z+.003),(x+step-.005,z+.297),(x+.005,z+.297)]
                parts=[face]
                for boundary in edges:parts=[b for sub in parts for b in subtract(sub,boundary,0,1)]
                cell=rng.randrange(16);width=.62+rng.uniform(-.017,.018);off=rng.uniform(-.009,.009)
                for part in parts:
                    if abs(signed_area(part,0,1))>.00001:prism(part,width,ASH,cell,off)
                x+=step
        for x,z,r,rz,t in [(0,1.48,.81,.84,.18),(-.52,3.57,.315,.38,.108),(.52,3.57,.315,.38,.108)]:
            arch_section(x,-.01,z,r,rz,t,.74,LIME,13 if r>.5 else 9)
            base=0 if r>.5 else 2.80;count=4 if r>.5 else 3
            for side in (-1,1):
                for j in range(count):
                    block(x+side*(r+t*.50),-.012,base+j*(z-base)/count,t,.72,(z-base)/count-.01,LIME)
        for j in range(14):
            face=[(r*math.cos(k*math.tau/14),4.54+r*math.sin(k*math.tau/14)) for k,r in [(j,.215),(j,.323),(j+1,.323),(j+1,.215)]]
            prism(face,.71,LIME,2+j%9,-.008)
        for xa,xb in [(-1.90,-.88),(.88,1.90)]:barrier((xa+xb)/2,0,xb-xa,.69)
        for xa,xb in [(-1.72,-.95),(-.90,-.14),(-.11,.66),(.69,1.70)]:
            block((xa+xb)/2,0,2.54,xb-xa,.80,.115,LIME)
        for side in (-1,1):
            with frame(side*1.83,.16,0):
                for z,wd,dep,hh in [(-.27,.79,1.13,.68),(.40,.67,.99,.62),(1.02,.56,.87,.55),(1.57,.46,.76,.53)]:
                    block(0,0,z,wd,dep,hh,ASH)
                barrier(0,0,.72,.96)
        card('road/ivy',1.42,-.43,.26,.74,.95,.025)
def sanctuary():
    group('162 Wayside chapel / Open nave, ruined clerestory return, and fieldstone boundary')
    x,y=FACADE
    with frame(x,y,CHURCH_Z,seed=916):
        for side in (-1,1):
            for i,(depth,high) in enumerate([(.63,1.98),(1.49,1.40),(2.43,.80),(3.36,1.08)]):
                with frame(side*1.68,depth,0,math.pi/2):
                    courses(-.44,.44,0,-.19,high+.17,.46,False)
            barrier(side*1.68,1.93,.45,3.60)
        for xx,h in [(-1.20,1.19),(-.36,.76),(.46,.58),(1.26,.85)]:
            courses(xx-.41,xx+.41,3.54,-.10,h,.45,False)
        barrier(0,3.54,3.27,.46)
        with frame(-.12,2.65,0):
            box(0,0,-.12,.89,.53,.69,BOND);block(0,0,.55,1.12,.64,.15,LIME)
            for n in range(3):cylinder(-.31+n*.12,.04,.70,[(0,.041),(.14+n*.04,.035)],'wick',6)
            light(-.15,-.06,.93,.27);barrier(0,0,1.10,.65)
        for i in range(3):
            block(2.27+i*.33,.40+(.28 if i==1 else 0),-.11,.48,.38,.23+i*.038,BOND)
        beam((1.12,2.73,.56),(1.48,1.04,.16),.145,.16,'soot')
    # The roofless church has a service opening on its street side, next to the brazier.
    with frame(x-3.08,y-.22,CHURCH_Z,seed=918):
        courses(-1.09,1.09,.78,-.14,1.90,.39,False)
        for xx in (-.97,.99):
            for yy,h in [(-.98,1.52),(.71,2.09)]:
                block(xx,yy,-.16,.32,.33,.28,BOND);beam((xx,yy,.08),(xx,yy,h),.16,.17,OAK)
            beam((xx,-1.14,1.60),(xx,.97,2.28),.14,.17)
        for i in range(7):
            xx=-1.19+i*.345
            for j in range(3):
                if i==0 and j==0:continue
                ya=-1.19+j*.72;yb=ya+.71;za=1.56+(ya+1.19)*.321
                ps=[(xx,ya,za),(xx+.342,ya,za),(xx+.342,yb,za+.228),(xx,yb,za+.228)]
                roof_tile(ps,'shingles')
        beam((-1.18,-1.11,1.52),(1.18,-1.11,1.52),.14,.15)
        barrel(-.67,.21,0,.25,.62);crate(.55,.28,.01,.53)
        cylinder(0,-.58,.035,[(0,.27),(.28,.16),(.45,.37),(.53,.39)],'wheelrim',12)
        cylinder(0,-.58,.552,[(0,.336),(.033,.342)],'coals',12)
        card('fire_strip',0,-.61,.573,.82,1.02);light(0,-.81,.98,1.20);barrier(0,-.57,.73,.66);barrier(0,.74,2.28,.42)
def walls():
    from ferry_banks import fence
    group('163 Chapel yard / Collapsed nave wall, grave markers and approach rails')
    cx,cy=FACADE
    for pts in [[(36.75,-52.42),(39.58,-51.08),(41.91,-50.83)],[(46.91,-50.67),(49.36,-48.96),(50.58,-47.34)]]:
        fence(pts,surface)
    for i,(x,y,h) in enumerate([(47.35,-44.23,.90),(47.63,-43.35,.39),(47.84,-42.64,.67),(39.00,-44.32,.82),(38.76,-45.53,.46)]):
        with frame(x,y,surface(x,y),.07*(i-2)):
            block(0,0,-.13,.61,.41,.29,BOND);block(0,0,.15,.46,.28,h,LIME)
            block(0,0,h+.12,.39,.28,.14,BOND);barrier(0,0,.51,.39)

