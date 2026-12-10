"""Painted 72 × 64 sailcloth: sewn bolt edges, repaired panels and frayed hems."""
from pathlib import Path
from PIL import Image,ImageDraw
def bake():
    im=Image.new('RGB',(72,64),'#c6b897');p=ImageDraw.Draw(im)
    for y in range(64):
        for x in range(72):
            tone=((x//8)*3+(y//8)*5)%7
            if (x+7*y)%19==0:p.point((x,y),fill=(199+tone,185+tone,153+tone))
            if y%8==0 and 2<x%17<13:p.point((x,y),fill='#b6a481')
    for x in (1,26,49,70):
        p.line((x,0,x,64),fill='#9b876c')
        for y in range(0,64,4):p.line((x+1,y,x+1,y+1),fill='#e3d5ab')
    for y in (2,61):
        p.line((0,y,72,y),fill='#b8a180')
        for x in range(1,71,5):p.line((x,y-1,x+2,y-1),fill='#e7d6ad')
    for x,y in [(13,16),(39,43),(59,23)]:
        p.polygon([(x,y-3),(x+2,y-1),(x+4,y),(x+1,y+2),(x,y+5),(x-1,y+2),(x-3,y+1),(x-1,y)],fill='#605346')
        p.line((x+1,y+5,x+3,y+3),fill='#a18f76')
    im.save(Path(__file__).resolve().parents[2]/'Assets/town/sail_linen.png')
if __name__=='__main__':bake()

