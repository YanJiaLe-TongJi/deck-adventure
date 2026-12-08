"""Low loading porch, grain chute, spare millstones and the visible drive connection."""
from stone import *
from landing_sets import barrel,crate,rope
from granary import sack
from farmstead import roof_tile
import terrace_plan as t
def discstone(x,y,z,r):
    n=22
    for i in range(n):
        low=[];high=[]
        for j in (i,i+1):
            a=j*math.tau/n
            low.append((x+r*math.cos(a),y+r*math.sin(a),z));high.append((x+r*math.cos(a),y+r*math.sin(a),z+.16))
        inner=[(x+.074*math.cos(j*math.tau/n),y+.074*math.sin(j*math.tau/n),z+.16) for j in (i,i+1)]
        ps=[*high,inner[1],inner[0]];poly('road/ashlars',ps,[(a/.94,-b/.94) for a,b,c in ps])
        vertical(BOND,[low[0],low[1],high[1],high[0]])
def workshop():
    group('151 Mill receiving bay / Load-bearing columns, sliding hatch and gabled loading hood')
    with frame(-18.02,-7.11,-1.94,seed=131):
        # Rear wall is buried in the cut bank, the drums sit on the deck sill.
        box(0,0,-.54,1.72,2.40,.69,BOND)
        for j in range(7):box(0,-1.04+j*.335,.14,1.67,.328,.10,'postwood')
        box(0,.97,.20,1.64,.20,1.47,'timber')
        box(-.73,-.02,.17,.16,2.04,1.50,'plaster')
        for x in (-.76,.77):
            for y in (-1.,.98):beam((x,y,.12),(x,y,1.78),.135,.145)
        beam((-.84,-1.02,1.70),(.88,-1.02,1.70),.15,.19)
        for i in range(5):
            y=-1.29+i*.52
            for side in (-1,1):
                if i==3 and side<0:continue
                ps=[(0,y,2.42),(side*.98,y,1.74),(side*.98,y+.52,1.74),(0,y+.52,2.42)]
                roof_tile(ps if side>0 else ps[::-1],'blueslate')
        for x in (-.83,.83):beam((x,-1.30,1.74),(0,-1.30,2.42),.11,.13)
        beam((0,-1.65,2.22),(0,.66,2.19),.10,.16)
        rope([(0,-1.58,2.20),(0,-1.58,1.47),(.09,-1.58,1.35)],.043)
        box(.07,.59,.19,.83,.12,1.30,'door')
        sack(-.52,.26,.24,.55);sack(-.12,.16,.24,.59)
        barrel(.52,-.64,.24,.24,.61)
        lantern(-.64,-1.09,1.12);light(-.62,-1.21,1.38,.70)
    group('152 Mill yard / Loading stones, cut grain chute and flour bench')
    with frame(-16.88,-9.13,-1.97,.10,seed=153):
        discstone(-.51,.16,0,.44);discstone(-.49,.16,.17,.42)
        for x in (.38,.94):beam((x,.10,-.05),(x,.10,.58),.093,.11)
        box(.67,.10,.55,.89,.46,.09,'postwood')
        sack(.65,.11,.62,.37)
    group('153 Tailrace / Water hatch, inspection gallery and millwright gear')
    with frame(-13.75,-7.50,-1.95,-.03):
        for y in (-.72,.69):
            beam((0,y,0),(.10,y,1.52),.11,.13)
            beam((0,y,1.38),(.30,y,.97),.10,.13)
        for j in range(5):box(.10,-.64+j*.28,1.41,.52,.27,.093,'postwood')
        box(.01,.14,.54,.18,1.04,1.21,BOND)
    # The porch is the turning point between the river lane and the lane to the hill houses.
    for x,y,h in [(-17.84,-10.04,.67),(-18.36,-9.74,.57)]:
        from terrace_terrain import floor_at
        z=floor_at(x,y);crate(x,y,z-.025,.55);barrier(x,y,.54,.48)

