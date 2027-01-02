"""Le plan de la maison muette. Seule source des cotes, du sol où l'on marche et de lieu.json.

Tout s'écrit dans le repère du plan, en mètres : x vers l'est, y vers le nord, le coin sud-ouest
intérieur du salon en (0, 0), le sol fini à z = 0. DECALAGE donne le repère du monde.
"""
import json
from math import cos, radians, sin
from pathlib import Path

ICI = Path(__file__).resolve().parent
DECALAGE = (-10., 3.)
# Ce que lit japon/rendu.
DEMI, OEIL, Z_DESSOUS, Z_EAU = 16., 1.62, -3.6, -3.5
TERRASSES, MAISONS, CASCADES, REPERES = {'cour': (-16, 16, -16, 16, -.34)}, {}, {}, {}

H = 2.5            # sous plafond
COUR = -.34        # gravier
CLOISON, MUR = .12, .5
PORTE = .88, 2.06  # vide d'une porte
MARCHE, GIRON, N_MARCHES, Y_MARCHES = .19, .26, 12, 1.7
FOND = -MARCHE*N_MARCHES  # sol de la cave, -2,28

# id: (x0, y0, x1, y1), (bas, haut), absorption, sol
PIECES = {
    'chemin': ((2.4, -14., 12.2, -2.2), (COUR, 6.), 1., 'gravier'),
    'perron': ((5.9, -2.2, 7.9, -.02), (0., 2.6), .8, 'carrelage'),
    'entree': ((5.72, 0., 8.1, 4.), (0., H), .45, 'carrelage'),
    'couloir': ((5.72, 4.12, 15., 5.45), (0., H), .4, 'parquet'),
    'cuisine': ((0., 5.57, 7.3, 9.4), (0., H), .25, 'carrelage'),
    'salon': ((0., 0., 5.6, 5.45), (0., H), .6, 'parquet'),
    'bureau': ((8.22, 0., 11.4, 4.), (0., H), .9, 'parquet'),
    'chambre': ((10.02, 5.57, 15., 9.4), (0., H), .6, 'parquet'),
    'salle-de-bain': ((7.42, 5.57, 9.9, 9.4), (0., H), .1, 'carrelage'),
    'atelier': ((11.52, 0., 15., 4.), (0., H), .3, 'carrelage'),
    'escalier-cave': ((15.02, .6, 16.6, 5.08), (FOND, 2.3), .3, 'tapis'),
    'cave': ((15.6, 5.1, 19.8, 9.2), (FOND, FOND+2.4), .2, 'terre'),
}

# Ce qui change le bruit des pas dans une pièce. Le dernier rectangle qui contient le pied gagne.
SOLS = [
    ((6.35, .05, 7.45, .8), 'tapis'), ((6.5, 1.05, 7.5, 3.45), 'tapis'),
    ((6.1, 4.42, 9.55, 5.15), 'tapis'), ((11.2, 4.42, 13.35, 5.15), 'tapis'),
    ((1., 1.2, 4.6, 4.3), 'tapis'), ((4.6, 2.2, 5.58, 3.), 'tapis'),
    ((1.75, 8.05, 3.35, 8.75), 'tapis'), ((5.6, 5.75, 6.95, 7.3), 'tapis'), ((1.95, 6.2, 3.1, 6.85), 'tapis'),
    ((8.55, 1.45, 10.25, 3.75), 'tapis'), ((10.55, 2.8, 11.35, 3.95), 'tapis'),
    ((10.72, 7.35, 11.36, 8.85), 'tapis'), ((12.86, 7.15, 13.62, 8.85), 'tapis'), ((11.15, 6.42, 13., 7.15), 'tapis'),
    ((8.05, 7.9, 9.15, 8.55), 'tapis'),
    ((12.2, .8, 13.7, 1.55), 'tapis'),
]
# Le tapis cloué manque sur trois marches et sur le palier du bas.
MARCHES_NUES = (3, 6, 10)


def marche(k):
    """La marche k va de 1 (sous le palier) à N-1. Rend (y0, y1, z)."""
    return Y_MARCHES+(k-1)*GIRON, Y_MARCHES+k*GIRON, -k*MARCHE


for _k in range(1, N_MARCHES):
    if _k in MARCHES_NUES:
        _a, _b, _ = marche(_k)
        SOLS.append(((15.5, _a, 16.6, _b), 'carrelage'))
Y_BAS = marche(N_MARCHES-1)[1]
SOLS.append(((15.5, Y_BAS, 16.6, 5.1), 'terre'))

