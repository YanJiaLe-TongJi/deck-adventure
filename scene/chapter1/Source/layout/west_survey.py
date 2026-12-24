"""West bank plot limits, road cross sections and surface levels (world metres)."""
import math
import ferry_survey as f
GATE=(-18.90,-27.16)
GATE_HUB=(-19.16,-29.52)
TOWER=(-43.55,-30.42)
MILL_HUB=(-40.80,-33.85)
GATE_HOUSE=(-24.13,-28.20)
MILL_HOUSE=(-35.21,-31.16)
STAIR=(-32.05,-34.0,1.56,.54,.56,.14,6)
ATLAS_X,ATLAS_N,ATLAS_SIZE=-66.,-8.,64.
def tex(x,y):return ((x-ATLAS_X)/ATLAS_SIZE,(ATLAS_N-y)/ATLAS_SIZE)
def ease(t):
    t=max(0.,min(1.,t));return t*t*(3-2*t)
def ground(x,y):
    lip=f.westlip(y)
    t=ease((-20-y)/13);q=f.platform(y)
    def apron(z):return z+(f.QUAY-z)*q
    columns=[(-66,3.3),(lip-32,2.3+t*1.15),(lip-13,apron(1.7+t*.36)),
             (lip-8,apron(1.18+t*.21)),(lip-4.1,apron(.71)),(lip-1.7,apron(.12)),(lip,apron(-.38))]
    z=columns[-1][1]
    for (a,b),(c,d) in zip(columns,columns[1:]):
        if x<=c:z=b+(d-b)*max(0.,(x-a)/(c-a));break
    # Maintain the original loading apron. From the cross street the ground climbs
    # gently to the gate threshold and the higher circular windmill yard.
    coverage=ease((x+60)/8)*ease((y+48)/5)*ease((-20-y)/2.85)
    sector=ease((-x-27)/8)
    northern=ease((y+35)/6.8)
    shelf=.18+.56*northern+.78*sector+.11*sector*northern
    influence=coverage*max(sector,northern)
    h=z+(shelf-z)*influence
    cx,foot,width,run,base,rise,n=STAIR;head=foot+run*n
    margin=max(abs(x-cx)-width/2,max(foot-y,y-head,0.))
    if margin<.94:
        t=ease(max(0,margin)/.94)
        stair=base+rise*n*max(0,min(1,(y-foot)/(head-foot)))
        h=stair+(h-stair)*t
    if y> -24.2:
        from west_crest import section_at
        v=section_at(x)[0][1]
        h+=(v-h)*ease((y+24.2)/4.2)
    return h
ROADS={
 ('dock','watergate'):[(*f.DOCK_HUB,1.40),(-23.38,-38.87,1.32),(-22.80,-37.65,1.13),(-22.34,-35.72,1.13),(-22.52,-33.88,1.13),(-21.62,-31.67,1.29),(*GATE_HUB,1.50)],
 ('dock','mill'):[(*f.DOCK_HUB,1.40),(-26.77,-39.98,1.42),(-29.78,-39.48,1.56),(-32.50,-37.92,1.51),(-35.08,-36.20,1.62),(-38.19,-34.57,1.71),(*MILL_HUB,1.60)],
 ('mill','watergate'):[(*MILL_HUB,1.60),(-39.16,-32.10,1.62),(-38.73,-30.05,1.31),(-37.51,-28.04,1.38),(-34.61,-26.90,1.39),(-31.02,-26.12,1.45),(-28.56,-25.10,1.41),(-24.48,-24.77,1.32),(-20.52,-24.40,1.30),(-18.91,-24.93,1.18),(-18.9,-27.15,1.12),(*GATE_HUB,1.50)]}
SPLITS={('dock','watergate'):4,('dock','mill'):3,('mill','watergate'):5}
def owner(x,y):
    if -51<=y<-20 and x<-31.02 and x<-32.5+min(0.,y+37.92)*.30:return 'mill'
    if -33.88<=y<=-20 and x<-12:return 'watergate'
    return 'dock' if -54<=y<-26 else 'barn'

