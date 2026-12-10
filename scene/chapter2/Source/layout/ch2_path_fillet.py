"""Round the constrained switchbacks before their raised steps and railings are extruded."""
import math
import numpy as np


def cubic(control):
    control=np.asarray(control,'d');n=len(control)
    knots=np.r_[[0.]*3,np.arange(n-2),[n-3.]*3]
    t=np.linspace(0,n-3,161)
    k=np.clip(np.searchsorted(knots,t,side='right')-1,3,n-1)
    D=np.stack([control[k-3+j] for j in range(4)],axis=1)
    for r in range(1,4):
        for j in range(3,r-1,-1):
            a=knots[k-3+j];b=knots[k+1+j-r]
            alpha=((t-a)/(b-a))[:,None]
            D[:,j]=(1-alpha)*D[:,j-1]+alpha*D[:,j]
    return D[:,3]


def round_switchback(path,start,end):
    """Choose the least lateral movement that leaves room for the inside rail.

    Short straight portal sills retain both end cross sections. The spline
    follows the original stakes, including their surveyed elevations.
    """
    original=np.array(path.p)
    length=np.asarray(path.s);L=length[-1];p,q=original[0],original[-1]
    def location(s):return np.column_stack([np.interp(s,length,original[:,k]) for k in range(3)])
    a=p+np.asarray(start)*.40;b=q+np.asarray(end)*.40
    probes=np.linspace(0,1,90);reference=location(probes*L)
    best=None
    for spacing in (2.6,3.6,4.8,6.):
        for entry in (1.4,2.1,3.0,4.0):
            for exit in (1.4,2.1,3.0,4.0):
                begin=entry+1.65;last=L-exit-1.65
                pts=location(np.linspace(begin,last,max(1,round((last-begin)/spacing)+1))) if begin<last else []
                curve=cubic([a,a+np.asarray(start)*entry,*pts,b+np.asarray(end)*exit,b])
                coords=np.vstack((p,curve,q))
                ds=np.linalg.norm(np.diff(coords[:,:2],axis=0),axis=1)
                direction=np.diff(coords[:,:2],axis=0)/np.maximum(ds[:,None],1.e-10)
                turns=np.arccos(np.clip((direction[1:]*direction[:-1]).sum(1),-1,1))
                curvature=np.max(2*turns/np.maximum(ds[:-1]+ds[1:],1.e-5))
                s=np.r_[0.,np.cumsum(ds)];check=np.column_stack([np.interp(probes*s[-1],s,coords[:,k]) for k in (0,1)])
                dev=np.linalg.norm(check-reference[:,:2],axis=1)
                score=40*max(0.,curvature-.34)+.7*dev.max()+dev.mean()+.18*curvature
                if best is None or score<best[0]:best=(score,coords)
    return best[1]


def grade_landings(path,width,limit=None,exit_sill=.58):
    """Spend the ascent on the runs where the inside tread still has depth."""
    xy=np.array(path.p)[:,:2];s=np.asarray(path.s)
    stop=len(s)-1 if limit is None else int(np.searchsorted(s,limit))
    xy=xy[:stop+1];s=s[:stop+1]
    side=np.array([path.side(float(t))[:2] for t in s])
    ds=np.diff(s);u=np.diff(xy,axis=0)/ds[:,None]
    inside=ds-np.abs((np.diff(side,axis=0)*u).sum(1))*width*.52
    factor=np.clip(inside/ds,0,1)
    # A return whose inside edge doubles back is one level turning landing.
    # Keep the next real riser outside the overlap of the two side edges.
    mids=(s[1:]+s[:-1])*.5
    for at in mids[factor<.34]:
        factor=np.minimum(factor,np.clip((abs(mids-at)-.78)/.82,0,1))
    factor*=np.clip(np.minimum(mids,s[-1]-mids)/.58,0,1)
    za,zb=path.p[0].z,path.p[stop].z
    # Fit the rise at both ends without concentrating it into a steep central
    # ramp when several closely spaced bends consume most of a short route.
    rise=abs(zb-za);cap=max(1.25,1.24*rise/s[-1])
    sill=(mids>=.58)&(mids<=s[-1]-exit_sill)
    lo,hi=0.,1.
    for _ in range(26):
        mid=(lo+hi)*.5;profile=np.maximum(factor,mid)*sill
        if rise*profile.max()>cap*(ds@profile):lo=mid
        else:hi=mid
    factor=np.maximum(factor,hi)*sill
    gained=np.r_[0,np.cumsum(ds*factor)]
    for p,t in zip(path.p,gained):p.z=za+(zb-za)*t/gained[-1]

