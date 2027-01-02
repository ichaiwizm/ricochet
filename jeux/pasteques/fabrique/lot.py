#!/usr/bin/env python3
"""Réunit dans un lot unique ce que Git ne garde pas : la vallée, les objets, leurs images, le moteur compilé. Écrit ressources.json et fichiers.json."""
import gzip, hashlib, json
from pathlib import Path

ICI = Path(__file__).resolve().parent.parent; JEU = ICI / "pasteques"
cle = lambda x: hashlib.sha256(x).hexdigest()
tous = sorted(p.relative_to(JEU).as_posix() for p in JEU.rglob("*") if p.is_file() and p.name != "fichiers.json")
lourds = [n for n in tous if n in ("pasteques.mjs", "pasteques.paquet", "pasteques.wasm", "vallee.paquet")]
(JEU / "fichiers.json").write_text(json.dumps({"fichiers": tous}, indent=1) + "\n")
brut = b"".join((JEU / n).read_bytes() for n in lourds); lot = gzip.compress(brut, 9, mtime=0); sha = cle(lot); nom = "pasteques-" + sha[:16]
for vieux in ICI.glob("pasteques-*.gz"): vieux.unlink()
(ICI / (nom + ".gz")).write_bytes(lot)
contenus = [[n, (JEU / n).stat().st_size, cle((JEU / n).read_bytes())] for n in lourds]
(ICI / "ressources.json").write_text(json.dumps({"nom": nom + ".gz", "tag": nom, "sha256": sha, "octets": len(lot), "taille": len(brut), "contenus": contenus}, indent=1) + "\n")
print(nom, len(lot), "octets,", len(lourds), "fichiers lourds,", len(tous), "en tout")
