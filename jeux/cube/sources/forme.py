"""Assemble l'île-cube : jardins et lacs du dessus et du dessous, palais des quatre côtés (architecture.py).
Sortie : cube.bin + cube.json. Repère : Y vers le haut, cube de 9 unités centré à zéro. Une unité vaut environ deux mètres.
La pesanteur : chaque côté tire vers son propre mur ; dessous, le monde est retourné.
Usage : python3 forme.py <dossier de sortie> [pas de la grille, 0.052 ; 0.1 pour un brouillon]
"""
import sys, json, time, numpy as np
from scipy.ndimage import map_coordinates, gaussian_filter
from scipy.spatial import cKDTree
from skimage.measure import marching_cubes
import architecture

SORTIE = sys.argv[1]
R = np.random.default_rng(20261231)
C = 4.45           # demi-côté du socle, caché derrière les murs du palais
L = 4.65           # niveau des lacs (dessus : +L, dessous : -L)
H = float(sys.argv[2]) if len(sys.argv) > 2 else 0.052   # pas de la grille
# axe de la face, signe, sens (+1 l'eau descend, -1 elle monte), décalage, largeur
CHUTES = [          # les quatre seuils par où les lacs débordent
    dict(axe='z', cote=1, sens=1, dec=-2.4, larg=1.1), dict(axe='x', cote=1, sens=-1, dec=-2.4, larg=1.1),
    dict(axe='z', cote=-1, sens=1, dec=2.4, larg=1.1), dict(axe='x', cote=-1, sens=-1, dec=2.4, larg=1.1),
]
TREILLIS = [R.random((32, 32, 32), dtype=np.float32) for _ in range(6)]
def bruit(x, y, z, k=0):
    """bruit de valeur lissé, -1..1"""
    def l(a):
        i = np.floor(a); f = a - i
        return i + f * f * (3 - 2 * f)
    return map_coordinates(TREILLIS[k % 6], [l(np.ravel(x)), l(np.ravel(y)), l(np.ravel(z))],
                           order=1, mode='grid-wrap').reshape(np.shape(x)) * 2 - 1
def fbm(x, y, z, k=0, n=4):
    s = 0; a = .5
    for i in range(n):
        s = s + a * bruit(x * 2**i + 7.3 * i, y * 2**i + 3.1 * i, z * 2**i + 5.7 * i, k + i); a *= .5
    return s
def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def contour(x, z, k):
    n = fbm(x * .45 + 11 * k, np.full_like(x, 2.5 + k), z * .45, k, 3)
    return (np.abs(x)**2.4 + np.abs(z)**2.4)**(1 / 2.4) + .75 * n

def hauteur(x, z, dessus):
    """hauteur du sol au-dessus du plan médian ; dessous se lit dans le miroir"""
    k = 0 if dessus else 3
    f = contour(x, z, k)
    det = fbm(x * .9, np.full_like(x, 9.1 + k), z * .9, k + 1, 4)
    pente = np.clip(f - 4.1, 0, 1.35)
    dehors = L + .42 * pente + .30 * det * ss(0, .8, pente) + .28 * ss(.7, 1.35, pente)
    dedans = L - np.clip((4.1 - f) * .62, 0, 1.15) + .16 * det * ss(0, .6, 4.1 - f)
    h = np.where(f > 4.1, dehors, dedans)
    for bx, bz, br, bh in ([(-1.5, 1.2, .62, .55), (-2.1, .7, .38, .3), (1.6, -1.7, .7, .5), (.3, -2.5, .35, .22)] if dessus
                           else [(1.4, 1.3, .7, .5), (-1.6, -1.2, .6, .45), (2.0, .6, .35, .25)]):
        q = np.clip(np.hypot(x - bx, z - bz) / br + .35 * det, 0, None)
        h = np.maximum(h, L - .9 + (.9 + bh) * np.sqrt(np.clip(1 - q**2.6, 0, 1)))
    for c in CHUTES:                       # les seuils par où l'eau quitte le lac
        if (c['sens'] == 1) != dessus: continue
        u, d = (x, z * c['cote']) if c['axe'] == 'z' else (z, x * c['cote'])
        m = (1 - ss(c['larg'] / 2 - .05, c['larg'] / 2 + .28, np.abs(u - c['dec']) + .15 * det)) * ss(2.6, 3.3, d)
        h = h * (1 - m) + np.minimum(h, L - .2 + .06 * det) * m
    m = np.maximum(np.abs(x), np.abs(z))       # au bord, la terre reste sous la corniche
    return np.minimum(h, 4.71 + .75 * np.clip(4.12 - m, 0, 9))

