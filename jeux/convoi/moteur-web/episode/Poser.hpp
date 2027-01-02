#pragma once
#include "Outils.hpp"
#include "Noyau.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <vector>

// Un objet lourd posé sur un sol qui n'est pas plat : comment il s'y tient, avant même d'y être.
namespace ep {
inline V3 vec(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
inline V3 tourne(const std::array<float, 4>& q, V3 c) { const V3 u{q[0], q[1], q[2]}, t = vec(u, c) * 2.f; return c + t * q[3] + vec(u, t); }
inline std::array<float, 4> compose(const std::array<float, 4>& b, const std::array<float, 4>& c) {
    return {b[3] * c[0] + b[0] * c[3] + b[1] * c[2] - b[2] * c[1], b[3] * c[1] - b[0] * c[2] + b[1] * c[3] + b[2] * c[0], b[3] * c[2] + b[0] * c[1] - b[1] * c[0] + b[2] * c[3], b[3] * c[3] - b[0] * c[0] - b[1] * c[1] - b[2] * c[2]};
}
struct Assise {
    std::vector<V3> dessous; V3 centre{}; float rayon = 0, enfonce = .03f;  // ce qui peut toucher, un point par case ; son centre de masse ; de là à son point le plus loin, à plat ; m, ce dont ses appuis entrent en terre, à eux tous
    explicit Assise(const sm::Actif& a) {
        float bas = 1e9f, haut = -1e9f; double m = 0; double c[3]{}; for (auto& x : a.morceaux) { m += x.masse; for (int k = 0; k < 3; ++k) c[k] += x.masse * x.centre[k]; for (V3 p : x.coque) bas = std::min(bas, p[1]), haut = std::max(haut, p[1]); }
        for (int k = 0; k < 3; ++k) centre[k] = float(c[k] / std::max(1e-9, m));
        for (auto& x : a.morceaux) for (V3 p : x.coque) rayon = std::max(rayon, std::hypot(p[0] - centre[0], p[2] - centre[2]));
        enfonce = std::clamp(.04f * (haut - bas), .002f, .03f); const float pas = std::clamp(rayon / 16, .004f, .04f);
        std::map<std::pair<int, int>, V3> l; for (auto& x : a.morceaux) for (V3 p : x.coque) {
            if (p[1] > bas + .5f) continue;
            auto [k, neuf] = l.try_emplace({int(std::floor(p[0] / pas)), int(std::floor(p[2] / pas))}, p); if (!neuf && p[1] < k->second[1]) k->second = p;
        }
        for (auto& [_, p] : l) dessous.push_back(p);
    }
    // Il s'enfonce d'un centimètre et bascule jusqu'à ce que ce qui le touche le porte de tous les côtés. Faux s'il devrait rouler plus loin pour ça.
    // why: descendu jusqu'à son premier point de contact, un rocher de trois tonnes et demie tenait endormi sur une pointe ; au premier souffle il basculait, et se fendait en retombant.
    bool asseoir(sm::Pose& q, const std::function<float(float, float)>& sol) const {
        const V3 ou = V3{q.p[0], q.p[1], q.p[2]} + tourne(q.q, centre); std::vector<V3> r(dessous.size()); std::vector<float> vide(dessous.size()); auto b = q.q; float y = ou[1], penche = 0; bool tient = false;
        for (int tour = 0; tour < 300 && !tient; ++tour) {
            float lo = 1e9f; for (size_t i = 0; i < r.size(); ++i) r[i] = tourne(b, dessous[i] - centre), vide[i] = r[i][1] - sol(ou[0] + r[i][0], ou[2] + r[i][2]), lo = std::min(lo, vide[i]);
            float haut = -lo, bas = haut - enfonce; for (int k = 0; k < 24; ++k) { const float m = .5f * (haut + bas); float s = 0; for (float x : vide) s += std::max(0.f, -(x + m)); (s > enfonce ? bas : haut) = m; } y = haut;
            float cx = 0, cz = 0, raide = .02f * rayon * rayon; for (size_t i = 0; i < r.size(); ++i) if (const float e = -(vide[i] + y); e > 0) cx -= r[i][2] * e, cz += r[i][0] * e, raide += r[i][0] * r[i][0] + r[i][2] * r[i][2];
            const float c = std::hypot(cx, cz); if (c < .015f * rayon * enfonce) { tient = true; break; }
            const float a = std::min(.02f, c / raide) * (tour < 100 ? 1 : .4f), n = std::sin(a / 2) / c; penche += a; if (penche > .9f) return false; b = compose({cx * n, 0, cz * n, std::cos(a / 2)}, b);
        }
        q.q = b; const V3 p = V3{ou[0], y, ou[2]} - tourne(b, centre); q.p = {p[0], p[1], p[2]}; return tient;
    }
};
}
