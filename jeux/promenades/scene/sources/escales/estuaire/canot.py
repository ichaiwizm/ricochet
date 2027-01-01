"""Le canot à la rose des vents. En mètres, flottaison à z = 0, étrave vers +X."""
from math import pi, sin, cos, tau

import numpy as np

from decoupe import oreilles, plaque
from rivage import (ACAJOU, BLEU, CEDRE, CHAUX, CORAIL, METAL, OCRE,
                    OR, TOILE, TURQUOISE)
from volume import Matiere, X, Y, Z, bezier, grille, unite


# Le dessin et les appuis partent d'un seul gabarit. De la semelle au plat-bord,
# chaque ligne porte sa hauteur et sa demi-largeur en fraction du couple.
BORDES = [(0., 0.), (0., .040), (.012, .054), (.066, .064), (.075, .106),
          (.14, .343), (.25, .552), (.355, .674), (.48, .778), (.645, .879),
          (.77, .936), (.885, .970), (.917, .995), (.965, 1.), (1., .979)]
DEMI = 1.656
MAT = .214
ABSCISSES_DALOTS = (-.207, .483)
HAUTEUR_DALOT = .046
PLANCHER = .019
OUVERTURE = (.068, .022)
BANCS = (-.726, 0., .717)
CHANVRE = Matiere("E5AF67", 4, 36)
CUIR = Matiere("954833", 1, 38)
MELEZE = Matiere("DB935B", 1, 38)


def gabarit(x):
    u = x / DEMI
    # Le maître-couple est un peu en arrière du mât. La quille se relève
    # plus tôt à l'avant pour entrer sur la grève sans bord vertical.
    def largeur(v):
        return (1 - v*v)**.70 * (1 - .245*v)
    b = .024 + .446 * largeur(u) / largeur(-1/6)
    q = -.28 + .22*u*u + .34*u**6 + .045*u**3
    h = .446 + .056*u*u + .112*u**4 + .011*u
    return b, q, h


def demi_largeur(x, hauteur):
    z, y = np.array(BORDES).T
    b, q, h = gabarit(x)
    return float(np.interp(hauteur, q+z*(h-q), y*b, left=0.))


def seuil(x):
    return float(dedans(x)[-1][1]) + PLANCHER


def dalots():
    """Une entrée au ras des lattes et une sortie sous le clapet pour chaque bord."""
    resultat = []
    for x in ABSCISSES_DALOTS:
        y, z = np.array(dedans(x)[-3:-1]).T
        entree = float(np.interp(seuil(x), z[::-1], y[::-1]))
        sortie = demi_largeur(x, HAUTEUR_DALOT)+.006
        for s in (-1, 1):
            resultat.append([[x, s*entree, seuil(x)], [x, s*sortie, HAUTEUR_DALOT]])
    return resultat


def couples():
    tranches = []
    for x in np.linspace(-DEMI, DEMI, 25):
        b, q, h = gabarit(x)
        flot = demi_largeur(x, 0.)
        tranches.append([round(float(v), 6) for v in (x, flot, q, b, h)])
    return tranches


def dedans(x):
    b, q, h = gabarit(x)
    fond = np.maximum(.050, q+.34*(h-q))
    return [(y*b, z) for y, z in ((.837, h), (.818, h-.026), (.816, h-.071),
            (.769, h-.132), (.678, fond+.060), (.571, fond), (0., fond))]


def ouverture(f, p, indice, milieu, sens, m):
    """Découper deux travées de la virure autour d'une bouche rectangulaire."""
    bas, haut = p[:, indice-1:indice+2]
    cadre = np.vstack((bas, haut[::-1]))
    def contour(l, h):
        x = bas[1, 0]+l*np.array([-1, 0, 1, 1, 0, -1])
        z = milieu+h*np.array([-1, -1, -1, 1, 1, 1])
        def coord(a, j):
            return np.interp(x, a[:, 0], a[:, j])
        t = (z-coord(bas, 2))/(coord(haut, 2)-coord(bas, 2))
        return np.column_stack((x, (1-t)*coord(bas, 1)+t*coord(haut, 1), z))

    rive = contour(.043, .016)
    bouche = contour(.5*OUVERTURE[0], .5*OUVERTURE[1])
    faces = grille(6, 2, True)[:, ::sens]
    f.ajouter([cadre, rive], faces, m)
    f.ajouter([rive, bouche], faces, METAL)
    return bouche


