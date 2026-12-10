"""Cross-sections of the river and an excavated lower berth on the west bank."""
import math,random
from stone import *
import ferry_survey as plan
import lowfields,west_survey,west_earth
from surface import subtract,border,signed_area
from rural_detail import boulder

CUTS=[border(ps,0,1) for ps in (plan.bridge_polygon(),plan.rect(plan.STAIR),plan.rect(plan.BERTH))]
def trim(poly,west):
    out=[poly]
    for boundary in CUTS if west else CUTS[:1]:
        out=[p for face in out for p in subtract(face,boundary,0,1)]
    return [p for p in out if len(p)>=3 and abs(signed_area(p,0,1))>1e-7]

def section(y):
    from south_road import level
    e=plan.eastlip(y);w=plan.westlip(y);h=lowfields.elevation(e,y) if y<-44 else level(y)
    t=max(0.,min(1.,(-20-y)/13))
    f=plan.platform(y)
    def apron(a):return a+(plan.QUAY-a)*f
    water=plan.water(y)
    row=[(w-32,y,2.3+t*1.15),(w-13,y,apron(1.7+t*.36)),(w-8,y,apron(1.18+t*.21)),
            (w-4.1,y,apron(.71)),(w-1.70,y,apron(.12)),(w,y,west_survey.ground(w,y)),
            (w+.73,y,water+1.24),(w+1.30,y,water+.43),(w+1.88,y,water-.46),
            (e-2.23*t-.13,y,water-.55),(e-1.41*t-.085,y,water+.32),
            (e-.78*t-.044,y,h-.75),(e-.33*t-.023,y,h-.22),(e,y,h)]
    crest=max(0.,min(1.,(y+23.)/3.))
    crest=crest*crest*(3.-2.*crest)
    for k,xx,zz in [(6,-10.024205,-.992178),(7,-9.886016,-1.49),(8,-9.80,-3.22)]:
        old,_,h0=row[k];row[k]=(old+(xx-old)*crest,y,h0+(zz-h0)*crest)
    return row
def boundary_point(a,b,z):
    f=(z-a[2])/(b[2]-a[2])
    return (a[0]+f*(b[0]-a[0]),a[1],z)

def make(owner):
    rng=random.Random(333)
    stations=sorted(set([float(i) for i in range(-70,-19)]+[west_survey.STAIR[1],west_survey.STAIR[1]+west_survey.STAIR[3]*west_survey.STAIR[6],-34.40,-30.42]+[plan.STAIR[1],plan.STAIR[3],plan.BERTH[1],plan.BERTH[3]]),reverse=True)
    for y,n in zip(stations,stations[1:]):
        a,b=section(y),section(n)
        river_owner='dock' if -54.0<=n and y<=-26 else 'barn'
        inner_owner='wood' if river_owner=='dock' else 'barn'
        west_earth.paving(owner,y,n,trim)
        for k in range(5,len(a)-1):
            belongs=river_owner if k<9 else inner_owner
            if belongs!=owner:continue
            group('114 River bed / Gravel shelf and field bank' if k>=8 else '115 West quay / Battered rock, made ground and cobbled apron')
            pts=[a[k],b[k],b[k+1],a[k+1]]
            mat=EARTH if k==12 else 'nodes/forge/basalt' if k in (5,10) else 'nodes/forge/wet_rock'
            if k in (8,12):uv=lambda p:(p[0]/2.7,-p[1]/2.7)
            else:uv=lambda p:(p[1]/1.83,(p[0]*.46-p[2])/1.83)
            for tri in ([pts[0],pts[1],pts[2]],[pts[0],pts[2],pts[3]]):
                # Water and the submerged channel remain continuous under the wharf.
                pieces=trim(tri,k<8) if -47<y<-35 and (k<=6 or k>=11) else [tri]
                for ps in pieces:poly(mat,ps,[uv(p) for p in ps])
        if owner==river_owner:
            group('116 River bed / Downstream reach and wake around the piles')
            z=plan.water(y);zn=plan.water(n)
            ps=[boundary_point(a[7],a[8],z),boundary_point(b[7],b[8],zn),
                boundary_point(b[9],b[10],zn),boundary_point(a[9],a[10],z)]
            poly('town/current',ps,[(x/2.56,-y/2.80) for x,y,z in ps])
        # Seed each station independently of chunk ownership to keep matching shores.
        seed=int(-y*100);rng.seed(seed)
        if y<-25:
            for j in (4,6,10):
                belongs=river_owner if j<8 else inner_owner
                x,yy,z=a[j]
                if owner!=belongs or abs(yy-plan.axis(x))<2.65 or (-46.3<yy<-40.2 and j<8):continue
                if j==4 and -49<yy<-21:continue
                r=rng.uniform(.26,.71);boulder(x,yy-.26,z-.13,r,.72*r,seed+j,j==4)
            if int(-y)%2==0 and river_owner==owner and not (-49<y<-27):
                x,yy,z=a[3];h=rng.uniform(2.4,3.8)
                card('nodes/post/fir_broad',x,yy,z-.04,h*.76,h,.075)

