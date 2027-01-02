"""pack.py OUTDIR TEXDIR PIECESDIR (from wrapped.py) WRAPS.json (from wraps.py): all add-on parts (done, not a replacement) of both catalogs, every gun in pieces (pieces.py) and the painted guns (flat.py) -> gun_art.bin, gun_art_no_unique.bin (the same without the painted guns), gun_art_no_colors.bin (without the shop's paints and wraps), art.json (for checks)"""
import sys,os,json,struct,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
from concurrent.futures import ProcessPoolExecutor
ART=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RULE=-4096   # times Q it is PartMove::kRule: no move; 0 after it: hidden with that part, 1: shown only with it
# what lies on what: later ones over earlier ones
ORDER=['receiver','Frame','Bolt','sear','Stock','Barrel','dustcover','MAGAZINE','magwell','mag_assist','grip','pgrip','rail_bottom','scopemount','riser','sight_front','sight_rear','muzzle','Under','underbarrel','underslung','foregrip','Flashlight','accessory','optic','optics','sight_optic']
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
def painted():
    """the unique guns: [dict(id, name, weapon, key, kit)], key: numbers that only this gun has; and the numbers of wraps and frame colours, which hide a gun's own paint"""
    import zipfile,collections
    z=zipfile.ZipFile(f'{ART}/source/wdata/w.zip'); rd=lambda n:[json.loads(l) for l in z.read(n).decode('utf8').split('\n') if l.strip()]
    N={m['id']:m['name'] for m in json.load(open(f'{ART}/source/cards/names.json',encoding='utf8'))}; D={d['item'].lower():d for d in rd('weapon_mods.jsonl')}; about=lambda m:D.get(m.lower()) or {}
    U=[dict(id=k['catalog_id'],name=N[k['catalog_id']],weapon=x['weapon_hash'],kit=[m['mod'] for m in k['mods']],loose=[m['mod'] for m in k['mods'] if m['slot'] is None]) for x in rd('weapons.jsonl') for k in x['kits'] if k['catalog_id'] in N]; assert len(U)==len(N)
    own={k['id']:g['spec'] for d,g in guns() for k in json.load(open(d+'gun.json'))['kits']}   # the lists of the K17 are missing there
    for u in U: u['spec']=own.get(u['id']) or 'weaponspec_pistol_polymer_'+('auto' if u['id'].startswith('weaponkit_pistol_polymer_auto') else 'default')
    use=collections.Counter(m for u in U for m in set(u['kit'])); parts={num(e['mod']) for _,g in guns() for e in g['mods']}
    for u in U:
        own=[m for m in u['loose'] if use[m]==1 and num(m) not in parts]; main=[m for m in own if not about(m).get('category_name')]
        # the number of the paint; of several without a place in the shop the cheapest; a gun painted with plain colours only is known by all of those together
        if len(main)>1: main=sorted((m for m in main if not about(m).get('name')),key=lambda m:about(m).get('price') or 0)[:1]
        u['key']=main or own; assert main and len(main)==1 or not main and len(own)>1,(u['name'],main,own)
    return sorted(U,key=lambda u:u['id']),sorted({num(m) for m,d in D.items() if (d.get('category_name') or '').startswith(('Modify > Cosmetics > Wraps','Modify > Cosmetics > Colors > Primary Frame'))})
def kits():
    """[(number, [parts])]: a gun that came as one of the game's sets has only the number of the set fitted in the inventory, not the parts"""
    import zipfile
    o={}
    for l in zipfile.ZipFile(f'{ART}/source/wdata/w.zip').read('weapons.jsonl').decode('utf8').split('\n'):
        for k in (json.loads(l).get('kits') or []) if l.strip() else []:
            v=[num(m['mod']) for m in k['mods']]; assert v and o.setdefault(num(k['catalog_id']),v)==v,k['catalog_id']
    return sorted(o.items())
def paints():
    """[(number, rgb, area, name)]: what the shop sells; area + 256: a finish, which a colour goes over; 8: a wrap. rgb is how it shows in the game, which is darker than the raw colour for metal"""
    o=[]
    for k,v in json.load(open(f'{ART}/source/paint/shop_paints.json')).items():
        if v['wrap']: o.append((int(k,16),0,8,v['name'])); continue
        (a,t,rgb,_),=v['paint']; o.append((int(k,16),rgb,a+(256 if t=='mat' else 0),v['name']))
    return sorted(o)
def tile(g):
    """how many pixels of the HUD picture a wrap of the usual size takes to repeat: 125 mm on handguns and 157 mm on long guns, measured on photos of the ES9 and the Mediator"""
    return g['fit']['scale']*(125 if g['spec'].startswith(('weaponspec_pistol','weaponspec_revolver','0x')) else 157)
