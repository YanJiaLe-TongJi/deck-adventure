"""Survey centre lines, site interfaces, load-bearing roadbeds and bridge fittings."""
import bisect
import math
from mathutils import Vector as V
from ch2_geometry import Mesh,Z,TAU,box,beam,tube,block,ring,banner,lantern,brazier
from ch2_trifort_plan import WINGS
from ch2_sites import TRAILS, FORD, station_plans, build_sites


# Intermediate survey stakes only. Both ends always come from chapter-two.json.
STAKES={
 (1,2):[],(1,8):[(-35,-51),(-22,-48),(-10,-42)],
 (2,4):[],(2,5):[(-35.9,-40.36,1.03),(-38.90,-38.62,1.72),(-39,-36,1.85)],(4,8):[(-10,-32.5)],(4,9):[(-19.8,-25,1.50)],
 (5,10):[(-49,-17)],(9,10):[(-33,-12)],(9,13):[(-33,-5)],
 (9,14):[(-22,-7),(-22,0)],(10,13):[(-46,-3)],(13,14):[(-36,5)],
 (13,18):[(-41,13),(-34,19)],(14,18):[(-28.5,15)],
 (18,21):[(-16.56,25.34),(-16.28,27.45),(-17.15,30)],(18,22):[(-35,24),(-42,29)],(22,21):[(-35,37),(-27,36)],
 (8,3):[(5,-36),(11,-37.5),(16,-39)],(3,6):[(13.7,-28.6),(21,-27.5),(25,-26)],
 (6,11):[(21.4,-17),(21.5,-10),(24,-5)],(6,12):[(32,-20)],
 (12,7):[],(7,17):[(58,-13),(57,-2),(51,8)],(11,16):[(32,5),(32,9)],
 (16,17):[(35,13.5)],(16,19):[(26.70,20.05,26.83),(25.25,21.03,27.0),(22.7,21.74,27.31),(19.65,23.25,27.91),(19.38,24.45,28.35)],
 (17,19):[(37.45,20.6),(33.9,20.40),(30.6,21.85)],
 (19,23):[],(23,24):[],
 (14,15):[(-23.4,10.8,11.2),(-18.6,12,13.5),(-14.1,11.3,15.6),(-14.6,6.2,18.8)],
 (15,11):[(15,3.4,20.5),(21,3.2,21.2)],(15,16):[(4,11.5),(10,13.4),(17,12.7)],
 (18,20):[(-15,21.6)],(20,19):[(8,24.2,25.505),(14,25.10,27.016),(18.0,27.7)],(20,21):[(-8,29.8)],
 (20,23):[(3,32),(9,33.95),(16.0,34.05)],(21,23):[(-9,39.4),(2,40.2),(13,38.15)],
 (24,25):[(36.55,46.97),(38.96,44.42),(40.85,44.18)],
 (23,25):[],(19,25):[]  # The two swept cavern approaches are fitted to their final sills below.
}
WOOD={(6,11),(11,16),(16,17),(16,19),(7,17),(15,16)}
SUSP={(14,15),(15,11),(6,12),(12,7)}
WALL={(18,20),(20,19),(23,24),(24,25)}
STONE_BRIDGE={(8,3),(22,21),(21,23)}
STAIR={(8,3),(3,6),(18,21),(18,22),(20,21),(20,23),(13,18),(14,15),(18,20)}


def xyunit(a,b):
    d=V((b[0]-a[0],b[1]-a[1],0));d.normalize();return d


class Path:
    def __init__(self,p):
        self.p=[V(v) for v in p];self.s=[0.]
        for a,b in zip(self.p,self.p[1:]):
            self.s.append(self.s[-1]+math.hypot(b.x-a.x,b.y-a.y))
        self.length=self.s[-1]

    def at(self,s):
        s=max(0,min(s,self.length))
        i=max(0,min(bisect.bisect_right(self.s,s)-1,len(self.s)-2))
        return self.p[i].lerp(self.p[i+1],(s-self.s[i])/max(.0001,self.s[i+1]-self.s[i]))

    def side(self,s):
        s=max(0,min(s,self.length))
        return Z.cross(xyunit(self.at(s-.22),self.at(s+.22)))


