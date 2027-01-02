// Debout et tranquille : il respire et déplace un peu son poids. Rien n'est simulé, seule l'image bouge, et le moteur physique dort.
//
// Une pose lue dans `poseVue` est celle du film, décalée d'un mouvement écrit d'avance en fonction du temps : le même instant rend
// toujours la même image, au ralenti comme en arrière. Rien dans le noyau ne lit ce décalage : ce qui le touche touche son vrai corps.
#include "Noyau.hpp"
#include "Mecanique.hpp"
#include "Peau.hpp"
#include <algorithm>
#include <cmath>

namespace sm {
namespace {
constexpr double CADENCE = 30;  // Hz : entre deux de ces instants il bouge de moins d'un demi-millimètre, l'image n'a rien à refaire
constexpr float BOUGE = .02f, TAILLE = 1.4f;  // m : au plus ce que la respiration déplace ; tout ce qu'il porte tient dans cette boule autour de ses hanches
constexpr double VIENT = 2, PART = .3;  // s
constexpr float TAU = 6.2831853f;
Pose tourAutour(V3 pivot, V3 axe, float a, V3 decale) {
    const float s = std::sin(.5f * a); Pose r;
    r.q = {axe[0] * s, axe[1] * s, axe[2] * s, std::cos(.5f * a)};
    const V3 p = tourner(r, pivot);
    for (int i = 0; i < 3; ++i) r.p[i] = pivot[i] - p[i] + decale[i];
    return r;
}
V3 decalage(const Pose& d, V3 p) { const V3 q = placer(d, p); return {q[0] - p[0], q[1] - p[1], q[2] - p[2]}; }
}  // namespace

double Simulation::tempsCalme(double t) const {
    for (size_t i = calmes_.size(); i-- > 0;) if (calmes_[i].t < t || (calmes_[i].t == t && t >= tete_)) return t + calmes_[i].cumul;
    return t;
}

// À la tête du temps : qui vient de s'immobiliser debout, qui vient de se réveiller.
void Simulation::veillerDebout() {
    for (auto& x : debouts_) if (x.t1 < 0 && !meca_->tranquille(x.ex)) { x.t1 = tete_; x.fin = tempsCalme(tete_); }
    meca_->debouts([&](int ex) {
        for (auto& x : debouts_) if (x.ex == ex && x.t1 < 0) return;
        Debout x; x.ex = ex; x.t0 = tete_; x.debut = tempsCalme(tete_);
        if (!meca_->suspendre(ex, x.pivots, x.devant, x.part)) return;
        if (debouts_.size() > 64) debouts_.erase(debouts_.begin());
        debouts_.push_back(std::move(x));
    });
}

bool Simulation::respire() const { return std::any_of(debouts_.begin(), debouts_.end(), [](auto& x) { return x.t1 < 0; }); }

bool Simulation::cadrer(const Vise& i) const {
    bool vu = false; auto scal = [](V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    for (auto& x : debouts_) {
        if (vue_ < x.t0 || (x.t1 >= 0 && vue_ > x.t1 + PART)) continue;
        V3 d; for (int k = 0; k < 3; ++k) d[k] = .5f * (x.pivots[1][k] + x.pivots[3][k]) - i.oeil[k];
        const float loin = scal(d, i.vers), cote = std::sqrt(std::max(0.f, scal(d, d) - loin * loin));
        // Un cône autour de l'image entière : ce qui en sort est hors de l'image à coup sûr.
        const float coin = std::hypot(i.large, i.haut), pres = std::max(loin - TAILLE, .1f);
        x.vu = loin > -TAILLE && cote < std::max(loin, 0.f) * coin + TAILLE * std::sqrt(1 + coin * coin) && BOUGE * float(i.pixels) >= 2 * i.haut * pres;
        vu |= x.vu;
    }
    return vu;
}

Pose Simulation::poseVue(int g) const {
    const Pose p = pose(g);
    for (size_t i = debouts_.size(); i-- > 0;) {
        auto& x = debouts_[i];
        if (vue_ < x.t0 || (x.t1 >= 0 && vue_ > x.t1 + PART) || g >= int(x.part.size()) || !x.part[g]) continue;
        const double T = std::floor(tempsCalme(vue_) * CADENCE) / CADENCE;
        if (T != x.lu && (x.vu || x.t1 >= 0 || x.lu < 0)) { x.lu = T; decaler(x, T); }
        return composer(x.decale[x.part[g] - 1], p);
    }
    return p;
}

void Simulation::decaler(const Debout& x, double T) {
    auto doux = [](double a) { a = std::clamp(a, 0., 1.); return float(a * a * (3 - 2 * a)); };
    const double fin = x.t1 < 0 ? T : x.fin;
    const float k = doux((std::min(T, fin) - x.debut) / VIENT) * (1 - doux((T - fin) / PART));
    const double t = T + 1.7 * x.ex;  // deux voisins ne respirent pas ensemble
    auto onde = [&](double periode, float phase) { return std::sin(TAU * float(std::fmod(t / periode, 1.)) + phase); };
    // Quatorze fois par minute, l'expiration plus longue que l'inspiration.
    const float u = TAU * float(std::fmod(t / 4.3, 1.)), b = k * (.5f - .5f * std::cos(u + .35f * std::sin(u)));
    // why: amplitudes estimées ; la vitesse du centre de masse reste sous la moyenne mesurée debout, 9 mm/s (PMC10170532)
    const float cote = k * (.007f * onde(19, 0) + .004f * onde(31, 1)), av = k * (.003f * onde(7.3, 0) + .002f * onde(11.9, 2));
    const V3 X = x.devant, Z{-X[2], 0, X[0]}, haut{0, 1, 0}, bouge{X[0] * av + Z[0] * cote, 0, X[2] * av + Z[2] * cote};
    auto& d = x.decale; auto& P = x.pivots;
    for (int j = 0; j < 2; ++j) {  // la jambe entière tourne sur sa cheville, le pied ne bouge pas
        const V3 c = P[2 * j], h = P[2 * j + 1]; const float L = h[1] - c[1], l = std::hypot(bouge[0], bouge[2]);
        d[j] = l < 1e-7f ? Pose{} : tourAutour(c, {bouge[2] / l, 0, -bouge[0] / l}, l / L, {});
    }
    d[2] = Pose{}; d[2].p = bouge;
    d[3] = tourAutour(P[4], Z, -.004f * b, bouge);                 // le ventre avance
    d[4] = tourAutour(P[5], Z, .014f * b, decalage(d[3], P[5]));      // la poitrine se soulève
    d[5] = Pose{}; d[5].p = decalage(d[4], P[6]); d[5].p[1] += .002f * b;  // les deux bras et ce qu'ils tiennent ensemble
    d[6] = Pose{}; d[6].p = decalage(d[4], P[7]);                     // la tête reste droite
}
}  // namespace sm
