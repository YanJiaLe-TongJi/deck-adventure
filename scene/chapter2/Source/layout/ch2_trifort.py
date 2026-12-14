"""Three occupied gatehouses sharing one west front. All three vaults are open at both ends."""
import math
import random

from mathutils import Vector as V

from ch2_geometry import Mesh, Z, TAU, beam, block, box, brazier, flame, lantern, ring, tube
from ch2_fortifications import Site, portcullis, siege_silhouette, counterweight_engine, standard
from ch2_trifort_plan import FORWARD, WINGS


def dressed_ring(m, radius, spring, rise, y, thickness, depth, exterior):
    """Radial cut-stone voussoirs, with a projecting keystone; no arch-shaped facade decal."""
    segments = 27 if radius > 2.8 else 21
    for i in range(segments):
        a, b = math.pi*i/segments+.007, math.pi*(i+1)/segments-.007
        key = i == segments//2
        outer = thickness*(1.25 if key else 1)
        def corner(t, offset, yy):
            return V(((radius+offset)*math.cos(t), yy, spring+(rise+offset)*math.sin(t)))
        lip = .10 if key and exterior else 0
        front = [corner(t, off, y-depth/2-lip) for t,off in ((a,0),(a,outer),(b,outer),(b,0))]
        back = [V((p.x,y+depth/2,p.z)) for p in front]
        mat = ('lightstone','cutstone','mortar','cutstone','lightstone')[i%5] if exterior else 'mortar'
        m.face(front,mat); m.face(back[::-1],mat)
        for j in range(4):
            k=(j+1)%4
            m.face([front[j],back[j],back[k],front[k]],'windcrust' if exterior and j==1 and 4<i<segments-4 else mat)
    courses=max(3,round(spring/.54))
    for sign in (-1,1):
        for j in range(courses):
            block(m,sign*(radius+thickness/2),y,j*spring/courses,
                  thickness,depth,spring/courses-.012,'cutstone' if j%3 else 'mortar')
        block(m,sign*(radius+thickness*.54),y,spring-.09,thickness*1.13,depth+.12,.17,'lightstone')


def barrel(m, site, width, depth, radius, spring, rise, eave, chamfer):
    # The spring-to-crown soffit is continuous. The solid wall above each arc segment
    # reaches the upper floor, so a section through the mesh exposes a true stone vault.
    r=radius+.14; half=width/2; front=-depth/2; rear=depth/2
    for sign in (-1,1):
        x=sign*(r+half)/2
        site.footing(m,x,0,half-r,depth,-.32)
        profile=[(r,front),(half-chamfer,front),(half,front+chamfer),
                 (half,rear-chamfer),(half-chamfer,rear),(r,rear)]
        bottom=[V((sign*px,y,-.34)) for px,y in profile];top=[V((p.x,p.y,eave)) for p in bottom]
        if sign<0:bottom.reverse();top.reverse()
        for j,p in enumerate(bottom):
            k=(j+1)%len(bottom);m.face([p,bottom[k],top[k],top[j]],'fortress_stone')
        m.face(bottom[::-1],'fortress_stone');m.face(top,'fortress_stone')
    for i in range(28):
        a=math.pi*i/28; b=math.pi*(i+1)/28
        x1,z1=r*math.cos(a),spring+(rise+.14)*math.sin(a)
        x2,z2=r*math.cos(b),spring+(rise+.14)*math.sin(b)
        p=[(x1,front,z1),(x2,front,z2),(x2,front,eave),(x1,front,eave)]
        q=[(x,rear,z) for x,_,z in p]
        m.face(p[::-1],'fortress_stone');m.face(q,'fortress_stone')
        m.face([p[0],q[0],q[1],p[1]],'fortress_stone')
        m.face([p[2],q[2],q[3],p[3]],'fortress_stone')
    for y in (front-.09,rear+.09):
        dressed_ring(m,radius,spring,rise,y,.50 if radius>2.8 else .43,.37,True)
    for y in (-depth*.23,0,depth*.23):
        dressed_ring(m,radius+.025,spring,rise+.025,y,.23,.23,False)


