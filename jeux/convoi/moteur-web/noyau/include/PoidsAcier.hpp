#pragma once
#include "Noyau.hpp"
#include <algorithm>
#include <cmath>

namespace sm {
// Cube aux arêtes adoucies, de dix kilos. La simulation le met à l'échelle
// de la masse choisie. Le format du sommet est celui des deux moteurs graphiques.
template<class Sommet> void formerPoids(Actif& a, std::vector<Sommet>& s, std::vector<uint32_t>& ind) {
    a.id = "poids"; a.nom = "Poids";
    sm::Matiere m; m.id = "acier"; m.nom = "Acier"; m.densite = 7800; m.resistance = 1.2e9f; m.rupture = 6e4f; m.metal = 1; m.teinte = {.42f, .44f, .47f}; m.rugosite = .34f; m.interieur = {.3f, .3f, .32f};
    a.matieres.push_back(m);
    const float c = .5f * std::cbrt(10 / 7800.f), ar = c * .13f; const int N = 14;
    for (int f = 0; f < 6; ++f) {
        uint32_t d = uint32_t(s.size()); int ax = f / 2; float sg = f & 1 ? 1 : -1;
        for (int j = 0; j <= N; ++j) for (int i = 0; i <= N; ++i) {
            // why: les points se serrent vers les arêtes, là où la forme tourne
            auto t = [&](int k) { float x = 2.f * k / N - 1; return copysignf(1 - powf(1 - fabsf(x), 1.8f), x); };
            sm::V3 p{}, q{}, n{}, x{}, u{};
            p[ax] = sg*c; p[(ax + 1) % 3] = t(i)*c; p[(ax + 2) % 3] = t(j)*c;
            for (int l = 0; l < 3; ++l) {
                q[l] = std::clamp(p[l], -c + ar, c - ar);
                n[l] = p[l] - q[l];
            }
            auto normaliser = [](sm::V3& v) {
                const float inverse = 1.f / std::sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
                for (auto& z : v) z *= inverse;
            };
            normaliser(n);
            const int axe = (ax + 1) % 3;
            u[axe] = 1;
            for (int l = 0; l < 3; ++l) {
                x[l] = q[l] + n[l]*ar;
                u[l] -= n[l]*n[axe];
            }
            normaliser(u);
            s.push_back({{x[0], x[1] + c, x[2]}, {n[0], n[1], n[2]}, {u[0], u[1], u[2], 1}, {float(i) / N, float(j) / N}});
        }
        for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) { uint32_t k = d + j * (N + 1) + i; for (uint32_t x : {k, k + 1, k + N + 1, k + 1, k + N + 2, k + N + 1}) ind.push_back(x); }
    }
    a.nombreSommets = uint32_t(s.size()); a.nombreIndices = uint32_t(ind.size());
    sm::Maillage g{0, a.nombreSommets, {{0, 0, a.nombreIndices}}};
    sm::Piece p; p.id = "poids"; p.nom = "Poids"; p.matiere = 0; p.ecart = {0, 0, 0}; p.enveloppe = false; p.niveaux = {g}; p.morceaux = {0};
    a.pieces.push_back(p);
    sm::Morceau b{0, 0, 10, {0, c, 0}, {}, g};
    for (int k = 0; k < 8; ++k) for (int x = 0; x < 3; ++x) { sm::V3 q; for (int i = 0; i < 3; ++i) q[i] = ((k >> i & 1) ? 1 : -1) * (i == x ? c : c - ar * .6f); q[1] += c; b.coque.push_back(q); }
    a.morceaux.push_back(b);
}
}