def evacuations(f, courbes, s, charnieres):
    # Le seuil intérieur rejoint le fond des lattes. La goulotte descend vers
    # l'extérieur. La charnière reste sur la coque et la lame pivote sur son axe.
    masque = np.ones(2*(len(courbes[0])-1), bool)
    for x in ABSCISSES_DALOTS:
        i = np.argmin(abs(courbes[0, :, 0]-x))
        masque[2*i-2:2*i+2] = False
        dehors = ouverture(f, courbes[7:9], i, HAUTEUR_DALOT, -s, CORAIL)
        dedans = ouverture(f, courbes[-2:-4:-1], i, seuil(x)+.5*OUVERTURE[1], s, ACAJOU)
        f.ajouter([dehors, dedans], grille(6, 2, True)[:, ::-s], BLEU.varier(.48))
        axe = dehors[4]+.006*s*Y+.004*Z
        f.cyl(axe-.044*X, axe+.044*X, .0057, OR, 8)
        charnieres[x, s] = axe
    return masque


def coque(f, charnieres):
    x = DEMI*np.arange(-24, 25)/24
    b, q, h = gabarit(x)
    lignes = [np.column_stack((x, y*b, q + z*(h-q))) for z, y in BORDES]
    couleurs = [OR.varier(.79), OR, ACAJOU, BLEU.varier(.82), BLEU,
                CORAIL.varier(.77), CORAIL.varier(.91), CORAIL,
                TOILE, TOILE.varier(1.05), TURQUOISE, BLEU.varier(.79), BLEU, OR]
    # La face interne et le fond ferment la coque jusque sous les bancs.
    lignes.extend(np.column_stack((x, y, z)) for y, z in dedans(x))
    couleurs += [CEDRE, ACAJOU, BLEU, ACAJOU, CEDRE, ACAJOU, ACAJOU.varier(.83)]
    for s in (-1, 1):
        courbes = np.array(lignes) * [1, s, 1]
        faces = grille(len(x), 2)[:, ::-s]
        masque = evacuations(f, courbes, s, charnieres)
        for k, (a, b, m) in enumerate(zip(courbes, courbes[1:], couleurs)):
            p = np.array([a, b])
            n = -s*unite(np.cross(np.gradient(p, axis=1), b-a))
            panneau = faces[masque] if k in (7, len(courbes)-3) else faces
            f.ajouter(p, panneau, m, n)
        for i, sens in ((0, -1), (-1, 1)):
            bout = courbes[:, i]
            triangles = oreilles(bout[:, 1:] * [s, 1])
            f.ajouter(bout, triangles[:, ::s*sens], ACAJOU)
        # Liséré du plat-bord et joints qui s'effilent contre les deux ferrures.
        for i, r, m in ((14, .006, OR), (11, .004, TOILE), (8, .004, ACAJOU)):
            rayon = np.minimum(1., (DEMI-np.abs(x))/.114)
            f.fil(courbes[i]-Z*(.005 if i==14 else 0.), r*rayon, m, 5, bouts=False)
        # Traces de halage dans le bleu de la première virure, à côté du patin.
        for debut, fin, decalage in ((8, 15, .16), (12, 16, .29), (18, 30, .11),
                                     (27, 35, .29), (32, 38, .20)):
            plage = slice(debut, fin) if s < 0 else slice(len(x)-fin, len(x)-debut)
            a, b = courbes[4, plage], courbes[5, plage]
            u = np.linspace(0, pi, len(a))[:, None]
            centre = a+(decalage+.032*np.sin(u*2))*(b-a)-.001*Z
            largeur = .049*np.sin(u)*(b-a)
            f.ajouter([centre-largeur, centre+largeur],
                      grille(len(a), 2)[:, ::-s], TURQUOISE.varier(.86))
    # Patin de quille. La semelle en laiton s'use surtout au milieu.
    for i in (-8, -4, -2, 1, 3, 5, 7):
        a = i*.138
        t = np.linspace(a-.062, a+.062, 7)
        y = .009*sin(i*2.35)
        f.fil(np.stack((t, y+0*t, np.maximum(-.2772, gabarit(t)[1]+.0007)), axis=1),
              [.001, .002, .002, .0027, .0023, .0014, .0005], CHANVRE, 4)


