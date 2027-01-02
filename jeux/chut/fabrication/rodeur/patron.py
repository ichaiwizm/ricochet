"""Patron de la chemise : surface de départ et surface plus large qui donnera les plis. → travail/patron.npz"""
import numpy as np, corps as c
from forme import mailler
from numpy.linalg import norm
V=c.V; PAS=.0115
Z=[.3,.46,1.0,1.17,1.33,1.51,1.69,1.80,1.90]
XC=[-.02,-.02,-.02,-.025,-.045,-.062,-.050,-.03,-.02]; AX=[.225,.215,.150,.128,.112,.128,.135,.095,.06]; AY=[.235,.228,.172,.156,.140,.150,.160,.120,.06]
cou1,cou2=c.P('cou1'),c.P('cou2'); dc=c.unit(V(.55,0,.84)); COL=cou1+dc*.010
def coupe(p):
    z=p[:,2]; ax,ay=np.interp(z,Z,AX),np.interp(z,Z,AY); return (np.sqrt(((p[:,0]-np.interp(z,Z,XC))/ax)**2+(p[:,1]/ay)**2)-1)*np.minimum(ax,ay)
def manche(s):
    e,co,po=c.P('bras.'+s),c.P('coude.'+s),c.P('main.'+s); return e,co,co+.40*(po-co),.40
def robe(p):
    d=np.maximum(coupe(p),p[:,2]-1.84)
    d=c.sm(d,c.cone(p,c.P('bras.g')+V(0,-.02,0),c.P('bras.d')+V(0,.02,0),.066,.066),.05)
    d=c.sm(d,c.cone(p,V(-.04,0,1.77),cou1+dc*.10,.088,.050),.05)
    for s in 'gd':
        e,co,f,_=manche(s); g=f+c.unit(f-co)*.06
        d=c.sm(d,np.minimum(c.cone(p,e,co,.066,.060),c.cone(p,co,g,.060,.070)),.045)
    return d
if __name__=='__main__':
    v,t=mailler(robe,(-.32,-.55,.30),(.32,.55,2.05),PAS)
    # maille régulière : marche des cubes puis relâchement sur la surface
    from scipy.sparse import coo_matrix
    # fond des bords : couper l'encolure, les manches et l'ourlet, un peu irrégulier
    rng=np.random.default_rng(7); th=np.arctan2(v[:,1],v[:,0]+.02)
    ourlet=.475+.010*np.sin(3*th+1)+.007*np.sin(7*th)+.005*np.sin(17*th+2)+.035*np.exp(-((th-2.2)/.16)**2)+.05*np.exp(-((th+1.0)/.05)**2)
    ok=(v[:,2]>ourlet)&(((v-COL)@dc<0)|(norm((v-COL)-np.outer((v-COL)@dc,dc),axis=1)>.088))
    for s in 'gd':
        e,co,f,_=manche(s); u=c.unit(f-co); pres=norm(v-f,axis=1)<.13; ok&=~(pres&((v-f)@u>0.004*np.sin(9*v[:,0]*20)))
    t=t[ok[t].all(1)]
    garde=np.unique(t); m=-np.ones(len(v),int); m[garde]=np.arange(len(garde)); v,t=v[garde],m[t]
    np.savez('travail/patron_brut.npz',v=v,t=t); print('patron brut',len(v),len(t))
