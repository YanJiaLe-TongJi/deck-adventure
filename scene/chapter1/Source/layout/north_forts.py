"""Occupied armour yard and the distinct twin-square-towered northern pass."""
from stone import *
from joins import arch_section
from landing_sets import barrel,crate
from stock_houses import roof
from farmstead import shutters
def curtain(l,r,y,z,h,d=.60):
    box((l+r)/2,y,z-.42,r-l,d-.16,.32,BOND)
    courses(l,r,y,z-.10,h,d)
    n=max(1,round((r-l)/1.01))
    for j in range(n):
        block(l+(j+.47)*(r-l)/n,y,z+h+.055,.51,d+.01,.47)
def tower(x,y,z,w,h,flag=False):
    with frame(x,y,z):
        box(0,0,-.63,w,w*.83,h+.60,BOND)
        for level in range(7):
            z0=level*(h/7);period=w/3.4;start=-w/2
            first=period*(.42 if level%2 else .88)
            while start<w/2-.035:
                end=min(w/2,start+first);first=period
                block((start+end)/2,-w*.416,z0,end-start-.012,.19,h/7-.016)
                start=end
        for side in (-1,1):
            for j in range(4):block(side*(w/2-.055),-w*.414,j*h/4,.30,.32,h/4-.03)
        for level,w2,d2 in [(h-.16,w+.14,w*.83+.14),(h+.01,w+.32,w*.83+.32)]:block(0,0,level,w2,d2,.18)
        for side in (-1,1):
            for ix in (-1,0,1):block((w/2-.17)*ix,side*(w*.415-.05),h+.19,.46,.40,.54)
            for yy in (-.23,.23):block(side*(w/2-.09),w*yy,h+.19,.43,.35,.51)
        box(-.04,-w*.418-.101,h*.61,.19,.06,.60,'soot')
        block(-.04,-w*.418-.12,h*.61-.055,.44,.23,.105)
        if flag:
            beam((-.55,-w*.42-.22,h-.15),(.55,-w*.42-.22,h-.15),.09,.10)
            card('nodes/post/standard',0,-w*.42-.26,h-1.83,.96,1.65)
        barrier(0,0,w+.09,w*.83+.10)
def wheel():
    # A wheelwright's assembled hub and two iron tyres, facing the street.
    x,y,z=1.35,1.67,1.47
    for k in range(24):
        a=k*math.tau/24;b=(k+1)*math.tau/24
        for rad,yy,size,material in [(1.38,y,.17,OAK),(1.47,y-.13,.085,'iron'),(1.47,y+.13,.085,'iron')]:
            beam((x+rad*math.cos(a),yy,z+rad*math.sin(a)),(x+rad*math.cos(b),yy,z+rad*math.sin(b)),size,.26 if material==OAK else .078,material)
        if k%2==0:beam((x+.18*math.cos(a),y,z+.18*math.sin(a)),(x+1.32*math.cos(a),y,z+1.32*math.sin(a)),.113,.15)
    beam((x,y-.32,z),(x,y+.32,z),.45,.46,'wheelrim')
    for side in (-1,1):beam((x+side*1.12,y-.32,.015),(x+side*.89,y+.17,.36),.22,.22)
    barrier(x,y,3.10,.72)
