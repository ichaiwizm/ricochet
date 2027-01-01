"""Milo, lapin du courrier. Les joues sont peintes dans la masse de la pâte."""
import numpy as np
from pate import V, TOILE, METAL, teinte, courbe

PECHE = 'FFE8C6'
BLANC = 'FFF2D7'
ROSE = 'ED927A'
CERISE = 'B8594A'
CAFE = '432626'
LAITON = 'F9BD58'
ENCRE = '183751'
MARINE = '245175'


def oreille(o, s):
    """Parcours distincts, depuis la base cachée sous la casquette jusqu’au pli du bout."""
    if s == 1:
        axe = [[.148, .048, 1.53], [.203, .057, 1.688], [.266, .085, 1.86],
               [.342, .059, 1.95], [.429, -.023, 1.958], [.465, -.084, 1.899]]
    else:
        axe = [[-.156, .063, 1.53], [-.180, .055, 1.685], [-.212, .080, 1.885],
               [-.240, .085, 2.060], [-.256, .044, 2.135]]
    # La largeur est transportée le long de l’oreille. Le creux reste rose sous le pli.
    p = courbe(axe, 61)
    u = np.linspace(0, 1, len(p))
    r = .100*np.maximum(.0003, np.sin(u*np.pi))**.45*(.77+.36*u)
    r[:17] = np.maximum(.050, r[:17])
    g = V([0, -1, 0])
    t = np.gradient(p, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    b = g-(t@g)[:, None]*t
    b /= np.linalg.norm(b, axis=1, keepdims=True)
    o.cordon(p, r, PECHE, n=52, guide=g, plat=.60, exposant=.92)
    c = slice(11, 57)
    rayon = .061*np.maximum(.0002, np.sin(np.linspace(0, np.pi, len(p[c]))))**.49
    o.cordon((p+.50*r[:, None]*b)[c], rayon, ROSE, n=38, guide=g, plat=.283)


def casquette(o):
    """Bandeau, galon, visière courbée et écusson émaillé en forme de lettre ailée."""
    with o.repere((0, -.047, 1.533), (4, -4, 1)):
        o.profil([[-.028, .256, .229], [-.014, .262, .232], [.035, .255, .222],
                  [.069, .239, .212], [.076, .21, .182]], ENCRE, TOILE, n=86, pas=3)
        o.profil([[.022, .254, .225], [.041, .282, .237], [.067, .28, .236],
                  [.106, .251, .211], [.131, .217, .181], [.145, .159, .133],
                  [.152, .084, .074], [.154, .007, .004]], MARINE, TOILE, n=84, pas=5)
        o.anneau((0, 0, .040), (.279, .237), .006, LAITON, METAL, n=92)
        o.anneau((0, 0, -.016), (.262, .233), .005, MARINE, TOILE, n=92)
        o.boule((0, 0, .152), (.038, .034, .012), LAITON, METAL)
        def plier(p):
            p[..., 2] += 1.41*(1.-p[..., 0]**2)-.76+p[..., 1]*.49
            return p
        o.boule((0, -.183, -.016), (.242, .153, .014), ENCRE, TOILE, n=68, exposant=.74, modelage=plier)
        for s in (-1, 1):
            o.boule((s*.225, -.119, .009), (.015, .009, .015), LAITON, METAL, angles=(0, 0, s*58))
            for k in range(2):
                o.cordon([[s*.042, -.241, .064-k*.017], [s*(.093-k*.019), -.225, .071-k*.019]],
                         .0054, LAITON, METAL)
        o.boite((0, -.241, .065), (.096, .057, .013), .011, LAITON, METAL, angles=(90, 0, 0))
        o.cordon([[-.045, -.248, .088], [0, -.250, .053], [.045, -.248, .088]], .0045, ENCRE, TOILE)


def minois(o):
    rayon = V([.354, .292, .313])
    expo = .90
    def rond(p):
        p[..., 0] *= (1-.112*p[..., 2])
        return p

    def teinter(p):
        x, y, z = np.abs(p).T
        a = np.exp(-((x-.224)/.079)**2-((z-1.228)/.053)**2)
        b = np.exp(-((x-.166)/.178)**2-((z-1.49)/.19)**2)
        return teinte(teinte(BLANC, 'ECC9A1', b*.55), 'FC8877', a*.76*(p[:, 1]<0))

    def face(x, z):
        h = (z-1.322)/rayon[2]
        u = x/(rayon[0]*(1-h*.112))
        return -rayon[1]*max(.01, 1-abs(u)**(2/expo)-abs(h)**(2/expo))**(expo/2)

    with o.repere((0, -.028, 0), (0, 2.5, 6)):
        o.boule((0, 0, 1.322), rayon, teinter, n=144, h=98, exposant=expo, modelage=rond)
        for s in (-1, 1):
            oreille(o, s)
            # Une amande d’encre, un point de miel et une touche de lumière.
            with o.repere((s*.153, face(.153, 1.316), 1.316), (0, 0, s*22)):
                o.boule((0, -.001, 0), (.039, .017, .055), '8F5137', n=44)
                o.boule((-s*.003, -.004, .005), (.0355, .018, .050), CAFE, n=48)
                o.boule((-.011, -.020, .025), .010, 'FFF9E5', n=20)
                o.boule((.014, -.019, -.004), .0045, 'F5C47E', n=14)
            # Sourcils et points du museau.
            z = 1.408+(s==1)*.012
            arcade = [[s*x, face(x, z+v), z+v] for x, v in ((.126,.006),(.15,.012),(.175,.006))]
            o.cordon(arcade, .008, 'BA7757', pas=16)
            o.boule((s*.054, -.263, 1.217), (.091, .065, .069), BLANC, n=46)
            for x, y, h in ((.077, -.326, 1.22),(.09, -.323, 1.204),(.104, -.316, 1.221)):
                o.boule((x*s, y, h), .0043, 'BC8059', n=12)
            o.cordon([[0, -.315, 1.219], [s*.014, -.318, 1.198], [s*.037, -.324, 1.191],
                      [s*.058, -.321, 1.184+.017]], .0042, '834238', pas=25)
        o.boule((0, -.319, 1.247), (.036, .018, .026), CERISE, n=36, exposant=.74,
                modelage=lambda p: p* np.stack([1+.30*p[..., 2],np.ones_like(p[..., 2]),np.ones_like(p[..., 2])],-1))
        o.boule((-.011, -.335, 1.256), (.009, .003, .005), 'FFCFB1', n=16)
        o.cordon([[0, -.320, 1.244], [0, -.319, 1.214]], .004, CAFE)
        casquette(o)
