"""Poses et petits mouvements. Tout est donné ici en données : lieux en mètres dans le repère de l'œil, angles en degrés.
Pour la gauche on place la lampe et la main suit ; pour la droite on place la main ou l'objet."""
import json
from pathlib import Path
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.spatial.transform import Rotation as Ro, Slerp
import objets as O
from formes import rot, unite, lisse
from mains import locales

PRISES = {k: (np.array(v["R"]), np.array(v["t"])/1000, np.array(v["doigts"])) for k, v in json.loads((Path(__file__).parent/"prises.json").read_text()).items()}
RIEN, LAMPE, FUSIBLE, CLE, COMBINE, FEUILLE, REMONTOIR = range(7)
BOUCLE, UNEFOIS, ANGLE, PAS = range(4)
M = np.diag([-1., 1, 1]); FPS = 30


def R(lacet=0, site=0, roulis=0):
    """lacet : vers la gauche ; site : vers le haut ; roulis : penche à gauche."""
    return rot([0, 1, 0], lacet)@rot([1, 0, 0], site)@rot([0, 0, 1], roulis)


# Mains libres
MOLLE = [34, -2, 42, 24, 30, -1, 40, 22, 26, 0, 36, 20, 20, 3, 30, 17, -10, 22, 6, 6, 14]
COURSE = [62, -2, 76, 44, 58, 0, 74, 42, 54, 0, 70, 40, 46, 2, 62, 34, -8, 42, 14, 12, 24]
BOUCHE = [16, -3, 20, 11, 15, -2, 20, 11, 14, 0, 20, 11, 14, 3, 19, 10, -26, 12, 4, 4, 12]
OUVERTE = [20, -7, 30, 16, 16, -3, 28, 14, 13, 1, 26, 13, 12, 6, 24, 12, -22, 26, 18, 2, 10]
SOL = [8, -8, 14, 8, 6, -3, 13, 7, 5, 1, 12, 7, 5, 7, 12, 7, -10, 2, 4, 4, 10]
POUSSE = [2, -10, 10, 5, 0, -4, 9, 5, 0, 1, 8, 5, 2, 8, 9, 5, -8, -4, 0, 0, 4]
REPOS_G = MOLLE
TENDUE = [22, -9, 26, 14, 15, -4, 22, 12, 9, 2, 19, 10, 4, 9, 16, 9, -26, 30, 12, 0, 6]
PINCE = np.array([-.022, -.034, -.112])                  # le point de la main qui va sur la chose (`prise` de l'en-tête)


def tenue(prise, Rob, pob):
    """La main qui tient l'objet placé là. Prise : main vers objet."""
    A, t, _ = PRISES[prise]; return Rob@A, Rob@t+pob


def dans(prise):
    A, t, _ = PRISES[prise]; return A.T, -A.T@t


def main_g(Rl, pl):
    """La gauche tient la lampe : la prise a été cherchée en miroir."""
    A, t, _ = PRISES["lampe"]; A, t = M@A@M, M@t; return Rl@A, Rl@t+pl


LAMPE_DANS_G = (lambda A, t: (A.T, -A.T@t))(M@PRISES["lampe"][0]@M, M@PRISES["lampe"][1])


