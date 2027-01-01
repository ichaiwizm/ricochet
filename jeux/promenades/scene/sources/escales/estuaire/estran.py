"""Grève sous les marches de l'estuaire. Mètres, Z vertical, mer à zéro."""
import numpy as np
from volume import Matiere, bezier, couleur, grille, rotation, unite

ORIGINE = (-7.45, -7.44)
PAS = .05
NX, NY = 112, 79
SOCLE = -2.39


def _fondu(a, b, x):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3.-2.*t)


def _lavis(ton, autre, poids):
    return ton + (couleur(autre)-ton)*poids[..., None]


def _courbe():
    # Du talus ouest à l'anse abritée du nord, en passant par deux pointes.
    courbe = [
        (-8., -6.73), (-7.50, -6.70), (-7.32, -6.44), (-6.89, -6.57),
        (-6.46, -6.70), (-6.41, -7.04), (-5.85, -7.02),
        (-5.29, -7.), (-5.20, -6.63), (-4.65, -6.59),
        (-4.10, -6.55), (-3.63, -6.44), (-3.44, -6.01),
        (-3.25, -5.58), (-3.53, -5.42), (-3.72, -4.98),
        (-3.91, -4.54), (-4.02, -4.05), (-3.84, -3.76),
        (-3.66, -3.47), (-3.28, -3.42), (-3., -2.90),
    ]
    for i in range(0, len(courbe)-1, 3):
        yield bezier(courbe[i:i+4], 38)


def _rive(x, y):
    """Distance signée au trait de côte. Le sable est à gauche en suivant la courbe."""
    d = np.full_like(x, np.inf)
    for points in _courbe():
        for (u, v), (dx, dy) in zip(points[:-1], np.diff(points, axis=0)):
            t = np.clip(((x-u)*dx+(y-v)*dy)/(dx*dx+dy*dy), 0., 1.)
            r = np.hypot(x-u-dx*t, y-v-dy*t)
            d = np.where(r < abs(d), np.copysign(r, dx*(y-v)-dy*(x-u)), d)
    # Des rides courtes cassent le bord, sans se répéter dans le grand fond.
    d += (.021*np.sin(8*x-6*y)+.011*np.sin(14*y+17*x))*np.exp(-5*d*d)
    return d


def _relief(x, y, d):
    # Sur la partie émergée le vent a rabattu les arêtes entre les deux pointes.
    lisse = d
    for _ in range(9):
        t = np.pad(lisse, 1, mode='edge')
        lisse = (t[2:,1:-1]+t[:-2,1:-1]+t[1:-1,2:]+t[1:-1,:-2])*.25
    sec = np.maximum(0., d+(lisse-d)*_fondu(.06, .42, d))
    haut = .21*(1.-np.exp(-1.30*sec))
    haut += _fondu(0., .45, d)*(.012*np.sin(4*x-1.6*y)+.009*np.cos(5*y+1.5*x))
    # Le sable s'aplatit sous la marche et se creuse là où on tire la barque.
    sillon = y+5.52-.21*(x+4.40)
    haut -= .016*np.exp(-(sillon/.26)**2-((x+4.34)/.67)**2)*_fondu(0., .2, d)
    # Une pente douce jusqu'à la quille, puis le flanc du haut-fond et le chenal.
    s = np.maximum(0., -d)
    profondeur = .265*s+.174*s*s
    pente = _fondu(.86, 1.54, s+.034*np.sin(3*y-1.7*x)*s)
    pente += (1.-pente)*_fondu(-2.39, -1.96, x)
    return np.round(haut-profondeur-(2.345-profondeur)*pente, 6)


def _sable(x, y, z):
    # Le précédent flot a laissé un galon plus sombre que le sable tassé.
    ligne = z-.061-.012*np.sin(5*x+3*y)-.005*np.sin(12*y-10*x)
    ton = _lavis(couleur('E1A788'), 'F8D49C', _fondu(-.006, .006, ligne))
    ton = _lavis(ton, 'C58670', .49*np.exp(-(ligne/.010)**2))
    ton = _lavis(ton, 'F4CAA1', _fondu(.016, -.002, z))
    ton = _lavis(ton, 'AFCEA8', _fondu(-.06, -.46, z))
    ton = _lavis(ton, '669F98', _fondu(-.46, -1.32, z))
    ton = _lavis(ton, '94C1AA', _fondu(-1.63, -2.32, z))
    return ton + (3*np.cos(5*x-3*y)+2*np.sin(12*y+5*x))[..., None]


