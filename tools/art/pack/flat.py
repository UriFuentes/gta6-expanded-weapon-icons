"""flat.py S [numbers]: the painted icons (S/ic) as flat shapes in HUD icon pixels -> S/fl/<id>.json"""
import sys,os,json,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
from small import gauss
from stack import dil,PAD
from skin import label
def colours(C,w,k):
    """k-means from the farthest colours on, in a space where light counts more"""
    A=C*np.array([.9,1.2,.7],np.float32); R=np.random.RandomState(1).permutation(len(A))[:12000]; P=A[R]; cen=P.mean(0,keepdims=True); d=((P-cen)**2).sum(1)
    while len(cen)<k:
        if d.max()<.0012: break
        c=P[int((d*(1+0*d)).argmax())]; cen=np.vstack([cen,c]); d=np.minimum(d,((P-c)**2).sum(1))
    for _ in range(14): t=((P[:,None]-cen)**2).sum(2).argmin(1); cen=np.array([P[t==i].mean(0) if (t==i).any() else cen[i] for i in range(len(cen))])
    return cen/np.array([.9,1.2,.7]),np.concatenate([((A[i:i+20000,None]-cen)**2).sum(2).argmin(1) for i in range(0,len(A),20000)])
def under(g,later):
    """g and everything later ones cover inside it, and a little way under those at its edge: fewer points, no gaps"""
    L=label(later)
    if L.any():
        bad=np.zeros(L.max()+1,bool); other=~g&~later
        for ax in(0,1):
            for d in(1,-1): bad[L[np.roll(other,d,ax)&later]]=True
        bad[0]=True; g=g|~bad[L]
    return g|dil(g,1.)&later
def half(a): h,w=a.shape[0]//2*2,a.shape[1]//2*2; a=a[:h,:w].astype(np.float32); return a.reshape(h//2,2,w//2,2,*a.shape[2:]).mean((1,3))
def flat_icon(z,K=52,eps=.55,least=5,most=15000):
    b=z['box']; p=16; M=np.pad(z['m'],p); col=np.pad(z['col'],((p,p),(p,p),(0,0))).astype(np.float32)/255; M=M[:,::-1]; col=col[:,::-1]; ox=512-(b[2]/SS-PAD[0])-p/SS; oy=b[1]/SS-PAD[1]-p/SS
    rim=[M&(np.abs(col-np.array(c,np.float32)).max(2)<.012) for c in((.955,.94,.72),(.90,.56,.95))]; body=M&~rim[0]&~rim[1]
    # colours under the rims do not matter: fill them from the body, so that the shapes stay simple
    w=body.astype(np.float32); s=gauss(col*w[...,None],3)/np.maximum(gauss(w,3),1e-3)[...,None]; col=half(np.where(body[...,None],col,s)); m=dil(half(M)>.01,1.)
    cen,t=colours(col[m],None,K); im0=np.full(m.shape,-1); im0[m]=t; n=len(cen); f=lambda c:0xFF000000|sum(int(v)<<q for v,q in zip(np.round(np.clip(c,0,1)*255),(16,8,0))); im=im0
    v=np.stack([gauss((im0==i).astype(np.float32),.8) for i in range(n)]); im=np.where(m,v.argmax(0),-1); cnt=np.bincount(im[m],minlength=n); ids=np.argsort(-cnt); top=[(BLACK,rings(dil(M,3.3*SS),ox,oy,.8)),(f(cen[ids[0]]),rings(M,ox,oy,.8))]; end=[(c,r) for c,q in zip((TOP,LOW),rim) for r in[rings(q,ox,oy,.8,10)] if r]
    # everything outside the gun counts as covered later; the last shape cuts it off again
    for e,l in((eps,least),(.75,8),(.95,14),(1.2,24)):
        out=list(top); later=np.ones(m.shape,bool); later[im==ids[0]]=False; later&=m
        for i in ids[1:]:
            g=im==i; later&=~g
            if cnt[i]<l: continue
            r=rings2(under(g,later)&half(M).__ge__(.5),ox,oy,e,l)
            if r: out.append((f(cen[i]),r))
        out+=end; pts=sum(len(p) for _,r in out for p in r)
        if pts<=most: break
    return out,pts
def rings2(m,ox,oy,eps,least):
    """rings() for a mask at 2x"""
    r=[]
    for c in trace(m):
        x,y=c[:,0],c[:,1]
        if abs((x*np.roll(y,-1)-y*np.roll(x,-1)).sum())/2<least: continue
        s=simplify(c,eps)
        if len(s)>2: r.append([(round((a/2+ox)*Q),round((b/2+oy)*Q)) for a,b in s.tolist()])
    return r
def go(a):
    S,i=a; z=np.load(f'{S}/ic/{i}.npz'); o,p=flat_icon(z); json.dump(o,open(f'{S}/fl/{i}.json','w')); return i,len(o),p
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    S=sys.argv[1]; os.makedirs(S+'/fl',exist_ok=True); N=sorted(json.load(open(os.path.dirname(os.path.abspath(__file__))+'/../source/cards/names.json',encoding='utf8')),key=lambda m:m['id']); L=[int(a) for a in sys.argv[2:]] or range(len(N)); t0=time.time()
    with ProcessPoolExecutor(6,initializer=low) as ex: R=list(ex.map(go,[(S,N[n]['id']) for n in L]))
    print(len(R),'most shapes',max(r[1] for r in R),'points median',sorted(r[2] for r in R)[len(R)//2],'most',max(r[2] for r in R),'sum',sum(r[2] for r in R),round(time.time()-t0),'s')
