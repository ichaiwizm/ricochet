"""Murs, sols, plafonds, menuiseries, toit : tout ce qui tient à la maison."""
from math import cos, pi, sin, sqrt, tau
from random import Random
import numpy as np
from forge import A, bruit, grille, rot, unite, rgb
from matieres import *
from plan import (ARCHES, BAIES, COUR, FENETRES, FOND, GIRON, H, MARCHE, MARCHES_NUES, N_MARCHES, PIECES, PORTE, Y_MARCHES, marche)

ANGLES = {'s': 0, 'e': 90, 'n': 180, 'o': -90}
Z = A([0, 0, 1.])


def plafond_escalier(y):
    """Dessous de la rampe au-dessus de l'escalier."""
    return np.where(A(y) < 1.9, 2.3, 2.3-(A(y)-1.9)*(2.46/3.15))


def voute(x):
    """Berceau de la cave, d'est en ouest."""
    t = np.clip((A(x)-17.7)/2.1, -1, 1)
    return FOND+1.35+1.05*np.sqrt(np.maximum(0, 1-t*t))


class Mur:
    """Une face de mur : x le long, y vers la pièce, z en haut."""
    def __init__(self, b, cote, dehors=False):
        x0, y0, x1, y1 = b
        self.cote, self.b = cote, b
        o, L, a = {'s': ((x0, y0), x1-x0, 0), 'e': ((x1, y0), y1-y0, 90),
                   'n': ((x1, y1), x1-x0, 180), 'o': ((x0, y1), y1-y0, -90)}[cote]
        if dehors:
            o = {'s': (x1, y0), 'e': (x1, y1), 'n': (x0, y1), 'o': (x0, y0)}[cote]
            a += 180
        self.o, self.L, self.a = A([*o, 0.]), L, a
        self.R = rot(a)

    def local(self, x, y):
        return (self.R.T @ (A([x, y, 0.])-self.o))[:2]

    def trous(self, ep=.55):
        t = []
        for k, r in [*((k, (*r, 0., PORTE[1])) for k, r in BAIES.items()),
                     *((k, (*r[:4], 0. if k != 'arche-cave' else FOND, r[4])) for k, r in ARCHES.items()),
                     *((k, fenetre(k)) for k in FENETRES)]:
            c = A([self.local(r[0], r[1]), self.local(r[2], r[3])])
            a, b = c.min(0), c.max(0)
            if a[1] < .06 and b[1] > -.06 and a[0] > -.01 and b[0] < self.L+.01:
                t.append((k, a[0], b[0], r[4], r[5]))
        if self.cote == 'o' and self.b == PIECES['salon'][0]:       # le foyer de la cheminée
            a, b = sorted((self.local(0, 2.4)[0], self.local(0, 3.4)[0]))
            t.append(('foyer', a, b, 0., .92))
        return t


def fenetre(k):
    piece, cote, c, l, z0, z1 = FENETRES[k]
    x0, y0, x1, y1 = PIECES[piece][0]
    b = {'s': (c-l/2, y0-.5, c+l/2, y0), 'n': (c-l/2, y1, c+l/2, y1+.5), 'e': (x1, c-l/2, x1+.5, c+l/2)}[cote]
    return (*b, z0, z1)


# ---- reliefs : (hauteur, valeur) pour des points (u, v)
def enduit(p, graine=3):
    return .0035*bruit(p, .28, graine)+.0014*bruit(p, .07, graine+1), 1+.05*bruit(p, .5, graine)


def pan(f, mur, z0, z1, mat, trous=(), pas=.3, u_=(), v_=(), motif=None, relief=None, borne=None, usure=True, u0=0., u1=None, piece=None):
    u1 = mur.L if u1 is None else u1
    pu, pv = pas if isinstance(pas, tuple) else (pas, pas)
    us = np.unique(np.round(np.r_[np.linspace(u0, u1, max(2, int((u1-u0)/pu)+2)), [x for x in u_ if u0 < x < u1],
                                  [np.clip(x, u0, u1) for t in trous for x in t[1:3]]], 4))
    vs = np.unique(np.round(np.r_[np.linspace(z0, z1, max(2, int((z1-z0)/pv)+2)), [x for x in v_ if z0 < x < z1],
                                  [np.clip(x, z0, z1) for t in trous for x in t[3:5]]], 4))
    us, vs = us[np.r_[True, np.diff(us) > .0015]], vs[np.r_[True, np.diff(vs) > .0015]]
    n, m = len(us), len(vs)
    uu, vv = np.meshgrid(us, vs)
    p2 = np.column_stack((uu.ravel(), vv.ravel()))
    y, t = np.zeros(len(p2)), np.ones(len(p2))
    if relief:
        y, t = relief(p2)
        d = np.minimum.reduce([p2[:, 0]-u0, u1-p2[:, 0], p2[:, 1]-z0, z1-p2[:, 1]])
        for _, a, b, c, e in trous:
            hors = np.hypot(np.maximum.reduce([a-p2[:, 0], p2[:, 0]-b, 0*d]), np.maximum.reduce([c-p2[:, 1], p2[:, 1]-e, 0*d]))
            d = np.minimum(d, hors)
        y = y*np.clip(d/.05, 0, 1)
    if usure:
        t = t*(1+.035*bruit(p2, .7, 5)+.02*bruit(p2, .16, 6))*(1-.13*np.exp(-np.maximum(0, p2[:, 1]-z0)/.12)-.07*np.exp(-np.maximum(0, z1-p2[:, 1])/.1)
                                                             - .08*np.exp(-np.minimum(p2[:, 0]-u0, u1-p2[:, 0])/.09))
    fa = grille(n, m)
    c = p2[fa].reshape(-1, 6)
    k = len(fa)//2
    cu, cv = (p2[fa[:k, 0]]+p2[fa[:k, 2]]).T/2
    garde = np.ones(k, bool)
    for _, a, b, z, e in trous:
        garde &= ~((cu > a) & (cu < b) & (cv > z) & (cv < e))
    p = np.column_stack((p2[:, 0], y, p2[:, 1]))
    quad = np.column_stack((fa[:k, 0], fa[:k, 1], fa[:k, 2], fa[k:, 2]))[garde]
    cu, cv = cu[garde], cv[garde]
    coul = rgb(mat.ton)*t[quad.ravel()][:, None]
    if motif is not None:
        mult = np.repeat(motif(cu, cv), 4, axis=0)
        coul = coul*(mult[:, None] if mult.ndim == 1 else mult)
    q = p[quad.ravel()]
    if borne is not None:
        w = q @ mur.R.T+mur.o
        q[:, 2] = np.minimum(q[:, 2], borne(w))
    i = np.arange(len(quad))*4
    ff = np.concatenate((np.stack((i, i+1, i+2), 1), np.stack((i, i+2, i+3), 1)))[:, ::-1]
    with f.repere(mur.o, z=mur.a):
        f.ajouter(q, ff, mat.lie(), 60 if relief else 5, teinte=coul, piece=piece)


# ---- papiers peints
def rayures(largeurs, tons):
    bords = np.cumsum(largeurs)
    T = bords[-1]
    tons = A(tons)

    def lignes(L):
        return [i*T+b for i in range(int(L/T)+1) for b in bords]

    def motif(u, v):
        return tons[np.searchsorted(bords, (u % T)-1e-9).clip(0, len(tons)-1)]
    return lignes, motif


