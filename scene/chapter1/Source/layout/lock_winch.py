"""Flood mark and derelict winding house on the upper bank above the old gate."""
from stone import *
from farmstead import roof_tile
import west_survey as s
def build():
    group('146 Lock winch / Battered plinth, lean-to roof, rope drum and gauge')
    x,y=-21.85,-21.91
    ground=[s.ground(x+dx,y+dy) for dx in [-1.37,1.37] for dy in [-.84,.84]]
    z=max(ground)+.12
    with frame(x,y,z,seed=502):
        low=min(ground)-z-.24
        box(0,0,low,2.80,1.73,-low+.05,BOND)
        for k in range(4):
            block(-1.05+.70*k,-.81,-.21,.70,.20,.28,ASH)
        box(0,.74,0,2.62,.16,1.69,'timber')
        for side in (-1,1):
            beam((side*1.26,-.74,-.10),(side*1.26,-.74,1.88),.16,.16)
            beam((side*1.26,.70,-.10),(side*1.26,.70,2.22),.16,.16)
            beam((side*1.26,.66,1.85),(side*1.26,-.70,.50),.13,.14)
        beam((-1.44,-.76,1.78),(1.42,-.76,1.78),.15,.19)
        for i in range(7):
            x0=-1.55+i*3.1/7;x1=x0+3.1/7
            for j in (0,1,2):
                if (i,j) in ((1,0),(2,0),(1,1)):continue
                a=-1.+.68*j;b=a+.68
                ps=[(x0,a,1.90+.23*(a+1)),(x1,a,1.90+.23*(a+1)),(x1,b,1.90+.23*(b+1)),(x0,b,1.90+.23*(b+1))]
                roof_tile(ps,'blueslate')
        for xx in [-1.12,-.54,.10,.85]:
            beam((xx,-1.0,1.84),(xx,.98,2.29),.102,.14)
        beam((-.98,-.06,.72),(.98,-.06,.72),.125,.125,'iron')
        for j in range(9):
            xx=-.56+j*.14;size=.69 if j in (0,8) else .48
            beam((xx,-.06,.72),(xx+.135,-.06,.72),size,size,'postwood')
        lantern(-1.03,.44,.94);light(-.93,.14,1.23,.63)
        barrier(0,0,2.82,1.78)

