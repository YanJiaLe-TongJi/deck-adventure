"""Package the real Blender stills, the approved references and an offline orbit viewer."""
import base64
import gzip
import hashlib
import io
import json
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont

here=Path(__file__).resolve().parent
repo=here.parents[1]
root=repo.parent
review=root/'第一章建模验收'/'Blender重制'
reference=root/'场景概念验收'/'第一章'/'多路线修订'
data={
    'W':('西侧山街','西街房基与山体 · 实模','由河岸沿石阶上行，染坊、织坊和客栈连成街排。第二层上巷的四栋屋子临挡墙而建。',65,1.5),
    'K':('城门内集市','城门内平市与上城石阶','城门和大石阶之间是平坦的市集。沿街有布棚、秤摊和药材铺，右侧炉膛旁是车轮匠的窄铺。',69,1640/1060),
    'L':('门内平视','从城门内沿平街看广场','站在门洞内侧，沿平坦的集市主街看向上层广场。',34,1560/960),
    'J':('城内街道','城门至广场 · 道路俯视','从双塔城门经过布市岔口，沿石阶上行至喷泉广场。东侧通铁匠街，西侧可走河岸。',48.26,1680/1204),
    'M':('全章','1-M 河谷小镇全景','牧场、水运仓街、果园和山口围绕同一座上城广场展开。',1448/11.6,4/3),
    'V':('广场台基','广场挡墙与市集 · 实模','从集市侧看广场的连续石砌台基、城垛和通往上层的石阶。',46,1.5),
    'S':('东侧台地','东侧台地 · 实模','从东南侧看河岸、镇门、集市和上城广场的逐层抬升。',145,1.5),
    'R':('上城阶梯','上城阶梯与铺装 · 实模','站在上城平台向集市回望，可近看两段石阶、中间平台、路缘排水槽和街面铺石。',18,1.5),
    'U':('踏步近景','集市仰看石阶 · 实模','从集市看石阶的踢面、踏鼻和休息平台。',18,1.5),
    'E':('果园双门','果园双门与礼拜堂','左侧石拱接铁匠街。沿右侧石阶依次穿过红瓦外门和内门，可进入东街。右下是礼拜堂遗址。',527/11.6,1120/1142),
    'A':('风车车场','1-A 风车与河谷','中央石桥把风车车场接到双塔镇门。',43.2,1400/870),
    'B':('上城广场','1-B 上城广场','喷泉、战旗和山口门楼围在广场边缘，中央留作交战。',32.0,1400/870),
    'P':('正俯视','全章正俯视','正俯视可沿四条进镇路线核对街巷与城门。',0,4/3)}


def packed(b):return base64.b64encode(gzip.compress(b,6,mtime=0)).decode()


def jpeg(pic):
    buf=io.BytesIO();pic.convert('RGB').save(buf,'JPEG',quality=92)
    return 'data:image/jpeg;base64,'+base64.b64encode(buf.getvalue()).decode()


def compare_districts():
    before=repo/'out/blender-valley/before-hillside-row'
    w=1140;margin,gap=16,13
    font=ImageFont.truetype('msyh.ttc',23)
    for key,title in (('W','西侧山街'),('K','城门内集市')):
        source=before/(data[key][1]+'.png')
        if not source.exists():continue
        h=round(w/data[key][4])
        board=Image.new('RGB',(2*w+2*margin+gap,h+62),'#f2eee4')
        draw=ImageDraw.Draw(board)
        for col,(folder,label) in enumerate(((before,'修改前'),(review,'本次实模'))):
            x=margin+col*(w+gap)
            draw.text((x,9),title+'  ·  '+label,font=font,fill='#273831')
            with Image.open(folder/(data[key][1]+'.png')) as photo:
                shot=photo.convert('RGB').resize((w,h),Image.Resampling.LANCZOS)
            board.paste(shot,(x,47))
        board.save(review/(title+' · 本轮前后.jpg'),quality=95,subsampling=0)


