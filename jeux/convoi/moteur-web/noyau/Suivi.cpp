#include "Suivi.hpp"
#include <algorithm>
#include <cmath>
#include <map>
namespace sm {
namespace {
V3 plus(V3 a, V3 b, float k = 1) { return {a[0] + k * b[0], a[1] + k * b[1], a[2] + k * b[2]}; }
float norme(V3 a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
V3 tourner(const Pose& p, V3 c) {
    V3 q{p.q[0], p.q[1], p.q[2]}; float w = p.q[3];
    auto croix = [](V3 a, V3 b) { return V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
    V3 t = croix(q, c); t = plus(t, t);
    return plus(plus(plus(c, t, w), croix(q, t)), p.p);
}
}  // namespace

void Suivi::viser(const Simulation& s, int e) {
    if (e >= int(s.exemplaires().size())) e = -1;
    if (e == ex_) return;
    ex_ = e; suite_.clear(); vu_ = false; bouts_ = -1; rayon_ = 0;
    if (e >= 0) relever(s);
}

// Le plus gros bout, relu quand le nombre de bouts change : tant qu'il porte l'essentiel, c'est lui qu'on suit.
void Suivi::relever(const Simulation& s) {
    int n = s.groupes(ex_), a = s.absents(); size_t l = s.grains().size();
    if (!suite_.empty() && s.tete() < suite_.back().t - 2e-6) { suite_.clear(); bouts_ = -1; }
    if (n == bouts_ && a == absents_ && l == grains_) return;
    bouts_ = n; absents_ = a; grains_ = l;
    std::map<int, float> m; float tout = 0, gros = 0; int c = -1;
    auto& G = s.grains();
    for (size_t g = 0; g < l; ++g) if (G[g].exemplaire == ex_ && s.corps(int(g)) >= 0) { float& x = m[s.corps(int(g))]; x += G[g].masse; tout += G[g].masse; if (x > gros) { gros = x; c = s.corps(int(g)); } }
    // Un personnage est fait de segments articulés, aucun ne porte la moitié de sa masse : on suit son bassin.
    const int racine = s.exemplaires()[ex_].premierGrain; const bool vivant = G[racine].segment();
    if (vivant) c = s.corps(racine);
    bool perdu = c < 0 || (!vivant && gros < .5f * tout);
    // why: le calcul devance un peu l'image ; la casse a eu lieu juste après l'image d'avant
    Etat e{std::min(s.tete(), vue_ + 1e-6), -1, {}, perdu, {}};
    if (perdu && !suite_.empty()) {
        if (suite_.back().perdu) return;
        // why: ses éclats partent dans tous les sens ; seule la place d'avant la casse dit où c'est arrivé
        e.lieu = p_; e.grain = suite_.back().grain; e.centre = suite_.back().centre;
    } else if (c >= 0) {
        V3 q{}; float w = 0;
        for (int g : s.membres(c)) { e.grain = g; q = plus(q, G[g].centre, G[g].masse); w += G[g].masse; }
        e.centre = {q[0] / w, q[1] / w, q[2] / w};
        float r = 0; auto& X = s.exemplaires()[ex_];
        for (int g : s.membres(c)) { float t = std::cbrt(G[g].volume) * .9f; r = std::max(r, norme(plus(G[g].centre, e.centre, -1)) + t); }
        rayon_ = vivant ? X.rayon : std::min(r, 1.1f * std::max(X.rayon, .01f));
        e.lieu = tourner(s.pose(e.grain), e.centre);
    } else e.lieu = p_;
    if (suite_.empty()) e.t = -1;
    suite_.push_back(e);
}
const Suivi::Etat* Suivi::a(double t) const {
    const Etat* r = suite_.empty() ? nullptr : &suite_[0];
    for (auto& e : suite_) if (e.t <= t + 1e-9) r = &e;
    return r;
}
bool Suivi::perdu(const Simulation& s) const { auto* e = a(s.vue()); return e && e->perdu; }
V3 Suivi::centre(const Simulation& s) const {
    auto* e = a(s.vue());
    if (!e) return p_;
    return e->perdu || e->grain < 0 || !s.present(e->grain) ? e->lieu : tourner(s.pose(e->grain), e->centre);
}

float Suivi::recul(const Simulation& s, V3 n, float largeur, float hauteur, float part) const {
    auto fois = [](V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    auto* e = a(s.vue()); if (!e || e->grain < 0 || !s.present(e->grain)) return 0;
    V3 d{n[2], 0, -n[0]}; float k = std::max(norme(d), 1e-4f); d = plus({}, d, 1 / k); V3 h{n[1] * d[2] - n[2] * d[1], n[2] * d[0] - n[0] * d[2], n[0] * d[1] - n[1] * d[0]};
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, z1 = 0; const V3 c = centre(s); auto& G = s.grains();
    for (size_t g = 0; g < G.size(); ++g) if (G[g].exemplaire == ex_ && s.present(int(g))) {
        const V3 q = plus(tourner(s.pose(int(g)), G[g].centre), c, -1); const float t = .5f * std::cbrt(G[g].volume), x = fois(q, d), y = fois(q, h);
        if (norme(q) > rayon_ * 1.5f) continue;  // un bout parti au loin ne compte plus
        x0 = std::min(x0, x - t); x1 = std::max(x1, x + t); y0 = std::min(y0, y - t); y1 = std::max(y1, y + t); z1 = std::max(z1, fois(q, n));
    }
    return x1 < x0 ? 0 : std::max({x1, -x0, 0.f}) / (part * largeur) > std::max({y1, -y0, 0.f}) / (part * hauteur) ? std::max(x1, -x0) / (part * largeur) + .5f * z1 : std::max(y1, -y0) / (part * hauteur) + .5f * z1;
}

V3 Suivi::sauter(const Simulation& s) {
    if (ex_ < 0) return {};
    relever(s);
    V3 p = centre(s), d = vu_ ? plus(p, p_, -1) : V3{};
    if (!vu_) x_ = p;
    x_ = plus(x_, d); p_ = p; vu_ = true; vue_ = s.vue();
    return d;
}

// Un ressort sans rebond. Il connaît la vitesse de l'objet, donc ne traîne pas derrière ; il se raidit quand l'objet
// approche du bord de l'image ; près du milieu il ne fait rien, pour que ni un rebond ni un tremblement ne secoue la vue.
V3 Suivi::avancer(const Simulation& s, float dt, float demi) {
    if (ex_ < 0) return freiner(dt);
    relever(s);
    V3 p = centre(s);
    if (!vu_) { p_ = x_ = p; vu_ = true; }
    if (dt <= 0) { p_ = p; return {}; }
    // why: soulevé d'un coup de dix mètres, il n'a pas voyagé ; courir après lui balaierait l'image
    if (float l = norme(plus(p, p_, -1)); !perdu(s) && l > .6f * demi && l > 100 * (s.vue() - vue_)) return sauter(s);
    V3 v = plus({}, plus(p, p_, -1), 1 / dt), x0 = x_;
    if (perdu(s)) v = {};
    // Le sol arrive : le regard ralentit avant l'objet, il ne le traverse pas.
    // why: plus il arrive vite, plus il faut freiner tard, sinon il sort par le bas de l'image pendant qu'elle s'arrête
    float h = std::max(0.f, p[1] - .4f * rayon_), arrivee = std::sqrt(v[1] * v[1] + 19.6f * h);
    v[1] = std::max(v[1], -h * std::max(9.f, arrivee / (2.72f * .45f * std::max(demi, 1e-4f))));
    int n = std::max(1, int(std::ceil(dt * 480))); float t = dt / float(n);
    for (int i = 0; i < n; ++i) {
        V3 q = plus(p_, plus(p, p_, -1), float(i + 1) / float(n)), e = plus(q, x_, -1);
        float r = norme(e) / std::max(demi, 1e-4f), g = std::clamp((r - .06f) / .14f, 0.f, 1.f); g = g * g * (3 - 2 * g);
        float w = 7 + 22 * std::clamp(r / .8f, 0.f, 1.5f);
        for (int k = 0; k < 3; ++k) u_[k] += (g * (w * w * e[k] + 2 * w * v[k]) - 2 * w * u_[k]) * t / (1 + 2 * w * t) ;
        x_ = plus(x_, u_, t);
    }
    p_ = p; vue_ = s.vue();
    return plus(x_, x0, -1);
}
V3 Suivi::freiner(float dt) {
    float k = std::exp(-dt * 8); V3 d = plus({}, u_, (1 - k) / 8);
    u_ = plus({}, u_, k); x_ = plus(x_, d);
    return d;
}
bool Suivi::bouge() const { return norme(u_) > .002f; }
}  // namespace sm
