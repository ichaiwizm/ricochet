"""Établi de la maison muette : volumes, tournages, moulures, étoffes, papiers. Mètres, z en haut.

Chaque sommet porte la valeur vraie de sa matière (couleur) et l'encre : matière, souplesse, force du trait, pièce.
"""
from contextlib import contextmanager
from dataclasses import dataclass, replace
from math import cos, pi, radians, sin, tau
import json
from pathlib import Path
from random import Random
import zlib
import numpy as np

# Numéros de matière du format Encre. L'étoffe prend le numéro du chaume : fibre mate, sans reflet.
PIERRE, BOIS, TUILE, PLATRE, PAPIER, FEUILLE, METAL, TERRE, EAU, ETOFFE, LAMPE, NEIGE, GLACE, VERRE = range(14)
A = np.asarray


@dataclass(frozen=True)
class Mat:
    ton: str
    nature: int
    trait: int = 80      # force du trait et du grain, 0 à 255
    ecart: float = .05   # écart de valeur d'une pièce à l'autre

    def __mul__(self, k):
        return replace(self, ton=''.join('%02x' % int(np.clip(round(c*k), 0, 255)) for c in rgb(self.ton)))

    def lie(self):
        return replace(self, ecart=0.)


def rgb(t):
    return A(list(bytes.fromhex(t)), float) if isinstance(t, str) else A(t, float)


def unite(v):
    v = A(v, float)
    return v/np.maximum(1e-12, np.linalg.norm(v, axis=-1, keepdims=True))


def rot(z=0, x=0, y=0):
    a, b, c = radians(z), radians(x), radians(y)
    return (A([[cos(a), -sin(a), 0], [sin(a), cos(a), 0], [0, 0, 1]])
            @ A([[1, 0, 0], [0, cos(b), -sin(b)], [0, sin(b), cos(b)]])
            @ A([[cos(c), 0, sin(c)], [0, 1, 0], [-sin(c), 0, cos(c)]]))


def base(z, aide=(0, 0, 1)):
    """Colonnes x, y, z d'un repère dont z suit le vecteur donné."""
    z = unite(z)
    aide = A(aide, float)
    if abs(z @ unite(aide)) > .98:
        aide = A([0., 1., 0.]) if abs(z[1]) < .9 else A([1., 0., 0.])
    x = unite(np.cross(aide, z))
    return np.column_stack((x, np.cross(z, x), z))


def grille(n, m, ferme_n=False, ferme_m=False):
    """Faces d'une nappe de m rangs de n points."""
    j, i = np.mgrid[:m if ferme_m else m-1, :n if ferme_n else n-1].reshape(2, -1)
    a, b = j*n+i, j*n+(i+1) % n
    c, d = ((j+1) % m)*n+(i+1) % n, ((j+1) % m)*n+i
    return np.concatenate((np.stack((a, b, c), 1), np.stack((a, c, d), 1)))


def bruit(p, pas, graine=0):
    """Bruit de valeur lissé, de -1 à 1, pour des points de dimension quelconque."""
    p = np.atleast_2d(A(p, float))/pas+graine*7.31
    i = np.floor(p).astype(np.int64)
    t = p-i
    t = t*t*(3-2*t)
    r = np.zeros(len(p))
    d = p.shape[1]
    for k in range(1 << d):
        bits = A([(k >> b) & 1 for b in range(d)])
        h = ((i+bits) @ A([73856093, 19349663, 83492791][:d]) + graine*2654435) & 0x7fffffff
        h = ((h ^ (h >> 13))*1274126177) & 0x7fffffff
        h = ((h ^ (h >> 16))*1911520717) & 0x7fffffff
        r += np.prod(np.where(bits, t, 1-t), axis=1)*((h % 65536)/32767.5-1)
    return r


def aire(c):
    c = A(c, float)
    x, y = c.T
    return .5*np.sum(x*np.roll(y, -1)-np.roll(x, -1)*y)


