"""Street frontages, roof sizes and elevations are authored in one level coordinate system."""
import math
import random
from functools import lru_cache
from shapely import affinity
from shapely.geometry import Point, box
from shapely.ops import unary_union
from plan import xy, uv, ground, dry, ROADS, LINKS, PLAZA, PLAZA_Z, WATER, EDGE, THRESHOLDS, STAIR_AREA, MARKET_Z, MARKET_COURT, MARKET_DISTRICT, stair_ground, street_grade, curve, smooth
from west_quarter import terrace_lots,WestBank,ALLEY,UPPER_LINK

# Frontages follow the two quays, the inner street, the market blocks and the eastern ward.
# Width/depth include roof overhangs. The height is to the ridge.
LOTS=[
 ('Wharf weigh house',       106,644,9.0,6.5,8.2,-14,'inn_08'),
 ('Landing granary',         248,672,8.8,5.0,6.2,-18,'stable_04'),
 ('Western net shed',         74,676,4.4,3.3,3.9,-16,'sawmill_03'),
 ('Saddler on the west lane',625,395,7.8,5.0,6.3,-17,'blacksmith_06'),
 ('Turners hall',            705,415,7.8,5.5,6.5,-15,'house_05'),
 ('House of measures',       755,351,7.7,5.8,7.4,-18,'house_01'),
 ('Drapers exchange',        799,334,7.1,5.4,7.5,-23,'house_05'),
 ('Cross street bakehouse',  837,286,8.1,5.2,6.6,-19,'inn_08'),
 ('Uphill town house',       874,273,5.4,4.5,5.7,-14,'house_01'),
 ('Carriers rest',           565,486,6.0,5.4,6.1,-21,'house_01'),
 ('Sacks and measures',      632,495,6.7,5.5,5.4,-19,'stable_04'),
 ('Southwest storehouse',    558,512,5.4,4.3,4.7,-16,'sawmill_03'),
 ('South gate hostel',       704,548,6.7,5.5,7.4,-23,'house_01'),
 ('Porters cottage',         911,533,6.1,4.1,5.7,-13,'house_05'),
 ('Smithy and bellows',      980,450,9.9,6.3,7.0,-15,'blacksmith_06'),
 ('Smiths drying loft',     1015,396,6.6,4.8,6.6,-21,'house_01'),
 ('Eastern bolt maker',     1083,376,6.0,4.7,6.6,-19,'house_01'),
 ('Orchard traders',        1129,368,7.5,5.0,6.4,-13,'inn_08'),
 ('East guild inn',         1060,328,8.4,5.2,7.2,-23,'blacksmith_06'),
 ('High street house',      1215,300,6.9,5.4,7.9,-21,'house_05'),
 ('East square tavern',     1225,260,8.1,5.7,7.0,-18,'inn_08'),
 ('High mountain house',    1288,244,6.5,5.5,6.5,-19,'house_01'),
 ('South toll kitchen',      668,486,3.7,3.4,4.3,-22,'house_01'),
 ('North butter market',     901,284,4.1,3.4,4.4,-14,'house_01'),
 ('Market apothecary',       935,484,4.5,3.25,4.85,-17,'house_01'),
]


def outline(x,y,w,d,a):
    return affinity.rotate(box(x-w/2,y-d/2,x+w/2,y+d/2),a,origin=(x,y))


