"""The original water gate has a traversable vault and wings stepped down to the river."""
from stone import *
from joins import arch_section
from west_workshops import tally_house
import west_survey as s
from ferry_banks import fence
from rural_detail import boulder
def build():
    gx,gy=s.GATE;z=s.ground(gx,gy)
    group('133 Watergate / Independent arch ring, vaulted passage and battered piers')
    with frame(gx,gy,z,seed=550):
        radius=1.33;spring=1.64;rise=1.10;t=.33;depth=1.58
        arch_section(0,0,spring,radius,rise,t,depth,ASH,17)
        # Spandrels fill above the arch, with a continuous soffit visible inside.
        for i in range(17):
            a,b=math.pi*i/17,math.pi*(i+1)/17
            u=(radius+t)*math.cos(a);v=(radius+t)*math.cos(b)
            ah=spring+(rise+t)*math.sin(a);bh=spring+(rise+t)*math.sin(b)
            for side in (-1,1):
                yy=side*.68;ps=[(v,yy,bh),(u,yy,ah),(u,yy,3.21),(v,yy,3.21)]
                if side==1:ps.reverse()
                poly(BOND,ps,[(x/1.80,-z/1.80) for x,y,z in ps])
        box(0,0,3.21,3.48,1.41,.22,BOND)
        for i in range(5):block(-1.36+i*.68,-.48,3.41,.67,.53,.15)
        for side in (-1,1):
            with frame(side*(radius+.37),0,0):
                box(0,0,-.29,.76,1.80,2.01,BOND)
                for row in range(10):
                    h=.37;w=.90 if row%2==0 else .81
                    for face in [-1,1]:block(0,.64*face,-.21+row*h,w,.63,h-.008,ASH)
                    block(0,0,-.21+row*h,.82,.68,h-.008)
                block(0,0,3.49,1.01,1.92,.19,ASH)
                for yy in [-.63,.63]:block(0,yy,3.67,.77,.51,.32,BOND)
                barrier(0,0,.84,1.86)
            lantern(side*1.43,.11,1.46);light(side*1.08,.20,1.68,.49)
        # Two small panels occupy recesses in the reveals, leaving the passage clear.
        for side in [-1,1]:box(side*1.29,.40,.02,.10,.73,1.69,'door')
        for a,b,length in [(-7.35,-2.,1.32),(2.01,4.49,1.03)]:
            courses(a,b,.53,-.29,length+.33,.55)
            for x in range(math.ceil(a),math.floor(b)+1):block(x,.53,length+.14,.42,.57,.32)
            with frame((a+b)/2,.53):barrier(0,0,b-a,.61)
    tally_house()
    group('135 Old watergate / Customs standard, lock chain and bank revetment')
    px,py=gx+2.65,gy-1.37
    with frame(px,py,s.ground(px,py),seed=551):
        pier(0,0,-.13,.51,.50)
        beam((0,0,.35),(0,0,3.42),.12,.13)
        beam((-.60,0,3.09),(.60,0,3.09),.095,.10)
        card('nodes/post/standard',0,-.046,1.53,1.10,1.54)
        barrier(0,0,.49,.49)
    with frame(-17.42,-28.98,s.ground(-17.42,-28.98),.1,seed=552):
        brazier(0,0,0);beam((.61,-.09,-.03),(.61,-.09,1.28),.12,.13)
        beam((.32,-.09,1.16),(.90,-.09,1.16),.093,.10)
    rng=random.Random(938)
    for i in range(12):
        y=-32.29+.59*i;x=__import__('ferry_survey').westlip(y)-.28
        if abs(y-gy)<1.16:continue
        d=rng.uniform(.28,.53);boulder(x,y,s.ground(x,y)-.13,d,d*.65,773+i,True)
    from ferry_survey import westlip
    for stations in [(-32.90,-32.16,-31.46,-30.78),(-26.05,-25.22,-24.40,-23.42)]:
        fence([(westlip(y)-.46,y) for y in stations],s.ground)

