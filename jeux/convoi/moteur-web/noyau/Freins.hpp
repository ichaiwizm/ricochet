#pragma once
// Interne au cœur : ce qui fait perdre sa rotation à un objet, l'air et l'appui. Jamais plus que ce qu'il a : aucun ne peut lui en donner.
#include <Jolt/Jolt.h>
#include <Jolt/Math/Mat44.h>
#include <Jolt/Physics/Body/BodyID.h>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

namespace sm {
// Ce qui touche pendant un pas. mou : souplesse des deux matières, 1/Pa ; perte : part de l'énergie d'écrasement qui ne revient pas.
struct Touche { JPH::BodyID corps; JPH::Vec3 n; float mou, perte, frottement; };

// Un seul appui par objet, le plus souple : celui qui s'écrase le plus porte le plus large.
inline void garderUn(std::vector<Touche>& l) {
    std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.corps != b.corps ? a.corps < b.corps : a.mou != b.mou ? a.mou > b.mou : a.n.GetY() * a.n.GetY() != b.n.GetY() * b.n.GetY() ? a.n.GetY() * a.n.GetY() > b.n.GetY() * b.n.GetY()
        : std::tuple(a.n.GetX(), a.n.GetZ(), a.perte, a.frottement) < std::tuple(b.n.GetX(), b.n.GetZ(), b.perte, b.frottement); });  // jamais d'égalité : plusieurs fils les ont notés
    l.erase(std::unique(l.begin(), l.end(), [](auto& a, auto& b) { return a.corps == b.corps; }), l.end());
}

// L'air contre ce qui tourne : chaque face pousse l'air devant elle, d'autant plus vite qu'elle est loin de l'axe.
// La forme est celle de la boîte de même masse et de mêmes inerties ; ronde autour de l'axe, elle ne brasse rien.
inline JPH::Vec3 tournerDansLAir(JPH::Mat44Arg axes, JPH::Vec3Arg inverse, float im, JPH::Vec3Arg w, float dt) {
    const JPH::Vec3 I = JPH::Vec3::sReplicate(im) / JPH::Vec3::sMax(inverse, JPH::Vec3::sReplicate(1e-20f));  // inertie par kilo, m2
    float h[3], u[3]; JPH::Vec3 l = axes.Multiply3x3Transposed(w);
    for (int i = 0; i < 3; ++i) h[i] = std::sqrt(std::max(0.f, 1.5f * (I[(i + 1) % 3] + I[(i + 2) % 3] - I[i])));  // demi-côtés
    for (int i = 0; i < 3; ++i) {
        float a = h[(i + 1) % 3], b = h[(i + 2) % 3], couple = .5f * 1.2f * 1.2f * h[i] * std::fabs(a * a * a * a - b * b * b * b);  // 1,2 : traînée d'une plaque de face
        u[i] = l[i] / (1 + couple * std::fabs(l[i]) * inverse[i] * dt);
    }
    return axes.Multiply3x3(JPH::Vec3(u[0], u[1], u[2]));
}

// L'appui contre ce qui tourne : l'objet s'écrase un peu sous son poids, sur une tache ronde (Hertz).
// Rouler l'écrase sans cesse ailleurs ; pivoter sur place y frotte.
inline JPH::Vec3 tournerSurAppui(const Touche& a, JPH::Mat44Arg inverse, float im, float r, float g, JPH::Vec3 w, float dt) {
    r = std::max(r, .001f);
    const float poids = g / im, tache = std::cbrt(.56f * poids * r * a.mou);
    auto retenir = [&](JPH::Vec3Arg part, float couple) {
        float l = part.Length(); if (l < 1e-6f) return;
        JPH::Vec3 d = part / l, k = inverse.Multiply3x3(d);
        w -= k * std::min(couple * dt, l / std::max(d.Dot(k), 1e-20f));
    };
    JPH::Vec3 pivot = a.n * a.n.Dot(w);
    // Rouler : calé sur la résistance mesurée sur des pommes, 1,7 à 3,2 % du poids.
    retenir(w - pivot, .5f * a.perte * tache * poids);
    retenir(a.n * a.n.Dot(w), .59f * a.frottement * tache * poids);  // 3 pi / 16 : frottement d'une tache de Hertz qui pivote
    return w;
}
}  // namespace sm
