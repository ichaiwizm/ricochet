"""Fabriquer la poste de poche. Argument unique, le dossier de destination."""
from pathlib import Path
import sys
import json

from pate import Pate
from habit import messager
from papier import liasse, buvard, colis, enveloppe, avion, EAU, LAIT
from fonte import colonne
from rivage import carte
from au_revers import chaton, corbeille, bobine


def fabriquer(cible):
    cible.mkdir(exist_ok=True, parents=True)
    index = {}
    total = 0

    def ajouter(cle, titre, fonction, poses, obstacles=()):
        nonlocal total
        objet = Pate()
        fonction(objet)
        triangles = objet.ecrire(cible / (cle+'.npz'))
        total += len(poses)*triangles
        index[cle+'.npz'] = dict(nom=titre, poses=poses, obstacles=obstacles, lumieres=[], gouttes=[], vapeurs=[])
        print(f'{cle} · {triangles:,} × {len(poses)}', flush=True)

    ajouter('milo', 'Milo, le lapin facteur', messager, [[0, -.35, 0, 0, 1]],
            [[-.464, .464, -.39, .333, 0, 2.14]])
    ajouter("buvard", "Buvard bordé de chevrons sur son registre", buvard, [[0, .30, 0, 0, 1]])
    ajouter("boite", "Boîte aux lettres rouge, volet ouvert", colonne, [[1.382, .365, 0, -18, 1]],
            [[-.352, .352, -.479, .325, 0, 1.394], [-.075, .326, .295, .605, .26, .8]])
    ajouter("paquet", "Le grand paquet de papier kraft", lambda o: colis(o, [.92, .64, .377], noeud=False),
            [[-1.354, .304, 0, 14, 1]], [[-.46, .46, -.32, .32, 0, .38]])
    ajouter("paquet-bleu", "Le petit paquet de la côte", lambda o: colis(o, [.653, .472, .254], EAU, 2, noeud=False),
            [[-1.385, .321, .389, -2, 1]], [[-.328, .328, -.236, .236, 0, .269]])
    ajouter("pli", "Avion plié en papier corail", lambda o: avion(o, 2), [[-1.346, .296, .651, -42, 1]])
    ajouter("carte", "Carte postale du phare en relief", carte, [[-1.74, 1.09, 0, 10, .946]],
            [[-.823, .823, -.201, .143, 0, 1.326]])
    ajouter("archives", "La boîte des courriers reçus", lambda o: colis(o, [.987, .767, .365], LAIT, 1, noeud=False),
            [[-1.789, 1.749, 0, 189, 1]], [[-.50, .50, -.39, .39, 0, .38]])
    ajouter("corbeille", "La corbeille de tri", corbeille, [[-1.789, 1.749, .378, 187, 1]],
            [[-.45, .45, -.36, .35, 0, .32]])
    ajouter("chaton", "Roussette, chaton roux endormi", chaton, [[-1.789, 1.749, .515, 187, 1]])
    ajouter("bobine", "Bobine de ficelle de coton bicolore", bobine, [[-.940, 1.453, 0, 76, 1]],
            [[-.125, .125, -.125, .125, 0, .26]])
    ajouter("liasse", "Liasse de sept lettres ficelées", liasse, [[.993, -.327, 0, -17, 1]],
            [[-.222, .222, -.165, .165, 0, .169]])
    ajouter("cachetee", "Lettre sous cachet de cire", lambda o: enveloppe(o, 0),
            [[-1.228, -.353, .005, -19, 1.05]])
    ajouter("timbree", "Enveloppe par avion", lambda o: enveloppe(o, 1, False),
            [[1.828, 1.073, 0, 156, .986]])
    ajouter("reponse", "La réponse au sceau vert", lambda o: enveloppe(o, 2),
            [[1.425, 1.447, .005, 201, 1.056]])
    (cible/'actif.json').write_text(json.dumps(index, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')
    print(f'{total:,} triangles posés')


if __name__ == '__main__':
    fabriquer(Path(sys.argv[1]))
