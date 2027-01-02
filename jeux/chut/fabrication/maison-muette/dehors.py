"""La cour : terrain, gravier, voiture, haie, mur, portail, arbres nus. Le reste de la nuit est au rendu."""
from math import cos, pi, radians, sin, tau
from random import Random
import numpy as np
from forge import A, bruit, grille, rot, unite
from matieres import *
from meubles import ampoule_
from plan import COUR, FOND


def hauteur(p):
    x, y = p.T
    h = COUR-.02+.05*bruit(p, 2.6, 4)*np.clip(np.maximum(np.maximum(2.2-x, x-12.4), np.maximum(y+1, -14.2-y))/1.5, 0, 1)
    d = np.maximum.reduce([15.3-x, x-20.4, 4.7-y, y-9.8, 0*x])
    h = np.maximum(h, np.where(x > 15.2, .4-.75*np.clip(d/2.6, 0, 1)**1.3, h))
    b = np.hypot(np.maximum(0, np.abs(x-7.3)-11), np.maximum(0, np.abs(y+3)-13))
    return h+.12*b


def terrain(L):
    f = L.forme('dehors', 'terrain', 'Terre et herbe')
    xs = np.unique(np.round(np.r_[np.linspace(-6, 26, 78), 15.5, 16.86], 3))
    ys = np.unique(np.round(np.r_[np.linspace(-19, 13, 78), .3, 5.2], 3))
    xx, yy = np.meshgrid(xs, ys)
    p = np.column_stack((xx.ravel(), yy.ravel()))
    z = hauteur(p)
    fa = grille(len(xs), len(ys))
    c = p[fa].mean(1)
    fa = fa[~((c[:, 0] > 15.4) & (c[:, 0] < 16.86) & (c[:, 1] > .3) & (c[:, 1] < 5.2)) & ~((c[:, 0] > 0) & (c[:, 0] < 15) & (c[:, 1] > 0) & (c[:, 1] < 9.4))]
    allee = np.clip(np.minimum.reduce([p[:, 0]-3.1, 11.6-p[:, 0], p[:, 1]+13.9, -.6-p[:, 1]])/.35+.6*bruit(p, .7, 3), 0, 1)
    ton = A([75, 81, 56])*(1-allee[:, None])+A([112, 104, 90])*allee[:, None]
    f.ajouter(np.column_stack((p, z)), fa, TERRE_.lie(), 60, teinte=ton*(1+.16*bruit(p, .5, 6)+.08*bruit(p, .28, 7))[:, None])
    f = L.forme('dehors', 'gravier', 'Gravier de la cour')
    r = np.random.default_rng(4)
    n = 2500
    q = np.column_stack((r.uniform(3.1, 11.6, n), r.uniform(-13.9, -.62, n)))
    roue = np.minimum(np.abs(q[:, 0]-7.75), np.abs(q[:, 0]-9.05))
    q = q[(roue > .16) | (r.random(n) < .3)]
    q = q[~((q[:, 0] > 5.85) & (q[:, 0] < 7.95) & (q[:, 1] > -2.2))]
    n = len(q)
    s = r.uniform(.015, .036, n)
    o = A([[1, 0, 0], [0, 1, 0], [-1, 0, 0], [0, -1, 0], [0, 0, .62], [0, 0, -.5]], float)
    a = r.uniform(0, tau, n)
    v = o[None]*r.uniform(.7, 1.25, (n, 6, 1))
    v = np.stack((v[..., 0]*np.cos(a)[:, None]-v[..., 1]*np.sin(a)[:, None], v[..., 0]*np.sin(a)[:, None]+v[..., 1]*np.cos(a)[:, None], v[..., 2]), -1)*s[:, None, None]
    v += np.column_stack((q, hauteur(q)+.004))[:, None]
    fa = A([[0, 1, 4], [1, 2, 4], [2, 3, 4], [3, 0, 4]])
    F = (fa[None]+np.arange(n)[:, None, None]*6).reshape(-1, 3)
    f.ajouter(v.reshape(-1, 3), F, GRAVIER.lie(), 75, teinte=np.repeat(r.uniform(.65, 1.3, n), 6))


