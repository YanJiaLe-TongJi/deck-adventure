"""Bake the surveyed rock UVs and painted cobble lanes into the same ground material."""
from pathlib import Path
from PIL import Image
import numpy as np
import terrace_plan as s
import terrace_survey as survey
HERE=Path(__file__).resolve().parent;assets=HERE.parents[1]/'Assets'
def bake():
    # Atlas covers 40 x 48 metres at 64 texels/metre. Image V grows south.
    pitch=64;w,h=2560,3072
    x0,y1=-49.,22.
    result=np.zeros((h,w,3),'u1');buffer=np.full((h,w),-100,'f4')
    data=np.load(HERE/'terrace-subsoil.npz');tiles={}
    for n in data['names']:
        tiles[str(n)]=np.array(Image.open(assets/(str(n)+'.png')).convert('RGB'))
    for tri,idx in zip(data['triangles'],data['material']):
        m=tiles[str(data['names'][idx])];a,b,c=tri.astype('f8');d=b-a;e=c-a;den=d[0]*e[1]-d[1]*e[0]
        if abs(den)<1e-9:continue
        col=max(0,int((min(tri[:,0])-x0)*pitch));right=min(w,int((max(tri[:,0])-x0)*pitch)+1)
        row=max(0,int((y1-max(tri[:,1]))*pitch));end=min(h,int((y1-min(tri[:,1]))*pitch)+1)
        if right<=col or end<=row:continue
        xx=(np.arange(col,right)[None,:]+.5)/pitch+x0-a[0]
        yy=y1-(np.arange(row,end)[:,None]+.5)/pitch-a[1]
        u=(xx*e[1]-yy*e[0])/den;v=(d[0]*yy-d[1]*xx)/den
        z=a[2]+d[2]*u+e[2]*v;buf=buffer[row:end,col:right]
        hit=(u>=-1e-6)&(v>=-1e-6)&(u+v<=1.000001)&(z>=buf)
        if not hit.any():continue
        U=a[3]+d[3]*u[hit]+e[3]*v[hit];V=a[4]+d[4]*u[hit]+e[4]*v[hit]
        result[row:end,col:right][hit]=m[(V*m.shape[0]//1).astype(int)%m.shape[0],(U*m.shape[1]//1).astype(int)%m.shape[1]]
        buf[hit]=z[hit]
    from street_palette import road_distance
    sett=np.array(Image.open(assets/'setts.png').convert('RGB'));mud=np.array(Image.open(assets/'dirt.png').convert('RGB'))
    xx=x0+(np.arange(w,dtype='f4')[None,:]+.5)/pitch
    for i in range(0,h,56):
        yy=y1-(np.arange(i,min(h,i+56),dtype='f4')[:,None]+.5)/pitch
        d=np.minimum.reduce([road_distance(xx,yy,[(x,y,r) for x,y,z,r in road]) for road in list(s.ROADS.values())+s.BRANCHES])
        for x,y,rx,ry,z in s.PADS:
            d=np.minimum(d,np.maximum(abs(xx-x)-rx,abs(yy-y)-ry))
        old=result[i:i+len(yy)].astype('f4')
        def uv(tile,period):
            return tile[np.floor(-yy*tile.shape[0]/period).astype(int)%tile.shape[0],np.floor(xx*tile.shape[1]/period).astype(int)%tile.shape[1]].astype('f4')
        stone=uv(sett,2.20)*[.96,.91,.87]
        soil=uv(mud,2.76)*[.82,.78,.72]
        # Exposed sett crowns break up the ragged edge of the earthen shoulder.
        d=d+.21*np.sin(xx*1.69+yy*.79)+.17*np.cos(yy*2.08-xx*.67)+(stone[...,0]-105)*.0022
        margin=np.clip((d+.20)/.99,0,1)[...,None]
        surface=stone+(soil-stone)*margin
        alpha=np.clip((1.14-d)/1.02,0,1)*np.clip((yy+25)/.9,0,1)*np.clip((-12.1-xx)/1.3,0,1)
        old=old+(surface-old)*alpha[...,None]
        result[i:i+len(yy)]=old.clip(0,255).astype('u1')
    Image.fromarray(result).save(assets/'town/terrace_lanes.png',compress_level=4)
if __name__=='__main__':bake()

