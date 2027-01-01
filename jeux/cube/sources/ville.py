"""La ville au pied du palais, pour le rendu réaliste seul : maisons en terrasses, arbres, niche géante et sa porteuse d'eau.
Tout se pose dans les places laissées libres par architecture.py ; cube.bin ne change pas, le dessin au trait non plus.
Usage : python3 ville.py <dossier de cube.bin et cube.json>. Écrit ville.bin et ville.json à côté.
Une maison = des blocs (lieu, demi-côtés, hauteur, face, angle, retrait du haut, matière, teinte, distance à sa fondation)."""
import sys, json, numpy as np, architecture as a
from scipy.ndimage import gaussian_filter, distance_transform_edt, map_coordinates
D = sys.argv[1]; R = np.random.default_rng(20261231)
MUR, CORNICHE, TOIT, BOIS, VERT = range(5); MARBRE = 6; ETAGE = .10
a.batir(); PAS = .02; n = 450; g = (np.arange(n) + .5) * PAS - 4.5
cases = [np.zeros((0, 11))]; feuilles = []; blocs = []

# ---------- la niche géante, dressée au-dessus du canal de la face A, dans le sens du monde ----------
for l in (a.P, a.N, a.M, a.F): l.clear()
avant = len(a.blocs); a.compte[0] = 0; pieces = []; NU, BASV, HAUTV = 1.15, -2.56, .62
def piece(t, f, *x, **k):
    o = a.compte[0]; f(*x, **k); q = np.concatenate(a.P)[o:]; pieces.append([a.compte[0] - o, *((q.min(0) + q.max(0)) / 2), t])
def boite(t, *x, **k): piece(t, a.boite, 'A', *x, **k)
for i, (e, w) in enumerate(((.10, 1.98), (.03, 1.90), (-.06, 1.80))): boite(.2 + .1 * i, NU - .92 - e, NU + .92 + e, BASV - .44 + i * .14, BASV - .30 + i * .14, 0, w)
for u in np.linspace(NU - .8, NU + .8, 6):                     # consoles sous le socle
    for k in range(3): boite(.1, u - .05, u + .05, BASV - .56 - k * .1, BASV - .44, 1.29 if k < 2 else 1.29, 1.86 - k * .18)
boite(.5, NU - .22, NU + .84, -.60, HAUTV - .05, 0, .66)          # pile posée sur la berge
boite(.7, NU - .84, NU + .84, BASV - .02, HAUTV, .64, .82)
for s in (-1, 1):
    boite(.9, *sorted((NU + s * .56, NU + s * .84)), BASV - .02, HAUTV, .82, 1.22)
    for k, v in enumerate((BASV + .10, BASV + 1.02, -.62)): boite(1. + .1 * k, *sorted((NU + s * .54, NU + s * .88)), v, v + .07, .60, 1.28)
    for k in range(9): boite(1.1 + .03 * k, *sorted((NU + s * .64, NU + s * .76)), BASV + .26 + k * .27, BASV + .40 + k * .27, 1.21, 1.235, a.LUEUR if k % 3 == 1 else a.PIERRE, .003)
def arche():
    r, c = .56, HAUTV - .72; t = np.linspace(np.pi, 0, 19); ar = [(NU + r * np.cos(x), c + r * np.sin(x)) for x in t]
    for (x0, y0), (x1, y1) in zip(ar[:-1], ar[1:]):
        a.poly('A', [(x0, y0, 1.22), (x1, y1, 1.22), (x1, HAUTV, 1.22), (x0, HAUTV, 1.22)], a.PIERRE, ((x0 + x1) / 2, HAUTV - .01, 1.))
        a.poly('A', [(x0, y0, .82), (x1, y1, .82), (x1, y1, 1.22), (x0, y0, 1.22)], a.PIERRE, ((x0 + x1) / 2, HAUTV + 1, 1.))
        n_ = lambda x, y, e: (NU + (x - NU) * e, c + (y - c) * e)
        for e0, e1, w in ((1., 1.13, 1.26),):                    # archivolte
            q = [n_(x0, y0, e0), n_(x1, y1, e0), n_(x1, y1, e1), n_(x0, y0, e1)]; m = np.mean(q, 0); a.poly('A', [(*p, w) for p in q], a.PIERRE, (*m, 1.1))
            for i, j in ((0, 1), (3, 2)): a.poly('A', [(*q[i], 1.2), (*q[j], 1.2), (*q[j], w), (*q[i], w)], a.PIERRE, (*m, 1.23))
