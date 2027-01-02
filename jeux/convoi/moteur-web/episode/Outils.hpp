#pragma once
// Petits calculs communs à l'épisode. Le hasard sort d'une graine : la même graine, la même partie.
#include "Episode.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ep {
inline V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
inline float dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline float norme(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unite(V3 a) { const float n = norme(a); return n > 1e-6f ? a * (1 / n) : V3{1, 0, 0}; }
inline float long2(float x, float z) { return std::sqrt(x * x + z * z); }  // m ; std::hypot, qui se garde des nombres énormes, coûte bien plus
inline V3 plat(V3 a) { a[1] = 0; return a; }
inline float loin(V3 a, V3 b) { return norme(a - b); }
inline V3 droite(V3 d) { return {-d[2], 0, d[0]}; }  // à main droite de qui regarde vers d
inline V3 mele(V3 a, V3 b, float k) { return a + (b - a) * k; }
// Le point du segment le plus proche de p, de 0 à 1.
inline float proche(V3 a, V3 b, V3 p) { const V3 d = b - a; const float l = dot(d, d); return l > 0 ? std::clamp(dot(p - a, d) / l, 0.f, 1.f) : 0; }

// Une boîte posée au sol : son milieu, son axe long, demi-longueur, demi-largeur, de `bas` à `haut`.
struct Boite { V3 c, x; float a, b, haut, bas = 0; };
inline bool coupe(const Boite& k, V3 p, V3 q, float* ou = nullptr) {
    const V3 z = droite(k.x), dp = p - k.c, dq = q - k.c; const float u[3] = {dot(dp, k.x), p[1], dot(dp, z)}, v[3] = {dot(dq, k.x), q[1], dot(dq, z)}, lo[3] = {-k.a, k.bas, -k.b}, hi[3] = {k.a, k.haut, k.b};
    float t0 = 0, t1 = 1;
    for (int i = 0; i < 3; ++i) {
        const float d = v[i] - u[i]; if (std::fabs(d) < 1e-7f) { if (u[i] < lo[i] || u[i] > hi[i]) return false; continue; }
        float a = (lo[i] - u[i]) / d, b = (hi[i] - u[i]) / d; if (a > b) std::swap(a, b);
        t0 = std::max(t0, a); t1 = std::min(t1, b); if (t0 > t1) return false;
    }
    if (ou) *ou = t0; return true;
}
// Rien entre les deux : ni le décor, ni un véhicule.
inline bool degage(const Lieu& l, const std::vector<Vehicule*>& veh, V3 a, V3 b) { for (auto* v : veh) if (v->cache(a, b)) return false; return l.voit(a, b); }

struct Hasard {
    uint64_t s;
    explicit Hasard(uint64_t g = 1) : s(g * 0x9E3779B97F4A7C15ull + 0x1234567) {}
    uint64_t tire() { uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
    float un() { return float(tire() >> 40) / float(1 << 24); }  // de 0 à 1, 1 exclu
    float entre(float a, float b) { return a + (b - a) * un(); }
    float cloche() { float x = 0; for (int i = 0; i < 6; ++i) x += un(); return (x - 3) * 1.41421356f; }  // écart type 1, jamais au-delà de 4,2
};
}  // namespace ep