def survey(layout):
    nodes={n['number']:V(n['world_xyz_m']) for n in layout['nodes']}
    ids={n['id']:n['number'] for n in layout['nodes']}
    routes={}
    for edge in layout['edges']:
        if edge['directed']:continue
        a,b=ids[edge['from']],ids[edge['to']]
        key=a,b
        kind=('suspension' if key in SUSP else 'trestle' if key in WOOD else 'wall' if key in WALL
              else 'viaduct' if key in STONE_BRIDGE else 'ford' if key in FORD else 'trail' if key in TRAILS else 'stone')
        w=(3.48 if key in WALL or key==(20,23) else 3.40 if key in ((19,23),(23,25),(19,25))
           else 2.92 if key in SUSP or key in WOOD else 2.82 if key in TRAILS else 3.10)
        routes[key]={'key':key,'w':w,'kind':kind}
    pads=station_plans(nodes,routes)
    for (a,b),r in routes.items():
        pa,ua=r[a];pb,ub=r[b]; way=[]
        stakes=STAKES[a,b]
        if b==25 and a in (19,23):
            # The two southern approaches turn on granite rather than folding their
            # inner edges over a short portal tangent. Reserve a straight docking sill.
            start,handle,reach=((V((42.0,29.96,0)),V((50.7,32.3,0)),4.9) if a==19
                                else (V((40.25,39.4,0)),V((43.75,39.9,0)),3.7))
            end=pb+ub*.60;control=end+ub*reach
            arc=[]
            for j in range(9):
                t=j/9;d=1-t
                p=start*d**3+handle*(3*d*d*t)+control*(3*d*t*t)+end*t**3
                arc.append((p.x,p.y))
            stakes=arc
        for stake in stakes:
            p=V((stake[0],stake[1],0))
            if b==25 or min(math.hypot(p.x-c.x,p.y-c.y) for c in [nodes[a],nodes[b]])>4.0:
                way.append((p,stake[2] if len(stake)==3 else None))
        controls=[(pa,pa.z)]+way+[(pb,pb.z)]
        lens=[0.]
        for (p,_),(q,_) in zip(controls,controls[1:]):lens.append(lens[-1]+math.hypot(q.x-p.x,q.y-p.y))
        fixed=[i for i,(_,z) in enumerate(controls) if z is not None]
        for l,h in zip(fixed,fixed[1:]):
            for k in range(l+1,h):
                p,_=controls[k]; t=(lens[k]-lens[l])/(lens[h]-lens[l])
                controls[k]=(p,controls[l][1]*(1-t)+controls[h][1]*t)
        ctrl=[V((p.x,p.y,z)) for p,z in controls]
        # Cut corners to give turns two bevels. Portal tangents stay perpendicular to the seams.
        ctrl=[pa,pa+ua*.55]+ctrl[1:-1]+[pb+ub*(2.20 if (a,b)==(24,25) else .60 if b==25 else .55),pb]
        smooth=[ctrl[0]]
        for i in range(1,len(ctrl)-1):
            p=ctrl[i];pre=ctrl[i-1];nxt=ctrl[i+1]
            f=min(.95,(pre-p).length*.21,(nxt-p).length*.21)
            smooth.extend([p+(pre-p).normalized()*f,p+(nxt-p).normalized()*f])
        smooth.append(ctrl[-1]);rough=Path(smooth)
        if (a,b)==(18,21):
            # The east flight climbs 13.5 m between two fixed portals. Swing
            # out onto the shelf so the inside treads keep their horizontal run.
            from ch2_path_fillet import cubic
            shelf=[(-18.35,25.28),(-16.75,25.43),(-15.13,26.25),(-14.92,28.40),
                   (-16.45,29.7),(-18.15,30.15),(-19.2,31.)]
            curve=cubic([pa+ua*.65,pa+ua*1.80,*[(x,y,pa.z) for x,y in shelf],
                         pb+ub*2.30,pb+ub*.65])
            rough=Path([pa,*curve,pb])
        elif (a,b) in ((3,6),(6,11),(8,3),(14,15)):
            from ch2_path_fillet import round_switchback
            rough=Path(round_switchback(rough,ua,ub))
        steps=max(2,math.ceil(rough.length/.32)); pp=[]
        for i in range(steps+1):
            s=rough.length*i/steps;t=i/steps;p=rough.at(s)
            if (a,b) in ((6,12),(12,7)): p.z-=.68*(math.cosh(1.1)-math.cosh((2*t-1)*1.1))/(math.cosh(1.1)-1)
            if (a,b)==(15,11):
                p.z-=1.20*(math.cosh(1.3)-math.cosh((2*t-1)*1.3))/(math.cosh(1.3)-1)
            if (a,b)==(14,15) and p.x>-14.45 and s>rough.length*.48:
                u=max(0,min(1,(p.x+14.45)/(pb.x+14.45)))
                p.z-=.64*(math.cosh(1.15)-math.cosh((2*u-1)*1.15))/(math.cosh(1.15)-1)
            pp.append(p)
        r['path']=Path(pp)
        if (a,b) in ((3,6),(6,11),(8,3),(11,16),(14,15),(16,19),(18,21)):
            from ch2_path_fillet import grade_landings
            at=next((s for s,p in zip(r['path'].s,pp) if bridge_part((a,b),p)),None) if (a,b)==(14,15) else None
            grade_landings(r['path'],r['w'],at,exit_sill=2.10 if (a,b)==(11,16) else .58)
    return nodes,pads,routes


