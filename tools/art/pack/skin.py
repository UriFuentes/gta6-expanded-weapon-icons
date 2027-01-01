"""skin.py SPRDIR OUT.png kitid...: a unique weapon's paint, taken from the game's own card of it, on the gun's pieces"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from stack import *
from small import *
from PIL import ImageDraw
HERE=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/../'; CARDS=HERE+'source/cards/'
def kits():
    K={}
    for c in('all','all_b'):
        for g in json.load(open(HERE+c+'/catalog.json'))['guns']:
            for k in json.load(open(f"{HERE}{c}/guns/{g['folder']}/gun.json"))['kits']: K[k['id']]=(g['spec'],k['name'],k['mods'])
    return K
def flat(G,mods):
    """the gun with these parts at 4x: colours, covered pixels, lines between pieces"""
    L=G.shown(mods); H,W=CH*SS,CW*SS; C=np.zeros((H,W,3),np.float32); un=np.zeros((H,W),bool); seam=un.copy(); F=[]
    for k,P,(dx,dy) in L:
        b=P['box']; x0,y0=b[0]+dx,b[1]+dy; h,w=P['fill'].shape; u0,v0,u1,v1=max(x0,0),max(y0,0),min(x0+w,W),min(y0+h,H); F.append(((slice(v0,v1),slice(u0,u1)),(slice(v0-y0,v1-y0),slice(u0-x0,u1-x0)))); un[F[-1][0]]|=P['fill'][F[-1][1]]
    inn=~dil(~un,1.2*SS)
    for (k,P,_),(q,p) in zip(L,F):
        f=P['fill']; ring=dil(f,1.3*SS)&~f; ring=ring[p]&inn[q]; C[q][ring]=C[q][ring]*.15+np.array([.17,.165,.19])*.85; seam[q]|=ring; f=f[p]; C[q][f]=P['col'][p][f]; seam[q]&=~f
    return C,un,seam
def align(card,C,un):
    """card pixel = A*(R pixel)+t, found by laying the drawing's edges over the card's"""
    ce=sum(grad(card[...,i],1.) for i in range(3)); ce=ce/(ce+np.median(ce)*3+.02)
    ys,xs=np.where(un); cx,cy=xs.mean()/SS,ys.mean()/SS
    sil=grad(un[::1].astype(np.float32),SS*.8); inner=grad(C.mean(2),SS*.8)*un; T=sil/sil.max()+.35*inner/inner.max(); T=T.reshape(CH,SS,CW,SS).mean((1,3)); best=(-1,)
    for s in np.exp(np.linspace(np.log(.3),np.log(1.5),60)):
        w=(xs.max()-xs.min())/SS*s; h=(ys.max()-ys.min())/SS*s
        if w>500 or h>250 or w<150 and h<110: continue
        t=zoom(T,s); yy,xx=np.where(t>.02); t=t[yy.min():yy.max()+1,xx.min():xx.max()+1]
        H,W=256+t.shape[0],512+t.shape[1]; c=np.fft.irfft2(np.fft.rfft2(ce-ce.mean(),(H,W))*np.conj(np.fft.rfft2(t,(H,W))),(H,W)); c=c[:max(256-t.shape[0]+1,1),:max(512-t.shape[1]+1,1)]
        v=c.max()/np.sqrt((t**2).sum())
        if v>best[0]: j=np.unravel_index(c.argmax(),c.shape); best=(v,s,j[1]-xx.min(),j[0]-yy.min())
    _,s,tx,ty=best; yy,xx=np.where(T>.03); w=T[yy,xx]; X=np.stack([xx-cx,yy-cy]); cb=gauss(ce,.7)
    def f(p):
        q=(np.array([[p[0],p[1]],[p[2],p[3]]])*s)@X; u=sample(cb,q[1]+ty+cy*s+p[5]*10,q[0]+tx+cx*s+p[4]*10); return -(u*w).sum()/w.sum()+2*(p[1]**2+p[2]**2+(p[0]-p[3])**2)
    x0=np.array([1,0,0,1,0,0.]); p,v=search(f,x0,[.02,.01,.01,.02,.3,.3],[(.9,1.1),(-.05,.05),(-.05,.05),(.9,1.1),(-1.5,1.5),(-1.5,1.5)]); M=np.array([[p[0],p[1]],[p[2],p[3]]])*s; t=np.array([tx+cx*s+p[4]*10,ty+cy*s+p[5]*10])-M@np.array([cx,cy]); return M,t,-v,-f(x0),p
def take(card,M,t):
    """card colours at every 4x pixel"""
    yy,xx=np.mgrid[:CH*SS,:CW*SS]; X=(xx+.5)/SS-.5; Y=(yy+.5)/SS-.5; u=M[0,0]*X+M[0,1]*Y+t[0]; v=M[1,0]*X+M[1,1]*Y+t[1]; return sample(card,v,u,True)
def load_card(i): return np.asarray(Image.open(CARDS+i+'.webp').convert('RGB'),np.float32)/255
import heapq,glob
def make_wall():
    """the wall without guns: at every place the cards that show it, elsewhere a smooth guess"""
    A=np.stack([np.asarray(Image.open(f).convert('RGB'),np.float32) for f in sorted(glob.glob(CARDS+'*.webp'))])/255
    yy,xx=np.mgrid[:256,:512]; u=(xx/256-1).ravel(); v=(yy/128-1).ravel(); B=np.stack([u**i*v**j for i in range(4) for j in range(4-i)],1)
    l=np.quantile(A.mean(3),.75,axis=0); ref=np.median(A[:,:30],(0,1,2)); ok=np.ones(256*512,bool); px=np.median(A,0)
    far=np.zeros((256,512),bool); far[:45]=far[215:]=True; far[:,:12]=far[:,-12:]=True; fit=np.stack([B@np.linalg.lstsq(B[far.ravel()],np.quantile(A[...,i],.6,axis=0).ravel()[far.ravel()],rcond=None)[0] for i in range(3)],-1).reshape(256,512,3)
    r=A/fit; m=r.mean(3); good=(np.abs(m-1)<.13)&(np.abs(r-m[...,None]).max(3)<.045); n=good.sum(0); mean=(A*good[...,None]).sum(0)/np.maximum(n,1)[...,None]; w=np.clip((n-4)/10,0,1)[...,None]; return mean*w+fit*(1-w)
def flood(E,seed):
    """watershed: every pixel gets the label that reaches it over the lowest edges"""
    H,W=E.shape; L=seed.ravel().copy(); e=(E*1000).astype(int).ravel().tolist(); q=[]; lab=L.tolist(); n=0
    S=seed!=0; rim=S&~(np.roll(S,1,0)&np.roll(S,-1,0)&np.roll(S,1,1)&np.roll(S,-1,1))
    for i in np.flatnonzero(rim): q.append((0,n,int(i))); n+=1
    heapq.heapify(q)
    while q:
        c,_,i=heapq.heappop(q); x=i%W
        for j in((i-1) if x else -1,(i+1) if x<W-1 else -1,i-W,i+W):
            if 0<=j<H*W and not lab[j]: lab[j]=lab[i]; n+=1; heapq.heappush(q,(max(c,e[j]),n,j))
    return np.array(lab).reshape(H,W)
def label(m):
    """connected areas, each with its own number"""
    m=np.asarray(m,bool); H,W=m.shape; d=np.diff(np.pad(m,((0,0),(1,1))).astype(np.int8),axis=1); y,a=np.where(d==1); b=np.where(d==-1)[1]; n=len(y); up=list(range(n))   # runs along the rows
    def top(i):
        while up[i]!=i: up[i]=up[up[i]]; i=up[i]
        return i
    first=np.searchsorted(y,np.arange(H+1)).tolist(); A=a.tolist(); B=b.tolist()
    for r in range(1,H):
        i,i1,j,j1=first[r-1],first[r],first[r],first[r+1]
        while i<i1 and j<j1:
            if A[i]<B[j] and A[j]<B[i]:
                p,q=top(i),top(j)
                if p!=q: up[max(p,q)]=min(p,q)
            if B[i]<B[j]: i+=1
            else: j+=1
    L=np.zeros((H,W+1),int)
    if n: l=np.array([top(i) for i in range(n)])+1; np.add.at(L,(y,a),l); np.add.at(L,(y,b),-l)
    return L.cumsum(1)[:,:W]
def biggest(m,least=60):
    """without loose specks"""
    L=label(m); u,c=np.unique(L[L>0],return_counts=True); return np.isin(L,u[c>=least])
def strokes(L,shape):
    """hand hints: [width, x,y, x,y, ...] lines in 2x card pixels"""
    im=Image.new('L',(shape[1],shape[0])); d=ImageDraw.Draw(im)
    for s in L:
        q=list(zip(s[1::2],s[2::2])); w=s[0]
        if w==0: d.polygon(q,fill=1)
        else:
            d.line(q,fill=1,width=w)
    return np.array(im)>0
def cutout(card,wall,sil,hint={}):
    """gun pixels of a card at 2x. sil: where the drawing says the gun is (card pixels, 2x). hint: silver = trust the drawing over the colour, gun / wall = strokes"""
    r=card/np.maximum(wall,.05); k=np.median(r[:30],(0,1)); r=r/k; r2=np.stack([zoom(r[...,i],2) for i in range(3)],-1); m=r2.mean(2); g=gauss(r2,1.2); gm=g.mean(2); ch=np.abs(g-gm[...,None]).max(2)
    E=sum(grad(r2[...,i],1.1) for i in range(3)); inn=~dil(~sil,6); out=~dil(sil,3); rel=g/np.maximum(gm,.05)[...,None]
    shade=(gm>.5)&(gm<1.12)&(np.abs(rel[...,0]-.985)<.045)&(np.abs(rel[...,1]-.993)<.03)&(np.abs(rel[...,2]-1.018)<.042)   # the wall or its shadow (or bare silver)
    shade=~dil(~shade,1.5); flatp=E<.05; wallp=(np.abs(gm-1)<.07)&(ch<.03)&flatp
    fg=~shade&((ch>.15)|(gm<.38)|inn&((ch>.05)|(gm<.6)))|~dil(~sil,13)&~(shade&flatp&((gm<.86)|(not hint.get('silver')))); fg=~dil(~fg,1.5)
    cold=(rel[...,2]>1.008)&(rel[...,0]<.995)&(gm<.8); bg=((wallp&~(~dil(~sil,3)))|(shade&flatp&(out|cold|(wallp&(ch<.02))))) if not hint.get('silver') else (wallp&~(~dil(~sil,3)))|(shade&flatp&out); bg=~dil(~bg,1.5)&~fg; bg[:6]=bg[-6:]=True; s=np.zeros(fg.shape,int); s[bg]=2; s[fg]=1; hg=strokes(hint.get('gun',[]),fg.shape); hw=strokes(hint.get('wall',[]),fg.shape); s[hw]=2; s[hg]=1; m=flood(E,s)==1
    m=~dil(~m,1.5); m=dil(m,1.5)   # no hairs
    # thin parts (trigger guards, often bare metal): whole from the drawing, if the card has edges along them
    thin=sil&~dil(~dil(~sil,7),7.5); k=gauss((E>.07).astype(np.float32),2.)>.3; L=label(thin)
    for u,c in zip(*np.unique(L[L>0],return_counts=True)):
        q=L==u
        if c>=60 and k[q].mean()>.6 and (q&dil(m,3)).any(): m|=q&~hw
    # holes where the drawing has gun are paint that looks like the wall
    L=label(~m)
    for u,c in zip(*np.unique(L[L>0],return_counts=True)):
        q=L==u
        if c<40 or c<9000 and sil[q].mean()>.6 and not (q&hw).any(): m|=q
    return biggest((m|hg)&~hw,200)
def turned(c,L):
    """lettering turned round in its place, because the HUD shows the guns from the other side. L: [x0,y0, x1,y1, height], the middle line of a word in 2x card pixels"""
    c=c.copy()
    for x0,y0,x1,y1,h in L:
        l=np.hypot(x1-x0,y1-y0); u=((x1-x0)/l,(y1-y0)/l); yy,xx=np.mgrid[:c.shape[0],:c.shape[1]]; X,Y=xx-x0,yy-y0; s=X*u[0]+Y*u[1]; v=Y*u[0]-X*u[1]; q=(s>-.5)&(s<l+.5)&(np.abs(v)<=h/2)
        w=np.clip(np.minimum(np.minimum(s[q]+1,l+1-s[q]),h/2+.5-np.abs(v[q]))/2,0,1)[:,None]; a=l-s[q]; c[q]=c[q]*(1-w)+w*sample(c,y0+a*u[1]+v[q]*u[0],x0+a*u[0]-v[q]*u[1],True)
    return c
def icon(card,cut,M,t,sat=1.12,turn=()):
    """the icon at 4x in R space: colours and covered pixels"""
    ys,xs=np.where(cut); p=np.linalg.inv(M)@np.stack([np.array([xs.min(),xs.max(),xs.min(),xs.max()])/2-t[0],np.array([ys.min(),ys.min(),ys.max(),ys.max()])/2-t[1]]); x0,x1=[int(np.clip(f*SS+d,0,CW*SS)) for f,d in((p[0].min(),-24),(p[0].max(),24))]; y0,y1=[int(np.clip(f*SS+d,0,CH*SS)) for f,d in((p[1].min(),-24),(p[1].max(),24))]
    yy,xx=np.mgrid[y0:y1,x0:x1]; X=(xx+.5)/SS-.5; Y=(yy+.5)/SS-.5; u=M[0,0]*X+M[0,1]*Y+t[0]; v=M[1,0]*X+M[1,1]*Y+t[1]; m=gauss(sample(cut.astype(np.float32),v*2+.5,u*2+.5),1.5)>.5
    # colours must not take in the wall: spread the gun's own colours outwards first
    c2=turned(np.stack([zoom(card[...,i],2) for i in range(3)],-1),turn); w=(~dil(~cut,2)).astype(np.float32); a=c2*w[...,None]; n=w.copy()
    for s in(1.5,3,6):
        b=gauss(c2*w[...,None],s); nb=gauss(w,s); f=n<.5; a[f]=b[f]/np.maximum(nb[f],1e-4)[...,None]; n[f&(nb>.02)]=1
    col=sample(a,v*2+.5,u*2+.5,True); lum=col.mean(2,keepdims=True); soft=gauss(col,1.6*SS); line=np.clip((lum-gauss(lum,1.3*SS))*1.5,-.3,.2); col=soft*.35+gauss(col,.5*SS)*.65+line*.8
    l=col.mean(2,keepdims=True); col=l+(col-l)*sat; l=np.clip(l,0,1); col=col*(np.interp(l,[0,.15,.4,.75,1],[.09,.2,.42,.78,.95])/np.maximum(l,.02))
    ys=np.where(m.any(1))[0]; col=col*np.interp(np.arange(m.shape[0]),[ys[0],ys[-1]],[1.08,.9])[:,None,None]
    B=m.astype(np.float32); gy,gx=np.gradient(gauss(B,1.6*SS)); d=gy/(np.hypot(gx,gy)+1e-9); e=m&dil(~m,1.3*SS); col[e&(d>.72)]=[.955,.94,.72]; col[e&(d<-.72)]=[.90,.56,.95]
    o=np.zeros((CH*SS,CW*SS,3),np.float32); f=np.zeros(o.shape[:2],bool); o[y0:y1,x0:x1]=np.clip(col,0,1); f[y0:y1,x0:x1]=m; return o,f
def finish(col,m,bg=(96,110,120)):
    o=np.empty_like(col); o[:]=np.array(bg)/255; o[dil(m,3.3*SS)]=0; o[m]=col[m]; return o.reshape(CH,SS,CW,SS,3).mean((1,3))
