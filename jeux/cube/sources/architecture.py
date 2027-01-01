"""Le palais autour du cube : chaque face est un sol, sa pesanteur tire vers le mur.
Repère d'une face : u de côté, v vers le haut du monde, w vers l'extérieur, zéro sur le mur (4,5 du centre).
On bâtit deux faces, puis un demi-tour donne les deux autres."""
import numpy as np
B = 4.5; BAS, HAUT = .45, 2.1          # niveau de l'eau au sol, et sur les aqueducs
PIERRE, TUILE, LUEUR, MOSAIQUE, MOUSSE, OR = range(6)
X, Y, Z = np.eye(3)
REP = dict(A=(X, Y, Z), B=(-Z, Y, X), dessus=(X, -Z, Y), dessous=(X, Z, -Y))
def monde(f, p):
    U, V, W = REP[f]; p = np.atleast_2d(np.asarray(p, float)); return p[:, :1] * U + p[:, 1:2] * V + (B + p[:, 2:3]) * W
P, N, M, F, blocs = [], [], [], [], []; compte = [0]
def poly(f, pts, mat, vers):
    """facette plane convexe ; vers : un point à l'intérieur du volume"""
    q = monde(f, pts); c = monde(f, vers)[0]; n = np.cross(q[1] - q[0], q[2] - q[0]); l = np.linalg.norm(n)
    if l < 1e-9: return
    n /= l
    if n @ (q[0] - c) < 0: q = q[::-1]; n = -n
    o = compte[0]; P.append(q); N.append(np.tile(n, (len(q), 1))); M.append(np.full(len(q), mat)); F.extend((o, o + i, o + i + 1) for i in range(1, len(q) - 1)); compte[0] += len(q)
def boite(f, u0, u1, v0, v1, w0, w1, mat=PIERRE, ch=.022, dessus=None):
    if min(u1 - u0, v1 - v0, w1 - w0) < .004: return
    lo, hi = np.array([u0, v0, w0]), np.array([u1, v1, w1]); c = (lo + hi) / 2; h = (hi - lo) / 2; ch = min(ch, h.min() * .45)
    for a in range(3):
        b, d = (a + 1) % 3, (a + 2) % 3
        for s in (-1, 1):
            q = []
            for sb, sd in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = c.copy(); p[a] += s * h[a]; p[b] += sb * (h[b] - ch); p[d] += sd * (h[d] - ch); q.append(p)
            poly(f, q, dessus if dessus is not None and a == 2 and s == 1 else mat, c)
            for t in (-1, 1):
                q = []
                for x, y, e in ((0, ch, -1), (0, ch, 1), (ch, 0, 1), (ch, 0, -1)):
                    p = c.copy(); p[a] += s * (h[a] - x); p[b] += t * (h[b] - y); p[d] += e * (h[d] - ch); q.append(p)
                poly(f, q, mat, c)
    k = monde(f, [lo, hi]); blocs.append((k.min(0), k.max(0)))
def tour(f, u, v, profil, mat, n=28):
    """solide de révolution autour de w ; profil : (rayon, hauteur)"""
    T = np.linspace(0, 2 * np.pi, n + 1)
    for (r0, w0), (r1, w1) in zip(profil[:-1], profil[1:]):
        nr, nw = (w1 - w0), -(r1 - r0); l = np.hypot(nr, nw) or 1; o = compte[0]
        U_, V_, W_ = REP[f]
        for r, w in ((r0, w0), (r1, w1)):
            P.append(monde(f, np.c_[u + r * np.cos(T), v + r * np.sin(T), np.full(n + 1, w)]))
            N.append((np.cos(T)[:, None] * U_ + np.sin(T)[:, None] * V_) * nr / l + W_ * nw / l); M.append(np.full(n + 1, mat))
        for i in range(n): F.extend([(o + i, o + i + 1, o + n + 1 + i), (o + n + 1 + i, o + i + 1, o + n + 2 + i)])
        compte[0] += 2 * (n + 1)
    r = max(p[0] for p in profil) * .75; k = monde(f, [[u - r, v - r, profil[0][1]], [u + r, v + r, profil[-1][1]]]); blocs.append((k.min(0), k.max(0)))
