#pragma once
// Un morceau de brique est trapu : épais en son milieu, sans feuille ni lame. Ici se mesure son épaisseur, sur une grille de petits cubes.
#include "CasseMaille.hpp"
#include "CasseFils.hpp"
#include <algorithm>

namespace etabli::casse {
struct Carrure {
    double volume = 0;
    double epais = 0;      // m, diamètre de la plus grosse boule qui tient dedans
    double large = 0;      // m, sa largeur en travers de la plus courte étendue
    double longue = 0;     // m, sa plus grande étendue
    double lame = 0;       // longueur de la plus longue partie mince, rapportée à l'épaisseur sous laquelle elle est mince
    int noyaux = 1;        // parties épaisses qui ne tiennent entre elles que par du mince
    D3 axe;                // selon sa plus grande étendue
    D3 lameP, lameN;       // où commence cette partie mince, et vers où elle part
    double lameE = 0, lameR = 0;  // m, son épaisseur limite et son rayon à cet endroit
    double rapport() const { return large > 0 ? epais / large : 0; }
    bool plat() const { return epais < .32 * large || epais < .16 * longue; }  // une feuille, une crêpe ou une longue bande
    bool mince() const { return lame > 2.2 || noyaux > 1; }                     // une lame en sort, ou relie deux blocs
};
namespace trapu {
struct Grille {
    int n[3]; double c; D3 o; std::vector<uint8_t> plein; std::vector<float> d2;  // d2 : carré de la distance au vide, en cubes
    size_t en(int x, int y, int z) const { return (size_t(z) * n[1] + y) * n[0] + x; }
    D3 lieu(size_t i) const { const int x = int(i % n[0]), y = int(i / n[0] % n[1]), z = int(i / n[0] / n[1]); return {o.x + (x + .5) * c, o.y + (y + .5) * c, o.z + (z + .5) * c}; }
};
inline Grille remplir(const Solide& s, double c) {
    Grille g; g.c = c; D3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
    for (auto& p : s.p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
    g.o = lo - D3{1, 1, 1} * (c * 1.013); g.n[0] = int((hi.x - lo.x) / c) + 4; g.n[1] = int((hi.y - lo.y) / c) + 4; g.n[2] = int((hi.z - lo.z) / c) + 4;
    std::vector<std::vector<float>> col(size_t(g.n[0]) * g.n[2]);  // une colonne selon y traverse un solide fermé un nombre pair de fois
    for (auto& t : s.t) {
        const D3 a = (s.p[t.p[0]] - g.o) * (1 / c), b = (s.p[t.p[1]] - g.o) * (1 / c), e = (s.p[t.p[2]] - g.o) * (1 / c);
        const int x0 = int(std::floor(std::min({a.x, b.x, e.x}) - .5)), x1 = int(std::ceil(std::max({a.x, b.x, e.x}) - .5)), z0 = int(std::floor(std::min({a.z, b.z, e.z}) - .5)), z1 = int(std::ceil(std::max({a.z, b.z, e.z}) - .5));
        const double det = (b.x - a.x) * (e.z - a.z) - (e.x - a.x) * (b.z - a.z); if (std::fabs(det) < 1e-14) continue;
        for (int z = std::max(0, z0); z <= std::min(g.n[2] - 1, z1); ++z) for (int x = std::max(0, x0); x <= std::min(g.n[0] - 1, x1); ++x) {
            const double X = x + .5 - a.x, Z = z + .5 - a.z, u = (X * (e.z - a.z) - (e.x - a.x) * Z) / det, v = ((b.x - a.x) * Z - X * (b.z - a.z)) / det;
            if (u >= 0 && v >= 0 && u + v < 1) col[size_t(z) * g.n[0] + x].push_back(float(a.y + u * (b.y - a.y) + v * (e.y - a.y)));
        }
    }
    g.plein.assign(size_t(g.n[0]) * g.n[1] * g.n[2], 0);
    for (int z = 0; z < g.n[2]; ++z) for (int x = 0; x < g.n[0]; ++x) { auto& l = col[size_t(z) * g.n[0] + x]; std::sort(l.begin(), l.end()); for (size_t k = 0; k + 1 < l.size(); k += 2) for (int y = std::max(0, int(std::ceil(l[k] - .5))); y <= std::min(g.n[1] - 1, int(std::floor(l[k + 1] - .5))); ++y) g.plein[g.en(x, y, z)] = 1; }
    return g;
}
/// Carré de la distance de chaque cube au plus proche cube où `vrai` tient. Une direction après l'autre ; les rangées entières se comparent d'un coup.
inline std::vector<float> distances(const Grille& g, const std::vector<uint8_t>& vrai) {
    std::vector<float> d(vrai.size()), e(vrai.size()); const int nx = g.n[0], ny = g.n[1], nz = g.n[2];
    for (size_t r = 0; r < d.size(); r += size_t(nx)) {
        float k = 1e5f; for (int x = 0; x < nx; ++x) { k = vrai[r + size_t(x)] ? 0 : k + 1; d[r + size_t(x)] = k; }
        k = 1e5f; for (int x = nx; x-- > 0;) { k = vrai[r + size_t(x)] ? 0 : k + 1; const float q = std::min(k, d[r + size_t(x)]); d[r + size_t(x)] = q >= 1e5f ? 1e9f : q * q; }
    }
    auto passe = [nx](const std::vector<float>& a, std::vector<float>& b, size_t de, size_t pas, int n) {  // n rangées de nx, espacées de `pas`
        for (int y = 0; y < n; ++y) {
            float* o = &b[de + size_t(y) * pas]; std::copy_n(&a[de + size_t(y) * pas], nx, o);
            for (int k = 1; k < n; ++k) {
                const float q = float(k) * float(k); float haut = 0; for (int x = 0; x < nx; ++x) haut = haut < o[x] ? o[x] : haut; if (q >= haut) break;
                for (int z : {y - k, y + k}) if (z >= 0 && z < n) { const float* i = &a[de + size_t(z) * pas]; for (int x = 0; x < nx; ++x) { const float w = i[x] + q; o[x] = w < o[x] ? w : o[x]; } }
            }
        }
    };
    repartir(size_t(nz), 8, [&](size_t i, size_t j) { for (; i < j; ++i) passe(d, e, g.en(0, 0, int(i)), size_t(nx), ny); });
    repartir(size_t(ny), 8, [&](size_t i, size_t j) { for (; i < j; ++i) passe(e, d, g.en(0, int(i), 0), size_t(nx) * size_t(ny), nz); });
    return d;
}
inline std::vector<std::vector<uint32_t>> ilots(const Grille& g, const std::vector<uint8_t>& dans) {  // du plus gros au plus petit
    std::vector<uint8_t> vu(dans.size(), 0); std::vector<std::vector<uint32_t>> r; const int64_t pas[6] = {1, -1, g.n[0], -int64_t(g.n[0]), int64_t(g.n[0]) * g.n[1], -int64_t(g.n[0]) * g.n[1]};
    for (size_t i = 0; i < dans.size(); ++i) if (dans[i] && !vu[i]) { std::vector<uint32_t> l{uint32_t(i)}; vu[i] = 1; for (size_t k = 0; k < l.size(); ++k) for (int64_t p : pas) { const size_t j = size_t(int64_t(l[k]) + p); if (j < dans.size() && dans[j] && !vu[j]) { vu[j] = 1; l.push_back(uint32_t(j)); } } r.push_back(std::move(l)); }
    std::stable_sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.size() > b.size(); }); return r;
}
}  // namespace trapu

