"""wraps.py OUT.json [SHEET.png]: the patterns of the game's wraps as flat shapes, from source/paint/wraps (pictures and wraps.json)
{item: {name, per: repeats against the usual 4, layers: [[argb, rings]]}}; rings in 1/4096 of the tile, which repeats in both directions; the first layer is the whole tile, without a colour where the gun shows through."""
import sys,os,json; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
DIR=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','source','paint','wraps')+'/'
N=256; UNIT=4096; MOST=1800
lin=lambda v: np.where(v<=.04045,v/12.92,((v+.055)/1.055)**2.4)
def lab(c):
    c=lin(c/255.)@np.array([[.4124,.2126,.0193],[.3576,.7152,.1192],[.1805,.0722,.9505]])/np.array([.9505,1,1.089]); f=np.where(c>.008856,np.cbrt(c),7.787*c+16/116); return np.stack([116*f[...,1]-16,500*(f[...,0]-f[...,1]),200*(f[...,1]-f[...,2])],-1)
def wrapped(a,f,r=3):
    """a filter that sees the neighbouring tiles"""
    p=np.pad(a,((r,r),(r,r))+((0,0),)*(a.ndim-2),mode='wrap'); return np.asarray(f(Image.fromarray(p)))[r:-r,r:-r]
def size(im,n): return np.asarray(Image.fromarray(im).resize((n,n),Image.BOX if im.shape[0]>=n else Image.BICUBIC))
def layered(w):
    """the patterns made of a base colour and up to four masks, each with its own size, place and strength"""
    c=np.zeros((N,N,3))+w['base']; yy,xx=np.mgrid[0:N,0:N]/N
    for m in w['masks']:
        a=np.asarray(Image.open(DIR+m['file']).convert('L'),float)/255; h=a.shape[0]; k=[max(1,round(v/w['tile'])) for v in m['tile']]; a=a[((yy*k[1]+m['at'][1])%1*h).astype(int),((xx*k[0]+m['at'][0])%1*h).astype(int)]; a=(a*m['strength'])[...,None]; c=c*(1-a)+np.array(m['rgb'])*a
    return c.round().astype(np.uint8)
def plates(w):
    """Bullet Proof: its picture is how light the metal is, in the second channel; the greys are in the settings"""
    g=np.asarray(Image.open(DIR+w['file']).convert('RGB'))[...,1]; return size(np.repeat(np.interp(g,[0,128,255],w['greys'])[...,None],3,2).round().astype(np.uint8),N)
def picture(w): return plates(w) if 'greys' in w else layered(w) if 'masks' in w else size(np.asarray(Image.open(DIR+w['file']).convert('RGB')),N)
def kmeans(P,W,k):
    cen=P[[int(W.argmax())]]
    while len(cen)<k:
        d=((P[:,None]-cen)**2).sum(2).min(1); i=int((d*W**.5).argmax())
        if d[i]<9: break
        cen=np.vstack([cen,P[i]])
    for _ in range(25): t=((P[:,None]-cen)**2).sum(2).argmin(1); cen=np.array([np.average(P[t==i],0,W[t==i]) if (t==i).any() else cen[i] for i in range(len(cen))])
    return cen
def tones(im,most=8):
    """(label of every pixel, colours): as few colours as describe the picture well"""
    from PIL import ImageFilter
    s=wrapped(im,lambda i:i.filter(ImageFilter.GaussianBlur(.6))); q=lab(s.astype(float)).reshape(-1,3); H,ix,n=np.unique((q/3).round().astype(int),axis=0,return_inverse=True,return_counts=True); ix=ix.ravel(); P=np.stack([np.bincount(ix,q[:,c])/n for c in range(3)],1); W=n.astype(float); last=None
    for k in range(2,most+1):
        cen=kmeans(P,W,k); t=((P[:,None]-cen)**2).sum(2); e=(np.sqrt(t.min(1))*W).sum()/W.sum()
        if last is not None and len(cen)<=len(last[0]): break
        last=(cen,t.argmin(1),e)
        if e<2.2: break
    L=last[1][ix].reshape(N,N); return L,last[2]
def smooth(L,k,least):
    """no specks, and edges without steps"""
    for r in (1,):
        v=np.stack([sum(np.roll(L==i,(dy,dx),(0,1)).astype(np.int16)*(2 if dx==dy==0 else 1) for dx in range(-r,r+1) for dy in range(-r,r+1)) for i in range(k)]); L=v.argmax(0)
    from skin import label
    for i in range(k):
        b=np.pad(L==i,24,mode='wrap'); C=label(b); n=np.bincount(C.ravel()); bad=np.isin(C,np.flatnonzero((n<least)&(np.arange(len(n))>0)))[24:-24,24:-24]
        if not bad.any(): continue
        Z=np.where(bad,-1,L)
        for _ in range(8):
            if not (Z<0).any(): break
            for ax,d in((0,1),(0,-1),(1,1),(1,-1)): r_=np.roll(Z,d,ax); Z=np.where(Z<0,r_,Z)
        L=np.where(Z<0,L,Z)
    return L
