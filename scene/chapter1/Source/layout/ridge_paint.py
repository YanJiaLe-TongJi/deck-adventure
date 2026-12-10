"""World-aligned pixel paint for snow tongues and scree below the northern skyline."""
from pathlib import Path
import random
import numpy as np
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[2]/'Assets'
def paint():
    rr=random.Random(7824);im=Image.new('RGB',(96,96),'#575863');d=ImageDraw.Draw(im)
    for i in range(1800):
        x=rr.randrange(96);y=rr.randrange(96);sz=rr.randrange(2,8)
        col=rr.choice(('#474b55','#50525c','#585961','#62626a','#69696f','#646367','#777478'))
        for dx in (-96,0,96):
            for dy in (-96,0,96):
                a=x+dx;b=y+dy;d.polygon([(a,b),(a+sz,b-1),(a+sz-2,b+1),(a+1,b+1+int(i%4==0))],fill=col)
    talus=np.asarray(im);snow=np.asarray(Image.open(root/'town/alpine_snow.png').convert('RGB'));ori=np.asarray(Image.open(root/'town/east_paving.png').convert('RGB'))
    D=32;w,h=116*D,36*D;out=np.empty((h,w,3),'u1')
    x=-44+(np.arange(w)[None,:]+.5)/D
    sat=lambda v:np.clip(v,0,1)
    for row in range(0,h,24):
        y=83-(np.arange(row,min(row+24,h))[:,None]+.5)/D
        rock=talus[np.floor(-y*32).astype(int)%96,np.floor(x*32).astype(int)%96].astype('f4')
        ice=snow[np.floor(-y*24).astype(int)%64,np.floor(x*24).astype(int)%64].astype('f4')*[.84,.88,.92]
        field=.38*np.sin(x*.41+y*.27)+.26*np.sin(y*.63-x*.20)+.17*np.cos(x*1.12+y*.58)+.095*np.sin(2.25*x-1.71*y)+(rock[...,0]-87)*.004
        level=(y-62.)*.11+.20*np.cos(x*.15)
        valley=sat((y-50)/3)*sat((67-y)/3)*sat((x-4)/3)*sat((30-x)/3)
        ledge=np.cos((y-.29*np.sin(.9*x)-1.1*np.sin(.28*x))*.93)
        level+=valley*(.68+.44*ledge)
        mask=sat((level+field-.28)*2.5)
        shade=.91+.055*np.cos(x*.32-y*.13)+.044*np.sin(x*.73+y*.45)
        tone=(rock*(1-mask[...,None])+ice*mask[...,None])*shade[...,None]
        base=ori[np.floor((52-y)/80*ori.shape[0]).astype(int)%ori.shape[0],np.floor((x+12)/80*ori.shape[1]).astype(int)%ori.shape[1]]
        f=1-(1-sat((y-52)/3.4))*sat((x-19)/3.0)
        out[row:row+len(y)]=np.uint8(np.clip(base+(tone-base)*f[...,None],0,255))
    Image.fromarray(out).save(root/'town/alpine_ridge.png',compress_level=3)
if __name__=='__main__':paint()

