// La note d'une pièce : plaques et poutres libres, avec ce qui les amortit.
#include "Son.hpp"
#include <vector>
#include <algorithm>
#include <cmath>
namespace sm {
static constexpr float PI = 3.14159265f, IMPEDANCE = 413;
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
}  // namespace sm
