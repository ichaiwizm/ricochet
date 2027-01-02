// Le feu et les objets autour d'un point, dans le monde et à l'heure demandée : ce que le gaz lit pour rejouer ses pas.
#include "Feu.hpp"

namespace sm {
static V3 tourner(const Pose& a, V3 v) {
    const V3 u{a.q[0], a.q[1], a.q[2]}, t{2 * (u[1] * v[2] - u[2] * v[1]), 2 * (u[2] * v[0] - u[0] * v[2]), 2 * (u[0] * v[1] - u[1] * v[0])};
    return {v[0] + a.q[3] * t[0] + u[1] * t[2] - u[2] * t[1], v[1] + a.q[3] * t[1] + u[2] * t[0] - u[0] * t[2], v[2] + a.q[3] * t[2] + u[0] * t[1] - u[1] * t[0]};
}
static V3 placer(const Pose& a, V3 v) { const V3 r = tourner(a, v); return {r[0] + a.p[0], r[1] + a.p[1], r[2] + a.p[2]}; }

void Simulation::flammes(double t, std::vector<FlammeBrulis>& l, bool herbe) const {
    const size_t avant = l.size(); feu_->brulis().flammes(t, l, herbe); int dernier = -1; bool la = false; Pose a; size_t garde = avant;
    for (size_t i = avant; i < l.size(); ++i) { auto f = l[i]; if (f.grain >= 0) { if (f.grain != dernier) { dernier = f.grain; if ((la = present(f.grain, t))) a = pose(f.grain, t); } if (!la) continue; f.p = placer(a, f.p); f.n = tourner(a, f.n); } l[garde++] = f; }
    l.resize(garde);
}
void Simulation::autour(V3 p, float rayon, double t, std::vector<Boite>& l, const std::vector<int>* parmi) const {
    const int n = parmi ? int(parmi->size()) : int(grains_.size());
    for (int i = 0; i < n; ++i) { const int g = parmi ? (*parmi)[i] : i; if (g < 0 || g >= int(grains_.size())) continue; auto* c = feu_->brulis().corps(g); if (!c || !present(g, t)) continue; const Pose a = pose(g, t); Boite b{g, placer(a, c->centre), {}, c->demi}; const float r = rayon + std::hypot(c->demi[0], c->demi[1], c->demi[2]);
        const V3 e{b.centre[0] - p[0], b.centre[1] - p[1], b.centre[2] - p[2]}; if (e[0] * e[0] + e[1] * e[1] + e[2] * e[2] > r * r) continue; for (int k = 0; k < 3; ++k) b.axes[k] = tourner(a, c->axes[k]); l.push_back(b); }
}
}  // namespace sm
