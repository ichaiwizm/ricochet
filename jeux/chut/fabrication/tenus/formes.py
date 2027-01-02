"""Volumes de base des objets tenus. Millimètres pendant la fabrication, mètres à l'écriture."""
import numpy as np

CHAIR, ONGLE, MANTEAU, DOUBLURE, CHEMISE, TOLE, BAKELITE, NICKEL, REFLECTEUR, VERRE, AMPOULE, PORCELAINE, LAITON, FER, FIL, PAPIER, CORDON = range(32, 49)
TON = {CHAIR: (222, 190, 166), ONGLE: (236, 212, 194), MANTEAU: (82, 77, 83), DOUBLURE: (22, 20, 24), CHEMISE: (236, 231, 219),
       TOLE: (112, 122, 110), BAKELITE: (46, 30, 25), NICKEL: (198, 196, 186), REFLECTEUR: (240, 238, 228), VERRE: (206, 216, 214),
       AMPOULE: (255, 240, 204), PORCELAINE: (240, 238, 230), LAITON: (190, 152, 82), FER: (104, 100, 100), FIL: (158, 60, 52),
       PAPIER: (232, 222, 196), CORDON: (120, 84, 58)}


def unite(v):
    v = np.asarray(v, float); return v/np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def lisse(t, a=0., b=1.):
    t = np.clip((t-a)/(b-a), 0, 1); return t*t*(3-2*t)


def rot(axe, deg):
    x, y, z = unite(axe); c, s = np.cos(np.deg2rad(deg)), np.sin(np.deg2rad(deg)); k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3)+s*k+(1-c)*k@k


class Forme:
    """Points, triangles, et par triangle : matière, partie, couleur. `axe` par point : la hachure tourne autour de lui."""
    def __init__(self, p, t, mat, partie=1, axe=(0, 1, 0), ton=None, w=None, angle=34.):
        self.p, self.t = np.asarray(p, float).reshape(-1, 3), np.asarray(t, int).reshape(-1, 3)
        n, m = len(self.p), len(self.t)
        self.mat = np.full(m, mat) if np.isscalar(mat) else np.asarray(mat)
        self.partie = np.full(m, partie) if np.isscalar(partie) else np.asarray(partie)
        c = np.array(ton if ton is not None else TON[int(self.mat[0])], float) if np.isscalar(mat) or ton is not None else np.array([TON[int(k)] for k in self.mat], float)
        self.ton = np.broadcast_to(c, (m, 3)).copy()
        self.axe = np.broadcast_to(np.asarray(axe, float), (n, 3)).copy()
        self.angle = np.full(m, float(angle))
        self.w = np.zeros(n, int) if w is None else w              # un os, ou une matrice de poids

    def bouger(self, R=np.eye(3), d=(0, 0, 0)):
        R = np.asarray(R, float); self.p = self.p@R.T+np.asarray(d, float); self.axe = self.axe@R.T
        if np.linalg.det(R) < 0: self.t = self.t[:, ::-1]
        return self

    def os(self, k): self.w = np.full(len(self.p), k); return self


def reunir(*formes):
    l = []
    for f in formes: l += f if isinstance(f, (list, tuple)) else [f]
    r = Forme.__new__(Forme); d = np.cumsum([0]+[len(f.p) for f in l])
    r.p, r.axe = np.vstack([f.p for f in l]), np.vstack([f.axe for f in l])
    r.t = np.vstack([f.t+k for f, k in zip(l, d)])
    for c in ("mat", "partie", "angle"): setattr(r, c, np.concatenate([getattr(f, c) for f in l]))
    r.ton = np.vstack([f.ton for f in l])
    if any(np.ndim(f.w) == 2 for f in l):
        m = max(f.w.shape[1] if np.ndim(f.w) == 2 else f.w.max()+1 for f in l)
        def plein(w):
            if np.ndim(w) == 2: return np.pad(w, ((0, 0), (0, m-w.shape[1])))
            z = np.zeros((len(w), m)); z[np.arange(len(w)), w] = 1; return z
        r.w = np.vstack([plein(f.w) for f in l])
    else: r.w = np.concatenate([f.w for f in l])
    return r


def grille(g, ferme=True, bouts=(False, False)):
    """Anneaux (k, n, 3) reliés ; faces dehors si l'anneau tourne dans le sens direct autour de l'avancée."""
    k, n = g.shape[:2]; i = np.arange(k*n).reshape(k, n)
    a, b = i[:-1], i[1:]
    if ferme: a2, b2 = np.roll(a, -1, 1), np.roll(b, -1, 1)
    else: a, a2, b, b2 = a[:, :-1], a[:, 1:], b[:, :-1], b[:, 1:]
    t = [np.stack([a, a2, b2], -1).reshape(-1, 3), np.stack([a, b2, b], -1).reshape(-1, 3)]
    p = [g.reshape(-1, 3)]; c = k*n
    for bout, rang, sens in ((bouts[0], i[0], -1), (bouts[1], i[-1], 1)):
        if bout:
            p.append(p[0][rang].mean(0)[None]); s = np.stack([rang, np.roll(rang, -1), np.full(n, c)], 1); t.append(s if sens > 0 else s[:, ::-1]); c += 1
    p, t = np.vstack(p), np.vstack(t); q = p[t]
    return p, t[np.linalg.norm(np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0]), axis=1) > 1e-9]


