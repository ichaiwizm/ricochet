"""Le mobilier fixe, des années soixante à quatre-vingt-dix. Repère d'un meuble : dos à y = 0, face vers +y, x centré."""
from math import cos, pi, sin, tau
from random import Random
import numpy as np
from forge import A, bruit, rgb, rot, tau, unite
from coque import etoffe
from matieres import *
from plan import FOND, H, PIECES


def panneau(f, x0, x1, z0, z1, y, mat, cadre=.055, ep=.02, moul=True, bouton=None, bm=LAITON):
    """Porte ou façade à cadre, panneau en retrait bordé d'une moulure."""
    f.bloc(x0+cadre*.8, x1-cadre*.8, y, y+ep*.55, z0+cadre*.8, z1-cadre*.8, mat, .001)
    for a, b, c, d in ((x0, x0+cadre, z0, z1), (x1-cadre, x1, z0, z1), (x0+cadre, x1-cadre, z0, z0+cadre), (x0+cadre, x1-cadre, z1-cadre, z1)):
        f.bloc(a, b, y, y+ep, c, d, mat, .0025)
    if moul:
        c = cadre-.001
        f.moulure([(0, ep*.5), (0, ep*1.05), (.006, ep*1.15), (.012, ep*.8), (.018, ep*.55)],
                  [(x0+c, y, z0+c), (x0+c, y, z1-c), (x1-c, y, z1-c), (x1-c, y, z0+c)], mat*.95, normale=(0, 1, 0), ferme=True)
    if bouton:
        bouton_rond(f, bouton[0], y+ep, bouton[1], bm)


def bouton_rond(f, x, y, z, mat, r=.014):
    f.tour([(0, 0), (r*1.1, 0), (r*1.1, .002), (r*.45, .004), (r*.4, .012), (r, .018), (r, .024), (r*.6, .029), (0, .03)], mat, 14, (x, y, z), (0, 1, 0))


def pied(f, x, y, h, mat, r=.03, z=0.):
    f.tour([(0, 0), (r*.55, 0), (r*.75, h*.06), (r*.5, h*.14), (r*.6, h*.3), (r*1.05, h*.62), (r*.7, h*.72), (r*1.1, h*.77), (r*1.1, h*.8), (r*.8, h*.83), (r*.9, h), (0, h)], mat, 14, (x, y, z))


def chaussette(f, x, y, h, mat, r=.026, graine=0, z=0.):
    """Une chaussette enfilée sur un pied, tenue par un élastique."""
    n, m = 14, 12
    a = np.arange(n)*tau/n
    t = np.linspace(0, 1, m)
    p = []
    for i, s in enumerate(t):
        rr = r*(1.28+.12*np.sin(3*a+graine)+.1*sin(17*s+graine)-.28*np.exp(-((s-.82)/.05)**2)+.16*(s > .92))
        p.append(np.column_stack((x+rr*np.cos(a), y+rr*np.sin(a), np.full(n, z+h*s))))
    q = np.concatenate(p)
    from forge import grille
    fa = np.concatenate((grille(n, m, True), [[0, (i+1) % n, i] for i in range(1, n-1)]))
    f.ajouter(q, fa, mat, 70, teinte=1+.1*np.sin(np.repeat(t, n)*40))
    f.anneau((x, y, z+h*.82), r*1.06, .0028, CAOUTCHOUC, 14, 6)


def assiette(f, x, y, z, r=.12, mat=FAIENCE, bord=None):
    f.tour([(0, .004), (r*.55, .004), (r*.6, 0), (r*.66, 0), (r*.7, .006), (r, .02), (r*1.005, .0225), (r*.99, .024), (r*.68, .0105), (r*.6, .0085), (0, .0085)], mat, 28, (x, y, z))
    if bord:
        f.tour([(r*.93, .0212), (r*.985, .0246), (r*.985, .0236), (r*.93, .0202)], bord, 28, (x, y, z))


def bol(f, x, y, z, r=.065, h=.07, mat=FAIENCE, anse=False):
    f.tour([(0, .004), (r*.45, .004), (r*.48, 0), (r*.55, 0), (r*.55, .006), (r*.85, h*.45), (r, h), (r*.95, h), (r*.8, h*.48), (r*.45, .012), (0, .01)], mat, 22, (x, y, z))
    if anse:
        t = np.linspace(-.42*pi, .42*pi, 10)
        f.tube([(x+r*.82+.022*cos(a), y, z+h*.5+.024*sin(a)) for a in t], .0035, mat, 7)


def verre(f, x, y, z, r=.032, h=.09):
    f.tour([(0, 0), (r*.75, 0), (r, h), (r*.93, h), (r*.7, .012), (0, .01)], VITRE*1.2, 18, (x, y, z))


def bouteille(f, x, y, z, mat=Mat('2f3f2e', METAL, 60, .1), h=.3, r=.037, couche=None, bouchon=True):
    p = [(0, .012), (r*.6, .004), (r*.92, 0), (r, .006), (r, h*.6), (r*.92, h*.67), (r*.42, h*.78), (r*.36, h*.95), (r*.44, h*.955), (r*.44, h*.985), (r*.36, h), (0, h)]
    f.tour(p, mat, 14, (x, y, z), couche)


def pot(f, x, y, z, r, h, mat=FAIENCE, couvercle=True, bande=None):
    f.tour([(0, 0), (r*.9, 0), (r, h*.06), (r, h*.9), (r*.94, h*.96), (r*.94, h)]+([(r*1.03, h), (r*1.03, h+.012), (r*.5, h+.022), (r*.12, h+.025), (r*.12, h+.032), (r*.2, h+.042), (r*.12, h+.052), (0, h+.054)] if couvercle else [(r*.86, h), (r*.86, .02), (0, .02)]), mat, 22, (x, y, z))
    if bande:
        f.tour([(r*1.003, h*.35), (r*1.006, h*.36), (r*1.006, h*.62), (r*1.003, h*.63)], bande, 22, (x, y, z))


def casserole(f, x, y, z, r=.09, h=.09, a=0, mat=ACIER):
    f.tour([(0, 0), (r*.94, 0), (r, .008), (r, h), (r*1.03, h+.002), (r*1.03, h+.005), (r*.97, h+.004), (r*.96, .012), (0, .008)], mat, 26, (x, y, z))
    with f.repere((x, y, z+h*.85), z=a):
        f.tube([(r, 0, 0), (r+.04, 0, .008), (r+.1, 0, .012), (r+.19, 0, .008)], [.006, .007, .009, .009], BAKELITE, 8)


def livre(f, x, y, z, e, p, h, mat, penche=0):
    """Dos vers +y."""
    with f.repere((x, y, z), y=penche):
        f.boite((e/2, -p/2, h/2), (e, p, h), mat, .0018)
        f.boite((e/2, -p/2-.002, h/2), (e-.006, p-.002, h+.0006), BLANC*.93, 0)
        for s in (.14, .82):
            f.boite((e/2, .0004, h*s), (e*1.01, .0012, .003), LAITON*.8, 0)


def rangee_livres(f, x0, x1, y, z, h, r, tons=None):
    x = x0
    tons = tons or ['5b2f2a', '2e3b46', '6a5a3b', '3f4a36', '7c6a55', '44322a', '8f8468', '2a2a2e', '70443a', 'a39677']
    while x < x1-.02:
        e = r.uniform(.014, .046)
        if x+e > x1:
            break
        if r.random() < .05:
            x += r.uniform(.01, .05)
            continue
        livre(f, x, y+r.uniform(-.012, .004), z, e, r.uniform(.12, .17), h*r.uniform(.7, .97), Mat(r.choice(tons), PAPIER, 70, .1), 0)
        x += e+.0006


def feuille(f, x, y, z, l=.148, h=.21, a=0, lignes=9, mur=None, graine=1, mat=BLANC, courbe=.006, croquis=False, griffe=.86):
    """Un papier écrit à la main : l'encre est en relief d'un quart de millimètre. `mur` : épinglé, face +y."""
    r = Random(graine)
    M = rot(a) if mur is None else A([[-1, 0, 0], [0, 0, 1], [0, 1, 0.]])
    with f.repere((x, y, z), M=M):
        n = 7
        X, Y = np.meshgrid(np.linspace(-l/2, l/2, n), np.linspace(-h/2, h/2, n))

        def lev(u, v):
            return courbe*(abs(u/l*2)**3*(.5+v/h)+abs(v/h*2)**4*.8*(v < 0))+.0008
        Zz = np.vectorize(lev)(X, Y)
        p = np.stack((X, Y, Zz), -1)
        f.nappe(p, mat, ep=.0004, pli=60)
        if croquis:
            c = [(-l*.3, h*.1), (l*.28, h*.1), (l*.28, -h*.3), (-l*.3, -h*.3), (-l*.3, h*.1)]
            seg = list(zip(c, c[1:]))+[((-l*.05, h*.1), (-l*.05, -h*.12)), ((-l*.3, -h*.12), (l*.12, -h*.12)), ((l*.12, -h*.3), (l*.12, -h*.02))]
            for p0, p1 in seg:
                trait(f, p0, p1, lev, .0012)
        for i in range(lignes):
            v = h/2-.028-i*(h-.05)/max(1, lignes)
            if croquis and -h*.33 < v < h*.13:
                continue
            u, fin = -l/2+.014, (l/2-.014)*(1 if r.random() > .25 else r.uniform(.1, .8))
            while u < fin:
                w = r.uniform(.008, .024)
                k = max(3, int(w/.0032))
                pts = [(u+w*j/k, v+r.uniform(-.0016, .0016)+(.0022 if r.random() < .16 else 0)) for j in range(k+1)]
                for p0, p1 in zip(pts, pts[1:]):
                    trait(f, p0, p1, lev, .00055)
                u += w+.005
        if mur is not None:
            f.tour([(0, 0), (.005, 0), (.0055, .003), (.003, .005), (0, .0055)], LAITON, 10, (0, h/2-.011, .003))


def trait(f, a, b, lev, e):
    a, b = A(a, float), A(b, float)
    d = b-a
    n = A([-d[1], d[0]])/max(1e-6, np.hypot(*d))*e
    q = [(*(a-n), lev(*a)+.0003), (*(b-n), lev(*b)+.0003), (*(b+n), lev(*b)+.0003), (*(a+n), lev(*a)+.0003)]
    f.ajouter(q, [[0, 1, 2], [0, 2, 3]], ENCRE_, 5)


