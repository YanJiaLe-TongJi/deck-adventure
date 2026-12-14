"""Run in background Blender with --python-exit-code 1 to inspect the packed editable models."""
import bpy
from mathutils import Vector
from pathlib import Path
root=Path(__file__).resolve().parents[2]
for filename,site in [('WaysideChapel','chapel'),('OrchardTerraces','orchard'),('EastOrchardGate','eastgate'),('StorehouseRow','store')]:
    bpy.ops.wm.open_mainfile(filepath=str(root/'Models'/(filename+'.blend')))
    sc=bpy.context.scene;assert sc['map_id']==site
    objects=[o for o in sc.objects if o.type=='MESH'];mats={m for ob in objects for m in ob.data.materials}
    images={n.image for m in mats if m.node_tree for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image}
    assert images and all(im.packed_file for im in images)
    assert all(n.interpolation=='Closest' for m in mats if m.node_tree for n in m.node_tree.nodes if n.type=='TEX_IMAGE')
    if site=='chapel':
        g=next(ob for ob in objects if 'paired lancets' in ob.name)
        for x,z,solid in [(0,1.10,False),(-.52,3.34,False),(.52,3.34,False),(0,4.54,False),(1.28,1.12,True),(0,3.33,True),(.58,4.44,True)]:
            for sign in (-1,1):
                p=Vector((44.20+x,-45.45+sign*1.28,-.42+z))
                assert g.ray_cast(g.matrix_world.inverted()@p,Vector((0,-sign,0)),distance=2.75)[0]==solid,(x,z,sign,solid)
    elif site=='orchard':
        branches=next(o for o in objects if 'branched trunks' in o.name)
        fruit=[m for m in branches.data.materials if 'apple_bough' in m.name];assert len(fruit)==3
        assert all('oak gateway' not in ob.name for ob in objects)
        assert any('stave basket' in ob.name for ob in objects)
    elif site=='eastgate':
        gate=next(o for o in objects if 'oak gateway' in o.name)
        for dx,z,solid in [(0,1.45,False),(-1.94,1.,True),(1.94,1.,True),(0,2.62,True)]:
            world=Vector((53.755+dx,-25.88,2.948+z))
            assert gate.ray_cast(gate.matrix_world.inverted()@world,Vector((0,1,0)),distance=2.60)[0]==solid,(dx,z,solid)
    else:
        for label in ['Three freight steps','stacked split-log ends','unfinished casks','ashlar ground storey','Eight slotted']:
            assert any(label in ob.name for ob in objects),label
        assert all(any(key in mat.name for mat in mats) for key in ['store_slate','log_end'])
    print('VERIFIED',filename,len(objects),'mesh groups,',len(images),'packed textures,',sum(len(o.data.polygons) for o in objects),'faces.')