def planche(f, x, y0, y1, z, epaisseur, m):
    """Planche délignée à la forme du bordé, avec un petit chanfrein sur le dessus."""
    a = min(.005, epaisseur*.28)
    tour = [(y0, z-epaisseur), (y1, z-epaisseur), (y1, z-a),
            (y1-a, z), (y0+a, z), (y0, z-a)]
    p = np.stack([np.column_stack(np.broadcast_arrays(x, y, h)) for y, h in tour], axis=1)
    n = len(tour)
    bout = np.array([[0, i, i+1] for i in range(1, n-1)])
    faces = np.vstack((grille(n, len(x), True), bout[:, ::-1], bout+(len(x)-1)*n))
    f.ajouter(p, faces, m)


def bancs(f):
    x = np.linspace(-1.449, 1.449, 43)
    largeur, fond = dedans(x)[-2]
    for i in range(-2, 3):
        pas = largeur*.4
        planche(f, x, (i-.5)*pas+.002, (i+.5)*pas-.002, fond+PLANCHER, .022,
                CEDRE.varier(.82+.07*cos(13.45*i)))
    # Membrures cintrées et barrots qui portent les bancs.
    for x in (-1.28, -.99, -.726, -.352, 0., .362, .717, 1.045, 1.31):
        points = dedans(x)[1:-1]
        for s in (-1, 1):
            contour = [(y+.003, z) for y, z in points]
            contour += [(y-.022, z) for y, z in reversed(points)]
            plaque(f, contour, x*X, .041, ACAJOU, s*Y, Z)
        if x in BANCS:
            span = gabarit(x)[0]*.766
            f.bloc([x, 0, .279], [.108, 2*span, .059], ACAJOU, .007)
            for s in (-1, 1):
                f.poutre([x, s*(span-.028), .141], [x, s*(span-.112), .274],
                         .052, .043, MELEZE, .005)
    for k, x in enumerate(BANCS):
        for j in (-1, 1):
            a = x + j*.069
            xx = np.linspace(a-.066, a+.066, 4)
            b = .767*gabarit(xx)[0]
            planche(f, xx, -b, b, .353, .045, MELEZE.varier(.925-.055*j))
            for s in (-1, 1):
                p = [a, s*(b[1]-.062), .349]
                f.cyl(p, p+.007*Z, .012, OR if j < 0 else CUIR, 8, r2=.009)
            # Une veine du bois se perd au milieu de l'assise, polie par l'usage.
            y = np.linspace(-b[1]+.017, -.018+.094*cos(4.7*k+j), 9)
            xg = a+.032*j+.003*np.sin(y*31+k*.8)
            f.fil(np.column_stack((xg, y, 0*y+.353)),
                  .0003+.0018*np.sin(np.linspace(0, pi, 9)), CEDRE.varier(.79), 4)


