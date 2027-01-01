"""Boîte à lettres. Fente traversante et volet de levée ouvert à l'arrière."""
import numpy as np
from pate import V, PI, sin, cos, METAL
from papier import LAIT, ETAIN, BRIQUE, enveloppe

GARANCE = 'B64332'
VERMILLON = 'CF513A'
LIE = '96322D'
FONTE = '3B4645'
NOIR = '3A2D2A'
CUIVRE = 'DE9C4B'
OR = 'F8C571'


def virole(o, z0, z1, a0, a1, r, epaisseur, couleur, n=40):
    """Secteur ouvert. Les jambages épais prolongent la face intérieure."""
    a = np.linspace(a0, a1, n)
    coin = min(.005, epaisseur*.24, (z1-z0)*.24)
    section = V([(r-epaisseur, z0+coin), (r-epaisseur+coin, z0), (r-coin, z0),
                 (r, z0+coin), (r, z1-coin), (r-coin, z1),
                 (r-epaisseur+coin, z1), (r-epaisseur, z1-coin)])
    x = sin(a)[:, None]*section[:, 0]
    y = -cos(a)[:, None]*section[:, 0]
    o.peau(np.stack((x, y, np.broadcast_to(section[:, 1], x.shape)), axis=2), couleur, METAL)


def tour(o, bas, haut, coul, r=.293, interieur=.266):
    o.profil([(bas, interieur+.004), (bas, r-.004), (bas+.004, r),
              (haut-.004, r), (haut, r-.004), (haut, interieur+.004),
              (haut-.004, interieur), (bas+.004, interieur)], coul, METAL, n=86, boucle=True)


def insigne(o):
    # Plaque en laiton émaillé, bombée comme le fût.
    for s in (-1, 1):
        for i in range(3):
            a = .26
            b = .753-.091*i
            t = np.linspace(a, b, 20)
            u = (t-a)/(b-a)
            x, y = .303*sin(t)*s, -.303*cos(t)
            z = .633+.031*u-.032*i+.004*sin(u*PI)
            o.cordon(np.column_stack([x, y, z]), .004+.01*cos(u*1.50)**.55, OR, METAL, n=12,
                     guide=(0, 0, 1), plat=1.09)
    with o.repere((0, -.301, .606), (90, 0, 0)):
        o.boite((0, 0, 0), (.195, .137, .024), .019, CUIVRE, METAL, sommet=.006, n=5)
        o.boite((0, 0, .011), (.173, .115, .008), .010, OR, METAL, n=4)
        o.cordon([[-.084, .048, .014], [0, -.011, .016], [.084, .048, .014]], .0048, LIE, METAL)
        for s in (-1, 1):
            o.cordon([[s*.082, -.051, .014], [s*.026, .004, .016]], .0032, LIE, METAL)


def volet(o):
    # Un demi-cylindre indépendant, articulé sur les deux petits gonds.
    t = .804
    x, y = .299*sin(t), .299*cos(t)
    for z in (.335, .716):
        with o.repere((x, y, z)):
            o.profil([[-.063, .011], [-.059, .019], [-.046, .019], [-.044, .014],
                      [.044, .014], [.048, .019], [.059, .019], [.063, .011]], CUIVRE, METAL, n=24)
            o.anneau((0, 0, .012), .014, .0028, LIE, METAL, n=22, m=6)

    with o.repere((x, y, .0), (0, 0, -57)):
        with o.repere((-x, -y, 0)):
            virole(o, .274, .800, PI-t, PI+t, .298, .022, GARANCE, n=46)
            for z in (.297, .779):
                virole(o, z-.010, z+.01, PI-t+.05, PI+t-.05, .302, .007, LIE)
            for s in (-1, 1):
                with o.repere((0, 0, 0), (0, 0, s*39)):
                    o.cordon([[0, .298, .298], [0, .298, .78]], .0052, LIE, METAL)
            with o.repere((-.140, .267, .548), (0, 0, 27)):
                o.boule((0, 0, 0), (.044, .012, .060), CUIVRE, METAL, n=28)
                o.boule((0, .014, .009), (.011, .003, .011), NOIR, n=16)
                o.boite((0, .014, -.007), (.012, .025, .004), .004, NOIR, METAL, angles=(90, 0, 0))
            with o.repere((-.10, .267, .417), (0, 0, 21)):
                o.cordon([[-.06, 0, 0], [-.06, .048, 0], [-.04, .063, 0], [.04, .063, 0],
                          [.06, .048, 0], [.06, 0, 0]], .010, CUIVRE, METAL, pas=28, n=12)
        # La bride rejoint le chant, à l'axe du volet.
        for z in (.335, .716):
            o.boite((-.015, .015, z), (.056, .025, .052), .009, OR, METAL, angles=(0, 0, -36))


