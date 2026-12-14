"""Weathering, terraced choir, carved notices and native alpine verge."""
from stone import *
from streets import BELL,BELL_Z,CENTER,RIM_Z
from joins import arch_section
import civic

def court_outline():
    return [(-6.7,-3.5),(-3.9,-4.34),(1.19,-4.34),(3.54,-4.65),(5.72,-4.15),(7.06,-2.72),(7.78,1.65),(6.94,5.30),(4.45,6.5),(-4.9,6.15),(-7.5,4.69),(-8.09,.28)]
def hedge(x,y,z,n):
    for i in range(n):
        wx=x+R.uniform(-.47,.47);wy=y+R.uniform(-.32,.32)
        h=R.uniform(.19,.54);card('nodes/post/dry_grass',wx,wy,z-.015,h*.98,h,.12 if i%2 else -.09)
        if i%3==1:card('road/ivy',wx+.10,wy-.045,z+.015,h*.74,h*.66,.1)
def hill_details():
    with frame(*BELL,BELL_Z,seed=1904):
        group('82 Chapel knoll / Laid footings and battered retaining wall')
        polyline=court_outline()
        for qi,(a,b) in enumerate(zip(polyline,polyline[1:]+polyline[:1])):
            dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy)
            with frame(a[0],a[1],0,math.atan2(dy,dx)):
                for row in range(3):
                    x=0
                    while x<length-.06:
                        span=min(length-x,R.uniform(.61,.96) if x>.01 or row%2==0 else .38)
                        if span<.06:break
                        block(x+span/2,(-.055 if qi in (0,1,2,3,4) else .063),-1.12+row*.376,span-.014,.34,.339 if row==2 else .366,'road/ashlars')
                        x+=span
                if qi not in (0,1,2,3,4,5,11):
                    for i in range(max(1,round(length/.82))):
                        t=(i+.5)*length/max(1,round(length/.82))
                        block(t,.20,.003,.78,.42,.30)
                        if (qi+i)%3:hedge(t,.46,.015,3)
        group('83 Bell close / Raised choir and three worn processional treads')
        for i in range(3):
            y=.12+i*.36;top=(i+1)*.14
            z0=i*.14
            box(0,y+.18,z0,3.8,.36,.134,'town/vault')
            flat('town/abbey_setts',-1.90,y,1.9,y+.36,top,2.4,True)
            for j in range(5):
                w=.76;block(-1.9+(j+.5)*w,y+.036,top-.048,w-.014,.107,.047,civic.LIME)
        # One readable upper level behind the three rising nosings.
        flat('town/abbey_setts',-5.25,1.20,5.25,5.10,.42,2.35,True)
        for side in (-1,1):
            x=side*3.58
            for row in range(2):
                for i in range(4):
                    block(x+(i-1.5)*.83,1.32,row*.21,.815,.31,.205)
            barrier(x,1.32,3.30,.32)
            for ix in range(4):
                hedge(side*(2.1+ix*.79),.90,.011,3)
        group('88 Abbey ruins / Broken return chapel and bronze bell fragment')
        for side in (-1,1):
            with frame(side*4.68,3.47,.42,math.pi/2):
                arch_section(0,0,.86,.60,.85,.19,.40,civic.LIME,11)
                for sg in (-1,1):
                    block(sg*.71,0,0,.25,.42,.85,'town/vault')
        with frame(-.08,1.62,.42):
            beam((-1.08,.03,6.88),(.91,.03,6.84),.16,.19)
            beam((-.24,.03,6.81),(-.24,.03,6.59),.064,.072,'iron')
            cylinder(-.24,.03,5.90,[(0,.32),(.045,.36),(.12,.27),(.44,.18),(.62,.11)],'town/bell_bronze',12)
            beam((-.24,.035,5.96),(-.23,.035,5.81),.045,.049,'iron')
        # A modest foreground memorial and a damaged banner answer the map landmark.
        for x,y in [(-5.8,-2.64),(5.45,-1.67)]:
            beam((x,y,0),(x,y,2.8),.082,.11)
            beam((x-.52,y,2.68),(x+.52,y,2.68),.075,.085)
            card('road/pennon',x,y-.03,.82,.84,1.85)
            barrier(x,y,.23,.24);hedge(x+.46,y+.18,.013,5)
        group('89 Bell close / Lichen seams, displaced voussoirs and winter grass')
        for x,y in [(-5.7,-.56),(-6.29,1.14),(-4.9,3.9),(5.80,.20),(5.85,2.87),(4.43,4.9),(-2.78,3.81),(3.03,3.95)]:
            with frame(x,y,.42 if -5.25<x<5.25 and y>1.20 else .016,R.uniform(-1.,1.)):
                for j in range(3):
                    xx=R.uniform(-.34,.34);yy=R.uniform(-.27,.27);z=R.uniform(.095,.26)
                    block(xx,yy,.012,.28+R.random()*.24,.24+R.random()*.22,z,civic.LIME)
                hedge(.15,-.25,.019,5)
                barrier(0,0,.76,.59)
def fountain_details():
    with frame(*CENTER,RIM_Z,seed=2181):
        group('77 Broken ward / Fallen blocks, grass and occupiers woodpile')
        for x,y in [(-8.6,3.34),(-6.50,6.79),(-7.24,-4.87),(6.51,5.91),(7.90,-3.60)]:
            hedge(x,y,.018,8)
            for i in range(3):
                with frame(x+R.uniform(-.40,.40),y+R.uniform(-.28,.28),.009,R.uniform(0,2.8)):
                    block(0,0,0,.27+R.random()*.31,.25+R.random()*.23,.124+R.random()*.13)
            barrier(x,y,.93,.70)
        with frame(7.30,-.54,0):
            for i in range(8):
                a=i*math.tau/8
                beam((.63*math.cos(a),.63*math.sin(a),.74),(.55*math.cos(a),.55*math.sin(a),1.65),.047,.055,'iron')
                b=(i+1)*math.tau/8
                beam((.56*math.cos(a),.56*math.sin(a),1.61),(.56*math.cos(b),.56*math.sin(b),1.61),.073,.066,'iron')
            for j in range(6):
                x=R.uniform(-.21,.27);y=R.uniform(-.21,.24)
                beam((x-.38,y,.98),(x+.33,y+.11,1.11),.135,.14)
        group('78 Monument base / Votive wreath and weathered bronze dedication')
        for i in range(15):
            a=R.uniform(0,math.tau)
            if abs(math.cos(a))>.86:hedge(2.06*math.cos(a),2.06*math.sin(a),.02,3)
        with frame(0,-.514,.91):
            block(0,0,0,.49,.12,.35,civic.BRONZE)

