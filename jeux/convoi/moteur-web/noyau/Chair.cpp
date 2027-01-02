#include "Chair.hpp"
#include "Chacune.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <unordered_map>

namespace sm {
namespace {
constexpr int COUVERCLE = 4096;  // au-delà, le rang d'un groupe dit de quelle articulation il ferme l'ouverture
V3 plus(V3 a, V3 b, float k = 1) { return {a[0] + k * b[0], a[1] + k * b[1], a[2] + k * b[2]}; }
V3 fois(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float point(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 croix(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 unite(V3 a) { const float l = std::sqrt(point(a, a)); return l > 1e-12f ? fois(a, 1 / l) : V3{0, 1, 0}; }
// Un bruit doux, une bosse par `pas` mètres : le même des deux côtés d'une déchirure.
float hacher(int x, int y, int z) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 0xffff) / 32767.5f - 1; }
float bruit(V3 p, float pas) {
    int i[3]; float f[3]; for (int k = 0; k < 3; ++k) { const float x = p[k] / pas; i[k] = int(std::floor(x)); f[k] = x - i[k]; f[k] = f[k] * f[k] * (3 - 2 * f[k]); }
    float r = 0; for (int c = 0; c < 8; ++c) { const int a = c & 1, b = c >> 1 & 1, d = c >> 2; r += hacher(i[0] + a, i[1] + b, i[2] + d) * (a ? f[0] : 1 - f[0]) * (b ? f[1] : 1 - f[1]) * (d ? f[2] : 1 - f[2]); }
    return r;
}
Poids entre(const Poids& a, const Poids& b, float k) {
    if (!a.souple() || !b.souple()) return a.souple() ? a : b;
    std::pair<float, uint16_t> l[6]; int n = 0;
    auto verser = [&](const Poids& w, float f) {
        const float p[3] = {float(w.a), float(w.b), float(255 - w.a - w.b)};
        for (int i = 0; i < 3; ++i) if (p[i] > 0) { int j = 0; while (j < n && l[j].second != w.os[i]) ++j; if (j == n) l[n++] = {0, w.os[i]}; l[j].first += p[i] * f; }
    };
    verser(a, 1 - k); verser(b, k);
    std::sort(l, l + n, [](auto& x, auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
    n = std::min(n, 3); float s = 0; for (int i = 0; i < n; ++i) s += l[i].first;
    Poids r{}; for (int i = 0; i < 3; ++i) r.os[i] = l[std::min(i, n - 1)].second;
    r.a = n == 1 ? 255 : uint8_t(std::max(1l, std::lround(l[0].first / s * 255))); r.b = n == 1 ? 0 : n == 2 ? uint8_t(255 - r.a) : uint8_t(std::min(std::lround(l[1].first / s * 255), 255l - r.a));
    return r;
}
uint64_t place(V3 p) { uint64_t k = 1469598103934665603ull; for (float x : p) k = (k ^ uint64_t(int64_t(std::lround(x * 2e4f)))) * 1099511628211ull; return k; }
}  // namespace

Couleurs couleursDe(const Actif& a) {
    Couleurs c; for (size_t i = 0; i < a.matieres.size(); ++i) for (auto [n, r] : {std::pair<const char*, int*>{"chair", &c.chair}, {"chair-sombre", &c.sombre}, {"os", &c.os}, {"moelle", &c.moelle}}) if (a.matieres[i].id == n) *r = int(i);
    if (c.sombre < 0) c.sombre = c.chair; if (c.os < 0) c.os = c.chair; if (c.moelle < 0) c.moelle = c.sombre;
    return c;
}

Chair detacher(const Actif& a, const Peau& peau, const Chair::Sommet* s, int m) {
    const auto& g = a.morceaux[m].maillage; Chair r;
    r.sommets.assign(s + g.premierSommet, s + g.premierSommet + g.nombreSommets);
    r.poids.assign(peau.poids.begin() + g.premierSommet, peau.poids.begin() + g.premierSommet + g.nombreSommets);
    for (auto& x : g.groupes) r.groupes.push_back({x.matiere, {peau.indices.begin() + x.premierIndice, peau.indices.begin() + x.premierIndice + x.nombreIndices}});
    return r;
}

Chair tailler(const Chair& t, V3 n, float d, int cote, float dents, const Couleurs& c) {
    auto os = [&](int m) { m %= COUVERCLE; return uint32_t(c && c.os != c.chair && (m == c.os || m == c.moelle)); };
    Chair r; r.taillee = true; std::vector<int> neuf(t.sommets.size(), -1); std::vector<float> h(t.sommets.size());
    for (size_t i = 0; i < h.size(); ++i) {
        const V3& p = t.sommets[i].p; h[i] = point(p, n) - d;
        if (dents > 0 && std::fabs(h[i]) < 2 * dents) h[i] += dents * (.65f * bruit(p, .022f) + .35f * bruit(p, .008f));
        h[i] *= cote; if (std::fabs(h[i]) < 1e-7f) h[i] = cote * 1e-7f;
    }
    auto garder = [&](uint32_t i) { if (neuf[i] < 0) { neuf[i] = int(r.sommets.size()); r.sommets.push_back(t.sommets[i]); r.poids.push_back(t.poids[i]); } return uint32_t(neuf[i]); };
    std::unordered_map<uint64_t, uint32_t> milieux; r.sommets.reserve(t.sommets.size()); r.poids.reserve(t.sommets.size());
    auto couper = [&](uint32_t a, uint32_t b) {
        if (t.sommets[b].p < t.sommets[a].p || (t.sommets[a].p == t.sommets[b].p && b < a)) std::swap(a, b);  // le même calcul des deux côtés et sur les deux bords d'une couture : le même point, au bit près
        const uint64_t cle = uint64_t(a) << 32 | b; if (auto it = milieux.find(cle); it != milieux.end()) return it->second;
        const auto &A = t.sommets[a], &B = t.sommets[b]; const float k = h[a] / (h[a] - h[b]); auto s = A;
        s.p = plus(A.p, plus(B.p, A.p, -1), k); s.n = unite(plus(A.n, plus(B.n, A.n, -1), k));
        for (int i = 0; i < 3; ++i) s.t[i] = A.t[i] + (B.t[i] - A.t[i]) * k;
        for (int i = 0; i < 2; ++i) s.uv[i] = A.uv[i] + (B.uv[i] - A.uv[i]) * k;
        const uint32_t x = uint32_t(r.sommets.size()); r.sommets.push_back(s); r.poids.push_back(entre(t.poids[a], t.poids[b], k)); return milieux[cle] = x;
    };
    for (auto& g : t.groupes) {
        Chair::G x{g.matiere, {}}; x.indices.reserve(g.indices.size()); const uint32_t dur = os(g.matiere);
        for (size_t k = 0; k + 2 < g.indices.size(); k += 3) {
            const uint32_t i[3] = {g.indices[k], g.indices[k + 1], g.indices[k + 2]}; const int nd = (h[i[0]] > 0) + (h[i[1]] > 0) + (h[i[2]] > 0);
            if (!nd) continue;
            if (nd == 3) { for (auto j : i) x.indices.push_back(garder(j)); continue; }
            int s = 0; while ((h[i[s]] > 0) == (h[i[(s + 1) % 3]] > 0) || (h[i[s]] > 0) == (h[i[(s + 2) % 3]] > 0)) ++s;
            const uint32_t a = i[s], b = i[(s + 1) % 3], c = i[(s + 2) % 3], p = couper(a, b), q = couper(a, c);
            if (h[a] > 0) { for (auto j : {garder(a), p, q}) x.indices.push_back(j); r.bords.push_back({p, q, dur}); }
            else { r.bords.push_back({q, p, dur}); const uint32_t B = garder(b), C = garder(c); for (auto j : {p, B, C, p, C, q}) x.indices.push_back(j); }
        }
        if (!x.indices.empty()) r.groupes.push_back(std::move(x));
    }
    return r;
}

namespace {
// L'os d'un segment : un ou deux bâtons, m du patron. Le long de l'axe du membre, décalés du milieu de la chair.
struct Baton { float rayon, x, z; };
std::vector<Baton> batons(int s) {
    switch (s) {
        case 0: return {{.021f, -.045f, 0}, {.013f, .01f, -.085f}, {.013f, .01f, .085f}};
        case 1: case 2: return {{.020f, -.055f, 0}};
        case 3: return {{.017f, -.012f, 0}};
        case 4: return {};
        case 5: case 12: return {{.011f, 0, 0}};
        case 6: case 13: return {{.012f, 0, 0}};
        case 7: case 14: return {{.0075f, .010f, .004f}, {.0065f, -.011f, -.004f}};
        case 9: case 16: return {{.016f, 0, 0}};
        case 10: case 17: return {{.0135f, .010f, 0}, {.0065f, -.014f, .012f}};
        default: return {{.008f, 0, 0}};
    }
}
}  // namespace

// La chair d'une coupe bombe, elle ne se creuse pas : dans une tranche mince, les deux faces se traverseraient.
static float bombe(V3 p, float pas) { return .5f + .5f * bruit(p, pas); }
void refermer(Chair& r, const Actif& a, int segment, const Couleurs& c, const std::function<int(V3)>& couvercle) {
    if (!c) return;
    // Les coutures des images doublent des sommets : une ouverture se cherche sur les places, pas sur les rangs.
    std::unordered_map<uint64_t, uint32_t> places; std::vector<uint32_t> de(r.sommets.size(), ~0u); std::vector<char> dOs(r.sommets.size(), 0);
    auto rang = [&](uint32_t i) { if (de[i] == ~0u) de[i] = places.try_emplace(place(r.sommets[i].p), i).first->second; return de[i]; };
    std::vector<std::pair<uint32_t, uint32_t>> aretes;
    auto noter = [&](uint32_t i, uint32_t j, bool os) { const uint32_t p = rang(i), q = rang(j); if (os) dOs[p] = dOs[q] = 1; if (p != q) aretes.push_back({p, q}); };
    // Un morceau plein qu'un plan vient de couper n'est ouvert que là : le reste de sa surface n'est pas relu.
    if (r.taillee) for (auto& b : r.bords) noter(b[0], b[1], b[2]);
    else for (auto& g : r.groupes) for (size_t k = 0; k + 2 < g.indices.size(); k += 3) for (int e = 0; e < 3; ++e) noter(g.indices[k + e], g.indices[k + (e + 1) % 3], false);
    std::multimap<uint32_t, uint32_t> suite;  // une arête que rien ne longe dans l'autre sens est un bord ; le couvercle la reprend à l'envers
    std::sort(aretes.begin(), aretes.end());
    for (size_t i = 0; i < aretes.size();) { const auto x = aretes[i]; const size_t d = i; while (i < aretes.size() && aretes[i] == x) ++i; const auto y = std::equal_range(aretes.begin(), aretes.end(), std::pair{x.second, x.first}); for (auto n = std::ptrdiff_t(i - d) - (y.second - y.first); n > 0; --n) suite.insert({x.second, x.first}); }
    Chair::G chair{c.chair, {}}, sombre{c.sombre, {}}, os{c.os, {}}, moelle{c.moelle, {}};
    auto ajouter = [&](V3 p, V3 n, const Poids& w) { Chair::Sommet s{p, n, {1, 0, 0, 1}, {p[0] * 6 + p[2] * 3, p[1] * 6}}; const V3 t = unite(croix(n, std::fabs(n[1]) < .9f ? V3{0, 1, 0} : V3{1, 0, 0})); for (int i = 0; i < 3; ++i) s.t[i] = t[i]; r.sommets.push_back(s); r.poids.push_back(w); return uint32_t(r.sommets.size() - 1); };
    auto face = [](Chair::G& g, uint32_t x, uint32_t y, uint32_t z) { g.indices.insert(g.indices.end(), {x, y, z}); };
    while (!suite.empty()) {
        // Deux contours qui se touchent en un point se séparent là.
        std::vector<uint32_t> l; uint32_t ici = suite.begin()->first;
        for (;;) { l.push_back(ici); auto k = suite.find(ici); if (k == suite.end()) { l.clear(); break; } ici = k->second; suite.erase(k); if (auto d = std::find(l.begin(), l.end(), ici); d != l.end()) { for (auto i = l.begin(); i != d; ++i) suite.insert({*i, i + 1 == l.end() ? ici : *(i + 1)}); l.erase(l.begin(), d); break; } }
        if (l.size() < 3) continue;
        V3 m{}, n{}; float tour = 0; auto milieu = [&] { m = {}; for (auto i : l) m = plus(m, r.sommets[i].p, 1.f / l.size()); }; milieu();
        for (size_t i = 0; i < l.size(); ++i) { const V3 p = plus(r.sommets[l[i]].p, m, -1), q = plus(r.sommets[l[(i + 1) % l.size()]].p, m, -1); n = plus(n, croix(p, q), .5f); const V3 e = plus(q, p, -1); tour += std::sqrt(point(e, e)); }
        float aire = std::sqrt(point(n, n)); const bool vieilOs = c.os != c.chair && std::all_of(l.begin(), l.end(), [&](uint32_t i) { return dOs[i]; });
        if (aire < 2e-6f || tour < .008f || vieilOs) { const uint32_t o = ajouter(m, unite(n), r.poids[l[0]]); for (size_t i = 0; i < l.size(); ++i) face(vieilOs ? os : chair, l[i], l[(i + 1) % l.size()], o); continue; }
        n = fois(n, 1 / aire);
        // Là où la peau s'arrête triangle par triangle, son bord va et vient entre deux anneaux : chaque pointe se comble d'abord, et la coupe se ferme sur un bord uni.
        for (int fois_ = 0; fois_ < 3 && !r.taillee && l.size() >= 24; ++fois_) {
            const size_t N = l.size();
            std::vector<uint32_t> o; std::vector<size_t> p; bool avant = false;
            for (size_t i = 0; i < N; ++i) {
                const uint32_t x = l[(i + N - 1) % N], z = l[(i + 1) % N]; const V3 A = plus(r.sommets[x].p, r.sommets[l[i]].p, -1), C = plus(r.sommets[z].p, r.sommets[l[i]].p, -1);
                avant = !avant && !(i + 1 == N && !p.empty() && !p[0]) && point(croix(C, A), n) > 0 && point(A, C) > .1f * std::sqrt(point(A, A) * point(C, C)); if (avant) p.push_back(i); else o.push_back(l[i]);
            }
            if ((fois_ ? 12 : 5) * p.size() <= N) break;
            {
                for (size_t i : p) { uint32_t f[3]; int k = 0; for (uint32_t j : {l[(i + N - 1) % N], l[i], l[(i + 1) % N]}) { const V3 q = r.sommets[j].p; const Poids w = r.poids[j]; f[k++] = ajouter(q, n, w); } face(chair, f[0], f[1], f[2]); }
                l.swap(o); milieu(); n = {}; for (size_t i = 0; i < l.size(); ++i) n = plus(n, croix(plus(r.sommets[l[i]].p, m, -1), plus(r.sommets[l[(i + 1) % l.size()]].p, m, -1)), .5f); aire = std::sqrt(point(n, n)); n = fois(n, 1 / aire);
            }
        }
        const float R = std::sqrt(aire / 3.14159f);
        const bool grande = R > .012f; const bool tete = segment == 4 && R > .05f;
        // Du bord vers le milieu : la peau, un liseré sombre, la chair bosselée ; au milieu l'os, cassé en dents, qui dépasse.
        const size_t N = l.size(); const Poids raide{{uint16_t(segment), uint16_t(segment), uint16_t(segment)}, 255, 0};
        const Poids w0 = r.poids[l[0]].souple() ? raide : r.poids[l[0]];
        const float houle = std::min(.014f, .12f * std::max(0.f, R - .05f));  // un tronc ouvert n'est pas une planche
        auto anneau = [&](float f, float leve, float bosse, bool sien, size_t M = 0) { std::vector<uint32_t> o; M = M ? std::min(M, N) : N; o.reserve(M); for (size_t k = 0; k < M; ++k) { const uint32_t i = l[k * N / M]; const V3 p = plus(m, plus(r.sommets[i].p, m, -1), f); const float plan = point(plus(p, m, -1), n) * (1 - f); o.push_back(ajouter(plus(p, n, leve - plan + bosse * bombe(p, .012f) + houle * std::min(1.f, 3 * (1 - f)) * bombe(p, .034f)), n, sien ? r.poids[i] : w0)); } return o; };
        auto bande = [&](Chair::G& g, const std::vector<uint32_t>& x, const std::vector<uint32_t>& y) {  // vers le milieu, un anneau a moins de points que celui qui l'entoure
            const size_t A = x.size(), B = y.size(); for (size_t i = 0, k = 0; i < A; ++i) { face(g, x[i], x[(i + 1) % A], y[k]); if ((i + 1) * B / A > k) { face(g, x[(i + 1) % A], y[(k + 1) % B], y[k]); ++k; } } };
        auto a0 = anneau(1, 0, 0, true);
        if (!grande) { const uint32_t o = ajouter(m, n, w0); for (size_t i = 0; i < N; ++i) face(chair, a0[i], a0[(i + 1) % N], o); continue; }
        // why: tirés vers le milieu, les anneaux d'une coupe creusée (col, aisselle, tronc fendu en long) repassaient sur eux-mêmes et montraient leur envers. Le bord rentre droit devant lui, jamais plus loin que le milieu de la chair.
        const V3 X0 = unite(croix(std::fabs(n[1]) < .9f ? V3{0, 1, 0} : V3{1, 0, 0}, n)), Y0 = croix(n, X0); std::vector<std::array<float, 2>> q(N), dedans(N); std::vector<float> place(N, 1e9f);
        for (size_t i = 0; i < N; ++i) { const V3 e = plus(r.sommets[l[i]].p, m, -1); q[i] = {point(e, X0), point(e, Y0)}; }
        for (size_t i = 0; i < N; ++i) { const auto &x = q[(i + N - 1) % N], &y = q[(i + 1) % N]; float u = x[1] - y[1], v = y[0] - x[0]; const float L = std::sqrt(u * u + v * v); if (L > 1e-7f) u /= L, v /= L; dedans[i] = {u, v}; }
        for (size_t i = 0; i < N; ++i) for (size_t j = 0; j < N; ++j) { const float u = q[j][0] - q[i][0], v = q[j][1] - q[i][1], d = u * dedans[i][0] + v * dedans[i][1]; if (d > 1e-6f) place[i] = std::min(place[i], (u * u + v * v) / (2 * d)); }
        std::vector<std::array<float, 2>> avant = q; std::vector<float> deja(N, 0);
        auto rentrer = [&](float large, float part, float leve, float bosse, bool sien) {
            std::vector<uint32_t> o; o.reserve(N); std::vector<float> K(N); for (size_t i = 0; i < N; ++i) K[i] = std::min(large, part * place[i]);
            // Au creux d'une dent, deux voisins qui rentrent se croiseraient : ils restent où ils sont.
            auto ou = [&](size_t i) { return std::array<float, 2>{q[i][0] + K[i] * dedans[i][0], q[i][1] + K[i] * dedans[i][1]}; };
            auto sens = [](auto a, auto b, auto c) { return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]); };
            for (int f = 0; f < 6; ++f) { bool croise = false; for (size_t i = 0; i < N; ++i) { const size_t j = (i + 1) % N; const auto u = ou(i), w = ou(j); if (sens(avant[i], avant[j], u) < -1e-10f || sens(avant[j], w, u) < -1e-10f) { const float x = f < 5 ? .5f : 0; K[i] = std::max(K[i] * x, deja[i]); K[j] = std::max(K[j] * x, deja[j]); croise = true; } } if (!croise) break; }
            for (size_t i = 0; i < N; ++i) avant[i] = ou(i); deja = K;
            for (size_t i = 0; i < N; ++i) { const float k = K[i]; const V3 p = plus(plus(r.sommets[l[i]].p, X0, k * dedans[i][0]), Y0, k * dedans[i][1]); const float f = k / large; o.push_back(ajouter(plus(p, n, f * (leve + bosse * bombe(p, .012f))), n, sien ? r.poids[l[i]] : w0)); }
            return o;
        };
        const float b = std::min(.004f, .12f * R), bord = std::min(.0045f, .22f * R); auto a1 = rentrer(bord, .45f, -b * .3f, 0, true); bande(sombre, a0, a1);
        if (tete) { auto o1 = rentrer(.011f, .7f, 0, 0, true); bande(os, a1, o1); a1 = rentrer(.012f, .8f, -.006f, 0, false); bande(moelle, o1, a1); }
        else { auto o1 = rentrer(bord * 1.45f, .7f, b * 1.1f, 2.6f * b, true); bande(chair, a1, o1); a1 = o1; }
        for (size_t i = 0; i < N; ++i) { const V3 e = plus(r.sommets[a1[i]].p, m, -1); q[i] = {point(e, X0), point(e, Y0)}; }
        auto aire2 = [&](size_t i, size_t j, size_t k) { return (q[j][0] - q[i][0]) * (q[k][1] - q[i][1]) - (q[j][1] - q[i][1]) * (q[k][0] - q[i][0]); };
        bool etoile = true; for (size_t i = 0; i < N && etoile; ++i) { const auto &x = q[i], &y = q[(i + 1) % N]; etoile = x[0] * y[1] - x[1] * y[0] > 0; }
        if (etoile) {
            const float dans = std::min(.80f, 1 - 3.2f * bord / R); auto a15 = anneau(dans, b * 1.3f, 3.f * b, false, 48); bande(chair, a1, a15); auto a2 = anneau(.75f * dans, b * .5f, 3.f * b, false, 32), a3 = anneau(.375f * dans, b * .5f, 2.f * b, false, 16); bande(chair, a15, a2); bande(tete ? sombre : chair, a2, a3);
            const uint32_t o = ajouter(plus(m, n, b * .5f), n, w0); for (size_t i = 0; i < a3.size(); ++i) face(chair, a3[i], a3[(i + 1) % a3.size()], o);
        } else {  // du milieu on ne voit pas tout le bord : le plan se remplit oreille par oreille, et ses grands triangles se bossèlent
            std::vector<size_t> av(N), ap(N); for (size_t i = 0; i < N; ++i) av[i] = (i + N - 1) % N, ap[i] = (i + 1) % N;
            auto remplir = [&](auto&& soi, uint32_t x, uint32_t y, uint32_t z, int fois_) -> void {
                const V3 A = r.sommets[x].p, B = r.sommets[y].p, C = r.sommets[z].p; const V3 S = croix(plus(B, A, -1), plus(C, A, -1));
                if (fois_ <= 0 || point(S, S) < 6e-4f * 6e-4f) { face(chair, x, y, z); return; }
                const V3 g = fois(plus(plus(A, B), C), 1 / 3.f); const uint32_t o = ajouter(plus(g, n, 3 * b * bombe(g, .012f) + houle * bombe(g, .034f)), n, w0); soi(soi, x, y, o, fois_ - 1); soi(soi, y, z, o, fois_ - 1); soi(soi, z, x, o, fois_ - 1);
            };
            size_t reste = N, i = 0, tours = 0;
            while (reste > 3) {
                const size_t x = av[i], z = ap[i]; bool oreille = aire2(x, i, z) > 0;
                for (size_t j = ap[z]; oreille && j != x; j = ap[j]) if (aire2(x, i, j) >= 0 && aire2(i, z, j) >= 0 && aire2(z, x, j) >= 0 && q[j] != q[x] && q[j] != q[z] && q[j] != q[i]) oreille = false;
                if (!oreille && ++tours <= reste) { i = z; continue; }
                remplir(remplir, a1[x], a1[i], a1[z], 2); ap[x] = z; av[z] = x; --reste; tours = 0; i = ap[z];  // une sur deux : des triangles moins longs
            }
            remplir(remplir, a1[av[i]], a1[i], a1[ap[i]], 2);
        }
        // Repère du plan : `x` vers l'avant du corps, `z` sur son côté.
        const V3 X = unite(plus(V3{1, 0, 0}, n, -n[0])), Z = croix(X, n); const bool droit = segment >= 12;
        if (std::fabs(n[0]) < .8f || segment > 4) for (auto& t : batons(segment)) {
            const float ray = std::min(t.rayon, .42f * R); V3 o = plus(plus(m, X, t.x), Z, droit ? t.z : -t.z);
            {   // jamais hors de la chair : une coupe de biais ou près d'un bout se resserre
                float libre = 1e9f; const V3 e = plus(o, m, -1); const float L = std::sqrt(point(e, e));
                if (L > 1e-4f) for (auto i : l) { const V3 p = plus(r.sommets[i].p, m, -1); const float u = point(p, e) / L; if (u > .8f * std::sqrt(point(p, p))) libre = std::min(libre, u); }
                if (libre < 1e8f && L > libre - 1.6f * ray) o = plus(m, e, std::max(0.f, libre - 1.6f * ray) / L);
            }
            constexpr int K = 14; const float haut = 2.2f * b + std::min(.022f, .9f * ray + .006f); std::vector<uint32_t> pied, flanc, bord, creux;
            for (int k = 0; k < K; ++k) {
                const float u = 6.2831853f * k / K, cs = std::cos(u), sn = std::sin(u); const V3 e = plus(fois(X, cs), Z, sn), q = plus(o, e, ray); const float dent = .55f + .45f * (k % 2 ? 1 : -.4f) * std::fabs(bruit(q, .005f)) + .35f * bruit(q, .011f);
                pied.push_back(ajouter(plus(q, n, -.006f), e, w0)); const V3 s = plus(q, n, haut * std::max(.25f, dent)); flanc.push_back(ajouter(s, e, w0)); bord.push_back(ajouter(s, n, w0)); creux.push_back(ajouter(plus(plus(o, e, .58f * ray), n, haut * std::max(.2f, dent) - .001f), n, w0));
            }
            const uint32_t fond = ajouter(plus(o, n, haut * .15f), n, w0), dessous = ajouter(plus(o, n, -.006f), fois(n, -1), w0);
            const bool sens = point(croix(X, Z), n) > 0;
            for (int k = 0; k < K; ++k) { int i = k, j = (k + 1) % K; if (!sens) std::swap(i, j); face(os, pied[i], pied[j], flanc[i]); face(os, pied[j], flanc[j], flanc[i]); face(os, bord[i], bord[j], creux[i]); face(os, bord[j], creux[j], creux[i]); face(moelle, creux[i], creux[j], fond); face(os, pied[j], pied[i], dessous); }
        }
    }
    for (auto* g : {&chair, &sombre, &os, &moelle}) if (!g->indices.empty()) {
        if (couvercle) {  // chaque ouverture naturelle garde le nom de son articulation, dans un groupe à part
            std::map<int, std::vector<uint32_t>> l; for (size_t k = 0; k + 2 < g->indices.size(); k += 3) { auto& d = l[couvercle(r.sommets[g->indices[k]].p)]; d.insert(d.end(), {g->indices[k], g->indices[k + 1], g->indices[k + 2]}); }
            for (auto& [j, i] : l) r.groupes.push_back({g->matiere + COUVERCLE * (j + 1), std::move(i)});
            continue;
        }
        auto k = std::find_if(r.groupes.begin(), r.groupes.end(), [&](auto& x) { return x.matiere == g->matiere; });
        if (k == r.groupes.end()) r.groupes.push_back(std::move(*g)); else k->indices.insert(k->indices.end(), g->indices.begin(), g->indices.end());
    }
    (void)a;
}

void doubler(Chair& r, float epais) {
    const uint32_t n = uint32_t(r.sommets.size());
    std::unordered_map<uint64_t, uint32_t> places; places.reserve(n); std::vector<uint32_t> de(n); for (uint32_t i = 0; i < n; ++i) de[i] = places.try_emplace(place(r.sommets[i].p), i).first->second;
    std::vector<uint64_t> aretes; for (auto& g : r.groupes) for (size_t k = 0; k + 2 < g.indices.size(); k += 3) for (int e = 0; e < 3; ++e) aretes.push_back(uint64_t(de[g.indices[k + e]]) << 32 | de[g.indices[k + (e + 1) % 3]]);
    std::sort(aretes.begin(), aretes.end());
    for (uint32_t i = 0; i < n; ++i) { auto s = r.sommets[i]; s.p = plus(s.p, s.n, -epais); s.n = fois(s.n, -1); r.sommets.push_back(s); r.poids.push_back(r.poids[i]); }
    for (auto& g : r.groupes) { const size_t k = g.indices.size(); g.indices.reserve(3 * k); for (size_t i = 0; i + 2 < k; i += 3) for (uint32_t j : {g.indices[i], g.indices[i + 2], g.indices[i + 1]}) g.indices.push_back(j + n);
        for (size_t i = 0; i + 2 < k; i += 3) for (int e = 0; e < 3; ++e) { const uint32_t p = g.indices[i + e], q = g.indices[i + (e + 1) % 3]; if (de[p] != de[q] && !std::binary_search(aretes.begin(), aretes.end(), uint64_t(de[q]) << 32 | de[p])) for (uint32_t j : {q, p, p + n, q, p + n, q + n}) g.indices.push_back(j); }  // le bord de l'étoffe, entre l'endroit et l'envers
    }
}

std::vector<Chair> entiers(const Actif& a, const Chair::Sommet* sommets, const Couleurs& c) {
    if (!a.peau) return {};
    std::vector<Chair> r(a.morceaux.size());
    chacune<1, 2>(r.size(), [&](size_t m) {
        r[m] = detacher(a, *a.peau, sommets, int(m)); if (a.morceaux[m].inertie[0] <= 0) return;
        std::vector<std::pair<int, V3>> bouts; for (auto& k : a.liaisons) if (k.muscle > 0 && (k.a == int(m) || k.b == int(m))) bouts.push_back({k.b, k.lieu});
        refermer(r[m], a, int(m), c, [&](V3 p) { int j = int(m); float pres = 1e9f; for (auto& [k, q] : bouts) { const V3 e = plus(p, q, -1); if (point(e, e) < pres) pres = point(e, e), j = k; } return j; });
    });
    return r;
}

void couper(const Actif& a, const std::vector<Chair>& entiers, const std::vector<Grain>& grains, const std::vector<int>& voulus, float echelle, const Couleurs& c, std::map<int, Chair>& faites) {
    // Le morceau est plein avant chaque coupe : elle ouvre donc toujours un seul contour par os et par chair, qu'on referme aussitôt. Deux frères partagent les coupes de leurs parents.
    std::map<int, std::set<int>> arbres; for (int g : voulus) for (int k = g; grains[k].parent >= 0 && !faites.count(k); k = grains[k].parent) arbres[grains[k].morceau].insert(k);  // un parent a toujours un rang plus petit
    std::vector<std::pair<std::vector<int>, std::vector<Chair*>>> l; for (auto& [m, x] : arbres) { l.push_back({{x.begin(), x.end()}, {}}); for (int k : x) l.back().second.push_back(&faites[k]); }
    std::stable_sort(l.begin(), l.end(), [](auto& x, auto& y) { return x.first.size() > y.first.size(); });
    chacune<1, 2>(l.size(), [&](size_t i) { for (size_t j = 0; j < l[i].first.size(); ++j) {
        const Grain& x = grains[l[i].first[j]]; const bool chair = x.segment(); const Chair& pere = grains[x.parent].parent < 0 ? entiers[x.morceau] : faites.at(x.parent);
        Chair t = tailler(pere, x.coupe.n, x.coupe.d / echelle, x.coupe.cote, chair ? .014f : .013f, c); if (chair) refermer(t, a, x.morceau, c); *l[i].second[j] = std::move(t);
    } });
}
std::vector<Chair> lambeaux(const Actif& a, const std::vector<Chair>& entiers, const std::vector<Grain>& grains, const std::vector<int>& voulus, float echelle, const Couleurs& c, uint32_t arraches, std::map<int, Chair>& faites) {
    couper(a, entiers, grains, voulus, echelle, c, faites);
    std::vector<Chair> r(voulus.size());
    chacune<1, 2>(r.size(), [&](size_t i) {
        const Grain& x = grains[voulus[i]]; Chair& q = r[i]; const Chair& de = x.parent < 0 ? entiers[x.morceau] : faites.at(voulus[i]);
        if (!x.segment()) { q = de; if (x.parent >= 0) doubler(q, .0012f); return; }
        q.sommets = de.sommets; q.poids = de.poids;
        for (auto& u : de.groupes) {  // tant qu'une articulation tient, son couvercle reste au dedans : il percerait la peau en se pliant
            const int j = u.matiere / COUVERCLE - 1, m = u.matiere % COUVERCLE; if (j >= 0) { q.joints |= 1u << j; if (!(arraches >> j & 1)) continue; }
            auto k = std::find_if(q.groupes.begin(), q.groupes.end(), [&](auto& y) { return y.matiere == m; }); if (k == q.groupes.end()) q.groupes.push_back({m, u.indices}); else k->indices.insert(k->indices.end(), u.indices.begin(), u.indices.end());
        }
    });
    return r;
}

Attente etaler(const std::vector<Grain>& grains, const std::vector<int>& manquent, const std::function<bool(int)>& prets, const std::function<bool(int)>& taillee, const std::function<size_t(int)>& sommets, const std::function<float(int)>& loin, size_t budget) {
    auto racine = [&](int g) { while (grains[g].parent >= 0) g = grains[g].parent; return g; };
    std::map<int, std::vector<int>> familles; for (int g : manquent) familles[racine(g)].push_back(g);
    struct F { int racine; float loin; std::vector<int> x; }; std::vector<F> l; for (auto& [k, x] : familles) l.push_back({k, loin(x[0]), std::move(x)});
    std::stable_sort(l.begin(), l.end(), [&](auto& x, auto& y) { return x.loin != y.loin ? x.loin < y.loin : grains[x.racine].volume > grains[y.racine].volume; });
    // Recopier une forme entière coûte à peu près le quart d'une coupe ; ce qui n'est pas coupé se montre tout de suite, il n'y a rien d'autre à montrer à sa place.
    Attente r; size_t pris = 0; std::set<int> copies; bool une = false;
    auto copier = [&](int k) { if (copies.insert(k).second) pris += sommets(racine(k)) / 4, r.faire.push_back(k); };
    for (auto& f : l) for (int g : f.x) if (grains[g].parent < 0) copier(g);
    for (auto& f : l) {
        std::erase_if(f.x, [&](int g) { return grains[g].parent < 0; }); if (f.x.empty()) continue;
        const size_t S = sommets(f.racine); std::set<int> coupes; for (int g : f.x) for (int k = g; grains[k].parent >= 0 && !taillee(k); k = grains[k].parent) coupes.insert(k);
        const size_t tout = coupes.size() * S + f.x.size() * S / 4;
        if (pris + tout <= budget || (!une && coupes.size() < 2)) { une = true; pris += tout; r.faire.insert(r.faire.end(), f.x.begin(), f.x.end()); continue; }
        // Trop pour cette image : ses coupes s'avancent sans se montrer, un parent avant ses fils, et le morceau reste entier jusqu'à la dernière.
        std::set<int> montres; for (int g : f.x) { int k = g; while (grains[k].parent >= 0 && !prets(k)) k = grains[k].parent; if (!montres.insert(k).second) continue; r.montrer.push_back({g, k}); if (!prets(k)) copier(k); }
        for (int k : coupes) { if (une && pris + S > budget) break; une = true; pris += S; r.couper.push_back(k); }
    }
    return r;
}
}  // namespace sm
