"""Tout ce qui bouge : une forme par objet, origine à son axe, x vers l'avant (vers le bord pour un battant)."""
from math import cos, pi, sin, tau
from random import Random
import numpy as np
from forge import A, bruit, tau
from matieres import *
from meubles import bouton_rond, cadre, chaussette, etoffe, feuille, laine, manteau
from plan import MOBILES, PORTE, PORTES


def pose(L, cle, nom):
    if cle in PORTES:
        (x, y), cap, _, _ = PORTES[cle]
        z = 0.
    else:
        x, y, z, cap = MOBILES[cle]
    return L.forme('mobile', cle, nom, [(x, y, z, cap)])


# ---- portes : chacune se reconnaît à sa forme, sans écriteau
def planches_de_porte(f, x0, l, y0, y1, bas, h, m, n):
    for i in range(n):
        a = x0+i*(l-x0)/n
        f.bloc(a+.0015, a+(l-x0)/n-.0015, y0, y1, bas, h, m*f.r.uniform(.93, 1.05), .004)


def battant(L, cle, genre):
    ouvre = PORTES[cle][2]
    f = pose(L, cle, 'Battant, '+cle)
    m = {'entree': CHENE*.62, 'cave': VOLET, 'atelier': PEINT_GRIS*.62}.get(genre, PEINT)
    e, l, h, bas = .04, PORTE[0]-.008, PORTE[1]-.012, .014
    y0, y1 = (-e, 0.) if ouvre > 0 else (0., e)
    x0, c, mil = .004, .115, (y0+y1)/2
    faces = ((-1, y0), (1, y1))
    if genre == 'cave':                     # planches et barres
        planches_de_porte(f, x0, l, y0+.012, y1, bas, h, m, 6)
        for z in (.25, 1.05, 1.8):
            f.bloc(x0+.03, l-.03, y0, y0+.014, z-.05, z+.05, m*.92, .004)
    elif genre == 'atelier':                # larges planches sombres, pentures de fer, grosse serrure en applique
        planches_de_porte(f, x0, l, y0, y1, bas, h, m, 5)
        for s, yy in faces:
            for z in (.32, 1.72):
                f.bloc(x0, l*.72, *sorted((yy, yy+s*.006)), z-.022, z+.022, FONTE, .002)
                f.boule((l*.72, yy, z), (.05, .007, .036), FONTE, 14, 6)
                for x in (.08, .26, .44, .6):
                    f.boule((x, yy+s*.006, z), (.01, .006, .01), FONTE*1.5, 10, 5)
            f.boite((l-.1, yy+s*.02, 1.3), (.19, .04, .15), FONTE, .006)
            for sx in (-1, 1):
                for sz in (-1, 1):
                    f.boule((l-.1+sx*.08, yy+s*.04, 1.3+sz*.06), (.007, .004, .007), ACIER, 8, 4)
            f.tour([(0, 0), (.016, 0), (.016, .004), (0, .004)], LAITON, 14, (l-.1, yy+s*.04, 1.3), (0, s, 0))
            f.boite((l-.1, yy+s*.0445, 1.29), (.006, .001, .026), NOIR, 0)
    elif genre == 'capitonnee':             # cuir bourré en boudins, cloué au pourtour
        f.bloc(x0, l, y0, y1, bas, h, m, .003)
        a, b, z0, z1 = x0+.075, l-.125, .16, 1.94
        # boudins verticaux : un losange dessinerait de grandes croix de clous sous la lampe
        X, Z = np.meshgrid(np.linspace(a, b, 41), np.concatenate((z0+A([0, .012, .03]), np.linspace(z0+.2, z1-.2, 9), z1-A([.03, .012, 0]))))
        gonfle = np.sqrt(np.abs(np.sin(pi*(X-a)/(b-a)*5)))
        bord = np.clip(np.minimum.reduce([X-a, b-X, Z-z0, z1-Z])/.03, 0, 1)
        for s, yy in faces:
            q = np.stack((X, yy+s*(.003+.034*gonfle*bord+.004*bord), Z), -1)
            f.nappe(q if s < 0 else q[:, ::-1], CUIR*1.9, pli=50)
            for x, z in [(x, z) for x in np.linspace(a, b, 15) for z in (z0, z1)]+[(x, z) for x in (a, b) for z in np.linspace(z0, z1, 33)[1:-1]]:
                f.boule((x, yy+s*.003, z), (.008, .005, .008), LAITON, 6, 3)
    elif genre == 'hublot':                 # porte plane, œil rond de verre dépoli
        f.bloc(x0, l, y0, y1, bas, h, m, .003)
        for s, yy in faces:
            f.tour([(0, 0), (.13, 0), (.13, .002), (0, .003)], BLANC, 32, ((x0+l)/2, yy, 1.52), (0, s, 0))
            f.tour([(.126, 0), (.126, .008), (.134, .014), (.158, .014), (.165, 0)], LAITON*.8, 32, ((x0+l)/2, yy, 1.52), (0, s, 0))
            f.boite(((x0+l)/2, yy+s*.004, 1.76), (.13, .008, .05), FAIENCE, .004)
    else:
        rangs = [(.17, .74), (.9, 1.12), (1.26, 1.92)] if genre in ('peinte', 'entree') else [(.17, .76), (.93, 1.92)]
        f.bloc(x0, x0+c, y0, y1, bas, h, m, .003)
        f.bloc(l-c, l, y0, y1, bas, h, m, .003)
        zs = [bas]+[v for r in rangs for v in r]+[h]
        for a, b in zip(zs[::2], zs[1::2]):
            f.bloc(x0+c, l-c, y0, y1, a, b, m, .002)
        for a, b in rangs:
            verre = genre in ('vitree', 'voilee') and a > .9
            f.bloc(x0+c-.004, l-c+.004, mil-.007, mil+.007, a-.004, b+.004, BLANC if verre else m*.98, 0)
            for s, yy in faces:
                q = [(x0+c, yy, a), (x0+c, yy, b), (l-c, yy, b), (l-c, yy, a)]
                pr = [(0, -.012), (0, .002), (.018, -.01), (.018, -.012)]
                f.moulure(pr if s > 0 else [(-u, v) for u, v in pr], q, m*.97, normale=(0, s, 0), ferme=True)
                if not verre:
                    d = .05
                    ym = mil+s*.0115
                    f.boite(((x0+l)/2, ym-s*.003, (a+b)/2), (l-x0-2*c-2*d, .009, b-a-2*d), m, .003)
                elif genre == 'vitree':     # trois verres superposés
                    for z in (a+(b-a)/3, a+(b-a)*2/3):
                        f.bloc(x0+c, l-c, *sorted((mil, yy)), z-.013, z+.013, m, .002)
                else:                       # un voile froncé entre deux tringles
                    etoffe(f, x0+c+.01, l-c-.01, a+.03, b-.03, LIN, 9, .0045, y=mil+s*.013, graine=3, ep=.001)
                    for z in (a+.03, b-.03):
                        f.cyl((x0+c, mil+s*.016, z), (l-c, mil+s*.016, z), .004, LAITON, 8)
    if genre == 'peignoir':                 # la robe de chambre à son clou, côté couloir
        with f.repere((.42, y0, 0), z=180):
            f.tube([(0, 0, 1.78), (0, .04, 1.77), (0, .055, 1.8)], .006, LAITON, 8)
            manteau(f, 0, 1.76, .38, 1.12, LAINE_BLEUE*1.5, 5, e=.1)
    # gonds emmaillotés de laine : aucun ne chante plus
    g = Random(cle)
    for z in (.24, 1.02, 1.8):
        yk = 0.
        f.cyl((0, yk, z-.045), (0, yk, z+.045), .008, LAITON*.8, 10)
        for t in (-1, 1):
            f.boule((0, yk, z+t*.05), .0085, LAITON*.8, 10, 6)
        yf = y1 if abs(y1) < 1e-6 else y0
        s = 1 if yf == y1 else -1
        f.bloc(.0, .045, yf, yf+s*.002, z-.045, z+.045, LAITON*.75, .0005)
        laine(f, .004, yk, z-.052, .104, .0125, g.choice((LAINE, LAINE_ROUGE, LAINE_BLEUE, LAINE)), g.randrange(99))
    # béquille, plaque, serrure ; la poignée est gainée d'un chiffon ficelé
    for s in (-1, 1):
        yy = y1 if s > 0 else y0
        x = l-.058
        f.boite((x, yy+s*.002, 1.03), (.042, .004, .21), LAITON*.85, .0015)
        for z in (.945, 1.115):
            f.boule((x, yy+s*.004, z), (.004, .002, .004), LAITON*.6, 8, 5)
        f.cyl((x, yy+s*.003, 1.065), (x, yy+s*.044, 1.065), .009, LAITON, 12)
        f.tube([(x, yy+s*.04, 1.065), (x-.02, yy+s*.05, 1.066), (x-.06, yy+s*.05, 1.066), (x-.112, yy+s*.044, 1.062)], [.009, .0095, .0085, .009], LAITON, 10)
        n = 16
        t = np.linspace(0, 1, n)
        f.tube(np.column_stack((x-.028-.066*t, np.full(n, yy+s*.05), np.full(n, 1.066))), .0135+.002*np.sin(t*23), LIN*.8, 10)
        for u in (.034, .088):
            f.anneau((x-u, yy+s*.05, 1.066), .0142, .0016, LAINE_ROUGE, 14, 5, axe=(1, 0, 0))
        f.tour([(0, 0), (.0045, 0), (.0045, .001), (0, .001)], NOIR, 10, (x, yy+s*.0041, .992), (0, s, 0))
        f.boite((x, yy+s*.0046, .984), (.004, .001, .014), NOIR, 0)
    f.bloc(l-.001, l+.0015, (y0+y1)/2-.011, (y0+y1)/2+.011, .94, 1.12, ACIER, .0005)
    # bourrelet de feutre au bas et sur le chant
    f.bloc(x0+.01, l-.01, (y0+y1)/2-.017, (y0+y1)/2+.017, .003, bas+.004, FEUTRE, .003)
    if genre == 'entree':
        s = -1 if y0 == 0 else 1            # face intérieure : celle du gond
        yi, ye = (y0, y1) if y0 == 0 else (y1, y0)
        with f.repere((.44, yi+s*.0012, 1.55), z=0 if s > 0 else 180):
            feuille(f, 0, 0, 0, .15, .21, mur=True, graine=108, lignes=8)
        f.bloc(.3, .58, *sorted((ye, ye-s*.006)), 1.02, 1.09, LAITON*.8, .003)
        for z, w in ((1.38, .16), (.6, .16)):
            f.bloc(l-w, l-.02, *sorted((yi, yi+s*.018)), z-.03, z+.03, ACIER, .003)
            f.cyl((l-w+.01, yi+s*.022, z), (l-.004, yi+s*.022, z), .008, ACIER*1.2, 10)
            f.cyl((l-w*.6, yi+s*.022, z), (l-w*.6, yi+s*.045, z-.01), .005, ACIER*1.2, 8)
        # boudin d'étoffe cloué contre le jour
        f.tube([(x, yi+s*.02, .045+.004*sin(x*40)) for x in np.linspace(.03, l-.03, 24)], .026, VELOURS_VERT*1.2, 10)


