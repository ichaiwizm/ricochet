"""Lecture d'un objet, d'un lot ou d'un village, sans développer les instances."""
from pathlib import Path
import math
import os
import sys
import numpy as np
from bibliotheque import ORIGINE, inventaire, objets

JAPON = Path(os.environ['JAPON'])
sys.path.insert(0, str(JAPON))
import plan


def sources(chemin, local=False):
    """L'afficheur lit les mêmes définitions et les mêmes poses que le rangement."""
    for objet in objets(chemin, JAPON.name, local):
        yield objet.fichier, objet.fiche


def lire(fichier):
    with np.load(fichier, allow_pickle=False) as archive:
        forme = {cle: np.ascontiguousarray(archive[cle], dtype=type_)
                 for cle, type_ in [('position', 'f4'), ('normale', 'f4'), ('couleur', 'u1'),
                                    ('encre', 'u1'), ('indices', 'u4')]}
        forme['traits'] = np.ascontiguousarray(archive['traits'], 'f4').reshape(-1, 8) if 'traits' in archive else np.empty((0, 8), 'f4')
    n = len(forme['position'])
    for k, d in [('position', 3), ('normale', 3), ('couleur', 4), ('encre', 4), ('indices', 3)]:
        a = forme[k]
        if a.shape != (len(a) if k == 'indices' else n, d) or not np.isfinite(a).all():
            raise ValueError(f'{fichier} — {k} invalide, dimensions {a.shape}')
    if not n or not len(forme['indices']) or forme['indices'].max() >= n:
        raise ValueError(f'{fichier} — maillage vide ou indice hors sommets')
    return forme


def rotation(angle):
    a = math.radians(angle)
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def placer(points, pose):
    return np.asarray(points) @ rotation(pose[3]).T * pose[4] + pose[:3]


def coins(mini, maxi):
    return np.array([[x, y, z] for x in (mini[0], maxi[0])
                     for y in (mini[1], maxi[1]) for z in (mini[2], maxi[2])])


def unitaire(v):
    return v / np.linalg.norm(v)


def reperes():
    def oeil(x, y):
        return [x, y, plan.sol(x, y) + plan.OEIL]
    if hasattr(plan, 'REPERES'):
        vus={k: (oeil(*o), list(c)) for k, (o, c) in plan.REPERES.items()}
        if hasattr(plan,'CYCLE'):
            o=oeil(-7.,12.)
            vus['belvedere']=(o,[o[0]+6.,o[1]-8.,o[2]+3.2])
        return vus
    return {
        'ruelle': (oeil(-12, -11.1), [-3.6, -11.65, 2.71]),
        'boutique': (oeil(-8.1, -9.48), [-5.7, -13.1, 2.85]),
        'pont': (oeil(3.55, -11.25), [3.4, -4, 2.1]),
        'escalier': (oeil(-14.55, 1.45), [-14.45, 10.2, 9.2]),
        'sanctuaire': (oeil(-14.65, 11.6), [-16, 17, 9.65]),
        'cascade': (oeil(-7.6, 4.65), [-5.8, 8.15, 5.52]),
        'ponton': (oeil(-11.5, -22.85), [7.6, -16.7, 2.7]),
    }


def camera(points, args):
    aspect = args.largeur / args.hauteur
    centre = (points.min(0) + points.max(0)) / 2
    orientations = {'ensemble': 33, 'sud': 0, 'est': 90, 'nord': 180, 'ouest': -90, 'gros-plan': 31}
    perspective = bool(args.oeil or args.vue in reperes())
    if perspective:
        oeil, cible = reperes().get(args.vue, (centre, centre))
        oeil = np.asarray(args.oeil or oeil)
        cible = np.asarray(args.cible if args.cible else (centre if args.oeil else cible))
        avant = unitaire(cible - oeil)
    else:
        a = math.radians(args.azimut if args.azimut is not None else orientations[args.vue])
        e = math.radians(args.elevation if args.elevation is not None else
                         (30 if args.vue == 'ensemble' else 16))
        avant = np.array([-math.sin(a)*math.cos(e), math.cos(a)*math.cos(e), -math.sin(e)])
    if not np.isfinite(avant).all():
        raise ValueError('Le regard et la cible sont au même endroit')
    haut = [0, 0, 1] if abs(avant[2]) < .99999 else [0, 1, 0]
    droite = unitaire(np.cross(avant, haut))
    haut = np.cross(droite, avant)
    axes = np.stack((droite, haut, -avant))
    projection = np.zeros((4, 4))
    if perspective:
        pres, loin = args.pres, 320.
        h = math.tan(math.radians(args.champ) * .5)
        projection[2] = [0, 0, -(loin+pres)/(loin-pres), -2*loin*pres/(loin-pres)]
        projection[3, 2] = -1
    else:
        q = points @ axes.T
        bas, sommet = q.min(0), q.max(0)
        demi = (sommet - bas) * .5
        cible = np.array(args.cible) if args.cible else axes.T @ (.5*(bas+sommet))
        recul = max(2*demi[2]+2., 80.)
        oeil = cible - avant*recul
        h = max(demi[1], demi[0]/aspect) * 1.12 / (3. if args.vue == 'gros-plan' else 1.)
        if args.cadre:
            h = args.cadre * .5 / aspect
        projection[2, 2] = -1. / recul
        projection[2, 3] = -1.
        projection[3, 3] = 1.
    projection[0, 0], projection[1, 1] = 1/(h*aspect), 1/h
    vue = np.eye(4)
    vue[:3, :3], vue[:3, 3] = axes, -axes @ oeil
    return projection @ vue, oeil, avant, h * 2 / args.hauteur, perspective


def ruisseler(aretes):
    """Sources séparées, perles et minces filets. Le rang est stable pendant tout le vol."""
    for numero, bord in enumerate(aretes):
        a, b = np.reshape(bord, (2, 3))
        nombre = max(1, round(np.linalg.norm(b-a) / .205))
        rng = np.random.default_rng(1171 + numero)
        for k in range(nombre):
            taux = (k + rng.uniform(.12, .88)) / nombre
            x, y, z = (1-taux)*a + taux*b
            h = plan.sol(x, y)
            if h is None or h >= z-.1:
                h = min(z-.1, plan.Z_EAU)
            yield [x, y, z, rng.random(), x, y, h, rng.random()]

def fenetres(f,fiche):
    """Une nappe douce par baie allumée sans lumière explicite, même en miroir."""
    masque=f['encre'][:,0]==10
    if not masque.any(): return fiche
    points=f['position'][masque]
    pieces=f['encre'][masque,3]
    sources=fiche.get('lumieres',[])
    ajout=[]
    for k in np.unique(pieces):
        p=points[pieces==k]
        a,b=p.min(0),p.max(0)
        taille=np.sort(b-a)
        if taille[-2]<.19 or taille[-1]>4.7: continue
        x=(a+b)*.5
        if any(np.sum((l[:3]-x)**2)<.84 for l in sources): continue
        if any(np.sum((l[:3]-x)**2)<.78 for l in ajout): continue
        rayon=min(1.81,.68+.48*float(taille[-2]+taille[-1]))
        ajout.append([*map(float,x),rayon])
    return dict(fiche,lumieres=[*sources,*ajout]) if ajout else fiche
