"""Chapter 1 survey. Coordinates mark ground contacts in the approved 1448 × 1086 overview."""
import math
from functools import lru_cache

import numpy as np
from scipy.interpolate import PchipInterpolator
from shapely.geometry import Polygon, LineString, Point
from shapely.ops import substring, unary_union

SCALE = 11.6
ANGLE = math.radians(28)
CX, CY = 724, 543
DEGREES = math.pi / 180
_V = [-100,120,160,198,225,247,275,307,340,365,391,419,450,477,502,552,590,630,700,746,880,1100]
MARKET_Z=5.30
PLAZA_Z=9.14
# Project the front district onto a level market plain. The vertical extent in
# the concept now becomes horizontal walking distance from gate to stair.
_H = [11.15,10.1,9.47,9.20,9.16,9.14,7.97,6.27,5.30,5.30,5.30,5.30,
      5.30,5.30,5.30,5.26,3.72,2.63,1.67,1.41,1.05,.73]
_grade = PchipInterpolator(_V, _H)
_samples=np.arange(-130,1150,.5)
_heights=_grade(_samples)
_depths=((CY-_samples)/SCALE-_heights*math.cos(ANGLE))/math.sin(ANGLE)


def xy(u,v):
    """Unproject a drawing anchor once. All meshes and rigid transforms are in meters."""
    z=float(np.interp(v,_samples,_heights))
    return ((u-CX)/SCALE,((CY-v)/SCALE-z*math.cos(ANGLE))/math.sin(ANGLE))


def uv(x,y):
    return (CX+x*SCALE, float(np.interp(y,_depths[::-1],_samples[::-1])))


def polygon(pts):
    return Polygon([xy(*p) for p in pts])


def line(pts):
    return LineString([xy(*p) for p in pts])


def curve(pts):
    """Shape-preserving Hermite interpolation keeps road termini inside their real arches."""
    p=np.asarray([xy(*q) for q in pts])
    if len(p)==2:return LineString(p)
    dist=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
    t=np.unique(np.r_[dist,np.linspace(0,dist[-1],max(3,round(dist[-1]/.65)))])
    return LineString(PchipInterpolator(dist,p,axis=0)(t))


def smooth(x):
    t=max(0,min(1,x));return t*t*(3-2*t)


EDGE=polygon([(31,836),(12,779),(13,708),(9,615),(20,551),(74,496),(148,465),
    (176,405),(170,373),(206,327),(285,286),(364,248),(411,215),(523,183),
    (618,148),(704,118),(818,104),(899,99),(987,97),(1060,103),(1145,92),
    (1212,85),(1265,85),(1294,116),(1363,168),(1418,231),(1438,305),(1434,372),
    (1443,447),(1436,531),(1444,591),(1421,667),(1405,716),(1359,758),
    (1326,797),(1250,833),(1178,872),(1083,896),(986,925),(915,948),
    (827,977),(752,1000),(644,1039),(548,1037),(450,1006),(349,985),
    (248,955),(153,929),(82,893)])

TOWN=polygon([(297,519),(354,484),(417,445),(441,385),(479,337),(521,292),
    (582,251),(653,202),(732,166),(820,143),(925,138),(1048,139),(1154,149),
    (1252,176),(1301,216),(1330,270),(1338,332),(1386,402),(1396,458),
    (1319,445),(1253,415),(1199,399),(1113,448),(1045,488),(999,544),
    (906,568),(826,583),(742,583),(644,562),(535,531),(476,492),(389,508)])
PLAZA=polygon([(820,192),(858,168),(917,152),(981,149),(1088,150),(1150,156),
               (1200,175),(1220,203),(1200,235),(1160,254),(1077,269),(990,269),
               (923,260),(857,241),(825,219)])
YARD=polygon([(439,772),(460,739),(525,704),(615,685),(670,680),(704,701),
              (728,732),(775,767),(781,794),(742,810),(675,817),(586,811),(494,791)])
FIELD=polygon([(218,834),(251,802),(332,780),(394,767),(454,787),(513,808),
               (526,843),(500,874),(444,887),(338,877),(268,869),(222,853)])

