"""Où la main se pose sur chaque objet. Cherche les prises et les garde dans prises.json. python3 prises.py [nom …]"""
import json, sys
from pathlib import Path
import numpy as np
import objets as O
from formes import rot, unite
from mains import *

ICI = Path(__file__).parent; F, N, GENRE = forme(); P = Prise(F, GENRE)
FERME = [62, 0, 72, 42, 62, 0, 72, 42, 60, 0, 70, 40, 56, 0, 66, 38, -5, 48, 18, 16, 34]


def base(doigts, dos):
    """Colonnes : images de x (auriculaire), y (dos), z (poignet) de la main dans l'objet."""
    z = -unite(doigts); y = unite(np.asarray(dos, float)-z*(np.asarray(dos, float)@z)); return np.stack([np.cross(y, z), y, z], 1)


def miroir(R, t): M = np.diag([-1., 1, 1]); return M@R@M, np.array([-t[0], t[1], t[2]])


def lampe():
    # La main gauche, cherchée comme une droite dans la lampe retournée en miroir.
    R = rot([1, 0, 0], -O.POIGNEE_A); sd = union(ovale(O.POIGNEE_C, R, 13.6, 17., 52), cylindre((0, 0, 8), (0, 0, 1), 48.5, 40), boite_sd((0, 57, 80), (13, 4, 34)), boite_sd((0, O.SOL+2, 30), (30, 3, 80)))
    B = base([-.42, .10, -1], [1, 0, -.35]); t = O.POIGNEE_C+np.array([0, 2., 0])-B@np.array([0, -30, -72])
    return P.ajuster(sd, B, t, FERME, {k: 1. for k in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14)}, paume=1.2, bouge=(14, 14, 14), tourne=.5)


def manivelle():
    # Repère : milieu de la poignée de la manivelle, axe x. La main vient de la droite, la poignée en biais dans la paume : le pouce et l'index restent vus de l'œil.
    sd = union(cylindre((0, 0, 0), (1, 0, 0), 12., 26.5, 5), boite_sd((-31, 0, 0), (3, 90, 9)), cylindre((-45, -58, 0), (1, 0, 0), 30, 14))
    B = base([-.64, .05, -.77], [.18, .96, -.12]); t = np.array([9., 0, 0])-B@np.array([0, -27, -76])
    return P.ajuster(sd, B, t, FERME, {4: .6, 5: .6, 6: 1, 7: 1, 8: 1, 9: 1, 10: 1, 11: 1, 14: 1.2, 13: .5}, paume=.6, bouge=(16, 14, 14), tourne=.5)


def fusible():
    sd = union(cylindre((0, 0, 0), (0, 1, 0), 14.2, 37, 2), boite_sd((0, 43, 0), (6, 7, 1.3)), boite_sd((0, -43, 0), (6, 7, 1.3)))
    B = base([-.75, .15, -.64], [.64, .1, -.75]); t = np.array([0., -14, 0])+B[:, 1]*6-B@np.array([-24, -46, -112])      # pincé au tiers du bas, le reste dépasse
    d = [80, 0, 88, 50, 76, 0, 84, 46, 50, 0, 36, 18, 46, 0, 32, 16, -20, 26, 22, 8, 10]
    return P.ajuster(sd, B, t, d, {8: 1.2, 11: 1.4, 14: 1.6}, bouge=(30, 30, 30), tourne=.6, garde=.02)


def cle():
    # L'anneau pincé entre l'index, dessus, et le pouce, dessous ; toute la tige dépasse, tendue devant.
    cote = lambda s: union(boite_sd((0, 9, s*8), (16, 15, 10.8), 1.5), cylindre((0, -45, 0), (0, 1, 0), 4, 38)); sd = cote(1)
    B = base([.05, -1, -.12], [.15, -.1, -1]); d = [70, -4, 80, 44, 64, -2, 76, 42, 52, 0, 66, 38, 34, 2, 44, 26, -14, 36, 24, 10, 20]
    t = np.array([0., 17, 0])-B@np.array([-26, -34, -112])
    return P.ajuster(sd, B, t, d, {11: 1.4, 14: 1.6}, bouge=(30, 30, 30), tourne=.5, cibles=((14, np.array([0, 15., 3]), .8), (11, np.array([0, 15., -3]), .8)), pouce_sd=cote(-1))