def herbes(L):
    r = Random(9)
    P = [[], [], []]
    while sum(map(len, P)) < 1500:
        x, y = r.uniform(-5.5, 25), r.uniform(-18.5, 12.5)
        if (3. < x < 11.7 and -14 < y < -.4) or (-.7 < x < 17 and -.7 < y < 10.1):
            if not (3. < x < 11.7 and r.random() < .1 and abs(x-8.4) > 1.2 and -13 < y < -2.6 and abs(x-7) > .9):
                continue
        z = float(hauteur(A([[x, y]]))[0])
        P[r.randrange(3)].append((x, y, z-.01, r.uniform(0, 360), r.uniform(.6, 1.5)*(.5 if 3 < x < 11.7 and y > -14 else 1)))
    for k in range(3):
        f = L.forme('dehors', f'touffe-{k+1}', 'Touffe d’herbe', P[k])
        r2 = Random(k)
        for _ in range(26):
            a, d = r2.uniform(0, tau), r2.uniform(0, .07)
            h, c, e = r2.uniform(.09, .24), r2.uniform(.03, .13), r2.uniform(.003, .0055)
            b, n = r2.uniform(0, tau), 0
            o = A([d*cos(a), d*sin(a), 0])
            u, w = A([cos(b), sin(b), 0]), A([-sin(b), cos(b), 0])
            q = []
            for t in (0, .45, .8):
                m = o+u*c*t*t+A([0, 0, h*t*(1-.15*t)])
                q += [m-w*e*(1-t*.6), m+w*e*(1-t*.6)]
            q.append(o+u*c+A([0, 0, h*.86]))
            t = [[0, 1, 3], [0, 3, 2], [2, 3, 5], [2, 5, 4], [4, 5, 6]]
            f.ajouter(q, t+[x[::-1] for x in t], HERBE*r2.uniform(.8, 1.3), 80)


def haie(L):
    # à l'ouest de l'allée, taillée au cordeau jusqu'à cet automne
    f = L.forme('dehors', 'haie', 'Haie de troènes', [(2.05, -13.2+1.15*i, COUR, (0, 180)[i % 2], 1+.03*(i % 3)) for i in range(11)])
    r = np.random.default_rng(2)
    n = 1800
    a = r.uniform(-1, 1, (n, 3))
    m = np.argmax(np.abs(a), 1)
    a[np.arange(n), m] = np.sign(a[np.arange(n), m])
    p = a*(.3, .62, .62)+(0, 0, .68)
    p += unite(a)*r.uniform(-.09, .05, (n, 1))
    p = p[p[:, 2] > .05]
    n = len(p)
    d, w = unite(r.normal(size=(n, 3))+a[:n]*.4), unite(r.normal(size=(n, 3)))
    w = unite(np.cross(d, w))
    l, e = r.uniform(.03, .052, n)[:, None], r.uniform(.011, .018, n)[:, None]
    q = np.stack((p-d*l, p+w*e, p+d*l, p-w*e), 1).reshape(-1, 3)
    i = np.arange(n)[:, None]*4
    F = np.concatenate([i+v for v in ([0, 1, 2], [0, 2, 3], [0, 2, 1], [0, 3, 2])])
    f.ajouter(q, F, (HERBE*.8).lie(), 5, teinte=np.repeat(r.uniform(.6, 1.35, n), 4))
    f.coussin((0, 0, .62), (.46, 1.18, 1.1), HERBE*.3, 8, 22, 12)
    for k in range(5):
        y = -.45+k*.22
        f.tube([(0, y, -.05), (.03, y+.02, .2), (.1*(-1)**k, y+.05, .6)], [.014, .011, .006], ECORCE, 7)