def coupole(f, u, v, r, w, mat=TUILE):
    tour(f, u, v, [(r * 1.12, w), (r * 1.12, w + .07), (r, w + .07)], PIERRE); a = np.linspace(0, np.pi / 2, 12)
    tour(f, u, v, [(r * np.cos(x)**.82 + .012, w + .07 + r * 1.12 * np.sin(x)) for x in a], mat)
    h = w + .07 + r * 1.12; tour(f, u, v, [(.05, h - .02), (.03, h + .06), (.055, h + .12), (.03, h + .18), (.004, h + .40)], OR, 12)
def colonne(f, u, v, w0, w1, r=.055):
    boite(f, u - r * 1.6, u + r * 1.6, v - r * 1.6, v + r * 1.6, w0, w0 + .06, ch=.01); boite(f, u - r * 1.7, u + r * 1.7, v - r * 1.7, v + r * 1.7, w1 - .07, w1, ch=.01)
    tour(f, u, v, [(r * 1.25, w0 + .06), (r, w0 + .12), (r * .86, w1 - .13), (r * 1.3, w1 - .07)], PIERRE, 14)
def arcade(f, axe, a0, a1, lat, larg, h, baie=.95, ep=None):
    """mur percé d'arches ; axe 'u' ou 'v' : sens de la longueur ; lat : centre ; h : hauteur"""
    n = max(1, round((a1 - a0) / baie)); L = (a1 - a0) / n; pil = min(.13, L * .17); r = L / 2 - pil; wa = h - r - .13; l0, l1 = lat - larg / 2, lat + larg / 2
    def q(a, l, w): return (a, l, w) if axe == 'u' else (l, a, w)
    def bo(a, b, w0, w1, e=0): boite(f, *((a, b, l0 - e, l1 + e) if axe == 'u' else (l0 - e, l1 + e, a, b)), w0, w1)
    for i in range(n + 1):
        c = a0 + i * L; g = max(a0, c - pil); d = min(a1, c + pil); bo(g, d, 0, wa); bo(g - .03, d + .03, wa - .07, wa, .03); bo(g - .04, d + .04, 0, .12, .04)
    t = np.linspace(np.pi, 0, 15)
    for i in range(n):
        c = a0 + (i + .5) * L; ar = [(c + r * np.cos(x), wa + r * np.sin(x)) for x in t]; ar = [(c - L / 2, wa)] + ar + [(c + L / 2, wa)]
        for (x0, y0), (x1, y1) in zip(ar[:-1], ar[1:]):
            for l in (l0, l1): poly(f, [q(x0, l, y0), q(x1, l, y1), q(x1, l, h), q(x0, l, h)], PIERRE, q((x0 + x1) / 2, (l0 + l1) / 2, h - .01))
            poly(f, [q(x0, l0, y0), q(x1, l0, y1), q(x1, l1, y1), q(x0, l1, y0)], PIERRE, q((x0 + x1) / 2, (l0 + l1) / 2, h + 1))
    k = monde(f, [q(a0, l0, h - .22), q(a1, l1, h)]); blocs.append((k.min(0), k.max(0)))
def porte(f, u, v, larg, haut, prof=.03):
    """baie éclairée, dressée dans le plan du mur"""
    t = np.linspace(0, np.pi, 13); r = larg / 2
    def forme(e): return [(u - r - e, v - e)] + [(u - (r + e) * np.cos(x), v + haut - r + (r + e) * np.sin(x)) for x in t] + [(u + r + e, v - e)]
    for e, w, m in ((.09, prof, PIERRE), (0, prof + .012, LUEUR)):
        c = forme(e); poly(f, [(a, b, w) for a, b in c], m, (u, v + haut / 2, -1))
        for (a, b), (c_, d) in zip(c, c[1:] + c[:1]): poly(f, [(a, b, 0), (c_, d, 0), (c_, d, w), (a, b, w)], PIERRE, (u, v + haut / 2, w / 2))

