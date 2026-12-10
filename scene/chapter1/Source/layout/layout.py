"""One metre coordinate system, with X east, Y north, Z up."""
from pathlib import Path
import math
ROOT=Path(__file__).resolve().parents[2]
ORDER=('market','post','forge','bridge','sTop','boss','high_chapel')
ORIGINS={'forge':(0,0,0),'post':(15.20,13.08,1.38),'bridge':(-10.4,-2.58,-2.52),
         'sTop':(-15.65,5.49,-.30),'market':(20.,-7.60,.48),'boss':(-16.65,19.,3.),'high_chapel':(-16.8,37.0,3.90)}
NAMES={'forge':'RiverForge','post':'WatchCourt','bridge':'WestBridge','sTop':'GrandStair','market':'LootedMarket','boss':'RivenFountain','high_chapel':'BrokenBelfry'}
HUB={'forge':(-.84,-2.38),'post':(14.12,13.66),'bridge':(-10.75,-2.65),'sTop':(-15.88,5.88),
     'market':(19.68,-.65),'boss':(-16.55,14.64),'high_chapel':(-17.60,34.14)}
# Real street centre lines in world metres. Port labels use the shared crossing,
# while map auto-walk follows the same pavement and collision as the keyboard.
LINES={
 ('market','forge'):[(16.1,-4.42),(13.20,-4.42),(10.64,-3.37),(9.12,-1.08),(7.75,.45)],
 ('market','post'):[(19.45,3.15),(19.48,5.80),(18.62,6.64),(15.30,6.87),(12.70,7.03),(12.16,7.70)],
 ('forge','post'):[(6.65,7.62),(7.77,8.46),(8.6,8.99)],
 ('forge','bridge'):[(-6.47,-2.58),(-7.30,-2.58),(-8.22,-2.58)],
 ('bridge','sTop'):[(-15.65,-.06),(-15.65,.97),(-15.65,2.0)],
 ('sTop','boss'):[(-15.65,8.65),(-15.65,10.55),(-15.70,12.1)],
 ('boss','high_chapel'):[(-18.35,27.7),(-18.0,29.8),(-17.8,32.6)],
 ('sTop','high_chapel'):[(-13.48,9.26),(-10.68,9.55),(-7.22,11.90),(-5.38,16.50),(-5.39,22.30),(-7.66,27.65),(-10.51,31.12),(-13.01,33.24)]}
PORTS={('market','forge'):(11.48,-3.79),('market','post'):(16.75,6.76),('forge','post'):(7.77,8.46),
       ('forge','bridge'):(-7.3,-2.58),('bridge','sTop'):(-15.65,.97),('sTop','boss'):(-15.65,10.55),
       ('boss','high_chapel'):(-18.0,29.8),('sTop','high_chapel'):(-5.39,22.3)}
def local(site,x,y,z=0):
    a,b,c=ORIGINS[site];return (x+a,y+b,z+c)


ORDER=(*ORDER,'south','toll')
NAMES.update(south='SouthGate',toll='GrainLevy')
ORIGINS.update(south=(20.,-23.90,.48),toll=(20.,-38.4,-.21))
HUB.update(south=(20.,-24.70),toll=(20.,-39.65))
LINES['south','market']=[(20.,-23.),(20.,-20.65),(20.,-17.55),(20.,-15.6),(20.,-13.1),(20.,-10.2)]
PORTS['south','market']=(20.,-15.60)
LINES['toll','south']=[(20.,-38.),(20.,-34.5),(20.,-30.5),(20.,-27.1),(20.,-25.12)]
PORTS['toll','south']=(20.,-30.50)

from lowfields import FORK,FARM,TO_BARN,TO_LEVY,BARN_HEIGHT
ORDER=(*ORDER,'start','barn')
NAMES.update(start='OuterCrossroads',barn='BurntThreshingBarn')
ORIGINS.update(start=(*FORK,-.83),barn=(*FARM,BARN_HEIGHT))
HUB.update(start=FORK,barn=FARM)
LINES['start','toll']=[p[:2] for p in TO_LEVY[1:]]
PORTS['start','toll']=(20.08,-45.50)
LINES['start','barn']=[p[:2] for p in TO_BARN[1:]]
PORTS['start','barn']=(12.20,-54.30)