# ---------- arbres : branches qui gagnent l'espace libre ----------
def arbre(pied, sens, ht_, etale, nb, feuilles, taille, genre, graine, penche, rep=None):
    r = np.random.default_rng(graine)
    y0 = 0 if rep else hauteur(np.array([pied[0]]), np.array([pied[1]]), sens > 0)[0] - .12
    centre = np.array([penche[0], ht_ * .70, penche[1]])
    nuage = []
    lobes = [(centre + r.normal(0, 1, 3) * [etale * .62, ht_ * .15, etale * .62], r.uniform(.42, .72) * etale) for _ in range(8 if nb < 2000 else 13)]
    while len(nuage) < nb:
        c, ra = lobes[r.integers(len(lobes))]; v = r.normal(size=3); v /= np.linalg.norm(v)
        w = c + v * ra * r.random()**(1 / 2.2) * [1, .62, 1]
        if w[1] > ht_ * .30: nuage.append(w)
    nuage = np.array(nuage); pas = .085
    N = [np.zeros(3)]; par = [-1]; d = np.array([0, 1., 0])
    for i in range(int(ht_ * .36 / pas)):
        d = d + r.normal(0, .10, 3) + np.array([penche[0], 0, penche[1]]) * .035; d /= np.linalg.norm(d)
        N.append(N[-1] + d * pas); par.append(len(N) - 2)
    vivant = np.ones(len(nuage), bool)
    for it in range(260):
        A = nuage[vivant]
        if len(A) < 4: break
        dd, ii = cKDTree(np.array(N)).query(A)
        port = dd < 1.5
        if not port.any(): break
        som = {}
        for k, j in zip(np.where(port)[0], ii[port]):
            v = A[k] - N[j]; som.setdefault(j, []).append(v / np.linalg.norm(v))
        for j, vs in som.items():
            v = np.mean(vs, 0) + r.normal(0, .12, 3) + [0, .05, 0]; v /= np.linalg.norm(v) + 1e-9
            N.append(N[j] + v * pas); par.append(j)
        dd, _ = cKDTree(np.array(N)).query(nuage); vivant &= dd > .17
        if len(N) > 9000: break
    N = np.array(N); par = np.array(par); poids = np.zeros(len(N)); enf = np.zeros(len(N), int)
    for i in range(len(N) - 1, 0, -1):
        if enf[i] == 0: poids[i] = 1
        poids[par[i]] += poids[i]; enf[par[i]] += 1
    ray = .0085 * poids**.44
    ray *= 1 + .9 * np.exp(-np.arange(len(N)) / 2.2)
    k = 7; T = np.linspace(0, 2 * np.pi, k, endpoint=False); Vs, Ns, Fs = [], [], []; base = {}
    dirs = np.zeros_like(N); dirs[1:] = N[1:] - N[par[1:]]; dirs[0] = dirs[1]
    dirs /= np.linalg.norm(dirs, axis=1, keepdims=True) + 1e-9
    def anneau(i, rr, d):
        t = np.cross(d, [.3, .1, .95]); t /= np.linalg.norm(t); bb = np.cross(d, t)
        nn = np.cos(T)[:, None] * t + np.sin(T)[:, None] * bb
        o = len(Vs) * k; Vs.append(N[i] + nn * rr); Ns.append(nn); return o
    premier = {}
    for i in range(1, len(N)):
        pa = par[i]
        if pa in base and pa not in premier: o0 = base[pa]; premier[pa] = i
        else: o0 = anneau(pa, min(ray[pa], ray[i] * 1.25), dirs[i])
        o1 = anneau(i, ray[i], dirs[i]); base[i] = o1
        for j in range(k):
            j2 = (j + 1) % k; Fs += [(o0 + j, o0 + j2, o1 + j), (o1 + j, o0 + j2, o1 + j2)]
    Vs = np.concatenate(Vs); Ns = np.concatenate(Ns); Fs = np.array(Fs)
    bouts = np.where(poids <= 5)[0]; s = r.choice(bouts, feuilles)
    fp = N[s] + r.normal(0, .075, (feuilles, 3)); cl = np.array([c for c, _ in lobes]); rl = np.array([q for _, q in lobes])
    dl = np.linalg.norm((fp[:, None] - cl) / [1, .62, 1], axis=2) / rl; w = np.exp(-3 * dl)
    fn = ((fp[:, None] - cl) / np.array([1, .4, 1]) * w[..., None]).sum(1); fn /= np.linalg.norm(fn, axis=1, keepdims=True) + 1e-9
    dens = cKDTree(fp); prof = np.array([len(v) for v in dens.query_ball_point(fp + fn * .22, .3)]); prof = np.clip(prof / np.percentile(prof, 92), 0, 1)
    f = np.c_[fp, fn, taille * r.uniform(.7, 1.25, feuilles), np.full(feuilles, genre), r.random(feuilles), 1 - .7 * prof]
    def pose(v): return v * [1, sens, 1]
    dec = np.array([pied[0], sens * y0, pied[1]])
    Vs = pose(Vs) + dec; Ns = pose(Ns); f[:, :3] = pose(f[:, :3]) + dec; f[:, 3:6] = pose(f[:, 3:6])
    if sens < 0: Fs = Fs[:, ::-1]
    ho = np.array([np.r_[pose(c) + dec, 0, sens, 0, q, genre, r.random()] for c, q in lobes])     # les houppes du feuillage, pour le dessin au trait
    if rep:                                 # arbre d'un jardin de côté : couché avec sa face
        M_, o_ = rep; Vs = Vs @ M_ + o_; Ns = Ns @ M_; f[:, :3] = f[:, :3] @ M_ + o_; f[:, 3:6] = f[:, 3:6] @ M_; ho[:, :3] = ho[:, :3] @ M_ + o_; ho[:, 3:6] = ho[:, 3:6] @ M_
    print('arbre', genre, len(N), 'noeuds', len(Fs), 'triangles'); return Vs, Ns, Fs, f, ho
