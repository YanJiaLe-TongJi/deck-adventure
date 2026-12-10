"""Road-aligned, editable garrison meshes. Local +Y faces uphill through each threshold."""
import math
from mathutils import Matrix, Vector as V

from ch2_geometry import Mesh, Z, arch, banner, beam, block, box, brazier, flame, lantern, point_light, ring, tube
from ch2_routes import suspension_heads


class Site:
    def __init__(self, origin, forward, ground):
        self.origin=V(origin)
        self.forward=V((forward.x,forward.y,0)).normalized()
        self.right=self.forward.cross(Z)
        self.angle=math.atan2(self.right.y,self.right.x)
        self.ground=ground
        self.edge=None

    @classmethod
    def on_road(cls,routes,key,station,ground,skew=0):
        p=routes[key]['path']
        right=p.side(station)
        turn=math.radians(skew)
        site=cls(p.at(station),right.cross(Z)*math.cos(turn)+right*math.sin(turn),ground)
        site.edge,site.station=key,station
        return site

    def world(self,x,y,z=0):
        return self.origin+self.right*x+self.forward*y+Z*z

    def local(self,p):
        d=V(p)-self.origin
        return V((d.dot(self.right),d.dot(self.forward),d.z))

    def footing(self,m,x,y,w,d,top=0,material='fortress_stone'):
        corners=[self.world(x+i*w,y+j*d) for i in (-.5,.5) for j in (-.5,.5)]
        base=min(top-.22,min(self.ground(p.x,p.y) for p in corners)-self.origin.z-.29)
        block(m,x,y,base,w,d,top-base,material)

    def finish(self,m,col,name,gate=False,bridge=False):
        ob=m.object(name,col,role='landmark',fortification_new=True,bridge15=bridge)
        ob.matrix_world=Matrix.Translation(self.origin) @ Matrix((self.right,self.forward,Z)).transposed().to_4x4()
        if gate:
            ob['gate_road']='%02d_%02d'%self.edge
            ob['gate_station_m']=self.station
        return ob

    def light(self,col,name,x,y,z,power):
        point_light(col,name,self.world(x,y,z),power,.63,(1,.32,.092))


def standard(m,x,y,z,w,h):
    """Forked charcoal backing, red regimental cloth, gilt device and iron cross-staff."""
    c=V((x,y,z))
    def cloth(u,v):
        return c+V(((u-.5)*w+.13*v*v,.12*math.sin(7*u+2*v)*v,-v*h))
    for i in range(8):
        a,b=i/8,(i+1)/8
        tail=lambda t: 1-.19*(1-abs(2*t-1))+.045*math.cos(4*math.pi*t)
        m.face([cloth(a,0),cloth(b,0),cloth(b,tail(b)),cloth(a,tail(a))],'ash')
    banner(m,c+V((0,-.43,-.03)),w*.70,h*.86)
    beam(m,c+V((-w*.60,-.05,.02)),c+V((w*.60,-.05,.02)),.104,mat='bronze')
    for sg in (-1,1):
        tube(m,c+V((sg*w*.62,-.05,.02)),c+V((sg*w*.73,-.05,.02)),.105,'gold',6,.01)


def spike(m,x,y,z,h,metal=False,lean=0):
    a=V((x,y,z));b=a+V((lean*.7,0,h*.70));c=a+V((lean,0,h))
    w=.13 if metal else .17
    tube(m,a,b,w,'iron_chain' if metal else 'cliff_timber',7,w*.95)
    tube(m,b,c,w*.98,'strap' if metal else 'bronze',7,.009)


def obstacle(m,site,x,y,z,length=2.0,metal=False):
    site.footing(m,x,y,1.12,length*1.13,z-.025)
    for offset in (-length*.38,length*.38):
        for sg in (-1,1):
            a=V((x-sg*.36,y+offset,z+.05));b=V((x+sg*.45,y+offset,z+1.09))
            beam(m,a,b,.16,.16,'iron_chain' if metal else 'cliff_timber')
            tube(m,b,b+V((sg*.19,0,.29)),.12,'strap' if metal else 'bronze',5,.008)
    beam(m,(x,y-length*.55,z+.50),(x,y+length*.55,z+.50),.18,mat='iron_chain' if metal else 'cliff_timber')