def oreilles(c):
    c = A(c, float)
    s = list(range(len(c)))
    f = []

    def croix(o, a, b):
        return (a[0]-o[0])*(b[1]-o[1])-(a[1]-o[1])*(b[0]-o[0])
    while len(s) > 3:
        for k in range(len(s)):
            a, b, d = s[k-1], s[k], s[(k+1) % len(s)]
            if croix(c[a], c[b], c[d]) <= 1e-13:
                continue
            q = c[[i for i in s if i not in (a, b, d)]].T
            if np.any((croix(c[a], c[b], q) >= -1e-13) & (croix(c[b], c[d], q) >= -1e-13) & (croix(c[d], c[a], q) >= -1e-13)):
                continue
            f.append((a, b, d))
            s.pop(k)
            break
        else:
            s.pop(0)
    return A(f+[s])


def lisser(p, f, angle):
    """Normales par coin : on moyenne les faces voisines dont l'angle reste sous le pli."""
    cle = np.round(p/2e-5).astype(np.int64)
    _, idv = np.unique(cle, axis=0, return_inverse=True)
    idv = idv.reshape(-1)[f]
    q = p[f]
    n = np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])
    u = unite(n)
    coins = idv.reshape(-1)
    face = np.repeat(np.arange(len(f)), 3)
    o = np.argsort(coins, kind='stable')
    s = coins[o]
    debut = np.flatnonzero(np.r_[True, s[1:] != s[:-1]])
    nb = np.diff(np.r_[debut, len(s)])
    parc = np.repeat(nb, nb)
    dep = np.repeat(debut, nb)
    a = np.repeat(np.arange(len(s)), parc)
    b = np.repeat(dep, parc)+np.arange(parc.sum())-np.repeat(np.cumsum(parc)-parc, parc)
    fa, fb = face[o[a]], face[o[b]]
    garde = np.einsum('ij,ij->i', u[fa], u[fb]) > cos(radians(angle))
    r = np.zeros((len(s), 3))
    for k in range(3):
        r[:, k] = np.bincount(o[a[garde]], weights=n[fb[garde], k], minlength=len(s))
    r = unite(r)
    mauvais = np.linalg.norm(r, axis=1) < .5
    r[mauvais] = u[face[mauvais]]
    return r