def cloture(L):
    f = L.forme('dehors', 'mur-est', 'Mur de clôture')
    from coque import Mur, appareil, pan
    b = (12.4, -14.2, 12.8, -.5)
    appareil(f, Mur(b, 'o', True), COUR-.1, 1.05, (), MOELLON, .38, .22, 5)
    pan(f, Mur(b, 'e', True), COUR-.1, 1.05, MOELLON, (), .6)
    r = Random(1)
    y = -14.25
    while y < -.55:
        l = min(r.uniform(.35, .6), -.5-y)
        f.bloc(12.33, 12.87, y+.004, y+l-.004, 1.04, 1.13+r.uniform(-.01, .012), TAILLE*r.uniform(.75, .95), .018)
        y += l
    # portail de fer refermé, piliers, boîte aux lettres
    f = L.forme('dehors', 'portail', 'Portail et piliers')
    for x in (5.55, 9.85):
        for i in range(6):
            f.bloc(x-.21, x+.21, -14.21, -13.79, COUR-.1+i*.32, COUR-.1+(i+1)*.32-.008, TAILLE*r.uniform(.8, 1), .014)
        f.bloc(x-.27, x+.27, -14.27, -13.73, COUR+1.82, COUR+1.92, TAILLE*.9, .02)
        f.boule((x, -14, COUR+2.05), (.15, .15, .15), TAILLE*.85, 22, 14)
    for a, e in ((2.2, 5.34), (10.06, 12.4)):
        f.bloc(a, e, -14.15, -13.85, COUR-.1, .75, MOELLON*.95, .02)
        f.bloc(a, e, -14.2, -13.8, .75, .83, TAILLE*.8, .02)
    for s in (-1, 1):
        c = 7.7
        x0, x1 = sorted((c+s*.015, c+s*1.92))
        for z in (-.2, .25, 1.05):
            f.bloc(x0, x1, -14.018, -13.982, z-.02, z+.02, FONTE, .003)
        for i in range(17):
            x = x0+.04+i*(x1-x0-.08)/16
            h = 1.22+.24*cos((x-c)/1.92*pi/2)
            f.cyl((x, -14, -.24), (x, -14, h), .009, FONTE, 8, bi=0)
            f.tour([(0, 0), (.014, .004), (.017, .02), (.004, .07), (0, .075)], FONTE, 8, (x, -14, h))
    for i in range(7):
        f.anneau((7.7+.028*cos(i), -13.97+.02*sin(i*2), .62-i*.027), .02, .0045, ACIER, 14, 6, axe=(1, i % 2, .2))
    f.bloc(5.36, 5.72, -13.79, -13.62, .72, 1.02, VOLET, .012)
    f.bloc(5.41, 5.67, -13.622, -13.614, .92, .945, NOIR, 0)
    f.obstacle(12.3, 12.9, -14.3, -.5, COUR, 1.1)


def branche(f, p, d, l, r, n, g, m):
    q = [A(p, float)]
    d = unite(A(d, float))
    for _ in range(4):
        d = unite(d+A([g.gauss(0, .16), g.gauss(0, .16), .05]))
        q.append(q[-1]+d*l/4)
    f.tube(q, np.linspace(r, r*.62, 5), m, max(4, 9-2*(3-n)) if n > 0 else 4, pli=70)
    if n <= 0:
        return
    for k in range(3 if n > 1 else 4):
        i = 4 if k == 0 else g.choice((2, 3, 4))
        a = g.uniform(0, tau)
        e = unite(d*g.uniform(.6, 1.1)+A([cos(a), sin(a), g.uniform(-.05, .5)])*(.25 if k == 0 else .75))
        branche(f, q[i], e, l*g.uniform(.58, .8), r*(.6 if i == 4 else .42), n-1, g, m)


