"""Cheveux rares et plaqués : ils épousent le crâne, passent derrière l'oreille, se séparent en mèches sous la nuque.
→ travail/cheveux.npz, une maille par niveau (moins de mèches et plus larges de loin, jamais une maille écrasée)"""
import numpy as np, corps as c, patron
from numpy.linalg import norm
V=c.V
def lis(a,b,x): u=np.clip((x-a)/(b-a),0,1); return u*u*(3-2*u)
def tete(p): return c.tete((p-c.T_TETE)@c.TETE)
def chair(p): return c.sm(tete(p),c.cou(p),.03)
def obstacle(p): return np.minimum(chair(p),patron.robe(p)-.012)
def grad(f,p,e=.002): g=np.stack([f(p+e*a)-f(p-e*a) for a in np.eye(3)],1); return g/np.maximum(norm(g,axis=1,keepdims=True),1e-9)
def naissance(q):
    """distance à la lisière des cheveux, dans le repère de la tête ; positive là où ils poussent"""
    x,y,z=q.T; h=np.maximum(np.minimum(z-.070,np.maximum(.046-x,z-.150)),np.minimum(-.022-x,z-.004)); o=norm(np.stack([x+.002,z-.052],1)*[1,.8],axis=1)-.040
    return np.minimum(h,np.where(np.abs(y)>.03,o,9))
