"""Six stone treads carrying the east edge of the windmill close uphill."""
from stone import *
import west_survey as s
from field_edges import walk_strip
def build():
    cx,y0,width,run,lo,rise,n=s.STAIR
    y1=y0+n*run;x0=cx-width/2;x1=cx+width/2
    group('145 Malt stair / Six raised treads, open landings and mortared cheeks')
    walk_strip([(-35.08,-36.20,1.38),(-33.14,-35.22,1.08),(cx,-34.54,.85),(cx,y0+.025,width/2)],s.ground)
    walk_strip([(cx,y1-.025,width/2),(cx,-29.79,.93),(-32.11,-28.91,1.10),(-32.22,-26.39,1.32)],s.ground)

    for i in range(n):
        a=y0+i*run;b=a+run;z=lo+(i+1)*rise
        # Each tread is a set of three dressed stones with one joined walking height.
        widths=(.36,.32,.32) if i%2 else (.26,.41,.33)
        x=x0
        for share in widths:
            u=x+width*share
            ps=[(x,a,z),(u,a,z),(u,b,z),(x,b,z)]
            poly('road/causeway',ps,[(v[0]/1.8,-v[1]/1.8) for v in ps],True)
            vertical(ASH,[(x,a,z-rise),(u,a,z-rise),(u,a,z),(x,a,z)])
            x=u
        for side in [-1,1]:
            x=cx+side*width/2
            ps=[(x,a,z-.35),(x,b,z-.35),(x,b,z),(x,a,z)]
            vertical(BOND,ps if side>0 else ps[::-1])
            with frame(x+side*.10,(a+b)/2,z):
                block(0,0,-.17,.20,run-.016,.24,BOND)
            if i in [0,3,5]:
                pier(x+side*.18,(a+b)/2,z-.17,.31,.57 if i!=5 else .80)
    for side in [-1,1]:
        x=cx+side*(width*.5+.14)
        wallpoly([(x-.10,y0+.12),(x+.10,y0+.12),(x+.10,y1-.12),(x-.10,y1-.12)])