/// `lames` faux : seulement épaisseur et étendues, bien plus vite.
inline Carrure carrure(const Solide& s, bool lames = true) {
    using namespace trapu;     Carrure r; const Masse m = peser(s); r.volume = m.volume; if (m.volume <= 0 || s.p.empty()) return r;
    // Les trois étendues : la plus courte direction sur une centaine, puis les deux autres en travers d'elle.
    std::vector<D3> dir; for (int i = 0; i < 128; ++i) { const double y = (i + .5) / 128, q = std::sqrt(1 - y * y), a = i * 2.39996323; dir.push_back({q * std::cos(a), y, q * std::sin(a)}); } for (D3 e : {D3{1, 0, 0}, D3{0, 1, 0}, D3{0, 0, 1}}) dir.push_back(e);
    std::vector<D3> q; const size_t saut = std::max<size_t>(1, s.p.size() / 3000); for (size_t i = 0; i < s.p.size(); i += saut) q.push_back(s.p[i]);
    auto etendue = [&](D3 n) { double lo = 1e9, hi = -1e9; for (auto& p : q) { const double w = point(p, n); lo = std::min(lo, w); hi = std::max(hi, w); } return hi - lo; };
    double mince = 1e9; D3 n; for (auto& e : dir) if (const double w = etendue(e); w < mince) { mince = w; n = e; }
    D3 u, v; repere(n, u, v); r.large = 1e9; double la = 0; for (int k = 0; k < 24; ++k) { const double a = M_PI * k / 24; if (const double w = etendue(u * std::cos(a) + v * std::sin(a)); w < r.large) { r.large = w; la = a; } } r.axe = v * std::cos(la) - u * std::sin(la); r.longue = etendue(r.axe); r.large = std::max(mince, r.large);
    Grille g = remplir(s, std::max({mince / 16, std::cbrt(r.longue * r.large * mince / (m.volume < 5e-6 ? 40000 : lames ? 100000 : 50000)), 1e-4})); std::vector<uint8_t> vide(g.plein.size()); for (size_t i = 0; i < vide.size(); ++i) vide[i] = !g.plein[i];
    g.d2 = distances(g, vide); float haut = 0; for (size_t i = 0; i < g.d2.size(); ++i) if (g.plein[i]) haut = std::max(haut, g.d2[i]);
    r.epais = std::max(0., 2 * std::sqrt(double(haut)) - 1) * g.c; if (!lames || haut < 9) return r;
    // Une boule d'un cinquième de l'épaisseur passe partout dans un bloc ; où elle ne passe pas, la matière est mince. Un coin vif l'est un peu, une lame longtemps.
    const float R = std::max(2.f, .2f * std::sqrt(haut)); std::vector<uint8_t> coeur(g.plein.size()); for (size_t i = 0; i < coeur.size(); ++i) coeur[i] = g.plein[i] && g.d2[i] >= R * R;
    auto noy = ilots(g, coeur); r.noyaux = 0; for (auto& l : noy) if (double(l.size()) * g.c * g.c * g.c > .002 * r.volume) ++r.noyaux; r.noyaux = std::max(1, r.noyaux);
    std::vector<uint8_t> gros(g.plein.size(), 0); if (!noy.empty()) for (uint32_t i : noy[0]) gros[i] = 1;  // ce qui tient au plus gros noyau
    const auto loin = distances(g, gros); std::vector<uint8_t> reste(g.plein.size()); for (size_t i = 0; i < reste.size(); ++i) reste[i] = g.plein[i] && loin[i] > (R + 1.2f) * (R + 1.2f);
    for (auto& l : ilots(g, reste)) {
        float p = 0; for (uint32_t i : l) p = std::max(p, loin[i]); const double longueur = (std::sqrt(p) - R) / (2 * R); if (longueur <= r.lame) continue;
        r.lame = longueur; D3 tout, pied; double nb = 0; for (uint32_t i : l) { tout = tout + g.lieu(i); if (loin[i] < (R + 2.6f) * (R + 2.6f)) { pied = pied + g.lieu(i); ++nb; } } tout = tout * (1. / double(l.size())); pied = nb > 0 ? pied * (1 / nb) : tout;
        double ray = 0; for (uint32_t i : l) if (loin[i] < (R + 2.6f) * (R + 2.6f)) ray = std::max(ray, norme(g.lieu(i) - pied)); r.lameP = pied; r.lameN = unite(tout - pied); r.lameE = 2 * R * g.c; r.lameR = ray;
    }
    return r;
}
}  // namespace etabli::casse
