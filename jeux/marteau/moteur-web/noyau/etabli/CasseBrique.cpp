#include <cstdio>
#include <cstdlib>
#include "CasseLois.hpp"
#include "CasseTrapu.hpp"
#include <algorithm>

namespace etabli::casse {
namespace {
constexpr double ECRASE = 60e6, TENACITE = .77e6 /* racine(10 GPa x 60 J/m2) */, IS = 3e6 / 1.25;
constexpr double GRAIN = 10e-9;  // en dessous de 10 mm3, un éclat compte comme poudre et miettes fines
uint32_t hacher(int a, int b, uint32_t g) { uint32_t h = uint32_t(a) * 73856093u ^ uint32_t(b) * 19349663u ^ g * 83492791u; h ^= h >> 13; h *= 1540483477u; return h ^ h >> 15; }
/// Sable, silex et argile trop cuite pris dans la pâte : anguleux, de toutes tailles. La cassure contourne les uns, qui dépassent, et arrache les autres, qui laissent leur trou.
double cailloux(double x, double y, uint32_t g) {
    double r = 0; const int a = int(std::floor(x)), b = int(std::floor(y));
    for (int i = a - 1; i <= a + 1; ++i) for (int j = b - 1; j <= b + 1; ++j) {
        uint32_t h = hacher(i, j, g); if ((h & 255) > 140) continue; auto un = [&] { h = h * 747796405u + 2891336453u; return double(h >> 12) / 1048576.; };
        const double cx = i + un(), cy = j + un(), q = un(), R = .10 + .42 * q * q * q, to = un() * 6.283, k = un() < .6 ? 1 : -1.1, pente = un() * .6 - .3, ux = x - cx, uy = y - cy; if (ux * ux + uy * uy > 2.2 * R * R) continue;
        double d = 0; for (int z = 0; z < 5; ++z) { const double t = to + z * 1.2566 + .35 * std::sin(to * (z + 3)); d = std::max(d, ux * std::cos(t) + uy * std::sin(t)); }
        r += k * R * (.55 + pente * (ux * std::cos(to) + uy * std::sin(to)) / R) * lisse(1, .72, d / R);
    }
    return r;
}
double marches(double x, double y, uint32_t g) { const double t = 1.7 * bruit(x, y, g), f = std::floor(t); return f + lisse(.36, .62, t - f); }  // la fente saute d'un plan à l'autre
double grains(double x, double y, uint32_t g) {  // le tesson de brique : marches, grumeaux, grains
    return .0008 * bruit(x / .0085, y / .0085, g + 1) + .0008 * (marches(x / .015, y / .015, g + 4) - .5) + .0005 * bruit(x / .0038, y / .0038, g + 2) + .0003 * bruit(x / .0019, y / .0019, g + 3) + .0062 * cailloux(x / .0062, y / .0062, g + 6) + .0026 * cailloux(x / .0026, y / .0026, g + 7);
}
/// Le creux d'un éclat : la fente suit des plans, saute de l'un à l'autre, et arrache ce qui tenait mal. Rien n'y est rond. Compté en rayons et en profondeurs : 0 au fond, 1 au bord, davantage au-delà.
struct Cratere {
    int n; double x[10], y[10], s[10], px, py; uint32_t z;
    Cratere(Tirage& q, uint32_t graine) : n(6 + int(q.un() * 3.99)), px(q.entre(-.22, .22)), py(q.entre(-.22, .22)), z(graine) {
        for (int k = 0; k < n; ++k) { const double t = (k + q.entre(-.36, .36)) * 6.2832 / n, r = q.entre(.74, 1.16); x[k] = std::cos(t) / r; y[k] = std::sin(t) / r; s[k] = q.entre(.95, 2.3); }
    }
    double pente(double& a, double& b) const {
        const double da = .15 * bruit(1.5 * a, 1.5 * b, z + 20) + .07 * bruit(4.1 * a, 4.1 * b, z + 21), db = .15 * bruit(1.5 * a, 1.5 * b, z + 22) + .07 * bruit(4.1 * a, 4.1 * b, z + 23); a += da; b += db;
        double P = .12 + px * a + py * b; for (int k = 0; k < n; ++k) P = std::max(P, 1 + s[k] * (a * x[k] + b * y[k] - 1)); return P;
    }
    double relief(double a, double b, double P) const {  // vagues, gradins, arrachements ; s'éteint passé le bord
        const double f = lisse(1.6, .95, P); return f <= 0 ? 0 : f * (.20 * bruit(1.9 * a, 1.9 * b, z + 24) + .17 * (marches(1.5 * a, 1.5 * b, z + 25) - .3) + .10 * bruit(4.7 * a, 4.7 * b, z + 26) + .75 * cailloux(1.7 * a, 1.7 * b, z + 27));
    }
};
double ecrase(double x, double y, uint32_t g) { return .00035 * bruit(x / .0031, y / .0031, g + 30) + .00028 * bruit(x / .0015, y / .0015, g + 31); }  // sous le marteau, la pâte est broyée : plus de cailloux, une croûte farineuse
/// f(i) pour chaque i, sur quatre fils au plus ; chaque part ne touche qu'à ses propres résultats.
template <class F> void ensemble(size_t n, F f) {
    Atelier::commun().faire(n, f);
}
struct Voisines { int n = 0; D3 m[2]; double d[2] = {1, 1}; D3 q; };
// Les faces qui tournent le dos à la face frappée, près du point : un coup au bord n'a rien derrière lui pour tenir.
Voisines voisines(const Solide& s, const Frappe& f, double portee) {
    Voisines v; std::vector<std::pair<D3, D3>> l;
    for (auto& t : s.t) {
        D3 a = s.p[t.p[0]], w = a - f.p; if (point(w, w) > portee * portee) continue;
        D3 g = unite(croix(s.p[t.p[1]] - a, s.p[t.p[2]] - a)); if (point(g, f.n) > .45 || point(g, f.n) < -.7) continue;
        D3 h = g - f.n * point(g, f.n); double x = norme(h); if (x < .3) continue; l.push_back({h * (1 / x), w});
    }
    for (int k = 0, tour = 0; k < 2 && tour < 10; ++tour) {
        double b = 1e9; const std::pair<D3, D3>* c = nullptr;
        for (auto& e : l) { if (k && point(e.first, v.m[0]) > .5) continue; double d = std::max(0., point(e.second, e.first)); if (d < b) { b = d; c = &e; } }
        if (!c) break;
        const D3 vers = c->first; D3 m; int nb = 0; for (auto& e : l) if (point(e.first, vers) > .8) { m = m + e.first; ++nb; }
        m = unite(m); double d = 0, loin = 0; for (auto& e : l) if (point(e.first, vers) > .8) d = std::max(d, point(e.second, m));
        for (auto& p : s.p) if (const D3 w = p - f.p; point(w, w) < portee * portee) loin = std::max(loin, point(w, m));
        if (nb < 3 || (b < .6 * loin && b < loin - .0025)) { std::erase_if(l, [&](auto& e) { return point(e.first, vers) > .8 && point(e.second, e.first) < b + .002; }); continue; }  // la paroi d'un trou de la peau : la brique continue derrière, ce n'est pas un bord
        v.m[k] = m; v.d[k] = std::max(d, .0008); v.n = ++k;
    }
    return v;
}
}  // namespace

bool couperSur(const Solide& s, const std::function<Nappe(double)>& f, std::vector<Solide>& a, std::vector<Solide>& b) {
    for (double k : {1., .6, .3, .08}) if (couper(s, f(k), a, b)) return true;
    return false;
}
/// Un éclat qui ne se détache pas en suivant ce grain-là en suit un autre, au même endroit. Ses vagues faiblissent s'il le faut, jamais son grain : une brique ne casse pas lisse. f(vagues, grain, décalage).
static bool detacher(const Solide& s, const std::function<Nappe(double, double, double)>& f, std::vector<Solide>& a, std::vector<Solide>& b) {
    struct Essai { double vague, grain, ailleurs; }; for (Essai e : {Essai{1, 1, 0}, Essai{.9, 1, .31}, Essai{.75, .9, .67}, Essai{.5, .8, .97}, Essai{.3, .65, 1.31}, Essai{.1, .5, 1.73}}) if (couper(s, f(e.vague, e.grain, e.ailleurs), a, b)) return true;
    return false;
}

double Brique::force(const Frappe& f) const {  // la surface écrasée grandit avec l'énergie, jusqu'à la face entière
    return std::min(2 * std::sqrt(ECRASE * M_PI * f.galbe * f.energie), ECRASE * M_PI * f.face * f.face);
}
constexpr double VITE = .95;  // part de la résistance à la presse que garde une vieille brique pleine de gerces sous un choc bref (supposé) : deux ou trois coups pleins au milieu la fendent
double Brique::aFendre(const Frappe& f, D3& normale) const {  // la plus petite section qui contient le coup
    const Masse& m = fige->m; double meilleur = 1e30;
    D3 u, v; repere(f.d * -1, u, v);
    for (int k = 0; k < 12; ++k) {
        double a = M_PI * k / 12; D3 n = u * std::cos(a) + v * std::sin(a); double lo, hi; fige->portee(f.p, n, lo, hi);
        double A = m.volume / (hi - lo), bord = std::min(-lo, hi) / (hi - lo);   // trop près d'un bout, la fente file vers le côté
        double F = VITE * IS * 4 / M_PI * A * (1 + .5 * lisse(.22, .05, bord)); if (F < meilleur) { meilleur = F; normale = n; }
    }
    return meilleur * (1 - .6 * std::min(1., fatigue));
}
Suite Brique::juger(const Frappe& f) const {
    Suite r; D3 n; double F = force(f), Fs = aFendre(f, n), h = std::pow(F / (9.3 * TENACITE), 2. / 3);
    r.cede = F > Fs || h * .3 > .0009 || h > .0022; r.fend = F > .62 * Fs;
    if (fige->volume < 5e-7) { r.cede = r.fend = false; r.absorbe = .97 * f.energie; return r; }  // une miette ne se recasse pas
    r.passe = F > Fs; r.absorbe = F > Fs ? std::min(f.energie, Fs * Fs / (4 * ECRASE * M_PI * f.galbe) + .1 * f.energie) : .97 * f.energie; return r;
}
Suite Brique::frapper(const Frappe& f, int places) {
    Suite r = juger(f); r.cede = r.fend = false; Tirage t{graine * 31 + ++coups * 7919};
    D3 nf; const double F = force(f), Fs = aFendre(f, nf), h0 = std::pow(F / (9.3 * TENACITE), 2. / 3), avant = fige->volume; const bool tient = places <= 0 || avant < 5e-7;  // rien ne doit se détacher : le coup fatigue seulement
    std::vector<Solide> corps, eclats; if (!tient) corps.push_back(fige->s); const uint32_t g = t.s;
    auto eclater = [&](std::vector<Solide>& liste, std::vector<Solide>& eclats, const Frappe& c, double h, uint32_t gr, bool levre = false) {  // un éclat pris au point touché
        size_t qui = 0; double mieux = 1e9;
        for (size_t i = 0; i < liste.size(); ++i) for (auto& p : liste[i].p) { double d = norme(p - c.p); if (d < mieux) { mieux = d; qui = i; } }
        if (mieux > .006) return false;
        const Solide& x = liste[qui]; if (x.t.size() > 150000) return false;
        Voisines v = voisines(x, c, std::max(.004, 1.15 * h)); Tirage q{gr}; std::vector<Solide> bas, haut;
        bool arete = v.n > 0 && v.d[0] < h; const Cratere forme(q, gr);
        auto nappe = [&](double vague, double k, double la) {
            Nappe e; e.matiere = "brique/coeur"; 
            if (arete) {
                double d1 = std::max(v.d[0], .35 * h), L = 1.9 * d1, W; D3 N = c.n * (1 / L) + v.m[0] * (1 / d1);
                bool coin = v.n > 1 && v.d[1] < 1.1 * h; if (coin) N = N + v.m[1] * (1 / std::max(v.d[1], .35 * h));
                N = unite(N); e.n = N; D3 along = unite(croix(c.n, v.m[0])); e.u = unite(along - N * point(along, N)); e.v = croix(N, e.u);
                D3 o = c.p - c.n * (.12 * d1); double D = 0; for (auto& p : x.p) if (norme(p - c.p) < 2.5 * h) D = std::max(D, point(p - o, N)); double bout = D; for (auto& p : x.p) bout = std::max(bout, point(p - o, N));  // au-delà de l'éclat, la nappe passe au-dessus de tout : sinon elle pèlerait la face entière
                e.o = o; W = coin ? 3.2 * d1 : 2. * d1; const double creux = .16 * D; uint32_t z = gr; const double plein = bout + .004;
                e.h = [=](double a, double b) { double m = a / W, w = b / (1.5 * L); const double P = forme.pente(m, w); return std::min(plein, (D + creux) * (P + .4 * vague * forme.relief(m, w, P)) - creux + (P > 1 ? 3 * D * (P - 1) : 0)) + k * .75 * grains(a + la, b, z); };
                e.hmin = -creux - .9 * (D + creux) - .0052; e.hmax = plein + .0052; e.pas = std::clamp(d1 * .09, .00045, .0009);
            } else {
                double p = std::clamp(.3 * h, .0006, .006), R = 3.3 * p + .5 * std::sqrt(p * f.galbe) * .4; uint32_t z = gr; e.n = c.n; repere(e.n, e.u, e.v); e.o = c.p; double bout = 0; for (auto& y : x.p) bout = std::max(bout, point(y - c.p, c.n)); const double plein = bout + .004, creux = .62 * p;
                e.h = [=](double a, double b) { double m = a / R, w = b / R; const double broye = lisse(.42, .16, std::hypot(m, w) + .12 * bruit(3 * m, 3 * w, z + 28)), P = forme.pente(m, w); return std::min(plein, creux * (P + vague * (1 - .7 * broye) * forme.relief(m, w, P) - 1 - .12 * broye) + (P > 1.3 ? 4 * p * (P - 1.3) : 0)) + k * std::min(1., p / .002) * ((1 - broye) * .7 * grains(a + la, b, z) + broye * ecrase(a + la, b, z)); };
                e.hmin = -2.2 * creux - .0045; e.hmax = plein + .0045; e.pas = std::clamp(p * .3, .00045, .001);
            }
            return e;
        };
        if (!detacher(x, nappe, bas, haut) || bas.empty()) return false;
        std::stable_sort(bas.begin(), bas.end(), [](auto& a, auto& b) { return a.t.size() > b.t.size(); });
        double pris = 0; for (auto& e : haut) pris += volume(e); if (pris > .3 * volume(bas[0])) return false;  // ce n'est plus un éclat
        if (levre) for (auto& e : haut) if (volume(e) > GRAIN && carrure(e, false).plat()) return false;  // une pelure reste sur son bloc
        Solide reste = std::move(bas[0]); for (size_t i = 1; i < bas.size(); ++i) eclats.push_back(std::move(bas[i]));
        for (auto& e : haut) eclats.push_back(std::move(e));
        liste[qui] = std::move(reste); return true;
    };
    bool pris = false; if (!tient && F > .8e3 && (h0 > .0022 || .3 * h0 > .0009)) pris = eclater(corps, eclats, f, h0, g);
    const double x = tient ? std::min(1., F / Fs) : F / Fs; bool fendu = false;
    if (x > 1) {
        // La fente suit celle qui attendait, sinon la plus courte section ; ses grandes vagues viennent de la cuisson.
        auto grande = [&](D3 p, D3 n, uint32_t z, double k) {
            Nappe e; e.matiere = "brique/coeur"; e.n = unite(n); e.v = unite(f.d * -1 - e.n * point(f.d * -1, e.n)); e.u = croix(e.v, e.n); e.o = p; e.pas = .0011;
            e.h = [=](double a, double b) { return k * (.0062 * bruit(a / .046 + .37, b / .046, z) + .0024 * bruit(a / .019, b / .019, z + 5) + grains(a, b, z)); }; e.hmin = -.0165 * k; e.hmax = .0165 * k; return e;
        };
        const D3 p = fente ? fenteP : f.p, lat = croix(f.d, nf); const uint32_t z = g + 11;
        size_t gros = 0; for (size_t i = 1; i < corps.size(); ++i) if (corps[i].t.size() > corps[gros].t.size()) gros = i;
        // Une fente qui rase un creux ou un bord laisserait une feuille ou une lame : elle prend alors un autre chemin, le plus trapu des chemins essayés.
        auto ouvrir = [&](const Solide& quoi, int essais, const std::function<Nappe(int, double)>& chemin, std::vector<Solide>& garde) {
            struct Essai { double mal = 1e9; std::vector<Solide> l; }; std::vector<Essai> tous(static_cast<size_t>(essais));
            auto tenter = [&](size_t i) {
                std::vector<Solide> bas, haut; if (!couperSur(quoi, [&](double k) { return chemin(int(i), k); }, bas, haut)) return;
                double mal = 0; for (auto* l : {&bas, &haut}) for (auto& e : *l) { const double v = volume(e); if (v < 60e-9) continue; const Carrure c = carrure(e); if (c.plat()) mal += 1 + std::min(4., v / 5e-6); if (c.mince()) mal += 1 + std::min(3., .2 * c.lame); }
                tous[i].mal = mal; for (auto* l : {&bas, &haut}) for (auto& e : *l) tous[i].l.push_back(std::move(e));
            };
            tenter(0); if (tous[0].mal > 0) ensemble(tous.size() - 1, [&](size_t i) { tenter(i + 1); });
            auto& m = *std::min_element(tous.begin(), tous.end(), [](auto& a, auto& b) { return a.mal < b.mal; }); garde = std::move(m.l);
            std::stable_sort(garde.begin(), garde.end(), [](auto& a, auto& b) { return volume(a) > volume(b); }); return !garde.empty();
        };
        std::vector<Solide> deux; const double a0 = t.entre(-.2, .2), b0 = t.entre(-.17, .17);
        if (ouvrir(corps[gros], 5, [&](int i, double k) { if (fente && !i && k == 1) return *fente; Tirage q{z * 7 + uint32_t(i)}; const double w = .2 + .12 * i; return grande(p, unite(nf + lat * (i ? q.entre(-w, w) : a0) + f.d * (i ? q.entre(-.17, .17) : b0)), z + uint32_t(i) * 1000, k); }, deux)) {
            fendu = true; corps.erase(corps.begin() + long(gros));
            if (x > 1.22 && places > 3) {  // de l'énergie en trop : une branche part du même point dans la plus grosse moitié
                Masse m = peser(deux[0]); D3 vers = m.centre - p; vers = vers - f.d * point(vers, f.d); const D3 e = unite(vers), l = croix(f.d, e);
                const double an = t.entre(.5, .95) * t.signe(), pe = t.entre(-.2, .2), av = t.entre(.008, .03); std::vector<Solide> c;
                if (ouvrir(deux[0], 4, [&](int i, double k) { Tirage q{z * 11 + uint32_t(i)}; const double w = i ? q.entre(.6, 1.45) * q.signe() : an; return grande(p + e * (av + .008 * i), unite(l * std::cos(w) + e * std::sin(w) + f.d * pe), z + 40 + uint32_t(i) * 1000, k); }, c)) { deux.erase(deux.begin()); for (auto& y : c) deux.push_back(std::move(y)); }
            }
            for (auto& e : deux) corps.push_back(std::move(e));
            // Les lèvres de la fente s'écaillent : quelques miettes prises sur ses bords mêmes.
            int n3 = std::min(places / 2, 4 + int(6 * std::min(1.5, x - 1) + 3 * t.un()));
            struct Miette { size_t qui; double ou, h; uint32_t z; }; std::vector<Miette> miettes; for (int i = 0; i < n3; ++i) { const size_t qui = size_t(t.un() * double(corps.size())) % corps.size(); const double ou = t.un(); miettes.push_back({qui, ou, t.entre(.0016, .0052), g + 100 + uint32_t(i)}); }
            std::vector<std::vector<Solide>> pris2(corps.size()); ensemble(corps.size(), [&](size_t qui) { std::vector<Solide> seul; seul.push_back(std::move(corps[qui])); for (auto& mi : miettes) if (mi.qui == qui) {  // chaque bloc perd les siennes, à côté des autres
                Solide& c = seul[0]; uint8_t mc = 0; while (mc < c.matieres.size() && c.matieres[mc] != "brique/coeur") ++mc;
                std::vector<uint8_t> genre(c.p.size(), 0); for (auto& y : c.t) for (uint32_t q : y.p) genre[q] |= y.m == mc ? 1 : 2;
                std::vector<uint32_t> bords; for (uint32_t q = 0; q < genre.size(); ++q) if (genre[q] == 3) bords.push_back(q);
                if (bords.empty()) continue;
                uint32_t q = bords[size_t(mi.ou * double(bords.size())) % bords.size()]; D3 no; for (auto& y : c.t) if (y.m != mc) for (int k = 0; k < 3; ++k) if (y.p[k] == q) no = no + d3(c.a[y.a[k]].n);
                Frappe e = f; e.p = c.p[q]; e.n = unite(no); eclater(seul, pris2[qui], e, mi.h, mi.z, true);
            }
            corps[qui] = std::move(seul[0]); });
            for (auto& l : pris2) for (auto& e : l) eclats.push_back(std::move(e));
        }
        r.absorbe = std::min(f.energie, Fs * Fs / (4 * ECRASE * M_PI * f.galbe) + .1 * f.energie); r.elan = .05 * (f.energie - r.absorbe * .9);
        fatigue = .35 * fatigue; fente.reset(); fenteL = 0;
    } else {
        fatigue = std::min(1., fatigue + .22 * x * x);
        if (x > .62) {
            double L = .11 * (x - .5) / .5;
            if (!fente) {
                D3 n = unite(nf + croix(f.d, nf) * t.entre(-.2, .2) + f.d * t.entre(-.12, .12)); uint32_t z = g + 11;
                Nappe e; e.matiere = "brique/coeur"; e.n = n; e.v = unite(f.d * -1 - n * point(f.d * -1, n)); e.u = croix(e.v, n); e.o = f.p; e.pas = .0011;
                e.h = [z](double a, double b) { return .0062 * bruit(a / .046 + .37, b / .046, z) + .0024 * bruit(a / .019, b / .019, z + 5) + grains(a, b, z); }; e.hmin = -.0165; e.hmax = .0165; fente = e; fenteP = f.p;
            }
            fenteL = std::max(fenteL, L); r.fend = true;
        }
        r.absorbe = .97 * f.energie; r.elan = .01 * f.energie;
    }
    // Une lame qui sort d'un bloc, ou qui en relie deux, casse à son pied.
    std::vector<std::vector<Solide>> lames(corps.size()); if (pris || fendu) ensemble(corps.size(), [&](size_t i) { auto& eclats = lames[i]; for (int tour = 0; tour < 3 && volume(corps[i]) > 1e-6; ++tour) {
        const Carrure c = carrure(corps[i]); if (!c.mince()) break; double bout = 0; for (auto& y : corps[i].p) { bout = std::max(bout, point(y - c.lameP, c.lameN)); } const double R = std::max(c.lameR, c.lameE); std::vector<Solide> bas, haut; const uint32_t z = g + 500 + uint32_t(i) * 10 + uint32_t(tour);
        if (!detacher(corps[i], [&](double vague, double k, double la) { Nappe e; e.matiere = "brique/coeur"; e.n = c.lameN; repere(e.n, e.u, e.v); e.o = c.lameP; e.pas = std::clamp(R * .1, .0006, .0011); const double plein = bout + .004; e.hmin = -.0052 - .4 * R; e.hmax = plein + .0052;
                e.h = [=](double a, double b) { const double x = a / R, y = b / R, l = std::hypot(x, y) / 1.5 * (1 + .22 * bruit(1.1 * x, 1.1 * y, z + 40)); return std::min(plein, (l > 1 ? 3 * R * (l - 1) : 0) + vague * R * (.10 * bruit(1.7 * x, 1.7 * y, z + 41) + .07 * (marches(1.3 * x, 1.3 * y, z + 42) - .3))) + k * .8 * grains(a + la, b, z); }; return e; }, bas, haut) || bas.empty()) break;
        std::stable_sort(bas.begin(), bas.end(), [](auto& a, auto& b) { return volume(a) > volume(b); }); double pris2 = 0; for (auto& e : haut) pris2 += volume(e); if (pris2 > .4 * volume(bas[0])) break;
        corps[i] = std::move(bas[0]); for (size_t k = 1; k < bas.size(); ++k) eclats.push_back(std::move(bas[k])); for (auto& e : haut) eclats.push_back(std::move(e));
    } });
    for (auto& l : lames) for (auto& e : l) eclats.push_back(std::move(e));
    for (size_t i = corps.size(); i-- > 1;) if (volume(corps[i]) < 3e-5 && carrure(corps[i], false).plat()) { eclats.push_back(std::move(corps[i])); corps.erase(corps.begin() + long(i)); }
    Solide seul; if ((pris || fendu) && !corps.empty() && volume(corps[0]) < 3e-5 && carrure(corps[0], false).plat()) { seul = corps[0]; eclats.push_back(std::move(corps[0])); corps.erase(corps.begin()); }  // ce qui reste du morceau frappé n'est plus qu'une bande : elle se rompt aussi
    // Un éclat plat ne tient pas : il se rompt en travers jusqu'à donner des morceaux épais ; les plus petits et la zone écrasée partent en poudre.
    // Chacun a son propre tirage, pris à celui dont il vient : tous ceux d'une génération se rompent en même temps, et le résultat ne dépend pas de l'ordre.
    struct Reste { Solide s; int fois; uint32_t g; }; std::vector<Solide> fins; std::vector<Reste> plats; for (auto& e : eclats) { const uint32_t z = (t.s ^ uint32_t(plats.size()) * 2654435761u) | 1; plats.push_back({std::move(e), 0, z}); }
    while (!plats.empty()) {
    struct Issue { std::vector<Reste> suite; std::vector<Solide> fins; }; std::vector<Issue> issues(plats.size());
    ensemble(plats.size(), [&](size_t qui) {
        Reste e = std::move(plats[qui]); auto& finis = issues[qui].fins; auto& pile = issues[qui].suite; Tirage t{e.g}; const double v = volume(e.s); if (v < 4 * GRAIN) return;
        const Carrure c = carrure(e.s, v > 1.5e-8); const bool pointe = !c.plat() && c.mince(), plat = c.plat() || pointe, lourd = e.fois < 2 && v > (e.fois ? 4e-6 : 1e-6); if (!plat && !lourd) { finis.push_back(std::move(e.s)); return; }
        std::vector<Solide> a, b; const double ec = std::cbrt(v), w0 = std::min(1., c.epais / .012); bool fait = false;
        if (e.fois < 7) { const D3 m = peser(e.s).centre, n = pointe ? c.lameN : unite(c.axe + D3{t.entre(-1, 1), t.entre(-1, 1), t.entre(-1, 1)} * .22), o = pointe ? c.lameP : m + c.axe * (c.longue * t.entre(-.10, .10)); const uint32_t z = t.s;
            fait = couperSur(e.s, [&](double k) { Nappe q; q.matiere = "brique/coeur"; q.n = n; repere(n, q.u, q.v); q.o = o; q.pas = std::clamp(ec * .1, .0004, .001); const double w = w0 * k; q.h = [=](double x, double y) { return w * (.10 * ec * bruit(x / (.8 * ec), y / (.8 * ec), z) + .8 * grains(x, y, z)); }; q.hmin = -.2 * ec - .0052; q.hmax = .2 * ec + .0052; return q; }, a, b); }
        if (fait) { for (auto* q : {&a, &b}) for (auto& y : *q) { const uint32_t z = ((t.s + uint32_t(pile.size())) * 2654435761u ^ 0x9e37u) | 1; pile.push_back({std::move(y), e.fois + 1, z}); } return; }
        if (!plat || pointe) finis.push_back(std::move(e.s));  // plat et incassable : il finit en poudre
    });
    plats.clear(); for (auto& l : issues) { for (auto& e : l.fins) fins.push_back(std::move(e)); for (auto& e : l.suite) plats.push_back(std::move(e)); }
    }
    std::sort(fins.begin(), fins.end(), [](auto& a, auto& b) { return volume(a) > volume(b); });
    if (!seul.p.empty() && corps.empty() && (fins.empty() || volume(fins[0]) < GRAIN)) { fins.clear(); corps.push_back(std::move(seul)); }
    double reste = 0; std::sort(corps.begin(), corps.end(), [](auto& a, auto& b) { return volume(a) > volume(b); });
    if (pris || fendu) {
        r.cede = true; int libres = places - int(corps.size());
        for (auto& e : corps) { double v = volume(e); if (v < GRAIN) continue; reste += v; r.morceaux.push_back(std::move(e)); }
        for (auto& e : fins) { double v = volume(e); if (v < GRAIN || libres-- <= 0) continue; reste += v; r.morceaux.push_back(std::move(e)); }
        r.poudre = std::max(0., avant - reste);
        for (auto& e : r.morceaux) for (auto& y : e.t) if (e.matieres[y.m] == "brique/coeur") r.aire += .5 * norme(croix(e.p[y.p[1]] - e.p[y.p[0]], e.p[y.p[2]] - e.p[y.p[0]]));
        if (!fendu) fige = std::make_shared<Fige>(r.morceaux[0]);
    }
    return r;
}
Forme Brique::image(uint32_t id, uint32_t version) const {
    const Solide& s = fige->s; if (!fente || fenteL <= 0) return forme(s, id, version);
    Solide c = s; double L = fenteL; Nappe n = *fente;
    if (!fissurer(c, n, [L](double a, double b) { double d = std::hypot(a, b * 1.3) / L; return d >= 1 ? 0 : .00028 * std::sqrt(1 - d); })) return forme(s, id, version);
    return forme(c, id, version);
}

std::vector<Lance> elancer(const std::vector<Masse>& m, double rho, D3 v, D3 w, D3 centre, D3 p, D3 d, double energie, uint32_t graine) {
    const size_t n = m.size(); std::vector<Lance> r(n), b(n); Tirage t{graine | 1}; if (!n) return r;
    double M = 0, vm = 0; D3 P, C; for (auto& x : m) { M += x.volume; vm = std::max(vm, x.volume); C = C + x.centre * x.volume; } C = C * (1 / M);
    auto tourne = [](const Masse& x, D3 s) { return D3{x.inertie[0] * s.x + x.inertie[3] * s.y + x.inertie[5] * s.z, x.inertie[3] * s.x + x.inertie[1] * s.y + x.inertie[4] * s.z, x.inertie[5] * s.x + x.inertie[4] * s.y + x.inertie[2] * s.z}; };
    for (size_t i = 0; i < n; ++i) {
        D3 e = m[i].centre - p, a{t.entre(-1, 1), t.entre(-1, 1), t.entre(-1, 1)}; double l = norme(e), vif = std::min(6., std::pow(vm / m[i].volume, .22)) / (1 + l / .05);
        e = unite(unite(e) + a * .35 - d * (.35 * std::min(1., vif / 2)));  // les éclats du bord remontent vers celui qui frappe
        b[i].v = e * vif; b[i].w = D3{t.entre(-1, 1), t.entre(-1, 1), t.entre(-1, 1)} * (.5 * vif / std::max(.004, std::cbrt(m[i].volume))); P = P + b[i].v * m[i].volume;
    }
    D3 L; double I[6] = {};
    for (size_t i = 0; i < n; ++i) { b[i].v = b[i].v - P * (1 / M); D3 x = m[i].centre - C; L = L + croix(x, b[i].v) * m[i].volume + tourne(m[i], b[i].w); double q = m[i].volume; I[0] += q * (x.y * x.y + x.z * x.z) + m[i].inertie[0]; I[1] += q * (x.z * x.z + x.x * x.x) + m[i].inertie[1]; I[2] += q * (x.x * x.x + x.y * x.y) + m[i].inertie[2]; I[3] += m[i].inertie[3] - q * x.x * x.y; I[4] += m[i].inertie[4] - q * x.y * x.z; I[5] += m[i].inertie[5] - q * x.z * x.x; }
    D3 A{I[0], I[3], I[5]}, B{I[3], I[1], I[4]}, D{I[5], I[4], I[2]}; double det = point(A, croix(B, D)); D3 g;
    if (std::fabs(det) > 1e-60) g = {point(L, croix(B, D)) / det, point(A, croix(L, D)) / det, point(A, croix(B, L)) / det};
    double E = 0; for (size_t i = 0; i < n; ++i) { b[i].v = b[i].v - croix(g, m[i].centre - C); b[i].w = b[i].w - g; E += .5 * rho * (m[i].volume * point(b[i].v, b[i].v) + point(b[i].w, tourne(m[i], b[i].w))); }
    double k = n > 1 && E > 0 ? std::sqrt(std::max(0., energie) / E) : 0;
    for (size_t i = 0; i < n; ++i) { r[i].v = v + croix(w, m[i].centre - centre) + b[i].v * k; r[i].w = w + b[i].w * k; }
    return r;
}
}  // namespace etabli::casse