# Water boundaries, unlike routes, have width on both sides of the surveyed centreline.
RIVER=curve([(449,263),(425,303),(372,351),(324,400),(279,441),(263,478),
             (324,527),(376,567),(427,600),(534,625),(622,639),(744,649),
             (836,679),(922,702),(1019,728)])
FORK=curve([(376,567),(368,609),(337,652),(286,694),(217,710),(147,760),
            (86,792),(5,828),(-24,843)])
def river_width(distance):return 1.12+1.43*smooth(distance/29)


def headwaters():
    stations=np.linspace(0,32,55);parts=[]
    for i,station in enumerate(stations):
        p=RIVER.interpolate(station);r=river_width(station);parts.append(p.buffer(r,quad_segs=8))
        if i==0:continue
        a=RIVER.interpolate(stations[i-1]);dx,dy=p.x-a.x,p.y-a.y;n=math.hypot(dx,dy)
        nx,ny=-dy/n,dx/n;s=river_width(stations[i-1])
        parts.append(Polygon([(a.x-nx*s,a.y-ny*s),(p.x-nx*r,p.y-ny*r),
                              (p.x+nx*r,p.y+ny*r),(a.x+nx*s,a.y+ny*s)]))
    return unary_union(parts)


WATER=unary_union([headwaters(),substring(RIVER,32,RIVER.length).buffer(2.55,quad_segs=5),FORK.buffer(2.05,quad_segs=5)])
MARKET_DISTRICT=polygon([(615,536),(605,469),(616,417),(661,392),(700,357),(763,331),
    (832,307),(880,300),(907,320),(921,328),(960,325),(1005,315),(1084,317),(1148,347),
    (1177,389),(1150,436),(1082,481),(1032,530),(985,559),(891,574),(804,568),(730,557)])
MARKET_COURT=polygon([(787,549),(772,504),(771,473),(792,431),(817,392),(851,360),
    (882,333),(908,326),(931,334),(955,353),(967,383),(970,410),(986,437),
    (991,457),(969,471),(934,466),(900,472),(878,496),(855,520),(848,550)])

NODES={
 'entrance':(670,951),'village_fork':(675,914),'west_field':(222,879),
 'lower_bridge':(168,793),'dock':(116,725),'warehouse_yard':(177,669),
 'west_steps':(245,558),'wood_bridge':(359,508),'river_street':(449,454),
 'grain_hall':(535,399),'west_climb':(610,313),'upper_lane':(736,254),
 'west_square':(850,212),'mill_fork':(769,818),'mill_yard':(696,744),
 'bridge_foot':(685,687),'bridge_head':(784,604),'main_gate':(814,548),
 'weigh_house':(826,488),'cloth_market':(873,413),'upper_market':(907,339),
 'grand_stair':(939,279),'south_square':(949,247),'east_fork':(1036,801),
 'ditch':(1041,692),'orchard_lane':(929,634),'small_arch':(981,552),
 'smith_court':(991,478),'guild_lane':(1044,407),'chapel_turn':(1103,757),
 'chapel_garden':(1175,669),'apple_track':(1299,547),'upper_orchard_steps':(1244,477),
 'tower_gate':(1280,419),'orchard_inner':(1241,363),'barracks_lane':(1244,343),'east_square':(1174,234),
 'west_wicket':(612,416),'square':(1021,222),'pass_gate':(1152,160),'snow_trail':(1192,141),
 'valley_road':(593,1060),'mountain_road':(1253,82)}

# Each entry preserves curved approaches but fixes the entry axis at a gate or a bridge.
LINKS=[]
def edge(a,b,width,*controls):
    path=curve([NODES[a],*controls,NODES[b]])
    LINKS.append((a,b,width,path))


def bending_street(a,b,width,handle_out,handle_in):
    # Broad circular-looking turns keep the inner tread deep enough to walk on.
    start=np.array(xy(*NODES[a]));finish=np.array(xy(*NODES[b]))
    first=start+handle_out;last=finish+handle_in
    t=np.linspace(0,1,181)[:,None]
    pts=(1-t)**3*start+3*(1-t)**2*t*first+3*(1-t)*t**2*last+t**3*finish
    LINKS.append((a,b,width,LineString(pts)))
