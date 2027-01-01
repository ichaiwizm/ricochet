"""Train ouvert de roues à développante. L'entraxe fixe la phase et la vitesse des dents."""
from math import cos, sin, tau, pi, sqrt, tan
import numpy as np
from volume import Matiere, X, Y, Z, rotation, grille, unite, couleur

LAITON = Matiere("E8A241", 6, 40)
OR = Matiere("FFE0A0", 6, 28)
BRONZE = Matiere("97522C", 6, 43)
ACIER = Matiere("9EBDD4", 6, 32)
ARGENT = Matiere("E6F3F4", 6, 27)
BLEU = Matiere("184258", 6, 59)
CIEL = Matiere("346773", 6, 39)
NOIR = Matiere("162738", 6, 68)
RUBIS = Matiere("AA3125", 12, 38)
IVOIRE = Matiere("FFEDBE", 3, 37)
AXE = -Y
MODULE = .04
PRESSION = pi/9


def rayon(z):
    return MODULE*z*.5


def direction(a):
    return X*cos(a)+Z*sin(a)


def couronne(f, c, r1, r2, prof, m, arrondi=.008, n=96):
    b = min(arrondi, (r2-r1)*.39, prof*.35)
    d = prof/2
    f.profil(c, [(r1+b, -d), (r2-b, -d), (r2, -d+b), (r2, d-b),
                 (r2-b, d), (r1+b, d), (r1, d-b), (r1, -d+b)], m, AXE, n, True)


def dents(f, z, phase, metal, fond, largeur):
    """Le profil grandit sur le cercle de base puis referme chaque sommet par un arc."""
    r = rayon(z)
    base = r*cos(PRESSION)
    racine, tete = r-1.25*MODULE, r+MODULE
    demi = pi/(2*z) + tan(PRESSION)-PRESSION - .00062/r
    t = np.linspace(sqrt(max(0., (racine/base)**2-1.)), sqrt((tete/base)**2-1.), 8)
    angles = demi-(t-np.arctan(t))
    flanc = base*np.sqrt(1+t*t)
    secteur = [(-pi/z, racine), (-angles[0]-.003/r, racine)]
    secteur += list(zip(-angles, flanc))
    secteur += [(0., tete)]+list(zip(angles[::-1], flanc[::-1]))+[(angles[0]+.003/r, racine)]
    angles, rayons = np.array(secteur).T
    a = (phase+np.arange(z)[:, None]*tau/z+angles).ravel()
    q = np.tile(rayons, z)
    u = np.column_stack((np.cos(a), np.zeros_like(a), np.sin(a)))
    # Un chanfrein continu attrape la lumière tout autour de chaque dent.
    v = q[:, None]*u
    t = unite(np.roll(v, -1, axis=0)-np.roll(v, 1, axis=0))
    n = np.cross(t, AXE)
    b = .0029
    d = largeur/2
    lignes = [fond*u-d*AXE, v-b*n-d*AXE, v-(d-b)*AXE, v+(d-b)*AXE, v-b*n+d*AXE, fond*u+d*AXE]
    f.ajouter(lignes, grille(len(a), len(lignes), True, True), metal)


def tournage(r1, r2, z, tangences):
    """Profil d'une passe du burin, partagé par tous les secteurs de la roue."""
    rng = np.random.default_rng(815+z)
    stations, fond, ton = [r1], [0.], [1.]
    while stations[-1] < r2-.012:
        pas = rng.uniform(.0039, .0096)
        r = stations[-1]+pas
        charge = rng.uniform(.15, 1.)**1.3
        stations.extend((r-pas*rng.uniform(.16, .64), r))
        fond.extend((-pas*.03*charge, .0))
        ton.extend((1.-.218*charge, 1.+.073*charge))
    stations.append(r2)
    fond.append(0.)
    ton.append(1.)
    # Au départ de chaque ajour, resserrer les coupes pour suivre le congé.
    libres = [x for x in stations if min(abs(tangences-x)) > .00031]
    r = np.sort(np.r_[libres, tangences])
    profondeur = np.interp(r, stations, fond)
    # La table satinée est moins claire que le poli miroir de ses arêtes.
    teinte = np.interp(r, stations, ton)*(.904 if z == 34 else .97)
    pente = -np.gradient(profondeur, r)
    return r, profondeur, pente, teinte


