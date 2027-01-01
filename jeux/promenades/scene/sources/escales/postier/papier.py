"""Papeterie en relief. Les feuilles, timbres et plis ont tous une tranche."""
import numpy as np
from pate import V, PI, sin, cos, apres, rgb, TOILE

LAIT = 'FFF2D8'
SEL = 'FFFAEB'
OCRE = 'DEA86E'
KRAFT = 'D39B68'
ETAIN = '45636A'
ESTAMPE = '627F80'
BRIQUE = 'BB5043'
MANDARINE = 'E47349'
PAON = '438491'
AZUR = '88BEC2'
EAU = 'BCD6D3'
CIRE = 'BB3528'


def bordure(o, x, y, pas, n, z, couleurs, taille=.012):
    for i in range(n):
        a = x+pas*i
        b = a + pas*.53
        c = taille*.81
        o.facette([(a-c, y-taille, z), (b-c, y-taille, z), (b+c, y+taille, z), (a+c, y+taille, z)],
                  taille*.12, couleurs[i % len(couleurs)])


def oiseau(o, centre, t, coul):
    with o.repere(centre, taille=t):
        o.cordon([[-1, .53, 0], [-.46, .38, 0], [0, .035, 0], [.46, .38, 0], [1, .53, 0]],
                 .067, coul, TOILE, pas=24, n=8)


def sceau(o, x=0, y=0, z=0, r=.029, couleur=CIRE):
    def contour(p, t):
        p[:, :, :2] *= (1+.024*sin(7*t)+.019*cos(11*t+.24)+.028*sin(3*t-.13))[:, None]
        return p
    with o.repere((x, y, z), taille=r):
        o.profil([[0, .87], [.03, .991], [.077, 1], [.125, .952],
                  [.166, .87], [.173, .76], [.142, .697], [.12, .64]],
                 couleur, n=64, deformation=contour)
        o.anneau((0, 0, .124), .58, .032, rgb(couleur)*[1.13, 1.07, 1.03], n=42, m=6)
        oiseau(o, (0, -.087, .154), .37, rgb(couleur)*[1.15, 1.3, 1.25])


def cachet(o, x, y, z, r, couleur=ETAIN, signe=True):
    with o.repere((x, y, z), (0, 0, -8), r):
        o.anneau((0, 0, 0), 1, .034, couleur, TOILE, n=60, m=6, plat=.41)
        o.anneau((0, 0, 0), .79, .019, couleur, TOILE, n=48, m=6, plat=.46)
        if signe:
            oiseau(o, (0, -.12, .01), .56, couleur)
        u = np.linspace(0, 1, 36)
        for t in (-.35, 0, .35):
            o.cordon(np.column_stack([-1.09-2.47*u, t+.107*sin(10*u-.3), np.zeros_like(u)]),
                     .037, couleur, TOILE, n=6, plat=.40, guide=(0, 0, 1))


def timbre(o, centre, t=1, variante=0):
    # Dentelure continue sur les quatre côtés du timbre.
    with o.repere(centre, taille=t):
        bord = []
        for i in range(4):
            w, h = ((.044, .052) if i % 2 == 0 else (.052, .044))
            n = 11 if i % 2 == 0 else 13
            u = np.arange(n*6)/(n*6)
            a = (2*u-1)*w
            b = -h+.0019*(sin(n*PI*u)**2)
            bord.extend(apres(np.stack([a, b, np.zeros_like(a)], axis=-1), (0, 0, 90*i)))
        bord = V(bord)
        interieur = .84*bord
        o.peau([interieur, bord, bord+[0, 0, .0016], interieur+[0, 0, .0016]], SEL, TOILE)
        o.boite((0, 0, .0019), (.074, .089, .0013), .002, (AZUR, OCRE, BRIQUE)[variante % 3], n=2)
        o.boule((.012, .012, .0028), (.016, .016, .0009), ('FFDD8C', LAIT, 'F4AD61')[variante % 3], n=20)
        o.facette([(-.034, -.04, .0031), (-.034, -.011, .0031), (.034, -.03, .0031), (.034, -.04, .0031)],
                  .00075, PAON)
        o.facette([(-.034, -.04, .004), (.030, -.009, .004), (.034, -.009, .004), (.034, -.040, .004)],
                  .00068, ETAIN)
        oiseau(o, (-.009, .008, .0045), .018, SEL)