def combine():
    sd = union(capsule((0, -60, -11), (0, 0, -19), 12.5), capsule((0, 0, -19), (0, 60, -11), 12.5), cylindre((0, 84, 2), (0, -.16, 1), 30, 13), cylindre((0, -84, 2), (0, .16, 1), 30, 13))
    B = base([-1, .16, .25], [0, .12, -1]); t = np.array([0., 2, -19])-B@np.array([0, -28, -76])
    d = [52, 0, 60, 34, 50, 0, 60, 34, 48, 0, 58, 33, 42, 0, 54, 30, -12, 40, 16, 8, 20]
    return P.ajuster(sd, B, t, d, {1: 1, 2: 1, 4: 1, 5: 1, 7: 1, 8: 1, 10: 1, 11: 1, 14: 1.2}, paume=1, bouge=(14, 14, 14), tourne=.5)


def feuille():
    # Bas du bord droit : pouce devant, quatre doigts derrière, presque tendus.
    rb = rot([1, 0, 0], -8.34); cote = lambda s: union(boite_sd((0, 0, s*8.2), (74, 35, 10), .5), boite_sd(np.array([0, -35, 0])+rb@np.array([0, -35, s*8.2]), (74, 35, 10), .5, rb)); sd = cote(1)      # les doigts restent derrière, le pouce devant
    B = base([-.80, .60, -.10], [.16, .06, -1]); d = [14, -4, 16, 9, 10, -2, 15, 8, 8, 0, 14, 8, 6, 4, 13, 7, -20, 26, 24, 6, 10]
    t = np.array([50., -66, -8])-B@np.array([-14, -16, -140])
    return P.ajuster(sd, B, t, d, {5: .8, 8: 1, 11: 1.2, 14: 1.6}, bouge=(30, 30, 20), tourne=.6, cibles=((14, np.array([57., -52, 9]), 2.5),), pouce_sd=cote(-1))


def remontoir():
    # Les ailes entre le pouce et l'index plié, tige droit devant.
    sd = union(boite_sd((0, 1.5, 0), (21, 8.5, 2.2), 2), cylindre((0, 0, -20), (0, 0, 1), 5.4, 25))
    B = base([-.28, -.12, -1], [.85, .55, -.1]); d = [80, 0, 86, 46, 74, 0, 84, 46, 56, 0, 70, 40, 46, 0, 58, 32, -14, 38, 20, 14, 24]
    t = np.array([0., 0, 0])-B@np.array([-26, -34, -104])
    return P.ajuster(sd, B, t, d, {8: .6, 11: 1.4, 14: 1.6}, bouge=(30, 30, 30), tourne=.6, cibles=((14, np.array([-5., -8, 0]), .5), (11, np.array([5., 9, 0]), .5)))


def poignee():
    # Une béquille de porte, horizontale, vers la gauche. La main vient de la droite, la béquille en biais dans la paume, l'index allongé dessus.
    sd = capsule((-60, 0, 0), (60, 0, 0), 9.5); B = base([-.6, -.15, -.8], [.05, 1, -.2]); t = -B@np.array([6, -36, -72])
    d = [56, 0, 66, 38, 54, 0, 64, 37, 40, 0, 50, 30, 10, 0, 14, 8, -30, 42, 14, 12, 24]
    return P.ajuster(sd, B, t, d, {1: 1, 2: 1, 4: 1, 5: 1, 7: 1, 8: 1, 11: .25, 14: .8}, paume=.4, bouge=(16, 16, 16), tourne=.5, garde=.03)


if __name__ == "__main__":
    f = ICI/"prises.json"; r = json.loads(f.read_text()) if f.exists() else {}
    for n in sys.argv[1:] or ("lampe", "manivelle", "fusible", "cle", "combine", "feuille", "remontoir", "poignee"):
        print(n, flush=True); R, t, a = globals()[n](); r[n] = dict(R=np.round(R, 5).tolist(), t=np.round(t, 3).tolist(), doigts=np.round(a, 2).tolist()); f.write_text(json.dumps(r, indent=1))