from ferry_survey import WOOD_HUB,DOCK_HUB,EAST,WEST,SEAM,axis,TOWPATH
ORDER=(*ORDER,'wood','dock')
NAMES.update(wood='EastFerryLanding',dock='RiverWharf')
ORIGINS.update(wood=(*WOOD_HUB,-.21),dock=(*DOCK_HUB,.18))
HUB.update(wood=WOOD_HUB,dock=DOCK_HUB)
LINES['barn','wood']=[(-.38,-51.92),(-2.8,-50.89)]+[p[:2] for p in TOWPATH[:5]]
PORTS['barn','wood']=(-5.29,-48.)
LINES['wood','dock']=[(-5.44,-40.29)]+[(x,axis(x)) for x in (EAST,-10.1,SEAM,-18.14,WEST)]+[(-23.17,-39.30)]
PORTS['wood','dock']=(SEAM,axis(SEAM))

import west_survey as west
ORDER=(*ORDER,'watergate','mill')
NAMES.update(watergate='OldWaterGate',mill='BrokenSailMill')
HUB.update(watergate=west.GATE_HUB,mill=west.MILL_HUB)
for site in ('watergate','mill'):ORIGINS[site]=(*HUB[site],west.ground(*HUB[site]))
for edge,road in west.ROADS.items():
    LINES[edge]=[r[:2] for r in road[1:-1]]
    PORTS[edge]=road[west.SPLITS[edge]][:2]

import terrace_plan as terr
ORDER=(*ORDER,'wheel','homes')
NAMES.update(wheel='RiverbendMill',homes='SteppedWestHouses')
for site,hub in [('wheel',terr.WHEEL),('homes',terr.HOMES)]:
    HUB[site]=hub[:2];ORIGINS[site]=hub[:3]
for edge,stations in terr.ROADS.items():
    LINES[edge]=[p[:2] for p in stations[1:-1]]
    PORTS[edge]=stations[terr.SPLITS[edge]][:2]

import orchard_plan as fruit
ORDER=(*ORDER,'chapel','orchard')
NAMES.update(chapel='WaysideChapel',orchard='OrchardTerraces')
HUB.update(chapel=fruit.CHAPEL,orchard=fruit.ORCHARD)
for site in ('chapel','orchard'):
    xy=HUB[site];ORIGINS[site]=(*xy,fruit.lane(xy[1]))
for edge,stations in fruit.ROADS.items():
    LINES[edge]=[p[:2] for p in stations[1:-1]]
    PORTS[edge]=stations[fruit.CUT[edge]][:2]

import stock_plan as stock
ORDER=(*ORDER,'eastgate','store')
NAMES.update(eastgate='EastOrchardGate',store='StorehouseRow')
HUB.update(eastgate=stock.GATE,store=stock.STORE)
ORIGINS.update(eastgate=(*stock.GATE,2.95),store=(*stock.STORE,1.12))
for edge,road in stock.ROADS.items():
    LINES[edge]=[p[:2] for p in road[1:-1]]
    PORTS[edge]=road[stock.CUT[edge]][:2]

import north_plan as upper
HUB['post']=upper.WATCH[:2]
for key in [('market','post'),('forge','post'),('store','post')]:
    LINES[key].extend(p[:2] for p in upper.approach[:-1] if p[:2]!=LINES[key][-1])
ORDER=(*ORDER,'armory','viaduct','falls','northgate')
NAMES.update(armory='UpperArmory',viaduct='KingsViaduct',falls='SnowmeltFalls',northgate='SnowlinePass')
for site,v in upper.HUBS.items():
    HUB[site]=v[:2];ORIGINS[site]=v
for edge,pts in upper.ROADS.items():
    LINES[edge]=[v[:2] for v in pts[1:-1]]
    PORTS[edge]=pts[upper.CUT[edge]][:2]
