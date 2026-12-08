"""Empty checkpoint stall and surviving camp fittings beside the snow gate."""
from stone import *
from landing_sets import crate,barrel
def build():
    with frame(-.64,47.66,5.34,seed=2525):
        group('208 Pass market / Patched occupation awning, bent pegs, ration counter and shuttered chests')
        for x in (-1.11,1.11):
            for y in (-.68,.68):
                beam((x,y,-.18),(x,y,1.61 if y<0 else 2.06),.105,.128)
        for y,h in [(-.68,1.61),(.68,2.06)]:beam((-1.23,y,h),(1.23,y,h),.105,.10)
        for j in range(9):
            x0=-1.27+j*.281;x1=x0+.281
            mat='ivory' if j%2==0 else 'madder'
            for k in range(3):
                a=k/3;b=(k+1)/3
                def point(x,t):return (x,.75-1.53*t,2.13-.40*t-.13*math.sin(t*math.pi)+.02*math.cos(j*.73))
                ps=[point(x0,a),point(x0,b),point(x1,b),point(x1,a)]
                poly(mat,ps,[(j*.25,0),(j*.25,1),((j+1)*.25,1),((j+1)*.25,0)])
            l=point(x0,1);r=point(x1,1)
            if j not in (2,3):poly(mat,[l,(x0+.04,-.82,l[2]-.16),(x1-.04,-.82,r[2]-.16),r],[(0,0),(.05,.85),(.95,.85),(1,0)])
        for x in (-1,1):
            for y in (-.38,.30):beam((x,y,-.01),(x,y,.79),.11,.11)
        box(0,-.04,.72,2.19,1.04,.12,'postwood')
        crate(.40,.02,.84,.46);crate(.87,-.07,.84,.31);barrel(-.86,.09,.84,.155,.32)
        barrel(1.47,.09,-.02,.25,.67);barrier(0,0,2.32,1.47)
        beam((-1.11,-.68,1.58),(-1.46,-1.09,.12),.036,.036,'wick')
        beam((-1.46,-1.09,-.12),(-1.48,-1.09,.20),.075,.075)