def adoucir(points, r, n=4, ferme=False):
    """Chaque coin d'une ligne brisée devient un arc de rayon `r` (ou un rayon par coin)."""
    q = np.asarray(points, float); m = len(q); r = np.broadcast_to(r, m); s = []
    for i in range(m):
        if not ferme and i in (0, m-1): s.append(q[i][None]); continue
        a, b, c = q[i-1], q[i], q[(i+1) % m]; u, v = a-b, c-b; lu, lv = np.linalg.norm(u), np.linalg.norm(v); u, v = u/lu, v/lv
        an = np.arccos(np.clip(u@v, -1, 1))
        if r[i] <= 0 or an > 3.10: s.append(b[None]); continue
        d = min(r[i]/np.tan(an/2), .49*lu, .49*lv); f = np.linspace(0, 1, n+1)[:, None]
        s.append((1-f)**2*(b+u*d)+2*f*(1-f)*b+f**2*(b+v*d))
    return np.vstack(s)


def tour(profil, mat, axe=(0, 1, 0), centre=(0, 0, 0), n=48, r=0., **k):
    """Profil (rayon, hauteur) parcouru de bas en haut par le dehors."""
    q = adoucir(profil, r) if np.any(np.asarray(r) > 0) else np.asarray(profil, float)
    a = unite(axe); u = unite(np.cross(a, [0, 0, 1] if abs(a[2]) < .9 else [1, 0, 0])); v = np.cross(a, u)
    th = np.arange(n)*2*np.pi/n
    g = np.asarray(centre, float)+q[:, None, 1:]*a+q[:, None, :1]*(np.cos(th)[None, :, None]*u+np.sin(th)[None, :, None]*v)
    p, t = grille(g); return Forme(p, t, mat, axe=a, **k)


def section(n, e=2.):
    th = np.arange(n)*2*np.pi/n; c, s = np.cos(th), np.sin(th)
    return np.stack([np.sign(c)*np.abs(c)**(2/e), np.sign(s)*np.abs(s)**(2/e)], 1)


def balayage(chemin, rx, ry, mat, n=24, e=2., haut=(0, 0, 1), bouts=(True, True), **k):
    """Une section passée le long d'un chemin. rx suit haut × avancée, ry suit haut."""
    c = np.asarray(chemin, float); m = len(c); d = unite(np.gradient(c, axis=0)); rx, ry = np.broadcast_to(rx, m), np.broadcast_to(ry, m)
    h = np.asarray(haut, float); g = []; s = section(n, e)
    for i in range(m):
        h = unite(h-d[i]*(h@d[i])); x = np.cross(h, d[i]); g.append(c[i]+s[:, :1]*rx[i]*x+s[:, 1:]*ry[i]*h)
    p, t = grille(np.array(g), bouts=bouts); a = np.vstack([np.repeat(d, n, 0)]+[d[j][None] for j, b in ((0, bouts[0]), (-1, bouts[1])) if b])
    return Forme(p, t, mat, axe=a, **k)


def oreilles(q):
    """Triangule un contour simple, sens direct."""
    i = list(range(len(q))); t = []
    def aire(a, b, c): return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
    while len(i) > 3:
        best = None
        for k in range(len(i)):
            a, b, c = i[k-1], i[k], i[(k+1) % len(i)]; s = aire(q[a], q[b], q[c])
            if s <= 1e-9: continue
            r = [j for j in i if j not in (a, b, c)]; z = q[r]
            if len(z) and np.any((aire(q[a], q[b], z.T) >= -1e-9) & (aire(q[b], q[c], z.T) >= -1e-9) & (aire(q[c], q[a], z.T) >= -1e-9)): continue
            l = max(np.linalg.norm(q[a]-q[c]), 1e-9); f = s/l**2
            if best is None or f > best[0]: best = (f, k, (a, b, c))
        if best is None: i.pop(0); continue
        t.append(best[2]); i.pop(best[1])
    return np.array(t+[tuple(i)])


