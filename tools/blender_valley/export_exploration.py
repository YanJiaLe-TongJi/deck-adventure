"""Bake the accepted Blender GLB to a compact, opaque Cocos map LOD, in glTF Y-up metres."""
import io
import json
import math
import struct
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation

ROOT = Path(__file__).resolve().parents[2]
DEST = ROOT / 'assets/3d/valley'


def bake():
    glb = (ROOT / 'art/chapter1/blender/河谷小镇.glb').read_bytes()
    size = struct.unpack_from('<I', glb, 12)[0]
    data = json.loads(glb[20:20+size]); binary = memoryview(glb)[28+size:]
    def view(index):
        v = data['bufferViews'][index]; offset = v.get('byteOffset', 0)
        return binary[offset:offset+v['byteLength']]
    def attr(index):
        a=data['accessors'][index]; v=data['bufferViews'][a['bufferView']]
        dtype=np.dtype({5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']])
        n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]
        return np.ndarray((a['count'],n),dtype,view(a['bufferView']),a.get('byteOffset',0),
                          (v.get('byteStride',n*dtype.itemsize),dtype.itemsize))
    DEST.mkdir(parents=True,exist_ok=True)
    pending={i:[] for i in range(len(data['materials']))}
    count={i:0 for i in pending}
    chunks=[]
    image_slots={}
    material_slots={}
    for i,m in enumerate(data['materials']):
        sample=m['pbrMetallicRoughness'].get('baseColorTexture')
        source=data['textures'][sample['index']]['source'] if sample else 'vertex water'
        material_slots[i]=image_slots.setdefault(source,i)
        if material_slots[i]!=i:continue
        if sample is not None:
            im=data['images'][data['textures'][sample['index']]['source']]
            texture=Image.open(io.BytesIO(view(im['bufferView']))).convert('RGB')
        else:
            # Continuous blue-green ramp for the river's original vertex colours.
            river=np.arange(32768)
            rgb=np.column_stack(((river>>10)&31,(river>>5)&31,river&31))*255/31
            texture=Image.fromarray(np.rint(rgb).astype('u1').reshape(128,256,3))
        texture.save(DEST/f'material-{i}.png')
    def flush(material):
        if not pending[material]:return
        rows,indices=np.unique(np.concatenate(pending[material]),axis=0,return_inverse=True)
        pack=np.empty(len(rows),dtype=[('pos','<i2',(3,)),('norm','i1',(3,)),('uv','<i4',(2,))])
        pack['pos']=rows[:,:3];pack['norm']=rows[:,3:6];pack['uv']=rows[:,6:8]
        chunks.append(struct.pack('<III',material_slots[material],len(rows),indices.size)+pack.tobytes()+indices.astype('<u2').tobytes())
        pending[material].clear();count[material]=0
    def visit(index,matrix):
        n=data['nodes'][index];local=np.eye(4)
        if 'matrix' in n:local=np.array(n['matrix']).reshape(4,4).T
        else:
            local[:3,:3]=Rotation.from_quat(n.get('rotation',[0,0,0,1])).as_matrix()@np.diag(n.get('scale',[1,1,1]))
            local[:3,3]=n.get('translation',[0,0,0])
        world=matrix@local
        for child in n.get('children',[]):visit(child,world)
        if 'mesh' not in n:return
        for part in data['meshes'][n['mesh']]['primitives']:
            attrs=part['attributes'];vertices=attr(attrs['POSITION'])@world[:3,:3].T+world[:3,3]
            original=attr(part['indices']).reshape(-1,3)
            # Collapse subpixel joinery, preserving every building, landmark and terrace footprint.
            step=.49 if len(vertices)>90000 else .31
            _,ix=np.unique(np.rint(vertices/step).astype('i4'),axis=0,return_inverse=True)
            ix=ix.ravel();weights=np.bincount(ix)
            centers=np.column_stack([np.bincount(ix,weights=vertices[:,k])/weights for k in range(3)])
            # The continuous terrain has separately triangulated road shoulders, bridge
            # thresholds and banks. Keep those authored vertices coincident in the close camera.
            exact=n['name'].startswith(('Valley relief','Wagon ruts','Town ascent','Upper terrace','Mill bridge','Timber crossing'))
            v=vertices[original] if exact or part['material']!=0 else centers[ix[original]]
            normal=np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0])
            length=np.linalg.norm(normal,axis=1);keep=length>1e-7
            if not keep.any():continue
            v=v[keep];normal=normal[keep]/length[keep,None];source=original[keep]
            material=part['material']
            if 'TEXCOORD_0' in attrs:
                uv=attr(attrs['TEXCOORD_0'])[source].reshape(-1,2)
            else:
                vc=attr(attrs['COLOR_0']);vc=vc.astype(float)/(np.iinfo(vc.dtype).max if vc.dtype.kind=='u' else 1.)
                rgb=np.rint(31*np.clip(vc[source,:3].mean(axis=1),0,1)**(1/2.2)).astype('i4')
                colors=(rgb[:,0]<<10)|(rgb[:,1]<<5)|rgb[:,2]
                uv=np.repeat(np.column_stack(((colors%256+.5)/256,(colors//256+.5)/128)),3,axis=0)
            norms=attr(attrs['NORMAL'])@np.linalg.inv(world[:3,:3])
            norms/=np.maximum(np.linalg.norm(norms,axis=1,keepdims=True),1e-8)
            rows=np.column_stack((np.rint(v.reshape(-1,3)*128),np.rint(norms[source].reshape(-1,3)*124),
                                  np.rint(uv*65536))).astype('i4')
            for begin in range(0,len(rows),54000):
                batch=rows[begin:begin+54000]
                if count[material]+len(batch)>60000:flush(material)
                pending[material].append(batch);count[material]+=len(batch)
    for i in data['scenes'][data.get('scene',0)]['nodes']:visit(i,np.eye(4))
    for material in pending:flush(material)
    (DEST/'valley.mesh').write_bytes(b'VLY2'+struct.pack('<I',len(chunks))+b''.join(chunks))
    print('Valley LOD',len(chunks),'batches',sum(len(b) for b in chunks),'bytes')


if __name__=='__main__':bake()
