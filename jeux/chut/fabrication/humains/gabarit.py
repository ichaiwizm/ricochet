"""La forme de la main : une main droite à plat, en mm du patron, ses quinze phalanges et ce que chacune entraîne.

Départ : `gabarit-main.npz`, main stylisée du Blender Studio (CC0, voir ORIGINES.md), gardée telle quelle. Ici elle prend la taille et les
articulations du personnage, puis ses os, ses tendons, ses plis et ses ongles. `doigter.py` la pose sur la fiche."""
from pathlib import Path
import numpy as np
from scipy.interpolate import CubicSpline
from scipy.sparse import coo_matrix, diags
from scipy.sparse.linalg import splu
from scipy.spatial.transform import Rotation

TAILLE = .93        # de la main du Blender Studio à celle d'un adulte de 1,78 m
# Lus sur la base, mm : jointure, milieu, bout, extrémité de chaque doigt, de l'auriculaire à l'index ; puis le pouce depuis le poignet.
BASE = np.array([[[-45.3, 294, 16], [-46.2, 254, 14], [-46.7, 230, 10.5], [-45.9, 206.5, 9]],
                 [[-25.4, 289, 17], [-24.8, 240, 17.5], [-25.8, 210, 12.5], [-26.1, 179, 9.5]],
                 [[0, 285, 18], [.5, 233, 18.5], [1.1, 202, 13], [2.1, 169, 9]],
                 [[24.2, 288, 17], [25.8, 239, 12.5], [27.1, 210, 7.5], [29, 180, 3.5]],
                 [[14.8, 355, 0], [36.8, 321, -9], [51.8, 292, -15.5], [66.3, 261, -22.5]]])
# Grosseur de chaque phalange : la première est forte, le bout s'affine.
GROS = np.array([[1., .94, .87], [1.03, .96, .88], [1.03, .96, .88], [1.03, .96, .88], [1.03, .97, .90]])


