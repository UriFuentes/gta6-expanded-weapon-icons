"""wrapped.py PIECESDIR (from paintable.py) ZONEDIR (from zone_maps.py with ZONES=wrap_zones) OUT [spec...]: adds to every piece where a wrap goes -> OUT/<spec>.json
p['wrap']={at: where the middle of the model is in the HUD picture, layers: [[0, rings of the whole place], [argb, rings], ...]}: the further ones are see-through and give the wrap the shading of the drawing."""
import sys,os,json,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from paintable import *
DARK=(.82,.66,.5,.36); LIGHT=(.1,.2,.32)   # how much of the colour is left; how much white is over it
def steps():
    """the see-through colours, each lying within the one before"""
    o=[]; a=1.
    for f in DARK: o.append(round(255*(1-f/a))<<24); a*=1-(o[-1]>>24)/255
    a=1.
    for f in LIGHT: o.append(round(255*(1-(1-f)/a))<<24|0xFFFFFF); a*=1-(o[-1]>>24)/255
    return o[:len(DARK)],o[len(DARK):]
def place(p,z):
    """None, or what belongs in p['wrap']"""
    if z is None: return None
    L=p['layers']; u=p['under']; (bx0,by0,bx1,by1),R=z
    if not (R==2).any(): return None
    P=np.array([q for l in L for r in l[1] for q in r])/Q; x0,y0=np.floor(P.min(0)).astype(int)-2; x1,y1=np.ceil(P.max(0)).astype(int)+2; w,h=(x1-x0)*SS,(y1-y0)*SS; I=np.full((h,w),-1)
    for k,m in enumerate(masks([l[:2] for l in L],x0,y0,w,h)):
        if k>=u: I[m]=k
    M=I>=0; Z=np.full((h,w),255,np.uint8); R=R[:,::-1]; X0=(PAD[0]+512)*SS-int(bx1)-x0*SS; Y0=int(by0)-(y0+PAD[1])*SS; u0,v0,u1,v1=max(X0,0),max(Y0,0),min(X0+R.shape[1],w),min(Y0+R.shape[0],h)
    if u1<=u0 or v1<=v0: return None
    Z[v0:v1,u0:u1]=R[v0-Y0:v1-Y0,u0-X0:u1-X0]; Z=clean(spread(Z,M),M); W=M&(Z==2)
    for t,n in((W,60),(M&~W,60)):   # no specks of it, and no specks without it
        C=label(t); c=np.bincount(C.ravel()); bad=np.isin(C,np.flatnonzero((c<n)&(np.arange(len(c))>0))); W=np.where(bad,~W&M,W)
    if W.sum()<80: return None
    lum=np.array([[c>>16&255,c>>8&255,c&255] for c,*_ in L],float)@LUM; fix=np.array([c in FIXED for c,*_ in L]); odd=np.array([c in FIXED+EDGE for c,*_ in L]); q=I[W]; q=q[~odd[q]]; mid=max(float(np.median(lum[q])) if len(q) else 80,8.)
    f=np.where(fix,.36,np.clip(.3+.7*lum/mid,.35,1.9)); g=np.where(f>1,(f-1)*.45,0); lv=np.array([-int(np.abs(np.array((1,)+DARK)-a).argmin()) if a<=1 else int(np.abs(np.array((0,)+LIGHT)-b).argmin()) for a,b in zip(f,g)]); S=np.where(W,lv[I],0); dark,light=steps()
    for eps,least in((.75,10),(1.,18),(1.3,30),(1.7,60)):
        o=[[0,rings(W,x0,y0,.6,40)]]
        for k,c in enumerate(dark,1): o.append([c,rings(S<=-k,x0,y0,eps,least)])
        for k,c in enumerate(light,1): o.append([c,rings(S>=k,x0,y0,eps,least)])
        if sum(len(r) for _,rs in o for r in rs)<=1500: break
    o=[l for l in o if l[1]]
    return dict(at=[PAD[0]+512-(int(bx0)+int(bx1))/2/SS,(int(by0)+int(by1))/2/SS-PAD[1]],layers=o) if o and not o[0][0] else None
def job(a):
    f,zd,out=a; t0=time.time(); j=json.load(open(f)); z=np.load(f"{zd}/{j['info']['spec']}.npz"); n=pts=0
    for p in j['pieces']:
        k='p '+p['part'] if p['part'] else 'b '+p['name']; p['wrap']=place(p,(z[k+' box'],z[k+' zone']) if k+' box' in z else None)
        if p['wrap']: n+=1; pts+=sum(len(r) for _,rs in p['wrap']['layers'] for r in rs)
    json.dump(j,open(out+'/'+os.path.basename(f),'w')); return f"{j['info']['name']}: {n} of {len(j['pieces'])} pieces take a wrap, {pts} points; plain: {[p['name'] for p in j['pieces'] if p['wrap'] and p['bit']>=0]}, {time.time()-t0:.0f}s"
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    src,zd,out=sys.argv[1:4]; os.makedirs(out,exist_ok=True); F=[f for f in sorted(os.listdir(src)) if f.endswith('.json') and (len(sys.argv)<5 or any(a in f for a in sys.argv[4:]))]
    with ProcessPoolExecutor(min(int(os.environ.get('NP','6')),len(F)),initializer=low) as ex:
        for r in ex.map(job,[(src+'/'+f,zd,out) for f in F]): print(r,flush=True)
