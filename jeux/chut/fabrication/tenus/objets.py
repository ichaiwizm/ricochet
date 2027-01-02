"""Lampe, fusible, clé, combiné, feuille, remontoir. Millimètres. Lampe : x à droite, y en haut, faisceau vers -z."""
import numpy as np
from formes import *

# Cotes de la lampe. Supposées, d'après l'encombrement d'une lanterne de garde des années 50 : corps de 9 cm, projecteur de 11.
AMPOULE_P = np.array([0., 0, -39]); AXE = np.array([0., 0, 0]); BRAS = 58.; X_BRAS = 65.; X_POIGNEE = 70.
POIGNEE_C = np.array([0., 0, 92]); POIGNEE_A = 9.; POIGNEE_R = (13., 16.)
SOL = -64.
FEUILLE = (148., 210.); PLIS = (35., -35.)
CORDON_L, CORDONS = 900., 14
LAINE_P = np.array([0., -9., 0])
COMBINE_FIL = np.array([0., -101., 8.])


def anneau(R, r, mat, axe, centre, n=48, m=10, **k):
    a = np.linspace(0, 2*np.pi, m+1); return tour(np.stack([R+r*np.cos(a), r*np.sin(a)], 1), mat, axe, centre, n, **k)


def lampe():
    z = (0, 0, -1)                                     # hauteurs du tour comptées vers l'avant
    corps, man, verre, amp = [], [], [], []
    # Le corps de tôle, deux moulures roulées, un joint serti
    q = [(0, -33), (43, -33), (45.5, -31), (45.5, -27)]
    for c in (-23., 20.): q += [(45.5, c-4), (47.6, c-2.4), (48.4, c), (47.6, c+2.4), (45.5, c+4)]
    q += [(45.5, 34), (47, 36), (47, 40)]
    corps.append(tour(q, TOLE, z, n=64, partie=10))
    # Le projecteur : évasement de tôle, cercle nickelé, sa lèvre
    corps.append(tour([(46.5, 38), (47.5, 42), (52, 48), (56, 53), (57.2, 56), (57.2, 60)], TOLE, z, n=64, partie=11))
    corps.append(tour([(56, 58.5), (59.2, 58.5), (60.2, 59.5), (60.2, 65), (59.4, 67.4), (57.4, 68.6), (54.4, 68.6), (53, 67.4), (52.4, 65)], NICKEL, z, n=64, r=[0, .6, .6, .8, .6, .8, .6, .4, 0], partie=12))
    # Le réflecteur, vu à travers le verre, et la douille
    r = np.linspace(57, 8, 15); refl = tour(np.stack([r, 25+(r/53)**2*36.3], 1), REFLECTEUR, z, n=64, partie=13); corps.append(refl)
    corps.append(tour([(8, 25), (7.4, 33), (6, 34), (0, 34)][::1], LAITON, z, n=24, partie=14))
    a = np.linspace(.35, np.pi, 12); amp.append(tour(np.stack([5.4*np.sin(a), 39.5-5.4*np.cos(a)], 1), AMPOULE, z, n=20, partie=15))
    a = np.linspace(0, 1, 12); verre.append(tour(np.stack([53*np.cos(a*np.pi/2), 66+13*np.sin(a*np.pi/2)], 1), VERRE, z, n=64, partie=16))
    # Le capot arrière de bakélite, à gradins, et sa vis
    corps.append(tour([(0, 47), (9, 47), (10, 45.5), (27, 44), (28.2, 41.5), (37, 39.5), (38.2, 37), (44, 35), (47.6, 32.5), (48.2, 30), (48.2, 25.5), (46.5, 24.5), (45, 24.5)], BAKELITE, (0, 0, 1), n=64, r=[0, .5, .4, 1, .8, 1, .8, 2, 2, .8, .6, .3, 0], partie=17).bouger())
    corps[-1].t = corps[-1].t[:, ::-1]
    corps += vis((0, 0, 47), (0, 0, 1), 4.2, fente=20, partie=18)
    for i in range(24):                                # cannelures au bord du capot, là où les doigts le dévissent
        th = i*np.pi/12; corps.append(boite(2.4, 5.4, 1.6, BAKELITE, .5, partie=17).bouger(rot([0, 0, 1], np.rad2deg(th))@rot([0, 1, 0], 90), (48.5*np.cos(th), 48.5*np.sin(th), 28)))
    # Les ferrures : du corps à la poignée, et le pied
    c, s = np.cos(np.deg2rad(POIGNEE_A)), np.sin(np.deg2rad(POIGNEE_A))
    hy, hz = POIGNEE_C[1]+53*c, POIGNEE_C[2]-53*s; by, bz = POIGNEE_C[1]-55*c, POIGNEE_C[2]+55*s
    corps.append(bande([(48.2, -12), (48.2, 14), (hy+3, 36), (hy+2.2, hz+4), (hy-1.2, hz+17), (hy-8, hz+18.5)], [24, 24, 24, 24, 22, 22], 2.4, TOLE, 5., partie=20))
    corps.append(bande([(SOL+7, -44), (SOL+1.4, -40), (SOL+1.4, bz+13), (SOL+8, bz+19)], [58, 66, 66, 40, 34, 34], 2.6, TOLE, 5., partie=21))
    for zz in (-22., 14.):                             # deux jambes serties entre le corps et le pied
        corps.append(bande([(-42, zz), (-50, zz), (SOL+2, zz-6), (SOL+3.6, zz-16)], [40, 40, 46], 2.4, TOLE, 3., partie=22))
    corps.append(tour([(0, 0), (9, 0), (9, 3), (6.5, 6), (6.5, -by+SOL*-1*0+8)], TOLE, (0, 1, 0), (0, SOL+2.5, bz), 24, r=[0, 0, 1, 1, 0], partie=22))
    for x, zz in ((-7, -6), (7, -6), (-7, 8), (7, 8)):  # rivets
        corps.append(tour([(2.4, 0), (2.3, .8), (1.4, 1.6), (0, 1.8)], NICKEL, (0, 1, 0), (x, 49.2, zz), 12, partie=23))
    for x in (-24, 24):
        for zz in (-30, 66): corps.append(tour([(2.8, 0), (2.6, .9), (1.6, 1.7), (0, 2)], NICKEL, (0, 1, 0), (x, SOL+2.6, zz), 12, partie=23))
    # La poignée de bakélite, renflée au milieu, embouts nickelés
    y = np.linspace(-46, 46, 34); g = 1+.10*np.cos(y/46*np.pi/2)**2-.05*np.cos(y/46*np.pi*2.5)**8
    bouts = np.where(np.abs(y) > 43, .90, 1.); R = rot([1, 0, 0], -POIGNEE_A)
    corps.append(balayage(np.stack([0*y, y, 0*y], 1), POIGNEE_R[0]*g*bouts, POIGNEE_R[1]*g*bouts, BAKELITE, 36, partie=24).bouger(R, POIGNEE_C))
    for a, b in ((-51, -45.5), (45.5, 51)): corps.append(tour([(0, a), (14.6, a), (15.2, a+.7), (15.2, b-.7), (14.6, b), (0, b)], NICKEL, (0, 1, 0), n=32, partie=25).bouger(R@np.diag([.93, 1, 1.12]), POIGNEE_C))
    # L'attache du verre, sur le dessus : une patte et son levier
    corps.append(bande([(49.5, -33), (59.5, -53), (61.6, -58), (61.8, -66), (58.6, -69.4)], [11, 11, 9, 9, 9], 1.6, NICKEL, 3., partie=26))
    corps.append(tour([(0, -8), (2.2, -8), (2.2, 8), (0, 8)], NICKEL, (1, 0, 0), (0, 54, -38), 12, partie=27))
    # La plaque du fabricant, laiton gravé, face à celui qui la porte
    pl = [boite(30, 13, 1.1, LAITON, .3, 2., partie=28)]
    for i, (l, yy) in enumerate(((20, 3.), (24, -.2), (15, -3.2))): pl.append(boite(l, 1., .5, BAKELITE, .05, partie=29).bouger(d=(0, yy, .55)))
    for x in (-13, 13): pl.append(tour([(1, 0), (.8, .6), (0, .8)], NICKEL, (0, 0, 1), (x, 0, .5), 8, partie=29))
    a = np.deg2rad(52); N = np.array([-np.sin(a), np.cos(a), 0]); X = np.array([np.cos(a), np.sin(a), 0]); corps.append(reunir(pl).bouger(np.stack([X, np.cross(N, X), N], 1), N*46.2))
    # Le carter de l'engrenage, à droite, bakélite sur bride de tôle
    x = (1, 0, 0)
    corps.append(tour([(0, 36), (33, 36), (33, 45), (31, 47.5), (28, 47.5)], TOLE, x, n=56, r=[0, 0, 2, 1, 0], partie=30))
    corps.append(tour([(28.5, 46), (28.5, 51), (25, 55), (15, 56.5), (13.5, 59.5), (0, 59.5)], BAKELITE, x, n=56, r=[0, 1, 3, 1, 1, 0], partie=31))
    for i in range(3): th = np.pi/2*0+i*2*np.pi/3+.5; corps += vis((47.4, 30.4*np.cos(th)*.985, 30.4*np.sin(th)*.985), x, 1.9, fente=40*i, partie=32)
    # La manivelle : moyeu, bras d'acier plat coudé, poignée qui se rabat
    man += [tour([(8.5, 58.5), (8.5, 62), (10.5, 63), (10.5, 69), (9, 70.5), (0, 70.5)], NICKEL, x, n=28, r=[0, 0, .6, 1, 1, 0], partie=40)]
    man += vis((70.2, 0, 0), x, 4.4, fente=55, partie=41)
    th = np.linspace(0, np.pi, 13); c = np.vstack([np.stack([7.0*np.cos(th), BRAS+7.0*np.sin(th)], 1), np.stack([-8.6*np.cos(th), -8.6*np.sin(th)], 1)])
    man.append(plaque(c, 3.4, NICKEL, .5, partie=42).bouger(np.array([[0, 0, 1.], [0, 1, 0], [-1, 0, 0]]), (X_BRAS+1.4, 0, 0)))
    man.append(tour([(6.4, 0), (6.4, 3), (5, 4), (0, 4)], NICKEL, x, (X_BRAS+2.6, BRAS, 0), 24, r=[0, .8, .8, 0], partie=43))
    from scipy.interpolate import PchipInterpolator
    hh = np.linspace(5, 51, 26); h = [(0, 4), (7.4, 4), *zip(PchipInterpolator([5, 8, 16, 27, 38, 46, 51], [8.4, 9.6, 11.4, 12, 11.4, 10, 7.4])(hh), hh), (5.6, 52.3), (3, 53), (0, 53.2)]
    poi = [tour(h, BAKELITE, x, (X_BRAS+2.6, BRAS, 0), 32, partie=44),
           tour([(3.2, 0), (2.8, .8), (0, 1.2)], LAITON, x, (X_BRAS+2.6+52.6, BRAS, 0), 14, partie=45)]
    return reunir(corps), reunir(man), reunir(poi), reunir(amp), reunir(verre)