def fleurs(f, mur, z0, z1, trous, pas, genre, mats):
    """Un semis imprimé, posé à un demi-millimètre du mur."""
    P, F, C = [], [], []
    nu, nv = int(mur.L/pas), int((z1-z0)/pas*1.15)
    for j in range(nv):
        for i in range(nu):
            u = (i+.5+.5*(j % 2))*mur.L/nu
            v = z0+(j+.6)*(z1-z0)/nv
            if u > mur.L-.06 or any(a-.07 < u < b+.07 and c-.07 < v < d+.07 for _, a, b, c, d in trous):
                continue
            s = pas*.2
            if genre == 'fleur':
                petales = [(0, 0, 0, .012)]
                for k in range(5):
                    a = k*tau/5+.3*i
                    q = [(0, 0), (.45*s, .25*s), (.95*s, 0), (.45*s, -.25*s)]
                    petales.append([(u+x*cos(a)-y*sin(a), v+x*sin(a)+y*cos(a)) for x, y in q])
                petales = petales[1:]
                tige = [(u-.003, v-1.9*s), (u+.003, v-1.9*s), (u+.004, v-.5*s), (u-.002, v-.5*s)]
                fe = [(u, v-1.5*s), (u+.6*s, v-1.2*s), (u+.95*s, v-.7*s), (u+.35*s, v-1.05*s)]
                fg = [(u, v-1.4*s), (u-.35*s, v-.95*s), (u-.95*s, v-.6*s), (u-.6*s, v-1.1*s)]
                formes = [(q, 0) for q in petales]+[(q, 1) for q in (tige, fe, fg)]
            else:
                a, b = .85*s, 1.7*s
                e = .16*s
                formes = []
                for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
                    formes.append(([(u+sx*a, v), (u, v+sy*b), (u, v+sy*(b-2.2*e)), (u+sx*(a-1.3*e), v)], 0))
                formes.append(([(u-.3*s, v), (u, v-.55*s), (u+.3*s, v), (u, v+.55*s)], 1))
            for q, c in formes:
                k = len(P)
                P += [(x, .0006, y) for x, y in q]
                s2 = sum(q[a][0]*q[(a+1) % 4][1]-q[(a+1) % 4][0]*q[a][1] for a in range(4))
                F += [(k, k+2, k+1), (k, k+3, k+2)] if s2 > 0 else [(k, k+1, k+2), (k, k+2, k+3)]
                C += [rgb(mats[c].ton)]*4
    if P:
        with f.repere(mur.o, z=mur.a):
            f.ajouter(P, F, mats[0].lie(), 5, teinte=A(C))


# ---- moulures autour d'une pièce
PLINTHE = [(0, 0), (.018, 0), (.018, .085), (.012, .1), (.013, .108), (.006, .12), (0, .12)]
PLINTHE_HAUTE = [(0, 0), (.02, 0), (.02, .13), (.024, .135), (.024, .143), (.014, .152), (.012, .165), (.005, .18), (0, .18)]
CIMAISE = [(0, 0), (.012, .004), (.016, .02), (.03, .03), (.034, .042), (.026, .05), (.01, .056), (0, .06)]
CORNICHE = [(0, 0), (.012, 0), (.014, .018), (.022, .022), (.03, .045), (.048, .062), (.07, .07), (.076, .08), (.09, .082), (.09, .1), (0, .1)]
CHAMBRANLE = [(.0, 0), (.0, .02), (.07, .02), (.085, .034), (.095, .034), (.095, 0)]


def tour_de_piece(f, b, profil, z, mat, coupe=None, marge=.085):
    """Une moulure sur les quatre murs, interrompue devant chaque trou que `coupe` retient."""
    x0, y0, x1, y1 = b
    coins, d = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], 0.
    trous, cum = [], []
    for c in 'seno':
        m = Mur(b, c)
        cum.append(d)
        for t in m.trous():
            if coupe and coupe(t):
                trous.append((d+t[1]-marge, d+t[2]+marge))
        d += m.L
    T = d

    def point(s):
        s %= T
        i = max(k for k in range(4) if cum[k] <= s+1e-9)
        m = Mur(b, 'seno'[i])
        return m.o+m.R @ A([s-cum[i], 0, 0])
    if not trous:
        f.moulure(profil, [(*c, z) for c in coins], mat, ferme=True)
        return
    trous.sort()
    for i, (_, fin) in enumerate(trous):
        suiv = trous[(i+1) % len(trous)][0]+(T if i+1 == len(trous) else 0)
        if suiv-fin < .02:
            continue
        s = [fin]+[c+k*T for k in (0, 1) for c in cum if fin+1e-4 < c+k*T < suiv-1e-4]+[suiv]
        f.moulure(profil, [point(v)+Z*z for v in s], mat)