class Clip:
    def __init__(self, nom, cote, mode, duree, cles, objet=RIEN, repere=0, fondu=.35, instant=-1., images=None, reprise=(0, 0)):
        """`cles` : (temps 0 à 1, dict R, p, coude, doigts, contact, pli, objet=(R, p)). Entre deux clés, une courbe sans rebond."""
        self.__dict__.update(nom=nom, cote=cote, mode=mode, duree=duree, objet=objet, repere=repere, fondu=fondu, instant=instant, reprise=reprise)
        n = images or max(2, int(round(duree*FPS))+(mode == UNEFOIS)); f = np.arange(n)/(n-1 if mode == UNEFOIS else n); f = f if n > 1 else np.zeros(1)
        if mode != UNEFOIS and cles[-1][0] < 1: cles = cles+[(1., cles[0][1])]
        s = np.array([c[0] for c in cles]); d = [c[1] for c in cles]
        def tour3(v):
            v = np.asarray(v, float)
            if len(s) == 1: return np.repeat(v, n, 0)
            if mode != UNEFOIS and len(s) > 3:
                from scipy.interpolate import CubicSpline
                return CubicSpline(s, np.vstack([v[:-1], v[:1]]), bc_type="periodic")(f)
            return PchipInterpolator(s, v)(f)
        def tourne(l):
            if len(s) == 1: return Ro.from_matrix(np.repeat(l, n, 0))
            q = np.array([Ro.from_matrix(x).as_quat() for x in l])
            for i in range(1, len(q)): q[i] *= np.sign(q[i]@q[i-1]) or 1
            q = tour3(q) if mode == UNEFOIS or q[0]@q[-1] > .9 else q; return Ro.from_quat(q)
        z = np.zeros((n, 80)); z[:, :3] = tour3([x["p"] for x in d]); z[:, 3] = tour3([[x.get("contact", 0)] for x in d])[:, 0]
        z[:, 4:8] = tourne([x["R"] for x in d]).as_quat(); z[:, 8:11] = tour3([x["coude"] for x in d]); z[:, 11] = tour3([[x.get("pli", 0)] for x in d])[:, 0]
        ob = [x.get("objet", (np.eye(3), np.zeros(3))) for x in d]; z[:, 12:15] = tour3([o[1] for o in ob]); z[:, 15] = objet != RIEN; z[:, 16:20] = tourne([o[0] for o in ob]).as_quat()
        a = tour3([x["doigts"] for x in d]); z[:, 20:] = np.array([Ro.from_matrix(locales(b)).as_quat().ravel() for b in a])
        if cote == 0: z[:, 20:] = (z[:, 20:].reshape(-1, 4)*[1, -1, -1, 1]).reshape(n, -1)      # la gauche est un miroir
        self.cles = z.astype(np.float32)


CG, CD = np.array([-.27, -.44, .06]), np.array([.32, -.48, .04])         # les coudes


def lampe_cle(p, r, coude=CG, **k):
    r_, p_ = main_g(r, np.array(p, float)); return dict(R=r_, p=p_, coude=np.array(coude, float), doigts=PRISES["lampe"][2], objet=LAMPE_DANS_G, **k)


def main_cle(p, r, doigts, coude=CD, **k): return dict(R=r, p=np.array(p, float), coude=np.array(coude, float), doigts=doigts, **k)


def objet_cle(prise, p, r, coude=CD, **k):
    r_, p_ = tenue(prise, r, np.array(p, float)); return dict(R=r_, p=p_, coude=np.array(coude, float), doigts=PRISES[prise][2], objet=dans(prise), **k)


PRESENTE = R(40, 0, 14)@np.stack([[0, 0, 1.], [0, 1, 0], [-1, 0, 0]], 1)@R(-28, 0, 0); COMBINE_P = np.array([.125, -.075, -.43])      # le combiné debout, de trois quarts, pavillons vers la gauche


def boucle(f, n=8): return [(i/n, f(2*np.pi*i/n)) for i in range(n)]