def arbres(L):
    for k, poses in enumerate(([(0.2, -9.5, COUR, 20, 1.), (16.8, -6.5, COUR, 140, 1.12), (-3.5, 3.5, COUR, 220, .95)], [(14.6, -13., COUR, 80, 1.05), (-1.8, -15.6, COUR, 300, .9), (22.6, 1.5, COUR, 10, 1.)])):
        f = L.forme('dehors', f'arbre-{k+1}', 'Tilleul nu', poses)
        branche(f, (0, 0, -.2), (0, 0, 1), 2.2, .17, 4, Random(k+5), ECORCE)
    # rosiers taillés le long de la façade
    f = L.forme('dehors', 'rosier', 'Rosier d’hiver', [(x, -.95+.1*sin(x*3), COUR-.02, x*77, 1.) for x in (.7, 1.6, 4.4, 5.2, 8.6, 11., 11.9, 14.6)])
    g = Random(3)
    for i in range(6):
        a = i*tau/6
        branche(f, (.03*cos(a), .03*sin(a), 0), (cos(a)*.4, sin(a)*.4, 1), .42, .009, 2, g, ECORCE*1.1)
    f = L.forme('dehors', 'lanterne-perron', 'Lanterne du perron')
    f.tube([(7.62, -.5, 2.26), (7.62, -.6, 2.33), (7.62, -.7, 2.32), (7.62, -.72, 2.27)], .008, FONTE, 8)
    f.boite((7.62, -.505, 2.26), (.05, .012, .1), FONTE, .003)
    c = (7.62, -.72, 0)
    f.tour([(0, 2.0), (.05, 2.0), (.055, 2.01), (.05, 2.02), (0, 2.02)], FONTE, 6, c)
    f.tour([(.0, 2.25), (.02, 2.25), (.09, 2.2), (.092, 2.195), (0, 2.195)][::-1], FONTE, 6, c)
    for k in range(6):
        a = k*tau/6
        f.poutre((7.62+.05*cos(a), -.72+.05*sin(a), 2.01), (7.62+.078*cos(a), -.72+.078*sin(a), 2.2), .007, .007, FONTE)
        b = a+tau/6
        f.ajouter([(7.62+.049*cos(a), -.72+.049*sin(a), 2.02), (7.62+.049*cos(b), -.72+.049*sin(b), 2.02), (7.62+.076*cos(b), -.72+.076*sin(b), 2.195), (7.62+.076*cos(a), -.72+.076*sin(a), 2.195)], [[0, 1, 2], [0, 2, 3]], VITRE)
    ampoule_(f, 7.62, -.72, 2.06)


