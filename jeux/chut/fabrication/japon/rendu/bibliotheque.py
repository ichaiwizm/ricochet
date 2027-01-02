"""Formes Encre et poses dans un montage, sans ouvrir de géométrie ni charger le plan."""
import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import re

from plans import RACINE, promenades

ORIGINE = [0., 0., 0., 0., 1.]
# Les composantes de la pose sont rangées en simple précision dans JPPose.
MAX_FLOAT = float.fromhex('0x1.fffffep+127')
MIN_FLOAT = float.fromhex('0x1p-149')


@dataclass(frozen=True)
class Objet:
    cle: str         # nom stable dans le monde.bin du montage
    fichier: Path    # la géométrie reste à sa source
    fiche: dict      # données locales de la source, poses du montage


def sans_doublons(paires):
    resultat = {}
    for cle, valeur in paires:
        if cle in resultat:
            raise ValueError(f'Clé répétée dans la fiche — {cle}')
        resultat[cle] = valeur
    return resultat


def inventaire(dossier):
    """Les lots actuels nomment une forme par son identifiant ou son fichier .npz."""
    fichier = dossier / 'actif.json'
    if not fichier.is_file():
        return {}
    fiches = json.loads(fichier.read_text(), object_pairs_hook=sans_doublons)
    if isinstance(fiches, dict):
        for cle in ('assets', 'actifs', 'objets'):
            if cle in fiches:
                fiches = fiches[cle]
                break
    if isinstance(fiches, list):
        fiches = sans_doublons((next(f[c] for c in ('fichier', 'id', 'asset', 'nom') if c in f), f)
                               for f in fiches)
    return sans_doublons((Path(k).stem, v) for k, v in fiches.items() if isinstance(v, dict))


def dependance(lot, fiche):
    """Les gestes locaux et les émetteurs sont transformés par la pose normale."""
    if lot in ('terrain', 'ciel'):
        return 'la forme dépend du plan ou du ciel de son monde'
    if lot in ('maisons', 'immeubles', 'chalets'):
        return 'les murs de ce lot dépendent du plan de marche du monde'
    inconnus = set(fiche) - {'nom', 'poses', 'lumieres', 'obstacles', 'vapeurs', 'faisceaux',
                             'gouttes', 'mouvements', 'id', 'asset', 'fichier'}
    if inconnus:
        return 'données non prises en charge — ' + ', '.join(sorted(inconnus))
    gestes = fiche.get('mouvements', [])
    if not isinstance(gestes, list):
        return 'liste de mouvements attendue'
    for geste in gestes:
        if not isinstance(geste, dict) or 'type' not in geste:
            return 'mouvement sans type'
        if geste['type'] == 'trajet':
            return 'le trajet est défini dans le monde d’origine'
        if geste['type'] not in ('tourne', 'balance', 'flotte', 'nage'):
            return f"mouvement inconnu — {geste['type']}"
    return None


def cle_forme(lot, identifiant, monde=None):
    cle = f'{lot}/{identifiant}' if monde is None else f'@{monde}/{lot}/{identifiant}'
    if len(cle.encode()) > 79:
        raise ValueError(f'Identifiant trop long pour le fichier du monde — {cle}')
    return cle


def cle_reference(monde, lot, identifiant):
    for mot in (monde, lot, identifiant):
        if not isinstance(mot, str) or not re.fullmatch('[a-zA-Z0-9][a-zA-Z0-9_-]*', mot):
            raise ValueError(f'Identifiant de forme invalide — {mot!r}')
    return cle_forme(lot, identifiant, monde)


def verifier_source(chemin):
    if chemin.resolve() != chemin or not chemin.is_file():
        raise ValueError(f'Définition absente ou redirigée — {chemin}')


def definition(monde, lot, identifiant, cache):
    # Aucun nom de fichier ou lien fourni par un montage ne doit faire sortir
    # la lecture des lots réunis. Une référence vise toujours une forme native.
    dossier = RACINE.resolve() / monde / 'reuni' / lot
    chemin = dossier / (identifiant + '.npz')
    verifier_source(chemin)
    if dossier not in cache:
        verifier_source(dossier / 'actif.json')
        cache[dossier] = inventaire(dossier)
    fiche = cache[dossier].get(identifiant)
    if fiche is None:
        raise ValueError(f'Forme absente de la fiche du lot — {chemin}')
    raison = dependance(lot, fiche)
    if raison:
        raise ValueError(f'{chemin} — {raison}')
    return chemin, fiche