def colonne(o):
    # Socle évasé, gorge de la fonderie, bagues rapportées.
    o.profil([[0, .326], [.004, .344], [.013, .351], [.037, .351], [.049, .347],
              [.055, .331], [.068, .328], [.078, .322], [.097, .310], [.132, .304],
              [.15, .297], [.168, .296]], FONTE, METAL, n=96, pas=2)
    for z, r, e, c in ((.049, .342, .005, CUIVRE), (.140, .299, .009, FONTE),
                       (.167, .295, .007, OR), (.262, .293, .009, LIE),
                       (.811, .294, .008, LIE), (.837, .299, .007, OR),
                       (1.062, .299, .009, CUIVRE)):
        o.anneau((0, 0, z), r, e, c, METAL, n=88)
    o.profil([[.158, .279], [.179, .294], [.239, .294], [.259, .292], [.272, .279]], GARANCE, METAL, n=86)
    virole(o, .252, .827, -PI+.797, PI-.797, .293, .029, GARANCE, n=88)
    tour(o, .809, .914, GARANCE, r=.297, interieur=.264)
    virole(o, .896, 1.058, .705, 2*PI-.705, .292, .026, GARANCE, n=84)
    tour(o, 1.023, 1.09, VERMILLON, r=.298, interieur=.263)
    virole(o, .898, .922, -.73, .73, .325, .067, LIE, n=36)
    virole(o, 1.017, 1.044, -.817, .817, .36, .088, VERMILLON, n=40)
    virole(o, 1.011, 1.032, -.807, .807, .3628, .015, LIE, n=40)
    for s in (-1, 1):
        with o.repere((0, 0, 0), (0, 0, s*41)):
            o.boite((0, -.294, .969), (.038, .054, .139), .013, LIE, METAL)
            o.boule((0, -.320, .951), .006, CUIVRE, METAL, n=14)
    # Lettre en cours de dépôt, pli tourné vers celui qui s'approche.
    with o.repere((-.016, -.365, .958), (17, -3, -6), .746):
        enveloppe(o, 0, True)
    o.profil([[1.071, .279], [1.080, .321], [1.092, .337], [1.109, .339],
              [1.122, .336], [1.133, .320], [1.138, .306], [1.155, .301],
              [1.192, .279], [1.239, .225], [1.269, .162], [1.284, .088],
              [1.286, .027]], VERMILLON, METAL, n=96, pas=3)
    o.anneau((0, 0, 1.135), .314, .0056, LIE, METAL, n=94)
    o.profil([[1.281, .067], [1.292, .07], [1.299, .060], [1.304, .032],
              [1.325, .030], [1.329, .042]], CUIVRE, METAL, n=42)
    o.boule((0, 0, 1.349), (.051, .051, .045), OR, METAL, n=32)
    insigne(o)
    # Plaque d'heure à pictogramme de cadran, avec ses quatre rivets.
    with o.repere((0, -.290, .406), (90, 0, 0)):
        o.boite((0, 0, .004), (.147, .112, .020), .029, LIE, METAL, n=6)
        o.boite((0, 0, .015), (.120, .090, .007), .019, LAIT, METAL, n=6)
        for x in (-.049, .049):
            for y in (-.033, .033):
                o.boule((x, y, .019), .0042, CUIVRE, METAL, n=12)
        o.anneau((0, 0, .019), .031, .0027, ETAIN, METAL, n=36, m=8)
        o.cordon([[.016, .011, .020], [0, 0, .020], [0, .023, .020]], .0033, ETAIN, METAL, n=8)
        o.boule((0, 0, .022), .0048, BRIQUE, n=12)
    # Pile de lettres visibles par la trappe de levée.
    for i, a in enumerate((-8, 11, -2, -15, 7, 12, 0, -3, 5)):
        with o.repere((.017*sin(i), .085+.01*cos(i*2), .272+.014*i), (0, 0, a), .72+.031*(i % 3)):
            enveloppe(o, i % 3, i == 8)
    volet(o)