def voiture(L):
    """Une petite berline à hayon des années soixante-dix. x à droite, y vers l'avant, sol à z = 0."""
    f = L.forme('dehors', 'voiture', 'La voiture, portière ouverte', [(8.4, -10.2, COUR, 0)])
    T = Mat('7f8f8d', METAL, 55, .0)
    N = CAOUTCHOUC
    W = .72
    cote = np.column_stack(([0, 1, 0], [0, 0, 1], [1, 0, 0])).astype(float)      # contour (y, z), épaisseur vers +x

    def arche(cy, r=.36, z=.28):
        return [(cy+r*cos(t), z+r*sin(t)) for t in np.linspace(0, pi, 13)]
    av, ar = 1.17, -1.24
    ceinture = .9
    arr = [(-1.74, .3)]+[p for p in arche(ar)[::-1]]+[(-.52, .28), (-.52, ceinture), (-1.7, ceinture), (-1.76, .7)]
    aile = [(.5, .28)]+[p for p in arche(av)[::-1]]+[(1.72, .34), (1.77, .5), (1.76, .72), (1.66, .82), (.72, ceinture), (.5, ceinture)]
    for s in (-1, 1):
        with f.repere((s*W, 0, 0), M=cote):
            f.prisme(arr, *((0, .03) if s > 0 else (-.03, 0)), T, 30)
            f.prisme(aile, *((0, .03) if s > 0 else (-.03, 0)), T, 30)
            f.prisme([(-.54, .26), (.52, .26), (.52, .33), (-.54, .33)], *((0, .03) if s > 0 else (-.03, 0)), T*.95, 30)
        # moulure de ceinture, passages de roue noirs
        for a, b in ((-1.7, -.54), (.52, 1.6)):
            f.poutre((s*(W+.033), a, .62), (s*(W+.033), b, .62), .012, .03, CHROME*.9, .004)
        for c in (av, ar):
            q = arche(c, .37)
            f.tube([(s*(W+.026), y, z) for y, z in q], .012, T, 8)
            f.nappe([[(s*(W+.01), y, z) for y, z in q], [(s*(W-.3), y, z) for y, z in q]], NOIR, pli=50)
            f.nappe([[(s*(W-.3), y, z) for y, z in q], [(s*(W+.01), y, z) for y, z in q]], NOIR, pli=50)
            roue(f, s*(W-.07), c, .29, s)
    # portière droite fermée
    with f.repere((W, 0, 0), M=cote):
        f.prisme([(-.515, .335), (.495, .335), (.495, ceinture), (-.515, ceinture)], -.002, .03, T*1.02, 20, b=.006)
    f.tube([(W+.03, -.42, .78), (W+.055, -.41, .78), (W+.055, -.31, .78), (W+.03, -.3, .78)], .008, CHROME, 8)
    # plancher, tunnel, tablier
    f.bloc(-W, W, -1.7, .75, .24, .27, FEUTRE*.6, .005)
    f.bloc(-W, W, .72, .76, .25, ceinture, N, .003)
    f.bloc(-W+.03, W-.03, -1.72, -1.1, .27, .5, FEUTRE*.6, .01)
    # capot bombé, calandre, phares
    X, Y = np.meshgrid(np.linspace(-1, 1, 17), np.linspace(.74, 1.74, 12))
    Zz = ceinture+.045*(1-X**4)-.11*np.clip((Y-1.2)/.55, 0, 1)**1.6-.035*np.abs(X)**6+.012*np.exp(-((np.abs(X)-.45)/.08)**2)
    f.nappe(np.stack((X*(W+.02), Y, Zz), -1), T, ep=.012, pli=50)
    f.bloc(-W-.015, W+.015, 1.7, 1.755, .33, .845, T*.97, .02)
    f.bloc(-.42, .42, 1.755, 1.768, .47, .74, N, .006)
    for i in range(6):
        f.bloc(-.41, .41, 1.765, 1.78, .485+i*.043, .499+i*.043, CHROME*.8, .003)
    f.boite((0, 1.785, .605), (.05, .012, .09), CHROME, .005)
    for s in (-1, 1):
        f.tour([(0, 0), (.095, 0), (.1, .02), (.092, .035), (.085, .03), (0, .03)], CHROME, 30, (s*.57, 1.745, .62), (0, 1, 0))
        f.tour([(.086, .028), (.06, .046), (.03, .053), (0, .055)], Mat('c9cec8', METAL, 40), 30, (s*.57, 1.745, .62), (0, 1, 0), pli=60)
        f.boite((s*.57, 1.765, .45), (.13, .02, .045), Mat('b06a35', METAL, 40), .006)
    for y, h in ((1.8, .37), (-1.8, .4)):
        f.bloc(-W-.04, W+.04, y-.022, y+.022, h-.045, h+.045, CHROME*.95, .015)
        for s in (-.4, .4):
            f.bloc(s-.025, s+.025, y-.045, y+.045, h-.07, h+.08, CHROME*.9, .012)
    f.bloc(-.26, .26, 1.822, 1.828, .33, .43, NOIR, .002)
    f.bloc(-.26, .26, -1.828, -1.822, .35, .45, Mat('b9b7a6', METAL, 50), .002)
    # hayon, feux
    f.bloc(-W-.01, W+.01, -1.79, -1.74, .32, ceinture, T, .02)
    for s in (-1, 1):
        f.bloc(*sorted((s*.6, s*.7)), -1.812, -1.785, .55, .78, Mat('6a2622', METAL, 45), .008)
    f.boite((0, -1.8, .72), (.16, .03, .03), CHROME, .008)
    # pavillon et montants
    zt = 1.45
    X, Y = np.meshgrid(np.linspace(-1, 1, 19), np.linspace(-1.56, .36, 21))
    v = (Y+.6)/.96
    Zz = zt+.045*(1-X**4)-.05*np.abs(v)**4-.035*np.abs(X)**8
    f.nappe(np.stack((X*(.655-.01*v**4), Y, Zz), -1), T*1.03, ep=.02, pli=50)
    for i in range(9):
        x = -.4+i*.1
        f.tube([(x, y, zt+.045*(1-(x/.655)**4)-.05*abs((y+.6)/.96)**4+.002) for y in np.linspace(-1.35, .2, 9)], .005, T, 6)
    for s in (-1, 1):
        k = [((W+.005), .72, ceinture-.01), (.655, .34, zt)]
        f.poutre((s*k[0][0], k[0][1], k[0][2]), (s*k[1][0], k[1][1], k[1][2]), .05, .035, T, .006)
        f.poutre((s*(W+.005), -.53, ceinture-.01), (s*.66, -.5, zt+.01), .06, .035, T, .006)
        f.poutre((s*(W+.005), -1.15, ceinture-.01), (s*.66, -1.12, zt), .045, .03, T, .006)
        f.poutre((s*(W+.005), -1.72, ceinture-.01), (s*.645, -1.54, zt-.01), .07, .04, T, .006)
        f.tube([(s*.665, y, zt-.0-.05*abs((y+.6)/.96)**4) for y in np.linspace(-1.55, .36, 12)], .014, T*.95, 8)
        for a, b in ((-1.7, -1.17), (-1.13, -.55)):
            vitre(f, [(s*(W-.0), a, ceinture), (s*(W-.0), b, ceinture), (s*.655, b+.01, zt-.02), (s*.655, a+(.14 if a < -1.5 else .02), zt-.02)])
    vitre(f, [(W, -.5, ceinture), (W, .68, ceinture), (.655, .34, zt-.02), (.655, -.48, zt-.02)])
    vitre(f, [(-W+.02, .74, ceinture+.02), (W-.02, .74, ceinture+.02), (.63, .37, zt-.01), (-.63, .37, zt-.01)])
    vitre(f, [(-W+.04, -1.74, ceinture), (W-.04, -1.74, ceinture), (.61, -1.56, zt-.02), (-.61, -1.56, zt-.02)])
    f.nappe([[(x, .73+dy, ceinture+.03+dz) for x in np.linspace(-.62, .62, 5)] for dy, dz in ((0, 0), (.02, .0))], N)
    for x in (-.28, .18):
        f.tube([(x, .77, ceinture+.035), (x+.1, .7, ceinture+.07), (x+.42, .73, ceinture+.045)], .005, N, 6)
    # planche de bord, volant, levier
    f.bloc(-W+.03, W-.03, .5, .72, .72, .86, BAKELITE*1.7, .03)
    f.bloc(-.56, -.2, .47, .54, .78, .92, BAKELITE*1.4, .02)
    f.tour([(0, 0), (.055, 0), (.055, .006), (0, .008)], BLANC*.8, 26, (-.38, .47, .85), (0, -1, .2))
    f.tube([(-.38, .5, .72), (-.38, .3, .82)], .018, BAKELITE, 10)
    ax = (0, -.86, .5)
    f.anneau((-.38, .27, .84), .19, .012, BAKELITE*1.2, 40, 10, axe=ax)
    from forge import base
    B = base(ax)
    for a in (pi/2+.4, pi/2-.4+pi+.8, -pi/2):
        d = B[:, 0]*cos(a)+B[:, 1]*sin(a)
        f.poutre(A([-.38, .27, .84]), A([-.38, .27, .84])+d*.185, .022, .007, ACIER, .002)
    f.tour([(0, 0), (.035, 0), (.03, .02), (0, .024)], BAKELITE, 20, (-.38, .27, .835), ax)
    f.tube([(-.02, .52, .8), (-.02, .36, .84), (-.02, .27, .86)], .009, CHROME, 8)
    f.boule((-.02, .255, .865), .022, BAKELITE, 14, 9)
    f.tube([(0, .52, 1.42), (0, .4, 1.4), (0, .34, 1.36)], .006, CHROME, 6)
    f.boite((0, .33, 1.34), (.19, .02, .055), BAKELITE, .008)
    # sièges ; la lampe attend sur celui de gauche, dessus à 0,51
    e = Mat('5a4b3c', ETOFFE, 90, .03)
    for x in (-.38, .36):
        for t in (-.2, .2):
            f.tube([(x+t, .16, .27), (x+t, .12, .4), (x+t, -.3, .4), (x+t, -.38, .27)], .012, ACIER, 8)
        f.coussin((x, -.1, .447), (.5, .5, .125), e, 6, 30, 10, graine=2)
        with f.repere((x, -.4, .73), x=14):
            f.coussin((0, 0, 0), (.48, .12, .56), e, 5, 28, 14, graine=3)
        for i in range(-2, 3):
            f.poutre((x+i*.085, -.32, .5085), (x+i*.085, .12, .5085), .006, .003, e*.7, .001)
    f.coussin((0, -1.0, .5), (1.24, .42, .16), e, 7, 36, 8, graine=4)
    f.coussin((0, -1.24, .78), (1.24, .13, .5), e, 7, 36, 12, graine=5)
    # portière gauche, ouverte en grand sur son gond avant
    with f.repere((-W-.012, .5, 0), z=-68):            # le long de -y, l'extérieur vers -x
        with f.repere(M=cote):
            f.prisme([(-1.01, .335), (0, .335), (0, ceinture), (-1.01, ceinture)], -.03, .0, T*1.02, 20, b=.004)
            f.prisme([(-.98, .37), (-.03, .37), (-.03, ceinture-.02), (-.98, ceinture-.02)], 0, .022, e*1.1, 20, b=.008)
        z0, z1 = ceinture-.01, zt-.03
        for p, q in (((-.0, .0), (.055, -.16)), ((.055, -.16), (.055, -.97)), ((.055, -.97), (0, -1.))):
            a = (0+p[0], p[1], z0 if p[0] == 0 else z1)
            b = (0+q[0], q[1], z0 if q[0] == 0 else z1)
            f.poutre(a, b, .03, .022, T, .004)
        vitre(f, [(0, -.99, z0), (0, -.02, z0), (.055, -.17, z1), (.055, -.96, z1)])
        f.tube([(-.03, -.9, .78), (-.055, -.89, .78), (-.055, -.79, .78), (-.03, -.78, .78)], .008, CHROME, 8)
        f.tube([(.022, -.6, .62), (.06, -.58, .62), (.06, -.4, .62), (.022, -.38, .62)], .01, BAKELITE, 8)
        f.cyl((.02, -.3, .55), (.045, -.3, .55), .012, CHROME, 10)
        f.poutre((.045, -.3, .55), (.045, -.24, .6), .012, .006, CHROME)
        f.boule((.058, -.24, .6), .012, BAKELITE, 10, 7)
        f.boite((.055, -.5, .44), (.06, .62, .012), e*.9, .003)
        f.boite((.082, -.5, .48), (.006, .62, .08), e*.9, .003)
        f.obstacle(-.05, .08, -1.02, 0, 0, 1.4)
    f.tube([(-W-.06, .66, .93), (-W-.12, .68, .98), (-W-.15, .68, .99)], .006, CHROME, 6)
    f.boite((-W-.16, .68, 1.0), (.11, .03, .075), CHROME, .012)
    f.obstacle(-.76, .76, -1.82, 1.82, 0, 1.5)


