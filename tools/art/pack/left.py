"""left.py TEXDIR: add-on parts with something of the icon left standing that only a cleaned icon would hide"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from pack import *
tex=sys.argv[1]; o=[]
for d,g in guns():
    ic=np.array(Image.open(f"{tex}/{g['icon_hud']}_m0.png").convert('RGBA')).astype(np.float32)/255
    for e in g['mods']:
        if not e.get('done') or e['replaces'] or not e.get('full_hud_base'): continue
        b=np.array(Image.open(d+e['full_hud_base']).convert('RGBA')).astype(np.float32)/255; C=np.zeros((600,1200)); h=e['hud']
        for l in('outline','fill'): i=np.array(Image.open(f"{d}h_{e['file']}_{l}.png").convert('RGBA'))[...,3]/255; C[200+h['y']:200+h['y']+i.shape[0],300+h['x']:300+h['x']+i.shape[1]]=np.maximum(C[200+h['y']:200+h['y']+i.shape[0],300+h['x']:300+h['x']+i.shape[1]],i)
        C=C[200:328,300:812]; M=(ic[...,3]-b[...,3]>.5)&(C<.3); n=int(M.sum())
        if n>=4: col=int((M&(ic[...,:3].max(2)>.25)).sum()); o.append((n,col,g['name'],e['slot'],e['file'][11:],e['mod']))
for x in sorted(o,reverse=True): print(x)
print(len(o))