piece(1.5, arche)
for i, (e, w) in enumerate(((.06, 1.30), (.11, 1.36), (.02, 1.26))): boite(1.7 + .1 * i, NU - .84 - e, NU + .84 + e, HAUTV + i * .07, HAUTV + .07 + i * .07, .58, w)

def statue(h=.017):
    """porteuse d'eau : robe à plis, voile, cruche à l'épaule. x de côté, y vers le haut du monde, z vers l'extérieur"""
    from skimage.measure import marching_cubes
    ax = [np.arange(-.62, .66, h), np.arange(-.03, 3.06, h), np.arange(-.52, .56, h)]; X, Y, Z = np.meshgrid(*ax, indexing='ij')
    def dans(x, pts): return np.interp(x, *zip(*pts))
    def union(p, q, k): e = np.clip(.5 + .5 * (q - p) / k, 0, 1); return q * (1 - e) + p * e - k * e * (1 - e)
    def capsule(p, q, r0, r1):
        p, q = np.array(p), np.array(q); d = q - p; t = np.clip(((X - p[0]) * d[0] + (Y - p[1]) * d[1] + (Z - p[2]) * d[2]) / (d @ d), 0, 1)
        return np.sqrt((X - p[0] - t * d[0])**2 + (Y - p[1] - t * d[1])**2 + (Z - p[2] - t * d[2])**2) - (r0 + (r1 - r0) * t)
    def boule(c, r): q = np.sqrt(((X - c[0]) / r[0])**2 + ((Y - c[1]) / r[1])**2 + ((Z - c[2]) / r[2])**2); return (q - 1) * min(r)
    cx = dans(Y, ((0, 0), (.8, .015), (1.35, .055), (1.9, .0), (2.3, -.01))); cz = dans(Y, ((0, 0), (1.3, .02), (2.2, -.01)))
    rx = dans(Y, ((0, .40), (.12, .37), (.7, .30), (1.32, .295), (1.62, .215), (1.98, .275), (2.16, .27), (2.27, .15), (2.4, .08))); rz = rx * dans(Y, ((0, .86), (1.3, .84), (1.7, .80), (2.0, .72), (2.3, .7)))
    x, z = X - cx, Z - cz; th = np.arctan2(x / 1.0, z); bas = np.clip((1.62 - Y) / .9, 0, 1)
    pli = np.abs(np.sin(th * 7 + 1.1 * np.sin(Y * 1.7) + .6 * np.sin(th * 3)))**.7 - .6; pli2 = np.sin(th * 3.5 - Y * 7.5) * np.exp(-((Y - 1.78) / .3)**2)
    corps = (np.sqrt((x / rx)**2 + (z / rz)**2) - 1) * np.minimum(rx, rz) - .045 * pli * bas - .012 * pli2
    corps = np.maximum(corps, Y - 2.34); genou = boule((.13, .86, .20), (.13, .30, .12)); corps = union(corps, genou, .12)
    ceint = np.maximum(np.abs(Y - 1.60 - .02 * np.sin(th)) - .028, (np.sqrt((x / (rx + .02))**2 + (z / (rz + .02))**2) - 1) * .22); corps = union(corps, ceint, .02)
    pan = np.maximum(np.maximum(np.abs(x + .02 + (Y - 1.6) * .28) - .13 + .02 * np.sin(Y * 9), np.abs(z - rz * .98) - .035), np.maximum(Y - 1.62, .62 - Y)); corps = union(corps, pan - .012 * np.sin((X + Y * .28) * 60), .03)
    tete = union(boule((-.02, 2.58, .035), (.118, .155, .135)), boule((-.02, 2.50, .075), (.075, .085, .085)), .04)
    tete = union(tete, capsule((-.02, 2.625, .165), (-.02, 2.548, .205), .013, .024), .014); tete = np.maximum(tete, -boule((-.070, 2.603, .166), (.036, .024, .040))); tete = np.maximum(tete, -boule((.030, 2.603, .166), (.036, .024, .040)))
    tete = union(tete, boule((-.02, 2.490, .160), (.034, .013, .018)), .008); cou = capsule((-.01, 2.2, -.01), (-.02, 2.48, .02), .082, .068)
    voile = np.maximum(boule((-.02, 2.60, -.015), (.162, .19, .165)), -(boule((-.02, 2.56, .14), (.108, .165, .15)))); chute = capsule((-.02, 2.55, -.09), (.0, 1.55, -.20), .135, .20) - .014 * np.sin(np.arctan2(X, Z + .1) * 11)
    f = union(corps, cou, .05); f = union(f, tete, .015); f = union(f, voile, .02); f = union(f, chute, .05)
    # bras levé vers la cruche, autre bras qui tient le pan
    f = union(f, capsule((-.235, 2.10, .0), (-.42, 1.80, .13), .088, .070), .05); f = union(f, capsule((-.42, 1.80, .13), (-.33, 2.23, .17), .064, .046), .025); f = union(f, boule((-.325, 2.28, .15), (.05, .075, .04)), .02)
    f = union(f, capsule((.245, 2.10, .0), (.365, 1.72, .03), .085, .066), .05); f = union(f, capsule((.365, 1.72, .03), (.20, 1.42, .25), .060, .043), .025); f = union(f, boule((.18, 1.39, .26), (.055, .05, .04)), .02)
    c, s = np.cos(.32), np.sin(.32); jx, jy, jz = X + .345, Y - 2.30, Z + .015; jx, jy = jx * c + jy * s, -jx * s + jy * c
    jr = dans(jy, ((-.05, .07), (.0, .09), (.16, .165), (.27, .165), (.40, .075), (.47, .062), (.53, .10), (.55, .10))); cr = np.maximum(np.maximum(np.sqrt(jx**2 + jz**2) - jr, jy - .55), -.03 - jy)
    cr = np.maximum(cr, -np.maximum(np.sqrt(jx**2 + jz**2) - jr + .03, .42 - jy)); f = union(f, cr, .015)
    f = np.maximum(f, -.0 - Y); V, F, _, _ = marching_cubes(gaussian_filter(f, .6), 0.); G = np.gradient(gaussian_filter(f, .6)); N = np.stack([map_coordinates(q, V.T, order=1) for q in G], 1); N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
    return V * h + [ax[0][0], ax[1][0], ax[2][0]], N, F
