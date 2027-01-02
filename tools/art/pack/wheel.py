"""wheel.py OUTDIR TEXDIR TESTEXE ARTFILE: how the mod's own code draws on the weapon wheel. For every gun the game's picture, a part on top of it, and the whole gun with a swapped part; then the unique guns. wheel0.png ..."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from check import *
import struct,subprocess
MX,MY=40,10; WBG=np.array([58,62,74],np.float32)/255
def read(f):
    d=open(f,'rb').read(); assert d[:4]==b'WPA7'; sets,*c,paints,wraps=struct.unpack_from('<15I',d,4); o=64; O=[]
    for n,s in zip(c,(72,20,24,20,40,32,8,8,4,2,2,1)): O.append(o); o+=n*s+(12*sets+16*paints+12*wraps+8*c[2] if len(O)==5 else 0)   # the sets, the paints, the wraps and their places come after the unique guns
    t=lambda i: d[O[11]+i:d.index(b'\0',O[11]+i)].decode('utf8'); G=[]; num=lambda a,n: struct.unpack_from(f'<{n}I',d,O[8]+4*a)
    for i in range(c[0]):
        hud,wh,_,_,nm,_,_,_,_,ff,nf,*w=struct.unpack_from('<2Q9I5f',d,O[0]+72*i); F=[struct.unpack_from('<5I',d,O[3]+20*k) for k in range(ff,ff+nf)]; G.append(dict(hud=hud,wheel=wh,name=t(nm),fits=[(p,t(n),r) for p,_,n,_,r in F]))
    K=[]
    for i in range(c[4]):
        g,nm,_,_,*r=struct.unpack_from('<10I',d,O[4]+40*i); K.append((G[g],t(nm),[*num(r[0],r[1]),*num(r[2],r[3])]))
    return G,K
def draw(a):
    name,key,layers,whole,tex,w=a; m=np.empty((256+2*MY,w+2*MX,3),np.float32); m[:]=WBG
    if not whole: put(m,load(f"{tex}/{key:016x}_m0.png"),MX,MY)
    if layers: i,x,y=paint(layers); put(m,i,MX+x,MY+y)
    return name,(m.clip(0,1)*255+.5).astype(np.uint8)
if __name__=='__main__':
    out,tex,exe,art=sys.argv[1:5]; G,K=read(art); C=[]
    for g in G:
        top=[f for f in g['fits'] if not f[2]][:1]; sw=[f for f in g['fits'] if f[2]][:1]
        C+=[(g,g['name'],[]),(g,'+ '+top[0][1] if top else '-',[f[0] for f in top]),(g,'swapped '+sw[0][1] if sw else '-',[f[0] for f in sw])]
    n=len(C); C+=[(g,t,p) for g,t,p in K]
    open(out+'/win.txt','w').write(''.join('%x %s\n'%(g['hud'],' '.join('%x'%p for p in P)) for g,_,P in C))
    subprocess.run([exe,'--gtest_also_run_disabled_tests','--gtest_filter=GunArt.DISABLED_Dump'],env={**os.environ,'WP_DUMP_IN':out+'/win.txt','WP_DUMP_OUT':out+'/wout.txt','WP_DUMP_WHEEL':'1'},check=True,stdout=subprocess.DEVNULL)
    D=[]; W=[]
    for l in open(out+'/wout.txt'):
        k,*v=l.split()
        if k=='G': D.append([]); W.append(int(v[1])); continue
        r=[(float(x)*Q,float(y)*Q) for x,y in zip(v[1::2],v[2::2])]
        if k=='L': D[-1].append((int(v[0]),[]))
        D[-1][-1][1].append(r)
    width={g['wheel']:Image.open(f"{tex}/{g['wheel']:016x}_m0.png").width for g in G}; assert len(D)==len(C)
    with ProcessPoolExecutor(6,initializer=low) as ex: R=list(ex.map(draw,[(c[1],c[0]['wheel'],d,w,tex,width[c[0]['wheel']]) for c,d,w in zip(C,D,W)]))
    def sheet(R,cols,rows,name):
        w,h=592//2,(276//2)+12
        for p in range(0,len(R),cols*rows):
            im=Image.new('RGB',(cols*w,rows*h)); q=ImageDraw.Draw(im)
            for k,(t,i) in enumerate(R[p:p+cols*rows]): j=Image.fromarray(i); j=j.resize((j.width//2,j.height//2),Image.LANCZOS); im.paste(j,(k%cols*w,k//cols*h+12)); q.text((k%cols*w+2,k//cols*h),t[:46],fill=(255,)*3)
            im.save(f'{out}/{name}{p//(cols*rows)}.png')
    sheet(R[:n],6,9,'wheel'); sheet(R[n:],6,10,'unique')