def armory():
    from north_plan import COURT
    with frame(24.83,34.16,COURT,seed=2097):
        group('194 Upper armory / Stepped curtain, crenellated flanking tower and occupation colours')
        curtain(-4.97,-1.28,2.14,0,2.56);curtain(-1.20,3.98,2.14,0,3.42)
        tower(-4.93,1.94,0,1.91,3.66,True);tower(4.66,2.12,0,1.70,4.14)
        group('195 Armour supply yard / Siege wheel, chocked spokes, freight and armorer rack')
        wheel()
        for i in range(3):
            crate(-3.52+i*.53,1.20,-.008,.49+.03*i);crate(-3.13+i*.54,.62,-.005,.48)
        for i in range(2):barrel(-2.76+i*.53,1.66,.008,.23,.56)
        # Broken shaft stands, spare leather shields, blow-blackened iron stock.
        for x in (-1.65,-.21):
            beam((x,-.07,-.02),(x,-.07,1.10),.125,.14)
            beam((x,-.37,.02),(x,.31,.02),.15,.15)
        beam((-1.79,-.07,.81),(-.08,-.07,.81),.10,.13)
        for j in range(5):
            x=-1.48+j*.23
            beam((x,-.22,.04),(x+.08,.10,1.47+(j%2)*.19),.054,.054)
            block(x+.08,.10,1.46+(j%2)*.19,.082,.067,.12,'iron')
        barrier(-.92,-.05,1.75,.49)
        group('196 Southern armory annex / Pegged warden booth, broken slate eaves and lit wicket')
        with frame(4.18,-.38,0):
            box(0,0,-.12,2.18,1.63,1.43,'plaster')
            for x in (-1.09,-.40,1.09):beam((x,-.85,0),(x,-.85,1.38),.12,.13)
            beam((-1.13,-.85,1.33),(1.13,-.85,1.33),.15,.14)
            box(.34,-.835,.27,.90,.10,.76,'windowpaint')
            roof(2.63,2.07,1.38,.86,'town/store_slate',{(1,8,1)})
            barrier(0,0,2.20,1.67);lantern(-1.15,-.98,.69);light(-1.04,-1.20,1.07,.65)
        brazier(-2.40,.06,0)
def pass_gate():
    with frame(-6.75,49.49,5.34,seed=2604):
        group('204 Snowline gate / Square masonry towers, arch throat and raised iron portcullis')
        tower(-3.35,0,0,2.55,4.69);tower(3.35,0,0,2.55,4.69)
        rx,rz,sp,th=1.73,1.73,1.72,.39
        arch_section(0,.0,sp,rx,rz,th,1.72,ASH,23)
        for side in (-1,1):
            box(side*1.916,0,-.17,.35,1.57,1.89,BOND)
            for j in range(5):block(side*1.92,-.81,j*.347,.37,.20,.336)
            for i in range(24):
                a=i*math.pi/24;b=(i+1)*math.pi/24
                p=[((rx+th)*math.cos(a),side*.766,sp+(rz+th)*math.sin(a)),((rx+th)*math.cos(b),side*.766,sp+(rz+th)*math.sin(b))]
                ps=[*p,(p[1][0],p[1][1],4.02),(p[0][0],p[0][1],4.02)]
                if side<0:ps.reverse()
                poly(BOND,ps,[(x/1.89,-z/1.89) for x,y,z in ps])
        for j in range(8):block(-1.84+j*.525,0,4.025,.517,1.68,.17)
        for j in range(5):block(-1.66+j*.83,-.62,4.19,.42,.40,.44)
        for j in range(-5,6):
            x=j*.267;top=sp+rz*math.sqrt(max(0,1-(x/rx)**2))
            beam((x,.06,2.51+.125*abs(j)),(x,.06,top+.24),.075,.075,'iron')
        beam((-1.46,.06,3.01),(1.46,.06,3.01),.10,.10,'iron')
        group('205 Snowline gate / Raised braziers, approach posts and high-pass banner')
        for side in (-1,1):
            pier(side*3.35,-1.42,-.07,.77,.64);brazier(side*3.35,-1.42,.63)
            curtain(side*4.62 if side>0 else -8.08,8.08 if side>0 else -4.62,.22,0,1.32,.52)
        beam((5.01,-1.21,-.12),(5.01,-1.21,3.60),.14,.14)
        beam((4.89,-1.21,3.45),(6.08,-1.21,3.45),.095,.10)
        card('nodes/post/standard',5.56,-1.24,1.51,.92,1.89)
        barrier(5.01,-1.21,.25,.25)