def portes(L):
    for cle in PORTES:
        battant(L, cle, {'porte-entree': 'entree', 'porte-cave': 'cave', 'porte-atelier': 'atelier', 'porte-bureau': 'capitonnee',
                        'porte-bain': 'hublot', 'porte-salon': 'vitree', 'porte-cuisine': 'voilee', 'porte-chambre': 'peignoir'}.get(cle, 'peinte'))


# ---- chaises
def chaises(L):
    for i in range(4):
        f = pose(L, f'chaise-{i+1}', 'Chaise de formica aux pieds en chaussettes')
        with f.repere(z=-90):               # face vers +y
            for s in (-1, 1):
                f.tube([(s*.185, .19, .01), (s*.17, .165, .3), (s*.165, .15, .43), (s*.165, .1, .445), (s*.165, -.12, .445)], .0105, CHROME, 12)
                f.tube([(s*.185, -.225, .01), (s*.17, -.185, .3), (s*.165, -.175, .46), (s*.165, -.2, .66), (s*.16, -.235, .86)], .0105, CHROME, 12)
                f.poutre((s*.171, .16, .24), (s*.171, -.185, .24), .009, .009, CHROME)
                for y in (.19, -.225):
                    chaussette(f, s*.185, y, .13+.02*((i+(y > 0)) % 2), (LAINE, LAINE_ROUGE, LAINE_BLEUE, FEUTRE*1.3)[(i+(s > 0)+2*(y > 0)) % 4], .015, i+s+y*9)
            n = 26
            t = np.arange(n)*tau/n
            c = np.column_stack((.205*np.sign(np.cos(t))*np.abs(np.cos(t))**.45, .2*np.sign(np.sin(t))*np.abs(np.sin(t))**.45))
            f.prisme(c, .45, .468, FORMICA_ROUGE if i % 2 else FORMICA, 30, b=.004)
            f.tube([(*q*1.004, .459) for q in c], .0075, CHROME, 6, True)
            f.coussin((0, .0, .485), (.36, .35, .045), LAINE*.85, 5, 22, 8, creux=.012, graine=i)
            # dossier cintré
            u = np.linspace(-1, 1, 13)
            z = np.linspace(.66, .87, 7)
            U, Zz = np.meshgrid(u, z)
            w = .2*(1-.05*((Zz-.765)/.1)**4)
            P = np.stack((U*w, -.2-.03*(1-U*U)-(Zz-.66)*.17, Zz), -1)
            f.nappe(P[:, ::-1], FORMICA_ROUGE if i % 2 else FORMICA, ep=-.014, pli=50)
            for s in (-1, 1):
                for zz in (.7, .83):
                    f.boule((s*.16, -.185-(zz-.66)*.17, zz), (.006, .004, .006), CHROME, 8, 5)


