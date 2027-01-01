"""Toile de coton, coupe des habits et accessoires d'une figurine en pâte modelée."""
import numpy as np
from scipy.interpolate import PchipInterpolator
from skimage.measure import marching_cubes
from pate import V, sin, cos, courbe, apres, TOILE, METAL
from minois import minois, PECHE, LAITON

LAGON = 'CE492E'
GANSE = '943221'
MENTHE = 'F69A59'
SABLE = '245175'
MOKA = '213955'
CUIR = '1E545C'
ROUILLE = '173449'
MIEL = '28817E'
FIL = 'FFDB9D'
IVOIRE = 'FDECC9'
CRAIE = 'FFF2DD'
CAOUTCHOUC = '53382E'
PULL = V([
    [.497, .238, .185], [.502, .256, .206], [.513, .269, .217], [.533, .273, .218],
    [.582, .270, .213], [.677, .255, .202], [.744, .245, .194], [.836, .249, .189],
    [.894, .259, .179], [.947, .249, .164], [.982, .215, .148], [1.01, .169, .131],
    [1.024, .128, .106], [1.032, .10, .088]])
TRICOT = PchipInterpolator(PULL[:, 0], PULL[:, 1:])


def bras(o, variante):
    """Les petites pattes se replient vers l’intérieur de la manche."""
    def pencher(p):
        p[..., 0] -= (.33+.20*variante)*np.square(p[..., 2])
        p[..., 1] += .28*p[..., 2]
        return p
    o.boule((.378, -.030, .64), (.068, .081, .186), PECHE, n=44, modelage=pencher)
    # La manche rejoint le poignet par une coupe oblique. L’épaule passe par-dessus.
    a = -.082-.021*variante
    o.profil([[.56,.075,.075,.377,a], [.566,.083,.086,.377,a], [.589,.085,.089,.377,a+.007],
              [.606,.084,.093,.376,a+.012], [.664,.081,.099,.367,-.031], [.724,.079,.092,.331,-.002],
              [.749,.065,.083,.319,.002]], LAGON, TOILE, n=56, pas=3)
    o.anneau((.377, a+.003, .580), (.085, .087), .0052, 'FFD489', TOILE, n=56)
    with o.repere((.374, a, .508), (-10, 4, 0)):
        o.boule((0, 0, 0), (.077, .081, .089), PECHE, n=44)
        o.boule((-.049, -.052, .022), (.043, .048, .052), 'FFF3DA', n=35)
        for i in (-1, 0, 1):
            o.boule((.012, i*.036-.016, -.046+.010*abs(i)), (.059, .037, .044), 'FFEACC', n=28)