def _coupe(f, p):
    # Même bord qu'en surface. Les strates s'amincissent vers le pied du talus.
    bord = np.concatenate((p[0,:-1], p[:-1,-1], p[-1,:0:-1], p[:0:-1,0]))
    x, y, z = bord.T
    bas = bord.copy()
    bas[:, 2] = SOCLE
    rides = .024*np.sin(3*x-2*y)+.012*np.cos(6*x+y)
    precedent = bas
    for part, ton in ((.22,'8F7484'), (.32,'C48674'), (.57,'DFA483'), (.63,'AB7177'),
                      (.82,'E7AD81'), (.86,'CE886A'), (1.,'F2BF8B')):
        dessus = bord.copy()
        dessus[:, 2] = SOCLE+(z-SOCLE)*(part+rides*4*part*(1-part))
        f.ajouter([precedent, dessus], grille(len(bord), 2, True), Matiere(ton, 0, 51))
        precedent = dessus
    i = np.arange(len(bas))
    f.ajouter(np.vstack([bas, bas.mean(axis=0)]),
              np.column_stack((i, np.roll(i, 1), i*0+len(i))), Matiere('8F7484'))


def _sol(xy, z):
    """Reporter le dessin sur les deux triangles exacts de chaque maille."""
    x, y = ((xy-ORIGINE)/PAS).T
    i, j = np.clip(x.astype(int), 0, NX-2), np.clip(y.astype(int), 0, NY-2)
    u, v = x-i, y-j
    a, b, c, d = z[j, i], z[j, i+1], z[j+1, i+1], z[j+1, i]
    return a + u*(b-a) + v*(d-a) + np.minimum(u, v)*(a-b+c-d)


def _ourlet(f, z):
    # Depuis la courbe de construction, rejoindre l'intersection réelle avec le plan d'eau.
    p = np.concatenate([q[:-1] for q in _courbe()])
    p = p[(p[:, 0] > ORIGINE[0]+.03) & (p[:, 1] < ORIGINE[1]+(NY-1)*PAS-.05)]
    large = unite(np.gradient(p, axis=0))[:, ::-1]*[1, -1]
    a, b = np.full(len(p), -.06), np.full(len(p), .06)
    for _ in range(10):
        d = (a+b)*.5
        sec = _sol(p+large*d[:, None], z) > 0
        a, b = np.where(sec, d, a), np.where(sec, b, d)
    p += large*((a+b)/2)[:, None]
    s = np.r_[0., np.linalg.norm(np.diff(p, axis=0), axis=1).cumsum()]

    def trait(debut, fin, retrait, epaisseur):
        t = np.linspace(0., 1., max(6, int((fin-debut)/.017)))
        r = (1.-t)*debut + t*fin
        centre = np.column_stack([np.interp(r, s, q) for q in p.T])
        dehors = unite(np.column_stack([np.interp(r, s, q) for q in large.T]))
        # La lame s'amincit dans les creux et se brise sur les pointes.
        ventre = np.sin(np.pi*t)**.54
        largeur = epaisseur*ventre*(1.+.21*np.cos(21*r)+.13*np.sin(49*r))
        centre += dehors*(.64*largeur+retrait*(.76+.24*ventre))[:, None]
        angle = np.arange(8)[:, None]*np.pi/4
        xy = centre + dehors*(largeur*np.cos(angle))[..., None]
        h = .007*np.sin(angle)*ventre
        pigment = _lavis(couleur('B1F2DE'), 'FFF9DE', _fondu(.93, -.34, np.cos(angle)))
        pigment = np.broadcast_to(pigment, xy.shape[:2]+(3,)).reshape(-1, 3)
        normales = np.dstack((dehors*np.cos(angle)[..., None], np.broadcast_to(np.sin(angle), h.shape)))
        f.ajouter(np.dstack((xy, h)), grille(len(t), 8, boucle=True),
                  Matiere('FCF6DD', 0, 3), normales, teinte=pigment)

    for debut, fin, largeur in ((0., .62, .022), (.72, 1.71, .034), (1.76, 2.67, .027),
                               (2.91, 3.13, .012), (3.15, 4.35, .036), (4.38, 4.95, .022),
                               (5.14, 5.84, .017), (5.89, s[-1], .026)):
        trait(debut, fin, .003, largeur)
    for debut, fin, retrait in ((.93, 1.45, .106), (1.52, 1.81, .10), (2.13, 2.75, .094),
                                 (3.59, 4.26, .114), (4.22, 4.53, .163), (5.55, 5.85, .075)):
        trait(debut, fin, retrait, .010)