def tile_rings(M,eps):
    """outlines within the tile; where they meet its border the points stay, so that the next tile fits"""
    o=[]
    for c in trace(M):
        x,y=c[:,0],c[:,1]; e=((x<=0)|(x>=N)|(y<=0)|(y>=N)); n=len(c); keep=e&~(np.roll(e,1)&np.roll(e,-1)&(((np.roll(x,1)==x)&(np.roll(x,-1)==x))|((np.roll(y,1)==y)&(np.roll(y,-1)==y)))); k=np.flatnonzero(keep)
        if len(k)<2: s=simplify(c,eps)
        else:
            s=[]
            for a,b in zip(k,np.r_[k[1:],k[0]+n]):
                p=c[np.arange(a,b+1)%n]
                if b-a>1 and not e[np.arange(a,b+1)%n].all():
                    st=[(0,b-a)]; kp=np.zeros(b-a+1,bool); kp[[0,-1]]=True
                    while st:
                        i,j=st.pop()
                        if j-i<2: continue
                        v=p[j]-p[i]; r=p[i+1:j]-p[i]; L=np.hypot(*v); d=np.abs(v[0]*r[:,1]-v[1]*r[:,0])/L if L else np.hypot(r[:,0],r[:,1]); m=int(d.argmax())
                        if d[m]>eps: m+=i+1; kp[m]=True; st+=[(i,m),(m,j)]
                    p=p[kp]
                else: p=p[[0,-1]]
                s+=p[:-1].tolist()
            s=np.array(s)
        if len(s)>2: o.append([(round(a*UNIT/N),round(b*UNIT/N)) for a,b in s.tolist()])
    return o
def soft(im):
    """how it looks at the size of the icon"""
    from PIL import ImageFilter
    return lab(wrapped(im,lambda i:i.filter(ImageFilter.GaussianBlur(1.3)),6).astype(float))
def gloss(w):
    """the see-through ones: only the pattern, in two strengths, the gun as it is under it"""
    m,=w['masks']; a=size(np.asarray(Image.open(DIR+m['file']).convert('L')),N)/255.; A=m['strength']*.92; c=sum(v<<s for v,s in zip(m['rgb'],(16,8,0))); o=[[0,[[(0,0),(UNIT,0),(UNIT,UNIT),(0,UNIT)]]]]; done=0
    for t,to in((.3,A*.5),(.65,A)):
        r=tile_rings(smooth((a>t).astype(int),2,20)==1,.9); k=1-(1-to)/(1-done); done=to
        if r: o.append([round(255*k)<<24|c,r])
    return dict(name=w['name'],per=w['tile']/4,layers=o),sum(len(r) for _,rs in o for r in rs)
def flat(w):
    """with the number of colours that looks most like the picture with this many points"""
    if w.get('clear'): return gloss(w)
    im=picture(w); best=None; want=soft(im)
    for most in (3,4,5,6,8,10):
        L0,_=tones(im,most)
        for eps,least in((.7,10),(.85,14),(1,20),(1.2,28),(1.4,40),(1.7,64),(2,100)):
            k=int(L0.max())+1; L=smooth(L0,k,least); n=np.bincount(L.ravel(),minlength=k); ids=[i for i in np.argsort(-n).tolist() if n[i]>least]; out=[]; see=np.zeros_like(im)
            for j,i in enumerate(ids):
                v=lin_mean(im[L==i].astype(float)); see[np.isin(L,ids[j:])]=v.round(); c=0xFF000000|sum(int(round(x))<<s for x,s in zip(v,(16,8,0))); r=[[(0,0),(UNIT,0),(UNIT,UNIT),(0,UNIT)]] if j==0 else tile_rings(np.isin(L,ids[j:]),eps)
                if r: out.append([c,r])
            pts=sum(len(r) for _,rs in out for r in rs)
            if pts<=MOST: break
        e=np.sqrt(((soft(see)-want)**2).sum(-1)).mean()+max(0,pts-MOST)/400+len(out)*.05
        if best is None or e<best[0]: best=(e,out,pts)
        if k<most: break
    return dict(name=w['name'],per=w['tile']/4,layers=best[1]),best[2]
def lin_mean(c): m=lin(c/255.).mean(0); return np.where(m<=.0031308,m*12.92,1.055*m**(1/2.4)-.055)*255
def show(layers,Z=1.5):
    p,_,_=paint([(c,[[(x*N/UNIT*Q/3.2,y*N/UNIT*Q/3.2) for x,y in r] for r in rs]) for c,rs in layers],2); p=p[2:-2,2:-2]; return Image.fromarray((p[...,:3].clip(0,1)*255).astype(np.uint8))
def job(a): k,w=a; f,n=flat(w); return k,f,n,np.asarray(show(f['layers'])),picture(w)
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    W=json.load(open(DIR+'wraps.json'))
    with ProcessPoolExecutor(int(os.environ.get('NP','6')),initializer=low) as ex: R=list(ex.map(job,sorted(W.items(),key=lambda q:q[1]['name'])))
    json.dump({k:f for k,f,*_ in R},open(sys.argv[1],'w')); p=sorted((n,f['name'],len(f['layers'])) for _,f,n,*_ in R); print(len(R),'wraps, points',p[0],p[len(p)//2],p[-3:],'total',sum(q[0] for q in p),'colours most',max(q[2] for q in p))
    if len(sys.argv)>2:
        c=12; z=156; im=Image.new('RGB',(c*(z+4),(len(R)+c-1)//c*(z//2+16))); d=ImageDraw.Draw(im)
        for i,(k,f,n,a,b) in enumerate(R):
            x,y=i%c*(z+4),i//c*(z//2+16); im.paste(Image.fromarray(b).resize((z//2,z//2),Image.LANCZOS),(x,y+13)); im.paste(Image.fromarray(a).resize((z//2,z//2),Image.LANCZOS),(x+z//2+1,y+13)); d.text((x,y),f"{f['name'][:18]} {n}",fill='white')
        im.save(sys.argv[2]); print(im.size)
