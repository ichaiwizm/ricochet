"""Ce que l'on peut voir de la ruelle en y marchant, et ce qui y porte une ombre. Le reste n'est pas envoyé au navigateur."""
import os
import numpy as np
from embreex import rtcore_scene as rt
from embreex.mesh_construction import TriangleMesh

ESPACE, TOURS, PAR_OEIL = .8, 6, 50_000
UN_SUR = int(os.environ.get("UN_SUR", 1))      # pour un essai rapide : une place de l'œil sur tant
GRAND = 256


def yeux(m, sol, accueil):
    """Les places de l'œil : derrière l'épaule de Sayo, partout où elle peut aller, dans six directions."""
    n, pas, x0, y0 = m["n"], m["pas"], m["x0"], m["y0"]
    h = sol.reshape(n, n); ok = h > -1e8
    i, j = int((accueil["position"][0] - x0) / pas), int((accueil["position"][1] - y0) / pas)
    pris = np.zeros_like(ok); file = [(j, i)]; pris[j, i] = True
    while file:
        b, a = file.pop()
        for c, d in ((b + 1, a), (b - 1, a), (b, a + 1), (b, a - 1)):
            if 0 <= c < n and 0 <= d < n and ok[c, d] and not pris[c, d] and abs(h[c, d] - h[b, a]) <= .36:
                pris[c, d] = True; file.append((c, d))
    b, a = np.nonzero(pris); k = np.unique(np.c_[(b * pas / ESPACE).astype(int), (a * pas / ESPACE).astype(int)], axis=0, return_index=True)[1]
    pieds = np.c_[x0 + (a[k] + .5) * pas, y0 + (b[k] + .5) * pas, h[b[k], a[k]]]
    p, o, cap, site = map(np.array, (accueil["position"], accueil["suivi"]["oeil"], np.radians(accueil["cap"]), np.radians(accueil["site"])))
    e = o - p; c, s = np.cos(cap), np.sin(cap); epaule = e[0] * s - e[1] * c; recul = -(e[0] * c + e[1] * s)
    r = [pieds + [0, 0, e[2]]]
    for t in np.arange(TOURS) * 2 * np.pi / TOURS + cap:
        r.append(pieds + [-np.cos(t) * recul + np.sin(t) * epaule, -np.sin(t) * recul - np.cos(t) * epaule, e[2]])
    print("places de Sayo", len(pieds), "places de l'œil", sum(map(len, r)), flush=True)
    return np.concatenate(r).astype("f4")[::UN_SUR]


