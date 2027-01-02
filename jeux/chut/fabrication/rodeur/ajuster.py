"""La jupe passe autour des vraies jambes. À chaque image, chaque sommet de la jupe est comparé à l'enveloppe des deux
jambes à sa hauteur (mailles entières, peau comprise) ; ce qui manque écarte les os des pans, jamais un sommet seul."""
import numpy as np
from functools import lru_cache
from pathlib import Path
from scipy.ndimage import maximum_filter1d,gaussian_filter1d
import corps as c
ICI=Path(__file__).resolve().parent; ND=72; DZ=.02; MARGE=.009
def peau(p,W,G,T):
    r=np.zeros_like(p)
    for j in np.nonzero(W.sum(0)>0)[0]: m=W[:,j]>0; r[m]+=W[m,j][:,None]*((p[m]-c.REPOS[j])@G[j].T+T[j])
    return r
@lru_cache(1)
def donnees():
    from ranger import poids_seg,segs
    import tissu
    V,P=c.V,c.P; ch=np.load(ICI/'travail/chair.npz'); J=[]
    for g in 'gd':
        p=ch[f'jambe.{g}/v']; p=p[p[:,2]>.10][::23]; hanche=np.concatenate([P('cuisse.'+g)+np.array([.060*np.cos(a),.060*np.sin(a),-h]) [None] for a in np.arange(12)/12*2*np.pi for h in np.arange(.02,.24,.02)])
        p=np.concatenate([p,hanche]); J.append((p,poids_seg(p,segs([('cuisse.'+g,P('cuisse.'+g),P('jambe.'+g)),('jambe.'+g,P('jambe.'+g),P('pied.'+g)),('pied.'+g,P('pied.'+g),P('orteils.'+g)-V(.02,0,0))]),.016)))
    v,W,_=tissu.robe(); pan=[c.indice[f'pan{i}.{k}'] for i in range(c.NP) for k in range(4)]; m=W[:,pan].sum(1)>.6; v,W=v[m],W[m]
    a=np.arctan2(v[:,1]/.21,(v[:,0]+.02)/.20); o=np.stack([np.cos(a)/.20,np.sin(a)/.21],1); o=np.arctan2(o[:,1],o[:,0])                       # normale au repos
    w=W[:,pan]
    return J,v,W,o,w
def releve(G,T):
    """sommets de jupe, leur sens vers l'extérieur, et jusqu'où vont les jambes dans ce sens à leur hauteur"""
    J,v,W,o,_=donnees(); x=peau(v,W,G,T); ib=c.indice['bassin']; yaw=np.arctan2(G[ib][1,0],G[ib][0,0]); an=np.arange(ND)/ND*2*np.pi; D=np.stack([np.cos(an),np.sin(an)]); nb=75; S=np.full((nb,ND),-9.)
    for p,w in J:
        y=peau(p,w,G,T); s=y[:,:2]@D; b=(y[:,2]/DZ).astype(int)
        for d in (-1,0,1): np.maximum.at(S,np.clip(b+d,0,nb-1),s)
    a=((o+yaw)%(2*np.pi))/(2*np.pi)*ND; a0=np.floor(a).astype(int)%ND; f=a-np.floor(a); b=np.clip((x[:,2]/DZ).astype(int),0,nb-1); s=S[b,a0]*(1-f)+S[b,(a0+1)%ND]*f; di=np.stack([np.cos(o+yaw),np.sin(o+yaw)],1)
    q=np.repeat(np.array(c.PAN)+yaw,4); return s+MARGE-(x[:,:2]*di).sum(1),di@np.stack([np.cos(q),np.sin(q)]),q
def ajuster(GT,boucle):
    """GT : (G,T) par image, corrigés sur place. Rend le manque avant et après, en mètres."""
    _,_,_,_,w=donnees(); N=len(GT); mode='wrap' if boucle else 'nearest'; R=[releve(G,T) for G,T in GT]; M=np.array([r[0] for r in R]); C=np.array([w*r[1] for r in R]); d=np.zeros((N,c.NP*4)); part=np.minimum(w*1.5,1)*(w>.12)
    def reste(): return M-np.einsum('nvj,nj->nv',C,d)
    avant=M.max()
    for tour in range(60):
        m=np.maximum(reste(),0)
        if m.max()<.001: break
        d+=.7*np.array([(k[:,None]*part).max(0) for k in m])
        if tour in (12,24,34):                          # sans à-coup d'une image à l'autre, ni d'un pan à l'autre
            q=d.reshape(N,c.NP,4); q=np.maximum(q,.68*np.maximum(np.roll(q,1,1),np.roll(q,-1,1))); d=gaussian_filter1d(maximum_filter1d(q,5,axis=0,mode=mode),1.3,axis=0,mode=mode).reshape(N,-1)
    pan=[c.indice[f'pan{i}.{k}'] for i in range(c.NP) for k in range(4)]
    for n,(G,T) in enumerate(GT): q=R[n][2]; T[pan]+=d[n][:,None]*np.stack([np.cos(q),np.sin(q),0*q],1)
    return avant,np.maximum(reste(),0).max(),d.max()
