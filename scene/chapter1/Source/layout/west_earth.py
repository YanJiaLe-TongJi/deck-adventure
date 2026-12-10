"""Shared terrain top and sole footprint for the two west-bank road loops."""
from stone import *
from surface import clip
import west_survey as s
import ferry_survey as f
from field_edges import walk_strip
def paving(owner,y,n,trim):
    left=-66;step=1.6
    e0=f.westlip(y);e1=f.westlip(n)
    group('132 Western bank / Surveyed roadbed and inhabited river terrace')
    cuts=[left+i*step for i in range(math.ceil((max(e0,e1)-left)/step)+1)]
    if -35.0<y<-29.45:
        cx,foot,width,run,base,rise,count=s.STAIR
        cuts=sorted(set(cuts+[cx-width/2,cx+width/2,cx-1.25,cx+1.25]))
    if y>=-24.20:
        from west_crest import XS
        cuts=sorted(set(cuts+[XS[0]-8.]+[x for x in XS if left<x<cuts[-1]]))
    for x,r in zip(cuts,cuts[1:]):
        pts=[(x,n),(r,n),(r,y),(x,y)]
        pts=clip(pts,lambda p:e1+(e0-e1)*(p[1]-n)/(y-n)-p[0])
        if len(pts)<3:continue
        for k in range(1,len(pts)-1):
            tri=[(*p,s.ground(*p)) for p in (pts[0],pts[k],pts[k+1])]
            if s.owner(sum(p[0] for p in tri)/3,(y+n)/2)!=owner:continue
            pieces=trim(tri,True) if -47<y<-35 and r>-25 else [tri]
            cx,foot,width,run,base,rise,count=s.STAIR
            if x>=cx-width/2-.000001 and r<=cx+width/2+.000001 and foot-.000001<=n and y<=foot+run*count+.000001:continue
            for ps in pieces:
                for j in range(1,len(ps)-1):
                    face=(ps[0],ps[j],ps[j+1])
                    poly('town/ferry_quay',face,[s.tex(*v[:2]) for v in face])
def approaches(owner):
    for edge,road in s.ROADS.items():
        if owner not in edge:continue
        split=s.SPLITS[edge];part=road[:split+1] if owner==edge[0] else road[split:]
        # Share a little footprint around angled ownership cuts without moving the cap.
        walk_strip(part,s.ground)
        centre=road[split];cx,cy,r=centre
        for i in range(16):
            ring=[(cx+math.cos(j*math.tau/16)*r,cy+math.sin(j*math.tau/16)*r) for j in (i,i+1)]
            walk.append([(cx,cy,s.ground(cx,cy))]+[(*p,s.ground(*p)) for p in ring])
    centre={'dock':f.DOCK_HUB,'mill':s.MILL_HUB,'watergate':s.GATE_HUB}[owner]
    cx,cy=centre
    for i in range(20):
        pts=[(cx+1.39*math.cos(j*math.tau/20),cy+1.39*math.sin(j*math.tau/20)) for j in (i,i+1)]
        walk.append([(*centre,s.ground(*centre))]+[(*p,s.ground(*p)) for p in pts])
    if owner=='mill':
        # Connect the public yard with the mill threshold and miller's packing shed.
        for r in [[(*s.MILL_HUB,1.48),(-43.45,-33.67,1.35),(-43.55,-32.19,.85)],
                  [(-38.35,-34.60,1.33),(-35.42,-33.46,1.27)]]:
            walk_strip(r,s.ground)
    if owner=='watergate':
        walk_strip([(*s.GATE_HUB,1.42),(-21.35,-30.28,1.28),(-24.05,-30.47,1.13)],s.ground)


def outer_return():
    import json
    from pathlib import Path
    stations=json.loads((Path(__file__).parent/'west-return.json').read_text())
    group('144 Western hillside / Outcrop return with soil, rock and stepped snow cover')
    def row(point):
        edge,y,crest=point;w=s.ease((y+20)/5.2)
        # All rows contain the same break at eight metres from the rock face.
        xs=[edge+(max(-66.,edge-8)-edge)*t for t in (0,.10,.33,.62,1)]
        xs.extend([min(xs[-1]-.001,-66.),-67.7])
        result=[]
        for x in xs[:-1]:
            d=edge-x
            at_cut=s.ground(x,-20)+crest-s.ground(edge,-20)
            weathered=crest-.18*d-.025*d*d+.16*math.sin(.3*y+.68*d)*min(1,d)
            result.append((x,y,at_cut+(weathered-at_cut)*w))
        return result+[(xs[-1],y,-6.205)]
    for a,b in zip(stations,stations[1:]):
        first,last=row(a),row(b)
        for j in range(len(first)-1):
            ps=[first[j+1],first[j],last[j],last[j+1]]
            mat='road/frost_verge' if j<5 else 'road/gneiss'
            for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):
                poly(mat,tri,[(x/3.60,-y/3.60) if j<5 else (y/2.72,-z/2.72) for x,y,z in tri])
    north=row(stations[-1])
    for p,q in zip(north,north[1:]):
        ps=[q,p,(p[0],p[1]+1.2,-6.205),(q[0],q[1]+1.2,-6.205)]
        poly('road/gneiss',ps,[(x/2.7,-z/2.7) for x,y,z in ps])
    for y in range(-70,-20):
        ps=[(-66,y,s.ground(-66,y)),(-66,y+1,s.ground(-66,y+1)),
            (-67.7,y+1,-6.205),(-67.7,y,-6.205)]
        poly('road/gneiss',ps,[(yy/2.72,-z/2.72) for x,yy,z in ps])
