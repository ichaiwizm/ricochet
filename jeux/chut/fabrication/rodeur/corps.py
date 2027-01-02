"""Le corps du rôdeur au repos : articulations et volumes. Mètres, x devant, y gauche, z haut.
Au repos toutes les rotations d'os valent l'identité ; une pose est une rotation de chaque os dans ce repère."""
import numpy as np
from numpy.linalg import norm
from pathlib import Path
SORTIE=Path(__file__).resolve().parent.parent.parent/'chut/maison'          # seul endroit où ce chemin est écrit
V=lambda *a: np.array(a,float)
unit=lambda v: v/max(norm(v),1e-12)
def rot(axe,deg):
    a=unit(np.asarray(axe,float)); r=np.radians(deg); K=np.array([[0,-a[2],a[1]],[a[2],0,-a[0]],[-a[1],a[0],0]])
    return np.eye(3)+np.sin(r)*K+(1-np.cos(r))*K@K
X,Y,Z=np.eye(3)

os_=[]            # (nom, parent, position)
indice={}
def os(nom,parent,p,chaine=0):
    indice[nom]=len(os_); os_.append((nom,indice[parent] if parent else -1,np.asarray(p,float),chaine)); return np.asarray(p,float)

os('racine',None,V(0,0,0))
os('bassin','racine',V(-.03,0,1.20))
os('lombes','bassin',V(-.065,0,1.33))
os('dos','lombes',V(-.105,0,1.51))
os('poitrine','dos',V(-.085,0,1.69))
os('cou1','poitrine',V(-.005,0,1.865))
os('cou2','cou1',V(.062,0,1.898))
os('cou3','cou2',V(.132,0,1.872))
os('tete','cou3',V(.188,0,1.795))
# Repère de la tête : elle montre une oreille à la place d'un visage. La gauche est devant.
TETE=rot(X,-36)@rot(Z,-60)@rot(Y,38)      # colonnes : face, gauche, sommet
T_TETE=os_[indice['tete']][2]

MAIN={}
DOIGTS=('pouce','index','majeur','annulaire','petit')
for c,s in (('g',1),('d',-1)):
    os('clavicule.'+c,'poitrine',V(-.03,s*.03,1.83))
    e=os('bras.'+c,'clavicule.'+c,V(-.005,s*.150,1.815))
    dab=unit(V(-.05,s*.30,-1)); co=os('coude.'+c,'bras.'+c,e+.500*dab)
    dav=unit(V(.12,s*.24,-1)); mi=os('torsion.'+c,'coude.'+c,co+.25*dav); po=os('main.'+c,'torsion.'+c,co+.490*dav)
    # repère de la main : a vers les doigts, t vers le pouce, n vers le dos de la main
    a=unit(V(.10,s*.16,-1)); t=unit(V(1,s*.25,.12)-a*np.dot(V(1,s*.25,.12),a)); n=np.cross(t,a) if s<0 else np.cross(a,t)
    if n[1]*s<0: n=-n
    F=np.stack([a,t,n],1); MAIN[c]=(po,F)
    base={'index':(.122,.031,.004),'majeur':(.128,.008,.007),'annulaire':(.122,-.015,.005),'petit':(.110,-.036,.000)}
    long={'index':(.066,.043,.031),'majeur':(.076,.050,.033),'annulaire':(.069,.046,.032),'petit':(.050,.034,.027)}
    ouvre={'index':7,'majeur':1,'annulaire':-6,'petit':-14}; plie={'index':(9,15,9),'majeur':(13,19,11),'annulaire':(17,21,13),'petit':(20,20,13)}
    for d in DOIGTS[1:]:
        q=np.array(base[d]); ang=0; pa='main.'+c
        for k in range(3):
            os(f'{d}{k+1}.{c}',pa,po+F@q); pa=f'{d}{k+1}.{c}'; ang+=plie[d][k]
            o=np.radians(ouvre[d]); al=np.radians(ang)
            q=q+long[d][k]*np.array([np.cos(al)*np.cos(o),np.cos(al)*np.sin(o),-np.sin(al)])
        MAIN[c,d]=po+F@q
    q=np.array((.026,.024,-.006)); pa='main.'+c
    for k,(L,v) in enumerate(((.052,(.66,.70,-.28)),(.045,(.82,.50,-.28)),(.036,(.93,.30,-.22)))):
        os(f'pouce{k+1}.{c}',pa,po+F@q); pa=f'pouce{k+1}.{c}'; q=q+L*unit(np.array(v))
    MAIN[c,'pouce']=po+F@q