def chaussures(o, variante):
    with o.repere((.145, .025-.054*variante, 0), (0, 0, 14+6*variante)):
        def bout(p, a):
            y = p[:, :, 1]
            p[:, :, 0] *= 1-.19*(y+.057)/.216-.045*cos(a*3)
            return p
        def coupe(l, couleur):
            o.profil([[z, rx, ry, 0, y] for z, rx, ry, y in l], couleur, TOILE,
                     n=64, pas=3, exposant=.81, deformation=bout)
        coupe([(0, .101, .183, -.059), (.004, .116, .195, -.059),
               (.012, .119, .198, -.059), (.031, .119, .198, -.059), (.037, .118, .196, -.059)],
              CAOUTCHOUC)
        coupe([(.029, .116, .192, -.059), (.032, .1196, .198, -.059),
               (.039, .121, .201, -.059), (.057, .12, .201, -.059), (.063, .117, .199, -.059),
               (.066, .114, .196, -.059)], IVOIRE)
        coupe([(.045, .117, .197, -.059), (.060, .117, .197, -.059),
               (.085, .116, .194, -.059), (.11, .112, .187, -.053),
               (.126, .109, .171, -.042), (.137, .102, .14, -.018),
               (.151, .099, .115, -.002), (.172, .094, .098, .007),
               (.181, .088, .088, .008), (.182, .075, .079, .008)],
              'AC5A2D')
        coupe([(.156, .094, .096, .008), (.168, .098, .101, .008),
               (.180, .094, .096, .009), (.185, .091, .094, .008),
               (.186, .082, .084, .008)], IVOIRE)
        # Revers, languette, tirette du talon.
        o.boule((0, -.078, .153), (.054, .016, .056), IVOIRE, TOILE, angles=(43, 0, 0), exposant=.68)
        o.boite((0, -.063, .183), (.056, .019, .011), .005, LAGON, TOILE, angles=(53, 0, 0))
        o.cordon([[0, .11, .140], [0, .115, .193], [0, .113, .211], [0, .097, .213], [0, .093, .17]],
                 .014, LAGON, TOILE, pas=26, guide=(0, 1, .2), plat=.23, exposant=.6)
        # Cordons et oeillets. La dernière boucle retourne dans le col.
        for j, (y, z) in enumerate([(-.165, .132), (-.136, .144), (-.115, .159), (-.098, .174)]):
            for s in (-1, 1):
                o.anneau((s*.053, y, z-.003), .0087, .0028, MOKA, METAL,
                         n=20, m=7, angles=(26, s*14, 0))
            o.cordon([[-.056, y, z-.012], [-.051, y, z+.003], [-.023, y-.003, z+.008],
                      [.021, y-.003, z+.008], [.051, y, z+.003], [.056, y, z-.012]],
                     .0066, CRAIE, TOILE, pas=23, n=10, plat=.81)
        for s in (-1, 1):
            o.cordon([[s*.054, -.169, .123], [s*.083, -.148, .119], [s*.104, -.129, .103],
                      [s*.122, -.118, .065]], .0025, IVOIRE, TOILE, pas=19)
            o.cordon([[s*.077, .081, .070], [s*.094, .024, .105], [s*.106, -.029, .119],
                      [s*.108, -.051, .114]], .010, LAGON, TOILE, pas=24, plat=.33, guide=(1, 0, 0))
            for j in range(3):
                o.boule((s*(.113-.003*j), -.054+.019*j, .087-.002*j), (.003, .003, .003), SABLE, n=10)
        o.boule((0, .116, .113), (.066, .013, .041), MOKA, TOILE, angles=(9, 0, 0), exposant=.8)


def culotte(o):
    o.profil([[.435, .142, .12], [.450, .19, .145], [.475, .231, .158],
              [.534, .248, .175], [.625, .232, .176]], SABLE, TOILE, n=64, pas=4, exposant=.82)
    for s in (-1, 1):
        autre = int(s < 0)
        with o.repere(taille=(s, 1, 1)):
            chaussures(o, autre)
            y = .025-.054*autre
            with o.repere((.145, y, 0)):
                o.profil([[.13, .080], [.21, .078], [.27, .087], [.357, .099]], PECHE, pas=3)
                o.profil([[.145, .08], [.178, .080], [.211, .083], [.224, .085],
                          [.231, .079]], IVOIRE, TOILE, pas=2)
                for z, col in ((.203, CUIR), (.216, LAGON)):
                    o.anneau((0, 0, z), .083, .0035, col, TOILE, n=54)
            # La pince de chaque cuisse s'enroule dans un large revers.
            with o.repere((.14, y*.7, .30), (y*85, -4, 0)):
                o.profil([[-.006, .123, .134], [.044, .124, .143], [.105, .13, .154],
                          [.165, .132, .162], [.22, .127, .158], [.28, .12, .147]],
                         SABLE, TOILE, n=56, pas=3, exposant=.87)
                o.profil([[-.014, .115, .123], [-.012, .127, .142], [-.003, .132, .148],
                          [.037, .131, .151], [.044, .128, .15], [.046, .121, .144]],
                         '34758A', TOILE, n=56, pas=2, exposant=.87)
                o.cordon([[.123, 0, .018], [.13, 0, .095], [.132, 0, .17],
                          [.109, -.083, .232]], .0029, MOKA, TOILE, pas=22)


def manche(o, s):
    with o.repere(taille=(s, 1, 1)):
        bras(o, int(s < 0))
        with o.repere((.329, .007, .731), (-3, -23, 0)):
            o.profil([[-.029, .079, .092], [-.023, .091, .101], [-.011, .094, .105],
                      [.024, .097, .108], [.033, .094, .107], [.038, .086, .099]], GANSE, TOILE, n=52, pas=2)
            o.anneau((0, 0, -.008), (.094, .105), .0032, MENTHE, TOILE, n=56)
            o.anneau((0, 0, .006), (.096, .107), .0019, MENTHE, TOILE, n=56)