liste = [((-3.35, -3.3), 1, 5.0, 2.15, 2300, 14000, .29, 1, 3, (.45, .3)), ((3.75, -3.7), 1, 2.6, .95, 600, 3600, .24, 0, 4, (-.1, .1)),
         ((-3.9, 3.55), 1, 2.1, .85, 500, 3000, .22, 0, 5, (.15, -.05)), ((4.05, 4.0), 1, .95, .5, 220, 1200, .17, 0, 8, (0, 0)),
         ((3.5, 3.45), -1, 3.3, 1.3, 900, 5600, .27, 0, 6, (-.25, -.2)), ((-3.6, 3.7), -1, 2.2, .9, 500, 3000, .22, 1, 7, (.1, -.1)),
         ((3.7, -3.6), -1, 2.5, .95, 600, 3400, .23, 1, 9, (-.1, .1)), ((-3.6, -3.6), -1, 3.0, 1.15, 700, 4400, .25, 0, 10, (.1, .2))]
for i, (fa, u, v, sol, h_, et, nf, ge) in enumerate(architecture.ARBRES):
    U_, V_, W_ = architecture.REP[fa]; M_ = np.stack([U_, W_, -V_]); o_ = architecture.monde(fa, (u, v, sol - .05))[0]
    for D in (np.eye(3), architecture.DEMI): liste.append(((0, 0), 1, h_, et, 420, nf, .15, ge, 40 + i, (0, 0), (M_ @ D, o_ @ D)))
