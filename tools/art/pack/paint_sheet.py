"""paint_sheet.py PIECESDIR OUT.png [spec...]: the plain gun from paintable.py's pieces, as it is and in some paints"""
import sys,os,json; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shapes import *
from PIL import ImageFont
def tint(rgb,shade):
    """as in gun_art.cpp: at shade 64 exactly the colour of the game, darker and lighter around it"""
    f=min(max(.3+.7*shade/64,.35),1.9); return 0xFF000000|sum(int((v*f if f<=1 else v+(255-v)*(f-1)*.45)+.5)<<s for s in(16,8,0) for v in(rgb>>s&255,))
def plain(j): return [p for p in j['pieces'] if p['bit']>=0]
def layers(ps,zone):
    o=[]
    for rim in(1,0):
        for p in ps:
            for k,(c,r,a,s) in enumerate(p['layers']):
                if (k<p['under'])==bool(rim): o.append((tint(zone[a-1],s) if a and a-1 in zone else c,r))
    return o
def draw(ps,zone,Z=2,bg=(74,92,104)):
    a,x,y=paint(layers(ps,zone),Z); o=np.empty((*a.shape[:2],3),np.float32); o[:]=np.array(bg)/255; o=a[...,:3]+o*(1-a[...,3:]); return Image.fromarray((o.clip(0,1)*255+.5).astype(np.uint8))
LOUD={0:0xE02020,1:0x20C040,2:0xFFE000,3:0xFF40FF,4:0x2080FF,5:0x00E0E0,6:0xFF9000}
SHOP=json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','source','paint','shop_paints.json')))
def shop(**k):
    """{area: colour} of paints the game's shop sells, by name: shop(a0='Gold Plating', a6='Dark')"""
    o={}
    for a,n in k.items():
        for z in a[1:]: o[int(z)]=next(q[2] for v in SHOP.values() if v['name']==n for q in v['paint'] if q[0]==int(z))
    return o
# 'areas' is only to check the split, all others are paints of the shop
SETS=[('as today',{}),('areas',LOUD),('Gold Plating, Panther, Extra Dark wood',shop(a0123='Gold Plating',a45='Panther',a6='Extra Dark')),('Raspberry, Chrome Plating, Light wood',shop(a0145='Raspberry',a23='Chrome Plating',a6='Light')),('Dirt furniture and minor parts, Red wood',shop(a245='Dirt',a6='Red')),('Cobalt, Panther',shop(a01='Cobalt',a2345='Panther'))]
def row(f):
    j=json.load(open(f)); ps=plain(j); return [(j['info']['name']+': '+t,draw(ps,z)) for t,z in SETS]
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    src,out=sys.argv[1:3]; F=[src+'/'+f for f in sorted(os.listdir(src)) if len(sys.argv)<4 or any(a in f for a in sys.argv[3:])]; ft=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',20)
    with ProcessPoolExecutor(min(int(os.environ.get('NP','6')),len(F)),initializer=low) as ex: R=list(ex.map(row,F))
    w=max(i.width for r in R for _,i in r)+16; hs=[r[0][1].height+34 for r in R for _ in(0,1)]; im=Image.new('RGB',(w*3,sum(hs)),(74,92,104)); d=ImageDraw.Draw(im); y=0
    for n,r in enumerate(R):
        for k,(t,i) in enumerate(r): X=k%3*w+8; Y=y+(k//3)*hs[2*n]; d.text((X,Y),t,font=ft,fill='white'); im.paste(i,(X,Y+28))
        y+=2*hs[2*n]
    im.save(out); print(im.size)
