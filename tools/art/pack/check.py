"""check.py OUTDIR TEXDIR: every packed part drawn straight onto the game's icon, compared with the approved picture (cleaned icon + layers) at HUD size"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
import json
from concurrent.futures import ProcessPoolExecutor
PX,PY=250,60; SZ=(PX+512+60,PY+128+100); BG=np.array([96,110,120],np.float32)/255
def over(b,a): return a[...,:3]+b*(1-a[...,3:])
def load(f): i=np.array(Image.open(f).convert('RGBA')).astype(np.float32)/255; i[...,:3]*=i[...,3:]; return i
def put(c,i,x,y):
    X,Y=max(-x,0),max(-y,0); i=i[Y:,X:]; x,y=max(x,0),max(y,0); i=i[:c.shape[0]-y,:c.shape[1]-x]; q=(slice(y,y+i.shape[0]),slice(x,x+i.shape[1])); c[q]=over(c[q],i)
def one(g,tex,p,gj,ic):
    d=g['folder']; e=gj[p['mod']]; w=np.empty((SZ[1],SZ[0],3),np.float32); w[:]=BG; L=lambda l:put(w,load(f"{d}h_{e['file']}_{l}.png"),PX+e['hud']['x'],PY+e['hud']['y'])
    L('outline'); put(w,load(d+e['full_hud_base']) if e.get('full_hud_base') else ic,PX,PY); L('seam'); L('fill')
    m=np.empty_like(w); m[:]=BG; put(m,ic,PX,PY); i_,x_,y_=paint(p['layers']); put(m,i_,PX+x_,PY+y_); return w,m,e
def both(w,m): return (np.concatenate([w,m],1).clip(0,1)*255+.5).astype(np.uint8)
def files(g,tex): return {e['mod']:e for e in json.load(open(g['folder']+'gun.json'))['mods']},load(f"{tex}/{g['icon']}_m0.png")
def pic(g,tex):
    w,m,e=one(g,tex,g['parts'][0],*files(g,tex)); h=e['hud']; return both(w,m),(h['x'],h['y'],h['w'],h['h'])
def job(a):
    g,tex=a; gj,ic=files(g,tex); o=[]
    for p in g['parts']:
        w,m,e=one(g,tex,p,gj,ic); D=np.abs(w-m).max(2); q=(D[:-1,:-1]+D[1:,:-1]+D[:-1,1:]+D[1:,1:])/4>.22; h=e['hud']   # wider than an edge
        o.append((float(q.sum()),float(D[D>.05].mean()) if (D>.05).any() else 0,g['spec'],p['mod'],e['file'],bool(e.get('full_hud_base')),both(w,m) if q.sum()>=12 else None,(h['x'],h['y'],h['w'],h['h'])))
    return o
if __name__=='__main__':
    out,tex=sys.argv[1:3]; J=json.load(open(out+'/art.json'))
    with ProcessPoolExecutor(6,initializer=low) as ex: R=[x for r in ex.map(job,[(g,tex) for g in J]) for x in r]
    R.sort(key=lambda x:-x[0]); print(len(R),'parts; pixels clearly different: median',R[len(R)//2][0],'over 12:',sum(r[0]>=12 for r in R),'over 40:',sum(r[0]>=40 for r in R))
    for r in R[:45]: print('%5.0f'%r[0],r[2].replace('weaponspec_',''),r[4][11:],'base' if r[5] else '')
    T=[r for r in R if r[6] is not None][:60]; json.dump([[r[0],r[2],r[4]] for r in R],open(out+'/check.json','w')); S=[]
    for r in T:
        x,y,w,h=r[7]; b=(max(PX+x-12,0),max(PY+y-12,0),min(PX+x+w+12,SZ[0]),min(PY+y+h+12,SZ[1])); i=r[6]; a=np.concatenate([i[b[1]:b[3],b[0]:b[2]],i[b[1]:b[3],SZ[0]+b[0]:SZ[0]+b[2]]],0); S.append((r,Image.fromarray(a).resize((a.shape[1]*2,a.shape[0]*2),0)))
    im=Image.new('RGB',(2000,9000)); D=ImageDraw.Draw(im); X=Y=H=0
    for r,i in S:
        if X+i.width>2000: X=0; Y+=H; H=0
        D.text((X+1,Y),'%d %s %s'%(r[0],r[2][11:],r[4][11:]),fill=(255,255,255)); im.paste(i,(X,Y+12)); X+=i.width+6; H=max(H,i.height+16)
    im.crop((0,0,2000,min(Y+H,9000))).save(out+'/check.png'); print(Y+H)