ARTICULATION = np.array([X_BRAS+4., BRAS, 0])
MILIEU_POIGNEE = np.array([X_BRAS+2.6+28, BRAS, 0])


def fusible():
    """Cartouche de porcelaine : ventre à pans doux, deux coiffes de laiton serties, deux couteaux."""
    n = 40; y = np.array([-25, -24, -20, -10, 0, 10, 20, 24, 25.]); r = np.array([12.2, 12.8, 13.2, 13.8, 14, 13.8, 13.2, 12.8, 12.2])
    l = [balayage(np.stack([0*y, y, 0*y], 1), r, r, PORCELAINE, n, 2.5, partie=60)]
    for s in (-1, 1):
        c = tour([(13.1, 22), (14.1, 22.4), (14.6, 24), (14.1, 25.6), (14.1, 33), (14.6, 34.2), (14.0, 35.6), (12, 36.6), (0, 36.6)], LAITON, (0, 1, 0), n=n, r=[0, .3, .5, .3, .4, .4, .6, .8, 0], partie=61)
        k = plaque(adoucir([(-6, 36), (6, 36), (6, 47), (3.5, 50), (-3.5, 50), (-6, 47)], [0, 0, 1, 1.5, 1.5, 1], 4, True), 2.2, LAITON, .4, partie=62)
        l += [c, k] if s > 0 else [f.bouger(rot([0, 0, 1], 180)) for f in (c, k)]
    # La fenêtre du témoin et la marque cuite dans l'émail
    l.append(balayage(np.array([[0, -4.5, 13.35], [0, -4, 13.75], [0, 4, 13.75], [0, 4.5, 13.35]]), [2.2, 3, 3, 2.2], .5, LAITON, 16, partie=63))
    l.append(balayage(np.array([[0, -3, 13.9], [0, 3, 13.9]]), 1.7, .5, DOUBLURE, 12, partie=64))
    for yy in (-15.5, 15.5): l.append(anneau(13.45, .55, FER, (0, 1, 0), (0, yy, 0), n, 8, partie=65))
    return reunir(l)