# id: gond (x, y), cap de la porte fermée, angle d'ouverture, pièces. Le gond est sur la face où elle s'ouvre.
PORTES = {
    'porte-entree': ((7.34, 0.), 180, -92, ('perron', 'entree')),
    'porte-salon': ((5.6, 2.16), 90, 160, ('entree', 'salon')),
    'porte-salon-cuisine': ((.86, 5.57), 0, 95, ('salon', 'cuisine')),
    'porte-cuisine': ((6.74, 5.57), 180, -100, ('couloir', 'cuisine')),
    'porte-bain': ((8.16, 5.57), 0, 100, ('couloir', 'salle-de-bain')),
    'porte-chambre': ((10.86, 5.57), 0, 100, ('couloir', 'chambre')),
    'porte-bureau': ((8.86, 4.), 0, -95, ('couloir', 'bureau')),
    'porte-atelier': ((11.96, 4.), 0, -92, ('couloir', 'atelier')),
    'porte-cave': ((15., .7), 90, 90, ('atelier', 'escalier-cave')),
}
# Ouvertures dans les murs : x0, y0, x1, y1, haut. Celle du couloir n'a pas de porte.
ARCHES = {'arche-couloir': (7., 4., 7.96, 4.12, 2.16), 'arche-cave': (15.6, 5.05, 16.5, 5.15, FOND+2.06)}
BAIES = {
    'porte-entree': (6.46, -.5, 7.34, 0.), 'porte-salon': (5.6, 2.16, 5.72, 3.04),
    'porte-salon-cuisine': (.86, 5.45, 1.74, 5.57), 'porte-cuisine': (5.86, 5.45, 6.74, 5.57),
    'porte-bain': (8.16, 5.45, 9.04, 5.57), 'porte-chambre': (10.86, 5.45, 11.74, 5.57),
    'porte-bureau': (8.86, 4., 9.74, 4.12), 'porte-atelier': (11.96, 4., 12.84, 4.12),
    'porte-cave': (15., .7, 15.5, 1.58),
}
# Fenêtres : pièce, mur (s n e o), centre le long du mur, largeur, bas, haut.
FENETRES = {
    'salon-sud': ('salon', 's', 2.9, 1.2, .85, 2.15), 'cuisine-nord': ('cuisine', 'n', 2.25, 1.1, 1.12, 2.12),
    'bureau-sud': ('bureau', 's', 9.75, 1.1, .9, 2.12), 'atelier-sud': ('atelier', 's', 13.1, 1.3, 1.05, 2.05),
    'bain-nord': ('salle-de-bain', 'n', 8.4, .6, 1.5, 2.15), 'chambre-est': ('chambre', 'e', 7.15, 1.1, .95, 2.12),
}

# Mobiles hors portes : x, y, z du pivot, cap.
MOBILES = {
    'chaise-1': (3.35, 6.88, 0., 90), 'chaise-2': (4.45, 6.84, 0., 94),
    'chaise-3': (3.3, 8.14, 0., -88), 'chaise-4': (4.98, 7.55, 0., 172),
    'horloge-comtoise': (5.86, 4.8, 0., 0), 'balancier-horloge-comtoise': (5.9, 4.8, 1.62, 0),
    'horloge-cuisine': (4.55, 9.385, 1.86, -90), 'balancier-horloge-cuisine': (4.55, 9.352, 1.79, -90),
    'horloge-salon': (.2, 2.9, 1.17, 0), 'balancier-horloge-salon': (.285, 2.9, 1.375, 0),
    'horloge-bureau': (8.235, 2., 1.62, 0), 'balancier-horloge-bureau': (8.315, 2., 1.57, 0),
    'telephone-combine': (14.72, 4.78, .845, 90),
    'radio': (3.05, 5.8, .93, 90),
    'tableau-electrique': (18.74, 9.06, FOND+1.32, 0),
    'fusible': (13.32, .4, .885, 25),
    'cle': (13.1, 9.12, .612, -60),
    'fauteuil': (1.2, 1.02, 0., 42),
    'cadre-photo': (13.45, 5.74, .93, 78),
    'trappe-grenier': (9.9, 4.78, H, 0),
    'lampe-dynamo': (8.02, -10.35, .17, 10),
}