def emmanchure(o):
    # Taille du point d'argile. Les deux épaules et le torse partagent
    # la même surface, jusque dans le pli qui retient chaque revers.
    pas = .006
    bornes = V([-.462, -.246, .474])
    x, y, z = np.ogrid[-.462:.465:pas, -.246:.25:pas, .474:1.074:pas]
    l, p = TRICOT(np.clip(z[0, 0, :], .497, 1.032)).T
    # Les plis verticaux meurent avant la couture de poitrine.
    a = np.arctan2(x/.260, -y/.20)
    pli = .018*sin(13*a+.3)*(np.exp(-((z-.578)/.074)**2))
    pli -= .030*np.exp(-((z-.707+.021*sin(a*3))/.042)**2)*np.abs(sin(a))**4
    torse = ((abs(x/l)**(2/.94)+abs(y/p)**(2/.94))**(.94/2)-(1+pli))*.205
    torse = np.maximum(torse, np.maximum(.508-z, z-1.02673))

    # Coupe de la manche de biais, avec une seule pente jusqu'au col.
    dx, dy, dz = abs(x)-.329, y-.007, z-.731
    sx, sy, sz = np.moveaxis(apres(np.stack(np.broadcast_arrays(dx, dy, dz), -1),
                                    (0, 23, 0)), -1, 0)
    h = np.clip(sz, -.006, .258)
    rx = np.interp(h, [-.006, .047, .117, .16, .19, .21, .235, .255],
                      [.085, .087, .094, .096, .093, .084, .065, .030])
    epaule = np.sqrt((sx+.013*(h/.25)**2)**2+(sy*.88)**2) - rx
    epaule = np.maximum(epaule, np.maximum(-.006-sz, sz-.255))
    rayon = .052+.020*np.clip((z-.77)/.14, 0, 1)
    d = np.minimum(torse, epaule)-.25*np.maximum(0, rayon-abs(torse-epaule))**2/rayon
    d = np.maximum(d, z-(1.031-.64*np.maximum(0, abs(x)-.153)**1.11))
    from scipy.ndimage import gaussian_filter
    d = gaussian_filter(d, 1.14)
    v, f, n, _ = marching_cubes(d, 0, spacing=(pas,)*3, allow_degenerate=False)
    o.piece(V(v, float)+bornes, f, LAGON, TOILE, n=-n)


def pull(o):
    o.profil([[.951, .127], [1.043, .138], [1.134, .118]], PECHE, n=56)
    emmanchure(o)
    o.profil([[.498, .246, .195], [.503, .263, .212], [.518, .274, .221], [.531, .280, .224],
              [.539, .278, .224], [.542, .258, .204]], GANSE, TOILE, n=96, pas=2, exposant=.94)
    # Bord-côte de col et ganse contrastée.
    o.profil([[.991, .207, .155], [.992, .212, .159], [1.001, .202, .155],
              [1.02, .169, .143], [1.03, .154, .143], [1.033, .126, .122]],
             GANSE, TOILE, pas=3)
    o.anneau((0, 0, 1.016), (.178, .148), .0045, MENTHE, TOILE, n=70)
    for s in (-1, 1):
        manche(o, s)
    # Écusson de la tournée en forme de lettre.
    with o.repere((.135, -.159, .886), (-7, 0, 23)):
        o.boite((0, 0, 0), (.082, .05, .011), .010, MENTHE, TOILE, angles=(90, 0, 0))
        o.boite((0, -.006, 0), (.066, .038, .005), .005, IVOIRE, TOILE, angles=(90, 0, 0))
        o.cordon([[-.03, -.008, .016], [0, -.009, -.005], [.03, -.008, .016]], .0025, CUIR, TOILE)


