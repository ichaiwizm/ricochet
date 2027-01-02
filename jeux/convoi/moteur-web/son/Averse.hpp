#pragma once
// Le bruit du temps qu'il fait : la pluie, le sable qui file, et le tonnerre. Tout est fabriqué ici ; niveaux estimés, une grosse averse fait 60 à 65 dB dehors.
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace sm {
// Ce qui tombe partout autour : chaque oreille a son propre grain, sinon la pluie sonne au milieu de la tête.
struct Averse {
    struct Goutte { float re = 0, im = 0, c = 0, s = 0, g = 0, d = 0; };  // une goutte toute proche : une note brève, à gauche ou à droite
    float pluie = 0, sable = 0, voile[2][3] = {}, fond[2][2] = {}, sifflet[2][3] = {}; double t = 0; uint32_t h = 991; Goutte gouttes[24]; int k = 0;
    float un() { h = h * 1664525u + 1013904223u; return float(int32_t(h)) * 4.6566e-10f; }
    float zero() { return un() * .5f + .5f; }
    // `dT`, `dH` : le pas du monde et celui des hauteurs, s. `vent` : m/s.
    void rendre(float p, float s, float vent, float dT, float dH, int n, float* G, float* D) {
        pluie += (p - pluie) * .004f; sable += (s - sable) * .004f; if (pluie + sable < 1e-3f) { if (p + s <= 0) pluie = sable = 0; return; }
        auto pole = [&](float f) { return 1 - std::exp(-6.2831853f * std::min(f * dH, .45f)); }; t += double(n) * dT; const float T = float(std::fmod(t, 3600.));
        const float vague = .82f + .18f * std::sin(T * .71f) * std::sin(T * .23f + 1.3f), rafale = .55f + .45f * std::sin(T * 1.1f) * std::sin(T * .37f + 1);
        if (pluie > 1e-3f) {
            // Une bruine chuchote dans l'aigu ; une averse descend et se met à gronder.
            const float P = .030f * std::pow(pluie, .8f) * vague, l = pole(9500 - 3500 * pluie), m = pole(900 - 450 * pluie), b = pole(170), grave = .55f * pluie * pluie, e = 1.9f / std::sqrt(std::max(l, 1e-4f)), eb = 2.6f / std::sqrt(std::max(b, 1e-5f));
            for (int c = 0; c < 2; ++c) { auto *y = voile[c], *z = fond[c]; float* s_ = c ? D : G; for (int i = 0; i < n; ++i) { const float w = un(); y[0] += l * (w - y[0]); y[1] += l * (y[0] - y[1]); y[2] += m * (y[1] - y[2]); z[0] += b * (w - z[0]); z[1] += b * (z[0] - z[1]); s_[i] += P * (e * (y[1] - y[2]) + grave * eb * z[1]); } }
            for (float reste = (30 + 190 * pluie) * float(n) * dT; reste > zero(); reste -= 1) {
                auto& q = gouttes[k++ % 24]; const float f = 1300 * std::pow(4.5f, zero()), a = 6.2831853f * std::min(f * dH, .45f), d = std::exp(-dH / (.0016f + .0035f * zero())), x = zero(), cote = un();
                q = {0, P * (1.2f + 5 * x * x * x), d * std::cos(a), d * std::sin(a), .55f - .45f * cote, .55f + .45f * cote};
            }
            for (auto& q : gouttes) if (std::fabs(q.re) + std::fabs(q.im) > 1e-5f) for (int i = 0; i < n; ++i) { const float r = q.re * q.c - q.im * q.s; q.im = q.re * q.s + q.im * q.c; q.re = r; G[i] += r * q.g; D[i] += r * q.d; }
        }
        if (sable > 1e-3f) {  // des grains qui filent : un souffle sec, qui monte avec la rafale
            const float force = std::min(1.6f, .4f + vent / 14), P = .034f * sable * force * (.45f + .75f * rafale), l = pole(3600 + 2600 * rafale), b = pole(900 + 700 * rafale), e = 2.1f / std::sqrt(std::max(l, 1e-4f));
            for (int c = 0; c < 2; ++c) { auto* y = sifflet[c]; float* s_ = c ? D : G; for (int i = 0; i < n; ++i) { const float w = un(); y[0] += l * (w - y[0]); y[1] += l * (y[0] - y[1]); y[2] += b * (y[1] - y[2]); s_[i] += P * e * (y[1] - y[2]); } }
        }
    }
};
}  // namespace sm
