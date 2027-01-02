#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

/// Une forme et ses versions simples, chacune à partir d'une distance. Chaque pose prend la sienne, mesurée de l'œil au point le plus proche de sa boîte.
struct Lointain {
    float bas[3], haut[3];                                         // la boîte de la forme entière, dans son repère
    std::vector<float> des;                                        // à partir d'où sert chaque version simple, en croissant
    std::vector<float> poses;                                      // huit nombres par pose : place, échelle, cosinus, sinus, rang, mobile
    std::vector<uint8_t> choix;                                    // la version de chaque pose
    std::vector<uint32_t> debut, combien;                          // où sont, après le tri, les poses de chaque version

    static constexpr float MARGE = 1.1f;                           // on simplifie un dixième plus loin qu'on ne revient : rien ne clignote à la limite

    float distance(size_t k, const double oeil[3]) const {
        const float* p = &poses[8 * k]; const double x = oeil[0] - p[0], y = oeil[1] - p[1], z = oeil[2] - p[2], e = p[3];
        const double la[3] = {(p[4] * x + p[5] * y) / e, (p[4] * y - p[5] * x) / e, z / e}; double s = 0;
        for (int i = 0; i < 3; ++i) { const double d = std::max({bas[i] - la[i], la[i] - haut[i], 0.}); s += d * d; }
        return float(std::sqrt(s) * e);
    }
    /// Vrai si une pose a changé de version. `choix` vide : première fois, sans marge.
    bool choisir(const double oeil[3]) {
        const size_t n = poses.size() / 8; const bool neuf = choix.size() != n; bool change = neuf; if (neuf) choix.assign(n, 0);
        for (size_t k = 0; k < n; ++k) {
            const float d = distance(k, oeil); uint8_t v = 0;
            for (size_t i = 0; i < des.size(); ++i) if (d > des[i] * (neuf || choix[k] > i ? 1.f : MARGE)) v = uint8_t(i + 1);
            change |= v != choix[k]; choix[k] = v;
        }
        return change;
    }
    /// Les poses rangées par version, dans `vers`.
    void trier(float* vers) {
        debut.assign(des.size() + 1, 0); combien.assign(des.size() + 1, 0); uint32_t ici = 0;
        for (size_t v = 0; v <= des.size(); ++v) { debut[v] = ici; for (size_t k = 0; k < choix.size(); ++k) if (choix[k] == v) std::memcpy(vers + 8 * ici++, &poses[8 * k], 32); combien[v] = ici - debut[v]; }
    }
};
