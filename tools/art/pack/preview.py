"""preview.py OUTDIR TEXDIR TESTEXE FILE.png: the picture for the README, drawn by the mod's own code"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import whole
from whole import *
SHOW=[('autorifle_carbine_default',['0D9EE64F','0ACBC3F4','390B62C5','C46E2FAE','950A6270']),('sniper_service_default','kit'),('smg_tactical_default','kit'),('autorifle_assault_default','kit'),('revolver_heavy_default','kit'),('shotgun_pumpaction_default','kit')]
CW,CH=652,228
def cut(layers,icon):
    """the gun alone, cut to its edges: colour times cover, and cover"""
    r=[]
    for v in(0.,1.): whole.BG=np.full(3,v,np.float32); r.append(mine(layers,icon))
    a=(1-(r[1]-r[0]).mean(2,keepdims=True)).clip(0,1); ys,xs=np.where(a[...,0]>.1); s=np.s_[ys.min():ys.max()+1,xs.min():xs.max()+1]; return r[0][s],a[s]
def backdrop(w,h):
    """the background of the showcase video, with its glow in the middle"""
    y,x=np.mgrid[0:h,0:w].astype(np.float32); v=(y/h)[...,None]; a=np.array([20,16,34],np.float32)*(1-v)+np.array([52,24,56],np.float32)*v
    a+=np.exp(-(((x/w-.5)/(820/1920))**2+((y/h-.5)/(330/1080))**2))[...,None]*np.array([58,44,74],np.float32); return (a+np.random.RandomState(0).uniform(-.5,.5,(h,w,1)))/255
if __name__=='__main__':
    out,tex,exe,to=sys.argv[1:5]; J={g['spec'][11:]:g for g in json.load(open(out+'/art.json'))}; C=[]
    for s,ms in SHOW:
        g=J[s]; gj=json.load(open(g['folder']+'gun.json')); E={e['mod']:e for e in gj['mods']}
        if ms=='kit': ms=max((k['mods'] for k in gj['kits']),key=lambda k:sum(3*bool(E[m]['replaces'])+1 for m in k if m in E and E[m].get('done') and not E[m].get('drawn_in_icon'))); ms=[m[2:] for m in ms if m in E]   # without its paint, so it stays a normal gun
        C.append((g,['0x'+m for m in ms]))
    D=draw_all(exe,out,[(g['icon'],m) for g,m in C]); P=[]
    for (g,_),(full,lay) in zip(C,D): P.append(cut(lay,None if full else f"{tex}/{g['icon']}_m0.png"))
    im=backdrop(2*CW,len(P)//2*CH)
    for i,(c,a) in enumerate(P):   # every gun in the middle of its own cell
        h,w=a.shape[:2]; x=i%2*CW+(CW-w)//2; y=i//2*CH+(CH-h)//2; q=im[y:y+h,x:x+w]; q[:]=q*(1-a)+c
    Image.fromarray((im.clip(0,1)*255+.5).astype(np.uint8)).save(to); print(im.shape)