def cle():
    """Clé de porte ancienne, tige vers -y, anneau en trois lobes, un bout de laine noué. 104 mm."""
    l = []; th = np.arange(72)*2*np.pi/72
    r = 14.6+1.5*np.cos(3*(th-np.pi/2)); c = np.stack([1.02*r*np.cos(th), 8+r*np.sin(th), 0*th], 1); c = np.vstack([c, c[:1]])
    m = 2.35+.7*lisse(-np.sin(th), .2, 1); m = np.r_[m, m[0]]
    a = balayage(c, m*.95, m*1.0, FER, 14, haut=(0, 0, 1), bouts=(False, False), partie=70); l.append(a)
    q = [(0, -82), (3, -82), (3.6, -81), (3.6, -30), (3.9, -26), (5.6, -24.6), (5.6, -22.6), (4.4, -21.4), (4.4, -19), (6.4, -17.6), (6.4, -15), (4.4, -13.4), (3.6, -9), (2.5, -6)]
    l.append(tour(q, FER, (0, 1, 0), n=24, r=[0, .5, .5, 2, 1, .4, .4, .4, .4, .5, .5, .6, 1, 0], partie=71))
    pan = [(3, -79), (19, -79), (19, -71.5), (14.5, -71.5), (14.5, -69), (19, -69), (19, -60.5), (10.5, -60.5), (10.5, -63.4), (7.5, -63.4), (7.5, -58), (3, -58)]
    l.append(plaque(pan, 3.6, FER, .45, partie=72))
    f = reunir(l); f.os(0)
    # La laine : deux tours serrés sur l'anneau, un nœud, deux brins qui pendent
    b = []
    for i, d in enumerate((-2.1, 2.1)):
        t = np.linspace(0, 2*np.pi, 25); b.append(balayage(np.stack([d+.4*np.sin(t), LAINE_P[1]+2.0+3.9*np.cos(t), 3.9*np.sin(t)], 1), 1.25, 1.25, FIL, 10, haut=(1, 0, 0), bouts=(False, False), partie=74+i))
    t = np.linspace(0, 1, 26)[:, None]
    def brin(q, e): return np.sum([k*(1-t)**(len(q)-1-i)*t**i*np.array(q[i], float) for i, k in enumerate([1, 3, 3, 1])], 0)
    pend = [([(-3.5, 0, 3.6), (4, -2, 9), (6, -14, 4), (3.4, -34, 3.4)]), ([(3.5, 0, 3.6), (-5, -1, 9), (-6, -13, 6), (-3.8, -46, 4.4)])]
    for i, q in enumerate(pend):
        c = brin(q, 0)+LAINE_P; r = 1.35+.12*np.sin(np.arange(26)*2.1); r[-5:] *= [1, 1.1, 1.3, 1.5, .8]; w = np.zeros((26, 2)); w[:, 1] = lisse(np.arange(26), 1, 7); w[:, 0] = 1-w[:, 1]
        k = balayage(c, r, r, FIL, 10, haut=(1, 0, .2), partie=76+i); k.w = np.vstack([np.repeat(w, 10, 0), w[:1], w[-1:]]); b.append(k)
        for j in range(5):                              # le bout s'effiloche
            e = c[-1]; v = np.array([np.sin(j*2.3)*2.6, -8-1.5*(j % 3), np.cos(j*2.3)*2.6]); z = balayage(np.array([e+[0, 2, 0], e+v*.5, e+v]), [.7, .5, .15], [.7, .5, .15], FIL, 6, haut=(1, 0, .2), partie=78); z.os(1); b.append(z)
    n = balayage(np.stack([np.linspace(-4.2, 4.2, 9), LAINE_P[1]+0*np.linspace(0, 1, 9), 4.7+0*np.linspace(0, 1, 9)], 1), [1, 2.3, 3, 2.5, 2.2, 2.5, 3, 2.3, 1], [1, 2, 2.6, 2.3, 2, 2.3, 2.6, 2, 1], FIL, 12, haut=(0, 0, 1), partie=79); b.append(n)
    return reunir(f, b)


