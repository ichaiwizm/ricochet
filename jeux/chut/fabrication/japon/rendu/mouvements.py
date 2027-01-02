"""Lecture des mouvements. Le serveur et le Mac exécutent le même Encre.h."""
import ctypes as ct
from functools import lru_cache
import math
from pathlib import Path
import tempfile
import subprocess
import numpy as np

ICI = Path(__file__).resolve().parent

@lru_cache(maxsize=1)
def calcul():
    so = ICI / 'libmouvements.so'
    if so.exists():
        lib = ct.CDLL(str(so))
    else:
        atelier = ICI / '.atelier'
        atelier.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=atelier) as d:
            so = Path(d) / 'libmouvements.so'
            subprocess.run(['c++','-std=c++17','-O3','-fPIC','-shared',str(ICI/'mouvements.cpp'),
                            '-o',str(so)],check=True)
            lib = ct.CDLL(str(so))
    ptr = ct.c_void_p
    lib.instant.argtypes = [ptr,ct.c_uint,ptr,ct.c_double,ct.c_float,ptr]
    lib.deplacer.argtypes = [ptr,ct.c_uint,ptr,ptr,ptr,ptr]
    lib.instant.restype = lib.deplacer.restype = None
    return lib

def vecteur(v):
    a = np.asarray(v,dtype='f8')
    if a.shape!=(3,) or not np.isfinite(a).all():
        raise ValueError(f'point ou axe incorrect {v}')
    return a

def commandes(mouvements, premier_point=0, tete=None):
    """Trois float4 par opération. Les points des trajets sont contigus, en mètres."""
    liste, points = [], []
    nage = False
    for i, g in enumerate(mouvements):
        typ = g['type']
        phase = g.get('phase',0.)
        periode = g.get('duree' if typ=='trajet' else 'periode',1.)
        if not math.isfinite(periode) or periode<=0:
            raise ValueError(f'{typ} — durée non positive')
        omega = 1./periode
        a, b = [0.]*4, [0.]*4
        if typ in ('tourne','balance'):
            axe = vecteur(g['axe'])
            if np.linalg.norm(axe)<1e-10:
                raise ValueError('axe de rotation nul')
            a[:3] = vecteur(g['centre'])
            b[:3] = axe/np.linalg.norm(axe)
            cle = ([1,g['tours_minute']/60,phase,0] if typ=='tourne' else
                   [2,omega,phase,math.radians(g['degres'])])
        elif typ=='flotte':
            cle = [3,omega,phase,0]
            a[:2] = [g['hauteur'],math.radians(g['roulis'])]
        elif typ=='nage':
            if nage or g['longueur']<=0: raise ValueError('nage multiple ou longueur non positive')
            nage = True
            cle = [4,omega,phase,0]
            a[:3] = [g['amplitude'],1./g['longueur'],g.get('tete',tete if tete is not None else g['longueur']*.5)]
        elif typ=='trajet':
            if i+1!=len(mouvements): raise ValueError('le trajet dans le monde se place en dernier')
            ligne = [vecteur(p) for p in g['points']]
            boucle = bool(g.get('boucle',True))
            if boucle and len(ligne)>2 and np.linalg.norm(ligne[-1]-ligne[0])<1e-6:
                ligne.pop()
            if len(ligne)<2: raise ValueError('un trajet a besoin de deux points au moins')
            cle = [5,omega,g.get('decalage',phase),0]
            a = [premier_point+len(points),len(ligne),boucle,g.get('oriente',True)]
            b[0] = g.get('incline',False)
            points.extend([*p,0] for p in ligne)
        else:
            raise ValueError(f'mouvement inconnu {typ}')
        liste.append([*cle,*a,*b])
    liste = np.asarray(liste,'f4').reshape(-1,12)
    points = np.asarray(points,'f4').reshape(-1,4)
    if not np.isfinite(liste).all() or not np.isfinite(points).all():
        raise ValueError('mouvement non fini')
    return liste,points

def instant(liste,points,t,echelle=1.):
    cadre=np.empty((7,4),'f4')
    calcul().instant(liste.ctypes.data,len(liste),points.ctypes.data,t,echelle,cadre.ctypes.data)
    return cadre

def deplacer(cadre,p,n=None):
    p=np.ascontiguousarray(p,'f4').reshape(-1,3)
    q=np.empty_like(p)
    if n is not None:
        n=np.ascontiguousarray(n,'f4').reshape(p.shape)
        v=np.empty_like(n)
    calcul().deplacer(cadre.ctypes.data,len(p),p.ctypes.data,q.ctypes.data,
                      None if n is None else n.ctypes.data,None if n is None else v.ctypes.data)
    return q if n is None else (q,v)

