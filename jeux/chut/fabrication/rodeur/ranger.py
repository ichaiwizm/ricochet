"""Pièces et clips vers rodeur.bin et rodeur.json, au format de Rodeur.h. python3 ranger.py"""
import numpy as np, json, pickle, struct
from pathlib import Path
from numpy.linalg import norm
import corps as c, patron, tissu
from corps import V,P,indice
from forme import f_tete,f_bras,f_jambe,normales
ICI=Path(__file__).resolve().parent
PRET=ICI/'travail/pret'          # controler.py relit ce fichier avant de le livrer
CHAIR,VISAGE,TISSU,CHEVEUX,ONGLE,DEDANS=range(6)
def segs(l): return [(indice[n],np.asarray(a,float),np.asarray(b,float)) for n,a,b in l]
def dseg(p,a,b): ab=b-a; h=np.clip(((p-a)@ab)/(ab@ab),0,1); return norm(p-a-h[:,None]*ab,axis=1)
def poids_seg(p,l,sig):
    W=np.zeros((len(p),len(c.NOMS))); D=np.array([dseg(p,a,b)-(r if (r:=0) else 0) for _,a,b in l]).T; D-=D.min(1,keepdims=True); E=np.exp(-D/(sig[:,None] if np.ndim(sig) else sig))
    for j,(i,_,_) in enumerate(l): W[:,i]=np.maximum(W[:,i],E[:,j])
    return W/W.sum(1,keepdims=True)
def seg_bras(k,doigts=True):
    po=c.MAIN[k][0]; l=[('bras.'+k,P('bras.'+k),P('coude.'+k)),('coude.'+k,P('coude.'+k),P('torsion.'+k)),('torsion.'+k,P('torsion.'+k),po)]
    if doigts:
        for d in c.DOIGTS:
            if d!='pouce': l.append(('main.'+k,po,P(f'{d}1.{k}')))
            for m in (1,2,3): l.append((f'{d}{m}.{k}',P(f'{d}{m}.{k}'),P(f'{d}{m+1}.{k}') if m<3 else c.MAIN[k,d]))
    return segs(l)
def poids_pans(p):
    u=(c.HAUT_JUPE-p[:,2])/(c.HAUT_JUPE-c.BAS_JUPE); uu=np.clip(u,0,1.2); a=np.arctan2(p[:,1]/(.15+.085*uu),(p[:,0]+.02)/(.125+.105*uu))%(2*np.pi)
    W=np.zeros((len(p),len(c.NOMS))); q=a/(2*np.pi)*c.NP; i0=np.floor(q).astype(int)%c.NP; f=q-np.floor(q); kk=np.clip(u*4-.5,0,3); k0=np.minimum(np.floor(kk).astype(int),2); g=kk-k0; r=np.arange(len(p))
    pan=np.array([[indice[f'pan{i}.{k}'] for k in range(4)] for i in range(c.NP)])
    for i,wi in ((i0,1-f),((i0+1)%c.NP,f)):
        for k,wk in ((k0,1-g),(k0+1,g)): W[r,pan[i,k]]+=wi*wk
    return W
def lis(a,b,x): u=np.clip((x-a)/(b-a),0,1); return u*u*(3-2*u)
def poids_cheveux(p,s):
    W=np.zeros((len(p),len(c.NOMS))); q=(p-c.T_TETE)@c.TETE; ce=c.T_TETE+c.TETE@V(.03,0,.07); rac=np.array([P(f'meche{i}.0') for i in range(c.NM)]); r=np.arange(len(p))
    d=norm(p[:,None,:2]-rac[None,:,:2],axis=2); w=1/(d+.012)**3; o=np.argsort(-w,1)[:,:2]; z0=(rac[:,2][o]).mean(1); a=w[r,o[:,0]]; b=w[r,o[:,1]]; m=b/(a+b)
    kk=np.clip((z0-p[:,2])/c.LM-.5,0,2); k0=np.minimum(np.floor(kk).astype(int),1); g=kk-k0; M=np.array([[indice[f'meche{i}.{k}'] for k in range(3)] for i in range(c.NM)])
    for i,wi in ((o[:,0],1-m),(o[:,1],m)):
        for k,wk in ((k0,1-g),(k0+1,g)): W[r,M[i,k]]+=wi*wk
    from cheveux import tete
    t=(lis(.060,.012,tete(p))*lis(1.70,1.80,p[:,2]))[:,None]; W=W*(1-t); W[:,indice['tete']]+=t[:,0]; return W