def cadre(f, x, z, l, h, mat=NOYER, sujet=0, y=0., graine=1):
    """Un cadre au mur, face +y : moulure, passe-partout, image dessinée en à-plats."""
    f.moulure([(0, 0), (0, .016), (-.006, .02), (-.014, .014), (-.022, .017), (-.026, .006), (-.026, 0)],
              [(x-l/2, y, z-h/2), (x-l/2, y, z+h/2), (x+l/2, y, z+h/2), (x+l/2, y, z-h/2)], mat, normale=(0, 1, 0), ferme=True)
    f.bloc(x-l/2+.01, x+l/2-.01, y, y+.004, z-h/2+.01, z+h/2-.01, BLANC*.9, 0)
    a, b = l*.32, h*.33
    r = Random(graine)
    fond = Mat('8d8878', PAPIER, 50)
    f.bloc(x-a, x+a, y+.004, y+.0045, z-b, z+b, fond, 0)

    def tache(c, ton, e):
        c = [(x-u*a, z+v*b) for u, v in c]
        with f.repere((0, y+.0045+e*.0003, 0), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
            f.prisme(c, 0, .0002, Mat(ton, PAPIER, 50))
    if sujet == 0:      # une maison et deux arbres
        tache([(-1, -.35), (1, -.2), (1, -1), (-1, -1)], '57543f', 0)
        tache([(-.5, -.45), (.4, -.45), (.4, .1), (-.05, .5), (-.5, .1)], 'b9b09a', 1)
        for u in (-.75, .72):
            tache([(u-.03, -.5), (u+.03, -.5), (u+.03, .2), (u-.03, .2)], '2f2a22', 2)
            tache([(u+.24*cos(t)*(1+.2*sin(5*t)), .4+.42*sin(t)) for t in np.linspace(0, tau, 14)[:-1]], '3c4232', 3)
    elif sujet == 1:    # un couple debout, sans visage détaillé
        for u, k in ((-.3, 1.), (.28, .92)):
            tache([(u-.3, -1), (u+.3, -1), (u+.24, .0*k), (u+.1, .2*k), (u-.1, .2*k), (u-.24, 0)], '26262b' if u < 0 else 'd2cbb9', 1)
            tache([(u+.12*cos(t), .42*k+.2*sin(t)) for t in np.linspace(0, tau, 13)[:-1]], 'c9bca2', 2)
            tache([(u+.135*cos(t), .5*k+.17*sin(t)) for t in np.linspace(-.1, pi+.1, 9)], '3a332c', 3)
    else:               # une barque sur un étang
        tache([(-1, -.1), (1, -.1), (1, -1), (-1, -1)], '5f665f', 0)
        tache([(-1, -.1), (-.5, .15), (0, -.02), (.6, .25), (1, .05), (1, -.1)], '3d4337', 1)
        tache([(-.45, -.45), (.4, -.45), (.52, -.28), (-.55, -.28)], '2a241d', 2)


# ---- cuisine
def buffet_bas(L):
    f = L.forme('cuisine', 'buffet-bas', 'Buffet de formica à portes coulissantes', [(3.4, 5.58, 0, 0)])
    l, p = 1.6, .44
    for x in (-l/2+.07, l/2-.07):
        for y in (.06, p-.05):
            f.cyl((x, y, 0), (x, y, .12), .013, CHROME, 12, .018)
            f.cyl((x, y, 0), (x, y, .012), .017, FEUTRE, 12)
    f.bloc(-l/2, l/2, 0, p-.02, .12, .902, FORMICA*.9, .004)
    f.bloc(-l/2-.01, l/2+.01, 0, p+.01, .902, .93, FORMICA_ROUGE, .004)
    f.bloc(-l/2-.012, l/2+.012, p+.004, p+.014, .906, .926, CHROME, .002)
    for i in range(3):
        a = -l/2+.03+i*(l-.06)/3
        f.bloc(a+.006, a+(l-.06)/3-.006, p-.022, p-.004, .15, .68, BLANC*.95, .004)
        with f.repere((a+(l-.06)/6+(.17 if i < 2 else -.17), p-.004, .52)):
            f.tube([(0, 0, -.05), (0, .022, -.045), (0, .022, .045), (0, 0, .05)], .005, CHROME, 8)
        f.bloc(a+.006, a+(l-.06)/3-.006, p-.022, p-.002, .7, .86, FORMICA_ROUGE*1.05, .004)
        with f.repere((a+(l-.06)/6, p-.002, .78)):
            f.tube([(-.05, 0, 0), (-.045, .022, 0), (.045, .022, 0), (.05, 0, 0)], .005, CHROME, 8)
    f.obstacle(-l/2, l/2, 0, p, 0, .92)
    # dessus : pots à épices, corbeille, bol à clés vide ; la radio est un objet à part
    for i, (h, r) in enumerate(((.17, .058), (.15, .052), (.13, .047), (.115, .042), (.1, .037))):
        pot(f, .66-.115*i, .12, .93, r, h, FAIENCE, bande=FORMICA_ROUGE)
    f.tour([(0, 0), (.09, 0), (.13, .05), (.135, .055), (.125, .055), (.085, .01), (0, .008)], CHENE*.9, 26, (.42, .31, .93))
    for x, y, r in ((.39, .3, .03), (.45, .33, .031), (.43, .27, .028)):
        f.boule((x, y, .967), (r, r, r*.92), Mat('8a5a3a', FEUILLE, 60), 14, 10)


def table_cuisine(L):
    f = L.forme('cuisine', 'table', 'Table de formica et toile cirée', [(3.9, 7.5, 0, 0)])
    l, p = 1.4, .8
    for x in (-l/2+.07, l/2-.07):
        for y in (-p/2+.07, p/2-.07):
            f.cyl((x*1.02, y*1.02, .015), (x, y, .72), .016, CHROME, 14, .02)
            chaussette(f, x*1.02, y*1.02, .13, LAINE_BLEUE if x > 0 else LAINE, .02, x*7+y)
    f.bloc(-l/2+.04, l/2-.04, -p/2+.04, p/2-.04, .655, .725, BLANC*.8, .003)
    f.bloc(-l/2, l/2, -p/2, p/2, .725, .75, FORMICA, .004)
    # toile cirée à carreaux, qui retombe
    n, m = 61, 41
    x, y = np.linspace(-l/2-.13, l/2+.13, n), np.linspace(-p/2-.13, p/2+.13, m)
    X, Y = np.meshgrid(x, y)
    dx, dy = np.maximum(np.abs(X)-l/2-.004, 0), np.maximum(np.abs(Y)-p/2-.004, 0)
    d = np.maximum(dx, dy)
    onde = .012*np.sin(X*17+Y*13)*np.clip(d/.12, 0, 1)
    Px = np.sign(X)*np.minimum(np.abs(X), l/2+.006+.018*(dx > 0)*np.clip(dx/.05, 0, 1))+onde*(dx > dy)
    Py = np.sign(Y)*np.minimum(np.abs(Y), p/2+.006+.018*(dy > 0)*np.clip(dy/.05, 0, 1))+onde*(dy >= dx)*(d > 0)
    Zz = .7535-np.maximum(0, d-.008)-.0*d
    t = np.where((np.floor(X/.055).astype(int) % 2) == 0, .8, 1.)*np.where((np.floor(Y/.055).astype(int) % 2) == 0, .8, 1.)
    f.nappe(np.stack((Px, Py, Zz), -1), Mat('c4b79a', PAPIER, 55), ep=.0012, pli=50, teinte=t.ravel())
    z = .7545
    # le repas d'un seul : assiette, bol, serviette dans son rond ; les couverts sont muets, roulés dans un torchon
    assiette(f, .37, -.2, z, .115, FAIENCE, LAINE_BLEUE)
    bol(f, .37, -.2, z+.009, .062, .062)
    verre(f, .19, -.08, z)
    torchon(f, -.28, .12, z)
    f.tour([(0, 0), (.05, 0), (.055, .01), (.05, .11), (.035, .135), (.04, .15), (.036, .15), (.03, .135), (.045, .11), (0, .01)], CUIVRE*.8, 20, (-.05, .24, z))
    f.tube([(-.05+.05, .24, z+.12), (.03, .24, z+.12), (.045, .24, z+.08), (.028, .24, z+.03), (0, .24, z+.025)], .005, CUIVRE*.8, 8)
    f.bloc(-.62, -.42, -.32, -.18, z, z+.09, BRUT, .003)       # huche à pain
    f.boule((-.52, -.25, z+.1), (.105, .055, .05), Mat('8a5b34', FEUILLE, 80), 18, 10)
    feuille(f, .5, -.13, z, a=78, graine=101, lignes=10)
    f.cyl((.44, .02, z+.004), (.56, .07, z+.004), .0038, LAINE_BLEUE, 8)
    f.cyl((.56, .07, z+.004), (.568, .0735, z+.004), .0034, BLANC, 8, .001)
    f.obstacle(-l/2, l/2, -p/2, p/2, 0, .76)


def torchon(f, x, y, z):
    """Cuillères et fourchettes ficelées dans un torchon : rien ne doit tinter."""
    with f.repere((x, y, z), z=24):
        n, m = 26, 15
        t, s = np.linspace(-1, 1, n), np.linspace(0, tau, m)
        P = []
        for a in t:
            r = .043+.011*np.cos(3*a)-.022*np.exp(-((a+.3)/.09)**2)-.02*np.exp(-((a-.42)/.09)**2)
            pl = 1+.09*np.sin(5*s+6*a)+.06*np.sin(9*s-4*a)
            P.append(np.column_stack((np.full(m, a*.15), r*1.25*pl*np.cos(s), .034+r*.8*pl*np.sin(s))))
        P = A(P)
        P[..., 2] = np.maximum(P[..., 2], .001)
        ray = np.where((np.abs(np.abs(P[..., 0])-.11) < .008) | (np.abs(np.abs(P[..., 0])-.128) < .003), .5, 1.)
        f.nappe(P, LIN, pli=80, teinte=ray.ravel())
        for a in (-.045, .063):
            for k in range(3):
                f.anneau((a+.004*k, 0, .035), .031+.002*k, .0016, LAINE*.8, 20, 5, axe=(1, .06*k, 0))
        for i, (dy, dz) in enumerate(((-.018, .035), (.0, .046), (.017, .036), (.004, .027), (-.01, .05), (.022, .026))):
            c = 1 if i % 2 else -1
            f.poutre((c*.09, dy, dz), (c*.178, dy*1.5, dz+.004), .008, .0022, ACIER*1.2, .0006)
            if i % 3:
                f.boule((c*.2, dy*1.7, dz+.004), (.026, .016, .0045), ACIER*1.25, 14, 8)
            else:
                for k in (-1, 0, 1):
                    f.poutre((c*.176, dy*1.6+k*.005, dz+.004), (c*.215, dy*1.7+k*.0055, dz+.007), .0026, .002, ACIER*1.2, .0005)
                f.boite((c*.18, dy*1.6, dz+.004), (.014, .017, .0025), ACIER*1.2, .001)


def evier(L):
    f = L.forme('cuisine', 'evier', 'Évier de grès et son placard', [(2.2, 9.4, 0, 180)])
    l, p, z = 1.5, .56, .86
    f.bloc(-l/2, l/2, .02, p-.07, 0, .09, NOIR, 0)
    f.bloc(-l/2, l/2, 0, p-.03, .09, .7, PEINT_GRIS*.9, .003)
    for i in range(3):
        a = -l/2+.02+i*(l-.04)/3
        panneau(f, a+.005, a+(l-.04)/3-.005, .11, .69, p-.03, PEINT_GRIS, bouton=(a+(.07 if i else (l-.04)/3-.07), .42), bm=FAIENCE)
    # cuve et égouttoir
    b0, b1 = -.02, l/2
    f.bloc(b0, b1, 0, p+.02, z-.17, z-.13, FAIENCE, .01)
    for q in ((b0, b0+.045, 0, p+.02), (b1-.045, b1, 0, p+.02), (b0, b1, 0, .05), (b0, b1, p-.03, p+.02)):
        f.bloc(*q, z-.17, z+.02, FAIENCE, .012)
    f.tour([(0, .001), (.03, .001), (.033, .003), (.02, .002), (0, -.002)], CHROME, 18, (.37, .29, z-.13))
    f.bloc(-l/2, b0, 0, p+.02, z-.03, z+.01, FAIENCE, .008)
    for i in range(9):
        x = -l/2+.07+i*.073
        f.bloc(x, x+.035, .08, p-.06, z+.01, z+.016, FAIENCE, .003)
    # robinet mural
    for s in (-1, 1):
        f.cyl((.37+s*.075, 0, z+.17), (.37+s*.075, .07, z+.17), .013, CHROME, 14)
        f.tour([(0, 0), (.018, 0), (.02, .01), (.012, .02), (.012, .03), (0, .031)], CHROME, 14, (.37+s*.075, .07, z+.17), (0, 1, 0))
        for k in range(4):
            a = k*pi/2+.4
            f.cyl((.37+s*.075, .09, z+.17), (.37+s*.075+.026*cos(a), .09, z+.17+.026*sin(a)), .0045, CHROME, 8)
    f.cyl((.28, .055, z+.17), (.46, .055, z+.17), .014, CHROME, 14)
    f.tube([(.37, .055, z+.17), (.37, .1, z+.23), (.37, .18, z+.245), (.37, .24, z+.22), (.37, .25, z+.17)], .009, CHROME, 10)
    f.tour([(0, 0), (.014, 0), (.015, .022), (.011, .026), (0, .026)], CAOUTCHOUC, 12, (.37, .25, z+.146))
    # un chiffon noué au bec pour que la goutte ne sonne pas
    f.tube([(.37+.016*cos(t), .25+.016*sin(t), z+.168+.004*sin(3*t)) for t in np.linspace(0, tau, 18)[:-1]], .0065, LIN, 7, True)
    etoffe(f, .362, .386, z-.1, z+.168, LIN, 1.5, .012, y=.262, pas=.03)
    # égouttoir de fil et vaisselle calée par des chiffons
    for y in (.12, .44):
        f.tube([(-.68, y, z+.03), (-.68, y, z+.13), (-.2, y, z+.13), (-.2, y, z+.03)], .0035, CHROME, 7)
    for i in range(9):
        x = -.65+i*.052
        f.tube([(x, .12, z+.13), (x, .2, z+.03), (x, .36, z+.03), (x, .44, z+.13)], .0024, CHROME, 6)
        if i in (1, 2, 3, 5):
            with f.repere((x+.024, .28, z+.13), y=82):
                assiette(f, 0, 0, 0, .1 if i < 4 else .085)
        if i in (1, 3, 5):
            with f.repere((x+.045, .28, z+.12)):
                f.boite((0, 0, 0), (.012, .19, .17), LAINE_ROUGE if i == 3 else LAINE, .005)
    # vaisselle, savon, brosse
    f.boite((.66, .1, z+.035), (.07, .05, .026), Mat('b5a57a', PAPIER, 50), .008)
    f.obstacle(-l/2, l/2, 0, p, 0, .9)


def gaziniere(L):
    f = L.forme('cuisine', 'gaziniere', 'Gazinière émaillée', [(3.3, 9.4, 0, 180)])
    l, p, h = .6, .58, .85
    for x in (-.25, .25):
        for y in (.06, .5):
            f.cyl((x, y, 0), (x, y, .07), .016, FONTE, 10)
    f.bloc(-l/2, l/2, .01, p-.02, .07, h, EMAIL, .012)
    f.bloc(-l/2+.02, l/2-.02, p-.02, p, .23, .66, EMAIL, .01)
    f.bloc(-l/2+.1, l/2-.1, p, p+.004, .34, .55, BAKELITE, .002)
    f.tube([(-.22, p, .62), (-.22, p+.04, .62), (.22, p+.04, .62), (.22, p, .62)], .009, CHROME, 10)
    f.bloc(-l/2+.02, l/2-.02, p-.02, p-.004, .09, .215, EMAIL, .008)
    for i in range(5):
        x = -.22+i*.11
        f.tour([(0, 0), (.022, 0), (.02, .018), (.012, .02), (0, .02)], BAKELITE, 18, (x, p-.02, .755), (0, 1, 0))
        f.boite((x, p+.004, .755), (.006, .012, .034), BAKELITE*1.6, .002)
    f.bloc(-l/2+.01, l/2-.01, .03, p-.04, h, h+.008, EMAIL*.95, .003)
    for x, y in ((-.14, .17), (.14, .17), (-.14, .4), (.14, .4)):
        f.tour([(0, h+.03), (.03, h+.03), (.034, h+.022), (.045, h+.02), (.045, h+.008), (0, h+.008)][::-1], FONTE, 18, (x, y, 0))
        for k in range(4):
            a = k*pi/2
            f.poutre((x+.03*cos(a), y+.03*sin(a), h+.045), (x+.115*cos(a), y+.105*sin(a), h+.045), .008, .01, FONTE)
        f.anneau((x, y, h+.043), .1, .005, FONTE, 28, 6)
    # cocotte et cafetière émaillée, couvercles bordés de feutre
    f.tour([(0, 0), (.1, 0), (.108, .015), (.11, .105), (.116, .11), (.116, .117), (.1, .128), (.04, .14), (.014, .143), (.014, .152), (.024, .16), (.02, .17), (0, .172)], Mat('7c2f26', METAL, 55), 30, (-.14, .17, h+.05))
    for s in (-1, 1):
        f.tube([(-.14+s*.108, .14, h+.13), (-.14+s*.14, .15, h+.133), (-.14+s*.14, .19, h+.133), (-.14+s*.108, .2, h+.13)], .006, FONTE, 8)
    f.tour([(0, 0), (.062, 0), (.066, .01), (.05, .14), (.052, .15), (.045, .16), (.012, .18), (.01, .188), (.016, .198), (0, .204)], EMAIL_VERT, 24, (.14, .4, h+.05))
    f.tube([(.14, .345, h+.09), (.14, .31, h+.1), (.14, .29, h+.15), (.14, .275, h+.185)], [.016, .013, .01, .008], EMAIL_VERT, 10)
    f.tube([(.14, .45, h+.19), (.14, .5, h+.185), (.14, .505, h+.12), (.14, .46, h+.08)], .006, BAKELITE, 8)
    f.bloc(-l/2, l/2, 0, .02, h, h+.32, EMAIL*.97, .006)
    f.obstacle(-l/2, l/2, 0, p, 0, .95)
    # hotte de tôle et tuyau
    c = [(-.34, 0, 1.62), (.34, 0, 1.62), (.34, .48, 1.62), (-.34, .48, 1.62), (-.12, 0, 2.02), (.12, 0, 2.02), (.12, .2, 2.02), (-.12, .2, 2.02)]
    f.ajouter(c, [[2, 1, 0], [3, 2, 0], [5, 4, 0], [1, 5, 0], [6, 5, 1], [2, 6, 1], [7, 6, 2], [3, 7, 2], [4, 7, 3], [0, 4, 3], [6, 7, 4], [5, 6, 4]], EMAIL*.9, 10)
    f.bloc(-.35, .35, 0, .49, 1.58, 1.63, EMAIL*.95, .006)
    f.cyl((0, .1, 2.0), (0, .1, H+.01), .07, ACIER*.9, 20)
    # torchon plié sur la barre
    etoffe(f, -.08, .13, .33, .635, LIN, 3, .008, y=p+.055)


def meuble_haut(L):
    f = L.forme('cuisine', 'plan-travail', 'Plan de travail et placard haut', [(4.62, 9.4, 0, 180)])
    l, p = 1.9, .5
    f.bloc(-l/2, l/2, .02, p-.06, 0, .08, NOIR, 0)
    f.bloc(-l/2, l/2, 0, p-.02, .08, .82, PEINT_GRIS*.9, .003)
    for i in range(4):
        a = -l/2+.02+i*(l-.04)/4
        w = (l-.04)/4
        panneau(f, a+.005, a+w-.005, .1, .62, p-.02, PEINT_GRIS, bouton=(a+(.07 if i % 2 else w-.07), .5), bm=FAIENCE)
        f.bloc(a+.005, a+w-.005, p-.02, p-.0, .64, .8, PEINT_GRIS, .004)
        bouton_rond(f, a+w/2, p, .72, FAIENCE)
    f.bloc(-l/2-.005, l/2+.005, 0, p+.025, .82, .855, CHENE*.95, .005)
    f.obstacle(-l/2, l/2, 0, p, 0, .86)
    z = .855
    # moulin à café, balance, boîte à sucre emmaillotée, tas de torchons
    f.boite((.55, .22, z+.06), (.14, .14, .12), NOYER, .006)
    f.boite((.55, .295, z+.035), (.1, .01, .05), NOYER*.8, .003)
    bouton_rond(f, .55, .3, z+.035, LAITON, .008)
    f.tour([(0, 0), (.055, 0), (.07, .03), (.066, .05), (.03, .068), (.012, .07), (.01, .1), (0, .1)], LAITON*.9, 22, (.55, .22, z+.12))
    f.tube([(.55, .22, z+.215), (.5, .24, z+.225), (.43, .27, z+.22)], .005, FONTE, 7)
    f.cyl((.43, .27, z+.22), (.43, .27, z+.265), .009, NOYER, 12, .012)
    for i in range(5):
        with f.repere((.12+.004*i, .22, z+.011+i*.021), z=2*i-4):
            f.coussin((0, 0, 0), (.27, .2, .024), (LIN, LAINE, LIN*.9, LAINE_BLEUE, LIN*1.02)[i], 7, 20, 6)
    f.bloc(-.42, -.2, .09, .33, z, z+.045, FONTE, .008)
    f.tour([(0, .0), (.02, 0), (.02, .03), (.11, .05), (.115, .055), (.02, .042), (0, .042)], LAITON*.9, 24, (-.31, .21, z+.045))
    for i, h in enumerate((.12, .1, .13)):
        bouteille(f, -.82+i*.085, .13, z, h=.24+h*.4, r=.032, mat=(Mat('3a4a38', METAL, 60), Mat('70502f', METAL, 60), Mat('8c9a94', METAL, 60))[i])
    with f.repere((.98, 0, 0)):
        # l'étagère à casseroles
        f.bloc(-.72, -.02, 0, .2, 1.62, 1.645, PEINT_GRIS, .003)
        for x in (-.66, -.08):
            f.poutre((x, .01, 1.45), (x, .17, 1.62), .02, .025, PEINT_GRIS)
        for i in range(5):
            x = -.64+i*.13
            f.tube([(x, .16, 1.62), (x, .165, 1.6), (x, .18, 1.585), (x, .19, 1.6)], .003, FONTE, 6)
        for i, (r, k) in enumerate(((.085, 1), (.07, .9), (.056, 1.05), (.06, .8))):
            x = -.64+i*.13
            f.tube([(x, .187, 1.59), (x, .187, 1.42)], .006, CUIVRE*k if i < 3 else FONTE, 8)
            with f.repere((x, .15, 1.42-r)):
                f.tour([(0, 0), (r*.9, 0), (r, .05), (r*.98, .052), (r*.88, .004), (0, .004)], CUIVRE*k if i < 3 else FONTE, 24, axe=(0, 1, 0))
            f.tour([(r*.55, 0), (r*.75, .012), (r*.55, .024), (r*.3, .012)], FEUTRE, 16, (x, .09, 1.42-r), (0, 1, 0))
        for i, h in enumerate((.16, .14, .19, .12, .15)):
            pot(f, -.63+i*.135, .1, 1.645, .045, h, (Mat('7d8a7a', METAL, 60), FAIENCE, CARTON, FORMICA_ROUGE, Mat('6b7a86', METAL, 60))[i])
    with f.repere((0, .009, 0)):
        # calendrier illustré, vieux de plusieurs mois, et sa ficelle
        f.bloc(-.86, -.6, 0, .006, 1.22, 1.62, BLANC*.95, .001)
        for i in range(6):
            for j in range(7):
                f.bloc(-.85+j*.035, -.85+j*.035+.02, .006, .0066, 1.24+i*.024, 1.24+i*.024+.012, ENCRE_ if (i*7+j) % 5 else FORMICA_ROUGE, 0)
        f.bloc(-.85, -.61, .006, .0068, 1.41, 1.6, Mat('6f7765', PAPIER, 60), 0)
        f.bloc(-.85, -.61, .0068, .0074, 1.41, 1.47, Mat('4c4a3a', PAPIER, 60), 0)


def frigo(L):
    f = L.forme('cuisine', 'frigo', 'Réfrigérateur bombé', [(0, 6.93, 0, -90)])
    l, p, h = .62, .6, 1.42

    def coque(z0, z1, y0, y1, mat, r=.09):
        c = []
        for (x, z), a0 in (((l/2-r, z1-r), 0), ((-l/2+r, z1-r), pi/2), ((-l/2+r*.3, z0+r*.3), pi), ((l/2-r*.3, z0+r*.3), 3*pi/2)):
            rr = r if z > (z0+z1)/2 else r*.3
            c += [(x+rr*cos(a0+t), z+rr*sin(a0+t)) for t in np.linspace(0, pi/2, 7)]
        with f.repere((0, y0, 0), M=np.column_stack(([-1, 0, 0], [0, 0, 1], [0, 1, 0])).astype(float)):
            f.prisme(c, 0, y1-y0, mat, 45, b=.02)
    coque(.1, h, .0, .5, EMAIL*.93)
    coque(.17, h-.01, .5, .585, EMAIL)
    f.bloc(-l/2+.04, l/2-.04, .05, .5, .03, .13, BAKELITE*1.5, .005)
    for x in (-.24, .24):
        f.cyl((x, .45, 0), (x, .45, .06), .02, CAOUTCHOUC, 12)
        f.boite((x, .45, .006), (.09, .09, .012), FEUTRE, .003)
    with f.repere((.23, .585, .95)):
        f.boite((0, .008, 0), (.045, .016, .2), CHROME, .007)
        f.tube([(0, .01, -.07), (0, .045, -.06), (0, .05, .03), (0, .014, .07)], [.01, .011, .012, .01], CHROME, 10)
    f.boite((-.12, .588, 1.25), (.16, .006, .02), CHROME, .002)
    # sur la porte : un dessin d'horloges barrées, tenu par deux aimants ; sur le dessus, un panier et des boîtes
    feuille(f, 0, .5865, 1.35-.0, a=0, mur=True, graine=104, lignes=11)
    f.boule((.045, .595, 1.44), (.011, .006, .011), FORMICA_ROUGE, 12, 8)
    f.tour([(0, 0), (.12, 0), (.15, .11), (.155, .115), (.145, .115), (.115, .01), (0, .01)], BRUT, 26, (-.1, .25, h))
    for k in range(5):
        a = k*tau/5
        f.boule((-.1+.07*cos(a), .25+.07*sin(a), h+.1), .034, Mat('a58a55', FEUILLE, 60), 12, 8)
    f.boite((.17, .25, h+.07), (.16, .24, .14), CARTON, .004)
    f.obstacle(-l/2, l/2, 0, p, 0, h)


def vaisselier(L):
    f = L.forme('cuisine', 'vaisselier', 'Vaisselier de chêne', [(0, 8.35, 0, -90)])
    l, p = 1.3, .44
    m = CHENE*.8
    for x in (-l/2+.04, l/2-.04):
        for y in (.05, p-.05):
            f.bloc(x-.03, x+.03, y-.03, y+.03, 0, .12, m, .004)
            f.bloc(x-.036, x+.036, y-.036, y+.036, 0, .02, FEUTRE, .004)
    f.bloc(-l/2, l/2, 0, p-.02, .1, .86, m*.92, .003)
    for i in (-1, 1):
        panneau(f, *sorted((i*.02, i*(l/2-.03))), .13, .66, p-.02, m, .07, bouton=(i*.06, .42), bm=FONTE)
        f.bloc(*sorted((i*.02, i*(l/2-.03))), p-.02, p, .68, .83, m, .005)
        for s in (-.17, .17):
            f.tube([(i*.32+s*.3-.03, p, .76), (i*.32+s*.3-.03, p+.02, .745), (i*.32+s*.3+.03, p+.02, .745), (i*.32+s*.3+.03, p, .76)], .004, FONTE, 6)
    f.bloc(-l/2-.02, l/2+.02, 0, p+.02, .86, .89, m, .006)
    for x in (-l/2+.015, l/2-.015):
        f.bloc(x-.014, x+.014, 0, .27, .89, 2.05, m, .003)
    f.bloc(-l/2, l/2, 0, .015, .89, 2.05, m*.85, 0)
    f.bloc(-l/2-.03, l/2+.03, 0, .31, 2.05, 2.1, m, .012)
    bleu = Mat('4a5f7d', PIERRE, 50)
    for j, z in enumerate((1.2, 1.52, 1.82)):
        f.bloc(-l/2+.02, l/2-.02, .01, .25, z, z+.02, m, .003)
        f.bloc(-l/2+.02, l/2-.02, .19, .2, z+.02, z+.03, m, .002)
        f.poutre((-l/2+.02, .24, z+.09), (l/2-.02, .24, z+.09), .012, .016, m)
        n = 5 if j < 2 else 4
        for i in range(n):
            x = -l/2+.14+i*(l-.28)/(n-1)
            r = (.12, .115, .09)[j]
            if j == 1 and i == 3:
                continue            # une assiette manque
            with f.repere((x, .085, z+.02+r*.98), x=-78):
                assiette(f, 0, 0, -.012, r, FAIENCE, bleu)
                f.tour([(0, .0088), (r*.3, .0088), (r*.36, .0092), (0, .0092)], bleu, 18)
            if i < n-1:
                f.boite((x+(l-.28)/(n-1)/2, .1, z+.05), (.014, .08, .06), FEUTRE, .005)
    for i in range(6):
        bol(f, -l/2+.15+i*.12, .3, .89, .048, .055, FAIENCE, True)
        f.tour([(.02, .056), (.047, .056), (.047, .059), (.02, .059)], FEUTRE, 16, (-l/2+.15+i*.12, .3, .89))
    f.tour([(0, 0), (.07, 0), (.11, .05), (.115, .09), (.07, .13), (.06, .15), (.02, .165), (.018, .18), (0, .185)], FAIENCE, 28, (.42, .22, .89))
    f.obstacle(-l/2, l/2, 0, p, 0, 2.1)


def voilage(L):
    """Le brise-bise de la fenêtre de l'évier : la baie se lit d'un coup, même volets clos."""
    f = L.forme('cuisine', 'voilage', 'Brise-bise de la cuisine')
    for z0, z1, plis, g in ((1.13, 1.7, 9, 5), (1.98, 2.17, 11, 8)):
        etoffe(f, 1.66, 2.84, z0, z1, LIN*1.05, plis, .012, y=9.355, graine=g)
        f.cyl((1.6, 9.36, z1), (2.9, 9.36, z1), .008, LAITON, 10)
    for i in range(12):
        f.anneau((1.69+i*.102, 9.36, 1.7), .014, .0022, LAITON, 10, 4, axe=(1, 0, 0))


def cellier(L):
    f = L.forme('cuisine', 'cellier', 'Cellier fermé par un rideau')
    f.bloc(6.08, 6.18, 8.25, 9.4, 0, H, MUR_CUISINE, .004)
    f.bloc(6.06, 6.2, 8.2, 8.26, 0, H, PEINT_GRIS, .004)
    f.cyl((6.18, 8.25, 2.12), (7.3, 8.25, 2.12), .012, LAITON*.8, 12)
    f.bloc(6.18, 7.3, 8.22, 8.28, 2.14, H, MUR_CUISINE, .003)
    etoffe(f, 6.78, 7.29, .06, 2.1, LAINE*.62, 6, .035, y=8.25, graine=4)
    for i in range(8):
        f.anneau((6.8+i*.068, 8.25, 2.115), .018, .0025, LAITON*.8, 12, 5, axe=(1, .2, 0))
    f.obstacle(6.08, 6.18, 8.2, 9.4, 0, H)
    r = f.r
    for j, z in enumerate((.95, 1.3, 1.66, 2.02)):
        f.bloc(6.18, 7.3, 9.2, 9.4, z, z+.022, BRUT*.9, .003)
        for x in (6.24, 7.24):
            f.poutre((x, 9.39, z-.15), (x, 9.23, z), .02, .025, BRUT*.8)
        x = 6.27
        while x < 7.22:
            k = r.random()
            if k < .5:
                bocal(f, x, 9.3, z+.022, r)
                x += .105
            elif k < .72:
                pot(f, x, 9.3, z+.022, .045, r.uniform(.1, .17), Mat(r.choice(['7a4a3a', '6d7a68', 'a89468']), METAL, 70, .1))
                x += .105
            elif k < .9:
                bouteille(f, x-.01, 9.3, z+.022, h=.27)
                x += .085
            else:
                x += .07
    f.obstacle(6.18, 7.3, 9.22, 9.4, .9, 2.1)
    # sac de pommes de terre et balai
    f.coussin((7.12, 9.12, .17), (.34, .42, .4), CARTON*.85, 2.6, 22, 14, graine=5)
    f.obstacle(6.98, 7.3, 9., 9.4, 0, .4)
    f.cyl((6.24, 8.34, .14), (6.21, 8.31, 1.45), .012, PIN, 10)
    for i in range(16):
        f.cyl((6.24, 8.34, .16), (6.2+.0075*i, 8.33+.018*(i % 3), .0), .006, BRUT*.8, 5)


def bocal(f, x, y, z, r):
    h = r.uniform(.1, .16)
    f.tour([(0, 0), (.04, 0), (.044, .006), (.044, h*.8), (.036, h*.9), (.036, h)], Mat(r.choice(['5d3326', '6b6a3e', '8a6a35', '3b2530']), METAL, 60, .1), 12, (x, y, z))
    f.tour([(0, h), (.04, h), (.04, h+.012), (0, h+.014)], ACIER*1.1, 12, (x, y, z))
    f.tour([(.0365, h*.92), (.04, h*.93), (.04, h*.98), (.0365, h*.99)], FORMICA_ROUGE, 12, (x, y, z))
    f.bloc(x-.02, x+.02, y-.0452, y-.044, z+h*.3, z+h*.6, BLANC, 0)


def tapis_lirette(f, x0, y0, x1, y1, graine, tons, sens='x', ep=.011):
    """Un tapis en grille fine ; `sens` est celui des franges."""
    pas = .032
    n, m = int((x1-x0)/pas)+1, int((y1-y0)/pas)+1
    X, Y = np.meshgrid(np.linspace(x0, x1, n), np.linspace(y0, y1, m))
    p = np.column_stack((X.ravel(), Y.ravel()))
    bande = ((Y if sens == 'y' else X).ravel()/.055+.5*bruit(p, .3, graine)).astype(int)
    r = np.random.default_rng(graine)
    teint = A([rgb(t) for t in tons])[r.integers(0, len(tons), 400)][bande % 400]*(1+.12*r.random(len(p)))[:, None]
    Zz = ep+.0035*bruit(p, .22, graine)+.0018*np.sin((Y if sens == 'x' else X).ravel()/.032*pi)
    f.nappe(np.stack((X, Y, Zz.reshape(X.shape)), -1), LAINE.lie(), ep=ep-.002, pli=70, teinte=teint)
    franges(f, x0, y0, x1, y1, sens, r, tons[0])


def franges(f, x0, y0, x1, y1, sens, r, ton, l=.05):
    P, F = [], []
    a, b = (y0, y1) if sens == 'x' else (x0, x1)
    for bord, s in (((x0, -1), (x1, 1)) if sens == 'x' else ((y0, -1), (y1, 1))):
        for t in np.arange(a+.008, b-.004, .017):
            d, e = r.uniform(-.012, .012), r.uniform(.7, 1.1)*l
            q = [(bord-s*.004, t-.004, .008), (bord-s*.004, t+.004, .008), (bord+s*e*.5, t+.0045+d*.4, .007), (bord+s*e*.5, t-.0025+d*.4, .007), (bord+s*e, t+d+.002, .002), (bord+s*e, t+d-.002, .002)]
            k = len(P)
            P += [(u, v, z) if sens == 'x' else (v, u, z) for u, v, z in q]
            g = [[0, 3, 1], [1, 3, 2], [3, 5, 2], [2, 5, 4]]
            if (s > 0) != (sens == 'x'):
                g = [h[::-1] for h in g]
            F += [[k+i for i in h] for h in g]
    f.ajouter(P, F, Mat(ton, ETOFFE, 90)*1.1, 60)


def tapis_orient(f, x0, y0, x1, y1, graine=3, tons=('5a2a26', 'b09a72', '27303c', '7a5a3c'), pas=.042, ep=.012, sens='x'):
    """Bordures, champ semé, médaillon : chaque point du tapis porte sa laine."""
    n, m = int((x1-x0)/pas)+1, int((y1-y0)/pas)+1
    X, Y = np.meshgrid(np.linspace(x0, x1, n), np.linspace(y0, y1, m))
    p = np.column_stack((X.ravel(), Y.ravel()))
    T = A([rgb(t) for t in tons])
    d = np.minimum.reduce([p[:, 0]-x0, x1-p[:, 0], p[:, 1]-y0, y1-p[:, 1]])
    cx, cy, lx, ly = (x0+x1)/2, (y0+y1)/2, (x1-x0)/2, (y1-y0)/2
    u, v = np.abs(p[:, 0]-cx), np.abs(p[:, 1]-cy)
    q = np.zeros(len(p), int)
    a, b = (u/.21) % 1, (v/.21) % 1
    los = np.abs(a-.5)+np.abs(b-.5)
    q = np.where(los < .17, 1, np.where(los < .27, 2, 0))
    k = min(lx, ly)
    med = u/(k*1.05)+v/(k*.8)
    if k > .6:
        q = np.where(med < .95, 2, q); q = np.where(med < .86, 3, q); q = np.where((med < .8) & (los > .2), 0, q)
        q = np.where(med < .42, 1, q); q = np.where(med < .33, 2, q); q = np.where(med < .16, 1, q)
    w = .16 if k > .6 else .075
    q = np.where(d < w*1.35, 1, q); q = np.where(d < w*1.15, 2, q)
    s = np.where((p[:, 1]-y0 < w*1.15) | (y1-p[:, 1] < w*1.15), p[:, 0], p[:, 1])
    q = np.where((d < w*.95) & (d > w*.3) & (np.abs(((s/(w*.9)) % 1)-.5)*w+np.abs(d-w*.62) < w*.26), 1, q)
    q = np.where(d < w*.25, 1, q); q = np.where(d < w*.12, 0, q)
    use = 1+.12*bruit(p, .35, graine)+.08*bruit(p, .06, graine+1)
    Zz = ep+.004*bruit(p, .5, graine)+.0012*bruit(p, .05, graine+2)
    f.nappe(np.stack((X, Y, Zz.reshape(X.shape)), -1), LAINE.lie(), ep=ep-.002, pli=70, teinte=T[q]*use[:, None])
    franges(f, x0, y0, x1, y1, sens, np.random.default_rng(graine), tons[1])


def tapis(L):
    f = L.forme('tapis', 'couloir', 'Chemins du couloir')
    ro = ('5a2a26', 'b09a72', '27303c', '7a5a3c')
    tapis_orient(f, 6.1, 4.42, 9.55, 5.15, 5, ro)
    tapis_orient(f, 11.2, 4.42, 13.35, 5.15, 6, ro)
    f = L.forme('tapis', 'salon', 'Tapis du salon')
    tapis_orient(f, 1., 1.2, 4.6, 4.3, 7, ('4b2622', 'a89470', '25303a', '74553a'), .042, .014)
    tapis_lirette(f, 4.63, 2.2, 5.58, 3., 8, ['7d6f58', '5a4a3a', '8c8068'], 'y')
    f = L.forme('tapis', 'entree', "Tapis et paillassons de l'entrée")
    tapis_orient(f, 6.5, 1.05, 7.5, 3.45, 9, ('3a3f34', 'a3936e', '5c2f28', '6d5a3e'), sens='y')
    for i, (a, dx) in enumerate(((0, 0), (3, .02), (-4, -.015))):     # trois paillassons l'un sur l'autre
        with f.repere((6.9+dx, .42, .012*i), z=a):
            X, Y = np.meshgrid(np.linspace(-.52+.05*i, .52-.05*i, 40), np.linspace(-.35+.03*i, .35-.03*i, 26))
            Zz = .012+.0025*np.sin(X*170)*np.sin(Y*160)
            f.nappe(np.stack((X, Y, Zz), -1), (BRUT, FEUTRE, BRUT*.8)[i], ep=.01, pli=70)
    f = L.forme('tapis', 'cuisine', 'Lirettes de la cuisine')
    t = ['8c8068', '5b3a34', '3f4c58', 'a39677', '6d6a50', '7d4a3c']
    tapis_lirette(f, 1.75, 8.05, 3.35, 8.75, 10, t)
    tapis_lirette(f, 5.6, 5.75, 6.95, 7.3, 11, t[::-1], 'y')
    tapis_lirette(f, 1.95, 6.2, 3.1, 6.85, 12, t[2:]+t[:2])
    f = L.forme('tapis', 'chambres', 'Tapis du bureau, de la chambre et de la salle de bain')
    tapis_orient(f, 8.55, 1.45, 10.25, 3.75, 13, ('37302a', '8f8266', '5d3a30', '4e5a50'), .04, sens='y')
    tapis_lirette(f, 10.72, 7.35, 11.36, 8.85, 14, ['b8ab94', '9c8f78'], 'y')
    tapis_lirette(f, 12.86, 7.15, 13.62, 8.85, 15, ['b8ab94', '9c8f78', '7f735f'], 'y')
    tapis_orient(f, 11.15, 6.42, 13., 7.15, 16, ('454a56', 'a89a7c', '6b3a34', '5b5140'))
    tapis_lirette(f, 8.05, 7.9, 9.15, 8.55, 17, ['c9c0ac', 'b3a992', 'd0c8b6'])
    f = L.forme('tapis', 'atelier', "Chutes de moquette de l'atelier")
    for i, (a, b, c, d, t) in enumerate(((12.2, .82, 12.95, 1.52, '5b4a3c'), (12.9, .8, 13.7, 1.55, '4a5550'))):
        X, Y = np.meshgrid(np.linspace(a, c, 24), np.linspace(b, d, 22))
        p = np.column_stack((X.ravel(), Y.ravel()))
        f.nappe(np.stack((X+.012*np.sin(Y*19)*(X > c-.01), Y, (.011+.006*i+.004*bruit(p, .2, i)).reshape(X.shape)), -1), Mat(t, ETOFFE, 100), ep=.008, pli=70, teinte=1+.1*bruit(p, .07, i+4))


# ---- salon
def cheminee(L):
    f = L.forme('salon', 'cheminee', 'Cheminée de pierre', [(0, 2.9, 0, -90)])
    l, p = 1.5, .36
    pi_ = TAILLE*.95
    for s in (-1, 1):
        f.bloc(*sorted((s*.5, s*.75)), 0, p-.05, 0, .14, pi_, .008)
        f.bloc(*sorted((s*.52, s*.73)), 0, p-.08, .14, .92, pi_, .01)
        f.bloc(*sorted((s*.565, s*.685)), p-.08, p-.065, .22, .84, pi_, .006)
        f.bloc(*sorted((s*.5, s*.75)), 0, p-.05, .92, .99, pi_, .01)
    f.bloc(-.75, .75, 0, p-.06, .99, 1.11, pi_, .008)
    f.boite((0, p-.055, 1.05), (.26, .02, .085), pi_, .008)
    f.tour([(0, 0), (.036, 0), (.036, .006), (.026, .01), (.014, .006), (0, .012)], pi_, 20, (0, p-.045, 1.05), (0, 1, 0))
    f.bloc(-.82, .82, 0, p+.03, 1.11, 1.165, pi_, .014)
    # foyer noir, plaque de fonte, chenets, cendre froide, dalle
    f.bloc(-.5, .5, -.42, -.4, 0, 1., FONTE, 0)
    for s in (-1, 1):
        f.bloc(*sorted((s*.5, s*.53)), -.42, .1, 0, 1., BRIQUE*.45, 0)
    f.bloc(-.53, .53, -.42, .1, .92, .99, NOIR, 0)
    f.bloc(-.53, .53, -.42, .3, -.02, .012, BRIQUE*.5, 0)
    f.bloc(-.34, .34, -.4, -.375, .02, .62, FONTE*1.3, .006)
    f.moulure([(0, 0), (0, .02), (-.02, .025), (-.035, 0)], [(-.34, -.375, .02), (-.34, -.375, .62), (.34, -.375, .62), (.34, -.375, .02)], FONTE*1.3, normale=(0, 1, 0), ferme=True)
    f.bloc(-.8, .8, p-.05, p+.28, .0, .022, ARDOISE*1.2, .006)
    for s in (-.2, .2):
        f.poutre((s, -.3, .1), (s, .12, .1), .02, .02, FONTE)
        f.tube([(s-.05, .12, .012), (s, .12, .09), (s+.05, .12, .012)], .01, FONTE, 8)
        f.tour([(0, .08), (.014, .08), (.01, .16), (.018, .2), (.01, .24), (.02, .27), (0, .295)], FONTE*1.2, 14, (s, .13, 0))
        f.cyl((s, -.3, .0), (s, -.3, .1), .01, FONTE, 8)
    for y, r, x in ((-.2, .055, -.02), (-.06, .06, .03)):
        f.cyl((x-.3, y, .11+r), (x+.3, y+.03, .11+r), r, ECORCE*.7, 14, r*.85, .006)
    X, Y = np.meshgrid(np.linspace(-.42, .42, 24), np.linspace(-.38, .18, 14))
    q = np.column_stack((X.ravel(), Y.ravel()))
    f.nappe(np.stack((X, Y, .014+.035*np.exp(-(X/.28)**2-((Y+.1)/.2)**2)+.008*bruit(q, .06, 2).reshape(X.shape)), -1), Mat('8c8880', TERRE, 70), pli=70)
    # serviteur : les outils sont chacun dans une chaussette
    f.cyl((.95, .16, 0), (.95, .16, .02), .09, FONTE, 20)
    f.cyl((.95, .16, .02), (.95, .16, .72), .009, FONTE, 10)
    f.boule((.95, .16, .74), .02, LAITON, 14, 10)
    for k in range(3):
        a = k*tau/3+.5
        x, y = .95+.06*cos(a), .16+.06*sin(a)
        f.poutre((.95, .16, .66), (x, y, .66), .01, .008, FONTE)
        f.cyl((x, y, .2), (x, y, .67), .006, FONTE, 8)
        chaussette(f, x, y, .24, (LAINE, LAINE_ROUGE, LAINE_BLEUE)[k], .02, k, .06)
    # manteau : photos retournées, deux douilles, une boîte ; la pendule est à part au centre
    f.obstacle(-.82, .82, 0, p+.03, 0, 1.17)
    f.obstacle(.85, 1.06, .05, .27, 0, .75)
    for x in (-.62, .62):
        f.tour([(0, 0), (.05, 0), (.052, .01), (.03, .02), (.012, .05), (.02, .09), (.012, .13), (.016, .19), (.03, .205), (.03, .212), (.012, .212), (.012, .2), (0, .2)], LAITON*.9, 20, (x, .16, 1.165))
        f.cyl((x, .16, 1.365), (x, .16, 1.365+(.1 if x < 0 else .055)), .011, BLANC, 12)
    f.boite((.36, .16, 1.19), (.16, .1, .05), ACAJOU, .004)
    with f.repere((-.36, .17, 1.165), z=180-8, x=0):         # un cadre tourné contre le mur
        f.boite((0, -.0, .09), (.15, .012, .18), CARTON, .002)
        f.poutre((0, .006, .13), (0, .07, .0), .03, .004, CARTON*.8)
    # trumeau : miroir au tain piqué
    f.bloc(-.55, .55, 0, .012, 1.3, 2.2, NOYER*.6, 0)
    f.moulure([(0, 0), (0, .02), (-.012, .034), (-.03, .03), (-.05, .038), (-.07, .02), (-.075, 0)], [(-.55, 0, 1.27), (-.55, 0, 2.23), (.55, 0, 2.23), (.55, 0, 1.27)], LAITON*.7, normale=(0, 1, 0), ferme=True)
    f.bloc(-.48, .48, .012, .0135, 1.35, 2.16, Mat('9aa3a3', METAL, 25), 0)
    r = Random(3)
    for _ in range(46):
        u, v = r.choice((r.uniform(-.47, -.36), r.uniform(.36, .47))), r.uniform(1.36, 2.15)
        if r.random() < .5:
            u, v = r.uniform(-.47, .47), r.choice((r.uniform(1.36, 1.44), r.uniform(2.08, 2.15)))
        f.cyl((u, .0135, v), (u, .0139, v), r.uniform(.004, .016), Mat('4f4c46', METAL, 70), 9, bi=0)


def pied_feutre(f, x, y, h, r=.022, mat=NOYER, z=0.):
    f.cyl((x, y, z+.008), (x, y, z+h), r*.75, mat, 12, r)
    f.tour([(0, 0), (r*1.35, 0), (r*1.35, .012), (r*.7, .016), (r*.7, .008), (0, .008)], FEUTRE, 14, (x, y, z))


def canape(L):
    # dos vers l'est : il fait écran quand on entre
    f = L.forme('salon', 'canape', 'Canapé de velours et sa couverture au crochet', [(3.98, 2.65, 0, 90)])
    l, p = 1.9, .9
    v = VELOURS
    for x in (-l/2+.12, 0, l/2-.12):
        for y in (.1, p-.1):
            pied_feutre(f, x, y, .12)
    f.coussin((0, p/2, .21), (l, p*.98, .2), v*.85, 9, 40, 8)
    f.coussin((0, .13, .55), (l*.97, .24, .62), v, 5, 40, 14, graine=1)
    for s in (-1, 1):
        f.coussin((s*(l/2-.1), p/2+.02, .4), (.22, p*.94, .5), v*.95, 5, 24, 14, graine=2+s)
        with f.repere((s*(l/2-.1), p-.02, .53)):
            f.tour([(0, 0), (.055, 0), (.07, .008), (.075, .0), (.082, .01), (0, .014)][::1], v*.8, 20, axe=(0, 1, 0))
    for i in range(3):
        x = -.55+i*.55
        f.coussin((x, .53, .38+(.0 if i != 0 else -.012)), (.55, .66, .17), v*1.05, 5, 26, 10, creux=.03 if i == 0 else .0, graine=5+i)
        f.coussin((x, .29, .66), (.54, .19, .42), v*1.03, 5, 26, 12, graine=9+i)
    # couverture à carrés de crochet
    n, m = 40, 46
    X = np.linspace(-.72, -.02, n)
    s = np.linspace(0, 1.5, m)
    prof = np.interp(s, [0, .42, .5, .62, 1.05, 1.13, 1.5], [0, 1, 2, 3, 4, 5, 6])
    y = np.interp(prof, range(7), [-.012, -.012, .1, .27, .4, .85, .885])
    z = np.interp(prof, range(7), [.42, .84, .885, .86, .475, .47, .2])
    PX, PS = np.meshgrid(X, s)
    q = np.column_stack((PX.ravel(), PS.ravel()))
    b = .007*bruit(q, .11, 3).reshape(PX.shape)
    P = np.stack((PX+.02*np.sin(PS*4), np.broadcast_to(y[:, None], PX.shape)+b+(s[:, None] > 1.13)*.01, np.broadcast_to(z[:, None], PX.shape)+b+.012), -1)
    a, c = ((PX+1)/.1167) % 1, (PS/.1167) % 1
    e = np.maximum(np.abs(a-.5), np.abs(c-.5))
    T = np.where(e > .42, .45, np.where(e > .3, 1.05, np.where(e > .18, .7, 1.2)))
    f.nappe(P[:, ::-1], LAINE, ep=.007, pli=80, teinte=T[:, ::-1].ravel())
    with f.repere((.62, .5, .56), z=12, x=58):
        f.coussin((0, 0, 0), (.4, .4, .13), LAINE_ROUGE, 3.4, 24, 10, graine=2)
    f.obstacle(-l/2, l/2, 0, p, 0, .85)


def table_basse(L):
    f = L.forme('salon', 'table-basse', 'Table basse en rotin et verre fumé', [(2.18, 2.65, 0, 90)])
    l, p = 1.05, .48
    for x in (-l/2+.06, l/2-.06):
        for y in (-p/2+.05, p/2-.05):
            f.poutre((x*1.05, y*1.05, .01), (x, y, .39), .028, .028, CHENE, .005)
            f.boite((x*1.05, y*1.05, .006), (.045, .045, .012), FEUTRE, .003)
    f.bloc(-l/2, l/2, -p/2, p/2, .385, .415, CHENE, .008)
    f.bloc(-l/2+.08, l/2-.08, -p/2+.06, p/2-.06, .16, .175, CHENE*.9, .004)
    z = .415
    for i in range(4):
        with f.repere((-.3, .02, z+i*.009), z=-6+5*i):
            f.boite((0, 0, .004), (.21, .28, .008), (BLANC, CARTON, PAPIER_JAUNE, BLANC)[i], .001)
            if i == 3:
                f.boite((0, .02, .0083), (.17, .15, .0006), Mat('5a5f58', PAPIER, 60), 0)
                f.boite((0, .118, .0083), (.17, .025, .0006), ENCRE_, 0)
    # lunettes posées, cendrier vide, jeu de patience interrompu
    for s in (-1, 1):
        f.anneau((.0+s*.03, -.12, z+.012), .024, .0022, BAKELITE, 20, 6, axe=(0, 1, .35))
        f.tube([(s*.054, -.12, z+.018), (s*.06, -.06, z+.006), (s*.052, .0, z+.004)], .0018, BAKELITE, 6)
    f.tube([(-.007, -.12, z+.02), (0, -.122, z+.024), (.007, -.12, z+.02)], .002, BAKELITE, 6)
    r = Random(5)
    for i in range(7):
        for j in range(1+i % 3):
            with f.repere((.15+i*.045 if i < 7 else 0, .08-j*.03, z+.0006+j*.0007), z=r.uniform(-4, 4)):
                f.boite((0, 0, 0), (.036, .055, .0007), BLANC, 0)
                f.boite((0, .004, .0005), (.014, .018, .0004), LAINE_ROUGE if (i+j) % 2 else ENCRE_, 0)
    f.obstacle(-l/2, l/2, -p/2, p/2, 0, .42)


def gueridon_note(L):
    f = L.forme('salon', 'gueridon', 'Petite table au bout du fauteuil', [(2.15, .62, 0, 0)])
    f.tour([(0, 0), (.022, .0), (.03, .04), (.018, .1), (.026, .22), (.016, .32), (.03, .42), (.024, .5), (.03, .515), (0, .515)], ACAJOU, 18)
    for k in range(3):
        a = k*tau/3+.5
        f.tube([(.02*cos(a), .02*sin(a), .16), (.1*cos(a), .1*sin(a), .13), (.17*cos(a), .17*sin(a), .035), (.2*cos(a), .2*sin(a), .02)], [.014, .013, .011, .013], ACAJOU, 8)
        f.boule((.2*cos(a), .2*sin(a), .014), (.022, .022, .014), FEUTRE, 12, 8)
    f.tour([(0, .515), (.2, .515), (.215, .522), (.215, .533), (.205, .54), (.19, .535), (0, .535)], ACAJOU, 34)
    feuille(f, -.02, -.01, .5355, a=172, graine=102, lignes=8)
    f.tour([(0, 0), (.028, 0), (.03, .012), (.03, .04), (.026, .045), (.02, .046), (0, .046)], Mat('5b3a22', METAL, 50), 16, (.13, .07, .535))
    f.cyl((.12, -.1, .54), (.17, .0, .54), .004, FORMICA_ROUGE, 6)
    f.obstacle(-.2, .2, -.2, .2, 0, .55)
    f.obstacle(-1.28, -.62, .07, .73, 0, .8)       # le fauteuil, qui pivote sur place


def television(L):
    f = L.forme('salon', 'television', 'Téléviseur sur son meuble', [(.42, 4.62, 0, -128)])
    f.bloc(-.4, .4, -.22, .2, .13, .5, NOYER, .006)
    for s in (-1, 1):
        f.bloc(*sorted((s*.01, s*.39)), .2, .214, .15, .48, NOYER*1.15, .004)
        f.cyl((s*.05, .214, .32), (s*.05, .226, .32), .012, LAITON, 12)
        for y in (-.17, .15):
            f.cyl((s*.36, y, .0), (s*.34, y, .13), .011, NOYER*.8, 10, .018)
            f.boite((s*.36, y, .005), (.04, .04, .01), FEUTRE, .003)
    z = .5
    # napperon
    n = 40
    a = np.arange(n)*tau/n
    c = [(.4*cos(t)*(1+.03*(i % 2)), .2*sin(t)*(1+.05*(i % 2))) for i, t in enumerate(a)]
    f.prisme(c, z, z+.002, LIN, 20)
    f.bloc(-.33, .33, -.06, .2, z+.02, z+.5, NOYER*.95, .012)
    f.bloc(-.22, .24, -.26, -.05, z+.07, z+.42, BAKELITE*1.4, .05)
    for s in (-1, 1):
        f.cyl((s*.27, .08, z), (s*.27, .08, z+.025), .018, CAOUTCHOUC, 10)
    f.bloc(-.32, .32, .2, .206, z+.03, z+.49, BAKELITE*1.6, .004)
    X, Y = np.meshgrid(np.linspace(-1, 1, 15), np.linspace(-1, 1, 13))
    k = lambda u, v: np.sign(u)*np.abs(u)*(1-.06*v*v)
    P = np.stack((-.07+.22*k(X, Y), .207+.026*(1-.5*X*X-.5*Y*Y), z+.17+.185*k(Y, X)), -1)
    f.nappe(P[:, ::-1], Mat('2c3230', METAL, 20), pli=70)
    f.moulure([(0, 0), (0, .018), (-.012, .02), (-.02, .004), (-.02, 0)], [(-.3, .206, z+.075), (-.3, .206, z+.465), (.16, .206, z+.465), (.16, .206, z+.075)], ACIER*1.1, normale=(0, 1, 0), ferme=True)
    for i in range(2):
        f.tour([(0, 0), (.026, 0), (.024, .016), (.012, .018), (0, .018)], ACIER*1.2, 18, (.24, .206, z+.4-i*.075), (0, 1, 0))
    for i in range(9):
        f.bloc(.19, .29, .206, .209, z+.08+i*.022, z+.09+i*.022, BAKELITE, 0)
    # un édredon plié posé dessus pour l'étouffer, antenne en V
    f.coussin((-.02, .06, z+.56), (.6, .28, .13), LAINE*.85, 5, 26, 10, graine=4)
    f.boite((-.0, -.02, z+.635), (.09, .06, .03), BAKELITE, .01)
    for s in (-1, 1):
        f.cyl((s*.02, -.02, z+.645), (s*.26, -.08, z+1.05), .0028, CHROME, 7, .0018)
    f.obstacle(-.41, .41, -.25, .22, 0, 1.1)


def bahut(L):
    f = L.forme('salon', 'bahut', 'Bahut de noyer', [(3.3, 5.45, 0, 180)])
    l, p, m = 1.8, .44, NOYER
    f.bloc(-l/2, l/2, 0, p, .05, .11, m*.9, .012)
    for x in (-l/2+.09, l/2-.09):
        for y in (.07, p-.06):
            f.boule((x, y, .035), (.045, .045, .035), m*.8, 14, 8)
            f.cyl((x, y, 0), (x, y, .008), .05, FEUTRE, 14)
    f.bloc(-l/2+.02, l/2-.02, 0, p-.025, .11, .92, m*.9, .003)
    w = (l-.1)/3
    for i in range(3):
        a = -l/2+.05+i*w
        panneau(f, a+.03, a+w-.03, .15, .7, p-.025, m, .07, .024, bouton=(a+(w-.065 if i < 2 else .065), .44))
        # losange en relief au cœur du panneau
        c = a+w/2
        with f.repere((c, p-.025+.012, .425), M=np.column_stack(([-1, 0, 0], [0, 0, 1], [0, 1, 0])).astype(float)):
            f.prisme([(.09, 0), (0, .15), (-.09, 0), (0, -.15)], 0, .012, m*1.1, 10, b=.008)
        f.bloc(a+.03, a+w-.03, p-.025, p-.004, .73, .88, m, .006)
        for s in (-.12, .12):
            f.tube([(c+s-.03, p-.004, .81), (c+s-.025, p+.016, .795), (c+s+.025, p+.016, .795), (c+s+.03, p-.004, .81)], .0035, LAITON, 6)
        for s in (a+.012, a+w-.012):
            f.tour([(0, 0), (.012, 0), (.014, .03), (.008, .05), (.013, .2), (.008, .42), (.014, .55), (.012, .58), (0, .58)], m*.95, 12, (s, p-.022, .13))
    f.bloc(-l/2-.015, l/2+.015, 0, p+.02, .92, .955, m, .01)
    z = .955
    # dessus : service à liqueur emmailloté, tourne-disque fermé, vase vide
    f.boite((-.5, .22, z+.06), (.42, .32, .12), CUIR, .012)
    f.boite((-.5, .385, z+.06), (.05, .008, .035), LAITON, .002)
    f.tour([(0, 0), (.045, 0), (.05, .01), (.075, .1), (.06, .19), (.032, .25), (.045, .29), (.04, .29), (.026, .25), (.05, .18), (0, .02)], Mat('5d6f7a', METAL, 55), 26, (.62, .22, z))
    for i in range(6):
        f.coussin((.02+.085*(i % 3), .16+.1*(i//3), z+.035), (.07, .07, .075), LAINE*.95, 2.5, 14, 8, graine=i)
    f.obstacle(-l/2, l/2, 0, p, 0, 1.)
    cadre(f, -.55, 1.72, .42, .34, sujet=0, graine=2)
    cadre(f, .1, 1.75, .3, .4, LAITON*.8, 1)
    f.bloc(.45, .73, 0, .0012, 1.52, 1.9, Mat('c0b48c', PAPIER, 40), 0)       # trace claire d'un cadre décroché
    f.cyl((.59, 0, 1.94), (.59, .018, 1.945), .002, ACIER, 6)


def bibliotheque_salon(L):
    f = L.forme('salon', 'bibliotheque', 'Bibliothèque', [(5.6, 4.35, 0, 90)])
    l, p, h, m = 1.3, .3, 2.12, NOYER*1.05
    r = Random(12)
    f.bloc(-l/2, l/2, 0, .012, 0, h, m*.7, 0)
    for x in (-l/2+.012, 0, l/2-.012):
        f.bloc(x-.012, x+.012, 0, p, .06, h, m, .003)
    f.bloc(-l/2, l/2, 0, p-.02, 0, .07, m*.8, .003)
    f.bloc(-l/2-.02, l/2+.02, 0, p+.02, h, h+.035, m, .01)
    zs = [.07, .42, .74, 1.05, 1.36, 1.68]
    for j, z in enumerate(zs):
        f.bloc(-l/2+.012, l/2-.012, .01, p-.01, z, z+.02, m, .003)
        for s in (0, 1):
            a = -l/2+.03+s*(l/2-.012)
            if (j, s) == (3, 1):
                f.tour([(0, 0), (.06, 0), (.03, .02), (.012, .05), (.012, .08), (0, .08)], NOYER, 16, (a+.28, .15, z+.02))
                f.boule((a+.28, .15, z+.19), .09, Mat('7d8b86', PAPIER, 60), 24, 16)
                f.anneau((a+.28, .15, z+.19), .1, .003, LAITON, 30, 6, axe=(.4, 1, 0))
                rangee_livres(f, a, a+.14, p-.05, z+.02, .25, r)
            elif (j, s) == (5, 0):
                rangee_livres(f, a, a+.3, p-.05, z+.02, .25, r)
                f.boite((a+.45, .15, z+.09), (.22, .2, .14), CARTON, .004)
            else:
                rangee_livres(f, a, a+l/2-.035-r.uniform(0, .12), p-.05, z+.02, .28, r)
    f.obstacle(-l/2, l/2, 0, p, 0, h)


def paravent(L):
    f = L.forme('salon', 'paravent', 'Paravent de toile')
    pts = [(4.5, .94), (4.86, 1.1), (5.2, .94), (5.54, 1.08)]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        a = np.degrees(np.arctan2(y1-y0, x1-x0))
        l = np.hypot(x1-x0, y1-y0)
        with f.repere((x0, y0, 0), z=a):
            for x in (.014, l-.014):
                f.bloc(x-.014, x+.014, -.013, .013, .012, 1.72, ACAJOU, .003)
                f.boite((x, 0, .007), (.034, .034, .014), FEUTRE, .003)
            for z in (.12, .62, 1.7):
                f.bloc(.028, l-.028, -.011, .011, z-.02, z+.02, ACAJOU, .003)
            n, m = 22, 9
            X, Zz = np.meshgrid(np.linspace(.028, l-.028, n), np.linspace(.13, 1.69, m))
            f.nappe(np.stack((X, .004*np.sin(X*140), Zz), -1), LIN*.8, ep=.002, pli=80)
    f.obstacle(4.5, 5.55, .92, 1.12, 0, 1.72)


def lampadaire(L):
    f = L.forme('salon', 'lampadaire', 'Lampadaire à abat-jour plissé', [(3.55, 4.02, 0, 0)])
    f.tour([(0, 0), (.14, 0), (.145, .012), (.06, .035), (.02, .05), (.014, .1), (.014, .7), (.024, .72), (.024, .74), (.012, .76), (.012, 1.42), (0, 1.42)], LAITON*.8, 22)
    abat_jour(f, 0, 0, 1.38, .14, .24, .3, RIDEAU*1.5)
    f.obstacle(-.13, .13, -.13, .13, 0, 1.6)


def abat_jour(f, x, y, z, r0, r1, h, mat, plis=36, ampoule=True):
    """Évasé vers le bas, tissu plissé sur deux cercles."""
    a = np.arange(plis*4)*tau/(plis*4)
    P = []
    for t in (0, .02, .5, .98, 1):
        r = r1+(r0-r1)*t+(.004 if t in (.02, .98) else 0)-.012*np.sin(t*pi)
        P.append(np.column_stack((x+(r+.004*np.cos(plis*a))*np.cos(a), y+(r+.004*np.cos(plis*a))*np.sin(a), np.full(len(a), z+h*t))))
    q = A(P)
    q = np.concatenate((q, q[:, :1]), 1)
    f.nappe(q, mat, ep=.002, pli=70)
    for r, t in ((r1, 0), (r0, 1)):
        f.anneau((x, y, z+h*t), r, .004, mat*.7, 32, 6)
    for k in range(3):
        b = k*tau/3
        f.cyl((x, y, z+h*.8), (x+r0*cos(b), y+r0*sin(b), z+h), .002, LAITON, 6)
    if ampoule:
        ampoule_(f, x, y, z+h*.38)


def ampoule_(f, x, y, z, bas=False):
    s = -1 if bas else 1
    p = [(0, 0), (.013, 0), (.013, .03), (.012, .034)]
    f.tour(p, LAITON, 12, (x, y, z-s*.034), (0, 0, s))
    f.tour([(.011, 0), (.014, .012), (.029, .045), (.03, .06), (.022, .08), (0, .09)], AMPOULE, 16, (x, y, z), (0, 0, s))


def lustre(L):
    f = L.forme('salon', 'lustre', 'Lustre à trois tulipes', [(2.6, 2.75, 0, 20)])
    f.tour([(0, 0), (.012, .001), (.045, .016), (.05, .036), (0, .036)], LAITON*.85, 20, (0, 0, 2.365-.036))
    for i in range(8):
        f.anneau((0, 0, 2.31-i*.026), .009, .0018, LAITON*.85, 12, 5, axe=(1, 0, 0) if i % 2 else (0, 1, 0))
    f.tour([(0, 0), (.012, .005), (.028, .03), (.018, .06), (.03, .08), (.012, .12), (0, .125)], NOYER, 16, (0, 0, 1.985))
    for k in range(3):
        a = k*tau/3
        c, s = cos(a), sin(a)
        f.tube([(.02*c, .02*s, 2.05), (.1*c, .1*s, 2.0), (.2*c, .2*s, 1.99), (.26*c, .26*s, 2.04)], .008, LAITON*.85, 8)
        f.tour([(0, 0), (.02, 0), (.03, .02), (.055, .06), (.075, .11), (.07, .112), (.05, .06), (.02, .02), (0, .018)], Mat('d8cdb4', METAL, 40), 20, (.26*c, .26*s, 2.04))
        ampoule_(f, .26*c, .26*s, 2.09)


# ---- entrée et couloir
def patere(f, x, z):
    f.tour([(0, 0), (.022, 0), (.02, .006), (.008, .01), (.007, .05), (.016, .06), (.016, .068), (0, .075)], LAITON*.8, 14, (x, .02, z), (0, 1, 0))
    f.tube([(x, .025, z-.05), (x, .055, z-.075), (x, .075, z-.055)], .005, LAITON*.8, 7)


def manteau(f, x, z, l, h, mat, graine, ouvert=.03, e=.19):
    """Un vêtement pendu : épaules, plis, manches, col."""
    n, m = 30, 20
    a = np.arange(n)*tau/n
    P = []
    for i, t in enumerate(np.linspace(0, 1, m)):
        w = l/2*np.interp(t, [0, .06, .16, .5, 1], [.16, .5, .86, .9, 1.05])
        d = e/2*np.interp(t, [0, .06, .16, .5, 1], [.3, .5, .8, .95, 1.1])
        pl = 1+np.interp(t, [0, .2, 1], [0, .05, .17])*np.sin(7*a+graine+1.4*t)+.04*np.sin(12*a+graine*2)
        P.append(np.column_stack((x+w*pl*np.cos(a), .03+d+d*.92*pl*np.sin(a), np.full(n, z-h*t)-.012*np.cos(3*a+graine)*t)))
    q = np.concatenate(P[::-1])
    from forge import grille
    f.ajouter(q, np.concatenate((grille(n, m, True), [[0, i+1, i] for i in range(1, n-1)], [[n*(m-1), n*(m-1)+i, n*(m-1)+i+1] for i in range(1, n-1)])), mat, 70, teinte=1+.06*bruit(q, .12, graine))
    for s in (-1, 1):
        t = np.linspace(0, 1, 12)
        f.tube(np.column_stack((x+s*(l*.4+.035*np.sin(t*2.2)), .03+e*.55+.03*np.sin(t*3+graine), z-h*(.09+.6*t))), np.interp(t, [0, .2, .9, 1], [.03, .055, .05, .046]), mat*.93, 12)
        f.moulure([(0, 0), (.02, .004), (.05, .003), (.05, -.004), (0, -.005)], [(x+s*.015, .03+e*.97, z-h*.3), (x+s*.05, .03+e*.85, z-h*.12), (x+s*.03, .05+e*.3, z-.0)], mat*.85, normale=(0, 1, .3))
    for i in range(4):
        f.cyl((x+.03, .03+e*.98+.012, z-h*(.35+.13*i)), (x+.03, .03+e*.98+.02, z-h*(.35+.13*i)), .011, BAKELITE, 12)
    f.boite((x+l*.23, .03+e*.98, z-h*.6), (.12, .012, .012), mat*.8, .004)


def entree(L):
    f = L.forme('entree', 'porte-manteau', 'Vêtements pendus', [(8.1, 1.52, 0, 90)])
    f.bloc(-.5, .5, 0, .022, 1.68, 1.8, NOYER, .006)
    f.bloc(-.52, .52, 0, .2, 1.86, 1.88, NOYER, .006)
    for x in (-.45, .45):
        f.poutre((x, .02, 1.72), (x, .17, 1.86), .02, .02, NOYER)
    for i in range(5):
        patere(f, -.4+i*.2, 1.74)
    manteau(f, -.36, 1.71, .42, 1.08, Mat('34363a', ETOFFE, 95), 1)
    manteau(f, .02, 1.71, .4, .92, Mat('5e5240', ETOFFE, 100), 4, e=.17)
    manteau(f, .37, 1.71, .36, .72, Mat('4a5348', ETOFFE, 100), 7, e=.15)
    # chapeau et casquette sur la tablette
    f.tour([(0, 0), (.15, 0), (.165, .012), (.16, .016), (.09, .012), (.086, .02), (.082, .09), (.06, .115), (.03, .105), (0, .108)], Mat('3b332b', ETOFFE, 95), 30, (-.25, .13, 1.88))
    f.tour([(.0865, .018), (.0885, .02), (.0875, .042), (.0855, .042)], BAKELITE, 30, (-.25, .13, 1.88))
    f.coussin((.18, .11, 1.915), (.25, .22, .08), Mat('6d6350', ETOFFE, 100), 2.4, 20, 8)
    # bottes et souliers aux semelles de feutre
    for x, h, k in ((-.32, .33, 1), (-.2, .33, 1), (.12, 0, .8), (.23, 0, .8)):
        c = CAOUTCHOUC*1.6 if h else CUIR
        f.coussin((x, .19, .05), (.095, .28, .1), c, 3, 20, 10)
        f.bloc(x-.045, x+.045, .06, .32, 0, .012, FEUTRE, .005)
        if h:
            f.tour([(0, .04), (.05, .04), (.048, .1), (.058, .3), (.062, h), (.056, h), (.05, .28), (0, .2)], c, 18, (x, .11, 0))
        else:
            f.tour([(.03, .07), (.04, .085), (.036, .095), (.028, .09)], c, 16, (x, .13, 0))
    f.obstacle(-.52, .52, 0, .29, 0, 1.9)

    f = L.forme('entree', 'console', 'Console et vide-poche', [(8.1, 2.7, 0, 90)])
    l, p = .86, .3
    for x in (-l/2+.05, l/2-.05):
        for y in (.045, p-.045):
            pied(f, x, y, .7, ACAJOU, .024)
            f.cyl((x, y, 0), (x, y, .01), .022, FEUTRE, 12)
    f.bloc(-l/2+.02, l/2-.02, .015, p-.015, .7, .815, ACAJOU, .004)
    f.bloc(-.17, .17, p-.015, p-.003, .715, .8, ACAJOU*1.15, .003)
    bouton_rond(f, 0, p-.003, .757, LAITON, .011)
    f.bloc(-l/2, l/2, 0, p+.01, .815, .838, ACAJOU*1.05, .006)
    f.tour([(0, .006), (.05, .006), (.06, 0), (.075, .004), (.105, .02), (.108, .023), (.1, .0235), (.07, .012), (0, .0115)], LAITON*.75, 30, (0, .2, .838))
    f.boite((-.3, .15, .848), (.13, .19, .02), CUIR, .004)
    f.tour([(0, 0), (.03, 0), (.036, .02), (.02, .06), (.026, .12), (.02, .12), (.014, .06), (0, .01)], FAIENCE, 18, (.32, .12, .838))
    for k in range(4):          # bouquet sec
        a = k*1.7
        f.tube([(.32, .12, .93), (.32+.02*cos(a), .12+.015*sin(a), 1.05), (.32+.06*cos(a), .12+.045*sin(a), 1.16+.02*k)], .0018, BRUT*.8, 5)
        f.boule((.32+.06*cos(a), .12+.045*sin(a), 1.17+.02*k), (.018, .018, .024), Mat('7a6a4a', FEUILLE, 100), 10, 7)
    f.obstacle(-l/2, l/2, 0, p, 0, .85)
    cadre(f, 0, 1.6, .5, .4, sujet=2)

    f = L.forme('entree', 'banc-miroir', 'Coffre à chaussures et miroir', [(5.72, 1.69, 0, -90)])
    f.bloc(-.29, .29, 0, .3, .02, .42, CHENE*.8, .006)
    for i in (-1, 1):
        panneau(f, *sorted((i*.01, i*.275)), .05, .38, .3, CHENE*.85, .05)
    f.bloc(-.31, .31, 0, .33, .42, .445, CHENE*.8, .008)
    f.coussin((0, .17, .475), (.55, .28, .07), LAINE_BLEUE*1.1, 6, 30, 8)
    f.moulure([(0, 0), (0, .02), (-.02, .03), (-.045, .016), (-.05, 0)], [(-.24, 0, 1.15), (-.24, 0, 1.85), (.24, 0, 1.85), (.24, 0, 1.15)], NOYER, normale=(0, 1, 0), ferme=True)
    f.bloc(-.23, .23, 0, .005, 1.16, 1.84, Mat('9aa3a3', METAL, 25), 0)
    etoffe(f, -.21, .23, 1.13, 1.89, LIN*.75, 4, .012, y=.036)       # le miroir est voilé d'un drap
    f.obstacle(-.31, .31, 0, .33, 0, .5)

    f = L.forme('entree', 'porte-parapluies', 'Porte-parapluies', [(5.92, 3.72, 0, 0)])
    f.tour([(0, 0), (.1, 0), (.105, .02), (.09, .25), (.105, .48), (.11, .49), (.1, .49), (.084, .25), (.09, .02), (0, .02)], CUIVRE*.7, 26)
    for i, (a, t) in enumerate(((.5, 'c'), (2.4, 'p'), (4.2, 'c'))):
        x, y = .04*cos(a), .04*sin(a)
        f.cyl((x*.6, y*.6, .03), (x*1.6, y*1.6, .84), .009 if t == 'c' else .006, NOYER if t == 'c' else ACIER, 10)
        if t == 'c':
            f.tube([(x*1.6, y*1.6, .82), (x*1.7, y*1.7, .88), (x*1.7+.03, y*1.7, .92), (x*1.7+.07, y*1.7, .9), (x*1.7+.08, y*1.7, .85)], .011, NOYER, 9)
        else:
            f.tour([(.006, 0), (.022, .12), (.03, .5), (.02, .52), (.008, .53)], BAKELITE, 14, (x*.8, y*.8, .12), (x*1.2, y*1.2, .8))
            f.boule((x*1.62, y*1.62, .85), (.015, .015, .024), NOYER, 12, 8)
    f.obstacle(-.1, .1, -.1, .1, 0, .9)

    f = L.forme('entree', 'suspension', "Suspension de l'entrée", [(6.9, 2., 0, 0)])
    f.cyl((0, 0, 2.2), (0, 0, H-.03), .003, BAKELITE, 7)
    f.tour([(.004, .2), (.02, .19), (.03, .16), (.09, .12), (.17, .06), (.18, .0), (.172, .0), (.16, .055), (.08, .11), (.02, .14)][::-1], Mat('c3b48c', METAL, 50), 34, (0, 0, 2.0))
    ampoule_(f, 0, 0, 2.11, True)


def couloir(L):
    f = L.forme('couloir', 'sabots', "Bottes de jardin près de l'atelier")
    for x, a in ((13.03, 6), (13.17, -9)):
        with f.repere((x, 4.3, 0), z=a):
            f.coussin((0, .035, .035), (.1, .28, .07), CAOUTCHOUC*1.6, 4, 18, 6)
            f.tube([(0, -.05, .04), (0, -.052, .14), (.004, -.055, .25), (.012, -.05, .33)], [.047, .044, .052, .056], CAOUTCHOUC*1.6, 14)
            f.anneau((.012, -.05, .33), .055, .006, LAINE, 14, 5)
    f = L.forme('couloir', 'socle-comtoise', "Dalle de feutre sous l'horloge")
    f.bloc(5.72, 6.03, 4.52, 5.08, .001, .006, FEUTRE, .002)
    f.obstacle(5.72, 6.03, 4.52, 5.08, 0, 2.3)
    f = L.forme('couloir', 'telephone', 'Guéridon du téléphone', [(14.72, 4.78, 0, 0)])
    # base de bakélite, cadran, fourche ; le combiné est à part, posé le long de l'axe nord-sud
    r = .23
    for k in range(4):
        a = pi/4+k*pi/2
        f.tube([(.15*cos(a), .15*sin(a), .0), (.13*cos(a), .13*sin(a), .3), (.17*cos(a), .17*sin(a), .68)], [.011, .013, .017], ACAJOU, 10)
        f.boule((.15*cos(a), .15*sin(a), .012), (.02, .02, .013), FEUTRE, 12, 8)
    f.tour([(0, .28), (.15, .28), (.155, .285), (.155, .295), (0, .295)], ACAJOU, 30)
    f.tour([(0, .68), (r-.02, .68), (r, .69), (r+.005, .7), (r, .712), (r-.02, .715), (0, .715)], ACAJOU, 40)
    n = 44
    c = [((.15+.012*(i % 2))*cos(i*tau/n), (.15+.012*(i % 2))*sin(i*tau/n)) for i in range(n)]
    f.prisme(c, .715, .717, LIN, 15)
    z = .717
    b = BAKELITE
    sec = [(-.095, 0), (-.095, .02), (-.05, .06), (-.02, .085), (.05, .09), (.065, .082), (.085, .02), (.085, 0)]   # x (ouest devant), z
    with f.repere((0, 0, z), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
        f.prisme(sec, -.085, .085, b, 28, b=.01)
    pente = unite((-.04, 0, .045))
    with f.repere(A([-.058, 0, z+.05])+pente*.001, M=np.column_stack((A([.045, 0, .04])/np.hypot(.045, .04), [0, 1, 0], pente)).astype(float)):
        f.tour([(0, 0), (.046, 0), (.046, .006), (.04, .009), (0, .009)], b*1.5, 34)
        f.tour([(0, .009), (.018, .009), (.018, .011), (0, .0115)], BLANC, 20)
        for i in range(10):
            a = -.6+i*tau/12.5
            f.tour([(0, .0092), (.0068, .0092), (.0068, .0096), (0, .0096)], BLANC, 12, (.031*cos(a), .031*sin(a), 0))
            f.anneau((.031*cos(a), .031*sin(a), .0095), .0068, .0011, CHROME, 14, 5)
        f.tube([(.046*cos(-1.2), .046*sin(-1.2), .012), (.036*cos(-1.1), .036*sin(-1.1), .013)], .0016, CHROME, 6)
    for s in (-1, 1):
        f.boite((.02, s*.052, z+.099), (.05, .016, .026), b, .005)
        for t in (-1, 1):
            f.boite((.02+t*.026, s*.052, z+.115), (.009, .016, .022), b, .003)
    # cordon torsadé qui pend du meuble, et le fil au mur
    t = np.linspace(0, 1, 170)
    axe = np.column_stack((.06+.05*np.sin(t*pi), .1+.1*t+.02*np.sin(t*7), z+.02-.0*t))
    axe[:, 2] = np.interp(t, [0, .25, .55, 1], [z+.02, z+.012, z+.01, z+.1])
    axe[:, 1] = np.interp(t, [0, .3, .7, 1], [.086, .15, .15, .098])
    axe[:, 0] = np.interp(t, [0, .3, .7, 1], [.04, .02, -.02, .015])
    h = t*tau*26
    f.tube(axe+np.column_stack((np.cos(h)*.0045, 0*h, np.sin(h)*.0045)), .0016, b*1.6, 5)
    f.tube([(.08, 0, z+.01), (.16, .01, z+.004), (.235, .02, z-.03), (.262, .02, .4), (.27, .02, .2)], .003, b, 6)
    f.boite((.268, .02, .2), (.022, .06, .06), BLANC*.85, .005)
    # bloc de papier et crayon attaché
    with f.repere((-.09, -.13, z), z=-20):
        f.boite((0, 0, .006), (.09, .06, .012), BLANC, .001)
        f.cyl((-.04, .045, .004), (.05, .05, .004), .0032, FORMICA_ROUGE, 6)
    f.obstacle(-.21, .21, -.21, .21, 0, .8)

    f = L.forme('couloir', 'murs-couloir', 'Ce qui pend aux murs du couloir', [(0, 5.45, 0, 180)])
    feuille(f, -14.35, .001, 1.5, mur=True, graine=104, lignes=8)
    feuille(f, -10.1, .001, 1.5, mur=True, graine=105, lignes=6, croquis=True)
    f = L.forme('couloir', 'cadres', 'Photographies du couloir', [(0, 4.12, 0, 0)])
    for i, (x, z, l, h, s) in enumerate(((8.35, 1.6, .24, .3, 1), (10.45, 1.62, .34, .26, 0), (10.95, 1.55, .2, .26, 1), (11.35, 1.66, .24, .2, 2), (13.4, 1.6, .3, .38, 1), (13.9, 1.58, .3, .24, 0))):
        cadre(f, x, z, l, h, (NOYER, ACAJOU, LAITON*.75)[i % 3], s, graine=i)
    f.bloc(14.25, 14.55, 0, .0012, 1.4, 1.8, Mat('d2c398', PAPIER, 40), 0)
    f = L.forme('couloir', 'radiateur', 'Radiateur de fonte', [(10.75, 4.12, 0, 0)])
    for i in range(11):
        x = -.33+i*.066
        for y in (.045, .1):
            f.tube([(x, y, .14), (x, y, .72)], .016, EMAIL*.92, 10)
        for z in (.14, .72):
            f.boule((x, .072, z), (.03, .05, .035), EMAIL*.92, 12, 8)
    f.cyl((-.36, .072, .72), (.36, .072, .72), .02, EMAIL*.92, 12)
    f.cyl((-.36, .072, .14), (.36, .072, .14), .02, EMAIL*.92, 12)
    for x in (-.33, .33):
        f.boite((x, .072, .06), (.03, .09, .12), EMAIL*.9, .006)
        f.boite((x, .072, .005), (.05, .11, .01), FEUTRE, .003)
    f.tube([(.36, .072, .14), (.42, .072, .14), (.43, .072, .1), (.43, .072, -.01)], .011, CUIVRE*.8, 9)
    f.tour([(0, 0), (.018, 0), (.02, .02), (.014, .028), (0, .028)], BAKELITE, 14, (.4, .072, .155))
    f.obstacle(-.36, .36, 0, .13, 0, .8)
    for i, x in enumerate((8.05, 13.5)):
        f = L.forme('couloir', f'applique-{i+1}', 'Applique du couloir', [(x, 5.45, 0, 180)])
        f.tour([(0, 0), (.05, 0), (.05, .01), (.03, .018), (.012, .022), (0, .022)], LAITON*.85, 22, (0, 0, 1.78), (0, 1, 0))
        f.tube([(0, .02, 1.78), (0, .07, 1.75), (0, .11, 1.77), (0, .115, 1.83)], .007, LAITON*.85, 8)
        f.cyl((0, .115, 1.83), (0, .115, 1.88), .012, BLANC, 12)
        abat_jour(f, 0, .115, 1.86, .05, .085, .12, RIDEAU*1.5, 20)


# ---- bureau
def coussin_cloue(f, l, h, e, mat, motif, passepoil):
    """Un coussin de canapé vu de face, z devant : coins en oreille, côtés creusés, bouton au milieu, plis qui en partent."""
    u, v = np.meshgrid(np.sin(np.linspace(-1, 1, 13)*pi/2), np.sin(np.linspace(-1, 1, 11)*pi/2))
    X, Y = u*l/2*(1-.13*(1-v*v)), v*h/2*(1-.13*(1-u*u))
    r, a = np.hypot(X, Y), np.arctan2(Y, X)
    Z = e*np.sqrt((1-u**4)*(1-v**4))*(1-.62*np.exp(-(r/.055)**2))+.005*np.cos(8*a)*np.exp(-((r-.09)/.06)**2)
    t = {0: 1+0*X, 1: np.where((np.arange(13) % 4 < 2)[None], 1.25, .6)+0*X, 2: np.where((np.arange(11) % 4 == 1)[:, None], 1.5, .9)+0*X}[motif]
    f.nappe(np.stack((X, Y, Z), -1), mat, pli=60, teinte=t.ravel())
    b = np.concatenate([np.stack((X, Y), -1)[k] for k in ((0, slice(None, None, 2)), (slice(2, None, 2), -1), (-1, slice(-3, None, -2)), (slice(-3, 0, -2), 0))])
    f.tube([(x, y, .004) for x, y in b], .008, passepoil, 3, True)
    f.boule((0, 0, e*.38), (.016, .016, .009), passepoil, 8, 4)


def bureau(L):
    f = L.forme('bureau', 'table', 'Bureau de chêne', [(9.75, .06, 0, 0)])
    l, p, m = 1.5, .7, CHENE*.75
    for s in (-1, 1):
        a, b = sorted((s*.33, s*.72))
        f.bloc(a, b, .04, p-.05, .06, .7, m*.92, .004)
        f.bloc(a+.02, b-.02, .06, p-.07, 0, .06, m*.7, .002)
        for j, (z0, z1) in enumerate(((.09, .3), (.32, .5), (.52, .68))):
            panneau(f, a+.015, b-.015, z0, z1, p-.05, m, .03, .016)
            f.tour([(0, 0), (.016, 0), (.012, .004), (0, .005)], LAITON*.8, 14, ((a+b)/2, p-.034, (z0+z1)/2), (0, 1, 0))
            f.tube([((a+b)/2-.03, p-.03, (z0+z1)/2+.005), ((a+b)/2-.026, p-.012, (z0+z1)/2-.012), ((a+b)/2+.026, p-.012, (z0+z1)/2-.012), ((a+b)/2+.03, p-.03, (z0+z1)/2+.005)], .003, LAITON*.8, 6)
    f.bloc(-.33, .33, .04, .06, .3, .7, m*.9, .003)
    f.bloc(-l/2, l/2, 0, p, .715, .748, m, .008)
    f.bloc(-l/2+.09, l/2-.09, .07, p-.07, .748, .7495, CUIR*1.1, 0)
    z = .75
    # magnétophone à bandes, casque, carnets : il passait ses nuits à écouter
    with f.repere((-.38, .28, z), z=8):
        f.bloc(-.2, .2, -.16, .16, 0, .13, Mat('6d6a60', METAL, 65), .012)
        f.bloc(-.185, .185, -.145, .145, .13, .134, ACIER*1.2, .002)
        for s in (-1, 1):
            f.tour([(.018, 0), (.082, 0), (.082, .002), (.018, .002)], Mat('b3b0a4', METAL, 50), 34, (s*.095, .045, .142))
            f.tour([(.016, 0), (.06 if s < 0 else .034, 0), (.06 if s < 0 else .034, .008), (.016, .008)], Mat('3a2b20', PAPIER, 60), 34, (s*.095, .045, .1445))
            f.cyl((s*.095, .045, .134), (s*.095, .045, .16), .011, BAKELITE, 12)
        f.boite((0, -.075, .146), (.12, .04, .024), BAKELITE, .006)
        for i in range(5):
            f.boite((-.07+i*.035, -.125, .14), (.026, .018, .014), BLANC if i != 2 else FORMICA_ROUGE, .003)
        f.boite((.135, -.08, .137), (.06, .04, .006), BLANC, .001)
    with f.repere((.0, .2, z), z=30):
        t = np.linspace(-.1, pi+.1, 20)
        f.tube(np.column_stack((.08*np.cos(t), .1*np.sin(t), .02+0*t)), .005, ACIER, 8)
        for s in (-1, 1):
            f.tour([(0, 0), (.036, 0), (.042, .012), (.036, .026), (.0, .026)], BAKELITE*1.3, 20, (s*.095, -.0, .038), (-s, 0, .15))
            f.tour([(.018, .024), (.034, .024), (.036, .034), (.026, .038), (.018, .034)], CUIR, 20, (s*.095, -.0, .038), (-s, 0, .15))
        u = np.linspace(0, 1, 30)
        f.tube(np.column_stack((-.1-.16*u, .02+.06*np.sin(u*9), .005+0*u)), .0022, BAKELITE, 6)
    with f.repere((.2, .47, z), z=6):
        f.boite((-.075, 0, .006), (.15, .21, .012), BLANC, .001)
        f.boite((.077, 0, .005), (.15, .21, .01), BLANC*.97, .001)
        feuille(f, -.075, 0, .0125, .14, .2, 0, 12, graine=31, courbe=.003)
        feuille(f, .077, 0, .0105, .14, .2, 0, 7, graine=32, courbe=.003, croquis=True)
        f.cyl((.1, -.05, .022), (.19, .03, .02), .005, BAKELITE, 9)
    for i in range(9):          # boîtes de bandes étiquetées
        with f.repere((.6, .24, z+.009+i*.0185), z=Random(i).uniform(-7, 7)):
            f.boite((0, 0, 0), (.185, .185, .018), (CARTON, BLANC*.85, CARTON*.8)[i % 3], .0015)
            f.boite((0, .093, 0), (.09, .0012, .011), BLANC, 0)
    # lampe à abat-jour d'émail
    f.tour([(0, 0), (.08, 0), (.085, .01), (.05, .022), (.012, .035), (.01, .3), (0, .3)], LAITON*.8, 24, (.42, .17, z))
    f.tube([(.42, .17, z+.29), (.42, .19, z+.35), (.42, .26, z+.38)], .007, LAITON*.8, 8)
    f.tour([(.02, .06), (.03, .058), (.06, .04), (.1, 0), (.096, 0), (.056, .036), (.02, .05)][::-1], EMAIL_VERT*.7, 26, (.42, .3, z+.32))
    ampoule_(f, .42, .3, z+.365, True)
    f.obstacle(-l/2, l/2, 0, p, 0, .77)

    f = L.forme('bureau', 'siege', 'Fauteuil de bureau tournant', [(10.12, 1.2, 0, -72)])
    for k in range(4):
        a = k*pi/2+.3
        f.tube([(.03*cos(a), .03*sin(a), .13), (.16*cos(a), .16*sin(a), .09), (.25*cos(a), .25*sin(a), .035)], [.022, .018, .014], CHENE*.75, 9)
        f.boule((.25*cos(a), .25*sin(a), .022), (.026, .026, .022), FEUTRE, 12, 8)
    f.cyl((0, 0, .12), (0, 0, .42), .022, FONTE, 14)
    f.bloc(-.21, .21, -.2, .2, .42, .455, CHENE*.75, .012)
    f.coussin((0, 0, .49), (.41, .4, .08), CUIR*1.2, 5, 26, 10, creux=.02)
    t = np.linspace(.12*pi, .88*pi, 15)
    dossier = np.column_stack((-.25*np.sin(t), .24*np.cos(t), .74+0*t))
    f.moulure([(-.016, -.045), (.016, -.045), (.02, .045), (-.012, .045)], dossier, CHENE*.75)
    for i in range(1, 14, 2):
        x, y, z1 = dossier[i]
        f.cyl((x*.82, y*.82, .45), (x, y, z1-.03), .009, CHENE*.75, 9)
    f.obstacle(-.24, .24, -.24, .24, 0, .8)

    f = L.forme('bureau', 'coussins', 'Coussins cloués aux murs pour étouffer')
    r = Random(21)
    tons = [VELOURS, LAINE*.9, VELOURS_VERT, LAINE_ROUGE*.8, LIN*.8, LAINE_BLEUE, FEUTRE*1.2]

    def tenture(o, a, u0, u1, z0, z1, trous=()):
        with f.repere(o, z=a):
            z = z0
            rang = 0
            while z < z1-.15:
                h = min(r.uniform(.34, .46), z1-z)
                x = u0+r.uniform(-.12, 0)*(rang % 2)
                while x < u1-.12:
                    w = min(r.uniform(.38, .56), u1-x)
                    c = (x+w/2, z+h/2)
                    if x >= u0-.13 and not any(c[0]+w*.42 > q[0] and c[0]-w*.42 < q[1] and c[1]+h*.42 > q[2] and c[1]-h*.42 < q[3] for q in trous):
                        with f.repere((c[0], .012, c[1]), M=A([[-1, 0, 0], [0, 0, 1], [0, 1, 0.]])):
                            with f.repere(z=r.uniform(-8, 8)):
                                coussin_cloue(f, w*1.1, h*1.12, r.uniform(.08, .11), r.choice(tons), r.randrange(3), r.choice((LIN, LAITON, FEUTRE)))
                        for sx in (-1, 1):
                            f.boule((c[0]+sx*w*.47, .03, c[1]+h*.47), (.009, .03, .009), LAITON, 6, 3)
                    x += w
                z += h
                rang += 1
    tenture((8.22, 3.95, 0), -90, .05, 3.5, .14, 2.3, [(1.62, 2.28, 1., 2.3)])
    tenture((11.4, 0., 0), 90, 2.75, 3.95, .14, 2.3)
    tenture((11.4, 4., 0), 180, .05, 1.55, .14, 2.3)
    tenture((8.22, 0, 0), 0, .1, .82, .9, 2.3)
    f.obstacle(8.22, 8.36, .3, 3.95, 0, 2.3)
    f.obstacle(9.84, 11.4, 3.86, 4., 0, 2.3)
    f.obstacle(11.26, 11.4, 2.75, 4., 0, 2.3)
    # matelas debout, ficelé, contre le mur est
    f = L.forme('bureau', 'matelas', 'Matelas dressé', [(11.38, 3.42, 0, 90)])
    with f.repere((0, .25, .97), x=4):
        f.coussin((0, 0, 0), (.95, .17, 1.9), LIN*.9, 8, 36, 22, graine=6)
        for x in np.linspace(-.42, .42, 7):
            f.bloc(x-.01, x+.01, .083, .087, -.9, .9, LAINE_BLEUE, .001)
        for i in range(12):
            f.boule((-.3+.2*(i % 4), .083, -.6+.6*(i//4)), (.012, .006, .012), LAINE*.7, 10, 6)
    f.obstacle(-.48, .48, 0, .38, 0, 1.95)

    f = L.forme('bureau', 'classeurs', 'Étagères de classeurs', [(11.4, 1.72, 0, 90)])
    l, p, h, m = 1.7, .28, 2.0, PIN*.8
    for x in (-l/2, 0, l/2):
        f.bloc(x-.012, x+.012, 0, p, 0, h, m, .003)
    r = Random(8)
    for j, z in enumerate((.06, .42, .78, 1.14, 1.5, 1.86)):
        f.bloc(-l/2, l/2, 0, p, z, z+.022, m, .003)
        if j == 5:
            continue
        x = -l/2+.02
        while x < l/2-.07:
            if abs(x) < .06:
                x = .02
            k = r.random()
            if k < .5:
                w = .055
                f.bloc(x, x+w-.002, .03, .26, z+.022, z+.33, Mat(r.choice(['3b4a3f', '2f3338', '55473a', '6a3a33']), PAPIER, 85, .08), .003)
                f.bloc(x+.01, x+w-.012, .26, .2612, z+.13, z+.25, BLANC, 0)
                f.anneau((x+w/2, .261, z+.075), .009, .0015, ACIER, 12, 5, axe=(0, 1, 0))
                x += w
            elif k < .8:
                n = r.randrange(3, 9)
                for i in range(n):
                    f.boite((x+.1, .14, z+.032+i*.0185), (.185, .185, .0175), r.choice((CARTON, BLANC*.85, CARTON*.8)), .0015)
                x += .2
            else:
                x += r.uniform(.03, .1)
    f.obstacle(-l/2, l/2, 0, p, 0, h)
    # note sous l'horloge, papiers épinglés
    f = L.forme('bureau', 'papiers', 'Papiers épinglés', [(8.22, 0, 0, -90)])
    feuille(f, -2., .002, 1.16, mur=True, graine=103, lignes=9)
    f = L.forme('bureau', 'releves', 'Relevés au-dessus du bureau', [(0, 0, 0, 0)])
    r = Random(4)
    for i, (x, z) in enumerate(((10.62, 1.95), (10.8, 1.72), (10.95, 2.02), (10.6, 1.62), (11.02, 1.5), (10.78, 1.36), (11.17, 1.78), (10.62, 2.2))):
        feuille(f, x, .002+.0007*i, z, .13, .18, mur=True, graine=40+i, lignes=r.randrange(4, 9), croquis=i % 3 == 0, mat=(BLANC, PAPIER_JAUNE)[i % 2])


# ---- chambre
def chambre(L):
    f = L.forme('chambre', 'lit', 'Lit de noyer et édredon', [(12.1, 9.4, 0, 180)])
    l, p, m = 1.45, 2.05, NOYER
    # chevet et pied chantournés
    def tete(y, h, ep):
        c = [(-l/2, .1), (l/2, .1)]+[(x, h+.14*cos(x/l*pi)**2-(.05 if abs(x) > l*.44 else 0)) for x in np.linspace(l/2, -l/2, 24)]
        with f.repere((0, y, 0), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
            f.prisme(c, -ep/2, ep/2, m, 25, b=.006)
            b = [(x*.86, .32+(z-.32)*.86+.01) for x, z in c[2:]]+[(-l*.43, .36), (l*.43, .36)]
            f.prisme(b, -ep/2-.006, ep/2+.006, m*1.12, 25, b=.004)
    tete(.03, .95, .045)
    tete(p-.03, .56, .045)
    for y, h in ((.03, .97), (p-.03, .6)):
        for s in (-1, 1):
            f.bloc(s*l/2-.035, s*l/2+.035, y-.035, y+.035, .06, h, m, .008)
            f.boule((s*l/2, y, h+.03), .036, m, 16, 10)
            chaussette(f, s*l/2, y, .11, LAINE_ROUGE if s > 0 else LAINE, .04, s+y)
    for s in (-1, 1):
        f.bloc(s*l/2-.014, s*l/2+.014, .05, p-.05, .2, .36, m, .006)
    f.coussin((0, p/2, .43), (l*.95, p-.12, .24), DRAP*.95, 9, 40, 8)
    # drap ouvert côté droit, édredon gonflé
    X, Y = np.meshgrid(np.linspace(-.77, .77, 44), np.linspace(.62, p-.1, 40))
    q = np.column_stack((X.ravel(), Y.ravel()))
    d = np.maximum(0, np.abs(X)-.66)
    Zz = .56+.018*bruit(q, .22, 5).reshape(X.shape)-d*2.4*(1+.2*np.sin(Y*14))
    f.nappe(np.stack((X, Y, Zz), -1), LAINE*.95, ep=.012, pli=80, teinte=np.where(np.minimum((X/.11) % 1, (Y/.11) % 1) < .12, .75, 1.).ravel())
    X, Y = np.meshgrid(np.linspace(-.7, .7, 40), np.linspace(.86, p-.14, 34))
    e = np.minimum.reduce([(X+.7), (.7-X), Y-.86, p-.14-Y])
    q = np.column_stack((X.ravel(), Y.ravel()))
    pi_ = .5+.5*np.cos((X/.233) % 1*tau)*0+np.abs(np.sin(X*pi/.28))*np.abs(np.sin((Y-.86)*pi/.262))
    Zz = .575+.13*np.sqrt(np.clip(e/.2, 0, 1))+.045*pi_*np.clip(e/.1, 0, 1)+.012*bruit(q, .14, 6).reshape(X.shape)
    f.nappe(np.stack((X, Y, Zz), -1), Mat('6d3a33', ETOFFE, 80), ep=.05, pli=80)
    # repli du drap et oreiller creusé d'une seule tête
    X, Y = np.meshgrid(np.linspace(-.74, .74, 40), np.linspace(.6, .86, 10))
    q = np.column_stack((X.ravel(), Y.ravel()))
    Zz = .582+.02*np.sin((Y-.6)/.26*pi)+.01*bruit(q, .1, 8).reshape(X.shape)-np.maximum(0, np.abs(X)-.66)*2.2
    f.nappe(np.stack((X, Y, Zz), -1), DRAP, ep=.008, pli=80)
    f.coussin((-.34, .34, .62), (.62, .42, .17), DRAP, 3.4, 30, 14, creux=.05, graine=2)
    f.coussin((.36, .33, .61), (.6, .4, .15), DRAP*.97, 3.4, 30, 14, creux=.0, graine=3)
    f.obstacle(-l/2, l/2, 0, p, 0, .9)

    for i, (x, nom) in enumerate(((13.12, 'droite'), (11.08, 'gauche'))):
        f = L.forme('chambre', 'chevet-'+nom, 'Table de nuit', [(x, 9.4, 0, 180)])
        l, p = .4, .34
        for sx in (-1, 1):
            for y in (.03, p-.03):
                pied(f, sx*(l/2-.03), y, .22, NOYER, .02)
                f.cyl((sx*(l/2-.03), y, 0), (sx*(l/2-.03), y, .01), .018, FEUTRE, 10)
        f.bloc(-l/2, l/2, 0, p-.015, .22, .585, NOYER*.95, .004)
        panneau(f, -l/2+.01, l/2-.01, .235, .45, p-.015, NOYER, .04, bouton=(.13, .35))
        f.bloc(-l/2+.01, l/2-.01, p-.015, p, .465, .575, NOYER, .004)
        bouton_rond(f, 0, p, .52, LAITON, .01)
        f.bloc(-l/2-.012, l/2+.012, 0, p+.012, .585, .608, NOYER, .005)
        z = .608
        if nom == 'gauche':
            f.tour([(0, 0), (.05, 0), (.053, .008), (.02, .02), (.035, .07), (.02, .14), (.01, .16), (.01, .22), (0, .22)], FAIENCE, 20, (.1, .13, z))
            abat_jour(f, .1, .13, z+.19, .05, .1, .13, RIDEAU*1.4, 22)
            feuille(f, -.05, .2, z, .11, .15, 200, 5, graine=61)
            f.boite((-.13, .1, z+.015), (.1, .15, .03), CUIR, .003)
            f.tour([(0, 0), (.022, 0), (.022, .03), (.018, .036), (.018, .045), (0, .046)], BLANC, 14, (.15, .28, z))
        else:
            verre(f, .12, .1, z)
            for s in (-1, 1):       # deux boules de cire et de coton pour ne plus entendre
                f.boule((-.08+s*.018, .1, z+.009), (.011, .009, .009), LAINE*1.15, 10, 7)
        f.obstacle(-l/2, l/2, 0, p, 0, .62)

    f = L.forme('chambre', 'armoire', 'Armoire à deux portes', [(10.02, 7.65, 0, -90)])
    l, p, h, m = 1.45, .56, 2.1, CHENE*.7
    f.bloc(-l/2, l/2, 0, p, .08, .2, m*.95, .01)
    for sx in (-1, 1):
        for y in (.06, p-.05):
            f.boule((sx*(l/2-.07), y, .05), (.05, .05, .05), m*.8, 14, 10)
            f.cyl((sx*(l/2-.07), y, 0), (sx*(l/2-.07), y, .01), .05, FEUTRE, 14)
    f.bloc(-l/2+.02, l/2-.02, 0, p-.03, .2, 1.96, m*.9, .004)
    for s in (-1, 1):
        a, b = sorted((s*.02, s*(l/2-.08)))
        for z0, z1 in ((.24, .98), (1.0, 1.92)):
            panneau(f, a, b, z0, z1, p-.03, m, .085, .026)
        with f.repere((s*.0+s*.035, p-.004, 1.05)):
            f.boite((0, .003, 0), (.03, .006, .15), LAITON*.75, .002)
            f.cyl((0, .005, -.02), (0, .03, -.02), .004, LAITON*.75, 8)
        for z in (.42, 1.74):
            f.cyl((s*(l/2-.07), p-.012, z-.06), (s*(l/2-.07), p-.012, z+.06), .009, LAITON*.75, 10)
            laine(f, s*(l/2-.07), p-.006, z-.05, .1, .016, LAINE, int(z*10+s))
    f.moulure([(0, 0), (.02, .0), (.03, .03), (.06, .05), (.075, .09), (.09, .1), (.09, .13), (0, .13)][::1], [(-l/2+.02, 0, 1.96), (-l/2+.02, p-.03, 1.96), (l/2-.02, p-.03, 1.96), (l/2-.02, 0, 1.96)], m)
    f.bloc(-l/2-.05, l/2+.05, 0, p+.03, 2.08, 2.095, m*.8, .003)
    f.boite((-.3, .28, 2.17), (.5, .34, .15), CARTON, .006)
    f.coussin((.38, .28, 2.16), (.5, .38, .14), LAINE*.8, 4, 22, 8)
    f.obstacle(-l/2, l/2, 0, p, 0, h)

    f = L.forme('chambre', 'commode', 'Commode et miroir', [(13.25, 5.57, 0, 0)])
    l, p, m = 1.1, .46, ACAJOU*1.15
    for sx in (-1, 1):
        for y in (.05, p-.06):
            f.poutre((sx*(l/2-.05), y, .0), (sx*(l/2-.04), y, .12), .05, .05, m*.9, .008)
            f.boite((sx*(l/2-.05), y, .005), (.065, .065, .01), FEUTRE, .003)
    X = np.linspace(-l/2, l/2, 24)
    f.prisme([(x, p-.02+.025*cos(x/l*pi)) for x in X]+[(l/2, 0), (-l/2, 0)], .12, .885, m*.9, 25)
    for j in range(3):
        z0, z1 = .15+j*.235, .15+(j+1)*.235-.015
        c = [(x*.95, p-.02+.025*cos(x/l*pi)+.012) for x in X]
        f.prisme(c+[(x, y-.02) for x, y in c[::-1]], z0, z1, m, 25, b=.004)
        for s in (-.3, .3):
            f.boite((s, p+.014, (z0+z1)/2), (.09, .006, .045), LAITON*.8, .003)
            f.tube([(s-.035, p+.015, (z0+z1)/2+.006), (s-.03, p+.035, (z0+z1)/2-.014), (s+.03, p+.035, (z0+z1)/2-.014), (s+.035, p+.015, (z0+z1)/2+.006)], .0035, LAITON*.8, 6)
        f.tour([(0, 0), (.009, 0), (.009, .003), (0, .003)], LAITON*.8, 12, (0, p+.018, (z0+z1)/2), (0, 1, 0))
    f.prisme([(x*1.03, p-.0+.028*cos(x/l*pi)) for x in X]+[(l/2+.02, 0), (-l/2-.02, 0)], .885, .93, Mat('a79f94', PIERRE, 60), 25, b=.006)
    z = .93
    # napperon, brosse, coffret ; le cadre-photo est à part. Le miroir est tourné vers le mur.
    f.prisme([(.2+(.17+.01*(i % 2))*cos(i*tau/40), .24+(.12+.008*(i % 2))*sin(i*tau/40)) for i in range(40)], z, z+.002, LIN, 15)
    f.boite((-.3, .22, z+.04), (.2, .14, .08), NOYER*1.3, .006)
    f.boule((-.02, .3, z+.018), (.075, .022, .014), NOYER, 16, 8)
    f.boite((-.02, .3, z+.006), (.1, .03, .014), LAINE*.6, .004)
    f.boite((.0, .012, 1.42), (.56, .014, .78), CARTON*.9, .004)
    f.moulure([(0, 0), (0, .025), (-.03, .025), (-.03, 0)], [(-.3, .0, 1.01), (-.3, .0, 1.83), (.3, .0, 1.83), (.3, .0, 1.01)], ACAJOU, normale=(0, 1, 0), ferme=True)
    for z1 in (1.2, 1.64):
        f.poutre((-.27, .024, z1), (.27, .024, z1), .008, .03, BRUT)
    f.obstacle(-l/2, l/2, 0, p, 0, .95)

    f = L.forme('chambre', 'penderie', 'Penderie fermée par un rideau')
    f.bloc(13.8, 13.9, 8.4, 9.4, 0, H-.0, Mat('c6bda4', PAPIER, 55), .003)
    f.bloc(13.78, 13.92, 8.34, 8.41, 0, H, PEINT, .004)
    f.bloc(13.9, 15., 8.37, 8.41, 2.08, H, PEINT, .003)
    f.cyl((13.9, 8.42, 2.05), (15., 8.42, 2.05), .012, LAITON, 12)
    etoffe(f, 14.46, 14.98, .05, 2.03, VELOURS_VERT*1.1, 6, .035, y=8.42, graine=8)
    for i in range(7):
        f.anneau((14.5+i*.075, 8.42, 2.05), .018, .0025, LAITON, 12, 5, axe=(1, .2, 0))
    f.cyl((13.9, 9.22, 1.86), (15., 9.22, 1.86), .013, NOYER, 12)
    for i, (x, l1, h1, c) in enumerate(((14.02, .1, .8, '2f3036'), (14.16, .1, .75, '6d6350'), (14.55, .1, .82, 'a39a86'), (14.7, .1, .7, '4b3a32'), (14.85, .1, .78, '3d4650'))):
        with f.repere((x, 9.42, 0)):
            f.tube([(0, -.2, 1.86+.02), (0, -.19, 1.895), (0, -.17, 1.88), (0, -.2, 1.83)], .002, ACIER, 5)
        with f.repere((x-.1, 9.22, 0), z=90):
            manteau(f, 0, 1.82, .36, h1, Mat(c, ETOFFE, 95), i*3+1, e=.09)
    f.bloc(13.9, 15., 9.02, 9.4, 2.0, 2.02, PIN, .003)
    f.boite((14.3, 9.22, 2.12), (.5, .32, .2), CARTON, .005)
    f.obstacle(13.78, 13.92, 8.34, 9.4, 0, H)
    f.obstacle(13.9, 15., 9.12, 9.4, 0, 1.9)
    # pantoufles garnies de feutre au bord du lit
    f = L.forme('chambre', 'pantoufles', 'Pantoufles')
    for x, y, a in ((13.05, 8.05, 8), (13.2, 8.02, -4)):
        with f.repere((x, y, .012), z=a):
            f.coussin((0, 0, .012), (.095, .27, .025), FEUTRE, 4, 20, 6)
            f.coussin((0, -.07, .04), (.1, .15, .07), LAINE_BLEUE*.9, 2.6, 18, 10)
    for i, (x, y, z, n) in enumerate(((12.2, 7.2, 2.05, 'suspension'),)):
        f = L.forme('chambre', n, 'Suspension de la chambre', [(x, y, 0, 0)])
        f.cyl((0, 0, z+.2), (0, 0, H-.03), .003, BAKELITE, 7)
        abat_jour(f, 0, 0, z-.05, .1, .2, .22, LIN*.9, 30)


def laine(f, x, y, z, h, r, mat, graine=0, tours=None):
    """Brins de laine enroulés autour d'un gond, serrés, un bout qui pend."""
    q = Random(graine)
    n = tours or max(5, int(h/.0085))
    m = n*9
    t = np.linspace(0, n*tau, m)
    s = np.linspace(0, 1, m)
    w = z+h*(.5-.5*np.cos(s*pi*3))*.92+h*.04
    rr = r+.0028*np.sin(t*.37+graine)+.0022*np.sin(t*.11)+.004*np.sin(s*pi)
    p = np.column_stack((x+rr*np.cos(t), y+rr*np.sin(t), w))
    a = q.uniform(0, tau)
    queue = A([p[-1]+A([cos(a)*.006*i, sin(a)*.006*i, -.012*i]) for i in range(1, 6)])
    f.tube(np.vstack((p, queue)), .0033, mat, 5)


# ---- salle de bain
def bain(L):
    f = L.forme('bain', 'baignoire', 'Baignoire de fonte sur pieds', [(8.38, 9.4, 0, 180)])
    l, p, h = 1.66, .72, .58
    n = 44
    a = np.arange(n)*tau/n
    s = lambda x, k: np.sign(x)*np.abs(x)**k
    def anneau(rx, ry, z, k=.55):
        return np.column_stack((rx*s(np.cos(a), k), p/2+.02+ry*s(np.sin(a), k), np.full(n, z)))
    P = [anneau(.6, .2, .15), anneau(.7, .28, .17), anneau(.76, .32, .3), anneau(.79, .335, h-.03), anneau(.83, .37, h-.035), anneau(.845, .385, h-.01), anneau(.835, .375, h+.008),
         anneau(.79, .335, h), anneau(.765, .315, h-.03), anneau(.73, .29, .32), anneau(.66, .245, .21), anneau(.5, .15, .19), anneau(.02, .01, .185)]
    from forge import grille
    f.ajouter(np.concatenate(P), grille(n, len(P), True), EMAIL, 50)
    for sx in (-1, 1):
        for y in (.17, p-.12):
            f.tube([(sx*.55, y+.0, .2), (sx*.6, y+(.05 if y > .3 else -.03), .12), (sx*.6, y+(.06 if y > .3 else -.04), .035)], [.035, .026, .02], FONTE, 10)
            f.boule((sx*.6, y+(.065 if y > .3 else -.045), .022), (.04, .04, .022), FONTE, 12, 8)
    for s1 in (-1, 1):
        f.cyl((.6+s1*.07, .0, .78), (.6+s1*.07, .07, .78), .013, CHROME, 12)
        f.tour([(0, 0), (.02, 0), (.024, .016), (.014, .026), (0, .027)], CHROME, 14, (.6+s1*.07, .07, .78), (0, 1, 0))
    f.tube([(.6, .05, .78), (.6, .11, .79), (.6, .15, .75), (.6, .152, .72)], .012, CHROME, 10)
    f.cyl((.52, .05, .78), (.68, .05, .78), .013, CHROME, 12)
    # serviette au fond et sur le bord : l'eau tombait sans bruit
    X, Y = np.meshgrid(np.linspace(-.45, .55, 30), np.linspace(.25, .52, 14))
    q = np.column_stack((X.ravel(), Y.ravel()))
    f.nappe(np.stack((X, Y, .215+.012*bruit(q, .08, 3).reshape(X.shape)), -1), LIN*.9, ep=.008, pli=80)
    s2 = np.linspace(0, .62, 26)
    yy = np.interp(s2, [0, .25, .33, .62], [.7, .72, .79, .79])
    zz = np.interp(s2, [0, .25, .33, .62], [.36, .592, .592, .3])
    XX, S = np.meshgrid(np.linspace(-.45, -.05, 24), s2)
    P = np.stack((XX, yy[:, None]+.006*np.sin(XX*40), np.broadcast_to(zz[:, None], XX.shape)+.004), -1)
    f.nappe(P[:, ::-1], LAINE_BLEUE*1.4, ep=.007, pli=80, teinte=np.where(np.abs(S[:, ::-1]-.55) < .02, .6, 1).ravel())
    f.obstacle(-.84, .84, 0, p+.04, 0, .6)

    f = L.forme('bain', 'lavabo', 'Lavabo et armoire à glace', [(9.9, 7.3, 0, 90)])
    f.tour([(0, 0), (.11, 0), (.115, .02), (.08, .08), (.065, .3), (.075, .55), (.12, .68), (0, .68)], EMAIL, 26, (0, .2, 0))
    def an(rx, ry, z, k=.62):
        return np.column_stack((rx*s(np.cos(a), k), .245+ry*s(np.sin(a), k), np.full(n, z)))
    P = [an(.1, .1, .66), an(.24, .19, .72), an(.3, .235, .8), an(.305, .24, .83), an(.295, .232, .838), an(.23, .165, .83), an(.2, .14, .76), an(.1, .07, .715), an(.01, .01, .71)]
    f.ajouter(np.concatenate(P), grille(n, len(P), True), EMAIL, 50)
    for s1 in (-1, 1):
        f.tour([(0, 0), (.022, 0), (.02, .02), (.026, .035), (.024, .05), (0, .055)], CHROME, 14, (s1*.12, .055, .832))
    f.tube([(0, .05, .832), (0, .055, .88), (0, .1, .9), (0, .14, .88)], [.014, .013, .011, .011], CHROME, 10)
    f.bloc(-.24, .24, 0, .02, .84, .98, FAIENCE, .004)
    # tablette et verre à dents garni de coton
    f.bloc(-.27, .27, .005, .13, 1.08, 1.092, Mat('b8c4c0', METAL, 40), .003)
    bol(f, -.17, .07, 1.092, .034, .09, FAIENCE)
    f.boule((-.17, .07, 1.18), (.028, .028, .022), LAINE*1.2, 12, 8)
    f.cyl((-.05, .07, 1.092), (-.05, .07, 1.17), .017, Mat('6c8a9a', METAL, 50), 14)
    f.boite((.11, .06, 1.102), (.12, .035, .02), Mat('c9bfa0', PAPIER, 50), .006)
    # armoire à glace
    f.bloc(-.27, .27, 0, .115, 1.2, 1.72, EMAIL*.95, .008)
    f.bloc(-.255, .0, .115, .122, 1.215, 1.705, Mat('a4adad', METAL, 25), .002)
    f.bloc(.005, .255, .115, .122, 1.215, 1.705, Mat('a4adad', METAL, 25), .002)
    f.boule((-.02, .126, 1.45), (.007, .008, .007), CHROME, 8, 6)
    with f.repere((0, .1225, 0)):
        feuille(f, .12, .0, 1.45, .12, .17, mur=True, graine=107, lignes=7)
    f.cyl((-.16, .06, 1.98), (.16, .06, 1.98), .019, Mat('e2ded0', LAMPE, 30), 14)
    for s1 in (-1, 1):
        f.cyl((s1*.16, .06, 1.98), (s1*.185, .06, 1.98), .023, BLANC, 14)
    f.bloc(-.2, .2, 0, .045, 1.955, 2.005, BLANC, .006)
    f.obstacle(-.3, .3, 0, .47, 0, .85)

    f = L.forme('bain', 'wc', 'Cuvette et réservoir', [(7.42, 7.05, 0, -90)])
    def aw(rx, ry, cy, z):
        return np.column_stack((rx*np.cos(a), cy+ry*np.sin(a), np.full(n, z)))
    P = [aw(.11, .2, .34, 0), aw(.1, .19, .34, .06), aw(.09, .16, .33, .18), aw(.17, .22, .38, .34), aw(.185, .235, .39, .39), aw(.18, .23, .39, .4), aw(.01, .01, .39, .4)]
    f.ajouter(np.concatenate(P), grille(n, len(P), True), EMAIL, 45)
    P = [aw(.19, .24, .39, .4), aw(.195, .245, .39, .41), aw(.19, .24, .39, .425), aw(.1, .12, .39, .433), aw(.005, .005, .39, .434)]
    f.ajouter(np.concatenate(P), grille(n, len(P), True), BAKELITE*1.8, 45)
    f.bloc(-.23, .23, 0, .17, .42, .78, EMAIL, .02)
    f.bloc(-.24, .24, 0, .18, .78, .81, EMAIL, .012)
    f.tour([(0, 0), (.018, 0), (.018, .012), (0, .016)], CHROME, 14, (0, .09, .81))
    f.coussin((0, .09, .835), (.4, .16, .05), LAINE_ROUGE*.9, 5, 22, 8)
    f.obstacle(-.24, .24, 0, .62, 0, .82)

    f = L.forme('bain', 'chauffe-eau', 'Chauffe-eau et linge', [(7.42, 8.3, 0, -90)])
    f.tour([(0, 1.5), (.14, 1.5), (.19, 1.53), (.2, 1.56), (.2, 2.24), (.19, 2.28), (.14, 2.31), (0, 2.31)], EMAIL*.95, 30, (0, .22, 0))
    for x in (-.06, .06):
        f.tube([(x, .22, 1.5), (x, .2, 1.3), (x, .05, 1.2), (x, .03, .9)], .009, CUIVRE*.85, 8)
    f.obstacle(-.18, .18, 0, .4, 1.4, 2.3)
    f.tour([(0, 0), (.15, 0), (.17, .2), (.19, .5), (.195, .51), (.18, .51), (.16, .2), (.14, .02), (0, .02)], BRUT, 26, (0, .2, 0))
    f.coussin((0, .2, .5), (.33, .33, .14), LIN*.85, 2.6, 22, 10, graine=3)
    f.obstacle(-.19, .19, 0, .39, 0, .55)
    f = L.forme('bain', 'serviettes', 'Porte-serviettes', [(9.9, 8.3, 0, 90)])
    f.cyl((-.28, .08, 1.25), (.28, .08, 1.25), .009, CHROME, 12)
    for x in (-.28, .28):
        f.cyl((x, 0, 1.25), (x, .09, 1.25), .011, CHROME, 12)
    etoffe(f, -.22, .1, .72, 1.262, LAINE_BLEUE*1.5, 3, .012, y=.094, ep=.006)
    etoffe(f, -.22, .1, .85, 1.262, LAINE_BLEUE*1.5, 3, .01, y=.066, ep=.006)


# ---- atelier
def atelier(L):
    f = L.forme('atelier', 'etabli', 'Établi, étau et outils', [(13.1, .02, 0, 0)])
    l, p, m = 2.2, .62, CHENE*.85
    for x in (-l/2+.08, l/2-.08):
        for y in (.06, p-.06):
            f.bloc(x-.045, x+.045, y-.045, y+.045, 0, .8, m*.85, .006)
        f.bloc(x-.03, x+.03, .1, p-.1, .18, .27, m*.85, .005)
    f.bloc(-l/2+.05, l/2-.05, .02, p-.08, .2, .225, PIN*.7, .003)
    f.bloc(-l/2, l/2, 0, p-.13, .8, .88, m, .008)
    f.bloc(-l/2, l/2, p-.13, p, .8, .88, m*1.05, .008)
    r = Random(9)
    for i in range(26):       # coupes de scie et trous
        x, y = r.uniform(-1, 1), r.uniform(.12, .58)
        f.poutre((x, y, .8802), (x+r.uniform(-.08, .08), y+r.uniform(-.03, .03), .8802), .002, .0008, m*.4, 0)
    # tiroir et étau de fonte
    f.bloc(-.3, .22, p-.02, p+.005, .64, .78, m*.95, .005)
    f.boule((-.04, p+.02, .71), .018, m, 12, 8)
    with f.repere((-.82, p-.1, .88)):
        v = Mat('4d5a57', METAL, 90, .06)
        f.cyl((0, 0, 0), (0, 0, .03), .07, v, 20)
        f.bloc(-.045, .045, -.09, .03, .03, .1, v, .012)
        f.bloc(-.07, .07, .0, .035, .07, .155, v, .008)
        f.bloc(-.07, .07, .065, .1, .07, .155, v, .008)
        f.bloc(-.03, .03, .03, .13, .045, .085, v, .006)
        for y in (.033, .067):
            f.bloc(-.068, .068, y-.004, y+.004, .12, .154, ACIER, .001)
        f.cyl((0, .1, .065), (0, .19, .065), .011, ACIER, 12)
        f.cyl((-.09, .18, .05), (.09, .18, .08), .006, ACIER, 10)
        for s in (-1, 1):
            f.boule((s*.09, .18, .065+s*.015), .01, ACIER, 10, 8)
        # une charnière prise dans l'étau, à demi enveloppée de laine
        f.boite((0, .05, .165), (.05, .012, .09), LAITON*.8, .001)
        laine(f, 0, .05, .17, .045, .012, LAINE_ROUGE, 5)
    z = .88
    # le nécessaire du silence : pelotes, ciseaux, feutre découpé, colle
    for x, y, r0, c in ((.32, .2, .05, LAINE_ROUGE), (.44, .16, .046, LAINE), (.39, .28, .04, LAINE_BLEUE)):
        pelote(f, x, y, z+r0*.95, r0, c, int(x*100))
    with f.repere((.0, .34, z), z=12):
        f.boite((0, 0, .003), (.3, .22, .006), FEUTRE, .001)
        for i in range(5):
            f.cyl((-.1+i*.05, .16+.01*(i % 2), 0), (-.1+i*.05, .16+.01*(i % 2), .006), .017, FEUTRE*1.1, 16)
    ciseaux(f, .02, .37, z+.008, 40)
    f.tour([(0, 0), (.032, 0), (.034, .004), (.034, .07), (.012, .09), (.01, .12), (.004, .135), (0, .135)], BLANC*.9, 16, (-.36, .16, z))
    for i in range(3):
        x = .42+i*.09+.14
        f.cyl((x, .11, z), (x, .11, z+.11), .04, (ROUILLE*1.5, ACIER, EMAIL_VERT)[i], 18)
        for k in range(5):
            f.cyl((x+.02*cos(k*1.3), .11+.02*sin(k*1.3), z+.1), (x+.03*cos(k*1.3), .11+.03*sin(k*1.3), z+.19+.012*k), .0035 if k % 2 else .006, (PIN, ACIER)[k % 2], 7)
    f.boite((.22, .42, z+.012), (.09, .06, .024), CARTON, .002)        # boîte de fusibles ouverte, un seul reste
    f.boite((.22, .42, z+.0245), (.08, .05, .001), NOIR, 0)
    feuille(f, -.7, .33, z, a=184, graine=106, lignes=9, mat=PAPIER_JAUNE)
    f.obstacle(-l/2, l/2, 0, p, 0, .9)

    f = L.forme('atelier', 'panneau', "Panneau d'outils", [(12.0, 0., 0, 0)])
    # deux panneaux de part et d'autre de la fenêtre, silhouette peinte derrière chaque outil
    f.bloc(-.44, .4, 0, .016, 1.02, 1.95, PIN*.8, .003)
    f.bloc(1.82, 2.94, 0, .016, 1.02, 1.95, PIN*.8, .003)
    outils = [(-.3, 1.55, 'marteau'), (-.12, 1.55, 'scie'), (.2, 1.6, 'tournevis'), (.3, 1.6, 'tournevis'), (-.3, 1.15, 'cle'), (-.18, 1.15, 'cle'), (-.05, 1.15, 'pince'),
              (1.98, 1.55, 'serre'), (2.2, 1.55, 'rabot'), (2.5, 1.6, 'tournevis'), (2.6, 1.6, 'tournevis'), (2.7, 1.6, 'cle'), (2.82, 1.6, 'cle'), (2.0, 1.12, 'pince'), (2.2, 1.12, 'marteau'), (2.5, 1.14, 'vide')]
    for i, (x, z, q) in enumerate(outils):
        outil(f, x, z, q, i)

    f = L.forme('atelier', 'rayonnage', "Rayonnage de fer, bâche au dos", [(14.52, 3.06, 0, 180)])
    l, p = .94, .32
    for x in (-l/2, l/2):
        for y in (0, p):
            f.bloc(x-.018, x+.018, y-.002, y+.002, 0, 1.9, ACIER*.8, 0)
            f.bloc(x-.002, x+.002, y-.018, y+.018, 0, 1.9, ACIER*.8, 0)
    r = Random(15)
    for j, z in enumerate((.12, .55, .98, 1.4, 1.84)):
        f.bloc(-l/2, l/2, 0, p, z, z+.02, ACIER*.85, .002)
        x = -l/2+.04
        while x < l/2-.12 and j < 4:
            k = r.random()
            if k < .35:
                w = r.uniform(.16, .26)
                w = min(w, l/2-x-.02)
                f.boite((x+w/2, .16, z+.02+.1), (w, .24, .2), CARTON, .004)
                x += w+.015
            elif k < .75:
                q = r.uniform(.045, .07)
                f.tour([(0, 0), (q, 0), (q, q*2.3), (q*1.04, q*2.32), (q*1.04, q*2.4), (0, q*2.4)], Mat(r.choice(['6d7a86', '8a4a38', 'a8a48f', '4c5a4c']), METAL, 85, .1), 20, (x+q, .18, z+.02))
                f.tube([(x+q+q*cos(t), .18+q*.0+q*1.03, z+.02+q*2.0-.05*sin(t)) for t in np.linspace(0, pi, 9)], .0018, ACIER, 5)
                x += 2*q+.02
            else:
                f.coussin((x+.1, .16, z+.075), (.2, .24, .11), r.choice((LAINE, FEUTRE, LIN*.7)), 4, 18, 8)
                x += .22
    etoffe(f, -l/2-.02, l/2+.02, .04, 1.95, FEUTRE*.75, 5, .02, y=-.02, graine=9)
    f.obstacle(-l/2, l/2, -.03, p, 0, 1.95)

    f = L.forme('atelier', 'rouleaux', 'Rouleaux de tapis et feutre en réserve')
    r = Random(6)
    for i, (x, y, R, h, c) in enumerate(((14.83, 1.86, .1, 1.5, LAINE_ROUGE*.7), (14.86, 2.08, .085, 1.25, FEUTRE), (14.68, 2.02, .075, 1.72, LAINE*.8), (14.84, 2.27, .09, 1.0, LAINE_BLEUE*.8))):
        t = np.linspace(0, 5*tau, 90)
        rr = .02+(R-.02)*t/t[-1]
        b, d = np.column_stack((x+rr*np.cos(t), y+rr*np.sin(t), np.full(90, .0))), (.03*(x < 14.75), .0, h)
        f.nappe(np.stack((b, b+d)), c, ep=.006, pli=70)
        for zz in (.3, h*.8):
            f.anneau((x+.03*(x < 14.75)*zz/h, y, zz), R*1.03, .003, LAINE, 26, 5)
    f.obstacle(14.58, 15., 1.74, 2.38, 0, 1.6)

    f = L.forme('atelier', 'perceuse', "Perceuse d'établi", [(14.0, .03, 0, 0)])
    v = Mat('4f6257', METAL, 85, .05)
    z = .88
    f.bloc(-.13, .13, .06, .36, z, z+.035, v, .01)
    f.cyl((0, .12, z+.03), (0, .12, z+.7), .02, ACIER*1.2, 16)
    f.bloc(-.07, .07, .06, .36, z+.48, z+.64, v, .03)
    f.cyl((0, .28, z+.36), (0, .28, z+.49), .024, v, 16, .03)
    f.cyl((0, .28, z+.26), (0, .28, z+.36), .003, ACIER, 8, .013)
    f.bloc(-.08, .08, .18, .36, z+.14, z+.16, v, .004)
    for k in range(3):
        a = k*tau/3+.4
        f.cyl((.075, .28, z+.45), (.1, .28+.09*cos(a), z+.45+.09*sin(a)), .0045, ACIER, 8)
        f.boule((.1, .28+.09*cos(a), z+.45+.09*sin(a)), .011, BAKELITE, 10, 8)
    f.cyl((0, .1, z+.64), (0, .1, z+.73), .048, v, 18)

    f = L.forme('atelier', 'tablettes', 'Tablettes au mur ouest', [(11.52, 2.1, 0, -90)])
    r = Random(22)
    for z in (1.42, 1.82):
        f.bloc(-1.2, 1.2, 0, .2, z, z+.022, PIN*.75, .003)
        for x in (-1.05, 0, 1.05):
            f.poutre((x, .012, z-.17), (x, .17, z), .025, .02, PIN*.7)
            f.bloc(x-.013, x+.013, 0, .014, z-.2, z, PIN*.7, .002)
        x = -1.15
        while x < 1.02:
            k = r.random()
            if k < .5:
                q = r.uniform(.035, .055)
                f.tour([(0, 0), (q, 0), (q, q*2.4), (q*1.04, q*2.42), (q*1.04, q*2.5), (0, q*2.5)], Mat(r.choice(['6d7a86', '8a4a38', 'a8a48f', '4c5a4c', '8c8168']), METAL, 85, .1), 18, (x+q, .1, z+.022))
                f.tour([(q*1.003, q*.6), (q*1.008, q*.62), (q*1.008, q*1.7), (q*1.003, q*1.72)], BLANC*.85, 18, (x+q, .1, z+.022))
                x += 2*q+.015
            elif k < .72:
                w = r.uniform(.12, .2)
                f.boite((x+w/2, .1, z+.022+.055), (w, .17, .11), (CARTON, BRUT)[r.randrange(2)], .004)
                x += w+.02
            elif k < .9:
                bouteille(f, x+.035, .1, z+.022, h=.22, r=.032, mat=Mat(r.choice(['70502f', '3a4a38']), METAL, 60, .1))
                x += .085
            else:
                x += .12
    # liteaux posés sur deux équerres hautes, au ras du plafond
    for i in range(6):
        f.poutre((-1.25+.05*i, .05+.026*(i % 4), 2.12+.03*(i//4)), (1.1-.08*i, .06+.026*(i % 4), 2.12+.03*(i//4)), .024, .026, PIN*r.uniform(.75, 1.1), .002)
    for x in (-.8, .8):
        f.bloc(x-.012, x+.012, 0, .19, 2.085, 2.107, FONTE, .002)

    f = L.forme('atelier', 'treteaux', 'Tapis en cours de coupe sur deux tréteaux', [(13.45, 2.45, 0, 4)])
    for x in (-.33, .33):
        f.bloc(x-.03, x+.03, -.3, .3, .62, .69, PIN*.8, .004)
        for sx in (-1, 1):
            for y in (-.24, .24):
                f.poutre((x+sx*.15, y, 0), (x+sx*.015, y, .66), .05, .022, PIN*.75, .003)
    n, m = 34, 18
    X, Y = np.meshgrid(np.linspace(-.62, .62, n), np.linspace(-.27, .27, m))
    q = np.column_stack((X.ravel(), Y.ravel()))
    d = np.maximum(0, np.abs(X)-.42)
    Zz = .705-d*d*7-.02*np.cos(X*pi/.33)*(np.abs(X) < .3)+.004*bruit(q, .1, 3).reshape(X.shape)
    T = np.where((np.abs(X) > .0) & (np.abs(np.abs(Y)-.2) < .02), .55, 1.)
    f.nappe(np.stack((X*(1-d*.6), Y, Zz), -1), LAINE_ROUGE*.8, ep=.01, pli=80, teinte=T.ravel())
    f.obstacle(-.5, .5, -.3, .3, 0, .72)
    f = L.forme('atelier', 'neon', "Tube de l'atelier", [(13.2, 1.5, 0, 90)])
    neon(f, H-.125)


def neon(f, z, l=1.2):
    f.bloc(-l/2, l/2, -.04, .04, z-.045, z, EMAIL, .006)
    f.cyl((-l/2+.03, 0, z-.075), (l/2-.03, 0, z-.075), .016, Mat('e9ebe2', LAMPE, 20), 14)
    for s in (-1, 1):
        f.boite((s*(l/2-.02), 0, z-.068), (.03, .035, .05), BLANC, .004)


def pelote(f, x, y, z, r, mat, graine):
    f.boule((x, y, z), r*.93, mat*.75, 14, 10)
    q = Random(graine)
    for k in range(5):
        ax = unite((q.uniform(-1, 1), q.uniform(-1, 1), q.uniform(-1, 1)))
        from forge import base
        B = base(ax)
        t = np.linspace(0, 5*tau, 70)
        d = (np.linspace(-.55, .55, 70))*r
        c = np.sqrt(r*r-d*d)
        f.tube(A([x, y, z])+(c*np.cos(t))[:, None]*B[:, 0]+(c*np.sin(t))[:, None]*B[:, 1]+d[:, None]*B[:, 2], .0024, mat, 4)
    t = np.linspace(0, 1, 16)
    f.tube(np.column_stack((x+r*.6+.16*t, y+.05*np.sin(t*8), z-r*.95+.004+0*t)), .0022, mat, 4)


def ciseaux(f, x, y, z, a):
    with f.repere((x, y, z), z=a):
        for s in (-1, 1):
            with f.repere(z=s*9):
                f.prisme([(0, -.007), (.11, -.001), (.11, .001), (0, .007), (-.05, .004), (-.05, -.004)], .002*(s > 0), .002*(s > 0)+.002, ACIER*1.2, 20)
                f.anneau((-.075, s*.012, .003), .022, .0042, BAKELITE, 20, 7)
        f.cyl((0, 0, 0), (0, 0, .006), .005, LAITON, 10)


def outil(f, x, z, genre, i):
    """Pendu au clou devant sa silhouette. Les manches sont gainés de feutre."""
    ombre = Mat('6f5a3c', BOIS, 50)

    def sil(c):
        with f.repere((x, .0162, z), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
            f.prisme([(a*1.0, b) for a, b in c], -.0004, .0004, ombre, 10)
    y = .032
    if genre == 'marteau':
        sil([(-.075, .1), (.075, .1), (.075, .15), (-.075, .15)])
        f.cyl((x, y, z-.17), (x, y, z+.13), .011, PIN*.9, 10, .009)
        f.cyl((x, y, z-.17), (x, y, z-.06), .014, FEUTRE, 10)
        f.boite((x-.0, y, z+.13), (.075, .026, .026), ACIER, .004)
        f.cyl((x+.03, y, z+.13), (x+.065, y, z+.13), .014, ACIER, 12)
        f.poutre((x-.035, y, z+.13), (x-.075, y, z+.122), .02, .012, ACIER, .003)
    elif genre == 'scie':
        with f.repere((x+.02, y, z), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
            c = [(-.03, -.3), (.055, .1), (-.055, .1), (-.045, -.3)]
            f.prisme(c, -.001, .001, ACIER*1.1, 10)
            f.prisme([(-.06, .09), (.06, .09), (.065, .15), (.03, .2), (-.03, .2), (-.065, .16)], -.011, .011, NOYER, 25, b=.004)
    elif genre == 'tournevis':
        c = (FORMICA_ROUGE, BAKELITE, PIN, EMAIL_VERT)[i % 4]
        f.tour([(0, 0), (.01, 0), (.014, .02), (.012, .07), (.015, .09), (.008, .1), (0, .1)], c, 10, (x, y, z))
        f.cyl((x, y, z), (x, y, z-.13), .0035, ACIER, 8)
        f.boite((x, y, z-.135), (.008, .0025, .014), ACIER, .0005)
    elif genre == 'cle':
        h = .15+.02*(i % 3)
        f.bloc(x-.008, x+.008, y-.003, y+.003, z-h/2, z+h/2, ACIER*1.05, .002)
        for s in (-1, 1):
            f.anneau((x, y, z+s*(h/2+.012)), .013, .0045, ACIER*1.05, 14, 6, axe=(0, 1, 0))
    elif genre == 'pince':
        for s in (-1, 1):
            f.tube([(x+s*.028, y, z-.1), (x+s*.026, y, z-.04), (x+s*.004, y, z+.03)], [.008, .008, .006], LAINE_ROUGE*.9, 8)
            f.tube([(x-s*.002, y, z+.03), (x+s*.013, y, z+.05), (x+s*.003, y, z+.09)], [.008, .007, .003], ACIER, 8)
        f.cyl((x, y-.008, z+.03), (x, y+.008, z+.03), .01, ACIER, 12)
    elif genre == 'serre':
        f.bloc(x-.008, x+.008, y-.004, y+.004, z-.25, z+.15, ACIER*.9, .001)
        f.bloc(x-.005, x+.09, y-.007, y+.007, z+.13, z+.155, ACIER*.9, .003)
        f.bloc(x-.012, x+.08, y-.008, y+.008, z-.12, z-.095, ACIER*.9, .003)
        f.cyl((x+.075, y, z-.2), (x+.075, y, z-.02), .006, ACIER, 8)
        f.cyl((x+.075, y, z-.3), (x+.075, y, z-.2), .013, PIN*.9, 10)
    elif genre == 'rabot':
        f.bloc(x-.11, x+.11, .02, .075, z-.03, z+.02, CHENE, .008)
        f.poutre((x-.01, .047, z+.0), (x+.03, .047, z+.09), .04, .01, ACIER, .001)
        f.tube([(x-.08, .047, z+.02), (x-.085, .047, z+.06), (x-.06, .047, z+.07)], .011, CHENE, 9)
        f.bloc(x-.13, x+.13, 0, .08, z-.045, z-.03, PIN*.8, .003)
    else:
        sil([(-.012, -.2), (.012, -.2), (.012, .1), (.08, .1), (.08, .15), (-.08, .15), (-.08, .1), (-.012, .1)])   # il manque un marteau
    f.cyl((x, .016, z+.16), (x, .05, z+.165), .0025, ACIER, 6)


# ---- cave
def cave(L):
    f = L.forme('cave', 'pilier', 'Pilier de brique et casiers à bouteilles', [(17.7, 7.15, FOND, 0)])
    r = Random(4)
    for k in range(33):
        z = k*.072
        for s in (0, 1):
            for t in (-1, 1):
                a, b = (.215, .1) if (k+s) % 2 else (.1, .215)
                if (k % 2) == 0:
                    f.bloc(*sorted((t*.005, t*.22)), *sorted(((s*2-1)*.115, (s*2-1)*.225)), z, z+.062, BRIQUE*r.uniform(.8, 1.1), 0)
                else:
                    f.bloc(*sorted((t*.115, t*.225)), *sorted(((s*2-1)*.005, (s*2-1)*.22)), z, z+.062, BRIQUE*r.uniform(.8, 1.1), 0)
    f.bloc(-.212, .212, -.212, .212, 0, 2.4, CIMENT*1.1, 0)
    f.obstacle(-.24, .24, -.24, .24, 0, 2.4)
    # casier de lattes au nord du pilier
    for x in (-.27, .27):
        for y in (.26, .56):
            f.bloc(x-.018, x+.018, y-.018, y+.018, 0, 1.25, BRUT*.7, .003)
    for j in range(5):
        z = .08+j*.24
        for y in (.27, .55):
            f.bloc(-.28, .28, y-.012, y+.012, z, z+.035, BRUT*.75, .002)
        for i in range(5):
            if r.random() < .7:
                bouteille(f, -.215+i*.107, .6, z+.035+.037, couche=(0, -1, .02), h=.3)
    f.obstacle(-.29, .29, .24, .6, 0, 1.3)

    f = L.forme('cave', 'chaudiere', 'Chaudière éteinte', [(16.08, 8.72, FOND, 180)])
    v = FONTE*1.4
    f.tour([(0, 0), (.33, 0), (.34, .03), (.31, .06), (.31, .95), (.33, .98), (.33, 1.02), (.2, 1.12), (.1, 1.15), (0, 1.15)], v, 34)
    for z in (.3, .62, .9):
        f.anneau((0, 0, z), .312, .012, v, 34, 6)
    f.cyl((0, -.05, 1.1), (0, -.05, 1.75), .08, ACIER*.6, 18)
    f.tube([(0, -.05, 1.7), (0, -.1, 1.85), (0, -.24, 1.93), (0, -.5, 1.93)], .08, ACIER*.6, 16)
    f.bloc(-.13, .13, .27, .335, .38, .62, FONTE, .01)
    f.bloc(-.13, .13, .27, .33, .12, .28, FONTE, .008)
    f.cyl((.1, .34, .5), (.1, .37, .5), .008, LAITON, 8)
    f.cyl((.1, .37, .44), (.1, .37, .56), .007, LAITON, 8)
    f.tour([(0, 0), (.045, 0), (.045, .02), (0, .024)], BLANC, 20, (.12, .3, .8), (0, 1, 0))
    for s in (-1, 1):
        f.tube([(s*.3, 0, .8), (s*.4, 0, .85), (s*.42, 0, 1.1), (s*.42, -.3, 1.5), (s*.42, -.45, 1.55)], .022, CUIVRE*.7, 10)
    with f.repere((.0, .0, .35)):       # une couverture sanglée autour
        a = np.linspace(-.35*pi, 1.35*pi-pi*.0, 40)
        X = np.stack([np.column_stack((.327*np.cos(a), -.327*np.sin(a), np.full(40, zz)+.008*np.sin(a*9))) for zz in np.linspace(.33, .52, 6)])
    f.obstacle(-.42, .42, -.42, .34, 0, 1.9)

    f = L.forme('cave', 'tonneaux', 'Tonneaux et tas de charbon', [(15.62, 7.35, FOND, -90)])
    for i, (x, r0) in enumerate(((-.36, .27), (.26, .29))):
        for t in (-.2, .2):
            f.bloc(x-.3, x+.3, .3+t-.04, .3+t+.04, 0, .09, BRUT*.6, .005)
        z = .08+r0
        t = np.linspace(-1, 1, 11)
        c = [(0, 0)]+[(r0*(.82+.18*(1-q*q)), .36*(q+1)) for q in t]+[(r0*.76, .72), (r0*.76, .7), (0, .7)]
        c[1] = (r0*.82, 0)
        f.tour(c, CHENE*.6, 22, (x, .0, z), (0, 1, 0), pli=20)
        for q in (-.85, -.5, .5, .85):
            f.anneau((x, .36*(q+1), z), r0*(.82+.18*(1-q*q))+.002, .008, FONTE*1.2, 30, 5, axe=(0, 1, 0))
        f.cyl((x, .7, z-r0*.45), (x, .8, z-r0*.45), .014, LAITON*.7, 10)
        f.boite((x, .77, z-r0*.45+.025), (.045, .01, .01), LAITON*.7, .003)
    f.obstacle(-.66, .56, 0, .74, 0, .72)

    f = L.forme('cave', 'rayonnage', 'Rayonnage de conserves', [(19.2, 6.0, FOND, 0)])
    l, p = 1.16, .32
    for x in (-l/2+.02, l/2-.02):
        for y in (.02, p-.02):
            f.bloc(x-.02, x+.02, y-.02, y+.02, 0, 1.75, BRUT*.65, .004)
    r = Random(33)
    for j, z in enumerate((.12, .5, .88, 1.26, 1.62)):
        f.planches(-l/2, l/2, 0, p, z+.02, .02, BRUT*.7, .1, graine=j)
        if j == 4:
            continue
        for y in (.09, .22):
            x = -l/2+.09
            while x < l/2-.06:
                k = r.random()
                if k < .72:
                    bocal(f, x, y, z+.021, r)
                    x += .098
                elif k < .8:
                    x += .1
                else:
                    f.tour([(0, 0), (.045, 0), (.055, .05), (.05, .13), (.035, .15), (.04, .16), (0, .16)], TOMETTE*.8, 16, (x+.01, y, z+.021))
                    x += .12
    f.boite((-.3, .16, 1.76), (.4, .28, .22), BRUT*.8, .004)
    etoffe(f, -l/2, l/2, .1, 1.6, CARTON*.6, 5, .015, y=-.018, graine=2)       # toile de jute au dos
    f.obstacle(-l/2, l/2, -.03, p, 0, 1.85)

    f = L.forme('cave', 'tableau', 'Tableau électrique de bois', [(19., 9.2, FOND, 180)])
    # le coffret : fond, chants, porcelaines ; son volet est à part
    f.bloc(-.3, .3, 0, .03, 1.0, 1.92, BRUT*.75, .004)
    for q in ((-.26, .26, 1.3, 1.32), (-.26, .26, 1.84, 1.86), (-.26, -.24, 1.3, 1.86), (.24, .26, 1.3, 1.86)):
        f.bloc(q[0], q[1], .03, .135, q[2], q[3], BRUT*.8, .003)
    f.bloc(-.23, .23, .03, .036, 1.34, 1.82, ARDOISE*1.3, .001)
    for i in range(3):
        for j in range(2):
            x, z = -.14+i*.14, 1.7-j*.15
            if (i, j) == (1, 1):        # l'emplacement vide : deux mâchoires de laiton nues
                f.boite((x, .042, z), (.05, .012, .1), FAIENCE*.8, .003)
                for s in (-1, 1):
                    f.boite((x, .056, z+s*.034), (.022, .02, .012), LAITON, .002)
                f.boite((x, .049, z), (.03, .002, .04), BAKELITE, 0)
                continue
            f.boite((x, .055, z), (.05, .038, .1), FAIENCE, .006)
            f.boite((x, .078, z), (.03, .012, .05), FAIENCE, .005)
            for s in (-1, 1):
                f.cyl((x, .074, z+s*.036), (x, .077, z+s*.036), .006, LAITON, 10)
    f.bloc(-.12, .12, .036, .1, 1.36, 1.46, BAKELITE*1.3, .008)
    f.boite((0, .115, 1.42), (.03, .04, .05), BAKELITE*2., .005)
    f.boite((.08, .101, 1.41), (.016, .004, .016), LAINE_ROUGE, .002)
    for x in (-.17, -.06, .06, .17):
        f.tube([(x, .05, 1.86), (x, .05, 1.98), (x*1.2, .03, 2.1), (x*1.4, .03, 2.3)], .006, LAINE*.6, 7)
    f.bloc(-.12, .12, .03, .12, 1.04, 1.24, BAKELITE*1.4, .015)        # compteur
    f.tour([(0, 0), (.06, 0), (.06, .02), (.05, .03), (0, .036)], Mat('9fa8a4', METAL, 30), 24, (0, .12, 1.15), (0, 1, 0))
    f.obstacle(-.3, .3, 0, .14, .9, 2.)

    f = L.forme('cave', 'divers', 'Charbon, caisses, sac')
    r = Random(77)
    for i in range(95):
        a, d = r.uniform(0, pi/2), r.random()**.6*.75
        x, y = 19.78-d*cos(a), 9.18-d*sin(a)*.0-r.uniform(0, .02)
        x, y = 19.78-d*cos(a)*.6, 7.1+d*(sin(a)-.5)*.9
        q = r.uniform(.025, .058)
        h = max(0, .32*(1-d/.75))
        with f.repere((x, y, FOND+h*r.uniform(.3, 1)+q*.4), z=r.uniform(0, 360), x=r.uniform(0, 90)):
            f.boite((0, 0, 0), (q*2, q*1.5, q*1.3), FONTE*r.uniform(.6, 1), q*.35)
    f.obstacle(19.3, 19.8, 6.75, 7.55, FOND, FOND+.3)
    for x, y, a, z in ((17., 5.42, 3, 0), (17.48, 5.4, -4, 0), (17.15, 5.41, 7, .29)):
        caisse(f, x, y, FOND+z, a)
    f.obstacle(16.73, 17.75, 5.2, 5.62, FOND, FOND+.6)
    f = L.forme('cave', 'ampoule', 'Ampoule nue de la cave', [(17.05, 6.2, FOND, 0)])
    f.cyl((0, 0, 2.17), (0, 0, 2.38), .003, BAKELITE, 6)
    f.cyl((0, 0, 2.12), (0, 0, 2.18), .018, BAKELITE, 12)
    ampoule_(f, 0, 0, 2.11, True)
    f = L.forme('cave', 'ampoule-escalier', "Hublot de l'escalier", [(16.6, 1.2, 0, 90)])
    f.tour([(0, 0), (.08, 0), (.085, .02), (.07, .03), (0, .03)], FONTE, 22, (0, 0, 2.), (0, 1, 0))
    f.tour([(.065, .03), (.06, .07), (.035, .095), (0, .1)], Mat('d8d4c4', LAMPE, 30), 22, (0, 0, 2.), (0, 1, 0))
    for k in range(4):
        a = k*pi/4
        f.tube([(.07*cos(t)*cos(a), .03+.078*sin(t), 2.+.07*cos(t)*sin(a)) for t in np.linspace(0, pi, 11)], .003, FONTE, 5)


def caisse(f, x, y, z, a):
    with f.repere((x, y, z), z=a):
        for s in (-1, 1):
            for j in range(3):
                f.bloc(-.22, .22, *sorted((s*.15, s*.165)), .01+j*.09, .09+j*.09, BRUT*.8, .002)
            f.bloc(*sorted((s*.205, s*.22)), -.15, .15, .0, .28, BRUT*.75, .002)
        f.bloc(-.22, .22, -.15, .15, 0, .015, BRUT*.7, .002)
        r = Random(int(x*1000))
        for _ in range(16):
            f.boule((r.uniform(-.16, .16), r.uniform(-.1, .1), .16+r.uniform(0, .05)), (.045, .036, .032), Mat('8d7349', TERRE, 80, .1), 10, 7)


def cuisine_lampe(L):
    f = L.forme('cuisine', 'neon', 'Tube de la cuisine', [(3.9, 7.5, 0, 0)])
    neon(f, H-.13)
    f = L.forme('cuisine', 'murs-cuisine', 'Faïence de la crédence', [(0, 9.4, 0, 180)])
    r = Random(3)
    for i in range(27):
        for j in range(4):
            x, z = -1.32-i*.15-.0, .9+j*.15
            if -2.8 < x < -1.7 and z > .98:
                continue
            f.boite((x-.075, .004, z+.075), (.147, .008, .147), FAIENCE if (i+j) % 5 else Mat('8fa0a2', PIERRE, 50, .1), .002)


ETAPES = [buffet_bas, table_cuisine, evier, gaziniere, meuble_haut, frigo, vaisselier, cellier, cuisine_lampe, tapis, cheminee, canape, table_basse, gueridon_note,
          television, bahut, bibliotheque_salon, paravent, lampadaire, lustre, entree, couloir, bureau, chambre, bain, atelier, cave, voilage]
