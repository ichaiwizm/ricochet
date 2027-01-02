// Ce qui tourne, coule, souffle ou bourdonne : la manivelle, le vent, la goutte, le frigo, le tube, le tableau.
#include "SceneCommun.hpp"
namespace sm::scene {
static float onde(float& ph, float f) { ph += f * DT; ph -= std::floor(ph); return std::sin(PI2 * ph); }
static void contact(Voix& v, float t, float d, float corps, float clic, float bruit, float bas, float haut, float tombe) { Coup c; c.t = t; c.d = d; c.corps = corps; c.clic = clic; c.bruit = bruit; c.bas = bas; c.haut = haut; c.tombe = tombe; c.ou = v.h.dans(.1f, .9f); v.coup(c); }

// Une dynamo de poche. force : la vitesse de la main. Le rotor a du poids : il part en retard et continue après la main.
void manivellePrepare(Voix& v, Commune& a) {
    charger(v.b, a.corps->boitier, 14, 1, 1, 1.6f, 55); v.b.mode(640, 170, .5f); v.b.mode(1450, 260, .35f);
    Grippe& g = v.g[0]; g.la = true; g.id = 5; g.rang = 104; g.irr = .10f; g.corps = .30f; g.clic = .10f; g.large = .00035f; Grippe& q = v.g[1]; q.la = true; q.id = 9; q.rang = 11; q.irr = .06f; q.corps = .5f; q.clic = .12f; q.large = .0003f;   // les dents, puis le cliquet
    v.a[1] = v.h.dans(1.4f, 2.4f);
}
void manivelleRend(Voix& v, Commune&, float* m) {
    const float main = v.lache || (v.cle == 0 && v.t > v.a[1]) ? 0 : std::clamp(v.voulue, 0.f, 1.8f) * 1.75f;   // tours par seconde
    float& w = v.a[0]; w += (main * (1 + .20f * std::sin(2 * v.a[2]) + .07f * std::sin(v.a[2] + .8f)) - w) * rampe(main > w ? .16f : .42f); v.a[2] += PI2 * w * BLOC * DT; if (v.a[2] > PI2) v.a[2] -= PI2;   // le bras pousse, puis tire
    v.g[0].v = w; v.g[1].v = main > .1f ? w : 0; v.g[0].corps = .30f * std::min(1.f, .35f + .4f * w);
    const float f = w * 104, g = .030f * w * w / (1 + .5f * w), pas = (g - v.a[3]) / BLOC; v.f[0].note(f * 5.3f + 90, 1.6f); v.f[1].note(f * 13 + 300, 2.2f); v.z[9] += (v.h.b() - v.z[9]) * .1f; float k = v.a[3];
    for (int i = 0; i < BLOC; ++i) { k += pas; const float j = 1 + .10f * v.z[9], x = onde(v.z[0], f * 5.3f * j), y = onde(v.z[1], f * 10.6f * j), n = v.h.b(); m[i] += k * (.8f * x + .33f * y * (1 + .5f * x) + 2.6f * v.f[0].bande(n) + 1.5f * v.f[1].bande(n)); }
    v.a[3] = g; v.force = 1; commun(v, m); if (main == 0 && w < .015f) v.finie = true;
}

// Le vent autour d'une maison. Une rafale est une seule chose : elle gronde, puis elle passe par une fente, à la vitesse de l'air.
void ventPrepare(Voix& v, Commune&) { v.a[0] = .4f; v.a[1] = v.h.dans(.2f, .7f); v.a[2] = v.h.dans(1, 3); for (int k = 0; k < 3; ++k) v.a[8 + k] = v.h.dans(.86f, 1.16f); }
void ventRend(Voix& v, Commune&, float* m) {
    if (v.t > v.a[2]) { v.a[1] = v.h.u() < .22f ? v.h.dans(.8f, 1.15f) : v.h.dans(.12f, .62f); v.a[2] = v.t + v.h.dans(1.3f, 5.5f); }
    v.a[0] += (v.a[1] - v.a[0]) * rampe(v.a[1] > v.a[0] ? 1.0f : 1.9f); v.z[8] += (v.h.b() - v.z[8]) * .012f;
    const float U = std::clamp(v.a[0] + 1.6f * v.z[8], .05f, 1.3f) * std::sqrt(std::max(v.voulue, 0.f)), siffle = doux(.55f, 1.05f, U), g0 = v.a[5], g1 = U * U * .9f + .03f, s0 = v.a[6], s1 = .11f * siffle, l = pole(500 + 700 * U); v.force = 1;
    v.f[0].note(95 * v.a[8] + 110 * U, .6f); v.f[1].note(260 * v.a[9] + 330 * U, .8f); v.f[2].note(620 * v.a[10] + 700 * U, .9f); v.f[3].note(330 + 420 * U * v.a[8] + 900 * v.z[8], 9); v.f[4].note(2700, .5f);
    for (int i = 0; i < BLOC; ++i) { const float u = float(i) / BLOC, g = entre(g0, g1, u), w0 = v.h.b(), w = 3 * (v.z[10] += l * (w0 - v.z[10])); m[i] += g * (2.3f * v.f[0].bande(w) + .75f * v.f[1].bande(w) + .13f * v.f[2].bande(w) + .012f * v.f[4].bande(w)) + entre(s0, s1, u) * v.f[3].bande(w0); }
    v.a[5] = g1; v.a[6] = s1;
}

// Une goutte s'entend par la bulle qu'elle enferme : sa note monte en remontant vers la surface. Parfois pas de bulle, presque rien.
static void tomber(Voix& v, float F) { auto& h = v.h; const int k = v.e[0] = (v.e[0] + 1) & 1; const float f = h.dans(1150, 2500); v.a[4 + k] = f; v.z[2 + k] = 0; v.a[6 + k] = h.u() < .85f ? F * h.dans(.35f, .8f) : .04f * F; v.a[8 + k] = v.t + h.dans(.004f, .018f); v.a[10 + k] = h.dans(38, 75); contact(v, v.t, .0007f, .10f * F, .06f * F, .03f * F, 1500, 8000, .002f); }
void gouttePrepare(Voix& v, Commune& a) { charger(v.b, a.corps->tole, 10, 1, .5f, 5, 40); if (v.cle > 0) v.a[0] = v.h.dans(.3f, 2); else { const float F = v.force; v.force = 1; tomber(v, F); } }
void goutteRend(Voix& v, Commune&, float* m) {
    if (v.cle > 0 && !v.lache && v.t > v.a[0]) { tomber(v, 1); v.a[0] = v.t + v.h.dans(2.1f, 4.3f) * (v.h.u() < .2f ? 2.2f : 1); if (v.h.u() < .1f) v.a[0] = v.t + v.h.dans(.18f, .3f); }
    for (int k = 0; k < 2; ++k) if (v.a[6 + k] > 0) { for (int i = 0; i < BLOC; ++i) { const float s = v.t + float(i) * DT - v.a[8 + k]; if (s < 0) continue; const float e = std::exp(-s * v.a[10 + k]); m[i] += v.a[6 + k] * std::min(1.f, s * 2500) * e * onde(v.z[2 + k], v.a[4 + k] * (1 + 3.2f * s)) * .5f; } if (v.t - v.a[8 + k] > .4f) v.a[6 + k] = 0; }
    commun(v, m); if (v.cle == 0 && v.t > .9f) v.finie = true;
}

// Un vieux compresseur : le secteur, le piston un peu plus lent, la tôle. Quand il s'arrête, il se secoue, et le silence d'après s'entend.
void frigoPrepare(Voix& v, Commune& a) { charger(v.b, a.corps->tole, 14, 1, .5f, 3, 14); v.b.mode(196, 14, .5f); contact(v, 0, .005f, .8f, .1f, .05f, 100, 1500, .02f); Grippe& g = v.g[0]; g.la = true; g.id = 3; g.rang = 24.3f; g.irr = .25f; g.v = 1; g.corps = .06f; g.large = .003f; }
void frigoRend(Voix& v, Commune&, float* m) {
    const bool arret = v.lache; if (arret && !v.e[0]) { v.e[0] = 1; for (int i = 0; i < 6; ++i) contact(v, v.t + .02f + .105f * float(i) * (1 + .06f * float(i)), .009f, 1.5f * std::exp(-.42f * float(i)), .08f, .05f * std::exp(-.5f * float(i)), 90, 1400, .02f); Foule& f = v.fo[0]; f.la = true; f.t0 = v.t + .03f; f.dure = .8f; f.cadence = 34; f.f0 = 1900; f.f1 = 5200; f.tombe = .02f; f.amp = .14f; }   // les bouteilles dans la porte
    const float cible = arret ? 0 : doux(0, .7f, v.t); float &g = v.a[0]; const float g0 = g; g += (cible - g) * rampe(.09f); v.g[0].v = g; v.z[9] += (v.h.b() - v.z[9]) * .01f; const float bat = 1 + .22f * std::sin(PI2 * .31f * v.t) + 1.2f * v.z[9];
    static constexpr float R[7] = {48.6f, 100, 145.8f, 200, 300, 400, 500}, P[7] = {.20f, .34f, .12f, .22f, .13f, .06f, .035f}; v.f[0].note(410, .7f);
    for (int i = 0; i < BLOC; ++i) { const float k = entre(g0, g, float(i) / BLOC) * bat; float y = .10f * v.f[0].bande(v.h.b()); for (int j = 0; j < 7; ++j) y += P[j] * onde(v.z[j], R[j] * (.6f + .4f * g)); m[i] += .30f * k * y; }
    commun(v, m); if (arret && v.tl > 2.2f) v.finie = true;
}
// Un tube : le ballast à cent hertz, le gaz qui s'allume cent fois par seconde, et des hésitations.
void neonPrepare(Voix& v, Commune&) { v.b.mode(2350, 60, .4f); v.b.mode(3900, 80, .3f); v.b.mode(820, 60, .3f); float t = 0; const int n = 2 + int(v.h.u() * 4); for (int i = 0; i < n; ++i) { contact(v, t, .0004f, .35f, .10f, .04f, 1500, 9000, .002f); t += v.h.dans(.09f, .34f); } v.a[1] = t; v.a[2] = t + v.h.dans(3, 12); }
void neonRend(Voix& v, Commune&, float* m) {
    if (v.t > v.a[2]) { v.a[3] = v.t + v.h.dans(.03f, .16f); v.a[2] = v.t + (v.h.u() < .4f ? v.h.dans(.1f, .3f) : v.h.dans(3, 16)); contact(v, v.t, .0004f, .16f, .05f, .02f, 1500, 9000, .002f); }
    float eclair = 0; if (v.t < v.a[1]) eclair = v.h.u() < .3f ? .5f : v.a[0]; else eclair = v.t < v.a[3] ? .15f : 1;
    float& g = v.a[0]; const float g0 = g; g += (eclair - g) * rampe(.008f); v.f[0].note(1250, 1.2f); v.f[1].note(3300, 1.4f); v.f[2].note(6100, 1.2f); v.z[9] += (v.h.b() - v.z[9]) * .02f;
    for (int i = 0; i < BLOC; ++i) { const float s = onde(v.z[0], 50), c = std::fabs(s), arc = std::exp(-14 * c) * (1 + 1.5f * v.z[9]) , k = entre(g0, g, float(i) / BLOC), x = arc * (1 + .5f * v.h.b()); m[i] += k * (.10f * onde(v.z[1], 100) + .05f * onde(v.z[2], 200) + .04f * onde(v.z[3], 300) + .6f * v.f[0].bande(x) + .8f * v.f[1].bande(x) + .4f * v.f[2].bande(x)); }
    commun(v, m);
}
void disjoncteurPrepare(Voix& v, Commune& a) {
    const float F = std::clamp(v.force, .2f, 1.8f); auto& h = v.h; v.a[0] = F; v.force = 1; charger(v.b, a.corps->bakelite, 9, h.autour(.8f, .03f), .9f, 2, 45); charger(v.b, a.corps->tole, 9, h.autour(1, .02f), .55f, 2.5f, 18); charger(v.b, a.corps->ressort, 4, 1, .1f, 1, 22);
    contact(v, 0, .0022f, .4f * F, .14f * F, .05f * F, 500, 4500, .004f); contact(v, .026f, .0011f, 1.5f * F, .5f * F, .22f * F, 350, 8000, .006f); contact(v, .026f + h.dans(.007f, .012f), .001f, .6f * F, .25f * F, .10f * F, 900, 9000, .004f); contact(v, h.dans(.055f, .08f), .002f, .25f * F, .06f * F, .02f * F, 600, 5000, .004f);
}
void disjoncteurRend(Voix& v, Commune&, float* m) { const float g = .16f * v.a[0] * doux(.03f, .10f, v.t) * std::exp(-std::max(0.f, v.t - .1f) / .28f); for (int i = 0; i < BLOC; ++i) { const float s = onde(v.z[0], 100); m[i] += g * (s + .6f * onde(v.z[1], 200) + .5f * onde(v.z[2], 300) + .25f * onde(v.z[3], 600)); } commun(v, m); if (v.t > 2.4f) v.finie = true; }   // les fils prennent le courant
}  // namespace sm::scene