def porte_baie(f, x0, y0, x1, y1, h, mat, casing=(1, 1), z0=0.):
    """Habillage d'une baie : joues, linteau, chambranle des deux côtés, seuil."""
    lx = (x1-x0) > (y1-y0) if max(x1-x0, y1-y0) > .6 else x1-x0 > y1-y0
    if abs((x1-x0)-PORTE[0]) < .02 or abs((x1-x0)-.96) < .02:
        lx = True
    if abs((y1-y0)-PORTE[0]) < .02:
        lx = False
    L, e = (x1-x0, y1-y0) if lx else (y1-y0, x1-x0)
    with f.repere(((x0+x1)/2, (y0+y1)/2, z0), z=0 if lx else 90):
        for s in (-1, 1):
            f.bloc(s*L/2, s*(L/2+.03), -e/2+.001, e/2-.001, 0, h+.03, mat, .001)
            f.bloc(s*(L/2-.012), s*L/2, -.016, .016, 0, h, mat, .002)
            f.bloc(s*(L/2-.017), s*(L/2-.012), -.012, .012, .02, h-.02, FEUTRE, .002)
        f.bloc(-L/2, L/2, -e/2+.001, e/2-.001, h, h+.03, mat, .001)
        f.bloc(-L/2+.012, L/2-.012, -.016, .016, h-.012, h, mat, .002)
        for s in (-1, 1):
            if casing[(s+1)//2]:
                f.moulure(CHAMBRANLE, [(s*L/2, s*e/2, 0), (s*L/2, s*e/2, h), (s*-L/2, s*e/2, h), (s*-L/2, s*e/2, 0)], mat, normale=(0, s, 0))
                for t in (-1, 1):
                    f.bloc(t*(L/2-.002), t*(L/2+.1), s*e/2, s*(e/2+.038), 0, .15, mat, .003)


def croisee(L, k, rideau, L_mur=None):
    """La fenêtre complète d'une baie : tableau, châssis, vitres, persiennes closes, rideaux."""
    piece, cote, c, l, z0, z1 = FENETRES[k]
    x0, y0, x1, y1, _, _ = fenetre(k)
    f = L.forme('fenetres', k, 'Fenêtre '+k)
    a = ANGLES[cote]
    o = {'s': (c, y1), 'n': (c, y0), 'e': (x0, c)}[cote]
    h = z1-z0
    with f.repere((*o, z0), z=a):       # y vers la pièce, la baie s'enfonce vers -y
        for s in (-1, 1):
            f.bloc(s*l/2, s*(l/2+.03), -.5, 0, -.03, h+.03, PLAT, 0)
        f.bloc(-l/2, l/2, -.5, 0, h, h+.03, PLAT, 0)
        f.bloc(-l/2, l/2, -.5, 0, -.05, -.02, TAILLE, 0)
        f.bloc(-l/2-.07, l/2+.07, -.27, .055, -.022, .006, CHENE, .004)
        f.bloc(-l/2-.05, l/2+.05, -.585, -.33, -.06, .0, TAILLE, .008)
        # dormant et vantaux
        for s in (-1, 1):
            f.bloc(s*l/2, s*(l/2-.045), -.33, -.27, .006, h, PEINT, .003)
        f.bloc(-l/2, l/2, -.33, -.27, h-.045, h, PEINT, .003)
        f.bloc(-l/2, l/2, -.34, -.262, .006, .05, PEINT, .004)
        n = 2 if l > .8 else 1
        w = (l-.09)/n
        for i in range(n):
            u = -l/2+.045+w*(i+.5)
            b0, b1 = .05, h-.047
            for s in (-1, 1):
                f.bloc(u+s*(w/2-.002), u+s*(w/2-.048), -.305, -.262, b0, b1, PEINT, .004)
            for z, e in ((b0+.035, .07), (b1-.024, .048)):
                f.bloc(u-w/2+.04, u+w/2-.04, -.303, -.264, z-e/2, z+e/2, PEINT, .004)
            q = 3 if h > .9 else 2
            for j in range(1, q):
                z = b0+.07+(b1-b0-.118)*j/q
                f.bloc(u-w/2+.04, u+w/2-.04, -.3, -.268, z-.011, z+.011, PEINT, .004)
            v = A([(u-w/2+.045, -.286, b0+.06), (u+w/2-.045, -.286, b0+.06), (u+w/2-.045, -.286, b1-.04), (u-w/2+.045, -.286, b1-.04)])
            f.ajouter(v, [[0, 2, 1], [0, 3, 2]], VITRE)
        # crémone et poignée
        f.cyl((0 if n == 2 else w/2-.02, -.25, .08), (0 if n == 2 else w/2-.02, -.25, h-.07), .006, FONTE, 8)
        f.boite((0 if n == 2 else w/2-.02, -.25, h*.42), (.03, .024, .09), FONTE, .006)
        f.cyl((0 if n == 2 else w/2-.02, -.24, h*.42), (0 if n == 2 else w/2-.02, -.2, h*.42), .007, FONTE, 8)
        f.boule((0 if n == 2 else w/2-.02, -.19, h*.42), (.024, .015, .017), FONTE, 12, 8)
        # persiennes
        for s in (-1, 1):
            u0, u1 = (0.004, l/2-.004)
            for t in (u0+.03, u1-.03):
                f.bloc(s*(t-.03), s*(t+.03), -.49, -.455, .004, h-.004, VOLET, .003)
            for z in (.045, h*.5, h-.045):
                f.bloc(s*(u0+.055), s*(u1-.055), -.488, -.457, z-.04, z+.04, VOLET, .003)
            for zz0, zz1 in ((.09, h*.5-.045), (h*.5+.045, h-.09)):
                m = max(2, int((zz1-zz0)/.045))
                for i in range(m):
                    z = zz0+(zz1-zz0)*(i+.5)/m
                    with f.repere((s*(u0+u1)/2, -.472, z), x=38):
                        f.boite((0, 0, 0), (u1-u0-.105, .042, .007), VOLET, 0)
        f.bloc(-.02, .02, -.455, -.445, h*.3, h*.7, FONTE, .003)
        f.bloc(-l*.28, l*.28, -.45, -.44, h*.48, h*.52, FONTE, .003)
        if rideau:
            tringle(f, l, h, rideau)
    return f


def etoffe(f, x0, x1, z0, z1, mat, plis=6, ampl=.035, graine=0, y=0., pas=.045, serre=0., ep=.003):
    """Un pan qui tombe : plis serrés en haut, ouverts en bas."""
    n = int(plis*7)+1
    m = max(6, int((z1-z0)/pas/2))
    t, s = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m))
    d = 1-s                                     # 0 en haut
    ph = plis*tau*t+1.1*bruit(np.column_stack((t.ravel()*2, d.ravel()*1.2)), .5, graine).reshape(t.shape)
    x = x0+(x1-x0)*t
    if serre:                                   # retenu par une embrasse
        k = np.exp(-((d-.6)/.16)**2)*serre+.35*serre*np.clip((d-.6)/.4, 0, 1)
        x = x*(1-k)+x0*k
    yy = y+ampl*(.55+.6*d)*np.sin(ph)+.25*ampl*np.sin(2.3*ph+graine)
    z = z0+(z1-z0)*s+.004*np.sin(ph)*(d > .97)
    f.nappe(np.stack((x, yy, z), -1), mat, ep=ep, pli=80, teinte=1+.05*bruit(np.column_stack((x.ravel(), z.ravel())), .25, graine))


def tringle(f, l, h, mat, z=.13):
    f.cyl((-l/2-.22, .09, h+z), (l/2+.22, .09, h+z), .011, LAITON, 12)
    for s in (-1, 1):
        f.boule((s*(l/2+.235), .09, h+z), .021, LAITON, 12, 8)
        f.boite((s*(l/2+.13), .045, h+z), (.016, .09, .02), LAITON, .003)
        for i in range(7):
            u = s*(l/2+.18-.055*i)
            f.anneau((u, .09, h+z-.006), .017, .0025, LAITON, 12, 5, axe=(1, .2*s, 0))
        etoffe(f, s*(l/2+.2), s*(l/2-.2), -.62, h+z-.02, mat, 5, .03, graine=3+s, y=.09, serre=.35)


# ---- pièces
def sols(L):
    f = L.forme('sols', 'assise', 'Dalle sous la maison')
    f.bloc(-.46, 15.46, -.46, 9.86, -.5, -.03, CIMENT, 0)
    for nom, sens, larg, long, g in (('salon', 'x', .115, 1.35, 11), ('couloir', 'x', .1, 1.2, 12), ('bureau', 'y', .1, 1.1, 13), ('chambre', 'y', .125, 1.5, 14)):
        f = L.forme('sols', 'parquet-'+nom, 'Parquet du '+nom)
        x0, y0, x1, y1 = PIECES[nom][0]
        f.planches(x0-.01, x1+.01, y0-.01, y1+.01, 0, .025, PARQUET, larg, long, sens, .003, .0022, g)
        r = Random(g)
        for _ in range(int((x1-x0)*(y1-y0)*5)):
            x, y = r.uniform(x0, x1), r.uniform(y0, y1)
            f.cyl((x, y, -.001), (x, y, .0013), .0028, ROUILLE, 6, bi=0)
    # seuils de chêne et bas des baies
    f = L.forme('sols', 'seuils', 'Seuils des portes')
    for k, (x0, y0, x1, y1) in BAIES.items():
        f.bloc(x0-.02, x1+.02, y0-.02, y1+.02, -.03, .006, CHENE if k not in ('porte-entree', 'porte-cave') else TAILLE, .005)
    x0, y0, x1, y1, _ = ARCHES['arche-couloir']
    f.bloc(x0-.02, x1+.02, y0-.02, y1+.02, -.03, .006, CHENE, .005)
    # tomettes de la cuisine
    f = L.forme('sols', 'tomettes', 'Tomettes de la cuisine')
    x0, y0, x1, y1 = PIECES['cuisine'][0]
    carreaux_hexa(f, x0, y0, x1, y1, .088, TOMETTE)
    f.bloc(x0, x1, y0, y1, -.03, -.004, CIMENT, 0)
    # carreaux de ciment de l'entrée, damier fin de la salle de bain, atelier
    f = L.forme('sols', 'carreaux-entree', 'Carreaux de ciment')
    x0, y0, x1, y1 = PIECES['entree'][0]
    carreaux_motif(f, x0, y0, x1, y1, .2)
    f = L.forme('sols', 'carreaux-bain', 'Damier de la salle de bain')
    x0, y0, x1, y1 = PIECES['salle-de-bain'][0]
    n, m = round((x1-x0)/.1), round((y1-y0)/.1)
    a, b = (x1-x0)/n, (y1-y0)/m
    for i in range(n):
        for j in range(m):
            dalle(f, x0+i*a, y0+j*b, a, b, FAIENCE if (i+j) % 2 else Mat('4d5358', PIERRE, 50, .08), f.r)
    f.bloc(x0, x1, y0, y1, -.03, -.004, CIMENT, 0)
    f = L.forme('sols', 'chape-atelier', 'Chape fissurée')
    x0, y0, x1, y1 = PIECES['atelier'][0]
    terrain_plat(f, x0, y0, x1, y1, 0., CIMENT, .1, .004, 21, fissures=True)
    f = L.forme('sols', 'terre-cave', 'Terre battue')
    terrain_plat(f, 15.4, 4.4, 19.9, 9.3, FOND, TERRE_, .085, .012, 22)