# ---------- eau ----------
nappes, rubans, chocs = [], [], []
def bassin(f, u0, u1, v0, v1, h, sens, ouvert=(), fond=None, bord=.14, porte_=True):
    """nappe plane et son auge ; ouvert : (côté, de, à) où le rebord s'interrompt"""
    nappes.append((f, u0, u1, v0, v1, h, sens)); fo = h - .38 if fond is None else fond
    boite(f, u0 - bord, u1 + bord, v0 - bord * 0, v1 + bord * 0, fo - .14, fo, dessus=MOSAIQUE, ch=.004)
    for c, x, y in ouvert:                 # le passage vers le canal voisin
        x, y = max(x, (v0 if c in 'gd' else u0)), min(y, (v1 if c in 'gd' else u1))
        z = dict(g=(u0 - .07, u0, x, y), d=(u1, u1 + .07, x, y), b=(x, y, v0 - .07, v0), h=(x, y, v1, v1 + .07))[c]
        nappes.append((f, *z, h, sens)); boite(f, *z, fo - .14, fo, dessus=MOSAIQUE, ch=.002)
    for cote, (a0, a1) in dict(g=(v0, v1), d=(v0, v1), b=(u0, u1), h=(u0, u1)).items():
        libres = [(a0 - (bord if cote in 'bh' else 0), a1 + (bord if cote in 'bh' else 0))]
        for c, x, y in ouvert:
            if c == cote: libres = [s for a, b in libres for s in ((a, min(b, x)), (max(a, y), b)) if s[1] - s[0] > .01]
        for a, b in libres:
            w0, w1 = fo - .14, h + .13
            z = dict(g=(u0 - bord, u0, a, b), d=(u1, u1 + bord, a, b), b=(a, b, v0 - bord, v0), h=(a, b, v1, v1 + bord))[cote]
            boite(f, *z, w0, w1)
def ruban(pts, lat, larg, vit=None, T=None, ecume=(0, 1), evase=.0, gouttes=1.):
    pts = np.asarray(pts, float); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
    if T is None:
        v = np.interp(s / s[-1], np.linspace(0, 1, len(vit)), vit); T = np.r_[0, np.cumsum(np.diff(s) / ((v[1:] + v[:-1]) / 2))]
    n = max(24, int(s[-1] / .06)); x = np.linspace(0, s[-1], n + 1); p = np.stack([np.interp(x, s, pts[:, i]) for i in range(3)], 1); t = np.interp(x, s, T)
    tg = np.gradient(p, axis=0); tg /= np.linalg.norm(tg, axis=1, keepdims=True); L = np.tile(np.asarray(lat, float), (len(p), 1)); nn = np.cross(L, tg); nn /= np.linalg.norm(nn, axis=1, keepdims=True)
    rubans.append(dict(p=p, t=t, n=nn, l=L, larg=larg, ec=np.interp(x / s[-1], np.linspace(0, 1, len(ecume)), ecume), ev=evase, g=gouttes))
def bez(*c, n=160):
    c = np.array(c, float); t = np.linspace(0, 1, n)[:, None]; k = len(c) - 1
    from math import comb
    return sum(comb(k, i) * (1 - t)**(k - i) * t**i * c[i] for i in range(k + 1))
def choc(p, haut, r): chocs.append((np.asarray(p, float), np.asarray(haut, float), r))
def chute(f, u, v, sens, vit, h0, h1, larg):
    """tombe vers le mur de la face"""
    g = 4.2; tf = np.sqrt(2 * (h0 - h1) / g); t = np.linspace(-.18, tf, 90); tt = np.maximum(t, 0)
    q = np.c_[np.full(90, u), v + sens * vit * t, h0 + .01 - g * tt**2 / 2]; ruban(monde(f, q), REP[f][0] * -sens, larg, T=t + .18, ecume=(.1, .55, 1), evase=.12)
    choc(monde(f, [u, v + sens * vit * tf, h1])[0], REP[f][2], larg * .62)
