"""Sculpted two-bank massif, glacial channels, broken ice and snow-laden conifers."""
import math
import random
import numpy as np
from mathutils import Vector as V
from ch2_geometry import Mesh,Z,TAU,tube,beam
from ch2_routes import Path,bridge_part
from ch2_trifort_plan import FORWARD,RIGHT,WINGS


def blendstep(t):
    t=np.clip(t,0,1)
    return t*t*(3-2*t)


def project(x,y,p,q):
    dx,dy=q.x-p.x,q.y-p.y
    t=np.clip(((x-p.x)*dx+(y-p.y)*dy)/max(dx*dx+dy*dy,.00001),0,1)
    return np.hypot(x-p.x-dx*t,y-p.y-dy*t),p.z+(q.z-p.z)*t


def riverlines():
    return [(Path(points),w) for points,w in [
        ([(-54.3,-22.8,2.32),(-50,-26.25,2.14),(-45.0,-28.2,1.99),(-41.8,-31.7,1.85),
          (-39,-35.9,1.64),(-35.1,-34.25,1.59),(-32.55,-31.50,1.53),(-29,-31.15,1.48),
          (-26.13,-29.98,1.45),(-24.20,-27.25,1.41),(-21.95,-26.75,1.35),(-19.8,-25,1.27),
          (-16.85,-25.35,1.13),(-13.40,-27.20,.92),(-10.40,-27.30,.64),(-7.50,-28.85,.33),
          (-5.15,-30.05,-.02),(-3.45,-31.58,-.34),(-2.15,-34.15,-.73),(-2.0,-38.62,-1.14),
          (1.14,-42.95,-1.55),(6.9,-48,-2.04),(14,-52,-3.6),(20,-62,-4.7),(25,-80,-6.5)],2.12),
        ([(-26,27,7.3),(-29.9,24.7,6.5),(-34.4,20.1,6.1),(-34.4,14.2,5.85),(-32.4,9.4,5.62),
          (-31.7,3.8,5.37),(-32.2,-1.4,4.95),(-30.2,-7.7,4.25),(-28.4,-10.5,4.05),(-24.4,-13.2,3.8),
          (-20.1,-17.9,2.85),(-17.9,-21.8,2.17),(-19.8,-25,1.27)],1.72),
        ([(-26,49,20),(-29,42,19.6),(-29,36,18.9),(-27,30,17.5),(-26,26,16.0)],2.6),
        ([(-3,25,-52),(1,16,-57),(-2,1,-62),(2,-13,-65),(-1,-25,-71),(6,-38,-77)],3.7),
    ]]


