#pragma once
// Le dernier étage avant les haut-parleurs, commun à Scene.cpp et à SonsLieu.cpp.
#include <algorithm>
#include <cmath>
namespace sm::scene {
constexpr int AVANCE = 96;
constexpr float PLAFOND = .70f, SOUTENU = .16f;                       // crête la plus haute, -3,1 dB ; force moyenne sur un dixième de seconde, -16 dB
// Le dernier étage. Il voit deux millisecondes en avance : une crête est abaissée avant d'arriver, jamais écrêtée. Et ce qui reste fort est retenu, même sans crête.
struct Garde {
    float x[2][AVANCE] = {}, veut[AVANCE], tient[AVANCE]; double somme = AVANCE; float env = 1, long_ = 0; int k = 0;
    Garde() { std::fill(veut, veut + AVANCE, 1.f); std::fill(tient, tient + AVANCE, 1.f); }
    void passer(float& g, float& d) {
        const float e = .5f * (g * g + d * d); long_ += (e - long_) * (e > long_ ? 3.4e-4f : 5e-5f);          // six centièmes de seconde pour monter, quatre dixièmes pour redescendre
        const float fort = std::max(std::fabs(g), std::fabs(d)), v = std::min(std::min(1.f, PLAFOND / std::max(fort, 1e-6f)), SOUTENU / std::max(std::sqrt(long_), SOUTENU));
        veut[k] = v; float bas = v; if (env < 1 || v < 1) for (float w : veut) bas = std::min(bas, w);
        env = bas < env ? bas : env + (bas - env) * 1.4e-4f; if (env > .9999f && bas >= 1) env = 1;
        somme += double(env) - tient[k]; tient[k] = env; std::swap(g, x[0][k]); std::swap(d, x[1][k]);
        const int j = (k + 1) % AVANCE; g = x[0][j]; d = x[1][j]; k = j;                                       // l'échantillon le plus ancien, sous un gain qui l'a vu venir
        const float r = float(somme / AVANCE); g = std::clamp(g * r, -PLAFOND, PLAFOND); d = std::clamp(d * r, -PLAFOND, PLAFOND);
    }
};
}  // namespace sm::scene
