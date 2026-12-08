"""Measured cut through the upstream bluff. All coordinates and UVs are from its actual faces."""
from pathlib import Path
import json
SEAM=-20.
PROFILE=json.loads((Path(__file__).parent/'west-crest.json').read_text())
# The overhanging toe has a second (lower) contour under the crest.
def section_at(x):
    choices=[]
    for mat,a,b in PROFILE:
        if a[0]-.000001<=x<=b[0]+.000001:
            t=max(0.,min(1.,(x-a[0])/(b[0]-a[0])))
            choices.append((tuple(u+(v-u)*t for u,v in zip(a,b)),mat))
    if choices:return max(choices,key=lambda item:item[0][1])
    if x<PROFILE[0][1][0]:
        p=PROFILE[0][1];return ((x,p[1]-.22*min(8.,p[0]-x),x/3.60,-SEAM/3.60),'road/frost_verge')
    return (PROFILE[-1][-1],PROFILE[-1][0])
XS=sorted({v[0] for _,a,b in PROFILE for v in (a,b)})