def roof(m,x,y,z,w,d,h,mat='cliff_timber'):
    # Broad low eaves and interrupted strips of drift leave the pitch readable in moonlight.
    for sg in (-1,1):
        a,b=V((x+sg*w/2,y-d/2,z)),V((x+sg*w/2,y+d/2,z))
        c,e=V((x,y+d/2,z+h)),V((x,y-d/2,z+h))
        m.face([a,b,c,e],mat);m.face([e-Z*.12,c-Z*.12,b-Z*.12,a-Z*.12],'umber')
        beam(m,a,b,.14,.16);beam(m,a,e,.13);beam(m,b,c,.13)
        for u,v,rise in ((.07,.24,.33),(.32,.42,.20),(.59,.84,.41)):
            l=a.lerp(b,u);r=a.lerp(b,v)
            outward=V((sg*h,0,w/2)).normalized()*.055
            m.face([l+outward,r+outward,r.lerp(e.lerp(c,v),rise)+outward,
                    l.lerp(e.lerp(c,u),rise*.65)+outward],'windcrust')
    beam(m,(x,y-d/2,z+h+.02),(x,y+d/2,z+h+.02),.135,.12,'powder')


def screen(m,x,y,z,length,h,side=False):
    """A timber hoarding panel with open firing slots, heavy sill and visible posts."""
    def at(a,b,up):return (x+b,y+a,z+up) if side else (x+a,y+b,z+up)
    def plank(a,b,up,l,th,height,mat):
        box(m,at(a,b,up),(th,l,height) if side else (l,th,height),mat)
    plank(0,0,h*.21,length,.20,h*.42,'cliff_timber')
    plank(0,0,h*.87,length,.19,h*.26,'cliff_timber')
    count=max(2,round(length/.65))
    for i in range(count):
        a=length*((i+.5)/count-.5)
        plank(a,0,h*.58,length/count*.68,.19,h*.36,'cliff_timber')
    for up in (.08,h*.42,h):
        plank(0,-.083,up,length+.07,.24,.085,'strap' if up==.08 else 'umber')
    for sg in (-1,1):plank(sg*(length/2-.08),0,h/2,.17,.24,h+.08,'cliff_timber')


def merlons(m,x,y,z,width,depth,height=.75,all_sides=True):
    for sy in (-1,1):
        count=max(2,round(width/1.04))
        for i in range(count):
            xx=x+(i+.5-count/2)*width/count
            block(m,xx,y+sy*(depth/2-.19),z,width/count*.62,.48,height,'fortress_stone',True)
    if all_sides:
        for sx in (-1,1):
            count=max(1,round((depth-.85)/1.0))
            for i in range(count):
                block(m,x+sx*(width/2-.19),y+(i+.5-count/2)*(depth-.6)/count,z,.43,.51,height,cap=True)


def tower(m,site,x,y,w,d,h):
    site.footing(m,x,y,w*1.10,d*1.09)
    block(m,x,y,-.13,w*1.10,d*1.09,h*.20)
    block(m,x,y,h*.16,w,d,h*.68)
    block(m,x,y,h*.81,w*1.10,d*1.10,h*.19,cap=True)
    for t in (.17,.59,.82):
        block(m,x,y,h*t,w*1.06,d*1.06,.13,'cutstone')
    for sx in (-1,1):
        for j in range(3):
            zz=h*(.25+.115*j)
            box(m,(x+sx*(w*.5-.09),y-d*.50,zz),(.38,.15,.21),'mortar')
    for xx in (x-w*.21,x+w*.21):
        box(m,(xx,y-d*.5-.018,h*.52),(.17,.035,.86),'void')
        box(m,(xx,y-d*.5-.047,h*.50),(.051,.035,.53),'window')
        box(m,(xx,y-d*.5-.05,h*.58),(.32,.10,.11),'cutstone')
    for sx in (-1,1):
        box(m,(x+sx*(w*.5+.012),y,h*.47),(.05,.185,1.01),'void')
        box(m,(x+sx*(w*.5+.038),y,h*.47),(.025,.055,.60),'window')
    merlons(m,x,y,h+.10,w*1.10,d*1.10,.78 if h>6 else .55)