class City:
    def __init__(self):
        self.lots=terrace_lots()
        corridors=unary_union([p.buffer(max(.85,w*.37)) for _,_,w,p in LINKS])
        obstacles=[corridors,MARKET_COURT.buffer(.28),PLAZA.buffer(.45),WATER.buffer(.30),EDGE.boundary.buffer(.52),STAIR_AREA,ALLEY.buffer(.77),UPPER_LINK.buffer(.68)]
        obstacles.extend(l['foot'].buffer(.18) for l in self.lots)
        for u,v,r in [(814,548,6.5),(981,552,2.2),(1280,419,2.9),(1241,363,2.20),(612,416,2.3),(1152,160,6.4)]:
            obstacles.append(Point(xy(u,v)).buffer(r))
        for name,u,v,w,d,h,angle,asset in LOTS:
            cx,cy=xy(u,v)
            occupied=unary_union(obstacles)
            best=None
            for size in (1,.94,.88):
                for step in (0,.7,1.4,2.1,2.8,3.5,4.25):
                    for a in range(0,360,30 if step else 360):
                        x=cx+step*math.cos(math.radians(a));y=cy+step*math.sin(math.radians(a))
                        footprint=outline(x,y,w*size*.94,d*size*.94,angle)
                        overlap=footprint.intersection(occupied).area
                        score=overlap*16+step*.53+(1-size)*14
                        if best is None or score<best[0]:best=(score,x,y,size,footprint)
                        if score<.0001:break
                    if best[0]<.0001:break
                if best[0]<1.7:break
            _,x,y,size,foot=best
            z=dry(x,y)
            obstacles.append(foot.buffer(.20))
            self.lots.append(dict(name=name,x=x,y=y,z=z,w=w*size,d=d*size,h=h*size,
                                  angle=angle,asset=asset,foot=foot))
        walking=unary_union([line.buffer(.58) for _,_,_,line in LINKS])
        for lot in self.lots:
            if lot.get('west') or not walking.intersects(lot['foot']):continue
            reserved=unary_union([walking]+[b['foot'].buffer(.10) for b in self.lots if b is not lot])
            fit=self._find_frontage(lot['x'],lot['y'],lot['w']*.94*.96,lot['d']*.94*.96,lot['angle'],reserved)
            if fit:
                lot['x'],lot['y'],lot['foot']=fit;lot['z']=dry(fit[0],fit[1])
                for key in ('w','d','h'):lot[key]*=.96
        from plan import URBAN_LINKS
        protected=unary_union([p.buffer(1.28) for _,_,_,p in URBAN_LINKS]+[MARKET_COURT.buffer(.28),PLAZA.buffer(.12),WATER.buffer(.24),STAIR_AREA,THRESHOLDS,ALLEY.buffer(.75)])
        for lot in self.lots:
            if lot.get('west') or not lot['foot'].intersects(protected):continue
            neighbours=unary_union([item['foot'].buffer(.13) for item in self.lots if item is not lot])
            reserved=protected.union(neighbours)
            for scale in (1,.93,.85,.78):
                fit=self._find_frontage(lot['x'],lot['y'],lot['w']*.94*scale,lot['d']*.94*scale,lot['angle'],reserved,reach=11.2)
                if fit:
                    lot['x'],lot['y'],lot['foot']=fit;lot['z']=dry(fit[0],fit[1])
                    for key in ('w','d','h'):lot[key]*=scale
                    break
        self.market_frontages(protected)
        self.west=WestBank(self.lots)
        self.pads=[(b['foot'],b['z'],b['foot'].buffer(2.1).bounds) for b in self.lots if not b.get('west')]
        self.developed=unary_union([b['foot'].buffer(.55) for b in self.lots]+[PLAZA,ROADS,self.west.clearance])
        self.furnished=unary_union([b['foot'].buffer(.12) for b in self.lots]+[THRESHOLDS,WATER,STAIR_AREA,ALLEY.buffer(.79),UPPER_LINK.buffer(.69)]+
                                   [line.buffer(max(.75,w*.60 if a in ('main_gate','weigh_house','cloth_market','upper_market') else w*.30)) for a,_,w,line in LINKS])

    def market_frontages(self,protected):
        # Add narrow trades beside real neighbours, leaving the footprint of the market square open.
        wings=[('Smithy and bellows','Wheelwrights shop','wheel',3.58),
               ('Porters cottage','Town weigh house','scales',3.52),
               ('Turners hall','Cutlers bench','cutler',3.14),
               ('House of measures','Counting house','books',3.32),
               ('Sacks and measures','Sack makers workshop','grain',3.03),
               ('Drapers exchange','Haberdashers shop','dye',3.16)]
        by_name={l['name']:l for l in self.lots}
        special={'Smithy and bellows':'forge','Porters cottage':'chandler','Turners hall':'cooper',
                 'House of measures':'scales','Drapers exchange':'cloth','Cross street bakehouse':'baker',
                 'Sacks and measures':'malt','Carriers rest':'inn','South gate hostel':'inn','Saddler on the west lane':'leather',
                 'Market apothecary':'herbs'}
        center=MARKET_COURT.centroid
        for name,trade in special.items():
            lot=by_name[name];a=math.radians(lot['angle'])
            if (center.x-lot['x'])*math.sin(a)-(center.y-lot['y'])*math.cos(a)<0:lot['angle']+=180
            lot['trade']=trade
        keep=protected.union(MARKET_DISTRICT.boundary.buffer(.20))
        for owner,name,trade,width in wings:
            home=by_name[owner];a=math.radians(home['angle']);c,s=math.cos(a),math.sin(a)
            taken=unary_union([keep]+[outline(l['x'],l['y'],l['w'],l['d'],l['angle']).buffer(.06)
                                      for l in self.lots if l is not home])
            sides=(1,-1) if owner=='Smithy and bellows' else (-1,1)
            for wing,w,d,side,stagger in ((wing,width*k,home['d']*depth,sign,shift)
                                   for wing in (False,True) for k in (1,.90,.81)
                                   for depth in (.82,.68) for shift in (0,.38,-.38,.78,-.78) for sign in sides):
                if owner=='Smithy and bellows' and wing and side<0:continue
                if wing:
                    across=side*((home['d']+w)*.5+.075);along=(d-home['w'])*.5+stagger
                    angle=home['angle']+(90 if (center.x-home['x'])*c+(center.y-home['y'])*s>0 else -90)
                else:
                    along=side*((home['w']+w)*.5+.075);across=(d-home['d'])*.5+stagger;angle=home['angle']
                x=home['x']+along*c-across*s;y=home['y']+along*s+across*c
                foot=outline(x,y,w,d,angle)
                if taken.intersects(foot) or not MARKET_DISTRICT.covers(foot):continue
                self.lots.append(dict(name=name,x=x,y=y,w=w,d=d,z=MARKET_Z,h=min(home['h']*.83,w*1.45),
                                      angle=angle,foot=foot,asset=None,trade=trade,attached=owner))
                break

    @staticmethod
    def _find_frontage(x,y,w,d,angle,reserved,reach=4.95):
        for i in range(round(reach/.55)+1):
            distance=i*.55
            for a in range(0,360,15 if distance and reach>5 else 30 if distance else 360):
                xx=x+distance*math.cos(math.radians(a));yy=y+distance*math.sin(math.radians(a))
                foot=outline(xx,yy,w,d,angle)
                if not foot.intersects(reserved):return xx,yy,foot
        return None

    def slot(self,x,y,w,d,angle):
        reserved=self.furnished
        for _ in range(12):
            fit=self._find_frontage(x,y,w,d,angle,reserved)
            if not fit:break
            xx,yy,foot=fit
            base=[self.level(px,py) for px,py in list(foot.exterior.coords)[:-1]]+[self.level(xx,yy)]
            if max(base)-min(base)<.22+.080*max(w,d):
                self.furnished=self.furnished.union(foot.buffer(.16))
                return xx,yy
            reserved=reserved.union(Point(xx,yy).buffer(.38))
        return None

    @lru_cache(maxsize=350000)
    def level(self,x,y):
        z=ground(x,y)
        point=Point(x,y)
        if WATER.covers(point):return z
        for shape,h,(a,b,c,d) in self.pads:
            if a<=x<=c and b<=y<=d:
                dist=shape.distance(Point(x,y))
                if dist<2.05:z=h+(z-h)*smooth(dist/2.05)
        if PLAZA.covers(point):z=PLAZA_Z
        z=self.west.grade(x,y,z)
        if self.west.pad_union.covers(point):return z
        target,influence=street_grade(x,y)
        if influence:
            # In the shared lane the surveyed street owns the grade. Fade it out
            # at the cut parcels so each dwelling still bears on level ground.
            protection=smooth(self.west.pad_union.distance(point)/.53)
            z+=(target-z)*influence*protection
        shore=WATER.distance(point)
        if shore<.46 and self.west.pad_union.distance(point)>.14:
            bed=ground(x,y);z=bed+(z-bed)*smooth(shore/.46)
        dist=MARKET_DISTRICT.distance(point)
        if dist<1.25:z=MARKET_Z+(z-MARKET_Z)*smooth(dist/1.25)
        return stair_ground(x,y,z)