for c,s in (('g',1),('d',-1)):
    h=os('cuisse.'+c,'bassin',V(-.03,s*.082,1.165)); g=os('jambe.'+c,'cuisse.'+c,V(.035,s*.088,.635)); k=os('pied.'+c,'jambe.'+c,V(-.045,s*.085,.095))
    os('orteils.'+c,'pied.'+c,V(.125,s*.100,.022))
# cheveux : six mèches de trois os ; jupe : douze pans de quatre os. Placés par cheveux.py et vetement.py.
NM,NP=6,12; LM=.13          # LM : longueur d'un os de mèche
MECHE=[i*2*np.pi/NM for i in range(NM)]
for i,a in enumerate(MECHE):
    c0=T_TETE+TETE@V(.03,0,.09); p=c0+V(.085*np.cos(a),.085*np.sin(a),-.02); pa='tete'
    for k in range(3): os(f'meche{i}.{k}',pa,p+V(0,0,-LM*k),2); pa=f'meche{i}.{k}'
HAUT_JUPE,BAS_JUPE=1.17,.46
def rayon_jupe(z,a):
    """demi-axes du pan au repos"""
    u=np.clip((HAUT_JUPE-z)/(HAUT_JUPE-BAS_JUPE),0,1.2)
    return V(-.02+(.125+.105*u)*np.cos(a),(.15+.085*u)*np.sin(a),z)
PAN=[i*2*np.pi/NP for i in range(NP)]
ZP=[HAUT_JUPE-(HAUT_JUPE-BAS_JUPE)*k/4 for k in range(5)]
for i,a in enumerate(PAN):
    pa='bassin'
    for k in range(4): os(f'pan{i}.{k}',pa,rayon_jupe(ZP[k],a),1); pa=f'pan{i}.{k}'
NOMS=[o[0] for o in os_]; PARENT=np.array([o[1] for o in os_]); REPOS=np.array([o[2] for o in os_]); CHAINE=np.array([o[3] for o in os_])
P=lambda n: REPOS[indice[n]]
assert len(os_)<=128,len(os_)

# --- volumes -------------------------------------------------------------------------------------
def cone(p,a,b,ra,rb):
    ab=b-a; h=np.clip(((p-a)@ab)/(ab@ab),0,1); return norm(p-a-h[:,None]*ab,axis=1)-(ra+(rb-ra)*h)
def ell(p,c,r,M=np.eye(3)):
    q=(p-c)@M; r=np.asarray(r,float); k0=norm(q/r,axis=1); k1=norm(q/r**2,axis=1); return k0*(k0-1)/np.maximum(k1,1e-9)
def sm(a,b,k):
    h=np.maximum(k-np.abs(a-b),0)/k; return np.minimum(a,b)-h*h*k*.25
def moins(a,b,k): return -sm(-a,b,k)
def ligne(p,pts,rs,k=0):
    """fuseau ; k > 0 : passe en courbe douce par les points"""
    pts=np.asarray(pts,float); rs=np.asarray(rs,float)
    if k and len(pts)>2:
        from scipy.interpolate import PchipInterpolator as I
        t=np.r_[0,np.cumsum(norm(np.diff(pts,axis=0),axis=1))]; u=np.unique(np.r_[t,np.linspace(0,t[-1],(5 if k<2 else 14)*len(pts))]); pts,rs=I(t,pts)(u),I(t,rs)(u)
    d=None
    for i in range(len(pts)-1):
        e=cone(p,pts[i],pts[i+1],rs[i],rs[i+1]); d=e if d is None else np.minimum(d,e)
    return d