def montee(f, u, v0, v1, h0, h1, larg, n=6):
    """l'eau gravit un escalier"""
    dv, dh = (v1 - v0) / n, (h1 - h0) / n; pts = [(u, v0 - .12, h0 + .01)]
    for i in range(n):
        v, h = v0 + i * dv, h0 + (i + 1) * dh; boite(f, u - larg / 2, u + larg / 2, v, v + dv, 0, h - .07, dessus=MOSAIQUE)
        for c in (-1, 1): x = u + c * (larg / 2 + .07); boite(f, x - .07, x + .07, v, v + dv, 0, h + .16)
        pts += [(u, v - .035, h - dh + .015), (u, v - .03, h - .02), (u, v + .05, h + .035), (u, v + dv * .55, h - .015)]
    pts.append((u, v1 + .12, h1 + .01)); p = np.array(pts); s = np.linspace(0, len(p) - 1, 400); q = np.stack([np.interp(s, range(len(p)), p[:, i]) for i in range(3)], 1)
    from scipy.ndimage import gaussian_filter1d
    q = gaussian_filter1d(q, 3.2, axis=0, mode='nearest'); ruban(monde(f, q), -REP[f][0], larg * .98, vit=(1.4, 2.2, 2.2, 1.4), ecume=(.35, .8, .8, .35), gouttes=.5)
def aqueduc(f, u, v0, v1, larg, sens, ouvert):
    bassin(f, u - larg / 2, u + larg / 2, v0, v1, HAUT, (0, sens), ouvert, fond=HAUT - .30)
    arcade(f, 'v', v0, v1, u, larg + .16, HAUT - .43)
    for c in (-1, 1): boite(f, u + c * (larg / 2 + .17) - .05, u + c * (larg / 2 + .17) + .05, v0, v1, HAUT - .52, HAUT - .42)
K = 1.1    # largeur des canaux

