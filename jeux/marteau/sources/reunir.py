#!/usr/bin/env python3
"""Réunit ce que preparer.py a converti : reunir.py <établi> <converti> <marteau/etabli>. Demande numpy.
Écrit simulation.bin (ce que lit la simulation), maillages.bin et vue.json (ce que lit l'image), ciel.bin (les reflets)."""
import gzip, json, pathlib, shutil, sys
import numpy as np
src, conv, but = map(pathlib.Path, sys.argv[1:4]); but.mkdir(parents=True, exist_ok=True)
COMPLETS = ["planche", "bocal", "boite", "brique", "clou", "clou-terni", "clou-rouille", "clou-tordu", "couvercle"]  # la simulation les plie, les casse ou les découpe
scene = json.loads((src / "scene.json").read_text()); ordre = list(dict.fromkeys(o["objet"] for o in scene["objets"]))
serre = lambda b: gzip.compress(b, 9, mtime=0)
l = [("scene.json", src / "scene.json")] + [(f"{o}/objet.json", src / o / "objet.json") for o in ordre] + [(f"{o}/objet.bin", src / o / "objet.bin") for o in COMPLETS] + [(f"sons/{f.name}", f) for f in sorted((src / "sons").glob("*.wav"))]
(but / "simulation.bin").write_bytes(serre(b"".join(f.read_bytes() for _, f in l))); (but / "simulation.json").write_text(json.dumps([[n, f.stat().st_size] for n, f in l], separators=(",", ":")))
objets, lot = [], []
for o in ordre:
    j = json.loads((conv / o / "vue.json").read_text()); b = (conv / o / "vue.bin").read_bytes(); b += bytes(-len(b) % 4); lot.append(b); objets.append({"nom": o, "octets": len(b), **j}); (but / o).mkdir(exist_ok=True)
    for f in (conv / o).glob("*.webp"): shutil.copyfile(f, but / o / f.name)
(but / "maillages.bin").write_bytes(serre(b"".join(lot)))
# MARK: le ciel
d = (src / "lumiere.hdr").read_bytes(); i = d.index(b"\n\n") + 2; k = d.index(b"\n", i); _, h, _, w = d[i:k].split(); h, w = int(h), int(w); d = np.frombuffer(d, np.uint8)[k + 1:]; im = np.zeros((h, w, 4), np.uint8); p = 0
for y in range(h):
    p += 4
    for c in range(4):
        x = 0
        while x < w:
            n = int(d[p]); p += 1
            if n > 128: im[y, x:x + n - 128, c] = d[p]; x += n - 128; p += 1
            else: im[y, x:x + n, c] = d[p:p + n]; x += n; p += n
ciel = im[:, :, :3].astype(np.float64) * np.exp2(im[:, :, 3:4].astype(float) - 136); ciel = ciel.reshape(512, h // 512, 1024, w // 1024, 3).mean((1, 3)); H, W = 512, 1024
te = np.pi * (np.arange(H) + .5) / H; ph = 2 * np.pi * ((np.arange(W) + .5) / W - .5); X = np.sin(te)[:, None] * np.cos(ph); Y = np.repeat(np.cos(te)[:, None], W, 1); Z = np.sin(te)[:, None] * np.sin(ph); dw = (2 * np.pi / W * np.pi / H * np.sin(te))[:, None]
L = scene["lumiere"]; F = L["fenetre"]; force = L["force"]
# exposition et blanc : ce que mesurerait une cellule posée sur l'établi, fenêtre comprise
def eclairement(n): return (ciel * (np.clip(X * n[0] + Y * n[1] + Z * n[2], 0, None) * dw)[:, :, None]).sum((0, 1)) * force
C, U, V, E = (np.array(F[x], float) for x in ("centre", "u", "v", "eclat")); N = np.cross(U, V); a = np.linalg.norm(N); N /= a; g = (np.arange(32) + .5) / 16 - 1; P = C + g[:, None, None] * U + g[None, :, None] * V; r = np.linalg.norm(P, axis=2)
def fenetre(n): return E * (np.clip(P @ np.array(n, float), 0, None) / r * 4 * a / 1024 * np.abs(P @ N) / r ** 3).sum()
cotes = [eclairement(n) + fenetre(n) for n in ((1, 0, 0), (-1, 0, 0), (0, 0, 1), (0, 0, -1))]; e = .6 * (eclairement((0, 1, 0)) + fenetre((0, 1, 0))) + .4 * max(cotes, key=lambda c: c[1]); lum = np.array([.2126, .7152, .0722]); m = lum @ e
q = (m / np.maximum(e, 1e-3 * m)) ** .72; blanc = q / (lum @ (q * e / m)); expo = scene["oeil"]["exposition"] * np.pi / m
# Ce que les deux murs et l'établi cachent de la pièce : ils renvoient leur propre lumière, plus douce.
haut = eclairement((0, 1, 0)) + fenetre((0, 1, 0)); rebond = haut * np.array([.40, .27, .15]) * .6 / np.pi / force  # le bois éclairé éclaire à son tour le dessous et les flancs
mur = ((Z < 0) & (np.abs(X / np.minimum(Z, -1e-6)) < 1.3) & (Y < -Z * 1.1)) | ((X < 0) & (Y < -X * 1.1)); moyen = (ciel * dw[:, :, None]).sum((0, 1)) / (4 * np.pi); vu = np.where(mur[:, :, None], moyen * np.array([.5, .42, .33]) + rebond * .45, ciel); vu = np.where(Y[:, :, None] < -.03, rebond, vu)
base = [.282095 + 0 * X, .488603 * Y, .488603 * Z, .488603 * X, 1.092548 * X * Y, 1.092548 * Y * Z, .315392 * (3 * Z * Z - 1), 1.092548 * X * Z, .546274 * (X * X - Y * Y)]
sonde = [float((vu[:, :, c] * b * dw).sum()) for b in base for c in range(3)]
cache = np.where(mur[:, :, None], vu * .6 + ciel * .4, ciel)[::-1]
ex = np.clip(np.floor(np.log2(np.maximum(cache.max(2), 1e-9))) + 16, 0, 31); s = np.exp2(ex - 24); mm = np.minimum(np.round(cache / s[:, :, None]), 511).astype(np.uint32); (but / "ciel.bin").write_bytes(serre((mm[:, :, 0] | mm[:, :, 1] << 9 | mm[:, :, 2] << 18 | ex.astype(np.uint32) << 27).astype("<u4").tobytes()))
(but / "vue.json").write_text(json.dumps({"ordre": ordre, "objets": objets, "oeil": scene["oeil"], "lumiere": L, "sonde": [round(x, 5) for x in sonde], "blanc": [round(float(x), 5) for x in blanc], "expo": round(float(expo), 5)}, separators=(",", ":")))
print("exposition", expo, "blanc", blanc, "sonde", sonde[:3], "ciel moyen", moyen)