def avirons(f):
    # Les pelles reposent à plat sur le banc arrière, les manches sont liés à l’avant.
    for i, y in enumerate((.080, .197)):
        x0 = -.04*i
        c = np.array([x0, y, .377])
        a = np.arange(10)*tau/10
        sections = [(-1.133, .003, .003), (-1.126, .042, .006), (-1.095, .054, .009),
                    (-.989, .055, .013), (-.953, .055, .014), (-.760, .050, .022),
                    (-.705, .042, .024), (-.616, .026, .023), (-.527, .023, .023)]
        anneaux = [c + np.column_stack((x+0*a, r*np.cos(a), h*np.sin(a))) for x, r, h in sections]
        for k, (p, q) in enumerate(zip(anneaux, anneaux[1:])):
            m = BLEU if k < 3 else OR if k == 3 else CEDRE
            f.ajouter([p, q], grille(len(a), 2, True), m)
        f.ajouter(anneaux[0], [[0, j+1, j] for j in range(1, len(a)-1)], BLEU)
        f.cyl(c-.527*X, c+.809*X-.006*Z, .023, MELEZE, 10, r2=.018)
        f.cyl(c+.786*X-.006*Z, c+.984*X-.006*Z, .021, CEDRE, 10, biseau=.006)
        for x, r, l, m in ((-.196, .026, .101, CUIR), (-.19, .027, .016, CHANVRE),
                           (-.113, .026, .017, CHANVRE), (.781, .023, .024, OR)):
            p = c+x*X-.0045*(.527+x)*Z
            f.cyl(p, p+l*X, r, m, 9)
    for a in (0., .717):
        for dx in (-.039, .039):
            chemin = [[a+dx, y, z] for y, z in ((.036, .352), (.046, .388),
                      (.067, .403), (.197, .404), (.224, .397), (.234, .352))]
            f.fil(chemin, .006, CHANVRE, 6)


def bouee(f, coque):
    c = np.array([-1.212, -.344, .302])
    n = unite([-.384, -1., -.28])
    u = unite(np.cross(Z, n))
    v = np.cross(n, u)
    # Les quatre bandes font le tour du liège jusque dans le trou central.
    a = np.linspace(0, tau, 49) + pi/4
    b = np.arange(10)*tau/10
    axe = np.cos(a[:, None])*u + np.sin(a[:, None])*v
    normales = np.cos(b)[:, None]*axe[:, None] + np.sin(b)[:, None]*n
    p = c + .166*axe[:, None] + .044*normales
    for i in range(0, 48, 12):
        for j, k, m in ((i, i+3, TOILE), (i+3, i+12, OCRE.varier(1.12))):
            f.ajouter(p[j:k+1], grille(len(b), k-j+1, True)[:, ::-1], m, normales[j:k+1])
    rayon = .206+.012*np.sin(2*a-pi*.64)**2
    f.fil(c+rayon[:, None]*axe, .0065, CHANVRE, 6)
    attaches = []
    for s in (-1, 1):
        rayon = unite(s*.089*u+.136*v)
        boucle = c+.166*rayon
        f.anneau(boucle, .050, .008, TOILE, np.cross(rayon, n), 20, 6)
        tour = boucle+.034*rayon+.036*n
        x = tour[0]
        b, _, h = gabarit(x)
        bord = np.array([x, -.99*b, h+.008])
        attaches.append(bord)
        coque.fil([[x, -.83*b, h-.043], [x, -.835*b, h+.008], bord], .008, TOILE, 7)
        f.fil([bord, tour], .008, TOILE, 7)
    # Les deux courroies quittent le plat-bord sur le même axe que le liège.
    # Chaque section ronde de la bouée déplace sa part d'eau à l'immersion.
    return dict(pivot=np.mean(attaches, axis=0).tolist(), axe=unite(attaches[0]-attaches[1]).tolist(),
                centres=(c+.166*axe[:-1:4]).tolist(), rayon=.044, butee=1.27, densite=270.)


PIED_BOME = np.array([MAT-.038, 0., .808])
BOUT_BOME = np.array([-1.536, -.108, .927])
ETAI = np.array([.248, 0., 3.658])
PROUE = np.array([1.56, 0., .651])


