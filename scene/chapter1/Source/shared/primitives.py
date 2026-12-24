"""Mesh recipes in metres, X east, Y north, Z up. UVs here start at the image's top left."""
from collections import defaultdict
from math import cos, pi, sin
import random
from mathutils import Vector

FACES = defaultdict(list)
BLOCKERS = []
LIGHTS = []
RNG = random.Random(1608)
GROUP = 'Square'
UNIT = ((0,1),(1,1),(1,0),(0,0))

def group(name):
    global GROUP
    GROUP = name

def face(mat, verts, uv=None):
    FACES[GROUP].append((mat,tuple(tuple(p) for p in verts),tuple(uv or UNIT[:len(verts)])))

def quad(mat, a,b,c,d,u=1,v=1):
    face(mat,(a,b,c,d),((0,v),(u,v),(u,0),(0,0)))

def solid(x,y,w,d):
    BLOCKERS.append([round(x-w/2,4),round(y-d/2,4),round(x+w/2,4),round(y+d/2,4)])

def box(x,y,z,w,d,h,mat, density=None, obstacle=False):
    a,b=x-w/2,x+w/2; c,e=y-d/2,y+d/2;t=z+h
    sw,sd,sh=(w/density,d/density,h/density) if density else (1,1,1)
    if mat in ('timber','umber') and h>2.1*max(w,d):
        mat='postwood';sw=sd=1;sh=max(.42,h/1.8)
    elif mat=='timber' and max(w,d)>4.0*h:
        mat='beamwood';sw=max(.28,w/1.9);sd=max(.28,d/1.9);sh=1
    quad(mat,(a,c,z),(b,c,z),(b,c,t),(a,c,t),sw,sh)
    quad(mat,(b,e,z),(a,e,z),(a,e,t),(b,e,t),sw,sh)
    quad(mat,(b,c,z),(b,e,z),(b,e,t),(b,c,t),sd,sh)
    quad(mat,(a,e,z),(a,c,z),(a,c,t),(a,e,t),sd,sh)
    quad(mat,(a,c,t),(b,c,t),(b,e,t),(a,e,t),sw,sd)
    quad(mat,(a,e,z),(b,e,z),(b,c,z),(a,c,z),sw,sd)
    if obstacle: solid(x,y,w,d)

def board(a,b,width,thick,mat='timber'):
    if mat=='timber':mat='postwood'
    a,b=Vector(a),Vector(b); line=(b-a).normalized()
    if abs(line.z)>.98: ref=Vector((0,1,0))
    else: ref=Vector((0,0,1))
    v=line.cross(ref).normalized()*width*.5; w=line.cross(v).normalized()*thick*.5
    verts=[p+v*i+w*j for p in (a,b) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
    for i in range(4):
        j=(i+1)%4;quad(mat,verts[j],verts[i],verts[i+4],verts[j+4],1,max(.4,(a-b).length/1.4))
    face(mat,[verts[i] for i in (0,1,2,3)]);face(mat,[verts[i] for i in (7,6,5,4)])

def cylinder(x,y,z,rings,mat,n=10):
    pts=[[(x+r*cos(2*pi*i/n),y+r*sin(2*pi*i/n),z+dz) for i in range(n)] for dz,r in rings]
    for j in range(len(pts)-1):
        lo=1-(rings[j][0]-rings[0][0])/(rings[-1][0]-rings[0][0])
        hi=1-(rings[j+1][0]-rings[0][0])/(rings[-1][0]-rings[0][0])
        for i in range(n):
            k=(i+1)%n
            face(mat,(pts[j][i],pts[j][k],pts[j+1][k],pts[j+1][i]),((i/n,lo),((i+1)/n,lo),((i+1)/n,hi),(i/n,hi)))
    for layer, row in enumerate([pts[0],pts[-1]]):
        center=(x,y,row[0][2])
        for i in range(n):
            k=(i+1)%n
            ix=(i,k) if layer else (k,i)
            face(mat,(center,row[ix[0]],row[ix[1]]),((.5,.5),(.5+.48*cos(2*pi*ix[0]/n),.5-.48*sin(2*pi*ix[0]/n)),(.5+.48*cos(2*pi*ix[1]/n),.5-.48*sin(2*pi*ix[1]/n))))