def tete(p): return tete_(p/.92)*.92
def tete_(p):
    """dans le repère de la tête : face, gauche, sommet"""
    d=ell(p,V(.012,0,.092),(.098,.073,.103)); d=sm(d,ell(p,V(.052,0,.018),(.052,.050,.088)),.07)
    # Le visage : lisse, comme tourné autour d'un point qui n'est pas au milieu.
    y,z=p[:,1]-.012,p[:,2]-.045; r=np.sqrt(y*y+(z*.72)**2)+1e-5; th=np.arctan2(z*.72,y)
    devant=np.clip((p[:,0]-.028)/.03,0,1); env=devant*np.clip(r/.022,0,1)**1.5*np.exp(-(r/.078)**4)
    s=np.sin(th+3.4*np.log(r/.05)); d=d+env*.0042*(s-.55*np.cos(2*th+6.8*np.log(r/.05)))
    d=moins(d,ell(p,V(.142,.012,.045),(.036,.016,.022),rot(X,35)),.05)
    for s in (1,-1): d=oreille(p,d,s)
    return d
def oreille(p,d,s):
    # repère de l'oreille : u vers l'arrière, v vers le haut, w vers l'extérieur
    O=V(-.004,s*.066,.052); E=rot(Z,-s*24)@np.stack([V(-1,0,-.12),V(-.12,0,1),V(0,s,0)],1); E=E/norm(E,axis=0)
    q=(p-O)@E; k=1.24; q=q/k
    cad=(norm(q,axis=1)<.075)
    if not cad.any(): return d
    q=q[cad]
    pav=ell(q,V(.010,.004,.007),(.020,.031,.0055),rot(Y,-14))
    helix=ligne(q,[(-.006,.004,.005),(-.010,.014,.009),(-.006,.027,.011),(.006,.034,.013),(.019,.031,.015),(.027,.018,.017),(.027,.002,.016),(.020,-.012,.012),(.010,-.024,.008)],[.0026,.0034,.0036,.0037,.0038,.0038,.0036,.0034,.0040])
    anti=ligne(q,[(.004,.022,.010),(.012,.017,.012),(.017,.005,.013),(.013,-.009,.011),(.005,-.013,.010)],[.0022,.0030,.0034,.0034,.0030])
    lobe=ell(q,V(.004,-.026,.006),(.0085,.0105,.0048)); trag=ell(q,V(-.008,-.004,.007),(.0040,.0065,.0045))
    e=sm(sm(sm(pav,helix,.004),anti,.004),sm(lobe,trag,.004),.006)
    e=moins(e,ell(q,V(.003,.000,.010),(.0085,.0125,.0100)),.004)
    e=moins(e,ell(q,V(-.001,-.002,.000),(.0042,.0052,.016)),.003)
    out=d.copy(); out[cad]=sm(d[cad]/k,e,.007)*k; return out
def cou(p):
    a,b,c,t=P('cou1'),P('cou2'),P('cou3'),P('tete'); poi=P('poitrine')
    H=lambda *v: T_TETE+TETE@V(*v)
    d=ligne(p,[poi+V(.02,0,.05),a,b,c,t,H(-.01,0,.05)],[.066,.057,.049,.046,.049,.056],2)
    d=sm(d,cone(p,H(.02,0,-.03),V(.030,0,1.80),.030,.036),.045)          # gorge
    for s in (1,-1): d=sm(d,cone(p,b+V(-.01,s*.022,-.004),V(-.035,s*.105,1.838),.034,.026),.045)   # trapèzes, du crâne aux épaules
    for z,n in ((a,V(-.35,0,1)),(b,V(-.1,0,1)),(c,V(.2,0,1))):      # vertèbres qui poussent la peau
        for u,r in ((0,.0125),(.5,.0105)):
            q=z+u*(({0:b,1:c,2:t}[[0,1,2][0 if z is a else 1 if z is b else 2]])-z); d=sm(d,norm(p-(q+unit(n)*(.050 if z is a else .043)),axis=1)-r,.020)
    for s in (1,-1):                                                 # la corde du cou, du crâne au sternum
        d=sm(d,ligne(p,[H(-.012,s*.050,.02),t+V(-.02,s*.042,-.012),c+V(0,s*.040,-.026),b+V(.0,s*.040,-.040),a+V(.016,s*.034,-.052),V(-.03,s*.020,1.78)],[.010,.0085,.0085,.009,.0095,.010],1),.010)
    return d
