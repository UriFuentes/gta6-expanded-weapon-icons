"""whole.py OUTDIR TEXDIR TESTEXE TRUTHDIR: guns with swapped parts as the mod's own code draws them.
singles: every swap against its approved picture. kits: real loadouts against the 3D models (truth.py)."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from check import *
import subprocess,pickle,glob
from pack import num
def mine(layers,icon=None):
    m=np.empty((SZ[1],SZ[0],3),np.float32); m[:]=BG
    if icon: put(m,load(icon),PX,PY)   # no swap: the game's picture stays under the drawing
    if layers: i,x,y=paint(layers); put(m,i,PX+x,PY+y)
    return m
def single(a):
    g,mod,(whole,layers),tex=a; assert whole; m=mine(layers); w,_,e=one({**g},tex,dict(mod=mod,layers=layers),*files(g,tex)); D=np.abs(w-m).max(2); q=(D[:-1,:-1]+D[1:,:-1]+D[:-1,1:]+D[1:,1:])/4>.22; return float(q.sum()),g['spec'],e['file'],both(w,m)
def kit(a):
    g,t,(whole,layers),T,tex=a; m=mine(layers,None if whole else f"{tex}/{g['icon']}_m0.png"); c=np.zeros((SZ[1],SZ[0]),np.float32); y0,x0=PY-60,PX-200; H,W=T[2].shape; pic=np.zeros_like(c)
    ys=slice(max(y0,0),min(y0+H,SZ[1])); xs=slice(max(x0,0),min(x0+W,SZ[0])); q=(slice(ys.start-y0,ys.stop-y0),slice(xs.start-x0,xs.stop-x0)); c[ys,xs]=T[2][q]; pic[ys,xs]=T[3][q]
    own=np.abs(m-BG).max(2)>.05; A=c>.5; f=A.copy()   # drawn outline is about 3 px wider than the models
    for _ in range(6): f|=np.roll(f,1,0)|np.roll(f,-1,0)|np.roll(f,1,1)|np.roll(f,-1,1)
    miss=float((A&~own).sum()); extra=float((own&~f).sum()); w=np.repeat(pic[...,None],3,2)+BG*(1-c[...,None]); return miss+extra,miss,extra,g['spec'],t,both(w,m),T[4]
def draw_all(exe,out,C):
    open(out+'/in2.txt','w').write(''.join(i+' '+' '.join('%08X'%num(x) for x in p)+'\n' for i,p in C)); subprocess.run([exe,'--gtest_also_run_disabled_tests','--gtest_filter=GunArt.DISABLED_Dump'],env={**os.environ,'WP_DUMP_IN':out+'/in2.txt','WP_DUMP_OUT':out+'/out2.txt'},check=True,stdout=subprocess.DEVNULL); D=[]
    for l in open(out+'/out2.txt'):
        k,*v=l.split()
        if k=='G': D.append((v[-1]=='1',[])); continue
        c=int(v[0]); r=[(float(x)*Q,float(y)*Q) for x,y in zip(v[1::2],v[2::2])]
        if k=='L': D[-1][1].append((c,[]))
        D[-1][1][-1][1].append(r)
    assert len(D)==len(C); return D
def sheet(R,name,cols=2,rows=9):
    for n in range(0,len(R),cols*rows):
        S=[]
        for t,i in R[n:n+cols*rows]:
            w=i.shape[1]//2; a=np.concatenate([i[:,:w],i[:,w:]],1)[8:-20]; S.append((t,a))
        h=S[0][1].shape[0]+14; w=S[0][1].shape[1]; im=Image.new('RGB',(cols*w,rows*h)); q=ImageDraw.Draw(im)
        for k,(t,a) in enumerate(S): im.paste(Image.fromarray(a),(k%cols*w,k//cols*h+14)); q.text((k%cols*w+3,k//cols*h+1),t[:200],fill=(255,)*3)
        im.save(f'{name}{n//(cols*rows)}.png')
if __name__=='__main__':
    out,tex,exe,tru=sys.argv[1:5]; J=json.load(open(out+'/art.json')); C=[]; K=[]
    for g in J:
        for e in json.load(open(g['folder']+'gun.json'))['mods']:
            if e.get('done') and not e.get('drawn_in_icon') and e['replaces']: C.append((g,e['mod']))
        f=f"{tru}/{g['spec']}.pkl"
        if os.path.exists(f):
            for T in pickle.load(open(f,'rb')): K.append((g,T))
    if len(sys.argv)>5: ok=set(open(sys.argv[5]).read().split()); C=[c for c in C if c[0]['spec'] in ok]; K=[k for k in K if k[0]['spec'] in ok]
    D=draw_all(exe,out,[(g['icon'],[m]) for g,m in C]+[(g['icon'],T[1]) for g,T in K])
    with ProcessPoolExecutor(int(os.environ.get("NP","6")),initializer=low) as ex:
        R=list(ex.map(single,[(g,m,d,tex) for (g,m),d in zip(C,D)])); Z=list(ex.map(kit,[(g,T[0],d,T,tex) for (g,T),d in zip(K,D[len(C):])]))
    R.sort(key=lambda r:-r[0]); Z.sort(key=lambda r:-r[0]); n=[r[0] for r in R]; print(len(R),'swaps, different pixels median',n[len(n)//2],'over 100:',sum(x>100 for x in n),'over 300:',sum(x>300 for x in n))
    for r in R[:40]: print('%5d %s %s'%(r[0],r[1][11:],r[2]))
    print(len(Z),'loadouts, wrong outline pixels median',Z[len(Z)//2][0] if Z else None)
    for r in Z[:40]: print('%5d miss %d extra %d %s %s %s'%(r[0],r[1],r[2],r[3][11:],r[4],[x[0] for x in r[6]]))
    for f in glob.glob(out+'/single*.png')+glob.glob(out+'/kit*.png'): os.remove(f)
    sheet([('%d %s %s'%(r[0],r[1][11:],r[2]),r[3]) for r in R[:90]],out+'/single'); sheet([('%d %s %s'%(r[0],r[3][11:],r[4]),r[5]) for r in Z[:108]],out+'/kit')