def scalpe(q): return lis(-.004,.007,naissance(q))
def fabriquer(graine=11):
    r=np.random.default_rng(graine); n=6000; u=r.normal(size=(n,3)); u/=norm(u,axis=1,keepdims=True)
    cen=V(.012,0,.088); q=cen+u*V(.09,.067,.095); q=q[naissance(q)>.002]; q=q[c.cou(c.T_TETE+q@c.TETE.T)>.006]; g=[]
    for a in q:
        if len(g)==0 or norm(np.array(g)-a,axis=1).min()>.0086: g.append(a)
    q=np.array(g); n=len(q); raie=q[:,1]+.012
    p=c.T_TETE+q@c.TETE.T; no=grad(tete,p); p=p-no*(tete(p)+.0025)[:,None]
    cote=np.where(raie>0,1.,-1.)[:,None]*c.TETE[:,1]; d=cote*.75+c.TETE[:,0]*-.55+no*.12; d/=norm(d,axis=1,keepdims=True)      # peignés en arrière, le visage reste nu
    couche=.0025+.0065*r.random(n)**1.6; long=np.where(r.random(n)<.26,r.uniform(.28,.44,n),r.uniform(.13,.23,n))*np.where(q[:,0]<-.02,.85,1)      # presque tous courts : la forme du crâne et la nuque se lisent ; quelques-uns longs
    pas=.007; M=int(.56/pas); onde=r.uniform(0,6.3,(n,2)); P=[p.copy()]; nuque=c.T_TETE[2]-.06
    bas=c.unit(-c.TETE[:,2]*.45+V(0,0,-1))
    for k in range(M):
        s=obstacle(p); no=grad(obstacle,p); a=lis(nuque-.05,nuque+.03,p[:,2])                    # a : encore sur la tête, le cheveu colle ; en dessous il pend
        on=.030*np.stack([np.sin(17*k*pas+onde[:,0]),np.sin(13*k*pas+onde[:,1]),0*s],1)
        d=d*.84+np.where(a[:,None]>.5,bas,V(0,0,-1.))*.17+on*.35-no*(np.clip((s-couche)/.02,-1,1)*a*.22)[:,None]
        den=(d*no).sum(1); d=d-no*(np.where(s<couche+.006,np.minimum(den,0),0))[:,None]
        l=(p-c.T_TETE)@c.TETE; e=np.stack([l[:,0]+.002,l[:,2]-.052],1); m=norm(e*[1,.75],axis=1); pres=(np.abs(l[:,1])>.02)*np.clip((.046-m)/.046,0,1)     # l'oreille reste dégagée
        d=d-c.TETE[:,0]*(pres*2.4)[:,None]-c.TETE[:,0]*(lis(.02,.05,l[:,0])*lis(.12,.06,l[:,2])*.8)[:,None]                                            # et le visage aussi
        d/=norm(d,axis=1,keepdims=True); p=p+d*pas; s=obstacle(p); p=p+grad(obstacle,p)*np.where(s<couche,couche-s,0)[:,None]; P.append(p.copy())
    P=np.stack(P,1)
    for _ in range(3):                                                      # une mèche plie, elle ne casse pas
        for _ in range(8): P[:,1:-1]=.5*P[:,1:-1]+.25*(P[:,:-2]+P[:,2:])
        x=P[:,2:].reshape(-1,3); s=obstacle(x); lim=np.repeat(couche*.8,P.shape[1]-2); x=x+grad(obstacle,x)*np.where(s<lim,lim-s,0)[:,None]; P[:,2:]=x.reshape(len(P),-1,3)
    ok=P[:,:,0].min(1)>.062; P,long,couche=P[ok],long[ok],couche[ok]; n=len(P)      # aucun cheveu couché à rebours sur la nuque
    # les mèches se rejoignent en pointes : chaque cheveu glisse vers son chef de file en descendant
    chef=r.permutation(n)[:max(14,n//7)]; B=P[:,40]; j=chef[np.argmin(norm(B[:,None]-B[chef][None],axis=2),1)]; l=np.linspace(0,1,P.shape[1])[None,:,None]; P=P+(P[j]-P)*(lis(.22,.75,l)*r.uniform(.25,.75,n)[:,None,None])
    x=P[:,2:].reshape(-1,3); s=obstacle(x); lim=np.repeat(couche*.8,P.shape[1]-2); P[:,2:]=(x+grad(obstacle,x)*np.where(s<lim,lim-s,0)[:,None]).reshape(n,-1,3)
    return P,long,pas,r
def tubes(P,long,pas,r,K,C,part,gros):
    v,t,f,s=[],[],[],[]; cen=c.T_TETE+c.TETE@V(.01,0,.08); b=0; n=len(P); gardes=np.sort(np.random.default_rng(4).permutation(n)[:int(n*part)]); LA=np.random.default_rng(5).uniform(.0030,.0056,n)*gros; TW=np.random.default_rng(6).uniform(-1.,1.,n)
    for i in gardes:
        L=P[i]; u=np.linspace(0,min(long[i],pas*(len(L)-1)),K); x=np.stack([np.interp(u,np.arange(len(L))*pas,L[:,a]) for a in range(3)],1)
        ta=np.gradient(x,axis=0); ta/=norm(ta,axis=1,keepdims=True); de=x-cen; de[:,2]*=.15; w=np.cross(ta,de); w/=norm(w,axis=1,keepdims=True); h=np.cross(w,ta); e=np.linspace(0,1,K)
        a=(e*TW[i])[:,None]; w,h=w*np.cos(a)+h*np.sin(a),h*np.cos(a)-w*np.sin(a); la=LA[i]*np.clip(e/.14+.25,0,1)*(1-e**1.7*.94); ep=la*.40; an=np.arange(C)/C*2*np.pi
        v.append((x[:,None]+w[:,None]*(la[:,None]*np.cos(an))[:,:,None]+h[:,None]*(ep[:,None]*np.sin(an))[:,:,None]).reshape(-1,3)); f.append(np.repeat(ta,C,0)); s.append(np.repeat(u,C))
        k,a=np.meshgrid(np.arange(K-1),np.arange(C),indexing='ij'); A=(b+k*C+a).ravel(); B=(b+k*C+(a+1)%C).ravel(); t.append(np.stack([A,A+C,B,B,A+C,B+C],1).reshape(-1,3)); b+=K*C
    return np.concatenate(v),np.concatenate(t),np.concatenate(f),np.concatenate(s)
NIVEAUX=((20,3,1.,1.),(13,3,.62,1.45),(8,3,.24,2.5))        # points par mèche, côtés, part des mèches, grosseur
if __name__=='__main__':
    P,long,pas,r=fabriquer(); d={}
    for i,(K,C,part,gros) in enumerate(NIVEAUX):
        v,t,f,s=tubes(P,long,pas,r,K,C,part,gros); d.update({f'{i}/v':v,f'{i}/t':t,f'{i}/f':f,f'{i}/s':s}); print('niveau',i,'mèches',int(len(P)*part),'sommets',len(v),'triangles',len(t),'bas',v[:,2].min().round(3))
    np.savez('travail/cheveux.npz',**d)
