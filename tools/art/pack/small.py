"""the few image functions skin.py needs, in numpy"""
import numpy as np
from PIL import Image
def box(a,r,ax):
    n=a.shape[ax]; c=np.cumsum(np.pad(a,[(r+1,r) if i==ax else (0,0) for i in range(a.ndim)],mode='edge'),ax,dtype=np.float64); return ((np.take(c,np.arange(2*r+1,2*r+1+n),ax)-np.take(c,np.arange(0,n),ax))/(2*r+1)).astype(np.float32)
def gauss(a,s):
    if s>=3:   # three box blurs
        r=max(int((np.sqrt(4*s*s+1)-1)/2+.5),1)
        for ax in(0,1):
            for _ in range(3): a=box(a,r,ax)
        return a
    r=max(int(s*3+.5),1); k=np.exp(-.5*(np.arange(-r,r+1)/s)**2); k/=k.sum(); a=a.astype(np.float32)
    for ax in(0,1):
        p=np.pad(a,[(r,r) if i==ax else (0,0) for i in range(a.ndim)],mode='edge'); n=a.shape[ax]; o=np.zeros_like(a)
        for i,w in enumerate(k): o+=np.float32(w)*p[(slice(None),)*ax+(slice(i,i+n),)]
        a=o
    return a
def grad(a,s): gy,gx=np.gradient(gauss(a,s)); return np.hypot(gx,gy)
def zoom(a,s): return np.array(Image.fromarray(a.astype(np.float32)).resize((max(round(a.shape[1]*s),1),max(round(a.shape[0]*s),1)),Image.BILINEAR))
def sample(a,v,u,edge=False):
    """a at rows v, columns u, between pixels; outside: 0, or the nearest pixel"""
    h,w=a.shape[:2]; ok=(v>=0)&(u>=0)&(v<=h-1)&(u<=w-1); v=np.clip(v,0,h-1.001); u=np.clip(u,0,w-1.001); i=v.astype(int); j=u.astype(int); f=v-i; g=u-j
    if a.ndim==3: f=f[...,None]; g=g[...,None]; ok=ok[...,None]
    r=(a[i,j]*(1-g)+a[i,j+1]*g)*(1-f)+(a[i+1,j]*(1-g)+a[i+1,j+1]*g)*f; return r if edge else r*ok
def search(f,x,step,lim,tol=.01):
    """pattern search"""
    x=np.array(x,float); step=np.array(step,float); v=f(x); k=1.
    while k>tol:
        go=False
        for i in range(len(x)):
            for d in(1,-1):
                y=x.copy(); y[i]=np.clip(y[i]+d*k*step[i],*lim[i]); w=f(y)
                if w<v-1e-7: x,v,go=y,w,True; break
        if not go: k/=2
    return x,v