def portcullis(site,col,gate,r,low,high,y):
    # Hung in its raised position. Every ornamental tooth ends above the walking envelope.
    m=Mesh()
    count=2*int(r/.32)+1
    for j in range(count):
        x=(j-(count-1)/2)*2*(r-.18)/(count-1)
        z=low+.14*(j%2)+.13*(1-abs(x)/r)
        beam(m,(x,y,z+.32),(x,y,high),.123,.16,'iron_chain')
        tube(m,(x,y,z),(x,y,z+.43),.010,'strap',5,.134)
    for z in (low+.57,low+1.05,high-.11):
        beam(m,(-r+.05,y,z),(r-.05,y,z),.138,.18,'iron_chain')
    name=gate.name.split(' •')[0]+' • sliding iron portcullis'
    grate=site.finish(m,col,name)
    grate.parent=gate
    grate.matrix_parent_inverse=Matrix.Identity(4);grate.matrix_basis=Matrix.Identity(4)
    grate.lock_location=(True,True,False);grate.lock_rotation=(True,True,True);grate.lock_scale=(True,True,True)
    grate['gate_part']='portcullis'
    travel=grate.constraints.new('LIMIT_LOCATION');travel.name='Vertical gate travel';travel.owner_space='LOCAL'
    travel.use_min_z=travel.use_max_z=True;travel.min_z=-low+.03;travel.max_z=1.75


def arch_foundations(m,site,r,thick,depth,z):
    for sg in (-1,1):site.footing(m,sg*(r+thick*.52),0,thick*1.08,depth,z)


def brazier_stand(m,site,col,x,y,z,size,power,label):
    site.footing(m,x,y,1.15*size,1.15*size,z)
    brazier(m,(x,y,z),size)
    site.light(col,label,x,y,z+1.85*size,power)


def siege_silhouette(m,x,y,z):
    """Oversized, static carved siege-engine silhouette for the citadel battlement."""
    c=V((x,y,z))
    for sg in (-1,1):
        beam(m,c+V((sg*.64,-.72,.12)),c+V((sg*.64,.95,.12)),.27)
        ring(m,c+V((sg*.63,.18,.48)),(0,1,0),Z,.43,.43,.11,'bronze',12)
        beam(m,c+V((sg*.63,.24,.25)),c+V((sg*.23,-.03,1.02)),.24)
    beam(m,c+V((0,1.74,.66)),c+V((0,-2.32,1.64)),.38,.32)
    for sg in (-1,1):
        elbow=c+V((sg*1.63,-1.61,1.46));end=c+V((sg*2.19,-.83,1.28))
        beam(m,c+V((0,-1.53,1.36)),elbow,.26,.24)
        beam(m,elbow,end,.19,.17)
        tube(m,end,c+V((0,.76,1.04)),.051,'rope',6)
    beam(m,c+V((0,.79,1.09)),c+V((0,-2.55,1.86)),.12,mat='bronze')
    tube(m,c+V((0,-2.52,1.85)),c+V((0,-3.02,1.97)),.18,'cutstone',4,.008)


def counterweight_engine(m,x,y,z):
    c=V((x,y,z))
    for sg in (-1,1):
        beam(m,c+V((sg*.54,-.85,.12)),c+V((sg*.54,.87,.12)),.22)
        for sy in (-1,1):
            beam(m,c+V((sg*.54,sy*.78,.17)),c+V((sg*.48,.03,1.89)),.21)
    beam(m,c+V((-.68,.03,1.82)),c+V((.68,.03,1.82)),.24,mat='bronze')
    beam(m,c+V((-.12,-1.13,1.06)),c+V((.24,2.73,3.68)),.29,.31)
    box(m,c+V((-.12,-1.07,.83)),(.88,.68,.77),'cliff_timber')
    for sg in (-1,1):box(m,c+V((-.12+sg*.28,-1.07,.83)),(.09,.73,.82),'iron_chain')
    tip=c+V((.24,2.73,3.68))
    tube(m,tip,tip+V((.05,.18,-.65)),.048,'rope',6)
    tube(m,tip+V((.05,.18,-.65)),tip+V((0,-.32,-.34)),.057,'umber',6)


def timber_gate(m,site,half=2.00,h=3.14,stone=True):
    for sg in (-1,1):
        x=sg*half
        site.footing(m,x,0,.61,.70)
        if stone:block(m,x,0,-.05,.64,.69,.86,cap=True)
        beam(m,(x,0,.05),(x,0,h+.36),.34,.38)
        for z in (.96,h-.18):box(m,(x,0,z),(.40,.43,.095),'iron_chain')
        beam(m,(x,0,h-.77),(x-sg*.68,0,h-.01),.17,.20)
    beam(m,(-half-.32,0,h),(half+.32,0,h),.33,.28)
    box(m,(0,0,h+.17),(2*half+.66,.34,.065),'windcrust')


