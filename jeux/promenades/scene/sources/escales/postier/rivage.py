"""Une carte pliante du large, son timbre et sa cale en bois."""
import numpy as np
from pate import V, sin, cos, TOILE, BOIS
from papier import LAIT, SEL, PAON, ESTAMPE, ETAIN, BRIQUE, EAU, cachet, oiseau, timbre

def volet_papier(o, x0, x1, base, haut, y, couleur, profondeur=.018, n=68):
    """Découpe d'une feuille sous une courbe, avec un chant de papier visible."""
    x = np.linspace(x0, x1, n)
    z = haut(x)
    grilles = []
    for a, b in ((y, base), (y-profondeur, base), (y-profondeur, z), (y, z)):
        grilles.append(np.column_stack(np.broadcast_arrays(x, a, b)))
    p = V(grilles).transpose(1, 0, 2)
    # Pli franc sur le haut. Un petit biseau empêche l'ombre de casser sur la face.
    suivant = np.roll(p, -1, axis=1)
    contour = np.stack([.98*p+.02*suivant, .02*p+.98*suivant], axis=2)
    o.peau(contour.reshape(len(p), -1, 3), couleur, TOILE)


def socle(o):
    # Le pied biseauté reçoit la carte dans une rainure de 31 mm.
    o.boite((0, 0, .034), (1.116, .258, .068), .052, 'B57745', BOIS, sommet=.014, n=6)
    for s in (-1, 1):
        o.boite((0, s*.065, .087), (1.106, .090, .062), .030, 'CC924F', BOIS, sommet=.014, n=6)


def illustration(o):
    # Le rivage est construit en couches de papier. Les bâtiments restent
    # en relief et les vagues ont une tranche de couleur différente du ciel.
    o.boite((0, 0, .674), (1.643, 1.245, .028), .054, LAIT, TOILE, sommet=.004,
            n=6, angles=(90, 0, 0))
    o.boite((0, -.017, .690), (1.528, 1.098, .017), .029, 'BBD7CE', TOILE,
            sommet=.003, n=5, angles=(90, 0, 0))
    o.boule((-.272, -.032, .907), (.192, .012, .192), 'F7C879', TOILE, n=64)
    # Les entretoises, dissimulées par chaque couche vue de face, gardent
    # les profils lisibles en oblique et les solidarisent avec le fond.
    for a in (-.641, -.41, -.065, .32, .585):
        o.boite((a, -.101, .246), (.078, .166, .118), .007, 'D6AD74', TOILE,
                sommet=.005, n=3)
    for x, z, k in [(-.565, 1.058, .88), (.495, 1.038, .74), (-.057, 1.147, .45)]:
        with o.repere((x, -.043, z), taille=k):
            o.boite((0, .018, -.008), (.162, .039, .035), .008, LAIT, TOILE, n=3)
            for a, b, r in ((-.096, .007, .063), (-.026, .035, .077), (.07, .007, .06)):
                o.boule((a, -.001, b), (r, .011, r*.75), SEL, TOILE, n=22)
            o.boite((-.012, -.006, -.021), (.316, .043, .020), .020, SEL, TOILE,
                    n=5, angles=(90, 0, 0))
    for x, z, t in [(-.051, .943, .060), (.049, 1.011, .044), (-.107, 1.027, .032)]:
        with o.repere((x, -.026, z), (90, 0, 0)):
            oiseau(o, (0, 0, 0), t, ESTAMPE)
    volet_papier(o, -.756, .756, .158, lambda x: .548+.138*cos(4.5*x-2.6)+.026*sin(14*x),
                  -.034, '93BDB2')
    volet_papier(o, -.754, .754, .158, lambda x: .466+.15*cos(3.84*x+2.56)+.012*sin(25*x),
                  -.057, '75A7A4')
    # Un phare en carton rayé. Lanterne rousse sous son toit de zinc.
    with o.repere((.276, -.084, .589), (0, 0, -6)):
        for i in range(5):
            z, d = .079*i, .154-.012*i
            o.facette([(-d/2, 0, z), (d/2, 0, z), ((d-.012)/2, 0, z+.079),
                       (-(d-.012)/2, 0, z+.079)], .036-.0008*i, [LAIT, 'BE6150'][i % 2])
        o.boite((0, .040, .185), (.074, .063, .36), .008, 'D6AD74', TOILE)
        o.boite((0, -.004, .392), (.159, .023, .074), .007, ETAIN, TOILE, angles=(90, 0, 0))
        o.boite((0, -.007, .439), (.085, .072, .043), .003, 'FFE28E', TOILE, angles=(90, 0, 0))
        for x in (-.046, .046):
            o.boite((x, -.023, .438), (.012, .075, .024), .003, ESTAMPE, TOILE, angles=(90, 0, 0))
        o.facette([(-.075, 0, .474), (.075, 0, .474), (0, 0, .538)], .057, BRIQUE)
        o.boule((0, 0, .539), .011, ESTAMPE, TOILE, n=16)
        for z, w in [(.063, .032), (.190, .014), (.355, .012)]:
            o.boite((0, -.018, z), (w, .037, .008), .0055, ETAIN, TOILE, angles=(90, 0, 0))
    volet_papier(o, -.754, .754, .16,
                 lambda x: .396+.284*np.exp(-((x-.387)/.357)**2)+.014*cos(21*x),
                 -.127, '54877B')
    for i, ton in enumerate(('679E9E', '4A8992', '417681')):
        volet_papier(o, -.752, .752, .164, lambda x: .452-.072*i+.035*sin(11*x+2*i+.23)+.014*sin(22*x),
                     -.15-.023*i, ton)
    for x, z, l in [(-.53, .380, .17), (.397, .351, .086), (.421, .267, .083), (-.32, .254, .119)]:
        o.boite((x, -.214, z), (l, .009, .004), .004, EAU, TOILE, n=3, angles=(90, 0, 0))


def carte(o):
    socle(o)
    with o.repere((0, 0, .010), (-5, 0, 0)):
        illustration(o)
        # Une ligne verticale sépare les deux volets au dos de la carte.
        with o.repere((0, .015, .70), (90, 0, 180)):
            timbre(o, (.586, .396, 0), 2.45)
            cachet(o, .464, .363, .0015, .104, ESTAMPE)
            o.boite((0, -.023, .001), (.007, .904, .003), .003, 'D6B38C')
            for i, y in enumerate((.12, .028, -.064, -.156)):
                o.boite((.379, y, .001), (.534-.096*(i == 3), .006, .003), .0025, 'D6B38C')
            for x, y, t in [(-.487, .253, .095), (-.306, .326, .052), (-.362, .189, .058)]:
                oiseau(o, (x, y, .003), t, PAON)
