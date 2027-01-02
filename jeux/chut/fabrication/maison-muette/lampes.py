#!/usr/bin/env python3
"""Chaque lampe de lieu.json éclaire-t-elle hors de son boîtier ? Des rayons partent d'elle ; on compte ceux qu'un objet arrête à moins de 30 cm."""
import json
import sys
from pathlib import Path
import numpy as np
ICI = Path(__file__).resolve().parent
DEPOT = ICI.parents[1]
REUNI = DEPOT/'.fabrication/maison/reuni'
VERRE, PRES = 13, .045            # le verre laisse passer ; les ombres du style commencent à cette distance de l'ampoule (GV_FACE_PRES)


def proches(p, r=.35):
    """Triangles voisins du point, verres exceptés."""
    for lot in sorted(REUNI.iterdir()):
        for cle, fiche in json.loads((lot/'actif.json').read_text()).items():
            d = np.load(lot/(cle+'.npz'))
            for x, y, z, a, e in fiche['poses']:
                c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
                q = d['position']*e @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])+(x, y, z)
                t = q[d['indices']]
                ok = np.all((t.min(1) < p+r) & (t.max(1) > p-r), 1) & (d['encre'][d['indices'][:, 0], 0] != VERRE)
                if ok.any():
                    yield lot.name+'/'+cle, t[ok]


def touche(p, v, t, r=.3):
    a, b = t[:, 1]-t[:, 0], t[:, 2]-t[:, 0]
    h = np.cross(v[:, None], b[None])
    det = np.einsum('ijk,jk->ij', h, a)
    with np.errstate(all='ignore'):
        i = 1/det
        s = p-t[:, 0]
        u = np.einsum('ijk,jk->ij', h, s)*i
        q = np.cross(s, a)
        w = (v @ q.T)*i
        k = np.einsum('jk,jk->j', b, q)*i
    return np.any((u >= 0) & (w >= 0) & (u+w <= 1) & (k*np.abs(v).max(1)[:, None] > PRES) & (k < r), 1)


if __name__ == '__main__':
    n = 500
    i = np.arange(n)+.5
    h, a = 1-2*i/n, i*np.pi*(1+5**.5)
    v = np.column_stack((np.sqrt(1-h*h)*np.cos(a), np.sqrt(1-h*h)*np.sin(a), h))
    faux = 0
    for l in json.loads((DEPOT/'chut/maison/lieu.json').read_text())['lampes']:
        p, tout, qui = np.array(l['p'], float), np.zeros(n, bool), []
        for nom, t in proches(p):
            b = touche(p, v, t)
            if b.any():
                qui.append(f'{nom} {b.mean():.0%}')
            tout |= b
        bas = tout[v[:, 2] < -.2].mean()
        mal = bas > .5
        faux += mal
        print(f"{'ENFERMEE' if mal else 'libre   '} {l['id']:24} arrêté {tout.mean():4.0%}, vers le bas {bas:4.0%}  {', '.join(qui)}")
    sys.exit(faux > 0)
