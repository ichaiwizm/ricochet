#!/usr/bin/env python3
"""Fabrique toutes les formes de la maison muette dans .fabrication/maison/reuni/."""
import shutil
import sys
import time
from pathlib import Path
sys.dont_write_bytecode = True
import plan
from forge import Lots

ICI = Path(__file__).resolve().parent
SORTIES = ICI.parents[1]/'.fabrication/maison'


def fabriquer(dossier=SORTIES/'reuni'):
    L = Lots(plan.DECALAGE)
    import coque
    etapes = [coque.sols, coque.plafonds, coque.murs, coque.cave, coque.dehors_maison]
    for k, r in (('salon-sud', coque.RIDEAU), ('cuisine-nord', None), ('bureau-sud', coque.VELOURS_VERT), ('atelier-sud', None), ('bain-nord', None), ('chambre-est', coque.RIDEAU)):
        etapes.append(lambda L, k=k, r=r: coque.croisee(L, k, r))
    import meubles, mobiles, dehors
    etapes += meubles.ETAPES+mobiles.ETAPES+dehors.ETAPES
    for e in etapes:
        t = time.time()
        e(L)
        if time.time()-t > 4:
            print(getattr(e, '__name__', '?'), round(time.time()-t, 1), 's')
    if Path(dossier).exists():
        shutil.rmtree(dossier)
    total = L.ecrire(dossier)
    par = {}
    for (lot, cle), f in L.formes.items():
        par.setdefault(lot, []).append((f.triangles*len(f.poses), cle))
    for lot, v in par.items():
        print(f'{lot:12}{sum(a for a, _ in v):>9}  ', ', '.join(f'{c} {t}' for t, c in sorted(v, reverse=True)[:6]))
    print('à l’envers', L.envers())
    print('total', total, 'triangles')
    return L


if __name__ == '__main__':
    fabriquer()
