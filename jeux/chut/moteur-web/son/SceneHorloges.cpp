// Quatre horloges : leur échappement, leur remontoir, leur sonnerie. matière : comtoise, cuisine, salon ou bureau (ou horloge-…) ; sans elle, la graine choisit.
// Chacune ne frappe qu'une note, toujours la même : ce sont des machines, pas un air.
#include "SceneCommun.hpp"
namespace sm::scene {
static int laquelle(const Voix& v) { return v.matiere >= Comtoise && v.matiere <= Bureau ? v.matiere - Comtoise : int(v.identite & 3); }
static void contact(Voix& v, float t, float d, float corps, float clic, float bruit, float bas, float haut, float tombe) { Coup c; c.t = t; c.d = d; c.corps = corps; c.clic = clic; c.bruit = bruit; c.bas = bas; c.haut = haut; c.tombe = tombe; c.ou = v.h.dans(.1f, .9f); v.coup(c); }
static constexpr float PERIODE[4] = {1.0f, .25f, .5f, .4f}, BOITE[4] = {.75f, 1.9f, 1.25f, 1.5f}, BOITEUX[4] = {.035f, .012f, .06f, .025f};
static void battre(Voix& v, int k, float t, float F) {
    const bool tac = ++v.e[0] & 1; const float n = F * v.h.autour(1, .09f) * (tac ? .82f : 1), aigu = tac ? 1.18f : 1; const float d = (k == 0 ? .0019f : k == 1 ? .0008f : .0012f) / aigu;
    contact(v, t, d, .5f * n, .24f * n, .13f * n, 700, 6500 * aigu, .003f); contact(v, t + (k == 0 ? .011f : .005f) * v.h.autour(1, .12f), d * .7f, .2f * n, .16f * n, .08f * n, 1200, 8000, .002f); if (k == 0) contact(v, t + .024f, .003f, .16f * n, .02f * n, .01f, 400, 3000, .004f);   // la dent, la palette, le balancier
    v.c[0].ou = tac ? .3f : .62f;
}
static void meuble(Voix& v, Commune& a, int k, float g) { charger(v.b, a.corps->caisse, 9, BOITE[k], g, 2, 40); charger(v.b, a.corps->ressort, 3, k == 1 ? 1.5f : 1, .30f * g, 3, 55); }
void ticPrepare(Voix& v, Commune& a) { const int k = v.e[1] = laquelle(v); meuble(v, a, k, 1); v.a[1] = PERIODE[k] * (1 + .004f * (alea(v.identite) - .5f)); if (v.cle == 0) { v.e[0] = int(a.compte++ & 1); const float F = v.force; v.force = 1; battre(v, k, 0, F); } }
void ticRend(Voix& v, Commune&, float* m) { if (v.cle > 0 && !v.lache && v.t + BLOC * DT > v.a[0]) { battre(v, v.e[1], v.a[0], 1); v.a[0] += v.a[1] * (1 + (v.e[0] & 1 ? 1.f : -1.f) * BOITEUX[v.e[1]]); } commun(v, m); }

// Remonter : la clé pousse le ressort, le cliquet compte les dents, la main se repose entre deux demi-tours. force : la vitesse de la main.
void remontoirPrepare(Voix& v, Commune& a) { const int k = v.e[1] = laquelle(v); meuble(v, a, k, 1); charger(v.b, a.corps->cle[0], 4, 1.2f, .22f, 5, 70); v.a[3] = 6 + float(int(v.h.u() * 3)); }
void remontoirRend(Voix& v, Commune&, float* m) {
    const float F = std::clamp(v.voulue, .1f, 2.f); v.force = 1;
    if (!v.lache && v.t + BLOC * DT > v.a[0] && !(v.cle == 0 && v.e[2] > 0)) {
        const float k = v.h.autour(1, .15f); contact(v, v.a[0], .0009f, .45f * k, .30f * k, .16f * k, 1000, 8500, .003f); contact(v, v.a[0] + .007f, .0016f, .28f * k, .06f * k, .02f, 500, 5000, .003f);
        const float tension = std::min(1.f, float(v.e[2]) / 8); v.a[0] += (.075f + .022f * tension) / F * v.h.autour(1, .12f);
        if (++v.e[0] >= int(v.a[3])) { v.e[0] = 0; ++v.e[2]; v.a[3] = 6 + float(int(v.h.u() * 3)); contact(v, v.a[0] + .02f, .003f, .3f, .06f, .03f, 400, 4000, .005f); v.a[0] += v.h.dans(.26f, .44f) / F; if (v.h.u() < .5f) { Grippe& g = v.g[0]; g = {}; g.la = true; g.id = v.identite; g.t0 = v.t; g.dure = .3f; g.v = .4f; g.rang = 190; g.irr = .5f; g.corps = .05f; g.clic = .03f; } }   // le ressort gémit
    }
    commun(v, m); if (v.cle == 0 && v.e[2] > 0 && v.t > v.a[0] + .5f) v.finie = true;
}

// La sonnerie : un marteau, un timbre ou une tige, la caisse qui prend le coup, et le rouage qui se dévide dessous. C'est la caisse et le rouage qui couvrent un pas ; le timbre seul laisserait des trous.
void carillonPrepare(Voix& v, Commune& a) {
    const int k = v.e[1] = laquelle(v); static constexpr float F[4] = {612, 1720, 287, 1130}, AM[4] = {.9f, 6, .7f, 2.4f}; static constexpr float CLOCHE[7] = {.5f, 1, 1.19f, 1.56f, 2, 2.66f, 4.1f}, TIGE[7] = {1, 2.76f, 5.4f, 8.93f, 13.3f, 1.006f, 2.79f};
    static constexpr float P[7] = {.45f, 1, .6f, .4f, .5f, .35f, .2f}; const float f = F[k] * (1 + .01f * (alea(v.identite) - .5f));
    for (int j = 0; j < 7; ++j) v.b.mode(f * (k == 2 ? TIGE[j] : CLOCHE[j]) * (1 + .006f * (alea(v.identite + uint32_t(j)) - .5f)), AM[k] * (1 + 1.1f * float(j)), .30f * P[j]);
    charger(v.b, a.corps->caisse, 9, BOITE[k], 1.5f, 2, 34); v.b.mode(96 * BOITE[k], 22, 1.1f); v.b.mode(152 * BOITE[k], 28, 1); v.b.mode(228 * BOITE[k], 36, .8f);
    Foule& r = v.fo[0]; r.la = true; r.cadence = 520; r.f0 = 420; r.f1 = 9500; r.tombe = .0022f; r.amp = .24f; r.rares = 1.5f; Frottis& s = v.fr[0]; s.la = true; s.id = v.identite; s.amp = .20f; s.f0 = s.f1 = 1500; s.q = .4f; s.relief = .5f; s.cadence = 31; s.corps = .06f; Frottis& w = v.fr[1]; w = s; w.id += 5; w.amp = .30f; w.f0 = w.f1 = 118 * std::sqrt(BOITE[k]); w.q = .55f; w.relief = .3f; w.corps = 0;   // la caisse ronfle tant que le poids descend
    v.a[1] = k == 0 ? 1.18f : k == 1 ? .062f : k == 2 ? .92f : .54f; v.a[0] = v.cle > 0 ? .02f : 0; v.a[2] = v.a[0] + 1.9f;
}
void carillonRend(Voix& v, Commune&, float* m) {
    const int k = v.e[1]; const bool frappe = !v.lache && (v.cle > 0 || v.e[0] < (k == 1 ? 16 : 1));
    if (frappe && v.t + BLOC * DT > v.a[0]) {
        const float n = v.h.autour(1, .10f) * (k == 1 ? .42f : 1), c = k == 1 ? .8f : 1.7f; contact(v, v.a[0], k == 2 ? .0016f : .0007f, 1.0f * n, .10f * n, .30f * n, 350, 8000, .020f); contact(v, v.a[0] + .004f, .006f, c * n, .05f * n, .30f * n, 90, 2400, .09f); contact(v, v.a[0] + v.h.dans(.05f, .09f), .002f, .3f * n, .06f * n, .05f * n, 500, 4500, .01f);   // le marteau retombe
        ++v.e[0]; v.a[0] += v.a[1] * v.h.autour(1, k == 1 ? .06f : .018f);
        if (k == 1 && v.cle > 0 && v.e[0] % 26 == 0) v.a[0] += .16f;
    }
    if (!frappe) { v.fo[0].cadence = 0; v.fr[0].amp = v.fr[1].amp = 0; }
    commun(v, m); if (v.cle == 0 && v.t > 9) v.finie = true;
}
}  // namespace sm::scene
