#!/usr/bin/env python3
"""Tirer du monde de bureau une version que le navigateur peut télécharger et garder en mémoire.

python3 alleger.py <mondes/ruelle> <mondes/commun/sayo/allure.bin> <sortie>

Les formes perdent les sommets qui ne se voient pas à la distance où elles servent. Les images, la lumière
et les mouvements gardent leur dessin. Dépend de numpy, Pillow et meshoptimizer, scipy et embreex.
"""
import ctypes, gzip, io, json, os, struct, sys
from pathlib import Path
import numpy as np
import meshoptimizer as mo
from PIL import Image
import vu

Image.MAX_IMAGE_PIXELS = None
# Le paquet Python oublie de décrire cette fonction : sans cela, l'écart passerait pour un entier.
P, N = ctypes.c_void_p, ctypes.c_size_t
mo.simplifier.lib.meshopt_simplifyWithAttributes.argtypes = [P, P, N, P, N, N, P, N, P, N, P, N, ctypes.c_float, ctypes.c_uint, P]
POINT = np.dtype([("p", "<f4", 3), ("n", "<i2", 4), ("c", "u1", 4), ("e", "u1", 4), ("uv", "<f4", 2)])
LEGER = np.dtype([("p", "<u2", 3), ("n", "u1", 2), ("c", "u1", 4), ("e", "u1", 4), ("uv", "<u2", 2)])
FIN = .0010          # mètres perdus par mètre de distance : moins d'un point à l'écran
TENU = .8             # part de sa surface qu'une pièce doit garder
NEZ = 1.1             # on ne colle pas l'œil plus près que cela d'une forme


def octa(n):
    n = n / np.maximum(np.abs(n).sum(1, keepdims=True), 1e-6)
    p = n[:, :2].copy(); dos = n[:, 2] < 0
    p[dos] = (1 - np.abs(n[dos][:, 1::-1])) * np.where(n[dos][:, :2] < 0, -1, 1)
    return np.round((p * .5 + .5) * 254).astype("u1")      # 127 est le milieu exact : un plan droit reste droit


def souder(v, liens):
    """Une seule fois chaque sommet identique."""
    brut = np.ascontiguousarray(v).view("V%d" % v.itemsize)
    _, garde, rang = np.unique(brut, return_index=True, return_inverse=True)
    return garde, rang.reshape(-1)[liens].astype("u4")


def simplifier(p, traits, poids, liens, ecart, verrou=None):
    if len(liens) < 60: return liens
    sortie = np.zeros(len(liens), "u4")
    n = mo.simplify_with_attributes(sortie, liens, p, traits, poids, target_index_count=0, target_error=float(ecart),
                                    options=mo.SIMPLIFY_ERROR_ABSOLUTE, vertex_lock=verrou)
    return rendre(p, liens, sortie[:n])


def rendre(p, avant, apres):
    """Une aiguille ou un pétale plus fin que l'écart s'efface d'un coup. Toute pièce qui fond garde son dessin d'origine."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    _, q = np.unique(np.round(p * 2e4).astype("i8"), axis=0, return_inverse=True); q = q.reshape(-1)
    t, r = avant.reshape(-1, 3), apres.reshape(-1, 3); a = q[t]; n = q.max() + 1
    piece = connected_components(coo_matrix((np.ones(2 * len(a)), (np.r_[a[:, 0], a[:, 1]], np.r_[a[:, 1], a[:, 2]])), (n, n)), False)[1]
    aire = lambda t: np.bincount(piece[q[t[:, 0]]], np.linalg.norm(np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]), axis=1), piece.max() + 1)
    fond = aire(r) < TENU * aire(t)
    return np.concatenate([r[~fond[piece[q[r[:, 0]]]]], t[fond[piece[a[:, 0]]]]]).reshape(-1).astype("u4")


def ranger(liens, n):
    """Ordre de dessin favorable à la puce, puis sommets dans l'ordre où ils servent."""
    b = np.zeros(len(liens), "u4"); mo.optimize_vertex_cache(b, liens, vertex_count=n)
    return b


class Fichier:
    """Des tableaux bout à bout. Chaque colonne d'octets est rangée par différences, pour que gzip y trouve des suites."""
    def __init__(self): self.morceaux = []; self.taille = 0
    def poser(self, a, pas=1):
        a = np.ascontiguousarray(a); largeur = a.itemsize; octets = a.size * largeur
        mot = {1: "u1", 2: "<u2", 4: "<u4"}[largeur]
        m = a.view(mot).reshape(-1, pas).copy()
        if largeur > 1 or pas > 1 or True:
            d = m.copy(); d[1:] -= m[:-1]
            if largeur > 1:
                s = d.view({2: "<i2", 4: "<i4"}[largeur]); bits = largeur * 8 - 1
                d = ((s << 1) ^ (s >> bits)).view(mot)
            plans = d.T.copy().view("u1").reshape(pas, -1, largeur).transpose(0, 2, 1).tobytes()
        r = {"octet": self.taille, "nombre": int(a.size), "pas": pas, "mot": largeur}
        self.morceaux.append(plans); self.taille += octets
        return r
    def ecrire(self, chemin): chemin.write_bytes(gzip.compress(b"".join(self.morceaux), 9, mtime=0))


