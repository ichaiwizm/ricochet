"""Ouvrir l’édition 6 depuis le disque relu sur le seul Mac du contrôle GitHub."""

import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import stat
import subprocess
import sys
import tempfile

DISQUE = "Ricochet-Public-6-macOS.dmg"
SHA_DISQUE = "4dfe5394d186e4b1a795adea3d43ffb1eea3b41f3e37863fc6f13996701ece4b"
SHA_RECU = "1c9d2e8d6f1300edffd2f3745cee805738a621e68c7151642f0bbb29e118e5d6"
SHA_LECTEUR = "99b5ed842e1fc7dba223f1f091e6ddfd5712c5e3e981deb20d6befaf5931dcf2"
CARTES = [
    "jeu/catastrophes",
    "jeu/relais-des-toits",
    "monde/estuaire",
    "monde/rouages",
    "monde/postier",
    "monde/comete",
    "monde/alpin",
    "monde/phare",
    "monde/embruns",
    "monde/remise",
    "monde/traverse",
    "monde/lisiere",
    "monde/village-marees",
    "monde/ruelle",
    "jeu/soin",
    "jeu/ile-cube",
    "jeu/col-de-braise",
    "jeu/averse",
    "jeu/perles-jumelles",
    "jeu/marteau",
    "jeu/chut"
]

OUVERTURE = r'''
import AppKit
import CoreGraphics
import Foundation
import Metal

func refuser(_ motif: String) -> Never {
    FileHandle.standardError.write(Data((motif + "\n").utf8))
    exit(1)
}

func tailleGalerie(_ pid: pid_t) -> [Int]? {
    // Aucune capture ni lecture du nom des fenêtres. Seulement le cadre de la nôtre.
    let liste = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements],
                                            kCGNullWindowID) as? [[String:Any]] ?? []
    for ligne in liste {
        guard (ligne[kCGWindowOwnerPID as String] as? NSNumber)?.int32Value == pid,
              (ligne[kCGWindowLayer as String] as? NSNumber)?.intValue == 0,
              let cadre = ligne[kCGWindowBounds as String] as? [String:NSNumber],
              let w = cadre["Width"]?.intValue, let h = cadre["Height"]?.intValue,
              w >= 800, h >= 480 else { continue }
        return [w, h]
    }
    return nil
}

func attendre(_ secondes: Double, _ etat: () -> Bool) -> Bool {
    let limite = ProcessInfo.processInfo.systemUptime + secondes
    repeat {
        RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.15))
        if etat() { return true }
    } while ProcessInfo.processInfo.systemUptime < limite
    return false
}

let arguments = CommandLine.arguments
guard arguments.count == 3 else { refuser("Application et profil requis.") }
let appli = URL(fileURLWithPath: arguments[1], isDirectory: true).resolvingSymlinksInPath()
let profil = arguments[2]
let identifiant = "org.ricochet.public"
guard Bundle(url: appli)?.bundleIdentifier == identifiant,
      NSRunningApplication.runningApplications(withBundleIdentifier: identifiant).isEmpty
      else { refuser("L’application est absente ou déjà ouverte.") }

let appareil = MTLCreateSystemDefaultDevice()
var fonctions = 0
var details = [String:Int]()
if let appareil = appareil {
    let attendues: [String:[String]] = ["Encre": ["jpAltitude", "jpAplats", "jpCreux", "jpDessin", "jpEauDeCale", "jpEcran", "jpEncre", "jpForme", "jpFormeMobile", "jpGoutte", "jpHalo", "jpLacReflet", "jpLueur", "jpNappe", "jpOmbreMobile", "jpOnde", "jpPieds", "jpPluie", "jpRayon", "jpRayonAir", "jpToitMobile", "jpTrait", "jpTraitMobile", "jpVitre"], "Gravure": ["gvEcran", "gvFinalF", "gvForme", "gvFormeF", "gvImageF", "gvLueur", "gvLueurF", "gvOmbre", "gvOmbrePeau", "gvPeau"], "Rivage": ["rivCarte", "rivCarteTrou", "rivDessin", "rivEau", "rivEcran", "rivEcranDroit", "rivEncre", "rivFinal", "rivFlou", "rivForme", "rivHalo", "rivHaloLueur", "rivLueur", "rivMatiere", "rivMatierePleine", "rivMiroir", "rivMiroirTeinte", "rivOcclusion", "rivTenir", "rivTrait", "rivVitre"]]
    for (nom, noms) in attendues {
        let dessin = appli.appendingPathComponent("Contents/Resources/" + nom + ".metallib")
        guard let bibliotheque = try? appareil.makeLibrary(URL: dessin),
              Set(noms).isSubset(of: Set(bibliotheque.functionNames))
            else { refuser("Une fonction Metal requise manque à " + nom) }
        details[nom] = bibliotheque.functionNames.count
        fonctions += bibliotheque.functionNames.count
    }
}
let options = NSWorkspace.OpenConfiguration()
options.createsNewApplicationInstance = true
options.activates = false
options.environment = ["HOME": profil, "CFFIXED_USER_HOME": profil]
let termine = DispatchGroup()
termine.enter()
var ouverture: NSRunningApplication?
NSWorkspace.shared.openApplication(at: appli, configuration: options) { resultat, erreur in
    if erreur == nil { ouverture = resultat }
    termine.leave()
}
guard attendre(120, { termine.wait(timeout: .now()) == .success }),
      let instance = ouverture, instance.bundleIdentifier == identifiant,
      instance.bundleURL?.resolvingSymlinksInPath().path == appli.path,
      instance.processIdentifier > 0 else { refuser("Lancement normal non confirmé par macOS.") }
let pid = instance.processIdentifier
var taille: [Int]?
var vues = 0
let visible = attendre(90) {
    if instance.isTerminated { return true }
    if instance.isFinishedLaunching, let cadre = tailleGalerie(pid) {
        vues = cadre == taille ? vues + 1 : 1
        taille = cadre
    } else { vues = 0 }
    return vues >= 5
}
guard !instance.isTerminated, instance.processIdentifier == pid, instance.terminate(),
      attendre(20, { instance.isTerminated }) else { refuser("Fermeture de la copie non confirmée.") }
guard visible, vues >= 5, let taille = taille else { refuser("Fenêtre de galerie non observée.") }
let preuve: [String:Any] = ["fenetre": taille, "galerie": true, "fermeture": true,
                            "metalDisponible": appareil != nil, "fonctionsMetal": fonctions, "dessins": details]
FileHandle.standardOutput.write(try JSONSerialization.data(withJSONObject: preuve))
'''


