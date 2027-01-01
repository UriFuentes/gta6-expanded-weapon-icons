"""sprite.py long|short OUT spec...: every gun as whole pieces, one per model of the icon and one per part, 4x masks and colours in R space -> OUT/<spec>.pkl"""
import sys,os,pickle,time
FAM,OUT=sys.argv[1:3] if len(sys.argv)>2 else ('long','.'); HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE+'/../source/'+FAM+'/w')
from art import *
CAT={'long':'all_b','short':'all'}[FAM]; ART=HERE.replace('\\','/')+'/../'+CAT+'/'
FULL=(0,0,CW,CH)
def upc(a): return np.stack([np.array(Image.fromarray(a[...,i].astype(np.float32)).resize((a.shape[1]*SS,a.shape[0]*SS),Image.BICUBIC)) for i in range(a.shape[2])],-1).clip(0,1)
def bbox(M):
    ys=np.where(M.any(1))[0]; xs=np.where(M.any(0))[0]; return (max(xs[0]-20,0),max(ys[0]-20,0),min(xs[-1]+21,M.shape[1]),min(ys[-1]+21,M.shape[0]))
def iso(A,g,names,mod,old,sh=(0,0),vis=None):
    """these models alone, drawn like Art.layers draws a part: silhouette, depth, colours, index of the model (whole 4x canvas, cut to a box)"""
    zn,idn,(nb,cb)=A.comp(g,names,True,FULL,sh); M=idn>=0
    if not M.any(): return None
    b=bbox(M); q=(slice(b[1],b[3]),slice(b[0],b[2])); zn,idn,nb,cb,M=zn[q],idn[q],nb[q],cb[q],M[q]; V=M; vis=vis[q]&M if vis is not None and (vis[q]&M).any() else V
    K=A.cls(mod) if mod in A.mm and [p for p in A.mm[mod]['parts'] if p in NODES] else 'other'; own0=names; own=[x for x in own0 if not x.startswith('w_at')]; gen=own0[-1].startswith('w_at') and K in('muzzle','optic','light','grip'); own=[] if gen else own
    par=g.placed[names[0]]['parent']; base=STYLE[K]
    if K=='mag' or own: base=A.tone(old or [par],base)
    if names==old: base=A.tone(names,base)   # a piece of the icon: its own tone there
    paint=A.mat(mod); icm=A.icm(mod)
    if own and mod not in A.r['mods'] and all('cheekriser' in n for n in own) and paint: paint=None; base=(64,63,71)   # a pad or riser is dark on wood too
    if paint and own:
        same=set(own0)==set(old) and mod not in A.r['mods']
        if paint=='polymer' and mod not in A.r['mods']: base=(64,63,71) if same or not icm or icm[0]!='polymer' else base
        elif paint=='wood' and base[0]-base[2]<=24: base=A.woodtone()
    col=np.empty((*V.shape,3)); col[:]=np.array(base)/255; cf=cb.astype(float); sat=(cf[...,0]-cf[...,2]>22)&V&(paint!='polymer'); bs=np.array(base,float); base_sat=bs[0]-bs[2]>24
    if sat.any() and own and not base_sat: lum=cf[sat].mean(1,keepdims=True); col[sat]=np.clip((lum+(cf[sat]-lum)*.62)*np.array([1.05,.95,1.0])/255,0,1)
    if base_sat and own and not sat[V].mean()>.25 and paint!='wood': col[V&~sat]=np.array(STYLE['other'])/255
    elif base_sat and sat.any(): col[V&~sat]=np.array(STYLE['optic'])/255*1.1
    n=nb/np.maximum(np.linalg.norm(nb,axis=2,keepdims=True),1e-9); ny=n[...,1]; qn=np.round(ny*3)/3*.6+ny*.4; col=col*np.interp(qn,[-1,-.5,0,.45,.8,1],[.55,.72,1,1.12,1.32,1.36])[...,None]
    ys=np.where(vis.any(1))[0]; xs=np.where(vis.any(0))[0]; yy=np.arange(V.shape[0])
    if ys[-1]>ys[0]: col=col*np.interp(yy,[ys[0],ys[-1]],[1.14,.82])[:,None,None]
    if xs[-1]>xs[0]: col=col*np.interp(np.arange(V.shape[1]),[xs[0],xs[-1]],[1.04,.93])[None,:,None]
    zz=np.where(V,zn,-1e3); d=np.zeros_like(V); lim=1.6*max(1,.7/A.s)
    for ax in(0,1):
        S1=[slice(None)]*2; S2=[slice(None)]*2; S1[ax]=slice(SS,None); S2[ax]=slice(None,-SS); S1=tuple(S1); S2=tuple(S2)
        d[S2]|=V[S1]&V[S2]&((np.abs(zz[S1]-zz[S2])>lim)|((n[S1]*n[S2]).sum(2)<.45)|(idn[S1]!=idn[S2]))
    col=np.where(d[...,None],col*.55,col)
    whole=close(M); B=whole.astype(np.float32); k=int(1.75*SS)
    for ax in(0,1):
        c=np.cumsum(np.pad(B,[(k+1,k) if i==ax else (0,0) for i in(0,1)],mode='edge'),ax,dtype=np.float64); B=(np.take(c,range(2*k+1,c.shape[ax]),ax)-np.take(c,range(0,c.shape[ax]-2*k-1),ax))/(2*k+1)
    gy,gx=np.gradient(B); dirn=gy/(np.hypot(gx,gy)+1e-9); edge=whole&dil(~whole,1.3*SS)
    col=np.where((V&edge&(dirn>.72))[...,None],np.array([.955,.94,.72]),col); col=np.where((V&edge&(dirn<-.72))[...,None],np.array([.90,.56,.95]),col)
    return dict(box=b,M=M,z=zn,col=np.clip(col,0,1).astype(np.float32),id=idn)
