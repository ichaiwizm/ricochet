#pragma once
// De quoi faire un relief : ce que la vallée et les lieux fabriqués ont en commun.
#include "Rafales.h"
#include <algorithm>
#include <cmath>

namespace ep {
inline float lisse(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
inline float bruit(float x, float z, int k) { return smOnde(x, z, k) * .55f + smOnde(x * 2.1f, z * 2.1f, k + 1) * .28f + smOnde(x * 4.3f, z * 4.3f, k + 2) * .17f; }
// Une paroi cassée en grands pans : chaque pan avance ou recule d'un bloc, un peu de travers, et finit net contre son voisin. De -1 à 1 ; `m` : la largeur d'un pan. `haut` : de combien il dépasse ses voisins, de -1 à 1.
inline float pans(float x, float z, float m, uint32_t k, float* haut = nullptr) {
    const float p = x / m, q = z / m; const int i = int(std::floor(p)), j = int(std::floor(q)); float d2 = 1e9f, r = 0;
    for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) {
        uint32_t h = uint32_t(i + a) * 374761393u + uint32_t(j + b) * 668265263u + k * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; auto t = [&](int s) { return float(h >> s & 255u) / 127.5f - 1; };
        const float e = p - i - a - .5f - .4f * t(0), f = q - j - b - .5f - .4f * t(8), d = e * e + f * f; if (d < d2) d2 = d, r = .75f * t(16) + .8f * (e * t(4) + f * t(20)), haut ? void(*haut = t(24)) : void();
    }
    return std::clamp(r, -1.f, 1.f);
}
float reliefVallee(float x, float z);  // la terre de la vallée du convoi, m
}  // namespace ep