from multiprocessing import get_context
T0 = time.time()
def dit(*a): print(f'{time.time() - T0:5.1f} s', *a, flush=True)
equipe = get_context('fork').Pool(4); pousse = [equipe.apply_async(arbre, t) for t in liste]

# ---------- roche ----------
ax = np.arange(-6.3, 6.3 + H, H, dtype=np.float32); n = len(ax)
X, Y, Z = np.meshgrid(ax, ax, ax, indexing='ij', sparse=False)
m = np.maximum(np.abs(X), np.abs(Z))
S = (m - C).astype(np.float32)
dit('grille', n)
hh = ax
GX, GZ = np.meshgrid(hh, hh, indexing='ij')
ht = hauteur(GX, GZ, True); hb = hauteur(GX, GZ, False)
dit('sol', ht.min(), ht.max(), hb.min(), hb.max())
S = np.maximum(S, (Y - ht[:, None, :]) * .8); S = np.maximum(S, (-Y - hb[:, None, :]) * .8)
pres = np.abs(S) < .3
S[pres] += .035 * fbm(X[pres] * 2.3, Y[pres] * 2.3, Z[pres] * 2.3, 2, 2)
dit('champ')
S = gaussian_filter(S, .5)
V, F, _, _ = marching_cubes(S, 0.0)
# garder le seul gros morceau
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
_, lab = connected_components(coo_matrix((np.ones(len(F) * 2), (np.r_[F[:, 0], F[:, 1]], np.r_[F[:, 1], F[:, 2]])), shape=(len(V), len(V))), directed=False)
g = lab == np.bincount(lab).argmax(); idx = np.cumsum(g) - 1
F = idx[F[g[F[:, 0]]]]; V = V[g]
G = np.gradient(S); Nn = np.stack([map_coordinates(q, V.T, order=1) for q in G], 1)
Nn /= np.linalg.norm(Nn, axis=1, keepdims=True) + 1e-9
P = V * H + ax[0]
cache = ((np.maximum(np.abs(P[:, 0]), np.abs(P[:, 2])) > 4.3) & (np.abs(P[:, 1]) < 4.25))[F].all(1); F = F[~cache]   # derrière les murs
a, b, c_ = P[F[:, 0]], P[F[:, 1]], P[F[:, 2]]
if (np.cross(b - a, c_ - a) * Nn[F[:, 0]]).sum() < 0: F = F[:, ::-1]
plein = (S < 0).astype(np.float32); ao = np.ones(len(P))
from scipy.special import ndtr
for sig, poids in ((.14, .45), (.40, .6), (1.0, .5)):
    fl = gaussian_filter(plein, sig / H, truncate=2.5)
    q = ((P + Nn * sig * .9 - ax[0]) / H).T
    o = map_coordinates(fl, q, order=1, mode='nearest')
    ao *= 1 - poids * np.clip((o - ndtr(-.9)) / .55, 0, 1)
dit('roche', len(P), 'sommets', len(F), 'triangles, occlusion', ao.min(), ao.mean())

def lire(q): return map_coordinates(S, ((q - ax[0]) / H).T, order=1, mode='nearest')
def grad(q):
    v = np.stack([map_coordinates(k, ((q - ax[0]) / H).T, order=1, mode='nearest') for k in G], 1)
    return v / (np.linalg.norm(v, axis=1, keepdims=True) + 1e-9)
def haut(q):
    """le haut ressenti à cet endroit"""
    s = np.sign(q[:, 1])
    return np.stack([0 * s, s, 0 * s], 1).astype(float)