def bridge_part(k,p):
    return k in ((15,11),(6,12),(12,7)) or (k==(14,15) and p.x>=-14.8 and p.y<7)


def suspension_heads(routes):
    west=routes[14,15]['path'];east=routes[15,11]['path']
    return {(14,15):next(s for s,p in zip(west.s,west.p) if p.x>=-11.08 and p.y<7),
            (15,11):max(s for s,p in zip(east.s,east.p) if p.x<16.1)}


def width_at(route,s):
    # Taper to the surveyed socket at both ends. Broad bends in snow occupy a different
    # footprint from the compacted centre. Defended gates retain their measured sills.
    key=route['key'];length=route['path'].length;w=route['w']
    t=s/length
    envelope=math.sin(math.pi*t)**2
    if key in TRAILS:
        if key==(4,9):envelope*=max(0,min(1,(abs(s-7.12)-3.25)/1.50))
        return w+envelope*max(.07,.47+.38*math.sin(2.1*math.pi*t+key[0])+.17*math.sin(s*.77)) 
    if key==(20,23):return w+.70*envelope
    if key in ((18,20),(23,24)):
        return w+envelope*(.45+.19*math.cos(2*math.pi*t))
    return w


def build_roads(nodes,pads,routes,cols,road_col,ground):
    build_sites(nodes,pads,cols,ground)
    for k,r in routes.items():
        a,b=k; path=r['path'];w=r['w'];kind=r['kind'];wood=kind in ('trestle','suspension')
        deck=Mesh(); below=Mesh(); trims=Mesh();freework=Mesh();bedding=[]
        name=f'{a:02}_{b:02}'; L=path.length
        gate_exit=a in WINGS and b==25
        # Tread spacing satisfies both the timber plank pitch and the maximum riser height.
        dz=max(abs(q.z-p.z)/max(.001,ds) for p,q,ds in zip(path.p,path.p[1:],(y-x for x,y in zip(path.s,path.s[1:]))))
        steps=math.ceil(L/min(.40 if wood else .53,.195/max(dz,.01)))
        def section(s):
            p=path.at(s); v=path.side(s)
            half=width_at(r,s)*.5
            return [p-v*half,p+v*half]
        for i in range(steps):
            s,t=L*i/steps,L*(i+1)/steps;mid=path.at((s+t)*.5)
            A,B=section(s),section(t);free=bridge_part(k,mid)
            stair=k in STAIR and not free and (k!=(8,3) or mid.x>3)
            if stair:
                for v in A+B:v.z=mid.z
                zprev=path.at(max(0,s-L/steps*.5)).z
                if abs(zprev-mid.z)>.0001:deck.face([A[0],A[1],V((A[1].x,A[1].y,zprev)),V((A[0].x,A[0].y,zprev))],'stone_step')
            mat='cliff_timber' if (wood and (k!=(14,15) or free)) else 'snow_cobble'
            if k in TRAILS:
                mat='snow_trail'
                if k in FORD:
                    crossing=(-39,-35.90) if k==(2,5) else (-19.80,-25)
                    if math.hypot(mid.x-crossing[0],mid.y-crossing[1])<2.50:mat='glacial_scree'
                if k in ((4,8),(1,8)) and mid.x>-6.9:mat='stone_step'
            if stair:mat='stone_step'
            if gate_exit and (s+t)*.5<1.65:mat='gate_pavers'
            normal=path.side((s+t)*.5)
            if mat=='cliff_timber':
                # One board across the width per station, including its narrow, solid seam.
                seam=[B[j].lerp(A[j],.055) for j in (0,1)]
                board='snowy_boards' if i%13 in (0,1,2,6) or k in ((6,12),(12,7)) and i%4==1 else mat
                deck.face([A[0],seam[0],seam[1],A[1]],board,[(0,i*.137),(0,i*.137+.103),(w/4.57,i*.137+.103),(w/4.57,i*.137)])
                deck.face([seam[0],B[0],B[1],seam[1]],'umber')
            elif 'landing_rim' in r and t>L-1.15:
                outward=r[b][1];wa=max(0,1-(L-s)/1.15);wb=max(0,1-(L-t)/1.15)
                ends=[(A[0].lerp(A[1],u)+outward*(offset*wa),
                       B[0].lerp(B[1],u)+outward*(offset*wb)) for u,offset in r['landing_rim']]
                for (l,ll),(h,hh) in zip(ends,ends[1:]):deck.face([l,ll,hh,h],mat)
                A=[ends[0][0],ends[-1][0]];B=[ends[0][1],ends[-1][1]]
            elif gate_exit and s<=1.65<t:
                for j in range(5):
                    lo=j/5;hi=(j+1)/5
                    deck.face([A[0].lerp(A[1],lo),B[0].lerp(B[1],lo),
                               B[0].lerp(B[1],hi),A[0].lerp(A[1],hi)],'cutstone' if j%2 else 'lightstone')
            elif mat=='snow_trail':
                # The track follows both wheel paths through each bend at 28 texels per metre.
                uv=[(.5+side*width_at(r,dist)*.5*28/256,dist*28/256)
                    for dist,side in ((s,-1),(t,-1),(t,1),(s,1))]
                deck.face([A[0],B[0],B[1],A[1]],mat,uv)
            else:deck.face([A[0],B[0],B[1],A[1]],mat)
            arch08=8 in k and -6.5<mid.x<4.0 and -40.2<mid.y<-31.5
            suspended=free or kind=='trestle' or arch08 or (kind=='viaduct' and k!=(8,3))
            for j in (0,1):
                p,q=A[j],B[j]
                z0=p.z-.40 if suspended else min(p.z-.55,ground(p.x,p.y)-.40)
                z1=q.z-.40 if suspended else min(q.z-.55,ground(q.x,q.y)-.40)
                below.face([p,q,V((q.x,q.y,z1)),V((p.x,p.y,z0))],'cliff_timber' if mat=='cliff_timber' else 'fortress_stone')
            below.face([B[1]-Z*.37,B[0]-Z*.37,A[0]-Z*.37,A[1]-Z*.37],mat)
            # Bedding course below the flags, carried by the existing side
            # walls or bridge beams. It stays above the excavated massif.
            below.face([A[0]-Z*.112,B[0]-Z*.112,B[1]-Z*.112,A[1]-Z*.112],
                       'cliff_timber' if suspended and wood else 'ancient_stone')
            bedding.append(len(below.f)-1)
        if k==(11,16):
            # A continuous, load-bearing timber landing beneath the last
            # fan of boards closes the triangular notches at the switchback.
            from mathutils.geometry import convex_hull_2d
            edges=[p for j in range(13) for p in section(L-1.92+j*1.92/12)]
            ring=[edges[j].copy() for j in convex_hull_2d([p.xy for p in edges])]
            for p in ring:p.z=path.at(L).z-.060
            if sum(p.x*q.y-p.y*q.x for p,q in zip(ring,ring[1:]+ring[:1]))<0:ring.reverse()
            for j in range(1,len(ring)-1):
                tri=(ring[0],ring[j],ring[j+1])
                deck.face(tri,'snowy_boards')
                below.face([p-Z*.124 for p in tri],'cliff_timber')
                bedding.append(len(below.f)-1)
            for p,q in zip(ring,ring[1:]+ring[:1]):
                below.face([q,p,p-Z*.31,q-Z*.31],'cliff_timber')
        ob=deck.object('Road.'+name,road_col,role='road',from_node=a,to_node=b,width_m=w,construction=kind)
        # A separate, non-renderable polyline is the survey against which the finished mesh is probed.
        import bpy
        me=bpy.data.meshes.new('Survey.'+name)
        inside=r.get('inside_apron',{})
        start=[nodes[a]]+inside.get(a,[])
        guide=start+path.p+list(reversed(inside.get(b,[])))+[nodes[b]]
        me.from_pydata(guide,[(i,i+1) for i in range(len(guide)-1)],[]);me.update()
        widths=[w]*len(start)+[width_at(r,s) for s in path.s]+[w]*(len(guide)-len(start)-len(path.p))
        me.attributes.new('paved_width_m','FLOAT','POINT').data.foreach_set('value',widths)
        survey_ob=bpy.data.objects.new('Survey.'+name,me);road_col.objects.link(survey_ob)
        survey_ob.hide_render=True;survey_ob.hide_set(True);survey_ob['role']='survey'
        survey_ob['start_seam_index']=len(start);survey_ob['end_seam_index']=len(start)+len(path.p)-1
        count=max(2,math.ceil(L/(2.15 if wood else 3.0)));prev=None
        for i in range(count+1):
            s=L*i/count;p=path.at(s);v=path.side(s);u=v.cross(Z);free=bridge_part(k,p)
            # Lower and upper cliff walks are socketed toward the massif. Free spans carry stringers.
            if kind=='trestle' and (i%2==0 or i==count):
                cand=[p+v*4.0,p-v*4.0]
                # The upper cable runs north of the spur. Carry its bents on the south
                # stringer, keeping all projecting knees and their tails on the lee side.
                spur=k==(15,16)
                lee=-1 if v.y>=0 else 1
                anchor=p+v*lee*2.68 if spur else max(cand,key=lambda q:ground(q.x,q.y))
                anchor.z=min(p.z-2.3,ground(anchor.x,anchor.y)-.4)
                if spur:
                    head=p+v*lee*(w*.5+.12)-Z*.37
                    toe=p+v*lee*.50-Z*2.05
                    beam(below,head,toe,.27,.31)
                    beam(below,toe,path.at(min(L,s+1.8))+v*lee*(w*.5+.08)-Z*.40,.24,.26)
                    if p.z-anchor.z<8:beam(below,head,anchor,.26,.30)
                elif p.z-anchor.z<10.0:
                    for sign in (-1,1):
                        tip=p+v*sign*(w*.5+.19)-Z*.40
                        beam(below,tip,anchor,.30,.35)
                else:
                    far=path.at(min(L,s+2.3))
                    for sign in (-1,1):
                        tip=p+v*sign*(w*.5+.19)-Z*.4
                        beam(below,tip,far+v*sign*(w*.5+.19)-Z*1.15,.21,.24)
                overhang=.04 if spur else .33
                beam(below,p-v*(w*.5+overhang)-Z*.34,p+v*(w*.5+overhang)-Z*.34,.39,.33)
            if kind=='viaduct' and k!=(8,3) and i%3==0:
                g=ground(p.x,p.y);block(below,p.x,p.y,g-.3,2.1,w+.24,max(.5,p.z-g),cap=False,angle=math.atan2(u.y,u.x))
            for sign in (-1,1):
                at=p+v*sign*(width_at(r,s)*.5+.08);old=prev[sign] if prev else None
                if 'landing_rim' in r and s>L-1.2:continue
                # Castle masonry replaces the original open-road rails within each
                # gatehouse. Stop the old rails before their beams reach the jambs.
                if a in WINGS and b in WINGS:continue
                if gate_exit and s<1.85:continue
                if gate_exit and i>0 and L*(i-1)/count<1.85:old=None
                part=freework if free else trims
                if free:
                    ht=1.15+.57*(abs(2*s/L-1)**1.8)
                    beam(part,at-Z*.23,at+Z*(ht+.08),.14,mat='cliff_timber')
                    if old is not None:
                        for lift,rad in ((ht,.082),(.66,.045)):
                            tube(part,old+Z*lift,at+Z*lift,rad,'iron_chain' if k not in ((6,12),(12,7)) else 'rope')
                        beam(part,old-Z*.40,at-Z*.40,.23,.36)
                    if sign==-1 and i%3==1 and k in ((14,15),(15,11)):
                        banner(part,at+Z*.8,1.15,2.35,u);lantern(part,at+Z*(ht+.42),.9)
                elif kind=='wall':
                    # Continuous parapet bed and spaced merlons leave a clear centre lane.
                    if old is not None:beam(part,old+Z*.31,at+Z*.31,.57,.64,'fortress_stone')
                    block(part,at.x,at.y,at.z+.44,.84,.64,.73,cap=True,angle=math.atan2(u.y,u.x))
                elif k==(15,16) and sign*v.y>0:
                    if old is not None:beam(part,old-Z*.10,at-Z*.10,.13,.18)
                elif k not in TRAILS and (wood or k in STAIR or kind=='viaduct'):
                    beam(part,at-Z*.18,at+Z*.98,.18,mat='cliff_timber')
                    if old is not None:
                        beam(part,old+Z*.75,at+Z*.75,.115,mat='cliff_timber' if wood else 'rope')
                    if i%6==2 and sign==-1:lantern(part,at+Z*1.24,.70)
                if wood and old is not None:beam(below,old-Z*.30,at-Z*.30,.24,.31)
            prev={sign:p+v*sign*(width_at(r,s)*.5+.08) for sign in (-1,1)}
        below.object('Roadbed.'+name,road_col,role='bearing',bedding_faces=bedding,bridge15=k in ((14,15),(15,11),(15,16)))
        trims.object('Parapets.'+name,road_col,role='fittings',bridge15=k in ((14,15),(15,11),(15,16)))
        freework.object('Span rigging.'+name,road_col,role='rigging',bridge15=k in ((14,15),(15,11)))
        road_finish(k,r,steps,road_col,wood,ground)
        if k in TRAILS:
            from ch2_shores import trail_dressing
            trail_dressing(k,r,road_col,ground)


