"""East ferry office and west freight house, built as working timber structures."""
from stone import *
from farmstead import shutters,roof_tile
from granary import sack
import ferry_survey as s

def barrel(x,y,z,r=.34,h=.85):
    cylinder(x,y,z,[(0,r*.84),(.09*h,r*.94),(.45*h,r*1.08),(.74*h,r),(.96*h,r*.89),(h,r*.91)],'staves',14)
    for t,rr in [(.13,.995),(.42,1.09),(.81,.985),(.97,.925)]:
        cylinder(x,y,z+t*h,[(0,r*rr),(.045*h,r*rr)],'wheelrim',14)
def crate(x,y,z,w):
    box(x,y,z,w,w*.88,w*.89,'crateboards')
    for yy in [y-w*.451,y+w*.451]:
        beam((x-w*.45,yy,z+.07),(x+w*.45,yy,z+w*.80),.063,.065,'beamwood')
        for xx in [x-w*.44,x+w*.44]:beam((xx,yy,z+.02),(xx,yy,z+w*.87),.054,.073)
def rope(points,width=.030):
    for a,b in zip(points,points[1:]):beam(a,b,width,width,'postwood')
def net(x,y,z):
    def node(i,j):
        return (x+i*.20,y-.069*math.sin(i*.58)-.025*j,z-.21*j-.19*math.sin(math.pi*i/9)+.055*math.sin(j*.6+i*.6))
    for i in range(9):
        for j in range(4):
            if (i,j) in [(4,2),(4,3),(6,1)]:continue
            rope([node(i,j),node(i+1,j+1)],.018);rope([node(i+1,j),node(i,j+1)],.018)
    rope([node(i,0) for i in range(10)],.046)
def roof(w,d,eave,ridge,material,gaps=()):
    # The forward slope is divided into overlapping courses with a broken eaves line.
    for sign in (-1,1):
        for j in range(4):
            for k in range(7):
                if sign==-1 and (j,k) in gaps:continue
                x0=-w/2+w*k/7.;x1=x0+w/7.;f=j/4.;g=(j+1)/4.
                y0=sign*d*.5*f;y1=sign*d*.5*g
                z0=ridge+(eave-ridge)*f;z1=ridge+(eave-ridge)*g
                ps=[(x0,y0,z0),(x1,y0,z0),(x1,y1,z1),(x0,y1,z1)]
                roof_tile(ps if sign>0 else ps[::-1],material)
        beam((-w/2,sign*d/2,eave-.041),(w/2,sign*d/2,eave-.041),.13,.15,OAK)
    for x in (-w*.43,0,w*.43):
        for sign in (-1,1):
            beam((x,sign*d*.48,eave-.09),(x,0,ridge-.09),.12,.16)
    beam((-w/2-.025,0,ridge),(w/2+.025,0,ridge),.13,.15,'soot')
