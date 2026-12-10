"""Tapered, coursed gristmill with an iron shaft and four individually rigged stocks."""
from stone import *
from joins import arch_section
from west_workshops import meal_shed
from landing_sets import rope,crate
from ferry_banks import fence
import west_survey as s
def radius(z):return 1.71-.121*max(0.,z)
def stone_drum():
    rng=random.Random(1528);riser=.32
    for row in range(14):
        z=-.11+row*riser;low=radius(z);high=radius(z+riser);n=18 if row<9 else 16
        for j in range(n):
            mid=math.tau*(j+.5*(row%2))/n
            front=math.atan2(math.sin(mid+math.pi/2),math.cos(mid+math.pi/2))
            if abs(front)<(.37 if row<6 else .19 if row==6 else .0):continue
            if 8<=row<=10 and abs(front+.78)<.21:continue
            a=mid-math.pi/n+.005;b=mid+math.pi/n-.005
            inset=rng.uniform(.005,.038)
            def ring(r,h):
                return [(math.cos(t)*(r-inset),math.sin(t)*(r-inset),h) for t in (a,mid,b)]
            rows=[ring(low-.025,z),ring(low,z+.034),ring(high,z+riser-.043),ring(high-.038,z+riser-.013)]
            for i,(bot,top) in enumerate(zip(rows,rows[1:])):
                for k in (0,1):
                    ps=[bot[k],bot[k+1],top[k+1],top[k]]
                    key=(j+row*7)%16;u=(key%4+.04)/4;v=(key//4+.05)/4
                    uv=[(u+k*.098,v+.196),(u+(k+1)*.098,v+.196),(u+(k+1)*.098,v+.012),(u+k*.098,v+.012)]
                    poly('road/ashlars',ps,uv)
            outer=rows[-1];inner=[(x*.82,y*.82,h-.012) for x,y,h in outer]
            for k in (0,1):
                ps=[outer[k],outer[k+1],inner[k+1],inner[k]]
                poly(BOND,ps,[(x,-y) for x,y,z in ps])
            for k in (0,2):
                x,y,h=rows[0][k];u,v,z1=outer[k]
                ps=[(x*.82,y*.82,h),(x,y,h),(u,v,z1),(u*.82,v*.82,z1)]
                if k==0:ps.reverse()
                poly(BOND,ps,[(0,1),(1,1),(1,0),(0,0)])
        # The masonry backing and its narrow reveals are visible between the stones.
        for j in range(n):
            m=math.tau*(j+.5*(row%2))/n
            f=math.atan2(math.sin(m+math.pi/2),math.cos(m+math.pi/2))
            if (abs(f)<(.37 if row<6 else .19 if row==6 else 0)) or (8<=row<=10 and abs(f+.78)<.21):continue
            a,b=m-math.pi/n,m+math.pi/n
            ps=[(math.cos(t)*(r-.085),math.sin(t)*(r-.085),v) for t,r,v in [(a,low,z),(b,low,z),(b,high,z+riser),(a,high,z+riser)]]
            poly(BOND,ps,[(0,1),(.45,1),(.45,.6),(0,.6)])
    # The front door stands back inside the opening and receives real light.
    arch_section(0,-1.46,1.34,.50,.45,.16,.39,BOND,11)
    for x in [-.57,.57]:pier(x,-1.47,-.06,.21,1.47)
    box(0,-1.01,-.02,1.21,.13,1.85,'door')
    block(0,-1.68,-.04,1.31,.51,.14,ASH)
    card('honey',-.91,-1.17,2.56,.34,.51,-.48);light(-.89,-1.26,2.80,.49)
    for j in range(20):
        ang=math.tau*j/20
        beam((math.cos(ang)*1.15,math.sin(ang)*1.15,4.19),(math.cos(ang)*1.32,math.sin(ang)*1.32,4.42),.10,.11)
    for k in range(5):
        z=4.30+k*.245;r=1.49*(1-k*.18);rr=1.49*(1-(k+1)*.18)
        cylinder(0,0,z,[(0,r),(.055,r+.017),(.255,rr)],'shingles',20)
    cylinder(0,0,5.50,[(0,.15),(.21,.11),(.39,.018)],'brass',10)
def sail(index,angle,length,cloth):
    # A blade is built in its own radial/tangential plane in front of the masonry.
    def v(r,t,d=0):
        return (math.sin(angle)*r+math.cos(angle)*t,-1.66-.041*r-.091*t+d,4.41+math.cos(angle)*r-math.sin(angle)*t)
    beam(v(.10,0),v(length,0),.112,.14,OAK)
    ribs=round(length/.47)
    for i in range(2,ribs+1):
        r=i*length/ribs
        if index==1 and i==ribs:continue
        beam(v(r,-.04),v(r,.60),.051,.060,'postwood')
    beam(v(.82,.56),v(length-(.33 if index==1 else .04),.56),.056,.069,OAK)
    if not cloth:return
    cols=4;rows=10
    for i in range(rows):
        for j in range(cols):
            if (i,j) in {(5,2),(7,1),(3,3)} or (j==3 and (i+index)%3==1) or (i>7 and i+j+index>10):continue
            def coord(a,b):
                r=.91+(length-.96)*a/rows
                t=.045+.78*b/cols
                if b==cols:
                    t+=[.16,-.07,.04,.23,-.05][(a+index)%5]
                    r+=[.02,.15,-.04][(a+index)%3]
                return v(r,t,-.070-.055*math.sin(math.pi*b/cols)*math.sin(a*.79+index))
            ps=[coord(i,j),coord(i+1,j),coord(i+1,j+1),coord(i,j+1)]
            uv=[(i/rows,j/cols),((i+1)/rows,j/cols),((i+1)/rows,(j+1)/cols),(i/rows,(j+1)/cols)]
            poly('town/sail_linen',ps[::-1],uv[::-1])
            poly('town/sail_linen',[(x,y+.026,z) for x,y,z in ps],uv)
def mill():
    x,y=s.TOWER;z=s.ground(x,y)
    group('137 Tower mill / Hollow tapered stone drum, recessed door and shingled cap')
    with frame(x,y,z,seed=1505):
        stone_drum()
        wallpoly([(1.70*math.cos(i*math.tau/20),1.70*math.sin(i*math.tau/20)) for i in range(20)])
        group('138 Broken sweep / Iron axle, exposed lattice, torn sails and locking rope')
        beam((0,-1.56,4.41),(0,-.20,4.41),.28,.30,'iron')
        for i,(a,l,c) in enumerate([(-.84,3.21,True),(.73,2.40,False),(2.31,2.86,True),(3.99,3.22,True)]):
            sail(i,a,l,c)
        for j in range(12):
            a=j*math.tau/12;b=(j+1)*math.tau/12
            def u(r,theta,d):return (r*math.cos(theta),d,4.41+r*math.sin(theta))
            poly('wheelrim',[u(.26,a,-1.80),u(.26,b,-1.80),u(.26,b,-1.63),u(.26,a,-1.63)],[(0,1),(.36,1),(.36,.2),(0,.2)])
            poly('brass',[u(0,0,-1.84),u(.23,a,-1.81),u(.23,b,-1.81)],[(.5,.5),(0,0),(1,0)])
        # The damaged sweeps are physically tied off. The river wheel elsewhere runs freely.
        rope([(2.16,-1.81,2.78),(2.24,-1.69,1.96),(2.55,-1.41,.69),(2.64,-1.34,.48)],.040)
        beam((2.64,-1.34,-.08),(2.64,-1.34,.68),.15,.15)
        crate(-2.12,.03,.02,.76)
        lantern(.82,-1.49,1.02);light(.84,-1.65,1.30,.63)
    meal_shed()
    group('139 Mill yard / Curved fence, millstones and grain sacks')
    pts=[(x+2.92*math.cos(i*math.pi/10),y+2.63*math.sin(i*math.pi/10)) for i in range(-3,15)]
    fence(pts,s.ground)
    with frame(x-1.82,y-2.12,s.ground(x-1.82,y-2.12)):
        cylinder(0,0,-.02,[(0,.48),(.15,.49),(.18,.47)],BOND,22)
        cylinder(0,0,.16,[(0,.069),(.031,.068)],'iron',9)

