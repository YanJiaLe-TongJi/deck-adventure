"""Independently owned pieces of the grain road, aligned with the market entrance."""
from pathlib import Path
import json,math,random
from stone import *
from layout import local
import granary
from joins import arch_section

X=20.0; GATE=-20.7; LEVY=-38.4
def level(y):
    t=max(0.,min(1.,(-y-22.)/13.))
    return .48-.69*t*t*(3.-2.*t)
def slab_walk(x0,y0,x1,y1):
    a=(x0,y0,level(y0));b=(x1,y0,a[2]);c=(x1,y1,level(y1));d=(x0,y1,c[2])
    walk.extend([[a,b,c],[a,c,d]])
def route():
    # The threshold and each change of grade coincide with an earthwork cross-section.
    for y in range(-48,-11):
        width=1.12 if GATE-.2<y<GATE+4 else 1.80 if y<-29 else 2.03
        slab_walk(X-width,y,X+width,y+1)
    for x0,y0,x1,y1 in [(14,-28,26,-24),(17.45,-44,22.4,-36),(16.1,-40.5,24.2,-38.4)]:
        yy=y0
        while yy<y1:
            end=min(y1,math.floor(yy)+1);slab_walk(x0,yy,x1,end);yy=end

def gate():
    group('92 Southern gate / Load-bearing towers, roof planes and open vaulted passage')
    width,height,mask=json.loads((Path(__file__).parent/'gate-silhouette.json').read_text())
    # Inset front faces above the eaves to form hipped roofs; the towers project
    # in front of both the curtain and the arch. Keep the north elevation readable too.
    def depths(px,row):
        tower=115<=px<=230 or 305<=px<=421
        if tower:
            t=max(0.,(65-row)/65.)
            return (-.46+1.51*t,2.70-1.37*t)
        return (.39,2.08) if 228<=px<=314 else (.60,1.60)
    def vertex(i,j,depth):
        return (X+(i-width*.5)/29.,GATE+depth,level(GATE)+(height-j)/29.)
    def edge(ps,mat):
        poly(mat,ps,[(sum(p[:2])/1.53,-p[2]/1.53) for p in ps])
    for j,row in enumerate(mask):
        i=0
        while i<len(row):
            if row[i]=='0':i+=1;continue
            start=i; px0=i*3;ref=depths(px0+1,j*3)
            i+=1
            while i<len(row) and row[i]=='1' and depths(i*3+1,j*3)==ref:i+=1
            x0=start*3;x1=min(width,i*3);y0=j*3;y1=min(height,y0+3)
            near,far=ref;near1,far1=depths(px0+1,y1)
            for d0,d1,reverse in [(near,near1,False),(far,far1,True)]:
                corners=[(x0,y1,d1),(x1,y1,d1),(x1,y0,d0),(x0,y0,d0)]
                if reverse:corners.reverse()
                poly('town/south_gate',[vertex(x,y,d) for x,y,d in corners],[(x/width,y/height) for x,y,d in corners])
            for k in range(start,i):
                a=k*3;b=min(a+3,width)
                if j==0 or mask[j-1][k]=='0':
                    ps=[vertex(a,y0,near),vertex(b,y0,near),vertex(b,y0,far),vertex(a,y0,far)]
                    poly('shingles' if y0<68 else ASH,ps,[(v[0]/1.23,-v[1]/1.23) for v in ps])
                if j+1<len(mask) and mask[j+1][k]=='0':
                    edge([vertex(a,y1,far1),vertex(b,y1,far1),vertex(b,y1,near1),vertex(a,y1,near1)],BOND)
            for x,boundary,neighbor in [(x0,start-1,-1),(x1,i,1)]:
                other=None if boundary<0 or boundary>=len(row) or row[boundary]=='0' else depths(boundary*3+1,y0)
                intervals=[(near,far,near1,far1)] if other is None else []
                if other:
                    other1=depths(boundary*3+1,y1)
                    if near<other[0]-.001:intervals.append((near,other[0],near1,other1[0]))
                    if far>other[1]+.001:intervals.append((other[1],far,other1[1],far1))
                for n,f,n1,f1 in intervals:
                    ps=[vertex(x,y1,n1),vertex(x,y1,f1),vertex(x,y0,f),vertex(x,y0,n)]
                    edge(ps if neighbor>0 else ps[::-1], 'shingles' if y0<65 else BOND)
    with frame(X,GATE,level(GATE),seed=802):
        # A second carved arch and rear jambs reveal the thickness when returning from town.
        arch_section(0,2.25,1.90,1.39,1.28,.24,.60,ASH,17)
        for side in (-1,1):
            x=side*1.53
            for j in range(5):block(x,2.25,j*.38,.30,.59,.378)
            barrier(side*5.03,.95,7.36,3.55)
            group('93 Guards of the arch / Twin braziers, shutter stays and damaged rafters')
            brazier(side*2.19,-1.25,0)
        for i in range(3):
            beam((-3.99+i*.26,-.34,5.79),(-3.76+i*.22,.57,6.75+i*.10),.10,.12,'soot')
        # The two short splayed wing returns make the wall sit into the wheat banks.
        for side in (-1,1):
            with frame(side*9.15,1.21,0,math.pi*.5+side*.15):
                courses(-1.3,1.45,0,-.10,1.45,.64)
        group('94 Gate forecourt / Cart ruts, inspection bench and pegged hurdles')
        for side in (-1,1):
            for i in range(3):
                x=side*(3.55+i*.92);y=-3.5+i*.20
                beam((x-.30,y-.32,.045),(x+.28,y+.31,.87),.13,.14)
                beam((x+.31,y-.33,.045),(x-.26,y+.29,.88),.13,.14)
            beam((side*3.28,-3.47,.52),(side*5.67,-3.10,.50),.12,.13)
        for i in range(4):box(-3.7+(i%2)*.57,-.70+(i//2)*.53,0,.53,.47,.47,'crateboards')
    group('95 Trampled wheat / Clumped stands and cut rows')
    cropfield(-27.7,-22.5,903)
def cropfield(start,end,seed):
    rng=random.Random(seed)
    for side in (-1,1):
        for r in range(9):
            y=start+(end-start)*r/9.
            for i in range(13):
                x=X+side*(3.65+i*.62)+rng.uniform(-.19,.19);yy=y+rng.uniform(-.13,.13)
                if rng.random()<.14 or (side<0 and 6.2<abs(x-X)<7.4 and r in (3,4,5)):continue
                h=rng.uniform(.44,.92)
                card('town/south_wheat'+str(i%2),x,yy,level(yy)-.035,h*.98,h,rng.uniform(-.21,.21),i%3==1)
def wheel(x,y,z,r):
    for k in range(12):
        a=k*math.tau/12;b=(k+1)*math.tau/12
        p=(x,y+r*math.cos(a),z+r*math.sin(a));q=(x,y+r*math.cos(b),z+r*math.sin(b))
        beam(p,q,.104,.105,'wheelrim')
        if k%2==0:beam((x,y,z),p,.060,.073)
    beam((x-.115,y,z),(x+.115,y,z),.18,.18,'iron')
def levy():
    z=level(LEVY)
    with frame(X,LEVY,z,seed=607):
        group('96 Requisition yard / Hay wagon, iron tyres, axles and bent drawbar')
        with frame(3.74,-.57,0,.19):
            for yy in (-.83,.88):
                beam((-.86,yy,.53),(.86,yy,.53),.14,.16)
                for side in (-1,1):wheel(side*.80,yy,.54,.53)
            for i in range(6):box(-.60+i*.24,0,.62,.23,2.58,.12,OAK)
            for side in (-1,1):
                for j in range(3):box(side*.73,0,.78+j*.17,.11,2.59,.145,OAK)
                for yy in (-1.15,0,1.12):beam((side*.73,yy,.62),(side*.82,yy,1.51),.10,.11)
                beam((side*.49,-1.19,.67),(side*.54,-2.70,.16),.105,.13)
            for layer in (0,1):
                for k in range(6-layer*2):
                    x=(k%2-.5)*.54;yy=(k//2-1+layer*.4)*.68
                    granary.bundle(x,yy,.78+.63*layer,.33-.025*layer,.84-.07*layer+.072*(k%2),k*.33)
        barrier(3.74,-.81,2.17,3.8)
        group('97 Grain weighhouse / Platform scale, hanging iron pans and levy desk')
        with frame(-3.84,1.32,0,-.08):
            box(0,0,-.10,3.9,2.8,.27,BOND)
            for k in range(11):box(-1.73+k*.347,0,.17,.331,2.77,.115,'crateboards')
            for x in (-1.62,1.62):
                for y in (-1.13,1.13):beam((x,y,.21),(x,y,2.8),.19,.22)
            beam((-1.78,-1.13,2.65),(1.78,-1.13,2.65),.21,.20)
            for side in (-1,1):
                ps=[(side*1.97,-1.56,2.70),(side*1.97,1.55,2.70),(0,1.55,3.33),(0,-1.56,3.33)]
                if side<0:ps.reverse()
                poly('madder',ps,[(p[0]/1.4,-p[1]/1.6) for p in ps])
            beam((-.80,-.54,.275),(-.80,-.54,1.94),.15,.15)
            beam((-1.54,-.54,1.82),(-.05,-.54,1.94),.077,.077,'iron')
            for xx,zz in [(-1.43,1.20),(-.15,1.28)]:
                for off in [-.19,.19]:beam((xx,-.54,zz+.61),(xx+off,-.54,zz),.024,.025,'iron')
                cylinder(xx,-.54,zz-.11,[(0,.075),(.09,.255),(.135,.27)],'brass',12)
            box(.85,.13,.28,1.1,.81,.78,'crateboards');flat('ledger',.56,-.15,1.1,.19,1.074,.47)
            barrier(0,0,3.9,2.8)
        group('98 Customs / Broken pole, lantern and ration crates')
        for side in (-1,1):
            x=side*2.1
            pier(x,3.2,-.03,.41,.37);beam((x,3.2,.38),(x,3.2,2.66),.16,.19)
        beam((-2.12,3.20,2.58),(-.92,3.15,2.67),.14,.17)
        lantern(-1.63,3.16,1.92);light(-1.63,3.02,2.14,.78)
        granary.barn()
        for i in range(3):box(5.1+i*.71,1.98,0,.64,.62,.56,'crateboards')
    group('98 Customs / Lodged grain and harvested stubble')
    cropfield(-45.1,-31.25,620)