def tous():
    s, c = np.sin, np.cos; l = []; a = l.append
    # GAUCHE : la lampe
    REPOS = np.array([-.115, -.172, -.46])
    a(Clip("repos-g", 0, BOUCLE, 4.2, boucle(lambda t: lampe_cle(REPOS+[.0015*s(t), .0040*s(t), .001*c(t)], R(-3+.5*s(t), 1+.9*s(t+.6), 2))), LAMPE, fondu=.45))
    a(Clip("manivelle-g", 0, BOUCLE, 2.0, boucle(lambda t: lampe_cle(np.array([-.085, -.180, -.445])+[.0012*s(2*t), .0016*c(2*t), 0], R(-2+.4*s(2*t), 1+.6*c(2*t), 1))), LAMPE, fondu=.30))
    a(Clip("course-g", 0, PAS, .66, boucle(lambda t: lampe_cle(np.array([-.150, -.215, -.43])+[.020*s(t), .020*c(2*t), .018*s(t)], R(5+5*s(t), -4+5*c(2*t+.5), 8+4*s(t)))), LAMPE, fondu=.28))
    a(Clip("accroupi-g", 0, BOUCLE, 4.6, boucle(lambda t: lampe_cle(np.array([-.135, -.165, -.40])+[.001*s(t), .003*s(t), 0], R(-4+.4*s(t), -2+.6*s(t+.6), 6))), LAMPE, fondu=.45))
    a(Clip("souffle-g", 0, BOUCLE, 3.0, boucle(lambda t: lampe_cle(np.array([-.165, -.245, -.40])+[.0005*s(3*t), .0007*c(2*t), 0], R(2, -13+.3*s(2*t), 9))), LAMPE, fondu=.35))
    a(Clip("lire-g", 0, BOUCLE, 4.2, boucle(lambda t: lampe_cle(np.array([-.250, -.170, -.235])+[.0008*s(t), .0020*s(t), 0], R(-46, 5+.5*s(t), 6), coude=(-.40, -.46, .16))), LAMPE, fondu=.50))
    # Réveil : couché sur le côté droit, joue au sol ; la lampe a roulé, la main la retrouve
    lam = (R(24, 3, 58), np.array([-.10, -.108, -.50])); m0 = dict(R=R(14, 2, 4), p=np.array([-.250, -.150, -.27])); prise = main_g(*lam)
    def ob(Rm, pm, L=lam): return Rm.T@L[0], Rm.T@(L[1]-pm)
    pas = [(0, m0["R"], m0["p"], SOL), (.22, R(12, 2, 4), np.array([-.248, -.149, -.273]), MOLLE), (.32, R(6, 6, 0), np.array([-.215, -.130, -.31]), OUVERTE)]
    k = [(t, dict(R=r, p=p, coude=np.array([-.40, -.26, .02]), doigts=d, objet=ob(r, p))) for t, r, p, d in pas]
    k += [(.46, dict(R=prise[0], p=prise[1], coude=np.array([-.36, -.30, .02]), doigts=PRISES["lampe"][2], objet=LAMPE_DANS_G))]
    k += [(.56, dict(R=prise[0], p=prise[1], coude=np.array([-.36, -.30, .02]), doigts=PRISES["lampe"][2], objet=LAMPE_DANS_G))]
    k += [(.80, lampe_cle((-.13, -.20, -.44), R(4, -8, 16))), (1., lampe_cle(REPOS, R(-3, 1, 2)))]
    a(Clip("reveil-g", 0, UNEFOIS, 4.6, k, LAMPE, fondu=.12))
    a(Clip("vide-g", 0, BOUCLE, 4.2, boucle(lambda t: main_cle(np.array([-.23, -.40, -.24])+[0, .003*s(t), 0], M@R(10, -10, -40)@M, MOLLE, coude=CG+[-.05, -.12, .06])), fondu=.45))
    # DROITE
    bas = (.215, -.300, -.29)
    a(Clip("repos-d", 1, BOUCLE, 4.2, boucle(lambda t: main_cle(np.array(bas)+[0, .004*s(t-.3), 0], R(14, 14, -38), np.array(MOLLE)+2*s(t))), fondu=.45))
    a(Clip("ranger", 1, UNEFOIS, .5, [(0, main_cle((.24, -.52, -.20), R(10, -30, -40), COURSE, coude=(.32, -.62, .15))), (1, main_cle((.24, -.52, -.20), R(10, -30, -40), COURSE, coude=(.32, -.62, .15)))], fondu=.24))
    def tourne(t):
        cc = np.array([O.MILIEU_POIGNEE[0], O.BRAS*c(t), -O.BRAS*s(t)])/1000; r = R(0, -4+11*s(t+.5), 3*c(t))
        r_, p_ = tenue("manivelle", r, cc); return dict(R=r_, p=p_, coude=np.array([.40, -.46, -.24])+np.array([.004, .030*c(t), -.030*s(t)]), doigts=np.array(PRISES["manivelle"][2]))
    a(Clip("manivelle-d", 1, ANGLE, 1., boucle(tourne, 24), repere=1, fondu=.26, images=48))
    a(Clip("course-d", 1, PAS, .66, boucle(lambda t: main_cle(np.array([.200, -.205, -.285])+[-.028*s(t), .034*c(2*t)-.026*s(t), .070*s(t)], R(28+8*s(t), 34-12*s(t), -72), np.array(COURSE)+3*c(2*t), coude=(.34, -.43, .05))), fondu=.28))
    a(Clip("accroupi-d", 1, BOUCLE, 4.6, boucle(lambda t: main_cle(np.array([.180, -.205, -.36])+[0, .003*s(t), .001*c(t)], R(24, 16, -22), np.array(OUVERTE)+1.5*s(t), coude=(.33, -.42, .04))), fondu=.45))
    fb = np.stack([np.cross(unite([0, .42, -.9]), [1., 0, 0]), unite([0, .42, -.9]), [1., 0, 0]], 1); fb = R(9, 0, 7)@fb       # doigts vers la gauche, dos de la main dehors
    a(Clip("souffle-d", 1, BOUCLE, 3., boucle(lambda t: main_cle(np.array([.115, -.114, -.174])+[.0004*s(3*t), .0007*c(2*t), .0004*s(2*t)], R(.4*s(2*t), 0, 0)@fb, np.array(BOUCHE)+.8*s(2*t), coude=(.44, -.23, -.02))), fondu=.32))
    porter = lambda n, p, r, o, **q: a(Clip("tenir-"+n, 1, BOUCLE, 4.2, boucle(lambda t: objet_cle(n, np.array(p)+[.001*s(t), .0035*s(t-.3), 0], r@R(.5*s(t), .7*s(t+.4), 0), pli=q.get("pli", 0), coude=q.get("coude", CD))), o, fondu=.40))
    porter("fusible", (.110, -.095, -.43), R(10, 12, -28), FUSIBLE)
    ky = -unite([-.80, .46, -.38]); kz = -np.array([.1, .45, .9]); kz = unite(kz-ky*(kz@ky)); porter("cle", (.075, -.055, -.43), np.stack([np.cross(ky, kz), ky, kz], 1), CLE)      # la tige vers la gauche et le haut
    def pliee(t):                                       # pliée, la feuille est tenue par son paquet : elle descend de 38 mm dans la main
        k = objet_cle("feuille", np.array([.090, -.050, -.42])+[.001*s(t), .0035*s(t-.3), 0], R(-6+.5*s(t), -16, -9), pli=0.); A, q = k["objet"]; k["objet"] = (A, q+A@np.array([0, -.038, -.001])); return k
    a(Clip("tenir-feuille", 1, BOUCLE, 4.2, boucle(pliee), FEUILLE, fondu=.40))
    a(Clip("tenir-combine", 1, BOUCLE, 4.2, boucle(lambda t: objet_cle("combine", COMBINE_P+[.001*s(t), .0035*s(t-.3), 0], PRESENTE, coude=CD)), COMBINE, fondu=.40))
    a(Clip("lire-d", 1, BOUCLE, 4.2, boucle(lambda t: objet_cle("feuille", np.array([.015, -.012, -.350])+[.0008*s(t), .002*s(t), .0008*c(t)], R(0, -8+.5*s(t), -2+.3*s(t+1)), pli=1., coude=(.33, -.40, .02))), FEUILLE, fondu=.50))
    # Gestes
    # Trois silhouettes : « prendre », main ouverte tendue ; « porte », main à plat sur la béquille, bras presque horizontal ; « decrocher », main en pont par-dessus.
    # L'avant-bras traverse l'image depuis la droite au lieu de venir de face : la manche ne passe jamais devant la main.
    ouvre = R(32, 16, -46); vise = np.array([.062, -.108, -.555]); loin = dict(p=vise-ouvre@PINCE, r=ouvre); cote = (.43, -.36, -.16)
    a(Clip("prendre", 1, UNEFOIS, .95, [(0, main_cle((.20, -.27, -.29), R(12, 12, -34), MOLLE)), (.34, main_cle(loin["p"]+np.array([.025, -.012, .045]), R(28, 18, -44), TENDUE, cote, contact=.8)), (.50, main_cle(loin["p"], loin["r"], TENDUE, cote, contact=1)),
        (.62, main_cle(loin["p"], loin["r"], COURSE, cote, contact=1)), (1, main_cle((.155, -.175, -.33), R(14, 12, -30), COURSE))], FUSIBLE, fondu=.18, instant=.55))
    h = np.array([.06, -.150, -.50]); rp = R(0, 0, 0); A = tenue("poignee", rp, h); A2 = tenue("poignee", R(0, 0, 0)@rot([0, 0, 1], -34), h+[-.012, -.030, 0]); A3 = tenue("poignee", R(0, 0, 0)@rot([0, 0, 1], -30), h+[-.03, -.026, -.09]); D = PRISES["poignee"][2]; ce = (.47, -.27, -.24)
    a(Clip("porte", 1, UNEFOIS, 1.25, [(0, main_cle((.20, -.27, -.29), R(12, 12, -34), MOLLE)), (.26, main_cle(A[1]+[.01, .024, .030], A[0], OUVERTE, ce, contact=.9)), (.36, main_cle(A[1], A[0], D, ce, contact=1)), (.44, main_cle(A[1], A[0], D, ce, contact=1)),
        (.58, main_cle(A2[1], A2[0], D, ce, contact=1)), (.80, main_cle(A3[1], A3[0], D, ce, contact=.5)), (1, main_cle((.19, -.26, -.36), R(12, 8, -30), MOLLE))], fondu=.18, instant=.45))
    pc = np.array([.05, -.17, -.46]); hc = lambda q, r, **z: objet_cle("combine", q, r, **z); couche = R(36, -14)@np.array([[0, -1., 0], [0, 0, -1], [1, 0, 0]]); B = hc(pc, couche, coude=(.40, -.30, -.16), contact=1); av = dict(B); av["p"] = B["p"]+[0, .055, .02]; av["doigts"] = OUVERTE
    a(Clip("decrocher", 1, UNEFOIS, 1.7, [(0, main_cle((.20, -.27, -.29), R(12, 12, -34), MOLLE, objet=B["objet"])), (.24, av), (.36, B), (.44, B), (.60, hc((.09, -.08, -.43), Ro.from_quat(Slerp([0, 1], Ro.from_matrix([couche, PRESENTE]))(.45).as_quat()).as_matrix(), coude=(.38, -.38, -.06))),
        (1, hc(COMBINE_P, PRESENTE))], COMBINE, fondu=.18, instant=.62))
    ph = np.array([.030, -.055, -.44]); rm = lambda an, q=ph, **z: objet_cle("remontoir", q, rot([0, 0, 1], an), coude=(.27, -.38, -.02), **z)
    def lache(k): k = dict(k); k["doigts"] = np.array(k["doigts"])+np.array([-8, 0, -10, -5]*4+[0, -10, 6, -4, -6]); return k
    T = 2.6; q = lambda x: round(x*FPS)/round(T*FPS)      # de 0,4 à 1,7 s, un tour de clé complet : il se répète tant que le jeu le demande
    a(Clip("remonter", 1, UNEFOIS, T, [(0, rm(20, ph+[.05, -.05, .09])), (q(.4), rm(38, contact=1)), (q(1.0), rm(-52, contact=1)), (q(1.15), lache(rm(-52, contact=1))), (q(1.55), lache(rm(38, contact=1))), (q(1.7), rm(38, contact=1)), (q(2.3), rm(-52, contact=1)), (1, lache(rm(-52, ph+[.012, -.012, .03], contact=.6)))],
        REMONTOIR, fondu=.35, reprise=(.4, 1.7)))
    a(Clip("reveil-d", 1, UNEFOIS, 4.6, [(0, main_cle((.170, -.150, -.24), R(26, 2, -4), SOL, coude=(.40, -.24, .0))), (.20, main_cle((.170, -.149, -.24), R(26, 2, -4), np.array(SOL)+np.array([6, 0, 8, 4]*4+[0]*5), coude=(.40, -.24, .0))),
        (.34, main_cle((.165, -.152, -.245), R(24, 4, -2), POUSSE, coude=(.38, -.20, .02))), (.62, main_cle((.175, -.215, -.25), R(20, 8, -4), POUSSE, coude=(.34, -.34, .04))), (1, main_cle(bas, R(14, 14, -38), MOLLE))], fondu=.12))
    return l