def _empreintes(f, z):
    # Une sterne a longé le précédent flot. Le dernier pas se perd dans le ressac.
    pas = bezier([[-6.94, -6.33], [-6.51, -6.38], [-6.38, -6.68], [-5.91, -7.04]], 7)
    palme = np.array([[-.10,-.04], [.01,-.21], [.44,-.58], [.63,-.64], [.48,-.41],
                      [.41,-.26], [.48,-.14], [.83,-.08], [1.,-.01], [.79,.07], [.52,.12],
                      [.41,.24], [.47,.40], [.56,.61], [.40,.54], [.04,.21], [-.10,.09]])
    centre = np.array([.22, 0.])
    forme = np.vstack([centre+(palme-centre)*r for r in (1., .78, .02)])
    bords = np.where(palme[:, 1:] > 0, couleur('F6C39A'), couleur('CE876A'))
    doigts = _lavis(couleur('CA8669'), 'AB6C5A', _fondu(.39, .59, np.linalg.norm(palme, axis=1)))
    empreinte = np.vstack([bords, doigts, np.tile(couleur('C98A70'), (len(palme), 1))])
    for i, (p, avant) in enumerate(zip(pas, unite(np.gradient(pas, axis=0)))):
        cote = avant[::-1]*[-1, 1]
        sens = 1 if i%2 else -1
        talon = p+sens*(.024+.006*np.sin(2*i))*cote
        if _sol(talon, z) < .003:
            continue
        angle = np.arctan2(avant[1], avant[0])+sens*.124+.12*np.cos(1.7*i)
        xy = talon + (.064+.006*np.cos(i*3.4))*(forme@rotation(angle)[:2, :2])
        h = _sol(xy, z)
        teinte = _lavis(empreinte, 'E8B286', _fondu(.05, .006, h))
        f.ajouter(np.column_stack((xy, h+.0014)), grille(len(palme), 3, True),
                  Matiere('BF8558', 0, 0), np.tile([0,0,1], (len(h), 1)), teinte=teinte)


def _valve(f, z, x, y, angle, taille, ton):
    # Charnière enfouie, côtes de nacre en éventail et tranche visible au bord.
    a = np.linspace(-1.03, 1.03, 41)
    cote = .5+.5*np.cos(a*10*np.pi/1.03)
    r = np.array([0., .25, .48, .72, .89, .98, 1., .96])[:, None]
    rayon = r*(1.-.137*a*a+.04*cote)
    xy = np.stack((rayon*np.cos(a), rayon*np.sin(a)), axis=-1)
    xy = [x, y]+taille*(xy@rotation(angle)[:2,:2])
    h = (.212*np.sin(r*np.pi)+.054*cote+.019)*np.cos(1.49*a)-.017
    h[0] = -.015
    h[-1] = -.045
    p = np.dstack((xy, _sol(xy.reshape(-1, 2), z).reshape(h.shape)+taille*h))
    teinte = _lavis(couleur(ton), 'FFEFBE', .48*cote+.52*r)
    teinte[-2] = couleur('FFF3D4')
    teinte[-1] = couleur('DC9368')
    faces = grille(len(a), len(r))[:, ::-1]
    f.ajouter(p, faces, Matiere(ton, 0, 21), teinte=teinte.reshape(-1, 3)[faces].reshape(-1, 3))


