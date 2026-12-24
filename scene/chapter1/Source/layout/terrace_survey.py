"""Survey original ground faces and UVs in the roadworks area, in Blender metres."""
from pathlib import Path
import numpy as np
HERE=Path(__file__).resolve().parent
X0,Y0,X1,Y1=-47.,-25.,-12.,21.
GROUPS=('22 ','34 ','132 ')
def source(site,group):
    return (site=='forge' and group.startswith('22 ')) or (site=='bridge' and group.startswith('34 ')) or group.startswith('132 ')
def capture(chunks):
    labels=[];faces=[];materials=[];owners=[]
    for site,groups in chunks.items():
        for group,polys in groups.items():
            if not source(site,group):continue
            for mat,vs in polys:
                if max(v[0] for v in vs)<X0 or min(v[0] for v in vs)>X1 or max(v[1] for v in vs)<Y0 or min(v[1] for v in vs)>Y1:continue
                if mat not in materials:materials.append(mat)
                for i in range(1,len(vs)-1):
                    tri=[vs[0],vs[i],vs[i+1]]
                    if abs((tri[1][0]-tri[0][0])*(tri[2][1]-tri[0][1])-(tri[1][1]-tri[0][1])*(tri[2][0]-tri[0][0]))<1e-8:continue
                    faces.append(tri);labels.append(materials.index(mat));owners.append(site)
    np.savez_compressed(HERE/'terrace-subsoil.npz',triangles=np.array(faces,dtype='<f4'),material=np.array(labels,'<u2'),names=np.array(materials),owners=np.array(owners))
    print('Measured west-bank source faces:',len(faces),materials,flush=True)