def quatre(W):
    o=np.argsort(-W,1)[:,:4]; w=np.take_along_axis(W,o,1); w/=w.sum(1,keepdims=True); q=np.floor(w*255+.5).astype(int); q[:,0]+=255-q.sum(1); return o,q
def dix(n): e=np.clip(np.round(n*511),-511,511).astype(np.int64)&1023; return (e[:,0]|e[:,1]<<10|e[:,2]<<20).astype('<u4')
def huit(f,cr): e=np.clip(np.round(f*127),-127,127).astype(np.int64)&255; return (e[:,0]|e[:,1]<<8|e[:,2]<<16|np.clip(np.round(cr*255),0,255).astype(np.int64)<<24).astype('<u4')
def tangent(f,n): f=f-n*(f*n).sum(1,keepdims=True); return f/np.maximum(norm(f,axis=1,keepdims=True),1e-6)
def fil_plis(v,t,n,tours=5):
    """le long des plis : la direction où la normale change le moins"""
    e=np.unique(np.sort(np.concatenate([t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]]),1),axis=0); a,b=e.T; d=v[b]-v[a]; l=norm(d,axis=1,keepdims=True)+1e-9; d/=l; k=norm(n[b]-n[a],axis=1)[:,None,None]/l[:,:,None]
    M=np.zeros((len(v),3,3)); x=d[:,:,None]*d[:,None,:]*np.minimum(k,60)**2; np.add.at(M,a,x); np.add.at(M,b,x); deg=np.maximum(np.bincount(e.ravel(),minlength=len(v)),1)[:,None,None]
    for _ in range(tours): s=np.zeros_like(M); np.add.at(s,a,M[b]); np.add.at(s,b,M[a]); M=.4*M+.6*s/deg
    M+=1e-3*np.trace(M,axis1=1,axis2=2)[:,None,None]*np.diag([1.,1.,0.])+1e4*n[:,:,None]*n[:,None,:]*np.maximum(np.trace(M,axis1=1,axis2=2),1e-6)[:,None,None]
    w,U=np.linalg.eigh(M); f=U[:,:,0]; f*=np.where(f[:,2:]>0,-1,1); return tangent(f,n)
def tomber(v,t,n,W):
    """tombé du tissu, dévié par les plis, jamais en travers"""
    a=tangent(le_long(v,W)*1.+V(0,0,-.6),n); f=fil_plis(v,t,n); f*=np.where((f*a).sum(1)<0,-1,1)[:,None]; k=np.clip((f*a).sum(1)*1.4-.35,0,1)[:,None]*.75; return tangent(a*(1-k)+f*k,n)
def le_long(p,W):
    dirs=np.zeros((len(c.NOMS),3)); 
    for i,q in enumerate(c.PARENT): 
        if q>=0 and not c.NOMS[i].startswith(('meche','pan')): dirs[q]=c.unit(c.REPOS[i]-c.REPOS[q])
    for k in 'gd':
        for d in c.DOIGTS: dirs[indice[f'{d}3.{k}']]=c.unit(c.MAIN[k,d]-P(f'{d}3.{k}'))
        dirs[indice['main.'+k]]=c.MAIN[k][1][:,0]; dirs[indice['orteils.'+k]]=V(1,0,0); dirs[indice['pied.'+k]]=V(1,0,0)
    dirs[indice['tete']]=-c.TETE[:,2]; return W@dirs
def bruit(p,f,g=0): r=np.random.default_rng(g); s=0; 
def tache(p,g,ech):
    r=np.random.default_rng(g); s=np.zeros(len(p))
    for _ in range(7): s+=np.sin(p@(r.normal(size=3)*ech)+r.uniform(0,6.3))
    return s/7
