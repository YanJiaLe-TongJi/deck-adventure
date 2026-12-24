"""The rear forest rises from bedrock to the snow line on both sides of the gorge."""
import math
from stone import *
from catchment import banks
from east_bank import grade
from north_uplands import top_tri
def weathered(tri):
    a,b,c=tri
    if (b[0]-a[0])*(c[1]-a[1]) < (b[1]-a[1])*(c[0]-a[0]):tri=[a,c,b]
    poly('town/alpine_ridge',tri,[((x+44)/116,(83-y)/36) for x,y,z in tri])
def east_height(x,y):
    start=grade(x,52)
    t=max(0,min(1,(y-52)/13))
    rise=3.2+3.3*math.sin(x*.092+y*.115)**2+2.7*math.sin(x*.18-y*.095)**4
    return start+t*rise+.54*t*math.sin(x*.41+y*.32)
def highlands():
    group('209 Alpine horizon / East-bank snow benches and the pine line below the pass')
    rows=[]
    edge=banks(52)[0]
    abscissae=sorted({edge,68.,*[v for v in [*range(20,68,2),20.79,38.21] if v>edge]})
    fractions=[(x-edge)/(68-edge) for x in abscissae]
    for yy in [52,53,54.5,56,58,60.5,63,66,69,73,77,81]:
        l=banks(yy)[0]
        ps=[]
        for t in fractions:
            x=l+(68-l)*t;z=east_height(x,yy)
            ps.append((x,yy,z))
        rows.append(ps)
    for j,(a,b) in enumerate(zip(rows,rows[1:])):
        for k in range(len(a)-1):
            ps=[a[k],a[k+1],b[k+1],b[k]]
            for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):weathered(tri)
        # Stone bank drops below the northern stream, all along the outer toe.
        a0,b0=a[0],b[0];p=[(a0[0]-1.31,a0[1],-5.85),(b0[0]-1.31,b0[1],-5.85),b0,a0]
        for tri in ([p[0],p[1],p[2]],[p[0],p[2],p[3]]):top_tri(tri,GNEISS)
    for j in (3,5,7,9):
        for k in (1,4,8,11,15,18):
            x,y,z=rows[j][k];h=2.25+.41*((j+k)%6)
            card('nodes/post/fir_tall',x,y,z-.12,h*.55,h,.13*(k%3))
    group('210 Western high pass / Forested ridge above the old alpine shelf')
    # The toes of this distant ridge are buried. A winding crest breaks the far horizon behind the gateway.
    xx=list(range(-39,14,2));rows=[]
    for j,(y,h) in enumerate([(59.,-6.9),(62.,-2.95),(64.5,2.80),(67.0,5.92),(70.,8.22),(73.,7.2),(77.,3.80),(81.,-6.90)]):
        row=[]
        for k,x in enumerate(xx):
            t=math.sin(j*math.pi/7)
            end=min(1.,max(0.,min(x-xx[0],xx[-1]-x)/10.8));end=end*end*(3-2*end)
            z=-6.9+end*(h+6.9+t*(.87*math.sin(x*.37+j*.33)+1.42*math.sin(x*.16-.76)**2)-1.5*t)
            row.append((x,y+t*(1.42*math.sin(x*.19+j*.38)+1.11*math.sin(x*.29-j*.11)),z))
        rows.append(row)
    for j,(a,b) in enumerate(zip(rows,rows[1:])):
        for k in range(len(xx)-1):
            ps=[a[k],a[k+1],b[k+1],b[k]]
            for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):weathered(tri)
    for j,fin in [(2,1),(3,0),(4,2)]:
        for k in range(2+fin,len(xx)-2,3):
            x,y,z=rows[j][k];t=2.22+(k%4)*.32
            if z>1.25:card('nodes/post/fir_broad' if k%2 else 'nodes/post/fir_tall',x,y,z-.11,t*.60,t)

