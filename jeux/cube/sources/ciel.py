"""Peint le ciel et la mer de nuages autour de l'île-cube : panorama complet, codé en racine carrée (valeur / 3).
Heure dorée : soleil bas, brume rose, voûte bleu violet.
Usage : python3 ciel.py <image.webp> [largeur, 3072]"""
import sys, numpy as np, numba as nb
from PIL import Image
LARG = int(sys.argv[2]) if len(sys.argv) > 2 else 3072
SOL = np.array([-.45, .42, .79]); SOL /= np.linalg.norm(SOL)
nb.set_num_threads(5)
G = np.random.default_rng(12).random((64, 64, 64)).astype(np.float32)
@nb.njit(fastmath=True, inline='always')
def br(x, y, z):
    i, j, k = np.floor(x), np.floor(y), np.floor(z); a, b, c = x - i, y - j, z - k
    a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b); c = c * c * (3 - 2 * c)
    i, j, k = int(i) & 63, int(j) & 63, int(k) & 63; I, J, K = (i + 1) & 63, (j + 1) & 63, (k + 1) & 63
    return ((G_[i, j, k] * (1 - a) + G_[I, j, k] * a) * (1 - b) + (G_[i, J, k] * (1 - a) + G_[I, J, k] * a) * b) * (1 - c) + \
           ((G_[i, j, K] * (1 - a) + G_[I, j, K] * a) * (1 - b) + (G_[i, J, K] * (1 - a) + G_[I, J, K] * a) * b) * c
G_ = G
@nb.njit(fastmath=True)
def dens(x, y, z, n):
    r = np.sqrt(x * x + z * z)
    if y > 120 or y < -92: return 0.
    b = br(x * .011, 1.5, z * .011) * .65 + br(x * .027, 7.5, z * .027) * .35
    t = max(0., br(x * .0066 + 9, 3.5, z * .0066) - .50) / .50
    loin = min(1., max(0., (r - 130) / 200))
    haut = -101 + 250 * (b - .5) + 150 * t * loin * (.35 + b)
    s = (haut - y) / 48
    if s < -.6: return 0.
    a = .5; f = .021; e = 0.
    for o in range(n):
        e += a * (1 - abs(2 * br(x * f, y * f * 1.15, z * f + o * 9) - 1)); a *= .55; f *= 2.07
    base = (y + 92) / 34 + 1.6 * (br(x * .02, 4.5, z * .02) - .5)
    return min(1., max(0., (min(s, 1.) + 2.25 - 3.1 * e) * 1.6 - max(0., 1 - base) * 2.2))
@nb.njit(parallel=True, fastmath=True)
def peindre(w, h, S):
    im = np.zeros((h, w, 3), np.float32)
    for j in nb.prange(h):
        th = (.5 - (j + .5) / h) * np.pi; dy = np.sin(th); ch = np.cos(th)
        for i in range(w):
            ph = ((i + .5) / w - .5) * 2 * np.pi; dx = ch * np.cos(ph); dz = ch * np.sin(ph)
            mu = dx * S[0] + dy * S[1] + dz * S[2]; e = max(dy, 0.); q = np.exp(-e * 5.2); q2 = np.exp(-e * 1.7)
            az = .5 + .5 * (dx * S[0] + dz * S[2]) / (np.hypot(S[0], S[2]) * max(ch, 1e-3))
            fond = np.empty(3); hz = np.empty(3)
            hz[0] = .66 + .62 * az; hz[1] = .55 + .22 * az; hz[2] = .74 - .24 * az
            z0 = (.11, .19, .46); z1 = (.40, .43, .76)
            for c in range(3): fond[c] = (z0[c] * (1 - q2) + z1[c] * q2) * (1 - q) + hz[c] * q
            m = max(mu, 0.); g = .35 * m**8 + .8 * m**90
            fond[0] += g * 1.0; fond[1] += g * .58; fond[2] += g * .26
            if mu > .99965: fond[0] += 9; fond[1] += 6.3; fond[2] += 3.2
            if dy > .06:                            # cirrus fins
                u, v = dx / dy, dz / dy
                k = br(u * 1.1 + 3, 5.5, v * 3.2) * .5 + br(u * 3 + 1, 8.5, v * 8) * .3 + br(u * 7, 11.5, v * 19) * .2
                k = max(0., k - .50) * 1.9 * min(1., (dy - .06) * 5) * .55
                for c in range(3): fond[c] = fond[c] * (1 - k) + k * (1.30, .84, .70)[c]
            tr = 1.; col = np.zeros(3); dist = 0.
            if dy < .55:
                t = 22. * (1 + .06 * ((52.9829189 * ((.06711056 * i + .00583715 * j) % 1.)) % 1.))
                while t < 1500 and tr > .02:
                    x, y, z = dx * t, dy * t, dz * t
                    d = dens(x, y, z, 6 if t < 500 else 5); pas = max(.9, t * .0075)
                    if d > .01:
                        om = 0.
                        for l in (3., 8., 19., 40.): om += dens(x + S[0] * l, y + S[1] * l, z + S[2] * l, 3) * l * .55
                        lum = .80 * np.exp(-om * .42) + .20 * np.exp(-om * .07)
                        poudre = 1 - .55 * np.exp(-d * 3.5); ha = min(1., max(0., (y + 75) / 90))
                        ab = 1 - np.exp(-d * pas * .34); br_ = 1 - np.exp(-t / 900.)
                        sr = (3.10, 1.50, .70); am = (.27, .27, .54)
                        for c in range(3):
                            v = (sr[c] * lum * (.62 + .55 * m**5) * 1.05 + am[c] * (.42 + .5 * ha)) * poudre
                            v = v * (1 - br_) + hz[c] * br_; col[c] += tr * ab * v
                        tr *= 1 - ab
                    elif y > 121 and dy > 0: break
                    else: pas *= 2.2
                    t += pas
            for c in range(3): im[j, i, c] = col[c] + tr * (fond[c] if dy > 0 else (.17, .20, .42)[c] * (1 - np.exp(dy * 5.5)) + hz[c] * np.exp(dy * 5.5))
    return im
im = peindre(LARG, LARG // 2, SOL)
v = np.sqrt(np.clip(im / 3, 0, 1)) * 255 + np.random.default_rng(1).uniform(-.5, .5, im.shape)
Image.fromarray(np.clip(np.round(v), 0, 255).astype(np.uint8)).resize((LARG * 3 // 4, LARG * 3 // 8), Image.LANCZOS).save(sys.argv[1], quality=92)  # calculé plus grand, puis réduit pour lisser
