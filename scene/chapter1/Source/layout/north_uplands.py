"""Snow shelves, asymmetric gneiss headwalls, cliff toes and the upper mountain stream."""
import math,random
from stone import *
from rural_detail import boulder
from north_grade import section
from north_ground import land_z
def top_tri(ps,mat):
    a,b,c=ps
    if (b[0]-a[0])*(c[1]-a[1]) < (b[1]-a[1])*(c[0]-a[0]):ps=[a,c,b]
    flatness=abs((ps[1][2]-ps[0][2]))+abs((ps[2][2]-ps[0][2]))
    poly(mat,ps,[(x*.38+y*.12,-y*.37-z*.30 if flatness>.55 else -y*.46) for x,y,z in ps])
def gorge(rows):
    from north_falls import PROFILE
    from alpine_horizon import weathered
    group('201 Gorge / Glacial headwall, notch, talus fans and two foaming plunge pools')
    # The crest runs ACROSS the valley. The two banks have different fractures
    # and different toe lengths, leaving the waterfall cut into one mountain.
    for i,(a,b) in enumerate(zip(rows,rows[1:])):
        for j in range(10):
            ps=[(x,y+.06,z-.17) for x,y,z in (a[j],b[j],b[j+1],a[j+1])]
            for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):top_tri(tri,WET)
    lips=[]
    for side in (-1,1):
        grid=[]
        for i,(x,y,z,w) in enumerate(PROFILE):
            wet=rows[i][0 if side<0 else -1];rip=math.cos(y*.47+1.9*side)
            extent=max(5.1,wet[0]-(5.60+.08*(y-50))) if side<0 else 14.5
            low=max(0,min(1,(y-49.1)/6.5))
            row=[]
            for k,t in enumerate([0.,.035,.11,.21,.31,.45,.59,.76,1.0]):
                spread=t*extent
                px=wet[0]+side*(spread-.11*(1-t))
                py=wet[1]+min(1,t*3)*(1.16*math.sin(t*7.0+side*2.32)+.87*rip*t)
                hill=(1.45+2.1*low)*math.sin(t*math.pi)**.75+1.17*math.sin(spread*.65+side*1.3)*min(1,t*4)
                ledge=.63*math.sin(1.27*y+side*.8)*min(1,t*5)
                cap=wet[2]+hill+ledge+(.18 if k>0 else -.16)
                try:orig=land_z(px,py)
                except ValueError:orig=-2.39 if side>0 else -2.11
                fade=max(0,min(1,(t-.65)/.35))
                cap=(1-fade)*cap+fade*(orig-.10)
                row.append((px,py,cap))
            grid.append(row)
        lips.append(grid[0])
        for i,(a,b) in enumerate(zip(grid,grid[1:])):
            for k in range(len(a)-1):
                ps=[a[k],b[k],b[k+1],a[k+1]];run=abs(a[k][1]-b[k][1]);rise=abs(a[k][2]-b[k][2])
                for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):
                    if k<1 or rise>max(.6,run*1.24):top_tri(tri,WET if k<1 else GNEISS)
                    else:weathered(tri)
        for i,k in [(0,4),(2,6),(5,4),(7,3),(8,6),(10,4),(12,2),(14,3)]:
            x,y,z=grid[i][k];rr=.42+.11*((i+k)%5)
            boulder(x,y,z-.19,rr,rr*.68,2600+i+k+side,True)
            if i in (0,2,7,8) and k>=3:
                card('nodes/post/fir_tall',x,y,z-.09,1.92,3.17,.1*(i%3))
    # The headwater winds away behind the upper shelf into a snow-covered saddle.
    group('203 Headwaters / Snow bowls and river entering from the high pass')
    oldwater=list(rows[0]);oldbanks=lips
    for j in range(1,14):
        t=j/13;xc=17.34+.43*j+.71*math.sin(j*.49);yy=63+j*1.10
        z=9.92+j*.098;width=1.48-.051*j
        wet=[(xc+(k/5-1)*width,yy+.08*math.sin(k*.68+j*.34),z+.021*math.cos(k*.61)) for k in range(11)]
        for k in range(10):
            ps=[oldwater[k],oldwater[k+1],wet[k+1],wet[k]]
            poly('town/current',ps,[(x/2.42,-y/2.42) for x,y,h in ps])
        newbanks=[]
        for idx,side in enumerate((-1,1)):
            out=[]
            for k,base in enumerate(lips[idx]):
                r=k/8;off=base[0]-rows[0][0 if side<0 else -1][0]
                x=wet[0 if side<0 else -1][0]+off*(1+.19*t)
                y=yy+base[1]-rows[0][0 if side<0 else -1][1]+.44*r*math.sin(j*.53)*min(1,j/3)
                h=base[2]+(z-9.92)*(1-r)+(2.81*math.sin(math.pi*r)+.72*math.sin(k*.8+j*.62))*min(1,j/3)
                if k==0:h=z-.15
                if k==8:h=min(base[2]-.05,-2.68)
                out.append((x,y,h))
            for k in range(8):
                qs=[oldbanks[idx][k],out[k],out[k+1],oldbanks[idx][k+1]]
                for tri in ([qs[0],qs[1],qs[2]],[qs[0],qs[2],qs[3]]):
                    if k==0:top_tri(tri,WET)
                    else:weathered(tri)
            newbanks.append(out)
        oldwater=wet;oldbanks=newbanks
    # Close the head of the ridge against the scenery with real slopes reaching below river level.
    far=list(reversed(oldbanks[0]))+oldwater+oldbanks[1]
    for i,(a,b) in enumerate(zip(far,far[1:])):
        toe=lambda p:(p[0],p[1]+6.,-6.9)
        for tri in ([a,b,toe(b)],[a,toe(b),toe(a)]):top_tri(tri,GNEISS)
    for x,y,z,r in [(14.38,58.25,9.33,.69),(17.96,57.99,9.10,.51),(12.47,54.01,4.49,.69),(16.66,53.87,4.34,.81),(13.54,53.84,4.28,.38)]:
        boulder(x,y,z-.24,r,r*.79,2804+int(x*8),True)
def firs():
    group('207 Mountain road / Snow-bent firs and scattered survey cairns outside the carriageway')
    cand=[(-13,45.2),(-13.8,47.3),(-12,51.1),(-11.2,53.2),(-10.4,54.9),(-9.1,55.3),
          (-4.1,57.1),(0.8,56.9),(4.5,55.5),(3.6,42.5),(4.2,45.0),(-3.2,47.8),
          (-8.9,38.2),(-8.9,41),(.4,30.2),(21.4,39.8),(23.1,38.3),(28.,39.),(29.,37.7),(34.,29.3)]
    for i,(x,y) in enumerate(cand):
        if section(x,y)[0]<1.35:continue
        try:z=land_z(x,y)
        except ValueError:continue
        h=2.24+.31*((3*i)%7)
        if i%4==0:boulder(x,y,z-.17,.70,.64,2800+i,True)
        else:card('nodes/post/fir_broad' if i%3==0 else 'nodes/post/fir_tall',x,y,z-.095,h*.58,h,.12*(i%3))