def shelter(m,site,x,y,w=1.74,d=1.65):
    site.footing(m,x,y,w,d)
    box(m,(x,y,.07),(w,d,.18),'cliff_timber')
    for sx in (-1,1):
        for sy in (-1,1):
            xx=x+sx*(w/2-.10);yy=y+sy*(d/2-.10)
            beam(m,(xx,yy,0),(xx,yy,1.82),.17)
        screen(m,x+sx*(w/2-.10),y,.19,d-.15,1.02,True)
    screen(m,x,y+d/2-.10,.13,w-.10,1.53)
    roof(m,x,y,1.87,w+.48,d+.49,.54)
    lantern(m,(x+w*.31,y-d*.48,1.36),.72)


def palisade(m,a,b,height,count):
    a,b=V(a),V(b)
    for i in range(count):
        p=a.lerp(b,i/(count-1))
        spike(m,p.x,p.y,p.z,height*(.90+.12*math.sin(1.82*i)),lean=.035*math.cos(i))
    beam(m,a+Z*(height*.32),b+Z*(height*.32),.14,.19)
    beam(m,a+Z*(height*.64),b+Z*(height*.64),.14,.19)


def bridge_sentries(routes,cols,ground,nodes):
    heads=suspension_heads(routes)
    for key,west in (((14,15),True),((15,11),False)):
        site=Site.on_road(routes,key,heads[key],ground);m=Mesh()
        for sg in (-1,1):
            for sy in (-1,1):
                x,y=sg*1.93,sy*.65
                beam(m,(x,y,-.48),(x,y,5.03),.21,.25)
                box(m,(x,y,2.72),(.30,.32,.16),'iron_chain')
            beam(m,(sg*1.93,-.77,2.58),(sg*1.93,.72,3.59),.18)
        box(m,(0,0,3.73),(4.37,1.96,.25),'cliff_timber',top='windcrust')
        for y in (-.84,.84):screen(m,0,y,3.86,4.15,1.18)
        for x in (-1.98,1.98):screen(m,x,0,3.86,1.73,1.18,True)
        roof(m,0,0,5.09,4.69,2.48,.98)
        standard(m,1.67,-.99,4.74,.56,1.15)
        site.finish(m,cols[15],'15W • West bridge guard tower' if west else '15E • East bridge guard tower',True,True)
    site=Site(nodes[15],V((.092,1,0)),ground);m=Mesh()
    for y,start,stop in ((-1.77,-3.49,3.49),(2.60,-3.49,-.82)):
        beam(m,(start,y,-.30),(stop,y,-.30),.22,.36)
        for x in (start,(start+stop)/2,stop):
            beam(m,(x,y,-.30),(x,y,.94),.13)
        beam(m,(start,y,.79),(stop,y,.79),.115)
    site.finish(m,cols[15],'15 • square viewing bay / edge timbers',bridge=True)


def dark_pavilion(m,x,y,w,d):
    # Two high points and a bowed ridge, striped panels, lifted front flaps.
    ridge=[V((x,y+d*t,w*h)) for t,h in ((-.5,.66),(-.31,.93),(0,.72),(.31,.93),(.5,.66))]
    for sg in (-1,1):
        for i,(a,b) in enumerate(zip(ridge,ridge[1:])):
            e=V((x+sg*w*.52,a.y,.88));f=V((x+sg*w*.52,b.y,.88))
            m.face([a,b,f,e],'ash' if (i+(sg==1))%3 else 'red')
            m.face([e,f,f-Z*.73,e-Z*.73],'umber' if i%2 else 'ash')
            outer=V((sg*(a.z-e.z),0,abs(a.x-e.x))).normalized()*.052
            beam(m,a+outer,e+outer,.064,mat='bronze')
        l=V((x+sg*w*.52,y-d*.5,.14))
        m.face([p+V((0,-.061,0)) for p in (l,l+Z*.74,ridge[0],l+V((-sg*w*.19,0,0)))],'red')
    for a,b in zip(ridge,ridge[1:]):beam(m,a+Z*.025,b+Z*.025,.095,mat='bronze')
    for tip in (ridge[1],ridge[3]):tube(m,tip,tip+Z*.30,.065,'gold',6,.009)
    standard(m,x,y-d*.50-.07,w*.66,.47,.78)


