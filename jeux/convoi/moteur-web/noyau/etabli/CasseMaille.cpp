// Couper un solide fermé par une nappe : affiner la peau près du trait, la fendre, puis coudre une même face neuve des deux côtés.
#include "CasseMaille.hpp"
#include "CasseFils.hpp"
#include <algorithm>
#include <numeric>
#include <unordered_map>

namespace etabli::casse {
namespace {
/// Une table de paires de rangs vers un rang, à adressage ouvert.
struct Paires {
    std::vector<uint64_t> c; std::vector<uint32_t> v; size_t n = 0;
    explicit Paires(size_t prevu = 256) { size_t t = 64; while (t < prevu * 2) t *= 2; c.assign(t, ~0ull); v.resize(t); }
    static uint64_t cle(uint32_t a, uint32_t b) { return a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; }
    size_t place(uint64_t k) const { size_t i = (k * 0x9E3779B97F4A7C15ull) >> 20 & (c.size() - 1); while (c[i] != ~0ull && c[i] != k) i = (i + 1) & (c.size() - 1); return i; }
    uint32_t* trouver(uint32_t a, uint32_t b) { size_t i = place(cle(a, b)); return c[i] == ~0ull ? nullptr : &v[i]; }
    uint32_t& poser(uint32_t a, uint32_t b, uint32_t x) {
        if (n * 2 >= c.size()) { Paires g(c.size()); for (size_t i = 0; i < c.size(); ++i) if (c[i] != ~0ull) { size_t j = g.place(c[i]); g.c[j] = c[i]; g.v[j] = v[i]; } g.n = n; std::swap(c, g.c); std::swap(v, g.v); }
        uint64_t k = cle(a, b); size_t i = place(k); if (c[i] == ~0ull) { c[i] = k; v[i] = x; ++n; } return v[i];
    }
};
float hache(int x, int y, uint32_t g) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + g * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    return float(h & 0xffffff) / 8388607.5f - 1;
}
Attribut meler(const Attribut& a, const Attribut& b, float f) {
    Attribut r; auto m = [f](float x, float y) { return x + (y - x) * f; };
    r.n = v3(unite(d3({m(a.n.x, b.n.x), m(a.n.y, b.n.y), m(a.n.z, b.n.z)})));
    D3 t{m(a.t.x, b.t.x), m(a.t.y, b.t.y), m(a.t.z, b.t.z)}, n = d3(r.n); r.t = v3(unite(t - n * point(t, n)));
    r.u = m(a.u, b.u); r.v = m(a.v, b.v); r.libre = m(a.libre, b.libre); return r;
}
/// Le volume seul, exactement celui de `peser`.
double mesurer(const Solide& s) { if (s.t.empty()) return 0; const D3 o = s.p[s.t[0].p[0]]; double v = 0; for (auto& t : s.t) v += point(s.p[t.p[0]] - o, croix(s.p[t.p[1]] - o, s.p[t.p[2]] - o)) / 6; return v; }
struct Ouvert { Solide s; std::vector<char> cote; std::vector<P2> ab; std::vector<uint32_t> lieu; size_t peau = 0; };  // cote : 0 dessous, 1 dessus ; triangles ≥ peau : faces neuves

bool ouvrir(const Solide& e, const Nappe& c, Ouvert& r) {
    Solide& s = r.s; s = e;
    std::vector<double> f(s.p.size()); bool bas = false, haut = false;
    repartir(f.size(), 3000, [&](size_t i, size_t j) { for (; i < j; ++i) f[i] = c.phi(s.p[i]); }); for (double x : f) (x < 0 ? bas : haut) = true;
    if (!bas || !haut) return false;
    // Affiner : toute arête longue près du trait se coupe en deux, des deux côtés à la fois.
    const double but = c.pas * 1.3; std::vector<Tri> loin, pres; loin.reserve(s.t.size() + 4096);
    auto utile = [&](const Tri& t) {  // l'arête la plus longue décide : au-delà de sa portée, rien ne se coupera
        double a = f[t.p[0]], b = f[t.p[1]], d = f[t.p[2]], m = std::min({std::fabs(a), std::fabs(b), std::fabs(d)}); if ((a < 0) != (b < 0) || (b < 0) != (d < 0)) return true;
        D3 x = s.p[t.p[1]] - s.p[t.p[0]], y = s.p[t.p[2]] - s.p[t.p[0]], z = y - x; double l = std::max({point(x, x), point(y, y), point(z, z)}); return l > but * but && m * m < .21 * l;
    };
    for (auto& t : s.t) (utile(t) ? pres : loin).push_back(t);
    // Un voisin dont l'arête commune se coupe doit se couper aussi : il porte la même arête longue, donc il est déjà proche.
    for (int tour = 0; tour < 7 && !pres.empty(); ++tour) {
        Paires mp(pres.size()), ma(pres.size()); bool rien = true;
        auto longue = [&](uint32_t i, uint32_t j) {
            D3 q = s.p[i] - s.p[j]; double l = point(q, q); if (l < but * but) return false; double m = std::min(std::fabs(f[i]), std::fabs(f[j]));
            return (f[i] < 0) != (f[j] < 0) || m * m < .2025 * l;
        };
        for (auto& t : pres) for (int k = 0; k < 3; ++k) {
            uint32_t i = t.p[k], j = t.p[(k + 1) % 3]; if (!longue(i, j) || mp.trouver(i, j)) continue;
            D3 m = (s.p[i] + s.p[j]) * .5; mp.poser(i, j, uint32_t(s.p.size())); rien = false; s.p.push_back(m); f.push_back(c.phi(m));
        }
        if (rien) break;
        std::vector<Tri> n; n.reserve(pres.size() * 2);
        for (auto& t : pres) {
            uint32_t P[3], A[3]; int nb = 0;
            for (int k = 0; k < 3; ++k) {
                int l = (k + 1) % 3; auto* q = mp.trouver(t.p[k], t.p[l]); P[k] = q ? *q : ~0u; if (!q) continue; ++nb;
                auto* w = ma.trouver(t.a[k], t.a[l]);
                if (w) A[k] = *w; else { A[k] = uint32_t(s.a.size()); s.a.push_back(meler(s.a[t.a[k]], s.a[t.a[l]], .5f)); ma.poser(t.a[k], t.a[l], A[k]); }
            }
            auto tri = [&](uint32_t p0, uint32_t a0, uint32_t p1, uint32_t a1, uint32_t p2, uint32_t a2) { n.push_back({{p0, p1, p2}, {a0, a1, a2}, t.m}); };
            if (nb == 0) { n.push_back(t); continue; }
            if (nb == 3) {
                for (int k = 0; k < 3; ++k) tri(t.p[k], t.a[k], P[k], A[k], P[(k + 2) % 3], A[(k + 2) % 3]);
                tri(P[0], A[0], P[1], A[1], P[2], A[2]); continue;
            }
            int k = 0; while (nb == 1 ? P[k] == ~0u : P[k] != ~0u) ++k;  // 1 : l'arête coupée ; 2 : celle qui ne l'est pas
            int l = (k + 1) % 3, m = (k + 2) % 3;
            if (nb == 1) { tri(t.p[k], t.a[k], P[k], A[k], t.p[m], t.a[m]); tri(P[k], A[k], t.p[l], t.a[l], t.p[m], t.a[m]); continue; }
            tri(P[l], A[l], t.p[m], t.a[m], P[m], A[m]);
            if (norme(s.p[t.p[k]] - s.p[P[l]]) < norme(s.p[t.p[l]] - s.p[P[m]])) { tri(t.p[k], t.a[k], t.p[l], t.a[l], P[l], A[l]); tri(t.p[k], t.a[k], P[l], A[l], P[m], A[m]); }
            else { tri(t.p[k], t.a[k], t.p[l], t.a[l], P[m], A[m]); tri(t.p[l], t.a[l], P[l], A[l], P[m], A[m]); }
        }
        pres.clear(); for (auto& t : n) (utile(t) ? pres : loin).push_back(t);
    }
    loin.insert(loin.end(), pres.begin(), pres.end()); s.t.swap(loin);
    // Fendre la peau. La même arête donne le même point aux deux triangles qui la portent.
    Paires cp, ca; std::vector<Tri> n; std::vector<std::array<uint32_t, 2>> bord; n.reserve(s.t.size() + 4096);
    const uint32_t p0 = uint32_t(s.p.size());
    auto part = [&](uint32_t i, uint32_t j) { double x = f[i] / (f[i] - f[j]); return std::clamp(x, .06, .94); };
    for (auto& t : s.t) {
        int b = (f[t.p[0]] < 0) + (f[t.p[1]] < 0) + (f[t.p[2]] < 0);
        if (b == 0 || b == 3) { n.push_back(t); r.cote.push_back(b == 0); continue; }
        int k = 0; while ((f[t.p[k]] < 0) != (b == 1)) ++k;  // k : le coin seul de son côté
        int l = (k + 1) % 3, m = (k + 2) % 3; uint32_t P[2], A[2]; const int bouts[2] = {l, m};
        for (int z = 0; z < 2; ++z) {
            uint32_t i = t.p[k], j = t.p[bouts[z]], x = t.a[k], y = t.a[bouts[z]]; if (i > j) { std::swap(i, j); std::swap(x, y); }
            double g = part(i, j);
            if (auto* q = cp.trouver(i, j)) P[z] = *q; else { P[z] = uint32_t(s.p.size()); s.p.push_back(s.p[i] + (s.p[j] - s.p[i]) * g); cp.poser(i, j, P[z]); }
            if (auto* q = ca.trouver(x, y)) A[z] = *q; else { A[z] = uint32_t(s.a.size()); s.a.push_back(meler(s.a[x], s.a[y], float(g))); ca.poser(x, y, A[z]); }
        }
        char seul = b == 1 ? 0 : 1;
        n.push_back({{t.p[k], P[0], P[1]}, {t.a[k], A[0], A[1]}, t.m}); r.cote.push_back(seul);
        if (norme(s.p[P[0]] - s.p[t.p[m]]) < norme(s.p[P[1]] - s.p[t.p[l]])) {
            n.push_back({{P[0], t.p[l], t.p[m]}, {A[0], t.a[l], t.a[m]}, t.m}); n.push_back({{P[0], t.p[m], P[1]}, {A[0], t.a[m], A[1]}, t.m});
        } else { n.push_back({{P[0], t.p[l], P[1]}, {A[0], t.a[l], A[1]}, t.m}); n.push_back({{P[1], t.p[l], t.p[m]}, {A[1], t.a[l], t.a[m]}, t.m}); }
        r.cote.push_back(!seul); r.cote.push_back(!seul);
        // Le dessous parcourt P0→P1 quand son coin est seul : la face neuve, vue du dessus de la nappe, va dans l'autre sens.
        if (b == 1) bord.push_back({P[1] - p0, P[0] - p0}); else bord.push_back({P[0] - p0, P[1] - p0});
    }
    s.t.swap(n); r.peau = s.t.size();
    // La face neuve.
    std::vector<P2> q; q.reserve(s.p.size() - p0 + 4096);
    for (size_t i = p0; i < s.p.size(); ++i) { D3 w = c.carte(s.p[i]) - c.o; q.push_back({point(w, c.u), point(w, c.v)}); }
    const size_t nb = q.size(); std::vector<std::array<uint32_t, 3>> tris;
    // Une nappe déroulée a une couture : un morceau qui la chevauche donnerait un trait qui saute d'un bord à l'autre.
    for (auto& b : bord) { const double l = norme(s.p[p0 + b[0]] - s.p[p0 + b[1]]); if (std::hypot(q[b[0]].x - q[b[1]].x, q[b[0]].y - q[b[1]].y) > 3 * l + 4 * c.pas) return false; }
    if (!trianguler(q, bord, c.pas, tris)) return false;
    for (size_t i = nb; i < q.size(); ++i) s.p.push_back(c.lieu(q[i].x, q[i].y, c.h ? c.h(q[i].x, q[i].y) : 0));
    std::vector<D3> N(q.size()); D3 moyenne;
    for (auto& t : tris) {
        D3 g = croix(s.p[p0 + t[1]] - s.p[p0 + t[0]], s.p[p0 + t[2]] - s.p[p0 + t[0]]); moyenne = moyenne + g;
        for (uint32_t i : t) N[i] = N[i] + g;
    }
    uint8_t m = 0; while (m < s.matieres.size() && s.matieres[m] != c.matiere) ++m;
    if (m == s.matieres.size()) s.matieres.push_back(c.matiere);
    // Part d'épaisseur d'un chant de verre : 0 dehors, 1 dedans, un équilibre entre les deux.
    std::vector<float> ep(q.size(), 0), part2(q.size(), .5f);
    if (c.uv != Nappe::Plan) {
        std::vector<char> fixe(q.size(), 0);
        for (size_t k = 0; k < r.peau; ++k) for (int z = 0; z < 3; ++z) if (s.t[k].p[z] >= p0) {
            size_t i = s.t[k].p[z] - p0; auto& a = s.a[s.t[k].a[z]]; ep[i] = std::max(ep[i], a.libre);
            if (s.t[k].m == m) { if (!fixe[i]) { part2[i] = a.v; } continue; }
            D3 radial = s.p[p0 + i]; radial.y = 0; bool dehors = a.v < .5f; part2[i] = dehors ? 0 : 1; fixe[i] = 1;
        }
        for (size_t i = 0; i < nb; ++i) fixe[i] = 1;
        std::vector<float> so(q.size()), se(q.size()), po(q.size());
        for (int tour = 0; tour < 24; ++tour) {
            std::fill(so.begin(), so.end(), 0.f); std::fill(po.begin(), po.end(), 0.f); std::fill(se.begin(), se.end(), 0.f);
            for (auto& t : tris) for (int z = 0; z < 3; ++z) { uint32_t i = t[z], j = t[(z + 1) % 3]; so[i] += part2[j]; so[j] += part2[i]; se[i] += ep[j]; se[j] += ep[i]; po[i]++; po[j]++; }
            for (size_t i = 0; i < q.size(); ++i) if (!fixe[i] && po[i] > 0) { part2[i] = so[i] / po[i]; ep[i] = se[i] / po[i]; }
        }
    }
    D3 dom{std::fabs(moyenne.x), std::fabs(moyenne.y), std::fabs(moyenne.z)};
    int axe = dom.x > dom.y && dom.x > dom.z ? 0 : dom.y > dom.z ? 1 : 2;
    const uint32_t a0 = uint32_t(s.a.size());
    for (int face = 0; face < 2; ++face) for (size_t i = 0; i < q.size(); ++i) {
        Attribut a; D3 no = unite(N[i]), x = s.p[p0 + i], t;
        if (c.uv == Nappe::Plan) {
            t = axe == 0 ? D3{0, 0, 1} : D3{1, 0, 0};
            a.u = float((axe == 0 ? x.z : x.x) / c.cote); a.v = float((axe == 1 ? x.z : x.y) / c.cote);
        } else if (c.uv == Nappe::Anneau) {  // aller et retour : aucune couture autour du verre
            double g = std::atan2(x.x, x.z), l = std::hypot(x.x, x.z); t = D3{x.z, 0, -x.x} * (g < 0 ? -1 : 1);
            a.u = float(std::fabs(g) * std::max(l, .01) / c.cote); a.v = part2[i]; a.libre = ep[i];
        } else {
            t = c.lieu(q[i].x + 1e-5, q[i].y, 0) - c.lieu(q[i].x - 1e-5, q[i].y, 0);
            a.u = float(q[i].x / c.cote); a.v = part2[i]; a.libre = ep[i];
        }
        a.n = v3(face ? no * -1 : no); a.t = v3(unite(t - no * point(t, no))); s.a.push_back(a);
    }
    const uint32_t nq = uint32_t(q.size());
    for (auto& t : tris) {
        s.t.push_back({{p0 + t[0], p0 + t[1], p0 + t[2]}, {a0 + t[0], a0 + t[1], a0 + t[2]}, m}); r.cote.push_back(0);
        s.t.push_back({{p0 + t[0], p0 + t[2], p0 + t[1]}, {a0 + nq + t[0], a0 + nq + t[2], a0 + nq + t[1]}, m}); r.cote.push_back(1);
    }
    r.ab = std::move(q); r.lieu.resize(r.ab.size()); std::iota(r.lieu.begin(), r.lieu.end(), p0);
    return true;
}
void separer(const Ouvert& o, char cote, std::vector<Solide>& sortie) {
    const Solide& s = o.s; std::vector<uint32_t> pere(s.p.size()); std::iota(pere.begin(), pere.end(), 0u);
    auto racine = [&](uint32_t i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    for (size_t k = 0; k < s.t.size(); ++k) if (o.cote[k] == cote) { uint32_t a = racine(s.t[k].p[0]); for (int z = 1; z < 3; ++z) { uint32_t b = racine(s.t[k].p[z]); if (a != b) pere[b] = a; } }
    std::vector<int> qui(s.p.size(), -1); std::vector<uint32_t> np(s.p.size(), ~0u), na(s.a.size(), ~0u); size_t base = sortie.size();
    for (size_t k = 0; k < s.t.size(); ++k) if (o.cote[k] == cote) {
        uint32_t c = racine(s.t[k].p[0]); if (qui[c] < 0) { qui[c] = int(sortie.size() - base); sortie.emplace_back(); sortie.back().matieres = s.matieres; }
        Solide& d = sortie[base + qui[c]]; Tri t = s.t[k];
        for (int z = 0; z < 3; ++z) {
            if (np[t.p[z]] == ~0u) { np[t.p[z]] = uint32_t(d.p.size()); d.p.push_back(s.p[t.p[z]]); }
            if (na[t.a[z]] == ~0u) { na[t.a[z]] = uint32_t(d.a.size()); d.a.push_back(s.a[t.a[z]]); }
            t.p[z] = np[t.p[z]]; t.a[z] = na[t.a[z]];
        }
        d.t.push_back(t);
    }
    for (size_t i = base; i < sortie.size(); ++i) sortie[i].volume = mesurer(sortie[i]);
}
}  // namespace

double bruit(double x, double y, uint32_t g) {
    double fx = std::floor(x), fy = std::floor(y); int i = int(fx), j = int(fy); x -= fx; y -= fy;
    double a = x * x * x * (x * (x * 6 - 15) + 10), b = y * y * y * (y * (y * 6 - 15) + 10);
    auto coin = [&](int u, int v) { return double(hache(i + u, j + v, g)) * (x - u) + double(hache(i + u, j + v, g ^ 0x5bd1e995u)) * (y - v); };
    double p = coin(0, 0), q = coin(1, 0), r = coin(0, 1), s = coin(1, 1);
    return 1.4 * ((p + (q - p) * a) + ((r + (s - r) * a) - (p + (q - p) * a)) * b);
}

D3 Nappe::carte(D3 p) const {
    if (!axe) return p;
    double c = std::cos(theta0), s = std::sin(theta0);  // angle 0 vers +Z
    return {rayon0 * std::atan2(p.x * c - p.z * s, p.x * s + p.z * c), p.y, std::hypot(p.x, p.z)};
}
D3 Nappe::lieu(double a, double b, double w) const {
    D3 q = o + u * a + v * b + n * w; if (!axe) return q;
    double t = q.x / rayon0 + theta0; return {q.z * std::sin(t), q.y, q.z * std::cos(t)};
}
double Nappe::phi(D3 p) const {
    D3 q = carte(p) - o; double w = point(q, n);
    // Loin des bornes, une distance approchée suffit : seules comptent les valeurs aux bouts d'une arête coupée.
    if (h) { const double loin = 4 * pas, a = point(q, u), c = courbe * a * a, x = w - c; w -= x > hmax + loin ? c + hmax : x < hmin - loin ? c + hmin : h(a, point(q, v)); }
    return w < 0 ? std::min(w, -1e-9) : std::max(w, 1e-9);
}

bool couper(const Solide& s, const Nappe& c, std::vector<Solide>& dessous, std::vector<Solide>& dessus) {
    Ouvert o; if (!ouvrir(s, c, o)) return false;
    const size_t na = dessous.size(), nb = dessus.size(); repartir(2, o.s.t.size() > 4000 ? 1 : 2, [&](size_t i, size_t j) { for (; i < j; ++i) separer(o, char(i), i ? dessus : dessous); });
    // Un volume négatif est un morceau à l'envers : la face neuve est sortie de la matière. La garder créerait de la masse.
    bool sain = true; for (size_t i = na; i < dessous.size(); ++i) sain &= dessous[i].volume > -1e-13; for (size_t i = nb; i < dessus.size(); ++i) sain &= dessus[i].volume > -1e-13;
    if (!sain) { dessous.resize(na); dessus.resize(nb); } return sain;
}

bool fissurer(Solide& s, const Nappe& c, const std::function<double(double, double)>& ouverture) {
    Ouvert o; if (!ouvrir(s, c, o)) return false;
    std::vector<double> w(o.ab.size()); bool rien = true;
    for (size_t i = 0; i < w.size(); ++i) { w[i] = std::max(0., ouverture(o.ab[i].x, o.ab[i].y)); if (w[i] < 1e-7) w[i] = 0; else rien = false; }
    if (rien) return false;
    const uint32_t p0 = o.lieu[0]; std::vector<uint32_t> haut(w.size());
    for (size_t i = 0; i < w.size(); ++i) {
        haut[i] = p0 + uint32_t(i); if (w[i] == 0) continue;
        D3 base = o.s.p[p0 + i], n = unite(c.lieu(o.ab[i].x, o.ab[i].y, 1e-5) - c.lieu(o.ab[i].x, o.ab[i].y, -1e-5)) * (w[i] / 2);
        o.s.p[p0 + i] = base - n; haut[i] = uint32_t(o.s.p.size()); o.s.p.push_back(base + n);
    }
    std::vector<Tri> n; n.reserve(o.s.t.size());
    for (size_t k = 0; k < o.s.t.size(); ++k) {
        Tri t = o.s.t[k];
        if (k >= o.peau && w[t.p[0] - p0] == 0 && w[t.p[1] - p0] == 0 && w[t.p[2] - p0] == 0) continue;
        if (o.cote[k]) for (uint32_t& i : t.p) if (i >= p0 && i - p0 < w.size()) i = haut[i - p0];
        n.push_back(t);
    }
    // Jeter les points que plus rien ne porte.
    Solide r; r.matieres = o.s.matieres; std::vector<uint32_t> np(o.s.p.size(), ~0u), na(o.s.a.size(), ~0u);
    for (auto& t : n) for (int z = 0; z < 3; ++z) {
        if (np[t.p[z]] == ~0u) { np[t.p[z]] = uint32_t(r.p.size()); r.p.push_back(o.s.p[t.p[z]]); }
        if (na[t.a[z]] == ~0u) { na[t.a[z]] = uint32_t(r.a.size()); r.a.push_back(o.s.a[t.a[z]]); }
        t.p[z] = np[t.p[z]]; t.a[z] = na[t.a[z]];
    }
    r.t = std::move(n); s = std::move(r); return true;
}

Solide souder(const Sommet* v, size_t ns, const uint32_t* idx, size_t ni, const std::vector<Lot>& lots, double tol) {
    Solide s; std::vector<uint32_t> qui(ns), ordre(ns); std::iota(ordre.begin(), ordre.end(), 0u);
    std::unordered_map<uint64_t, uint32_t> cases; cases.reserve(ns * 2); std::vector<uint32_t> suite;  // plusieurs points peuvent tenir dans une case
    auto cle = [](int64_t x, int64_t y, int64_t z) { return uint64_t(x & 0x1fffff) << 42 | uint64_t(y & 0x1fffff) << 21 | uint64_t(z & 0x1fffff); };
    for (size_t i = 0; i < ns; ++i) {
        D3 p = d3(v[i].p); int64_t c[3] = {int64_t(std::floor(p.x / tol)), int64_t(std::floor(p.y / tol)), int64_t(std::floor(p.z / tol))}; qui[i] = ~0u;
        for (int k = 0; k < 27 && qui[i] == ~0u; ++k) {  // la case du point d'abord, puis ses voisines
            int j = (k + 13) % 27; auto it = cases.find(cle(c[0] + j % 3 - 1, c[1] + j / 3 % 3 - 1, c[2] + j / 9 - 1));
            if (it != cases.end()) for (uint32_t z = it->second; z != ~0u && qui[i] == ~0u; z = suite[z]) if (norme(s.p[z] - p) < tol) qui[i] = z;
        }
        if (qui[i] == ~0u) { qui[i] = uint32_t(s.p.size()); s.p.push_back(p); auto [it, neuf] = cases.emplace(cle(c[0], c[1], c[2]), qui[i]); suite.push_back(neuf ? ~0u : it->second); it->second = qui[i]; }
        s.a.push_back({v[i].n, v[i].u, v[i].v, v[i].t, v[i].libre});
    }
    for (auto& l : lots) {
        uint8_t m = 0; while (m < s.matieres.size() && s.matieres[m] != l.matiere) ++m;
        if (m == s.matieres.size()) s.matieres.push_back(l.matiere);
        for (size_t k = l.debut; k + 2 < size_t(l.debut) + l.nombre && k + 2 < ni; k += 3) {
            Tri t; t.m = m; for (int z = 0; z < 3; ++z) { t.a[z] = idx[k + z]; t.p[z] = qui[idx[k + z]]; }
            if (t.p[0] != t.p[1] && t.p[1] != t.p[2] && t.p[2] != t.p[0]) s.t.push_back(t);
        }
    }
    return s;
}

Forme forme(const Solide& s, uint32_t id, uint32_t version) {
    Forme f; f.id = id; f.version = version;
    std::unordered_map<uint64_t, uint32_t> vus; vus.reserve(s.a.size() * 2); f.indices.reserve(s.t.size() * 3); f.sommets.reserve(s.a.size());
    for (uint8_t m = 0; m < s.matieres.size(); ++m) {
        uint32_t debut = uint32_t(f.indices.size());
        for (auto& t : s.t) if (t.m == m) for (int z = 0; z < 3; ++z) {
            auto [it, neuf] = vus.try_emplace(uint64_t(t.p[z]) << 32 | t.a[z], uint32_t(f.sommets.size()));
            if (neuf) { auto& a = s.a[t.a[z]]; Sommet x; x.p = v3(s.p[t.p[z]]); x.n = a.n; x.u = a.u; x.v = a.v; x.t = a.t; x.libre = a.libre; f.sommets.push_back(x); }
            f.indices.push_back(it->second);
        }
        if (f.indices.size() > debut) f.lots.push_back({debut, uint32_t(f.indices.size()) - debut, s.matieres[m]});
    }
    return f;
}

Masse peser(const Solide& s) {
    Masse m; if (s.t.empty()) return m;
    D3 o = s.p[s.t[0].p[0]]; double v = 0, q[6] = {}; D3 c;  // autour d'un point du solide : pas de perte par soustraction
    for (auto& t : s.t) {
        D3 a = s.p[t.p[0]] - o, b = s.p[t.p[1]] - o, d = s.p[t.p[2]] - o, k = a + b + d; double w = point(a, croix(b, d)) / 6; v += w; c = c + k * (w / 4);
        auto deux = [&](double ax, double ay, double bx, double by, double cx, double cy, double kx, double ky) { return w / 20 * (kx * ky + ax * ay + bx * by + cx * cy); };
        q[0] += deux(a.x, a.x, b.x, b.x, d.x, d.x, k.x, k.x); q[1] += deux(a.y, a.y, b.y, b.y, d.y, d.y, k.y, k.y); q[2] += deux(a.z, a.z, b.z, b.z, d.z, d.z, k.z, k.z);
        q[3] += deux(a.x, a.y, b.x, b.y, d.x, d.y, k.x, k.y); q[4] += deux(a.y, a.z, b.y, b.z, d.y, d.z, k.y, k.z); q[5] += deux(a.z, a.x, b.z, b.x, d.z, d.x, k.z, k.x);
    }
    m.volume = v; if (std::fabs(v) < 1e-18) return m; c = c * (1 / v); m.centre = o + c;
    double xx = q[0] - v * c.x * c.x, yy = q[1] - v * c.y * c.y, zz = q[2] - v * c.z * c.z;
    m.inertie[0] = yy + zz; m.inertie[1] = zz + xx; m.inertie[2] = xx + yy;
    m.inertie[3] = -(q[3] - v * c.x * c.y); m.inertie[4] = -(q[4] - v * c.y * c.z); m.inertie[5] = -(q[5] - v * c.z * c.x); return m;
}

double volume(const Solide& s) { return s.volume >= 0 ? s.volume : mesurer(s); }

constexpr size_t PAR_BLOC = 64;
Fige::Fige(Solide q) : s(std::move(q)), m(peser(s)), volume(s.volume >= 0 ? s.volume : m.volume) {
    if (s.p.empty()) return; D3 lo = s.p[0], hi = lo;
    for (auto& p : s.p) { etendue = std::max(etendue, norme(p - m.centre)); lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
    const double k = 1023 / std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z, 1e-9}); auto large = [](double a) { uint64_t v = uint64_t(a), r = 0; for (int i = 0; i < 10; ++i) r |= (v >> i & 1) << (3 * i); return r; };
    std::vector<uint64_t> l(s.p.size()); for (size_t i = 0; i < l.size(); ++i) { const D3 a = (s.p[i] - lo) * k; l[i] = (large(a.x) | large(a.y) << 1 | large(a.z) << 2) << 32 | i; } std::sort(l.begin(), l.end());
    ordre.resize(l.size()); for (size_t i = 0; i < l.size(); ++i) {
        const D3 p = s.p[ordre[i] = uint32_t(l[i])]; if (i % PAR_BLOC == 0) blocs.push_back({p, p});
        Bloc& b = blocs.back(); b.lo = {std::min(b.lo.x, p.x), std::min(b.lo.y, p.y), std::min(b.lo.z, p.z)}; b.hi = {std::max(b.hi.x, p.x), std::max(b.hi.y, p.y), std::max(b.hi.z, p.z)};
    }
}
D3 Fige::pres(D3 x) const {
    double b = 1e9; uint32_t qui = ~0u; auto loin = [&](const Bloc& c) { const D3 d{std::max({0., c.lo.x - x.x, x.x - c.hi.x}), std::max({0., c.lo.y - x.y, x.y - c.hi.y}), std::max({0., c.lo.z - x.z, x.z - c.hi.z})}; return point(d, d) * (1 - 1e-12); };
    auto lire = [&](size_t k) { for (size_t i = k * PAR_BLOC, a = std::min(ordre.size(), i + PAR_BLOC); i < a; ++i) { const uint32_t j = ordre[i]; const D3 w = s.p[j] - x; const double l = point(w, w); if (l < b || (l == b && j < qui)) { b = l; qui = j; } } };
    size_t premier = 0; double m0 = 1e9; for (size_t k = 0; k < blocs.size(); ++k) if (const double d = loin(blocs[k]); d < m0) { m0 = d; premier = k; }
    if (blocs.empty()) return x; lire(premier); for (size_t k = 0; k < blocs.size(); ++k) if (k != premier && loin(blocs[k]) <= b) lire(k); return qui == ~0u ? x : s.p[qui];
}
void Fige::portee(D3 o, D3 n, double& lo, double& hi) const {
    lo = 1e9; hi = -1e9; const D3 a{std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)};
    for (size_t k = 0; k < blocs.size(); ++k) {
        const double c = point((blocs[k].lo + blocs[k].hi) * .5 - o, n), e = point((blocs[k].hi - blocs[k].lo) * .5, a) + 1e-12; if (c + e < hi && c - e > lo) continue;
        for (size_t i = k * PAR_BLOC, z = std::min(ordre.size(), i + PAR_BLOC); i < z; ++i) { const double x = point(s.p[ordre[i]] - o, n); lo = std::min(lo, x); hi = std::max(hi, x); }
    }
}