def road_finish(key,route,steps,col,wood,ground):
    """Hand-worn nosings, discontinuous snow shoulders, treenails and bridge bearing straps."""
    import random
    path=route['path'];width=route['w'];m=Mesh();rng=random.Random(1200+key[0]*100+key[1])
    pitch=path.length/steps;stations=[]
    for i in range(1,steps-1):
        start_face=len(m.f)
        s=(i+.52)*pitch;p=path.at(s);v=path.side(s);u=v.cross(Z)
        ang=math.atan2(u.y,u.x)
        on_wood=wood and (key!=(14,15) or bridge_part(key,p))
        if on_wood:
            # Wane and shallow camber sit on the load-bearing board. Never open a gap in the deck.
            near=path.at((i+.20)*pitch);far=path.at((i+.83)*pitch)
            off=rng.uniform(-.06,.06)
            a=near-v*(width*.475);b=near+v*(width*.475);c=far+v*(width*.475);d=far-v*(width*.475)
            lift=rng.uniform(.047,.057)
            m.face([a+Z*.035,b+Z*(lift+.002),c+Z*lift,d+Z*.035],'snowy_boards' if i%9 in (1,2,7) else 'cliff_timber')
            for sg in (-1,1):
                q=p+v*(sg*(width*.5-.17)+off)+Z*.061
                tube(m,q,q+Z*.023,.042,'strap',6,.038)
            if i%8==0:
                for sg in (-1,1):
                    if key==(15,16) and sg*v.y>0:continue
                    q=p+v*sg*(width/2+.08)-Z*.38
                    box(m,q,(.19,.37,.33),'iron_chain',ang)
                    tube(m,q+v*sg*.15,q+v*sg*.22,.068,'bronze',8)
        elif key in STAIR:
            for sg in (-1,1):
                q=p+v*sg*(width/2+.18)
                box(m,q+Z*.042,(pitch*.78,.25,.12),'stone_step',ang,top='snow_drift')
            if i%3!=1:
                q=path.at(i*pitch);q.z=path.at((i+.5)*pitch).z+.037
                left=q-v*rng.uniform(.52,width*.45);right=q+v*rng.uniform(.54,width*.44)
                m.face([left,right,right+u*.07,left+u*.055],'cutstone')
        elif i%3!=1:
            sg=1 if (i//3)%2 else -1
            q=p+v*sg*(width/2-.26)+Z*.026
            m.face([q-v*.16,q+u*.17-v*.11,q+u*.23,q+u*.10+v*.18,q-u*.13+v*.12],'snow_drift')
        stations.extend([i]*(len(m.f)-start_face))
    ob=m.object('Road finish.%02d_%02d'%key,col,polish_obstacle=True,bridge15=key in ((14,15),(15,11),(15,16)))
    if ob:
        batch=ob.data.attributes.new('fitting_station','INT','FACE')
        batch.data.foreach_set('value',stations)


def fit_shoulders(scene):
    """Omit modular curb/bolt sets where a tight turn needs the whole pedestrian envelope."""
    import bpy,bmesh
    import numpy as np
    from blockout_check import Surface,clearance_sweep
    bpy.context.view_layer.update();deps=bpy.context.evaluated_depsgraph_get()
    trims={o:Surface(o,deps) for o in scene.objects if o.name.startswith(('Road finish.','Glacial cobbles.'))}
    pads={o.name:Surface(o,deps) for o in scene.objects if o.get('role')=='junction'}
    remove={ob:set() for ob in trims}
    for road in (o for o in scene.objects if o.get('role')=='road'):
        edge=road.name.split('.')[-1];a,b=edge.split('_')
        volume,lo,hi=clearance_sweep(scene.objects['Survey.'+edge],Surface(road,deps),
            pads['Junction.'+a],pads['Junction.'+b],road['width_m'])
        for ob,sf in trims.items():
            if np.any(sf.xyz.max(0)<lo) or np.any(sf.xyz.min(0)>hi):continue
            me=ob.data;me.calc_loop_triangles();ids=me.attributes['fitting_station'].data
            for _,idx in volume.overlap(sf.tree):remove[ob].add(ids[me.loop_triangles[idx].polygon_index].value)
            # Also catch a small peg wholly inside a swept solid at a tight turn.
            inside=set()
            for idx in np.flatnonzero(np.all((sf.xyz>=lo)&(sf.xyz<=hi),axis=1)):
                _,normal,_,_=volume.ray_cast(V(sf.xyz[idx]),Z,2.24)
                if normal is not None and normal.z>.10:inside.add(idx)
            if inside:
                for poly in me.polygons:
                    if any(v in inside for v in poly.vertices):remove[ob].add(ids[poly.index].value)
    for ob,skip in remove.items():
        if not skip:continue
        bm=bmesh.new();bm.from_mesh(ob.data);layer=bm.faces.layers.int['fitting_station']
        bmesh.ops.delete(bm,geom=[f for f in bm.faces if f[layer] in skip],context='FACES')
        bm.to_mesh(ob.data);bm.free()
