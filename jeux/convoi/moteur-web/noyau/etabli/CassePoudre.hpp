#pragma once
// La poudre de brique. Elle part du point frappé et des bords qui viennent de s'ouvrir, à l'instant du coup ; l'air freine les grains fins, les gros gardent leur élan
// et rebondissent une fois. Un grain se pose sur ce qu'il rencontre, établi ou morceau, et suit le morceau qui le porte ; ce qui est parti est exactement ce qui se pose.
//
// Vitesse de chute d'un grain de terre cuite dans l'air : environ 0,35 m/s à 0,1 mm, 1,6 à 0,3 mm, 5 à 1 mm (traînée d'une sphère, Schiller et Naumann). Nombre, tailles et jets : supposés, réglés à l'œil ; les lèvres perdent en plus l'équivalent de huit centièmes de millimètre, trop peu pour se voir sur les morceaux.
#include "CasseFils.hpp"
#include "CasseLois.hpp"
#include <algorithm>
#include <map>

namespace etabli::casse {
struct Grain { D3 p, v; double r, h, tau; uint32_t cotes; };
struct Gerbe {  // tirée avec la cassure, dans le repère de l'objet
    std::vector<Grain> grains;
    static Gerbe tirer(const Suite& s, const Frappe& f, uint32_t graine) {
        Gerbe g; if (s.poudre < 5e-9) return g; const int NOMBRE = int(std::clamp(260 * f.energie, 60., 6000.)); const double EFFRITE = 8e-5; Tirage t{graine | 1}; struct Bord { D3 p, n; double poids; }; std::vector<Bord> bords; double somme = 0;
        for (auto& m : s.morceaux) {  // là où la peau s'arrête et où le coeur commence
            uint8_t c = 0; while (c < m.matieres.size() && m.matieres[c] != "brique/coeur") ++c;
            std::vector<uint8_t> genre(m.p.size(), 0); std::vector<D3> dehors(m.p.size()); for (auto& y : m.t) for (int k = 0; k < 3; ++k) { genre[y.p[k]] |= y.m == c ? 1 : 2; if (y.m != c) dehors[y.p[k]] = dehors[y.p[k]] + d3(m.a[y.a[k]].n); }
            for (size_t i = 0; i < genre.size(); ++i) if (genre[i] == 3) { const D3 p = m.p[i]; const double d = norme(p - f.p), b = bruit(d / .011 + 3, p.y / .009, graine + 5); const double w = (.25 + std::exp(-d / .045)) * lisse(-.15, .5, b); if (w > 0) bords.push_back({p, unite(dehors[i]), somme += w}); }
        }
        struct Jet { double a, large, poids, vif; }; Jet jets[5]; double tous = 0; for (auto& j : jets) { const double k = t.un(); j = {t.entre(0, 2 * M_PI), t.entre(.10, .38), tous += .12 + k * k, t.entre(.55, 1.25)}; }  // quelques jets inégaux, jamais un rond
        D3 u, v; repere(f.n, u, v); const double force = std::clamp(std::sqrt(f.vitesse / 5), .5, 1.5); double reste = s.poudre + EFFRITE * s.aire;
        for (int i = 0; i < NOMBRE && reste > 0; ++i) {
            Grain q; const double genre = t.un(), c = t.un(); q.r = genre < .10 ? .0006 + .0011 * c * c : genre < .58 ? .00030 + .00034 * c * c : .00015 + .00014 * c; q.h = q.r * t.entre(.8, 1.3); q.cotes = genre < .10 ? 5 : genre < .58 ? 4 : 3;
            q.tau = std::clamp(.5 * std::pow(q.r / .0005, 1.25), .02, .9); const double vif = force * (genre < .10 ? t.entre(.35, 1.5) : genre < .58 ? t.entre(.4, 2.2) : t.entre(.6, 3.2));
            if (bords.empty() || t.un() < .4) {  // la matière écrasée gicle au ras de la face frappée
                const double x = t.un() * tous; const Jet* j = jets; while (x > j->poids && j < jets + 4) ++j; const double a = t.un() < .8 ? j->a + j->large * (t.un() + t.un() + t.un() - 1.5) : t.entre(0, 2 * M_PI), e = t.entre(.08, .85), l = .007 * std::sqrt(t.un());
                const D3 d = u * std::cos(a) + v * std::sin(a); q.p = f.p + d * l + f.n * .0008; q.v = (d * std::cos(e) + f.n * std::sin(e)) * (vif * j->vif);
            } else {  // les lèvres de la cassure s'effritent et laissent leur traînée à leur pied
                const double x = t.un() * somme; auto b = std::lower_bound(bords.begin(), bords.end(), x, [](const Bord& b, double x) { return b.poids < x; }); if (b == bords.end()) --b;
                q.p = b->p + b->n * .0006; q.v = b->n * (.22 * vif * t.un()) + D3{t.entre(-1, 1), t.entre(-1, 1), t.entre(-1, 1)} * .09;
            }
            reste -= 1.2 * q.r * q.r * q.h; g.grains.push_back(q);
        }
        return g;
    }
};

/// La peau exacte d'un morceau, rangée pour qu'un grain trouve vite où il la touche. Ne change plus une fois faite.
struct Ecran {
    explicit Ecran(const Solide& s) {
        std::vector<T> l; l.reserve(s.t.size()); for (auto& t : s.t) l.push_back({s.p[t.p[0]], s.p[t.p[1]] - s.p[t.p[0]], s.p[t.p[2]] - s.p[t.p[0]]}); if (l.empty()) return;
        tris = std::move(l); noeuds.reserve(tris.size()); batir(0, uint32_t(tris.size()));
    }
    /// Le premier point touché par l'extérieur de o à o + d ; `f` : part du chemin, ne fait que diminuer.
    bool toucher(D3 o, D3 d, double& f, D3& n) const {
        if (noeuds.empty()) return false; bool oui = false; const D3 k{1 / (std::fabs(d.x) > 1e-12 ? d.x : 1e-12), 1 / (std::fabs(d.y) > 1e-12 ? d.y : 1e-12), 1 / (std::fabs(d.z) > 1e-12 ? d.z : 1e-12)};
        uint32_t pile[48]; int h = 0; pile[h++] = 0;
        while (h) {
            const uint32_t i = pile[--h]; const N& b = noeuds[i]; double a = 0, z = f; const double p[3] = {o.x, o.y, o.z}, q[3] = {k.x, k.y, k.z}; for (int c = 0; c < 3; ++c) { const double u = (b.lo[c] - p[c]) * q[c], v = (b.hi[c] - p[c]) * q[c]; a = std::max(a, std::min(u, v)); z = std::min(z, std::max(u, v)); } if (a > z) continue;
            if (!b.nombre) { pile[h++] = b.suite; pile[h++] = i + 1; continue; }
            for (uint32_t t = b.suite; t < b.suite + b.nombre; ++t) { const T& y = tris[t]; const D3 g = croix(y.u, y.v); const double e = point(g, d); if (e >= 0) continue; const D3 w = o - y.a, c = croix(w, d); const double x = -point(w, g) / e, r = point(y.v, c) / e, m = -point(y.u, c) / e; if (x < 0 || x > f || r < 0 || m < 0 || r + m > 1) continue; f = x; n = g; oui = true; }
        }
        if (oui) n = unite(n); return oui;
    }
private:
    struct T { D3 a, u, v; }; struct N { float lo[3], hi[3]; uint32_t suite = 0, nombre = 0; }; std::vector<T> tris; std::vector<N> noeuds;
    void batir(uint32_t de, uint32_t a) {
        const uint32_t i = uint32_t(noeuds.size()); noeuds.emplace_back(); double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9}; auto large = [&](D3 p) { const double q[3] = {p.x, p.y, p.z}; for (int c = 0; c < 3; ++c) { lo[c] = std::min(lo[c], q[c]); hi[c] = std::max(hi[c], q[c]); } };
        for (uint32_t t = de; t < a; ++t) { large(tris[t].a); large(tris[t].a + tris[t].u); large(tris[t].a + tris[t].v); } for (int c = 0; c < 3; ++c) { noeuds[i].lo[c] = float(lo[c]) - 1e-6f; noeuds[i].hi[c] = float(hi[c]) + 1e-6f; }
        if (a - de <= 4) { noeuds[i].suite = de; noeuds[i].nombre = a - de; return; }
        int c = 0; for (int k = 1; k < 3; ++k) if (hi[k] - lo[k] > hi[c] - lo[c]) c = k; auto cle = [c](const T& t) { const D3 m = t.a * 3 + t.u + t.v; return c == 0 ? m.x : c == 1 ? m.y : m.z; };
        const uint32_t m = (de + a) / 2; std::nth_element(tris.begin() + de, tris.begin() + m, tris.begin() + a, [&](const T& x, const T& y) { return cle(x) < cle(y); }); batir(de, m); noeuds[i].suite = uint32_t(noeuds.size()); batir(m, a);
    }
};
struct Place { D3 p; double x = 0, y = 0, z = 0, w = 1;  // place et tour d'un corps
    D3 tourner(D3 v) const { const D3 u{x, y, z}, t = croix(u, v) * 2; return v + t * w + croix(u, t); } D3 defaire(D3 v) const { const D3 u{-x, -y, -z}, t = croix(u, v) * 2; return v + t * w + croix(u, t); }
    D3 vers(D3 v) const { return defaire(v - p); } D3 lieu(D3 v) const { return p + tourner(v); } };