def pointed_window(m,x,y,z,w,h,lit=True):
    """An open ashlar niche, with its glazing set behind the splayed reveals."""
    outline=[(-.5,0),(.5,0),(.5,.59),(.45,.72),(.30,.85),(.13,.95),(0,1),
             (-.13,.95),(-.30,.85),(-.45,.72),(-.5,.59)]
    def profile(yy,zz,ww,hh):
        return [V((x+dx*ww,yy,zz+dz*hh)) for dx,dz in outline]
    front=y-.24;back=y-.018
    bed=profile(y+.075,z,w,h);rim=profile(front,z,w,h)
    lip=profile(front-.025,z+.07*h,w*.77,h*.84)
    glass=profile(back,z+.11*h,w*.64,h*.75)
    for i,p in enumerate(rim):
        k=(i+1)%len(rim)
        m.face([bed[i],bed[k],rim[k],p],'fortress_stone')
        m.face([p,rim[k],lip[k],lip[i]],'lightstone' if i%3==1 else 'cutstone')
        m.face([lip[i],lip[k],glass[k],glass[i]],'mortar')
    m.face(glass,'window_glow')
    for sg in (-1,1):
        xx=x+sg*w*.14
        beam(m,(xx,back-.045,z+h*.12),(xx,back-.045,z+h*.65),.034,.042,'iron_chain')
        beam(m,(xx,back-.045,z+h*.65),(x,back-.045,z+h*.80),.035,.042,'iron_chain')
    for dz in (.32,.52):
        box(m,(x,back-.048,z+h*dz),(w*.65,.055,.036),'strap')
    block(m,x,front+.035,z-.06,w*1.15,.45,.12,'cutstone',True)


def roof_skin(m,width,depth,eave,rise):
    # Four steep hips meet a short ridge running through the building, perpendicular to the front.
    w,d=width/2,depth/2
    rim=[V((-w,-d,eave)),V((w,-d,eave)),V((w,d,eave)),V((-w,d,eave))]
    tip=[V((0,-depth*.075,eave+rise)),V((0,depth*.075,eave+rise))]
    for i,a in enumerate(rim):
        b=rim[(i+1)%4]; hi,other=((tip[0],tip[0]),(tip[0],tip[1]),(tip[1],tip[1]),(tip[1],tip[0]))[i]
        m.face([a,b,other] if hi==other else [a,b,other,hi],'slate_roof')
        beam(m,a,b,.16,.18,'windcrust');beam(m,a,hi,.10,.13,'strap')
        for t in (.22,.44,.66,.84):
            beam(m,a.lerp(hi,t),b.lerp(other,t),.042,.064,'mortar')
        # Broken plates of settled snow follow the hips and leave most of the dark tiles exposed.
        for j,(u,v,rise_frac) in enumerate(((0,.085,.52),(.083,.21,.18),(.34,.48,.085),(.60,.84,.12),(.91,1,.33))):
            ll=a.lerp(b,u);rr=a.lerp(b,v);lt=hi.lerp(other,u);rt=hi.lerp(other,v)
            pts=[ll.lerp(lt,.018),rr.lerp(rt,.018),rr.lerp(rt,rise_frac*.72),
                 ll.lerp(rr,.46).lerp(lt.lerp(rt,.46),rise_frac),ll.lerp(lt,rise_frac*.84)]
            m.face([p+Z*.032 for p in pts],'frost_slate' if j in (0,3,4) else 'windcrust')
    beam(m,tip[0],tip[1],.14,.15,'windcrust')