def dalle(f, x, y, a, b, mat, r, j=.0018):
    dz = r.uniform(-.0008, .0008)
    e = .0025
    p = [(x+j, y+j, -.004), (x+a-j, y+j, -.004), (x+a-j, y+b-j, -.004), (x+j, y+b-j, -.004),
         (x+j+e, y+j+e, dz), (x+a-j-e, y+j+e, dz), (x+a-j-e, y+b-j-e, dz), (x+j+e, y+b-j-e, dz)]
    f.ajouter(p, [[4, 5, 6], [4, 6, 7], *[t for i in range(4) for t in ([i, (i+1) % 4, 4+(i+1) % 4], [i, 4+(i+1) % 4, 4+i])]], mat, 20)


def carreaux_hexa(f, x0, y0, x1, y1, r, mat):
    dx, dy = r*sqrt(3), r*1.5
    ang = np.arange(6)*tau/6+tau/12
    hexa = np.column_stack((np.cos(ang), np.sin(ang)))
    j = 0
    while y0+j*dy < y1+r:
        i = 0
        while x0+i*dx < x1+dx:
            c = A([x0+(i+.5*(j % 2))*dx, y0+j*dy])
            haut = np.clip(c+hexa*(r-.0065), (x0, y0), (x1, y1))
            bas = np.clip(c+hexa*(r-.003), (x0, y0), (x1, y1))
            use = 1-.14*np.exp(-((c[0]-5.2)**2+(c[1]-7)**2)/1.5)-.1*np.exp(-((c[0]-2.4)**2+(c[1]-8.4)**2)/.6)
            dz = f.r.uniform(-.0012, .0012)
            p = np.vstack((np.column_stack((haut, np.full(6, dz))), np.column_stack((bas, np.full(6, -.005)))))
            fa = [[0, k, k+1] for k in range(1, 5)]+[t for k in range(6) for t in ([6+k, 6+(k+1) % 6, (k+1) % 6], [6+k, (k+1) % 6, k])]
            f.ajouter(p, fa, mat*use, 25)
            i += 1
        j += 1


def carreaux_motif(f, x0, y0, x1, y1, pas):
    clair, gris, noir = Mat('cbc3ae', PIERRE, 60, .04), Mat('8b6f62', PIERRE, 60, .05), Mat('34363b', PIERRE, 60, .05)
    n, m = round((x1-x0)/pas), round((y1-y0)/pas)
    a, b = (x1-x0)/n, (y1-y0)/m
    for i in range(n):
        for j in range(m):
            x, y = x0+i*a, y0+j*b
            if i in (0, n-1) or j in (0, m-1):
                dalle(f, x, y, a, b, noir, f.r)
                continue
            dalle(f, x, y, a, b, clair, f.r)
            c = A([x+a/2, y+b/2])
            z = .0012
            r = a*.36
            for k in range(4):
                t = k*pi/2
                u, v = A([cos(t), sin(t)]), A([-sin(t), cos(t)])
                q = [c+u*.012, c+u*r*.55+v*r*.3, c+u*r, c+u*r*.55-v*r*.3]
                f.ajouter([(*w, z) for w in q], [[0, 2, 1], [0, 3, 2]], noir if (i+j) % 2 else gris, 5)
                w = A([x+a/2, y+b/2])+(u+v)*a*.5
                q = [w-(u+v)*.004, w-u*.052-v*.004, w-v*.052-u*.004]
                f.ajouter([(*s, z) for s in q], [[0, 1, 2]], gris, 5)
    f.bloc(x0, x1, y0, y1, -.03, -.004, CIMENT, 0)


def terrain_plat(f, x0, y0, x1, y1, z, mat, pas, h, graine, fissures=False):
    n, m = int((x1-x0)/pas)+1, int((y1-y0)/pas)+1
    xx, yy = np.meshgrid(np.linspace(x0, x1, n), np.linspace(y0, y1, m))
    p = np.column_stack((xx.ravel(), yy.ravel()))
    zz = z-h+h*(bruit(p, .6, graine)*.6+bruit(p, .14, graine+1)*.4)
    t = 1+.1*bruit(p, .8, graine+2)+.07*bruit(p, .17, graine+3)
    f.nappe(np.stack((xx, yy, zz.reshape(xx.shape)), -1), mat, pli=60, teinte=t)
    if fissures:
        for x, y, a in ((x0+.4, y0+2.9, -.2), (x1-1.2, y0+1.4, 1.2)):
            q = []
            for i in range(14):
                q.append((x, y))
                a += f.r.uniform(-.5, .5)
                x, y = min(x1-.02, x+.13*cos(a)), y+.13*sin(a)
            q = A(q)
            w = np.column_stack((-(np.gradient(q[:, 1])), np.gradient(q[:, 0])))
            w = unite(w)*np.linspace(.004, .001, len(q))[:, None]
            v = np.stack((np.column_stack((q-w, np.full(len(q), .0015))), np.column_stack((q+w, np.full(len(q), .0015)))), 0)
            f.nappe(v[::-1], NOIR, pli=5)


