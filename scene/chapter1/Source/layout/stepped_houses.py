"""Three neighbouring dwellings on two levels: boarded bakehouse, jettied house and burnt shell."""
from stone import *
from farmstead import roof_tile,shutters
from landing_sets import crate,barrel
from granary import sack
from joins import arch_section
from terrace_plan import PADS
def doorway(x,y,z,w=.88):
    for side in (-1,1):
        beam((x+side*w*.58,y,z),(x+side*w*.58,y,z+1.73),.12,.15)
    beam((x-w*.70,y,z+1.70),(x+w*.70,y,z+1.70),.14,.17)
    box(x,y+.20,z,w,.10,1.63,'door')
    block(x,y-.13,z-.12,w+.28,.42,.16,BOND)
def hipped(w,d,z,rise,mat,loss):
    # Slate courses run down the front and back pitches to projecting timber eaves.
    for side in (-1,1):
        for j in range(4):
            u=j/4;v=(j+1)/4
            def vertex(k,f):
                span=w*(.79+.21*f)
                return ((k/8-.5)*span,side*d*f/2,z+rise*(1-f))
            for k in range(8):
                if (side,j,k) in loss:continue
                ps=[vertex(k,u),vertex(k+1,u),vertex(k+1,v),vertex(k,v)]
                roof_tile(ps if side>0 else ps[::-1],mat)
        beam((-w/2,side*d/2,z-.04),(w/2,side*d/2,z-.04),.14,.16)
    for side in (-1,1):
        ps=[(side*w*.395,0,z+rise),(side*w/2,d/2,z),(side*w/2,-d/2,z)]
        if side<0:ps.reverse()
        roof_tile(ps,mat)
    beam((-w*.404,0,z+rise),(w*.404,0,z+rise),.13,.13,'postwood')
    for x in [-w*.34,-w*.13,w*.15,w*.35]:
        for sign in [-1,1]:beam((x,0,z+rise-.11),(x,sign*d*.49,z-.09),.093,.115)
def chimney(x,y,start,height):
    box(x,y,start,.46,.52,height,BOND)
    for j in range(max(1,int(height/.37))):block(x+.009,y,start+j*.37,.49,.56,.082,BOND)
    block(x,y,start+height,.61,.65,.12,ASH);box(x,y,start+height+.119,.28,.31,.025,'soot')
def lower():
    x,y,rx,ry,z=PADS[1]
    group('154 Courtyard house / Stone ground storey, projecting upper room and gallery')
    with frame(x,y,z,.035,seed=1401):
        box(0,0,-.49,3.69,2.74,.69,BOND)
        for side in [-1,1]:box(side*1.72,.04,.15,.21,2.60,1.80,BOND)
        box(0,1.23,.13,3.47,.20,1.82,BOND)
        for a,b in [(-1.75,-.15),(.78,1.75)]:box((a+b)/2,-1.20,.13,b-a,.21,1.82,BOND)
        doorway(.31,-1.37,.16);shutters(-1.01,-1.34,.68)
        for xx in (-1.64,-.75,.19,.98,1.64):
            beam((xx,-1.25,1.43),(xx,-1.54,1.87),.12,.14)
        box(0,-.07,1.91,3.79,2.87,.13,'postwood')
        box(0,-.07,2.04,3.72,2.79,1.22,'plaster')
        for xx in (-1.80,-1.0,0,.94,1.80):beam((xx,-1.53,2.00),(xx,-1.53,3.29),.10,.14)
        for a,b in [(-1.73,-1.10),(.05,.81)]:beam((a,-1.55,2.10),(b,-1.55,3.12),.085,.105)
        for xx in (-.55,1.34):shutters(xx,-1.58,2.07)
        beam((-1.94,-1.54,3.22),(1.94,-1.54,3.22),.15,.18)
        hipped(4.26,3.40,3.28,1.23,'shingles',{(-1,1,1),(-1,2,1),(-1,2,0)})
        chimney(-1.24,.40,2.98,1.83)
        for xx in (-1.34,1.46):barrel(xx,-1.58,.0,.24,.63)
        lantern(.95,-1.52,1.12);light(.97,-1.62,1.41,.74);light(-.55,-1.72,2.37,.31)
        barrier(0,0,3.75,2.75)
