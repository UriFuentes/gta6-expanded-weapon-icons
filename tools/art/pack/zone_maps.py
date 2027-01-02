"""zone_maps.py long|short OUT [spec...]: which paint area (0..7) every pixel of every piece belongs to, 4x in R space -> OUT/<spec>.npz
The areas of the sections of the models come from source/paint/zones.json; the pieces are those of sprite.py. With ZONES=wrap_zones: 2 where a wrap goes, 1 elsewhere."""
import sys,os,time
FAM,OUT=sys.argv[1:3] if len(sys.argv)>2 else ('long','.'); HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE+'/../source/'+FAM+'/w')
import art; from art import *
CAT={'long':'all_b','short':'all'}[FAM]; ROOT=HERE.replace('\\','/')+'/../'; ART=ROOT+CAT+'/'; FULL=(0,0,CW,CH)
ZONES=json.load(open(ROOT+'source/paint/'+os.environ.get('ZONES','zones')+'.json')); NOW={}
def sections(n):
    """the section number of every vertex, one array per part of the model"""
    import mesh; j,b=mesh.load(art.MD+n+'.glb') if hasattr(art,'MD') else mesh.load(ROOT+'source/all/models/'+n+'.glb'); o=[]; seen=[]
    def walk(i):
        nd=j['nodes'][i]
        if 'mesh' in nd: seen.append((nd.get('name',str(i)),nd['mesh']))
        for c in nd.get('children',[]): walk(c)
    for r in j['scenes'][j.get('scene',0)]['nodes']: walk(r)
    for _,m in dict(seen).items():
        for q in j['meshes'][m]['primitives']:
            i=q['attributes'].get('_COLOR0')
            if i is None: o.append(None); continue
            a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; e=v.get('extensions',{}).get('EXT_meshopt_compression'); k=a.get('byteOffset',0)
            if e: r=mesh.vdec(b[e.get('byteOffset',0):e.get('byteOffset',0)+e['byteLength']],e['count'],e['byteStride'])
            else: s=v.get('byteStride') or 4; r=np.frombuffer(b[v.get('byteOffset',0):v.get('byteOffset',0)+v['byteLength']],np.uint8).reshape(-1,s)
            s=r.shape[1]; o.append(r[k//s:][:a['count'],k%s+1]//4)
    return o
plain=art.geo
def geo(n,M):
    """as in art.py, with the area + 1 in place of the colour; 0: cannot be painted"""
    P,N,C=plain(n,M); z=ZONES[NOW['spec']].get(n) or []; c=[]
    for x,s in zip(mdl(n)['parts'],sections(n)):
        if not len(x['tri']): continue
        assert s is None or len(s)==len(x['pos']),n
        c.append(np.zeros(len(x['tri']),np.uint8) if s is None else np.array([(z[v] if v<len(z) else -1)+1 for v in range(64)],np.uint8)[s[x['tri'][:,0]]])
    c=np.concatenate(c); c=np.pad(c,(0,len(P)-len(c)),mode='edge'); C=np.zeros_like(C); C[:,0]=c; return P,N,C
art.geo=geo
def zmap(A,g,names,sh=(0,0)):
    """(box, area + 1 of the nearest section, 255 where these models are not)"""
    _,ids,(_,cb)=A.comp(g,names,True,FULL,sh); M=ids>=0
    if not M.any(): return None
    ys=np.where(M.any(1))[0]; xs=np.where(M.any(0))[0]; b=(xs[0],ys[0],xs[-1]+1,ys[-1]+1); q=(slice(b[1],b[3]),slice(b[0],b[2])); return np.array(b),np.where(M[q],cb[q][...,0],255).astype(np.uint8)
def gun(spec):
    t0=time.time(); NOW['spec']=spec; A=Art(spec); cat=json.load(open(ART+'catalog.json'))['guns']; G=[g for g in (cat if isinstance(cat,list) else cat.values()) if g['spec']==spec][0]; E={e['mod']:e for e in json.load(open(ART+'guns/'+G['folder']+'/gun.json'))['mods']}; o={}; non=[]
    for n in A.g0.order[1:]:
        if len(mdl(n)['parts']):
            z=zmap(A,A.g0,[n])
            if z: o['b '+n]=z
            if not ZONES[spec].get(n): non.append(n)
    for m,e in E.items():
        if e.get('drawn_in_icon') or not e.get('done'): continue
        g,new,old,need=A.config(m); new=[n for n in new if len(mdl(n)['parts'])]; sh=e.get('fit_shift_px') or (0,0); s4=(int(round(sh[0]*SS)),int(round(sh[1]*SS)))
        names=[n for n in new if n not in A.g0.placed or np.abs(A.g0.placed[n]['M']-g.placed[n]['M']).max()*A.s>.3 or n in old or A.mat(m)] or new
        z=zmap(A,g,names,s4)
        if z: o['p '+m]=z
        non+=[n for n in names if not ZONES[spec].get(n)]
    np.savez_compressed(f'{OUT}/{spec}.npz',**{k+t:v for k,z in o.items() for t,v in zip((' box',' zone'),z)}); return f"{G['name']}: {len(o)} pieces, no areas for {sorted(set(non))}, {time.time()-t0:.0f}s"
def low():
    import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1),0x4000)
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); from concurrent.futures import ProcessPoolExecutor,as_completed
    keys=json.load(open(ART+'catalog.json'))['guns']; keys=[g['spec'] for g in (keys if isinstance(keys,list) else keys.values())]; ks=[k for k in keys if len(sys.argv)<4 or any(a in k for a in sys.argv[3:])]
    with ProcessPoolExecutor(min(int(os.environ.get('NP','6')),len(ks)),initializer=low) as ex:
        fs={ex.submit(gun,k):k for k in ks}
        for f in as_completed(fs):
            if f.exception(): import traceback; print('ERROR',fs[f],repr(f.exception())); traceback.print_exception(f.exception())
            else: print(f.result(),flush=True)