size_t bordsLibres(const Solide& s) {
    std::unordered_map<uint64_t, int> c; c.reserve(s.t.size() * 3); size_t faux = 0;
    for (auto& t : s.t) for (int z = 0; z < 3; ++z) { uint32_t i = t.p[z], j = t.p[(z + 1) % 3]; c[Paires::cle(i, j)] += i < j ? 1 : -1; }
    for (auto& e : c) faux += e.second != 0; return faux;
}

std::vector<std::vector<V3>> coques(const Solide& s, double tranche, const std::vector<double>& niveaux, int points) {
    std::vector<D3> dir{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int i = 0, n = points - 6; i < n; ++i) { double y = 1 - 2 * (i + .5) / n, r = std::sqrt(1 - y * y), t = i * 2.399963; dir.push_back({r * std::cos(t), y, r * std::sin(t)}); }
    std::unordered_map<int, std::vector<uint32_t>> lots;
    for (auto& t : s.t) {
        int k = 0;
        if (tranche > 0 || !niveaux.empty()) {
            D3 c = (s.p[t.p[0]] + s.p[t.p[1]] + s.p[t.p[2]]) * (1. / 3); if (tranche > 0) k = int(std::floor((std::atan2(c.x, c.z) + M_PI) / tranche));
            for (double y : niveaux) k += c.y > y ? 1000 : 0;
        }
        auto& l = lots[k]; l.insert(l.end(), t.p, t.p + 3);
    }
    std::vector<int> ordre; for (auto& l : lots) ordre.push_back(l.first); std::sort(ordre.begin(), ordre.end());
    std::vector<std::vector<V3>> r;
    for (int k : ordre) {
        auto& l = lots[k]; std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end());
        std::vector<uint32_t> pris;
        for (auto& d : dir) { uint32_t m = l[0]; double b = -1e9; for (uint32_t i : l) { double x = point(s.p[i], d); if (x > b) { b = x; m = i; } } pris.push_back(m); }
        std::sort(pris.begin(), pris.end()); pris.erase(std::unique(pris.begin(), pris.end()), pris.end());
        if (pris.size() < 4) continue;
        std::vector<V3> c; for (uint32_t i : pris) c.push_back(v3(s.p[i])); r.push_back(std::move(c));
    }
    return r;
}
}  // namespace etabli::casse
