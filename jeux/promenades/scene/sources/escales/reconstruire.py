"""Refaire les formes, leurs poses et le sol à partir des sources d'une escale."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys


def construire(nom, atelier):
    dossier = Path(__file__).resolve().parent
    if not re.fullmatch(r"[a-z0-9-]+", nom):
        raise ValueError("Identifiant invalide")
    formes = dossier / nom
    racine = dossier.parents[1]
    fiche = json.loads((racine / "mondes" / nom / "monde.json").read_text(encoding="utf-8"))
    source = json.loads((formes / "source.json").read_text(encoding="utf-8"))
    plan = dict(depart=fiche["accueil"]["position"][:2], eau=source["eau"],
                dessous=source["dessous"], rayon=source.get("rayon"),
                dalles=source.get("dalles") or [[*source["zone"], 0.]])
    if "flottaison" in fiche["offre"]:
        plan["rivage"] = nom
    lieu = atelier / nom
    lieu.mkdir(parents=True, exist_ok=False)
    (lieu / "sol.json").write_text(json.dumps(plan) + "\n", encoding="utf-8")
    relief = formes / "chemin/plan.py"
    shutil.copyfile(relief if relief.is_file() else dossier / "plan.py", lieu / "plan.py")
    objets = lieu / "reuni" / nom
    subprocess.run([sys.executable, "-B", formes / "faire.py", objets], check=True)
    inventaire = json.loads((objets / "actif.json").read_text(encoding="utf-8"))
    if not inventaire or {Path(nom).stem for nom in inventaire} != {p.stem for p in objets.glob("*.npz")}:
        raise ValueError("La liste des formes et les géométries diffèrent")
    if ("flottaison" in fiche["offre"]) != (objets / "flottaison.json").is_file():
        raise ValueError("Les données du bateau et la fiche diffèrent")
    print(f"{nom} — {len(inventaire)} formes dans {lieu}")


if __name__ == "__main__":
    arguments = argparse.ArgumentParser(description=__doc__)
    arguments.add_argument("nom", help="identifiant du lieu")
    arguments.add_argument("atelier", type=Path, help="dossier de travail")
    choix = arguments.parse_args()
    construire(choix.nom, choix.atelier)