def emballer(z,i):
    D=np.dtype([('p','<f4',3),('n','<u4'),('c','u1',4),('e','u1',4),('fil','<u4'),('os','u1',4),('w','u1',4)]); assert D.itemsize==36; S,T=[],[]; base=0
    for k in ('tete','bras.g','bras.d','jambe.g','jambe.d','robe','envers','col','patte','poche','boutons','cheveux'):
        if f'{i}/{k}/v' not in z: continue
        v,t,n,cr=(z[f'{i}/{k}/{x}'] for x in ('v','t','n','creux')); s=np.zeros(len(v),D); mat=np.full(len(v),CHAIR); coul=np.tile(V(176,168,158),(len(v),1)); souple=0
        if k=='tete':
            n=normales(f_tete,v); W=poids_seg(v,segs([('poitrine',(-.085,0,1.69),P('cou1')),('cou1',P('cou1'),P('cou2')),('cou2',P('cou2'),P('cou3')),('cou3',P('cou3'),P('tete')),('tete',P('tete'),c.T_TETE+c.TETE@V(.01,0,.12)),('tete',c.T_TETE,c.T_TETE+c.TETE@V(.06,0,.0))]),.018)
            q=(v-c.T_TETE)@c.TETE/.92; f=le_long(v,W); y,h=q[:,1]-.012,(q[:,2]-.045)*.72; r=np.sqrt(y*y+h*h)+1e-6; m=lis(.02,.05,q[:,0])*lis(.10,.06,r); tour=(np.stack([-h/r,y/r],1)-np.stack([y/r,h/r],1)/3.4); tour=np.outer(tour[:,0],c.TETE[:,1])+np.outer(tour[:,1],c.TETE[:,2]); f=f*(1-m[:,None])+tour*m[:,None]
            mat[(q[:,0]>.022)&(q[:,2]>-.09)&(W[:,indice['tete']]>.8)]=VISAGE
            from cheveux import scalpe
            x=scalpe(q*.92)*lis(.008,.002,c.tete((v-c.T_TETE)@c.TETE)); coul=coul*(1-x[:,None])+V(112,104,95)*x[:,None]; mat[x>.5]=CHEVEUX
        elif k.startswith('bras'):
            g=k[-1]; n=normales(f_bras(g),v); po,F=c.MAIN[g]; a=(v-po)@F[:,0]; W=poids_seg(v,seg_bras(g),.020-.0155*lis(-.02,.05,a)); f=le_long(v,W)
            for d in c.DOIGTS:
                q3,b=P(f'{d}3.{g}'),c.MAIN[g,d]; u=c.unit(b-q3); dor=F[:,2] if d!='pouce' else c.unit(F[:,1]*.35+F[:,2]*.9); dor=c.unit(dor-u*(dor@u)); q=v-(b-u*.0065); on=(np.abs(q@u)<.0105)&(q@dor>.0030)&(norm(q,axis=1)<.0125); mat[on]=ONGLE
        elif k.startswith('jambe'):
            g=k[-1]; n=normales(f_jambe(g),v); W=poids_seg(v,segs([('cuisse.'+g,P('cuisse.'+g),P('jambe.'+g)),('jambe.'+g,P('jambe.'+g),P('pied.'+g)),('pied.'+g,P('pied.'+g),P('orteils.'+g)-V(.02,0,0)),('pied.'+g,P('pied.'+g),P('pied.'+g)+V(-.03,0,-.06)),('orteils.'+g,P('orteils.'+g)+V(.005,0,0),P('orteils.'+g)+V(.09,0,-.005))]),.016); f=le_long(v,W)
        elif k=='cheveux':
            from scipy.spatial import cKDTree
            h=np.load(ICI/'travail/cheveux.npz'); _,j=cKDTree(h[f'{i}/v']).query(v); f=tangent(h[f'{i}/f'][j],n); W=poids_cheveux(v,h[f'{i}/s'][j]); mat[:]=CHEVEUX; coul=np.tile(V(112,104,95),(len(v),1))*(1+.25*tache(v,5,60))[:,None]
        else:
            W=tissu.poids(v); f=tomber(v,t,n,W) if k in('robe','envers') else tangent(np.tile(V(0,0,-1.),(len(v),1)) if k!='col' else np.cross(n,patron.dc),n); mat[:]=TISSU if k!='envers' else DEDANS
            coul=np.tile(V(206,200,186),(len(v),1)) if k!='envers' else np.tile(V(38,35,33),(len(v),1))
            if k=='boutons': coul=np.tile(V(150,143,130),(len(v),1)); mat[:]=ONGLE
            elif k!='envers': coul*=(1-.10*lis(.95,.45,v[:,2])-.06*np.clip(tache(v,3,7),0,1)-.10*np.clip(tache(v,9,16)-.25,0,1))[:,None]
        f=tangent(f,n); s['p'],s['n']=v,dix(n); s['c'][:,:3]=np.clip(coul,0,255); s['e'][:,0]=mat; s['e'][:,2]=np.where(mat==CHEVEUX,170,220); s['fil']=huit(f,cr); o,w=quatre(W); s['os'],s['w']=o,w
        S.append(s); T.append(t+base); base+=len(v)
    return np.concatenate(S),np.concatenate(T)