# ---- horloges
def cadran(f, c, r, heure, minute, fond=FAIENCE, chiffres='batons', lunette=LAITON):
    """Cadran face +y au point c, arrêté."""
    x, y, z = c
    f.tour([(0, -.004), (r, -.004), (r, 0), (r*.98, .0015), (0, .003)], fond, 44, c, (0, 1, 0), pli=60)
    f.tour([(r*.97, -.006), (r*1.12, -.006), (r*1.14, .002), (r*1.08, .012), (r*1.0, .012), (r*.97, .003)], lunette, 44, c, (0, 1, 0), pli=40)
    for i in range(60):
        a = i*tau/60
        g = i % 5 == 0
        l, e = (r*.17, r*.034) if g else (r*.04, r*.012)
        rr = r*(.77 if g else .9)
        if g and i % 15 == 0:
            e = r*.055
        p0, p1 = A([sin(a)*(rr-l/2), cos(a)*(rr-l/2)]), A([sin(a)*(rr+l/2), cos(a)*(rr+l/2)])
        n = A([cos(a), -sin(a)])*e/2
        q = [(x+u, y+.0035, z+v) for u, v in (p0-n, p0+n, p1+n, p1-n)]
        f.ajouter(q, [[0, 1, 2], [0, 2, 3], [0, 2, 1], [0, 3, 2]], NOIR, 5)
    for a, l, e, dy in ((tau*((heure % 12)+minute/60)/12, .52, .075, .006), (tau*minute/60, .8, .05, .0085)):
        d, n = A([sin(a), cos(a)]), A([cos(a), -sin(a)])
        c2 = [-.14*d*r-n*e*.3*r, -.14*d*r+n*e*.3*r, .55*l*d*r+n*e*r, l*d*r, .55*l*d*r-n*e*r]
        with f.repere((x, y+dy, z), M=np.column_stack(([-1, 0, 0], [0, 0, 1], [0, 1, 0])).astype(float)):
            f.prisme([(-u, v) for u, v in c2], 0, .0014, BAKELITE, 10)
    f.cyl((x, y, z), (x, y+.012, z), r*.035+.001, LAITON, 10)


