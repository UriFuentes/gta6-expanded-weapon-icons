"""paintable.py PIECESDIR ZONEDIR OUT [spec...]: the pieces (pieces.py) with every shape given its paint area and how light it is in that area -> OUT/<spec>.json
A layer becomes [argb, rings, area + 1 or 0, shade * 64]. Pieces with sections of several areas are cut along them, the others keep their shapes."""
import sys,os,json,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
from stack import PAD,dil
LUM=np.array([.3,.59,.11]); FIXED=(BLACK,SEAM); EDGE=(TOP,LOW)   # the edge lines take the paint too, but do not count for how light a part is
SPECK=34; MOST=3600
VERSIONS=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','source','paint','variants.json')   # {spec: {part or model: 'wood' or 'polymer'}}
def masks(layers,x0,y0,w,h):
    for _,rs in layers:
        i=Image.new('L',(w,h)); d=ImageDraw.Draw(i); L=[]
        for r in rs: a=np.array(r,float)/Q; X,Y=a[:,0],a[:,1]; L.append(((X*np.roll(Y,-1)-Y*np.roll(X,-1)).sum()/2,a))
        for A,a in sorted(L,key=lambda q:-abs(q[0])): d.polygon([tuple(p) for p in ((a-[x0,y0])*SS-.5).tolist()],fill=255 if A>0 else 0)
        yield np.asarray(i)>0
def spread(Z,M,n=40*SS):
    """what has no area yet (255) takes that of its neighbours"""
    for _ in range(n):
        if not ((Z==255)&M).any(): break
        for ax,d in((0,1),(0,-1),(1,1),(1,-1)): r=np.roll(Z,d,ax); Z=np.where(Z==255,r,Z)
    return np.where(Z==255,0,Z)
def label(m):
    from skin import label as f
    return f(m)
def clean(Z,M):
    """no specks: small islands take the area around them, and edges are smoothed a little"""
    for _ in range(2):
        for z in np.unique(Z[M]).tolist():
            L=label((Z==z)&M); n=np.bincount(L.ravel()); bad=np.flatnonzero((n<SPECK)&(np.arange(len(n))>0))
            if len(bad): Z=np.where(np.isin(L,bad),255,Z)
        Z=spread(Z,M,12)
    u=np.unique(Z[M]).tolist()
    if len(u)>1:
        v=np.stack([sum(np.roll(np.roll((Z==z)&M,dx,1),dy,0).astype(np.int16) for dx in range(-2,3) for dy in range(-2,3)) for z in u]); v=v+np.stack([(Z==z).astype(np.int16) for z in u]); Z=np.where(M,np.array(u,np.uint8)[v.argmax(0)],Z)
    return Z
WOOD=7
def sameplace(Z,M,I,rgb,odd):
    """specks at the edge of wood go by the drawing, anything larger by the game: the iron of some fore-ends and butt plates is drawn brown, but is metal there; small things inside one area that are drawn in its colour belong to it; and no area is a hairline"""
    B=(I>=0)&~odd[I]; h=rgb[:,0]-rgb[:,2]; brown=((h>28)&(rgb[:,0]>rgb[:,1]*1.18)&(rgb[:,1]>=rgb[:,2]*.95))[I]&B; W=(Z==WOOD)&M
    near=lambda m: dil(m,2)&M&~m
    if W.any():
        share=(brown&W).sum()/max((B&W).sum(),1)
        if share>.5:
            for bad,wood in(((Z!=WOOD)&brown,True),(W&~brown&B,False)):
                L=label(bad)
                for i in range(1,L.max()+1):
                    m=L==i; n=m.sum()
                    if not 40<=n<350: continue
                    q=Z[near(m)]
                    if wood:
                        if (q==WOOD).mean()>.08: Z=np.where(m,WOOD,Z)
                    else:
                        q=q[(q!=WOOD)&(q!=255)]
                        if len(q)>.15*near(m).sum(): Z=np.where(m,np.bincount(q).argmax(),Z)
    for z in np.unique(Z[M]).tolist():   # hairlines
        m=(Z==z)&M; thin=m&~dil(m&~dil(~m,1.5),2.3)
        if thin.any() and not thin[m].all(): Z=np.where(thin,255,Z)
    Z=spread(Z,M,16); L=label((Z==0)&M)
    for i in range(1,L.max()+1):
        m=L==i; n=m.sum()
        if n>.05*M.sum(): continue
        b=dil(m,2)&~m; q=Z[b&M]
        if not len(q): continue
        a=np.bincount(q).argmax()
        if a and (q==a).sum()>.85*b.sum():
            c=np.median(rgb[I[m&B]],0) if (m&B).any() else None; r=dil(m,10)&(Z==a)&B
            if c is not None and r.any() and np.abs(c-np.median(rgb[I[r]],0)).max()<26: Z=np.where(m,a,Z)
    return Z
