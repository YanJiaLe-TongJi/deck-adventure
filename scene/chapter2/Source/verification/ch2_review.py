"""Render seven Cycles CPU plates from the polished scene. --draft writes small proofs to TEMP.
Use --blockout for the historical camera set. Standalone Python with --compare builds the legacy plate.
"""
import json
import hashlib
import os
import sys
import tempfile
import time
from pathlib import Path

sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[2]
SHOTS=[('01_Overview_Master','01_blockout_overview'),('02_Zipline_Drop_View','02_blockout_zipline'),
       ('03_Valley_Floor_View','03_blockout_valley'),('04_Summit_Fortress_Cavern','04_blockout_summit'),
       ('05_Summit_Gates_Hierarchy','05_blockout_summit_gates'),
       ('06_Trifort_West_Facade','06_trifort_facade'),('07_Trifort_Passage_Section','07_trifort_passages')]
POLISHED=[('01_Overview_Master','01_polished_overview'),('02_Zipline_Drop_View','02_polished_zipline'),
          ('03_Valley_Floor_View','03_polished_valley'),('04_Summit_Fortress_Cavern','04_polished_summit'),
          ('07_Trifort_Passage_Section','05_polished_trifort_topdown'),('06_Trifort_West_Facade','06_polished_trifort_facade'),
          ('08_Degraphed_Topdown','08_degraphed_topdown')]


def section_meshes(scene):
    """Temporary horizontal section of actual solids, in the unsaved render session only."""
    if scene.get('polish_wave')==3 and scene.objects.get('Chunk_01_Valley'):
        sys.path.insert(0,str(ROOT/'Source/layout'))
        from ch2_stream_mesh import restore_sources
        restore_sources(scene)
    import bmesh,bpy
    from mathutils import Vector
    cut_material=bpy.data.materials['cutstone']
    polished=scene.get('polish_wave',0)>=1
    if polished:
        cut_material=bpy.data.materials.new('Inspection • granite cut surface')
        cut_material.use_nodes=True
        p=cut_material.node_tree.nodes.get('Principled BSDF')
        p.inputs['Base Color'].default_value=(.094,.155,.184,1);p.inputs['Roughness'].default_value=.97
    for ob in scene.objects:
        if ob.get('gate_hardware'):
            ob.hide_render=True
            continue
        cave=polished and ob.name in ('25 • landmark fabric','25 • carved landmark details')
        if not ob.get('trifort_part') and not cave:continue
        height=2.92
        if cave:
            anchor=scene.objects['Origin.25_summit_cavern'].matrix_world.translation
            height=(ob.matrix_world.inverted()@(anchor+Vector((0,0,3.56)))).z
        if ob.get('trifort_part') in ('roof','grille'):
            ob.hide_render=True
            continue
        bm=bmesh.new();bm.from_mesh(ob.data)
        cut=bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),
            plane_co=Vector((0,0,height)),plane_no=Vector((0,0,1)),dist=.00001,clear_outer=True)
        edges=[e for e in cut['geom_cut'] if isinstance(e,bmesh.types.BMEdge) and e.is_valid and e.is_boundary]
        lids=bmesh.ops.holes_fill(bm,edges=edges,sides=0)['faces'] if edges else []
        ob.data.materials.append(cut_material)
        for face in lids:face.material_index=len(ob.data.materials)-1
        bm.to_mesh(ob.data);bm.free()
    if polished:draw_survey_in_section(scene)