def upper():
    x,y,_,_,z=PADS[0]
    group('155 Upper bakers row / Slate bakehouse, projecting oven, hooped flue and loft')
    with frame(x-.31,y,z,-.05,seed=1402):
        box(0,0,-.65,3.97,2.64,.86,BOND)
        box(0,1.20,.18,3.71,.22,2.07,'plaster')
        for side in [-1,1]:box(side*1.84,0,.17,.22,2.41,2.12,BOND)
        for a,b in [(-1.86,-1.12),(-.23,1.86)]:box((a+b)/2,-1.18,.17,b-a,.23,2.11,'plaster')
        doorway(-.68,-1.35,.17);shutters(.63,-1.34,.81)
        for xx in (-1.81,-1.15,-.18,1.78):beam((xx,-1.36,.14),(xx,-1.36,2.37),.12,.15)
        beam((-1.88,-1.38,2.20),(1.89,-1.38,2.20),.16,.18)
        hipped(4.48,3.16,2.33,1.47,'blueslate',{(-1,0,6),(-1,1,6),(-1,1,7),(1,2,2)})
        # A masonry oven steps out from the left gable. Its mouth is an actual vault.
        box(-2.10,.02,-.16,1.23,1.55,.47,BOND)
        for xx in [-2.59,-1.64]:box(xx,.08,.27,.23,1.28,.80,BOND)
        arch_section(-2.12,-.41,.56,.40,.33,.15,.64,BOND,9)
        box(-2.12,.30,.37,.73,.08,.38,'coals');light(-2.14,-.53,.57,.58)
        chimney(-2.08,.53,.88,1.68)
        for j in range(3):
            beam((1.95+j*.12,.58,.14),(1.95+j*.12,-.21,.18),.10,.12,'postwood')
        lantern(-1.30,-1.49,1.18);light(-1.30,-1.64,1.44,.69)
        barrier(0,0,3.94,2.66);barrier(-2.11,.08,1.17,1.52)
def burnt():
    x,y,_,_,z=PADS[2]
    group('156 Fire-damaged cottage / Open wall, broken gable, glowing hearth and fallen rafters')
    with frame(x,y,z,-.10,seed=1403):
        box(0,0,-.66,3.08,2.43,.79,BOND)
        courses(-1.48,1.48,.99,.12,1.44,.35)
        for side in (-1,1):
            with frame(side*1.34,0,.09,math.pi/2):courses(-1.04,1.04,0,0,1.18 if side<0 else .75,.33)
        for a,b in [(-1.44,-.94),(.49,1.45)]:courses(a,b,-1.01,.10,.48,.33,False)
        for xx,h in [(-1.36,2.17),(-.82,2.79),(.42,2.42),(1.34,1.56)]:
            beam((xx,.91,.16),(xx+.06,.91,h),.17,.17,'soot')
        beam((-1.40,.90,2.08),(-.77,.90,2.82),.16,.18,'soot')
        beam((-.77,.90,2.82),(.86,.90,2.07),.16,.18,'soot')
        for xx in [-1.43,-1.08,.64]:beam((xx,.83,2.10),(xx,-.92,.77),.12,.15,'soot')
        for j in range(3):
            ps=[(-1.54+j*.31,.68,2.03),(-1.27+j*.31,.68,2.03),(-1.27+j*.31,-.52,1.13),(-1.54+j*.31,-.52,1.13)]
            roof_tile(ps[::-1],'blueslate')
        with frame(.37,-.12,.18):
            cylinder(0,0,-.05,[(0,.48),(.10,.44),(.13,.40)],'coals',11)
            card('nodes/forge/hearth_fire',0,0,.07,.75,.90);light(0,-.07,.63,.92)
            for j in range(4):beam((-.67+j*.13,-.27,.04),(.17+j*.13,.19,.13),.11,.11,'soot')
        barrier(0,0,3.07,2.46)
def details():
    group('157 Residential lanes / Rooted herbs, vacant handcart and stone drain')
    from terrace_terrain import floor_at
    from south_road import wheel
    with frame(-32.62,-1.41,floor_at(-32.3,-1.41)-.025,seed=1404):
        for xx in (-.13,.79):wheel(xx,.05,.33,.32)
        beam((-.15,.05,.34),(.84,.05,.34),.11,.12)
        box(.33,-.02,.40,.85,1.03,.10,'postwood')
        for side in (-1,1):
            beam((.33+side*.39,-.50,.37),(.33+side*.39,.48,.67),.10,.09)
            beam((.33+side*.36,-.56,.43),(.33+side*.31,-.92,.17),.057,.075)
        crate(.25,.04,.50,.48);barrier(.33,-.06,1.1,1.32)
    for j in range(3):
        x=-32.03+.35*j;y=2.84+.08*j;sack(x,y,floor_at(x,y)-.030,.51)
    for x,y in [(-37.31,6.40),(-32.44,7.58),(-36.77,-.71),(-29.1,7.24)]:
        for j in range(5):
            xx=x+.18*j;yy=y+.07*(j%2)
            card('town/sedge',xx,yy,floor_at(xx,yy)-.035,.37,.27,.12)

