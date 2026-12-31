"""look.py OUTDIR TEXDIR PNG WIDTH spec-or-name:part-ending ...: approved picture above, as packed below"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import check; from check import *
if __name__=='__main__':
    out,tex,png,W=sys.argv[1:5]; W=int(W); J=json.load(open(out+'/art.json')); want=[a.split(':') for a in sys.argv[5:]]; X=Y=H=0; im=Image.new('RGB',(W,6000)); D=ImageDraw.Draw(im); low()
    for g in J:
        gj=json.load(open(g['folder']+'gun.json')); files={e['mod']:e.get('file','') for e in gj['mods']}
        ps=[p for p in g['parts'] if any(gj['name']==n and files[p['mod']].endswith(s) for n,s in want)]
        if not ps: continue
        for p in ps:
            r=pic({**g,'parts':[p]},tex); i,(x,y,w,h)=r; b=(max(PX+x-10,0),max(PY+y-10,0),min(PX+x+w+10,SZ[0]),min(PY+y+h+10,SZ[1])); a=np.concatenate([i[b[1]:b[3],b[0]:b[2]],i[b[1]:b[3],SZ[0]+b[0]:SZ[0]+b[2]]],0); q=Image.fromarray(a).resize((a.shape[1]*2,a.shape[0]*2),0)
            if X+q.width>W: X=0; Y+=H; H=0
            D.text((X+1,Y),gj['name']+' '+files[p['mod']][11:],fill=(255,)*3); im.paste(q,(X,Y+12)); X+=q.width+6; H=max(H,q.height+16)
    im.crop((0,0,W,Y+H)).save(png); print(W,Y+H)