def camp(nodes,routes,cols,ground):
    col=cols[17];yard=Site(nodes[17],V((0,1,0)),ground);m=Mesh()
    dark_pavilion(m,2.15,4.22,3.21,3.70)
    dark_pavilion(m,5.34,4.53,2.79,3.16)
    for a,b,count in (((7.60,-.35,0),(7.60,6.85,0),22),
                        ((7.48,-.47,0),(3.88,-.47,0),12),((-.98,5.49,0),(-.98,6.70,0),5)):
        palisade(m,a,b,2.23,count)
    # The corner lookout rises over the stockade independently of the bivouac roofs.
    x,y=6.19,1.03
    for sx in (-1,1):
        for sy in (-1,1):
            xx=x+sx*.86;yy=y+sy*.77
            beam(m,(xx,yy,-.23),(xx,yy,5.12),.25)
        beam(m,(x+sx*.86,y-.74,.35),(x+sx*.86,y+.74,3.12),.18)
    box(m,(x,y,3.28),(2.32,2.14,.25),'cliff_timber',top='windcrust')
    for sy in (-1,1):screen(m,x,y+sy*.91,3.41,2.12,1.28)
    for sx in (-1,1):screen(m,x+sx*.94,y,3.41,1.88,1.28,True)
    roof(m,x,y,5.16,2.72,2.55,.95)
    standard(m,x,y-1.31,4.33,.88,1.65)
    # Stowed equipment beside the fire inside the fortified yard.
    for xx in (2.73,4.91):
        beam(m,(xx,1.24,.04),(xx,1.24,1.38),.16)
    beam(m,(2.60,1.24,1.02),(5.04,1.24,1.02),.17)
    for j in range(6):
        xx=2.95+j*.34
        beam(m,(xx,.91,.05),(xx,1.37,1.62+.12*(j%2)),.082,mat='cliff_timber')
        tube(m,(xx,1.37,1.61),(xx,1.45,1.92+.12*(j%2)),.11,'cutstone',4,.007)
    ring(m,(3.87,2.45,.13),(1,0,0),(0,1,0),.61,.57,.16,'rock_mid',9)
    flame(m,(3.87,2.45,.18),.84);yard.light(col,'17 • campfire',3.87,2.45,1.25,165)
    yard.finish(m,col,'17 • stockade, twin-peaked tents and lookout')
    site=Site.on_road(routes,(16,17),routes[16,17]['path'].length-4.35,ground);m=Mesh()
    timber_gate(m,site,1.91,3.36,False)
    for sg in (-1,1):
        spike(m,sg*2.31,-.24,-.09,2.37)
        standard(m,sg*1.96,-.28,3.09,.64,1.13)
    site.finish(m,col,'17 • stockade road entrance',True)


def main_wall(nodes,routes,cols,ground):
    col=cols[20];key=(20,19);site=Site.on_road(routes,key,3.65,ground,12);m=Mesh()
    arch(m,(0,0,-.07),2.11,2.25,.62,1.47)
    arch_foundations(m,site,2.11,.62,1.47,-.07)
    for sg in (-1,1):
        x=sg*2.94;tower(m,site,x,0,1.56,2.09,4.97)
    box(m,(0,0,5.21),(6.57,1.78,.30),'fortress_stone',top='powder')
    merlons(m,0,0,5.37,6.52,1.68,.77)
    standard(m,0,-.97,5.80,1.20,1.46)
    site.finish(m,col,'20 • ice curtain / inspection arch',True)
    for edge,station in (((18,20),14.90),(key,7.48),(key,10.35)):
        s=Site.on_road(routes,edge,min(station,routes[edge]['path'].length-3.55),ground);m=Mesh()
        for sg in (-1,1):
            x=sg*2.86
            brazier_stand(m,s,col,x,0,.20,.72,100,'20 • inspection fires')
            for sy in (-1,1):
                y=sy*.86
                s.footing(m,x,y,.70,.68)
                block(m,x,y,0,.69,.68,1.13,cap=True)
                box(m,(x,y,1.27),(.68,.70,.21),'cutstone',top='powder')
        s.finish(m,col,'20 • paired arrow parapets and fire stations')
    c=nodes[20]+V((-2.73,7.70,0));c.z=max(c.z+.70,ground(c.x,c.y)+.18)
    s=Site(c,V((0,1,0)),ground);m=Mesh()
    s.footing(m,0,0,3.49,3.65,.13)
    dark_pavilion(m,0,0,3.22,3.38)
    s.finish(m,col,'20 • garrison field pavilion')
    s=Site.on_road(routes,(18,20),min(11.1,routes[18,20]['path'].length-3.90),ground);m=Mesh()
    x=-3.45
    s.footing(m,x,0,1.72,1.72)
    for sg in (-1,1):
        for sy in (-1,1):
            beam(m,(x+sg*.75,sy*.68,0),(x+sg*.54,sy*.51,3.28),.22)
        beam(m,(x+sg*.73,-.62,.17),(x-sg*.54,-.54,2.65),.17)
    box(m,(x,0,3.29),(2.16,1.93,.20),'cliff_timber')
    brazier(m,(x,0,3.40),.68);s.light(col,'20 • beacon frame',x,0,4.47,155)
    s.finish(m,col,'20 • watch beacon on the ascending curtain')