def lisse(t, a=0., b=1.):
    t = np.clip((t-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def bosse(d, l): return np.exp(-(d/l)**2)


def arche(x): return -6.*lisse(-x, -58, -6)-1.5*lisse(x, 60, 88)      # le dos s'arrondit vers l'auriculaire


def carte(p):
    p = np.asarray(p, float)
    return np.stack([55+p[..., 0]*TAILLE, 767+(p[..., 1]-285)*TAILLE, 290+(p[..., 2]-19)*TAILLE], -1)


PLAT = carte(BASE)
PLAT[:4, :, 0] = PLAT[:4, :1, 0]
PLAT[:4, :, 2] = [290, 288, 288, 288]
PLAT[:4, :, 2] += arche(PLAT[:4, :1, 0])


# MARK: le maillage
def subdiviser(p, l, n, uv, *champs):
    """Catmull-Clark : `l` les coins des faces bout à bout, `n` leur nombre par face, `uv` par coin."""
    F, i = len(n), np.arange(len(l))
    d = np.cumsum(np.r_[0, n[:-1]]); face = np.repeat(np.arange(F), n)
    apres = i+1; apres[d+n-1] = d
    avant = np.empty(len(l), int); avant[apres] = i
    e = np.sort(np.stack([l, l[apres]], 1), 1)
    u, k, compte = np.unique(e, axis=0, return_inverse=True, return_counts=True)
    k = k.ravel(); N, E = len(p), len(u); bord = compte == 1
    def moyenne(x, ou, m):
        r = np.zeros((m, x.shape[1])); np.add.at(r, ou, x)
        return r/np.bincount(ou, minlength=m)[:, None]
    def lisser(x):
        C = moyenne(x[l], face, F); M = (x[u[:, 0]]+x[u[:, 1]])/2
        s = np.zeros((E, x.shape[1])); np.add.at(s, k, C[face])
        A = np.where(bord[:, None], M, (x[u[:, 0]]+x[u[:, 1]]+s)/4)
        r = np.zeros_like(x); np.add.at(r, u[:, 0], M); np.add.at(r, u[:, 1], M)
        v = np.bincount(u.ravel(), minlength=N)[:, None]
        V = (moyenne(C[face], l, N)+2*r/v+(v-3)*x)/v
        b = np.zeros(N, bool); b[u[bord].ravel()] = True
        s = np.zeros_like(x); np.add.at(s, u[bord, 0], x[u[bord, 1]]); np.add.at(s, u[bord, 1], x[u[bord, 0]])
        V[b] = (6*x[b]+s[b])/8
        return np.concatenate([V, A, C])
    q = np.stack([l, N+k, N+E+face, N+k[avant]], 1)
    c = moyenne(uv, face, F)
    U = np.stack([uv, (uv+uv[apres])/2, c[face], (uv+uv[avant])/2], 1).reshape(-1, 2)
    return [lisser(p), q.ravel(), np.full(len(q), 4), U]+[lisser(x) for x in champs]


def triangles(l):
    f = l.reshape(-1, 4)
    return np.vstack([f[:, [0, 1, 2]], f[:, [0, 2, 3]]])


def normales(p, t):
    a, b, c = p[t].transpose(1, 0, 2)
    f = np.cross(b-a, c-a); n = np.zeros_like(p)
    for i in t.T: np.add.at(n, i, f)
    return n/np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


# MARK: ce que chaque os entraîne
def genre(p):
    """0 à 3, un doigt ; 4, le pouce dégagé ; -1, la paume. Positions de la base."""
    x, y, z = p.T
    pouce = (((x > 37.8) & (y < 307)) | ((x > 30.3) & (z < -9) & (y < 307))) & (y > 250)
    doigt = (y < np.interp(x, [-35.7, -11.7, 12.3], [267, 259, 259])) & ~pouce
    g = np.where(doigt, np.digitize(x, [-35.7, -11.7, 12.3]), -1)
    g[doigt & (g == 0) & (x > np.where(y < 206, -99, np.interp(y, [206, 266], [-37.9, -35.7])))] = 1
    g[pouce] = 4
    return g


def poids(p, t):
    """Chaque phalange tient son milieu ; entre deux, la peau passe de l'une à l'autre sans cassure (surface biharmonique)."""
    g, n = genre(p), len(p)
    x, y, z = p.T
    os = np.full(n, -1)
    dos = np.clip((z-np.where(g >= 0, BASE[np.clip(g, 0, 3), 1, 2], 16))/9, -1, 1)*.5+.5
    for d in range(4):
        X, (J, M, D, _) = BASE[d, 0, 0], BASE[d, :, 1]
        k = g == d
        os[k & (y < D-5.5-1.5*dos)] = 3*d+3
        os[k & (y > D+5.5+1.5*dos) & (y < M-6-2*dos)] = 3*d+2
        os[k & (y > M+6+2*dos) & (y < np.where(dos > .5, J-14, J-32))] = 3*d+1
        os[(g < 0) & (z > 22) & (np.abs(x-X) < 9) & (y < J-9)] = 3*d+1
    a, b, c, e = BASE[4]
    u, v, w = [(q-r)/np.linalg.norm(q-r) for q, r in ((b, a), (c, b), (e, c))]
    os[(g == 4) & ((p-c)@w > 6)] = 15
    os[(g == 4) & ((p-c)@v < -6) & ((p-b)@v > 9)] = 14
    s = (p-a)@u; dehors = np.array([.75, .5, -.45]); dehors -= u*(dehors@u); dehors /= np.linalg.norm(dehors)
    os[(g < 0) & (s > 10) & (s < np.linalg.norm(b-a)-3) & ((p-a)@dehors > 5) & (z < 14)] = 13
    os[(g < 0) & (((x < -1.2) & (y > np.where(z > 12, 303, 300))) | ((z > 16) & (x < 22.8) & (y > 302)) | ((x < 14.8) & (z < 5) & (y > 292) & (y < 308)))] = 0
    os[y > 371] = 0
    i, j, k = t.T; I, J, V = [], [], []
    for a, b, c in ((i, j, k), (j, k, i), (k, i, j)):
        u, v = p[b]-p[a], p[c]-p[a]
        cot = np.clip((u*v).sum(1)/np.maximum(np.linalg.norm(np.cross(u, v), axis=1), 1e-9), .02, 20)/2
        I += [b, c]; J += [c, b]; V += [cot, cot]
    A = coo_matrix((np.concatenate(V), (np.concatenate(I), np.concatenate(J))), (n, n)).tocsr()
    aire = np.bincount(t.ravel(), np.repeat(np.linalg.norm(np.cross(p[j]-p[i], p[k]-p[i]), axis=1)/6, 3), n)
    L = diags(np.asarray(A.sum(1)).ravel())-A
    Q = (L@diags(1/aire)@L+1e-4*L).tocsc()
    f, l = np.flatnonzero(os >= 0), np.flatnonzero(os < 0)
    W = np.zeros((n, 16)); W[f, os[f]] = 1
    W[l] = splu(Q[l][:, l]).solve(-(Q[l][:, f]@W[f]))
    W = np.clip(W, 0, 1)
    return W/W.sum(1, keepdims=True)


def trois(W):
    """Le jeu lit trois os par point."""
    o = np.argsort(-W, 1)[:, :3]; v = np.take_along_axis(W, o, 1)
    v = np.where(v < .02, 0, v)
    return o, v/v.sum(1, keepdims=True)


# MARK: la forme
def etendre(p, W):
    """De la base au patron : chaque phalange à sa place, à sa longueur et à sa grosseur, doigts tendus."""
    q = carte(p)
    q[:, 2] += arche(q[:, 0])*(1-lisse(q[:, 1], 795, 845))
    r = W[:, :1]*q
    for k in range(15):
        d, j = divmod(k, 3)
        (a, b), (A, B) = BASE[d, j:j+2], PLAT[d, j:j+2]
        u, v = (b-a)/np.linalg.norm(b-a), (B-A)/np.linalg.norm(B-A)
        c = np.cross(u, v); s = np.linalg.norm(c)
        R = Rotation.from_rotvec(c/max(s, 1e-9)*np.arctan2(s, u@v)).as_matrix()
        h = (p-a)@u; e = p-a-h[:, None]*u
        # La grosseur passe d'une phalange à l'autre sans marche.
        l = np.linalg.norm(b-a); g = GROS[d]
        gros = np.interp(h/l, [-.5, .5, 1.5], [g[max(j-1, 0)] if j else 1., g[j], g[min(j+1, 2)]])
        r += W[:, k+1:k+2]*(A+(h*np.where(h > 0, np.linalg.norm(B-A)/l, TAILLE))[:, None]*v+TAILLE*gros[:, None]*(e@R.T))
    return r


def courbe(*points):
    p = np.array(points, float)
    return CubicSpline(np.linspace(0, 1, len(p)), p)(np.linspace(0, 1, 24))


VIE = courbe((87, 783), (68, 787), (56, 803), (51, 822), (52, 838))
TETE = courbe((86, 784), (66, 784), (44, 790), (18, 803))
COEUR = courbe((-1, 770), (14, 773), (32, 776), (50, 772), (63, 761))
ONGLE = np.array([4.9, 5.9, 6.2, 5.9, 7.3]), np.array([9.5, 11.5, 12, 11.5, 14.])      # demi-largeur, longueur


def trait(q, points, l):
    """Un pli de la paume : profond au milieu, il se perd aux deux bouts."""
    r, s, c = np.full(len(q), 1e9), np.zeros(len(q)), 0
    for a, b in zip(points[:-1], points[1:]):
        u = b-a; m = np.linalg.norm(u)
        t = np.clip((q[:, :2]-a)@u/m**2, 0, 1); d = np.linalg.norm(q[:, :2]-a-t[:, None]*u, axis=1)
        k = d < r; r[k] = d[k]; s[k] = c+t[k]*m; c += m
    return bosse(r, l)*lisse(s/c, 0, .12)*(1-lisse(s/c, .72, 1))


def ongles(q, g, n):
    """Pour chaque point : la distance réduite au contour de l'ongle, 1 sur le bord ; et vers où il regarde."""
    r = np.full(len(q), 9.)
    for d in range(5):
        A, B = PLAT[d, 2:4]
        v = (B-A)/np.linalg.norm(B-A)
        h = np.array([0, 0, 1.]) if d < 4 else np.array([.75, 0, .66])
        h = h-v*(h@v); h /= np.linalg.norm(h); c = np.cross(v, h)
        l, L = ONGLE[0][d], ONGLE[1][d]
        s = ((B-q)@v-2.2-L/2)/(L/2)
        k = (g == d) & (n@h > -.1)
        r[k] = ((np.abs((q-A)@c/l)**2.8+np.abs(s)**2.8)**(1/2.8))[k]
    return r


def sculpter(q, g, n, nu=1., marque=1.):
    """Têtes des os, tendons, plis. `nu` : 1 pour la peau, moins sous un cuir ; `marque` : l'âge, les os plus saillants."""
    x, y, z = q.T
    dos, pal = lisse(n[:, 2], .05, .6), lisse(-n[:, 2], -.1, .45)
    long, h = g != 4, np.zeros(len(q))
    for d in range(4):
        (X, J, _), M, D = PLAT[d, 0], PLAT[d, 1, 1], PLAT[d, 2, 1]
        k = g == d; large = bosse((x-X)/8.5, 1); lui = long*np.where(k, 1, np.where(g < 0, large, 0))
        h += marque*dos*long*[2.6, 3.0, 3.4, 3.0][d]*np.exp(-((x-X)/6.6)**2-((y-J+1)/7.5)**2)
        if d < 3: h -= marque*dos*long*2.4*np.exp(-((x-(X+PLAT[d+1, 0, 0])/2)/4.4)**2-((y-(J+PLAT[d+1, 0, 1])/2+3)/13)**2)
        axe = X+(34-X)*lisse(y, J, 850)*.8
        h += marque*dos*long*1.3*bosse(x-axe, 2.8)*lisse(y, J+3, J+13)*(1-lisse(y, 812, 836))
        h += marque*dos*k*(1.5*bosse(y-M, 5.5)+.8*bosse(y-D, 4))-dos*lui*.7*(bosse(y-(J+M)/2+2, 8)+bosse(y-(M+D)/2, 5))
        for o, f in ((-3.2, .5), (0, .7), (3.2, .5)): h -= nu*dos*k*f*bosse(y-M-o, .9)*bosse((x-X)/6.5, 1)
        h -= nu*dos*k*.45*bosse(y-D-1, .9)
        pli = np.interp(X, [13, 31, 55, 78], [751, 745, 744, 748])
        h -= pal*k*(1.5*bosse(y-M-1, 1.5)+1.3*bosse(y-D-1.5, 1.4))+pal*lui*1.2*bosse(y-pli, 1.6)
        h += pal*k*(.9*bosse(y-(M+D)/2, 5)+.8*bosse(y-(M+pli)/2, 6))
    P = PLAT[4]
    for j, a in ((1, 1.5), (2, 1.8)):
        u = P[j+1]-P[j]; u /= np.linalg.norm(u); s = (q-P[j])@u
        k = np.where(g == 4, 1, (g < 0)*lisse(x, 80, 90)*(1-lisse(y, 803, 812)))
        dehors = lisse(n@[.75, 0, .66], 0, .6)
        h += k*dehors*(marque*a*bosse(s, 5.5)-nu*.5*(bosse(s-1.8, .9)+bosse(s+1.8, .9)))-k*(1-dehors)*(.9 if j == 1 else 1.2)*bosse(s, 1.5)
    h -= pal*(g < 0)*(1.5*trait(q, VIE, 1.6)+1.0*trait(q, TETE, 1.5)+1.0*trait(q, COEUR, 1.5))
    if nu >= 1:
        r = ongles(q, g, n)
        h += .45*(1-lisse(r, .8, .98))-.75*bosse(r-1.06, .09)
    return q+n*h[:, None]


def poignet(q, forme, vers, demi):
    """La paume s'amincit jusqu'à l'avant-bras, qui arrive en biais : `vers` et `demi`, centre et demi-largeurs de l'anneau où elle se coud
    (y 838). `forme` : la main dont on suit les largeurs, la même pour toutes les couches."""
    h = np.arange(784, 866, 4.); y, l = forme[:, 1], []
    for i in h:
        x = forme[np.abs(y-i) < 3][:, [0, 2]]
        l.append(np.r_[(x.min(0)+x.max(0))/2, (x.max(0)-x.min(0))/2] if len(x) else l[-1])
    l = np.array([np.interp(q[:, 1], h, c) for c in np.array(l).T]).T
    haut = l[:, :2]; k = lisse(q[:, 1], 786, 850)[:, None]/lisse(838, 786, 850); k = np.minimum(k, 1)
    r = q.copy()
    r[:, [0, 2]] = haut+k*(vers-haut)+(q[:, [0, 2]]-haut)*(1+k*(demi/l[:, 2:]-1))
    return r


def main(nu=1., marque=1., vers=(24, 293), demi=(29, 21.5), chair=0., talon=0.):
    """La main à plat. `chair` : mm retirés partout, la peau sous un gant ; `talon` : mm de plus vers le poignet, où
    un pli profond rapproche les couches. `ongle`, `degage` et `bout`, positifs sur l'ongle, hors d'une
    mitaine et au bout des doigts. Points et poids de trois finesses, les fins contenant les gros."""
    z = np.load(Path(__file__).parent/"gabarit-main.npz")
    p, l, n, uv = z["p"].astype(float), z["faces"].astype(int), z["coins"].astype(int), z["uv"].astype(float)
    faces = []
    for _ in range(2):
        p, l, n, uv = subdiviser(p, l, n, uv); faces.append((len(p), l.reshape(-1, 4), uv.reshape(-1, 4, 2)))
    W = poids(p, triangles(l))
    p, l, n, uv, W = subdiviser(p, l, n, uv, W); faces.append((len(p), l.reshape(-1, 4), uv.reshape(-1, 4, 2)))
    W = np.clip(W, 0, 1); W /= W.sum(1, keepdims=True)
    t, g = triangles(l), genre(p)
    q = etendre(p, W); m = normales(q, t)
    ongle = .98-ongles(q, g, m)
    forme = q; q = sculpter(q, g, m, nu, marque)
    if chair or talon: q = q-(chair+talon*lisse(q[:, 1], 806, 834))[:, None]*normales(q, t)
    # De combien un point dépasse le bord d'une mitaine : juste après la fourche des doigts, juste après la base du pouce.
    u = PLAT[4, 2]-PLAT[4, 1]; degage = np.where(g == 4, (q-PLAT[4, 1])@(u/np.linalg.norm(u))-9, np.where(q[:, 1] < 770, 735-q[:, 1], -9))
    # Et de combien il entre dans la dernière phalange, là où un gant de travail est renforcé.
    bout = np.full(len(q), -9.)
    for d in range(5): h = PLAT[d, 3]-PLAT[d, 2]; k = g == d; bout[k] = (q[k]-PLAT[d, 2])@(h/np.linalg.norm(h))-(5 if d < 4 else 1)
    # Le talon de la main reste au poignet : le pouce n'emporte pas la peau jusqu'à la manche.
    k = lisse(q[:, 1], 786, 842)[:, None]; W = W*(1-k); W[:, :1] += k
    q = poignet(q, forme, np.asarray(vers, float), np.asarray(demi, float))
    return dict(p=q, t=t, W=W, genre=g, ongle=ongle, degage=degage, bout=bout, faces=faces)


# MARK: les mouvements
# Degrés. Par doigt, de l'auriculaire à l'index : base, écart, milieu, bout ; puis le pouce : trois angles à la racine, base, bout.
FORMES = {
    "fabrique": [38, 0, 62, 34,  38, 0, 62, 34,  36, 0, 60, 32,  34, 0, 56, 30,  -13, 59, 25, 11, 29],
    "relachee": [36, -2, 42, 21,  34, -1, 40, 20,  31, 0, 37, 18,  28, 1, 34, 17,  -7.9, -.5, -10.2, 6.6, 12.5],
    "poing": [84, -2, 98, 60,  82, 0, 100, 60,  78, 0, 100, 60,  76, 2, 98, 58,  7, 39, 11, 16, 61],
    "plat": [1, -9, 4, 2,  0, -3, 3, 2,  0, 1, 3, 2,  0, 7, 3, 2,  0, 0, 0, 0, 0],
    "ouverte": [14, -8, 24, 12,  11, -3, 22, 11,  8, 1, 20, 10,  6, 6, 18, 9,  -14, 36, 25, 0, 9],
}
PARENT = [-1, 0, 1, -1, 3, 4, -1, 6, 7, -1, 9, 10, -1, 12, 13]


def tourne(axe, angle):
    return Rotation.from_rotvec(np.asarray(axe)*np.deg2rad(angle)).as_matrix()


class Main:
    """Les quinze phalanges du côté droit, mm du patron, et leurs mouvements."""
    parent = PARENT

    def __init__(self, *_):
        self.pivots = PLAT[:, :3].reshape(15, 3).copy()
        # La pulpe du pouce regarde l'index et la paume ; il se plie vers elle.
        self.plie = []
        for a, b in zip(PLAT[4, 1:], PLAT[4, 2:]):
            v = (b-a)/np.linalg.norm(b-a)
            p = np.array([-.75, 0, -.66]); p -= v*(p@v)
            c = np.cross(v, p); self.plie.append(c/np.linalg.norm(c))
        self.fabrique = self.poser(FORMES["fabrique"])

    def poser(self, a):
        """Rotation et translation des quinze phalanges depuis la main à plat."""
        a = np.asarray(a, float)
        R, T = np.zeros((15, 3, 3)), np.zeros((15, 3))
        for k in range(15):
            i, j = divmod(k, 3)
            if i < 4:
                f = a[4*i:4*i+4]
                r = tourne([0, 0, 1], f[1])@tourne([1, 0, 0], f[0]) if j == 0 else tourne([1, 0, 0], f[1+j])
            else:
                f = a[16:]
                r = Rotation.from_rotvec(np.deg2rad(f[:3])).as_matrix() if j == 0 else tourne(self.plie[j-1], f[2+j])
            p, q = self.pivots[k], PARENT[k]
            A, b = (np.eye(3), np.zeros(3)) if q < 0 else (R[q], T[q])
            R[k] = A@r
            T[k] = A@p+b-R[k]@p
        return R, T

    def peau(self, a):
        """Le mouvement de chaque phalange depuis la main telle qu'elle est écrite dans la fiche."""
        R, T = self.poser(a)
        R0, T0 = self.fabrique
        S = R@R0.transpose(0, 2, 1)
        return S, T-np.einsum("kij,kj->ki", S, T0)

    def vecteurs(self, a):
        """Ce que lit le noyau : la rotation de chaque phalange dans celle qui la porte, rad."""
        S, _ = self.peau(a)
        return Rotation.from_matrix(np.array([S[k] if p < 0 else S[p].T@S[k] for k, p in enumerate(PARENT)])).as_rotvec()

    def pivots_ecrits(self):
        R0, T0 = self.fabrique
        return np.einsum("kij,kj->ki", R0, self.pivots)+T0
