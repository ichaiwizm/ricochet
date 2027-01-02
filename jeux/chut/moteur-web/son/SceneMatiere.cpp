// De quoi sont faits les bruits d'un lieu : des contacts, des accrocs, des grains, des glissements, et le corps qui répond.
#include "SceneCommun.hpp"
namespace sm::scene {
static Corps corps(int cle, float module, float densite, float perte, float L, float l, float h) {
    Vibrant v; v.cle = cle; v.module = module; v.densite = densite; v.perte = perte; v.taille = {L, l, h}; v.masse = densite * L * l * h;
    Corps c; c.n = modes(v, c.m, 16);
    // Une petite pièce brasse l'air sans le pousser : ses notes graves ne sortent pas.
    const float aire = 2 * (L * l + l * h + L * h);
    for (int i = 0; i < c.n; ++i) c.m[i].poids *= std::sqrt(rayonne(PI2 * c.m[i].f / 340 * std::sqrt(aire / (2 * PI2)), v));
    float fort = 1e-6f; for (int i = 0; i < c.n; ++i) fort = std::max(fort, c.m[i].poids);
    for (int i = 0; i < c.n; ++i) c.m[i].poids /= fort;
    return c;
}
Bibliotheque::Bibliotheque() {
    constexpr float CHENE = 1.2e10f, SAPIN = 1.05e10f, FER = 2e11f, LAITON = 1.1e11f;
    const float L[6] = {.78f, .95f, 1.18f, 1.36f, 1.62f, 2.05f};
    for (int i = 0; i < 6; ++i) planche[i] = corps(11 + i * 17, CHENE, 690, .018f, L[i], .09f + .007f * float(i % 3), .022f);
    dalle = corps(131, 6e10f, 2300, .012f, .20f, .20f, .009f);
    porte = corps(141, SAPIN, 520, .02f, 2.02f, .83f, .036f);
    panneau = corps(151, SAPIN, 520, .02f, .82f, .33f, .012f);
    pied = corps(161, CHENE, 690, .018f, .46f, .036f, .032f);
    assise = corps(171, CHENE, 690, .018f, .41f, .40f, .018f);
    poutre = corps(181, SAPIN, 520, .02f, 2.7f, .18f, .08f);
    tole = corps(191, FER, 7850, .006f, .62f, .48f, .0008f);
    levier = corps(201, LAITON, 8500, .004f, .115f, .018f, .009f);
    ressort = corps(211, FER, 7850, .004f, .075f, .010f, .0012f);
    cle[0] = corps(221, FER, 7850, .003f, .078f, .013f, .0032f); cle[1] = corps(227, FER, 7850, .003f, .052f, .016f, .0021f); cle[2] = corps(229, LAITON, 8500, .002f, .041f, .020f, .0018f);
    bakelite = corps(241, 7e9f, 1380, .025f, .21f, .055f, .006f);
    caisse = corps(251, SAPIN, 520, .02f, 1.35f, .32f, .014f);
    platre = corps(261, 3e9f, 1100, .03f, 1.2f, .6f, .025f);
    boitier = corps(271, 2.6e9f, 1050, .03f, .13f, .062f, .003f);
}

static void unCoup(Voix& v, Coup& c, float* exc, float* m) {
    const float debut = c.t - v.t;
    if (debut >= BLOC * DT) return;
    if (!c.parti) { c.parti = true; if (c.corps != 0) v.b.frappeA(c.ou); }
    const int i0 = std::max(0, int(debut * FE)), n = std::max(1, int(c.d * FE));
    float s = std::max(0.f, v.t + float(i0) * DT - c.t);
    if (s < c.d) {  // la force monte vite et retombe en s'écrasant : plus le contact est bref, plus il réveille d'aigus
        const float w = 3.57f / float(n);
        for (int i = i0; i < BLOC; ++i) { const float u = (v.t + float(i) * DT - c.t) / c.d; if (u >= 1) break; if (u < 0) continue; exc[i] += c.corps * w * (1 - std::exp(-u / .06f)) * (1 - u) * (1 - u); m[i] += c.clic * std::sin(PI2 * u) * (1 - std::cos(PI2 * u)) * .77f; }
    }
    if (c.bruit > 0) {
        const float l = pole(c.haut), h = pole(c.bas), k = c.bruit * 1.9f / std::sqrt(l), dm = std::exp(-DT / c.monte), dt = std::exp(-DT / c.tombe);
        float em = std::exp(-s / c.monte), et = std::exp(-s / c.tombe);
        for (int i = i0; i < BLOC; ++i) { c.z0 += l * (v.h.b() - c.z0); c.z1 += l * (c.z0 - c.z1); c.z2 += h * (c.z1 - c.z2); m[i] += k * (1 - em) * et * (c.z1 - c.z2); em *= dm; et *= dt; }
    }
    s = v.t + BLOC * DT - c.t;
    if (s > c.d && (c.bruit <= 0 || s > 9 * c.tombe + 3 * c.monte)) c.la = false;
}
static float releve(uint32_t id, float x) { const float e = std::floor(x), u = x - e; const uint32_t i = uint32_t(int32_t(e)); return entre(alea(id + i * 31), alea(id + i * 31 + 31), u * u * (3 - 2 * u)); }
static void unGrippe(Voix& v, Grippe& g, float* exc, float* m) {
    const float u0 = v.t - g.t0; if (u0 < 0) return;
    float cible = g.v;
    if (g.dure < 1e8f) { const float u = u0 / g.dure; if (u > 1.05f) { g.la = false; return; } cible = g.v * std::pow(std::max(0.f, std::sin(PI2 * .5f * std::min(u, 1.f))), .8f); }
    const float pas = (cible - g.vu) / BLOC, l = pole(.22f / g.large); float v_ = g.vu;
    for (int i = 0; i < BLOC; ++i) {
        v_ += pas; g.x += v_ * DT; g.tens += std::fabs(v_) * g.rang * DT;
        float imp = 0;
        if (g.tens >= g.seuil) {
            imp = std::pow(g.seuil, 1.3f) * (.45f + .55f * std::min(1.5f, std::fabs(v_))); g.tens = std::min(g.tens - g.seuil, 1.f);
            // Plus ça va vite, moins ça hésite : les accrocs deviennent une note.
            const float irr = g.irr / (1 + 2.2f * std::fabs(v_)); g.seuil = std::max(.12f, 1 + irr * 2 * (releve(g.id, g.x * 23) - .5f) + 1.3f * irr * v.h.b() * v.h.u());
        }
        g.p1 += l * (imp - g.p1); g.p2 += l * (g.p1 - g.p2);
        exc[i] += g.corps * g.p2; m[i] += g.clic * (g.p1 - g.p2);
    }
    g.vu = cible;
}
static void uneFoule(Voix& v, Foule& f, float* m) {
    const float u = v.t - f.t0; if (u < 0) return;
    float env = 1;
    if (f.dure < 1e8f) { if (u > f.dure + 12 * f.tombe) { f.la = false; return; } const float x = u / f.dure; env = x < 1 ? std::sqrt(std::min(1.f, 6 * x)) * (1 - x) : 0; }
    const float p = f.cadence * env * DT;
    for (int i = 0; i < BLOC; ++i) {
        if (p > 0 && v.h.u() < p) {
            const float fr = f.f0 * std::pow(f.f1 / f.f0, v.h.u()), a = PI2 * fr * DT, d = std::exp(-DT / (f.tombe * v.h.dans(.5f, 1.6f))); const int k = f.k = (f.k + 1) % Foule::G;
            f.c[k] = d * std::cos(a); f.s[k] = d * std::sin(a); f.re[k] += (v.h.u() < .5f ? -f.amp : f.amp) * std::pow(v.h.u(), f.rares);
        }
        float y = 0;
        for (int k = 0; k < Foule::G; ++k) { const float r = f.re[k] * f.c[k] - f.im[k] * f.s[k]; f.im[k] = f.re[k] * f.s[k] + f.im[k] * f.c[k]; f.re[k] = r; y += f.im[k]; }
        m[i] += y;
    }
    for (int k = 0; k < Foule::G; ++k) if (std::fabs(f.re[k]) + std::fabs(f.im[k]) < 1e-9f) f.re[k] = f.im[k] = 0;
}
static void unFrottis(Voix& v, Frottis& f, float* exc, float* m) {
    const float t = v.t - f.t0; if (t < 0) return;
    float env = 1, u = .5f;
    if (f.dure < 1e8f) { u = t / f.dure; if (u > 1.02f) { f.la = false; return; } env = doux(0, f.monte, u) * (1 - doux(.62f, 1, u)); }
    const float cible = f.amp * env, pas = (cible - f.vu) / BLOC, fr = entre(f.f0, f.f1, std::min(u, 1.f));
    f.a.note(fr, f.q); f.b.note(fr * 2.3f, f.q * 1.2f);
    float a = f.vu; const float lw = pole(3.2f * fr), kw = std::pow(lw, -.35f);
    for (int i = 0; i < BLOC; ++i) {
        a += pas; f.x += f.cadence * DT;
        const float r = 1 - f.relief + 2 * f.relief * ((i & 15) ? f.l : (f.l = releve(f.id, f.x))), w = kw * (f.w += lw * (v.h.b() - f.w)), y = a * r * (f.a.bande(w) + .32f * f.b.bande(w)) * 2.2f;
        m[i] += y; exc[i] += f.corps * y;
    }
    f.vu = cible;
}
void commun(Voix& v, float* m) {
    float exc[BLOC] = {};
    for (auto& c : v.c) if (c.la) unCoup(v, c, exc, m);
    for (auto& g : v.g) if (g.la) unGrippe(v, g, exc, m);
    for (auto& f : v.fo) if (f.la) uneFoule(v, f, m);
    for (auto& f : v.fr) if (f.la) unFrottis(v, f, exc, m);
    if (!v.b.n) return;
    // L'air n'entend pas la poussée mais ses changements : sous 350 Hz un corps qui recule lentement ne donne presque rien.
    const float h = pole(350); for (float& x : exc) { v.passe += h * (x - v.passe); x -= v.passe; }
    v.b.chanter(exc, m);
}
}  // namespace sm::scene