class Forme:
    def __init__(self, cle, nom, poses=None):
        self.cle, self.nom = cle, nom
        self.poses = [[0, 0, 0, 0, 1]] if poses is None else [list(p)+[1]*(5-len(p)) for p in poses]
        self.o, self.R = np.zeros(3), np.eye(3)
        self.lots, self.obstacles, self.lumieres = [], [], []
        self.piece = zlib.crc32(cle.encode()) % 251
        self.r = Random(zlib.crc32(cle.encode()))
        self.triangles = 0

    @contextmanager
    def repere(self, o=(0, 0, 0), z=0, x=0, y=0, M=None):
        garde = self.o, self.R
        self.o = self.o+self.R @ A(o, float)
        self.R = self.R @ (rot(z, x, y) if M is None else M)
        try:
            yield self
        finally:
            self.o, self.R = garde

    def ajouter(self, p, f, mat, pli=38, teinte=None, piece=None):
        """`teinte` : multiplicateur (n,) ou couleurs (n, 3), par sommet."""
        p, f = A(p, float).reshape(-1, 3), A(f, int).reshape(-1, 3)
        q = p[f]
        bon = np.linalg.norm(np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0]), axis=1) > 1e-11
        f = f[bon]
        if not len(f):
            return
        n = lisser(p, f, pli)
        self.piece = (self.piece+1) % 251
        k = 1+self.r.uniform(-mat.ecart, mat.ecart)
        c = np.broadcast_to(rgb(mat.ton), p.shape).copy()
        if teinte is not None:
            teinte = A(teinte, float)
            c = teinte.reshape(-1, 3) if teinte.size == 3*len(p) else c*teinte.reshape(-1, 1)
        c = np.clip(c*k, 0, 255)
        i = f.reshape(-1)
        v = np.column_stack((np.round(p[i], 6), np.round(n, 3), np.round(c[i])))
        v, inv = np.unique(v, axis=0, return_inverse=True)
        self.lots.append((v[:, :3] @ self.R.T+self.o, unite(v[:, 3:6]) @ self.R.T, v[:, 6:9],
                          (mat.nature, 0, mat.trait, self.piece if piece is None else piece % 251),
                          inv.reshape(-1, 3)))
        self.triangles += len(f)

    # ---- volumes
    def boite(self, c, t, mat, b=.002, **k):
        """Centre et tailles, arêtes abattues de b."""
        h = A(t, float)/2
        b = min(b, .45*2*h.min())
        coins = A([[x, y, z] for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)], float)
        if b <= 0:
            f = [[0, 2, 3], [0, 3, 1], [4, 5, 7], [4, 7, 6], [0, 1, 5], [0, 5, 4], [2, 6, 7], [2, 7, 3], [0, 4, 6], [0, 6, 2], [1, 3, 7], [1, 7, 5]]
            self.ajouter(coins*h+c, f, mat, 10, **k)
            return
        p = (coins[:, None]*(h-b+np.eye(3)*b)).reshape(-1, 3)
        f = []
        for a in range(3):
            u, v = (a+1) % 3, (a+2) % 3
            for s in (-1, 1):
                i = np.flatnonzero(coins[:, a] == s)
                ang = np.arctan2(coins[i, v], coins[i, u])
                i = i[np.argsort(ang)]*3+a
                f += [[i[0], i[1], i[2]], [i[0], i[2], i[3]]]
            for i in np.flatnonzero(coins[:, a] < 0):
                j = i+(1 << a)
                f += [[3*i+u, 3*i+v, 3*j+v], [3*i+u, 3*j+v, 3*j+u]]
        f += np.arange(24).reshape(-1, 3).tolist()
        f = A(f)
        q = p[f]
        retour = np.einsum('ij,ij->i', q.mean(1), np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])) < 0
        f[retour] = f[retour][:, ::-1]
        self.ajouter(p+c, f, mat, 30 if b < .012 else 50, **k)

    def bloc(self, x0, x1, y0, y1, z0, z1, mat, b=.002, **k):
        self.boite(((x0+x1)/2, (y0+y1)/2, (z0+z1)/2), (abs(x1-x0), abs(y1-y0), abs(z1-z0)), mat, b, **k)

    def poutre(self, a, b, l, e, mat, arete=.002, haut=(0, 0, 1), **k):
        a, b = A(a, float), A(b, float)
        with self.repere((a+b)/2, M=base(b-a, haut)):
            self.boite((0, 0, 0), (l, e, np.linalg.norm(b-a)), mat, arete, **k)

    def prisme(self, contour, z0, z1, mat, pli=30, b=0., **k):
        """Un contour plan (x, y) levé de z0 à z1, bord haut abattu de b."""
        c = A(contour, float)
        if aire(c) < 0:
            c = c[::-1]
        n = len(c)
        rangs = [(c, z0), (c, z1)]
        if b:
            d = unite(np.roll(c, -1, 0)-c)
            e = unite(d+np.roll(d, 1, 0))
            nor = np.column_stack((-e[:, 1], e[:, 0]))
            k2 = np.maximum(.5, np.einsum('ij,ij->i', nor, np.column_stack((-d[:, 1], d[:, 0]))))
            c2 = c+nor*(b/k2)[:, None]
            rangs = [(c, z0), (c, z1-b), (c2, z1)]
        p = np.concatenate([np.column_stack((q, np.full(n, z))) for q, z in rangs])
        t = oreilles(c)
        f = np.concatenate((grille(n, len(rangs), True), t[:, ::-1], t+n*(len(rangs)-1)))
        self.ajouter(p, f, mat, pli, **k)

    def tour(self, profil, mat, n=20, c=(0, 0, 0), axe=None, pli=32, arc=tau, **k):
        """Profil (rayon, hauteur) tourné du bas vers le haut autour de z, ou de `axe`."""
        r, z = A(profil, float).T
        a = np.arange(n)*tau/n
        p = np.stack((r[:, None]*np.cos(a), r[:, None]*np.sin(a), np.broadcast_to(z[:, None], (len(r), n))), -1).reshape(-1, 3)
        with self.repere(c, M=np.eye(3) if axe is None else base(axe)):
            self.ajouter(p, grille(n, len(r), True), mat, pli, **k)

    def cyl(self, a, b, r, mat, n=14, r2=None, bi=.001, **k):
        a, b = A(a, float), A(b, float)
        h = np.linalg.norm(b-a)
        r2 = r if r2 is None else r2
        bi = min(bi, r*.4, r2*.4, h*.4)
        self.tour([(0, 0), (r-bi, 0), (r, bi), (r2, h-bi), (r2-bi, h), (0, h)], mat, n, a, b-a, **k)

    def tube(self, chemin, r, mat, n=8, ferme=False, pli=60, **k):
        p = A(chemin, float)
        m = len(p)
        if ferme:
            t = unite(np.roll(p, -1, 0)-np.roll(p, 1, 0))
        else:
            t = unite(np.gradient(p, axis=0)) if m > 2 else unite(np.repeat([p[1]-p[0]], 2, 0))
        u = np.empty_like(p)
        u[0] = base(t[0])[:, 0]
        for i in range(1, m):
            u[i] = unite(u[i-1]-t[i]*(t[i] @ u[i-1]))
        if ferme:
            d = u[-1]-t[0]*(t[0] @ u[-1])
            tw = np.arctan2(np.cross(u[0], unite(d)) @ t[0], u[0] @ unite(d))
            a = -tw*np.arange(m)/m
            u = u*np.cos(a)[:, None]+np.cross(t, u)*np.sin(a)[:, None]
        v = np.cross(t, u)
        a = np.arange(n)*tau/n
        r = np.broadcast_to(A(r, float), (m,))
        q = p[:, None]+r[:, None, None]*(np.cos(a)[None, :, None]*u[:, None]+np.sin(a)[None, :, None]*v[:, None])
        q = q.reshape(-1, 3)
        f = grille(n, m, True, ferme)
        if not ferme:
            q = np.vstack((q, p[0], p[-1]))
            i = np.arange(n)
            j = (i+1) % n
            f = np.concatenate((f, np.stack((i*0+n*m, j, i), 1), np.stack((i*0+n*m+1, i+n*(m-1), j+n*(m-1)), 1)))
        self.ajouter(q, f, mat, pli, **k)

    def anneau(self, c, R, r, mat, n=24, m=8, axe=(0, 0, 1), **k):
        a = np.arange(n)*tau/n
        with self.repere(c, M=base(axe)):
            self.tube(np.column_stack((R*np.cos(a), R*np.sin(a), a*0)), r, mat, m, True, **k)

    def boule(self, c, r, mat, n=16, m=10, **k):
        r = np.broadcast_to(A(r, float), (3,))
        b = np.linspace(-pi/2, pi/2, m+1)
        a = np.arange(n)*tau/n
        p = np.stack((np.cos(b)[:, None]*np.cos(a), np.cos(b)[:, None]*np.sin(a), np.broadcast_to(np.sin(b)[:, None], (m+1, n))), -1)
        self.ajouter(p.reshape(-1, 3)*r+c, grille(n, m+1, True), mat, 60, **k)

    def moulure(self, profil, chemin, mat, normale=(0, 0, 1), ferme=False, pli=32, **k):
        """Un profil (écart, hauteur) glissé le long d'une ligne brisée, avec coupes d'onglet.
        L'écart va vers la gauche du chemin vu depuis `normale`, la hauteur suit `normale`."""
        c, s = A(chemin, float), A(profil, float)
        w = unite(normale)
        m = len(c)
        d = unite((np.roll(c, -1, 0)-c) if ferme else np.diff(c, axis=0))
        g = np.cross(w, d)
        ecart = np.empty_like(c)
        for i in range(m):
            if ferme or 0 < i < m-1:
                a, b = g[i-1], g[i % len(g)]
                e = unite(a+b)
                ecart[i] = e/max(.2, e @ a)
            else:
                ecart[i] = g[0] if i == 0 else g[-1]
        p = c[:, None]+s[None, :, :1]*ecart[:, None]+s[None, :, 1:]*w
        n = len(s)
        f = grille(n, m, True, ferme)
        if not ferme:
            t = oreilles(s if aire(s) > 0 else s[::-1])
            t = t if aire(s) > 0 else n-1-t
            f = np.concatenate((f, t if aire(s) < 0 else t[:, ::-1], (t[:, ::-1] if aire(s) < 0 else t)+n*(m-1)))
        p = p.reshape(-1, 3)
        # Orienter vers l'extérieur du profil.
        q = p[f]
        vol = np.einsum('ij,ij->i', q[:, 0]-p.mean(0), np.cross(q[:, 1]-p.mean(0), q[:, 2]-p.mean(0))).sum()
        if vol < 0:
            f = f[:, ::-1]
        self.ajouter(p, f, mat, pli, **k)

    def nappe(self, p, mat, ep=0., pli=60, double=True, **k):
        """Une grille (m, n, 3). Avec épaisseur, le dessous et le bord sont fermés."""
        p = A(p, float)
        m, n = p.shape[:2]
        q = p.reshape(-1, 3)
        f = grille(n, m)
        if ep:
            nor = np.zeros_like(q)
            cr = np.cross(q[f[:, 1]]-q[f[:, 0]], q[f[:, 2]]-q[f[:, 0]])
            for i in range(3):
                np.add.at(nor, f[:, i], cr)
            bas = q-unite(nor)*ep
            t = np.arange(n*m).reshape(m, n)
            bord = np.concatenate((t[0], t[1:, -1], t[-1, -2::-1], t[-2:0:-1, 0]))
            i, j = bord, np.roll(bord, -1)
            N = n*m
            f = np.concatenate((f, f[:, ::-1]+N, np.stack((i, i+N, j+N), 1), np.stack((i, j+N, j), 1)))
            q = np.vstack((q, bas))
            for cle in ('teinte',):
                if k.get(cle) is not None:
                    v = A(k[cle], float)
                    k[cle] = np.concatenate((v.reshape(N, -1),)*2)
            if ep < 0:
                f = f[:, ::-1]
        self.ajouter(q, f, mat, pli, **k)

    def coussin(self, c, t, mat, puissance=3.2, n=20, m=12, creux=.0, graine=0, **k):
        """Un rembourrage : bords pleins, faces bombées, légers plis."""
        a = np.arange(n)*tau/n
        b = np.linspace(-pi/2, pi/2, m+1)
        s = lambda x: np.sign(x)*np.abs(x)**(2/puissance)
        p = np.stack((s(np.cos(b))[:, None]*s(np.cos(a)), s(np.cos(b))[:, None]*s(np.sin(a)),
                      np.broadcast_to((np.sign(np.sin(b))*np.abs(np.sin(b))**.8)[:, None], (m+1, n))), -1).reshape(-1, 3)
        h = A(t, float)/2
        d = p*h
        rayon = np.hypot(p[:, 0], p[:, 1])
        d[:, 2] -= creux*np.maximum(0, 1-rayon**2)*(p[:, 2] > 0)
        d *= 1+.025*bruit(d, .09, graine+3)[:, None]
        self.ajouter(d+c, grille(n, m+1, True), mat, 70, **k)

    def planches(self, x0, x1, y0, y1, z, ep, mat, larg=.12, long=0., sens='x', jeu=.002, b=.0015, graine=1):
        """Des lames posées, bouts décalés, chacune à sa valeur et à sa hauteur."""
        r = Random(graine)
        L0, L1, l0, l1 = (x0, x1, y0, y1) if sens == 'x' else (y0, y1, x0, x1)
        n = max(1, round((l1-l0)/larg))
        for i in range(n):
            a, c = l0+(l1-l0)*i/n+jeu/2, l0+(l1-l0)*(i+1)/n-jeu/2
            u = L0
            coupe = L0+(r.uniform(.2, 1)*long if long else 1e9)
            while u < L1-1e-6:
                v = min(L1, coupe)
                if L1-v < .12:
                    v = L1
                dz = r.uniform(-.0008, .0008)
                t = 1+r.uniform(-.11, .11)
                bb = (u+jeu/2, v-jeu/2, a, c) if sens == 'x' else (a, c, u+jeu/2, v-jeu/2)
                self.bloc(*bb, z-ep, z+dz, mat*t, b)
                u, coupe = v, v+(long*r.uniform(.8, 1.2) if long else 1e9)

    # ---- fiche
    def obstacle(self, x0, x1, y0, y1, z0=0., z1=1., a=0.):
        """Dans le repère courant, tourné seulement autour de z."""
        self.obstacles.append((x0, x1, y0, y1, z0, z1, self.o.copy(), self.R.copy()))

    def tableaux(self, cache=None):
        """`cache` (points, normales des triangles) dit lesquels personne ne peut voir : ils ne partent pas."""
        p, n, c, e, f, k = [], [], [], [], [], 0
        for a, b, col, enc, tri in self.lots:
            tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 2] != tri[:, 0])]
            if cache:
                q = a[tri]
                tri = tri[~cache(q, unite(np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])))]
            if not len(tri):
                continue
            sert, i = np.unique(tri, return_inverse=True)
            a, b, col, tri = a[sert], b[sert], col[sert], i.reshape(-1, 3)
            p.append(a), n.append(b), c.append(np.column_stack((col, np.zeros(len(a)))))
            e.append(np.broadcast_to(enc, (len(a), 4)))
            f.append(tri+k)
            k += len(a)
        return dict(position=np.concatenate(p).astype('f4'), normale=np.concatenate(n).astype('f4'),
                    couleur=np.concatenate(c).astype('u1'), encre=np.concatenate(e).astype('u1'),
                    indices=np.concatenate(f).astype('u4'))


