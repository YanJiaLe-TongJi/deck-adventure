"""Clip projecting rail and foundation faces out of the physical pedestrian clearance."""
import math
import numpy as np
from ch2_surface import bounds_tree,candidate_pairs
from ch2_coplanar import UNIT,clip,polygon_area,rewrite,triangles
from ch2_uv import values


def clearance_volumes(routes):
    planes=[];low=[];high=[]
    angles=np.arange(12)*math.tau/12
    rim=np.column_stack((np.cos(angles),np.sin(angles),np.zeros(len(angles))))
    for key,route in routes.items():
        if key not in ((2,5),(3,6),(6,11),(6,12),(8,3),(11,16),(14,15),(16,19),(18,21)):continue
        path=route['path'];count=math.ceil(path.length/.46)
        for i in range(count):
            s,t=path.length*i/count,path.length*(i+1)/count
            a=path.at(s);b=path.at(t);length=math.hypot(b.x-a.x,b.y-a.y)
            if length<.001:continue
            u=np.array([(b.x-a.x)/length,(b.y-a.y)/length,0]);v=np.array([-u[1],u[0],0.])
            # A rounded end covers the outside of a sharp turn. Butt-ended
            # prisms leave small triangular islands of rail in that corner.
            half=1.57 if key==(16,19) else 1.42
            axes=np.vstack((rim,v,-v))
            direction=np.vstack((axes,(0,0,1),(0,0,-1)))
            low_z=min(a.z,b.z)-.20;high_z=max(a.z,b.z)+2.09
            horizontal=half-np.minimum(axes@np.asarray(a),axes@np.asarray(b))
            offset=np.r_[horizontal,-low_z,high_z]
            planes.append(np.column_stack((direction,offset)))
            xy=np.array([a,b])[:,:2]
            low.append([*(xy.min(0)-half),low_z]);high.append([*(xy.max(0)+half),high_z])
    return np.asarray(planes),bounds_tree(np.asarray(low),np.asarray(high))


def trim_roadside(scene,routes):
    prism,tree=clearance_volumes(routes)
    altered=0
    for ob in list(scene.objects):
        if ob.type!='MESH' or not ob.data.polygons:continue
        role=ob.get('role')
        if (role not in ('bearing','fittings','rigging','cliff_foundation','zip_station') and
            not (ob.name.startswith(('Road finish.','Glacial cobbles.','Parapets.','Span rigging.',
                            'Granite • fluted escarpment','Frost-shattered rock fins')) or
                 any(s in ob.name for s in ('timber fascia, corbels','snow coping and timber rails',
                        'stranded ice sheets and frost fractures')) or
                 ob.name in ('18 • landmark fabric','20 • landmark fabric','12 • landmark fabric'))):continue
        q=triangles(ob.data,ob.matrix_world).astype('d')
        # The deck of a winch is a real raised walking plane; retain its
        # sleepers, stone access step and boards in the clearance model.
        enabled=np.ones(len(q),bool)
        if role=='bearing':
            # Keep the solid substrate immediately beneath the measured tread.
            # Recess projecting columns, knees and the vertical fascias.
            parent=values(ob.data.loop_triangles,'polygon_index',1,'i')
            enabled=~np.isin(parent,np.asarray(ob['bedding_faces']))
        if ob.name=='18 • landmark fabric':
            material=values(ob.data.loop_triangles,'material_index',1,'i')
            enabled=np.isin(material,[i for i,m in enumerate(ob.data.materials) if m.name not in
                ('frozen_falls','ice_edge','glacier_ice','ice_deep')])
        if role=='zip_station':
            base=next(o.location.z for o in ob.users_collection[0].objects if o.get('role')=='node_center')
            enabled=q[:,:,2].max(1)>base+.17
        active=np.flatnonzero(enabled);sub=q[active]
        if not len(sub):continue
        cuts={}
        for a,b in candidate_pairs(bounds_tree(sub.min(1),sub.max(1)),tree):
            d=np.einsum('nvc,nkc->nvk',sub[a],prism[b,:,:3])+prism[b,None,:,3]
            ok=(d.max(1)>1.e-6).all(1)
            for ai,values_ in zip(a[ok],d[ok]):
                limits=list(zip(values_[1]-values_[0],values_[2]-values_[0],values_[0]))
                inside=UNIT
                for line in limits:
                    inside=clip(inside,line)
                    if not inside:break
                if len(inside)>=3 and polygon_area(inside)>1.e-9:cuts.setdefault(active[ai],[]).append(limits)
        edits={}
        for idx,volumes in cuts.items():
            pieces=[UNIT]
            for limits in volumes:
                next_pieces=[]
                for polygon in pieces:
                    hit=polygon
                    for line in limits:
                        hit=clip(hit,line)
                        if not hit:break
                    if len(hit)<3 or polygon_area(hit)<1.e-10:
                        next_pieces.append(polygon);continue
                    rest=polygon
                    for line in limits:
                        outside=clip(rest,line,False)
                        if len(outside)>=3 and polygon_area(outside)>1.e-10:next_pieces.append(outside)
                        rest=clip(rest,line)
                        if not rest:break
                pieces=next_pieces
                if not pieces:break
            edits[idx]=[np.array((p[0],p[k],p[k+1])) for p in pieces for k in range(1,len(p)-1)]
        if edits:rewrite(ob,edits);altered+=len(edits)
    print('Dressed back',altered,'rail, curb and foundation triangles at walking height',flush=True)