def accastillage(f, p, q):
    """Étai et pataras, raidis entre les deux ferrures de pont et la tête du mât."""
    t = unite(q-p)
    # Les extrémités suivent les mêmes cordes que les virures malgré le fort cintre.
    stations = DEMI*np.arange(-24, 25)/24
    x = np.r_[1.335, stations[-5:-1], 1.641]*np.sign(p[0])
    x.sort()
    b, _, h = gabarit(stations)
    b = np.interp(x, stations, b)
    h = np.interp(x, stations, h)
    planche(f, x, -.85*b, .85*b, h-.011, .044, CEDRE)
    # Taquet d'amarrage à deux cornes sur sa platine.
    pied = np.array([1.414*np.sign(p[0]), 0., gabarit(1.414*np.sign(p[0]))[2]])
    f.bloc(pied, [.081, .101, .034], METAL, .005)
    f.cyl(pied, pied+.053*Z, .024, OR, 10)
    f.fil([pied+y*Y+z*Z for y, z in ((-.084, .067), (-.034, .054),
                                      (.034, .054), (.084, .067))],
          [.010, .016, .016, .010], OR, 8)
    z = gabarit(p[0])[2]-.015
    f.cyl([p[0], p[1], z], p-.023*Z, .034, METAL, 10, r2=.024)
    f.anneau(p, .028, .009, OR, Y, 14, 6)
    f.cyl(p+t*.017, q, .010, TOILE, 7)
    for a, b in ((.043, .096), (.107, .122)):
        f.cyl(p+a*t, p+b*t, .015, CHANVRE, 7)
    f.anneau(q, .019, .008, OR, Y, 12, 5)


def fanion(f):
    # Le même pavillon rayé qu'à l'observatoire, bordé et bridé sur le mât.
    debut = len(f.p)
    x = np.linspace(0, 1, 23)
    guide = np.column_stack((MAT+.684*x, .143*x*np.sin(10*x), 3.941+x*.064+.061*np.sin(5*x)))
    for k in range(3):
        m = Matiere("E7402F" if k != 1 else "FFF0AB", 4, 44, 0, 92)
        haut = guide-.102*k*Z
        bas = guide-.102*(k+1)*Z
        for s in (-1, 1):
            f.ajouter([haut+s*.004*Y, bas+s*.004*Y], grille(len(x), 2)[:, ::s], m)
            i = 0 if s < 0 else -1
            q = np.array([haut[i], bas[i]])
            f.ajouter([q-.004*Y, q+.004*Y], grille(2, 2)[:, ::s], m)
        if k != 1:
            q = haut if k == 0 else bas
            f.ajouter([q-.004*Y, q+.004*Y], grille(len(x), 2)[:, ::(1 if k==0 else -1)], m)
    # Bridé contre le mât, le battant prend le vent à son extrémité.
    for p, e in zip(f.p[debut:], f.e[debut:]):
        e[:, 1] = np.rint(255*np.clip((p[:, 0]-MAT)/.684, 0, 1)**1.15)
    f.cyl([MAT, 0, 3.891], [MAT, 0, 3.959], .038, METAL, 11)
    f.boule([MAT, 0, 3.967], .046, OR, 12, 7)