def ajours(f, z, depart, r1, r2, d, metal):
    """Tronquer chaque cercle de tournage à son intersection avec la lèvre."""
    nb = 5 if z == 34 else 4
    demi = pi/nb
    centre = (r1+r2)*.5
    biseau = .012
    a = .36*(r2-r1)+biseau
    b = .302*(r2+r1)*sin(demi)+biseau
    extremites = np.array([0., .00035, .0014, .0031, .0057])
    r, relief, pente, teinte = tournage(r1, r2, z,
        np.r_[centre-a+extremites, centre+a-extremites, np.hypot(centre, b)])

    # Sur l'ellipse (centre+a cos(t), b sin(t)), la distance au moyeu
    # donne une équation du second degré en cos(t). Hors de l'ajour,
    # les deux secteurs voisins se rejoignent sur un rayon entier.
    delta = r*r-centre*centre-b*b
    ct = np.clip(delta/(centre*a+np.sqrt((centre*a)**2+(a*a-b*b)*delta)), -1., 1.)
    ct[r <= centre-a] = -1.
    ct[r >= centre+a] = 1.
    st = np.sqrt(1.-ct*ct)
    angle = np.arctan2(b*st, centre+a*ct)
    bord = np.flatnonzero((r >= centre-a) & (r <= centre+a))
    milieu = np.r_[bord[::-1], bord[1:-1]]
    c = ct[milieu, None]
    s = np.r_[st[bord[::-1]], -st[bord[1:-1]]][:, None]
    # Même rayon en travers de la lumière et du métal, des deux côtés.
    u = np.linspace(-1., 1., 19)
    # À la tangence d'un ajour, passer par la diagonale courte du quadrilatère
    # pour que le dernier triangle du sillon ne se replie pas sur son voisin.
    cases = grille(len(u), len(r)).reshape(-1, 6)
    inverse = (np.diff(angle)[:, None]*(u[:-1]+u[1:]) < 0).ravel()
    cases[inverse] = cases[inverse][:, [0, 1, 4, 1, 2, 4]]
    faces = cases.reshape(-1, 3)
    for k in range(nb):
        orientation = depart+2*k*demi
        arcs = orientation+demi+(demi-angle[:, None])*u
        radial = np.stack((np.cos(arcs), np.zeros_like(arcs), np.sin(arcs)), axis=-1)
        p = r[:, None, None]*radial
        avance = (d+relief[:, None, None])*AXE
        grain = 1.+.041*np.sin(arcs*23.+r[:, None]*734.)+.026*np.cos(arcs*11.-r[:, None]*851.)
        couleurs = (teinte[:, None]*grain).reshape(-1, 1)*couleur(metal.ton)
        for cote in (-1, 1):
            normales = unite(cote*AXE+pente[:, None, None]*radial)
            f.ajouter(p+cote*avance, faces[:, ::-cote], metal, normales, teinte=couleurs)

        v, w = direction(orientation), direction(orientation+pi/2)
        levre = (centre+a*c)*v+b*s*w
        trou = (centre+(a-biseau)*c)*v+(b-biseau)*s*w
        profond = (d+relief[milieu, None])*AXE
        paroi = (d-biseau)*AXE
        flanc = -unite(c*v/a+s*w/b)
        for cote in (-1, 1):
            n = unite(flanc+cote*AXE)
            f.ajouter([levre+cote*profond, trou+cote*paroi], grille(len(c), 2, True)[:, ::cote],
                      metal.varier(1.05), [n, n])
        f.ajouter([trou+paroi, trou-paroi], grille(len(c), 2, True), metal, [flanc, flanc])
    couronne(f, [0, 0, 0], r2-.003, r2+.017, d*2+.004, metal, .005)
    couronne(f, [0, 0, 0], r1-.006, r1+.014, d*2+.009, metal, .006)


def polir(f, r, h, metal, graine):
    # Les sillons sont concentriques dans le repère de la roue et tournent avec elle.
    rng=np.random.default_rng(graine)
    for cote in (-1,1):
        for j in range(10):
            a=r+.005+.0039*j+rng.uniform(-.001,.001)
            teinte=metal.varier(rng.uniform(.73,1.08))
            f.profil(AXE*(h*cote),[(a,0),(a+.0007,.00048*cote),(a+.00172,0)],teinte,AXE,96)