def exiger(condition, message):
    if not condition:
        raise ValueError(message)


def autoriser(env, evenement):
    attendu = {
        "GITHUB_ACTIONS": "true", "RUNNER_ENVIRONMENT": "github-hosted",
        "GITHUB_EVENT_NAME": "push", "GITHUB_RUN_ATTEMPT": "1",
        "GITHUB_REF": "refs/tags/controle-app-6-1", "GITHUB_REF_TYPE": "tag",
        "GITHUB_REPOSITORY": "ichaiwizm/ricochet", "GITHUB_ACTOR": "ichaiwizm",
        "GITHUB_TRIGGERING_ACTOR": "ichaiwizm", "GITHUB_SERVER_URL": "https://github.com",
        "RUNNER_OS": "macOS", "RUNNER_ARCH": "ARM64",
    }
    exiger(all(env.get(k) == v for k, v in attendu.items())
           and re.fullmatch(r"[1-9][0-9]*", env.get("GITHUB_RUN_ID", "")), "Exécution non autorisée.")
    exiger(evenement["created"] is True and evenement["deleted"] is False
           and evenement["forced"] is False and evenement["before"] == "0" * 40
           and evenement["sender"]["login"] == env["GITHUB_ACTOR"]
           and evenement["repository"]["full_name"] == env["GITHUB_REPOSITORY"]
           and evenement["ref"] == env["GITHUB_REF"]
           and evenement["after"] == env["GITHUB_SHA"] != "0" * 40
           and re.fullmatch(r"[0-9a-f]{40}", evenement["after"]), "Création d’étiquette non confirmée.")