def plafonds(L):
    trappe = (9.9, 4.45, 10.6, 5.11)
    f = L.forme('plafonds', 'plancher-haut', 'Dalle au-dessus des plafonds')
    x0, y0, x1, y1 = trappe
    for b in ((-.5, x0, -.5, 9.9), (x1, 15.5, -.5, 9.9), (x0, x1, -.5, y0), (x0, x1, y1, 9.9)):
        f.bloc(*b, H+.012, H+.14, BRUT, 0)
    # conduit noir de la trappe
    for b in ((x0-.02, x0, y0, y1), (x1, x1+.02, y0, y1), (x0, x1, y0-.02, y0), (x0, x1, y1, y1+.02)):
        f.bloc(*b, H-.0, H+.62, NOIR, 0)
    f.bloc(x0, x1, y0, y1, H+.6, H+.62, NOIR, 0)
    f = L.forme('plafonds', 'plafonds', 'Plafonds')
    for nom in ('entree', 'couloir', 'cuisine', 'salon', 'bureau', 'chambre', 'salle-de-bain', 'atelier'):
        a, b, c, d = PIECES[nom][0]
        if nom == 'atelier':
            f.planches(a, c, b, d, H+.02, .02, BRUT*.85, .14, 1.7, 'x', .004, .002, 5)
            continue
        xs, ys = np.linspace(a, c, int((c-a)/.22)+2), np.linspace(b, d, int((d-b)/.22)+2)
        if nom == 'couloir':
            xs, ys = np.unique(np.r_[xs, x0, x1]), np.unique(np.r_[ys, y0, y1])
        xx, yy = np.meshgrid(xs, ys)
        p = np.column_stack((xx.ravel(), yy.ravel()))
        bord = np.minimum.reduce([p[:, 0]-a, c-p[:, 0], p[:, 1]-b, d-p[:, 1]])
        zz = H+.0028*bruit(p, .5, 9)*np.clip(bord/.2, 0, 1)
        t = 1+.04*bruit(p, .9, 7)-.1*np.exp(-bord/.12)
        tache = {'cuisine': (3.35, 8.7, .7), 'couloir': (8.05, 5.3, .35), 'salon': (.4, 2.9, .5), 'salle-de-bain': (8.3, 9.2, .6), 'chambre': (14.6, 6., .6)}.get(nom)
        if tache:
            r = np.hypot(p[:, 0]-tache[0], p[:, 1]-tache[1])/tache[2]
            t -= .2*np.exp(-r*r)
        fa = grille(len(xs), len(ys))[:, ::-1]
        if nom == 'couloir':
            cc = p[fa].mean(1)
            fa = fa[~((cc[:, 0] > x0) & (cc[:, 0] < x1) & (cc[:, 1] > y0) & (cc[:, 1] < y1))]
        f.ajouter(np.column_stack((p, zz)), fa, PLAT.lie(), 60, teinte=t)
    # poutres et solives
    f = L.forme('plafonds', 'poutres', 'Poutres')
    r = Random(8)

    def poutre(a, b, l, h):
        a, b = A(a, float), A(b, float)
        n = 14
        t = np.linspace(0, 1, n)
        c = a+(b-a)*t[:, None]
        u = unite(b-a)
        v = np.cross(Z, u)
        sec = A([(-1, 0), (-1, -.88), (-.86, -1), (.86, -1), (1, -.88), (1, 0)])*(l/2, h)
        q = c[:, None]+sec[None, :, :1]*v+sec[None, :, 1:]*Z
        q = q.reshape(-1, 3)
        q += .0035*np.column_stack([bruit(q, .22, k+r.randrange(99)) for k in range(3)])
        fa = grille(6, n)
        f.ajouter(q, fa, POUTRE, 30, teinte=1+.12*bruit(q*(1, 4, 4) if abs(u[0]) > .5 else q*(4, 1, 4), .3, 3))
    for x in (.95, 2.3, 3.65, 4.95):
        poutre((x, 0, H+.005), (x, 5.45, H+.005), .16, .13)
    for x in (.7, 2.1, 3.5, 4.9, 6.3):
        poutre((x, 5.57, H+.005), (x, 9.4, H+.005), .15, .125)
    for y in (.65, 1.45, 2.25, 3.05, 3.75):
        poutre((11.52, y, H+.005), (15, y, H+.005), .075, .12)
    # cadre de la trappe et rosaces
    f = L.forme('plafonds', 'cadre-trappe', 'Cadre de la trappe')
    x0, y0, x1, y1 = trappe
    f.moulure([(0, 0), (0, .02), (-.06, .02), (-.07, .012), (-.075, 0)], [(x0, y0, H), (x0, y1, H), (x1, y1, H), (x1, y0, H)], PEINT, normale=(0, 0, -1), ferme=True)
    loquets(f, trappe)
    f = L.forme('plafonds', 'corniches', 'Corniches et rosaces')
    for nom in ('entree', 'couloir', 'bureau', 'chambre'):
        tour_de_piece(f, PIECES[nom][0], CORNICHE, H-.1, PLAT*.97)
    for x, y in ((6.9, 2.), (12.2, 7.2)):
        f.tour([(0, H), (.22, H), (.22, H-.012), (.2, H-.02), (.17, H-.014), (.15, H-.022), (.1, H-.026), (.06, H-.036), (0, H-.038)][::-1], PLAT*.97, 40, (x, y, 0))
        for k in range(16):
            a = k*tau/16
            f.boule((x+.125*cos(a), y+.125*sin(a), H-.026), (.017, .017, .009), PLAT*.97, 8, 6)


def loquets(f, t):
    """Six verrous neufs vissés autour d'une vieille trappe : ils la tiennent fermée depuis la maison."""
    x0, y0, x1, y1 = t
    postes = [(x0+.16, y0, -90), (x1-.16, y0, -90), (x0+.16, y1, 90), (x1-.16, y1, 90), (x1, (y0+y1)/2-.14, 0), (x1, (y0+y1)/2+.14, 0)]
    neuf = Mat('a9adb0', METAL, 80, .04)
    for i, (x, y, a) in enumerate(postes):
        d = {-90: (0, -.078), 90: (0, .078), 0: (.078, 0)}[a]
        with f.repere((x+d[0], y+d[1], H-.003), z=a):
            f.boite((.035, 0, -.007), (.06, .046, .014), neuf, .0008)
            for u in (.016, .054):
                for v in (-.016, .016):
                    f.boule((u, v, -.0145), (.0035, .0035, .0022), LAITON, 8, 6)
            for u in (.016, .035, .054):
                f.boite((u, 0, -.021), (.008, .022, .015), neuf, .003)
            f.cyl((-.115, 0, -.023), (.06, 0, -.023), .0052, ACIER, 10)
            f.cyl((.045, 0, -.023), (.045, .02, -.035), .0032, ACIER, 8)
            f.boule((.045, .022, -.0365), .0055, ACIER, 10, 8)


def murs(L):
    lig, mot = rayures([.052, .006, .022, .006, .052, .034], [1., .72, 1.06, .72, 1., .84])
    for nom in ('entree', 'couloir', 'cuisine', 'salon', 'bureau', 'chambre', 'salle-de-bain', 'atelier'):
        f = L.forme('murs', nom, 'Murs, '+nom)
        b = PIECES[nom][0]
        for c in 'seno':
            m = Mur(b, c)
            t = m.trous()
            if nom in ('entree', 'couloir'):
                papier = Mat('b9a77f' if nom == 'couloir' else 'a9a58a', PAPIER, 60)
                pan(f, m, 0, .92, PEINT*.93, t, .3)
                pan(f, m, .92, H, papier, t, .35, lig(m.L), motif=mot)
            elif nom == 'salon':
                pan(f, m, 0, .85, Mat('8f8468', PAPIER, 55), t, .3)
                pan(f, m, .85, H, Mat('a79a74', PAPIER, 55), t, .3)
                fleurs(f, m, .95, H-.05, t, .24, 'losange', [Mat('7f744f', PAPIER, 50), Mat('6b3c31', PAPIER, 50)])
            elif nom == 'chambre':
                pan(f, m, 0, H, Mat('c6bda4', PAPIER, 55), t, .3)
                fleurs(f, m, .16, H-.12, t, .2, 'fleur', [Mat('8d5b55', PAPIER, 50), Mat('6f775a', PAPIER, 50)])
            elif nom == 'bureau':
                pan(f, m, 0, H, Mat('8a8a76', PAPIER, 60), t, .3, lig(m.L)[::2], motif=lambda u, v: .97+.06*((u/.17).astype(int) % 2))
            elif nom == 'cuisine':
                pan(f, m, 0, H, MUR_CUISINE, t, .11, relief=enduit)
            elif nom == 'salle-de-bain':
                pan(f, m, 1.5, H, Mat('b9c2b8', PLATRE, 45), t, .2, relief=enduit)
                carrelage_mural(f, m, 0, 1.5, .15, t, FAIENCE)
            else:
                appareil(f, m, 0, H, t, Mat('aaa396', PIERRE, 80), .4, .2, 4, 0., (0., .0015), .012, fond=-.006)
        porte = lambda t: t[3] < .05
        if nom in ('entree', 'couloir'):
            tour_de_piece(f, b, PLINTHE_HAUTE, 0, PEINT, porte)
            tour_de_piece(f, b, CIMAISE, .9, PEINT, porte)
            lambris(f, b, .23, .85)
        elif nom == 'salon':
            tour_de_piece(f, b, PLINTHE_HAUTE, 0, NOYER*1.1, porte)
            tour_de_piece(f, b, CIMAISE, .83, NOYER*1.1, lambda t: t[3] < .9 and t[4] > .9)
        elif nom in ('bureau', 'chambre'):
            tour_de_piece(f, b, PLINTHE, 0, PEINT*.95, porte)
        elif nom == 'cuisine':
            tour_de_piece(f, b, PLINTHE, 0, PEINT_GRIS, porte)
        elif nom == 'salle-de-bain':
            tour_de_piece(f, b, [(0, 0), (.012, 0), (.012, .008), (.006, .014), (0, .016)], 1.5, EMAIL_VERT, lambda t: t[3] < 1.51 and t[4] > 1.51, marge=.09)
    f = L.forme('murs', 'chambranles', 'Chambranles')
    for k, b in BAIES.items():
        porte_baie(f, *b, PORTE[1], PEINT if k not in ('porte-cave', 'porte-atelier') else PEINT_GRIS, casing=(0, 1) if k == 'porte-entree' else (1, 1) if k != 'porte-cave' else (0, 1))
    x0, y0, x1, y1, h = ARCHES['arche-couloir']
    porte_baie(f, x0, y0, x1, y1, h, PEINT)