/// Un corps qui peut recevoir des grains, photographié entre deux pas : où il est, où il sera à l'image suivante.
struct Obstacle { uint32_t corps; bool fixe; Place de, a; D3 v, lo, hi; std::shared_ptr<const Ecran> ecran; D3 centre; std::function<bool(D3, D3, double&, D3&)> coque;  // sa peau exacte si elle est connue, sinon ses coques
    bool toucher(D3 o, D3 d, double& f, D3& n) const { return ecran ? ecran->toucher(o + centre, d, f, n) : coque(o, d, f, n); } };

/// La gerbe lancée dans le monde. Tout se calcule sur un autre fil ; celui de la simulation ne fait qu'échanger les images.
class Poudre {
public:
    static constexpr double G = 9.81; static constexpr float COTE = .16f; static constexpr uint32_t LIBRE = ~0u;
    /// Place au temps t d'un grain lancé de p à la vitesse v ; l'air le freine.
    static D3 vol(D3 p, D3 v, double tau, double t) { const double k = tau * (1 - std::exp(-t / tau)); return {p.x + v.x * k, p.y + (v.y + G * tau) * k - G * tau * t, p.z + v.z * k}; }
    static D3 allure(D3 v, double tau, double t) { const double k = std::exp(-t / tau); return {v.x * k, (v.y + G * tau) * k - G * tau, v.z * k}; }
    Poudre(const std::vector<Grain>& l, double sol, uint32_t graine) : sol(sol) {  // p et v dans le monde
        Tirage t{graine | 1};
        for (auto& g : l) {
            Etat e; e.g = g; e.fin = g.p; e.rx = t.entre(.2, .6); e.rn = t.entre(.08, .3); e.glisse = t.entre(.06, .2); etats.push_back(e);
            const uint32_t b = uint32_t(forme.sommets.size()), n = g.cotes; const double tour = t.entre(0, 6.28); const float u0 = float(t.un()), v0 = float(t.un()); debuts.push_back(b);
            auto poser = [&](D3 w, D3 nn) { nn = unite(nn); forme.sommets.push_back({v3(w), v3(nn), u0 + float(w.x) / COTE, v0 + float(w.z) / COTE, v3(unite(D3{1, 0, 0} - nn * nn.x)), 0}); };
            poser({g.r * t.entre(-.3, .3), g.h, g.r * t.entre(-.3, .3)}, {0, 1, 0});
            for (uint32_t s = 0; s < n; ++s) { const double a = tour + 2 * M_PI * s / n + t.entre(-.35, .35), w = g.r * t.entre(.75, 1.2); poser({w * std::cos(a), g.h * t.entre(-.05, .35), w * std::sin(a)}, {std::cos(a), .7, std::sin(a)}); }
            for (uint32_t s = 0; s < n; ++s) { const uint32_t a = b + 1 + s, d = b + 1 + (s + 1) % n; for (uint32_t x : {b, d, a}) forme.indices.push_back(x); } for (uint32_t s = 1; s + 1 < n; ++s) for (uint32_t x : {b + 1, b + 1 + s, b + 2 + s}) forme.indices.push_back(x);
        }
        debuts.push_back(uint32_t(forme.sommets.size())); forme.lots = {{0, uint32_t(forme.indices.size()), "brique/coeur"}};
    }
    struct Image { std::vector<Sommet> sommets; bool pose = false; };
    /// De l'instant t, où les corps ont été photographiés, à t + dt.
    Image avancer(double t, double dt, const std::vector<Obstacle>& corps) {
        std::map<uint32_t, const Obstacle*> qui; for (auto& c : corps) qui[c.corps] = &c; Image r; std::atomic<bool> pose{true};
        repartir(etats.size(), 48, [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) { auto& e = etats[i];  // aucun grain n'en regarde un autre
            if (e.perdu) continue;
            if (e.sur != LIBRE) {
                auto it = qui.find(e.sur); if (it != qui.end() && it->second->ecran == e.peau) { if (!it->second->fixe) e.fin = it->second->a.lieu(e.ici); continue; }
                e.sur = LIBRE; e.g.p = e.fin + D3{0, 8e-4, 0}; e.g.v = it != qui.end() ? it->second->v : D3{}; e.glissades = 0; e.t0 = t;  // ce qui le portait vient de casser
            }
            double ta = t; D3 x = vol(e.g.p, e.g.v, e.g.tau, ta - e.t0);
            for (int fois = 0; fois < 4; ++fois) {
                const D3 y = vol(e.g.p, e.g.v, e.g.tau, t + dt - e.t0); double f = 1; const Obstacle* c = nullptr; D3 n;
                for (auto& o : corps) {
                    if (std::max(x.x, y.x) < o.lo.x || std::min(x.x, y.x) > o.hi.x || std::max(x.y, y.y) < o.lo.y || std::min(x.y, y.y) > o.hi.y || std::max(x.z, y.z) < o.lo.z || std::min(x.z, y.z) > o.hi.z) continue;
                    const D3 a = (fois ? o.a : o.de).vers(x), b = o.a.vers(y); D3 m; if (o.toucher(a, b - a, f, m)) { c = &o; n = o.a.tourner(m); e.ici = a + (b - a) * f; }  // vu du corps, qui bouge aussi
                }
                if (!c) { e.fin = y; break; }
                const double ou = ta + f * (t + dt - ta); D3 w = allure(e.g.v, e.g.tau, ou - e.t0) - c->v; const double choc = -point(w, n); e.fin = c->a.lieu(e.ici);
                if (e.g.cotes > 3 && !e.rebond && choc > .4) { e.rebond = true; w = (w + n * choc) * e.rx + n * (choc * e.rn); }
                else if (n.y > .5 || ++e.glissades > 12) { e.sur = c->corps; e.peau = c->ecran; e.de = c->a; break; }
                else w = unite(D3{0, -1, 0} + n * n.y) * e.glisse + n * .04;  // trop raide : il roule vers le bas
                e.g.p = e.fin + n * 2e-4; e.g.v = w + c->v; e.t0 = ou; x = e.g.p; ta = ou; e.fin = x;
            }
            if (e.sur == LIBRE) { if (e.fin.y < sol - 1) e.perdu = true; else pose = false; }
        } });
        r.pose = pose;                r.sommets.resize(forme.sommets.size()); repartir(etats.size(), 256, [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) { const Etat& e = etats[i]; const auto it = e.sur == LIBRE ? qui.end() : qui.find(e.sur); const Place* q = it == qui.end() || it->second->fixe ? nullptr : &it->second->a; poser(i, e.fin, q, e.de, r.sommets); } });
        return r;
    }
    /// Tout est posé : les grains de chaque morceau deviennent un dessin de ce morceau et le suivent partout. Le premier, sans corps, reste sur l'établi.
    std::vector<std::pair<uint32_t, Forme>> partager(const std::vector<Obstacle>& corps) const {
        std::map<uint32_t, const Obstacle*> qui; for (auto& c : corps) if (!c.fixe) qui[c.corps] = &c; std::map<uint32_t, std::vector<size_t>> par; par[LIBRE];
        for (size_t i = 0; i < etats.size(); ++i) if (!etats[i].perdu) par[qui.count(etats[i].sur) ? etats[i].sur : LIBRE].push_back(i);
        std::vector<std::pair<uint32_t, Forme>> r; std::vector<Sommet> tous(forme.sommets.size()); std::vector<size_t> debI(etats.size() + 1); { size_t ind = 0; for (size_t i = 0; i < etats.size(); ++i) { debI[i] = ind; ind += etats[i].g.cotes * 3 + (etats[i].g.cotes - 2) * 3; } } auto faire = [&](uint32_t k, const std::vector<size_t>& l) {
            Forme f; f.lots = forme.lots; const Place rien;
            for (size_t i : l) { if (k == LIBRE) poser(i, etats[i].fin, nullptr, etats[i].de, tous); else poser(i, etats[i].ici, &rien, etats[i].de, tous); const uint32_t b = uint32_t(f.sommets.size()); for (uint32_t j = debuts[i]; j < debuts[i + 1]; ++j) f.sommets.push_back(tous[j]); for (size_t j = debI[i], n = debI[i] + etats[i].g.cotes * 3 + (etats[i].g.cotes - 2) * 3; j < n; ++j) f.indices.push_back(forme.indices[j] - debuts[i] + b); }
            f.lots[0].nombre = uint32_t(f.indices.size()); r.push_back({k, std::move(f)}); };
        faire(LIBRE, par[LIBRE]); for (auto& [k, l] : par) if (k != LIBRE) faire(k, l); return r;
    }
    /// Les grains posés sur ce corps, dans son repère.
    std::vector<Grain> portes(uint32_t corps) const { std::vector<Grain> l; for (auto& e : etats) if (!e.perdu && e.sur == corps) { l.push_back(e.g); l.back().p = e.ici; } return l; }
    Forme forme;
private:
    struct Etat { Grain g; double t0 = 0; uint32_t sur = LIBRE; std::shared_ptr<const Ecran> peau; D3 ici, fin; Place de; double rx = 0, rn = 0, glisse = 0; int glissades = 0; bool rebond = false, perdu = false; };
    void poser(size_t i, D3 p, const Place* q, const Place& de, std::vector<Sommet>& l) const {
        const bool parti = etats[i].perdu; auto t = [&](V3 a) { return q ? v3(q->tourner(de.defaire(d3(a)))) : a; };
        for (uint32_t k = debuts[i]; k < debuts[i + 1]; ++k) { const Sommet& s = forme.sommets[k]; l[k] = s; if (q) { l[k].n = t(s.n); l[k].t = t(s.t); } l[k].p = parti ? v3(p) : v3(p + d3(t(s.p))); }
    }
    std::vector<Etat> etats; double sol; std::vector<uint32_t> debuts;
};
}  // namespace etabli::casse
