#include "Vent.hpp"
#include <algorithm>

namespace sm {
using D2 = std::array<double, 2>;

const Vent::Etape* Vent::a(double t) const {
    const Etape* e = nullptr;
    for (auto& x : etapes_) if (x.t <= t || !e) e = &x;
    return e;
}
D2 Vent::allure(const Etape& e, double t) const { double k = std::clamp((t - e.t) / ETABLIT, 0., 1.); return {e.u0[0] + (e.u1[0] - e.u0[0]) * k, e.u0[1] + (e.u1[1] - e.u0[1]) * k}; }
D2 Vent::chemin(const Etape& e, double t) const {
    double s = std::max(0., t - e.t), m = std::min(s, ETABLIT); D2 r;
    for (int i = 0; i < 2; ++i) r[i] = e.chemin[i] + e.u0[i] * m + (e.u1[i] - e.u0[i]) * m * m / (2 * ETABLIT) + e.u1[i] * (s - m);
    return r;
}
void Vent::regler(double t, float force, float cap, float rafales) {
    Etape n{t, {0, 0}, {force * std::sin(cap * M_PI / 180), force * std::cos(cap * M_PI / 180)}, {0, 0}, 0, std::clamp(rafales, 0.f, 1.f)};
    if (force == 0) n.u1 = {0, 0};
    while (!etapes_.empty() && etapes_.back().t > t) etapes_.pop_back();
    if (auto* e = a(t)) { double k = std::clamp((t - e->t) / ETABLIT, 0., 1.); n.u0 = allure(*e, t); n.chemin = chemin(*e, t); n.r0 = e->r0 + (e->r1 - e->r0) * k; }
    else n.r0 = n.r1;
    etapes_.push_back(n);
}
void Vent::oublier() {
    if (etapes_.empty()) return;
    Etape e = etapes_.back(); e.t = -ETABLIT; e.u0 = e.u1; e.r0 = e.r1; e.chemin = {0, 0};
    etapes_ = {e};
}
std::array<float, 3> Vent::demande(double t) const { auto* e = a(t); return e ? std::array<float, 3>{float(e->u1[0]), float(e->u1[1]), float(e->r1)} : std::array<float, 3>{}; }
AirGPU Vent::air(double t) const {
    AirGPU r{0, 0, 0, herbe_, 0, 0, 0, 0};
    auto* e = a(t);
    if (!e) return r;
    double k = std::clamp((t - e->t) / ETABLIT, 0., 1.); auto u = allure(*e, t), c = chemin(*e, t);
    r.ux = float(u[0]); r.uz = float(u[1]); r.rafales = float(e->r0 + (e->r1 - e->r0) * k);
    // why: les rafales se répètent tous les 1024 carreaux ; le chemin est ramené dans ce tour pour garder sa précision
    double g = 1024 * SM_RAFALE, l = 1024 * smLongueurVague(herbe_), v = 1.8 * smProfil(herbe_, herbe_);  // les vagues vont 1,8 fois plus vite que l'air au ras de l'herbe (estimation)
    r.gx = float(std::fmod(c[0], g)); r.gz = float(std::fmod(c[1], g)); r.fx = float(std::fmod(c[0] * v, l)); r.fz = float(std::fmod(c[1] * v, l));
    return r;
}
// Près du sol et derrière un obstacle, l'écart type des tourbillons vaut un quart du vent moyen en long, un peu moins en travers et en hauteur (EN 1991-1-4, terrain II à III).
V3 Vent::tourbillonnant(V3 p, double t) const {
    AirGPU a = air(t); V3 r{0, 0, 0}; smVent(a, p[0], p[1], p[2], r[0], r[2]);
    const float u = std::hypot(r[0], r[2]); if (u <= 0) return r;
    for (auto [l, k] : {std::pair{1.6f, 1.f}, {.7f, .7f}}) {
        const float x = (p[0] - a.gx + .31f * p[1]) / l, z = (p[2] - a.gz + .83f * p[1]) / l;
        const int n = l > 1 ? 11 : 21; for (int i = 0; i < 3; ++i) r[i] += u * k * (i == 1 ? .55f : .6f) * smOnde(x, z, n + i);
    }
    return r;
}
}  // namespace sm