def split(p,z):
    """(layers with area and shade, how many areas)"""
    L=p['layers']; u=p['under']
    if z is None: return [[c,r,0,64] for c,r in L]
    P=np.array([q for _,rs in L for r in rs for q in r])/Q; x0,y0=np.floor(P.min(0)).astype(int)-2; x1,y1=np.ceil(P.max(0)).astype(int)+2; w,h=(x1-x0)*SS,(y1-y0)*SS
    I=np.full((h,w),-1)
    for k,m in enumerate(masks(L,x0,y0,w,h)):
        if k>=u and L[k][0]!=SEAM: I[m]=k
    M=I>=0; (bx0,by0,bx1,by1),R=z; Z=np.full((h,w),255,np.uint8)   # column c of the HUD picture is column (PAD+512)*4-1-c of the other side
    R=R[:,::-1]; X0=(PAD[0]+512)*SS-int(bx1)-x0*SS; Y0=int(by0)-(y0+PAD[1])*SS; u0,v0,u1,v1=max(X0,0),max(Y0,0),min(X0+R.shape[1],w),min(Y0+R.shape[0],h)
    if u1<=u0 or v1<=v0: return [[c,r,0,64] for c,r in L]
    Z[v0:v1,u0:u1]=R[v0-Y0:v1-Y0,u0-X0:u1-X0]; rgb=np.array([[c>>16&255,c>>8&255,c&255] for c,_ in L],float); lum=rgb@LUM; Z=clean(spread(Z,M),M); fix=np.array([c in FIXED for c,_ in L]); odd=np.array([c in FIXED+EDGE for c,_ in L]); mid={}
    Z=clean(sameplace(Z,M,I,rgb,odd),M); use=np.unique(Z[M]).tolist()
    for a in use:
        q=I[M&(Z==a)]; q=q[~odd[q]]; mid[a]=max(float(np.median(lum[q])) if len(q) else 80,8.)
    sh=lambda k,a: 64 if a==0 or fix[k] else int(np.clip(round(64*lum[k]/mid[a]),1,255))
    if len(use)<2: a=use[0] if use else 0; return [[c,r,0 if k<u or fix[k] else a,sh(k,a)] for k,(c,r) in enumerate(L)]
    out=[[c,r,0,64] for c,r in L[:u]]+[[c,r,0,64] for c,r in L[u:] if c==SEAM]; lab=np.where(M,I*8+np.where(fix[I],0,Z),-1); ids,n=np.unique(lab[M],return_counts=True); big=np.bincount(Z[M],minlength=8)   # one area after the other: between two tones of one area no other may show
    ids=[i for i,_ in sorted(zip(ids.tolist(),n.tolist()),key=lambda q:(odd[q[0]//8],-big[q[0]%8],q[0]%8,-q[1])) if _>=10 or odd[i//8]]; ox,oy=x0,y0
    for EPS,least in((.75,12),(1.,20),(1.3,32),(1.7,60)):
        o=[]
        for j,i in enumerate(ids):
            r=rings(M if j==0 else np.isin(lab,ids[j:]),ox,oy,EPS if j else .7,least if not odd[i//8] else 6)
            if r: o.append([L[i//8][0],r,i%8,sh(i//8,i%8)])
        if sum(len(q) for _,r,_,_ in o for q in r)<=MOST: break
    return out+o
def version(R,v):
    """wooden and polymer versions of a part share one model and its areas: the fitted one decides which paint it takes (area + 1)"""
    return np.where((R==5)|(R==6),7,R).astype(R.dtype) if v=='wood' else np.where(R==7,6,R).astype(R.dtype) if v=='polymer' else R
def port(j,k,q,z):
    """the Verro's receiver is drawn with the closed bolt in its port, over the bolt itself: the port takes the bolt's paint"""
    n='w_sg_girardi_01_receiver_01'; b='b w_sg_girardi_01_bolt_01'
    if k!='b '+n or [p['name'] for p in j['pieces']].index(b[2:])>[p['name'] for p in j['pieces']].index(n): return q
    (x0,y0,x1,y1),R=q; X0,Y0,X1,Y1=z[b+' box']; B=np.zeros_like(R); a,c,e,f=max(x0,X0),max(y0,Y0),min(x1,X1),min(y1,Y1); B[c-y0:f-y0,a-x0:e-x0]=z[b+' zone'][c-Y0:f-Y0,a-X0:e-X0]; return q[0],np.where((R==0)&(B==4),B,R)
def job(a):
    f,zd,out=a; t0=time.time(); j=json.load(open(f)); V=json.load(open(VERSIONS)).get(j['info']['spec'],{}); z=np.load(f"{zd}/{j['info']['spec']}.npz"); miss=0; A=[0,0]; use={}
    for p in j['pieces']:
        k='p '+p['part'] if p['part'] else 'b '+p['name']; q=(z[k+' box'],version(z[k+' zone'],V.get(p['part'] or p['name']))) if k+' box' in z else None; q=port(j,k,q,z); miss+=q is None; A[0]+=sum(len(r) for _,rs in p['layers'] for r in rs); p['layers']=split(p,q); A[1]+=sum(len(r) for _,rs,_,_ in p['layers'] for r in rs)
        for l in p['layers']: use[l[2]]=use.get(l[2],0)+1
    json.dump(j,open(out+'/'+os.path.basename(f),'w')); return f"{j['info']['name']}: {len(j['pieces'])} pieces, {miss} without areas, points {A[0]} -> {A[1]}, layers by area {dict(sorted(use.items()))}, {time.time()-t0:.0f}s"
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    src,zd,out=sys.argv[1:4]; os.makedirs(out,exist_ok=True); F=[f for f in sorted(os.listdir(src)) if f.endswith('.json') and (len(sys.argv)<5 or any(a in f for a in sys.argv[4:])) and os.path.exists(f'{zd}/{f[:-5]}.npz')]
    with ProcessPoolExecutor(min(int(os.environ.get('NP','6')),len(F)),initializer=low) as ex:
        for r in ex.map(job,[(src+'/'+f,zd,out) for f in F]): print(r,flush=True)