def enveloppe(o, variante=0, rabat=True):
    # 42 × 27 cm à taille unitaire. Origine au centre de la feuille de dos.
    clair = (LAIT, 'BCDAD9', 'F9DBAE')[variante % 3]
    o.boite((0, 0, .007), (.420, .270, .014), .009, clair, TOILE, sommet=.0023)
    if rabat:
        for s in (-1, 1):
            o.cordon([[s*.202, -.128, .014], [s*.021, .002, .014]], .0019, 'CBAC90', TOILE, n=7)
        o.facette([(-.202, .13, .015), (0, -.022, .015), (.202, .13, .015)], .0032,
                  (SEL, 'D7E9E1', 'F9E4BA')[variante % 3])
        o.cordon([[-.202, .128, .016], [0, -.022, .016], [.202, .128, .016]],
                 .002, 'C1946F', TOILE, n=8)
        sceau(o, 0, -.016, .016, .032, (CIRE, 'CF7B29', PAON)[variante % 3])
    else:
        timbre(o, (.145, .058, .014), 1.02, variante)
        cachet(o, .102, .058, .0146, .045, couleur=ESTAMPE)
        for i in (-1, 1):
            bordure(o, -.186, i*.12, .035, 11, .0144, (BRIQUE, PAON), .008)
        # Coins de maintien d'une étiquette sans adresse.
        o.boite((-.027, -.041, .0149), (.251, .065, .0018), .011, SEL, n=3)
        oiseau(o, (-.12, -.046, .0161), .019, PAON)
        for i, largeur in enumerate([.088, .147]):
            o.boite((-.075+largeur/2, -.052+.018*i, .0162), (largeur, .0032, .00095), .0015, 'D5C9AE', n=2)
    if rabat:
        with o.repere(taille=(-1, 1, -1)):
            timbre(o, (.141, .059, 0), .82, variante)


def boucle_ficelle(o, centre, taille=1, ton=LAIT):
    with o.repere(centre, (0, 0, -13), taille):
        for s in (-1, 1):
            o.cordon([[.006*s, 0, .01], [.08*s, .032, .069], [.135*s, .034, .066], [.142*s, .012, .037],
                      [.113*s, -.016, .019], [.043*s, -.016, .01], [0, .006, .018]],
                     .0067, ton, TOILE, n=9, pas=38)
            o.cordon([[0, .000, .013], [.04*s, -.042, .018], [.059*s, -.08, .01], [.109*s, -.126, .006]],
                     .006, ton, TOILE, pas=23, n=9)
        o.boule((0, 0, .017), (.021, .019, .019), ton, TOILE, n=16)


def colis(o, cote, teinte=KRAFT, variante=0, etiquette=True, noeud=True):
    x, y, z = V(cote)/2
    o.boite((0, 0, z), cote, .031, teinte, TOILE, sommet=.022, n=5)
    plis = rgb(teinte)*[.917, .892, .891]
    for s in (-1, 1):
        # Les triangles des rabats passent sous la ficelle.
        for u in (-1, 1):
            o.facette([(s*(x+.0008), u*(y-.025), .023), (s*(x+.0008), u*(y-.025), 2*z-.023),
                       (s*(x+.0008), u*.003, z)], .0017, plis)
    for i, (l, angle) in enumerate(((x, 0), (y, 90))):
        with o.repere((0, 0, 0), (0, 0, angle)):
            # Le cordon inférieur au contact du sol s'aplatit.
            trajet = []
            for j, (cx, cz) in enumerate(((l, 2*z), (-l, 2*z), (-l, 0), (l, 0))):
                rv = .021
                t = np.linspace(0, PI/2, 7)+j*PI/2
                xx = cx-np.sign(cx)*.018+(.024+.002*i)*cos(t)
                zz = (cz-rv+.001+(.024+.005*i)*sin(t)) if cz else .021+.014*sin(t)
                trajet.extend(np.stack([xx, np.zeros_like(t), zz], axis=-1))
            o.cordon(trajet, .0068, LAIT, TOILE, n=9, boucle=True, guide=(0, 1, 0))
    if noeud:
        boucle_ficelle(o, (0, 0, 2*z+.004))
    if etiquette:
        with o.repere((x*.50, -y-.001, 1.14*z), (90, -4, 0), min(x/.327, z/.15)):
            o.boite((0, 0, 0), (.224, .140, .005), .012, LAIT)
            timbre(o, (.050, .003, .0022), .961, variante)
            cachet(o, .017, .016, .0032, .033, ESTAMPE)
            bordure(o, -.093, -.05, .024, 8, .0028, (PAON, BRIQUE), .0045)