edge('valley_road','entrance',4.55,(626,1012),(660,979))
edge('entrance','village_fork',4.55,(676,930))
edge('village_fork','west_field',2.85,(596,915),(495,913),(371,916),(271,900))
edge('west_field','lower_bridge',2.65,(173,850),(162,821))
edge('lower_bridge','dock',2.55)
edge('dock','warehouse_yard',2.9,(118,704),(137,687))
edge('warehouse_yard','west_steps',3.1,(199,631),(207,590))
edge('west_steps','wood_bridge',2.85)
edge('wood_bridge','river_street',3.6,(387,479))
edge('river_street','grain_hall',3.5,(489,438),(519,421))
edge('grain_hall','west_climb',3.2,(550,374),(573,343))
edge('west_climb','upper_lane',3.25,(652,289),(701,276))
edge('upper_lane','west_square',3.3,(769,243),(800,222))
edge('west_square','square',3.5,(859,225),(884,235),(906,235),(927,231),(945,217),(973,210))
edge('village_fork','mill_fork',4.05,(708,867),(754,844))
edge('mill_fork','mill_yard',4.15,(776,799),(750,775))
edge('mill_yard','bridge_foot',4.1,(677,718))
edge('bridge_foot','bridge_head',4.75)
edge('bridge_head','main_gate',4.0,(803,570))
edge('main_gate','weigh_house',4.6)
edge('weigh_house','cloth_market',4.35,(844,457))
edge('cloth_market','upper_market',4.2,(878,396),(890,374),(901,352))
edge('upper_market','grand_stair',4.4,(915,333),(922,326),(927,312),(933,297))
edge('grand_stair','south_square',4.5)
edge('south_square','square',4.5)
edge('village_fork','east_fork',3.75,(775,884),(878,845),(971,823))
edge('east_fork','ditch',2.85,(1092,777),(1098,746),(1083,719))
edge('ditch','orchard_lane',2.8,(984,679),(936,659))
edge('orchard_lane','small_arch',2.72,(933,610),(962,580))
edge('small_arch','smith_court',3.20,(986,523))
edge('smith_court','guild_lane',3.1,(1025,443))
edge('guild_lane','upper_market',3.25,(1005,392),(957,381),(922,362),(908,349))
edge('east_fork','chapel_turn',3.2,(1080,789))
edge('chapel_turn','chapel_garden',3.1,(1114,712),(1143,686))
edge('chapel_garden','apple_track',3.1,(1249,629),(1290,589))
edge('apple_track','upper_orchard_steps',3.0,(1283,519),(1251,493),(1239,482))
edge('upper_orchard_steps','tower_gate',2.80)
edge('tower_gate','orchard_inner',2.85,(1288,403),(1284,393),(1257,387),(1238,378),(1239,370))
edge('orchard_inner','barracks_lane',2.70,(1243,352))
bending_street('barracks_lane','east_square',3.2,(4,3),(8,-.5))
edge('east_square','square',4.3,(1103,232))
edge('grain_hall','west_wicket',2.65,(562,413))
edge('west_wicket','weigh_house',2.85,(665,442),(738,466),(785,481))
edge('cloth_market','smith_court',2.9,(935,445))
edge('guild_lane','barracks_lane',2.8,(1094,383),(1135,351),(1174,329),(1207,325))
edge('square','pass_gate',4.0,(1083,203),(1118,182))
edge('pass_gate','snow_trail',3.4,(1172,147))
edge('snow_trail','mountain_road',2.9,(1222,120),(1217,104),(1233,93))
ROADS=unary_union([p.buffer(w/2,quad_segs=5) for _,_,w,p in LINKS]+[YARD])
ROUTES={
'Quays':['entrance','village_fork','west_field','lower_bridge','dock','warehouse_yard','west_steps','wood_bridge','river_street','grain_hall','west_climb','upper_lane','west_square','square'],
'Stone bridge':['entrance','village_fork','mill_fork','mill_yard','bridge_foot','bridge_head','main_gate','weigh_house','cloth_market','upper_market','grand_stair','south_square','square'],
'Orchard arch':['entrance','village_fork','east_fork','ditch','orchard_lane','small_arch','smith_court','guild_lane','upper_market','grand_stair','south_square','square'],
'Orchard gatehouse':['entrance','village_fork','east_fork','chapel_turn','chapel_garden','apple_track','upper_orchard_steps','tower_gate','orchard_inner','barracks_lane','east_square','square']}

