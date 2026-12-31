"""stacking of the pieces of one gun: order, moves, painting at 4x (R space)"""
import sys,os,pickle,json,re
import numpy as np
from PIL import Image,ImageDraw
SS=4; PAD=(230,70,300,130); CW,CH=512+PAD[0]+PAD[2],128+PAD[1]+PAD[3]
def dil(M,r):
    R=int(np.floor(r)); o=np.zeros_like(M)
    for dy in range(-R,R+1):
        k=int(np.floor(np.sqrt(max(r*r-dy*dy,0)))); c=np.cumsum(np.pad(np.roll(M,dy,0).astype(np.int32),((0,0),(k+1,k))),1); o|=(c[:,2*k+1:]-c[:,:-2*k-1])>0
    return o
def key(P,base): return ('b',P['name']) if base else ('p',P['mod'])+((P['sub'],) if P.get('sub') else ())
class Gun:
    def __init__(s,f):
        D=pickle.load(open(f,'rb')); s.info=D['info']; s.base=D['base']; s.parts=D['parts']; s.moves=D['moves']; s.by={P['mod']:P for P in s.parts if not P.get('sub')}; s.all=[(key(P,1),P) for P in s.base]+[(key(P,0),P) for P in s.parts]; s.rank=s.order(); s.cut(); s.split()
    def cut(s):
        """slots and ports: where a barrel, bolt or trigger shows through a piece that lies over it, that piece has a hole"""
        for i,(k,A) in enumerate(s.all):
            H=np.zeros_like(A['fill']); a=A['box']
            for j,(kj,B) in enumerate(s.all):
                if kj[0]!='b' or s.rank[kj]>s.rank[k] or not re.search('barrel|bolt|trigger|carrier|hammer|gas',B['name']) or s.excl(s.all[i],s.all[j]) or kj==k: continue
                b=B['box']; x0,y0,x1,y1=max(a[0],b[0]),max(a[1],b[1]),min(a[2],b[2]),min(a[3],b[3])
                if x1<=x0 or y1<=y0: continue
                qa=(slice(y0-a[1],y1-a[1]),slice(x0-a[0],x1-a[0])); qb=(slice(y0-b[1],y1-b[1]),slice(x0-b[0],x1-b[0])); H[qa]|=A['M'][qa]&B['M'][qb]&(B['z'][qb]>A['z'][qa]+1.)
            if k[0]=='b': H&=~A['icon'] if A.get('icon') is not None else True
            H=dil(~dil(~H,1.6),1.8)&H
            if H.sum()>=40: A['fill']=A['fill']&~H
    def split(s,least=5):
        """what shows through a piece that lies higher (a bolt in its port) becomes a piece of its own"""
        pos=s.rank; new=[]
        for i,(k,A) in enumerate(s.all):
            R=np.zeros_like(A['fill']); a=A['box']
            for j,(kj,B) in enumerate(s.all):
                if s.W[i,j]<least or pos[k]>pos[kj] or (kj[0]=='p' and not kj[1] in s.std(k)): continue
                b=B['box']; x0,y0,x1,y1=max(a[0],b[0]),max(a[1],b[1]),min(a[2],b[2]),min(a[3],b[3]); qa=(slice(y0-a[1],y1-a[1]),slice(x0-a[0],x1-a[0])); qb=(slice(y0-b[1],y1-b[1]),slice(x0-b[0],x1-b[0])); R[qa]|=A['fill'][qa]&B['fill'][qb]&(A['z'][qa]>B['z'][qb]+.2)
            R=dil(~dil(~R,1.6),1.8)&R
            if R.sum()>=least*16: new.append((('o',)+k,{**A,'fill':R,'of':k}))
        if new: s.all+=new; s.rank=s.order()
    def std(s,k): return [P['mod'] for P in s.parts if k[0]=='p']
    def excl(s,a,b):
        (ka,A),(kb,B)=a,b; ka=A.get('of',ka); kb=B.get('of',kb)
        if ka==kb: return True
        if ka[0]==kb[0]=='b': return False
        if ka[0]==kb[0]=='p': return A['slot']==B['slot']
        p,q=(A,B) if ka[0]=='p' else (B,A); return q['name'] in p['gone']
    def order(s):
        n=len(s.all); W=np.zeros((n,n))
        for i in range(n):
            for j in range(i):
                if s.excl(s.all[i],s.all[j]): continue
                A,B=s.all[i][1],s.all[j][1]; a,b=A['box'],B['box']; x0,y0,x1,y1=max(a[0],b[0]),max(a[1],b[1]),min(a[2],b[2]),min(a[3],b[3])
                if x1<=x0 or y1<=y0: continue
                qa=(slice(y0-a[1],y1-a[1]),slice(x0-a[0],x1-a[0])); qb=(slice(y0-b[1],y1-b[1]),slice(x0-b[0],x1-b[0])); qa=(slice(qa[0].start,qa[0].stop,2),slice(qa[1].start,qa[1].stop,2)); qb=(slice(qb[0].start,qb[0].stop,2),slice(qb[1].start,qb[1].stop,2)); f=A['fill'][qa]&B['fill'][qb]
                if not f.any(): continue
                za=A['z'][qa][f]; zb=B['z'][qb][f]; ok=(za>-1e8)&(zb>-1e8); d=za[ok]-zb[ok]; W[i,j]=(d>.2).sum()/4; W[j,i]=(d<-.2).sum()/4   # W[i,j]: area where i lies over j
        o=sorted(range(n),key=lambda i:float((W[i]-W[:,i]).sum())); go=True; k=0   # low = below
        while go and k<60:
            go=False; k+=1
            for i in list(o):
                p=o.index(i); r=o[:p]+o[p+1:]; c=[0.]   # cost of putting i at place q: things after it that it should lie over, before it that should lie over it
                for x in r: c.append(c[-1]+W[x,i]-W[i,x])
                q=int(np.argmin(c))
                if c[q]<c[p]-1e-6: r.insert(q,i); o=r; go=True
        s.W=W; s.o=o; pos={i:k for k,i in enumerate(o)}; s.bad=sorted(((W[i,j],s.all[i][0],s.all[j][0]) for i in range(n) for j in range(n) if pos[i]<pos[j] and W[i,j]>0),key=lambda q:-q[0]); return {s.all[i][0]:k for k,i in enumerate(o)}
    def shown(s,mods):
        ps=[s.by[m] for m in mods if m in s.by]; gone={n for P in ps for n in P['gone']}; on={key(P,1) for P in s.base if P['name'] not in gone}|{key(P,0) for P in ps}; L=[(k,P) for k,P in s.all if P.get('of',k) in on]; L.sort(key=lambda q:s.rank[q[0]]); o=[]
        for k,P in L: mv=[s.moves.get(P.get('of',k),{}).get(m,(0,0)) for m in mods]; o.append((k,P,(round(sum(v[0] for v in mv)*SS),round(sum(v[1] for v in mv)*SS))))
        return o
    def paint(s,mods,bg=(96,110,120)):
        L=s.shown(mods); H,W=CH*SS,CW*SS; un=np.zeros((H,W),bool); C=np.empty((H,W,3),np.float32); C[:]=np.array(bg)/255; F=[]
        for k,P,(dx,dy) in L:
            b=P['box']; x0,y0=b[0]+dx,b[1]+dy; h,w=P['fill'].shape; u0,v0,u1,v1=max(x0,0),max(y0,0),min(x0+w,W),min(y0+h,H); F.append(((slice(v0,v1),slice(u0,u1)),(slice(v0-y0,v1-y0),slice(u0-x0,u1-x0)))); un[F[-1][0]]|=P['fill'][F[-1][1]]
        C[dil(un,3.3*SS)]=0; inn=~dil(~un,1.2*SS)
        for (k,P,_),(q,p) in zip(L,F):
            f=P['fill']; ring=dil(f,1.3*SS)&~f; ring=ring[p]&inn[q]; C[q][ring]=C[q][ring]*.15+np.array([.17,.165,.19])*.85; f=f[p]; C[q][f]=P['col'][p][f]
        return C.reshape(CH,SS,CW,SS,3).mean((1,3))
def crop(c): return Image.fromarray((np.clip(c[PAD[1]-45:PAD[1]+128+90,PAD[0]-90:PAD[0]+512+90][:,::-1],0,1)*255+.5).astype(np.uint8))
