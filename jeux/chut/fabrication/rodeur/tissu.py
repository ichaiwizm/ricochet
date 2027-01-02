"""Poids d'os de la chemise, calculés une fois sur la maille drapée : la manche se reconnaît au chemin sur le tissu,
pas à la distance à vol d'oiseau, donc le flanc ne suit jamais le bras. Les autres pièces lisent ces poids au plus près."""
import numpy as np
from functools import lru_cache
from pathlib import Path
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree
import corps as c, patron
ICI=Path(__file__).resolve().parent
def aretes(t): return np.unique(np.sort(np.concatenate([t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]]),1),axis=0)
def bords(t):
    e=np.sort(np.concatenate([t[:,[0,1]],t[:,[1,2]],t[:,[2,0]]]),1); u,n=np.unique(e,axis=0,return_counts=True); return np.unique(u[n==1])
@lru_cache(1)
def robe():
    from ranger import poids_seg,poids_pans,seg_bras,segs,lis
    z=np.load(ICI/'travail/vetement.npz'); v,t=z['robe/v'],z['robe/t']; e=aretes(t); L=np.linalg.norm(v[e[:,0]]-v[e[:,1]],axis=1); n=len(v); g=coo_matrix((L,(e[:,0],e[:,1])),(n,n)).tocsr(); B=bords(t); V=c.V; P=c.P
    W=poids_seg(v,segs([('bassin',(-.03,0,1.10),(-.03,0,1.27)),('lombes',(-.05,0,1.30),(-.08,0,1.46)),('dos',(-.10,0,1.50),(-.09,0,1.66)),('poitrine',(-.08,0,1.69),(-.02,0,1.84)),('cou1',(.03,0,1.895),(.08,0,1.918))]),.035)
    h=lis(1.20,1.06,v[:,2])[:,None]; W=W*(1-h)+poids_pans(v)*h
    for k,s in (('g',1),('d',-1)):
        fin=patron.manche(k)[2]; b=B[np.linalg.norm(v[B]-fin,axis=1)<.14]; assert len(b)>10,'poignet introuvable'; d=dijkstra(g,directed=False,indices=b,min_only=True)
        cl=np.exp(-np.linalg.norm(v-P('bras.'+k),axis=1)/.05); W[:,c.indice['clavicule.'+k]]+=cl; W/=W.sum(1,keepdims=True)
        m=lis(.54,.38,d)[:,None]; W=W*(1-m)+poids_seg(v,seg_bras(k,False),.022)*m
    A=coo_matrix((np.ones(2*len(e)),(np.r_[e[:,0],e[:,1]],np.r_[e[:,1],e[:,0]])),(n,n)).tocsr(); deg=np.asarray(A.sum(1))
    for _ in range(10): W=.5*W+.5*(A@W)/deg
    return v,W/W.sum(1,keepdims=True),cKDTree(v)
def poids(p):
    v,W,a=robe(); d,i=a.query(p,k=4); w=1/(d+1e-4)**2; w/=w.sum(1,keepdims=True); return np.einsum('nk,nkj->nj',w,W[i])
