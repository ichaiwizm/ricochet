#!/usr/bin/env python3
"""Les objets de la bibliothèque vers le navigateur : maillages allégés et rangés serré, images en WebP.

  preparer.py [--regles <regles.json>] <actifs> <sortie> [objet...]
Demande numpy, pillow, texture2ddecoder et meshoptimizer. Les originaux ne sont que lus.

Pour chaque objet : fiche.json est la fiche d'origine, avec les nouvelles plages, ce que lit la simulation ;
vue.bin et vue.json sont le dessin. Un sommet tient sur 20 octets : position et rang de la partie (4 × 16 bits),
normale et matière, tangente et son sens, texture (2 × 16 bits flottants)."""
import ctypes, hashlib, json, pathlib, struct, sys
import numpy as np
from PIL import Image
import texture2ddecoder, meshoptimizer as mo
from meshoptimizer._loader import lib as _lib
_p, _n, _f = ctypes.c_void_p, ctypes.c_size_t, ctypes.c_float
_lib.meshopt_simplifyWithAttributes.argtypes = [_p, _p, _n, _p, _n, _n, _p, _n, _p, _n, _p, _n, _f, ctypes.c_uint, _p]
_lib.meshopt_simplifyWithAttributes.restype = _n

SOMMET = np.dtype([("p", "<f4", 3), ("n", "<f4", 3), ("t", "<f4", 4), ("uv", "<f4", 2)])
SERRE = np.dtype([("p", "<u2", 3), ("partie", "<u2"), ("n", "i1", 3), ("m", "u1"), ("t", "i1", 4), ("uv", "<f2", 2)])
# Niveaux gardés (rang d'origine, part des triangles), part pour les morceaux d'une pièce cassée, côté des images.
REGLES = {
    "camion": ([(1, 1), (2, .6)], .34, 256), "jeep": ([(1, 1), (2, .6)], .34, 256),
    "soldat": ([(0, .8), (1, .6), (2, .6)], 1, 256),
    "arbre": ([(1, .55), (2, .6), (2, .16)], .1, 256), "rocher": ([(1, .5), (2, .35), (2, .1)], .12, 256),
}
ARME = ([(0, 1), (2, 1), (2, .4)], .6, 512)

