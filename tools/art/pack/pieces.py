"""pieces.py SPRDIR OUTDIR [spec...]: the pieces of every gun (sprite.py) as flat shapes in HUD icon pixels -> OUTDIR/<spec>.json"""
import sys,os,json,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import stack; from stack import *
import shapes; from shapes import rings,low,BLACK,SEAM,TOP,LOW,Q
from concurrent.futures import ProcessPoolExecutor
LEV=((13,.9,20,.8),(11,1.1,32,.9),(9,1.3,48,1.),(7,1.6,90,1.2),(5,2.,140,1.4)); MOST=2600
TO=np.array([[1,0,0,.45],[0,1,0,.9],[0,0,1,.25]],np.float32)   # colour space for grouping: colour, with brightness counting more
def tones(R,k):
    u,inv,w=np.unique((R*63+.5).astype(np.int32)@np.array([4096,64,1]),return_inverse=True,return_counts=True); X=np.stack([u>>12,u>>6&63,u&63],1).astype(np.float32)/63@TO; cen=X[[int(w.argmax())]]
    while len(cen)<k:
        d=((X[:,None]-cen)**2).sum(2).min(1); j=int((d*w**.6).argmax())
        if d.max()<.0009: break
        cen=np.vstack([cen,X[j]])
    for _ in range(12): t=((X[:,None]-cen)**2).sum(2).argmin(1); cen=np.array([np.average(X[t==i],0,w[t==i]) if (t==i).any() else cen[i] for i in range(len(cen))])
    return ((X[:,None]-cen)**2).sum(2).argmin(1)[inv.ravel()],len(cen)
def shape(P,inn,over):
    b=P['box']; ox=512-(b[2]/SS-PAD[0]); oy=b[1]/SS-PAD[1]; F=P['fill'][:,::-1]; col=P['col'][:,::-1]; f0=P['fill']
    # pieces are cut close: room for the rim
    m=16; D=np.pad(P['dark'][:,::-1],m) if P.get('dark') is not None and not over else None; N=np.pad(inn[:,::-1],m) if inn is not None else None; F=np.pad(F,m); col=np.pad(col,((m,m),(m,m),(0,0))); ox-=m/SS; oy-=m/SS; C=col[F]; best=None
    sp=[np.abs(C-np.array(c)).max(1)<(.05 if P.get('icon') is not None else .012) for c in((.955,.94,.72),(.90,.56,.95))]; rest=~(sp[0]|sp[1])
    for TONES,EPS,LEAST,E0 in LEV:
        out=[]; under=0
        if not over:
            out.append((BLACK,rings(dil(F,3.3*SS)|D if D is not None else dil(F,3.3*SS),ox,oy,E0))); under=1; r=rings(dil(F,1.3*SS)&~F&N,ox,oy,E0,30)
            if r: out.append((SEAM,r))
        lab=np.full(len(C),-1); n=0
        if rest.any():
            a,n=tones(C[rest],TONES)
            lab[rest]=a
        lab[sp[0]]=n; lab[sp[1]]=n+1; img=np.full(F.shape,-1); img[F]=lab; cnt=np.bincount(lab,minlength=n+2); ids=[i for i in range(n+2) if cnt[i]>=(10 if i>=n else LEAST)]; ids.sort(key=lambda i:(1,i) if i>=n else (0,-cnt[i]))
        for j,i in enumerate(ids):
            c=TOP if i==n else LOW if i==n+1 else 0xFF000000|sum(int(v)<<s for v,s in zip(np.round(C[lab==i].mean(0)*255),(16,8,0))); r=rings(F if j==0 else np.isin(img,ids[j:]),ox,oy,EPS if j else E0,LEAST if i<n else 10)
            if r: out.append((c,r))
        if sum(len(p) for _,r in out for p in r)<=MOST: break
    return out,under,[int(sum(cnt[i] for i in ids if c==(0xFF000000|sum(int(v)<<s for v,s in zip(np.round(C[lab==i].mean(0)*255),(16,8,0)))))) if c not in(BLACK,SEAM,TOP,LOW) else 0 for c,_ in out]