def boulon(f, c, r=.032, metal=ARGENT, tour=0.):
    f.cyl(c-AXE*.012, c+AXE*.009, r, metal, 16, biseau=.003)
    f.bloc(c+AXE*.009, [1.50*r, .002, .14*r], NOIR, R=rotation(tour, AXE))


def fabriquer(lot):
    roues = []
    # Nombre de dents, roue motrice, angle du point de contact et choix de l'alliage.
    for i, (z, parent, degres, metal) in enumerate(((52, None, 0, LAITON), (34, 0, -21, ACIER),
                                                  (24, 1, 65, LAITON), (20, 0, -124, ACIER),
                                                  (18, 0, 60, ACIER))):
        r = rayon(z)
        if parent is None:
            c, phase, tours = np.array([-.57, -.18, 2.46]), .0, 1.2
        else:
            zp, cp, anglep, vitesse = roues[parent]
            a = degres*pi/180
            c = cp+(rayon(zp)+r)*direction(a)
            phase = a+pi-(pi-zp*(a-anglep))/z
            tours = -vitesse*zp/z
        roues.append((z, c, phase, tours))
        nom = 'laiton' if metal == LAITON else 'acier'
        f = lot.creer(f'roue-{z}', f'Roue en {nom} de {z} dents', [[*c, 0, 1]],
                      mouvements=[dict(type='tourne', centre=[0, 0, 0], axe=[0, -1, 0], tours_minute=tours)])
        R = r-.097
        d = .19 if not i else .16
        hauteur = .5*d
        dents(f, z, phase, metal, R, d)
        bord = OR if metal == LAITON else ARGENT
        fond = BRONZE if metal == LAITON else BLEU
        couronne(f, (0, 0, 0), R-.022, R+.004, d+.004, bord, .0045)
        polir(f, R, hauteur, metal, z)
        bras = 8 if not i else (6 if i >= 2 else 7)
        moyeu = .18*r+.053
        if i in (1, 2):
            ajours(f,z,phase,moyeu*.94,R-.013,hauteur*.92,metal)
            bras=0
        for k in range(bras):
            a = phase+k*tau/bras
            v = direction(a)
            c1, c2 = (moyeu-.044)*v, v*(R-.009)
            l = .11*r+.064
            f.poutre(c1, c2, l, d*.78, metal, .018, AXE)
            if z >= 24:
                for cote in (-1, 1):
                    haut = AXE*cote*(d*.39)
                    f.poutre(c1+.066*v+haut, c2-.016*v+haut, l*.33, .009, fond, .004, AXE)
                    f.poutre(c1+.07*v+haut*1.04, c2-.023*v+haut*1.04, l*.14, .005, bord, .002, AXE)
            boulon(f, v*(R-.008)+AXE*(hauteur+.002), .018, fond, a)
        f.cyl(Y*hauteur, -Y*hauteur, moyeu, fond, 56, biseau=.013)
        couronne(f, AXE*(hauteur+.002), moyeu*.64, moyeu*.94, .025, metal, .006, 64)
        f.cyl(Y*.11, -Y*.16, moyeu*.54, bord, 12, biseau=.012)
        f.cyl(-Y*.145, -Y*.17, moyeu*.34, BLEU, 28, biseau=.004)
        f.boule(-Y*.167, [moyeu*.27, .034, moyeu*.27], RUBIS, 32, 18)
        if i == 0:
            # L'aiguille solaire est rivée au barillet, solidaire de sa rotation.
            p = AXE*.16
            u = direction(pi*.37)
            f.poutre(p-.28*u, p+u*.88, .031, .021, OR, .008, AXE)
            f.anneau(p+.86*u, .094, .015, OR, AXE)
            f.boule(p+.86*u, .062, IVOIRE)
            f.boule(p-.28*u, [.079, .032, .079], BLEU)
            for k in range(12):
                v = direction(k*tau/12)
                f.poutre(p+.86*u+.094*v, p+.86*u+.125*v, .015, .018, LAITON, .004, AXE)
    return roues