# Où un corps se tient, vers où il regarde, et ce qu'il vise.
PLACES = {
    'voiture': ((7.05, -10.25), 0, 'chemin', .8, [], (8.02, -10.35, .2)),
    'seuil': ((6.9, -1.1), 90, 'perron', .7, [], (6.9, 0., 1.2)),
    'table-cuisine': ((4.05, 6.62), 90, 'cuisine', .9, [], (3.9, 7.5, .76)),
    'tel': ((14.02, 4.78), 0, 'couloir', .8, ['agir'], (14.72, 4.78, .85)),
    'tableau': ((19., 8.45), 90, 'cave', .8, ['agir'], (19., 9.1, FOND+1.5)),
    'lit': ((13.3, 8.45), 105, 'chambre', .8, ['agir'], (13.1, 9.12, .62)),
    'etabli': ((13.2, 1.1), -90, 'atelier', .9, ['agir'], (13.32, .4, .9)),
    'horloge-comtoise': ((6.55, 4.8), 180, 'couloir', .8, ['agir'], (5.95, 4.8, 1.75)),
    'horloge-cuisine': ((4.55, 8.45), 90, 'cuisine', .8, ['agir'], (4.55, 9.36, 1.86)),
    'horloge-salon': ((.95, 2.9), 180, 'salon', .8, ['agir'], (.25, 2.9, 1.35)),
    'horloge-bureau': ((8.95, 2.), 180, 'bureau', .8, ['agir'], (8.3, 2., 1.7)),
    'note-1': ((5.35, 7.2), 170, 'cuisine', .8, ['lire'], (4.4, 7.35, .77)),
    'note-2': ((2.25, 1.35), -90, 'salon', .7, ['lire'], (2.15, .62, .56)),
    'note-3': ((8.95, 2.35), 200, 'bureau', .7, ['lire'], (8.23, 2., 1.16)),
    'note-4': ((14.1, 4.95), 65, 'couloir', .7, ['lire'], (14.35, 5.44, 1.5)),
    'note-5': ((10.1, 4.85), 90, 'couloir', .6, ['lire'], (10.1, 5.44, 1.5)),
    'note-6': ((12.5, 1.1), -90, 'atelier', .7, ['lire'], (12.4, .35, .88)),
    'note-7': ((9.05, 7.3), 0, 'salle-de-bain', .7, ['lire'], (9.8, 7.3, 1.45)),
    'note-8': ((6.9, .8), -90, 'entree', .7, ['lire'], (6.9, .01, 1.55)),
    'cache-1': ((5.05, .55), 120, 'salon', .6, ['cache'], None),
    'cache-2': ((6.75, 8.75), -90, 'cuisine', .6, ['cache'], None),
    'cache-3': ((14.5, 3.5), 180, 'atelier', .6, ['cache'], None),
    'cache-4': ((14.35, 8.85), -90, 'chambre', .6, ['cache'], None),
    'cache-5': ((19.2, 5.55), 150, 'cave', .6, ['cache'], None),
    'vide-poche': ((7.3, 2.7), 0, 'entree', .8, ['agir'], (7.9, 2.7, .86)),
    'sous-trappe': ((10.25, 4.78), 90, 'couloir', .6, [], (10.25, 4.78, H)),
    'bout-couloir': ((13.2, 4.78), 180, 'couloir', .7, [], None),
    'milieu-entree': ((7., 2.4), 90, 'entree', .8, ['passage'], None),
    'milieu-salon': ((4.8, 3.6), 180, 'salon', .8, ['passage'], None),
    'fond-salon': ((1.6, 4.75), -60, 'salon', .8, ['passage'], None),
    'milieu-cuisine': ((5.6, 6.9), 180, 'cuisine', .8, ['passage'], None),
    'milieu-bureau': ((9.4, 2.6), -90, 'bureau', .8, ['passage'], None),
    'milieu-chambre': ((12.3, 6.7), 90, 'chambre', .8, ['passage'], None),
    'milieu-bain': ((8.75, 7.1), 90, 'salle-de-bain', .8, ['passage'], None),
    'milieu-atelier': ((12.5, 2.4), -45, 'atelier', .8, ['passage'], None),
    'bas-escalier': ((16.05, 4.75), 90, 'escalier-cave', .6, ['passage'], None),
    'milieu-cave': ((16.7, 6.6), 45, 'cave', .8, ['passage'], None),
}
LAMPES = {
    'lanterne-perron': ((7.62, -.72, 2.12), 'perron', .6), 'suspension-entree': ((6.9, 2., 2.02), 'entree', .8),
    'applique-couloir-ouest': ((8.05, 5.33, 1.92), 'couloir', .55), 'applique-couloir-est': ((13.5, 5.33, 1.92), 'couloir', .55),
    'neon-cuisine': ((3.9, 7.5, 2.295), 'cuisine', 1.), 'lustre-salon': ((2.6, 2.75, 2.), 'salon', .9),
    'lampadaire-salon': ((3.55, 4.02, 1.55), 'salon', .5), 'lampe-bureau': ((10.2, .42, 1.12), 'bureau', .6),
    'suspension-chambre': ((12.2, 7.2, 2.05), 'chambre', .7), 'chevet-chambre': ((10.98, 9.22, .93), 'chambre', .35),
    'applique-bain': ((9.8, 7.3, 1.98), 'salle-de-bain', .7), 'neon-atelier': ((13.2, 1.5, 2.3), 'atelier', 1.),
    'ampoule-escalier': ((16.5, 1.2, 2.), 'escalier-cave', .5), 'ampoule-cave': ((17.05, 6.2, FOND+2.08), 'cave', .6),
}
RONDES = {
    'boucle': ['milieu-entree', 'milieu-salon', 'fond-salon', 'milieu-cuisine', 'horloge-comtoise'],
    'couloir': ['horloge-comtoise', 'sous-trappe', 'bout-couloir', 'sous-trappe'],
    'chambres': ['bout-couloir', 'milieu-chambre', 'sous-trappe', 'milieu-bain', 'milieu-bureau'],
    'fond': ['bout-couloir', 'milieu-atelier', 'bas-escalier', 'milieu-cave', 'bas-escalier', 'milieu-atelier'],
    'cuisine': ['milieu-cuisine', 'table-cuisine', 'fond-salon'],
}
DEPART_PLAN, CAP_DEPART = (7.1, -7.6), 92