def limit(cs,most=54):
    """few colours per gun, so that all pieces together stay under the limit of one byte per style; cs: colour -> points"""
    k=list(cs); P=np.array([[c>>16&255,c>>8&255,c&255] for c in k],float); w=np.array([cs[c] for c in k],float); cen=P[[int(w.argmax())]]
    while len(cen)<min(most,len(k)):
        q=((P[:,None]-cen)**2).sum(2).min(1)*w**.6
        if q.max()<2: break
        cen=np.vstack([cen,P[int(q.argmax())]])
    for _ in range(8): t=((P[:,None]-cen)**2).sum(2).argmin(1); cen=np.array([np.average(P[t==i],0,w[t==i]) if (t==i).any() else cen[i] for i in range(len(cen))])
    t=((P[:,None]-cen)**2).sum(2).argmin(1); return {c:0xFF000000|sum(int(v)<<s for v,s in zip(np.round(cen[i]),(16,8,0))) for c,i in zip(k,t)}
def job(a):
    f,out=a; t0=time.time(); G=Gun(f); bits={P['name']:i for i,P in enumerate(G.base)}; assert len(bits)==len(G.base)<=32
    un={}
    icon=np.zeros((CH*SS,CW*SS),bool)   # what the icon shows: it has its own seams there
    for B in G.base: b=B['box']; icon[b[1]:b[3],b[0]:b[2]]|=B['icon']
    def inner(P,plain):
        g=tuple(sorted(P.get('gone',())))
        if g not in un:
            U=np.zeros((CH*SS,CW*SS),bool)
            for B in G.base:
                if B['name'] not in g: b=B['box']; U[b[1]:b[3],b[0]:b[2]]|=B['fill']
            un[g]=U
        b=P['box']; m=8; x0,y0=max(b[0]-m,0),max(b[1]-m,0); U=un[g][y0:b[3]+m,x0:b[2]+m].copy(); q=(slice(b[1]-y0,b[3]-y0),slice(b[0]-x0,b[2]-x0)); U[q]|=P['fill']; r=~dil(~U,1.2*SS)[q]; return r&~icon[b[1]:b[3],b[0]:b[2]] if plain else r
    L=[]
    for k,P in sorted(G.all,key=lambda q:G.rank[q[0]]):
        over='of' in P; s,u,w=shape(P,None if over else inner(P,k[0]=='b'),over); k0=P.get('of',k); mv=G.moves.get(k0,{}); L.append(dict(w=[x*(4 if k0[0]=='b' else 1) for x in w],part=0 if k0[0]=='b' else k0[1],bit=bits[k0[1]] if k0[0]=='b' else -1,name=P['name'],over=over,layers=s,under=u,moves={m:[-v[0],v[1]] for m,v in mv.items()}))
    cs={}
    for p in L:
        for (c,r),w in zip(p['layers'],p.pop('w')):
            if c not in(BLACK,SEAM,TOP,LOW): cs[c]=cs.get(c,0)+w+1
    mp=limit(cs)
    for p in L: p['layers']=[(mp.get(c,c),r) for c,r in p['layers']]
    L=[p for p in L if p['layers']]
    fits=[dict(part=P['mod'],removes=sum(1<<bits[n] for n in P['gone'] if n in bits),replaces=bool(P['replaces']),name=P['name']) for P in G.parts if not P.get('sub')]
    i=G.info; json.dump(dict(info={k:i[k] for k in('spec','name','icon','weapon','folder')},pieces=L,fits=fits,bad=[(round(a,1),str(b),str(c)) for a,b,c in G.bad[:40]]),open(f"{out}/{i['spec']}.json",'w'))
    n=[sum(len(p) for _,r in q['layers'] for p in r) for q in L]; return f"{i['name']}: {len(L)} pieces, points of the plain gun {sum(a for a,q in zip(n,L) if q['bit']>=0)}, most {max(n)}, {time.time()-t0:.0f}s"
if __name__=='__main__':
    src,out=sys.argv[1:3]; os.makedirs(out,exist_ok=True); F=[f for f in sorted(os.listdir(src)) if f.endswith('.pkl') and (len(sys.argv)<4 or any(a in f for a in sys.argv[3:]))]
    with ProcessPoolExecutor(min(int(os.environ.get("NP","6")),len(F)),initializer=low) as ex:
        for r in ex.map(job,[(src+'/'+f,out) for f in F]): print(r,flush=True)