def greement(f):
    # Le pied du mât est calé sur les lattes, puis bridé au banc du milieu.
    f.bloc([MAT, 0, .093], [.169, .157, .050], ACAJOU, .011)
    f.bloc([.185, 0, .331], [.141, .111, .044], CUIR, .005)
    f.cyl([MAT, 0, .112], [MAT, 0, 3.911], .051, ACAJOU, 14, r2=.033)
    for z, r, e, m in ((.112, .069, .046, METAL), (.155, .061, .016, OR),
                       (.323, .058, .047, OR), (.743, .057, .116, METAL),
                       (.75, .059, .019, OR), (.837, .059, .018, OR),
                       (3.616, .041, .082, METAL), (3.684, .043, .018, OR)):
        p = MAT*X+z*Z
        f.cyl(p, p+e*Z, r, m, 12)
    f.cyl(PIED_BOME, BOUT_BOME, .036, CEDRE, 11, r2=.029)
    axe = unite(BOUT_BOME-PIED_BOME)
    for p, r in ((PIED_BOME, .041), (BOUT_BOME-.06*axe, .033)):
        f.cyl(p, p+.060*axe, r, OR, 10, biseau=.003)
    accastillage(f, PROUE, ETAI)
    poupe = np.array([-1.555, 0., .623])
    accastillage(f, poupe, [MAT-.034, 0., 3.658])
    f.fil([BOUT_BOME-.053*axe, poupe-.029*X-.016*Y+.065*Z,
           poupe-.021*X+.018*Z, poupe+.011*X+.009*Z,
           poupe+.046*X+.060*Z, BOUT_BOME-.124*axe], .007, CHANVRE, 6)
    fanion(f)
    # La drisse redescend sur le taquet. Le mou est lové sur le banc arrière.
    c = np.array([MAT, -.067, .515])
    f.bloc(c, [.033, .061, .08], METAL, .005)
    f.cyl(c-.084*Z-.028*Y, c+.084*Z-.028*Y, .015, OR, 9)
    t = np.linspace(-pi/2, 2*pi, 35)[:, None]
    noeud = c-.028*Y+.026*np.cos(t)*X+.026*np.sin(t)*Y-.041*np.cos(t)*Z
    f.fil([[MAT, -.026, 3.66], [MAT, -.069, 3.59],
           c-.016*X-.055*Y+.048*Z, *noeud], .007, CHANVRE, 6)
    t = np.linspace(0, 6*tau, 142)
    r = np.linspace(.035, .126, len(t))
    couronne = np.column_stack((BANCS[0]+r*np.sin(t), -.138+r*np.cos(t), .361+0*t))
    f.fil(couronne, .0082, CHANVRE, 6)
    f.fil(bezier([couronne[-1], [-.569, .008, .362], [-.36, -.12, .341],
                  [-.01, -.183, .39], noeud[-1]]), .0075, CHANVRE, 6)


def toile(u, v, avant):
    """Les laizes, ourlets et points d'attache se lisent sur le même patron."""
    bombement = np.sin(u*pi)*(1-v)
    if avant:
        # Le bord du foc suit l’étai, du point de drisse au point d’amure.
        z = .793+2.635*v+.119*u*(1-v)-.037*bombement
        etai = ETAI[0]+(PROUE[0]-ETAI[0])*(ETAI[2]-z)/(ETAI[2]-PROUE[2])
        x = MAT+.081+u*(etai-.039-MAT-.081)
        y = -.267*bombement*(.90+.35*v)
    else:
        x = MAT-.081-1.618*u*(1-.982*v)
        y = -.105*u*(1-v)-(.038+.448*np.sin(v*pi)**.77)*bombement
        z = .888+2.688*v+.12*u*(1-v)+.014*bombement
    return np.stack((x, y, z), axis=-1)


def attaches(f, avant):
    # Les laizes sont bridées au mât, au bout de chaque couture.
    for v in (.0, .2, .4, .6, .8, 1.):
        p = toile(0., v, avant)
        r = .056-.015*v
        c = MAT*X+p[2]*Z
        f.anneau(c, r, .008, CHANVRE, Z, 14, 5)
        s = 1 if avant else -1
        f.cyl(c+s*r*X, p, .010, OR, 7)
    if avant:
        for v in (0., .2, .4, .6, .8, 1.):
            p = toile(1., v, True)
            f.cyl(p, p+.04*X, .008, CHANVRE, 6)
        f.fil([toile(1., 0., True), PROUE+.023*Z, PROUE-.03*X], .008, CHANVRE, 6)
    else:
        for u in np.linspace(.015, .995, 6):
            p = toile(u, 0., False)
            a = (p[0]-PIED_BOME[0])/(BOUT_BOME[0]-PIED_BOME[0])
            b = PIED_BOME+a*(BOUT_BOME-PIED_BOME)
            f.fil([p, b+.039*Y, b+.025*Y-.03*Z, b-.025*Y-.03*Z, b-.039*Y, p], .0065, CHANVRE, 6)
    f.fil([toile(0., 1., avant), ETAI if avant else [MAT-.034, 0., 3.658]], .008, TOILE, 6)