def dome(m,width,depth,eave,height):
    """Ellipsoidal ribbed dome with a horizontal tangent at its crown and a short stone drum."""
    rx,ry=width*.506,depth*.523; steps,levels=48,16
    def at(i,j,relief=0):
        t=j/levels*math.pi/2; a=i/steps*TAU
        return V(((rx+relief)*math.cos(t)*math.cos(a),(ry+relief)*math.cos(t)*math.sin(a),
                  eave+(height+relief)*math.sin(t)))
    crown=V((0,0,eave+height))
    for i in range(steps):
        for j in range(levels):
            a,b=at(i,j),at(i+1,j)
            surface='dome_slate'
            snowline=levels*(.79+.066*math.sin(i/steps*TAU*3)+.049*math.cos(i/steps*TAU*7))
            if j>=snowline or (j<2 and (i+j*3)%19 in (0,1,2)):
                surface='snow_drift' if j>levels*.92 else 'windcrust'
            m.face([a,b,crown] if j==levels-1 else [a,b,at(i+1,j+1),at(i,j+1)],surface)
        for j in range(0,levels-1,3):
            beam(m,at(i,j,.026),at(i+1,j,.026),.087 if j==0 else .034,.060,'bronze' if j==0 else 'mortar')
        if i%4==0:
            for j in range(levels-1):
                beam(m,at(i,j,.054),at(i,j+1,.054),.104,.096,'strap')
                if j%4==1:
                    p=at(i,j,.105);tube(m,p,p+Z*.075,.047,'bronze',7,.035)
        # The beveled tambour steps out under the curved eaves.
        a,b=at(i,0),at(i+1,0)
        m.face([a-Z*.39,b-Z*.39,b,a],'cutstone')
    tube(m,crown-Z*.075,crown+Z*.095,.33,'windcrust',16,.20)
    tube(m,crown+Z*.06,crown+Z*.35,.28,'iron_chain',12,.14)
    tube(m,crown+Z*.35,crown+Z*1.53,.13,'strap',8,.009)
    for i in range(6):
        axis=V((math.cos(i*TAU/6),math.sin(i*TAU/6),0))
        beam(m,crown+axis*.38,crown+axis*.18+Z*.51,.065,mat='bronze')


def corner_tower(m,site,x,y,h,cap,front):
    # Attached octagonal turrets share the keep's wall, with a projecting corbel table.
    r=.87
    site.footing(m,x,y,1.50,1.50)
    def stage(lo,hi,r1,r2,mat):
        tube(m,(x,y,lo),(x,y,hi),r1,mat,8,r2)
    stage(-.22,1.05,r*1.20,r*1.02,'fortress_stone')
    stage(1.05,h-.68,r,r,'fortress_stone')
    for z in (1.03,h*.43,h*.68):
        stage(z,z+.13,r*1.07,r*1.08,'cutstone')
    stage(h-.71,h-.31,r,r*1.30,'cutstone')
    stage(h-.31,h,r*1.30,r*1.30,'fortress_stone');stage(h,h+.11,r*1.32,r*1.32,'powder')
    for i in range(8):
        a=TAU*i/8
        block(m,x+r*math.cos(a),y+r*math.sin(a),h+.10,.41,.40,.46,cap=True,angle=a)
    if cap:
        stage(h+.19,h+.74,r*.77,r*.77,'fortress_stone')
        stage(h+.74,h+2.43,r*1.11,.035,'slate_roof')
        stage(h+2.41,h+2.74,.080,.006,'bronze')
    if front:
        pointed_window(m,x,y-r*1.015,h*.60,.36,1.06)


def engine_on_tower(m,fn,x,y,z):
    model=Mesh();fn(model,0,0,0)
    materials=list(model.slots)
    for f,mi in zip(model.f,model.mi):
        m.face([V((x,y,z))+model.v[k]*.55 for k in f],materials[mi])


def buttress(m,site,x,y,height,size):
    site.footing(m,x,y,size*1.18,.90)
    block(m,x,y,-.16,size*1.18,.90,height*.26,'fortress_stone')
    block(m,x,y+.055,height*.25-.16,size,.79,height*.47,'fortress_stone')
    block(m,x,y+.11,height*.72-.16,size*.83,.67,height*.28,'fortress_stone')
    for zz,f in ((height*.25-.19,1.23),(height*.72-.18,1.03),(height-.19,.92)):
        block(m,x,y+.025,zz,size*f,.91 if f>1 else .74,.16,'cutstone',True)


