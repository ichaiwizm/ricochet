"""Peau visible : volumes de corps.py vers maillages. python3 forme.py → travail/chair.npz, travail/buste.npz"""
import numpy as np, sys
from multiprocessing import Pool
from skimage.measure import marching_cubes
import corps as c
def mailler(f,bas,haut,pas,bloc=8):
    """Marche des cubes, évaluée seulement près de la surface."""
    bas=np.asarray(bas,float); n=(np.ceil((np.asarray(haut)-bas)/pas/bloc)).astype(int)
    g=np.stack(np.meshgrid(*[np.arange(k) for k in n],indexing='ij'),-1).reshape(-1,3)
    cen=bas+(g+.5)*bloc*pas; d=f(cen); g=g[np.abs(d)<bloc*pas*1.25]
    vol=np.full(n*bloc+1,1.,np.float32); o=np.stack(np.meshgrid(*[np.arange(bloc+1)]*3,indexing='ij'),-1).reshape(-1,3)
    signe=np.repeat(np.repeat(np.repeat(np.where(d<0,-1.,1.).reshape(n),bloc,0),bloc,1),bloc,2); vol[:-1,:-1,:-1]=signe
    for k in range(0,len(g),400):
        i=(g[k:k+400,None]*bloc+o).reshape(-1,3); vol[i[:,0],i[:,1],i[:,2]]=f(bas+i*pas)
    v,t,_,_=marching_cubes(vol,0.); return v*pas+bas,t
def normales(f,v,e=.0008):
    n=np.stack([f(v+e*a)-f(v-e*a) for a in np.eye(3)],1); return n/np.linalg.norm(n,axis=1,keepdims=True)
def f_tete(p):
    return c.sm(c.tete((p-c.T_TETE)@c.TETE),c.cou(p),.03)
def f_bras(cote): return lambda p: c.sm(c.avant_bras(p,cote),c.main(p,cote),.012)
def f_jambe(cote): return lambda p: c.sm(c.jambe(p,cote),c.pied(p,cote),.018)
def f_buste(p): return c.sm(c.corps(p),c.jupon(p),.04)
FORMES={'tete':(f_tete,(-.13,-.22,1.62),(.52,.24,2.12),.0022),
 'bras.g':(f_bras('g'),(-.10,.10,.55),(.17,.50,1.60),.0017),'bras.d':(f_bras('d'),(-.10,-.50,.55),(.17,-.10,1.60),.0017),
 'jambe.g':(f_jambe('g'),(-.14,-.02,-.02),(.22,.20,.95),.0022),'jambe.d':(f_jambe('d'),(-.14,-.20,-.02),(.22,.02,.95),.0022),
 'buste':(f_buste,(-.25,-.5,-.02),(.52,.5,2.1),.015)}
def un(n):
    f,b,h,p=FORMES[n]; v,t=mailler(f,b,h,p); return n,v,t,normales(f,v)
if __name__=='__main__':
    with Pool(6) as pool: r=pool.map(un,list(FORMES),chunksize=1)
    d={}
    for n,v,t,no in r: d[n+'/v'],d[n+'/t'],d[n+'/n']=v,t,no; print(n,len(v),len(t),v.min(0).round(3),v.max(0).round(3))
    np.savez('travail/chair.npz',**d)
