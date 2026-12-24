"""One longitudinal survey for the bridge, with each item owned by one bank."""
from stone import *
import ferry_survey as s

def plank(left,right,south,north,z0,z1,seed,walkable=True,skew=True):
    """Laid board. Its upper four bevels and the walking surface share vertices."""
    rng=random.Random(seed)
    def p(x,y,z):return (x,y+(s.axis(x) if skew else 0),z)
    def height(x):return z0+(z1-z0)*(x-left)/(right-left)
    cut=.043
    outline=[(left,south+cut),(left+cut*.64,south),(right-cut*.46,south),
             (right,south+cut*.71),(right,north-cut*.82),(right-cut*.60,north),
             (left+cut*.53,north),(left,north-cut*.70)]
    upper=[p(x,y,height(x)) for x,y in outline];lower=[p(x,y,height(x)-.128) for x,y in outline]
    u=.13+rng.randrange(4)*.19;v=rng.uniform(-1.,1.);mat='road/axle_oak'
    def tc(pt):return (u+(pt[0]-left)*.61,v-pt[1]/1.82)
    for k in range(8):
        j=(k+1)%8;side=[lower[k],lower[j],upper[j],upper[k]]
        poly('postwood',side,[(0,.8),(.7,.8),(.7,.12),(0,.12)])
    poly(mat,upper,[tc(pt) for pt in upper])
    if walkable:
        # Radiused corners project over a joist. A foot never falls between boards.
        for ps in [[p(left,south,z0),p(right,south,z1),p(right,north,z1)],[p(left,south,z0),p(right,north,z1),p(left,north,z0)]]:
            walk.append([pos(v) for v in ps])

def pin(x,y,z):
    cylinder(x,y,z,[(0,.022),(.009,.027),(.018,.020)],'iron',6)

def crossing(owner):
    boards=60;span=(s.EAST-s.WEST)/boards
    def owns(x):return ('dock' if x<s.SEAM else 'wood')==owner
    group('117 Ferry bridge / Hand-laid oak boards with pegs and recessed stringers')
    for i in range(boards):
        left=s.WEST+i*span;right=left+span
        if not owns((left+right)*.5):continue
        plank(left,right,-s.WIDTH/2,s.WIDTH/2,s.deck(left),s.deck(right),720+i)
        if i%2==0:
            x=left+span*.5
            for y in [-.93,.93]:pin(x,s.axis(x)+y,s.deck(x)-.003)
    left,right=(s.WEST,s.SEAM) if owner=='dock' else (s.SEAM,s.EAST)
    for dy in [-1.06,0,1.06]:
        beam((left,s.axis(left)+dy,s.deck(left)-.25),(right,s.axis(right)+dy,s.deck(right)-.25),.20,.32)
    group('118 Crossing bents / Piled trestles, diagonal braces and mortised handrails')
    stations=[s.WEST+i*1.50 for i in range(11)]
    for i,x in enumerate(stations):
        if not owns(x):continue
        y=s.axis(x);z=s.deck(x)
        for sign in [-1,1]:
            yy=y+sign*1.15
            if i not in (0,10) and i%2==0:
                bottom=s.water(yy)-.74
                beam((x+.11*sign,yy+sign*.17,bottom),(x,yy,z-.12),.24,.25)
                beam((x-.40,yy,s.water(yy)+.54),(x+.50,yy,z-.34),.12,.14)
            if i in (0,10):continue
            beam((x,yy,z-.25),(x+.025,yy,z+.90),.145,.145)
            with frame(x,yy,z+.88):block(0,0,0,.18,.18,.07,'beamwood')
        if i%2==0 and i not in (0,10):
            beam((x,y-1.35,z-.31),(x,y+1.35,z-.31),.24,.22)
    for i,(a,b) in enumerate(zip(stations,stations[1:])):
        if not owns((a+b)*.5):continue
        for sign in (-1,1):
            yy=sign*1.16
            for dz in (.36,.73):
                beam((a,s.axis(a)+yy,s.deck(a)+dz),(b,s.axis(b)+yy,s.deck(b)+dz),.087,.098)
            wallpoly([(a,s.axis(a)+yy-.045),(b,s.axis(b)+yy-.045),(b,s.axis(b)+yy+.045),(a,s.axis(a)+yy+.045)])
    group('119 Landing masonry / Abutment and twin gate beacons')
    x=s.WEST if owner=='dock' else s.EAST;y=s.axis(x);z=s.deck(x)
    # The top of the abutment butts into the underface of the oak deck.
    box(x+(1 if owner=='dock' else -1)*.25,y,z-.95,.5,2.75,.805,BOND)
    for sign in [-1,1]:
        with frame(x,y+sign*1.49,z,seed=889+sign):
            if sign<0:brazier(0,0,0)
            else:
                pier(0,0,-.15,.58,.65)
                lantern(0,0,.65);light(0,0,.88,.59);barrier(0,0,.63,.63)