def lambris(f, b, z0, z1):
    """Panneaux moulurés entre la plinthe et la cimaise."""
    for c in 'seno':
        m = Mur(b, c)
        libres, x = [], 0.
        for t in sorted((t for t in m.trous() if t[3] < .9), key=lambda t: t[1]):
            libres.append((x, t[1]-.09))
            x = t[2]+.09
        libres.append((x, m.L))
        with f.repere(m.o, z=m.a):
            for u0, u1 in libres:
                if u1-u0 < .22:
                    continue
                n = max(1, round((u1-u0)/.62))
                w = (u1-u0)/n
                for i in range(n):
                    a, e = u0+i*w+.05, u0+(i+1)*w-.05
                    f.moulure([(0, 0), (.0, .011), (.008, .014), (.014, .008), (.02, .006), (.022, 0)],
                              [(a, 0, z0), (a, 0, z1), (e, 0, z1), (e, 0, z0)], PEINT, normale=(0, 1, 0), ferme=True)


def carrelage_mural(f, m, z0, z1, pas, trous, mat):
    n, k = max(1, round(m.L/pas)), round((z1-z0)/pas)
    a, b = m.L/n, (z1-z0)/k
    r = Random(int(m.L*977))
    with f.repere(m.o, z=m.a):
        for i in range(n):
            for j in range(k):
                u0, u1, v0, v1 = i*a, (i+1)*a, z0+j*b, z0+(j+1)*b
                morceaux = [(u0, u1, v0, v1)]
                for _, x0, x1, t0, t1 in trous:
                    if u1 > x0 and u0 < x1 and v1 > t0 and v0 < t1:
                        morceaux = [q for q in ((u0, min(u1, x0), v0, v1), (max(u0, x1), u1, v0, v1)) if q[1]-q[0] > .01]
                for q in morceaux:
                    e, s = .002, .0012
                    y = .0065+r.uniform(-.0006, .0006)
                    x0, x1, t0, t1 = q[0]+s, q[1]-s, q[2]+s, q[3]-s
                    p = [(x0, 0, t0), (x1, 0, t0), (x1, 0, t1), (x0, 0, t1), (x0+e, y, t0+e), (x1-e, y, t0+e), (x1-e, y, t1-e), (x0+e, y, t1-e)]
                    fa = [[4, 6, 5], [4, 7, 6]]+[t for g in range(4) for t in ([g, 4+(g+1) % 4, (g+1) % 4], [g, 4+g, 4+(g+1) % 4])]
                    f.ajouter(p, fa, mat if j != k-1 else EMAIL_VERT, 30)
    pan(f, m, z0, z1, CIMENT*1.1, trous, .5, usure=False)


def pave(f, dos, face, mat):
    """Une pierre prise dans son mur : quatre coins au mur, quatre coins devant, sans fond."""
    dos, face = A(dos), A(face)
    fa = A([[4, 5, 6], [4, 6, 7]]+[t for g in range(4) for t in ([g, (g+1) % 4, 4+(g+1) % 4], [g, 4+(g+1) % 4, 4+g])])
    if np.cross(face[1]-face[0], face[2]-face[0]) @ (face.mean(0)-dos.mean(0)) < 0:
        fa = fa[:, ::-1]
    f.ajouter(np.vstack((dos, face)), fa, mat, 25)


def appareil(f, m, z0, z1, trous, mat, larg, haut, graine, desordre=.3, saillie=(.012, .032), joint=.007, borne=None, fond=0., marge=.0):
    """Un mur monté rang par rang : joints de mortier en retrait, chaque pierre avec son aplomb et sa valeur."""
    r = Random(graine)
    pan(f, m, z0, z1, mat*.55, trous, .3, relief=(lambda p: (np.full(len(p), fond), np.ones(len(p)))) if fond else None, usure=False, borne=borne)
    z, rang = z0, 0
    with f.repere(m.o, z=m.a):
        while z < z1-.02:
            t = min(z1, z+haut*(1+r.uniform(-1, 1)*desordre))
            if z1-t < haut*.4:
                t = z1
            u = -larg*(.5 if rang % 2 else 0)*r.uniform(1-desordre, 1)
            while u < m.L-.01:
                v = u+larg*(1+r.uniform(-1, 1)*desordre*1.3)
                q = [(max(0, u), min(m.L, v), z, t)]
                for _, a, b, c, d in trous:
                    if v > a and u < b and t > c and z < d:
                        q = [x for x in ((q[0][0], min(q[0][1], a), z, t), (max(q[0][0], b), q[0][1], z, t)) if x[1]-x[0] > .03]
                        break
                for x0, x1, a, b in q:
                    if x1-x0 < .02:
                        continue
                    j, g = joint*.5, lambda e: r.uniform(0, e*desordre)
                    c = A([(x0+j+g(.05), a+j+g(.03)), (x1-j-g(.05), a+j+g(.03)), (x1-j-g(.05), b-j-g(.03)), (x0+j+g(.05), b-j-g(.03))])
                    if borne is not None:
                        w = np.column_stack((c[:, 0], 0*c[:, 0], c[:, 1])) @ m.R.T+m.o
                        c[:, 1] = np.minimum(c[:, 1], borne(w)-.004)
                        if min(c[3, 1]-c[0, 1], c[2, 1]-c[1, 1]) < .02:
                            continue
                    s_ = r.uniform(*saillie)
                    y = A([s_+g(.02) for _ in range(4)])
                    k = min(.012, saillie[1])
                    i = c+np.sign(c.mean(0)-c)*k*.7
                    pave(f, np.column_stack((c[:, 0], np.full(4, fond), c[:, 1])), np.column_stack((i[:, 0], y, i[:, 1])), mat*r.uniform(.78, 1.16))
                u = v
            z, rang = t, rang+1


