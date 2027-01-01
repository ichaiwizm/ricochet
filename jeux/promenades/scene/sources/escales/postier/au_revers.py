"""L'envers de l'écritoire. Un chaton endormi dans la corbeille du courrier."""
import numpy as np
from pate import TAU, cos, sin, courbe, teinte, TOILE, METAL, BOIS
from papier import OCRE, LAIT, BRIQUE, KRAFT, AZUR, PAON, enveloppe, oiseau

ROUX = 'DA7535'
OR = 'EB9346'
ROBE = 'E89044'
RAYURE = 'AD5327'
LAINE = 'FFE1AF'
MINE = '492523'
MUSEAU = 'C76455'


def oreille(o):
    # Le pli de l'oreille est amené vers l'avant du crâne.
    with o.repere((.133, -.007, .111), (8, 18, 0)):
        o.profil([[-.064, .096, .055], [-.002, .089, .051], [.031, .070, .045],
                  [.074, .042, .027], [.100, .023, .017], [.111, .012, .012], [.114, .006, .004]],
                 ROBE, pas=3, n=40)
        o.profil([[-.007, .056, .016, 0, -.044], [.01, .056, .023, 0, -.036],
                  [.061, .031, .014, .001, -.026], [.085, .011, .008, 0, -.020],
                  [.09, .004, .003, 0, -.018]], 'ED9E79', pas=3, n=32)


def tete(o):
    # Le V de poils crème remonte du menton à la truffe.
    def dessin(p):
        x, y, z = p.T
        v = (-(z+.001)-abs(x)*.66+.017*cos(27*x))*26
        poil = teinte(ROBE, LAINE, np.clip(v+.48, 0, 1))
        m = np.maximum(0, 1-abs(x*.94/(.85+z)-.055*sin(18*z))/.022)
        rayures = np.maximum(m, (1-abs(abs(x)-.051+.16*(z-.12))/.019))
        retour = np.maximum(0, 1-abs(z+.024+.012*cos(x*11))/.016)
        poids = np.maximum(np.clip(rayures*3, 0, 1)*np.clip(18*(z-.082), 0, 1),
                           retour*np.clip(26*(abs(x)-.154), 0, 1))
        return teinte(poil, RAYURE, poids)
    o.boule((0, 0, 0), (.218, .169, .171), dessin, n=104, h=60, exposant=.90)
    for s in (-1, 1):
        with o.repere(taille=(s, 1, 1)):
            oreille(o)
            t = np.linspace(-1, 1, 22)
            x = .088+t*.032
            z = .012-.0085*(1-t*t)
            y = -.170*(1-(x/.218)**(2/.9)-abs(z/.171)**(2/.9))**.45
            o.cordon(np.column_stack([x, y, z]), .001+.0031*(1-t*t)**.52, MINE, n=12)
            o.boule((.034, -.153, -.045), (.054, .031, .044), LAINE, n=32)
            for x, z in ((.049, -.052), (.062, -.045), (.054, -.034)):
                o.boule((x, -.181, z), .003, ROUX, n=12)
            for i in range(3):
                o.cordon([[.119, -.135, -.043-.012*i], [.166, -.15, -.035-.019*i],
                          [.248, -.169, -.027-.030*i]], np.linspace(.0028, .0012, 20),
                         LAINE, n=8, pas=20)
            o.cordon([[0, -.186, -.053], [.010, -.184, -.062], [.027, -.184, -.063]],
                     .0019, '934736', pas=12, n=8)
    o.boule((0, -.184, -.032), (.022, .012, .014), MUSEAU, n=28, exposant=.79)
    o.cordon([[0, -.186, -.036], [0, -.186, -.056]], .0025, '934736', n=8)