def batir():
    # le cube de pierre, ses corniches et ses chaînages
    for f in 'AB':
        boite(f, -4.5, 4.5, -4.42, 4.42, -.5, 0, ch=.004)
        for s in (-1, 1):
            c = {('A', 1): -2.4, ('B', -1): 2.4}.get((f, s)); e = K / 2 + .02          # la corniche s'ouvre là où un lac déborde
            for lon, v0, v1, w0, w1 in ((4.62, 4.36, 4.60, -.3, .16), (4.70, 4.60, 4.74, -.35, .26)):
                for u0, u1 in ([(-lon, lon)] if c is None else [(-lon, c - e), (c + e, lon)]): boite(f, u0, u1, min(s * v0, s * v1), max(s * v0, s * v1), w0, w1)
            if c is not None: boite(f, c - e, c + e, min(s * 4.2, s * 4.44), max(s * 4.2, s * 4.44), -.35, .02, MOSAIQUE, .004)
            boite(f, s * 4.5 - .34 if s > 0 else -4.56, 4.56 if s > 0 else -4.16, -4.36, 4.36, -.1, .06)
    # --- face A : du lac du haut au grand saut ---
    a = -2.4
    bassin('dessus', a - K / 2, a + K / 2, -6.3, -4.3, .15, (0, -1), [('b', a - K / 2, a + K / 2), ('h', a - K / 2, a + K / 2)], fond=-.12)
    ruban(monde('A', [(a, .15 + B - .3 + .3 * np.cos(x), HAUT - .3 + .3 * np.sin(x)) for x in np.linspace(-.35, np.pi / 2 + .2, 50)]), -X, K, vit=(1.2, 1.5), ecume=(.0, .35, .1), gouttes=0)
    for c in (-1, 1): boite('A', a + c * (K / 2 + .07) - .07, a + c * (K / 2 + .07) + .07, 4.2, 4.78, HAUT - .46, HAUT + .13)
    aqueduc('A', a, .5, 4.35, K, -1, [('b', a - K / 2, a + K / 2), ('h', a - K / 2, a + K / 2)])
    chute('A', a, .5, -1, 2.0, HAUT, BAS, K)
    bassin('A', -3.9, -.9, -2.6, -.3, BAS, (.6, -.3), [('d', -1.9, -.8), ('b', a - K / 2, a + K / 2)])
    bassin('A', a - K / 2, a + K / 2, -4.4, -2.74, BAS, (0, -1), [('h', -9, 9), ('b', -9, 9)])
    ruban(monde('A', np.c_[np.full(160, a), bez((-4.3, BAS), (-6.3, BAS + .05), (-6.4, -.55), (-4.65, -1.1))]), -X, K, vit=(1.6, 4, 6), ecume=(.0, .6, 1), evase=.12); choc((a, -4.65, 3.4), -Y, .8)
    bassin('A', -.76, 2.16, -1.9, -.8, BAS, (1, 0), [('g', -9, 9), ('d', -9, 9)])
    bassin('A', 2.3, 4.2, -2.3, -.4, BAS, (.2, .7), [('g', -1.9, -.8), ('h', 3.25 - K / 2, 3.25 + K / 2)])
    montee('A', 3.25, -.4, 1.5, BAS, HAUT, K)
    aqueduc('A', 3.25, 1.5, 2.5, K, 1, [('b', -9, 9), ('h', -9, 9)])
    bassin('A', 3.25 - K / 2, 3.25 + K / 2, 2.64, 3.74, HAUT, (.7, .5), [('b', -9, 9), ('d', -9, 9)], fond=HAUT - .3); boite('A', 2.62, 3.88, 2.56, 3.86, 0, HAUT - .43)
    bassin('A', 3.94, 5.3, 2.64, 3.74, HAUT, (1, 0), [('g', -9, 9), ('d', -9, 9)], fond=HAUT - .3); arcade('A', 'u', 3.9, 4.5, 3.19, 1.26, HAUT - .43, .6); boite('A', 4.5, 5.0, 2.56, 3.82, HAUT - .75, HAUT - .43); boite('A', 4.5, 4.75, 2.56, 3.82, HAUT - 1.05, HAUT - .75)
    # le grand saut : d'une face à l'autre, à travers le vide
    q = bez((5.15, 3.19, 6.6), (7.2, 3.3, 6.65), (9.3, 3.0, 5.9), (9.2, 1.7, 3.0), (6.8, .8, 2.75), (4.95, .8, 2.75), n=260); ruban(q, -Y, K, vit=(1.8, 3.2, 4.2, 5.5), ecume=(.0, .35, .7, 1), evase=.15, gouttes=1.6); choc((4.95, .8, 2.75), X, .85)
    # --- face B : du grand saut au lac du haut ---
    b = 2.4
    bassin('B', -4.0, -1.6, -.4, 2.0, BAS, (-.1, -.6), [('b', -3.35, -2.25)])
    bassin('B', -3.35, -2.25, -3.1, -.54, BAS, (0, -1), [('h', -9, 9), ('b', -9, 9)])
    bassin('B', -3.35, -2.25, -4.1, -3.1, BAS, (.6, -.5), [('h', -9, 9), ('d', -9, 9)])
    bassin('B', -2.11, .96, -4.1, -3.1, BAS, (1, 0), [('g', -9, 9), ('d', -9, 9)])
    bassin('B', 1.1, 3.7, -4.1, -2.1, BAS, (.2, .8), [('g', -4.1, -3.1), ('h', b - K / 2, b + K / 2), ('b', b - K / 2, b + K / 2)])
    ruban([(4.65 + .3 * np.sin(x), -(4.35 + .3 * np.cos(x)), -b) for x in np.linspace(-1.1, np.pi / 2 + .3, 60)], Z, K, vit=(1.2, 1.5), ecume=(0, .35, .1), gouttes=0)
    for c in (-1, 1): boite('B', b + c * (K / 2 + .07) - .07, b + c * (K / 2 + .07) + .07, -4.78, -4.2, -.1, BAS + .13)
    montee('B', b, -2.1, -.2, BAS, HAUT, K)
    aqueduc('B', b, -.2, 4.35, K, 1, [('b', -9, 9), ('h', -9, 9)])
    q = bez((4.2, HAUT), (6.4, HAUT + .1), (7.7, .9), (6.9, -.7), (4.65, -1.05)); ruban(monde('B', np.c_[np.full(160, b), q]), -REP['B'][0], K, vit=(2, 3.2, 5.5), ecume=(.05, .6, 1), evase=.2, gouttes=1.4); choc((3.45, 4.65, -b), Y, .85)

    # --- bâtiments, dressés sur le mur ---
    def temple(f, u, v, r, h, n=8):
        for i, e in enumerate((.34, .20, .06)): tour(f, u, v, [(r + e, i * .09), (r + e, i * .09 + .09), (0, i * .09 + .09)], PIERRE, 40)
        for i in range(n): x = (i + .5) / n * 2 * np.pi; colonne(f, u + r * .88 * np.cos(x), v + r * .88 * np.sin(x), .27, h)
        tour(f, u, v, [(r * .55, .27), (r * .55, h)], LUEUR, 24); tour(f, u, v, [(r * 1.02, h), (r * 1.02, h + .16), (r * .8, h + .16), (r * .8, h + .42), (r * .9, h + .42)], PIERRE, 36); coupole(f, u, v, r * .80, h + .42)
    def tourelle(f, u, v, c, h, toit='pointe'):
        boite(f, u - c - .07, u + c + .07, v - c - .07, v + c + .07, 0, .16); boite(f, u - c, u + c, v - c, v + c, 0, h)
        for k in (.55, 1.): boite(f, u - c - .05, u + c + .05, v - c - .05, v + c + .05, h * k - .08, h * k)
        for s in (-1, 1):               # fenêtres sur les flancs, tournées vers le haut de la face
            for z in ((.18, .50),) + (((.62, .92),) if h > 1.3 else ()):
                w0, w1 = h * z[0], h * z[1]; e = c * .36
                boite(f, u - e, u + e, v + s * c - .015, v + s * c + .015, w0, w1 - .06, LUEUR, .002); boite(f, u + s * c - .015, u + s * c + .015, v - e, v + e, w0, w1 - .06, LUEUR, .002)
        if toit == 'pointe':
            e = c + .10; som = (u, v, h + c * 2.6); co = [(u - e, v - e, h), (u + e, v - e, h), (u + e, v + e, h), (u - e, v + e, h)]
            for i in range(4): poly(f, [co[i], co[(i + 1) % 4], som], TUILE, (u, v, h + .05))
            tour(f, u, v, [(.035, h + c * 2.5), (.05, h + c * 2.6 + .05), (.003, h + c * 2.6 + .3)], OR, 10)
        else: coupole(f, u, v, c * .86, h)
    def escalier(f, u0, u1, v0, v1, h0, h1, n):
        """marches le long de v"""
        for i in range(n): a_, b_ = v0 + (v1 - v0) * i / n, v0 + (v1 - v0) * (i + 1) / n; boite(f, u0, u1, min(a_, b_), max(a_, b_), 0, h0 + (h1 - h0) * (i + 1) / n, ch=.012)
    def jardin(f, u0, u1, v0, v1, h=.22):
        boite(f, u0, u1, v0, v1, 0, h); boite(f, u0 + .07, u1 - .07, v0 + .07, v1 - .07, 0, h + .03, MOUSSE)
    temple('A', .45, 2.0, .92, 1.75); tourelle('A', -.85, 3.65, .36, 1.7); tourelle('A', 1.75, 3.75, .30, 1.25, 'dome')
    escalier('A', .05, .85, -.55, .95, .0, .27, 5); tourelle('A', 4.05, .6, .26, 1.1)
    boite('A', -1.1, 4.0, -4.1, -2.75, 0, .14); arcade('A', 'u', -.9, 2.3, -3.5, .8, 1.15, .64); boite('A', -1.0, 2.4, -4.0, -3.0, 1.15, 1.29)
    tourelle('A', 3.1, -3.5, .46, 1.9, 'dome'); escalier('A', 1.6, 2.35, -2.75, -3.05, .14, 1.15, 5); tourelle('A', .0, -3.5, .25, 2.1)
    jardin('A', -4.05, -3.35, .3, 3.6); jardin('A', -1.35, -.35, .15, .75); jardin('A', -1.35, -1.0, 1.0, 2.9); jardin('A', -4.1, -3.3, -4.05, -3.0)
    temple('B', .1, -.35, 1.0, 1.95, 9); tourelle('B', -3.3, 3.25, .48, 2.2, 'dome'); tourelle('B', -1.95, 3.4, .32, 1.5); boite('B', -1.5, 1.4, 2.7, 4.05, 0, .14)
    arcade('B', 'u', -1.35, 1.3, 3.4, .8, 1.35, .66); boite('B', -1.45, 1.4, 2.9, 3.9, 1.35, 1.49); tourelle('B', .0, 3.4, .28, 2.3, 'dome'); escalier('B', -.35, .5, 2.7, 1.1, 1.0, .1, 6)
    tourelle('B', 3.85, .4, .34, 1.75); tourelle('B', 3.85, 3.3, .30, 1.3, 'dome'); jardin('B', 3.4, 4.1, 1.05, 2.7); jardin('B', 3.4, 4.1, -1.75, -.25); jardin('B', -4.1, -3.65, -4.0, -.8); jardin('B', -1.8, -1.2, -2.7, -1.3); jardin('B', .55, 1.35, -2.75, -1.75)
    for f, l in dict(A=[(-1.0, -2.4, .3, .5), (.0, -.35, .32, .55), (1.75, .2, .34, .62), (1.75, 1.2, .3, .5)], B=[(-1.25, .95, .3, .55), (1.45, .6, .3, .55), (1.45, 1.7, .3, .55), (-1.65, -.95, .3, .5)]).items():
        for p in l: porte(f, *p)

