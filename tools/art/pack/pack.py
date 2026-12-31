"""pack.py OUTDIR TEXDIR PIECESDIR: all add-on parts (done, not a replacement) of both catalogs, and every gun in pieces (pieces.py) -> gun_art.bin, art.json (for checks)"""
import sys,os,json,struct,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
from concurrent.futures import ProcessPoolExecutor
ART=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# what lies on what: later ones over earlier ones
ORDER=['receiver','Frame','Bolt','sear','Stock','Barrel','dustcover','MAGAZINE','magwell','mag_assist','grip','rail_bottom','scopemount','riser','sight_front','sight_rear','muzzle','Under','underbarrel','underslung','foregrip','Flashlight','accessory','optic','optics','sight_optic']
def guns():
    o=[]
    for r in('all','all_b'):
        c=json.load(open(f'{ART}/{r}/catalog.json')); 
        for g in (c['guns'] if isinstance(c['guns'],list) else c['guns'].values()): o.append((f"{ART}/{r}/guns/{g['folder']}/",g))
    return o
def job(a):
    d,g,tex=a; ic=np.array(Image.open(f"{tex}/{g['icon_hud']}_m0.png").convert('RGBA')).astype(np.float32)/255; o={}
    for e in g['mods']:
        if e.get('done') and not e['replaces']: o[e['mod']]=part(d+e['file']+'.npz',ic,np.array(Image.open(d+e['full_hud_base']).convert('RGBA')).astype(np.float32)/255 if e.get('full_hud_base') else None)
    # few colours per gun, so that several parts together stay under the limit of one byte per style
    fixed={BLACK,SEAM,TOP,LOW}; cs={}
    for L,_ in o.values():
        for c,r in L:
            if c not in fixed: cs[c]=cs.get(c,0)+sum(map(len,r))
    k=list(cs); mp={}
    if k:
        P=np.array([[c>>16&255,c>>8&255,c&255] for c in k],float); w=np.array([cs[c] for c in k],float); cen=P[[int(w.argmax())]]
        while len(cen)<min(54,len(k)):
            q=((P[:,None]-cen)**2).sum(2).min(1)
            if q.max()<2: break
            cen=np.vstack([cen,P[int(q.argmax())]])
        for _ in range(8): t=((P[:,None]-cen)**2).sum(2).argmin(1); cen=np.array([np.average(P[t==i],0,w[t==i]) if (t==i).any() else cen[i] for i in range(len(cen))])
        t=((P[:,None]-cen)**2).sum(2).argmin(1); mp={c:0xFF000000|sum(int(v)<<s for v,s in zip(np.round(cen[i]),(16,8,0))) for c,i in zip(k,t)}
    return {m:([(mp.get(c,c),r) for c,r in L],u) for m,(L,u) in o.items()}
def name(e): return e['models'][-1].removeprefix('w_').removeprefix('at_')
def num(m):
    if m.startswith('0x'): return int(m,16)
    h=0
    for c in m.lower().encode(): h=(h+c)&0xffffffff; h=(h+(h<<10))&0xffffffff; h^=h>>6
    h=(h+(h<<3))&0xffffffff; h^=h>>11; return (h+(h<<15))&0xffffffff
