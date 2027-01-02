"""Les mains : forme (gabarit CC0 de humains), os et demi-plis, prises ajustées au contact, manches.
Repère d'une main, mm : origine au poignet, x vers l'auriculaire à droite, y vers le dos, -z vers les doigts. La gauche est son miroir."""
import sys
from pathlib import Path
import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from humains import gabarit as G
from formes import *

ORIGINE = np.array([47., 845, 291]); C = np.array([[-1., 0, 0], [0, 0, 1], [0, 1, 0]])      # du patron à la main
PARENT = np.array(G.PARENT); PIVOTS = (G.PLAT[:, :3].reshape(15, 3)-ORIGINE)@C.T
BOUTS = (G.PLAT[:, 1:].reshape(15, 3)-ORIGINE)@C.T
SAC = G.Main()


def forme():
    m = G.main(nu=1., marque=1.55, vers=(47, 291), demi=(28.5, 20.5)); n, faces, _ = m["faces"][1]
    # Les tendons du gabarit, lissés dans leur longueur : une crête franche, sans perles
    q, T = m["p"], m["t"]; g = m["genre"]; zone = (lisse(G.normales(q, T)[:, 2], .1, .5)*lisse(q[:, 1], 771, 781)*(g < 0))[:, None]
    from scipy.sparse import coo_matrix, diags
    I = np.r_[T[:, 0], T[:, 1], T[:, 2]]; J = np.r_[T[:, 1], T[:, 2], T[:, 0]]; A = coo_matrix((np.ones(2*len(I)), (np.r_[I, J], np.r_[J, I])), (len(q),)*2).tocsr(); A.data[:] = 1; A = diags(1/np.asarray(A.sum(1)).ravel())@A
    for _ in range(14): q = q+zone*.7*(A@q-q)
    # Les articulations : un doigt se resserre entre deux jointures ; dessus, trois rides ; dessous, un pli net
    n0 = unite(G.normales(q, T)@C.T); x = (q-ORIGINE)@C.T; d = np.zeros(len(q))
    for i in range(5):
        k0 = 3*i; f0 = (g == i)*1.; f = f0
        for _ in range(7): f = np.minimum(f0, A@f)      # rien ne casse à la racine du doigt
        dehors = np.array([0, 1., 0]) if i < 4 else -unite(C@np.array([-.75, 0, -.66]))
        for j in range(3):
            u = unite(BOUTS[k0+j]-PIVOTS[k0+j]); L = np.linalg.norm(BOUTS[k0+j]-PIVOTS[k0+j]); a = (x-PIVOTS[k0+j])@u; dos = n0@unite(dehors-u*(dehors@u)); dessus, dessous = lisse(dos, .15, .7), lisse(-dos, .1, .6)
            if j: d += f*(.75*np.exp(-(a/5.5)**2)-dessus*.75*sum(np.exp(-((a-o)/.85)**2) for o in (-3.1, 0, 3.1))-dessous*(1.5 if i < 4 else .5)*np.exp(-(a/1.2)**2))
            elif i < 4: d -= f*dessous*1.1*np.exp(-((a-16)/1.3)**2)
            h = a/L; d -= f*(.95 if j < 2 else .35)*lisse(h, .2, .42)*lisse(-h, -.8, -.58)*(1-.4*dessus)
    q = q+(n0@C)*d[:, None]; m["p"] = q
    t = np.vstack([faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]])
    N = G.normales(m["p"], m["t"])[:n]@C.T; p = (m["p"][:n]-ORIGINE)@C.T; W = m["W"][:n]
    t = t[p[t][:, :, 2].min(1) < 44]; q = p[t]; vol = np.einsum("ij,ij->i", q[:, 0], np.cross(q[:, 1], q[:, 2])).sum()
    if vol < 0: t = t[:, ::-1]
    f = normales_faces(Forme(p, t, CHAIR)); s = np.zeros_like(p)
    for i in t.T: np.add.at(s, i, f)
    if (s*N).sum() < 0: N = -N
    os = np.vstack([[0, 0, 1.], unite(PIVOTS-BOUTS)]); axe = unite(W@os)
    # Entre deux phalanges, un os qui fait la moitié du pli : la peau garde son épaisseur au creux du doigt.
    w = np.zeros((n, 31)); w[:, :16] = W
    for k in range(15):
        a = PARENT[k]+1; r = np.minimum(w[:, a], w[:, k+1]); w[:, a] -= r; w[:, k+1] -= r; w[:, 16+k] += 2*r
    f = Forme(p, t, np.where(m["ongle"][:n][t].min(1) > 0, ONGLE, CHAIR), 1, axe=axe, w=w, angle=180)
    d = m["genre"][:n][t].max(1); f.partie = np.where(d >= 0, 2+d, 1)
    return f, N, m["genre"][:n]


