// Ce qui passe par un fil ou par les ondes : le poste, la sonnerie, le combiné, la ligne, et soi-même au bout de la ligne.
#include "SceneCommun.hpp"
namespace sm::scene {
static float onde(float& ph, float f) { ph += f * DT; ph -= std::floor(ph); return std::sin(PI2 * ph); }
static void contact(Voix& v, float t, float d, float corps, float clic, float bruit, float bas, float haut, float tombe) { Coup c; c.t = t; c.d = d; c.corps = corps; c.clic = clic; c.bruit = bruit; c.bas = bas; c.haut = haut; c.tombe = tombe; c.ou = v.h.dans(.1f, .9f); v.coup(c); }

// Un poste mal réglé : le bruit du ciel, des crépitements, un sifflement qui dérive, et derrière, quelqu'un qui parle sans qu'on comprenne. matière « paroles » : la voix passe devant.
void radioPrepare(Voix& v, Commune&) { Foule& f = v.fo[0]; f.la = true; f.cadence = 24; f.f0 = 700; f.f1 = 3800; f.tombe = .0012f; f.amp = .9f; f.rares = 6; contact(v, 0, .0012f, 0, .25f, .2f, 400, 4000, .012f); v.a[0] = 104; v.a[1] = .1f; v.a[3] = 500; v.a[4] = 1500; v.a[5] = 2500; v.a[15] = v.h.dans(1, 4); }
void radioRend(Voix& v, Commune&, float* m) {
    auto& h = v.h; const bool devant = v.matiere == Paroles;
    if (v.t > v.a[1]) {                                                             // une syllabe : une voyelle, une hauteur, ou un silence
        static constexpr float V[6][3] = {{690, 1220, 2500}, {470, 1840, 2550}, {300, 2150, 2900}, {440, 920, 2400}, {330, 780, 2300}, {500, 1450, 2450}}; const int k = std::min(5, int(h.u() * 6)); for (int j = 0; j < 3; ++j) v.a[6 + j] = V[k][j];
        const bool pause = --v.e[0] <= 0; if (pause) v.e[0] = 5 + int(h.u() * 9); v.a[9] = pause ? 0 : h.dans(.55f, 1); v.a[10] = entre(122, 86, std::min(1.f, v.a[11])) * h.autour(1, .07f); v.a[11] = pause ? 0 : v.a[11] + .1f; v.a[12] = h.u() < .35f && !pause ? .7f : 0; v.a[1] = v.t + (pause ? h.dans(.35f, 1.3f) : h.dans(.11f, .26f));
    }
    if (v.t > v.a[15]) { v.a[14] = h.u() < .4f ? h.dans(.6f, 1) : h.dans(0, .35f); v.a[15] = v.t + h.dans(1.2f, 6); }   // les ondes s'éloignent et reviennent
    v.a[13] += (v.a[14] - v.a[13]) * rampe(.9f); for (int j = 0; j < 3; ++j) v.a[3 + j] += (v.a[6 + j] - v.a[3 + j]) * rampe(.035f); v.a[0] += (v.a[10] - v.a[0]) * rampe(.07f); v.a[2] += (v.a[9] - v.a[2]) * rampe(.025f); v.a[16] += (v.a[12] - v.a[16]) * rampe(.015f);
    for (int j = 0; j < 3; ++j) v.f[j].note(v.a[3 + j], j ? 9.f : 6.f); v.f[3].note(1150, .55f); v.f[4].note(1650, .8f); v.f[5].note(620, 1.3f); v.z[9] += (h.b() - v.z[9]) * .006f;
    float brut[BLOC] = {}; commun(v, brut); const float passe = devant ? .55f + .45f * v.a[13] : .15f + .55f * v.a[13], ciel = (devant ? .30f : .55f) * (1.15f - .5f * v.a[13]), sif = .05f * doux(.02f, .35f, v.a[13]) * (devant ? .4f : 1), fs = 900 + 5200 * v.z[9];
    for (int i = 0; i < BLOC; ++i) {
        v.z[0] += v.a[0] * (1 + .4f * v.z[9]) * DT; v.z[0] -= std::floor(v.z[0]); const float w = h.b(), p = v.z[0], glotte = p < .6f ? 6.75f * p * p * (.6f - p) * 1.6f - .3f : -.3f, s = v.a[2] * (glotte * (1 - v.a[16]) + .5f * w * (.12f + v.a[16]));
        const float parole = 1.5f * v.f[0].bande(s) + 1.1f * v.f[1].bande(s) + .7f * v.f[2].bande(s); const float x = passe * 3.2f * parole + ciel * w + brut[i] + sif * onde(v.z[1], std::fabs(fs) + 200);
        const float y = std::tanh(1.5f * (1.5f * v.f[3].bande(x) + .5f * v.f[4].bande(x) + .3f * v.f[5].bande(x))) * .6f; v.z[2] += .36f * (y - v.z[2]); v.z[3] += .36f * (v.z[2] - v.z[3]); m[i] += v.z[3];                                                        // un petit haut-parleur en carton
    }
}

// Un vieux poste mural : un marteau entre deux timbres, vingt coups par seconde, une seconde et demie, puis trois et demie de silence.
void sonneriePrepare(Voix& v, Commune& a) {
    static constexpr float R[5] = {1, 2.41f, 3.89f, 5.27f, 7.4f}, P[5] = {1, .62f, .42f, .24f, .12f};
    for (int k = 0; k < 2; ++k) { const float f = k ? 1262 : 1015; for (int j = 0; j < 5; ++j) { v.b.mode(f * R[j] * (1 + .004f * float(j)), 5.5f + 4 * float(j), .26f * P[j]); if (j < 2) v.b.mode(f * R[j] * 1.0035f, 6 + 4 * float(j), .14f * P[j]); } }
    charger(v.b, a.corps->bakelite, 8, 1, .5f, 3, 70); v.a[2] = 1.5f;
}
void sonnerieRend(Voix& v, Commune&, float* m) {
    const bool sonne = !v.lache && v.t < v.a[1] + v.a[2]; if (!sonne && !v.lache && v.cle > 0 && v.t > v.a[1] + 5) v.a[1] = v.t;
    if (sonne && v.t + BLOC * DT > v.a[0]) {
        const float u = v.t - v.a[1], k = std::clamp(v.voulue, .1f, 1.5f) * (.55f + .45f * doux(0, .12f, u)) * v.h.autour(1, .13f); Coup c; c.t = std::max(v.a[0], v.t); c.d = .00055f; c.corps = .5f * k; c.clic = .05f * k; c.bruit = .04f * k; c.bas = 1200; c.haut = 9000; c.tombe = .0018f; v.coup(c);
        const int cote = ++v.e[0] & 1; for (int j = 0; j < 14; ++j) v.b.po[j] = std::fabs(v.b.po[j]); v.a[3] = float(cote); v.a[0] = std::max(v.a[0], v.t) + .0247f * v.h.autour(1, .035f);
    }
    // Le marteau n'en touche qu'un à la fois : l'autre finit de sonner.
    v.force = 1; for (int j = 0; j < 14 && v.e[0] != v.e[1]; ++j) { if (v.a[4] == 0) v.a[5 + j] = v.b.po[j]; v.b.po[j] = v.a[5 + j] * ((j < 7) == (v.e[0] & 1) ? 1.f : .06f); } v.a[4] = 1; v.e[1] = v.e[0];
    commun(v, m); if (v.cle == 0 && v.t > 1.5f + 1.2f) v.finie = true;
}
void decrochePrepare(Voix& v, Commune& a) {
    const float F = std::clamp(v.force, .2f, 1.8f); auto& h = v.h; v.force = 1; charger(v.b, a.corps->bakelite, 12, h.autour(1, .03f), 1, 2, 45); static constexpr float T[4] = {1015, 1262, 2446, 3041}; for (float f : T) v.b.mode(f, 7, .012f);   // les timbres frémissent encore
    contact(v, 0, .0022f, .5f * F, .16f * F, .06f * F, 500, 5000, .004f); contact(v, h.dans(.05f, .08f), .0014f, .8f * F, .26f * F, .09f * F, 700, 7000, .004f); contact(v, h.dans(.12f, .17f), .0011f, .35f * F, .16f * F, .05f * F, 900, 8000, .003f);
    Frottis& f = v.fr[0]; f.la = true; f.id = v.graine; f.t0 = .12f; f.dure = h.dans(.35f, .6f); f.amp = .02f * F; f.f0 = 1300; f.f1 = 2400; f.relief = .8f; f.cadence = 45;   // le cordon
    contact(v, h.dans(.5f, .7f), .004f, .22f * F, .05f * F, .03f * F, 250, 2200, .008f);
}
// L'écouteur : une bande étroite, deux bosses, et du charbon qui sature. f[5..7], z[12].
static float ecouteur(Voix& v, float x) { x += .35f * x * x; const float y = 1.15f * v.f[5].bande(x) + .9f * v.f[6].bande(x) + .45f * v.f[7].bande(x); v.z[12] += .4f * (std::tanh(1.3f * y) * .75f - v.z[12]); v.z[13] += .4f * (v.z[12] - v.z[13]); return v.z[13]; }
static void ecouteurRegle(Voix& v) { v.f[5].note(950, .55f); v.f[6].note(2150, 2.2f); v.f[7].note(520, 1); }
static void fil(Voix& v) { ecouteurRegle(v); Foule& f = v.fo[0]; f.la = true; f.cadence = 5; f.f0 = 500; f.f1 = 3200; f.tombe = .0016f; f.amp = .5f; f.rares = 7; contact(v, 0, .001f, 0, .2f, .1f, 400, 3500, .006f); }
void lignePrepare(Voix& v, Commune&) { fil(v); }
void ligneRend(Voix& v, Commune&, float* m) {
    float b[BLOC] = {}; commun(v, b); v.z[9] += (v.h.b() - v.z[9]) * .01f; const float ton = v.matiere == Tonalite ? .16f * doux(.25f, .3f, v.t) : 0, n = .085f * (1 + 2 * v.z[9]);
    for (int i = 0; i < BLOC; ++i) { const float s = onde(v.z[0], 50); m[i] += ecouteur(v, b[i] + n * v.h.b() + .05f * s * s * s + .03f * onde(v.z[1], 150) + .02f * onde(v.z[2], 450) + ton * onde(v.z[3], 440)); }
}
// Au bout du fil : ce que la personne vient de faire, une seconde après. Puis, une fois qu'elle s'est tue, un pas de plus que les siens. matière « fidele » : sans ce pas.
void echoPrepare(Voix& v, Commune&) { fil(v); }
void echoRend(Voix& v, Commune& a, float* m) {
    if (!v.e[0] && !v.lache && v.matiere != Fidele && v.t > 4 && a.t - a.dernierPas > 2.2) { v.e[0] = 1; a.pasDeTrop = true; }
    float b[BLOC] = {}; commun(v, b); const uint32_t d = a.ecrit - uint32_t(FE); float fort = 0; float x[BLOC];
    for (int i = 0; i < BLOC; ++i) { x[i] = a.memoire[(d + uint32_t(i)) & (MEMOIRE - 1)]; fort = std::max(fort, std::fabs(x[i])); }
    v.a[1] = std::max(fort, v.a[1] * std::exp(-BLOC * DT / .5f)); const float cible = std::min(.42f / std::max(v.a[1], .004f), 26.f); float& g = v.a[2]; if (g == 0) g = 8; const float g0 = g; g += (cible - g) * rampe(cible < g ? .004f : .6f);   // la ligne remonte ce qui est faible, comme une vraie
    for (int i = 0; i < BLOC; ++i) { const float s = onde(v.z[0], 50); m[i] += ecouteur(v, x[i] * entre(g0, g, float(i) / BLOC) + .5f * b[i] + .035f * v.h.b() + .02f * s * s * s); }
}
}  // namespace sm::scene