def quat(R):
    from scipy.spatial.transform import Rotation as Ro
    q=Ro.from_matrix(R.reshape(-1,3,3)).as_quat(); return q.reshape(R.shape[:-2]+(4,))
def ecrire():
    z=dict(np.load(ICI/'travail/pieces.npz')); clips=pickle.load(open(ICI/'travail/clips.pkl','rb')); nb=len(c.NOMS)
    S,I,niv,nom=[],[],[],[]; b=0; k0=0
    for i in range(3):
        s,t=emballer(z,i); S.append(s); I.append(t.ravel()+b); niv.append(k0); nom.append(t.size); k0+=t.size; b+=len(s)
    S,I=np.concatenate(S),np.concatenate(I).astype('<u4')
    os_=b''.join(struct.pack('<24siI2f12f',n.encode(),int(c.PARENT[i]),int(c.CHAINE[i]),0,0,*np.concatenate([np.concatenate([np.eye(3)[r],[-c.REPOS[i][r]]]) for r in range(3)]))[:40]+b'\0'*8+struct.pack('<12f',*np.concatenate([np.concatenate([np.eye(3)[r],[-c.REPOS[i][r]]]) for r in range(3)])) for i,n in enumerate(c.NOMS))
    poses,ck,ap,js=[],b'',b'',[]; first=0; na=0; bas,haut=V(9,9,9),V(-9,-9,-9); s0=S[:0]; n0=int(I[:nom[0]].max())+1; s0=S[:n0]; mesures={}
    for nom_,al,G,T,m in [x[:5] for x in clips]:
        N=len(G); pa=c.PARENT; Gl=G.copy(); tl=T.copy()
        for i in range(1,nb): Gl[:,i]=np.einsum('nji,njk->nik',G[:,pa[i]],G[:,i]); tl[:,i]=np.einsum('nji,nj->ni',G[:,pa[i]],T[:,i]-T[:,pa[i]])
        q=quat(Gl); A=np.zeros((N,nb,8),'<f4'); A[:,:,:4]=q; A[:,:,4:7]=tl; poses.append(A)
        h=-9.
        for j in range(0,N,max(1,N//24)):
            x=poser(s0,G[j],T[j]); bas=np.minimum(bas,x.min(0)); haut=np.maximum(haut,x.max(0)); h=max(h,x[:,2].max())
        d,fo=m['duree'],m['foulee']; ck+=struct.pack('<16sIIIIffffIIf3f',nom_.encode(),al,N,first,m['boucle'],d,fo,fo/d,m['fondu'],na,len(m['appuis']),h,0,0,0); first+=N
        for a,b_,p,g in m['appuis']: ap+=struct.pack('<ffII',a,b_,p,g)
        na+=len(m['appuis']); js.append(dict(nom=nom_,allure=al,duree=d,foulee=fo,vitesse=round(fo/d,4),boucle=bool(m['boucle']),fondu=m['fondu'],haut=round(float(h),3),
            sons=[dict(phase=round(a%1,4),pied='gauche' if p==0 else 'droit',genre='frotte' if g else 'pose') for a,b_,p,g in m['appuis']] if fo else [],
            appuis=[dict(debut=round(a,4),fin=round(b_,4),pied='gauche' if p==0 else 'droit',genre='frotte' if g else 'pose') for a,b_,p,g in m['appuis']]))
    F=c.MAIN; ore=lambda s:(c.T_TETE+c.TETE@(.92*V(0,s*.090,.055)),c.unit(c.TETE@V(.32,s*1,0)))
    R=[('oreille','tete',*ore(1)),('oreille-d','tete',*ore(-1)),('souffle','tete',c.T_TETE+c.TETE@V(.095,.01,.03),c.TETE[:,0]),('nuque','cou1',P('cou1')+V(-.01,0,.05),V(0,0,1))]
    for k in 'gd': R+=[('main-'+k,'main.'+k,F[k][0]+F[k][1]@V(.07,0,-.018),-F[k][1][:,2]),('bout-'+k,f'majeur3.{k}',F[k,'majeur'],c.unit(F[k,'majeur']-P(f'majeur3.{k}'))),('pied-'+k,'pied.'+k,P('pied.'+k)+V(.168,0,-.095),V(1,0,0))]
    rep=b''.join(struct.pack('<24sI6ff',n.encode(),indice[o],*(np.asarray(p)-P(o)),*d,0) for n,o,p,d in R)
    PO=np.concatenate(poses).reshape(-1,8)
    tabs=[(S.tobytes(),36),(I.tobytes(),4),(os_,96),(PO.tobytes(),32),(ck,72),(ap,16),(rep,56)]; o=512; pl=b''; corps_=b''
    for d,pas in tabs:
        assert len(d)%pas==0; pl+=struct.pack('<QII',o,len(d)//pas,pas); d+=b'\0'*(-len(d)%256); corps_+=d; o+=len(d)
    bas,haut=bas-.05,haut+.05; e=struct.pack('<8sIIQ6f',b'RODEUR\0\0',1,512,o,*bas,*haut)+pl+struct.pack('<6I2f',*niv,*nom,.0022,.0085); e+=b'\0'*(512-len(e)); PRET.mkdir(exist_ok=True); (PRET/'rodeur.bin').write_bytes(e+corps_)
    J=dict(version=1,id='rodeur',nom='Ce qui écoute',fichier='rodeur.bin',format='moteur-web/outils/rodeur/Rodeur.h',mouvement='calculé, aucune prise captée',taille=dict(repos=round(float(s0['p'][:,2].max()),3),haut_max=max(x['haut'] for x in js),boite=[bas.round(3).tolist(),haut.round(3).tolist()],octets=o),
      triangles=[x//3 for x in nom],sommets=len(S),os=nb,repere='x devant, y à sa gauche, z en haut, origine au sol ; les points sont donnés au repos',mur=dict(clip='Cherche',cote='gauche',distance=.45),oeil=dict(clip='Saisit',devant=.75,haut=1.62),
      reperes=[dict(nom=n,os=o_,p=np.round(p,4).tolist(),devant=np.round(d,3).tolist()) for n,o_,p,d in R],clips=js)
    (PRET/'rodeur.json').write_text(json.dumps(J,ensure_ascii=False,indent=1)+'\n'); print(o,'octets',[x//3 for x in nom],[(x['nom'],x['haut']) for x in js],bas,haut)
def poser(s,G,T):
    p=s['p'].astype(float); r=np.zeros_like(p)
    for k in range(4): j=s['os'][:,k]; r+=(s['w'][:,k]/255.)[:,None]*(np.einsum('nij,nj->ni',G[j],p-c.REPOS[j])+T[j])
    return r
if __name__=='__main__': ecrire()
