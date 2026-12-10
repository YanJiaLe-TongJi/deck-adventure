"""The charred threshing barn and the outer fork. Timber framing is structural."""
import math
import random
from stone import *
import granary
import lowfields as field

def roof_tile(pts,material='shingles'):
    # Project courses perpendicular to the ridge. The pitch and the exposed
    # undercut remain visible even if one views the shed from the other side.
    poly(material,pts,[(x/1.65,-(y+z*.22)/1.55) for x,y,z in pts])

def timbers():
    # Roof ridge runs down the X axis; the lean-to adjoins the east gable.
    for x in (-2.48,-.92,.86,2.50):
        for s in (-1,1):
            beam((x,s*1.52,2.37),(x,0,4.38),.17,.19,'beamwood')
        beam((x,-1.49,2.46),(x,1.49,2.46),.14,.19,'beamwood')
        beam((x,0,2.45),(x,0,4.29),.12,.15)
    beam((-2.78,0,4.36),(2.76,0,4.36),.14,.19,'postwood')
    for s in (-1,1):
        for k in (1,3,5):
            z=4.34-k*.315;y=s*k*.296
            beam((-2.71,y,z),(2.72,y,z),.11,.114,OAK if k==5 else 'soot')
        for cx in range(9):
            for row in range(6):
                if s<0 and (cx,row) in {(2,2),(2,3),(3,2),(3,3),(5,0),(5,1),(6,1),(7,4)}:continue
                x0=-2.81+cx*.625;x1=x0+.625
                a=row/6.;b=(row+1)/6.
                z0=4.45-2.06*a;z1=4.45-2.06*b;y0=s*1.87*a;y1=s*1.87*b
                ps=[(x0,y0,z0),(x1,y0,z0),(x1,y1,z1),(x0,y1,z1)]
                if s<0:ps.reverse()
                roof_tile(ps)
        beam((-2.8,s*1.84,2.41),(2.82,s*1.84,2.41),.12,.19,'soot')
    for i in range(9):
        with frame(-2.56+i*.626,0,4.42):
            for s in (-1,1):
                ps=[(-.30,0,.095),(.30,0,.095),(.30,s*.15,-.035),(-.30,s*.15,-.035)]
                if s<0:ps.reverse()
                roof_tile(ps)
    for xx in [-2.53,2.53]:
        for side in [-1,1]:
            beam((xx,side*1.45,2.52),(xx,0,4.30),.105,.17,'soot')
            beam((xx,side*.77,2.55),(xx,side*.77,3.32),.105,.13)
def shutters(x,y,z,lit=True):
    box(x,y,z,.75,.106,.92,'soot')
    box(x,y-.063,z+.10,.576,.027,.70,'windowpaint' if lit else 'closed')
    for xx in [-.37,.37]:beam((x+xx,y-.124,z),(x+xx,y-.124,z+.96),.084,.080)
    for dz in [0,.88]:beam((x-.41,y-.125,z+dz),(x+.43,y-.125,z+dz),.081,.095)
    beam((x+.075,y-.13,z+.10),(x+.075,y-.13,z+.87),.056,.061)
def floor_slab(x0,y0,x1,y1,base,top,material,period):
    corners=[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]
    for a,b in zip(corners,corners[1:]+corners[:1]):
        vertical(BOND,[(*a,base),(*b,base),(*b,top),(*a,top)])
    flat(material,x0,y0,x1,y1,top,period,True)

