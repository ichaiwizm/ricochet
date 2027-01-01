"""Marche d'une escale. Une seule surface accessible par verticale, en mètres."""
import json
from pathlib import Path

FICHE = json.loads(Path(__file__).with_name('sol.json').read_text(encoding='utf-8'))
DEMI = 24
OEIL = 1.62
DEPART = FICHE['depart']
Z_DESSOUS = FICHE['dessous']
Z_EAU = FICHE['eau']
TERRASSES = {str(i): tuple(d) for i, d in enumerate(FICHE['dalles'])}
MAISONS = {}
CASCADES = {}
REPERES = {}

# Le plan est copié seul dans l'atelier. La grève partage le maillage qui
# fournit les contacts du canot, y compris le sens des diagonales.
RIVE = None
if 'rivage' in FICHE:
    fiche = Path(__file__).parent / 'reuni' / FICHE['rivage'] / 'flottaison.json'
    if fiche.is_file():
        RIVE = json.loads(fiche.read_text(encoding='utf-8'))['fond']


def sol(x, y):
    if FICHE.get('rayon') and x*x+y*y > FICHE['rayon']**2:
        return None
    for gauche, droite, bas, haut, z in reversed(FICHE['dalles']):
        if gauche <= x <= droite and bas <= y <= haut:
            return z
    if RIVE:
        x0, y0 = RIVE['origine']
        u, v = (x-x0)/RIVE['pas'], (y-y0)/RIVE['pas']
        nx, ny = RIVE['taille']
        if 0 <= u < nx-1 and 0 <= v < ny-1:
            i, j = int(u), int(v)
            a, b = u-i, v-j
            p, k = RIVE['hauteurs'], i+j*nx
            z = (1-max(a,b))*p[k] + min(a,b)*p[k+nx+1] + abs(a-b)*p[k+(nx if b>a else 1)]
            if z >= Z_EAU:
                return z
    return None