def locales(a):
    """Vingt et un angles (humains/gabarit.py) en quinze rotations dans le repère de la main."""
    a = np.asarray(a, float); r = []
    for k in range(15):
        i, j = divmod(k, 3)
        if i < 4:
            f = a[4*i:4*i+4]; q = G.tourne([0, 0, 1], f[1])@G.tourne([1, 0, 0], f[0]) if j == 0 else G.tourne([1, 0, 0], f[1+j])
        else: f = a[16:]; q = Rotation.from_rotvec(np.deg2rad(f[:3])).as_matrix() if j == 0 else G.tourne(SAC.plie[j-1], f[2+j])
        r.append(C@q@C.T)
    return np.array(r)


def palette(r):
    """31 matrices (R, T) : la main, les phalanges, les demi-plis."""
    R, T = np.zeros((31, 3, 3)), np.zeros((31, 3)); R[0] = np.eye(3); demi = Rotation.from_rotvec(Rotation.from_matrix(r).as_rotvec()/2).as_matrix()
    for k in range(15):
        A, b, c = R[PARENT[k]+1], T[PARENT[k]+1], PIVOTS[k]
        for i, q in ((k+1, r[k]), (k+16, demi[k])): R[i] = A@q; T[i] = A@c+b-R[i]@c
    return R, T


def poser(p, w, r):
    R, T = palette(r); return np.einsum("nk,nkj->nj", w, np.einsum("kij,nj->nki", R, p)+T)


# MARK: les solides que la main serre, mm, distance signée
def capsule(a, b, r, e=1.):
    a, b = np.array(a, float), np.array(b, float)
    def d(q):
        u = b-a; t = np.clip((q-a)@u/(u@u), 0, 1)[:, None]; return (np.linalg.norm(q-a-t*u, axis=1)-r)*e
    return d


def boite_sd(centre, demi, r=1., R=np.eye(3)):
    c, h = np.array(centre, float), np.array(demi, float)-r
    def d(q):
        k = np.abs((q-c)@R)-h; return np.linalg.norm(np.maximum(k, 0), axis=1)+np.minimum(k.max(1), 0)-r
    return d


def cylindre(centre, axe, r, demi, e=1.5):
    c, a = np.array(centre, float), unite(axe)
    def d(q):
        v = q-c; h = v@a; k = np.stack([np.linalg.norm(v-h[:, None]*a, axis=1)-r+e, np.abs(h)-demi+e], 1); return np.linalg.norm(np.maximum(k, 0), axis=1)+np.minimum(k.max(1), 0)-e
    return d


def ovale(centre, R, rx, rz, demi):
    """Poignée : section elliptique, axe y du repère R."""
    c = np.array(centre, float)
    def d(q):
        v = (q-c)@R; k = np.sqrt((v[:, 0]/rx)**2+(v[:, 2]/rz)**2); lat = (k-1)*np.minimum(rx, rz)*(1+.0*k); h = np.abs(v[:, 1])-demi
        return np.where(h > 0, np.hypot(np.maximum(lat, 0), h), np.maximum(lat, h))
    return d


def union(*f): return lambda q: np.min([g(q) for g in f], 0)


BAS = np.r_[np.tile([-18., -10, -2, -2], 4), [-55, -30, -50, -25, -15]]; HAUT = np.r_[np.tile([92., 16, 105, 72], 4), [45, 75, 50, 55, 75]]