THRESHOLDS=unary_union([Point(xy(*NODES[node])).buffer(radius) for node,radius in
                         [('main_gate',4.9),('small_arch',3.8),('tower_gate',3.65),('orchard_inner',2.65),('west_wicket',2.65)]])

class Stair:
    def __init__(self,name,points,width,low,high,n1,n2=0,setback=0):
        self.name=name;self.path=points if isinstance(points,LineString) else curve(points)
        self.street_flight=False
        if setback:self.path=substring(self.path,0,self.path.length-setback)
        self.width=width;self.low=low;self.high=high
        self.n1=n1;self.n2=n2;self.length=self.path.length
        land=min(1.26/self.length,.23) if n2 else 0
        self.start_landing=(1-land)*n1/(n1+n2);self.end_landing=self.start_landing+land
        self.mid=low+(high-low)*n1/(n1+n2)
        self.bound=self.path.buffer(width/2+1.42).bounds

    def grade(self,t):
        if t<=self.start_landing:return self.low+(self.mid-self.low)*t/self.start_landing
        if t<=self.end_landing or not self.n2:return self.mid
        return self.mid+(self.high-self.mid)*(t-self.end_landing)/(1-self.end_landing)

    def treads(self):
        for j in range(self.n1):
            a=j/self.n1*self.start_landing;b=(j+1)/self.n1*self.start_landing
            yield a,b,self.grade(b),False
        if self.n2:
            yield self.start_landing,self.end_landing,self.mid,True
            for j in range(self.n2):
                a=self.end_landing+(1-self.end_landing)*j/self.n2
                b=self.end_landing+(1-self.end_landing)*(j+1)/self.n2
                yield a,b,self.grade(b),False


STAIRS=[Stair('Great market stair',[(922,326),(927,312),(933,297),NODES['grand_stair'],(945,258),NODES['south_square']],
              5.65,MARKET_Z,PLAZA_Z,11,10),
        Stair('East orchard stair',[NODES['upper_orchard_steps'],NODES['tower_gate']],3.02,4.94,6.22,8,setback=1.23),
        Stair('Quayside stone stair',[(519,421),NODES['grain_hall'],(550,374)],3.0,6.04,8.56,7,7),
        Stair('Upper west approach',[(769,243),(800,222)],3.05,8.59,9.10,3)]
EDGE_LINES={(a,b):p for a,b,w,p in LINKS}
STREET_LEVELS={'wood_bridge':4.54,'river_street':5.48,'grain_hall':7.30,'west_climb':8.58,'upper_lane':8.62,
    'west_square':PLAZA_Z,'bridge_head':3.04,'main_gate':MARKET_Z,'weigh_house':MARKET_Z,'cloth_market':MARKET_Z,
    'upper_market':MARKET_Z,'grand_stair':STAIRS[0].grade(STAIRS[0].path.project(Point(xy(*NODES['grand_stair'])),normalized=True)),
    'south_square':PLAZA_Z,'small_arch':MARKET_Z,'smith_court':MARKET_Z,'guild_lane':MARKET_Z,'upper_orchard_steps':4.94,
    'tower_gate':6.22,'orchard_inner':6.25,'barracks_lane':6.33,'east_square':PLAZA_Z,
    'west_wicket':MARKET_Z,'square':PLAZA_Z,'pass_gate':PLAZA_Z,'snow_trail':9.87}
URBAN_LINKS=[(a,b,w,p) for a,b,w,p in LINKS if a in STREET_LEVELS and b in STREET_LEVELS]