def compare_styles():
    w=850;gap=12;margin=17;font=ImageFont.truetype('msyh.ttc',20)
    for key,label in [('W','西侧山街'),('K','城门内集市'),('J','城内街道'),('M','全章沙盘')]:
        h=round(w/data[key][4]);board=Image.new('RGB',(2*w+2*margin+gap,h+55),'#eeeae0')
        draw=ImageDraw.Draw(board)
        for col,(folder,title) in enumerate([(review,'精修版'),(review/'像素风','像素风版')]):
            x=margin+col*(w+gap);draw.text((x,9),title,font=font,fill='#293932')
            with Image.open(folder/(data[key][1]+'.png')) as source:
                interpolation=Image.Resampling.LANCZOS if not col else Image.Resampling.NEAREST
                board.paste(source.convert('RGB').resize((w,h),interpolation),(x,41))
        board.save(review/(label+' · 精修与像素对照.png'))
    ref=next((reference/'建模辅助视图').glob('K *.png'))
    board=Image.new('RGB',(2*w+2*margin+gap,613),'#eeeae0');draw=ImageDraw.Draw(board)
    for col,(path,title) in enumerate([(ref,'布局参考'),(review/(data['K'][1]+'.png'),'Blender 精修版')]):
        x=margin+col*(w+gap);draw.text((x,9),title,font=font,fill='#293932')
        with Image.open(path) as img:
            shot=img.convert('RGB');shot.thumbnail((w,556),Image.Resampling.LANCZOS)
            board.paste(shot,(x+(w-shot.width)//2,41+(556-shot.height)//2))
    board.save(review/'集市布局 · 参考与实模.jpg',quality=94,subsampling=0)


if __name__=='__main__':
    libs=repo/'out/cy2';modules={}
    for name,path in [('three','three.module.min.js'),('loader','GLTFLoader.js'),('orbit','OrbitControls.js'),('utils','BufferGeometryUtils.js')]:
        modules[name]=packed((libs/path).read_text(encoding='utf8').replace('../utils/BufferGeometryUtils.js','utils').encode())
    refs={};views={};previous={}
    for key,(label,title,caption,width,aspect) in data.items():
        png=review/(title+'.png')
        if not png.exists():raise FileNotFoundError(png)
        if not (review/'像素风'/png.name).is_file():raise FileNotFoundError(review/'像素风'/png.name)
        views[key]=dict(name=label,image=png.name,caption=caption,width=width or 165,aspect=aspect)
        if key in ('W','K'):
            stem='西街染坊与箍桶铺' if key=='W' else '集市铁匠铺与轮匠铺'
            detail=stem+' · 建模近景.png'
            for folder in (review,review/'像素风'):
                if not (folder/detail).is_file():raise FileNotFoundError(folder/detail)
            views[key].update(detail=detail,detailLabel=stem)
        if key in 'MAB':
            with Image.open(next(reference.glob('1-'+key+' *.png'))) as im:refs[key]=jpeg(im)
        if key=='E':
            with Image.open(next(reference.glob('1-M *.png'))) as im:
                refs[key]=jpeg(im.crop((920,240,1447,777)))
        if key in ('S','R'):
            with Image.open(next((reference/'建模辅助视图').glob(key+' *.png'))) as im:refs[key]=jpeg(im)
        if key in ('W','K'):
            with Image.open(next((reference/'建模辅助视图').glob('K *.png'))) as im:
                crop=im.crop((0,round(im.height*.07),round(im.width*.58),round(im.height*.75))) if key=='W' else im
                refs[key]=jpeg(crop)
        old=repo/'out/blender-valley/before-west-plaza'/(title+'.png')
        if key in ('J','M'):old=repo/'out/blender-valley/before-street-materials'/(title+'.png')
        if key in ('W','K','L','M'):old=repo/'out/blender-valley/before-hillside-row'/(title+'.png')
        if key in ('V','W','J','M','K','L') and old.is_file():
            with Image.open(old) as im:previous[key]=jpeg(im)
    html=(here/'review.html').read_text(encoding='utf8')
    html=html.replace('THREE_LICENSE',(libs/'LICENSE').read_text(encoding='utf8'))
    html=html.replace('VIEW_DATA',json.dumps(views,ensure_ascii=False)).replace('REFERENCE_DATA',json.dumps(refs)).replace('PREVIOUS_DATA',json.dumps(previous))
    html=html.replace('MODULE_DATA',json.dumps(modules)).replace('MODEL_DATA',packed((repo/'art/chapter1/blender/河谷小镇.glb').read_bytes()))
    html=html.replace('PIXEL_GLB_DATA',packed((repo/'art/chapter1/blender/河谷小镇 · 像素风.glb').read_bytes()))
    (review/'河谷小镇 · 模型验收.html').write_text(html,encoding='utf8')
    compare_districts();compare_styles()
    with Image.open(next(reference.glob('1-M *.png'))) as master,Image.open(review/'果园双门与礼拜堂.png') as actual:
        size=(527,537);board=Image.new('RGB',(1094,617),'#f3f0e6');draw=ImageDraw.Draw(board)
        font=ImageFont.truetype('msyh.ttc',21)
        for x,label,pic in [(14,'概念参考',master.crop((920,240,1447,777))),(553,'Blender 实模',actual)]:
            draw.text((x,10),label,font=font,fill='#2d3c34')
            board.paste(pic.convert('RGB').resize(size,Image.Resampling.LANCZOS),(x,45))
        draw.text((14,585),'左侧矮墙石拱　 /　右上红瓦外门与街内小门　 /　右下礼拜堂遗址',font=ImageFont.truetype('msyh.ttc',15),fill='#4c5d53')
        board.save(review/'果园双门 · 同机位对照.jpg',quality=94,subsampling=0)
    entry=review.parent/'第一章 · 河谷小镇.html'
    link='Blender重制/河谷小镇 · 模型验收.html'
    wrapper=('<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>第一章 · 河谷小镇</title>'
             f'<a href="{link}">打开第一章 Blender 模型验收</a><script>'
             f'const target=new URL("{link}",location.href);target.search=location.search;'
             'target.hash=location.hash;location.replace(target.href);</script></html>')
    if entry.is_file() and not entry.read_bytes().startswith(b'<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>'):
        previous=entry.read_bytes();backup=entry.with_name('上一版 · 河谷小镇.html')
        if backup.is_file() and backup.read_bytes()!=previous:
            backup=entry.with_name('上一版 · 河谷小镇 '+hashlib.sha256(previous).hexdigest()[:8]+'.html')
        if not backup.is_file():backup.write_bytes(previous)
    entry.write_text(wrapper,encoding='utf8')