def put(P,a,box):
    """array a with 4x canvas box into the piece's frame"""
    o=np.zeros((*P['M'].shape,*a.shape[2:]),a.dtype); X0,Y0=box[0]-P['box'][0],box[1]-P['box'][1]; h,w=a.shape[:2]; H_,W_=P['M'].shape; u0,v0,u1,v1=max(X0,0),max(Y0,0),min(X0+w,W_),min(Y0+h,H_)
    if u1>u0 and v1>v0: o[v0:v1,u0:u1]=a[v0-Y0:v1-Y0,u0-X0:u1-X0]
    return o
def grow(P,m):
    """frame made m pixels larger on all sides"""
    b=P['box']; n=(max(b[0]-m,0),max(b[1]-m,0),min(b[2]+m,CW*SS),min(b[3]+m,CH*SS)); p=((b[1]-n[1],n[3]-b[3]),(b[0]-n[0],n[2]-b[2]))
    for k in('M','z','col','id'): a=P[k]; P[k]=np.pad(a,p+((0,0),)*(a.ndim-2),constant_values={'z':-1e9,'id':-1}.get(k,0))
    P['box']=n; return P
def label(A,vis,near=2*SS):
    """the model of every icon pixel; what no model covers goes to the nearest one, but sights and mounts take only what touches them (a hammer is not part of the sight)"""
    L=A.id0.copy(); small=np.array([bool(re.search('sight|rail|mount|trigger',n)) for n in A.g0.order]+[False])
    for k in range(60*SS):
        if not (vis&(L<0)).any(): break
        for ax,dd in((0,1),(0,-1),(1,1),(1,-1)):
            R_=np.roll(L,dd,ax)
            if near<=k<30*SS: R_=np.where(small[R_],-1,R_)
            L=np.where(L<0,R_,L)
    return L
SAT=.12
def wooden(A,L,ic,vis):
    """wood-coloured pixels at the rim of a wooden model are part of it, not of the metal beside it"""
    w=vis&(ic[...,0]-ic[...,2]>SAT); N=len(A.g0.order); al=np.bincount(L[vis&(L>=0)],minlength=N); wd=np.bincount(L[w&(L>=0)],minlength=N); W=np.append((wd>.5*np.maximum(al,1))&(wd>.03*max(wd.max(),1)),False)   # a metal model with only a sliver of the wood is not wooden
    if not W.any(): return L
    take=w&(L>=0)&~W[L]; N_=np.where(W[L]&(L>=0),L,-1)   # the nearest wooden model, also across a dark line
    for _ in range(14*SS):
        for ax,dd in((0,1),(0,-1),(1,1),(1,-1)): R_=np.roll(N_,dd,ax); N_=np.where(N_<0,R_,N_)
    return np.where(take&(N_>=0),N_,L)