sv, sn, sf = statue(); ech = .93; pied = a.monde('A', (NU, BASV - .02, 1.36))[0]; o = a.compte[0]
a.P.append(sv * ech + pied); a.N.append(sn); a.M.append(np.full(len(sv), MARBRE)); a.F.extend(map(tuple, sf + o)); a.compte[0] += len(sv); pieces.append([len(sv), pied[0], pied[1], pied[2], 2.1])
a.blocs.append((pied + [-.28, 0, -.2], pied + [.28, 2.2, .2]))
gp, gn, gm, gf = np.concatenate(a.P), np.concatenate(a.N), np.concatenate(a.M), np.array(a.F)
r = (np.cross(gp[gf[:, 1]] - gp[gf[:, 0]], gp[gf[:, 2]] - gp[gf[:, 0]]) * gn[gf[:, 0]]).sum(1) < 0; gf[r] = gf[r][:, ::-1]
blocs += a.blocs[avant:]; print('statue', len(sv), 'sommets, niche', len(gp) - len(sv))

# ---------- les places libres ----------
def terrain(f):
    """hauteur du sol, ce qui est interdit, et la distance aux grands murs"""
    U, V, W = a.REP[f]; H = np.zeros((n, n)); non = np.zeros((n, n), bool)
    def zone(u, v, e=0): return np.ix_((g > u[0] - e) & (g < u[1] + e), (g > v[0] - e) & (g < v[1] + e))
    for lo, hi in a.blocs:
        q = np.array([lo, hi]); u, v, w = np.sort(q @ U), np.sort(q @ V), np.sort(q @ W) - a.B
        if w[1] < .02 or w[0] < -1.5 or w[0] > 2.6: continue
        z = zone(u, v); H[z] = np.maximum(H[z], w[1])
    for fa, u0, u1, v0, v1, *_ in a.nappes:
        if fa == f: non[zone((u0, u1), (v0, v1), .16)] = True
    for u, v, r in dict(A=[(.45, 2.0, 1.30), (-.85, 3.65, .50), (1.75, 3.75, .44), (4.05, .6, .38), (3.1, -3.5, .6), (0, -3.5, .36)], B=[(.1, -.35, 1.38), (-3.3, 3.25, .62), (-1.95, 3.4, .46), (0, 3.4, .42), (3.85, .4, .46), (3.85, 3.3, .42)])[f]:
        non |= (np.abs(g[:, None] - u) < r * .93) & (np.abs(g - v) < r * .93)
    for u, v in dict(A=[((.05, .85), (-.6, .95)), ((1.6, 2.35), (-3.05, -2.7)), ((NU - .96, NU + .96), (-3.02, .84))], B=[((-.35, .5), (1.0, 2.75))])[f]: non[zone(u, v, .03)] = True
    for fa, u, v, *_ in a.ARBRES:
        if fa == f: non |= np.hypot(g[:, None] - u, g - v) < .17
    non |= (np.abs(g[:, None]) > 4.12) | (np.abs(g) > 4.28); grand = (H > .5) | non
    return H, non, distance_transform_edt(~(H > 1.0)) * PAS, distance_transform_edt(~non) * PAS
