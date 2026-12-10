"""Walking footprints and two stone stairs set into the surveyed west-bank earth."""
from field_edges import walk_strip
from stone import *
import terrace_plan as t
def disc(x,y,z,r):
    for i in range(18):
        p=[(x+r*math.cos(j*math.tau/18),y+r*math.sin(j*math.tau/18),z) for j in (i,i+1)]
        walk.append([(x,y,z),*p])
def strip(points):
    def estimate(x,y):
        _,z=t.influence(round(x,5),round(y,5));return z
    walk_strip([(x,y,r) for x,y,z,r in points],estimate)
def roads(site):
    for edge,line in t.ROADS.items():
        if site not in edge:continue
        split=t.SPLITS[edge]
        part=line[:split+1] if site==edge[0] else line[split:]
        if site=='boss':continue # plaza already owns the ring and all inner collision
        if site=='bridge':part=[line[split],(-18.61,-2.58,.48,1.29)]
        if site=='homes' and edge==('homes','boss'):part=part+[line[split+1]]
        strip(part)
        x,y,z,r=line[split]
        if site not in ('boss','bridge'):disc(x,y,z,r)
    if site in ('wheel','homes'):
        x,y,z,r=t.WHEEL if site=='wheel' else t.HOMES;disc(x,y,z,r)
        for branch in t.BRANCHES:
            if (site=='wheel')==(branch[0][0]>-25):strip(branch)
    if site=='wheel':
        barrier(-15.31,-7.47,3.19,2.42)
        barrier(-18.,-6.9,1.62,2.41)
def stair(site):
    cx,y0,w,run,lo,rise,n=t.STAIRS[site];x0=cx-w/2;x1=cx+w/2
    group('148 West mill access / Seven shingle-bank steps' if site=='wheel' else '149 Residential close / Seven battered limestone treads')
    for i in range(n):
        a=y0+i*run;b=a+run;z=lo+(i+1)*rise
        widths=(.27,.41,.32) if i%2 else (.38,.29,.33)
        u=x0
        for f in widths:
            v=u+f*w;pts=[(u,a,z),(v,a,z),(v,b,z),(u,b,z)]
            poly('road/causeway',pts,[(xx/2.20,-yy/2.20) for xx,yy,_ in pts],True)
            vertical(BOND,[(u,a,z-rise),(v,a,z-rise),(v,a,z),(u,a,z)])
            u=v
        for side in (-1,1):
            x=cx+side*w/2
            ps=[(x,a,z-.45),(x,b,z-.45),(x,b,z),(x,a,z)]
            vertical(BOND,ps if side>0 else ps[::-1])
            with frame(x+side*.145,(a+b)/2,z):
                block(0,0,-.21,.29,run-.012,.35,BOND)
                if i in (0,n-1):pier(0,0,.11,.36,.49)
        if i in (0,n-1) and site=='homes':
            x=x0-.19;yy=(a+b)*.5;lantern(x,yy,z+.69);light(x,yy,z+.89,.41)
    for side in [-1,1]:
        x=cx+side*(w/2+.13);wallpoly([(x-.10,y0+.06),(x+.10,y0+.06),(x+.10,y0+n*run-.06),(x-.10,y0+n*run-.06)])

