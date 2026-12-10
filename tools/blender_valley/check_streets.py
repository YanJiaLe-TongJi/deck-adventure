"""Sample the finished walking surface at foot level, on three lines through each street."""
import json
import math
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
import build
import bpy
from mathutils import Vector
from plan import URBAN_LINKS,street_grade,uv
from west_quarter import ALLEY,UPPER_LINK,RETURN_STAIR,west_grade
from shapely.geometry import Point


def inspect(path,output):
    bpy.ops.wm.open_mainfile(filepath=str(path));scene=bpy.context.scene;deps=bpy.context.evaluated_depsgraph_get()
    terrain=bpy.data.objects['Valley relief • solid cutaway'];down=Vector((0,0,-1));results={};failures=[]
    streets=[(a+' / '+b,line,.46) for a,b,_,line in URBAN_LINKS]
    streets.extend([('Hillside / upper alley',ALLEY,.32),('Hillside / return flight',UPPER_LINK,.32)])
    for key,line,track in streets:
        # Less than even the short inside tread of a curved flight. A sample
        # that spans two lawful risers would misreport them as a single ledge.
        count=math.ceil(line.length/.06);worst=sidefall=0.;samples=0;old={};issues={}
        for i in range(count+1):
            d=i*line.length/count;p=line.interpolate(d);back=line.interpolate(max(0,d-.05));front=line.interpolate(min(line.length,d+.05))
            dx,dy=front.x-back.x,front.y-back.y;le=math.hypot(dx,dy);heights=[]
            for lateral in (-track,0,track):
                x,y=p.x-lateral*dy/le,p.y+lateral*dx/le
                hit,ground,_,_=terrain.ray_cast(Vector((x,y,80)),down)
                if not hit:raise ValueError((key,'missing ground',x,y))
                if line is ALLEY:design=west_grade(ALLEY,d)
                elif line is UPPER_LINK:
                    design=RETURN_STAIR.grade(RETURN_STAIR.path.project(Point(x,y),normalized=True))
                else:design,_=street_grade(x,y)
                start=Vector((x,y,max(design,ground.z)+.76));hit,q,normal,face,ob,_=scene.ray_cast(deps,start,down,distance=4.2)
                if not hit:raise ValueError((key,'missing surface',x,y))
                def issue(kind,note):
                    if kind not in issues:issues[kind]=[round(v,2) for v in uv(x,y)]+[str(note)]
                height=q.z;heights.append(height);samples+=1
                if ob==terrain:
                    mat=terrain.data.materials[terrain.data.polygons[face].material_index].name
                    if not mat.startswith('Town •'):issue('exposed ground',mat)
                if lateral in old:
                    prev=old[lateral];jump=abs(height-prev.z);worst=max(worst,jump)
                    if jump>.25:issue('abrupt rise',(round(jump,3),round(prev.z,3),round(height,3),ob.name))
                    for lift in (.42,1.40):
                        h=Vector((0,0,lift));v=q-prev
                        if v.length>.001:
                            wall=scene.ray_cast(deps,prev+h,v.normalized(),distance=v.length)
                            if wall[0]:issue('obstruction',wall[4].name)
                old[lateral]=q.copy()
            sidefall=max(sidefall,max(heights)-min(heights))
        results[key]={'points':samples,'maximum_increment_m':round(worst,3),'cross_difference_m':round(sidefall,3),'issues':issues}
        if issues:failures.append((key,issues))
    output.write_text(json.dumps(results,ensure_ascii=False,indent=2),encoding='utf8')
    print('STREETS',len(results),sum(v['points'] for v in results.values()),'issues',failures,flush=True)
    if failures:raise ValueError('Finished street survey has unresolved contacts')


if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    inspect(Path(args[0]) if args else build.BLEND,build.OUT/(args[1] if len(args)>1 else 'street-walk.json'))
