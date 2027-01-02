#pragma once
// Le relief hors d'atteinte, à plus de 300 m du milieu : seule l'image le lit. Des crêtes qui se croisent, des plateaux aux parois franches, de quoi découper chaque plan sur le suivant.
#include "Rafales.h"
#include <algorithm>
#include <cmath>
namespace ep {
// m de plus en (x, z) ; `route` : à combien de la route, m, elle garde son passage ; force : 1 pour la vallée, 0 rien.
inline float lointain(float x, float z, float route = 1e9f, int graine = 0, float force = 1) {
    const float r = std::max(std::fabs(x), std::fabs(z)); if (r <= 300 || force <= 0) return 0;
    auto doux = [](float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); };
    auto onde = [&](float e, int k) { return smOnde(x / e + 40.3f, z / e - 17.9f, k + 131 * graine); };
    const float a = x + 52 * onde(170, 121) + 26 * onde(74, 128), b = z + 52 * onde(170, 122) + 26 * onde(74, 129);
    auto arete = [&](float e, int k) { const float n = smOnde(a / e + 7.1f, b / e + 3.3f, k + 131 * graine); return 1.12f - std::sqrt(n * n + .0144f); };  // une crête usée, jamais une lame
    const float crete = .52f * arete(520, 123) + .32f * arete(230, 124) + .16f * arete(95, 125), loin = doux((r - 420) / 900);
    float h = (24 + 150 * loin) * std::pow(std::max(0.f, crete - .42f) / .58f, 1.7f);
    // Les plateaux : une marche haute tous les étages, dont la paroi tient en une case ou deux.
    const float p = 2.6f * doux(.5f + .85f * (.7f * onde(330, 126) + .3f * onde(120, 127))), e = std::floor(p), m = e + doux((p - e - .60f) / .16f);
    h += m * (15 + 24 * loin) * doux((r - 330) / 120);
    return force * h * doux((r - 300) / 170) * doux((route - 26) / 110);
}
}  // namespace ep