class Land:
    def __init__(self,nodes,routes,plans,seed=7726):
        self.parcel_plans=plans;self.rng=random.Random(seed);self.nodes=nodes;self.routes=routes;self.rivers=riverlines()
        self.dx=1.22;self.x=np.arange(-106,112,self.dx);self.y=np.arange(-89,99,self.dx)
        X,Y=np.meshgrid(self.x,self.y);rng=np.random.default_rng(seed)
        noise=np.sin(X*.27+np.cos(Y*.28)*.8)+np.sin(Y*.47-X*.23)*.55+np.sin(X*.89+Y*.33)*.24
        east=np.interp(Y,[-89,-48,-36,-26,-12,2,15,25,45,99],[15,14,8,16,19,22,20,12,5,1])+2.0*np.sin(Y*.23)
        west=np.interp(Y,[-89,-49,-39,-30,-18,-1,12,18,27,99],[12,8,4,-4,-12,-17,-17,-11,1,-1])+1.9*np.sin(Y*.21)
        west_z=np.interp(Y,[-89,-48,-30,-18,5,22,36,55,76,99],[-7,-.6,.2,3.2,6.8,12.8,23.4,29,18,14])
        east_z=np.interp(Y,[-89,-46,-34,-22,0,14,26,42,58,76,99],[-13,-3,8,13,19,24,27,30,34,24,20])
        bed=-82+noise*2+3*np.cos(Y*.13)
        # Narrow transition bands create steep, broken vertical faces instead of smooth hills.
        wh=blendstep((west-X+noise*1.7+3.8)/5.5);eh=blendstep((X-east+noise*1.45+3.1)/4.7)
        H=bed+(west_z+noise*1.0-bed)*wh
        H=np.maximum(H,bed+(east_z+noise*1.03-bed)*eh)
        for shift,bench in ((10,-47),(6,-23),(2,-9)):
            ledge=blendstep((X-east+shift+noise*2.5+2)/3.5)
            H=np.maximum(H,bed+(bench+east_z*.43+noise*1.8-bed)*ledge)
        for shift,bench in ((9,-47),(4,-22)):
            ledge=blendstep((west-X+shift+noise*2+2)/3.6)
            H=np.maximum(H,bed+(bench+west_z*.6+noise-bed)*ledge)
        # Natural headwall closes the main gorge below the fortified saddle.
        head=blendstep((Y-19+np.sin(X*.24)*1.35)/9)
        saddle=np.interp(Y,[18,24,32,45,58,76,99],[4,15,24.8,29.6,33,20,16])+noise*.65
        H=np.maximum(H,bed+(saddle-bed)*head)
        shelf=blendstep((Y-18.8+1.25*np.sin(X*.19)+.42*noise)/3.2)
        crest=np.interp(X,[-60,-28,-4,20,45],[8,9.5,17.6,22.1,23.2])+noise*.85
        H=np.maximum(H,bed+(crest-bed)*shelf)
        # Side ridges and the long ledge behind the three blind arches.
        H+=blendstep((-X-49+noise*1.3)/9)*(9+7*np.sin(Y*.10)**2)
        H+=blendstep((X-32-noise*2)/4.1)*(3+3*np.cos(Y*.105)**2)
        H+=blendstep((Y-50+np.sin(X*.24)*2)/6.3)*(4+3*np.sin(X*.13)**2)
        # The outer watchman's needle and the slot crossed by the short suspension footbridge.
        slot=np.exp(-((X-41.5)/4.15)**4-((Y+18.8)/12.5)**4)
        H=H*(1-slot)+(bed+9)*slot
        # A natural rib carries the timber spur splitting from the main suspension span.
        spur=np.exp(-((X-12.4)/6.7)**4-((Y-14.5)/3.3)**4)
        H=np.maximum(H,bed+(19.2+noise*.6-bed)*spur)
        for cx,cy,wx,wy,h in [(-18.5,9.0,7.9,4.1,16.4),(18.0,4.35,5.3,3.4,19.1),
                                (34.4,2.6,7.4,2.55,24.0),(-48.5,7.7,6.2,3.5,8.4)]:
            mask=np.sqrt(((X-cx)/wx)**2+((Y-cy)/wy)**2)
            rockbank=blendstep((1.55-mask+noise*.06)/.56)
            H=np.maximum(H,bed+(h+.56*noise-bed)*rockbank)
        for paths,width in self.rivers:
            for p,q in zip(paths.p,paths.p[1:]):
                d,zz=project(X,Y,p,q);f=blendstep((width+2.6-d)/3.6)
                H=H*(1-f)+np.minimum(H,zz-1.4+.18*noise)*f
        self.roadxy=[]
        # The earthworks follow the surveyed approaches. Free spans retain the cut beneath them.
        cuts=np.full_like(H,1e4)
        for k,r in routes.items():
            path=r['path'];kind=r['kind']
            sample=[path.at(t) for t in np.linspace(0,path.length,max(3,math.ceil(path.length/1.8)+1))]
            self.roadxy.extend((p.x,p.y) for p in sample)
            for p,q in zip(sample,sample[1:]):
                mid=(p+q)*.5;free=bridge_part(k,mid) or (k==(8,3) and mid.x<4) or (kind=='viaduct' and k!=(8,3))
                d,zz=project(X,Y,p,q)
                if not free and kind not in ('wall','trestle'):
                    f=blendstep((5.6+.35*noise-d)/3.8)
                    H=np.maximum(H,(zz-.43+noise*.16)*f+H*(1-f))
                elif kind=='trestle':
                    side=path.side(path.length*.5)
                    if side.x<0:side=-side
                    ds,zs=project(X,Y,p+side*3.65,q+side*3.65);f=blendstep((5.1-ds)/2.9)
                    H=np.maximum(H,(zs-3.0+noise*.25)*f+H*(1-f))
                depth=.68 if not free else 5.2 if k in ((6,12),(12,7)) else 8.0
                if free and k in ((14,15),(15,11)):depth=15
                cuts=np.minimum(cuts,zz-depth+5.4*np.maximum(d-2.05,0)**2)
        # Register the traverses across each authored parcel as well as its outgoing roads.
        for key,route in routes.items():
            for n in key:
                points=[nodes[n]]+route.get('inside_apron',{}).get(n,[])+[route[n][0]]
                self.roadxy.extend((p.x,p.y) for p in points)
        H=np.minimum(H,cuts)
        # Excavate the actual gallery recesses, water outlets and two deep cave interiors.
        for cx,cy,wx,wy,base in [(48.3,51.9,5.7,4.7,31.79),(-50.2,9.1,3.0,2.8,6.65),(-47.7,37.5,5.0,4.2,24.56),
                                  (35.6,-1.42,6.17,3.05,20.45),(-26,26.25,5.95,1.6,7.05),
                                  (-26,24.8,5.85,2.35,6.60)]:
            mask=np.maximum(abs(X-cx)/wx,abs(Y-cy)/wy)
            f=blendstep((1.50-mask)/.32);H=H*(1-f)+np.minimum(H,base)*f
        # Socket both terminal curtain walls into granite. Keep the southern approach open.
        for n,offset,reach,rx,ry,height in ((24,-8.9,2.55,3.6,3.55,6.1),(19,6.64,6.24,2.45,2.65,6.0)):
            toe=nodes[n]+RIGHT*offset+FORWARD*reach
            radius=np.sqrt(((X-toe.x)/rx)**2+((Y-toe.y)/ry)**2)
            weight=blendstep((1.38-radius)/.88)
            H=np.maximum(H,np.minimum(cuts,H+(np.maximum(H,nodes[n].z+height+noise*.55)-H)*weight))
        for n, (width,depth,*_) in WINGS.items():
            c=nodes[n];xx=(X-c.x)*RIGHT.x+(Y-c.y)*RIGHT.y;yy=(X-c.x)*FORWARD.x+(Y-c.y)*FORWARD.y
            outside=np.maximum.reduce([abs(xx)-width/2-.24,yy-depth/2-1.28,-10.5-yy])
            weight=blendstep((1.38-outside)/1.38)
            H=H*(1-weight)+np.minimum(H,c.z-.58)*weight
        # A snow-loaded granite shoulder closes the slot behind the viaduct. Its toe
        # stops upstream of the bridge openings and dam outlets.
        shoulder=np.hypot((X+27.2)/6.7,(Y-46.1)/5.5)
        fill=blendstep((1.42-shoulder)/.54)
        crown=29.4+3.9*np.maximum(0,1-shoulder)+noise*.65
        H=np.maximum(H,H*(1-fill)+crown*fill)
        # Occupied ground of the retained camp and lookout.
        for cx,cy,wx,wy,elev in ((48.1,19.8,5.9,4.4,27.33),(54.05,-22.22,3.02,2.75,15.38)):
            yard=np.maximum(abs(X-cx)/wx,abs(Y-cy)/wy)
            bench=blendstep((1.25-yard)/.32)
            H=H*(1-bench)+np.minimum(elev+noise*.046,cuts)*bench
        from ch2_shores import grade_sites,carve_channels
        H=grade_sites(H,X,Y,noise,nodes,plans,routes)
        self.h=carve_channels(H,X,Y,self.rivers,noise,routes,plans)
        from ch2_shores import dam_stair
        foot,direction,count,depth,rise=dam_stair(routes)
        self.dam_flight=(foot,direction,count*depth+.48,rise/depth)
        along=(X-foot.x)*direction.x+(Y-foot.y)*direction.y
        across=abs((X-foot.x)*direction.y-(Y-foot.y)*direction.x)
        margin=np.maximum.reduce([across-1.22,-along-.75,along-count*depth-.65])
        limit=foot.z+np.clip(along,0,count*depth)*rise/depth-.21+np.maximum(margin,0)*1.9
        self.h=np.where(margin<2.1,np.minimum(self.h,limit),self.h)
        self.roadxy=np.array(self.roadxy+[(p.x,p.y) for p in nodes.values()])
        walk=[]
        for key,route in routes.items():
            a,b=key;interior=route.get('inside_apron',{})
            guide=Path([nodes[a]]+interior.get(a,[])+route['path'].p+list(reversed(interior.get(b,[])))+[nodes[b]])
            walk.extend(guide.at(s) for s in np.linspace(0,guide.length,math.ceil(guide.length/.40)+1))
        self.walk_samples=np.asarray(walk)
        ends=((nodes[11]+V((1.25,-4.85,1.82)),nodes[9]+V((-.75,-3.15,.66))),
              (nodes[16]+V((-2.1,5.35,1.82)),nodes[18]+V((2.55,-3.35,.66))))
        self.cables=np.array([a.lerp(b,i/160) for a,b in ends for i in range(161)])
        self.jitter=rng.random(H.shape)

    def ground(self,x,y):
        ix=(x-self.x[0])/self.dx;iy=(y-self.y[0])/self.dx
        i=max(0,min(len(self.x)-2,math.floor(ix)));j=max(0,min(len(self.y)-2,math.floor(iy)))
        a=np.clip(ix-i,0,1);b=np.clip(iy-j,0,1)
        h=self.h
        # Same diagonal as the terrain mesh, including vertical bearing queries.
        if b<=a:return float(h[j,i]*(1-a)+h[j,i+1]*(a-b)+h[j+1,i+1]*b)
        return float(h[j,i]*(1-b)+h[j+1,i+1]*a+h[j+1,i]*(b-a))

    def wet_bank(self,x,y,z):
        for path,w in self.rivers[:2]:
            for a,b in zip(path.p,path.p[1:]):
                dx,dy=b.x-a.x,b.y-a.y
                t=min(1,max(0,((x-a.x)*dx+(y-a.y)*dy)/(dx*dx+dy*dy)))
                if (x-a.x-t*dx)**2+(y-a.y-t*dy)**2<(w*1.48)**2 and z<a.z+t*(b.z-a.z)+.21:return True
        return False

    def road_distance(self,x,y):
        return float(np.sqrt(np.min((self.roadxy[:,0]-x)**2+(self.roadxy[:,1]-y)**2)))

    def room_for(self,p,radius,low,high):
        for points,margin,below,above in ((self.walk_samples,2.05,.35,2.35),(self.cables,.48,.6,.6)):
            close=(abs(points[:,0]-p.x)<radius+margin)&(abs(points[:,1]-p.y)<radius+margin)
            near=points[close]
            if len(near) and np.any((np.hypot(near[:,0]-p.x,near[:,1]-p.y)<radius+margin)&
                    (near[:,2]+above>low)&(near[:,2]-below<high)):return False
        return True

    def build(self,col):
        self.terrain_collection=col
        self.sculpt_massif(col)
        self.water(col);self.dress(col)
        from ch2_shores import dress_shoals
        dress_shoals(self,col)

    def sculpt_massif(self,col):
        import bpy
        from ch2_geometry import MATS
        # Subdivide the measured PL surface without smoothing or shrinking the cliff sockets.
        k=3;dy,dx=self.h.shape
        jj,ii=np.mgrid[0:(dy-1)*k+1,0:(dx-1)*k+1]/k
        ix=np.minimum(ii.astype(int),dx-2);iy=np.minimum(jj.astype(int),dy-2)
        a=ii-ix;b=jj-iy
        h=self.h
        z=np.where(b<=a,h[iy,ix]*(1-a)+h[iy,ix+1]*(a-b)+h[iy+1,ix+1]*b,
                   h[iy,ix]*(1-b)+h[iy+1,ix+1]*a+h[iy+1,ix]*(b-a))
        step=self.dx/k;x=self.x[0]+ii*self.dx;y=self.y[0]+jj*self.dx
        gy,gx=np.gradient(z,step);steep=np.hypot(gx,gy)
        relief=blendstep((steep-.79)/2.8)
        # Bearings, apron foundations and cable stations retain their measured surface.
        for px,py,pz in np.vstack((self.walk_samples[::2],self.cables[::3])):
            radius=5.6;cx=round((px-self.x[0])/step);cy=round((py-self.y[0])/step);rr=math.ceil(radius/step)
            patch=np.s_[max(0,cy-rr):cy+rr+1,max(0,cx-rr):cx+rr+1]
            distance=np.hypot(x[patch]-px,y[patch]-py)
            weight=blendstep((distance-3.12)/2.35)
            relief[patch]*=np.where(abs(z[patch]-pz)<6.0,weight,1.)
        for n in (19,23,24,25):
            p=self.nodes[n];relief*=blendstep((np.hypot(x-p.x,y-p.y)-9)/3)
        phase=(z+.63*np.sin(.64*x+.27*y)+.79*np.cos(.32*y-.15*x))/2.17
        seam=phase-np.floor(phase);lip=blendstep((seam-.12)/.20)*(1-blendstep((seam-.70)/.26))
        seam2=np.sin(.87*x+.41*y+z*.21)+.53*np.cos(.52*y-.45*x)
        protrusion=(.36*lip+.14*seam2-.12)*relief
        norm=np.maximum(steep,.10)
        xx=x-gx/norm*protrusion;yy=y-gy/norm*protrusion
        zz=z+relief*((.5-seam)*.58+.10*seam2)
        pts=np.stack((xx,yy,zz),axis=-1).reshape(-1,3)
        ny,nx=z.shape;corner=(np.arange(ny-1)[:,None]*nx+np.arange(nx-1)).ravel()
        faces=np.stack((corner,corner+1,corner+nx+1,corner,corner+nx+1,corner+nx+0),axis=1).reshape(-1,3)
        e1=pts[faces[:,1]]-pts[faces[:,0]];e2=pts[faces[:,2]]-pts[faces[:,0]]
        normals=np.cross(e1,e2);up=normals[:,2]/np.maximum(np.linalg.norm(normals,axis=1),1.e-10)
        c=pts[faces[:,0]];variation=.17*np.sin(.55*c[:,0]+.23*c[:,1])+.11*np.cos(.38*c[:,1]-.27*c[:,0])
        snow=up+variation*.48
        slots=np.select([snow>.78,snow>.60,snow>.43,(up<.25)&(variation<-.18)],[1,2,3,4],0).astype('i')
        name='Massif • terraced granite and snow pack';me=bpy.data.meshes.new(name)
        for material in ('cliff_granite','powder','windcrust','snow_shadow','rock_mid'):me.materials.append(MATS[material])
        me.vertices.add(len(pts));me.vertices.foreach_set('co',np.ascontiguousarray(pts,dtype='f').ravel())
        me.loops.add(faces.size);me.loops.foreach_set('vertex_index',np.ascontiguousarray(faces,dtype='i').ravel())
        me.polygons.add(len(faces));me.polygons.foreach_set('loop_start',np.arange(0,faces.size,3,dtype='i'))
        me.polygons.foreach_set('material_index',slots)
        me.polygons.foreach_set('use_smooth',np.asarray((up>.28)|(c[:,2]<-8),dtype=bool));me.update(calc_edges=True)
        ob=bpy.data.objects.new(name,me);col.objects.link(ob);ob['role']='terrain'

    def water(self,col):
        water=Mesh();ice=Mesh();r=self.rng
        from ch2_shores import meltwater
        meltwater(self,water,ice)
        for it,(path,w) in enumerate(self.rivers):
            if it<2:continue
            strips=9;N=math.ceil(path.length/.85);rows=[]
            for i in range(N+1):
                s=path.length*i/N;c=path.at(s);side=path.side(s)
                row=[]
                for j in range(strips+1):
                    q=c+side*((j/strips*2-1)*w*(1+.08*math.sin(s*.71)))
                    q.z+=.055*math.sin(j*2.7+i*1.4);row.append(q)
                rows.append(row)
            for a,b in zip(rows,rows[1:]):
                for j in range(strips):
                    quad=[a[j],b[j],b[j+1],a[j+1]]
                    if it==2:
                        # Clip the upstream reservoir at the rear of the three sluice barrels.
                        cut=self.nodes[18].y+5.70+1.32
                        pts=[]
                        for p,q in zip(quad[-1:]+quad[:-1],quad):
                            if (p.y>cut)!=(q.y>cut):pts.append(p.lerp(q,(cut-p.y)/(q.y-p.y)))
                            if q.y>cut:pts.append(q)
                        quad=pts
                    water.face(quad,'glacier_water')
            for _ in range(int(path.length*2.1)):
                s=r.uniform(.1,path.length-.1);p=path.at(s)+path.side(s)*r.uniform(-w*.94,w*.94);u=path.side(s).cross(Z)
                if self.ground(p.x,p.y)>p.z+.10 or (it==2 and p.y<self.nodes[18].y+9.0):continue
                length=r.uniform(.35,1.72);wid=r.uniform(.18,.69)
                if r.random()<.55 and it!=3:
                    ice_raft(ice,p+Z*.035,length,wid,r.uniform(.14,.41),r)
                else:
                    q=p+Z*.107;v=Z.cross(u);water.face([q-u*length,q-u*.42*length+v*.09,q+u*length+v*.15,q+u*.31*length-v*.045],'foam')
        water.object('Glacier • four current channels and foam',col,role='water');ice.object('Broken pack ice • floating rafts',col)

    def dress(self,col):
        # These four previously approved scatter meshes preserve the exact trees, cable-side
        # cliff details, cavern crown and distant skyline outside the edited summit parcel.
        import bpy, bmesh
        from ch2_geometry import accepted_scenery
        for mesh in accepted_scenery():
            if mesh.name.startswith('Three receding'):
                winter_ranges(col)
                continue
            if mesh.name.startswith('Wind-pruned'):
                dense_forest(self,col,mesh)
                continue
            if mesh.name.startswith(('Frost-shattered','Wind-pruned')):
                bm=bmesh.new();bm.from_mesh(mesh)
                foot,along,length,grade=self.dam_flight
                across=Z.cross(along)
                def in_stair_neighbourhood(p):
                    return abs((p-foot).dot(across))<5 and -4<(p-foot).dot(along)<length+4
                candidates=[v for v in bm.verts if (16<v.co.x<46 and 18<v.co.y<57) or in_stair_neighbourhood(v.co)]
                seen=set();remove=[]
                for vertex in candidates:
                    if vertex in seen:continue
                    island=[];stack=[vertex];seen.add(vertex)
                    while stack:
                        v=stack.pop();island.append(v)
                        for edge in v.link_edges:
                            other=edge.other_vert(v)
                            if other not in seen:seen.add(other);stack.append(other)
                    mid=sum((v.co for v in island),V((0,0,0)))/len(island)
                    if in_stair_neighbourhood(mid):
                        # Remove the whole loose erratic when its bounds project into the maintained stair.
                        # A cut through an ice-covered fin would leave a visible open rock shell.
                        alongs=[(v.co-foot).dot(along) for v in island]
                        sides=[(v.co-foot).dot(across) for v in island]
                        levels=[v.co.z-foot.z-min(length-.48,max(0,s))*grade for v,s in zip(island,alongs)]
                        if (max(alongs)>-.45 and min(alongs)<length+.35 and max(sides)>-1.12 and min(sides)<1.12
                                and max(levels)>-.24 and min(levels)<2.1):remove.extend(island)
                        continue
                    if mid.x>39 and mid.y>49.3:continue
                    in_keep=any(abs((mid-c).dot(RIGHT))<WINGS[k][0]*.5+1.65 and
                                -11.3<(mid-c).dot(FORWARD)<WINGS[k][1]*.5+1.2
                                for k,c in self.nodes.items() if k in WINGS)
                    if in_keep or self.road_distance(mid.x,mid.y)<3.10:remove.extend(island)
                bmesh.ops.delete(bm,geom=remove,context='VERTS');bm.to_mesh(mesh);bm.free()
            ob=bpy.data.objects.new(mesh.name,mesh);col.objects.link(ob)
            if mesh.name.startswith('Granite'):ob['role']='rock_ribs'
        seal=Mesh();sr=random.Random(421)
        for x,y,w,d,h in [(-31.0,44.2,2.15,2.55,3.8),(-28.2,43.3,2.35,2.33,3.1),
                           (-25.4,44.1,2.55,2.20,3.65),(-23.3,45.6,2.10,2.55,3.35)]:
            rock(seal,V((x,y,self.ground(x,y)-h*.73)),(w,d,h),sr)
        seal.object('21 • snowbound headwall behind viaduct',col,role='background_repair')
        cliff_courses(self,col)
        gorge_mist(col)