def ward_facade(m,site,col,n,spec):
    w,d,r,spring,rise,eave,_=spec; face=-d/2
    for side in (-1,1):
        for sign in (-1,1):
            x=sign*(w/2-(.94 if n==19 else .50))
            if n!=23:buttress(m,site,x,side*(d/2-(.43 if n==19 else .03)),eave*.78,.85 if n==19 else .64)
        # Deep cornice, corbels and parapet on both fronts.
        box(m,(0,side*(d/2+.08),eave-.26),(w+.22,.28,.35),'cutstone',top='powder')
        for i in range(int(w)+1):
            x=(i-int(w)/2)*.90
            block(m,x,side*(d/2+.10),eave-.67,.27,.36,.40,'mortar')
        for sign in (-1,1):
            for z in (1.0,2.05):
                x=sign*(r+(w/2-r)*.57)
                box(m,(x,side*(d/2+.045),z),((w/2-r)*.77,.11,.105),'cutstone')
    if n==23:
        for sign in (-1,1):
            corner_tower(m,site,sign*(w/2-.48),face+.48,9.05,False,True)
            corner_tower(m,site,sign*(w/2-.48),d/2-.53,9.67,True,False)
            standard(m,sign*4.19,face-.58,7.30,1.03,2.96)
            for dz in (0,1):
                x=sign*(2.40 if dz==0 else 2.65)
                pointed_window(m,x,face-.082,6.11 if dz==0 else 8.19,.81 if dz==0 else .71,1.42 if dz==0 else 1.61)
            # Large stone-based iron bowls stand just off the processional paving.
            x=sign*3.63;y=face-.69;site.footing(m,x,y,1.23,1.25)
            brazier(m,(x,y,.02),1.03);site.light(col,'23 • threshold beacon',x,y,1.93,255)
            for j in range(3):
                px=sign*(4.60-.23*j);py=face-.83
                beam(m,(px,py,.15),(px+sign*.11,py-.29,.79),.12,mat='iron_chain')
                tube(m,(px+sign*.11,py-.29,.79),(px+sign*.15,py-.38,1.13),.10,'strap',5,.008)
        for x in (-1.31,0,1.31):pointed_window(m,x,face-.09,8.00,.76,1.86)
        # A small heraldic boss above the keystone, clear of the raised grille.
        ring(m,(0,face-.24,6.96),(1,0,0),Z,.57,.57,.103,'cutstone',16)
        for side in (-1,1):beam(m,(0,face-.28,6.60),(side*.28,face-.28,7.12),.083,mat='gold')
        engine_on_tower(m,siege_silhouette,-(w/2-.48),face+.48,9.22)
        engine_on_tower(m,counterweight_engine,w/2-.48,face+.48,9.22)
    else:
        for sign in (-1,1):
            x=sign*(w/2-.91);standard(m,x,face-.52,eave-.88,.82,2.37)
            pointed_window(m,sign*(w/2-1.17),face-.13,2.47,.39,1.24,False)
            for j in range(3):
                block(m,sign*(w/2-.15),(-1+j)*d*.31,eave-.02,.55,.58,.48,cap=True)
        for x in (-1.05,0,1.05):pointed_window(m,x,face-.083,eave-1.93,.54,1.39)
        for sign in (-1,1):
            x=sign*(r+.60);y=face-(.45 if n==19 else .71)
            site.footing(m,x,y,.82,.83);brazier(m,(x,y,.01),.72)
            site.light(col,f'{n} • gate beacon',x,y,1.38,130)
    for sign in (-1,1):
        for j in (-1,1):
            x=sign*(r+.085);y=j*d*.24
            beam(m,(x,y,2.13),(x-sign*.23,y,2.58),.105,mat='iron_chain')
            tube(m,(x-sign*.23,y,2.5),(x-sign*.23,y,2.7),.10,'bronze',8,.21)
            flame(m,(x-sign*.23,y,2.69),.43)
            site.light(col,f'{n} • barrel wall torch',x-sign*.51,y,3.01,120)
    # Inlaid stone borders and cross-joints lie directly on the continuous junction mesh.
    for side in (-1,1):
        for j in range(12):
            y=-6.6+j*(d/2+7.0)/12
            box(m,(side*(r-.37),y,.008),(.125,(d/2+7.0)/12-.04,.016),'cutstone')


def wing(site,col,n,spec):
    width,depth,r,spring,rise,eave,roof_height=spec
    core=Mesh();barrel(core,site,width,depth,r,spring,rise,eave,.96 if n==19 else .12)
    ward_facade(core,site,col,n,spec)
    stone_and_iron(core,site,col,n,spec)
    names={24:'North lancet ward',23:'High command keep',19:'South domed bastion'}
    body=site.finish(core,col,f'{n} • {names[n]} / through vault')
    body['gate_road']=f'{n:02}_25';body['trifort_part']='vault';body['wing']=n
    body['front_y_m']=-depth/2-.275;body['rear_y_m']=depth/2+.275
    roof=Mesh()
    if n==19:
        dome(roof,width,depth,eave,roof_height)
    else:
        rw=width-(1.25 if n==23 else .16);rd=depth-(.96 if n==23 else .10)
        box(roof,(0,0,eave+.035),(width+.17,depth+.17,.17),'mortar',top='windcrust')
        roof_skin(roof,rw,rd,eave+.11,roof_height)
        slate_courses(roof,rw,rd,eave+.11,roof_height)
        top=eave+roof_height+.11
        tube(roof,(0,0,top),(0,0,top+.77),.085,'bronze',7,.025)
        if n==23:
            roof.face([(0,0,top+.70),(1.18,.06,top+.53),(.88,.04,top+.38),(1.18,.07,top+.23),(0,0,top+.29)],'red')
    ob=site.finish(roof,col,f'{n} • {names[n]} / roof')
    ob['trifort_part']='roof';ob['wing']=n
    for y in ((-depth/2+.37,depth/2-.37) if n==23 else ((-depth/2+.37,) if n==19 else ())):
        low=(4.13 if y<0 else 4.41) if n==23 else 3.62
        portcullis(site,col,body,r,low,spring+rise+.49,y)
    for child in body.children:
        child['trifort_part']='grille';child['wing']=n
    return body