def marquer(lots, poses, familles, oeils, soleil):
    """lots : {rang: (points, triangles)}. Rend pour chacun un booléen par triangle."""
    vus = {i: np.zeros(len(t), bool) for i, (_, t) in lots.items()}
    de = {i: (f, v) for f in familles for v, i in enumerate(f["lots"])}; rng = np.random.default_rng(7)
    for tour in range(max(len(f["lots"]) for f in familles)):
        scene = rt.EmbreeScene(); debut, qui, P, T, n, k = [0], [], [], [], 0, 0
        for i, (p, t) in lots.items():
            if i in de and de[i][1] != min(tour, len(de[i][0]["lots"]) - 1): continue
            for q in poses[i]:
                x = p * q[3]; w = np.c_[q[4] * x[:, 0] - q[5] * x[:, 1], q[5] * x[:, 0] + q[4] * x[:, 1], x[:, 2]] + q[:3]
                P.append(w.astype("f4")); T.append(t + n); n += len(w); k += len(t); debut.append(k); qui.append(i)
        TriangleMesh(scene, np.concatenate(P), np.concatenate(T).astype("i4")); debut = np.array(debut)
        bornes = np.array([((0, 1e9) if i not in de else ([0, *de[i][0]["des"]][de[i][1]] * .8, ([*de[i][0]["des"], 1e9])[de[i][1]] * 1.2)) for i in qui])
        print("tour", tour, k, "triangles en place", flush=True)

        def lancer(o, d, mesure=True):
            r = scene.run(o, d, output=1); ok = r["primID"] >= 0; prim = r["primID"][ok]
            g = np.searchsorted(debut, prim, "right") - 1
            if mesure:
                loin = r["tfar"][ok]; bon = (loin >= bornes[g, 0]) & (loin <= bornes[g, 1]); prim, g = prim[bon], g[bon]
            uniq = np.unique(prim); g = np.searchsorted(debut, uniq, "right") - 1
            for a in np.unique(g): vus[qui[a]][uniq[g == a] - debut[a]] = True
        for j, o in enumerate(oeils):
            d = rng.normal(size=(PAR_OEIL, 3)).astype("f4"); d /= np.linalg.norm(d, axis=1, keepdims=True)
            d[:, 2] = np.where(d[:, 2] > .75, -d[:, 2], d[:, 2])
            lancer(np.broadcast_to(o, d.shape).copy(), d)
            if j % 400 == 0: print("  ", j, sum(int(v.sum()) for v in vus.values()), flush=True)
        # Le soleil, finement autour de la ruelle, plus largement au loin. Toutes les versions portent leur ombre.
        s = np.array(soleil, "f4"); s /= np.linalg.norm(s); u = np.cross(s, [0, 0, 1]); u /= np.linalg.norm(u); v = np.cross(u, s)
        for centre, rayon, pas in ((oeils.mean(0), 34, .016), (oeils.mean(0), 220, .16)):
            a = np.arange(-rayon, rayon, pas)
            for b in np.array_split(a, max(1, len(a) // 250)):
                x, y = np.meshgrid(a, b); o = centre + x.reshape(-1, 1) * u + y.reshape(-1, 1) * v + s * 300
                lancer(o.astype("f4"), np.broadcast_to(-s, (len(o), 3)).astype("f4").copy(), rayon > 100)
        del scene
    return vus


def refleter(lots, poses, familles, boites, oeils):
    """Ce que la mer peut renvoyer à l'œil, d'où que Sayo la regarde. Le reste ne se dessine pas dans le reflet.
    boites : {rang: (bas, haut)} pour ce qui bouge. Rend l'ensemble des rangs."""
    simples = {i: v for f in familles for v, i in enumerate(f["lots"])}; rng = np.random.default_rng(11)
    debut, qui, P, T, n, k = [0], [], [], [], 0, 0
    for i, (p, t) in lots.items():
        if simples.get(i, 0): continue
        for q in poses[i]:
            x = p * q[3]; P.append((np.c_[q[4] * x[:, 0] - q[5] * x[:, 1], q[5] * x[:, 0] + q[4] * x[:, 1], x[:, 2]] + q[:3]).astype("f4"))
            T.append(t + n); n += len(p); k += len(t); debut.append(k); qui.append(i)
    decor = rt.EmbreeScene(); TriangleMesh(decor, np.concatenate(P), np.concatenate(T).astype("i4")); debut = np.array(debut); trouves = set()
    bas, haut = (np.array([b[c] for b in boites.values()], "f4").reshape(-1, 3) for c in (0, 1)); rangs = np.array(list(boites))
    for o in oeils[::3]:
        tour, loin = rng.uniform(0, 2 * np.pi, 6000), np.exp(rng.uniform(np.log(2), np.log(900), 6000)); d = np.c_[np.cos(tour) * loin, np.sin(tour) * loin, np.full(6000, -o[2])]
        mesure = np.linalg.norm(d, axis=1); d = (d / mesure[:, None]).astype("f4"); ici = np.broadcast_to(o, d.shape).astype("f4").copy()
        r = decor.run(ici, d, output=1); eau = (r["primID"] < 0) | (r["tfar"] > mesure - .05)
        d, ici = d[eau], ici[eau] + d[eau] * mesure[eau, None]; ici[:, 2] = .01
        if not len(d): continue
        pente = np.c_[rng.normal(size=(len(d), 2)) * .1, np.ones(len(d))]; pente /= np.linalg.norm(pente, axis=1, keepdims=True)       # les vagues
        d = (d - 2 * (d * pente).sum(1, keepdims=True) * pente).astype("f4"); d[:, 2] = np.abs(d[:, 2])
        r = decor.run(ici.astype("f4"), d, output=1); touche = r["primID"] >= 0
        trouves.update(qui[g] for g in np.unique(np.searchsorted(debut, r["primID"][touche], "right") - 1))
        with np.errstate(divide="ignore", invalid="ignore"):
            a, b = (bas[None] - ici[:, None]) / d[:, None], (haut[None] - ici[:, None]) / d[:, None]
            entre, sort = np.minimum(a, b).max(2), np.maximum(a, b).min(2)
        trouves.update(rangs[((entre <= sort) & (sort > 0)).any(0)].tolist())
    for f in familles:
        if trouves & set(f["lots"]): trouves |= set(f["lots"])
    return trouves


def etendre(points, triangles, vus, souple):
    """Les voisins de ce qui est vu aussi : un triangle plus fin qu'un rayon ne laisse pas de trou. Une feuille reste entière."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    _, q = np.unique(np.round(points * 2e4).astype("i8"), axis=0, return_inverse=True); t = q.reshape(-1)[triangles]; n = t.max() + 1
    touche = np.zeros(n, bool); touche[t[vus]] = True; garde = touche[t].sum(1) >= 2
    c = connected_components(coo_matrix((np.ones(2 * len(t)), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), (n, n)), False)[1][t[:, 0]]
    petit = np.bincount(c) <= np.where(souple, GRAND, 24); entier = np.bincount(c, vus) > 0
    return garde | (petit & entier)[c] | vus
