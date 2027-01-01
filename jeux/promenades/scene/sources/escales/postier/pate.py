"""Modelage de la poste de poche. Surfaces fermées, en mètres, Z vers le haut."""
from contextlib import contextmanager
from functools import lru_cache
import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator
from scipy.spatial.transform import Rotation

V = np.asarray
PI = np.pi
TAU = 2 * PI
sin, cos = np.sin, np.cos
BOIS, GRES, TOILE, METAL, ARGILE = 1, 3, 4, 6, 7


def unitaire(v):
    return v / np.maximum(1e-14, np.linalg.norm(v, axis=-1, keepdims=True))


def rgb(c):
    if isinstance(c, str):
        return np.array(tuple(bytes.fromhex(c)), float)
    return V(c, float)


def teinte(a, b, t):
    return rgb(a) + (rgb(b) - rgb(a)) * V(t)[..., None]


def apres(p, angles=(0, 0, 0), decalage=(0, 0, 0)):
    return V(p) @ Rotation.from_euler('xyz', angles, degrees=True).as_matrix().T + decalage


def courbe(points, n=20, boucle=False):
    """Distance le long du tracé pour épouser aussi les petits rayons."""
    p = V(points, float)
    if boucle:
        p = np.vstack([p, p[:1]])
    x = np.r_[0., np.linalg.norm(np.diff(p, axis=0), axis=1).cumsum()]
    return CubicSpline(x, p, bc_type='periodic' if boucle else 'natural')(
        np.linspace(0, x[-1], n, endpoint=not boucle))


def puissance(x, n):
    return np.sign(x) * np.abs(x)**n


@lru_cache(maxsize=256)
def grille(h, n, boucle):
    # Chaque ligne tourne autour d'un même axe. Jonction des deux extrémités
    # pour les anses fermées, sommet central à chaque bout dans les autres cas.
    a = np.arange(h*n if boucle else (h-1)*n)
    b = a + 1 - n*((a+1) % n == 0)
    c, d = (a+n) % (h*n), (b+n) % (h*n)
    f = [np.column_stack([a, b, c]), np.column_stack([b, d, c])]
    if not boucle:
        z = np.full(n, h*n)
        f += [np.column_stack([b[:n], a[:n], z]),
              np.column_stack([c[-n:], d[-n:], z+1])]
    return np.vstack(f)


def normales(p, tris):
    # Normales pondérées par angle, y compris au pied des galbes.
    a, b, c = p[tris].transpose(1, 0, 2)
    u, v, w = b-a, c-b, a-c
    f = unitaire(np.cross(u, v))
    n = np.zeros_like(p)
    u, v, w = map(unitaire, (u, v, w))
    for k, (l, r) in enumerate(((w, u), (u, v), (v, w))):
        angle = np.arccos(np.clip(-np.sum(l*r, axis=1), -1, 1))
        for j in range(3):
            n[:, j] += np.bincount(tris[:, k], f[:, j]*angle, len(p))
    return unitaire(n)


