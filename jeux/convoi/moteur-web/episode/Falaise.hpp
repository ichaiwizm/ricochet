#pragma once
// Une falaise, de la même façon partout : des masses qui avancent et reculent, des corniches qui se perdent, un bord mangé, et au pied ce qui en est tombé.
#include "Relief.hpp"
#include <vector>

namespace ep {
struct Falaise {
    float h = 0;        // m au-dessus de la terre de devant
    float e = 0;        // m derrière la paroi ; négatif devant elle
    float couloir = 0;  // de 0 à 1 : là où elle recule, les pierres descendent
};
// d : m derrière la ligne qu'elle suit, négatif devant. H : sa hauteur. ampleur : 0, une paroi droite et rien au pied ; 1, tout.
inline Falaise falaise(float x, float z, float d, float H, uint32_t k, float ampleur = 1) {
    Falaise f; if (d < -26) { f.e = d; return f; }
    auto o = [&](float m, int i) { return smOnde(x / m + 3.7f * i, z / m - 6.1f * i, int(k) + i); };
    // Les masses : larges de 12 à 30 m, elles avancent ou reculent de plusieurs pas. Chacune a sa hauteur.
    float haut, masse; const float g = std::clamp(1.15f * o(29, 1) + .35f * o(12, 2), -1.f, 1.f), m = pans(x, z, 21, 5 + k, &masse), p = pans(x, z, 8.5f, 3 + k, &haut), q = pans(x, z, 3.4f, 4 + k);
    const float e = f.e = d + ampleur * (4.2f * g + 2.6f * m) + 1.9f * p * (.4f + .6f * ampleur) + .6f * q;
    f.couloir = ampleur * lisse(.5f - .95f * g + .7f * o(9.5f, 3));
    const float bord = 1 - lisse((e - 9) / 16);  // plus loin derrière, le plateau reste ce qu'il était
    const float T = H * (1 + bord * (.10f * o(37, 4) + .05f * o(8, 5))) + bord * (std::min(2.f, .16f * H) * masse + std::min(1.4f, .11f * H) * haut) - bord * std::min(2.6f, .2f * H) * lisse((-.18f - g) / .5f);
    // Trois ressauts, qui se confondent ici et s'écartent là : une corniche commence, porte de l'herbe, et se perd.
    const float r1 = .5f + 5.5f * lisse(.45f + 1.3f * o(26, 6)), r2 = .5f + 6 * lisse(.4f + 1.3f * o(19, 7)), use = 1.8f + 4.5f * lisse(.4f + 1.4f * o(14, 8)), a = .40f + .13f * o(17, 9);
    const float paroi = e > -.5f ? std::max(0.f, T) * (a * lisse((e + .2f) / 1.9f) + (.74f - a) * lisse((e - r1) / 2) + .26f * lisse((e - r1 - r2) / use)) : 0;
    // Le talus : un cône sous chaque couloir, presque rien entre deux. Raide contre la roche, il s'étale vers le pré.
    const float w = 3 + 6 * f.couloir, s = std::clamp((e + w) / w, 0.f, 1.25f), t = ampleur * w * (.10f + .32f * f.couloir) * std::pow(s, 1.55f) + .22f * o(3.1f, 10) * f.couloir * std::min(1.f, 2 * s) * (s < 1.2f);
    f.h = std::max({paroi, std::min(t, .8f * H), 0.f}); return f;
}

// Les blocs tombés : par groupes, sous les couloirs, le plus gros d'abord, les petits plus loin dans le pré.
struct Tombe { float x, z, taille, lacet; int rang; };  // taille : m ; rang : 0 pour le plus gros du groupe
template <class Champ> std::vector<Tombe> tombes(float demi, uint32_t g, Champ&& champ, int groupes = 40, float ecart = 24) {
    auto un = [&] { g = g * 747796405u + 2891336453u; const uint32_t w = ((g >> ((g >> 28) + 4)) ^ g) * 277803737u; return float(((w >> 22) ^ w) >> 8) / 16777216.f; };
    struct Pied { float x, z, c; }; std::vector<Pied> l; const int n = int(demi / 3.5f);
    for (int j = -n; j <= n; ++j) for (int i = -n; i <= n; ++i) { const float x = (i + un() - .5f) * 3.5f, z = (j + un() - .5f) * 3.5f; if (const Falaise f = champ(x, z); f.e > -4.5f && f.e < -1.8f && f.couloir > .45f) l.push_back({x, z, f.couloir + .25f * un()}); }
    std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.c > b.c; }); std::vector<Pied> pris; std::vector<Tombe> r;
    for (auto& c : l) {
        if (int(pris.size()) >= groupes) break; bool seul = true; for (auto& p : pris) seul = seul && std::hypot(p.x - c.x, p.z - c.z) > ecart; if (!seul) continue; pris.push_back(c);
        const float a = champ(c.x - 1.5f, c.z).e - champ(c.x + 1.5f, c.z).e, b = champ(c.x, c.z - 1.5f).e - champ(c.x, c.z + 1.5f).e, m = std::max(std::hypot(a, b), 1e-3f), X = a / m, Z = b / m, gros = 2.4f + 2.6f * un() * un();  // vers le pré
        r.push_back({c.x, c.z, gros, 6.28f * un(), 0}); const int k = 4 + int(5 * un());
        for (int i = 0; i < k; ++i) { const float t = gros * (i < 2 ? .42f + .22f * un() : .16f + .20f * un()), loin = .5f * (gros + t) * (.75f + .25f * un()) + (i < 2 ? .3f : 2.6f) * un(), v = (un() - .5f) * (i < 2 ? 4.2f : 2.6f), ca = std::cos(v), sa = std::sin(v); r.push_back({c.x + loin * (X * ca - Z * sa), c.z + loin * (Z * ca + X * sa), t, 6.28f * un(), i + 1}); }
    }
    return r;
}
}  // namespace ep
