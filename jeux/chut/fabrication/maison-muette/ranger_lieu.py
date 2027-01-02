#!/usr/bin/env python3
"""Range les formes dans chut/maison/monde.bin avec le rangement commun d'japon/rendu.

Deux différences avec une promenade : le lieu n'a pas d'entrée au menu, il est donc absent du catalogue ;
et ce qui bouge ne laisse aucune trace dans les cartes de hauteur, de matière et d'ombre."""
import json
import os
import sys
import tempfile
import types
from pathlib import Path
sys.dont_write_bytecode = True
ICI = Path(__file__).resolve().parent
DEPOT = ICI.parents[1]
LIEU = DEPOT/'chut/maison'
SORTIES = DEPOT/'.fabrication/maison'

os.environ['JAPON'] = str(ICI)
sys.path.insert(0, str(ICI.parent/'japon/rendu'))
fiche = json.loads((ICI/'monde.json').read_text(encoding='utf-8'))
plans = types.ModuleType('plans')
plans.RACINE = ICI.parent
plans.promenades = lambda: {ICI.name: {'ambiance': fiche['ambiance'], 'soleil': fiche['soleil'], 'palette': None}}
plans.monde_du_montage = lambda chemin: ICI.name
sys.modules['plans'] = plans
import ranger
from monde import Monde

courant = [None]
lire, compiler = ranger.lire, ranger.compiler


def lire_note(fichier):
    courant[0] = Path(fichier).parent.name
    return lire(fichier)


class Cartes:
    def __init__(self, lib):
        self.lib = lib

    def __getattr__(self, nom):
        if nom in ('jpCartes', 'jpDessus') and courant[0] == 'mobile':
            return lambda *a: None
        return getattr(self.lib, nom)


ranger.lire = lire_note
ranger.compiler = lambda d: Cartes(compiler(d))

if __name__ == '__main__':
    ranger.plan.ecrire()
    with tempfile.TemporaryDirectory(dir=SORTIES) as tmp:
        f = Path(tmp)/'monde.bin'
        ranger.construire(SORTIES/'reuni', f, Path(tmp))
        Monde(f).controler()
        f.replace(LIEU/'monde.bin')
    print(json.dumps(Monde(LIEU/'monde.bin').bilan(), ensure_ascii=False))