# arbres des jardins : face, u, v, hauteur du sol, hauteur, étalement, feuilles, genre
ARBRES = [('A', -3.7, 2.9, .24, 1.5, .52, 1300, 0), ('A', -3.7, 1.2, .24, 1.25, .45, 1000, 1), ('A', -.85, .45, .24, 1.2, .42, 900, 0), ('A', -3.7, -3.5, .24, 1.35, .48, 1100, 1), ('A', -1.17, 2.1, .24, 1.0, .3, 600, 0),
          ('B', 3.75, 1.85, .24, 1.45, .5, 1300, 1), ('B', 3.75, -1.0, .24, 1.3, .45, 1100, 0), ('B', -3.88, -2.6, .24, 1.2, .4, 900, 0), ('B', -1.5, -2.0, .24, 1.35, .46, 1100, 1), ('B', .95, -2.25, .24, 1.1, .4, 900, 0)]
DEMI = np.diag([-1., 1., -1.])

def sortir():
    batir(); p, n, m, f = np.concatenate(P), np.concatenate(N), np.concatenate(M), np.array(F)
    # orienter les triangles selon les normales, puis le demi-tour
    a, b, c = p[f[:, 0]], p[f[:, 1]], p[f[:, 2]]; r = (np.cross(b - a, c - a) * n[f[:, 0]]).sum(1) < 0; f[r] = f[r][:, ::-1]
    p, n, m, f = np.r_[p, p @ DEMI], np.r_[n, n @ DEMI], np.r_[m, m], np.r_[f, f + len(p)]
    bl = blocs + [(np.minimum(x @ DEMI, y @ DEMI), np.maximum(x @ DEMI, y @ DEMI)) for x, y in blocs]
    np_, nn, nl, nu, ni = [], [], [], [], []; o = 0       # nappes : position, normale, sens latéral, (u, s, demi-largeur, vitesse)
    for k in range(2):
        D = np.eye(3) if k == 0 else DEMI
        for fa, u0, u1, v0, v1, h, s in nappes:
            U, V, W = REP[fa]; q = monde(fa, [(u0, v0, h), (u1, v0, h), (u1, v1, h), (u0, v1, h)]) @ D; g = (U * s[0] + V * s[1]) @ D; vi = np.linalg.norm(g); g /= vi; w = W @ D; l = np.cross(g, w)
            np_.append(q); nn.append(np.tile(w, (4, 1))); nl.append(np.tile(l, (4, 1))); nu.append(np.c_[q @ l, q @ g, np.full(4, vi), np.zeros(4)]); ni += [(o, o + 1, o + 2), (o, o + 2, o + 3)]; o += 4
    rub = []; ch = []
    for k in range(2):
        D = np.eye(3) if k == 0 else DEMI
        rub += [dict(r, p=r['p'] @ D, n=r['n'] @ D, l=r['l'] @ D) for r in rubans]; ch += [(a_ @ D, b_ @ D, c_) for a_, b_, c_ in chocs]
    return dict(p=p, n=n, m=m, f=f, blocs=bl, nappes=[np.concatenate(x) for x in (np_, nn, nl, nu)] + [np.array(ni)], rubans=rub, chocs=ch)
if __name__ == '__main__':
    s = sortir(); print(len(s['p']), 'sommets', len(s['f']), 'triangles', len(s['rubans']), 'rubans', len(s['chocs']), 'chocs', np.abs(s['p']).max(0))