def dam(routes,cols,ground,nodes):
    col=cols[18];site=Site.on_road(routes,(14,18),7.12,ground,3);m=Mesh()
    arch(m,(0,0,-.06),1.98,2.05,.50,1.10)
    for sg in (-1,1):
        x=sg*2.38
        site.footing(m,x,0,.82,1.46)
        block(m,x,0,-.07,.82,1.46,4.35,cap=True)
        brazier_stand(m,site,col,x,-1.12,.03,.68,115,'18 • landing gate fire')
    box(m,(0,0,4.75),(5.56,1.62,.23),'fortress_stone',top='powder')
    merlons(m,0,0,4.92,5.47,1.45,.59)
    standard(m,-2.30,-.82,3.80,.73,1.32)
    site.finish(m,col,'18 • ice sluice / landing road gate',True)
    s=Site.on_road(routes,(14,18),4.88,ground);m=Mesh()
    for sg in (-1,1):obstacle(m,s,sg*2.60,0,0,1.13,True)
    s.finish(m,col,'18 • iron obstacles on the dam approach')
    s=Site(nodes[18]+V((0,5.7,5.72)),V((0,1,0)),ground);m=Mesh()
    for x in (-4.37,4.37):
        for dx in (-.46,.46):
            beam(m,(x+dx,-.28,0),(x+dx,-.28,1.58),.18)
        beam(m,(x-.63,-.28,1.44),(x+.63,-.28,1.44),.18)
        ring(m,(x,-.32,1.17),(1,0,0),Z,.49,.49,.09,'bronze',12)
        for sg in (-1,1):beam(m,(x-sg*.32,-.32,.85),(x+sg*.32,-.32,1.49),.085,mat='bronze')
        standard(m,x,-1.27,.44,.83,1.67)
    s.finish(m,col,'18 • dam crest lifting gear and standards')