def curtain(m,site,a,b,top_a,top_b,thickness):
    a,b=V((*a,0)),V((*b,0));along=(b-a).normalized();cross=Z.cross(along)
    length=(b-a).length;counts=max(2,round(length/.94))
    for i in range(counts):
        p=a.lerp(b,i/counts);q=a.lerp(b,(i+1)/counts)
        h=top_a+(top_b-top_a)*(i+.5)/counts
        foot=[p-cross*thickness/2,q-cross*thickness/2,q+cross*thickness/2,p+cross*thickness/2]
        low=min(-.43,min(site.ground(site.world(v.x,v.y).x,site.world(v.x,v.y).y)-site.origin.z-.45 for v in foot))
        bot=[v+Z*low for v in foot];cap=[v+Z*h for v in foot]
        for j in range(4):m.face([bot[j],bot[(j+1)%4],cap[(j+1)%4],cap[j]],'fortress_stone')
        m.face(cap,'powder')
        angle=math.atan2(along.y,along.x);mid=(p+q)/2
        block(m,mid.x,mid.y,h,length/counts*.64,thickness+.07,.69,cap=True,angle=angle)


def build_trifort(nodes,cols,ground):
    sites={n:Site(nodes[n],FORWARD,ground) for n in WINGS}
    for n,spec in WINGS.items():wing(sites[n],cols[n],n,spec)
    for n in (24,19):
        site=sites[n]; other=site.local(nodes[23]);sign=1 if other.x>0 else -1
        x1=sign*(WINGS[n][0]/2-.39);x2=other.x-sign*(WINGS[23][0]/2-.45)
        m=Mesh();height=6.82 if n==24 else 7.28
        # The deep curtain overlaps both stone solids, including below their differing floor levels.
        site.footing(m,(x1+x2)/2,0,abs(x2-x1),5.66)
        box(m,((x1+x2)/2,0,height/2),(abs(x2-x1),5.66,height),'fortress_stone',top='powder')
        for y in (-2.58,2.58):curtain(m,site,(x1,y),(x2,y),height+.06,height+.06,.57)
        ob=site.finish(m,cols[n],f'{n}–23 • bonded snowstone curtain')
        ob['trifort_part']='join';ob['wing']=n
        m=Mesh()
        points=([(-3.68,.72),(-6.30,1.02),(-9.0,2.57)] if n==24 else
                [(4.01,1.02),(5.40,2.76),(6.65,6.30)])
        curtain(m,site,points[0],points[1],5.58,4.47,1.34)
        curtain(m,site,points[1],points[2],4.47,3.5,1.33)
        ob=site.finish(m,cols[n],f'{n} • cliff abutment and wing wall')
        ob['trifort_part']='abutment';ob['wing']=n

def ice_tooth(m,p,h,width,rng):
    p=V(p);bend=V((rng.uniform(-.06,.06),rng.uniform(-.04,.04),0))*h
    shoulder=p+bend*.32-Z*h*.23
    tube(m,p,shoulder,width,'icicle_crystal',7,width*.83)
    tube(m,shoulder,p+bend*.68-Z*h*.72,width*.83,'icicle_crystal',7,width*.31)
    tube(m,p+bend*.68-Z*h*.72,p+bend-Z*h,width*.31,'icicle_crystal',7,.009)