# ---------- semis ----------
aire = np.linalg.norm(np.cross(b - a, c_ - a), axis=1)
def semer(nb):
    t = R.choice(len(F), nb, p=aire / aire.sum()); r1 = np.sqrt(R.random(nb)); r2 = R.random(nb)
    w = np.stack([1 - r1, r1 * (1 - r2), r1 * r2], 1)
    return (P[F[t]] * w[..., None]).sum(1), (Nn[F[t]] * w[..., None]).sum(1)
q, nq = semer(420000); up = haut(q)
horsdeau = (np.abs(q[:, 1]) > L + .03) & (np.maximum(np.abs(q[:, 0]), np.abs(q[:, 2])) < 4.2)
seuil = np.zeros(len(q), bool)
for c in CHUTES:
    u, d = (q[:, 0], q[:, 2] * c['cote']) if c['axe'] == 'z' else (q[:, 2], q[:, 0] * c['cote'])
    seuil |= (np.abs(u - c['dec']) < c['larg'] / 2 + .08) & (d > 3.0)
touffe = fbm(q[:, 0] * .8, q[:, 1] * .8, q[:, 2] * .8, 2, 3)
plat = (nq * up).sum(1)
ok = horsdeau & ~seuil & (plat > .62) & (touffe + .5 * R.random(len(q)) > -.02)
herbe = np.c_[q[ok], R.random(ok.sum())][:46000]
ok2 = horsdeau & ~seuil & (plat > .75) & (touffe > .16) & (R.random(len(q)) < .10)
fleurs = np.c_[q[ok2], R.random(ok2.sum())][:3000]
dit('herbe', len(herbe), 'fleurs', len(fleurs))

# ---------- le palais ----------
pal = architecture.sortir(); dit('palais', len(pal['f']), 'triangles')
# plantes rampantes : elles courent sur les murs, depuis les corniches et les jardins
lierre = []
for k in range(260):
    U_, V_, W_ = architecture.REP['AB'[k % 2]]; D = np.eye(3) if k % 4 < 2 else architecture.DEMI
    if k % 3: p = np.array([R.uniform(-4.2, 4.2), R.choice([-1, 1]) * 4.3]); an = -np.sign(p[1]) * np.pi / 2
    else: p = np.array([R.choice([-1, 1]) * 4.1, R.uniform(-4, 4)]); an = 0 if p[0] < 0 else np.pi
    for i in range(int(R.uniform(8, 42))):
        an += R.normal(0, .30); p = p + .06 * np.array([np.cos(an), np.sin(an)])
        if np.abs(p).max() > 4.4: break
        if any(n[0] == 'AB'[k % 2] and n[1] - .16 < p[0] < n[2] + .16 and n[3] - .16 < p[1] < n[4] + .16 and n[5] < 1 for n in architecture.nappes): break
        for _ in range(3): lierre.append(np.r_[(p[0] + R.normal(0, .05)) * U_ + (p[1] + R.normal(0, .05)) * V_ + (4.53 + .05 * R.random()) * W_, W_ + R.normal(0, .25, 3), R.random(), 1] )
        lierre[-3:] = [np.r_[t[:3] @ D, t[3:6] @ D, t[6:]] for t in lierre[-3:]]
lierre = np.array(lierre); dit('lierre', len(lierre))
# ce qui est plein, flouté deux fois : sert aux ombres douces des recoins
NO, EO = 128, 8.6; bo = np.linspace(-EO, EO, NO + 1); pas_o = bo[1] - bo[0]; occ = np.zeros((NO, NO, NO), np.float32)
ce = (bo[1:] + bo[:-1]) / 2; q_ = (ce - ax[0]) / H; dans = np.abs(ce) < 6.2
g_ = np.stack(np.meshgrid(q_[dans], q_[dans], q_[dans], indexing='ij')); occ[np.ix_(dans, dans, dans)] = map_coordinates(plein, g_, order=1)
for lo, hi in pal['blocs']:
    t = [np.clip((np.minimum(bo[1:], hi[i]) - np.maximum(bo[:-1], lo[i])) / pas_o, 0, 1) for i in range(3)]; w = [np.nonzero(x)[0] for x in t]
    if min(map(len, w)) == 0: continue
    s_ = tuple(slice(x[0], x[-1] + 1) for x in w); v = [t[i][s_[i]] for i in range(3)]; occ[s_] = np.maximum(occ[s_], v[0][:, None, None] * v[1][:, None] * v[2])