def outposts(nodes,routes,cols,ground):
    def station(key,s,skew=0):return Site.on_road(routes,key,s,ground,skew)
    s=station((8,3),2.48);m=Mesh();timber_gate(m,s,1.98,2.98)
    for sg in (-1,1):
        brazier_stand(m,s,cols[8],sg*2.38,-.76,0,.58,75,'08 • bridgehead fire')
        for j in range(3):spike(m,sg*(2.22+.28*j),.47,-.12,1.38+.16*(j%2))
    screen(m,0,0,3.15,2.97,.43)
    s.finish(m,cols[8],'08 • east bridgehead / low timber wicket',True)

    s=station((4,9),7.12);m=Mesh();timber_gate(m,s,2.12,3.69,False)
    for j in range(23):
        t=j/22;x=(t-.5)*4.14
        ring(m,(x,-.21,3.24+.37*(2*t-1)**2),(1,0,0),Z if j%2 else (0,.88,.48),.134,.093,.035,'iron_chain',9)
    standard(m,-2.12,-.32,3.32,.71,1.28)
    obstacle(m,s,2.39,-1.59,0,1.37)
    shelter(m,s,-3.39,.78,1.64,1.71)
    s.finish(m,cols[9],'09 • landing checkpoint / sagging iron chain',True)

    s=station((11,16),2.06);m=Mesh();timber_gate(m,s,1.96,3.25,False)
    for sg in (-1,1):
        screen(m,sg*2.04,-.08,.64,1.46,1.10,True)
    brazier_stand(m,s,cols[11],2.49,-.97,0,.57,85,'11 • gallery guard')
    s.finish(m,cols[11],'11 • rock gallery watch wicket',True)
    s=Site(nodes[11]+V((8.3,-1.53,-.02)),V((0,1,0)),ground);m=Mesh()
    for x in (-3.82,0,3.62):
        screen(m,x,-.13,.13,1.56,1.08)
        # Iron-bound shields on the gallery lip.
        for dx in (-.45,.45):
            xx=x+dx
            m.face([(xx-.20,-.27,.97),(xx+.20,-.27,.97),(xx+.17,-.30,.49),(xx,-.30,.31),(xx-.17,-.30,.49)],'red')
            box(m,(xx,-.31,.71),(.042,.05,.44),'bronze')
    shelter(m,s,4.61,.19,1.32,1.60)
    s.finish(m,cols[11],'11 • gallery shield wall and sentry booth')

    s=station((14,15),4.83);m=Mesh();timber_gate(m,s,1.99,3.10)
    for sg in (-1,1):
        obstacle(m,s,sg*2.43,-.97,0,1.21)
        screen(m,sg*2.24,.26,.39,1.50,.75,True)
    lantern(m,(1.89,-.27,2.36),.79)
    s.finish(m,cols[14],'14 • gorge approach / timber and stone toll gate',True)

    s=station((7,17),1.43);m=Mesh();timber_gate(m,s,1.93,3.02,False)
    standard(m,-2.14,-.23,2.92,.58,1.02)
    s.finish(m,cols[7],'07 • lookout warning gate',True)
    s=Site(nodes[7]+V((1.9,-1.9,0)),V((0,1,0)),ground);m=Mesh()
    for a,b,ct in (((-2.08,-2.30,0),(2.30,-2.30,0),14),((2.30,-2.30,0),(2.30,1.28,0),12),
                   ((-2.08,-2.30,0),(-2.08,-.54,0),7)):
        palisade(m,a,b,1.47,ct)
    brazier_stand(m,s,cols[7],-2.11,-2.87,0,.89,155,'07 • alarm beacon')
    s.finish(m,cols[7],'07 • lookout stockade and beacon')



def build_fortifications(nodes,routes,cols,ground):
    from ch2_trifort import build_trifort
    build_trifort(nodes,cols,ground)
    main_wall(nodes,routes,cols,ground)
    dam(routes,cols,ground,nodes)
    camp(nodes,routes,cols,ground)
    outposts(nodes,routes,cols,ground)
    bridge_sentries(routes,cols,ground,nodes)