def combine():
    """Combiné de bakélite, 212 mm, écouteur en haut, pavillons vers +z."""
    y = np.linspace(-78, 78, 41); k = y/78; z = -13*(1-k**2)-6                   # le dos s'arque
    rx = 11.5+4.0*np.abs(k)**3; ry = 10+3*np.abs(k)**3; l = [balayage(np.stack([0*y, y, z], 1), rx, ry, BAKELITE, 28, 2.7, partie=80)]
    for s, prof in ((1, 23.), (-1, 26.)):
        c = (0, 84.*s, -10.); a = unite([0, -.16*s, 1.])
        l.append(tour([(0, -9), (12, -9), (20, -6), (25, 0), (27, 6), (27, 9)], BAKELITE, a, c, 48, r=[0, 5, 5, 4, 2, 0], partie=81))
        l.append(tour([(26.2, 8.4), (28.8, 8.4), (29.6, 9.6), (29.6, 15), (28.2, prof-4), (25, prof), (21, prof+.6), (17, prof-2), (0, prof-3.4)], BAKELITE, a, c, 48, r=[0, .5, .5, 1, 2, 1.5, 1.5, 2, 0], partie=82))
        R = np.stack([[1, 0, 0], np.cross(a, [1, 0, 0]), a], 1)
        for i in range(7):                              # les trous de l'écoute
            th = i*np.pi/3; q = (0, 0) if i == 6 else (8.5*np.cos(th), 8.5*np.sin(th)); l.append(tour([(1.7, 0), (0, .05)], DOUBLURE, (0, 0, 1), (*q, prof-2.9+.35), 10, partie=83).bouger(R, c))
        for i in range(28): th = i*np.pi/14; l.append(boite(1.6, 5, 1.4, BAKELITE, .4, partie=82).bouger(R@rot([0, 0, 1], np.rad2deg(th))@rot([0, 1, 0], 90), np.array(c)+R@np.array([29.5*np.cos(th), 29.5*np.sin(th), 12.3])))
    l.append(tour([(0, -4), (6, -4), (6, 3), (4.6, 6), (4, 13), (3.2, 13.4), (0, 13.4)], BAKELITE, (0, -1, 0), COMBINE_FIL+[0, 13, 0]+[0, -4, -8], 20, r=[0, 0, 1, 1, .5, .3, 0], partie=84).bouger(d=(0, -1, 0)))
    f = reunir(l); f.os(0)
    # Le cordon de coton tressé : droit vers -y au repos
    m = CORDONS*8+1; s = np.linspace(0, 1, m); th = np.arange(12)*2*np.pi/12; g = []
    for i, a in enumerate(s): r = 2.7+.28*np.cos(3*th+i*1.05); g.append(np.stack([r*np.cos(th), np.full(12, -a*CORDON_L), -r*np.sin(th)], 1))
    p, t = grille(np.array(g)); c = Forme(p, t, CORDON, axe=(.5, 1, 0), partie=85, angle=60)
    q = p@[0, -1, 0]*0-p[:, 1]/CORDON_L*CORDONS-.5; a = np.clip(np.floor(q), 0, CORDONS-2).astype(int); f1 = np.clip(q-a, 0, 1); w = np.zeros((len(p), CORDONS+1)); i = np.arange(len(p)); w[i, a+1] = 1-f1; w[i, a+2] += f1; c.w = w
    q = c.p[c.t]
    if np.einsum("ij,ij->i", normales_faces(c), q.mean(1)*[1, 0, 1]).sum() < 0: c.t = c.t[:, ::-1]
    return f, c