def placements(fichiers, destination, natifs):
    """Une seule forme par référence, quel que soit le nombre de poses."""
    if not fichiers:
        return
    mondes = promenades()
    cache, references = {}, {}
    for fichier in fichiers:
        if fichier.is_symlink() or not fichier.is_file():
            raise ValueError(f'Fichier de placements absent ou redirigé — {fichier}')
        liste = json.loads(fichier.read_text(encoding='utf-8'), object_pairs_hook=sans_doublons)
        if not isinstance(liste, list):
            raise ValueError(f'{fichier} — liste de placements attendue')
        for rang, ref in enumerate(liste, 1):
            if not isinstance(ref, dict) or set(ref) != {'monde', 'lot', 'id', 'poses'}:
                raise ValueError(f'{fichier} — placement {rang} incomplet ou champ inconnu')
            monde, lot, identifiant = ref['monde'], ref['lot'], ref['id']
            cle = cle_reference(monde, lot, identifiant)
            if monde not in mondes:
                raise ValueError(f'{cle} — monde absent du catalogue')
            if monde == destination and cle_forme(lot, identifiant) in natifs:
                raise ValueError(f'{cle} — forme déjà présente, ajouter les poses dans son actif.json')
            poses = ref['poses']
            if not isinstance(poses, list) or not poses:
                raise ValueError(f'{cle} — poses manquantes')
            if cle not in references:
                chemin, fiche = definition(monde, lot, identifiant, cache)
                references[cle] = Objet(cle, chemin, dict(fiche, poses=[]))
            for pose in poses:
                if (not isinstance(pose, list) or len(pose) != 5 or
                        not all(type(x) in (int, float) and abs(x) <= MAX_FLOAT for x in pose)
                        or pose[4] < MIN_FLOAT):
                    raise ValueError(f'{cle} — pose invalide {pose!r}')
                references[cle].fiche['poses'].append(pose)
    yield from references.values()


def objets(chemin, destination, local=False):
    """L'ordre des formes locales fixe leur numéro et donc leur variation de couleur."""
    chemin = Path(chemin)
    if chemin.name == 'placements.json':
        yield from placements([chemin], destination, set())
        return
    if chemin.name == 'actif.json':
        chemin = chemin.parent
    if chemin.is_file():
        info = inventaire(chemin.parent).get(chemin.stem, {})
        yield Objet(cle_forme(chemin.parent.name, chemin.stem), chemin, dict(info, poses=[ORIGINE]) if local else info)
        return
    if not chemin.is_dir():
        raise ValueError(f'Introuvable {chemin}')
    natifs, fichiers = set(), []
    for dossier in [chemin] + sorted(c for c in chemin.iterdir() if c.is_dir() and not c.name.startswith('.')):
        fiches = inventaire(dossier)
        for f in sorted(dossier.glob('*.npz')):
            if f.name.startswith('.'):
                continue
            cle = cle_forme(dossier.name, f.stem)
            if cle in natifs:
                raise ValueError(f'Clé de forme répétée — {cle}')
            natifs.add(cle)
            yield Objet(cle, f, fiches.get(f.stem, {}))
        placement = dossier / 'placements.json'
        if placement.exists() or placement.is_symlink():
            fichiers.append(placement)
    # Les ajouts n'affectent jamais les numéros des objets déjà présents.
    yield from placements(fichiers, destination, natifs)


def lister():
    mondes = promenades()
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--monde', choices=mondes)
    p.add_argument('--lot')
    p.add_argument('--id')
    a = p.parse_args()
    trouve = False
    for monde in mondes:
        if a.monde and monde != a.monde:
            continue
        for fichier in sorted((RACINE.resolve() / monde / 'reuni').glob('*/actif.json')):
            lot = fichier.parent.name
            if a.lot and lot != a.lot:
                continue
            verifier_source(fichier)
            fiches = inventaire(fichier.parent)
            cache = {fichier.parent: fiches}
            for identifiant, fiche in sorted(fiches.items()):
                if a.id and identifiant != a.id:
                    continue
                cle = cle_reference(monde, lot, identifiant)
                try:
                    definition(monde, lot, identifiant, cache)
                    etat = 'forme réutilisable'
                except ValueError as exc:
                    etat = str(exc)
                print(cle, fiche.get('nom', identifiant), etat, sep='  ')
                trouve = True
    if not trouve:
        p.error('Aucune définition trouvée dans les lots demandés.')


if __name__ == '__main__':
    lister()
