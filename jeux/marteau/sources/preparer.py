#!/usr/bin/env python3
"""Un objet de l'établi vers le navigateur : maillage allégé et rangé serré, images en WebP.

  preparer.py <établi> <sortie> <objet>...
Demande numpy, pillow, texture2ddecoder et meshoptimizer. Les originaux ne sont que lus."""
import ctypes, json, pathlib, struct, sys
import numpy as np
from PIL import Image
import texture2ddecoder, meshoptimizer as mo
from meshoptimizer._loader import lib as _lib
# Le paquet Python ne déclare pas ses types : sans cela les tailles passent en 32 bits et l'appel tombe.
_p, _n, _f = ctypes.c_void_p, ctypes.c_size_t, ctypes.c_float
_lib.meshopt_simplifyWithAttributes.argtypes = [_p, _p, _n, _p, _n, _n, _p, _n, _p, _n, _p, _n, _f, ctypes.c_uint, _p]
_lib.meshopt_simplifyWithAttributes.restype = _n

SOMMET = np.dtype([("p", "<f4", 3), ("n", "<f4", 3), ("uv", "<f4", 2), ("t", "<f4", 3), ("libre", "<f4")])
# côté des images, puis triangles gardés au plus par objet
COTE = {"marteau": 2048, "planche": 2048, "etabli": 4096, "bocal": 1024, "boite": 2048, "brique": 2048, "billot": 1024, "enclume": 1024,
        "clou": 512, "clou-terni": 512, "clou-rouille": 512, "clou-tordu": 512, "rabot": 1024, "couvercle": 512, "copeaux": 1024, "crayon": 512, "chute": 512}
TRIANGLES = {"marteau": 90000, "etabli": 45000, "bocal": 50000, "billot": 25000, "enclume": 26000, "boite": 30000, "brique": 26000, "copeaux": 40000,
             "clou": 2600, "clou-terni": 2600, "clou-rouille": 2600, "clou-tordu": 2600, "planche": 13200, "couvercle": 6000, "rabot": 16000}

def image(f, cote):
    d = f.read_bytes(); m, w, h, n, code = struct.unpack_from("<4sIIII", d); i = 20
    assert m == b"SMTX" and w == h
    while w > cote: i += ((w + 3) // 4) ** 2 * 16; w //= 2
    a = np.frombuffer(texture2ddecoder.decode_astc(d[i:i + ((w + 3) // 4) ** 2 * 16], w, w, 4, 4), np.uint8).reshape(w, w, 4)
    a = a[:, :, [2, 1, 0, 3]]
    if code == 2:  # deux canaux : x dans le rouge, y dans l'opacité ; z se retrouve
        x, y = a[:, :, 0] / 127.5 - 1, a[:, :, 3] / 127.5 - 1; z = np.sqrt(np.clip(1 - x * x - y * y, 0, 1))
        a = np.stack([a[:, :, 0], a[:, :, 3], np.uint8(np.round(z * 127.5 + 127.5))], 2)
    return a

def main():
    src, but = map(pathlib.Path, sys.argv[1:3])
    for nom in sys.argv[3:]:
        d = src / nom; j = json.loads((d / "objet.json").read_text()); s = but / nom; s.mkdir(parents=True, exist_ok=True)
        cote = COTE.get(nom, 1024)
        for m in {m["images"]: m for m in j["matieres"].values() if m.get("images")}:
            for suite, q in (("couleur", 86), ("normale", 90), ("mat", 82)):
                f = d / f"{m}_{suite}.astc4"
                if not f.exists(): print("absent", f.name); continue
                a = image(f, cote if suite == "couleur" else min(cote, 2048)); Image.fromarray(a[:, :, :3]).save(s / f"{m}_{suite}.webp", quality=q, method=4)
        b = (d / "objet.bin").read_bytes(); n = j["sommets"]; v = np.frombuffer(b, SOMMET, n); idx = np.frombuffer(b, "<u4", j["indices"], n * 48)
        part = min(1, TRIANGLES.get(nom, 10**9) * 3 / max(1, len(idx))); V, I, formes = [], [], []; base = 0
        for f in j["formes"]:
            i = idx[f["debut"]:f["debut"] + f["nombre"]]; u, r = np.unique(i, return_inverse=True); w = v[u]; r = r.astype(np.uint32)
            if part < 1 and len(r) > 600:
                sortie = np.zeros(len(r), np.uint32); a = np.concatenate([w["n"], w["uv"], w["t"]], 1).astype(np.float32).copy()
                k = mo.simplify_with_attributes(sortie, r, np.ascontiguousarray(w["p"]), a, np.array([.02] * 3 + [.02] * 2 + [.004] * 3, np.float32), target_index_count=int(len(r) * part) // 3 * 3, target_error=.02)
                r = sortie[:k]; u, r = np.unique(r, return_inverse=True); w = w[u]; r = r.astype(np.uint32)
            formes.append({"nom": f["nom"], "matiere": f["matiere"], "debut": sum(map(len, I)), "nombre": len(r)}); V.append(w); I.append(r + base); base += len(w)
        V = np.concatenate(V); I = np.concatenate(I); p0, p1 = V["p"].min(0), V["p"].max(0); u0, u1 = V["uv"].min(0), V["uv"].max(0)
        q = np.zeros(len(V), np.dtype([("p", "<u2", 4), ("n", "<i2", 4), ("t", "i1", 4), ("uv", "<u2", 2)]))
        q["p"][:, :3] = np.round((V["p"] - p0) / np.maximum(p1 - p0, 1e-9) * 65535); l0, l1 = V["libre"].min(), V["libre"].max(); q["p"][:, 3] = np.round((V["libre"] - l0) / max(l1 - l0, 1e-9) * 65535)
        q["n"][:, :3] = np.round(np.clip(V["n"], -1, 1) * 32767); q["t"][:, :3] = np.round(np.clip(V["t"], -1, 1) * 127); q["uv"] = np.round((V["uv"] - u0) / np.maximum(u1 - u0, 1e-9) * 65535)
        court = len(V) < 65536; (s / "vue.bin").write_bytes(q.tobytes() + I.astype("<u2" if court else "<u4").tobytes())
        (s / "vue.json").write_text(json.dumps({"sommets": len(V), "indices": len(I), "court": court, "p": [p0.tolist(), p1.tolist()], "uv": [u0.tolist(), u1.tolist()], "libre": [float(l0), float(l1)], "formes": formes, "matieres": j["matieres"]}, separators=(",", ":")))
        print(nom, len(idx) // 3, "->", len(I) // 3, "triangles,", sum(x.stat().st_size for x in s.iterdir()) // 1024, "Ko")
main()
