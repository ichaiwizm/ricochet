#!/usr/bin/env python3
"""Réunit les objets préparés et leurs images, comprimés ensemble dans atelier.paquet.
Le début du paquet est la liste des fichiers et leurs tailles, puis ils se suivent.

  empaqueter.py <objets préparés> <atelier>"""
import gzip, io, json, pathlib, struct, sys
from PIL import Image
objets, sortie = map(pathlib.Path, sys.argv[1:3])
cotes = json.loads((objets / "images.json").read_text()); compact = lambda x: json.dumps(x, ensure_ascii=False, separators=(",", ":")).encode()
def unie(*c): b = io.BytesIO(); Image.new("RGB", (4, 4), tuple(round(255 * x) for x in c)).save(b, "WEBP", lossless=True); return b.getvalue()
clair = lambda x: 12.92 * x if x < .0031308 else 1.055 * x ** (1 / 2.4) - .055; unies = {}
contenu, index, images, deja = {}, {}, bytearray(), set()
for o in sorted(p.name for p in objets.iterdir() if (p / "vue.json").is_file()):
    fiche, vue = (json.loads((objets / o / n).read_text()) for n in ("fiche.json", "vue.json"))
    for m, v in zip(fiche["matieres"], vue["matieres"]): 
        v["feuille"] = int(m["id"].startswith("ramure"))
        if not v["images"]:  # Une matière sans dessin, le verre ou l'acier nu : sa teinte et un relief plat.
            v["images"] = [f"{o}-{m['id']}-teinte", f"{o}-{m['id']}-relief"]; unies[v["images"][0]] = unie(*map(clair, v["teinte"])); unies[v["images"][1]] = unie(128 / 255, 128 / 255, v["rugosite"])
    contenu |= {f"actifs/{o}/vue.bin": (objets / o / "vue.bin").read_bytes(), f"actifs/{o}/fiche.json": compact(fiche), f"actifs/{o}/vue.json": compact(vue)}
    for i in sorted({i for m in vue["matieres"] for i in m["images"]} - deja):
        b = unies.get(i) or (objets / "images" / (i + ".webp")).read_bytes(); index[i] = {"cote": cotes.get(i, 4), "debut": len(images), "octets": len(b)}; images += b; deja.add(i)
contenu |= {"images.bin": bytes(images), "images.json": compact(index)}; liste = json.dumps([[n, len(b)] for n, b in contenu.items()]).encode()
(sortie / "atelier.paquet").write_bytes(gzip.compress(struct.pack("<I", len(liste)) + liste + b"".join(contenu.values()), 9, mtime=0))
print(len(contenu), "fichiers,", sum(map(len, contenu.values())), "octets,", (sortie / "atelier.paquet").stat().st_size, "comprimés")
