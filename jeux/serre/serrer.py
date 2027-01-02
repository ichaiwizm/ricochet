#!/usr/bin/env python3
"""Alléger une maquette pour le réseau.

    python3 serrer.py <maquette> <sortie>

Les places sont arrondies à 1/4096 m, celles des plantes à 1/1024 m, soit un écart d’un demi-millimètre au plus.
Tout le reste est gardé à l'octet près. Il faut NumPy. Le module lzma vient avec Python.
"""
import lzma, struct, sys, zlib
from concurrent.futures import ProcessPoolExecutor
import numpy as np

NOMS = "sommets indices poses blocs traits obstacles lampes gouttes sol dessus matieres ombre vapeurs objets aretes relief".split()
SOUPLES = ("plantes/",)
SOMMETS, INDICES, MORCEAU = 262144, 1500000, 6 << 20


def plages(d):
    return {n: struct.unpack_from("<QII", d, 128 + 16 * i) for i, n in enumerate(NOMS)}


def arrondir(d):
    """Arrondir les places dans la maquette dépliée. Un même point garde la même place dans tous ses triangles."""
    p, grille = plages(d), lambda x, g: (np.round(x.astype("f8") * g) / g).astype("<f4") + np.float32(0)
    ou, n, _ = p["sommets"]
    v = d[ou:ou + n * 24].view("<u4").reshape(n, 6)
    finesse = np.full(n, 4096.)
    o, k, pas = p["objets"]
    for f in d[o:o + k * pas].reshape(k, pas):
        cle, (premier, combien) = f[:80].tobytes().split(b"\0")[0].decode(), f[160:168].view("<u4").tolist()
        if cle.startswith(SOUPLES): finesse[premier:premier + combien] = 1024
    v[:, :3] = grille(v[:, :3].copy().view("<f4"), finesse[:, None]).view("<u4")
    ou, n, _ = p["traits"]
    t = d[ou:ou + n * 32].view("<u4").reshape(n, 8)
    c = [0, 1, 2, 4, 5, 6]
    t[:, c] = grille(t[:, c].copy().view("<f4"), 4096.).view("<u4")


signe = lambda x, bits: (x << 1) ^ (x >> (bits - 1))
colonnes = lambda x, pas: x.view("u1").reshape(-1, pas).T.tobytes()
ecarts = lambda x: np.diff(x, axis=0, prepend=x[:1] * 0)


def ranger(x, genre, large):
    if genre == 0: return x.tobytes()
    if genre == 1:
        x = x.reshape(-1, 24)
        places = np.round(x[:, :12].copy().view("<f4").astype("f8") * 4096).astype("<i4")
        normale = x[:, 12:16].copy().view("<u4")[:, 0]
        assert not (normale >> 30).any()
        parts = np.stack([(normale >> 10 * k) & 1023 for k in range(3)], 1).astype("<i2")
        parts = np.where(parts > 511, parts - 1024, parts).astype("<i2")
        p, q = signe(ecarts(places), 32), signe(ecarts(parts), 16)
        return colonnes(p.copy(), 12) + colonnes(q.copy(), 6) + ecarts(x[:, 16:]).T.tobytes()
    if genre == 2: return colonnes(signe(ecarts(x.copy().view("<i4")), 32), 4)
    if genre == 3: return ecarts(x.reshape(-1, large)).T.tobytes()
    c = x.copy().view("<i2").reshape(-1, large)
    return colonnes(signe(ecarts(c), 16).copy(), 2)


def bloc(a):
    x, genre, large = a
    r = ranger(x, genre, large)
    filtre = {"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "lc": 3, "lp": 0, "pb": 0, "dict_size": 1 << 25}
    z = lzma.compress(r, lzma.FORMAT_RAW, filters=[filtre])
    return struct.pack("<5I", genre, large, len(z), len(r), len(x)), z


def decouper(d):
    p, ici = plages(d), 0
    def tel_quel(fin):
        nonlocal ici
        while ici < fin:
            n = min(MORCEAU, fin - ici)
            yield d[ici:ici + n].copy(), 0, 0
            ici += n
    for nom, (ou, n, pas) in p.items():
        genre, large, par = {"sommets": (1, 24, SOMMETS), "indices": (2, 4, INDICES), "traits": (3, 32, n), "dessus": (3, 4, n),
                             "ombre": (4, int(n ** .5), n), "relief": (4, int(n ** .5), n)}.get(nom, (0, 0, 0))
        if not genre or not n: continue
        yield from tel_quel(ou)
        if genre == 4: par = max(1, (MORCEAU // 2) // large) * large  # des bandes de lignes entières
        for k in range(0, n, par):
            m = min(par, n - k)
            yield d[ici:ici + m * pas].copy(), genre, large
            ici += m * pas
    yield from tel_quel(len(d))


if __name__ == "__main__":
    lot = open(sys.argv[1], "rb").read()
    d = np.frombuffer(bytearray(zlib.decompress(lot[16:]) if lot[:7] == b"JPZLIB1" else lot), "u1")  # l'atelier garde ses maquettes pliées
    assert d[:7].tobytes() == b"JPVILLE"
    arrondir(d)
    with ProcessPoolExecutor(4) as equipe: lots = list(equipe.map(bloc, decouper(d)))
    sortie = b"JPSER01\0" + struct.pack("<QI", len(d), len(lots)) + b"".join(t for t, _ in lots) + b"".join(z for _, z in lots)
    open(sys.argv[2], "wb").write(sortie)
    print(f"{len(d) / 1e6:.0f} Mo dépliés, {len(sortie) / 1e6:.1f} Mo serrés, {len(lots)} blocs")