class Prise:
    """Ajuste la main sur un solide : la peau s'arrête à sa surface, les pulpes choisies la touchent."""
    def __init__(self, f, genre):
        i = np.unique(np.r_[np.arange(0, 3498, 2), np.random.default_rng(2).choice(len(f.p), 1500, False)]); self.p, self.w, self.g = f.p[i], f.w[i], genre[i]
        n = np.zeros_like(f.p); k = normales_faces(f)
        for c in f.t.T: np.add.at(n, c, k)
        n = unite(n)[i]; dom = np.argmax(self.w[:, :16]+np.pad(self.w[:, 16:]*.5, ((0, 0), (1, 0))), 1)-1; self.pulpe = []
        for k in range(15):
            u = unite(BOUTS[k]-PIVOTS[k]); vers = np.array([0, -1., 0]) if k < 12 else unite(C@np.array([-.75, 0, -.66])); vers = unite(vers-u*(vers@u))
            h = (self.p-PIVOTS[k])@u/np.linalg.norm(BOUTS[k]-PIVOTS[k]); self.pulpe.append(np.flatnonzero((dom == k) & (n@vers > .72) & (h > .25) & (h < .9)))
        self.paume = np.flatnonzero((dom < 0) & (n[:, 1] < -.6) & (self.p[:, 2] < -30))

    def ajuster(self, sd, R0, t0, depart, touche, paume=0., bouge=(12, 12, 12), tourne=.35, garde=.012, cibles=(), pouce_sd=None):
        """`touche` : {phalange: poids}. `cibles` : (phalange, point de l'objet, poids). `pouce_sd` : le solide vu du pouce, quand l'objet est trop mince pour dire de quel côté est un doigt. Rend (R, t) de la main vers l'objet, et les angles."""
        if pouce_sd: autres, au_pouce, bord = sd, self.g == 4, self.g < 0; sd = lambda o: np.where(au_pouce, pouce_sd(o), np.where(bord, np.maximum(autres(o), pouce_sd(o)), autres(o)))
        d0 = np.asarray(depart, float); ech = np.r_[np.full(3, 20.), np.full(3, 60.), np.ones(21)]
        lo = np.r_[-np.array(bouge, float), [-tourne]*3, BAS]; hi = np.r_[np.array(bouge, float), [tourne]*3, HAUT]; lo[:3] /= 1; dep = np.clip(np.r_[np.zeros(6), d0], lo+1e-6, hi-1e-6)
        seg = [(self.g == g) for g in range(5)]
        def place(v): return Rotation.from_rotvec(v[3:6]).as_matrix()@R0, np.asarray(t0, float)+v[:3]
        def cout(v):
            R, t = place(v); r = locales(v[6:]); q = poser(self.p, self.w, r); o = q@R.T+t; d = sd(o); e = [np.minimum(d+.5, 0)*1.6]
            for k, w in touche.items(): x = d[self.pulpe[k]]; e.append([w*4*np.partition(np.abs(x), 4)[:5].mean(), w*1.2*np.abs(x).mean()])
            if paume: x = d[self.paume]; e.append([paume*4*np.sort(np.abs(x))[:60].mean()])
            for k, c, w in cibles: e.append(w*(o[self.pulpe[k]].mean(0)-c)*.5)
            RR, TT = palette(r)                          # le pouce passe devant les doigts, pas dedans
            pouce = q[seg[4]]
            for k in (6, 7, 8, 9, 10, 11):
                a, b = RR[k+1]@PIVOTS[k]+TT[k+1], RR[k+1]@BOUTS[k]+TT[k+1]; e.append(np.minimum(capsule(a, b, 7.6 if k % 3 < 2 else 6.8)(pouce), 0)*.8)
            f = v[6:22].reshape(4, 4); e += [(f[:, 3]-.62*f[:, 2])*.05, np.diff(f[:, 0])*.03, np.diff(f[:, 2])*.03, (v[6:]-d0)*garde*np.r_[np.ones(16), 2*np.ones(5)], v[:3]*.02, v[3:6]*1.]
            return np.concatenate([np.atleast_1d(x).ravel() for x in e])
        s = least_squares(cout, dep, bounds=(lo, hi), x_scale=np.r_[[4.]*3, [.1]*3, [12.]*21], max_nfev=70)
        v = s.x; R, t = place(v); o = poser(self.p, self.w, locales(v[6:]))@R.T+t; d = sd(o)
        print(f"   dans la matière {max(0, -d.min()):.1f} mm, {int((d < -1).sum())} points ; pulpes " + " ".join(f"{k}:{np.partition(d[self.pulpe[k]], 3)[3]:.1f}" for k in touche), flush=True)
        return R, t, v[6:]


COUTURES = (.8, 3.7)                                    # angles autour du bras, du dos vers l'auriculaire