def lisse(q, s): q = gaussian_filter(q, s, mode='wrap'); return (q - q.mean()) / q.std()
def bloc(f, u, v, w, hu, hv, h, an, retrait, mat, teinte, sol): cases.append(np.array([[*a.monde(f, (u, v, w))[0], hu, hv, h, 'AB'.index(f) + .1 + mat * 4, an, retrait, teinte, w - sol]]))
def maison(f, u, v, sol, hu, hv, h, an, haut):
    """un corps, une ou deux reprises en retrait, puis ce qui la rend habitée"""
    t = R.random(); c, s = np.cos(an), np.sin(an)
    def b(x, y, w, *r): bloc(f, u + x * c - y * s, v + x * s + y * c, sol + w, *r, t, sol)
    ni = max(1, round(h / ETAGE)); h = ni * ETAGE; x = y = 0.; w = 0.; hu0, hv0 = hu, hv
    reste = ni; etages = []
    while reste > 0 and len(etages) < 4:
        k = reste if min(hu, hv) < .075 or R.random() < .25 else max(1, int(np.ceil(reste * R.uniform(.35, .75)))); etages.append((x, y, w, hu, hv, k * ETAGE)); w += k * ETAGE; reste -= k
        ru, rv = R.uniform(.02, .32, 2) * [hu, hv]; dx, dy = R.choice([-1, 1], 2); x += dx * ru * .9; y += dy * rv * .9; hu -= ru; hv -= rv
    for i, (x, y, w, hu, hv, hh) in enumerate(etages):
        dernier = i == len(etages) - 1; b(x, y, w, hu, hv, hh, an, 0, MUR); b(x, y, w + hh - .012, hu + .012, hv + .012, .016, an, 0, CORNICHE)
        if hh > .25: b(x, y, w + ETAGE * int(R.integers(1, round(hh / ETAGE))) - .006, hu + .007, hv + .007, .010, an, 0, CORNICHE)
        if not dernier:                                          # la terrasse laissée libre : garde-corps, treille ou jardin
            for sx, sy, lx, ly in ((-1, 0, .005, hv), (1, 0, .005, hv), (0, -1, hu, .005), (0, 1, hu, .005)): b(x + sx * hu, y + sy * hv, w + hh, lx, ly, .024, an, 0, CORNICHE)
            if R.random() < .5: q = R.choice([-1, 1], 2); b(x + q[0] * hu * .80, y + q[1] * hv * .80, w + hh, hu * .16, hv * .16, .02 + .03 * R.random(), an, .01, VERT)
        elif R.random() < .56 and min(hu, hv) > .05:               # toit de tuiles
            b(x, y, w + hh + .004, hu + .026, hv + .026, .012, an, 0, BOIS); m = min(hu, hv); b(x, y, w + hh + .015, hu + .03, hv + .03, m * R.uniform(.55, .8), an, m * R.uniform(.8, 1.05), TOIT)
        else:
            for sx, sy, lx, ly in ((-1, 0, .006, hv), (1, 0, .006, hv), (0, -1, hu, .006), (0, 1, hu, .006)): b(x + sx * hu, y + sy * hv, w + hh, lx, ly, .026, an, 0, CORNICHE)
            if R.random() < .6: b(x + R.uniform(-.4, .4) * hu, y + R.uniform(-.4, .4) * hv, w + hh, .4 * hu, .38 * hv, .065, an, 0, MUR)
            else:
                for p in np.linspace(-.75, .75, 4): b(x + p * hu, y, w + hh + .06, .005, hv * .85, .007, an, 0, BOIS)
                for p in (-.7, .7):
                    for q in (-.75, .75): b(x + p * hu, y + q * hv, w + hh, .006, .006, .06, an, 0, BOIS)
        for _ in range(R.integers(1, 4)):                        # balcons et avancées
            if hh < ETAGE * 1.5: break
            z = w + ETAGE * int(R.integers(1, max(2, round(hh / ETAGE)))); d = R.integers(4); q = R.uniform(-.5, .5); l = R.uniform(.25, .5); pr = R.uniform(.014, .03)
            px, py, lx, ly = [(hu + pr, q * hv, pr, l * hv), (-hu - pr, q * hv, pr, l * hv), (q * hu, hv + pr, l * hu, pr), (q * hu, -hv - pr, l * hu, pr)][d]
            if R.random() < .35 and z + ETAGE < w + hh: b(x + px, y + py, z, lx, ly, ETAGE, an, 0, MUR); b(x + px, y + py, z + ETAGE - .004, lx + .006, ly + .006, .012, an, 0, CORNICHE)
            else: b(x + px, y + py, z, lx, ly, .010, an, 0, CORNICHE); b(x + px + np.sign(px) * pr * .85 * (d < 2), y + py + np.sign(py) * pr * .85 * (d > 1), z + .01, lx if d > 1 else .003, ly if d < 2 else .003, .026, an, 0, BOIS)
    q = np.array([[-hu0, -hv0], [hu0, -hv0], [hu0, hv0], [-hu0, hv0]]) * .9 @ np.array([[c, s], [-s, c]]) + [u, v]; k = a.monde(f, [[*q.min(0), sol], [*q.max(0), sol + h * .85]]); blocs.append((k.min(0), k.max(0)))
