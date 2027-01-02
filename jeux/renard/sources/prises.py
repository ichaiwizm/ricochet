"""Les objets que l’on porte dans le village à l’encre, tirés du montage du lieu.
python3 prises.py <montage de départ> <copie à compléter>"""
import json, os, sys, numpy as np
from math import cos, sin, pi
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
DEPART,ARRIVEE=sys.argv[1:3]; S=DEPART.rstrip('/')+'/'; D=ARRIVEE.rstrip('/')+'/'; P=D+'prises/'; os.makedirs(P,exist_ok=True)
lire=lambda n:dict(np.load(S+n+'.npz')); actif={}
def poser(cle,nom,d,poses): np.savez(P+cle,**d); actif[cle]=dict(nom=nom,poses=poses,lumieres=[],obstacles=[],gouttes=[],vapeurs=[])
def garder(d,tri):
    i=d['indices'][tri]; u,j=np.unique(i,return_inverse=True)
    return {**{k:d[k][u] for k in('position','normale','couleur','encre')},'indices':j.reshape(-1,3).astype('u4'),'traits':np.zeros((0,8),'f4')}
# Le bol de nouilles posé devant le tabouret vide du comptoir.
s=lire('ramen/service'); p=s['position']; u,inv=np.unique(p.round(5),axis=0,return_inverse=True); inv=inv.ravel(); j=inv[s['indices']]
n,l=connected_components(coo_matrix((np.ones(2*len(j)),(np.r_[j[:,0],j[:,1]],np.r_[j[:,1],j[:,2]])),(len(u),)*2),directed=False)
lp=l[inv]; bas=np.full(n,9.);haut=np.full(n,-9.);np.minimum.at(bas,lp,p[:,2])
mi=np.stack([np.array([np.inf]*n)]*3,1);ma=-mi.copy();np.minimum.at(mi,lp,p);np.maximum.at(ma,lp,p);c=(mi+ma)/2
bol=(np.hypot(c[:,0]-.588,c[:,1]+.336)<.16)&(np.hypot(*(ma-mi)[:,:2].T)<.42)&(mi[:,2]>.985)&~((ma[:,2]<1.0)&((ma-mi)[:,1]>.2)&((ma-mi)[:,0]<.1))
dans=bol[lp[s['indices'][:,0]]]
reste=garder(s,~dans); reste['traits']=s['traits']; np.savez(D+'ramen/service',**reste)
b=garder(s,dans); b['position']=np.float32(b['position']-[.588,-.336,.987]); w=1.0
poser('bol','Bol de nouilles fumantes',b,[[-.588,-16+.336,1.2+.987,180,w]])
a=json.load(open(S+'ramen/actif.json')); k='service' if 'service' in a else 'service.npz'; a[k]['vapeurs']=[v for v in a[k]['vapeurs'] if not(abs(v[0]-.569)<.01 and v[1]<-.3)]
json.dump(a,open(D+'ramen/actif.json','w'),ensure_ascii=False)
# Le seau du bain, rempli de yuzus.
def joindre(l):
    o=0;r={k:[] for k in l[0]}
    for d in l:
        for k in r: r[k].append(d[k]+o if k=='indices' else d[k])
        o+=len(d['position'])
    return {k:np.concatenate(v).astype(l[0][k].dtype) for k,v in r.items()}
l=[lire('bains/seau-1')]
for i,(x,y,z,t,y0) in enumerate([(.075,.02,.285,20,1),(-.05,.075,.28,140,3),(-.045,-.07,.283,250,2),(.02,.0,.345,80,2)]):
    d=lire('bains/yuzu-%d'%y0); q=np.array([[cos(t*pi/180),-sin(t*pi/180),0],[sin(t*pi/180),cos(t*pi/180),0],[0,0,1]])
    d['position']=np.float32(d['position']@q.T+[x,y,z]); d['normale']=np.float32(d['normale']@q.T); e=d['encre'].copy(); e[:,3]=(e[:,3].astype(int)+60*i+7)%256; d['encre']=e; d['traits']=np.zeros((0,8),'f4'); l.append(d)