def image(f, cote):
    d = f.read_bytes(); m, w, h, n, code = struct.unpack_from("<4sIIII", d); i = 20
    assert m == b"SMTX"
    blocs = lambda: ((w + 3) // 4) * ((h + 3) // 4) * 16
    while min(w, h) > cote: i += blocs(); w //= 2; h //= 2
    a = np.frombuffer(texture2ddecoder.decode_astc(d[i:i + blocs()], w, h, 4, 4), np.uint8).reshape(h, w, 4)[:, :, [2, 1, 0, 3]]
    im = Image.fromarray(a[:, :, :3]); return im if (w, h) == (cote, cote) else im.resize((cote, cote), Image.LANCZOS)

def alleger(v, r, part):
    """Moins de triangles, sans toucher au contour ni aux arêtes que portent les normales."""
    if part >= 1 or len(r) < 120: return r
    a = np.concatenate([v["n"], v["uv"]], 1).astype(np.float32); sortie = np.zeros(len(r), np.uint32)
    k = mo.simplify_with_attributes(sortie, r, np.ascontiguousarray(v["p"]), a, np.array([.03] * 3 + [.01] * 2, np.float32), target_index_count=max(12, int(len(r) * part) // 3 * 3), target_error=.03)
    return sortie[:k]

def tailler(v, r, part):
    """Pour un morceau qu'on ne voit que cassé : la forme d'abord. Les sommets confondus se rejoignent, puis chaque
    coin reprend, parmi les sommets d'origine à cet endroit, celui dont la normale suit la nouvelle face."""
    if part >= 1 or len(r) < 60: return r
    lieux, ici = np.unique(v["p"][r], axis=0, return_inverse=True); ici = ici.reshape(-1).astype(np.uint32); sortie = np.zeros(len(r), np.uint32)
    k = mo.simplify(sortie, ici, np.ascontiguousarray(lieux), target_index_count=max(12, int(len(r) * part) // 3 * 3), target_error=.04, options=mo.SIMPLIFY_PRUNE); t = sortie[:k]
    if not k: return r
    ordre = np.argsort(ici, kind="stable"); debuts = np.searchsorted(ici[ordre], np.arange(len(lieux) + 1)); a, b, c = (lieux[t[x::3]] for x in range(3)); f = np.cross(b - a, c - a); f /= np.maximum(np.linalg.norm(f, axis=1, keepdims=True), 1e-20)
    neuf = np.empty(k, np.uint32)
    for n, q in enumerate(t):
        ces = r[ordre[debuts[q]:debuts[q + 1]]]; neuf[n] = ces[np.argmax(v["n"][ces] @ f[n // 3])] if len(ces) > 1 else ces[0]
    return neuf

def main():
    if sys.argv[1] == "--regles": REGLES.update(json.loads(pathlib.Path(sys.argv[2]).read_text())); del sys.argv[1:3]
    src, but = map(pathlib.Path, sys.argv[1:3]); images = {}
    fait = but / "images.json"
    if fait.exists(): images = json.loads(fait.read_text())
    for nom in sys.argv[3:]:
        d = src / nom; j = json.loads((d / "actif.json").read_text()); s = but / nom; s.mkdir(parents=True, exist_ok=True)
        garde, casse, cote = REGLES.get(nom, ARME); rang = {m["id"]: i for i, m in enumerate(j["matieres"])}; assert len(rang) < 256
        b = np.memmap(d / "geometrie.bin", np.uint8, "r"); n = j["nombreSommets"]; v = b[:n * 48].view(SOMMET); idx = b[n * 48:n * 48 + j["nombreIndices"] * 4].view("<u4")
        poids = np.frombuffer((d / "peau.bin").read_bytes()[-n * 8:], "<u8") if j.get("peau") else None
        V, I, W, parties, base, debut, avant = [], [], [], 0, 0, 0, 0
        def ranger(m, part, partie, reduire=alleger):
            """Range un maillage et rend sa nouvelle fiche. Les indices restent locaux au maillage, comme à l'origine."""
            nonlocal base, debut, avant
            w = np.array(v[m["premierSommet"]:m["premierSommet"] + m["nombreSommets"]]); groupes, listes = [], []
            for g in m["groupes"]:
                r = reduire(w, np.array(idx[g["premierIndice"]:g["premierIndice"] + g["nombreIndices"]], np.uint32), part); avant += g["nombreIndices"]
                if len(r): listes.append((g["matiere"], r))
            # Un sommet appartient à une seule matière : elle voyage avec lui.
            sommets, n0, d0, k = [], base, debut, 0
            for mat, r in listes:
                u, r = np.unique(r, return_inverse=True); q = np.zeros(len(u), SERRE); x = w[u]
                q["partie"] = partie; q["m"] = rang[mat]; q["n"] = np.round(np.clip(x["n"], -1, 1) * 127); q["t"] = np.round(np.clip(x["t"], -1, 1) * 127); q["uv"] = x["uv"]
                V.append((x["p"], q)); W.append(poids[m["premierSommet"] + u] if poids is not None else None)
                I.append(r.astype(np.uint32) + base); groupes.append({"matiere": mat, "premierIndice": debut, "nombreIndices": len(r)}); base += len(u); debut += len(r); k += len(u)
            neuf = {"premierSommet": n0, "nombreSommets": k, "groupes": groupes}
            if "ecartReel" in m: neuf["ecartReel"] = m["ecartReel"]
            return neuf
        np_ = len(j["pieces"]); plages = {"niveaux": [], "morceaux": []}
        nouveaux = [[] for _ in j["pieces"]]
        for k, (niveau, part) in enumerate(garde):
            lot = []
            for i, p in enumerate(j["pieces"]):
                m = p["niveaux"][min(niveau, len(p["niveaux"]) - 1)]; x = ranger(m, part if niveau < len(p["niveaux"]) else 1, i); nouveaux[i].append(x); lot.append([x["groupes"][0]["premierIndice"] if x["groupes"] else debut, sum(g["nombreIndices"] for g in x["groupes"])])
            plages["niveaux"].append(lot)
        for i, m in enumerate(j["morceaux"]):
            if not m.get("maillage"): plages["morceaux"].append([debut, 0]); continue
            x = ranger(m["maillage"], casse, np_ + i, tailler); m["maillage"] = x; plages["morceaux"].append([x["groupes"][0]["premierIndice"] if x["groupes"] else debut, sum(g["nombreIndices"] for g in x["groupes"])])
        for p, x in zip(j["pieces"], nouveaux): p["niveaux"] = x
        P = np.concatenate([a for a, _ in V]); Q = np.concatenate([q for _, q in V]); I = np.concatenate(I); p0, p1 = P.min(0), P.max(0); Q["p"] = np.round((P - p0) / np.maximum(p1 - p0, 1e-9) * 65535)
        j["nombreSommets"], j["nombreIndices"] = len(Q), len(I)
        liste = []
        for m in j["matieres"]:
            for k in ("sources", "provenance", "usage"): m.pop(k, None)
            t = m.get("textures"); paire = []
            if t and (d / f"{t}_couleur.astc4").exists():
                for suite, q in (("couleur", 84), ("relief", 86)):
                    f = d / f"{t}_{suite}.astc4"; cle = hashlib.sha256(f.read_bytes()).hexdigest()[:12] + f"-{cote}"
                    if cle not in images: (but / "images").mkdir(exist_ok=True); image(f, cote).save(but / "images" / f"{cle}.webp", quality=q, method=4); images[cle] = cote
                    paire.append(cle)
            liste.append({"teinte": m.get("teinte", m.get("interieur", [.8, .68, .36])), "rugosite": m.get("rugosite", .6), "metal": m.get("metal", 0), "vernis": m.get("vernis", 0), "transparence": m.get("transparence", 0), "images": paire})
        (s / "fiche.json").write_text(json.dumps(j, separators=(",", ":"), ensure_ascii=False))
        o = Q.tobytes() + I.astype("<u4").tobytes() + (np.concatenate(W).tobytes() if poids is not None else b"")
        (s / "vue.bin").write_bytes(o)
        (s / "vue.json").write_text(json.dumps({"sommets": len(Q), "indices": len(I), "p": [p0.tolist(), p1.tolist()], "peau": poids is not None, "pieces": np_, **plages, "matieres": liste}, separators=(",", ":")))
        print(f"{nom} : {avant // 3} -> {len(I) // 3} triangles, {len(Q)} sommets, {len(o) >> 10} Ko, niveaux", [sum(x[1] for x in l) // 3 for l in plages["niveaux"]], "morceaux", sum(x[1] for x in plages["morceaux"]) // 3, flush=True)
    fait.write_text(json.dumps(images))
main()
