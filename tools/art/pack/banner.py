"""banner.py OUTDIR TESTEXE FILE.png: the picture for the README and mod pages: guns with their parts and two unique ones, drawn by the mod's own code, around the title in the lettering of video/title.py"""
import sys,os; HERE=os.path.dirname(os.path.abspath(__file__)); OUT,EXE,TO=sys.argv[1:4]; sys.argv=['banner','Expanded Weapon Icons']
sys.path[:0]=[HERE,HERE+'/../video']
import json,numpy as np
from PIL import Image,ImageDraw,ImageFilter
import title
from pack import num
from whole import draw_all
from preview import backdrop
ART=HERE+'/..'; W,H=1920,1080
# gun, loadout (its parts without the paint, so it stays a normal gun), or the name of a unique gun; then the middle and the largest width and height
G=[('autorifle_assault_default','Nightmare KZ-59',270,155,430,225),('sniper_service_default','Internal Affairs FF-SR',775,125,480,200),('smg_heavy_default','Chronic Vatra',1235,150,310,215),('shotgun_pumpaction_default','Watcher Pro Moreland 850',1660,150,440,200),
   ('UNIQUE','Neon Sunset Type 9',250,420,340,240),('revolver_heavy_default','Kingfishers Akulus',1690,400,240,210),
   ('smg_compact_short','Scrapper VF5C',250,690,330,225),('UNIQUE','Star Spangled 556',1680,675,420,215),
   ('autorifle_special_default','La Polilla Negra VF-G1',265,930,420,215),('sniper_hunter_adv','Gun Nut SMS-01',765,955,480,200),('pistol_service_default',"Raul's 1922",1215,940,240,190),('heavy_gpmg_default','Mercenary LMG 6',1660,940,450,215)]
NOT_YET={'0x04069870','0x8AA88651','0xDEEA4961','0x95E830F0'}   # parts of these loadouts that the published 0.5.0 does not draw; empty this once a release does
def raster(L,k,ss=4):
    """layers of closed paths, each layer one colour; later layers on top"""
    P=np.concatenate([np.asarray(r) for _,R in L for r in R]); a=P.min(0); w,h=(np.ceil((P.max(0)-a)*k).astype(int)+4); im=Image.new('RGBA',(w*ss,h*ss))
    for c,R in L:
        m=np.zeros((h*ss,w*ss),bool)   # holes are paths inside paths: even-odd
        for r in R:
            t=Image.new('1',(w*ss,h*ss)); ImageDraw.Draw(t).polygon([(float(x),float(y)) for x,y in ((np.asarray(r)-a)*k+2)*ss],fill=1); m^=np.asarray(t)
        l=Image.new('RGBA',im.size); l.paste((c>>16&255,c>>8&255,c&255,c>>24),(0,0),Image.fromarray(m)); im.alpha_composite(l)
    p=np.asarray(im,np.float32)/255; p=p.copy(); p[...,:3]*=p[...,3:]; p=p.reshape(h,ss,w,ss,4).mean((1,3)); return p
def put(im,p,cx,cy):
    h,w=p.shape[:2]; x,y=round(cx-w/2),round(cy-h/2); assert x>=0 and y>=0 and x+w<=W and y+h<=H,(cx,cy,w,h); q=im[y:y+h,x:x+w]; q[:]=q*(1-p[...,3:])+p[...,:3]
def name(line,xh):
    title.T=line; i=title.logo(xh); q=Image.new('L',(i.width+40,i.height+40)); q.paste(i.getchannel('A').point(lambda v:255 if v else 0),(20,20)); deep=np.asarray(q.filter(ImageFilter.MinFilter(21)))[20:-20,20:-20]>0
    a=np.array(i); c=a[...,:3].astype(int); a[deep&(c[...,0]-c[...,1]>40)]=(30,0,42,255); return Image.fromarray(a)   # no specks of the pink edge between the letters
if __name__=='__main__':
    J={g['spec'][11:]:g for g in json.load(open(OUT+'/art.json'))}; U={u['name']:u for u in json.load(open(OUT+'/unique.json'))}; C=[]
    for s,n,*_ in G:
        if s=='UNIQUE': u=U[n]; C.append((J[u['spec'][11:]]['icon'],list(u['key'])+list(u['kit']))); continue
        g=J[s]; gj=json.load(open(g['folder']+'gun.json')); E={e['mod'] for e in gj['mods']}; kit=next(k for k in gj['kits'] if n in k.values()); C.append((g['icon'],['0x'+m[2:] for m in kit['mods'] if m in E and m not in NOT_YET]))
    D=draw_all(EXE,OUT,C); im=backdrop(W,H).astype(np.float32); y,x=np.mgrid[0:H,0:W].astype(np.float32)
    im+=(np.exp(-(((x-W/2)/520)**2+((y-540)/230)**2))[...,None]*np.array([70,8,58],np.float32))/255   # a pink glow behind the title
    for (s,n,cx,cy,mw,mh),(full,L) in zip(G,D):
        assert full,(n,'only has parts on top, needs the game\'s icon'); P=np.concatenate([np.asarray(r) for _,R in L for r in R]); w,h=np.ptp(P,0); k=min(mw/w,mh/h); print('%-26s %.2f px per icon pixel'%(n,k*8)); put(im,raster(L,k),cx,cy)
    for line,xh,cy in(('Expanded',150,443),('Weapon Icons',105,664)):
        t=np.asarray(name(line,xh),np.float32)/255; t=t.copy(); t[...,:3]*=t[...,3:]; print(line,t.shape); put(im,t,W/2,cy)
    Image.fromarray((im.clip(0,1)*255+.5).astype(np.uint8)).save(TO,optimize=True)