class Lots:
    """Les formes par lot. Le décalage du monde s'applique ici, une seule fois."""
    def __init__(self, decalage):
        self.d, self.formes = decalage, {}

    def forme(self, lot, cle, nom, poses=None):
        k = (lot, cle)
        if k in self.formes:
            raise ValueError(f'forme répétée {k}')
        self.formes[k] = f = Forme(cle, nom, poses)
        return f

    def envers(self):
        """Les volumes fermés dont les faces regardent vers l'intérieur."""
        mal = {}
        for k, f in self.formes.items():
            for p, _, _, _, t in f.lots:
                _, i = np.unique(np.round(p/2e-5).astype(np.int64), axis=0, return_inverse=True)
                q = i.reshape(-1)[t]
                e = np.concatenate((q[:, :2], q[:, 1:], q[:, [2, 0]]))
                n = int(q.max())+1
                a, b = np.sort(e[:, 0]*n+e[:, 1]), np.sort(e[:, 1]*n+e[:, 0])
                if len(a) != len(b) or np.any(a != b) or len(np.unique(a)) != len(a):
                    continue
                o = p.mean(0)
                if np.einsum('ij,ij->', p[t[:, 0]]-o, np.cross(p[t[:, 1]]-o, p[t[:, 2]]-o)) < -1e-12:
                    mal[k] = mal.get(k, 0)+1
        return mal

    def ecrire(self, dossier):
        dossier = Path(dossier)
        fiches, total = {}, 0
        for (lot, cle), f in self.formes.items():
            if not f.lots:
                continue
            (dossier/lot).mkdir(parents=True, exist_ok=True)
            # Dessous des sols, des tapis et des meubles posés à plat.
            cache = None
            if lot == 'sols':
                cache = lambda q, n: n[:, 2] < -.9
            elif lot not in ('mobile', 'dehors', 'facade'):
                cache = lambda q, n: (n[:, 2] < -.9) & (q[:, :, 2].max(1) < .02) & (q[:, :, 2].min(1) > -.1)
            t = f.tableaux(cache)
            np.savez(dossier/lot/(cle+'.npz'), **t)
            f.triangles = len(t['indices'])
            poses = [[x+self.d[0], y+self.d[1], z, a, s] for x, y, z, a, s in f.poses]
            fiche = dict(nom=f.nom, poses=poses)
            if f.obstacles and lot != 'mobile':
                # Un obstacle tourné dans la forme devient sa boîte alignée, le rangement ne tourne que les poses.
                obs = []
                for x0, x1, y0, y1, z0, z1, o, R in f.obstacles:
                    q = A([[x, y, z] for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]) @ R.T+o
                    a, b = q.min(0), q.max(0)
                    obs.append([float(v) for v in (a[0], b[0], a[1], b[1], a[2], b[2])])
                fiche['obstacles'] = obs
            if f.lumieres:
                fiche['lumieres'] = f.lumieres
            fiches.setdefault(lot, {})[cle] = fiche
            total += f.triangles*len(poses)
        for lot, d in fiches.items():
            (dossier/lot/'actif.json').write_text(json.dumps(d, ensure_ascii=False, indent=1))
        return total
