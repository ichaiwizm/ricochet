#!/usr/bin/env python3
"""Réunit ce que la page télécharge : les objets préparés, leurs images et les mouvements, comprimés ensemble dans convoi.paquet.
Ce qui ne sert qu'au grand convoi, la jeep, part dans grand.paquet, demandé seulement par cette partie.
Le début du paquet est la liste des fichiers et leurs tailles, puis ils se suivent.

  empaqueter.py <objets préparés> <mouvements.bin> <passager.json> <convoi>"""
import gzip, json, pathlib, struct, sys
objets, mouvements, passager, sortie = map(pathlib.Path, sys.argv[1:5]); GRAND = {"jeep"}
cotes = json.loads((objets / "images.json").read_text()); compact = lambda x: json.dumps(x, ensure_ascii=False, separators=(",", ":")).encode(); deja = set()
def reunir(noms, nom, autres):
    contenu, index, images = {}, {}, bytearray()
    for o in noms:
        fiche, vue = (json.loads((objets / o / n).read_text()) for n in ("fiche.json", "vue.json"))
        for m, v in zip(fiche["matieres"], vue["matieres"]): v["feuille"] = int(m["id"].startswith("ramure"))
        contenu |= {f"actifs/{o}/vue.bin": (objets / o / "vue.bin").read_bytes(), f"actifs/{o}/fiche.json": compact(fiche), f"actifs/{o}/vue.json": compact(vue)}
        for i in sorted({i for m in vue["matieres"] for i in m["images"]} - deja):
            b = (objets / "images" / (i + ".webp")).read_bytes(); index[i] = {"cote": cotes[i], "debut": len(images), "octets": len(b)}; images += b; deja.add(i)
    contenu |= {"images.bin": bytes(images), "images.json": compact(index)} | autres; liste = json.dumps([[n, len(b)] for n, b in contenu.items()]).encode()
    (sortie / nom).write_bytes(gzip.compress(struct.pack("<I", len(liste)) + liste + b"".join(contenu.values()), 9, mtime=0))
    print(nom, len(contenu), "fichiers,", sum(map(len, contenu.values())), "octets,", (sortie / nom).stat().st_size, "comprimés")
tous = sorted(p.name for p in objets.iterdir() if (p / "vue.json").is_file())
reunir([o for o in tous if o not in GRAND], "convoi.paquet", {"mouvements.bin": mouvements.read_bytes(), "episode/passager.json": passager.read_bytes()})
reunir([o for o in tous if o in GRAND], "grand.paquet", {})