def arbuste(f, u, v, sol, r, h):
    bloc(f, u, v, sol, .009, .009, h, 0, .004, BOIS, .5, sol); U, V, W = a.REP[f]; m = int(62 * (r / .1)**1.3) + 8; q = R.normal(size=(m, 3)); q /= np.linalg.norm(q, axis=1, keepdims=True); c = a.monde(f, (u, v, sol + h))[0]
    e = np.where(R.random() < .35, 2.1, 1.15); p = q * R.uniform(.62, 1., (m, 1)) * [r, r, r * e]; w = (p[:, 2] / (r * e) + 1) / 2
    feuilles.append(np.c_[c + p[:, :1] * U + p[:, 1:2] * V + p[:, 2:] * W + W * r * e * .55, q[:, :1] * U + q[:, 1:2] * V + q[:, 2:] * W, np.full(m, .075) * R.uniform(.8, 1.3, m), np.zeros(m), R.random(m), .35 + .65 * w])
total = 0
for f in 'AB':
    H, non, mur, bord = terrain(f); pris = non.copy(); sens = lisse(R.normal(size=(n, n)), 45) * .16; releve = lisse(R.normal(size=(n, n)), 26); m0 = total
    for taille, essais in ((.21, 5000), (.16, 9000), (.115, 16000), (.08, 26000)):
        for _ in range(essais):
            i, j = R.integers(8, n - 8, 2)
            if pris[i, j]: continue
            u, v = g[i], g[j]; hu, hv = taille * R.uniform(.72, 1.12, 2) * R.permutation([1., R.uniform(.65, 1.)]); an = sens[i, j] + R.normal(0, .035); c, s = np.cos(an), np.sin(an); k = int((hu + hv) / PAS) + 2
            I = slice(max(0, i - k), i + k + 1); J = slice(max(0, j - k), j + k + 1); du, dv = g[I][:, None] - u, g[J] - v; x, y = np.abs(du * c + dv * s), np.abs(-du * s + dv * c); z = (x < hu + .004) & (y < hv + .004)
            if pris[I, J][z].any() or np.ptp(H[I, J][z]) > .12: continue
            sol = H[I, J][z].min();
            if sol > 1.75: continue
            # la ville monte vers les grands murs et descend vers l'eau
            pente = np.exp(-max(0, mur[i, j] - hu) / .38) if sol < .5 else .25; h = (.12 + .95 * pente * (.65 + .35 * R.random()) + .13 * releve[i, j]) * (.62 + 1.9 * taille) + .10 * R.random(); h = float(np.clip(h, .1, .3 if bord[i, j] < .12 else 1.15))
            maison(f, u, v, sol, hu, hv, h, an, 0); pris[I, J] |= (x < hu + .012) & (y < hv + .012); total += 1
    libre = distance_transform_edt(~pris) * PAS; nb = 0
    for _ in range(26000):
        i, j = R.integers(8, n - 8, 2)
        if libre[i, j] < .035 or H[i, j] > 1.75 or releve[i, j] < -.9: continue
        r = min(.13, libre[i, j] * R.uniform(1.1, 1.7)); arbuste(f, g[i], g[j], H[i, j], r, R.uniform(.05, .16)); libre[(g[:, None] - g[i])**2 + (g - g[j])**2 < (r * 1.5)**2] = 0; nb += 1
    print(f, total - m0, 'maisons', nb, 'arbres')
