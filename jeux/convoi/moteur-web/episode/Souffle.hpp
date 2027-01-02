#pragma once
// Ce qu'une explosion fait à un corps, le même calcul pour un soldat et pour le joueur : à quelle distance, à découvert, c'est comme s'il s'était tenu d'une roquette.
#include "Outils.hpp"
#include "Noyau.hpp"
#include "Decor.hpp"
#include <span>

namespace ep {
constexpr float ROQUETTE = 3e6f, TUE = 3, RENVERSE = 5, SECOUE = 8;  // J ; m, à découvert, d'une roquette : ses éclats et son souffle ; une autre charge, comme la racine cubique de son énergie
constexpr float CACHE = 1e9f;                                        // tout son corps est à l'abri
inline float portee(float energie) { return std::cbrt(energie / ROQUETTE); }
// `corps` : des points de son corps. Ce qui est entre l'éclat et eux l'en protège, d'autant plus qu'il en cache davantage ; `lui`, `arme` : les exemplaires qui ne le cachent pas, -1 s'il n'en a pas.
inline float ressenti(const sm::Simulation& s, V3 p, float energie, std::span<const V3> corps, int lui = -1, int arme = -1) {
    float pres = CACHE; int vus = 0; std::vector<sm::Simulation::Contact> entre;
    for (const V3 c : corps) {
        const V3 d = c - p; const float l = norme(d); pres = std::min(pres, l); if (l < .5f) { ++vus; continue; }
        const V3 o = p + d * (.25f / l) + V3{0, .05f, 0}; s.contacts(o, c, .02f, 4, entre);  // un peu devant ce qu'elle a touché
        vus += std::none_of(entre.begin(), entre.end(), [&](auto& x) { return x.exemplaire < 0 || (x.exemplaire != lui && x.exemplaire != arme); }) && (!s.decor() || s.decor()->voit(o, c));
    }
    return vus ? pres * float(corps.size()) / (portee(energie) * float(vus)) : CACHE;
}
}  // namespace ep