def etendue(liste,points,mini,maxi,echelle):
    """Enveloppe indépendante du temps pour un cadrage qui ne pompe pas."""
    bas,haut=mini.astype('f8'),maxi.astype('f8')
    if len(liste)>8:
        # Des gestes articulés comportent parfois des centaines de rotations.
        # Le rayon reste inchangé autour du même pivot. Faire tourner la boîte
        # après chaque terme ferait grandir ses coins sans aucune borne.
        centre=(bas+haut)*.5
        rayon=np.linalg.norm(haut-centre)
        for i,g in enumerate(liste):
            if g[0]==5: break
            if g[0] in (1,2,3):
                pivot=g[4:7] if g[0]!=3 else np.zeros(3)
                rayon+=np.linalg.norm(centre-pivot)
                centre=pivot
            if g[0] in (3,4): rayon+=abs(g[4])
        if rayon>max(8.,4.*np.linalg.norm(haut-bas)):
            # Des rotations minuscules autour d'axes éloignés peuvent décrire
            # une translation de quelques centimètres. Borner le déplacement
            # du centre de la boule par son arc, pas la distance aux pivots.
            centre=(bas+haut)*.5
            rayon=np.linalg.norm(haut-centre)
            for h in liste:
                if h[0]==5: break
                if h[0] in (1,2,3):
                    pivot=h[4:7] if h[0]!=3 else np.zeros(3)
                    axe=h[8:11].astype('f8') if h[0]!=3 else np.array([1.,0.,0.])
                    axe/=np.linalg.norm(axe)
                    bras=centre-pivot
                    radial=bras-axe*np.dot(bras,axe)
                    arc=math.pi/2 if h[0]==1 else min(math.pi/2,abs(h[3] if h[0]==2 else h[5]))
                    centre=centre-radial*(1.-math.cos(arc))
                    rayon+=np.linalg.norm(radial)*math.sin(arc)
                if h[0] in (3,4): rayon+=abs(h[4])
        bas,haut=centre-rayon,centre+rayon
        liste=liste[i:] if g[0]==5 else []
    for ligne in liste:
        typ=int(ligne[0])
        if typ in (1,2,3):
            centre=ligne[4:7] if typ!=3 else np.zeros(3)
            axe=ligne[8:11] if typ!=3 else np.array([1.,0.,0.])
            # Enveloppe d'un arc. On conserve les axes que la rotation ne change pas.
            sommets=np.array([[x,y,z] for x in (bas[0],haut[0]) for y in (bas[1],haut[1]) for z in (bas[2],haut[2])])
            bras=sommets-centre
            fixe=np.outer(bras@axe,axe)
            u=bras-fixe
            v=np.cross(axe,u)
            if typ==1:
                r=np.hypot(u,v)
                bas=centre+(fixe-r).min(0)
                haut=centre+(fixe+r).max(0)
            else:
                angle=min(math.pi,abs(ligne[3] if typ==2 else ligne[5]))
                delta=abs(u)*(1.-math.cos(angle))+abs(v)*math.sin(min(angle,math.pi/2))
                bas=(sommets-delta).min(0)
                haut=(sommets+delta).max(0)
                if typ==3:
                    bas[2]-=abs(ligne[4])
                    haut[2]+=abs(ligne[4])
        elif typ==4:
            bas[1]-=abs(ligne[4])
            haut[1]+=abs(ligne[4])
        elif typ==5:
            if ligne[7]:
                r=np.linalg.norm(np.maximum(abs(bas),abs(haut))[:3 if ligne[8] else 2])
                bas[:3 if ligne[8] else 2]=-r
                haut[:3 if ligne[8] else 2]=r
            # Les cubiques sont dans l'enveloppe de leurs contrôles de Bézier.
            q=points[:,:3].astype('f8')
            voisins=np.roll(q,-1,0)-np.roll(q,1,0)
            if not ligne[6]:
                voisins[0]=q[1]-q[0]
                voisins[-1]=q[-1]-q[-2]
            bas+=(q-abs(voisins)/6).min(0)/echelle
            haut+=(q+abs(voisins)/6).max(0)/echelle
    return bas,haut

def section(p,indices,teintes,encres,demi):
    """Les triangles des deux côtés d'une coupe aboutissent au même plan."""
    import ctypes as ct
    debut=p[:,:2].min(0)
    fin=p[:,:2].max(0)
    plans=[(axe,sens) for axe in (0,1) for sens in (-1,1) if debut[axe]<demi*sens<=fin[axe]]
    if not plans: return
    points=np.zeros(len(p),dtype=[('p','3f4'),('n','u4'),('c','4u1'),('e','4u1')])
    points['p'],points['c'],points['e']=p,teintes,encres
    fonc=calcul().section
    ptr=ct.c_void_p
    fonc.argtypes=[ptr,ptr,ct.c_uint,ct.c_float,ct.c_int,ct.c_int,ct.POINTER(ptr)]
    fonc.restype=ct.c_uint
    for axe,sens in plans:
        x=ptr()
        n=fonc(points.ctypes.data,indices.ctypes.data,indices.size,demi,axe,sens,ct.byref(x))
        if not n: continue
        brut=np.frombuffer(ct.string_at(x,n*24),dtype=points.dtype)
        s=np.zeros(n,dtype=[('p','3f4'),('n','3f4'),('c','4u1'),('e','4u1')])
        s['p'],s['c'],s['e']=brut['p'],brut['c'],brut['e']
        s['n'][:,axe]=sens
        yield s