def cave(L):
    f = L.forme('murs', 'escalier', "Cage de l'escalier de la cave")
    b = (15.5, .6, 16.6, 5.05)
    haut = lambda w: plafond_escalier(w[:, 1])+.01
    for c in 'seno':
        m = Mur(b, c)
        t = [x for x in m.trous() if (c == 'o' and x[0] == 'porte-cave') or (c == 'n' and x[0] == 'arche-cave')]
        appareil(f, m, FOND-.05, 2.32, t, MOELLON*1.1, .33, .19, ord(c), borne=haut)
    ys = np.r_[.6, 1.9, np.linspace(1.95, 5.05, 12)]
    xx, yy = np.meshgrid([15.5, 15.9, 16.3, 16.6], ys)
    f.ajouter(np.column_stack((xx.ravel(), yy.ravel(), plafond_escalier(yy.ravel()))), grille(4, len(ys))[:, ::-1], BRUT*.7, 40)
    # marches de pierre, usées au milieu
    f = L.forme('sols', 'marches', 'Marches de pierre')
    f.bloc(15.5, 16.6, .6, Y_MARCHES+.02, -.2, 0, TAILLE*.8, .012)
    for k in range(1, N_MARCHES):
        y0, y1, z = marche(k)
        xs, ys = np.linspace(15.5, 16.6, 12), np.r_[y0-.01, np.linspace(y0+.01, y1+.012, 5), y1+.02, y1+.02]
        xx, yy = np.meshgrid(xs, ys)
        zz = z-.016*np.exp(-((xx-16.05)/.26)**2)*np.clip((yy-y0)/GIRON, 0, 1)
        zz[-2] -= .012
        zz[-1] = z-MARCHE-.02
        p = np.stack((xx, yy, zz), -1)
        f.nappe(p, TAILLE*.75, pli=45, teinte=1+.09*bruit(p.reshape(-1, 3), .12, k))
    # main courante de corde et tapis cloué
    f = L.forme('sols', 'tapis-marches', 'Tapis cloué sur les marches')
    for k in range(0, N_MARCHES):
        if k in MARCHES_NUES:
            continue
        y0, y1, z = marche(k) if k else (.75, Y_MARCHES, 0.)
        n = 16
        xs = np.linspace(15.62, 16.48, n)
        ys = np.r_[np.linspace(y0+.012, y1+.018, 7), y1+.03, y1+.032]
        xx, yy = np.meshgrid(xs, ys)
        zz = z+.011-.014*np.exp(-((xx-16.05)/.26)**2)*np.clip((yy-y0)/GIRON, 0, 1)*(k > 0)+.0025*bruit(np.column_stack((xx.ravel(), yy.ravel())), .09, k).reshape(xx.shape)
        zz[-1] = z-MARCHE*.93
        bande = np.where((np.abs(xx-16.05) > .33) & (np.abs(xx-16.05) < .39), .55, 1.)
        f.nappe(np.stack((xx, yy, zz), -1), LAINE_ROUGE*.8, ep=.007, teinte=bande.ravel())
        f.cyl((15.6, y0+.022, z+.016), (16.5, y0+.022, z+.016), .005, LAITON*.8, 8)
    for i, k in enumerate(MARCHES_NUES):
        y0, y1, z = marche(k)
        for x in (15.66, 15.83, 16.12, 16.4):
            f.cyl((x, y0+.03, z-.002), (x+.002, y0+.034, z+.012), .0015, ROUILLE, 6)
    f = L.forme('murs', 'corde', "Main courante de l'escalier")
    q = [(16.56, y, plafond_escalier(1.)*0+(-(max(0, y-1.6))*MARCHE/GIRON)+.92+.03*sin((y-1)*tau/1.2)) for y in np.linspace(.9, 4.7, 30)]
    f.tube(q, .013, LAINE, 8)
    for y in (1.3, 2.5, 3.7):
        f.anneau((16.565, y, -(max(0, y-1.6))*MARCHE/GIRON+.93), .02, .004, FONTE, 14, 6, axe=(0, 1, 0))
    # cave voûtée
    f = L.forme('murs', 'cave', 'Murs et voûte de la cave')
    b = (15.6, 5.15, 19.8, 9.2)
    for c in 'seno':
        m = Mur(b, c)
        t = [x for x in m.trous() if x[0] == 'arche-cave']
        haut = 1.37 if c in 'eo' else 2.42
        appareil(f, m, FOND-.05, FOND+haut, t, MOELLON, .34, .2, ord(c)+3, borne=lambda w: voute(w[:, 0])+.02)
    # la voûte, brique par brique sur son mortier
    def v(a, y, h):
        return (17.7+(2.1-h)*cos(a), y, FOND+1.35+(1.05-h)*sin(a))
    f.nappe([[v(a, y, 0) for a in np.linspace(pi, 0, 60)] for y in (5.15, 9.2)], BRIQUE*.6, pli=60)
    a = np.linspace(0, pi, 400)
    s = np.r_[0, np.cumsum(np.hypot(np.diff(2.1*np.cos(a)), np.diff(1.05*np.sin(a))))]
    n, r = 68, Random(9)
    for k in range(n):
        a0, a1 = np.interp([(k+.05)*s[-1]/n, (k+.95)*s[-1]/n], s, a)
        y = 5.15-(.1125 if k % 2 else 0)
        while y < 9.19:
            y0, y1, h = max(5.152, y+.004), min(9.198, y+.221), r.uniform(.006, .011)
            if y1-y0 > .02:
                e = (a1-a0)*.04
                pave(f, [v(a0, y0, 0), v(a1, y0, 0), v(a1, y1, 0), v(a0, y1, 0)], [v(a0+e, y0+.003, h), v(a1-e, y0+.003, h), v(a1-e, y1-.003, h), v(a0+e, y1-.003, h)], BRIQUE*r.uniform(.78, 1.12))
            y += .225
    f.bloc(15.45, 15.62, 5.03, 5.17, FOND, FOND+2.4, TAILLE*.8, .01)
    f.bloc(16.48, 16.68, 5.03, 5.17, FOND, FOND+2.4, TAILLE*.8, .01)
    f.bloc(15.45, 16.7, 5.03, 5.17, FOND+2.03, FOND+2.42, TAILLE*.75, .012)


