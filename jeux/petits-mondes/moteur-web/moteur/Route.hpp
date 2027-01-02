#pragma once
// Le trajet d'un objet qui traverse un lieu, en boucle : un train, une mouette. Mètres, secondes, degrés. Rien d'Apple.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
struct Route {
    struct Cle { float t, x, y, z, cap; };
    std::string objet; std::vector<Cle> pas;
    /// Combien de fois il a fait son trajet : la partie entière compte les tours, le reste dit où il en est.
    double tours(double t) const { const double d = pas.empty() ? 0 : double(pas.back().t) - pas.front().t; return d > 0 ? (t - pas.front().t) / d : 0; }
    /// Le cap tourne par le plus court : de 175° à -175°, dix degrés et non un tour.
    Cle a(double t) const {
        const double n = tours(t); const float u = pas.front().t + float(n - std::floor(n)) * (pas.back().t - pas.front().t);
        size_t j = 1; while (j + 1 < pas.size() && pas[j].t < u) ++j;
        const Cle &p = pas[std::min(j, pas.size() - 1) - (pas.size() > 1)], &q = pas[std::min(j, pas.size() - 1)]; const float k = q.t > p.t ? std::clamp((u - p.t) / (q.t - p.t), 0.f, 1.f) : 0;
        return {u, p.x + (q.x - p.x) * k, p.y + (q.y - p.y) * k, p.z + (q.z - p.z) * k, p.cap + std::remainder(q.cap - p.cap, 360.f) * k};
    }
};