# Keep level space under each gate and at the forks. Each flight uses the very same
# curve as its road, including the curved landing below the eastern square.
path=EDGE_LINES['barracks_lane','east_square']
east_ascent=Stair('East ward ascent',substring(path,path.length*.32,path.length-1.34),3.02,6.42,PLAZA_Z,8,8)
east_ascent.street_flight=True;STAIRS.append(east_ascent)
branch=EDGE_LINES['grain_hall','west_wicket']
wicket_stair=Stair('Market wicket to hillside landing',substring(branch,branch.length-1.83,2.43),2.48,MARKET_Z+.04,7.30,11)
wicket_stair.street_flight=True;STAIRS.append(wicket_stair)
STAIR_AREA=unary_union([s.path.buffer(s.width/2+(.18 if s.street_flight else .64),cap_style='flat') for s in STAIRS])
STAIR_TRENCH=unary_union([s.path.buffer(s.width/2+.18,cap_style='flat') for s in STAIRS])

DOOR_LANDINGS=[]
for _node,_approach,_angle,_w,_d,_z in [
        ('main_gate','bridge_head',None,2.71,1.32,MARKET_Z),('small_arch','orchard_lane',None,1.94,.86,MARKET_Z),
        ('tower_gate','upper_orchard_steps',None,2.06,1.21,6.22),('orchard_inner','tower_gate',-8,1.69,1.02,6.25),
        ('west_wicket','grain_hall',None,1.95,.82,MARKET_Z),('pass_gate','square',-12,2.74,1.31,PLAZA_Z)]:
    _x,_y=xy(*NODES[_node]);_ax,_ay=xy(*NODES[_approach])
    _rot=math.atan2(_ax-_x,_y-_ay) if _angle is None else math.radians(_angle)
    DOOR_LANDINGS.append((_x,_y,math.cos(_rot),math.sin(_rot),_w,_d,_z))


def stair_ground(x,y,z):
    closest=10.;bed=None
    for s in STAIRS:
        a,b,c,d=s.bound
        if a<=x<=c and b<=y<=d:
            p=Point(x,y);dist=s.path.distance(p)
            influence=1-smooth((dist-s.width*.5)/.73)
            if influence:
                t=s.path.project(p,normalized=True)
                if t<.00001 or t>.99999:
                    endpoint=s.path.interpolate(t,normalized=True)
                    inward=s.path.interpolate(.02 if t<.5 else .98,normalized=True)
                    dx,dy=endpoint.x-inward.x,endpoint.y-inward.y;le=math.hypot(dx,dy)
                    beyond=((x-endpoint.x)*dx+(y-endpoint.y)*dy)/le
                    influence*=1-smooth(max(0,beyond)/.83)
                score=dist+.85*(1-influence)
                if score<closest and influence>0:
                    closest=score
                    # Recess the excavated earth under the structural stair core.
                    mid=min(1,t*s.length/.37,(1-t)*s.length/.37)
                    recess=mid*(1-smooth((dist-s.width*.5+.57)/.53))
                    bed=z+(s.grade(t)+.081-.46*recess-z)*influence
    if bed is not None:z=bed
    for xx,yy,level in FORK_FLOORS:
        d=math.hypot(x-xx,y-yy)
        if d<1.05:z=level+(z-level)*smooth((d-.60)/.45)
    for xx,yy,c,s,w,d,level in DOOR_LANDINGS:
        dx=x-xx;dy=y-yy
        if abs(dx)>5 or abs(dy)>5:continue
        across=abs(c*dx+s*dy)-w;along=abs(-s*dx+c*dy)-d
        dist=math.hypot(max(0,across),max(0,along))
        if dist<1.05:z=level+(z-level)*smooth(dist/1.05)
    return z


FORK_FLOORS=[(*xy(*NODES['barracks_lane']),STREET_LEVELS['barracks_lane']+.038)]

@lru_cache(150000)
def dry(x,y):
    u,v=uv(x,y)
    z=float(np.interp(v,_samples,_heights))
    wave=.29*math.sin(x*.3+y*.13)+.16*math.cos(y*.46-x*.19)
    z+=wave*(.15 if TOWN.covers(Point(x,y)) else .82)
    z+=1.05*math.exp(-((u-1112)/150)**2-((v-561)/98)**2)
    p=Point(x,y)
    d=MARKET_DISTRICT.distance(p)
    if d<2.25:z=MARKET_Z+(z-MARKET_Z)*smooth(d/2.25)
    dist=PLAZA.distance(p)
    if dist<5.2:
        if v>231:
            foot=min(z,MARKET_Z+.55);apron=foot+(z-foot)*smooth((dist-1.5)/3.7)
            z=PLAZA_Z+(apron-PLAZA_Z)*smooth(dist/.83)
        else:z=PLAZA_Z+(z-PLAZA_Z)*smooth(dist/2.20)
    return stair_ground(x,y,z)