def _galet(f, z, x, y, rayon, angle, pigment):
    # Éclats roulés du calcaire du quai. Les joints de pierre suivent son lit.
    a = np.arange(10)*np.pi/5
    r = 1.+.081*np.sin(3*a+11*x)+.049*np.cos(5*a+3*y)
    p = np.column_stack((np.cos(a)*r, np.sin(a)*r*.77))
    axe = p@rotation(angle)[:2,:2]
    h = _sol(np.array([x,y]), z)
    niveaux = []
    for largeur, haut in ((0.,-.38), (.94,-.15), (1., .12), (.86, .23),
                           (.79,.26), (.61,.34), (0., .42)):
        xy = [x,y]+rayon*(largeur*axe + [.115*haut, -.41*haut])
        sommet = h+rayon*(haut+largeur*(.105*p[:,0]-.076*p[:,1]))
        niveaux.append(np.column_stack((xy, sommet)))
    for i, (bas, dessus) in enumerate(zip(niveaux, niveaux[1:])):
        ton = 'F0C694' if i == 3 and rayon > .097 else pigment
        f.ajouter([bas, dessus], grille(len(p), 2, True), Matiere(ton, 0, 35))


def _laisse(f, z):
    # Hors du couloir de la coque, entre le pied des marches et les deux laisses.
    _valve(f, z, -6.87, -5.82, 2.71, .097, 'D76249')
    _valve(f, z, -4.25, -6.21, -.76, .081, 'BA6764')
    _valve(f, z, -4.46, -3.95, -.29, .064, 'C99564')
    galets = ('72647C', 'A86A59', 'C78B69', 'DFB08B', 'EFE0B6')
    rng = np.random.default_rng(7633)
    for x, y, rayon, angle, teinte in (
            (-6.89,-4.47,.187,-.29,0), (-6.74,-4.66,.102,.41,1), (-7.15,-4.56,.078,-.64,2),
            (-6.78,-5.69,.085,-.92,1), (-6.86,-5.67,.047,-.83,0), (-7.05,-5.83,.043,.66,3),
            (-4.65,-3.78,.139,.96,2), (-4.48,-3.83,.069,.76,0), (-4.61,-4.07,.049,-.27,1),
            (-4.32,-6.14,.058,-.58,2), (-4.07,-6.24,.037,-.22,0)):
        _galet(f, z, x, y, rayon, angle, galets[teinte])
    # Les petits éclats se concentrent dans les rentrants de la dernière vague.
    for x, y, a, n in ((-6.86,-4.83,1.17,10), (-6.85,-5.90,1.34,9),
                       (-5.08,-6.40,.48,7), (-4.13,-6.20,.42,12), (-4.28,-3.96,-1.27,11)):
        for _ in range(n):
            u, v = [x, y]+(rng.normal(size=2)*[.141,.053])@rotation(a)[:2,:2]
            s = rng.uniform(.007, .026)
            m = Matiere(rng.choice(galets), 0, 23)
            f.boule([u, v, _sol(np.array([u,v]), z)], [s, .59*s, .36*s], m, 6, 4,
                    rotation(a+rng.normal()*.65))


def banc(lot):
    """Grille commune du dessin et du contact, diagonale (x,y) → (x+1,y+1)."""
    x, y = np.meshgrid(ORIGINE[0]+PAS*np.arange(NX), ORIGINE[1]+PAS*np.arange(NY))
    d = _rive(x, y)
    z = _relief(x, y, d)
    p = np.stack((x, y, z), axis=-1)
    dy, dx = np.gradient(z, PAS)
    normales = unite(np.stack((-dx, -dy, np.ones_like(z)), axis=-1))
    f = lot.creer('estran', 'Grève sous les marches du glacier')
    f.ajouter(p, grille(NX, NY), Matiere('F8D49C', 0, 24), normales,
              teinte=_sable(x, y, z).reshape(-1, 3))
    _coupe(f, p)
    _ourlet(f, z)
    _empreintes(f, z)
    _laisse(f, z)
    return dict(origine=list(ORIGINE), pas=PAS, taille=[NX, NY], hauteurs=z.ravel().tolist())