def avant_bras(p,c):
    s=1 if c=='g' else -1; co,(po,F)=P('coude.'+c),MAIN[c]; br=P('bras.'+c); a,t,n=F.T; u=unit(po-co)
    d=ligne(p,[br,co+.02*unit(br-co),co],[.036,.026,.024],.02)
    d=sm(d,ligne(p,[co,co+.10*u-n*.004,co+.25*u,co+.40*u,po],[.024,.030,.024,.0170,.0160],.03),.02)
    d=sm(d,norm(p-(co-V(.022,0,0)),axis=1)-.013,.02)                 # pointe du coude
    d=sm(d,cone(p,co+.1*u-t*.018,po-t*.013-a*.01,.010,.0095),.016); d=sm(d,cone(p,co+.12*u+t*.016,po+t*.013,.011,.0095),.016)
    d=sm(d,norm(p-(po-t*.017+n*.010-a*.012),axis=1)-.0095,.012)      # os du poignet
    return d
def main(p,c):
    po,F=MAIN[c]; a,t,n=F.T; Q=lambda x,y,z: po+F@V(x,y,z)
    d=ligne(p,[Q(-.02,0,0),Q(.012,0,0)],[.0165,.018])
    for dg,dep,r in (('index',.013,.0125),('majeur',.004,.0125),('annulaire',-.006,.0118),('petit',-.014,.0108)):
        b=P(dg+'1.'+c); d=sm(d,cone(p,Q(.018,dep,.001),b-n*.001,r,r*.93),.013)
        d=sm(d,cone(p,Q(.02,dep*.7,.0135),b+n*.0065,.0030,.0036),.0065)     # tendon
    d=sm(d,cone(p,Q(.03,-.026,-.008),Q(.09,-.034,-.007),.0115,.009),.016)
    d=sm(d,cone(p,Q(.022,.016,-.008),P('pouce2.'+c),.014,.0105),.018)
    d=sm(d,ell(p,Q(.05,.028,-.006),(.030,.015,.007),F),.016)                 # peau entre pouce et index
    d=moins(d,ell(p,Q(.070,-.002,-.021),(.036,.021,.0095),F),.016)           # creux de la paume
    for dg in DOIGTS:
        q=[P(f'{dg}{k}.{c}') for k in (1,2,3)]+[MAIN[c,dg]]; f={'pouce':1.16,'index':1,'majeur':1.03,'annulaire':.98,'petit':.86}[dg]
        dor=n if dg!='pouce' else unit(t*.35+n*.9); bout=unit(q[3]-q[2]); dor=unit(dor-bout*(dor@bout))
        e=ligne(p,[q[0],(q[0]+q[1])/2,q[1],(q[1]+q[2])/2,q[2],q[2]+.55*(q[3]-q[2]),q[3]-bout*.0055],[.0094*f,.0076*f,.0083*f,.0068*f,.0073*f,.0065*f,.0052*f],1)
        for k in (1,2): e=sm(e,ell(p,q[k]+dor*.0040*f,(.0072*f,.0062*f,.0052*f),np.stack([unit(q[k+1]-q[k-1]),np.cross(dor,unit(q[k+1]-q[k-1])),dor],1)),.005)
        d=sm(d,e,.0075 if dg!='pouce' else .013)
        d=np.minimum(d,ongle(p,q,bout,dor,f))
    return d
def ongle(p,q,bout,dor,f):
    lat=np.cross(dor,bout); M=np.stack([bout,lat,dor],1); c=q[3]-bout*.0065+dor*.0018*f
    return moins(ell(p,c,(.0125*f,.0054*f,.0047*f),M),ell(p,c-bout*.0215*f,(.012,.02,.02),M),.001)
def jambe(p,c):
    s=1 if c=='g' else -1; h,g,k=P('cuisse.'+c),P('jambe.'+c),P('pied.'+c); u=unit(k-g)
    d=ligne(p,[h,h+.5*(g-h),g+.05*unit(h-g),g],[.060,.045,.034,.031],.03)
    d=sm(d,ligne(p,[g,g+.12*u+V(-.012,0,0),g+.26*u+V(-.004,0,0),g+.42*u,k],[.031,.034,.026,.0195,.0195],.04),.03)
    d=sm(d,cone(p,g+V(.022,0,-.05),k+V(.016,0,.05),.010,.0095),.014)          # arête du tibia
    d=sm(d,ell(p,g+V(.024,0,.006),(.014,.020,.026)),.014)                     # rotule
    d=sm(d,cone(p,k+V(.004,0,.17),k+V(-.034,0,-.02),.004,.009),.012)         # tendon
    return d
