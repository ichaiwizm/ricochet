// Ce qui vient d'un corps : le souffle de la personne, son coeur, son sang ; le souffle et la gorge de ce qui rôde.
// Un souffle est de l'air qui frotte dans un passage étroit, puis une gorge et une bouche qui le colorent. Le débit change le niveau et la couleur ensemble.
#include "SceneCommun.hpp"
namespace sm::scene {
struct Conduit { float f[5], g[5], q[5]; };
static constexpr Conduit EXPIRE{{490, 1120, 2280, 3500, 5600}, {1, .72f, .34f, .20f, .10f}, {2.6f, 3.4f, 4, 3.6f, 1.4f}}, INSPIRE{{720, 1640, 2750, 4000, 6900}, {.5f, .85f, .72f, .5f, .28f}, {2.4f, 3.6f, 4, 3.6f, 1.3f}};
// z0..z3 : turbulence lente ; z4, z5 : débit et sens du bloc d'avant. `debit` négatif : l'air entre. `taille` : 1 une personne, au-delà une gorge plus longue.
static void conduit(Voix& v, float* m, float debit, float bouche, float taille, float glaire, float cadenceGlaire) {
    float* z = v.z; const float sens = debit < 0 ? 0.f : 1.f; z[5] += (sens - z[5]) * rampe(.05f);
    const float U = std::fabs(debit); z[0] += (v.h.b() - z[0]) * .018f; z[1] += (v.h.b() - z[1]) * .06f;   // la gorge n'est jamais immobile
    for (int k = 0; k < 5; ++k) {
        const float f = entre(INSPIRE.f[k], EXPIRE.f[k], z[5]) / taille * (1 + (k == 0 ? .5f * bouche : k == 1 ? .16f * bouche : 0)) * (1 + 1.1f * z[k & 1] * (k ? .8f : 1.4f)) * (.9f + .16f * std::min(U, 1.3f));
        v.f[k].note(f, entre(INSPIRE.q[k], EXPIRE.q[k], z[5]) * (1.15f - .3f * bouche));
    }
    v.f[5].note(230 / taille, 1.8f);
    const float niv = std::pow(U, 1.7f), pas = (niv - z[4]) / BLOC, l = pole(1800 + 4200 * U), lt = pole(26); float a = z[4], g[5];
    for (int k = 0; k < 5; ++k) g[k] = entre(INSPIRE.g[k], EXPIRE.g[k], z[5]) * (k >= 2 ? .55f + .45f * std::min(U, 1.2f) + .25f * bouche : 1) * 1.3f * std::sqrt(490 / EXPIRE.f[k]);   // une bande large laisse passer plus de bruit
    for (int i = 0; i < BLOC; ++i) {
        a += pas; const float w0 = v.h.b(); z[2] += l * (w0 - z[2]); z[3] += lt * (v.h.b() - z[3]);
        float w = z[2] * (1 + 5.f * z[3]) / std::sqrt(l);
        if (glaire > 0) { z[6] += cadenceGlaire * (1 + 9 * z[3]) * DT; if (z[6] >= 1) { z[6] -= std::floor(z[6]); z[7] = v.h.dans(.25f, 1); } w *= 1 - glaire + 2.4f * glaire * z[7] * std::exp(-7 * z[6]); }   // l'humide : des bulles qui crèvent l'une après l'autre
        float y = .22f * v.f[5].bande(w); for (int k = 0; k < 5; ++k) y += g[k] * v.f[k].bande(w);
        m[i] += a * y;
    }
    z[4] = niv;
}
// Un tour : a[0] début, a[1] inspire, a[2] reste plein, a[3] souffle, a[4] reste vide, a[5] force, a[6] secousses.
static bool tour(Voix& v, float ti, float tr, float te, float tv, float f, float sec) { auto& h = v.h; v.a[0] = v.t; v.a[1] = h.autour(ti, .13f); v.a[2] = h.autour(tr, .4f); v.a[3] = h.autour(te, .15f); v.a[4] = h.autour(tv, .35f); v.a[5] = h.autour(f, .14f); v.a[6] = sec; v.a[7] = h.u(); return true; }
static float debit(Voix& v) {
    float u = v.t - v.a[0]; const float s = v.a[6], sec = 1 - s * (.5f + .5f * std::sin(PI2 * (5.2f + 2 * v.a[7]) * v.t + 5 * v.z[1])) * (.4f + .6f * v.a[7]);
    if (u < v.a[1]) { u /= v.a[1]; return -v.a[5] * .92f * std::pow(std::sin(.5f * PI2 * std::pow(u, 1.25f)), .8f) * entre(1, sec, .4f); }
    u -= v.a[1] + v.a[2]; if (u < 0) return 0;
    if (u < v.a[3]) { u /= v.a[3]; return v.a[5] * std::min(1.f, u / .11f) * std::pow(1 - u, 1.25f) * 1.1f * sec; }
    return u - v.a[3] > v.a[4] ? 1e9f : 0;
}
static void tourDePeur(Voix& v, float p) { tour(v, entre(1.45f, .62f, p), entre(.18f, .04f, p), entre(1.95f, .8f, p), entre(1.0f, .12f, p), entre(.5f, .95f, p), .42f * doux(.45f, 1, p)); }
void soufflePrepare(Voix& v, Commune& a) { tourDePeur(v, a.peur); }
void souffleRend(Voix& v, Commune& a, float* m) {
    float d = debit(v); if (d > 1e8f) { d = 0; if (v.cle == 0) v.finie = true; else if (!v.lache) tourDePeur(v, a.peur); }
    conduit(v, m, d, doux(.15f, .75f, a.peur), 1, 0, 0);
}
// Retenir : une petite prise d'air, puis presque rien. Ce presque rien grandit : la gorge se serre et lâche un peu.
void retenuPrepare(Voix& v, Commune&) { v.a[1] = v.h.dans(.24f, .34f); v.a[2] = v.h.dans(1.6f, 3); }
void retenuRend(Voix& v, Commune& a, float* m) {
    float d = 0; const float s = v.t - v.a[1];
    if (s < 0) d = -.72f * std::pow(std::sin(.5f * PI2 * v.t / v.a[1]), .7f);
    else {
        const float effort = std::min(1.f, s / 14);
        d = .05f + .05f * effort * (1 + std::sin(PI2 * 6.3f * v.t + 6 * v.z[1]));
        if (v.t > v.a[2]) { v.e[0] = 7 + int(v.h.u() * 8); v.a[2] = v.t + v.h.dans(1.1f, 2.6f) * (1.2f - .7f * effort); Coup c; c.t = v.t; c.d = .003f; c.clic = .010f + .02f * effort; c.bruit = .012f + .02f * effort; c.bas = 400; c.haut = 1700; c.tombe = .009f; v.coup(c); }   // la glotte
        if (v.e[0] > 0) { --v.e[0]; d += .16f * (.5f + effort); }
    }
    conduit(v, m, d, .1f + .2f * a.peur, s < 0 ? 1.f : .92f, 0, 0); commun(v, m);
    if (v.cle == 0 && v.t > 4) v.finie = true;
}
// Lâcher : tout sort d'un coup, puis on se rattrape, de moins en moins vite.
void reprisPrepare(Voix& v, Commune& a) { tour(v, .001f, 0, entre(.75f, .55f, a.peur), .05f, 1.12f, .15f); v.e[0] = 2 + int(2 * a.peur + v.h.u()); }
void reprisRend(Voix& v, Commune& a, float* m) {
    float d = debit(v); if (d > 1e8f) { d = 0; ++v.e[1]; if (v.e[1] > v.e[0]) { if (v.cle == 0 || v.lache) v.finie = true; else tourDePeur(v, a.peur); } else { const float k = float(v.e[1]) / float(v.e[0] + 1); tour(v, entre(.42f, .95f, k), .05f, entre(.6f, 1.4f, k), entre(.05f, .5f, k), entre(1.02f, .6f, k), .3f * (1 - k)); } }
    conduit(v, m, d, .85f, 1, 0, 0);
}

// Le coeur : deux coups sourds, le second plus bref. Un petit haut-parleur ne rend pas 50 Hz : la poitrine répond aussi plus haut.
static void battre(Voix& v, Commune& a, float force) {
    auto bruit = [&](int i, float k, float d, float haut) { Coup c; c.t = v.t + float(i) * DT; c.d = d * v.h.autour(1, .06f); c.corps = k * v.h.autour(1, .07f); c.bruit = .10f * k; c.bas = 60; c.haut = haut; c.monte = .004f; c.tombe = .022f; c.ou = d > .0115f ? .22f : .41f; v.coup(c); };
    const float vif = doux(.4f, 1, a.peur);
    if (a.un >= 0) bruit(a.un, force, entre(.017f, .012f, vif), entre(150, 260, vif));
    if (a.deux >= 0) bruit(a.deux, force * entre(.5f, .72f, vif), entre(.011f, .008f, vif), entre(190, 330, vif));
}
void coeurPrepare(Voix& v, Commune&) { v.b.mode(43, 22, 1); v.b.mode(61, 25, 1); v.b.mode(88, 31, .85f); v.b.mode(127, 40, .6f); v.b.mode(178, 55, .5f); v.b.mode(243, 75, .4f); }
void coeurRend(Voix& v, Commune& a, float* m) { if (!v.lache) battre(v, a, entre(.28f, 1, doux(0, 1, a.peur))); commun(v, m); for (int i = 0; i < BLOC; ++i) m[i] = std::tanh(1.8f * m[i]) * .56f; }
// Le monde se retire, le sang reste : une poussée sourde à chaque battement, et l'oreille qui se tend.
void silencePrepare(Voix& v, Commune& a) { coeurPrepare(v, a); v.a[1] = 0; }
void silenceRend(Voix& v, Commune& a, float* m) {
    const float F = std::clamp(v.voulue, 0.f, 1.f), u = v.lache || (v.cle == 0 && v.t > 6) ? 0 : F; a.silenceVoulu = std::max(a.silenceVoulu, u);
    if (v.cle == 0 && v.t > 8) v.finie = true;
    if (!v.lache) battre(v, a, .55f * doux(.1f, 1.6f, v.t));
    if (a.un >= 0) v.a[1] = 1;
    v.a[1] *= std::exp(-BLOC * DT / .19f); v.a[2] += (v.a[1] * doux(.2f, 2.4f, v.t) - v.a[2]) * rampe(.045f);
    v.f[0].note(96, .9f); v.f[1].note(210, .9f); v.f[2].note(5200, .8f); const float p = v.a[2], pas = (p - v.a[3]) / BLOC; float g = v.a[3];
    commun(v, m); for (int i = 0; i < BLOC; ++i) { g += pas; const float w = v.h.b(); m[i] += g * (1.3f * v.f[0].bande(w) + .55f * v.f[1].bande(w)) + (.0016f + .003f * g) * v.f[2].bande(w); } v.a[3] = p;
}

// Plus grand, plus humide, et à l'envers : l'air entre bien plus longtemps qu'il ne sort. Il s'arrête au milieu, comme pour entendre.
static void tourRodeur(Voix& v, float F) { auto& h = v.h; const float vite = doux(1, 1.7f, F); v.a[0] = v.t; v.a[1] = entre(h.dans(2.3f, 3.6f), .8f, vite); v.a[2] = entre(h.dans(.5f, 1.5f), .08f, vite); v.a[3] = entre(h.dans(.8f, 1.3f), .5f, vite); v.a[4] = entre(h.dans(.7f, 2.6f), .1f, vite); v.a[5] = h.dans(.62f, .82f) * entre(1, 1.35f, vite); v.a[7] = h.u() < .55f ? h.dans(.4f, .62f) : 2; v.a[8] = h.dans(.05f, .09f); }
void souffleRodeurPrepare(Voix& v, Commune&) { tourRodeur(v, v.force); }
void souffleRodeurRend(Voix& v, Commune&, float* m) {
    float u = v.t - v.a[0], d = 0, glaire = .5f, cad = 19;
    if (u < v.a[1]) { u /= v.a[1]; d = -v.a[5] * std::pow(std::sin(.5f * PI2 * std::pow(u, .8f)), .6f) * (1 - doux(0, .015f, v.a[8] - std::fabs(u - v.a[7]))); cad = entre(15, 29, u); glaire = entre(.35f, .72f, u); }
    else if ((u -= v.a[1] + v.a[2]) < 0) d = 0;
    else if (u < v.a[3]) { u /= v.a[3]; d = v.a[5] * 1.15f * std::min(1.f, u / .07f) * std::pow(1 - u, 1.6f); cad = entre(26, 12, u); }
    else if (u - v.a[3] > v.a[4]) { if (v.cle == 0) v.finie = true; else if (!v.lache) tourRodeur(v, v.voulue); }
    conduit(v, m, d, .45f, 1.42f, glaire, cad);
}
// Une gorge sèche qui s'ouvre par saccades, trop lente pour une voix : les coups tombent entre douze et trente-cinq par seconde.
static void raler(Voix& v, float F) { auto& h = v.h; v.a[0] = v.t; v.a[1] = h.dans(.7f, 1.9f); v.a[2] = h.dans(24, 36) * (.85f + .15f * F); v.a[3] = h.dans(9, 14); v.a[4] = h.dans(1.6f, 5.5f); v.a[5] = h.u(); }
void gorgePrepare(Voix& v, Commune&) {
    raler(v, v.force); static constexpr float F[7] = {172, 395, 830, 1480, 2210, 3150, 4300}, A[7] = {75, 105, 150, 210, 290, 380, 500}, P[7] = {.7f, 1, 1, .95f, .7f, .4f, .2f};
    for (int k = 0; k < 7; ++k) v.b.mode(F[k] * v.h.autour(1, .05f), A[k], P[k]);
}
void gorgeRend(Voix& v, Commune&, float* m) {
    const float u = (v.t - v.a[0]) / v.a[1]; float d = 0;
    if (u < 1 && !(v.lache && v.tl > .1f)) {
        const float e = std::pow(std::sin(.5f * PI2 * std::pow(u, .6f)), .7f), cad = entre(v.a[2], v.a[3], u) * (v.a[5] < .3f ? 1.35f - .7f * std::fabs(u - .5f) : 1); d = -.30f * e;
        v.a[6] += cad * BLOC * DT; if (v.a[6] >= v.a[7]) {
            v.a[6] = 0; v.a[7] = v.h.dans(.62f, 1.45f); Coup c; c.t = v.t + v.h.u() * BLOC * DT; c.d = v.h.dans(.0011f, .0028f); c.corps = .85f * e * v.h.dans(.4f, 1); c.clic = .03f * e; c.bruit = .05f * e; c.bas = 300; c.haut = 3800; c.tombe = .007f; c.ou = v.h.dans(.25f, .75f); v.coup(c);
            if (v.h.u() < .3f) { c.t += v.h.dans(.004f, .011f); c.corps *= .5f; v.coup(c); }   // les deux bords ne se ferment pas ensemble
        }
    } else if (u > 1.4f && v.cle == 0) v.finie = true;
    else if ((u - 1) * v.a[1] > v.a[4] && !v.lache) raler(v, v.voulue);
    conduit(v, m, d, .3f, 1.5f, .6f, 21); commun(v, m);
}
}  // namespace sm::scene
