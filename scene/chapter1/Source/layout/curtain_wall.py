"""Outer curtain follows the south gate's rear plinth into two earth banks."""
from stone import *
from south_road import X,GATE,level

def connect():
    group('93 South enceinte / Rampart returns, broken merlons and grassed revetment')
    for side in (-1,1):
        points=[(X+side*9.15,GATE+1.40,2.82),(X+side*11.45,GATE+1.65,2.62),
                (X+side*14.85,GATE+2.68,2.08),(X+side*17.65,GATE+5.02,1.53),
                (X+side*20.65,GATE+7.42,.83)]
        for j,(a,b) in enumerate(zip(points,points[1:])):
            ax,ay,ah=a;bx,by,bh=b;dx=bx-ax;dy=by-ay
            le=math.hypot(dx,dy);n=max(2,round(le/.82));off=level(ay)
            with frame(ax,ay,off,math.atan2(dy,dx),seed=934+j):
                # Taper at the turn. The inner berm climbs the lower courses.
                for face in (-1,1):
                    yy=face*.42
                    ps=[(0,yy,-.12),(le,yy,-.12),(le,yy,bh),(0,yy,ah)]
                    if face>0:ps.reverse()
                    poly(BOND,ps,[(x/2.05,-z/2.05) for x,y,z in ps])
                top=[(0,-.42,ah),(le,-.42,bh),(le,.42,bh),(0,.42,ah)]
                poly(BOND,top,[(x/1.9,-y/1.9) for x,y,z in top])
                for k in range(n):
                    f=(k+.5)/n;z=ah+(bh-ah)*f
                    block(le*f,0,z-.07,le/n-.02,.91,.15,'road/bond')
                    if (k+j)%3 or j==0:block(le*f,0,z+.066,le/n*.61,.71,.31,'road/bond')
                yy=.395*side;far=2.5*side
                ps=[(0,yy,ah*.45),(le,yy,bh*.45),(le,far,-.08),(0,far,-.08)]
                if side<0:ps.reverse()
                poly(EARTH,ps,[(x/2.6,-y/2.6) for x,y,z in ps])
                for k in range(3):
                    t=(k+.38)/3;z=ah+(bh-ah)*t
                    card('road/ivy',le*t,-side*.449,z-.61,.44,.54,.12)
                barrier(le*.5,0,le,.87)
        # A rooted coppice visually ends the broken rampart, including turned views.
        for k in range(3):
            x,y,_=points[-1];xx=x+side*(.43+k*.84);yy=y+.66*math.sin(k*2)+.47*k
            h=2.3+.58*(k%2);card('nodes/post/fir_broad',xx,yy,level(yy)-.048,h*.73,h,.13)