def couture(f, p, q, sens, fond):
    # Le rabat et les points suivent la surface triangulée, sur les deux faces.
    haut = p+.17*(q-p)
    for cote in (-1, 1):
        a = p+cote*.0042*Y
        b = haut+cote*.0042*Y
        faces = grille(len(a), 2)[:, ::-sens*cote]
        f.ajouter([a, b], faces, fond.varier(.89))
        debut = a+.38*(b-a)+cote*.0009*Y
        fin = a+.64*(b-a)+cote*.0009*Y
        points = np.stack((debut[:-1], debut[:-1]*.32+debut[1:]*.68,
                           fin[:-1], fin[:-1]*.32+fin[1:]*.68), axis=1)
        faces = grille(2, 2)[None, :, ::-sens*cote]+4*np.arange(len(points))[:, None, None]
        f.ajouter(points, faces, CHANVRE if fond is TOILE or fond is CHAUX else TOILE)


def broder(f):
    """Soleil à huit pointes, appliqué sur les deux joues de la grand-voile."""
    brocart = Matiere("FDB737", 4, 37)
    # Le soleil de la voile se repère encore lorsque la mer prend la couleur de la nuit.
    eclat = Matiere("FFE88E", 10, 23)

    def patron(a, r):
        v = .344+r*np.sin(a)/2.69
        u = (.490+r*np.cos(a))/(1.618*(1-.982*v))
        return toile(u,v,False)

    # De petits triangles suivent la courbe bombée du tissu.
    for s in (-1, 1):
        epaisseur = Y*s*.0096
        phases = np.linspace(0,tau,49)
        cercles = np.stack([patron(phases,r)+epaisseur for r in (.005,.05,.106,.133,.161)])
        f.ajouter(cercles, grille(49, 5)[:, ::-s], eclat)
        f.fil(cercles[-1],.012,brocart,6)
        for k in range(8):
            a = k*tau/8
            bord = np.linspace(a-.297, a+.297,9)
            ligne = np.linspace(0,0.998,6)[:,None]
            angle = bord+(a-bord)*ligne
            rayon = .206+(.152 if k%2==0 else .07)*ligne
            face = patron(angle,rayon)+epaisseur
            f.ajouter(face,grille(9,6)[:, ::-s],brocart if k%2 else eclat)
            f.fil(face[:,0],.006,eclat,5)
            f.fil(face[:,-1],.006,eclat,5)


