"""truth.py long|short OUT [spec...]: real loadouts of every gun as the 3D models put them: silhouette and grey picture in HUD pixels"""
import sys,os,pickle
FAM,OUT=sys.argv[1:3]; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE+'/../source/'+FAM+'/w')
from art import *
ART=HERE.replace('\\','/')+'/../'+{'long':'all_b','short':'all'}[FAM]+'/'
MINE={'autorifle_carbine_default':['0x950A6270','0x0D9EE64F','0x0ACBC3F4','0x390B62C5','0xC46E2FAE'],'pistol_military_default':['0x5987EB56','0xEEC89F67','0x03B35814']}
def gun(G):
    A=Art(G['spec']); gj=json.load(open(ART+'guns/'+G['folder']+'/gun.json')); E={e['mod']:e for e in gj['mods']}; seen=set(); out=[]
    L=[(k['name'] or k['id'],k['mods']) for k in gj['kits']]+[('loadout %d'%i,l) for i,l in enumerate(loadouts(A.w,G['spec'])[:14])]+[('YOURS',v) for k,v in MINE.items() if k in G['spec']]
    for t,ms in L:
        ms=[m for m in ms if m in A.mm]; k=tuple(sorted(m for m in ms if m in E and m not in A.r['mods']))
        if not k or k in seen: continue
        seen.add(k)
        if len(out)>=8 and t!='YOURS': continue
        try:
            slots={A.mm[m]['slot'] for m in ms}; al=[m for m in A.r['mods'] if A.mm[m]['slot'] not in slots]+ms; gone={x for m in ms if m in E for x in (E[m].get('models_replaced') or [])}
            al=[m for m in al if m in ms or not any(p in gone for p in A.mm[m]['parts'])]; ex=[x for x in A.r['extra'] if x not in gone and not any(keyof(x)[0]==keyof(p)[0] for m in ms for p in A.mm[m]['parts'] if p in NODES and m not in A.r['mods'])]
            g=A.mk(al,ex); z,ids,(nb,cb)=A.comp(g,g.order[1:],True,(0,0,CW,CH)); n=nb/np.maximum(np.linalg.norm(nb,axis=2,keepdims=True),1e-9); c=np.where(ids>=0,(.45+.35*n[...,1]),0).astype(np.float32)
            f=lambda a:a.reshape(CH,SS,CW,SS).mean((1,3)); q=(slice(PAD[1]-60,PAD[1]+128+90),slice(PAD[0]-60,PAD[0]+512+200)); out.append((t,ms,f((ids>=0).astype(np.float32))[q][:,::-1],f(c)[q][:,::-1],[x for x in g.failed if x[0] in NODES]))
        except Exception as e: print('ERR',G['spec'],t,repr(e))
    pickle.dump(out,open(f"{OUT}/{G['spec']}.pkl",'wb')); return f"{G['name']} {len(out)}"
def low():
    import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1),0x4000)
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); G=[g for g in json.load(open(ART+'catalog.json'))['guns'] if len(sys.argv)<4 or any(a in g['spec'] for a in sys.argv[3:])]
    with ProcessPoolExecutor(min(int(os.environ.get('NP','4')),len(G)),initializer=low) as ex:
        for f in [ex.submit(gun,g) for g in G]:
            try: print(f.result(),flush=True)
            except Exception as e: print('ERROR',repr(e),flush=True)
