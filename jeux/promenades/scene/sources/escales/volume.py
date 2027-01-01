"""Formes d'atelier en mètres. Chaque pièce transporte sa propre teinte et ses normales."""
from dataclasses import dataclass
import json
from math import cos, sin, pi, tau
from pathlib import Path
import numpy as np

X = np.array([1., 0., 0.])
Y = np.array([0., 1., 0.])
Z = np.array([0., 0., 1.])
ORIGINE = [0, 0, 0, 0, 1]


def couleur(c, gain=1):
    if isinstance(c, str):
        c = list(bytes.fromhex(c.removeprefix('#')))
    return np.clip(np.asarray(c, float) * gain, 0, 255)


def unite(v):
    v = np.asarray(v, float)
    return v / np.maximum(1e-10, np.linalg.norm(v, axis=-1, keepdims=True))


def axes(n):
    w = unite(n)
    u = unite(np.cross(Y if abs(w[1]) < .9 else Z, w))
    return np.array([u, np.cross(w, u), w])


def rotation(a, n=Z):
    """Les vecteurs lignes se multiplient à droite par la matrice."""
    u, v, w = unite(n)
    return (np.identity(3) * cos(a) + (1-cos(a))*np.outer([u, v, w], [u, v, w]) +
            sin(a)*np.array([[0, w, -v], [-w, 0, u], [v, -u, 0]]))


def repere(a, b, plat=Z):
    axe = unite(np.subtract(b, a))
    if abs(np.dot(axe, plat)) > .999:
        plat = -Y
    autre = unite(np.cross(plat, axe))
    return np.array([axe, autre, np.cross(axe, autre)])


def arc(r, a, b, n=24, centre=(0, 0, 0), axe=Z):
    t = np.linspace(a, b, n+1)
    return centre + r*np.column_stack((np.cos(t), np.sin(t))) @ axes(axe)[:2]


def bezier(points, n=18):
    p = np.array(points, float)[None]
    t = np.linspace(0, 1, n+1)[:, None, None]
    while p.shape[1] > 1:
        p = (1-t)*p[:, :-1] + t*p[:, 1:]
    return p[:, 0]


def grille(n, m, ferme=False, boucle=False):
    """Deux triangles par case. Première tangente en colonne, seconde en ligne."""
    y, x = np.indices((m if boucle else m-1, n if ferme else n-1)).reshape(2, -1)
    xx, yy = (x+1) % n, (y+1) % m
    a, b, c, d = x+n*y, xx+n*y, xx+n*yy, x+n*yy
    return np.stack((a, b, c, c, d, a), axis=-1).reshape(-1, 3)


@dataclass(frozen=True)
class Matiere:
    ton: object
    nature: int = 0
    trait: int = 83
    pluie: int = 0
    vent: int = 0

    def varier(self, k):
        return Matiere(couleur(self.ton, k), self.nature, self.trait, self.pluie, self.vent)