def avion(o, variante=0):
    # Un seul pli central porte l'avion, les bords sont rabattus au bout des ailes.
    couleurs = [(LAIT, AZUR, BRIQUE), (AZUR, PAON, SEL), ('F19D70', BRIQUE, LAIT)]
    dessus, dessous, filet = couleurs[variante % 3]
    for s in (-1, 1):
        with o.repere(taille=(1, s, 1)):
            a = [.345, .004, .023]
            b = [-.285, .012, .108]
            c = [-.285, .222, .156]
            d = [-.182, .244, .146]
            o.facette([a, b, c], .0049, dessus)
            o.facette([a, c, d], .0049, dessus)
            o.facette([a, b, [-.267, .005, .006], [.326, .003, .004]], .0055, dessous)
            o.facette([c, d, [-.26, .225, .201]], .0041, filet)
            ligne = [V(a)*.15+V(c)*.85, V(a)*.15+V(b)*.85, V(a)*.215+V(b)*.785, V(a)*.215+V(c)*.785]
            o.facette(V(ligne)+[0, 0, .0032], .0022, filet)


def buvard(o):
    """Ecritoire en trois épaisseurs, origine au centre du bord supérieur."""
    # Le buvard repose sur le registre. La reliure enveloppe son dos et
    # les cahiers dépassent entre les deux couvertures.
    o.boite((0, 0, -.5925), (7.55, 7.55, .115), .344, '35676E', TOILE,
            sommet=.030, n=14)
    o.boite((-.027, 0, -.361), (7.337, 7.218, .367), .218, 'E2BC89', TOILE,
            sommet=.017, n=12)
    o.boite((-3.609, 0, -.384), (7.272, .491, .405), .173, '305963', TOILE,
            sommet=.094, n=10, angles=(90, 0, 90))
    for j in range(7):
        z = -.212-.049*j
        for direction in (-1, 1):
            o.boite((-.051, direction*3.609, z), (6.852, .017, .015),
                    .007, 'F2D39D' if j % 3 else 'F5DCAA', n=3)
        o.boite((3.639, .0, z), (.018, 6.719, .015), .007, 'F4D59E', n=3)
    for y in (-2.85, -2.72, 2.72, 2.85):
        o.boite((-3.814, y, -.380), (.026, .054, .269), .011, OCRE, TOILE, n=4)
    o.boite((0, 0, -.130), (7.59, 7.59, .119), .345, '35676E', TOILE, sommet=.033, n=16)
    o.boite((0, 0, -.068), (7.486, 7.49, .081), .280, 'D3AA7D', TOILE, sommet=.015, n=14)
    o.boite((0, 0, -.024), (7.555, 7.555, .048), .292, 'F6E6CA', TOILE, sommet=.009, n=18)
    for i in range(4):
        with o.repere(angles=(0, 0, 90*i)):
            bordure(o, -3.27, -3.59, .274, 24, .001, ('C58E76', '7AABA8'), .041)
            o.boite((0, -3.47, .00065), (6.72, .0085, .0012), .0040, 'DFC7AA', n=2)
            for j, (z, col) in enumerate(((-.056, 'E8CA9C'), (-.079, 'EBC995'), (-.095, 'D8B487'))):
                o.boite((0, -3.746, z), (6.92, .012, .008), .0038, col, n=2)
            o.cordon([[-3.39, -3.792, -.142], [3.39, -3.792, -.142]], .0082, 'DDB67E', TOILE)


def liasse(o):
    """Petit paquet de courrier serré par de la ficelle, vue des deux faces."""
    for j in range(7):
        a = (3, -6, 2, -1, 5, -2, 0)[j]
        with o.repere((-.008*cos(3*j), .003*sin(j), .005+.016*j), (0, 0, a)):
            enveloppe(o, j % 3, j < 5)
    for s in (-1, 1):
        trajet = []
        for j, (cx, cz) in enumerate(((.153, .119), (-.153, .119), (-.153, 0), (.153, 0))):
            a = np.linspace(0, PI/2, 8)+j*PI/2
            y = cx-np.sign(cx)*.016+.015*cos(a)
            z = cz-np.sign(cz-.05)*.018+.012*sin(a)
            z += .012*(cz > .05)
            trajet.extend(np.stack([np.full(len(a), s*.014), y, z], axis=-1))
        o.cordon(trajet, .006, MANDARINE, TOILE, n=9, boucle=True, guide=(1, 0, 0))
    boucle_ficelle(o, (0, .005, .116), .75, MANDARINE)
