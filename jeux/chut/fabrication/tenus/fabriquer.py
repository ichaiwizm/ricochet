"""python3 fabriquer.py : écrit tenus.bin là où dit ou.sh, tenus.json ici, et les objets sans main (.npz, .obj) dans sorties/objets/. prises.py d'abord si une prise change."""
import hashlib, json, os, struct, subprocess, sys
from pathlib import Path
import numpy as np
import objets as O, mains as Ma, poses as Po
from formes import *

ICI = Path(__file__).parent; SORTIE = Path(subprocess.run(["bash", "-c", '. "$0"/ou.sh; echo "$TENUS"', str(ICI)], capture_output=True, text=True, check=True).stdout.strip()); TMP = ICI/"sorties"; OBJETS = TMP/"objets"; OBJETS.mkdir(parents=True, exist_ok=True)
NOMS = ("chair ongle drap doublure chemise tole bakelite nickel reflecteur verre ampoule porcelaine laiton fer fil papier cordon").split()


def creux(p, n, t, portee):
    e, s = TMP/f"creux-{os.getpid()}.in", TMP/f"creux-{os.getpid()}.out"
    with open(e, "wb") as f: f.write(struct.pack("ii", len(p), len(t))); [f.write(x.tobytes()) for x in (p.astype("f4"), n.astype("f4"), t.astype("u4"), np.float32(portee))]
    subprocess.run([TMP/"bin/creux", e, s], check=True); r = np.fromfile(s, "f4"); e.unlink(); s.unlink(); return r


def normale10(n): q = np.round(np.clip(n, -1, 1)*511).astype(int)&1023; return (q[:, 0]|q[:, 1]<<10|q[:, 2]<<20).astype("u4")


def fil_de(e):
    """Sur les objets, le fil tourne autour de l'axe. Sur la peau et le tissu il court en long, dans l'axe du doigt ou du bras."""
    n = e["n"]; long = e["mat"] <= CHEMISE
    if long.all():
        a = e["axe"]-n*(e["axe"]*n).sum(1, keepdims=True); l = np.linalg.norm(a, axis=1); t = e["t"]; I, J = np.r_[t[:, 0], t[:, 1], t[:, 2]], np.r_[t[:, 1], t[:, 2], t[:, 0]]; mou = l < .35
        for _ in range(40):                              # au bout d'un doigt l'axe sort de la peau : le fil y prolonge celui d'à côté
            s = np.zeros_like(a); np.add.at(s, I, a[J]); np.add.at(s, J, a[I]); s -= n*(s*n).sum(1, keepdims=True); a[mou] = unite(s[mou])*.35
        return unite(a)
    f = np.cross(e["axe"], e["n"]); l = np.linalg.norm(f, axis=1, keepdims=True); a = e["axe"]-e["n"]*(e["axe"]*e["n"]).sum(1, keepdims=True); u = np.where(np.abs(e["n"][:, :1]) < .8, [[1., 0, 0]], [[0, 1., 0]]); return unite(np.where(l > .12, f, u-e["n"]*(u*e["n"]).sum(1, keepdims=True)))