def slate_courses(m,width,depth,z,h):
    rng=random.Random(int(width*220));w=width/2;d=depth/2
    corners=[V((-w,-d,z)),V((w,-d,z)),V((w,d,z)),V((-w,d,z))]
    near,far=V((0,-depth*.075,z+h)),V((0,depth*.075,z+h))
    for i,a in enumerate(corners):
        b=corners[(i+1)%4];l,r=((near,near),(near,far),(far,far),(far,near))[i]
        rows=round((a-l).length/.48)
        for j in range(rows-1):
            t=j/rows
            lo,hi=a.lerp(l,t),b.lerp(r,t)
            count=max(2,round((hi-lo).length/.54))
            for k in range(count):
                s0=(k+.025)/count;s1=(k+.98)/count
                x=lo.lerp(hi,s0);y=lo.lerp(hi,s1)
                xx=a.lerp(b,s0).lerp(l.lerp(r,s0),t+.71/rows)
                yy=a.lerp(b,s1).lerp(l.lerp(r,s1),t+.71/rows)
                lift=Z*rng.uniform(.045,.067)
                if rng.random()<.31:
                    m.face([x+lift,y+lift,yy+Z*.018,xx+Z*.018],
                           'windcrust' if rng.random()<.15 else 'slate_roof')
                    m.face([x,y,y+lift,x+lift],'mortar')
        for j in range(12):
            t=j/12;p=a.lerp(l,t)
            beam(m,p+Z*.095,a.lerp(l,(j+.93)/12)+Z*.095,.16,.15,'cutstone' if j%5==2 else 'slate_roof')
    for k in range(5):
        p=near.lerp(far,k/4)+Z*.09
        tube(m,p,p+Z*(.34 if k%2 else .48),.075,'iron_chain',7,.009)
    # A projecting stone dormer breaks the large central slate face.
    if width>8:
        for x in (-1.62,1.62):
            y=-depth*.29;floor=z+h*.22
            block(m,x,y,floor,1.12,.87,1.10,'fortress_stone')
            pointed_window(m,x,y-.45,floor+.06,.66,.94)
            for sg in (-1,1):
                m.face([(x+sg*.74,y-.59,floor+1.1),(x+sg*.74,y+.62,floor+1.1),
                        (x,y+.62,floor+1.76),(x,y-.60,floor+1.76)],'slate_roof')
                beam(m,(x+sg*.75,y-.59,floor+1.11),(x,y-.59,floor+1.76),.12,mat='windcrust')


