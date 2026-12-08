"""Mortared pilgrim lanes. The north mouth shares the actual plaza perimeter vertices."""
from stone import *
from streets import CENTER,RADIUS,BELL,disc_point,CUT_Y
from layout import LINES
from surface import clip,border,subtract,signed_area
from civic_detail import court_outline

def court():
    return [(BELL[0]+x,BELL[1]+y) for x,y in court_outline()]
def lay(points,width,north):
    ring=[disc_point(RADIUS,i*math.tau/96)[:2] for i in range(96)]
    plaza=border(clip(ring,lambda p:p[1]-CUT_Y),0,1)
    # In the southeast only the actual receiving triangle owns its top.
    abbey=court()
    abbey_tris=[border([BELL,a,b],0,1) for a,b in zip(abbey,abbey[1:]+abbey[:1])]
    def exposed(ps):
        ps=subtract(ps,plaza,0,1)
        for ed in abbey_tris:
            ps=[p for poly in ps for p in subtract(poly,ed,0,1)]
        return [p for p in ps if len(p)>=3 and abs(signed_area(p,0,1))>.000001]
    ranks=[]
    for j,(x,y,z) in enumerate(points):
        prev=points[max(j-1,0)];after=points[min(j+1,len(points)-1)]
        dx,dy=after[0]-prev[0],after[1]-prev[1];length=math.hypot(dx,dy)
        row=[]
        for k in range(6):
            f=k/5.
            if north and j==0:
                row.append(disc_point(RADIUS,(24+k)*math.tau/96))
            elif north and j==len(points)-1:
                row.append((-16.38-3.32*f,32.66,3.90))
            else:
                row.append((x+dy/length*width*(1-2*f),y-dx/length*width*(1-2*f),z))
        ranks.append(row)
    for index,(one,two) in enumerate(zip(ranks,ranks[1:])):
        for k in range(5):
            for tri in [[one[k],two[k],two[k+1]],[one[k],two[k+1],one[k+1]]]:
                for ps in exposed(tri):
                    poly(PAVE,ps,[(x/1.90,-y/1.90) for x,y,z in ps],True)
        for k,sgn in [(0,1),(5,-1)]:
            a,b=one[k],two[k];dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy)
            if length<.02:continue
            outward=(sgn*dy/length,-sgn*dx/length)
            def verge(p,r,d):return (p[0]+r*outward[0],p[1]+r*outward[1],p[2]-d)
            # Successive benches flare all the way to a buried toe, rather than a vertical sheet.
            for r,s,h,d,mat in [(0,.46,0,.075,'road/frost_verge'),(.46,1.32,.075,.49,'road/frost_verge'),(1.32,2.6,.49,2.8,'road/frost_verge')]:
                p=[verge(a,r,h),verge(a,s,d),verge(b,s,d),verge(b,r,h)]
                if signed_area(p,0,1)<0:p.reverse()
                for tri in ([p[0],p[1],p[2]],[p[0],p[2],p[3]]):
                    for ps in exposed(tri):poly(mat,ps,[(x/2.2,-y/2.2) for x,y,z in ps])
            # Flush dark edging on the lane itself stops at both receiving thresholds.
            if (north and index==0) or (not north and index in (0,len(ranks)-2)):continue
            n=max(1,round(length/.65))
            for j in range(n):
                t=(j+.5)/n;x=a[0]+dx*t;y=a[1]+dy*t;z=a[2]+(b[2]-a[2])*t
                if math.dist((x,y),CENTER)<RADIUS+.44 or y>32.28 or (22.9<y<26.0 and -9.2<x<-4.4):continue
                with frame(x,y,z,math.atan2(dy,dx)):block(0,0,-.074,length/n-.028,.18,.107)
def build():
    group('64 Pilgrim walk / Buttressed hillside processional lane')
    pts=[(x,y,z) for (x,y),z in zip(LINES['sTop','high_chapel'],(3.,3.05,3.16,3.23,3.38,3.59,3.78,3.90))]
    lay(pts,1.06,False)
    group('64 Pilgrim walk / Five fitted arches of paving at the plaza threshold')
    lay([(-18.27,28.95,3.),(-18.16,29.9,3.18),(-18.09,31.3,3.56),(-18.04,32.66,3.90)],1.65,True)