def dress_garrison(nodes,routes,cols,land):
    import bpy
    from ch2_geometry import MATS
    from ch2_landmarks import trail_socket
    # The retained solids keep their mesh identity and topology. Dress their material slots in place.
    replacements={
        '01 • landmark fabric':{'cutstone':'ancient_stone'},
        '22 • landmark fabric':{'cutstone':'ancient_stone','fortress_stone':'ancient_stone'},
        '25 • landmark fabric':{'void':'cavern_ember','umber':'cavern_ember','ice_edge':'icicle_crystal'},
        '05 • landmark fabric':{'ice_edge':'icicle_crystal'},
        '17 • stockade, twin-peaked tents and lookout':{'ash':'tent_canvas','red':'tent_canvas'},
        '20 • garrison field pavilion':{'ash':'tent_canvas','red':'tent_canvas'},
        '13 • landmark fabric':{'cloth':'tent_canvas','clothshade':'tent_canvas','ice_edge':'icicle_crystal'}}
    for name,mapping in replacements.items():
        slots=bpy.data.objects[name].data.materials
        for i,mat in enumerate(slots):
            if mat.name in mapping:slots[i]=MATS[mapping[mat.name]]
    for ob in bpy.context.scene.objects:
        if ob.type!='MESH' or ob.get('gate_part')!='portcullis':continue
        # Rivets belong to the moving gate mesh, so they travel with its iron crossbars.
        m=Mesh();n=ob.get('wing');body=ob.parent
        if not n or not body:continue
        from ch2_trifort_plan import WINGS
        radius=WINGS[n][2]
        y=sum(v.co.y for v in ob.data.vertices)/len(ob.data.vertices)
        low=min(v.co.z for v in ob.data.vertices)
        for j in range(2*int(radius/.32)+1):
            xx=(j/int(radius/.32)-1)*(radius-.18)
            for zz in (low+.55,low+1.03):
                tube(m,(xx,y-.09,zz),(xx,y-.16,zz),.067,'bronze',8,.044)
        studs=m.object(f'{n} • sliding grille rivets',cols[n],polish_obstacle=True)
        studs.parent=ob
        studs['gate_hardware']=True
        studs['wing']=n
    for key,station in suspension_heads(routes).items():
        site=Site.on_road(routes,key,station,land.ground);m=Mesh()
        for sg in (-1,1):
            for j in range(6):
                for k in range(15):
                    t=j/6;xx=(k-7)*.305
                    y=sg*(1.24*(1-t));h=5.11+.98*t
                    a=V((xx-.145,y,h));b=a+V((.29,0,0));step=V((0,-sg*.22,.19))
                    m.face([a,b,b+step,a+step],'windcrust' if (k*7+j)%11 in (2,3) else 'cliff_timber')
            for xx in (-1.95,1.95):
                beam(m,(xx,sg*.78,3.88),(xx,sg*.98,4.92),.115)
                for z in (3.91,4.81):
                    tube(m,(xx,sg*.79,z),(xx,sg*.88,z),.069,'bronze',8,.048)
        ob=site.finish(m,cols[15],f'15 • {key[0]} watch roof snow shingles',bridge=True)
        ob['polish_obstacle']=True
    site=Site.on_road(routes,(4,9),7.12,land.ground);m=Mesh()
    for sx in (-1,1):
        for z in (1.89,2.90,3.54):
            box(m,(sx*2.12,0,z),(.43,.49,.12),'iron_chain')
            for sy in (-1,1):tube(m,(sx*2.12,sy*.21,z),(sx*2.12,sy*.29,z),.065,'bronze',8)
    ob=site.finish(m,cols[9],'09 • forged checkpoint post bands');ob['polish_obstacle']=True
    # One stockade encloses all three tents and the drill yard. The western breaks are road gates.
    yard=Site(nodes[17],V((0,1,0)),land.ground);m=Mesh()
    for a,b in (((7.60,6.78,0),(7.60,10.55,0)),((7.60,10.55,0),(-3.08,10.55,0)),
                ((-3.08,10.55,0),(-3.08,5.64,0)),
                ((-3.08,-2.46,0),(-3.08,-2.77,0)),((-3.08,-2.77,0),(-.82,-2.77,0)),
                ((4.71,-2.77,0),(7.60,-2.77,0)),((7.60,-2.77,0),(7.60,-.35,0))):
        palisade(m,a,b,2.12,max(2,round((V(b)-V(a)).length/.34)))
    fence=yard.finish(m,cols[17],'17 • garrison perimeter and road gates');fence['polish_obstacle']=True
    # Pools of lamplight mark the bends of the inhabited routes. Each shoe is set into rock.
    import random
    rng=random.Random(90711)
    for key in ((1,2),(2,5),(4,9),(9,13),(10,13),(13,14),(14,18),(18,22),(18,20),
                (3,6),(6,11),(11,16),(16,17),(20,19),(20,23),(21,23),(22,21)):
        rt=routes[key];path=rt['path'];m=Mesh()
        for j in range(max(1,round(path.length/8.6))):
            s=(j+.53)*path.length/max(1,round(path.length/8.6))
            p=path.at(s);v=path.side(s)
            for sg in ((-1,1) if j%2 else (1,-1)):
                q=p+v*sg*(rt['w']/2+.96)
                z=land.ground(q.x,q.y)
                if not p.z-2.0<z<p.z+.44 or not land.room_for(q,.32,z-.22,p.z+2.15):continue
                base=V((q.x,q.y,z-.13));cap=q+Z*rng.uniform(1.12,1.66)
                block(m,base.x,base.y,base.z,.44,.45,.43,'fortress_stone',True)
                beam(m,base+Z*.30,cap,.125,.143)
                beam(m,cap,cap-v*sg*.24,.09,mat='iron_chain')
                lamp=cap-v*sg*.23-Z*.32;lantern(m,lamp,.81)
                point_light(cols[key[0]],'Waylamp %02d–%02d • %d'%(*key,j+1),lamp,82,.29,(1,.41,.105))
                break
        m.object('Waylamps.%02d_%02d'%key,cols[key[0]],polish_obstacle=True)