def main():
    source, allure, sortie = map(Path, sys.argv[1:4]); sortie.mkdir(parents=True, exist_ok=True)
    f = open(source / "monde.bin", "rb"); assert f.read(8) == b"RIVAGE1\0"
    n, = struct.unpack("<Q", f.read(8)); fiche = json.loads(f.read(n)); base = 16 + n
    carte = np.memmap(source / "monde.bin", "u1", "r", offset=base)
    lire = lambda o, t, k: np.frombuffer(carte[o:o + np.dtype(t).itemsize * k].tobytes(), t)
    S, I = fiche["sommets"]["octet"], fiche["indices"]["octet"]

    triangles = lambda i: sum(p["nombre"] for p in fiche["lots"][i]["passes"]) // 3
    pres, gardes = {}, set(range(len(fiche["lots"]))); familles = []
    for g in fiche["familles"]:
        # Deux versions trop voisines font double emploi.
        lots, des = [g["lots"][0]], []
        for i, d in zip(g["lots"][1:], g["des"]):
            if triangles(i) < .55 * triangles(lots[-1]): lots.append(i); des.append(d)
            else: gardes.discard(i)
        for i, d in zip(lots, [0] + des): pres[i] = d
        familles.append({"lots": lots, "des": des, "boite": g["boite"]})

    # Ce qui ne se voit de nulle part et n'ombre rien reste ici. Ce qui bouge, l'eau, le verre et les images trouées partent entiers.
    image = lambda a: Image.open(io.BytesIO(carte[a[0]:a[0] + a[1]].tobytes()))
    trouees = {(k, j) for k, l in enumerate(fiche["livres"]) for j, a in enumerate(l["pages"])
               if (im := image(a["couleur"])).mode == "RGBA" and im.getextrema()[3][0] < 128}
    accueil = json.loads((source / "monde.json").read_text())["accueil"]; m = fiche["marche"]
    places = lire(fiche["poses"]["octet"], "<f4", 8 * fiche["poses"]["nombre"]).reshape(-1, 8)
    fixes, rangs, lieux = {}, {}, {}
    for i in gardes:
        l = fiche["lots"][i]
        if l.get("corps") or l.get("trajet"): continue
        r = [(k, q["premier"] + 3 * np.arange(q["nombre"] // 3)) for k, q in enumerate(l["passes"]) if q["passe"] == "forme" and tuple(map(int, q["matiere"][:2])) not in trouees]
        if not r: continue
        ou = np.concatenate([b for _, b in r]); t = np.stack([carte[I:I + 4 * fiche["indices"]["nombre"]].view("<u4")[ou + k] for k in range(3)], 1).astype("i8")
        fixes[i] = lire(S + l["base"] * 36, POINT, l["sommets"])["p"].astype("f4"), t; rangs[i] = ou; lieux[i] = places[l["pose"]:l["pose"] + l["poses"]]
    memoire = Path(os.environ["VUS"]) if "VUS" in os.environ else None          # le calcul le plus long, gardé d'une fois à l'autre
    if memoire and memoire.exists(): z = np.load(memoire); vus = {i: z[str(i)] for i in fixes}
    else: vus = vu.marquer(fixes, lieux, familles, vu.yeux(m, lire(m["sol"], "<f4", m["n"] ** 2), accueil), fiche["heures"]["soir"]["soleil"])
    if memoire and not memoire.exists(): np.savez_compressed(memoire, **{str(i): x for i, x in vus.items()})
    boites = {i: (fiche["lots"][i]["bas"], fiche["lots"][i]["haut"]) for i in gardes if i not in fixes and any(q["passe"] == "forme" for q in fiche["lots"][i]["passes"])}
    for i in list(boites):          # un trajet balaie tout son chemin
        if (c := fiche["lots"][i].get("trajet")): a = np.array(c)[:, 1:4]; r = np.linalg.norm(np.subtract(*boites[i][::-1])); boites[i] = (a.min(0) - r, a.max(0) + r)
    reflets = vu.refleter(fixes, lieux, familles, boites, vu.yeux(m, lire(m["sol"], "<f4", m["n"] ** 2), accueil))
    print("formes que la mer reflète", len(reflets), "sur", len(gardes), flush=True)
    caches = {}
    for i, (p, t) in fixes.items():
        l = fiche["lots"][i]; souple = sum(q["raide"] for q in l["passes"]) < .5 * sum(q["nombre"] for q in l["passes"])
        caches[i] = set(rangs[i][~vu.etendre(p, t, vus[i], souple)].tolist())
    print("triangles retirés", sum(map(len, caches.values())), flush=True)

    points, liens, corps = Fichier(), Fichier(), Fichier()
    V, L, sommets, premiers, bilan = [], [], 0, 0, [0, 0]
    lots, nouveau = [], {}
    for i, l in enumerate(fiche["lots"]):
        if i not in gardes: continue
        v = lire(S + l["base"] * 36, POINT, l["sommets"]); p = v["p"].astype("f4")
        bas, haut = p.min(0), p.max(0); u0, u1 = v["uv"].min(0), v["uv"].max(0)
        taille, tuv = np.maximum(haut - bas, 1e-5), np.maximum(u1 - u0, 1e-5)
        w = np.zeros(len(v), LEGER)
        w["p"] = np.round((p - bas) / taille * 65535); w["uv"] = np.round((v["uv"] - u0) / tuv * 65535)
        nn = v["n"][:, :3].astype("f4") / 32767; w["n"] = octa(nn); w["c"] = v["c"]; w["e"] = v["e"]
        peau = l.get("corps"); liensPeau = None
        if peau:
            k = l["sommets"] * peau["par"]
            os_ = lire(peau["os"], "<u2", k).reshape(-1, peau["par"]); po = lire(peau["poids"], "<f4", k).reshape(-1, peau["par"])
            assert os_.max() < 256 and peau["par"] == 4
            q = np.round(po * 255).astype("i4"); q[np.arange(len(q)), q.argmax(1)] += 255 - q.sum(1)
            liensPeau = np.concatenate([os_, q], 1).astype("u1")
        echelle = float(lire(fiche["poses"]["octet"] + 32 * l["pose"] + 12, "<f4", 1)[0])
        loin = max(pres.get(i, 0), NEZ); ecart = FIN * loin / max(echelle, 1e-3)
        if peau: ecart = .0005 if l["nom"] != "sayo" else .0002
        traits = np.concatenate([nn, v["uv"] * (1 if tuv.max() < 50 else 0), v["c"][:, :4] / 255.], 1).astype("f4")
        poids = np.array([.35 * loin * .012] * 3 + [.004 * loin] * 2 + [.02 * loin] * 4, "f4")
        passes = []; tout = []
        for q in l["passes"]:
            a = lire(I + 4 * q["premier"], "<u4", q["nombre"]).reshape(-1, 3); parts = []
            reste = np.array([q["premier"] + 3 * k not in caches.get(i, ()) for k in range(len(a))], bool); raide = q["raide"] // 3
            for bout in (a[:raide][reste[:raide]].reshape(-1), a[raide:][reste[raide:]].reshape(-1)):
                if not len(bout): parts.append(bout); continue
                # Les copies d'un même point se recollent avant de simplifier, sinon chaque triangle reste seul.
                garde, t = souder(w, bout); z = garde
                r = simplifier(p[z], traits[z], poids, t, ecart) if q["passe"] != "eau" else t
                if len(r): r = ranger(r, len(z))
                parts.append(z[r].astype("u4"))
            if not sum(map(len, parts)): bilan[0] += q["nombre"]; continue
            bilan[0] += q["nombre"]; bilan[1] += sum(map(len, parts)); tout += parts
            passes.append([{"forme": 0, "eau": 1, "vitre": 2}[q["passe"]], q["matiere"], sum(map(len, parts)), len(parts[0])])
        if not tout: nouveau[i] = None; continue
        t = np.concatenate(tout); _, debut, rang = np.unique(t, return_index=True, return_inverse=True)
        ordre = np.argsort(np.argsort(debut)); garde = t[np.sort(debut)]; t = ordre[rang.reshape(-1)].astype("u4")
        x = {"nom": l["nom"], "base": sommets, "sommets": len(garde), "premier": premiers, "passes": passes,
             "pose": l["pose"], "poses": l["poses"], "bas": l["bas"], "haut": l["haut"],
             "cadre": [*map(float, bas), *map(float, taille), *map(float, u0), *map(float, tuv)]}
        if i in reflets: x["reflet"] = True
        if l.get("trajet"): x["trajet"] = l["trajet"]
        if peau:
            x["corps"] = {k: peau[k] for k in ("images", "nombre", "cadence", "boucle", "reprise", "suites") if k in peau}
            x["corps"]["liens"] = corps.poser(liensPeau[garde], 8)
            if l["nom"] == "sayo": x["corps"]["images"] = 0          # son allure la remplace
            else: x["corps"]["poses"] = mouvement(corps, lire(peau["poses"], "<f4", peau["images"] * peau["nombre"] * 12), peau["nombre"])
        V.append(w[garde]); L.append(t + sommets); sommets += len(garde); premiers += len(t)
        nouveau[i] = len(lots); lots.append(x)
        if len(lots) % 100 == 0: print(len(lots), bilan[0] // 3, "->", bilan[1] // 3, "sommets", sommets, flush=True)
    V = np.concatenate(V); L = np.concatenate(L)
    colonnes = {k: points.poser(V[k].reshape(-1), V[k].shape[1]) for k in LEGER.names}
    indices = liens.poser(L, 1)
    points.ecrire(sortie / "sommets.bin"); liens.ecrire(sortie / "indices.bin")

    for g in familles: g["lots"] = [nouveau[i] for i in g["lots"]]          # None : cette version ne se voit jamais
    m = fiche["marche"]; N = m["n"] ** 2
    for q in m["mobiles"]:
        if "lot" in q and q["lot"] is not None: q["lot"] = nouveau[q["lot"]]
    marche = {**{k: m[k] for k in ("n", "x0", "y0", "pas", "depart", "cap", "mobiles")},
              "sol": corps.poser(lire(m["sol"], "<u4", N)), "dessus": corps.poser(lire(m["dessus"], "<u4", N)),
              "matieres": corps.poser(lire(m["matieres"], "u1", N))}
    brut = allure.read_bytes(); tete = brut[:32]; os_, pas_, repos = struct.unpack("<3I", tete[8:20]); z = np.frombuffer(brut[32:], "<f4")
    pas = {"tete": list(tete), "fixe": corps.poser(z[:3 * os_].view("<u4"), 3), "poses": mouvement(corps, z[3 * os_:], os_)}
    h = fiche["heures"]["soir"]; s = h["sondes"]; K = int(np.prod(s["taille"]))
    sondes = lire(s["octet"], "<u2", K * 4).reshape(-1, 4)[:, :3]
    h["sondes"] = {"taille": s["taille"], "bas": s["bas"], "haut": s["haut"], "valeurs": corps.poser(sondes, 3)}
    poses = corps.poser(lire(fiche["poses"]["octet"], "<u4", 8 * fiche["poses"]["nombre"]), 8)
    fils = corps.poser(lire(fiche["fils"]["octet"], "<u4", 8 * fiche["fils"]["nombre"]), 8)
    corps.ecrire(sortie / "reste.bin")

    livres = []
    for k, l in enumerate(fiche["livres"]):
        pages = []
        for j, a in enumerate(l["pages"]):
            noms = []
            for quoi, q in (("couleur", 84), ("pente", 88)):
                im = image(a[quoi]).convert("RGBA" if quoi == "couleur" else "RGB")
                if quoi == "couleur" and im.getextrema()[3][0] == 255: im = im.convert("RGB")
                nom = f"{quoi}-{k}-{j:02}.webp"; im.save(sortie / nom, quality=q, method=6, exact=True); noms.append(nom)
            pages.append(noms)
        livres.append({"cote": l["cote"], "pages": pages})
    image(h["ciel"]).convert("RGB").save(sortie / "ciel.webp", quality=90, method=6); h["ciel"] = "ciel.webp"
    fiche = {"version": 1, "sommets": {"nombre": sommets, **colonnes}, "indices": indices, "lots": lots, "familles": familles,
             "lampes": fiche["lampes"], "baies": fiche["baies"], "poses": poses, "fils": fils, "livres": livres, "heure": h, "marche": marche, "allure": pas}
    (sortie / "ruelle.json").write_text(json.dumps(fiche, ensure_ascii=False, separators=(",", ":"), default=float))
    print("triangles", bilan[0] // 3, "->", bilan[1] // 3, "sommets", sommets, "octets", sum(a.stat().st_size for a in sortie.iterdir()))


def mouvement(fichier, poses, os_):
    """Chaque nombre d'un mouvement, sur seize bits entre ses deux extrêmes."""
    a = np.array(poses, "f4").reshape(-1, os_ * 12); bas = a.min(0); t = np.maximum(a.max(0) - bas, 1e-9)
    return {"bas": fichier.poser(bas.view("<u4")), "taille": fichier.poser(t.view("<u4")), "valeurs": fichier.poser(np.round((a - bas) / t * 65535).astype("<u2"), os_ * 12)}


if __name__ == "__main__": main()
