"""Turns the saved layers of one part into flat shapes. The method of vec.py, reading the .npz files of the catalogs."""
import numpy as np
from PIL import Image,ImageDraw
SS=4; Q=8   # layers are 4x; stored units are eighths of an icon pixel
BLACK,SEAM,TOP,LOW=0xFF000000,0xD92B2A30,0xFFF4F0B8,0xFFE68FF2
def trace(M):
    """closed outlines of a mask along its pixel edges; holes run the other way"""
    M=np.pad(M,1); nxt={}
    def add(m,a,b):
        ys,xs=np.where(m)
        for y,x in zip(ys.tolist(),xs.tolist()): nxt.setdefault((x+a[0],y+a[1]),[]).append((x+b[0],y+b[1]))
    add(M&~np.roll(M,1,0),(0,0),(1,0)); add(M&~np.roll(M,-1,1),(1,0),(1,1)); add(M&~np.roll(M,-1,0),(1,1),(0,1)); add(M&~np.roll(M,1,1),(0,1),(0,0)); out=[]
    while nxt:
        s=next(iter(nxt)); c=[s]; p=s; d=None
        while True:
            o=nxt[p]; i=0
            if len(o)>1 and d: i=min(range(len(o)),key=lambda i:-(d[0]*(o[i][1]-p[1])-d[1]*(o[i][0]-p[0])))
            q=o.pop(i)
            if not o: del nxt[p]
            d=(q[0]-p[0],q[1]-p[1]); p=q
            if p==s: break
            c.append(p)
        out.append(np.array(c,float)-1)
    return out
def simplify(c,eps):
    n=len(c); far=int(np.hypot(*(c-c[0]).T).argmax()); a=np.vstack([c,c[:1]]); keep=np.zeros(n+1,bool); keep[[0,far,n]]=True; st=[(0,far),(far,n)]
    while st:
        i,j=st.pop()
        if j-i<2: continue
        v=a[j]-a[i]; r=a[i+1:j]-a[i]; L=np.hypot(*v); d=np.abs(v[0]*r[:,1]-v[1]*r[:,0])/L if L>0 else np.hypot(r[:,0],r[:,1]); k=int(d.argmax())
        if d[k]>eps: k+=i+1; keep[k]=True; st+=[(i,k),(k,j)]
    return a[:-1][keep[:-1]]
def rings(M,ox,oy,eps=.8,least=10):
    r=[]
    for c in trace(M):
        x,y=c[:,0],c[:,1]
        if abs((x*np.roll(y,-1)-y*np.roll(x,-1)).sum())/2<least: continue
        s=simplify(c,eps)
        if len(s)>2: r.append([(round((a/SS+ox)*Q),round((b/SS+oy)*Q)) for a,b in s.tolist()])
    return r
LEVELS=((10,.8,16),(9,1.05,32),(7,1.3,56),(6,1.6,90)); MOST=3500
def part(npz,icon,base=None):
    """base: the icon with what the part does away with cleaned off, if there is one"""
    for lv in LEVELS:
        o=part_at(npz,icon,base,*lv)
        if sum(len(p) for _,r in o[0] for p in r)<=MOST: break
    return o