def barn():
    x,y=field.BARN;h=field.BARN_HEIGHT
    with frame(x,y,h,math.radians(-16),seed=2902):
        group('101 Threshing barn / Sunken footing, stone cheeks and walk-in granary floor')
        # Retaining foundations have no cap over the stepped approach.
        for a,b in [(-2.65,-.88),(1.06,2.62)]:
            courses(a,b,-1.47,-.085,.50,.40,False)
        floor_slab(-2.55,-1.37,2.55,1.50,-.062,.428,'crateboards',1.73)
        for i in range(3):
            yy=-2.27+i*.30;z=(i+1)*.142
            floor_slab(-.845,yy,1.025,yy+.30,-.056,z,'road/causeway',1.73)
            for k in range(3):block(-.548+k*.623,yy+.048,z-.052,.605,.091,.050)
        group('102 Threshing barn / Half-timber bays, split doors and grain loft')
        for sx in [-2.40,-1.86,-1.32,1.32,1.86,2.4]:
            box(sx,-1.48,.42,.52,.16,2.03,'crateboards')
        for s in [-1,1]:
            box(s*2.49,.04,.43,.18,3.05,2.1,'timber')
            beam((s*2.54,-1.48,.39),(s*2.54,-1.48,2.68),.20,.23)
        box(0,1.48,.43,4.98,.16,2.10,'crateboards')
        for xx in [-2.47,-.89,1.06,2.47]:beam((xx,-1.59,.34),(xx,-1.59,2.68),.15,.18)
        beam((-2.56,-1.61,2.45),(2.6,-1.61,2.45),.17,.20,OAK)
        for s in [-1,1]:
            xx=-.89 if s<0 else 1.06
            with frame(xx,-1.61,.425,s*.34):
                for k in range(3):box(s*(k+.5)*.244,0,0,.233,.12,1.99-k*.044,'door')
                beam((s*.05,-.086,.24),(s*.69,-.086,1.67),.082,.08)
        # Diagonal bracing gives each plank bay a legible hand-built silhouette.
        for xx in [-2.43,1.14]:
            beam((xx,-1.675,.49),(xx+.39,-1.675,.98),.080,.085)
            beam((xx+.80,-1.675,1.98),(xx+1.17,-1.675,2.39),.080,.085)
        for zz in (.51,2.29):beam((-2.48,-1.66,zz),(-.92,-1.66,zz),.071,.08)
        shutters(-1.69,-1.57,1.02);shutters(1.79,-1.57,1.02,False)
        barrier(-1.79,-1.51,1.72,.32);barrier(1.85,-1.51,1.55,.32)
        barrier(-2.51,.07,.24,3.12);barrier(2.51,.07,.24,3.12);barrier(0,1.5,5.18,.25)
        for xx in [-2.06,-1.44,1.79]:
            granary.sack(xx,.77,.43,.74)
        group('103 Burnt roof / Missing tile patches, purlins and exposed rafters')
        timbers()
        group('104 Cart lean-to / Crooked front rail, partial roof and empty loading bay')
        for xx in [2.58,4.03,5.60]:
            for yy,zz in [(-1.63,1.91),(1.22,2.55)]:
                beam((xx+.035,yy,-.04),(xx,yy,zz),.13,.16)
            beam((xx,-1.75,1.92),(xx,1.40,2.59),.13,.17)
        beam((2.51,-1.7,1.91),(5.74,-1.7,1.91),.17,.18)
        beam((4.91,-1.67,1.92),(5.60,-1.67,1.31),.10,.11)
        for row in (0,1,2):
            yy=-1.82+row*1.08;z=1.95+row*.23
            for k in range(6):
                if (row,k) in {(0,0),(0,1),(0,3),(1,2),(1,3),(2,5)}:continue
                xx=2.48+k*.55
                roof_tile([(xx,yy,z),(xx+.548,yy,z),(xx+.548,yy+1.08,z+.234),(xx,yy+1.08,z+.234)],'crateboards')
        for i in range(4):
            xx=4.29+(i%2)*.70;yy=-.77+(i//2)*.69
            box(xx,yy,0,.67,.64,.60,'crateboards')
            beam((xx-.28,yy-.33,.10),(xx+.27,yy-.33,.53),.055,.06)
        barrier(4.63,-.43,1.46,1.46)
        group('105 Hay yard / Handbound ricks, lit store and animal pen')
        for k in range(8):
            granary.bundle(-4.1+(k%3)*.51,-1.08+(k//3)*.49,0,.30,.69+.12*(k%3),k*.31)
        for i in range(3):granary.bundle(-3.89+(i%2)*.54,-.78+(i//2)*.5,.65,.265,.64,i)
        barrier(-3.56,-.52,1.68,1.55)
        lantern(-.99,-1.86,1.39);light(-1.06,-1.96,1.65,.84)
        for a in [-1.62,-.89,0,.89,1.62]:beam((a,1.30,2.12),(a,-.31,2.12),.10,.13)
        beam((-2.36,-.29,2.14),(2.34,-.29,2.14),.14,.16)
        with frame(-5.3,1.64,0,-.12):
            box(0,.67,0,1.95,.15,1.68,'timber')
            for xx in [-.91,.91]:
                for yy in [-.73,.68]:beam((xx,yy,0),(xx,yy,1.64),.14,.17)
                roof_tile([(0,-.97,2.30),(xx*1.24,-.97,1.60),(xx*1.24,.91,1.60),(0,.91,2.30)] if xx>0 else [(0,.91,2.30),(xx*1.24,.91,1.60),(xx*1.24,-.97,1.60),(0,-.97,2.30)])
            for xx in (-.52,.22):granary.sack(xx,.18,0,.75)
            lantern(-.56,-.53,.67);light(-.56,-.62,.95,.42);barrier(0,0,2.03,1.58)

def split_rail(points,period=1.6):
    for j,(a,b) in enumerate(zip(points,points[1:])):
        dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy);n=max(1,round(length/period))
        def p(k):
            t=k/n;x=a[0]+t*dx;y=a[1]+t*dy
            return (x,y,field.elevation(x,y))
        for k in range(n+1):
            if k==0 and j>0:continue
            x,y,z=p(k);beam((x,y,z-.068),(x+.02*math.sin(k+j),y,z+.82+.075*math.cos(2*k)),.14,.145)
        for k in range(n):
            for dz in (.30,.62):
                u=p(k);v=p(k+1)
                beam((u[0],u[1],u[2]+dz),(v[0],v[1],v[2]+dz-.036),.071,.091)
        with frame((b[0]+a[0])/2,(a[1]+b[1])/2,0,math.atan2(dy,dx)):barrier(0,0,length,.13)

def fork():
    group('106 Southern fork / Two occupied standards, collars and brazier plinths')
    for side in [-1,1]:
        x=22.1+side*2.02;y=-61.65+side*.19;h=field.elevation(x,y)
        with frame(x,y,h,seed=310+side):
            block(0,0,-.08,.46,.45,.19)
            beam((0,0,.09),(.018,0,2.93),.126,.13)
            beam((-.5,-.035,2.78),(.52,-.035,2.80),.09,.093)
            card('banner',.016,-.095,1.08,.89,1.68)
            for s in [-1,1]:beam((s*.33,-.05,2.65),(s*.33,-.06,2.80),.04,.041,'iron')
            barrier(0,0,.47,.45)
        bx=x+side*.91;by=y-.75
        with frame(bx,by,field.elevation(bx,by),seed=329+side):
            brazier(0,0,0)
    group('107 Fields guard shelter / Slated gable and sagging linen awning')
    x,y=17.05,-49.7;h=field.elevation(x,y)
    with frame(x,y,h,seed=199):
        box(0,.04,-.12,2.68,2.23,.23,BOND)
        for xx in (-1.13,1.13):
            for yy in (-.87,.93):beam((xx,yy,.06),(xx,yy,2.18),.15,.16)
            beam((xx,-.96,2.12),(xx,0,2.94),.107,.134)
            beam((xx,0,2.94),(xx,1.02,2.12),.107,.134)
        beam((-1.29,-.94,2.13),(1.41,-.94,2.13),.15,.18)
        for s in [-1,1]:
            ps=[(-1.48,0,3.01),(1.55,0,3.01),(1.55,s*1.26,2.08),(-1.48,s*1.26,2.08)]
            roof_tile(ps if s>0 else ps[::-1],'blueslate')
        for xx in (1.17,2.8):
            beam((xx,-1.21,.04),(xx,-1.21,1.92),.118,.13)
        for k in range(3):
            xx=1.21+k*.59;z=2.11-.115*k;end=z-.115
            ps=[(xx,-1.29,z),(xx+.59,-1.29,end),(xx+.59,.93,end+.12),(xx,.93,z+.12)]
            poly('ivory',ps,[(x/1.70,-y/1.70) for x,y,z in ps])
        box(-.57,.79,.12,1.20,.09,1.73,'crateboards')
        for xx in (.66,1.62):granary.sack(xx,.27,.12,.65)
        lantern(-.86,-.47,.68);light(-.86,-.65,.93,.79)
        barrier(0,.1,2.49,2.07);barrier(2.8,-1.21,.15,.16)
    group('108 Chevaux de frise / Split timber checkpoint offset from passing lane')
    for k in range(3):
        x=15.00+k*.94;y=-52.69-.14*k;h=field.elevation(x,y)
        for s in [-1,1]:
            beam((x+s*.33,y-.29,h+.025),(x-s*.30,y+.26,h+.91),.14,.13)
        beam((x-.47,y,h+.46),(x+.51,y-.12,h+.46),.12,.14)
    split_rail([(23.80,-53.8),(24.13,-50.47),(23.8,-47.10),(22.85,-44.68)])
    split_rail([(25.25,-53.56),(28.68,-52.78),(32.55,-51.11)])
    split_rail([(14.75,-59.6),(18.05,-60.85)])
    split_rail([(26.53,-60.74),(29.9,-59.50),(33.47,-57.84)])

