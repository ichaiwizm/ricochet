#include "Solidite.hpp"
#include "Chacune.hpp"
#include <algorithm>
#include <cmath>
#include <map>

// L'épreuve d'un objet. Seule dans son fichier : son résultat est rangé avec l'objet, et ne se refait que si la physique change.
namespace sm {
static V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
static V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
static V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }

static Solidite eprouver(const std::shared_ptr<const Type>& t, bool souffleSeul) {
    // La part qui reste d'un seul tenant après l'épreuve
    auto essai = [&](int quoi, double x, V3 d, bool ouvre = false) {
        Simulation s;
        int e = s.ajouter(t, {{0, 0, 0}, {0, 0, 0, 1}});
        std::vector<int> g; for (size_t i = 0; i < s.grains().size(); ++i) g.push_back(int(i));
        double total = 0; V3 c{}, b{1e9f, 1e9f, 1e9f}, h{-1e9f, -1e9f, -1e9f};
        for (int i : g) { double m = s.grains()[i].masse; total += m; c = c + s.positionTete(i) * float(m); V3 p, q; s.bornes(i, p, q); for (int k = 0; k < 3; ++k) { b[k] = std::min(b[k], p[k]); h[k] = std::max(h[k], q[k]); } }
        c = c * float(1 / total);
        if (quoi == 0) { s.exploser(c, float(x)); float R = 0; for (int k = 0; k < 3; ++k) R = std::max(R, h[k] - b[k]); s.avancer(R / 340 + .005); }  // l'onde met son temps : lu avant qu'elle ait traversé l'objet, rien n'aurait cassé
        else if (quoi == 1) { float r; V3 o = c - d * 2; int k = s.toucher(g, o, d, r); if (k >= 0) s.cogner(k, o + d * r, d, marteau(float(total)), float(x)); }
        else { s.deplacer(g, {0, .02f, 0}); s.elan(g, {0, -float(x), 0}, {}, true); s.avancer(.03 / x + .01); }
        // why: une suspension est faite de vingt bouts tenus par des axes : elle est brisée quand ces axes lâchent, pas avant le moindre coup
        const auto tient = s.ensembles();
        double m = 0; std::map<std::pair<int, int>, double> p; std::map<int, double> reste;
        for (int i : g) if (tient[i] >= 0) { const int d = s.grains()[i].bout; double& r = reste[d]; r = std::max(r, p[{d, tient[i]}] += s.grains()[i].masse); }
        for (auto& [_, r] : reste) m += r;
        if (!ouvre) return m / total;
        // Soufflé, un réservoir est brisé quand sa cuve s'ouvre, pas quand elle quitte son berceau : tant qu'elle est entière, il l'est.
        auto& a = *s.exemplaires()[e].actif; int cuve = -1; bool entiere = !a.reservoirs.empty() && a.reservoirs[0].eclatement > 0;
        for (int i : g) if (a.pieces[a.morceaux[i].piece].enveloppe) { if (cuve < 0) cuve = s.corps(i); entiere &= s.corps(i) == cuve; }
        return entiere && cuve >= 0 ? 1 : m / total;
    };
    Solidite r;
    double masse = 0; { Simulation s; s.ajouter(t, {{0, 0, 0}, {0, 0, 0, 1}}); for (auto& g : s.grains()) masse += g.masse; }
    const double bas[3] = {.01, .3, .3}, haut[3] = {std::max(1e6, 2000 * masse), 300, 300};  // au-delà de 240 g de TNT on ne cherche plus : une suspension de camion en demande des kilos si la charge est dans le vide entre ses roues ; au-delà de la demi-tonne, un demi-gramme par kilo
    // Deux recherches pour le souffle seul, sept pour toute la fiche, chacune dans ses propres mondes.
    chacune<1>(souffleSeul ? 2 : 7, [&](size_t n) {
        if (n == 6) {
            Simulation s; s.ajouter(t, {{0, 0, 0}, {0, 0, 0, 1}});
            std::vector<int> g; for (size_t i = 0; i < s.grains().size(); ++i) g.push_back(int(i));
            s.deplacer(g, {0, 2000, 0});
            float v = 0; for (int k = 0; k < 60; ++k) { s.avancer(.25); float w = -s.vitesseTete(0)[1]; if (w < v * 1.002f) break; v = w; }  // jusqu'à ce que l'air l'empêche d'aller plus vite
            r.limite = v;
            return;
        }
        const int q = int(n) / 2, d = int(n) % 2;
        double lo = std::log(bas[q]), hi = std::log(haut[q]);
        const V3 cotes[] = {{0, 0, -1}, {0, -1, 0}, {1, 0, 0}};  // un coup abîme plus ou moins selon où il tombe : on garde le milieu
        auto part = [&](double x) { if (q != 1) return essai(q, x, {}, q == 0 && d == 1); double l[3]; for (int k = 0; k < 3; ++k) l[k] = essai(q, x, cotes[k]); std::sort(l, l + 3); return l[1]; };
        for (int k = 0; k < 10; ++k) { double m = (lo + hi) / 2; if (part(std::exp(m)) < (d ? BRISE : CASSE)) hi = m; else lo = m; }
        (q == 0 ? r.explosion : q == 1 ? r.coup : r.sol)[d] = std::exp(hi);
    });
    return r;
}
Solidite mesurerSolidite(const std::shared_ptr<const Type>& t) { return eprouver(t, false); }
std::array<double,2> mesurerSouffle(const std::shared_ptr<const Type>& t) {
    const auto r = eprouver(t, true);
    return {r.explosion[0], r.explosion[1]};
}
}  // namespace sm