def manche(gauche):
    """Drap de laine : revers, couture, deux boutons, plis qui tournent autour du bras. Poignet de chemise dessous.
    La droite traverse l'image quand la main travaille : plus étroite, à plis larges et bas, elle laisse voir la main."""
    n, z = 160, np.r_[np.linspace(15, 24, 7), np.linspace(26.5, 440, 170)]; th = np.arange(n)*2*np.pi/n; Z, TH = np.meshgrid(z, th, indexing="ij")
    rx, ry = (np.interp(z, [15, 90, 200, 330, 440], v) for v in (([44, 45, 51, 56, 62], [37, 39, 46, 52, 58]) if gauche else ([41, 40, 42, 45, 48], [34, 34, 37.5, 41.5, 45])))
    def arete(x): x = np.abs((x+.5) % 1-.5)*2; return np.clip(1.17-np.sqrt(x*x+.03), 0, 1)**1.15                                     # une crête vive entre deux creux larges
    h = np.zeros_like(Z); s = 1 if not gauche else -1
    PLIS = ((72, 22, 26, 4.5, .4, 1.3), (84, -26, 24, 4.2, 3.4, 1.2), (100, -34, 32, 7., 1.4, 1.5), (118, 30, 30, 6.5, 4.6, 1.4), (138, 36, 36, 8.5, 0., 1.5), (160, -34, 36, 8., 3., 1.5), (184, -40, 40, 10, 1.0, 1.6), (208, 38, 40, 10, 4.2, 1.6), (238, 44, 44, 11, .2, 1.7), (268, -40, 46, 12, 2.6, 1.7), (300, 40, 46, 12, 5., 1.8), (322, -52, 34, 13, .4, 1.5), (346, 50, 34, 13, 3.6, 1.6), (372, -44, 40, 12, 1.6, 1.7), (408, 40, 44, 11, 4.4, 1.7))
    if not gauche: PLIS = ((86, -22, 40, 2.6, 1.2, 1.5), (124, 26, 46, 3.2, 4.4, 1.5), (172, -30, 54, 4., 1.8, 1.6), (222, 30, 56, 4., 4.9, 1.7), (276, -34, 60, 5., 1., 1.7), (324, 38, 52, 5.5, 3.8, 1.6), (380, -36, 58, 5., 1.8, 1.7))
    for za, pente, la, am, cen, ou in PLIS:
        d = (TH-cen+np.pi) % (2*np.pi)-np.pi; u = (Z-za-pente*np.sin(d)*.9-6*np.sin(2*d+za))/la; h += 1.35*am*np.where(np.abs(u) < .5, arete(u), 0)*np.exp(-(d/ou)**4)
    h -= 2.2*lisse(Z, 40, 70)*np.cos(TH*3+Z*.02)**2
    h += (6 if gauche else 3)*lisse(Z, 56, 120)*(1-lisse(Z, 290, 340))*np.clip(-np.cos(TH), 0, 1)**2                                      # le drap pend sous le bras
    for c0 in COUTURES: d = (TH-c0+np.pi) % (2*np.pi)-np.pi; h += (Z > 54)*(1.1*np.exp(-((d-.07)/.05)**2)-1.5*np.exp(-(d/.03)**2))   # deux coutures, un bord rabattu
    h += 3.2*np.where(Z < 52, 1, 0); h -= 1.3*np.exp(-((Z-53.5)/1.5)**2)+.7*np.exp(-((Z-46)/.9)**2)                       # le revers et sa piqûre
    e = np.where(Z < 24, -3.2*(1-np.sqrt(np.clip(1-((24-Z)/9)**2, 0, 1))), 0)*.9
    cx, cy = np.sin(TH), np.cos(TH); g = np.stack([s*0+(rx[:, None]+h+e)*cx, (ry[:, None]+h+e)*cy, Z], -1)
    # Le fil du drap descend le long du bras et se couche, de trente degrés au plus, vers la crête des plis
    dz, dt = np.gradient(h, z, axis=0), (np.roll(h, -1, 1)-np.roll(h, 1, 1))/(4*np.pi/n)/((rx+ry)/2)[:, None]; tour_ = np.deg2rad(30)*np.sin(2*np.arctan2(-dz, dt))*lisse(np.hypot(dz, dt), .08, .5)
    fil = np.stack([np.sin(tour_)*np.cos(TH), -np.sin(tour_)*np.sin(TH), np.cos(tour_)], -1).reshape(-1, 3)
    p, t = grille(g); f = Forme(p, t, MANTEAU, 20, axe=fil, angle=42)
    q = f.p[f.t].mean(1); a = (np.arctan2(q[:, 0], q[:, 1])-COUTURES[0]) % (2*np.pi); f.partie = np.where(q[:, 2] < 53.5, 27, np.where(a < COUTURES[1]-COUTURES[0], 20, 26))
    if np.einsum("ij,ij->i", normales_faces(f), f.p[f.t].mean(1)*[1, 1, 0]).sum() < 0: f.t = f.t[:, ::-1]
    zi = np.r_[15, 15.6, 18, 30, 60]; ri = np.array([-3.4, -5.2, -6.4, -7, -8]); gi = np.stack([(np.interp(zi, z, rx)+1.6+ri)[:, None]*np.sin(th), (np.interp(zi, z, ry)+1.6+ri)[:, None]*np.cos(th), np.repeat(zi[:, None], n, 1)], -1); gi[0] = g[0]
    p, t = grille(gi); d = Forme(p, t, DOUBLURE, 21, axe=(0, 0, 1))
    if np.einsum("ij,ij->i", normales_faces(d), d.p[d.t].mean(1)*[1, 1, 0]).sum() > 0: d.t = d.t[:, ::-1]
    l = [f, d]; NG = G.normales(g.reshape(-1, 3), f.t).reshape(g.shape)
    for zz in (30., 66.):                               # boutons de corne, côté auriculaire, vers le dos
        ij = np.abs(z-zz).argmin(), int(round(s*1.02/(2*np.pi)*n)) % n; ij = (ij[0], int(round(1.02/(2*np.pi)*n))); a = NG[ij]; r = g[ij]+a*.6
        l.append(tour([(0, -1), (8.2, -1), (8.8, .6), (8.6, 2.2), (7.2, 3), (6, 2.2), (0, 1.9)], DOUBLURE, a, r, 28, r=[0, .3, .5, .6, .6, .5, 0], partie=22, ton=(92, 78, 66)))
        for q in ((-1.6, -1.6), (1.6, -1.6), (-1.6, 1.6), (1.6, 1.6)):
            b = unite(np.cross(a, [0, 0, 1])); l.append(tour([(.9, 0), (0, .15)], DOUBLURE, a, r+a*2.0+b*q[0]+np.cross(a, b)*q[1], 8, partie=23))
    # La chemise : bord retourné, une piqûre
    ax, ay = (34.6, 27.2) if gauche else (32.8, 25.4)
    zc = np.r_[4.2, 3.2, 3.4, 4.6, 6.5, 9, 10.2, 11.4, 20, 60]; rc = np.r_[-1.6, -.5, .6, 1.2, 1.4, 1.4, .7, 1.4, 1.4, 1.4]; pli = .9*np.sin(TH[0]*2+.6)+.5*np.sin(TH[0]*5)
    gc = np.stack([(ax+rc[:, None]+pli)*np.sin(th), (ay+rc[:, None]+pli)*np.cos(th), np.repeat(zc[:, None], n, 1)+1.6*np.cos(th)], -1)
    zi = np.r_[60, 12, 4.2]; gi = np.stack([np.repeat((ax-2.4+pli)[None]*np.sin(th), 3, 0), np.repeat((ay-2.4+pli)[None]*np.cos(th), 3, 0), zi[:, None]+1.6*np.cos(th)], -1); gi[2] = gc[0]
    p, t = grille(gc); c = Forme(p, t, CHEMISE, 24, axe=(0, 0, 1), angle=50)
    if np.einsum("ij,ij->i", normales_faces(c), c.p[c.t].mean(1)*[1, 1, 0]).sum() < 0: c.t = c.t[:, ::-1]
    p, t = grille(gi); c2 = Forme(p, t, CHEMISE, 25, axe=(0, 0, 1), ton=(150, 146, 140))
    if np.einsum("ij,ij->i", normales_faces(c2), c2.p[c2.t].mean(1)*[1, 1, 0]).sum() > 0: c2.t = c2.t[:, ::-1]
    r = reunir(l+[c, c2]); q = r.p[:, 2]; ch = np.concatenate([np.zeros(sum(len(x.p) for x in l), bool), np.ones(len(c.p)+len(c2.p), bool)])
    w = np.zeros((len(r.p), 2)); w[:, 1] = np.where(ch, .85*(1-lisse(q, 14, 50)), .35*(1-lisse(q, 30, 90))); w[:, 0] = 1-w[:, 1]; r.w = w      # colonnes : manche, poignet
    return r