def bretelle(o):
    def passe(x, z, s):
        l, p = TRICOT(z)
        y = (1-abs(x/l)**(2/.94))**(.94/2)*p
        return [x, s*(.009+y), z]

    trajet = [
        [.100, -.217, .645], passe(.060, .699, -1), passe(.017, .756, -1),
        passe(-.048, .833, -1), passe(-.104, .903, -1), passe(-.154, .963, -1),
        [-.180, -.100, .994], [-.192, -.063, 1.008], [-.191, -.010, 1.020],
        [-.183, .057, 1.014], [-.165, .096, .999],
        passe(-.147, .974, 1), passe(-.052, .895, 1), passe(.041, .818, 1),
        passe(.141, .746, 1), passe(.215, .69, 1), [.250, .064, .661],
        [.267, -.015, .647], [.267, -.118, .637]]
    p = courbe(trajet, 104)
    def guide(q):
        return np.column_stack([q[:, 0]*.63, q[:, 1], 1.28*np.maximum(0, q[:, 2]-.913)])
    o.cordon(p, .027, CUIR, TOILE, guide=guide, plat=.27, exposant=.52, n=18)
    t = np.gradient(p, axis=0)
    a = np.cross(guide(p), t)
    a /= np.linalg.norm(a, axis=1, keepdims=True)
    for s in (-1, 1):
        o.cordon(p+.025*s*a, .0034, ROUILLE, TOILE, n=8)


def pochette(o):
    """Soufflet ovale en bas, rabat roulé sur la couture du dos et fermoir."""
    with o.repere((.185, -.200, .605), (7, -5, 23)):
        o.boite((0, 0, 0), (.231, .222, .115), .050, ROUILLE, TOILE, sommet=.021, n=8, angles=(90, 0, 0))
        o.boite((0, -.026, -.001), (.237, .226, .094), .053, CUIR, TOILE, sommet=.018, n=8, angles=(90, 0, 0))
        # Le pli de chaque côté reçoit sa boucle et son rivet.
        for s in (-1, 1):
            o.anneau((s*.108, .002, .048), .021, .004, LAITON, METAL, n=36, angles=(0, 90, 0))
            o.boite((s*.115, 0, .022), (.032, .080, .012), .011, ROUILLE, TOILE, n=5, angles=(90, 0, 90))
            o.boule((s*.122, .001, .006), (.003, .006, .006), LAITON, METAL, n=14)
        # Une bande unique s'enroule depuis le dos jusqu'à la pointe du rabat.
        parcours = V([[0, .045, .059], [0, .045, .096], [0, .043, .107],
                      [0, .035, .116], [0, .021, .119], [0, -.058, .119],
                      [0, -.074, .114], [0, -.081, .107], [0, -.085, .092],
                      [0, -.085, .075], [0, -.085, .029], [0, -.085, .017],
                      [0, -.085, .001], [0, -.085, -.015], [0, -.085, -.027],
                      [0, -.085, -.031], [0, -.085, -.033]])
        largeurs = V([.106, .11, .11, .11, .11, .11, .11, .11, .11, .11,
                      .11, .109, .106, .096, .075, .06, .048])
        t = np.gradient(parcours, axis=0)
        guide = np.cross(t, V([1, 0, 0]))
        o.cordon(parcours, largeurs, MIEL, TOILE, n=36, plat=.010/largeurs,
                 guide=guide, exposant=.42)
        # Piqûre en U en retrait du bord.
        ligne = courbe([[-.100, -.095, .089], [-.100, -.095, .018], [-.088, -.095, -.011],
                        [-.052, -.095, -.022], [.046, -.095, -.022], [.087, -.095, -.011],
                        [.10, -.095, .018], [.100, -.095, .089]], 84)
        for a, b in zip(ligne[::3], ligne[2::3]):
            o.cordon([a, b], .0016, FIL, TOILE, n=6)
        o.boite((0, -.098, -.020), (.045, .09, .013), .019,
                ROUILLE, TOILE, n=6, angles=(90, 0, 0))
        o.anneau((0, -.104, -.028), .017, .0034, LAITON, METAL, n=36, angles=(90, 0, 0))
        o.boule((0, -.105, -.028), (.012, .005, .012), '8F521F', METAL, n=24)
        o.boite((0, -.11, -.028), (.021, .007, .004), .003, LAITON, METAL, n=3, angles=(90, 0, 0))


def messager(o):
    culotte(o)
    pull(o)
    bretelle(o)
    o.boule((0, .215, .544), (.118, .104, .122), IVOIRE, n=48)
    pochette(o)
    minois(o)