def feuille():
    """Papier plié en trois ; os 0 le milieu, 1 le haut, 2 le bas. Recto vers +z."""
    L, H = FEUILLE; l = []; nx, bord = 14, []
    for os, (a, b) in enumerate(((PLIS[1], PLIS[0]), (PLIS[0], H/2), (-H/2, PLIS[1]))):
        x, y = np.linspace(-L/2, L/2, nx+1), np.linspace(a, b, 7); X, Y = np.meshgrid(x, y); u = (Y-a)/(b-a)
        Z = .9*np.sin(X/L*3.1+.4)*np.sin(np.pi*u)+.5*np.sin(X/L*7+os*2)*np.sin(np.pi*u)      # le papier a gardé sa vie
        if os == 1: X = X+.6*np.sin(Y*.35)*(np.abs(X) > L/2-1)
        g = np.stack([X, Y, Z], -1); p, t = grille(g, False)
        if normales_faces(Forme(p, t, PAPIER))[:, 2].sum() < 0: t = t[:, ::-1]
        l += [Forme(p+[0, 0, .1], t, PAPIER, 200, axe=(0, 1, 0), angle=60).os(os), Forme(p-[0, 0, .1], t[:, ::-1], PAPIER, 201, axe=(0, 1, 0), ton=(214, 202, 172), angle=60).os(os)]
        c = np.r_[np.arange(nx+1), (np.arange(1, 7)*(nx+1)+nx), (6*(nx+1)+np.arange(nx-1, -1, -1)), np.arange(5, 0, -1)*(nx+1)]
        g = np.stack([p[c]-[0, 0, .1], p[c]+[0, 0, .1]]); l.append(Forme(*grille(g), PAPIER, 202, angle=20).os(os))
    return reunir(l)


def remontoir():
    """Clé d'horloge en laiton : ailes percées tenues par les doigts, carré vers -z."""
    l = []
    for s in (-1, 1):
        th = np.linspace(0, 2*np.pi, 37); c = np.stack([s*(12+8.5*np.cos(th)), 1.5+7.4*np.sin(th), 0*th], 1); l.append(balayage(c, 2.1, 1.7, LAITON, 12, haut=(0, 0, 1), bouts=(False, False), partie=90))
    l.append(tour([(0, -9), (3.4, -9), (4.6, -7), (5.2, 0), (5.2, 6), (6.4, 7.4), (6.4, 9.6), (4.8, 11), (4.6, 38), (5.2, 39), (5.2, 44), (4.6, 45), (2.6, 45), (2.4, 38), (0, 38)], LAITON, (0, 0, -1), n=28, r=[0, 1, 1, 1, 1, .4, .4, .5, .4, .4, .4, .4, .3, 0, 0], partie=91))
    return reunir(l)