def verifier(chemin):
    exiger(sys.platform == "darwin" and platform.machine() == "arm64", "Exécution sur le Mac arm64 de GitHub requise.")
    env = os.environ
    autoriser(env, json.loads(Path(env["GITHUB_EVENT_PATH"]).read_bytes()))
    base = Path(env["RUNNER_TEMP"]).resolve(strict=True)
    racine = base / "ricochet"
    source = racine / "Mac"
    dossier = racine / "disque"
    exiger(chemin.resolve(strict=True) == dossier and Path(__file__).resolve() == source / "ouvrir.py",
           "Dossier temporaire inattendu.")
    lecteur = source / "verifier_disque.py"
    exiger(stat.S_ISREG(lecteur.lstat().st_mode)
           and hashlib.sha256(lecteur.read_bytes()).hexdigest() == SHA_LECTEUR, "Lecteur modifié.")
    import verifier_disque as controle
    exiger(Path(controle.__file__).resolve() == lecteur, "Lecteur inattendu.")
    disque = dossier / DISQUE
    fiche = dossier / "recu.json"
    recu = json.loads(fiche.read_bytes())
    bilan = controle.verifier(disque, SHA_DISQUE, fiche, SHA_RECU)
    exiger(bilan["ok"] and bilan["numero"] == 6 and bilan["fichiers"] == 810
           and bilan["contenus"] == "fe5fadfc755368e904074eb3fdc9c805c0d18ebe75bc05fe274b304bac8d10a8"
           and set(bilan["architectures"]) == {"arm64", "x86_64"}
           and recu["gravure"]["nom"] == "Gravure.metallib" and recu["rivage"]["nom"] == "Rivage.metallib" and bilan["cartes"] == CARTES and recu["macOS"] == "15.0"
           and recu["signature"] == "ad hoc" and recu["notarisation"] is False, "Reçu inattendu.")
    # Relire une seconde copie du même disque. La sonde d’origine reste intacte.
    travail = Path(tempfile.mkdtemp(dir=racine, prefix="ouverture-"))
    try:
        profil = travail / "profil"
        profil.mkdir()
        swift = travail / "galerie.swift"
        swift.write_text(OUVERTURE, encoding="utf-8")
        sonde = travail / "galerie"
        subprocess.run(["/usr/bin/xcrun", "swiftc", "-swift-version", "5", str(swift), "-o", str(sonde)],
                       check=True, timeout=110)
        controle.verifier_fichier(disque, SHA_DISQUE, recu["octets"])
        app = controle.copier(disque, travail)
        controle.commande("codesign", "--verify", "--deep", "--strict", app)
        controle.verifier_fichier(app / "Contents/MacOS/Ricochet", recu["application"])
        exiger(controle.lire_ressources(app / "Contents/Resources", recu) == bilan["cartes"],
               "Les cartes ne correspondent plus.")
        retour = subprocess.run([str(sonde), str(app), str(profil)], stdout=subprocess.PIPE,
                                check=True, timeout=260)
        observation = json.loads(retour.stdout)
        exiger(observation["galerie"] is True and observation["fermeture"] is True,
               "Lancement ou fermeture non confirmé.")
        bilan.update(observation, macOSMinimum=recu["macOS"], signature=recu["signature"], notarisation=False,
                     jeuLance=False, avertissementNavigateurTeste=False)
        return bilan
    finally:
        if not (travail / "volume").is_mount():
            shutil.rmtree(travail)


if __name__ == "__main__":
    try:
        exiger(len(sys.argv) == 2, "Un seul dossier de contrôle attendu.")
        print(json.dumps(verifier(Path(sys.argv[1])), ensure_ascii=False))
    except (OSError, KeyError, TypeError, ValueError, subprocess.SubprocessError) as erreur:
        raise SystemExit(f"Contrôle refusé. {erreur}")