def draw_survey_in_section(scene):
    """Copper traces follow the saved road surveys and sampled floors in the inspection image only."""
    import bpy
    import numpy as np
    from mathutils import Vector as V
    sys.path.insert(0,str(ROOT/'Source/verification'))
    from blockout_check import Surface
    deps=bpy.context.evaluated_depsgraph_get();up=V((0,0,1))
    copper=bpy.data.materials.new('Inspection • measured route')
    copper.use_nodes=True;p=copper.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(.58,.30,.089,1);p.inputs['Roughness'].default_value=.95
    p.inputs['Emission Color'].default_value=(.89,.42,.10,1);p.inputs['Emission Strength'].default_value=.68
    for k in (24,23,19):
        edge=f'{k}_25';guide=scene.objects['Survey.'+edge]
        gate=next(o for o in scene.objects if o.get('wing')==k and o.get('trifort_part')=='vault')
        points=[gate.matrix_world@V((0,gate['front_y_m']-2,0))]+[guide.matrix_world@v.co for v in guide.data.vertices]
        xyz=np.array(points);dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(xyz,axis=0),axis=1))]
        keep=np.r_[True,np.diff(dist)>.00001];xyz=xyz[keep];dist=dist[keep]
        samples=np.linspace(0,dist[-1],round(dist[-1]/.22)+1)
        line=[V(row) for row in np.column_stack([np.interp(samples,dist,xyz[:,i]) for i in range(3)])]
        surfaces=[Surface(scene.objects[n],deps) for n in ('Road.'+edge,'Junction.'+str(k),'Junction.25')]
        verts=[];faces=[]
        def face(pts):
            i=len(verts);verts.extend(pts);faces.append(tuple(range(i,i+len(pts))))
        for i,q in enumerate(line):
            floors=[h for sf in surfaces if (h:=sf.hit(q)) is not None]
            if floors:q.z=max(floors)
            q.z+=.058
        for i,(a,b) in enumerate(zip(line,line[1:])):
            direction=b-a;direction.z=0
            if direction.length<.004:continue
            direction.normalize();v=up.cross(direction)
            if i%12<9:face([a-v*.059,b-v*.059,b+v*.059,a+v*.059])
            if i in (17,len(line)//2,len(line)-14):
                c=b+up*.012
                face([c+direction*.47,c-direction*.22+v*.27,c-direction*.045,c-direction*.22-v*.27])
        me=bpy.data.meshes.new('Inspection trace '+edge);me.from_pydata(verts,[],faces);me.materials.append(copper)
        ob=bpy.data.objects.new(me.name,me);scene.collection.objects.link(ob)


def render():
    import bpy
    scene=bpy.context.scene;draft='--draft' in sys.argv
    if scene.get('polish_wave',0)>=1 and '--blockout' not in sys.argv:
        return render_polished(draft)
    directory=Path(tempfile.gettempdir())/'ch2-gate1-preview' if draft else ROOT/'Review'
    directory.mkdir(exist_ok=True)
    if draft:
        scene.render.resolution_percentage=55;scene.cycles.samples=5
    else:
        scene.cycles.samples=48
    if '--gpu' in sys.argv:
        prefs=bpy.context.preferences.addons['cycles'].preferences
        prefs.compute_device_type='OPTIX';prefs.refresh_devices()
        for device in prefs.devices:device.use=device.type=='OPTIX'
        if any(d.use for d in prefs.devices):scene.cycles.device='GPU'
    chosen=sys.argv[sys.argv.index('--shot')+1].split(',') if '--shot' in sys.argv else None
    for i,(name,stem) in enumerate(SHOTS,1):
        if chosen and str(i) not in chosen:continue
        scene.view_settings.exposure=.43 if i in (1,4,5,6,7) else .22
        if i==7:section_meshes(scene)
        scene.camera=bpy.data.objects[name];scene.render.filepath=str(directory/(stem+'.png'))
        bpy.ops.render.render(write_still=True)
        print('Saved',scene.render.filepath,flush=True)


def render_polished(draft):
    import bpy
    scene=bpy.context.scene
    directory=Path(tempfile.gettempdir())/'ch2-wave2-preview' if draft else ROOT/'Review'
    directory.mkdir(exist_ok=True)
    preferred=sys.argv[sys.argv.index('--shot')+1].split(',') if '--shot' in sys.argv else None
    scene.render.engine='CYCLES';scene.cycles.device='CPU';scene.cycles.use_denoising=True
    scene.render.resolution_x=1600;scene.render.resolution_y=900
    scene.render.resolution_percentage=35 if draft else 100
    scene.cycles.samples=6 if draft else 48
    scene.cycles.adaptive_min_samples=3 if draft else 12
    scene.cycles.adaptive_threshold=.08 if draft else .032
    report={'blend':Path(bpy.data.filepath).name,'blend_sha256':hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest(),
            'engine':'Cycles','device':scene.cycles.device,'denoising':True,'samples_max':scene.cycles.samples,
            'adaptive_min_samples':scene.cycles.adaptive_min_samples,'adaptive_threshold':scene.cycles.adaptive_threshold,'frames':{}}
    # Section the actual mesh only after every full exterior has been rendered.
    for ix in (6,0,1,2,3,5,4):
        name,stem=POLISHED[ix]
        if preferred and str(8 if ix==6 else ix+1) not in preferred:continue
        if ix==4:section_meshes(scene)
        scene.camera=scene.objects[name]
        scene.view_settings.exposure=(.45,.35,.48,.43,.57,.46,.66)[ix]
        scene.render.resolution_x,scene.render.resolution_y=(1024,852) if ix==6 else (1600,900)
        file=directory/(stem+'.png');scene.render.filepath=str(file)
        start=time.monotonic();bpy.ops.render.render(write_still=True)
        data=file.read_bytes()
        report['frames'][stem]={'camera':name,'size':[int.from_bytes(data[16:20],'big'),int.from_bytes(data[20:24],'big')],
            'sha256':hashlib.sha256(data).hexdigest(),'horizontal_section':ix==4,'seconds':round(time.monotonic()-start,2)}
        print('Saved',file,flush=True)
    if not draft and len(report['frames'])==7:
        (directory/'polished_render_report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')


def typeface():
    # Resolve the Chinese typeface through Windows' font service, without copying a font asset.
    import ctypes as ct
    from ctypes import wintypes as wt
    from io import BytesIO
    from PIL import ImageFont
    g=ct.windll.gdi32;g.CreateCompatibleDC.restype=wt.HDC
    g.CreateFontW.argtypes=[ct.c_int]*5+[wt.DWORD]*8+[wt.LPCWSTR];g.CreateFontW.restype=wt.HANDLE
    g.SelectObject.argtypes=[wt.HDC,wt.HANDLE];g.SelectObject.restype=wt.HANDLE
    g.GetFontData.argtypes=[wt.HDC,wt.DWORD,wt.DWORD,ct.c_void_p,wt.DWORD];g.GetFontData.restype=wt.DWORD
    g.DeleteObject.argtypes=[wt.HANDLE];g.DeleteDC.argtypes=[wt.HDC]
    for name in ('Microsoft YaHei','SimHei','SimSun'):
        dc=g.CreateCompatibleDC(None);font=g.CreateFontW(-40,0,0,0,500,0,0,0,134,0,0,4,0,name)
        old=g.SelectObject(dc,font)
        try:
            for tag in (int.from_bytes(b'ttcf','little'),0):
                n=g.GetFontData(dc,tag,0,None,0)
                if n in (0,0xffffffff):continue
                buf=ct.create_string_buffer(n);g.GetFontData(dc,tag,0,buf,n);data=buf.raw
                try:ImageFont.truetype(BytesIO(data),20)
                except OSError:continue
                return lambda size:ImageFont.truetype(BytesIO(data),size)
        finally:g.SelectObject(dc,old);g.DeleteObject(font);g.DeleteDC(dc)
    raise RuntimeError('A Chinese Windows UI font is required for the comparison titles.')


def compare():
    from PIL import Image,ImageDraw
    getfont=typeface();review=ROOT/'Review'
    layout=json.loads((ROOT/'Source/layout/chapter-two.json').read_text(encoding='utf-8'))
    report=json.loads((review/'blockout_check_report.json').read_text(encoding='utf-8'))
    from functools import lru_cache
    font=lru_cache(maxsize=20)(getfont)
    sheet=Image.new('RGB',(1600,900),'#13212c');draw=ImageDraw.Draw(sheet)
    ivory,mist,gold='#edf0ed','#b3c7d0','#e4bd87'
    def label(x,y,value,size=19,color=ivory,anchor='lm'):
        draw.text((x,y),value,font=font(size),fill=color,anchor=anchor)
    label(32,38,'第二章  雪岭冰关',34)
    label(317,40,'概念与三维验收对照',21,mist)
    label(1568,40,'25 个节点   ·   40 条双向道   ·   2 条单向滑索',19,gold,'rm')
    draw.line((32,70,1568,70),fill='#536c79')
    projection=report['concept_alignment']['nodes'];w,h=756,425
    for k,(path,title) in enumerate(((ROOT/'Reference/HD2D_Ch2_DioramaMap.png','概念总图'),
                                     (review/'01_blockout_overview.png','三维总览'))):
        x=32 if k==0 else 812;y=113
        label(x,91,title,21);label(x+w,93,'原画节点定位' if k==0 else '场景相机投影',15,mist,'rm')
        with Image.open(path) as source:sheet.paste(source.convert('RGB').resize((w,h),Image.Resampling.LANCZOS),(x,y))
        placed=[]
        for n in layout['nodes']:
            px,py=n['pin'] if k==0 else projection[n['id']]['projected_reference_px']
            dx=x+px*w/layout['size'][0];dy=y+py*h/layout['size'][1]
            color={'A':'#96dae2','B':'#ffc086','X':'#f3d685','HUB':'#a5dfa9','BOSS':'#ffa89b'}[n['lane']]
            for ox,oy in ((11,-9),(-11,-9),(11,10),(-11,10),(6,-20),(-10,20)):
                cx=min(x+w-11,max(x+11,dx+ox));cy=min(y+h-8,max(y+8,dy+oy))
                if all(abs(cx-u)>21 or abs(cy-v)>15 for u,v in placed):break
            placed.append((cx,cy));draw.line((dx,dy,cx,cy),fill=color,width=1)
            draw.ellipse((dx-1.6,dy-1.6,dx+1.6,dy+1.6),fill=color)
            draw.rounded_rectangle((cx-10,cy-7,cx+10,cy+7),3,fill='#152431',outline=color)
            label(cx,cy-.4,f"{n['number']:02}",11,'#ffffff','mm')
    draw.line((32,562,1568,562),fill='#536c79')
    label(32,589,'用户结构草图',20);label(459,589,'西南正立面',20);label(1030,589,'穿堂实测',20)
    top,bottom=614,868;panel_h=bottom-top
    draw.rectangle((32,top,435,bottom),fill='white')
    with Image.open(ROOT/'Reference/user_ref_sketch.png') as source:
        crop=source.convert('RGB').crop((104,79,903,686));crop.thumbnail((392,panel_h),Image.Resampling.LANCZOS)
        sheet.paste(crop,(32+(404-crop.width)//2,top+(panel_h-crop.height)//2))
    with Image.open(review/'06_trifort_facade.png') as source:
        photo=source.convert('RGB');photo.thumbnail((548,panel_h),Image.Resampling.LANCZOS)
        draw.rectangle((459,top,1004,bottom),fill='#192b38');sheet.paste(photo,(459+(546-photo.width)//2,top+(panel_h-photo.height)//2))
    cols=(1030,1367,1534)
    label(cols[0],636,'翼堡',16,mist);label(cols[1],636,'净宽',16,mist,'rm');label(cols[2],636,'净高',16,mist,'rm')
    gates={g['node']:g for g in report['fortifications']['gates'].values()}
    for j,(node,name) in enumerate(((24,'北翼尖顶侧堡'),(23,'中央尖顶主堡'),(19,'南翼圆穹侧堡'))):
        y=680+45*j;g=gates[node];draw.line((1030,y-22,1568,y-22),fill='#3b515e')
        label(cols[0],y,f'{node}   {name}',21)
        label(cols[1],y,f"{g['projected_jamb_clear_width_m']:.2f} m",21,ivory,'rm')
        label(cols[2],y,f"{g['minimum_headroom_over_2p4m_lane_m']:.2f} m",21,gold,'rm')
    label(1030,822,'净高取中央 2.4 米通行带的全廊最小值，计入闸齿。',16,mist)
    sheet.save(review/'ch2_concept_vs_3d_compare.png',optimize=True)


def degraph_compare():
    from PIL import Image,ImageDraw
    getfont=typeface();review=ROOT/'Review';w,h=1024,852
    source=ROOT/'Reference/user_ref_degraph_topdown.jpg'
    out=Image.new('RGB',(2*w+46,h+115),'#14232d');draw=ImageDraw.Draw(out)
    draw.text((16,13),'第二章  雪岭冰关',font=getfont(30),fill='#eef3f1')
    draw.text((out.width-16,33),'同机位地形对照',font=getfont(22),fill='#bbced3',anchor='rm')
    for x,path,title in ((16,source,'改造前  ·  用户顶视截图'),(w+30,review/'08_degraphed_topdown.png','改造后  ·  雪岭冰关全景')):
        with Image.open(path) as im:
            if im.size!=(w,h):raise ValueError(f'Unexpected registration plate size for {path.name}')
            out.paste(im.convert('RGB'),(x,56))
        draw.text((x,56+h+12),title,font=getfont(23),fill='#e2e8e5')
    out.save(review/'ch2_degraph_before_after.png',optimize=True)


def optimization_compare():
    from PIL import Image,ImageDraw
    review=ROOT/'Review'
    manifest=json.loads((ROOT/'Assets/chunks/chunks_manifest.json').read_text('utf8'))
    budget=manifest['budget_summary'];prior=budget['before'];after=budget['after']
    before=Path(sys.argv[sys.argv.index('--before')+1]) if '--before' in sys.argv else Path(tempfile.gettempdir())/'ch2_wave3_work/wave2_overview.png'
    target=review/'ch2_opt_before_after.png'
    if before.is_file():
        if hashlib.sha256(before.read_bytes()).hexdigest()!=prior['overview_sha256']:raise ValueError('Unexpected wave-two plate')
        with Image.open(before) as im:left=im.convert('RGB')
    else:
        with Image.open(target) as im:left=im.crop((18,72,1618,972)).convert('RGB')
    if hashlib.sha256(left.tobytes()).hexdigest()!=prior['overview_rgb_sha256']:raise ValueError('Unexpected wave-two pixels')
    frame=review/'01_polished_overview.png'
    renders=json.loads((review/'polished_render_report.json').read_text('utf8'))
    if renders['blend_sha256']!=manifest['source_master_sha256'] or hashlib.sha256(frame.read_bytes()).hexdigest()!=renders['frames'][frame.stem]['sha256']:
        raise ValueError('The overview must come from the current master')
    with Image.open(frame) as im:right=im.convert('RGB')
    if not left.size==right.size==(1600,900):raise ValueError('Expected two full-resolution matched plates')
    canvas=Image.new('RGB',(3254,1042),'#15242d');d=ImageDraw.Draw(canvas);font=typeface()
    for x,plate,title,record in [(18,left,'第 2 波　原始精模',prior),(1636,right,'近景重构　流式精模',after)]:
        canvas.paste(plate,(x,72))
        d.text((x,16),title,font=font(34),fill='#eff5f1')
        d.text((x+1597,24),f"{record['total_triangles']:,} 三角面    /    {record['renderable_mesh_objects']} 个可渲染网格",
               font=font(26),fill='#b6d5de',anchor='rt')
    d.text((18,989),'第二章 · 雪岭冰关     /     同一总览机位与曝光     /     两幅均以 1600 × 900 原像素展示',font=font(23),fill='#bed0d3')
    d.text((3235,989),f"三角面减少 {budget['triangle_reduction_fraction']:.2%}",font=font(24),fill='#c8e7df',anchor='rt')
    canvas.save(target,optimize=True)
    with Image.open(target) as delivered:
        if delivered.crop((18,72,1618,972)).tobytes()!=left.tobytes() or delivered.crop((1636,72,3236,972)).tobytes()!=right.tobytes():
            raise ValueError('Comparison plate pixels changed')
    renders['optimization_comparison']={'path':target.name,'size':list(canvas.size),
        'sha256':hashlib.sha256(target.read_bytes()).hexdigest(),'before_sha256':prior['overview_sha256'],
        'after_sha256':renders['frames'][frame.stem]['sha256'],'full_resolution_panels_verified':True}
    (review/'polished_render_report.json').write_text(json.dumps(renders,ensure_ascii=False,indent=2),encoding='utf8')


if __name__=='__main__':
    if '--degraph-compare' in sys.argv:degraph_compare()
    elif '--optimization-compare' in sys.argv:optimization_compare()
    elif '--compare' in sys.argv:compare()
    else:render()
