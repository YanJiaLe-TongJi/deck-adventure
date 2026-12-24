"""Three open masonry barrels and cutwaters above the same river that drives the mill."""
from stone import *
from joins import arch_section
LEFT,RIGHT,Y,WIDTH,DECK=-.60,18.60,32.98,4.24,4.66
def cutwater(x):
    # Pointed upstream nose and rounded downstream heel divert the visible current.
    shape=[(-.56,-2.43),(-.36,-2.85),(0,-3.06),(.39,-2.85),(.56,-2.43),(.56,2.30),(0,3.38),(-.56,2.30)]
    for j,(lo,hi) in enumerate([(-5.50,-1.10),(-1.10,-.49),(-.49,.12),(.12,.49)]):
        for i,p in enumerate(shape):
            t=shape[(i+1)%len(shape)];vertical(BOND if j==0 else ASH,[(x+p[0],Y+p[1],lo),(x+t[0],Y+t[1],lo),(x+t[0],Y+t[1],hi),(x+p[0],Y+p[1],hi)])
    poly(ASH,[(x+dx,Y+dy,.49) for dx,dy in shape],[(dx*.41,dy*.41) for dx,dy in shape])
def bridge():
    group('190 High viaduct / Three open vaulted spans, bonded sidewalls and upstream cutwaters')
    rx,rz,th,spring=2.77,3.05,.34,.41
    for pier_x in [LEFT,5.8,12.2,RIGHT]:cutwater(pier_x)
    for j in range(3):
        x=LEFT+(j+.5)*6.4
        arch_section(x,Y,spring,rx,rz,th,WIDTH-.06,ASH,23)
        for side in (-1,1):
            yy=Y+side*(WIDTH/2-.10)
            for k in range(26):
                t0=k*math.pi/26;t1=(k+1)*math.pi/26
                a=(x+(rx+th)*math.cos(t0),yy,spring+(rz+th)*math.sin(t0))
                b=(x+(rx+th)*math.cos(t1),yy,spring+(rz+th)*math.sin(t1))
                ps=[a,b,(b[0],yy,DECK-.20),(a[0],yy,DECK-.20)]
                poly(BOND,ps if side>0 else ps[::-1],[(v[0]/1.91,-v[2]/1.91) for v in (ps if side>0 else ps[::-1])])
            for xx in [x-3.15,x+3.15]:box(xx,yy,-1.66,.10,.16,DECK-.18+1.66,BOND)
        for edge in (-1,1):
            xx=x+edge*(rx+th+(3.2-rx-th)*.5)
            box(xx,Y,-3.75,3.2-rx-th,WIDTH-.20,DECK-.18+3.75,BOND)
    group('191 High viaduct / Continuous crown, lamp posts, pennant sockets and repaired outer parapet')
    for i in range(24):
        x0=LEFT+i*.8;x1=x0+.8
        ps=[(x0,Y-WIDTH/2,DECK),(x1,Y-WIDTH/2,DECK),(x1,Y+WIDTH/2,DECK),(x0,Y+WIDTH/2,DECK)]
        poly(PAVE,ps,[(x/2.50,-y/2.50) for x,y,z in ps],True)
        underside=[(x,y,z-.42) for x,y,z in reversed(ps)]
        poly(BOND,underside,[(x/2.18,-y/2.18) for x,y,z in underside])
        if i in (0,23):
            end=x0 if i==0 else x1
            face=[(end,Y-WIDTH/2,DECK-.42),(end,Y+WIDTH/2,DECK-.42),
                  (end,Y+WIDTH/2,DECK),(end,Y-WIDTH/2,DECK)]
            vertical(BOND,face[::-1] if i==0 else face)
        for side in (-1,1):
            y=Y+side*(WIDTH/2-.065)
            edge=Y+side*WIDTH/2
            face=[(x0,edge,DECK-.42),(x1,edge,DECK-.42),(x1,edge,DECK),(x0,edge,DECK)]
            vertical(BOND,face if side<0 else face[::-1])
            if side==1 and i<4:continue
            if i in (0,7,15,23):pier((x0+x1)/2,y,DECK-.14,.62,.75)
            else:
                block((x0+x1)/2,y,DECK-.08,.79,.31,.46,BOND)
                block((x0+x1)/2,y,DECK+.36,.79,.42,.13)
            barrier((x0+x1)/2,y,.8,.29)
            if side<0 and i in (7,15):
                with frame((x0+x1)/2,y-.21,DECK):
                    beam((-.55,-.10,.33),(.55,-.10,.33),.10,.10)
                    card('nodes/post/standard',0,-.12,-1.53,1.01,1.86)
            if (side,i) in ((-1,0),(1,23)):
                lantern((x0+x1)/2,y,DECK+.67);light((x0+x1)/2,y,DECK+1.01,.66)