def ice_raft(m,p,length,width,height,r):
    """An undercut floe with a wind-scoured lid and two forked fractures in its snow."""
    n=r.randrange(7,12);angle=r.random()*TAU
    along=V((math.cos(angle),math.sin(angle),0));cross=Z.cross(along)
    rim=[]
    for j in range(n):
        a=(j+r.uniform(-.19,.19))*TAU/n
        rim.append(along*length*math.cos(a)*r.uniform(.74,1.0)+cross*width*math.sin(a)*r.uniform(.75,1.08))
    foot=[p+d*.74-Z*height*.23 for d in rim]
    lip=[p+d+Z*height*r.uniform(.38,.53) for d in rim]
    edge=[p+d*r.uniform(.77,.91)+Z*height*r.uniform(.81,1.02) for d in rim]
    center=p+Z*height*.98
    for i in range(n):
        j=(i+1)%n
        m.face([foot[i],foot[j],lip[j],lip[i]],'glacier_ice')
        m.face([lip[i],lip[j],edge[j],edge[i]],'icicle_crystal' if i%3 else 'ice_deep')
        m.face([edge[i],edge[j],center],'snow_drift' if i%4 else 'glacier_ice')
    for i in (1,n//2):
        a=edge[i]+Z*.009;b=a.lerp(center,.52)+cross*.034+Z*.006;c=center.lerp(edge[(i+2)%n],.21)+Z*.012
        m.face([a,b+cross*.020,c,b-cross*.014],'ice_deep')
        m.face([b,b+cross*.014,c,c+cross*.014],'ice_edge')


def rock(m,p,scale,r,side='cliff_granite',top='powder',ice=False):
    p=V(p);w,d,h=scale;n=r.choice((5,6,7));phase=r.random()*TAU
    xy=[(math.cos(phase+i*TAU/n)*w*r.uniform(.74,1.10),math.sin(phase+i*TAU/n)*d*r.uniform(.76,1.12)) for i in range(n)]
    lo=[p+V((x*.86,y*.86,-h*.16)) for x,y in xy]
    mid=[p+V((x,y,h*r.uniform(.50,.75))) for x,y in xy]
    crown=[p+V((x*.79+w*.09,y*.79,h*r.uniform(.88,1.04))) for x,y in xy]
    center=p+V((w*.1,-d*.08,h*1.045))
    for j in range(n):
        k=(j+1)%n;m.face([lo[j],lo[k],mid[k],mid[j]],'ice_deep' if ice and j%3==0 else side)
        m.face([mid[j],mid[k],crown[k],crown[j]],'ice_edge' if ice else 'windcrust' if j%3==0 else side)
        m.face([crown[j],crown[k],center],top if j%4 else 'glacier_ice' if ice else 'windcrust')
    m.face(lo[::-1],side)


def fir(m,p,h,r):
    tube(m,p,p+Z*h*.93,h*.047,'cliff_timber',6,.035)
    phase=r.random()*TAU
    for level in range(5):
        t=level/5;base=h*(.14+.16*level);rad=h*(.25*(1-t)+.025);n=9
        top=p+V((t*h*.065,0,base+h*(.33-.11*t)))
        for j in range(n):
            a=phase+j*TAU/n+level*.49;dr=V((math.cos(a),math.sin(a),0));side=Z.cross(dr)
            root=p+V((t*h*.065,0,base+h*.11));tip=root+dr*rad*r.uniform(.74,1.25)-Z*h*r.uniform(.075,.142)
            l=root+dr*rad*.48-side*rad*.29;rr=root+dr*rad*.48+side*rad*.29
            m.face([l,tip,rr,root-Z*h*.044],'needles' if j%3 else 'spruce')
            m.face([l,top,rr],'spruce')
            m.face([l,tip+Z*.035,top],'firlight' if j%3 else 'needles')
            m.face([tip+Z*.035,rr,top],'needles')
            cap=tip.lerp(top,r.uniform(.12,.43))+Z*.022
            if (j+level)%5:
                m.face([l+Z*.028,cap,top+Z*.022],'windcrust')
                m.face([cap,rr+Z*.033,top+Z*.022],'powder')


def alpine_range(m,y,base,r,layer):
    # A continuous ridgeline with cirques, staggered saddles and fluted faces.
    phase=layer*23.1;rows=[]
    for j in range(13):
        t=j/12;row=[]
        for i in range(202):
            x=-162+1.62*i
            xx=x+phase+2.8*math.sin(t*3.9+x*.074)
            relief=(14+5.8*math.sin(xx*.064)+4.1*math.cos(xx*.148)+2.3*math.sin(xx*.27)+1.15*math.sin(xx*.67))
            channels=abs(math.sin(xx*.31+t*2.0))+abs(math.cos(xx*.16-t*2.7))
            z=base+relief*(.12+.88*t)+channels*(1-t)*2.6+r.uniform(-.34,.34)
            row.append(V((x+r.uniform(-.35,.35),y-20+t*22+2.6*math.sin(x*.092+t),z)))
        rows.append(row)
    for j,(lo,hi) in enumerate(zip(rows,rows[1:])):
        for i in range(len(lo)-1):
            for tri in ((lo[i],lo[i+1],hi[i+1]),(lo[i],hi[i+1],hi[i])):
                n=(tri[1]-tri[0]).cross(tri[2]-tri[0]).normalized()
                snow=n.z>.62 and (n.x<.27 or j>9)
                m.face(tri,'farsnow' if snow else 'farblue' if layer<2 else 'midblue')



def ledge(m,c,along,out,width,depth,height,r):
    """A broken bedding plane, undercut nose, frost seam and wind-loaded cap."""
    count=max(4,round(width/.82))
    rows=[[] for _ in range(5)]
    for i in range(count+1):
        t=i/count
        end=min(1,.30+4*t,.30+4*(1-t))
        axis=c+along*((t-.5)*width)
        w=depth*end*(.89+.16*r.random())
        jitter=.11*height*math.sin(t*5+.4)+r.uniform(-.055,.055)
        for j,(offset,z) in enumerate(((-.60,-.77),(.44,-.64),(1,-.19),(.91,.05),(-.55,.21))):
            rows[j].append(axis+out*w*offset+Z*(height*z+jitter))
    for j in range(4):
        for i in range(count):
            mat='snow_drift' if j==3 else 'windcrust' if j==2 and i%5!=1 else 'cliff_granite'
            m.face([rows[j][i],rows[j][i+1],rows[j+1][i+1],rows[j+1][i]],mat)
    for i in (0,count):m.face([row[i] for row in rows],'cliff_granite')


def cliff_courses(land,col):
    r=random.Random(44602)
    layers=Mesh();talus=Mesh()
    # Work in contour space so bedding stays horizontal across even the sheerest headwalls.
    for _ in range(8400):
        x=r.uniform(-65,67);y=r.uniform(-52,64);g=land.ground(x,y)
        gx=land.ground(x+.47,y)-land.ground(x-.47,y)
        gy=land.ground(x,y+.47)-land.ground(x,y-.47)
        slope=math.hypot(gx,gy)
        if slope<1.22 or g< -76:continue
        out=V((-gx,-gy,0)).normalized();along=Z.cross(out)
        width=r.uniform(1.3,4.6);depth=r.uniform(.29,.93);h=r.uniform(.37,1.13)
        c=V((x,y,g))
        if not land.room_for(c,width*.57+depth,g-h*2,g+h*.6):continue
        ledge(layers,c,along,out,width,depth,h,r)
        if slope>3.4 and r.random()<.64:
            ledge(layers,c-out*.22-Z*h*.86,along,out,width*r.uniform(.74,1.05),depth*.9,h*.69,r)
    layers.object('Escarpment • horizontal granite beds, recessed seams and snow lips',col,polish_obstacle=True)
    # Place fallen blocks at real bearings and in fans against the wall sockets.
    sockets=[]
    for key,rt in land.routes.items():
        path=rt['path']
        if rt['kind'] not in ('trestle','viaduct','wall','suspension'):continue
        for s in np.arange(.4,path.length,3.2):
            p=path.at(s);side=path.side(s)
            for sg in (-1,1):sockets.append(p+side*sg*(rt['w']/2+.49))
    for n in (7,8,11,17,18,19,20,21,22,23,24,25):
        p=land.nodes[n]
        for a in np.linspace(0,TAU,28,endpoint=False):
            sockets.append(p+V((math.cos(a)*5.2,math.sin(a)*4.4,0)))
    for p in sockets:
        for _ in range(4):
            x=p.x+r.uniform(-1.35,1.35);y=p.y+r.uniform(-1.20,1.20);g=land.ground(x,y)
            radius=r.uniform(.16,.82)*(1.35 if r.random()<.14 else 1)
            c=V((x,y,g-.22*radius))
            if not land.room_for(c,radius*1.14,g-.35,g+radius*1.02):continue
            rock(talus,c,(radius,radius*r.uniform(.63,1.1),radius*r.uniform(.53,1.02)),r,'cliff_granite','snow_drift')
    talus.object('Foundations • talus fans at curtain walls, bridge bearings and trestle feet',col,polish_obstacle=True)


def fir_boughs(m,p,h,r):
    turn=r.random()*TAU;lean=V((.035*h*r.uniform(-1,1),.029*h*r.uniform(-1,1),0))
    def trunk(t):return p+Z*(h*t)+lean*t
    tube(m,trunk(-.095),trunk(.91),h*.032,'cliff_timber',7,.025)
    for j in range(4):
        a=turn+j*TAU/4
        toe=p+V((math.cos(a)*h*.13,math.sin(a)*h*.13,-h*.05))
        beam(m,trunk(.085),toe,h*.032,h*.04)
    for j in range(8):
        f=j/8
        top=.205+f*.80
        radius=h*(.217*(1-f)**.79+.010)
        count=8 if j<4 else 7 if j<6 else 5
        for i in range(count):
            a=turn+i*TAU/count+j*2.21+r.uniform(-.16,.16)
            axis=V((math.cos(a),math.sin(a),0));side=Z.cross(axis)
            length=radius*r.uniform(.81,1.16);w=length*r.uniform(.21,.31)
            root=trunk(top)+Z*h*r.uniform(-.021,.018)
            elbow=root+axis*length*.52-Z*length*.29
            tip=root+axis*length-Z*length*r.uniform(.61,.79)
            if j<3 and i%2==0:beam(m,root,tip,h*.012,mat='cliff_timber')
            a1=elbow+side*w;a2=elbow-side*w
            mid=elbow+Z*length*.095
            m.face([root,a2,tip,a1],'spruce')
            # Separate overlapping sprays build a serrated skirt beneath each snowy bough.
            for k,sg in ((.40,-1),(.53,1),(.72,-1),(.82,1)):
                foot=root.lerp(tip,k)+side*sg*w*(1.28-.57*k)-Z*length*.12
                fork=root.lerp(tip,k-.18)
                m.face([fork,foot+side*w*.28,foot+axis*length*.17-Z*length*.19,
                        foot-side*w*.27,root.lerp(tip,k+.15)],'pine_foliage')
            m.face([a2,mid,tip],'firlight')
            m.face([mid,a1,tip],'needles')
            # Accumulation has a convex spine, broken margins and an exposed lower spray.
            snowtip=mid.lerp(tip,r.uniform(.49,.88))
            left=a2.lerp(mid,r.uniform(.09,.38))+Z*length*.044
            right=a1.lerp(mid,r.uniform(.09,.40))+Z*length*.044
            ridge=mid+Z*length*.17
            crown=root+Z*length*.12
            m.face([crown,left,ridge],'snow_shadow')
            m.face([left,snowtip,ridge],'windcrust')
            m.face([ridge,snowtip,right],'snow_drift')
            m.face([right,crown,ridge],'powder')
    tube(m,trunk(.90),trunk(1.04),h*.036,'snow_drift',6,.005)


def dense_forest(land,col,original):
    r=random.Random(202615); trees=Mesh();count=0
    # The accepted mesh has one six-sided, capped trunk per tree. Preserve its planted position.
    wood=original.materials.find('cliff_timber')
    for face in original.polygons:
        if face.material_index!=wood or len(face.vertices)!=6 or face.normal.z>-.98:continue
        top=original.polygons[face.index+1]
        p=face.center.copy();h=(top.center.z-p.z)/.93
        if h<.38:continue
        if not land.room_for(p,h*.225,p.z-.1,p.z+h*1.04):continue
        g=land.ground(p.x,p.y)
        if land.wet_bank(p.x,p.y,g):continue
        if abs(g-p.z)<1.5 or (p.x<3 and p.y<27):p.z=g-.07
        if not land.room_for(p,h*.225,p.z-.1,p.z+h*1.04):continue
        fir_boughs(trees,p,h,r);count+=1
    for cx,cy in ((-53,-18),(-52,1),(-52,20),(-43,44),(-34,49),(-22,53),(9,57),
                  (36,62),(51,60),(65,39),(61,24),(62,4),(43,-38)):
        for j in range(16):
            x=cx+r.gauss(0,2.8);y=cy+r.gauss(0,2.1);g=land.ground(x,y);h=r.uniform(2.55,5.12)
            p=V((x,y,g-.075))
            if abs(land.ground(x+.44,y)-g)+abs(land.ground(x,y+.44)-g)>.72:continue
            if land.wet_bank(x,y,g) or not land.room_for(p,h*.26,g-.2,g+h*1.1):continue
            fir_boughs(trees,p,h,r);count+=1
    ob=trees.object('Silver fir grove • layered boughs, cutout needle sprays and rooted trunks',col,polish_obstacle=True)
    ob['tree_count']=count


def winter_ranges(col):
    """Sculpted cirques along the north horizon and both banks, with exposed rock between cornices."""
    from ch2_geometry import MATS,rgb
    # Interpolated deposition on continuous distant massifs keeps the receding rock faces
    # atmospheric. The same metric granite painting still supplies the fine bedrock marks.
    ridge=MATS['cliff_granite'].copy();ridge.name='Alpine cirques • aerial snow and granite'
    nt=ridge.node_tree;shader=nt.nodes.get('Principled BSDF');tile=nt.nodes.get('Image Texture')
    attr=nt.nodes.new('ShaderNodeAttribute');attr.attribute_name='alpine_snow'
    color=nt.nodes.new('ShaderNodeValToRGB');color.color_ramp.interpolation='EASE'
    color.color_ramp.elements[0].color=rgb('697e94');color.color_ramp.elements[1].color=rgb('bacbd5')
    e=color.color_ramp.elements.new(.41);e.color=rgb('859aae')
    e=color.color_ramp.elements.new(.73);e.color=rgb('a7bbc8')
    nt.links.new(attr.outputs['Fac'],color.inputs[0])
    wash=nt.nodes.new('ShaderNodeMixRGB');wash.blend_type='MULTIPLY';wash.inputs[0].default_value=.14
    nt.links.new(color.outputs[0],wash.inputs[1]);nt.links.new(tile.outputs['Color'],wash.inputs[2])
    nt.links.new(wash.outputs[0],shader.inputs['Base Color']);MATS['alpine_range']=ridge
    for layer,(label,fwd,side,dist,base,depth,height) in enumerate((
        ('north near',(0,1,0),(1,0,0),72,13,34,31),('north far',(0,1,0),(1,0,0),108,24,46,39),
        ('west',(-1,0,0),(0,1,0),77,3,36,32),('east',(1,0,0),(0,1,0),86,16,40,27))):
        r=random.Random(6415+layer);m=Mesh();fwd,side=V(fwd),V(side)
        peaks=[(t+r.uniform(-5,5),r.uniform(8,20),r.uniform(.48,1.12)) for t in range(-185,187,14)]
        rows=[]
        for j in range(36):
            t=j/35;row=[]
            for i in range(365):
                x=-182+i
                axis=x+3.4*math.sin(t*3.1+x*.058+layer)+.94*math.sin(t*5.7-x*.14)
                ridge=max(amp*max(0,1-abs(axis-center)/w)**.85 for center,w,amp in peaks)
                cirque=abs(math.sin(x*.115+t*2.8))**.7
                bed=math.sin(x*.22+t*1.6)*.98+math.cos(x*.087-t)*1.1
                rock_rib=.72*math.sin(x*.58+t*3.7)+.41*math.cos(x*.84-t*3)
                z=base+height*(.18+.69*ridge+.20*cirque)*t**.85+bed+rock_rib*t+.21*math.sin(j*1.83+x*.26)
                plan=dist+depth*t+3.6*math.sin(x*.088+t*1.2)+1.34*math.cos(x*.24-t*2)+.19*math.sin(z*2)
                row.append(side*x+fwd*plan+Z*z)
            rows.append(row)
        for j,(lo,hi) in enumerate(zip(rows,rows[1:])):
            for i in range(len(lo)-1):
                m.face([lo[i],lo[i+1],hi[i+1],hi[i]],'alpine_range')
        ob=m.object('Alpine skyline • '+label,col)
        for p in ob.data.polygons:p.use_smooth=True
        att=ob.data.attributes.new('alpine_snow','FLOAT','POINT')
        for v in ob.data.vertices:
            xx=v.co.dot(side);yy=v.co.dot(fwd)
            streak=.16*math.sin(.38*xx+.19*yy)+.11*math.cos(.61*xx-.20*yy)+.05*math.sin(xx*1.18)
            facing=abs(v.normal.z)
            att.data[v.index].value=min(1,max(0,(facing-.42)*1.85+.20+streak+.095*math.sin(v.co.z*.7+xx*.13)))


def gorge_mist(col):
    # Vertical fading is painted on the vertices, independently of the repeatable microtexture.
    r=random.Random(9044)
    for i,(z,x0,heading) in enumerate(((-9,-.6,-.12),(-23,2,.16),(-39,-1,-.20),(-55,1.8,.09))):
        m=Mesh();rows=[]
        for j in range(11):
            row=[]
            for k in range(35):
                t=k/34;u=j/10;y=-32+52*t
                x=x0+(u-.5)*(13.6+3.2*math.sin(t*6+i))+heading*y+1.22*math.sin(7*t+i)
                row.append(V((x,y,z+1.30*math.sin(4.8*t+2.5*u+i)+.8*math.sin(u*5-t*3))))
            rows.append(row)
        for j,(a,b) in enumerate(zip(rows,rows[1:])):
            for k in range(34):m.face([a[k],a[k+1],b[k+1],b[k]],'mist_ribbon')
        ob=m.object(f'Inversion {i+1} • ice fog at {z} m',col,polish_obstacle=True)
        att=ob.data.attributes.new('mist_opacity','FLOAT','POINT')
        for v in ob.data.vertices:
            k=round((v.co.y+32)/52*34);t=k/34
            j=min(range(11),key=lambda q:abs(rows[q][k].x-v.co.x))
            fade=(max(0,math.sin(math.pi*j/10))*max(0,math.sin(math.pi*t)))**.78
            att.data[v.index].value=fade*(.63+.13*r.random())
        ob['mist_layer']=i+1

def bearing_rubble(scene,land,col):
    """Follow actual timber/masonry edges through the terrain to find the rooted end of a bearing."""
    import bpy
    r=random.Random(230645);debris=Mesh();occupied=set();seated=0
    bpy.context.view_layer.update()
    for ob in sorted(scene.objects,key=lambda obj:obj.name):
        if ob.type!='MESH' or not (ob.get('role')=='bearing' or ob.get('fortification_new') or ob.get('role')=='zip_station'):continue
        mesh=ob.data;xyz=np.empty(len(mesh.vertices)*3,dtype='f');mesh.vertices.foreach_get('co',xyz)
        matrix=np.asarray(ob.matrix_world)
        xyz=xyz.reshape(-1,3)@matrix[:3,:3].T+matrix[:3,3]
        index=np.empty(len(mesh.edges)*2,dtype='i');mesh.edges.foreach_get('vertices',index)
        # calc_edges can enumerate the same mesh in a different order at different
        # Blender thread counts. Always visit physical contacts in vertex-pair order.
        pairs=np.sort(index.reshape(-1,2),axis=1)
        order=np.lexsort((pairs[:,1],pairs[:,0]))
        a,b=xyz[pairs[order]].transpose(1,0,2)
        vertical=abs(b[:,2]-a[:,2])
        pick=(vertical>.72)&(np.linalg.norm(b[:,:2]-a[:,:2],axis=1)<vertical*1.75)
        for p,q in zip(a[pick],b[pick]):
            if p[2]>q[2]:p,q=q,p
            lo=p[2]-land.ground(p[0],p[1]);hi=q[2]-land.ground(q[0],q[1])
            if not lo<.16<hi or hi-lo<.25:continue
            contact=p+(q-p)*np.clip(-lo/(hi-lo),0,1)
            token=tuple(np.floor(contact[:2]/1.15).astype(int))
            if token in occupied:continue
            occupied.add(token)
            cluster=False
            for j in range(5):
                angle=TAU*j/5+r.uniform(-.25,.25);off=r.uniform(.43,.85)
                x,y=contact[:2]+off*np.array([math.cos(angle),math.sin(angle)])
                z=land.ground(x,y);rad=r.uniform(.19,.41);toe=V((x,y,z-rad*.19))
                if abs(z-contact[2])>1.65 or not land.room_for(toe,rad*1.14,z-.2,z+rad*.9):continue
                rock(debris,toe,(rad,rad*.82,rad*.72),r,'cliff_granite','snow_drift')
                cluster=True
            seated+=int(cluster)
    ob=debris.object('Bearing sockets • snow-set rubble around embedded timbers and masonry',col,polish_obstacle=True)
    if ob:ob['grounded_contact_clusters']=seated