def stone_and_iron(m,site,col,n,spec):
    w,d,r,spring,rise,eave,_=spec;rng=random.Random(4815+n)
    for sy in (-1,1):
        face=sy*d/2
        for sx in (-1,1):
            # Alternating long and short returns follow the two faces of each corner.
            for j in range(int((eave-.9)/.48)):
                long=j%2==0
                x=sx*(w/2-(.55 if n==19 else .31))
                block(m,x,face-sy*.15,j*.48+.05,.88 if long else .56,.74 if long else .92,.42,
                      'cutstone' if j%3 else 'fortress_stone',j%7==2)
            x=sx*(w/2-(.96 if n==19 else .56))
            for k in range(3):
                base=V((x,face+sy*(.70-.14*k),.85+1.56*k))
                if n==19 and sx==1 and sy==-1:base.y+=.92
                top=base-sy*V((0,.39,0))+Z*1.52
                beam(m,base,top,.63 if n==19 else .43,.53,'fortress_stone')
                block(m,x,base.y,base.z-.11,.77 if n==19 else .54,.69,.18,'cutstone',True)
        for j in range(math.floor(w*3.1)):
            x=-w*.48+j*.32
            ice_tooth(m,(x,face+sy*.23,eave-.27),rng.uniform(.22,.91),rng.uniform(.044,.125),rng)
        for j in range(round(w/.78)):
            x=-w*.43+j*.78
            block(m,x,face+sy*.15,eave-.88,.32,.33,.17,'cutstone')
            block(m,x,face+sy*.23,eave-.72,.44,.44,.22,'cutstone',j%3==0)
        # The central threshold is inset in the floor, below the pedestrian slab.
        for j in range(9):
            x=(j-4)*r*.205
            block(m,x,face,-.018,r*.196,.37,.021,'stone_step')
        for sg in (-1,1):
            x=sg*(r+.045)
            for dy in (.29,.49):
                box(m,(x,face-sy*dy,spring*.60),(.082,.078,spring*1.19),'iron_chain')
    for y in (-d*.32,d*.32):
        for s in (-1,1):
            x=s*(r-.045)
            box(m,(x,y,2.58),(.13,.31,.58),'iron_chain')
            for high in (2.39,2.74):
                tube(m,(x,y-.092,high),(x-s*.102,y-.092,high),.042,'bronze',8)
        # Raised diagonal rib pairs converge at small carved bosses on the soffit.
        for sign in (-1,1):
            last=None
            for j in range(12):
                t=j/11*math.pi*.5
                q=V((sign*(r+.005)*math.cos(t),y*(1-.56*math.sin(t)),spring+rise*math.sin(t)))
                if last is not None:beam(m,last,q,.095,.115,'cutstone')
                last=q
            tube(m,last-Z*.06,last+Z*.04,.16,'mortar',8)
    if n==24:
        x=-w*.52;y=-d*.17;z=eave-.93
        box(m,(x-.32,y,z),(1.51,2.33,.24),'cliff_timber',top='stone_step')
        for dy in (-.95,0,.95):
            beam(m,(x+.20,y+dy,z-1.09),(x-.98,y+dy,z-.12),.18,.21,'cliff_timber')
            beam(m,(x-.98,y+dy,z),(x-.98,y+dy,z+.98),.13,mat='iron_chain')
        for dz in (.49,.97):beam(m,(x-.98,y-1.04,z+dz),(x-.98,y+1.04,z+dz),.14,mat='cliff_timber')
        lantern(m,(x-.93,y-.97,z+.40),.74)
    if n!=23:return
    for sg in (-1,1):
        # Spires stand behind the two artillery galleries, leaving both silhouettes readable.
        for sy in (-1,1):
            x=sg*(w*.5-(.25 if sy<0 else 1.04));y=sy*(d*.5-1.18);z=9.0 if sy<0 else 9.78
            drumtop=z+(2.03 if sy<0 else 2.91);tip=drumtop+(3.12 if sy<0 else 3.86)
            tube(m,(x,y,z-.22),(x,y,drumtop),.73,'fortress_stone',10,.67)
            for level in (z+.28,drumtop-.37):
                tube(m,(x,y,level),(x,y,level+.12),.745,'cutstone',10,.73)
            pointed_window(m,x,y-.65,drumtop-1.32,.46,1.04)
            tube(m,(x,y,drumtop),(x,y,drumtop+.20),.93,'cutstone',10,.89)
            tube(m,(x,y,drumtop+.18),(x,y,tip),.91,'slate_roof',10,.030)
            for j in range(5):
                a=j*TAU/5;pt=V((x+.90*math.cos(a),y+.90*math.sin(a),drumtop+.20));point=V((x,y,tip))
                beam(m,pt,pt.lerp(point,.70),.05,mat='windcrust' if j%2 else 'mortar')
            tube(m,(x,y,tip-.03),(x,y,tip+.54),.084,'iron_chain',7,.006)
        for j in range(7):
            y=-d*.36+j*d*.12
            for x,z in ((sg*(w*.5-.15),eave+.03),(sg*(w*.5-.70),eave+.65)):
                block(m,x,y,z,.41,.51,.45,'fortress_stone',True)
    for j in range(12):
        x=(j-5.5)*.61;block(m,x,-d*.5+.10,eave+.04,.44,.42,.56,'fortress_stone',True)
    # Chamfered iron escutcheon with three swept horns and a diamond boss.
    y=-d/2-.34;z=7.02
    shield=[(-.62,.51),(.62,.51),(.53,-.18),(0,-.68),(-.53,-.18)]
    front=[V((x,y-.10,z+v)) for x,v in shield];back=[p+V((0,.13,0)) for p in front]
    m.face(front,'iron_chain')
    for i,p in enumerate(front):
        k=(i+1)%5;beam(m,p,front[k],.055,mat='bronze')
        m.face([p,front[k],back[k],back[i]],'strap')
    for side in (-1,1):
        for a,b in [((0,-.34),(.22,.12)),((.22,.12),(.41,.20)),((.41,.20),(.50,.44))]:
            beam(m,(side*a[0],y-.15,z+a[1]),(side*b[0],y-.15,z+b[1]),.075,.078,'gold')
    tube(m,(0,y-.15,z-.23),(0,y-.15,z+.41),.082,'bronze',5,.01)
