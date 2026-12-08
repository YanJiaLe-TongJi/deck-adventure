"""Transfer the original stair, rail clearances and gallery alongside the surveyed timber lookout."""
import json
import struct
import numpy as np
from layout import ROOT,ORDER,ORIGINS
from north_plan import COURT

SHIFT=(17.5,16.,2.20)
def relocate(cells,height,region,X,Y):
    post_id=ORDER.index('post')+1
    # Clear the former lookout, pickets and tent. The stone curtain and watchhouse
    # still occupy their original foundations at the north edge of the lower ward.
    freed=(X>=16.76)&(X<=29.46)&(Y>=15.72)&(Y<22.08)
    masonry=(X<18.58)&(Y>18.78)&(Y<20.10)
    cells[freed]=~masonry[freed];height[freed]=2.46;region[freed]=post_id

    src=ROOT/'Assets/nodes/post'
    cfg=json.loads((src/'stage.json').read_text('utf8'))
    data=(src/'walk.bin').read_bytes();w,h,x0,y0,pitch=struct.unpack_from('<2i3f',data)
    mask=np.frombuffer(data,'u1',offset=20).reshape(h,w)
    ox,oy,oz=(a+b for a,b in zip(ORIGINS['post'],SHIFT))
    px=X-ox;py=Y-oy
    patch=(px>=.65)&(px<=14.44)&(py>=.30)&(py<=8.91)
    xx=px[patch];yy=py[patch]
    i=np.clip(np.rint((xx-x0)/pitch).astype(int),0,w-1)
    j=np.clip(np.rint((yy-y0)/pitch).astype(int),0,h-1)
    free=mask[j,i].astype(bool)
    # The guardroom and rear stone curtain belong to the lower court.
    free|=(xx<1.14)&(yy>3.05)&(yy<6.06)
    z=np.full(len(xx),COURT,'f4')
    for l,b,r,t,h in cfg['walk_surfaces']:
        if h<=1.09:continue
        hit=(xx>=l)&(xx<=r)&(yy>=b)&(yy<=t)
        z[hit]=np.maximum(z[hit],oz+h)
    cells[patch]=free;height[patch]=z;region[patch]=post_id

