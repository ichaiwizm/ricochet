// La physique du son : la note d'une pièce, la durée d'un choc, le souffle, le claquement d'une balle, ce qu'un mur laisse passer.
#include "Son.hpp"
#include <vector>
#include <algorithm>
#include <cmath>
namespace sm {
static constexpr float PI = 3.14159265f, P0 = 101325, IMPEDANCE = 413;
float vitesseDuSon(float t) { return 331.3f * std::sqrt(1 + t / 273.15f); }
static float alea(uint32_t h) { h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16; return float(h & 0xffffff) / float(0x1000000); }

// Ce qu'une surface qui plie donne à l'air : presque rien tant que le son est plus long qu'elle, car elle pousse d'un côté ce qu'elle tire de l'autre.
float rayonne(float k, const Vibrant& v) { float x = k * k * k * k * (v.taille[2] > .5f * v.taille[0] ? k * k : 1); return x / (1 + x); }

// Une pièce libre vibre en flexion dans ses deux largeurs, en torsion et en longueur (poutre et plaque libres aux bords).
int modes(const Vibrant& v, Mode* s, int max) {
    const float L = v.taille[0], l = v.taille[1], h = std::max(v.taille[2], 1e-4f);
    if (v.cle == -1 || L <= 0 || v.masse <= 0) return 0;
    const float c = std::sqrt(v.module / v.densite), haut = 18000;
    static const float FLEXION[] = {1, 2.757f, 5.404f, 8.933f, 13.34f, 18.64f, 24.81f, 31.87f};
    std::vector<Mode> t;
    auto poser = [&](float f, float plafond, float poids) {
        f = 1 / (1 / f + 1 / plafond);  // une pièce trapue plie moins bien qu'une longue : elle cisaille (Timoshenko)
        if (f > 20 && f < haut) t.push_back({f, 0, poids});
    };
    for (int n = 0; n < 8; ++n) {
        float onde = (n + 1.5f) / 2;  // demi-longueurs d'onde dans la pièce
        poser(1.028f * h / (L * L) * c * FLEXION[n], 1.1f * onde * c / L, 1);
        if (l > 1.15f * h) poser(1.028f * l / (L * L) * c * FLEXION[n], 1.1f * onde * c / L, .5f);
        if (l > 2 * h) poser(1.028f * h / (l * l) * c * FLEXION[n], 1.1f * onde * c / l, .7f);
        if (l > 1.15f * h) poser((n + 1) * .62f * c / (2 * L) * std::min(1.f, 2 * h / l), 1.9f * c * (n + 1) / h, .6f * (1 - h / l));  // se tordre ne pousse l'air que si la pièce est plate
        poser((n + 1) * c / (2 * L), 1e9f, .25f);
    }
    std::sort(t.begin(), t.end(), [](auto& a, auto& b) { return a.f < b.f; });
    int n = 0; float avant = 0;
    const float aire = 2 * (L * l + l * h + L * h);
    for (auto& m : t) {
        if (n == max) break;
        if (m.f < avant * 1.03f) continue;
        avant = m.f;
        uint32_t g = uint32_t(v.cle + 7) * 7919u + uint32_t(n) * 104729u;
        m.f *= 1 + .03f * (alea(g) - .5f);  // deux briques n'ont jamais tout à fait la même note
        m.poids *= .35f + .65f * alea(g + 1);
        // Ce qui l'éteint : la matière, ce qui la touche, le reste de l'objet auquel elle tient, l'air qu'elle remue.
        float eta = v.perte + .005f + .05f * v.tenue, k = 2 * PI * m.f / 340 * std::sqrt(aire / (4 * PI)), ray = rayonne(k, v);
        m.amorti = PI * m.f * eta + IMPEDANCE * ray * aire / (2 * v.masse);
        s[n++] = m;
    }
    return n;
}

float dureeChoc(const Bruit& b) {
    if (b.duree > 0) return b.duree;
    float E = 1 / (.91f / b.a.rigidite + .91f / b.b.rigidite), R = std::max(b.longueur, 5e-4f), v = std::max(b.vitesse, .02f);
    return std::clamp(2.87f * std::pow(b.masse * b.masse / (R * E * E * v), .2f), 5e-6f, .05f);
}

// Sadovsky, onde de choc à l'air libre ; loin, elle redevient un son.
float surpression(float J, float r) {
    float z = std::max(r, .05f) / std::cbrt(std::max(J, 1e-3f) / 4.6e6f);
    return std::min(1e6f * (.084f / z + .27f / (z * z) + .7f / (z * z * z)), 3e6f);
}

float airAbsorbe(float f, float r) { return std::exp(-.1151f * .0048f * std::pow(f / 1000, 1.5f) * r); }  // ISO 9613-1 à 15 °C et 50 %, courbe approchée

float masque(const Obstacle& o, float f, float c) {
    if (!o.la) return 1;
    float a = std::pow(10.f, -std::max(0.f, 20 * std::log10(std::max(f * o.surfacique, 1.f)) - 47) / 10);  // à travers : loi de masse
    float n = 2 * o.detour * f / c, d = std::pow(10.f, -std::min(24.f, 10 * std::log10(3 + 20 * n)) / 10);    // par le bord : Maekawa
    return std::sqrt(std::min(1.f, a + d));
}

Claquement claquement(const Bruit& b, const Tir& t, V3 q, float c) {
    Claquement r;
    double mieux = 1e18; float v = 0;
    auto loin = [&](V3 p) { return std::hypot(double(p[0] - q[0]), double(p[1] - q[1]), double(p[2] - q[2])); };
    bool bord = true;
    for (size_t i = 0; i < t.trajet.size(); ++i) {
        auto& s = t.trajet[i];
        if (s.v <= c) break;
        auto a = [&](double k) { V3 p; for (int j = 0; j < 3; ++j) p[j] = float(s.p0[j] + (s.p1[j] - s.p0[j]) * k); return p; };
        auto h = [&](double k) { return s.t0 + (s.t1 - s.t0) * k + loin(a(k)) / c; };
        double x = 0, y = 1;
        for (int n = 0; n < 60; ++n) { double u = x + (y - x) / 3, w = y - (y - x) / 3; (h(u) < h(w) ? y : x) = h(u) < h(w) ? w : u; }
        double k = .5 * (x + y);
        if (h(k) < mieux - 1e-9) { mieux = h(k); r.p = a(k); v = s.v; bord = (i == 0 && k < 1e-4) || (k > 1 - 1e-4 && (i + 1 == t.trajet.size() || t.trajet[i + 1].v <= c)); }
    }
    // why: derrière le tireur ou au-delà de l'arrêt, le cône ne passe jamais sur l'oreille
    if (mieux > 1e17 || bord) return r;
    auto& s = t.trajet.front();
    V3 d{}; float n = 0; for (int j = 0; j < 3; ++j) { d[j] = s.p1[j] - s.p0[j]; n += d[j] * d[j]; } n = std::sqrt(n);
    float le = 0; for (int j = 0; j < 3; ++j) le += (q[j] - s.p0[j]) * d[j] / n;
    float x = 0; for (int j = 0; j < 3; ++j) x += std::pow(q[j] - s.p0[j] - d[j] / n * le, 2.f);
    x = std::max(std::sqrt(x), .05f);
    float M = v / c, m = M * M - 1;
    r.la = true; r.t = mieux; r.passage = x;
    r.pression = .53f * P0 * std::pow(m, .125f) * b.calibre / (std::pow(x, .75f) * std::pow(b.longueur, .25f));                          // Whitham
    r.duree = 1.82f * M * b.calibre * std::pow(x, .25f) / (c * std::pow(m, .375f) * std::pow(b.longueur, .25f));
    return r;
}
}  // namespace sm