def main():
    os, som, idx, pieces = [], [], [], []; ns = ni = 0
    def bones(noms, parents=None, pivots=None):
        b = len(os)
        for i, n in enumerate(noms): os.append((n, -1 if parents is None or parents[i] < 0 else b+parents[i], (0, 0, 0) if pivots is None else pivots[i])); assert len(n) < 24
        return b
    bouts = {}
    def piece(nom, f, base, quand, portee, verre=0, N=None, garde=None, gain=1.15):
        """`base` : premier os, ou la liste des os des colonnes de poids."""
        nonlocal ns, ni
        e = ecrire(f, N); p = e["p"]/1000; w = e["w"]
        if np.ndim(w) == 1: o = np.zeros((len(p), 4), int); o[:, 0] = w; v = np.zeros((len(p), 4)); v[:, 0] = 1
        else: o = np.argsort(-w, 1)[:, :4]; v = np.take_along_axis(w, o, 1); o = np.pad(o, ((0, 0), (0, 4-o.shape[1]))); v = np.pad(v, ((0, 0), (0, 4-v.shape[1])))
        o = np.asarray(base)[o] if np.ndim(base) else o+base
        v = v/v.sum(1, keepdims=True); q = np.round(v*255).astype(int); q[:, 0] += 255-q.sum(1)
        cr = creux(p, e["n"], e["t"], portee); fi = np.round(fil_de(e)*127).astype(int)&255
        a = np.zeros(len(p), dtype=[("p", "f4", 3), ("n", "u4"), ("c", "u1", 4), ("e", "u1", 4), ("f", "u4"), ("o", "u1", 4), ("w", "u1", 4)]); a["p"], a["n"] = p, normale10(e["n"]); a["c"][:, :3] = e["ton"]; a["e"] = np.column_stack([e["mat"], 0*e["mat"], 0*e["mat"]+128, e["partie"]])
        a["f"] = (fi[:, 0]|fi[:, 1]<<8|fi[:, 2]<<16|(np.round(np.clip(cr*gain, 0, 1)*255).astype(int)<<24)).astype("u4"); a["o"], a["w"] = o, q
        c = (p.min(0)+p.max(0))/2; pieces.append((nom, ni, e["t"].size, ns, len(p), quand, verre, *c, np.linalg.norm(p-c, axis=1).max()))
        som.append(a); idx.append((e["t"]+ns).astype("u4").ravel()); ns += len(p); ni += e["t"].size
        if garde: bouts.setdefault(garde, []).append(dict(e, p=p, creux=cr))
    # Les bras
    F, N, _ = Ma.forme(); noms = [f"{d}{j}" for d in ("auriculaire", "annulaire", "majeur", "index", "pouce") for j in "123"]; debut = []
    for cote, s in enumerate((-1., 1.)):
        c = "gd"[cote]; piv = np.vstack([np.zeros((3, 3)), Ma.PIVOTS, Ma.PIVOTS])*[s, 1, 1]/1000
        b = bones([f"manche-{c}", f"poignet-{c}", f"main-{c}"]+[f"{n}-{c}" for n in noms]+[f"demi-{n}-{c}" for n in noms], [-1, 0, 0]+[p+3 if p >= 0 else 2 for p in Ma.PARENT]*2, piv); debut.append(b); D = np.diag([s, 1, 1.])
        f = reunir(F); f.p = f.p.copy(); f.bouger(D)
        z = f.p[:, 2]; m, a = lisse(z, -8, 14), lisse(z, 14, 36); f.w = np.column_stack([f.w*(1-m)[:, None], m*(1-a), m*a])      # sous le poignet de chemise, la peau suit l'avant-bras
        piece(f"main-{c}", f, [b+2+k for k in range(31)]+[b+1, b], 1+cote, .030, N=N@D, gain=1.3)
        m = Ma.manche(s < 0); m.bouger(D); piece(f"manche-{c}", m, [b, b+1], 1+cote, .070, gain=2.2)
    # Les objets, chacun à partir de son premier os
    L = O.lampe(); bl = bones(["lampe", "manivelle", "poignee-manivelle"], [-1, 0, 1], [(0, 0, 0), O.AXE/1000, O.ARTICULATION/1000]); q = 16+Po.LAMPE
    corps = reunir(L[0].os(0), L[1].os(1), L[2].os(2)); piece("lampe", corps, bl, q, .03); piece("ampoule", L[3], bl, q, .001); piece("verre-lampe", L[4], bl, q, .001, 1)
    bo = [0, bl]
    b = bones(["fusible"]); bo.append(b); piece("fusible", O.fusible(), b, 16+Po.FUSIBLE, .015)
    b = bones(["cle", "laine"], [-1, 0], [(0, 0, 0), O.LAINE_P/1000]); bo.append(b); piece("cle", O.cle(), b, 16+Po.CLE, .010)
    b = bones(["combine"]+[f"cordon-{i}" for i in range(O.CORDONS)], [-1]+[0]*O.CORDONS); bo.append(b); cb, cd = O.combine(); piece("combine", cb, b, 16+Po.COMBINE, .02); piece("cordon", cd, b, 16+Po.COMBINE, .004)
    b = bones(["feuille", "feuille-haut", "feuille-bas"], [-1, 0, 0], [(0, 0, 0), (0, O.PLIS[0]/1000, 0), (0, O.PLIS[1]/1000, 0)]); bo.append(b); piece("feuille", O.feuille(), b, 16+Po.FEUILLE, .002)
    b = bones(["remontoir"]); bo.append(b); piece("remontoir", O.remontoir(), b, 16+Po.REMONTOIR, .010)
    assert len(os) <= 128, len(os)
    clips = Po.tous(); k = 0; tc = b""
    for c in clips: tc += struct.pack("<24s6I3f3f", c.nom.encode(), c.cote, c.mode, len(c.cles), k, c.objet, c.repere, c.duree, c.fondu, c.instant, *c.reprise, 0); k += len(c.cles)
    tables = [np.concatenate(som).tobytes(), np.concatenate(idx).tobytes(), b"".join(struct.pack("<24si3f", n.encode(), p, *v) for n, p, v in os), b"".join(struct.pack("<24s6I4f", p[0].encode(), *map(int, p[1:7]), *p[7:]) for p in pieces), tc, np.concatenate([c.cles for c in clips]).tobytes()]
    pas = [36, 4, 40, 64, 72, 320]; o = 512; pl = b""; corps_b = b""
    for t, s in zip(tables, pas): assert len(t) % s == 0; pl += struct.pack("<QII", o, len(t)//s, s); t += b"\0"*(-len(t) % 256); corps_b += t; o += len(t)
    A = Po.PRISES["fusible"]; prise = [-.022, -.034, -.112]
    e = struct.pack("<8sIIQ", b"TENUS", 1, 512, o)+pl+struct.pack("<11I", *debut, bl, *bo, O.CORDONS)
    demi = 27.; e += struct.pack("<28f", *(O.AMPOULE_P/1000), np.deg2rad(demi), *(O.AXE/1000), O.BRAS/1000, *(O.ARTICULATION/1000), 0, *(np.array(O.FEUILLE)/1000), *(np.array(O.PLIS)/1000), *(O.COMBINE_FIL/1000), O.CORDON_L/1000, *(O.LAINE_P/1000), 0, *prise, 0)
    e += b"\0"*(512-len(e)); assert len(e) == 512; SORTIE.mkdir(parents=True, exist_ok=True); (SORTIE/"tenus.bin").write_bytes(e+corps_b)
    # Les mêmes objets, sans main, pour le lieu : x devant, y à gauche, z en haut, mètres
    def lieu(nom, morceaux, A, d, cotes):
        """A : du repère de l'objet au lieu. Un fichier .npz (format des lots Encre, plus `partie_mobile`) et un .obj."""
        P, NN, C, E, T, W, K = [], [], [], [], [], [], []; n = 0
        enc = {TOLE: 6, BAKELITE: 6, NICKEL: 6, REFLECTEUR: 6, VERRE: 13, AMPOULE: 10, PORCELAINE: 3, LAITON: 6, FER: 6, FIL: 4, PAPIER: 4, CORDON: 4, DOUBLURE: 4}
        for f in morceaux:
            z = ecrire(f); P.append(z["p"]/1000@A.T+d); NN.append(z["n"]@A.T); C.append(np.column_stack([z["ton"], 0*z["mat"]])); E.append(np.column_stack([[enc[int(m)] for m in z["mat"]], 0*z["mat"], 0*z["mat"]+128, z["partie"]])); T.append(z["t"]+n); K.append(z["mat"]); W.append(z["w"] if np.ndim(z["w"]) == 1 else z["w"].argmax(1)); n += len(z["p"])
        P, NN, T = np.vstack(P), np.vstack(NN), np.vstack(T); W = np.concatenate(W)
        np.savez_compressed(OBJETS/f"{nom}.npz", position=P.astype("f4"), normale=NN.astype("f4"), couleur=np.vstack(C).astype("u1"), encre=np.vstack(E).astype("u1"), indices=T.astype("u4"), traits=np.zeros((0, 8), "f4"), matiere=np.concatenate(K).astype("u1"), partie_mobile=W.astype("u1"))
        with open(OBJETS/f"{nom}.obj", "w") as g:
            g.write(f"# {nom}, metres, z en haut\n"+"".join(f"v {a:.5f} {b:.5f} {c:.5f}\n" for a, b, c in P)+"".join(f"vn {a:.4f} {b:.4f} {c:.4f}\n" for a, b, c in NN))
            for m in range(W.max()+1): t = T[W[T[:, 0]] == m]+1; g.write(f"g {cotes['parties'][m] if m < len(cotes['parties']) else m}\n"+"".join(f"f {a}//{a} {b}//{b} {c}//{c}\n" for a, b, c in t))
        return dict(cotes, npz=f"sorties/objets/{nom}.npz", obj=f"sorties/objets/{nom}.obj", boite=[P.min(0).round(4).tolist(), P.max(0).round(4).tolist()], sommets=len(P), triangles=len(T))
    Y = np.array([[0, 0, -1.], [-1, 0, 0], [0, 1, 0]]); bas = -L[0].p[:, 1].min()/1000; d = np.array([0, 0, bas]); sur = lambda v: (Y@(np.asarray(v, float)/1000)+d).round(5).tolist()
    L2 = [reunir(L[0].os(0), L[1].os(1), L[2].os(2)), L[3].os(0), L[4].os(0)]
    mobiles = {"lampe-dynamo": lieu("lampe-dynamo", L2, Y, d, dict(parties=["corps", "manivelle", "poignee-manivelle"], origine="posée, sous l'axe du corps ; le faisceau part vers +x", ampoule=sur(O.AMPOULE_P), faisceau=[1, 0, 0], demi_angle=demi,
        manivelle=dict(point=sur(O.AXE), axe=[0, 1, 0], sens="+y : le haut part vers l'avant", bras=O.BRAS/1000), poignee=dict(point=sur(O.ARTICULATION), axe=[1, 0, 0], replier=-90)))}
    couche = np.array([[1., 0, 0], [0, 0, -1], [0, 1, 0]])
    f = O.fusible(); mobiles["fusible"] = lieu("fusible", [f], np.array([[0, 1., 0], [-1, 0, 0], [0, 0, 1]]), np.array([0, 0, .0146]), dict(parties=["fusible"], origine="couché, au milieu, posé ; long sur x"))
    f = O.cle(); f.w = np.zeros(len(f.p), int); mobiles["cle"] = lieu("cle", [f], np.array([[0, -1., 0], [1, 0, 0], [0, 0, 1]]), np.array([0, 0, .0045]), dict(parties=["cle"], origine="à plat ; panneton vers +x. La laine garde sa pose tenue"))
    f, _ = O.combine(); A = np.array([[0, 1., 0], [1, 0, 0], [0, 0, -1]]); z = (f.p/1000@A.T)[:, 2].min(); mobiles["telephone-combine"] = lieu("telephone-combine", [f], A, np.array([0, 0, -z]), dict(parties=["combine"], origine="couché, pavillons vers le bas, écouteur vers +x ; sans cordon", cordon=(A@(O.COMBINE_FIL/1000)+[0, 0, -z]).round(4).tolist()))
    fiche = dict(format=1, fichier="tenus.bin", empreinte=hashlib.sha256(e+corps_b).hexdigest(), octets=len(e+corps_b), entete="moteur-web/outils/tenus/Tenus.h", repere="œil : x droite, y haut, -z devant, mètres", champ_vertical=65, plus_pres=.12,
        sommets=ns, triangles=ni//3, os=[n for n, _, _ in os], pieces={p[0]: dict(triangles=p[2]//3, quand=p[5], verre=bool(p[6])) for p in pieces},
        matieres={n: dict(numero=32+i, couleur=list(TON[32+i])) for i, n in enumerate(NOMS)},
        poses={c.nom: dict(main="gauche droite".split()[c.cote], avance=["temps, en boucle", "temps, une fois", "angle de la manivelle", "phase du pas"][c.mode], duree=c.duree, fondu=c.fondu, objet=["", "lampe", "fusible", "cle", "combine", "feuille", "remontoir"][c.objet], repere=["oeil", "lampe"][c.repere], **({"instant": c.instant} if c.instant >= 0 else {}), **({"reprise": c.reprise} if c.reprise[1] else {})) for c in clips},
        lampe=dict(ampoule=(O.AMPOULE_P/1000).tolist(), faisceau=[0, 0, -1], demi_angle=demi, manivelle=dict(point=[0, 0, 0], axe=[-1, 0, 0], bras=O.BRAS/1000)), feuille=dict(taille=[x/1000 for x in O.FEUILLE], plis=[x/1000 for x in O.PLIS]), mobiles=mobiles)
    (ICI/"tenus.json").write_text(json.dumps(fiche, ensure_ascii=False, indent=1)); print(f"{ns} sommets, {ni//3} triangles, {len(os)} os, {k} poses, {len(e+corps_b)/1e6:.1f} Mo")


main()