def monde(x, y):
    return x+DECALAGE[0], y+DECALAGE[1]


def dans(b, x, y):
    return b[0] < x < b[2] and b[1] < y < b[3]


def sol_plan(x, y):
    """Hauteur du sol nu, ou None. Les meubles fixes sont retirés par leurs obstacles."""
    for nom, (b, _, _, _) in PIECES.items():
        if nom not in ('chemin', 'perron', 'escalier-cave', 'cave') and dans(b, x, y):
            return 0.
    for b in (*BAIES.values(), ARCHES['arche-couloir'][:4]):
        if b[0] <= x <= b[2] and b[1] <= y <= b[3]:
            return 0.
    if 15.5 <= x < 16.6 and .6 < y < 5.1:
        if y < Y_MARCHES:
            return 0.
        return -MARCHE*min(N_MARCHES, 1+int((y-Y_MARCHES)/GIRON))
    if dans(ARCHES['arche-cave'][:4], x, y) or dans(PIECES['cave'][0], x, y):
        return FOND
    if 5.9 < x < 7.9 and -1.9 < y <= -.5:
        return 0.
    if 5.9 < x < 7.9 and -2.2 < y <= -1.9:
        return COUR/2
    if 2.4 < x < 12.2 and -14. < y < -1.15:
        return COUR
    return None


def sol(x, y):
    return sol_plan(x-DECALAGE[0], y-DECALAGE[1])


DEPART = monde(*DEPART_PLAN)


def lieu():
    r = lambda *v: [round(float(x), 3)+0. for x in v]
    pt = lambda x, y, z=0.: r(*monde(x, y), z)
    bt = lambda b: r(*monde(b[0], b[1]), *monde(b[2], b[3]))

    def place(nom, d):
        (x, y), cap, piece, rayon, mots, vise = d
        o = dict(id=nom, p=pt(x, y, sol_plan(x, y)), cap=cap, piece=piece, rayon=rayon, etiquettes=mots)
        if vise:
            o['vise'] = pt(*vise)
        return o
    mobiles = [dict(id=k, p=pt(*g), cap=c) for k, (g, c, _, _) in PORTES.items()]
    mobiles += [dict(id=k, p=pt(*v[:3]), cap=v[3]) for k, v in MOBILES.items()]
    return dict(
        version=1, depart=dict(p=pt(*DEPART_PLAN, COUR), cap=CAP_DEPART),
        pieces=[dict(id=k, boite=bt(b), z=r(*z), absorbe=a, sol=s) for k, (b, z, a, s) in PIECES.items()],
        sols=[dict(boite=bt(b), matiere=m) for b, m in SOLS],
        portes=[dict(id=k, mobile=k, p=pt(*g), cap=c, largeur=PORTE[0], ouvre=o, entre=list(e))
                for k, (g, c, o, e) in PORTES.items()],
        places=[place(*x) for x in PLACES.items()], mobiles=mobiles,
        lampes=[dict(id=k, p=pt(*p), piece=s, force=f) for k, (p, s, f) in LAMPES.items()],
        rondes=[dict(id=k, places=v) for k, v in RONDES.items()])


def ecrire(dossier=ICI.parents[1]/'chut/maison'):
    d = lieu()
    lignes = []
    for k, v in d.items():
        if isinstance(v, list):
            lignes.append(f' "{k}": [\n'+',\n'.join('  '+json.dumps(x, ensure_ascii=False) for x in v)+'\n ]')
        else:
            lignes.append(f' "{k}": '+json.dumps(v, ensure_ascii=False))
    (Path(dossier)/'lieu.json').write_text('{\n'+',\n'.join(lignes)+'\n}\n', encoding='utf-8')
    return d


if __name__ == '__main__':
    d = ecrire()
    print({k: len(v) for k, v in d.items() if isinstance(v, list)})