def chaton(o):
    def dos(p):
        x, y, z = p.T
        u = (x-.065)+.026*sin(14*y)-.14*y
        extremite = np.clip((y+.054)*8+.84, 0, 1)
        m = np.maximum(0, .34+.72*cos(46*u))
        return teinte(OR, 'BB5926', (m**1.2)*extremite*np.clip((z-.105)*9, 0, 1))
    o.boule((.057, .046, .148), (.334, .251, .161), dos, n=108, h=54, exposant=.92,
            angles=(0, 0, -17), modelage=lambda p: p*[1, 1, .916])
    # La large patte repliée soutient le menton. Détail des coussinets
    # sur la plus basse, tournée vers le rebord de la corbeille.
    o.boule((.173, -.086, .130), (.161, .141, .119), 'E8873B', n=42)
    for x, z in [(-.236, .090), (-.074, .103)]:
        o.boule((x, -.224, z), (.065, .097, .058), LAINE, n=32)
        for i in range(3):
            o.boule((x+.032*(i-1), -.291+.006*abs(i-1), z), (.025, .038, .034), LAINE, n=20)
        for a in (-.016, .016):
            o.cordon([[x+a, -.324, z-.006], [x+a, -.323, z+.012], [x+a, -.312, z+.022]],
                     .0019, 'DEAC7B', n=8, pas=9)
    with o.repere((-.167, -.119, .253), (-32, -11, 12)):
        tete(o)
    # Le bout de la queue suit le pli de la couverture et revient vers les pattes.
    trajet = courbe([[.307, .126, .145], [.353, .032, .106], [.343, -.11, .082],
                      [.270, -.215, .093], [.161, -.235, .107], [.090, -.231, .135],
                      [.056, -.202, .144]], 76)
    u = np.linspace(0, 1, len(trajet))
    def zebrures(p):
        # Les bandes sont perpendiculaires à la queue et s'arrêtent au pinceau.
        t = np.r_[np.repeat(u, 26), 0, 1]
        roux = teinte('E89243', RAYURE, np.clip(.22+.89*sin(t*34), 0, 1))
        return teinte(roux, LAINE, np.clip((t-.805)*35, 0, 1))
    o.cordon(trajet, .061-.029*u**7, zebrures, n=26, guide=(0, 0, 1))
    o.boule(trajet[-1], .034, LAINE, n=26)


def corbeille(o):
    o.boite((0, 0, .029), (.884, .695, .058), .068, PAON, TOILE, sommet=.016, n=7)
    for s in (-1, 1):
        o.boite((s*.426, 0, .149), (.035, .622, .266), .015, PAON, TOILE, sommet=.007)
        o.boite((s*.426, 0, .282), (.043, .635, .029), .016, AZUR, TOILE)
        o.boule((s*.445, -.246, .155), (.008, .016, .016), OCRE, METAL, n=16)
    o.boite((0, .315, .158), (.836, .041, .286), .016, PAON, TOILE)
    o.boite((0, .322, .298), (.851, .048, .031), .018, AZUR, TOILE)
    o.boite((0, -.316, .078), (.836, .041, .107), .014, PAON, TOILE)
    o.boite((0, -.322, .133), (.862, .048, .021), .016, AZUR, TOILE)
    # Quelques lettres ouvertes donnent au chat une literie de papier.
    for i, x in enumerate([-.16, .15]):
        for j in range(4):
            with o.repere((x+.014*sin(j), .07*cos(i*3+j), .056+j*.015), (0, 0, 6*(-1)**(j+i)), .99):
                enveloppe(o, (i+j) % 3, j < 3)
    o.boite((0, 0, .124), (.789, .586, .030), .089, 'F9DFC1', TOILE, sommet=.012, n=7)
    o.boite((0, -.343, .081), (.246, .069, .015), .012, OCRE, METAL, n=5, angles=(90, 0, 0))
    o.boite((0, -.351, .081), (.215, .044, .003), .006, LAIT, TOILE, angles=(90, 0, 0))
    with o.repere((0, -.354, .081), (90, 0, 0)):
        oiseau(o, (0, -.007, 0), .043, PAON)


def bobine(o):
    o.profil([[0, .116], [.008, .123], [.020, .123], [.028, .115], [.029, .067],
              [.226, .067], [.227, .115], [.235, .123], [.25, .123], [.258, .114],
              [.258, .037], [.25, .031], [.008, .031], [0, .037]], KRAFT, BOIS,
             n=58, boucle=True)
    t = np.linspace(0, TAU*16, 410)
    r = .097+.003*cos(2*t+.13)
    p = np.column_stack([r*cos(t), r*sin(t), .037+.179*t/t[-1]])
    o.cordon(p, .008, LAIT, TOILE, n=10, guide=[0, 0, 1])
    o.cordon(p+.006*np.column_stack([sin(6*t)*cos(t), sin(6*t)*sin(t), cos(6*t)]),
             .003, BRIQUE, TOILE, n=8, guide=[0, 0, 1])
    o.cordon([[.09, -.015, .212], [.13, -.069, .206], [.189, -.120, .121],
              [.22, -.174, .020], [.288, -.223, .009], [.33, -.184, .007],
              [.35, -.084, .008]], .0067, LAIT, TOILE, pas=30, n=10)