def dehors_maison(L):
    """Façades, toit d'ardoise, cheminées, appentis, perron."""
    f = L.forme('facade', 'facades', 'Façades')
    b = (-.5, -.5, 15.5, 9.9)
    for c in 'seno':
        m = Mur(b, c, True)
        t = m.trous()
        if c == 'e':
            t = t+[('appentis', *sorted((m.local(15.5, .55)[0], m.local(15.5, 5.1)[0])), -.8, 2.31)]
        pan(f, m, -.8, 2.62, CREPI, t, .12 if c == 's' else .4, relief=lambda p: (.004*bruit(p, .2, 1)+.003*bruit(p, .06, 2), 1+.07*bruit(p, .5, 3)-.14*np.exp(-(p[:, 1]+.4)/.35)))
    for (x, y) in ((-.5, -.5), (15.5, -.5), (-.5, 9.9), (15.5, 9.9)):
        sx, sy = (1 if x < 0 else -1), (1 if y < 0 else -1)
        for i in range(10):
            l = .42 if i % 2 else .27
            z = -.7+i*.33
            f.bloc(x-sx*.02, x+sx*l, y-sy*.02, y+sy*(.69-l), z, z+.32, TAILLE, .012)
    for k in FENETRES:
        x0, y0, x1, y1, z0, z1 = fenetre(k)
        if FENETRES[k][1] == 's':
            for i in range(6):
                z = z0-.1+i*(z1-z0+.12)/6
                l = .24 if i % 2 else .16
                h = (z1-z0+.12)/6-.012
                f.bloc(x0-l, x0-.0, -.52, -.45, z, z+h, TAILLE, .008)
                f.bloc(x1+.0, x1+l, -.52, -.45, z, z+h, TAILLE, .008)
            f.bloc(x0-.24, x1+.24, -.525, -.45, z1+.0, z1+.24, TAILLE, .01)
    x0, _, x1, _ = BAIES['porte-entree']
    for i in range(8):
        z, l = i*.26, .26 if i % 2 else .17
        f.bloc(x0-l, x0-.0, -.525, -.45, z, z+.25, TAILLE, .008)
        f.bloc(x1+.0, x1+l, -.525, -.45, z, z+.25, TAILLE, .008)
    f.bloc(x0-.26, x1+.26, -.53, -.45, PORTE[1], PORTE[1]+.28, TAILLE, .012)
    # pignons
    for x in (-.5, 15.32):
        p = A([(x, -.5, 2.6), (x, 9.9, 2.6), (x, 4.7, 6.72), (x+.18, -.5, 2.6), (x+.18, 9.9, 2.6), (x+.18, 4.7, 6.72)])
        f.ajouter(p, [[0, 2, 1], [3, 4, 5], [0, 1, 4], [0, 4, 3], [1, 2, 5], [1, 5, 4], [2, 0, 3], [2, 3, 5]], CREPI, 10)
    # toit
    f = L.forme('facade', 'toit', 'Toit de tuiles plates')
    pente = 4.12/5.2
    for s in (-1, 1):
        n = 24 if s < 0 else 10
        long = np.hypot(5.62, 5.62*pente)
        u = A([0, -s*cos(np.arctan(pente)), sin(np.arctan(pente))])
        w = np.cross([1, 0, 0], u)*(1 if s < 0 else -1)
        o = A([0, 4.7+s*5.62, 6.78-5.62*pente])
        for i in range(n):
            a, e = i*long/n, min(long, (i+1.5)*long/n)
            m = 60 if s < 0 else 8
            for j in range(m):
                x0 = -.72+(j-(.5 if i % 2 else 0))*16.44/m
                x1 = min(15.72, x0+16.44/m-.006)
                x0 = max(-.72, x0)
                if x1-x0 < .02:
                    continue
                g = f.r.uniform(0, .006)
                q = [o+u*a+w*(.028+g), o+u*e+w*.004, o+u*a+w*(.012+g)]
                p = [(x0, *q[0][1:]), (x1, *q[0][1:]), (x1, *q[1][1:]), (x0, *q[1][1:]), (x0, *q[2][1:]), (x1, *q[2][1:])]
                fa = [[0, 1, 2], [0, 2, 3], [4, 5, 1], [4, 1, 0]]
                f.ajouter(p, fa if s < 0 else [t[::-1] for t in fa], ARDOISE if f.r.random() > .06 else ARDOISE*1.35, 10)
        p = [(-.7, *(o-w*.03)[1:]), (15.7, *(o-w*.03)[1:]), (15.7, 4.7, 6.72), (-.7, 4.7, 6.72)]
        f.ajouter(p, [[0, 2, 1], [0, 3, 2], [0, 1, 2], [0, 2, 3]], BRUT*.6, 5)
        # chevrons et rive
        for x in np.linspace(-.6, 15.6, 28 if s < 0 else 6):
            f.poutre((x, *(o-w*.08+u*.05)[1:]), (x, *(o-w*.08+u*.9)[1:]), .07, .09, BRUT*.7)
        # gouttière et descente
        y = o[1]+s*.06
        t = np.linspace(pi, tau, 9)
        q = np.stack([np.column_stack((np.full(9, x), y+.062*np.cos(t), o[2]-.005+.062*np.sin(t))) for x in (-.74, 15.74)])
        f.nappe(q if s < 0 else q, ACIER*.8, ep=.003)
        x = 15.3
        f.tube([(x, y, o[2]-.06), (x, y-s*.1, o[2]-.2), (x, 4.7+s*5.28, o[2]-.35), (x, 4.7+s*5.28, -.3)], .038, ACIER*.8, 12)
    f.tube([(x, 4.7, 6.8) for x in np.linspace(-.72, 15.72, 45)], [.085 if i % 2 else .1 for i in range(45)], ARDOISE*1.15, 10)
    for x in (.15, 5.9):
        f.bloc(x-.28, x+.28, 4.1, 5., 5.4, 7.6, BRIQUE, .01)
        f.bloc(x-.33, x+.33, 4.05, 5.05, 7.6, 7.7, TAILLE, .015)
        for y in (4.35, 4.75):
            f.tour([(.1, 0), (.11, .05), (.09, .3), (.1, .32), (.08, .33), (.08, .1), (0, .1)], TOMETTE, 14, (x, y, 7.7))
    # appentis de l'escalier
    f = L.forme('facade', 'appentis', 'Appentis sur la descente de cave')
    q = lambda y: float(plafond_escalier(y))+.12
    for x0, x1 in ((16.6, 16.86),):
        p = [(x1, .3, -.9), (x1, 5.3, -.9), (x1, 5.3, q(5.05)+.0), (x1, 1.9, q(1.9)), (x1, .3, q(1.9))]
        f.ajouter(p, [[0, 1, 2], [0, 2, 3], [0, 3, 4]], CREPI, 5)
    f.ajouter([(15.5, .3, -.9), (16.86, .3, -.9), (16.86, .3, q(1.9)), (15.5, .3, q(1.9))], [[0, 1, 2], [0, 2, 3]], CREPI, 5)
    f.bloc(15.5, 16.86, .3, .6, 2.3, q(1.9), BRUT, 0)
    ys = np.r_[.16, 1.9, np.linspace(2.05, 5.3, 16)]
    for a, e in zip(ys, ys[1:]):
        for j in range(6):
            x = 15.5+j*.245
            f.poutre((x+.12, a, q(a)+.05), (x+.12, e+.04, q(e)+.045), .24, .02, ARDOISE, 0)
    f.poutre((16.2, .16, q(1.)+.02), (16.2, 1.9, q(1.9)+.02), 1.45, .04, BRUT*.7, 0)
    f.poutre((16.2, 1.9, q(1.9)+.02), (16.2, 5.3, q(5.3)+.02), 1.45, .04, BRUT*.7, 0)
    # perron
    f = L.forme('facade', 'perron', 'Perron de pierre')
    for i in range(3):
        for j in range(2):
            f.bloc(5.9+i*2/3, 5.9+(i+1)*2/3-.006, -1.9+j*.7, -1.9+(j+1)*.7-.006, -.3, f.r.uniform(-.004, .003), TAILLE*.85, .014)
    f.bloc(5.85, 7.95, -1.88, -.5, -.6, -.03, TAILLE*.7, .01)
    f.bloc(5.9, 6.88, -2.2, -1.89, -.6, COUR/2, TAILLE*.85, .016)
    f.bloc(6.89, 7.9, -2.2, -1.89, -.6, COUR/2-.004, TAILLE*.8, .016)
    marquise(f)


def marquise(f):
    """Auvent de fer et de verre armé, deux consoles."""
    for x in (6.1, 7.7):
        f.tube([(x, -.5, 2.05), (x, -.75, 2.16), (x, -1.05, 2.3), (x, -1.4, 2.43)], .011, FONTE, 8)
        f.poutre((x, -.5, 2.68), (x, -1.45, 2.45), .03, .03, FONTE)
        a = np.linspace(0, 1.6*tau, 26)
        f.tube([(x, -.72+(.02+.013*t)*cos(t)*.8, 2.42+(.02+.013*t)*sin(t)*.8) for t in a], .005, FONTE, 6)
    for i in range(7):
        x = 6.02+i*(7.78-6.02)/6
        f.poutre((x, -.5, 2.7), (x, -1.48, 2.47), .016, .02, FONTE)
    f.poutre((5.98, -1.48, 2.46), (7.82, -1.48, 2.46), .03, .03, FONTE)
    for i in range(6):
        x0, x1 = 6.03+i*.2933, 6.01+(i+1)*.2933
        f.ajouter([(x0, -.5, 2.705), (x1, -.5, 2.705), (x1, -1.47, 2.475), (x0, -1.47, 2.475)], [[0, 2, 1], [0, 3, 2]], VITRE)
