"""Miller's malt shed, lock keeper's tally house and fittings."""
from stone import *
from farmstead import roof_tile,shutters
from landing_sets import crate,barrel
from granary import sack
import west_survey as s

def framed_shed(w,d,low,high,material,door_side):
    # Ridge runs north–south: exposed front gable and recessed working doorway.
    box(0,0,-.20,w,d,.41,BOND)
    inner=d/2-.12;span=w/2
    box(0,inner,.17,w,.22,low-.13,'plaster')
    for side in (-1,1):
        box(side*(span-.10),0,.17,.20,d-.22,low-.11,'plaster')
    door=door_side
    for a,b in [(-span,door-.48),(door+.48,span)]:
        box((a+b)/2,-inner,.18,b-a,.20,low-.18,material)
    for x in [-span+.085,door-.53,door+.53,span-.085]:
        beam((x,-inner-.13,.18),(x,-inner-.13,low),.14,.16)
    beam((-span,-inner-.12,low-.09),(span,-inner-.12,low-.09),.17,.18)
    box(door,-inner+.24,.20,.91,.105,1.76,'door')
    for j in range(2):block(door,-d/2-.35+j*.23,-.03+j*.10,1.16,.27,.115,BOND)
    for end in (-1,1):
        yy=end*inner
        ps=[(-span,yy,low),(span,yy,low),(0,yy,high)]
        poly(material,ps if end<0 else ps[::-1],[(0,1),(1,1),(.5,0)])
        y=yy+end*.13
        beam((0,y,low-.045),(0,y,high-.09),.13,.15)
        for side in (-1,1):
            beam((side*(span+.12),y,low-.03),(0,y,high),.14,.16)
    for side in (-1,1):
        for row in range(4):
            a=row/4;b=(row+1)/4
            for col in range(7):
                if (side,row,col) in [(-1,1,2),(-1,2,2),(1,3,5)]:continue
                p=-d/2-.25+(d+.5)*col/7;q=p+(d+.5)/7
                def pt(t,y):return (side*(span+.27)*t,y,high+(low-high-.12)*t)
                ps=[pt(a,p),pt(b,p),pt(b,q),pt(a,q)]
                roof_tile(ps if side>0 else ps[::-1],'shingles')
        beam((side*(span+.22),-d/2-.28,low-.11),(side*(span+.22),d/2+.26,low-.11),.15,.12)
        for y in [-.93,-.28,.56,.95]:
            beam((0,y,high-.10),(side*(span+.17),y,low-.21),.12,.16)
    beam((0,-d/2-.32,high),(0,d/2+.35,high),.14,.15,'postwood')
    barrier(0,0,w+.04,d+.04)

def tally_house():
    x,y=s.GATE_HOUSE
    group('136 Lock tally house / Stone base, recessed jambs, lit room and loading chest')
    with frame(x,y,s.ground(x,y),-.07,seed=721):
        framed_shed(3.47,2.52,2.13,3.21,'timber',.64)
        shutters(-.88,-1.35,.88)
        for xx in (-1.34,-.49):
            beam((xx,-1.42,.29),(xx+.25,-1.42,.83),.065,.075)
        lantern(1.27,-1.47,1.09);light(1.24,-1.67,1.46,.78)
        for i,(xx,yy,z) in enumerate([(-2.06,-.82,0),(-2.72,-.68,0),(-2.33,-.74,.56),(1.98,.42,0)]):
            crate(xx,yy,z,.64);barrier(xx,yy,.64,.52)
        barrel(-1.67,-1.43,0,.26,.65)
        for xx in [-.45,.45]:beam((xx,1.31,.12),(xx+.40,1.35,2.56),.087,.089)
        for j in range(6):beam((-.43+j*.061,1.32,.33+j*.36),(.47+j*.061,1.32,.33+j*.36),.060,.085)
def meal_shed():
    x,y=s.MILL_HOUSE
    group('140 Miller annex / Oven, malt kiln, split shutters and low waggon')
    with frame(x,y,s.ground(x,y),-.06,seed=1515):
        framed_shed(3.68,2.73,2.06,3.18,'plaster',-.67)
        shutters(.89,-1.47,.89);lantern(-1.32,-1.54,1.12);light(-1.29,-1.72,1.41,.75)
        for side in (-1,1):
            box(1.99,side*.73,-.05,.58,.41,1.61,BOND)
        box(1.99,.0,1.39,.64,1.77,.38,BOND)
        box(2.0,.47,1.76,.55,.57,1.45,BOND)
        block(2.,.47,3.17,.68,.72,.18,ASH)
        box(2.,-.01,.38,.55,.87,.10,'coals');light(2.16,-.34,.77,.53)
        for xx,yy in [(2.58,-.78),(2.99,-.70),(2.53,-1.21),(-2.22,-.46)]:
            sack(xx,yy,0,.67)
        for i in range(5):
            beam((-2.25+i*.12,.42,.18),(-2.24+i*.12,1.45,.28),.13,.14)
        # Grain chute with two side guides, one end buried in the receiving bin.
        for xx in (-.28,.28):beam((xx,1.42,1.48),(xx,2.78,.78),.10,.12)
        ps=[(-.27,1.42,1.43),(-.27,2.78,.73),(.27,2.78,.73),(.27,1.42,1.43)]
        poly(OAK,ps,[(0,0),(0,1),(1,1),(1,0)])
        crate(0,2.78,.02,.80)

