#include "Matieres.hpp"
#include <algorithm>
#include <cmath>
namespace etabli::son {
namespace {
float borne(float x, float a, float b) { return std::min(std::max(x, a), b); }
/// Le creux et le ventre d'une lame libre aux deux bouts, 1 au bout. x : 0 à 1. n = 0 : elle se soulève d'un bloc.
float ventre(int n, float x) {
    if (n <= 0) return 1;
    const double b = n == 1 ? 4.7300407 : n == 2 ? 7.8532046 : (n + .5) * 3.14159265, s = (std::cosh(b) - std::cos(b)) / (std::sinh(b) - std::sin(b)), t = b * double(x < .5f ? x : 1 - x);
    return float(.5 * (std::cosh(t) + std::cos(t) - s * (std::sinh(t) + std::sin(t)))) * (x < .5f || n % 2 ? 1.f : -1.f);
}
float lame(int n, float l, float h, float c) {                       // flexion, puis cisaillement : une pièce trapue plie moins bien (Timoshenko)
    if (n <= 0) return 0; const float f = 1.028f * h / (l * l) * c * std::pow((float(n) + .5f) / 1.5f, 2.f), p = .55f * float(n + 1) * c / l; return 1 / std::sqrt(1 / (f * f) + 1 / (p * p));
}
/// Une plaque : elle plie en long, en travers et se tord. cl, cc : vitesse du son dans les deux sens. `perte` : matière et appuis.
void plaque(Corps& k, float L, float l, float h, float cl, float cc, float x, float z, float perte, float fort, int max, Hasard& r) {
    struct M { float f, g; }; M m[40]; int n = 0;
    for (int i = 0; i < 7; ++i) for (int j = 0; j < 4; ++j) {
        if (i + j < 1 || (i == 0 && j == 1) || n >= 40) continue;
        const float a = lame(i, L, h, cl), b = lame(j, l, h, cc), t = i && j ? .60f * h * std::sqrt(cl * cc) * float(i * j) / (L * l) : 0, f = std::sqrt(a * a + b * b + t * t);
        if (f < 60 || f > 15000) continue;
        m[n++] = {f, std::fabs(ventre(i, x) * ventre(j, z)) * (.25f + f / (f + 500)) / std::sqrt(1 + f / 2600)};  // trop grave pour sa taille, une planche pousse peu l'air
    }
    std::sort(m, m + n, [](const M& a, const M& b) { return a.g > b.g; });
    for (int i = 0; i < std::min(n, max); ++i) k.ajouter(m[i].f * r.entre(.996f, 1.004f), borne(2.2f / (m[i].f * (perte + 2.2e-6f * m[i].f)), .006f, 2.5f), fort * m[i].g * r.entre(.68f, 1.32f));
}
struct Relevee { float f, dure, fort; };                             // relevées dans de vraies prises par outils/etabli/essais/son_relever.py
#include "Relevees.inc"
void relevees(Corps& k, const Relevee* t, int n, float taille, float dure, float fort, float ou, int max, Hasard& r) {
    for (int i = 0; i < std::min(n, max); ++i) {                      // l'endroit touché éveille plus ou moins chaque note
        const float g = .35f + .65f * std::fabs(std::cos(1.7f * ou * float(i + 1) + .9f * float(i * i)));
        k.ajouter(t[i].f * taille * r.entre(.997f, 1.003f), t[i].dure * dure * r.entre(.9f, 1.1f), t[i].fort * fort * g * r.entre(.8f, 1.2f));
    }
}
}  // namespace

V3 chezLui(const Chose& c, V3 p) {
    const Q q = c.pose.q; const V3 v{p.x - c.pose.p.x, p.y - c.pose.p.y, p.z - c.pose.p.z}, u{-q.x, -q.y, -q.z};
    const V3 t{2 * (u.y * v.z - u.z * v.y), 2 * (u.z * v.x - u.x * v.z), 2 * (u.x * v.y - u.y * v.x)};
    return {v.x + q.w * t.x + u.y * t.z - u.z * t.y, v.y + q.w * t.y + u.z * t.x - u.x * t.z, v.z + q.w * t.z + u.x * t.y - u.y * t.x};
}

void corpsDe(Corps& k, const Chose& c, V3 p, float fort, float tenue, Hasard& r) {
    const V3 t = c.taille(); auto part = [](float x, float a, float b) { return borne((x - a) / std::max(b - a, 1e-4f), 0, 1); };
    const float x = part(p.x, c.bas.x, c.haut.x), z = part(p.z, c.bas.z, c.haut.z);
    float s[3] = {t.x, t.y, t.z}; std::sort(s, s + 3); const float L = std::max(s[2], .004f), l = std::max(s[1], .003f), h = std::max(s[0], .0008f);
    switch (c.nature) {
    case Nature::Marteau: corpsDuMarteau(k, fort, tenue, false, r); break;
    case Nature::Clou: plaque(k, L, .0036f, .0035f, 5050, 5050, .02f, .5f, .012f + .1f * tenue, fort * .5f, 6, r); break;     // un clou qui tombe
    case Nature::Planche: plaque(k, std::max(t.x, .02f), std::max(t.z, .02f), std::max(t.y, .004f), 5000, 1350, x, z, .055f + .15f * tenue, fort, 13, r); break;   // posée à plat, elle perd vite
    case Nature::Copeau: plaque(k, L, l, h, 5000, 1350, x, z, .035f, fort, 8, r); break;
    case Nature::Billot: {                                            // le bois debout : trapu, il répond d'un bloc
        const float f = 880 * .24f / std::max(std::max(t.x, t.z), .06f), bord = 2 * std::max(std::fabs(x - .5f), std::fabs(z - .5f));
        static constexpr float R[] = {.52f, 1, 1.46f, 1.93f, 2.71f, 3.4f, 4.6f}, G[] = {.35f, 1, .7f, .6f, .4f, .28f, .16f};
        for (int i = 0; i < 7; ++i) k.ajouter(f * R[i] * r.entre(.99f, 1.01f), borne(2.2f / (f * R[i] * .052f), .012f, .09f), fort * G[i] * (i % 2 ? .6f + .4f * bord : 1 - .45f * bord) * r.entre(.8f, 1.2f)); break; }
    case Nature::Etabli: corpsDeLEtabli(k, p, fort, 12, r); break;
    case Nature::Enclume: {                                           // les notes d'une vraie, remontées à sa taille ; le bout sonne plus que le centre
        const float bout = std::fabs(2 * x - 1); relevees(k, ENCLUME, int(std::size(ENCLUME)), borne(std::cbrt(5.5f / std::max(c.masse, .5f)), .5f, 1.6f), 1, fort * (.6f + .5f * bout), 3 * x + z, 18, r); break; }
    case Nature::Brique: relevees(k, BRIQUE, int(std::size(BRIQUE)), borne(.22f / L, .7f, 4), 1, fort, 2 * x + z, 10, r); break;
    case Nature::Gravat: plaque(k, L, l, h, 2900, 2900, x, z, .045f, fort, 6, r); break;
    case Nature::Bocal: relevees(k, BOCAL, int(std::size(BOCAL)), borne(.12f / L, .6f, 3), 1 - .8f * tenue, fort, p.y * 20, 12, r); break;
    case Nature::Tesson: plaque(k, L, l, std::min(h, .0035f), 5300, 5300, x, z, .0045f + .03f * tenue, fort, 8, r); break;
    case Nature::Boite: relevees(k, BOITE, int(std::size(BOITE)), borne(.11f / L, .6f, 3), 1 - .7f * tenue, fort, 2 * x + 3 * z, 16, r); break;
    default: plaque(k, L, l, h, 3500, 3000, x, z, .05f, fort, 8, r);
    }
}

void corpsDuMarteau(Corps& k, float fort, float tenue, bool parLeBois, Hasard& r) {
    // Les deux dents, la tête, puis le manche. Une main qui serre boit surtout le manche et le grave de la tête. Notes supposées d'après la taille : lames de 45 mm, bloc de 0,13 m.
    const float d = 1 / (1 + 7.f * tenue), fer = parLeBois ? .35f : 1.f, bois = parLeBois ? 1.f : .5f;
    static constexpr float F[] = {2480, 2710, 5230, 6890, 8840, 11900}, G[] = {.55f, .5f, .8f, .55f, .4f, .2f}, T[] = {.50f, .46f, .42f, .30f, .22f, .12f};
    for (int i = 0; i < 6; ++i) k.ajouter(F[i] * r.entre(.998f, 1.002f), T[i] * (i < 2 ? .12f + .88f * d : .25f + .75f * d), fort * fer * G[i] * r.entre(.75f, 1.25f));
    static constexpr float B[] = {236, 655, 1290, 2130}, H[] = {.5f, .8f, .55f, .3f};
    for (int i = 0; i < 4; ++i) k.ajouter(B[i] * r.entre(.99f, 1.01f) * (1 + .04f * tenue), borne(.13f * d * std::sqrt(650 / B[i]), .012f, .2f), fort * bois * H[i] * (1 - .45f * tenue) * r.entre(.8f, 1.2f));
}

void corpsDuClou(Corps& k, float sorti, float longueur, float fort, bool tordu, Hasard& r) {
    // La tige tenue par le bois : plus elle est courte, plus elle chante haut et moins longtemps.
    const float L = std::max(sorti, .001f) + .0015f, pris = borne(1 - sorti / std::max(longueur, .01f), 0, 1), libre = borne(sorti / .012f, 0, 1);
    static constexpr float B[] = {3.516f, 22.03f, 61.7f, 120.9f, 199.9f, 298.6f}, G[] = {1, .55f, .5f, .45f, .4f, .3f};
    for (int i = 0; i < 6; ++i) {
        float f = B[i] / 6.2831853f * 5170 * (.003f / 4) / (L * L); const float p = .42f * float(i + 1) * 5050 / L * .5f; f = 1 / std::sqrt(1 / (f * f) + 1 / (p * p)); if (tordu) f *= i & 1 ? .81f : .93f;
        if (f > 15500) break;
        k.ajouter(f * r.entre(.994f, 1.006f), borne(2.2f / (f * (.0140f + .009f * pris + (tordu ? .004f : 0))), .008f, .22f), fort * G[i] * libre * (.15f + 1.3f * pris) * r.entre(.75f, 1.25f));
    }
}

void corpsDeLEtabli(Corps& k, V3 p, float fort, int combien, Hasard& r) {    // 1,60 × 0,70 × 0,08 de chêne sur ses pieds
    plaque(k, 1.6f, .70f, .08f, 4000, 1900, borne(p.x / 1.6f + .5f, 0, 1), borne(p.z / .7f + .5f, 0, 1), .060f, fort, combien, r);
}

float contact(const Chose& a, const Chose& b, bool parLeBois, float v) {
    auto mou = [&](const Chose& c) {                                         // s, contre une tête d'acier à 3 m/s
        if (c.nature == Nature::Marteau) return parLeBois ? .0011f : .00010f;
        switch (c.matiere) { case Matiere::Acier: return c.nature == Nature::Clou ? .00016f : .00011f; case Matiere::Verre: return .00013f; case Matiere::TerreCuite: return .00014f; case Matiere::FerBlanc: return .00030f;
            case Matiere::Pin: return .00125f; case Matiere::Chene: return .00085f; case Matiere::Frene: return .0010f; default: return .0012f; }
    };
    const float leger = std::pow(borne(std::min(a.masse > 0 ? a.masse : 1, b.masse > 0 ? b.masse : 1) / .7f, .003f, 1.f), .3f);   // une petite pièce rebondit plus vite (Hertz)
    return borne(std::max(mou(a), mou(b)) * std::pow(borne(v, .05f, 12) / 3, -.2f) * leger, .00005f, .006f);
}
}  // namespace etabli::son