a=json.load(open(S+'bains/actif.json')); cle='seau-1' if 'seau-1' in a else 'seau-1.npz'
poser('seau','Seau de yuzus',joindre(l),a.pop(cle)['poses']); json.dump(a,open(D+'bains/actif.json','w'),ensure_ascii=False)
# Un chapeau de paille cousu en spirale, comme ceux que l'on pose sur les statues par mauvais temps.
pos,nor,cou,enc=[],[],[],[]; piece=[1]
def quad(f,t,pluie,mat=4,force=100):
    f=np.array(f,float)
    for a_,b_,c_ in((0,1,2),(0,2,3)):
        q=f[[a_,b_,c_]]; m=np.cross(q[1]-q[0],q[2]-q[0]); L=np.linalg.norm(m)
        if L<1e-10: continue
        pos.extend(q);nor.extend([m/L]*3);cou.extend([[*t,pluie]]*3);enc.extend([[mat,0,force,piece[0]%256]]*3)
rng=np.random.default_rng(8); PAILLE=[(226,188,118),(216,174,103),(234,200,134),(206,160,92)]; R=.165; H=.118; N=48
def prof(u): return H*(1-u)**.86
def anneau(u0,z0,u1,z1,ton,pluie,inv=False,mat=4,force=100,var=True):
    for i in range(N):
        A,B=2*pi*i/N,2*pi*(i+1)/N; f=[(u0*cos(A),u0*sin(A),z0),(u0*cos(B),u0*sin(B),z0),(u1*cos(B),u1*sin(B),z1),(u1*cos(A),u1*sin(A),z1)]
        v=rng.integers(-9,10) if var else 0; t=tuple(int(np.clip(x+v,0,255)) for x in ton)
        quad(f[::-1] if inv else f,t,pluie,mat,force)
T=11
for k in range(T):   # chaque tour de paille recouvre le suivant d'un petit ressaut
    u0,u1=1-k/T,1-(k+1)/T; piece[0]+=1; z0,z1=prof(u0)+.006,prof(u1)+.002
    anneau(R*u0,z0-.007,R*u0,z0,(168,120,70),115); anneau(R*u0,z0,R*max(u1,.0001),z1,PAILLE[k%4],115)
piece[0]+=1; anneau(R,0-.001,.0001,H-.012,(150,106,66),8,True)
piece[0]+=1; anneau(R*1.012,-.006,R*1.012,.008,(122,74,58),115,var=False); anneau(R*1.012,.008,R*.975,.011,(142,90,66),115,var=False); anneau(R*.96,-.006,R*1.012,-.006,(122,74,58),20,var=False)
piece[0]+=1
for (r0,z0),(r1,z1) in zip([(.024,H-.012),(.027,H+.004),(.017,H+.018)],[(.027,H+.004),(.017,H+.018),(.0001,H+.024)]): anneau(r0,z0,r1,z1,(205,58,40),115,var=False)
d=dict(position=np.float32(pos),normale=np.float32(nor),couleur=np.uint8(cou),encre=np.uint8(enc),indices=np.arange(len(pos),dtype='u4').reshape(-1,3),traits=np.zeros((0,8),'f4'))
poser('chapeau','Chapeau de paille au pompon rouge',d,[[-16.4,4.85,4.439,20,1]])
# Le banc près de l'escalier devient un objet à part : on ne s'assied que sur une forme posée une seule fois.
a=json.load(open(S+'objets/actif.json')); cle='banc-3' if 'banc-3' in a else 'banc-3.npz'; f=a[cle]
np.savez(P+'banc-cedre',**lire('objets/banc-3')); actif['banc-cedre']={**f,'poses':f['poses'][:1]}; f['poses']=f['poses'][1:]
json.dump(a,open(D+'objets/actif.json','w'),ensure_ascii=False)
json.dump(actif,open(P+'actif.json','w'),ensure_ascii=False,indent=1)
for k in actif:
    q=np.load(P+k+'.npz')['position'];print(k,len(q),q.min(0).round(3),q.max(0).round(3),'demi %.3f'%np.linalg.norm(np.ptp(q,0)/2))