def balancier(L, cle, long, r, mat=LAITON, tige=.003):
    f = pose(L, cle, 'Balancier')
    f.poutre((0, 0, 0), (0, 0, -long), tige*2.2, tige, mat*.9, .0004)
    f.boite((0, 0, -.004), (.008, .02, .012), ACIER, .001)
    f.tour([(0, -r*.16), (r*.6, -r*.13), (r*.97, -r*.03), (r, 0), (r*.97, r*.03), (r*.6, r*.13), (0, r*.16)], mat, 34, (0, 0, -long), (1, 0, 0), pli=50)
    f.anneau((r*.09, 0, -long), r*.72, r*.03, mat*.8, 30, 6, axe=(1, 0, 0))
    f.cyl((0, 0, -long-r-.018), (0, 0, -long-r+.002), .004, ACIER, 8)


def horloges(L):
    f = pose(L, 'horloge-comtoise', 'Horloge comtoise, arrêtée à onze heures dix')
    with f.repere(z=-90):
        m = CHENE*.62
        # socle, gaine creuse à lunette vitrée, tête
        f.bloc(-.23, .23, -.13, .13, .03, .3, m, .006)
        f.bloc(-.25, .25, -.14, .145, .012, .05, m*.9, .008)
        f.bloc(-.24, .24, -.13, .135, 0, .014, FEUTRE, .003)
        f.moulure([(0, 0), (.02, 0), (.016, .02), (.004, .035), (0, .035)][::-1], [(-.2, -.13, .3), (-.2, .115, .3), (.2, .115, .3), (.2, -.13, .3)], m)
        f.bloc(-.2, .2, -.13, -.118, .3, 1.62, m*.7, 0)
        for s in (-1, 1):
            f.bloc(*sorted((s*.186, s*.2)), -.13, .115, .3, 1.62, m, .004)
            f.bloc(*sorted((s*.125, s*.2)), .1, .115, .3, 1.62, m, .003)
        f.bloc(-.125, .125, .1, .115, .3, .52, m, .003)
        f.bloc(-.125, .125, .1, .115, 1.42, 1.62, m, .003)
        # porte étroite bordée, vitre
        for a, b, c, d in ((-.13, -.092, .5, 1.44), (.092, .13, .5, 1.44), (-.092, .092, .5, .545), (-.092, .092, 1.395, 1.44)):
            f.bloc(a, b, .115, .128, c, d, m*1.12, .003)
        f.ajouter([(-.092, .12, .545), (.092, .12, .545), (.092, .12, 1.395), (-.092, .12, 1.395)], [[0, 2, 1], [0, 3, 2]], VITRE)
        bouton_rond(f, .111, .128, .98, LAITON, .008)
        for s in (-1, 1):                   # poids descendus, enveloppés de laine
            f.cyl((s*.07, -.03, .62), (s*.07, -.03, .8), .032, FONTE, 16)
            f.tube([(s*.07, -.03, .8), (s*.07, -.03, 1.6)], .0015, BRUT, 5)
            for k in range(8):
                f.anneau((s*.07, -.03, .64+k*.02), .034, .0045, LAINE, 18, 5)
        f.bloc(-.23, .23, -.13, .125, 1.62, 1.66, m, .008)
        f.bloc(-.21, .21, -.13, .1, 1.66, 2.06, m*.95, .004)
        c = [(x, .0+(.09*cos(x/.23*pi/2)+.02)) for x in np.linspace(.23, -.23, 17)]
        with f.repere((0, 0, 2.06), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
            f.prisme([(-.23, 0), (.23, 0)]+c, -.12, .13, m, 25, b=.008)
        for s in (-1, 1):
            f.tour([(0, 0), (.014, 0), (.016, .02), (.009, .035), (.012, .2), (.009, .33), (.016, .35), (.014, .37), (0, .37)], m*1.1, 12, (s*.2, .108, 1.67))
        f.bloc(-.18, .18, .1, .106, 1.69, 2.04, LAITON*.7, .002)
        cadran(f, (0, .112, 1.865), .138, 11, 10)
        f.cyl((.045, .114, 1.82), (.045, .1175, 1.82), .004, NOIR, 8)
        laine(f, .0, .118, 1.55, .03, .012, LAINE_ROUGE, 4)      # la clochette du sommet est bâillonnée
        f.tour([(.0, .055), (.02, .053), (.04, .035), (.048, .0), (.044, .0), (.036, .032), (0, .048)][::-1], LAITON, 22, (0, .0, 2.175))
        f.coussin((0, 0, 2.19), (.11, .11, .055), LAINE*.9, 2.5, 18, 8, graine=3)
    balancier(L, 'balancier-horloge-comtoise', .8, .062)

    f = pose(L, 'horloge-cuisine', 'Pendule de cuisine, arrêtée à quatre heures moins vingt')
    with f.repere(z=-90):
        with f.repere((0, -.006, 0), M=np.column_stack(([-1, 0, 0], [0, 0, 1], [0, 1, 0])).astype(float)):
            c = [(.155*np.sign(cos(t))*abs(cos(t))**.55, .155*np.sign(sin(t))*abs(sin(t))**.55) for t in np.linspace(0, tau, 45)[:-1]]
            f.prisme(c, 0, .03, FORMICA_ROUGE*1.1, 40, b=.008)
        cadran(f, (0, .03, .012), .115, 3, 40, BLANC, lunette=CHROME)
        f.bloc(-.03, .03, .024, .042, -.165, -.1, FORMICA_ROUGE*1.1, .004)
    balancier(L, 'balancier-horloge-cuisine', .19, .026, CHROME, .002)

    f = pose(L, 'horloge-salon', 'Pendule de cheminée, arrêtée à deux heures douze')
    with f.repere(z=-90):
        marbre = Mat('3a3634', PIERRE, 60, .03)
        f.bloc(-.15, .15, -.07, .125, .004, .035, marbre, .006)
        f.bloc(-.13, .13, -.06, .115, .035, .05, LAITON*.9, .004)
        for x in (-.12, .12):
            for y in (-.05, .1):
                f.cyl((x, y, 0), (x, y, .006), .015, FEUTRE, 12)
        for s in (-1, 1):
            for y in (-.035, .075):
                f.tour([(0, 0), (.017, 0), (.017, .008), (.011, .014), (.0125, .08), (.0105, .15), (.016, .158), (.017, .17), (0, .17)], marbre, 14, (s*.1, y, .05))
        f.bloc(-.13, .13, -.06, .1, .22, .245, marbre, .005)
        f.cyl((0, -.05, .335), (0, .075, .335), .098, marbre, 40)
        cadran(f, (0, .08, .335), .078, 2, 12, FAIENCE)
        f.tour([(0, 0), (.03, 0), (.034, .012), (.014, .022), (.018, .05), (.006, .066), (0, .068)], LAITON, 18, (0, .01, .43))
        f.poutre((0, .02, .224), (0, .095, .22), .008, .006, LAITON)
    balancier(L, 'balancier-horloge-salon', .115, .03)

    f = pose(L, 'horloge-bureau', 'Régulateur, arrêté à sept heures vingt-cinq')
    with f.repere(z=-90):
        m = ACAJOU*1.15
        f.bloc(-.13, .13, -.012, 0, -.32, .2, m*.8, 0)
        for s in (-1, 1):
            f.bloc(*sorted((s*.12, s*.135)), -.012, .115, -.32, .2, m, .003)
        f.bloc(-.135, .135, -.012, .115, .19, .205, m, .003)
        f.bloc(-.135, .135, -.012, .115, -.325, -.31, m, .003)
        f.moulure([(0, 0), (.012, .004), (.022, .02), (.024, .032), (0, .032)][::-1], [(-.135, -.012, .205), (-.135, .115, .205), (.135, .115, .205), (.135, -.012, .205)], m)
        c = [(x, .055*cos(x/.13*pi/2)) for x in np.linspace(.13, -.13, 13)]
        with f.repere((0, .06, .237), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
            f.prisme(c, -.04, .04, m, 25, b=.004)
        for a, b, c, d in ((-.12, -.1, -.31, .19), (.1, .12, -.31, .19), (-.1, .1, -.31, -.285), (-.1, .1, .165, .19), (-.1, .1, -.055, -.042)):
            f.bloc(a, b, .1, .114, c, d, m*1.1, .0025)
        f.ajouter([(-.1, .108, -.285), (.1, .108, -.285), (.1, .108, .165), (-.1, .108, .165)], [[0, 2, 1], [0, 3, 2]], VITRE)
        cadran(f, (0, .07, .062), .086, 7, 25, FAIENCE)
        f.bloc(-.12, .12, .0, .066, -.045, .19, BLANC*.6, 0)
        f.tour([(0, 0), (.012, 0), (.02, .02), (.012, .045), (0, .05)], m, 14, (0, .05, -.37))
        bouton_rond(f, .11, .114, -.1, LAITON, .006)
    balancier(L, 'balancier-horloge-bureau', .17, .03)


# ---- petits mobiles
def combine(L):
    f = pose(L, 'telephone-combine', 'Combiné de bakélite')
    b = BAKELITE*1.15
    f.tube([(-.085, 0, .012), (-.055, 0, .022), (0, 0, .026), (.055, 0, .022), (.085, 0, .012)], [.0145, .0135, .0135, .0135, .0145], b, 14)
    for s in (-1, 1):
        axe = (s*.12, 0, -1)
        f.tour([(0, -.02), (.018, -.018), (.026, -.004), (.031, .012), (.031, .022), (.027, .026), (0, .026)], b, 24, (s*.09, 0, .01), axe)
        for k in range(7):
            a = k*tau/6
            x, y = (0, 0) if k == 6 else (.014*cos(a), .014*sin(a))
            f.cyl((s*(.09+.0031)+x, y, .01-.0258), (s*(.09+.0032)+x, y, .01-.0268), .0022, NOIR, 7, bi=0)
    # fourreau de laine tricoté sur la poignée, départ du cordon
    t = np.linspace(-.048, .048, 26)
    f.tube(np.column_stack((t, 0*t, .0262-(t/.055)**2*.0042)), .0162+.0011*np.sin(np.arange(26)*2.1), LAINE_BLEUE, 12)
    f.tube([(-.1, 0, .0), (-.112, .006, -.004), (-.118, .02, -.012)], .0028, b*1.4, 6)


def radio(L):
    f = pose(L, 'radio', 'Radio à lampes')
    with f.repere(z=-90):
        for x in (-.18, .18):
            for y in (-.08, .07):
                f.cyl((x, y, 0), (x, y, .012), .014, FEUTRE, 12)
        c = []
        for (x, z), a0 in (((.185, .235), 0), ((-.185, .235), pi/2), ((-.205, .03), pi), ((.205, .03), 3*pi/2)):
            r = .045 if z > .1 else .02
            c += [(x+r*cos(a0+t), z+r*sin(a0+t)) for t in np.linspace(0, pi/2, 8)]
        with f.repere((0, -.105, 0), M=np.column_stack(([-1, 0, 0], [0, 0, 1], [0, 1, 0])).astype(float)):
            f.prisme(c, 0, .2, NOYER*1.15, 40, b=.008)
        f.bloc(-.195, .195, .092, .099, .1, .25, Mat('a08f6a', ETOFFE, 90), .003)
        for i in range(25):
            f.bloc(-.19+i*.0155, -.187+i*.0155, .099, .1005, .104, .246, Mat('6d5c3f', ETOFFE, 90), 0)
        f.moulure([(0, 0), (0, .01), (-.006, .012), (-.012, .004), (-.012, 0)], [(-.195, .095, .1), (-.195, .095, .25), (.195, .095, .25), (.195, .095, .1)], LAITON, normale=(0, 1, 0), ferme=True)
        f.bloc(-.12, .12, .093, .1, .035, .085, Mat('d6c792', LAMPE, 30), .002)
        for i in range(17):
            f.bloc(-.112+i*.0135, -.1108+i*.0135, .1, .1006, .045+(i % 3)*.006, .075, ENCRE_, 0)
        f.bloc(.031, .0325, .1, .1015, .037, .083, LAINE_ROUGE, 0)
        for s in (-1, 1):
            f.tour([(0, 0), (.026, 0), (.025, .014), (.021, .018), (.008, .019), (0, .019)], FAIENCE*.95, 26, (s*.162, .095, .06), (0, 1, 0))
            f.anneau((s*.162, .112, .06), .017, .0018, LAITON, 22, 5, axe=(0, 1, 0))
        f.coussin((.0, -.01, .296), (.36, .17, .035), LIN*.85, 5, 26, 7, graine=2)      # napperon plié dessus


def tableau(L):
    f = pose(L, 'tableau-electrique', 'Volet du tableau électrique')
    m = BRUT*.85
    for i in range(4):
        f.bloc(.003+i*.1285, .003+(i+1)*.1285-.002, -.018, 0, .002, .536, m*f.r.uniform(.92, 1.06), .003)
    for z in (.08, .45):
        f.bloc(.02, .5, -.032, -.018, z-.028, z+.028, m*.9, .003)
        f.cyl((0, -.006, z-.03), (0, -.006, z+.03), .006, FONTE, 10)
        f.bloc(0, .12, -.036, -.032, z-.011, z+.011, FONTE*1.2, .001)
        laine(f, .002, -.006, z-.035, .07, .0095, LAINE, int(z*50))
    bouton_rond_moins(f, .47, -.018, .27)
    with f.repere((.26, -.0185, .27), z=180):
        f.boite((0, .0008, .05), (.16, .0016, .07), BLANC*.9, 0)
    with f.repere((.26, -.0205, .32), M=np.column_stack(([1, 0, 0], [0, 0, 1], [0, -1, 0])).astype(float)):
        f.prisme([(.008, .028), (-.014, -.003), (-.001, -.002), (-.008, -.028), (.014, .004), (.001, .003)], 0, .0006, NOIR, 10)


def bouton_rond_moins(f, x, y, z):
    with f.repere((x, y, z), z=180):
        bouton_rond(f, 0, 0, 0, FAIENCE, .014)


def petits(L):
    f = pose(L, 'fusible', 'Fusible de porcelaine')
    p = FAIENCE
    with f.repere((0, 0, .0125)):
        f.boite((0, 0, 0), (.07, .034, .024), p, .005)
        f.boite((0, 0, .014), (.036, .02, .012), p, .004)
        for s in (-1, 1):
            f.boite((s*.04, 0, -.002), (.016, .012, .004), LAITON, .0008)
            f.cyl((s*.024, 0, .011), (s*.024, 0, .0142), .0045, LAITON, 10)
            f.boite((s*.024, 0, .0145), (.007, .001, .0006), NOIR, 0)
        f.boite((0, .0171, 0), (.03, .0006, .012), PAPIER_JAUNE, 0)
    f = pose(L, 'cle', 'Clé de la porte, emmaillotée')
    f.cyl((-.03, 0, .006), (.038, 0, .006), .0032, ACIER*1.1, 10)
    f.anneau((-.044, 0, .006), .0135, .0032, ACIER*1.1, 22, 8)
    f.bloc(.022, .036, .002, .015, .004, .008, ACIER*1.1, .0008)
    f.bloc(.027, .03, .009, .0155, .0035, .0085, NOIR, 0)
    f.tube([(-.02+.0008*i, .0045*cos(i*1.3), .006+.0045*sin(i*1.3)) for i in range(36)], .0014, LAINE_ROUGE, 5)
    f.tube([(-.055, 0, .006), (-.07, .008, .003), (-.09, .004, .002), (-.1, .016, .002), (-.09, .024, .002), (-.07, .012, .002), (-.056, .004, .005)], .0014, LAINE_ROUGE, 5)

    f = pose(L, 'cadre-photo', 'Photographie encadrée')
    with f.repere(z=-90):
        with f.repere((0, .0, .002), x=9):
            with f.repere((0, 0, .115)):
                f.bloc(-.075, .075, -.008, 0, -.105, .105, CARTON*.7, .001)
                cadre(f, 0, 0, .13, .18, NOYER*1.1, 1, 0., 5)
            f.poutre((0, -.008, .16), (0, -.075, .012), .035, .003, CARTON*.7)

    f = pose(L, 'trappe-grenier', 'Battant de la trappe du grenier')
    m = PEINT*.92
    for i in range(5):
        y = -.326+i*.1304
        f.bloc(.004, .694, y+.001, y+.1294, .001, .02, m*f.r.uniform(.94, 1.04), .003)
    for x in (.1, .6):
        f.bloc(x-.035, x+.035, -.3, .3, .02, .042, BRUT*.7, .003)
    f.anneau((.6, 0, -.012), .024, .004, FONTE, 22, 8, axe=(1, 0, .35))
    f.boite((.6, 0, -.001), (.05, .05, .004), FONTE, .001)
    # traces laissées par les anciens verrous, bourrelet de feutre sur le bord
    for y in (-.327, .324):
        f.bloc(.01, .69, y, y+.003, .0, .016, FEUTRE, .001)
    f.bloc(.692, .697, -.32, .32, .0, .016, FEUTRE, .001)

    f = pose(L, 'lampe-dynamo', 'Lampe à manivelle')
    c, n = Mat('4d5b52', METAL, 80, .02), BAKELITE*1.4
    with f.repere((0, 0, .034)):
        f.tour([(0, 0), (.022, 0), (.026, .006), (.027, .09), (.024, .1), (.03, .112), (.041, .13), (.042, .148), (.037, .15), (.036, .143), (.012, .126), (0, .126)], c, 28, (-.085, 0, 0), (1, 0, 0), pli=30)
        f.tour([(0, 0), (.035, 0), (.035, .002), (0, .003)], VITRE*1.2, 28, (.06, 0, 0), (1, 0, 0))
        f.boule((.046, 0, 0), (.009, .007, .007), AMPOULE, 12, 8)
        for i in range(9):
            f.anneau((-.07+i*.009, 0, 0), .0272, .0013, n, 26, 5, axe=(1, 0, 0))
        # boîtier de la dynamo et manivelle repliée
        f.boite((-.03, 0, .0275), (.07, .034, .02), c, .006)
        f.cyl((-.05, -.012, .02), (-.05, -.034, .02), .013, ACIER, 16)
        f.poutre((-.05, -.036, .02), (.012, -.036, .026), .011, .004, ACIER*1.15, .001)
        f.cyl((.012, -.034, .026), (.012, -.062, .026), .0085, n, 14)
        f.boite((.012, 0, .029), (.018, .01, .006), LAINE_ROUGE, .002)
        f.tube([(-.085, .0, .0), (-.1, .01, -.006), (-.12, .03, -.028), (-.105, .06, -.031), (-.075, .055, -.031), (-.08, .02, -.025), (-.09, .004, -.01)], .0022, BRUT, 6)


def fauteuil(L):
    f = pose(L, 'fauteuil', 'Fauteuil crapaud')
    v = VELOURS_VERT*1.15
    with f.repere(z=-90):
        for x in (-.24, .24):
            for y in (-.25, .27):
                f.cyl((x, y, .008), (x*.96, y*.96, .13), .013, NOYER, 12, .02)
                f.cyl((x, y, 0), (x, y, .012), .022, FEUTRE, 14)
        f.coussin((0, .02, .24), (.68, .68, .24), v*.9, 6, 34, 10, graine=1)
        f.coussin((0, .06, .4), (.48, .56, .14), v*1.05, 4.5, 28, 10, creux=.035, graine=2)
        # dossier enveloppant
        a = np.linspace(-.12*pi, 1.12*pi, 30)
        n = 14
        s = np.arange(n)*tau/n
        P = []
        for t in a:
            haut = .86-.26*(abs(t-pi/2)/(pi*.62))**2.2
            k = .335
            cx, cy = k*cos(t), -k*sin(t)*.95+.04
            ep, m = .075, (.2+haut)/2
            P.append([(cx+ep*np.sign(cos(q))*abs(cos(q))**.6*cos(t), cy-ep*np.sign(cos(q))*abs(cos(q))**.6*sin(t), m+(haut-.2)/2*np.sign(sin(q))*abs(sin(q))**.7) for q in s])
        P = A(P)
        from forge import grille
        q = P.reshape(-1, 3)
        m = len(a)
        i = np.arange(n)
        q = np.vstack((q, P[0].mean(0), P[-1].mean(0)))
        F = np.concatenate((grille(n, m, True), np.stack((i*0+n*m, (i+1) % n, i), 1), np.stack((i*0+n*m+1, i+n*(m-1), (i+1) % n+n*(m-1)), 1)))
        vol = np.einsum('ij,ij->', q[F[:, 0]], np.cross(q[F[:, 1]], q[F[:, 2]]))
        f.ajouter(q, F if vol > 0 else F[:, ::-1], v, 70, teinte=1+.05*bruit(q, .15, 3))
        for j, zz in enumerate((.56, .7)):              # capitons
            for t in np.linspace(.25*pi, .75*pi, 4-j):
                f.boule((.262*cos(t), -.262*sin(t)*.95+.04, zz), (.01, .01, .01), v*.6, 10, 6)
        with f.repere((.05, -.12, .57), z=8, x=70):
            f.coussin((0, 0, 0), (.38, .34, .11), LAINE*.95, 3.4, 22, 9, graine=6)


ETAPES = [portes, chaises, horloges, combine, radio, tableau, petits, fauteuil]
