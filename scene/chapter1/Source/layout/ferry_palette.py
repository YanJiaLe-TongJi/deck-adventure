"""Paint a one-metre pitch survey into the west quay's cobbles and muddy margins."""
import numpy as np
from PIL import Image
from street_palette import road_distance,box_distance,ROOT
import west_survey as west
from ferry_survey import WEST,axis
def bake():
    size=4096;px=(np.arange(size,dtype=np.float32)+.5)/size
    x=west.ATLAS_X+west.ATLAS_SIZE*px[None,:];out=np.empty((size,size,3),np.uint8)
    def image(name):return np.array(Image.open(ROOT/(name+'.png')).convert('RGB'),dtype=np.float32)
    sod=image('verge');setts=image('setts');earth=image('road/frost_verge');mud=image('dirt')
    def sample(tile,x,y,period):
        h,w=tile.shape[:2]
        return tile[np.floor(-y*h/period).astype(int)%h,np.floor(x*w/period).astype(int)%w]
    roads=[[(WEST,axis(WEST),1.31),(-23.2,-39.22,1.65),(-25.9,-38.75,2.08),(-26.65,-34.71,1.52),(-26.24,-29.75,1.39)],
           [(-24.0,-40.0,1.73),(-25.07,-42.25,1.42),(-24.10,-43.38,1.18)],
           [(-26.3,-38.90,1.92),(-29.7,-37.,1.52),(-34.9,-35.4,1.46)]]
    roads+=list(west.ROADS.values())
    roads.append([(-35.08,-36.20,1.38),(-33.14,-35.22,1.05),(-32.05,-34.0,.85),(-32.05,-30.76,.85),(-32.22,-26.39,1.28)])
    # Match source UVs of the existing gneiss/frost bluff at the measured north cut.
    from west_crest import section_at
    samples=[section_at(float(xx)) for xx in x[0]]
    crest_u=np.array([v[0][2] for v in samples]);crest_v=np.array([v[0][3] for v in samples])
    crest_mat=np.array([v[1] for v in samples])
    rock_tiles={name:image(name) for name in set(crest_mat)}
    for j in range(0,size,64):
        y=west.ATLAS_N-west.ATLAS_SIZE*px[j:j+64,None]
        d=np.minimum.reduce([road_distance(x,y,r) for r in roads])
        d=np.minimum(d,box_distance(x,y,-28.72,-40.36,-23.60,-33.62))
        for cx,cy,rx,ry in [(*west.TOWER,2.55,2.98),(*west.MILL_HOUSE,3.0,2.60),(*west.GATE_HOUSE,2.99,2.55)]:
            d=np.minimum(d,(np.hypot((x-cx)/rx,(y-cy)/ry)-1)*min(rx,ry))
        wob=.21*np.sin(2.11*x+.9*y)+.23*np.sin(1.22*y-.77*x)
        margin=np.clip((d+wob+.48)/1.10,0,1)
        stone=sample(setts,x,y,2.28)*[.91,.91,.95]
        dirt=sample(mud,x,y,2.75)*[.78,.77,.80]
        raw_fringe=sample(earth,x,y,2.70)
        frost=np.clip(.3+.34*np.sin(y*.67+x*.46)+.18*np.sin(x*1.48-y*.69),.04,.77)
        fringe=dirt+(raw_fringe-dirt)*frost[...,None]
        toverge=np.clip((d+wob-.48)/1.49,0,1)[...,None]
        ground=dirt+(fringe-dirt)*toverge
        # Outside the used roadstead, weathered turf and pockets of tawny upland grass.
        sward=sample(sod,x,y,2.70)*[.85,.85,.71]
        outer=np.clip((-x-29)/6,0,1)+np.clip((y+34)/7,0,1)
        blend=np.minimum(outer,1)*toverge[...,0]*np.clip(.59+.22*np.sin(.31*x-.51*y),0,1)
        ground+=(sward-ground)*blend[...,None]
        paint=stone+(ground-stone)*margin[...,None]
        if np.max(y)>-24.3 and np.min(y)<-18.5:
            line=np.empty_like(paint)
            for name,tile in rock_tiles.items():
                mask=crest_mat==name
                uu=crest_u[mask]
                vv=crest_v[mask]+(-20-y)/3.60
                line[:,mask]=tile[np.floor(vv*tile.shape[0]).astype(int)%tile.shape[0],
                                  np.floor(uu*tile.shape[1]).astype(int)%tile.shape[1]]
            along=np.clip((y+24.0)/4.0,0,1);along*=along*(3-2*along)
            paint+=(line-paint)*along[...,None]
        out[j:j+len(y)]=np.clip(paint,0,255)
    Image.fromarray(out).save(ROOT/'town/ferry_quay.png',compress_level=4)
if __name__=='__main__':bake()

