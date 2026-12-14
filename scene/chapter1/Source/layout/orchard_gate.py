"""The arriving orchard lane, oak-framed eastern gate and the receiving court beyond it."""
import math,random
from stone import *
from orchard_land import surface
from farmstead import shutters,roof_tile
from landing_sets import crate,barrel
from ferry_banks import fence
GX,GY=53.755,-24.48
from orchard_plan import COURT
def gateway():
    group('169 Orchard east approach / Battered stone posts and pegged oak gateway')
    z=surface(GX,GY)
    with frame(GX,GY,z,seed=11101):
        for side in (-1,1):
            x=side*1.94
            for j in range(10):
                hh=.335 if j<8 else .29
                zz=-.22+min(j,8)*.335+max(0,j-8)*.29
                wid=.70+(.14 if j in (0,1,8) else 0)
                block(x,.05,zz,wid,.97,hh-.007,ASH)
            block(x,.05,3.035,.88,1.08,.16,BOND)
            for yy in (-.39,.48):
                block(x,yy,3.187,.52,.28,.23,ASH)
            barrier(x,.05,.78,1.0)
            for py in (-.26,.36):
                beam((side*1.49,py,-.22),(side*1.49,py,2.77),.25,.25,'postwood')
                beam((side*1.50,py,1.73),(side*.65,py,2.56),.18,.21)
                for xx,zz in [(side*1.50,.56),(side*1.49,1.84),(side*.82,2.48)]:
                    box(xx,py-.137,zz,.081,.041,.083,'iron')
            beam((side*1.49,-.26,2.72),(side*1.49,.36,2.72),.27,.23)
            block(x*.972,-.39,-.18,.51,1.18,.34,BOND)
            beam((side*1.44,.38,.21),(side*1.44,1.1,1.75),.10,.11)
        for py in (-.26,.36):beam((-1.67,py,2.60),(1.67,py,2.60),.24,.28)
        beam((-1.64,-.27,2.82),(1.64,-.27,2.82),.21,.10)
        # Hinge scars and surviving straps; the clear gate passage is traversable from either side.
        for side in (-1,1):
            for z0 in (.58,1.41):box(side*1.49,-.415,z0,.28,.035,.068,'wheelrim')
        lantern(-1.94,-.535,1.66);light(-1.94,-.59,1.96,.72)
def guardhouse():
    group('170 Beyond the orchard / Gate clerk roof, shuttered door and rain barrel')
    x,y=57.38,-20.14;z=surface(x,y)
    with frame(x,y,z,-.06,seed=1192):
        box(0,0,-.81,3.16,2.55,1.05,BOND)
        box(0,0,.24,3.00,2.43,1.81,'plaster')
        for xx in (-1.43,-.55,1.43):beam((xx,-1.23,.15),(xx,-1.23,2.08),.14,.15)
        beam((-1.52,-1.24,2.02),(1.52,-1.24,2.02),.17,.16)
        for xx in (-1.5,1.5):
            pts=[(xx,-1.23,2.01),(xx,0,3.18),(xx,1.23,2.01)]
            poly('plaster',pts if xx>0 else pts[::-1],[(0,1),(.5,0),(1,1)])
            for s in (-1,1):beam((xx,s*1.31,1.99),(xx,0,3.19),.14,.15)
        for i in range(7):
            a=-1.72+i*.49;b=a+.50
            for side in (-1,1):
                for j in range(3):
                    if (i,side,j) in {(4,-1,1),(4,-1,2),(5,-1,2)}:continue
                    u=j/3;v=(j+1)/3
                    pts=[(a,side*u*1.47,3.24-u*1.25),(a,side*v*1.47,3.24-v*1.25),(b,side*v*1.47,3.24-v*1.25),(b,side*u*1.47,3.24-u*1.25)]
                    roof_tile(pts if side<0 else pts[::-1],'blueslate')
        for xx in (.49,1.02):beam((xx,0,3.15),(xx,-1.41,1.95),.10,.11,'soot')
        box(-.79,-1.27,.23,.79,.12,1.51,'door');shutters(.71,-1.28,.61)
        light(.74,-1.48,1.28,.68);barrel(1.48,-1.49,.02,.26,.71)
        box(-.84,.54,2.17,.46,.48,1.41,BOND);block(-.84,.54,3.55,.57,.59,.15)
        barrier(0,0,3.16,2.55)
def hedge():
    group('171 Orchard head / Dry-stone garden edge, footpath turn and late summer wildflowers')
    rng=random.Random(11081)
    fence([(56.79,-25.42),(58.73,-26.67),(60.81,-27.28)],surface)
    for i in range(95):
        x=rng.uniform(36.7,49.72);y=rng.choice([-42.2,-38.15,-31.89,-26.84])+rng.uniform(-.32,.19)
        card('town/hedge_bloom',x,y,surface(x,y)-.03,rng.uniform(.26,.53),rng.uniform(.20,.34),rng.uniform(-.48,.48),i%2==0)
    for i in range(16):
        x=rng.uniform(55.37,60.67);y=rng.uniform(-28.1,-25.64)
        card('town/hedge_bloom',x,y,surface(x,y)-.03,.42,.33,rng.random()*.39)