def ferry_office():
    x,y=s.HUT;h=-.21
    group('122 Ferry keeper / Stone foundation, bonded corners and deep timber door')
    with frame(x,y,h,-.09,seed=309):
        box(0,0,-.17,3.48,2.48,.30,BOND)
        box(0,1.11,.12,3.44,.23,2.24,'plaster')
        for side in (-1,1):
            box(side*1.62,0,.12,.19,2.32,2.24,BOND)
        for a,b in [(-1.70,-.29),(.71,1.70)]:
            box((a+b)/2,-1.11,.12,b-a,.26,2.27,BOND)
        for side in (-1,1):
            for j in range(6):
                block(side*1.61,-1.18,.12+j*.36,.30 if j%2 else .44,.32,.351)
        shutters(-1.016,-1.28,.90)
        for xx in (-.29,.71):beam((xx,-1.25,.12),(xx,-1.25,2.08),.13,.17)
        beam((-.42,-1.26,2.04),(.83,-1.26,2.04),.16,.20)
        box(.22,-.55,.11,1.00,.10,1.90,'door')
        for j in range(2):block(.22,-1.43+j*.20,-.04+j*.083,1.13,.22,.106,'road/bond')
        lantern(.94,-1.33,1.10);light(.94,-1.47,1.38,.75)
        group('123 Ferry keeper / Storm tile roof, exposed bargeboards and side net shed')
        roof(3.96,2.98,2.38,3.66,'shingles',[(0,5),(2,1)])
        for xx in [-1.70,1.70]:
            for sign in (-1,1):
                ps=[(xx,0,3.53),(xx,sign*1.21,2.33),(xx,0,2.33)]
                poly('crateboards',ps if sign*(1 if xx>0 else -1)<0 else ps[::-1],[(0,0),(1,1),(0,1)])
        for xx in [-3.52,-1.88]:
            for yy in [-1.32,.88]:beam((xx,yy,.01),(xx,yy,1.75+(yy+1.32)*.13),.115,.13)
        for k in range(5):
            xx=-3.70+k*.41
            roof_tile([(xx,-1.54,1.78),(xx+.41,-1.54,1.78),(xx+.41,1.08,2.16),(xx,1.08,2.16)],'shingles')
        beam((-3.64,-1.32,1.73),(-1.72,-1.32,1.73),.15,.14)
        barrel(-3.25,.18,0,.28,.67);crate(-2.22,-.81,0,.56)
        net(-3.51,.67,1.61)
        for i in range(4):sack(1.84+(i%2)*.41,-.92+(i//2)*.40,0,.60)
        barrier(0,0,3.55,2.55);barrier(-2.67,-.03,1.78,2.61)
    group('124 Towpath / Hauling post, pegged rope drum and weighted bank net')
    with frame(-5.88,-42.92,-.21,.12):
        for xx in [-.48,.48]:
            beam((xx,0,-.10),(xx,0,.83),.15,.18)
        beam((-.74,0,.66),(.69,0,.66),.13,.14,'iron')
        for k in range(9):
            p=-.33+k*.083
            beam((p,0,.66),(p+.072,0,.66),.35 if k in (0,8) else .24,.35 if k in (0,8) else .24,'postwood')
        beam((.68,0,.66),(.68,.24,.85),.057,.066,'iron')
        rope([(-.05,-.13,.66),(-.41,-.49,.34),(-.83,-.82,.11)],.048)
        barrier(0,0,1.53,.58)
def freight_house():
    x,y=s.OFFICE
    group('125 Ferry warehouse / Sunken plinth, recessed doors and loft')
    with frame(x,y,s.QUAY,-.10,seed=409):
        box(0,0,-.17,4.82,3.05,.36,BOND)
        box(0,1.41,.17,4.62,.20,2.63,'timber')
        for sign in (-1,1):box(sign*2.25,0,.17,.20,2.83,2.64,'plaster')
        for a,b in [(-2.34,-.60),(.74,2.33)]:
            box((a+b)/2,-1.40,.17,b-a,.22,2.67,'plaster')
            beam((a+.1,-1.54,.31),(b-.10,-1.54,2.61),.12,.14,'beamwood')
        for xx in (-2.29,-.65,.78,2.29):
            beam((xx,-1.56,.11),(xx,-1.56,2.86),.155,.17)
        beam((-2.44,-1.58,2.65),(2.46,-1.58,2.65),.16,.22)
        # Offset doors leave an opening into a lit store of barrels.
        box(-.40,-1.07,.18,.36,.10,2.10,'door')
        box(.55,-1.09,.18,.38,.10,2.10,'door')
        shutters(-1.53,-1.59,1.15);shutters(1.61,-1.59,1.15)
        barrel(.35,.68,.18,.33,.86);crate(-.49,.43,.18,.62)
        block(.08,-1.74,-.04,1.50,.48,.16,'road/bond')
        group('126 Warehouse / Sagged red roof and projecting hoist dormer')
        roof(5.32,3.69,2.82,4.31,'shingles',[(2,0),(3,0),(0,6)])
        # Dormer above the loading door, with a pulley projecting from the ridge.
        for side in [-1,1]:
            ps=[(0,-1.96,3.86),(side*.87,-1.96,2.98),(side*.87,-.60,3.26),(0,-.53,4.00)]
            roof_tile(ps if side>0 else ps[::-1],'blueslate')
            beam((side*.79,-1.95,3.03),(0,-1.95,3.83),.093,.119)
        box(.02,-1.83,2.82,.69,.09,.61,'door')
        beam((0,-1.83,3.63),(0,-2.65,3.68),.096,.13)
        rope([(0,-2.58,3.66),(0,-2.58,2.54),(.10,-2.56,2.43)],.037)
        lantern(-.82,-1.80,1.50);light(-.82,-1.9,1.74,.85);light(.20,-.51,.89,.55)
        barrier(0,0,4.86,3.14)
        for xx,yy,zz in [(-3.08,-1.13,0),(-3.92,-1.05,0),(-3.44,-1.09,.72),(-2.96,1.16,0)]:
            crate(xx,yy,zz,.81);barrier(xx,yy,.86,.76)
        barrel(2.91,-1.39,0,.29,.73)
    group('127 Quay fittings / Twin dock lamps, gaff and gauging marks')
    with frame(-23.09,-40.77,s.QUAY):
        pier(0,0,-.10,.40,.37)
        beam((0,0,.29),(0,0,2.56),.13,.14)
        beam((-.68,0,2.28),(.66,0,2.28),.087,.092)
        for side in (-1,1):
            beam((0,0,1.96),(side*.48,0,2.28),.065,.065)
            lantern(side*.51,0,1.60);light(side*.51,-.08,1.89,.46)
        barrier(0,0,.43,.43)
    with frame(-18.43,-44.43,s.LOW,seed=455):
        for x in [-.55,.32]:
            barrel(x,0,0,.31,.78);barrier(x,0,.64,.64)
        for k in range(3):
            rr=.28+k*.046
            ps=[(.83+rr*math.cos(i*math.tau/14),.27+rr*math.sin(i*math.tau/14)*.66,.035+k*.013) for i in range(15)]
            rope(ps,.037)

def skiff():
    group('128 Moored river punt / Riveted clinker hull, benches and painted waterline')
    with frame(-17.90,-46.05,s.water(-46.05)+.06,-.13):
        stations=[(-1.62,.035,.23),(-1.31,.40,.11),(-.64,.53,.03),(.56,.56,.03),(1.30,.41,.09),(1.65,.055,.19)]
        for (ax,ar,az),(bx,br,bz) in zip(stations,stations[1:]):
            for side in [-1,1]:
                for j in range(3):
                    t=j/3.;u=(j+1)/3.
                    ps=[(ax,side*ar*(.62+.38*t),az-.18+t*.52),(bx,side*br*(.62+.38*t),bz-.18+t*.52),(bx,side*br*(.62+.38*u),bz-.18+u*.52),(ax,side*ar*(.62+.38*u),az-.18+u*.52)]
                    poly(OAK,ps if side<0 else ps[::-1],[(x*.61,-z+.15*j) for x,y,z in (ps if side<0 else ps[::-1])])
                beam((ax,side*ar,az+.34),(bx,side*br,bz+.34),.064,.07,OAK)
            ps=[(ax,-ar*.7,az-.02),(bx,-br*.7,bz-.02),(bx,br*.7,bz-.02),(ax,ar*.7,az-.02)]
            poly('crateboards',ps,[(x*.65,-y) for x,y,z in ps])
        for xx in [-.78,.48]:box(xx,0,.14,.22,.84,.076,OAK)
        beam((-1.20,-.20,.23),(1.20,.25,.35),.060,.06,'beamwood')
        rope([(1.30,.35,.42),(1.46,.65,.73),(1.68,1.22,1.78)],.036)