def part_at(npz,icon,base,TONES,EPS,LEAST):
    """layers [(argb, rings)] in HUD icon pixels; icon: the HUD picture, h,w,4 in 0..1. The first `under` of them belong under all other parts."""
    z=np.load(npz); b=z['box'].tolist(); W=icon.shape[1]; ox,oy=W-b[2],b[1]
    fl=z['fill'][:,::-1].astype(np.float32)/255; O=z['outline'][:,::-1]>127; S=z['seam'][:,::-1]>76; F=fl[...,3]>.5; h,w=F.shape
    inner=np.zeros((h//SS,w//SS),bool); cover=inner.copy(); y0,x0=max(oy,0),max(ox,0); y1,x1=min(oy+h//SS,icon.shape[0]),min(ox+w//SS,W)
    if y1>y0 and x1>x0: q=icon[y0:y1,x0:x1]; inner[y0-oy:y1-oy,x0-ox:x1-ox]=(q[...,3]>.78)&(q[...,:3].max(2)>.16)
    if base is not None and y1>y0 and x1>x0:   # colour that the cleaned icon has no more becomes part of the outline
        k=(slice(y0-oy,y1-oy),slice(x0-ox,x1-ox)); q=base[y0:y1,x0:x1]; ib=(q[...,3]>.78)&(q[...,:3].max(2)>.16); cover[k]=inner[k]&~ib; inner[k]&=ib
    inner=np.kron(inner,np.ones((SS,SS),bool)); out=[]; under=0
    r=rings((O|np.kron(cover,np.ones((SS,SS),bool)))&~(inner&~F),ox,oy)
    if r: out.append((BLACK,r)); under=1
    S&=~F
    if S.sum()>30:
        r=rings(S,ox,oy,.8,30)
        if r: out.append((SEAM,r))
    if F.any():
        C=fl[...,:3][F]; sp=[np.abs(C-np.array(c)).max(1)<.012 for c in((.955,.94,.72),(.90,.56,.95))]; lab=np.full(len(C),-1); rest=~(sp[0]|sp[1]); n=0; cols=[]
        if rest.any():
            R=C[rest]; warm=(R[:,0]-R[:,2]>.1); a=np.zeros(len(R),int)
            for grp,k in((~warm,TONES),(warm,6)):
                if grp.sum()<10: a[grp]=0 if n else a[grp]; continue
                l=R[grp]@np.array([.3,.59,.11],np.float32); lo,hi=l.min(),l.max(); k=max(1,min(k,int((hi-lo)*255/5)+1)); cen=np.linspace(lo,hi,k)
                H,e=np.histogram(l,256,(lo,hi+1e-6)); m=(e[:-1]+e[1:])/2   # k-means on the histogram
                for _ in range(20):
                    t=np.abs(m[:,None]-cen).argmin(1); cen=np.array([np.average(m[t==i],weights=H[t==i]) if H[t==i].sum() else cen[i] for i in range(k)])
                a[grp]=n+np.abs(l[:,None]-cen).argmin(1); n+=k
            lab[rest]=a
        lab[sp[0]]=n; lab[sp[1]]=n+1; img=np.full(F.shape,-1); img[F]=lab
        cnt=np.bincount(lab,minlength=n+2); ids=[i for i in range(n+2) if cnt[i]>=(10 if i>=n else LEAST)]; ids.sort(key=lambda i:(1,i) if i>=n else (0,-cnt[i]))
        for j,i in enumerate(ids):
            col=TOP if i==n else LOW if i==n+1 else 0xFF000000|sum(int(v)<<s for v,s in zip(np.round(C[lab==i].mean(0)*255),(16,8,0)))
            r=rings(F if j==0 else np.isin(img,ids[j:]),ox,oy,EPS if j else .8,LEAST if i<n else 10)
            if r: out.append((col,r))
    return out,under
def low():
    import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1),0x4000)   # the game goes first
def paint(layers,Z=1):
    """(picture h,w,4 premultiplied, x, y of its corner in icon pixels) of flat shapes, antialiased by drawing 4*Z larger"""
    K=Z*4; P=np.array([p for _,rs in layers for r in rs for p in r])/Q; x0,y0=np.floor(P.min(0)).astype(int)-1; x1,y1=np.ceil(P.max(0)).astype(int)+1; w,h=x1-x0,y1-y0; acc=np.zeros((h*Z,w*Z,4),np.float32)
    for col,rs in layers:
        i=Image.new('L',(w*K,h*K)); d=ImageDraw.Draw(i)
        # outlines first, then what is inside them, by size: holes run the other way
        L=[]
        for r in rs:
            a=np.array(r,float)/Q; X,Y=a[:,0],a[:,1]; L.append(((X*np.roll(Y,-1)-Y*np.roll(X,-1)).sum()/2,a))
        for A,a in sorted(L,key=lambda q:-abs(q[0])): d.polygon([tuple(p) for p in ((a-[x0,y0])*K-.5).tolist()],fill=255 if A>0 else 0)
        a=(np.asarray(i,np.float32).reshape(h*Z,4,w*Z,4).mean((1,3))[...,None]/255)*((col>>24)/255); c=np.array([(col>>16&255)/255,(col>>8&255)/255,(col&255)/255],np.float32)
        acc[...,:3]=c*a+acc[...,:3]*(1-a); acc[...,3:]=a+acc[...,3:]*(1-a)
    return acc,int(x0),int(y0)