def voile(f, avant):
    debut = len(f.p)
    n = 27
    indigo = Matiere("294895", 4, 37)
    lagune = Matiere("1AA9B1", 4, 37)
    couleurs = ((lagune, TOILE, TOILE, CHAUX, lagune) if avant else
                (TOILE, indigo, indigo, indigo.varier(1.18), lagune))
    sens = 1 if avant else -1
    t = np.linspace(0, 1, n)
    voile = toile(t, np.linspace(0, 1, 31)[:, None], avant)
    normales = sens*unite(np.cross(np.gradient(voile, axis=1), np.gradient(voile, axis=0)))
    for k, m in enumerate(couleurs):
        # Aux deux lisières, le pli revient réellement sur l'envers.
        plage = slice(k*6, k*6+7)
        p = voile[plage]
        faces = grille(n, len(p))[:, ::sens]
        f.ajouter(p-.003*Y, faces, m, normales[plage])
        f.ajouter(p+.003*Y, faces[:, ::-1], m, -normales[plage])
        for i, bord in ((0, -1), (-1, 1)):
            q = p[:, i]
            f.ajouter([q-.003*Y, q+.003*Y], grille(len(q), 2)[:, ::-sens*bord], m)
        if k in (0, 4):
            q = p[0 if k == 0 else -1]
            f.ajouter([q-.003*Y, q+.003*Y], grille(n, 2)[:, ::(sens if k else -sens)], m)
        if k > 0:
            couture(f, p[0], p[1], sens, m)
    # Ralingues, renforts aux pieds de voile et fil de la bordure.
    m = CHANVRE if avant else TOILE
    for i in (0, -1):
        f.fil(voile[:, i], .009, m, 6)
        for cote in (-1, 1):
            bout = voile[:3, :3] if i == 0 else voile[:3, -1:-4:-1]
            nappe = bout.reshape(-1, 3)
            # Une diagonale sur deux traverse les triangles de la laize.
            # Intercaler alors les deux points de croisement sur la toile.
            if i == 0:
                nappe = np.vstack((nappe, (nappe[1]+nappe[5])/2, (nappe[3]+nappe[7])/2))
                triangles = [[0, 1, 4], [4, 3, 0], [1, 2, 9], [9, 4, 1],
                             [3, 4, 10], [10, 6, 3]]
                ourlet = [2, 9, 4, 10, 6]
            else:
                triangles = [[0, 3, 1], [1, 3, 4], [1, 4, 2], [4, 3, 6]]
                ourlet = [2, 4, 6]
            f.ajouter(nappe+.0045*cote*Y, np.array(triangles)[:, ::-sens*cote],
                      TOILE.varier(.86) if avant else indigo.varier(.84))
            f.fil(nappe[ourlet]+.005*cote*Y, .0027, TOILE, 5)
    f.fil(voile[0], .010, m, 6)
    if not avant:
        broder(f)
    # La voile gonfle entre les points où le tissu tient au gréement. Les deux
    # faces de la toile, les coutures et les ourlets reçoivent le même poids.
    a = voile[:, 0]
    b = voile[:, -1]
    for p, e in zip(f.p[debut:], f.e[debut:]):
        bord = np.interp(p[:, 2], b[:, 2], b[:, 0])
        distance = np.minimum(abs(p[:, 0]-a[0, 0]), abs(bord-p[:, 0]))
        libre = np.clip(distance/.32, 0, 1)*np.clip((p[:, 2]-1.04)/.5, 0, 1)
        e[:, 1] = np.rint(186*libre*libre*(3-2*libre))
    attaches(f, avant)


def felouque(lot):
    def piece(cle, nom):
        # Hors navigation, les pièces gardent la même pose et le même roulis.
        return lot.creer(cle, nom, [[-.451, -4.426, 0, 14, 1]],
                         mouvements=[dict(type='flotte', hauteur=.096, roulis=3.4, periode=5.61, phase=.107)])
    f = piece('felouque', 'Le canot à la rose des vents')
    charnieres, clapets = {}, []
    coque(f, charnieres)
    for i, (_, sortie) in enumerate(dalots()):
        s = 1 if sortie[1]>0 else -1
        pivot = charnieres[sortie[0], s]
        cle = f'clapet-{i+1}'
        lame = piece(cle, 'Clapet en laiton du canot')
        fin = np.array([pivot[0], s*(demi_largeur(pivot[0], pivot[2]-.028)+.003), pivot[2]-.028])
        lame.poutre(pivot, fin, .073, .003, OR.varier(.87), .0008, plat=Y)
        lame.cyl(fin-.035*X, fin+.035*X, .0021, OR, 7)
        clapets.append(dict(forme=cle, pivot=pivot.tolist(), axe=(s*X).tolist()))
    bancs(f)
    avirons(f)
    liege = bouee(piece('bouee', 'Bouée de liège et courroies du canot'), f)
    greement(f)
    for avant in (False, True):
        voile(f, avant)
    return dict(couples=couples(), profil=[list(p) for p in BORDES],
                dalots=dalots(), ouverture=OUVERTURE, plancher=PLANCHER, clapets=clapets,
                flotteurs=[dict(forme='bouee', **liege)])