def plaque(contour, e, mat, biseau=.4, **k):
    """Contour (x, y) sens direct, épaisseur centrée sur z, arêtes abattues."""
    q = np.asarray(contour, float); d = unite(np.roll(q, -1, 0)-q); nn = np.stack([d[:, 1], -d[:, 0]], 1); v = unite(nn+np.roll(nn, 1, 0))
    v = v/np.maximum((v*nn).sum(1, keepdims=True), .5); f = q-v*biseau; n = len(q); h = e/2
    def z(a, b): return np.column_stack([a, np.full(n, b)])
    g = np.stack([z(f, -h), z(q, -h+biseau), z(q, h-biseau), z(f, h)]); p, t = grille(g); o = oreilles(f)
    return Forme(p, np.vstack([t, o[:, ::-1], o+3*n]), mat, **{"axe": (0, 0, 1), "angle": 25, **k})


def boite(x, y, z, mat, biseau=.8, coin=0., **k):
    q = np.array([[-x/2, -y/2], [x/2, -y/2], [x/2, y/2], [-x/2, y/2]])
    return plaque(adoucir(q, coin, 5, True) if coin else q, z, mat, biseau, **k)


def bande(chemin, large, e, mat, r=0., **k):
    """Une tôle pliée : chemin (y, z), largeur sur x, le bord adouci. `large` : un nombre ou un par point du chemin."""
    c = adoucir(chemin, r, 6) if r else np.asarray(chemin, float)
    large = np.interp(np.linspace(0, 1, len(c)), np.linspace(0, 1, np.size(large)), np.atleast_1d(large))
    d = unite(np.gradient(c, axis=0)); u = np.stack([-d[:, 1], d[:, 0]], 1); b = min(.5, e*.3); g = []
    for (y, z), (uy, uz), l in zip(c, u, large):
        s = [(-l/2, -e/2+b), (-l/2+b, -e/2), (l/2-b, -e/2), (l/2, -e/2+b), (l/2, e/2-b), (l/2-b, e/2), (-l/2+b, e/2), (-l/2, e/2-b)]
        g.append([(x, y+uy*h, z+uz*h) for x, h in s])
    g = np.array(g)
    p, t = grille(g, bouts=(True, True)); f = Forme(p, t, mat, axe=(1, 0, 0), **k)
    q = f.p[f.t]; vol = np.einsum("ij,ij->i", q[:, 0], np.cross(q[:, 1], q[:, 2])).sum()
    if vol < 0: f.t = f.t[:, ::-1]
    return f


def vis(centre, axe, r, mat=NICKEL, fente=30., **k):
    """Une tête bombée et sa fente."""
    a = unite(axe); f = tour([(r, 0), (r, .35*r), (.75*r, .62*r), (.35*r, .74*r), (0, .78*r)], mat, a, centre, 16, **k)
    u = unite(np.cross(a, [0, 1, 0] if abs(a[1]) < .9 else [1, 0, 0])); v = np.cross(a, u); R = np.stack([u, v, a], 1)@rot([0, 0, 1], fente)
    s = boite(1.15*r, .26*r, .16*r, DOUBLURE, .02, partie=k.get("partie", 1)).bouger(R, np.asarray(centre)+a*.72*r)
    return [f, s]


def normales_faces(f):
    q = f.p[f.t]; return np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])


def ecrire(f, n_impose=None):
    """Points séparés aux arêtes vives et aux changements de matière : positions, normales, axes, attributs, poids, triangles."""
    F = normales_faces(f); U = unite(F); m = len(f.t)
    _, soude = np.unique(np.round(f.p, 3), axis=0, return_inverse=True); soude = soude.ravel()
    coin = soude[f.t].ravel(); face = np.repeat(np.arange(m), 3); ordre = np.argsort(coin, kind="stable"); N = np.zeros((3*m, 3))
    debut = np.flatnonzero(np.r_[True, np.diff(coin[ordre]) != 0]); fin = np.r_[debut[1:], len(ordre)]
    for a, b in zip(debut, fin):
        o = ordre[a:b]; g = face[o]; c = np.cos(np.deg2rad(np.minimum(f.angle[g][:, None], f.angle[g][None])))
        ok = (U[g]@U[g].T > c) & (f.mat[g][:, None] == f.mat[g][None]); N[o] = ok@F[g]
    N = unite(N)
    if n_impose is not None:
        k = f.t.ravel(); z = np.linalg.norm(n_impose[k], axis=1) > .5; N[z] = n_impose[k][z]
    cle = np.column_stack([f.t.ravel(), np.round(N*400).astype(int), f.mat[face], f.partie[face], np.round(f.ton[face]).astype(int)])
    _, premier, inv = np.unique(cle, axis=0, return_index=True, return_inverse=True)
    k = f.t.ravel()[premier]; g = face[premier]
    return dict(p=f.p[k], n=N[premier], axe=f.axe[k], mat=f.mat[g], partie=f.partie[g], ton=f.ton[g], w=f.w[k], t=inv.ravel().reshape(-1, 3))