def steps_and_berth():
    group('120 Lower wharf / Nine steps in a cut through the bank')
    x0,y0,x1,y1=s.STAIR;dx=(x1-x0)/9.
    for i in range(9):
        a=x0+i*dx;b=a+dx;z=s.QUAY-(i+1)*.16;previous=z+.16
        ps=[(a,y0,z),(b,y0,z),(b,y1,z),(a,y1,z)]
        poly('road/causeway',ps,[(x/1.90,-y/1.90) for x,y,z in ps],True)
        poly('road/bond',[(a,y0,z),(a,y1,z),(a,y1,previous),(a,y0,previous)],[(0,.15),(1,.15),(1,0),(0,0)])
        for y in [y0,y1]:
            ps=[(a,y,z-.86),(b,y,z-.86),(b,y,z),(a,y,z)]
            vertical(BOND,ps if y==y0 else ps[::-1])
            with frame((a+b)/2,y+(-.105 if y==y0 else .105),z):
                block(0,0,-.22,dx-.012,.214,.28,'road/bond')
        # Show earth-retaining reveals where the steps are below the quay.
        for y in [y0-.22,y1+.22]:
            top=s.QUAY-.04
            if x0+i*dx> -21.22:top=z+.12
            ps=[(a,y,z-.12),(b,y,z-.12),(b,y,top),(a,y,top)]
            vertical(BOND,ps if y==y0-.22 else ps[::-1])
    group('121 Lower wharf / Cargo deck, splayed piles, cleats and mooring bollards')
    x0,y0,x1,y1=s.BERTH;n=20;dx=(x1-x0)/n
    for i in range(n):
        a=x0+i*dx;plank(a,a+dx,y0,y1,s.LOW,s.LOW,400+i,True,False)
    for y in (y0+.21,(y0+y1)*.5,y1-.21):
        beam((x0,y,s.LOW-.23),(x1,y,s.LOW-.23),.18,.22)
    for x in [x0+.27,x0+2.30,x1-.18]:
        for y in [y0+.18,y1-.17]:
            beam((x+.13,y,s.water(y)-.73),(x,y,s.LOW+.42),.19,.21)
            cylinder(x,y,s.LOW+.28,[(0,.132),(.09,.135),(.11,.120)],'iron',9)
            barrier(x,y,.20,.22)
    for y in [y0+.40,y1-.35]:
        beam((x1-.21,y,s.LOW-.40),(x1-1.33,y,s.water(y)+.13),.13,.14)
    # Landward edge of the berth is an actual cut filled by a dock sill.
    for y,z in [(y0,s.LOW),(y1,s.LOW)]:
        ps=[(x0,y,z-1.),(x1,y,z-1.),(x1,y,z-.13),(x0,y,z-.13)]
        vertical(OAK,ps if y==y0 else ps[::-1])

