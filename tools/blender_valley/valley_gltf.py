"""Export tangents only for primitives that actually sample a tangent-space normal map."""
from contextlib import contextmanager
import bpy
import numpy as np


def finish_tangents(primitive):
    # Very thin triangles where two street polygons meet can have a zero MikkTSpace
    # corner. Derive its local tangent from the actual indexed UV triangle.
    attrs=primitive.attributes;accessor=attrs['TANGENT'];blob=accessor.buffer_view
    tangents=np.frombuffer(blob.data,dtype='<f4').reshape(-1,4)
    missing=np.flatnonzero(np.linalg.norm(tangents[:,:3],axis=1)<.5)
    if not len(missing):return
    tangents=tangents.copy()
    def vectors(name,columns):return np.frombuffer(attrs[name].buffer_view.data,'<f4').reshape(-1,columns).astype('d')
    position=vectors('POSITION',3);normal=vectors('NORMAL',3);uv=vectors('TEXCOORD_0',2)
    index=primitive.indices;kind={5121:'u1',5123:'<u2',5125:'<u4'}[index.component_type]
    faces=np.frombuffer(index.buffer_view.data,kind).reshape(-1,3)
    for vertex in missing:
        n=normal[vertex];basis=np.eye(3)[np.argmin(abs(n))];sign=1
        for i,j,k in faces[np.any(faces==vertex,axis=1)]:
            du,dv=uv[j]-uv[i];eu,ev=uv[k]-uv[i];det=du*ev-eu*dv
            if abs(det)<1e-16:continue
            a,b=position[j]-position[i],position[k]-position[i]
            tangent=(ev*a-dv*b)/det;tangent-=n*np.dot(n,tangent)
            if np.linalg.norm(tangent)<1e-10:continue
            basis=tangent;bitangent=(du*b-eu*a)/det
            sign=-1 if np.dot(np.cross(n,basis),bitangent)<0 else 1
            break
        basis-=n*np.dot(n,basis);tangents[vertex]=(*list(basis/np.linalg.norm(basis)),sign)
    accessor.buffer_view=type(blob)(tangents.tobytes(),blob.bufferViewTarget)


class glTF2ExportUserExtension:
    def gather_mesh_hook(self, mesh, blender_data, blender_object, vertex_groups, modifiers, materials, settings):
        for primitive in mesh.primitives:
            material=primitive.material
            if material is None or material.normal_texture is None:
                primitive.attributes.pop('TANGENT',None)
            else:finish_tangents(primitive)
            if material and material.name=='River • glacier water':
                primitive.attributes.pop('TEXCOORD_0',None)


@contextmanager
def export_hooks():
    # Blender discovers export extensions from the current process's add-on list.
    # The batch render runs without saving preferences.
    modules=bpy.context.preferences.addons
    registration=modules.new();registration.module=__name__
    try:yield
    finally:modules.remove(registration)