ORTEILS=((.034,.062,.0120),(.014,.060,.0088),(-.004,.052,.0083),(-.021,.042,.0080),(-.037,.030,.0082))
def pied(p,c):
    s=1 if c=='g' else -1; k=P('pied.'+c); Q=lambda x,y,z: V(k[0]+x,k[1]-s*y,z)       # y vers l'autre pied
    d=ligne(p,[k+V(0,0,.02),k,Q(-.020,0,.040),Q(-.034,0,.026)],[.0195,.022,.024,.0245],.02)
    d=sm(d,norm(p-Q(.002,.024,.098),axis=1)-.0105,.013); d=sm(d,norm(p-Q(-.006,-.024,.086),axis=1)-.010,.013)
    for i,(y,L,r) in enumerate(ORTEILS):
        b=Q(.168-.010*abs(i-1)-.004*i,y,.0145 if i else .0165); d=sm(d,cone(p,Q(.022,y*.42,.066-.012*i*.7),b,.017-.0015*i,r+.002),.016)
        d=sm(d,cone(p,Q(.03,y*.4,.082-.009*i),b+V(-.01,0,.010),.003,.0032),.007)
    d=sm(d,cone(p,Q(-.02,-.012,.018),Q(.13,-.036,.014),.0165,.0125),.02)
    for i,(y,L,r) in enumerate(ORTEILS):
        b=Q(.168-.010*abs(i-1)-.004*i,y,.0145 if i else .0165); m=b+V(L*.48,-s*(y*.10),.0065 if i else .001); f=b+V(L*.95,-s*(y*.12),r-.0145 if i else r-.0165)
        e=ligne(p,[b,m,f],[r,r*.92,r*.94]); d=sm(d,e,.005)
        d=np.minimum(d,ell(p,f+V(.0015,0,r*.62),(r*.75,r*.62,r*.36)))
    return moins(d,p[:,2]-.0005,.004)
def buste(p):
    """caché par le vêtement : sert d'appui au tissu"""
    b,l,d_,po=P('bassin'),P('lombes'),P('dos'),P('poitrine')
    d=ell(p,b,(.082,.128,.11)); d=sm(d,ligne(p,[b,l+V(.012,0,0)],[.08,.068],.05),.05)
    d=sm(d,ell(p,(d_+po)/2+V(.028,0,.01),(.088,.118,.19),rot(Y,10)),.06)
    d=sm(d,cone(p,V(-.03,-.125,1.81),V(-.03,.125,1.81),.040,.040),.05)
    for s in (1,-1): d=sm(d,ell(p,V(-.112,s*.075,1.70),(.022,.045,.085),rot(X,s*12)),.03); d=sm(d,ell(p,V(.045,s*.085,1.215),(.026,.024,.035)),.03)
    for i in range(7): z=1.30+.075*i; x=np.interp(z,[1.2,1.33,1.51,1.69,1.80],[-.03,-.065,-.105,-.085,-.045]); d=sm(d,norm(p-V(x-.062,0,z),axis=1)-.013,.03)
    return d
def jupon(p):
    """forme pleine autour des deux jambes : le tissu tombe dehors, jamais entre elles"""
    z=p[:,2]; ax,ay=np.interp(z,[.3,.65,1.0,1.15],[.108,.104,.098,.09]),np.interp(z,[.3,.65,1.0,1.15],[.172,.168,.160,.14]); d=np.maximum((np.sqrt(((p[:,0]+.008)/ax)**2+(p[:,1]/ay)**2)-1)*ax,np.abs(z-.74)-.38)
    # et une colonne sous les omoplates : la chemise tombe droit des épaules, sans marquer de taille
    x0,ax,ay=np.interp(z,[1.0,1.33,1.51,1.66],[-.012,-.040,-.060,-.060]),np.interp(z,[1.0,1.33,1.51,1.66],[.100,.098,.100,.085]),np.interp(z,[1.0,1.33,1.51,1.66],[.164,.162,.152,.120])
    return sm(d,np.maximum((np.sqrt(((p[:,0]-x0)/ax)**2+(p[:,1]/ay)**2)-1)*ax,np.abs(z-1.33)-.33),.05)
def corps(p,sans=()):
    d=buste(p); d=sm(d,cou(p),.03); d=np.minimum(d,tete((p-T_TETE)@TETE))
    for c in 'gd':
        d=sm(d,avant_bras(p,c),.03); d=sm(d,jambe(p,c),.03)
    return d