C, L = np.concatenate(cases), np.concatenate(feuilles); M = a.DEMI

# ---------- demi-tour, ombres douces, écriture ----------
C2 = C.copy(); C2[:, :3] = C[:, :3] @ M; C2[:, 6] += 2; C = np.r_[C, C2]; L2 = L.copy(); L2[:, :3] = L[:, :3] @ M; L2[:, 3:6] = L[:, 3:6] @ M; L = np.r_[L, L2]
gf = np.r_[gf, gf + len(gp)]; gp, gn, gm = np.r_[gp, gp @ M], np.r_[gn, gn @ M], np.r_[gm, gm]; pieces += [[p[0], -p[1], p[2], -p[3], p[4]] for p in pieces]
blocs += [(np.minimum(x @ M, y @ M), np.maximum(x @ M, y @ M)) for x, y in blocs]
fiche = json.load(open(f'{D}/cube.json')); e = fiche['index']['recoins']; NO = 128; rec = np.fromfile(f'{D}/cube.bin', 'uint8', NO**3 * 2, offset=e['o']).reshape(NO, NO, NO, 2).astype(np.float32) / 255
bo = np.linspace(-8.6, 8.6, NO + 1); pas = bo[1] - bo[0]; occ = np.zeros((NO,) * 3, np.float32)
for lo, hi in blocs:
    t = [np.clip((np.minimum(bo[1:], hi[i]) - np.maximum(bo[:-1], lo[i])) / pas, 0, 1) for i in range(3)]; w = [np.nonzero(x)[0] for x in t]
    if min(map(len, w)) == 0: continue
    s = tuple(slice(x[0], x[-1] + 1) for x in w); v = [t[i][s[i]] for i in range(3)]; occ[s] = np.minimum(1, occ[s] + v[0][:, None, None] * v[1][:, None] * v[2])
occ = np.stack([gaussian_filter(occ, .15 / pas), gaussian_filter(occ, .5 / pas)], -1).transpose(2, 1, 0, 3); rec = np.minimum(1, rec + occ * [.8, .7])
index = {}; blob = bytearray()
def ecrire(nom, tab, typ, c):
    while len(blob) % 4: blob.append(0)
    t = np.ascontiguousarray(tab, dtype=typ); index[nom] = dict(o=len(blob), n=int(t.size // c), c=c, t=typ); blob.extend(t.tobytes())
ecrire('blocs', C, 'float32', 11); ecrire('feuilles', L, 'float32', 10); ecrire('grand_p', np.c_[np.round(gp / 9 * 32767), gm * 4096], 'int16', 4); ecrire('grand_n', np.c_[np.round(gn * 127), 0 * gm], 'int8', 4); ecrire('grand_i', gf, 'uint32', 1); ecrire('recoins', np.round(rec * 255), 'uint8', 2)
open(f'{D}/ville.bin', 'wb').write(blob); json.dump(dict(index=index, pieces=[[int(p[0]), *(round(float(x), 3) for x in p[1:])] for p in pieces]), open(f'{D}/ville.json', 'w'), separators=(',', ':'))
print(total * 2, 'maisons', len(C), 'blocs', len(L), 'feuilles', len(gf), 'triangles de niche', len(blob), 'octets')