class Forme:
    def __init__(self, nom, poses=None, **fiche):
        self.fiche = dict(nom=nom, poses=[ORIGINE] if poses is None else poses, **fiche)
        self.p = []
        self.n = []
        self.c = []
        self.e = []
        self.f = []
        self.compte = 0
        self.piece = 0

    def noter(self, cle, *valeurs):
        self.fiche.setdefault(cle, []).append(list(valeurs))

    def obstacle(self, c, taille):
        a, b = np.asarray(c)-np.asarray(taille)/2, np.asarray(c)+np.asarray(taille)/2
        self.noter('obstacles', a[0], b[0], a[1], b[1], a[2], b[2])

    def ajouter(self, p, f, mat, normales=None, morceau=None, teinte=None):
        """Un maillage sans UV. Les dégradés éventuels sont portés par les sommets."""
        if not isinstance(mat, Matiere):
            mat = Matiere(mat)
        p = np.asarray(p, np.float32).reshape(-1, 3)
        f = np.asarray(f, np.int32).reshape(-1, 3)
        if normales is None:
            q = p[f]
            cr = np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])
            p = q.reshape(-1, 3)
            normales = np.repeat(unite(cr), 3, 0)
            f = np.arange(len(p), dtype=np.int32).reshape(-1, 3)
        if morceau is None:
            self.piece = (self.piece+1) % 253
            morceau = self.piece
        c = np.empty((len(p), 4), np.uint8)
        c[:, :3] = couleur(mat.ton) if teinte is None else couleur(teinte)
        c[:, 3] = mat.pluie
        e = np.empty_like(c)
        e[:] = (mat.nature, mat.vent, mat.trait, morceau)
        self.n.append(np.asarray(normales, np.float32).reshape(-1, 3))
        self.p.append(p)
        self.c.append(c)
        self.e.append(e)
        self.f.append(f+self.compte)
        self.compte += len(p)

    def bloc(self, centre, tailles, mat, b=0., R=None):
        """Bois taillé ou métal plié avec chanfreins en volume sur les douze arêtes."""
        h = np.asarray(tailles, float)/2
        if not np.all(h > 0):
            raise ValueError(f'Bloc sans volume {centre} {tailles}')
        b = min(b, .94*h.min())
        coins = np.array([[x, y, z] for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)])
        if b:
            # Trois points par coin. Faces, arêtes et pointes utilisent exactement les mêmes sommets.
            p = coins[:, None, :] * (h-b+np.identity(3)*b)
            p = p.reshape(-1, 3)
            f = []
            for a in range(3):
                for sens in (1, -1):
                    face = np.flatnonzero(coins[:, a] == sens)
                    i, j, k, l = face*3+a
                    f.extend([(i, j, l), (i, l, k)])
                c, d = (a+1) % 3, (a+2) % 3
                for i in np.flatnonzero(coins[:, a] < 0):
                    j = i+(1 << a)
                    f.extend([(3*i+c, 3*i+d, 3*j+d), (3*j+d, 3*j+c, 3*i+c)])
            f.extend(np.arange(24).reshape(-1, 3))
        else:
            p = coins*h
            f = [[0, 1, 3], [3, 2, 0], [4, 5, 7], [7, 6, 4], [0, 2, 6], [6, 4, 0],
                 [1, 3, 7], [7, 5, 1], [0, 4, 5], [5, 1, 0], [2, 6, 7], [7, 3, 2]]
        f = np.asarray(f)
        q = p[f]
        retour = np.einsum('ij,ij->i', q[:, 0], np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])) < 0
        f[retour] = f[retour, ::-1]
        self.ajouter(centre+(p if R is None else p @ R), f, mat)

    def poutre(self, a, b, largeur, epaisseur, mat, arete=0., plat=Z):
        self.bloc((np.add(a, b))*.5, [np.linalg.norm(np.subtract(a, b)), largeur, epaisseur],
                  mat, arete, repere(a, b, plat))

    def profil(self, c, profil, mat, axe=Z, n=32, fermer=False, angle=0.):
        """Une génératrice (rayon, hauteur) tournée autour de l'axe du bas vers le haut."""
        t = np.arange(n)*tau/n + angle
        u, v, w = axes(axe)
        radial = np.cos(t[:, None])*u+np.sin(t[:, None])*v
        p = np.asarray(profil, float)
        if fermer:
            p = np.vstack((p, p[0]))
        r, z = p.T
        dr, dz = np.diff(r), np.diff(z)
        q = r[:, None, None]*radial + z[:, None, None]*w
        normales = unite(dz[:, None, None]*radial-dr[:, None, None]*w)
        pts = np.stack((q[:-1], q[1:]), axis=1)
        f = (grille(n, 2, True)[None] + np.arange(len(dr))[:, None, None]*2*n).reshape(-1, 3)
        self.ajouter(pts+c, f, mat, np.repeat(normales[:, None], 2, axis=1))

    def cyl(self, a, b, rayon, mat, n=18, r2=None, biseau=0., angle=0.):
        w = np.subtract(b, a)
        h = np.linalg.norm(w)
        r2 = rayon if r2 is None else r2
        v = min(biseau, min(r2, rayon, h*.5)*.81)
        contour = [(0., 0.), (rayon-v, 0.)]
        if v:
            contour.extend([(rayon, v), (r2, h-v)])
        if r2 > 0:
            contour.extend([(r2-v, h), (0., h)])
        else:
            contour.append((0., h))
        self.profil(a, contour, mat, w, n, angle=angle)

    def anneau(self, c, r, tube, mat, axe=Z, n=48, sections=9):
        u, v, w = axes(axe)
        t = np.arange(n)[:, None]*tau/n
        s = np.arange(sections)[:, None, None]*tau/sections
        radial = np.cos(t)*u+np.sin(t)*v
        normales = np.cos(s)*radial+np.sin(s)*w
        self.ajouter(c+radial*r+tube*normales, grille(n, sections, True, True), mat, normales)

    def boule(self, c, rayons, mat, n=16, m=10, R=None):
        u = np.arange(n)*tau/n
        v = np.linspace(-pi/2, pi/2, m+1)[:, None]
        d = np.stack((np.cos(u)*np.cos(v), np.sin(u)*np.cos(v), np.broadcast_to(np.sin(v), (m+1, n))), axis=-1)
        p, normales = d*rayons, unite(d/np.asarray(rayons))
        if R is not None:
            p, normales = p@R, normales@R
        self.ajouter(c+p, grille(n, m+1, True), mat, normales)

    def fil(self, chemin, r, mat, n=8, bouts=True):
        """Transport parallèle le long du chemin, avec diamètre variable."""
        p = np.asarray(chemin, float)
        if len(p) == 2 and np.ndim(r) == 0:
            self.cyl(*p, r, mat, n)
            return
        t = unite(np.gradient(p, axis=0))
        u = np.empty_like(p)
        u[0] = axes(t[0])[0]
        for i in range(1, len(p)):
            u[i] = unite(u[i-1]-t[i]*np.dot(t[i], u[i-1]))
        v = np.cross(t, u)
        a = np.arange(n)[:, None]*tau/n
        normales = np.cos(a)*u[:, None]+np.sin(a)*v[:, None]
        q = p[:, None]+normales*np.broadcast_to(r, (len(p),))[:, None, None]
        f = grille(n, len(p), True)
        if bouts:
            k = np.arange(1, n-1)
            bas = np.column_stack((k*0, k+1, k))
            f = np.vstack((f, bas, (len(p)-1)*n+bas[:, ::-1]))
        self.ajouter(q, f, mat, normales)

    def exporter(self, fichier):
        p, n, c, e, f = (np.concatenate(a) for a in (self.p, self.n, self.c, self.e, self.f))
        if not (np.isfinite(p).all() and np.isfinite(n).all()):
            raise ValueError(f'Coordonnées invalides dans {fichier}')
        # Les pôles d'une sphère et les extrémités d'un profil ont un seul triangle utile.
        a, b, d = p[f].transpose(1, 0, 2)
        cr = np.cross(b-a, d-a)
        bon = np.einsum('ij,ij->i', cr, cr) > 1e-21
        f = f[bon]
        indices, inverse = np.unique(f, return_inverse=True)
        if not len(f) or np.any(np.linalg.norm(n[indices], axis=1) < .96):
            raise ValueError(f'Normales ou triangles manquants dans {fichier}')
        np.savez_compressed(fichier, position=p[indices], normale=n[indices], couleur=c[indices],
                            encre=e[indices], indices=inverse.reshape(-1, 3).astype('<u4'))
        return len(f)*len(self.fiche['poses'])


class Lot:
    def __init__(self):
        self.formes = {}

    def creer(self, cle, nom, poses=None, **fiche):
        if cle in self.formes:
            raise ValueError(cle)
        self.formes[cle] = f = Forme(nom, poses, **fiche)
        return f

    def enregistrer(self, dossier):
        dossier = Path(dossier)
        dossier.mkdir(exist_ok=True, parents=True)
        total = sum(v.exporter(dossier / (k+'.npz')) for k, v in self.formes.items())
        data = {k: v.fiche for k, v in self.formes.items()}
        (dossier / 'actif.json').write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n')
        print(f'{len(data)} formes originales et {total:,} triangles après placement')
