"""combos.py OUTDIR TEXDIR TESTEXE: every gun with one part in each slot, as the mod's own code draws it; combos.png"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from check import *
import subprocess,random
def draw(a):
    icon,name,layers,tex=a; m=np.empty((SZ[1],SZ[0],3),np.float32); m[:]=BG; put(m,load(f"{tex}/{icon}_m0.png"),PX,PY)
    if layers: i,x,y=paint(layers); put(m,i,PX+x,PY+y)
    return name,(m.clip(0,1)*255+.5).astype(np.uint8)[10:,120:]
if __name__=='__main__':
    out,tex,exe=sys.argv[1:4]; J=json.load(open(out+'/art.json')); random.seed(4); C=[]
    for g in J:
        gj=json.load(open(g['folder']+'gun.json')); E={e['mod']:e for e in gj['mods']}; by={}
        for p in g['parts']: by.setdefault(E[p['mod']]['slot'],[]).append(p['mod'])
        pick=[]
        for sl,v in by.items():
            v=[m for m in v if not any(o in (E[m].get('not_with') or []) or m in (E[o].get('not_with') or []) for o in pick)]
            if v: pick.append(random.choice(v))
        if g['icon']=='8539528545af0273': C.append((g['icon'],'YOUR DUKE',['0x38F5754C','0x68553697','0x6AB4B4AD','0x79C256CF','0x9BA8CBFE']))
        if pick: C.append((g['icon'],gj['name']+': '+' '.join(E[m]['file'].split('_',2)[-1] for m in pick),pick))
    C.sort(key=lambda c:c[1]!='YOUR DUKE'); open(out+'/in.txt','w').write(''.join(i+' '+' '.join(x[2:] for x in p)+'\n' for i,_,p in C))
    subprocess.run([exe,'--gtest_also_run_disabled_tests','--gtest_filter=GunArt.DISABLED_Dump'],env={**os.environ,'WP_DUMP_IN':out+'/in.txt','WP_DUMP_OUT':out+'/out.txt'},check=True,stdout=subprocess.DEVNULL)
    D=[]
    for l in open(out+'/out.txt'):
        k,*v=l.split()
        if k=='G': D.append([]); continue
        c=int(v[0]); r=[(float(x)*Q,float(y)*Q) for x,y in zip(v[1::2],v[2::2])]
        if k=='L': D[-1].append((c,[]))
        D[-1][-1][1].append(r)
    assert len(D)==len(C)
    with ProcessPoolExecutor(6,initializer=low) as ex: R=list(ex.map(draw,[(c[0],c[1],d,tex) for c,d in zip(C,D)]))
    w,h=R[0][1].shape[1],R[0][1].shape[0]+14
    for n in range(0,len(R),18):
        im=Image.new('RGB',(3*w,6*h)); q=ImageDraw.Draw(im)
        for k,(t,i) in enumerate(R[n:n+18]): im.paste(Image.fromarray(i),(k%3*w,k//3*h+14)); q.text((k%3*w+3,k//3*h+1),t[:110],fill=(255,)*3)
        im.save(f'{out}/combos{n//18}.png')
    print(len(R),w,h)