# Pools are keyed to the surveyed hillside. Short drops between pools feed the harbour.
_stream_profile=PchipInterpolator([-130,224,263,285,294,319,329,349,361,386,408,433,444,472,491,508,524,542,561,585,616,1150],
                                  [9.34,8.86,8.32,7.85,7.14,6.96,6.00,5.42,4.83,4.72,4.60,4.45,4.08,3.95,3.64,3.42,2.89,1.68,-.05,-1.14,-1.38,-1.38])
_stream_levels=_stream_profile(_samples)


@lru_cache(maxsize=180000)
def water_height(x,y):
    _,v=uv(x,y)
    if v<559:
        q=RIVER.interpolate(RIVER.project(Point(x,y)));_,v=uv(q.x,q.y)
    return float(np.interp(v,_samples,_stream_levels))


@lru_cache(300000)
def ground(x,y):
    p=Point(x,y); z=dry(x,y)
    d=WATER.distance(p);h=water_height(x,y)
    if d<.00001:return h-1.51*smooth(WATER.boundary.distance(p)/1.65)
    return h+(z-h)*smooth(d/1.67)


def contact(u,v):
    x,y=xy(u,v);return (x,y,ground(x,y))


_paved=[MARKET_COURT]+[p.buffer(w/2,quad_segs=8) for a,b,w,p in URBAN_LINKS]
for a,b in [('orchard_lane','small_arch'),('apple_track','upper_orchard_steps')]:
    p=EDGE_LINES[a,b];_paved.append(substring(p,p.length-2.15,p.length).buffer(1.43,cap_style='flat'))
PUBLIC_PAVING=unary_union(_paved).buffer(.52,quad_segs=5).buffer(-.52,quad_segs=5).intersection(EDGE)

ROAD_BEDS=[]
for _a,_b,_w,_line in URBAN_LINKS:
    length=_line.length;start=STREET_LEVELS[_a];end=STREET_LEVELS[_b];knots={0.:start,length:end}
    for stair in STAIRS:
        for t in (0,stair.start_landing,stair.end_landing,1):
            p=stair.path.interpolate(t,normalized=True);s=_line.project(p)
            if _line.distance(p)<.24 and .08<s<length-.08:knots[round(s,4)]=stair.grade(t)
    for node,at_start in [(_a,True),(_b,False)]:
        apron={'main_gate':1.47,'small_arch':1.12,'tower_gate':1.29,'orchard_inner':1.10,'west_wicket':1.11,'pass_gate':1.46}.get(node,.22)
        where=apron if at_start else length-apron
        if length>2*apron+.28 and all(abs(where-s)>.14 for s in knots):knots[where]=start if at_start else end
    ds=sorted(knots);zs=[knots[s] for s in ds];stations=np.linspace(0,length,max(12,math.ceil(length/.065)))
    levels=PchipInterpolator(ds,zs)(stations)
    ROAD_BEDS.append((_line,_w,_line.buffer(_w/2+1.25).bounds,stations,levels))


@lru_cache(maxsize=170000)
def street_grade(x,y):
    p=None;total=weighted=strong=0.
    for line,w,(a,b,c,d),stations,levels in ROAD_BEDS:
        if not (a<x<c and b<y<d):continue
        if p is None:p=Point(x,y)
        dist=line.distance(p);strength=1-smooth((dist-w*.39)/1.42)
        if strength<=0:continue
        s=line.project(p);h=float(np.interp(s,stations,levels))
        weight=strength/(.035+dist**3)
        weighted+=weight*h;total+=weight;strong=max(strong,strength)
    if total and p is not None and PLAZA.covers(p):return PLAZA_Z,1.
    return (weighted/total,strong) if total else (0.,0.)
