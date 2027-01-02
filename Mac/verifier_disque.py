"""Vérifier une livraison sur un Mac neuf sans toucher à ses applications."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import sys
import tempfile


def exiger(condition, message):
    if not condition:
        raise ValueError(message)


def verifier_fichier(chemin, sha256, taille=None):
    exiger(chemin.is_file() and not chemin.is_symlink(), f"Fichier attendu pour {chemin.name}")
    if taille is not None:
        exiger(chemin.stat().st_size == taille, f"Taille incorrecte pour {chemin.name}")
    somme = hashlib.sha256()
    with chemin.open("rb") as f:
        for bloc in iter(lambda: f.read(1024 * 1024), b""):
            somme.update(bloc)
    exiger(somme.hexdigest() == sha256.lower(), f"Empreinte incorrecte pour {chemin.name}")


def lire_ressources(racine, recu):
    inventaire = racine / "Inventaire.json"
    verifier_fichier(inventaire, recu["contenus"])
    commun = json.loads(inventaire.read_bytes())
    mesures = {nom.removeprefix("ressources/"): entree for nom, entree in commun.items()}
    exiger(len(commun) == len(mesures) == recu["fichiers"], "Nombre de contenus inattendu")
    for cle, nom in (("dessin", "Encre"), ("gravure", "Gravure"), ("rivage", "Rivage")):
        if cle in recu:
            dessin = recu[cle]
            exiger(dessin["nom"] == nom + ".metallib", "Dessin inconnu")
            exiger(dessin["nom"] not in mesures, "Dessin en double dans le relevé")
            mesures[dessin["nom"]] = dessin
    noms = set()
    for f in racine.rglob("*"):
        exiger(not f.is_symlink(), "Lien inattendu dans les ressources")
        if f.is_dir():
            continue
        nom = f.relative_to(racine).as_posix()
        if nom in ("Inventaire.json", "Ricochet.icns"):
            continue
        exiger(nom in mesures, f"Ressource inattendue pour {nom}")
        verifier_fichier(f, mesures[nom]["sha256"], mesures[nom]["octets"])
        noms.add(nom)
    exiger(noms == set(mesures), "Une ressource manque dans la copie")
    exiger((racine / "Ricochet.icns").is_file(), "Icône manquante")
    cartes = [c["id"] for c in json.loads((racine / "galerie.json").read_bytes())["cartes"]]
    exiger(cartes and len(set(cartes)) == len(cartes), "Cartes absentes ou répétées")
    exiger(("monde/ruelle" in cartes) == ("rivage" in recu), "Le dessin du port ne correspond pas au lieu")
    exiger(("jeu/chut" in cartes) == ("gravure" in recu), "Le dessin de la maison ne correspond pas au jeu")
    return cartes


def commande(*args, env=None):
    resultat = subprocess.run(args, env=env, text=True, capture_output=True)
    if resultat.returncode:
        raise ValueError(f"{args[0]} a échoué ({resultat.returncode})\n{resultat.stderr[-900:]}")
    return resultat.stdout


def copier(disque, travail):
    montage = travail / "volume"
    montage.mkdir()
    commande("hdiutil", "verify", "-quiet", disque)
    commande("hdiutil", "attach", "-readonly", "-nobrowse", "-noautoopen", "-mountpoint", montage, disque)
    try:
        app = montage / "Ricochet Public.app"
        exiger(app.is_dir() and not app.is_symlink(), "Application absente du disque")
        exiger(os.readlink(montage / "Applications") == "/Applications", "Raccourci incorrect")
        exiger((montage / "Installation.txt").is_file(), "Guide absent du disque")
        commande("codesign", "--verify", "--deep", "--strict", app)
        destination = travail / "Applications" / app.name
        destination.parent.mkdir()
        commande("ditto", app, destination)
    finally:
        commande("diskutil", "eject", montage)
    return destination


def verifier(disque, somme, fiche, somme_fiche):
    verifier_fichier(fiche, somme_fiche)
    recu = json.loads(fiche.read_bytes())
    exiger(disque.name == recu["paquet"] and somme.lower() == recu["sha256"], "Ce reçu désigne un autre disque")
    verifier_fichier(disque, somme, recu["octets"])
    exiger(sys.platform == "darwin", "Le contrôle du disque exige macOS")
    travail = Path(tempfile.mkdtemp(prefix="ricochet-disque-")).resolve()
    try:
        app = copier(disque.absolute(), travail)
        commande("codesign", "--verify", "--deep", "--strict", app)
        contenu = app / "Contents"
        info = plistlib.loads((contenu / "Info.plist").read_bytes())
        exiger(info["CFBundleIdentifier"] == "org.ricochet.public"
               and info["CFBundleExecutable"] == "Ricochet"
               and info["CFBundleVersion"] == str(recu["numero"])
               and info["LSMinimumSystemVersion"] == recu["macOS"]
               and info["RicochetContenus"] == recu["contenus"], "Édition ou version de contenu incorrecte")
        binaire = contenu / "MacOS/Ricochet"
        verifier_fichier(binaire, recu["application"])
        architectures = sorted(commande("lipo", "-archs", binaire).split())
        exiger(architectures == ["arm64", "x86_64"] == sorted(recu["architectures"]), "Architectures manquantes")
        cartes = lire_ressources(contenu / "Resources", recu)
        profil = travail / "profil"
        profil.mkdir()
        env = dict(os.environ, HOME=str(profil), CFFIXED_USER_HOME=str(profil))
        sortie = commande(binaire, "--verifier-catalogue", env=env)
        prefixe = "Catalogue Mac public lu. "
        lues = [ligne[len(prefixe):].split(",")[0] for ligne in sortie.splitlines() if ligne.startswith(prefixe)]
        exiger(lues == cartes, "Le lecteur ne retrouve pas les cartes du disque dans le bon ordre")
        return dict(ok=True, numero=recu["numero"], machine=platform.machine(), systeme=platform.mac_ver()[0],
                    architectures=architectures, sha256=somme, contenus=recu["contenus"], fichiers=recu["fichiers"],
                    cartes=cartes, signatureLocaleVerifiee=True, verification=0)
    finally:
        # Une erreur de démontage ne doit jamais provoquer de retrait sur le volume.
        if not (travail / "volume").is_mount():
            shutil.rmtree(travail)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disque", required=True, type=Path)
    p.add_argument("--sha256", required=True)
    p.add_argument("--recu", required=True, type=Path)
    p.add_argument("--sha256-recu", required=True)
    a = p.parse_args()
    try:
        print(json.dumps(verifier(a.disque, a.sha256, a.recu, a.sha256_recu), ensure_ascii=False))
    except (OSError, KeyError, ValueError, TypeError) as erreur:
        raise SystemExit(f"Contrôle refusé. {erreur}")