def gun(spec):
    t0=time.time(); A=Art(spec); cat=json.load(open(ART+'catalog.json'))['guns']; G=[g for g in (cat if isinstance(cat,list) else cat.values()) if g['spec']==spec][0]; d=ART+'guns/'+G['folder']+'/'; E={e['mod']:e for e in json.load(open(d+'gun.json'))['mods']}
    ic=upc(A.im); vis=(ic[...,3]>.6)&((ic[...,:3].max(2)>.16)|((A.id0>=0)&ero(ic[...,3]>.5,3.3*SS))); L=wooden(A,label(A,vis),ic,vis)   # which model each icon pixel belongs to
    base=[]
    for n in A.g0.order[1:]:
        if not len(mdl(n)['parts']): continue
        own=vis&(L==A.g0.order.index(n)); P=iso(A,A.g0,[n],A.g0.placed[n]['mod'],[n],vis=own if own.any() else None)
        if P is None: continue
        P=grow(P,12*SS); b=P['box']; q=(slice(b[1],b[3]),slice(b[0],b[2])); o=own[q]; inside=A.id0[q]==A.g0.order.index(n)
        # the icon's own pixels where this model is in front; the drawing of the model where something hides it
        hid=P['M']&~inside; keep=o|hid; P['col']=np.where(o[...,None],ic[q][...,:3],P['col']).astype(np.float32); P['fill']=keep; P['sil']=P['M']|o; P['name']=n; P['mod']=A.g0.placed[n]['mod']; P['icon']=o; P['dark']=(ic[q][...,3]>.5)&(L[q]==A.g0.order.index(n))&~o; base.append(P)
    lit=((ic[...,3]>.6)&(ic[...,:3].max(2)>.16))[2::SS,2::SS]; own1={}
    for P in base: b=P['box']; o=np.zeros((CH*SS,CW*SS),bool); o[b[1]:b[3],b[0]:b[2]]=P['icon']; own1[P['name']]=o[2::SS,2::SS]&lit
    parts=[]; info={}
    for m,e in E.items():
        if e.get('drawn_in_icon') or not e.get('done'): continue
        cfg=A.config(m); g,new,old,need=cfg; new=[n for n in new if len(mdl(n)['parts'])]; sh=e.get('fit_shift_px') or (0,0); s4=(int(round(sh[0]*SS)),int(round(sh[1]*SS)))
        names=[n for n in new if n not in A.g0.placed or np.abs(A.g0.placed[n]['M']-g.placed[n]['M']).max()*A.s>.3 or n in old or A.mat(m)] or new
        P=iso(A,g,names,m,old,s4)
        if P is None: print('  empty',spec,e['file']); continue
        z=np.load(d+e['file']+'.npz'); bz=z['box']; bx=((bz[0]+PAD[0])*SS,(bz[1]+PAD[1])*SS); f=put(P,z['fill'].astype(np.float32)/255,bx); a=f[...,3]>.5
        ctx=[n for n in g.order[1:] if n not in names and len(mdl(n)['parts'])]; zc,idc,_=A.comp(g,ctx,False,FULL,s4); P=grow(P,10*SS); f=put(P,z['fill'].astype(np.float32)/255,bx); a=f[...,3]>.5; b=P['box']; zc=zc[b[1]:b[3],b[0]:b[2]]; more=a&~P['M']&~dil(idc[b[1]:b[3],b[0]:b[2]]>=0,1.5*SS)   # painted beyond the model, and not a stretch of some other part
        recol=bool(A.mat(m)) and set(names)==set(old)
        if recol: P=grow(P,6*SS); f=put(P,z['fill'].astype(np.float32)/255,bx); a=f[...,3]>.5; own=a; more=np.zeros_like(a)   # another finish of the same shape: just where the icon has it
        if recol:
            olds=[B for B in base if B['name'] in old]; bx_=[B['box'] for B in olds]
            n_=(min(b[0] for b in bx_),min(b[1] for b in bx_),max(b[2] for b in bx_),max(b[3] for b in bx_)); P=dict(box=n_,M=np.zeros((n_[3]-n_[1],n_[2]-n_[0]),bool)); hid=P['M'].copy(); dark=hid.copy(); mod_=hid.copy(); z_=np.full(hid.shape,-1e9,np.float32); c_=np.zeros((*hid.shape,3),np.float32)
            for B in olds:
                q=put(P,B['fill'],B['box']); hid|=q; dark|=put(P,B['dark'],B['box']); mod_|=put(P,B['M'],B['box']); zb=np.where(put(P,B['M'],B['box']),put(P,B['z'],B['box']),-1e9); c_=np.where(q[...,None],put(P,B['col'],B['box']),c_); z_=np.maximum(z_,zb)
            P.update(M=mod_,z=z_,col=c_,dark=dark&~hid); f=put(P,z['fill'].astype(np.float32)/255,bx); a=f[...,3]>.5; own=a&hid; more=np.zeros_like(a)
        else: own=a&P['M']&(P['z']>zc-1.)
        P['col']=np.where(own[...,None],f[...,:3],P['col']); P['col']=np.where(more[...,None],f[...,:3],P['col'])
        if recol and A.mat(m)=='polymer' and (own).any():   # what the drawing left of the wood
            r=hid&~own&(P['col'][...,0]-P['col'][...,2]>SAT); t=np.median(P['col'][own],0); g_=P['col'].mean(2,keepdims=True); P['col']=np.where(r[...,None],np.clip(t*(.55+.9*g_/max(float(np.median(g_[r])) if r.any() else 1,.05)*.5),0,1),P['col']).astype(np.float32)
        P["fill"]=P["sil"]=(hid if recol else P['M']|more); P['name']=e['file']; P['mod']=m; P['slot']=e['slot']; P['approved']=own
        gone=[n for n in A.g0.order[1:] if n in old or (n not in g.placed and not need) ]; P['gone']=[] if e.get('only_with_that') else [n for n in gone if n not in names or n in old]
        if e.get('full_hud_base'):   # what the approved picture takes away with it
            c=np.array(Image.open(d+e['full_hud_base']).convert('RGBA')).astype(np.float32)[:,::-1]/255; l=np.zeros((CH,CW),bool); l[PAD[1]:PAD[1]+128,PAD[0]:PAD[0]+512]=(c[...,3]>.6)&(c[...,:3].max(2)>.16)
            for n,o in own1.items():
                if n in P['gone'] or n in names or n not in g.placed or re.search('receiver|frame',n) or o.sum()<6 or np.abs(A.g0.placed[n]['M'][:2,3]-g.placed[n]['M'][:2,3]).max()*A.s>.6: continue
                if (o&~l).sum()/o.sum()>(.35 if re.search('rail|mount|handle|cover',n) else .6): P['gone'].append(n); print('  also gone',G['name'],e['file'],n,'%.2f'%((o&~l).sum()/o.sum()))
        P['names']=names; P['ix']={n:g.order.index(n) for n in names}; P['need']=need; P['replaces']=e['replaces']; parts.append(P)
    info=dict(spec=spec,name=G['name'],icon=G['icon_hud'],weapon=G['weapon_hash'],s=A.s,mods=A.r['mods'],folder=d)
    # where every piece goes when another part is fitted (R pixels, right and down)
    pos=lambda g,n: g.placed[n]['M'][:2,3] if n in g.placed else None
    mv={}; allp=[(('b',P['name']),P['name'],None) for P in base]+[(('p',P['mod']),n,P) for P in parts for n in P['names']]; slot=lambda m:A.mm[m]['slot']; B0={}
    for k,n,P in allp: B0[k,n]=pos(A.g0,n) if P is None else pos(A.config(P['mod'])[0],n)
    for x in [P for P in parts if re.search('(?i)barrel|frame|receiver|slide|hguard|handguard|dustcover|stock|scopemount|riser|magwell|pump|sight_rear|carry|front_rail|rail|under|pgrip',P['slot'] or '')]:
        cx=A.config(x['mod'])
        for k,n,P in allp:
            if P is None: p=pos(cx[0],n)
            else:
                if P['mod']==x['mod'] or slot(P['mod'])==slot(x['mod']): continue
                ms=[q for q in A.r['mods'] if slot(q) not in(slot(x['mod']),slot(P['mod']))]+[q for q in (cx[3][:1]+([] if x['mod'] in P['need'] else P['need'][:1])) if slot(q) not in(slot(x['mod']),slot(P['mod']))]+[x['mod'],P['mod']]
                gm=A.mk(ms,[y for y in A.r['extra'] if y in cx[0].placed and y not in P['gone']])
                if any(y not in gm.placed for q in ms for y in FORM.get((spec,A.mm[q]['parts'][-1]),([],))[0] if 'receiver' in y): continue   # the stock stands on a receiver of its own, which is not in this assembly
                p=pos(gm,n)
            if p is None:
                if P is not None and 'railplate' in n and pos(gm,P['names'][-1]) is not None: mv.setdefault((k,n),{})[x['mod']]=(4096.,0.)   # the sight stands on the gun's own rail, without its plate
                continue
            dv=(p-B0[k,n])*A.s
            if np.abs(dv).max()>.4: mv.setdefault((k,n),{})[x['mod']]=(round(float(dv[0]),2),round(float(-dv[1]),2))
    for x in parts:   # a grip that came with a stock makes way for another grip
        if x['slot']=='pgrip':
            for P in parts:
                if 'tock' in P['slot'] and 'w_ar_duke_01_pgrip_01' in P['names']: mv.setdefault((('p',P['mod']),'w_ar_duke_01_pgrip_01'),{})[x['mod']]=(4096.,0.)
    moves={}; one=lambda a,b:set(a)==set(b) and all(max(abs(a[m][0]-b[m][0]),abs(a[m][1]-b[m][1]))<.7 for m in a)
    for P in base:
        if (('b',P['name']),P['name']) in mv: moves['b',P['name']]=mv[('b',P['name']),P['name']]
    for P in list(parts):   # models of one part that move differently (front and rear sight) become pieces of their own
        k=('p',P['mod']); gr=[]
        for n in P['names'][::-1]:
            d=mv.get((k,n),{}); q=next((q for q in gr if one(q[0],d)),None)
            if q: q[1].append(n)
            else: gr.append((d,[n]))
        if len(gr)>1 and 'id' in P:
            l=np.where(P['M'],P['id'],-1)
            for _ in range(12*SS):
                for ax,dd in((0,1),(0,-1),(1,1),(1,-1)): r=np.roll(l,dd,ax); l=np.where(l<0,r,l)
            F=[P['fill']&np.isin(l,[P['ix'][n] for n in ns]) for _,ns in gr]
            for j,((d,ns),f) in enumerate(zip(gr,F)):
                if j and f.sum()<40: continue
                if d: moves[k+((j,) if j else ())]=d
                Q={**P,'fill':f,'sil':f,'M':P['M']&f,'z':np.where(f,P['z'],-1e9).astype(np.float32)}
                if j: Q['sub']=j; parts.append(Q)
                else: main=Q
            P.update(main); print('  split',G['name'],P['name'],[ns for _,ns in gr])
        elif gr[0][0]: moves[k]=gr[0][0]
    pickle.dump(dict(info=info,base=base,parts=parts,moves=moves),open(f'{OUT}/{spec}.pkl','wb')); print(G['name'],len(base),'pieces',len(parts),'parts',sum(map(len,moves.values())),'moves %.0fs'%(time.time()-t0),flush=True)
def low():
    import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1),0x4000)
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); from concurrent.futures import as_completed
    keys=json.load(open(ART+'catalog.json'))['guns']; keys=[g['spec'] for g in (keys if isinstance(keys,list) else keys.values())]; ks=[k for k in keys if len(sys.argv)<4 or any(a in k for a in sys.argv[3:])]
    with ProcessPoolExecutor(min(int(os.environ.get("NP","6")),len(ks)),initializer=low) as ex:
        fs={ex.submit(gun,k):k for k in ks}
        for f in as_completed(fs):
            if f.exception(): import traceback; print('ERROR',fs[f],repr(f.exception())); traceback.print_exception(f.exception())