class Pate:
    """Un objet et ses pièces. Origine et couleurs définies avant la pose."""
    def __init__(self):
        self.base = np.eye(3)
        self.origine = np.zeros(3)
        self.morceaux = []
        self.nombre = 0

    @contextmanager
    def repere(self, origine=(0, 0, 0), angles=(0, 0, 0), taille=1):
        m, p = self.base, self.origine
        self.origine = p + m @ V(origine)
        self.base = m @ Rotation.from_euler('xyz', angles, degrees=True).as_matrix() * taille
        try:
            yield
        finally:
            self.base, self.origine = m, p

    def points(self, p):
        return V(p) @ self.base.T + self.origine

    def piece(self, p, f, couleur, mat=GRES, trait=10, n=None):
        p = V(p, float)
        f = V(f, int)
        c = rgb(couleur(p) if callable(couleur) else couleur)
        p = self.points(p)
        if n is not None:
            n = unitaire(n @ np.linalg.inv(self.base))
        # Une pièce est toujours un solide fermé. Le signe choisit le bon
        # sens, y compris dans les repères réfléchis des membres gauches.
        a, b, d = p[f].transpose(1, 0, 2)
        cr = np.cross(b-a, d-a)
        if np.sum((a-p[0])*cr) < 0:
            f = f[:, ::-1]
        if n is None:
            n = normales(p, f)
        couleurs = np.zeros((len(p), 4), np.uint8)
        couleurs[:, :3] = np.clip(np.round(c), 0, 255)
        encre = np.tile(np.array([mat, 0, trait, (len(self.morceaux) % 253)+1], np.uint8), (len(p), 1))
        self.morceaux.append((p.astype('f'), n.astype('f'), couleurs, encre, (f+self.nombre).astype('I')))
        self.nombre += len(p)

    def ecrire(self, fichier):
        champs = dict(zip(('position', 'normale', 'couleur', 'encre', 'indices'),
                          map(np.concatenate, zip(*self.morceaux))))
        np.savez(fichier, **champs)
        return len(champs['indices'])

    def peau(self, p, coul, mat=GRES, *, boucle=False, bouts=None, trait=10):
        p = V(p)
        h, n, _ = p.shape
        if not boucle:
            if bouts is None:
                bouts = p[[0, -1]].mean(axis=1)
            p = np.vstack([p.reshape(-1, 3), bouts])
        self.piece(p.reshape(-1, 3), grille(h, n, boucle), coul, mat, trait)

    def boule(self, centre, rayons, coul, mat=GRES, *, n=28, h=None, angles=(0, 0, 0),
              exposant=1, trait=10, modelage=None):
        v = np.linspace(-PI/2, PI/2, (h or n//2)+1)[1:-1, None]
        t = np.arange(n)*TAU/n
        u = puissance(cos(v), exposant)
        p = np.stack(np.broadcast_arrays(u*puissance(sin(t), exposant),
                                         -u*puissance(cos(t), exposant),
                                         puissance(sin(v), exposant)), axis=-1)
        bouts = V([[0, 0, -1.], [0, 0, 1.]])
        def placer(a):
            if modelage is not None:
                a = modelage(a)
            return apres(a*rayons, angles, centre)
        self.peau(placer(p), coul, mat, bouts=placer(bouts), trait=trait)

    def profil(self, sections, coul, mat=GRES, *, n=56, pas=1, exposant=1,
               boucle=False, deformation=None, trait=10):
        """Sections [z, rx, ry, décalage x, décalage y], du bas vers le haut."""
        r = V(sections, float)
        if pas > 1:
            r = PchipInterpolator(np.arange(len(r)), r)(np.linspace(0, len(r)-1, pas*(len(r)-1)+1))
        if r.shape[1] == 2:
            r = r[:, [0, 1, 1]]
        t = np.arange(n)*TAU/n
        x = puissance(sin(t), exposant)*r[:, 1, None]
        y = -puissance(cos(t), exposant)*r[:, 2, None]
        z = np.broadcast_to(r[:, 0, None], x.shape)
        if r.shape[1] == 5:
            x += r[:, 3, None]
            y += r[:, 4, None]
        p = np.stack([x, y, z], axis=-1)
        if deformation:
            p = deformation(p, t)
        self.peau(p, coul, mat, boucle=boucle, trait=trait)

    def cordon(self, points, r, coul, mat=GRES, *, n=10, pas=0, boucle=False,
               guide=None, plat=1, exposant=1, trait=8):
        """Section elliptique dans un repère transporté le long d'une courbe."""
        p = courbe(points, pas, boucle) if pas else V(points, float)
        if boucle:
            t = unitaire(np.roll(p, -1, 0)-np.roll(p, 1, 0))
        else:
            t = unitaire(np.gradient(p, axis=0))
        if guide is None:
            guide = np.eye(3)[np.argmin(np.max(np.abs(t), axis=0))]
        if callable(guide):
            guide = guide(p)
        a = unitaire(np.cross(guide, t))
        b = np.cross(t, a)
        u = np.arange(n)*TAU/n
        rayon = np.broadcast_to(r, (len(p),))
        largeur = rayon[:, None, None]*a[:, None, :]
        epaisseur = (rayon*plat)[:, None, None]*b[:, None, :]
        q = p[:, None, :] + (largeur*puissance(cos(u), exposant)[:, None]
                            + epaisseur*puissance(sin(u), exposant)[:, None])
        self.peau(q, coul, mat, boucle=boucle, trait=trait)

    def anneau(self, centre, rayons, fil, coul, mat=GRES, *, n=60, m=10,
               angles=(0, 0, 0), trait=8, plat=1):
        a = np.arange(n)*TAU/n
        p = np.column_stack([sin(a), -cos(a), np.zeros_like(a)])
        with self.repere(centre, angles):
            self.cordon(p*np.r_[np.broadcast_to(rayons, (2,)), 1], fil, coul, mat,
                        boucle=True, n=m, guide=[0, 0, 1], trait=trait, plat=plat)

    def boite(self, centre, cotes, bord, coul, mat=TOILE, *, sommet=None, n=4,
              angles=(0, 0, 0), trait=8, relief=None):
        """Bord arrondi dans le plan XY. Chanfrein plus petit sur la tranche."""
        demi = V(cotes)/2
        rayon = min(bord, *(demi[:2]*.995))
        e = min(rayon*.94 if sommet is None else sommet, demi[2]*.92, rayon*.96)
        a = np.linspace(0, PI/2, n+1)
        arc = np.concatenate([a+i*PI/2 for i in range(4)])
        t = np.stack([cos(arc), sin(arc)], axis=-1)
        coins = np.repeat(V([[1, 1], [-1, 1], [-1, -1], [1, -1]]), n+1, 0)
        base = (demi[:2]-rayon)*coins
        v = np.linspace(0, PI/2, min(n, 5)+1)[:, None, None]
        xy = base+(rayon-e+e*sin(v))*t
        z = np.broadcast_to(-demi[2]+e*(1-cos(v)), (*xy.shape[:2], 1))
        p = np.concatenate((xy, z), axis=2)
        p = np.concatenate([p, p[::-1]*[1, 1, -1]])
        if relief:
            p = relief(p)
        self.peau(apres(p, angles, centre), coul, mat, trait=trait)

    def facette(self, points, epaisseur, coul, mat=TOILE):
        """Carton rigide découpé en un polygone convexe et fermé sur sa tranche."""
        p = V(points)
        e = unitaire(np.cross(p[1]-p[0], p[2]-p[0]))*epaisseur/2
        # Doubler les sommets aux plis nets, tout en gardant les chants fermés.
        faces = [p+e, p[::-1]-e]
        faces += [V([q-e, r-e, r+e, q+e]) for q, r in zip(p, np.roll(p, -1, 0))]
        vs, fs, ns = [], [], []
        for f in faces:
            i = len(vs)
            ns += [unitaire(np.cross(f[1]-f[0], f[2]-f[0]))]*len(f)
            fs += [(i, i+j, i+j+1) for j in range(1, len(f)-1)]
            vs.extend(f)
        self.piece(vs, fs, coul, mat, n=V(ns))
