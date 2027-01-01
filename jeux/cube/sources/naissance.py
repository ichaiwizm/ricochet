"""L'ordre dans lequel l'île se construit : une ligne par pièce du palais, puis le rang de chaque bassin et de chaque ruban d'eau.
Usage : python3 naissance.py <dossier de cube.bin et cube.json>. Écrit naissance.json à côté. Les pièces suivent l'ordre des sommets de palais_p."""
import sys, json, functools, numpy as np, architecture as a
D = sys.argv[1]; pieces, eaux = [], dict(nappes=[], rubans=[]); prof = [0]; rang = [0]
def piece(nom):
    """une pièce = tout ce qu'un appel ajoute ; les appels faits à l'intérieur n'en ouvrent pas d'autre"""
    f0 = getattr(a, nom)
    @functools.wraps(f0)
    def g(f, *x, **k):
        o, l = a.compte[0], len(a.P); prof[0] += 1
        try: r = f0(f, *x, **k)
        finally: prof[0] -= 1
        if prof[0] == 0 and a.compte[0] > o:
            q = np.concatenate(a.P[l:]); W = a.REP[f][2]; lo, hi = q.min(0), q.max(0); pieces.append([a.compte[0] - o, *(lo + hi) / 2, *W, max(0, float((q @ W).min() - a.B)), float(np.ptp(q, axis=0).max())])
        return r
    setattr(a, nom, g)
for n in ('boite', 'tour', 'poly', 'porte'): piece(n)
class Suite(list):
    def __init__(s, nom): s.nom = nom
    def append(s, x): list.append(s, x); eaux[s.nom].append(rang[0]); rang[0] += 1
a.nappes, a.rubans = Suite('nappes'), Suite('rubans')
s = a.sortir(); demi = lambda p: [p[0], -p[1], p[2], -p[3], -p[4], p[5], -p[6], *p[7:]]
tout = pieces + [demi(p) for p in pieces]
fiche = json.load(open(f'{D}/cube.json')); e = fiche['index']['palais_p']; q = np.fromfile(f'{D}/cube.bin', 'int16', e['n'] * 4, offset=e['o']).reshape(-1, 4)[:, :3]
assert sum(p[0] for p in tout) == e['n'] and np.abs(q - s['p'] / 9 * 32767).max() < 1.01, 'le palais de cube.bin ne correspond pas à architecture.py'
json.dump(dict(pieces=[[round(float(x), 3) if i else int(x) for i, x in enumerate(p)] for p in tout], nappes=eaux['nappes'] * 2, rubans=eaux['rubans'] * 2, rangs=rang[0],
    arbres=[[*map(float, a.monde(f, (u, v, sol - .05))[0] @ d)] for f, u, v, sol, *_ in a.ARBRES for d in (np.eye(3), a.DEMI)]), open(f'{D}/naissance.json', 'w'), separators=(',', ':'))
print(len(tout), 'pièces', rang[0], 'rangs', len(eaux['nappes']) * 2, 'bassins')