occ = np.stack([gaussian_filter(occ, .15 / pas_o), gaussian_filter(occ, .5 / pas_o)], -1).transpose(2, 1, 0, 3); dit('recoins')

bv, bn, bf, fe, hs, o = [], [], [], [], [], 0
for t in pousse:
    v_, n_, f_, l_, h_ = t.get(); hs.append(h_); bv.append(v_); bn.append(n_); bf.append(f_ + o); fe.append(l_); o += len(v_)
bv, bn, bf, fe = map(np.concatenate, (bv, bn, bf, fe))

# ---------- écriture ----------
index = {}; blob = bytearray()
def ecrire(nom, tab, typ, comp):
    while len(blob) % 4: blob.append(0)
    t = np.ascontiguousarray(tab, dtype=typ); index[nom] = dict(o=len(blob), n=int(t.size // comp), c=comp, t=typ); blob.extend(t.tobytes())
def q16(p): return np.clip(np.round(p / 9 * 32767), -32767, 32767)
def q8(v): return np.clip(np.round(v * 127), -127, 127)
ecrire('roche_p', np.c_[q16(P), np.round(ao * 32767)], 'int16', 4); ecrire('roche_n', np.c_[q8(Nn), 0 * ao], 'int8', 4); ecrire('roche_i', F, 'uint32', 1)
ecrire('bois_p', np.c_[q16(bv), 0 * bv[:, 0]], 'int16', 4); ecrire('bois_n', np.c_[q8(bn), 0 * bn[:, 0]], 'int8', 4); ecrire('bois_i', bf, 'uint32', 1)
ecrire('houppes', np.concatenate(hs), 'float32', 9); ecrire('feuilles', fe, 'float32', 10); ecrire('lierre', lierre, 'float32', 8)
ecrire('herbe', np.c_[herbe, haut(herbe[:, :3])[:, 1]], 'float32', 5); ecrire('fleurs', np.c_[fleurs, haut(fleurs[:, :3])[:, 1]], 'float32', 5)
ecrire('palais_p', np.c_[q16(pal['p']), pal['m'] * 4096], 'int16', 4); ecrire('palais_n', np.c_[q8(pal['n']), 0 * pal['m']], 'int8', 4); ecrire('palais_i', pal['f'], 'uint32', 1)
for nom, t, c in zip(('nappe_p', 'nappe_n', 'nappe_l', 'nappe_u'), pal['nappes'], (3, 3, 3, 4)): ecrire(nom, t, 'float32', c)
ecrire('nappe_i', pal['nappes'][4], 'uint32', 1); ecrire('recoins', np.round(np.clip(occ, 0, 1) * 255), 'uint8', 2)
ecrire('rubans', np.concatenate([np.c_[x['p'], x['n'], x['l'], x['t'], x['ec']] for x in pal['rubans']]), 'float32', 11)
rub = [dict(n=len(x['p']), larg=x['larg'], evase=x['ev'], gouttes=x['g']) for x in pal['rubans']]; chocs = [[*map(float, a), *map(float, b), float(c)] for a, b, c in pal['chocs']]
open(f'{SORTIE}/cube.bin', 'wb').write(blob); json.dump(dict(index=index, seuils=CHUTES, rubans=rub, chocs=chocs, niveau=L), open(f'{SORTIE}/cube.json', 'w'))
dit('octets', len(blob))
