"""A two-drop snowmelt cascade, cut between stepped bedrock shelves."""
from stone import *
from rural_detail import boulder
# Upstream to downstream, centre X, station Y, water elevation, half width.
PROFILE=[(17.34,63.0,9.92,1.48),(16.70,60.35,9.66,1.61),(16.24,58.48,9.56,1.67),(16.18,58.23,9.32,1.63),(15.98,57.99,7.38,1.59),(15.68,57.60,5.34,1.73),(15.50,57.10,5.03,1.86),(14.94,55.36,4.92,2.00),(14.56,54.26,4.85,2.04),(14.48,54.02,4.63,2.08),(14.29,53.71,2.11,2.04),(14.05,53.30,-.30,2.12),(13.89,52.87,-.92,2.18),(13.71,52.06,-1.15,2.41),(13.44,50.81,-1.28,2.62),(13.19,48.15,-1.52,2.55)]
def water():
    from north_ground import water_level
    group('200 Snowmelt falls / Two water curtains, carved plunge pools and foaming tongue')
    rows=[]
    for i,(x,y,z,w) in enumerate(PROFILE):
        if i>=13:
            blend=(i-12)/(len(PROFILE)-1-12);z=z*(1-blend)+(water_level(x,y)+.015*(1-blend))*blend
        bend=.31+.30*math.sin(i*.35)**2
        if i>12:bend*=max(0.,(15-i)/3)
        rows.append([(x+t*w,y+bend*(math.sin(t*3.3+i*.074)+.36*t*t),z+.06*math.cos(3.7*t+i*.39)*(1 if i<14 else 0)) for t in [j/5-1 for j in range(11)]])
    arc=0
    for i,(near,far) in enumerate(zip(rows,rows[1:])):
        length=math.dist(near[5],far[5]);fall=i in (3,4,9,10,11)
        for j in range(10):
            ps=[near[j],far[j],far[j+1],near[j+1]]
            mat='town/cascade' if fall else 'town/rapids' if i in (5,6,11,12,13) else 'town/current'
            # All UV rows advance downstream over both curtains.
            poly(mat,ps,[(j/6,arc/2.42),(j/6,(arc+length)/2.42),((j+1)/6,(arc+length)/2.42),((j+1)/6,arc/2.42)])
        arc+=length
    from north_uplands import gorge
    gorge(rows)
def overlook():
    from north_ground import land_z
    group('202 Snow road overlook / Low split-log guardrail, widened turnout and survey staff')
    # Rim opens to the south-east so the player can see the splash pool below.
    for i,(x,y) in enumerate([(5.63,49.24),(5.99,50.43),(6.02,51.65),(5.74,52.78)]):
        z=land_z(x,y);beam((x,y,z-.14),(x,y,z+.78),.145,.16)
        if i:
            beam((last[0],last[1],last[2]+.61),(x,y,z+.61),.12,.105)
        last=(x,y,z)
    with frame(2.08,50.96,land_z(2.08,50.96)):
        pier(0,0,-.13,.41,.53);beam((0,0,.37),(.03,0,1.58),.12,.10)
        beam((-.32,.03,1.38),(.36,.03,1.38),.13,.11);lantern(-.30,0,.92);light(-.30,-.10,1.14,.52)