if __name__=='__main__':
    out,tex,pcs=sys.argv[1:4]; os.makedirs(out,exist_ok=True); t0=time.time(); G=guns()
    with ProcessPoolExecutor(6,initializer=low) as ex: R=list(ex.map(job,[(d,g,tex) for d,g in G]))
    T=dict(guns=[],parts=[],pieces=[],fits=[],arts=[],moves=[],layers=[],rings=[],points=[]); text=bytearray(); names={}; J=[]
    def s(t):
        if t not in names: names[t]=len(text); text.extend(t.encode()+b'\0')
        return names[t]
    np_=0
    def art(L,u,order):
        global np_
        n=sum(len(x) for _,x in L); pt=sum(len(p) for _,x in L for p in x); T['arts'].append(struct.pack('<8I',len(T['layers']),len(L),len(T['rings']),n,np_,pt*2,u,order))
        for c,x in L:
            T['layers'].append(struct.pack('<2I',c,len(x)))
            for p in x: T['rings'].append(struct.pack('<H',len(p))); T['points'].append(struct.pack(f'<{2*len(p)}h',*[v for q in p for v in q])); np_+=2*len(p)
        return len(T['arts'])-1,pt
    for (d,g),r in zip(G,R):
        A={e['mod']:e for e in g['mods']}; idx={}; first=len(T['parts']); js=[]
        for m,(L,u) in r.items():
            e=A[m]; idx[m],pt=art(L,u,ORDER.index(e['slot']))
            js.append(dict(mod=m,layers=L,under=u,points=pt))
        same={m:e['same_as'] for m,e in A.items() if e.get('same_as') in r}
        for m in list(r)+list(same):
            e=A[same.get(m,m)]; mv=[(num(x),-v[0],v[1]) for x,v in (e.get('moves_with') or {}).items() if x in r]
            T['parts'].append(struct.pack('<5I',num(m),s(name(e)),idx[same.get(m,m)],len(T['moves']),len(mv)))
            for x,dx,dy in mv: T['moves'].append(struct.pack('<I2h',x,round(dx*Q),round(dy*Q)))
        f=f"{pcs}/{g['spec']}.json"; pj=json.load(open(f)) if os.path.exists(f) or 'PARTIAL' not in os.environ else dict(pieces=[dict(bit=0,part=0,name='x',layers=[],under=0,moves={})],fits=[]); fp=len(T['pieces']); ff=len(T['fits']); assert max([p['bit'] for p in pj['pieces']])<32
        for o,p in enumerate(pj['pieces']):
            i,_=art(p['layers'],p['under'],o); T['pieces'].append(struct.pack('<IiIIII',num(p['part']) if p['part'] else 0,p['bit'],s(name(A[p['part']]) if p['part'] else p['name'].removeprefix('w_').removeprefix('at_')),i,len(T['moves']),len(p['moves'])))
            for x,(dx,dy) in p['moves'].items(): T['moves'].append(struct.pack('<I2h',num(x),round(dx*Q),round(dy*Q)))
        F={f['part']:f for f in pj['fits']}
        for m,to in [(m,m) for m in F]+[(m,e['same_as']) for m,e in A.items() if e.get('same_as') in F]: f=F[to]; T['fits'].append(struct.pack('<5I',num(m),num(to),s(name(A[m])),f['removes'],int(f['replaces'])))
        T['guns'].append(struct.pack('<Q8I',int(g['icon_hud'],16),int(g['weapon_hash'],16),s(g['name']),first,len(T['parts'])-first,fp,len(T['pieces'])-fp,ff,len(T['fits'])-ff)); J.append(dict(folder=d,spec=g['spec'],icon=g['icon_hud'],parts=js))
    if len(text)%2: text.append(0)
    if len(T['rings'])%2: T['rings'].append(b'\0\0')
    cnt=[len(T[k]) for k in('guns','parts','pieces','fits','arts','moves','layers','rings')]+[np_,len(text)]
    body=b''.join(b''.join(T[k]) for k in('guns','parts','pieces','fits','arts','moves','layers','rings','points')); data=b'WPA2'+struct.pack('<11I',0,*cnt)+body+bytes(text)
    open(out+'/gun_art.bin','wb').write(data); json.dump(J,open(out+'/art.json','w'))
    pts=sorted((p['points'],g['spec'],p['mod']) for g in J for p in g['parts']); print(dict(zip(('guns','parts','pieces','fits','arts','moves','layers','rings','values','text'),cnt)),len(data)/1e6,'MB'); print('points per part, median',pts[len(pts)//2][0],'most',pts[-4:]); print('%.0f s'%(time.time()-t0))
