"""Inspect all 25 editable Blender files, their packed images, and the northern masonry openings."""
from pathlib import Path
import json,sys
import bpy
from mathutils import Vector
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'Source/layout'))
from layout import ORDER,NAMES
official=json.loads((root/'Source/layout/chapter-one.json').read_text('utf-8-sig'))
live=json.loads((root/'Assets/chapter.json').read_text('utf8'))
def edges(m):return {frozenset((e['a'],e['b'])) for e in m['edges']}
assert len(ORDER)==len(live['nodes'])==len(official['nodes'])==25
ids={n['id'] for n in live['nodes']};assert ids==set(ORDER)=={n['id'] for n in official['nodes']}
assert edges(live)==edges(official) and len(edges(live))==36
for node in live['nodes']:
    neighbours={next(iter(edge-{node['id']})) for edge in edges(official) if node['id'] in edge}
    assert {p['to'] for p in node['ports']}==neighbours and all(len(p['route'])>=2 for p in node['ports'])
assert {p.stem for p in (root/'Models').glob('*.blend')}==set(NAMES.values())
for site in ORDER:
    bpy.ops.wm.open_mainfile(filepath=str(root/'Models'/(NAMES[site]+'.blend')))
    scene=bpy.context.scene;obs=[o for o in scene.objects if o.type=='MESH']
    assert scene['map_id']==site and scene.camera and obs
    mats={m for o in obs for m in o.data.materials if m};nodes=[n for m in mats if m.node_tree for n in m.node_tree.nodes if n.type=='TEX_IMAGE']
    assert nodes and all(n.image and n.image.packed_file and n.interpolation=='Closest' for n in nodes)
    def ray(ob,origin,direction,distance):
        inv=ob.matrix_world.inverted()
        return ob.ray_cast(inv@Vector(origin),inv.to_3x3()@Vector(direction),distance=distance)[0]
    if site=='viaduct':
        masonry=next(o for o in obs if 'open vaulted spans' in o.name)
        for x in (2.60,9.0,15.40):
            for side in (-1,1):
                assert not ray(masonry,(x,32.98+side*3.57,1.54),(0,-side,0),7.16),(x,'closed vault')
                assert ray(masonry,(x,32.98+side*3.57,4.08),(0,-side,0),7.16),(x,'missing spandrel')
        for x in (5.8,12.2):
            assert ray(masonry,(x,28.45,-.20),(0,1,0),8.),(x,'missing cutwater')
    elif site=='northgate':
        gate=next(o for o in obs if 'Square masonry towers' in o.name)
        for side in (-1,1):
            for x,z,solid in [(-6.75,6.50,False),(-10.10,6.72,True),(-3.40,7.96,True),(-6.75,9.14,True)]:
                assert ray(gate,(x,49.49+side*2.43,z),(0,-side,0),4.88)==solid,(x,z,side)
    elif site=='falls':
        cascade=next(o for o in obs if 'Two water curtains' in o.name)
        assert any('cascade' in m.name for m in cascade.data.materials)
        for x,y,z in [(16.12,57.99,7.65),(14.39,53.70,2.86)]:
            assert ray(cascade,(x,y-1.25,z),(0,1,0),2.52),(x,y,z,'broken sheet')
    elif site=='armory':
        assert any('Siege wheel' in o.name for o in obs) and any('warden booth' in o.name for o in obs)
    print('VERIFIED',site,NAMES[site],len(obs),'mesh groups,',len({n.image for n in nodes}),'packed nearest-sampled images')
print('25 editable districts, all 36 official undirected roads and all 72 destination entries present.')

