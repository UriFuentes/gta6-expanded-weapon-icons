"""preview.py OUTDIR TEXDIR TESTEXE FILE.png: the picture for the README, drawn by the mod's own code"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from whole import *
SHOW=[('autorifle_carbine_default',['0D9EE64F','0ACBC3F4','390B62C5','C46E2FAE','950A6270']),('sniper_service_default','kit'),('smg_tactical_default','kit'),('autorifle_assault_default','kit'),('revolver_heavy_default','kit'),('shotgun_pumpaction_default','kit')]
if __name__=='__main__':
    out,tex,exe,to=sys.argv[1:5]; J={g['spec'][11:]:g for g in json.load(open(out+'/art.json'))}; C=[]
    for s,ms in SHOW:
        g=J[s]; gj=json.load(open(g['folder']+'gun.json')); E={e['mod']:e for e in gj['mods']}
        if ms=='kit': ms=max((k['mods'] for k in gj['kits']),key=lambda k:sum(3*bool(E[m]['replaces'])+1 for m in k if m in E and E[m].get('done') and not E[m].get('drawn_in_icon'))); ms=[m[2:] for m in ms]
        C.append((g,['0x'+m for m in ms]))
    D=draw_all(exe,out,[(g['icon'],m) for g,m in C]); P=[]
    for (g,_),(whole,lay) in zip(C,D):
        m=mine(lay,None if whole else f"{tex}/{g['icon']}_m0.png"); P.append(m[10:238,130:-40])
    im=np.concatenate([np.concatenate(P[i:i+2],1) for i in range(0,len(P),2)],0); Image.fromarray((im.clip(0,1)*255+.5).astype(np.uint8)).save(to); print(im.shape)