def rules(e):
    """[(part, RULE, 1)]: shown only with one of these (PartMove::kRule)"""
    return [(num(x),RULE,1) for x in e['needs_one_of']] if e.get('only_with_that') else []
def name(e): return e['models'][-1].removeprefix('w_').removeprefix('at_')
def num(m):
    if m.startswith('0x'): return int(m,16)
    h=0
    for c in m.lower().encode(): h=(h+c)&0xffffffff; h=(h+(h<<10))&0xffffffff; h^=h>>6
    h=(h+(h<<3))&0xffffffff; h^=h>>11; return (h+(h<<15))&0xffffffff
if __name__=='__main__':
    out,tex,pcs,wrp=sys.argv[1:5]; os.makedirs(out,exist_ok=True); t0=time.time(); G=guns()
    with ProcessPoolExecutor(6,initializer=low) as ex: R=list(ex.map(job,[(d,g,tex) for d,g in G]))
    T=dict(guns=[],parts=[],pieces=[],fits=[],arts=[],moves=[],layers=[],rings=[],points=[]); text=bytearray(); names={}; J=[]
    def s(t):
        if t not in names: names[t]=len(text); text.extend(t.encode()+b'\0')
        return names[t]
    np_=0
    def art(L,u,order):
        global np_
        n=sum(len(l[1]) for l in L); pt=sum(len(p) for l in L for p in l[1]); T['arts'].append(struct.pack('<8I',len(T['layers']),len(L),len(T['rings']),n,np_,pt*2,u,order))
        for c,x,*a in L:   # the pieces also have a paint area and a shade (paintable.py)
            T['layers'].append(struct.pack('<IH2B',c,len(x),*(a or (0,64))))
            for p in x: T['rings'].append(struct.pack('<H',len(p))); T['points'].append(struct.pack(f'<{2*len(p)}h',*[v for q in p for v in q])); np_+=2*len(p)
        return len(T['arts'])-1,pt
    W={}   # the wraps come first, their points are in 1/4096 of the tile
    for k,v in json.load(open(wrp)).items(): W[int(k,16)]=(v['per'],art(v['layers'],0,0)[0])
    T['wraps']=[struct.pack('<IfI',k,*W[k]) for k in sorted(W)]; T['places']=[]
    for (d,g),r in zip(G,R):
        A={e['mod']:e for e in g['mods']}; idx={}; first=len(T['parts']); js=[]
        for m,(L,u) in r.items():
            e=A[m]; idx[m],pt=art(L,u,ORDER.index(e['slot']))
            js.append(dict(mod=m,layers=L,under=u,points=pt))
        f=f"{pcs}/{g['spec']}.json"; pj=json.load(open(f)); carried={}
        for p in pj['pieces']:
            if p['part'] and p['moves']: carried.setdefault(num(p['part']),{num(x):v for x,v in p['moves'].items()})
        shown={num(x) for x in r}|{num(m) for m,e in A.items() if e.get('same_as') in r}   # only what takes the place of something carries parts of a painted gun
        same={m:e['same_as'] for m,e in A.items() if e.get('same_as') in r}
        for m in list(r)+list(same):
            e=A[same.get(m,m)]; mv=[(num(x),-v[0],v[1]) for x,v in (e.get('moves_with') or {}).items() if x in r]; seen={x for x,_,_ in mv}; mv+=rules(e); mv+=[(x,dx,dy) for x,(dx,dy) in carried.get(num(m),{}).items() if x not in seen and x not in shown]
            T['parts'].append(struct.pack('<5I',num(m),s(name(e)),idx[same.get(m,m)],len(T['moves']),len(mv)))
            for x,dx,dy in mv: T['moves'].append(struct.pack('<I2h',x,round(dx*Q),round(dy*Q)))
        fp=len(T['pieces']); ff=len(T['fits']); assert max([p['bit'] for p in pj['pieces']])<32
        for o,p in enumerate(pj['pieces']):
            i,_=art(p['layers'],p['under'],o); w=p.get('wrap'); T['places'].append(struct.pack('<i2h',*((art(w['layers'],0,0)[0],*(round(v*Q) for v in w['at'])) if w else (-1,0,0)))); T['pieces'].append(struct.pack('<IiIIII',num(p['part']) if p['part'] else 0,p['bit'],s(name(A[p['part']]) if p['part'] else p['name'].removeprefix('w_').removeprefix('at_')),i,len(T['moves']),len(p['moves'])+len(ru:=rules(A[p['part']]) if p['part'] else [])))
            for x,dx,dy in [(num(x),*v) for x,v in p['moves'].items()]+ru: T['moves'].append(struct.pack('<I2h',x,round(dx*Q),round(dy*Q)))
        F={f['part']:f for f in pj['fits']}
        for m,to in [(m,m) for m in F]+[(m,e['same_as']) for m,e in A.items() if e.get('same_as') in F]: f=F[to]; T['fits'].append(struct.pack('<5I',num(m),num(to),s(name(A[m])),f['removes'],int(f['replaces'])))
        w=g['wheel_from_R']; T['guns'].append(struct.pack('<2Q9I5f',int(g['icon_hud'],16),int(g['icon_wheel'],16),int(g['weapon_hash'],16),num(g['spec']),s(g['name']),first,len(T['parts'])-first,fp,len(T['pieces'])-fp,ff,len(T['fits'])-ff,w['r'],w['ox'],w['oy'],Image.open(f"{tex}/{g['icon_wheel']}_m0.png").width,tile(g))); J.append(dict(folder=d,spec=g['spec'],icon=g['icon_hud'],parts=js))
    K=('guns','parts','pieces','fits','skins','arts','moves','layers','numbers','rings')
    def write(file,unique=True,colours=True):
        """with the unique guns in their own paint, or only known by their parts; with what the shop sells, or without"""
        q=dict(T)
        if not colours: q.update(paints=[],wraps=[],places=[struct.pack('<i2h',-1,0,0)]*len(T['pieces']))
        if not unique: q['skins']=[r[:8]+b'\xff'*8+r[16:] for r in T['skins']]
        # only the drawings that are used
        refs=[('parts','<5I',2),('pieces','<IiIIII',3),('skins','<10I',2),('skins','<10I',3),('wraps','<IfI',2),('places','<i2h',0)]; none={-1,0xFFFFFFFF}
        used=sorted({struct.unpack(f,r)[i] for k,f,i in refs for r in q[k]}-none); new={o:n for n,o in enumerate(used)}; q.update(arts=[],layers=[],rings=[],points=[]); at=0
        for o in used:
            l,nl,r,nr,_,nv,u,order=struct.unpack('<8I',T['arts'][o]); q['arts'].append(struct.pack('<8I',len(q['layers']),nl,len(q['rings']),nr,at,nv,u,order)); q['layers']+=T['layers'][l:l+nl]; q['rings']+=T['rings'][r:r+nr]; q['points']+=T['points'][r:r+nr]; at+=nv
        for k,f,i in refs:
            o=[]
            for r in q[k]: v=list(struct.unpack(f,r)); v[i]=new.get(v[i],v[i]); o.append(struct.pack(f,*v))
            q[k]=o
        t=bytes(text)+b'\0'*(len(text)%2); q['rings']+=[b'\0\0']*(len(q['rings'])%2); cnt=[len(q[k]) for k in K]+[at,len(t)]
        data=b'WPA7'+struct.pack('<15I',len(T['kits']),*cnt,len(q['paints']),len(q['wraps']))+b''.join(b''.join(q[k]) for k in K[:5]+('kits','paints','wraps','places')+K[5:]+('points',))+t; open(out+'/'+file,'wb').write(data); print(file,dict(zip(K+('values','text'),cnt)),len(data)/1e6,'MB')
    def numbers(v):
        f=len(T['numbers']); T['numbers']+=[struct.pack('<I',x) for x in v]; return f,len(v)
    T['skins']=[]; T['numbers']=[]; T['kits']=[struct.pack('<3I',k,*numbers(v)) for k,v in kits()]; T['paints']=[struct.pack('<4I',*q[:3],s(q[3])) for q in paints()]
    U,cover=painted()
    cov=numbers(cover); at={g['spec']:i for i,(_,g) in enumerate(G)}; assert all(int(G[at[u['spec']]][1]['weapon_hash'],16)==int(u['weapon'],16) for u in U)
    for u in U:
        L=[(c,r) for c,r in json.load(open(f"{ART}/unique/fl/{u['id']}.json"))]; i,_=art(L,1,0); f=f"{ART}/unique/fl_wheel/{u['id']}.json"; iw=art([(c,r) for c,r in json.load(open(f))],1,0)[0] if os.path.exists(f) else i   # the wheel shows the guns from the other side: lettering that was turned round for the HUD is as on the card there
        T['skins'].append(struct.pack('<10I',at[u['spec']],s(u['name']),i,iw,*numbers([num(m) for m in u['key']]),*numbers([num(m) for m in u['kit']]),*cov))
    write('gun_art.bin'); write('gun_art_no_unique.bin',unique=False); write('gun_art_no_colors.bin',colours=False); json.dump(J,open(out+'/art.json','w')); json.dump(U,open(out+'/unique.json','w'))
    pts=sorted((p['points'],g['spec'],p['mod']) for g in J for p in g['parts']); print('points per part, median',pts[len(pts)//2][0],'most',pts[-4:]); print('%.0f s'%(time.time()-t0))