def vitre(f, q):
    f.ajouter(q, [[0, 1, 2], [0, 2, 3], [0, 2, 1], [0, 3, 2]], VITRE*.8, 5)
    c = A(q, float)
    f.tube([*(c*.985+c.mean(0)*.015)], .007, CAOUTCHOUC, 6, True, pli=30)


def roue(f, x, y, r, s):
    f.tour([(r*.62, -.06), (r*.9, -.066), (r, -.045), (r*1.0, .045), (r*.9, .066), (r*.62, .06), (r*.6, 0)], CAOUTCHOUC, 36, (x, y, r), (s, 0, 0), pli=35)
    for i in range(36):
        a = i*tau/36
        f.boite((x, y+r*cos(a), r+r*sin(a)), (.085, .018, .018), CAOUTCHOUC*1.15, .002)
    f.tour([(0, -.05), (r*.62, -.05), (r*.62, .055), (r*.55, .02), (r*.42, .034), (r*.3, .02), (0, .02)], ACIER*1.1, 34, (x, y, r), (s, 0, 0))
    f.tour([(0, .02), (r*.27, .02), (r*.27, .034), (r*.2, .055), (0, .062)], CHROME, 28, (x, y, r), (s, 0, 0))
    for k in range(3):
        a = k*tau/3+.5
        f.cyl((x+s*.03, y+r*.36*cos(a), r+r*.36*sin(a)), (x+s*.045, y+r*.36*cos(a), r+r*.36*sin(a)), .01, ACIER, 6)


ETAPES = [terrain, herbes, haie, cloture, arbres, voiture]
