#include "Tole.hpp"
#pragma clang diagnostic ignored "-Wpsabi"  // ces vecteurs ne sortent pas d'ici
#include <algorithm>
#include <cstring>
#if defined(_M_X64) || (defined(__x86_64__) && !defined(__clang__))
#include "../Quatre.hpp"
#define TOLE_SSE2
#endif
#include "CasseFils.hpp"

namespace etabli::casse {
namespace {
constexpr double LIMITE = 400e6, YOUNG = 2e11, DECHIRE = 60e3, ALPHA = .6;
double angle(D3 p1, D3 p2, D3 p3, D3 p4) {  // dièdre autour de p1p2, 0 à plat, positif d'un côté
    D3 e = p2 - p1, n1 = croix(e, p3 - p1), n2 = croix(p4 - p1, e); double l = norme(e);
    return std::atan2(point(croix(n1, n2), e) / l, point(n1, n2));
}
D3 tourner(D3 a, D3 b, D3 v) {  // la rotation la plus courte de a vers b, appliquée à v
    D3 c = croix(a, b); double d = point(a, b); if (d < -.9999) return v * -1; return v + croix(c, v) + croix(c, croix(c, v)) * (1 / (1 + d));
}
constexpr uint8_t VEILLE = 24; constexpr double BOUGE = 1e-5;
// Quatre contraintes à la fois, en simple précision : au dixième de mètre, le dernier bit vaut quelques nanomètres. Chaque nœud tient dans un vecteur, son poids au bout.
#ifdef TOLE_SSE2
using Quatre = sm::Quatre;
using Masque = sm::Vrai;
#define ICI inline
ICI Quatre operator-(Quatre a) { return _mm_xor_ps(a.v, _mm_set1_ps(-0.f)); }
ICI Quatre& operator-=(Quatre& a, Quatre b) { return a = a - b; }
ICI Masque& operator&=(Masque& a, Masque b) { return a = a & b; }
#else
typedef float Quatre __attribute__((vector_size(16))); typedef int Masque __attribute__((vector_size(16)));
#define ICI __attribute__((always_inline)) inline
#endif
struct D4 { Quatre x, y, z; };
ICI D4 operator+(const D4& a, const D4& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
ICI D4 operator-(const D4& a, const D4& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
ICI D4 operator*(const D4& a, const Quatre& k) { return {a.x * k, a.y * k, a.z * k}; }
ICI Quatre point(const D4& a, const D4& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
ICI D4 croix(const D4& a, const D4& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
#ifdef TOLE_SSE2
ICI Quatre racine(const Quatre& a) { return sm::racines(a); }
ICI Quatre choisir(const Masque& m, const Quatre& a, const Quatre& b) { return sm::ou(m, a, b); }
ICI bool aucun(const Masque& m) { return !_mm_movemask_epi8(m.v); }
#else
ICI Quatre racine(const Quatre& a) {
#if __has_builtin(__builtin_elementwise_sqrt)
    return __builtin_elementwise_sqrt(a);
#else
    return {__builtin_sqrtf(a[0]), __builtin_sqrtf(a[1]), __builtin_sqrtf(a[2]), __builtin_sqrtf(a[3])};
#endif
}
ICI Quatre choisir(const Masque& m, const Quatre& a, const Quatre& b) { return Quatre((m & Masque(a)) | (~m & Masque(b))); }
typedef long long Deux __attribute__((vector_size(16))); ICI bool aucun(const Masque& m) { const Deux q = Deux(m); return !(q[0] | q[1]); }
#endif
ICI Quatre partout(float a) { return {a, a, a, a}; }
ICI D4 choisir(const Masque& m, const D4& a, const D4& b) { return {choisir(m, a.x, b.x), choisir(m, a.y, b.y), choisir(m, a.z, b.z)}; }
ICI void tourner(const Quatre& a, const Quatre& b, const Quatre& c, const Quatre& d, Quatre* r) {
#ifdef TOLE_SSE2
    __m128 x = a.v, y = b.v, z = c.v, w = d.v;
    _MM_TRANSPOSE4_PS(x,y,z,w);
    r[0] = x; r[1] = y; r[2] = z; r[3] = w;
#else
    const Quatre p = __builtin_shufflevector(a, b, 0, 4, 1, 5), q = __builtin_shufflevector(c, d, 0, 4, 1, 5), s = __builtin_shufflevector(a, b, 2, 6, 3, 7), t = __builtin_shufflevector(c, d, 2, 6, 3, 7);
    r[0] = __builtin_shufflevector(p, q, 0, 1, 4, 5); r[1] = __builtin_shufflevector(p, q, 2, 3, 6, 7); r[2] = __builtin_shufflevector(s, t, 0, 1, 4, 5); r[3] = __builtin_shufflevector(s, t, 2, 3, 6, 7);
#endif
}
struct N4 { D4 p; Quatre w; };
ICI N4 lire(const float* x, int a, int b, int c, int d) { Quatre q[4], r[4]; const int k[4] = {a, b, c, d}; for (int i = 0; i < 4; ++i) std::memcpy(&q[i], x + 4 * k[i], 16); tourner(q[0], q[1], q[2], q[3], r); return {{r[0], r[1], r[2]}, r[3]}; }
}  // namespace

std::vector<Plan> plans(const std::vector<V3>& coque) {
    std::vector<D3> p; for (auto& q : coque) { D3 x = d3(q); bool vu = false; for (auto& y : p) vu |= norme(x - y) < 1e-6; if (!vu) p.push_back(x); }
    std::vector<Plan> r; const int n = int(p.size());
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) for (int k = j + 1; k < n; ++k) {
        D3 g = croix(p[j] - p[i], p[k] - p[i]); double l = norme(g); if (l < 1e-10) continue; g = g * (1 / l); double d = point(g, p[i]); bool a = false, b = false;
        for (auto& q : p) { double z = point(g, q) - d; a |= z > 2e-6; b |= z < -2e-6; if (a && b) break; }
        if (a && b) continue; if (a) { g = g * -1; d = -d; }
        bool vu = false; for (auto& e : r) vu |= point(e.n, g) > .9999; if (!vu) r.push_back({g, d});
    }
    return r;
}

Tole::Tole(Solide fine, double R, double H, double yf, double ep, uint32_t g) : peau(std::move(fine)), e(ep), graine(g) {
    Tirage t{g | 1};
    // La toile : un tube, et un fond en anneaux qui reprend la dernière rangée du tube. Un rien d'inégal, sinon les plis seraient parfaits.
    for (int j = 0; j <= ny; ++j) for (int i = 0; i < nt; ++i) { double a = 2 * M_PI * (i + (j & 1) * .5) / nt, r = R + t.entre(-.00012, .00012); x.push_back({r * std::sin(a), yf + (H - yf) * j / ny, r * std::cos(a)}); }
    for (int j = 0; j < ny; ++j) for (int i = 0; i < nt; ++i) {
        int k = (i + 1) % nt, a = j * nt + i, b = j * nt + k, c = a + nt, d = b + nt;
        if (j & 1) { tri.push_back({a, b, d}); tri.push_back({a, d, c}); } else { tri.push_back({a, b, c}); tri.push_back({b, d, c}); }
    }
    int avant = 0, navant = nt; const int f0 = int(x.size());
    for (int k = nr - 1; k >= 0; --k) {
        int n = k ? std::max(6, int(std::lround(double(nt) * k / nr))) : 1, base = int(x.size()); double r = R * k / nr;
        for (int i = 0; i < n; ++i) { double a = 2 * M_PI * i / n; x.push_back({r * std::sin(a), yf + .0012 * (1 - r * r / (R * R)), r * std::cos(a)}); }  /* un rien bombé : il flambe d'un seul côté */
        for (int i = 0, j = 0; i < navant || (k && j < n);) {  // couture de deux anneaux de comptes différents
            bool dehors = !k || j >= n || (i < navant && (i + .5) / navant < (j + .5) / n);
            if (dehors) { tri.push_back({avant + (i + 1) % navant, avant + i, base + (k ? j % n : 0)}); ++i; } else { tri.push_back({avant + i % navant, base + j, base + (j + 1) % n}); ++j; }
        }
        avant = base; navant = n;
    }
    x0 = x; eveil.assign(x.size(), 0); sale.assign(x.size(), 1); v.assign(x.size(), {}); w.assign(x.size(), 1);
    std::vector<std::array<int, 4>> l;  // petite extrémité, grande, opposé, triangle
    for (int k = 0; k < int(tri.size()); ++k) for (int z = 0; z < 3; ++z) { int a = tri[k][z], b = tri[k][(z + 1) % 3], c = tri[k][(z + 2) % 3]; l.push_back({std::min(a, b), std::max(a, b), c, a < b}); }
    std::sort(l.begin(), l.end());
    for (size_t i = 0; i < l.size();) {
        size_t j = i + 1; while (j < l.size() && l[j][0] == l[i][0] && l[j][1] == l[i][1]) ++j;
        int a = l[i][0], b = l[i][1]; double L = norme(x[a] - x[b]), s = 0; for (size_t k = i; k < j; ++k) s += norme(croix(x[b] - x[a], x[l[k][2]] - x[a])) / 2 / 3;
        aretes.push_back({a, b, float(L), float(L), float(s * 2 / L)});
        if (j == i + 2) { int c = l[i][3] ? l[i][2] : l[i + 1][2], d = l[i][3] ? l[i + 1][2] : l[i][2]; plis.push_back({a, b, c, d, float(angle(x[a], x[b], x[c], x[d])), float(L), float(s * 3 / L)}); }
        i = j;
    }
    for (auto& p : plis) { p.r0 = p.t0; p.borne = std::max({p.a, p.b}) < f0 ? 2.3f : 1.1f; /* plus serré, le fond se retournerait entre deux nœuds */ p.c0 = std::cos(p.t0); p.s0 = std::sin(p.t0); }
    // Un ordre brassé : l'effort se répand de tous les côtés à la fois, sans sens préféré.
    for (size_t i = aretes.size(); i > 1; --i) std::swap(aretes[i - 1], aretes[size_t(t.un() * double(i))]);
    for (size_t i = plis.size(); i > 1; --i) std::swap(plis[i - 1], plis[size_t(t.un() * double(i))]);
    auto auFond = [&](int a, int b) { return (a < nt || a >= f0) && (b < nt || b >= f0); };  // le fond en tête : il se résout plusieurs fois par pas, un disque transmet l'effort d'un bord à l'autre
    fondA = size_t(std::stable_partition(aretes.begin(), aretes.end(), [&](auto& q) { return auFond(q.a, q.b); }) - aretes.begin()); fondP = size_t(std::stable_partition(plis.begin(), plis.end(), [&](auto& q) { return auFond(q.a, q.b) && auFond(q.c, q.d); }) - plis.begin());
    { auto quatre = [](const Pli& p) { return std::array<int, 4>{p.a, p.b, p.c, p.d}; }; auto deux = [](const Arete& a) { return std::array<int, 2>{a.a, a.b}; }; plisTout = ranger(plis, plis.size(), x.size(), quatre); plisFond = ranger(plis, fondP, x.size(), quatre); aretesTout = ranger(aretes, aretes.size(), x.size(), deux); aretesFond = ranger(aretes, fondA, x.size(), deux);
      // Rangés en mémoire comme ils se calculent.
      auto suivre = [](auto& l, Vagues& tout, Vagues& fond) { auto neuf = l; std::vector<uint32_t> ou(l.size()); for (uint32_t i = 0; i < tout.ordre.size(); ++i) { neuf[i] = l[tout.ordre[i]]; ou[tout.ordre[i]] = i; tout.ordre[i] = i; } l = std::move(neuf); for (auto& k : fond.ordre) k = ou[k]; };
      suivre(plis, plisTout, plisFond); suivre(aretes, aretesTout, aretesFond); }
    for (int i = 0; i < nt; ++i) w[i] = .5f, w[ny * nt + i] = .5f;  // sertis : plus lourds
    // Chaque sommet de la peau s'accroche au triangle le plus proche de la toile.
    std::vector<D3> n; normales(x, n); liens.resize(peau.p.size()); trace.assign(peau.p.size(), 0);
    rayon = R; haut = H; creux = yf; for (size_t i = 0; i < peau.p.size(); ++i) liens[i] = accrocher(peau.p[i], n);
    geo0.assign(peau.p.size(), {}); for (auto& q : peau.t) { D3 N = croix(peau.p[q.p[1]] - peau.p[q.p[0]], peau.p[q.p[2]] - peau.p[q.p[0]]); for (uint32_t k : q.p) geo0[k] = geo0[k] + N; } for (auto& q : geo0) q = unite(q);
}
/// Le triangle de la toile au repos qui porte ce point, et l'écart qui le remet exactement à sa place.
Tole::Lien Tole::accrocher(D3 q, const std::vector<D3>& n) const {
    const auto& x = x0; const double R = rayon, H = haut, yf = creux;
 double r = std::hypot(q.x, q.z); bool mur = R - r < (q.y > yf ? q.y - yf : .0022);  // plus bas que le fond et loin du bord : ses moulures
        int de = 0, a = int(tri.size());
        if (mur) { int j = std::clamp(int((q.y - yf) / (H - yf) * ny), 0, ny - 1); de = j * nt * 2; a = de + nt * 2; } else de = ny * nt * 2;
        double mieux = 1e9; Lien b{};
        for (int k = de; k < a; ++k) {
            D3 A = x[tri[k][0]], B = x[tri[k][1]], C = x[tri[k][2]]; if (norme(q - A) > .02) continue;
            D3 N = croix(B - A, C - A); double N2 = point(N, N); double c0 = point(croix(C - B, q - B), N) / N2, c1 = point(croix(A - C, q - C), N) / N2, c2 = 1 - c0 - c1;
            double d = std::max({0., -c0, -c1, -c2}) * 10 + std::fabs(point(q - A, N)) / std::sqrt(N2) * .01; if (d < mieux) { mieux = d; b.t = k; b.b[0] = float(c0); b.b[1] = float(c1); b.b[2] = float(c2); }
        }
    { float S = 0; for (float& z : b.b) S += z = std::clamp(z, 0.f, 1.f); for (float& z : b.b) z /= S; }  // jamais hors de son triangle : au premier pli, le point partirait au loin
    auto& T = tri[b.t]; D3 no = unite(n[T[0]] * b.b[0] + n[T[1]] * b.b[1] + n[T[2]] * b.b[2]), u = x[T[1]] - x[T[0]]; u = unite(u - no * point(u, no)); const D3 s = croix(no, u), m = q - porter(b, x, n);
    b.r = {float(point(m, u)), float(point(m, s)), float(point(m, no))}; return b;
}
void Tole::normales(const std::vector<D3>& p, std::vector<D3>& n) const {
    n.assign(p.size(), {}); for (auto& q : tri) { D3 N = croix(p[q[1]] - p[q[0]], p[q[2]] - p[q[0]]); for (int k : q) n[k] = n[k] + N; } for (auto& q : n) q = unite(q);
}
D3 Tole::habit(size_t i, const std::vector<D3>& n) const { return porter(liens[i], x, n); }
D3 Tole::porter(const Lien& l, const std::vector<D3>& x, const std::vector<D3>& n) const {
    auto& q = tri[l.t]; D3 A = x[q[0]], B = x[q[1]], C = x[q[2]], m = A * l.b[0] + B * l.b[1] + C * l.b[2];
    D3 c = n[q[0]] * (l.b[0] * point(m - A, n[q[0]])) + n[q[1]] * (l.b[1] * point(m - B, n[q[1]])) + n[q[2]] * (l.b[2] * point(m - C, n[q[2]]));
    D3 no = unite(n[q[0]] * l.b[0] + n[q[1]] * l.b[1] + n[q[2]] * l.b[2]), u = B - A; u = unite(u - no * point(u, no)); D3 s = croix(no, u);
    return m - c * ALPHA + u * l.r.x + s * l.r.y + no * l.r.z;
}
void Tole::habiller(std::vector<D3>& p) const { std::vector<D3> n; normales(x, n); p.resize(liens.size()); for (size_t i = 0; i < liens.size(); ++i) p[i] = habit(i, n); }

template <class T, class N> Tole::Vagues Tole::ranger(const std::vector<T>& l, size_t n, size_t noeuds, N deNoeuds) {
    std::vector<uint32_t> derniere(noeuds, 0), vague(n); uint32_t combien = 0;
    for (size_t i = 0; i < n; ++i) { uint32_t v = 0; for (int k : deNoeuds(l[i])) v = std::max(v, derniere[size_t(k)]); vague[i] = v; for (int k : deNoeuds(l[i])) derniere[size_t(k)] = v + 1; combien = std::max(combien, v + 1); }
    Vagues r; r.bornes.assign(combien + 1, 0); for (uint32_t v : vague) ++r.bornes[v + 1]; for (size_t i = 1; i < r.bornes.size(); ++i) r.bornes[i] += r.bornes[i - 1];
    r.ordre.resize(n); auto ou = r.bornes; for (size_t i = 0; i < n; ++i) r.ordre[ou[vague[i]]++] = uint32_t(i); return r;
}
void Tole::plierVague(const Vagues& z) {
    float* f = souple.data();
    auto quatre = [&](const uint32_t* q, int n) {
        const Pli &p0 = plis[q[0]], &p1 = plis[q[1]], &p2 = plis[q[2]], &p3 = plis[q[3]];
        const N4 N[4] = {lire(f, p0.a, p1.a, p2.a, p3.a), lire(f, p0.b, p1.b, p2.b, p3.b), lire(f, p0.c, p1.c, p2.c, p3.c), lire(f, p0.d, p1.d, p2.d, p3.d)}; const Quatre c0 = {p0.c0, p1.c0, p2.c0, p3.c0}, s0 = {p0.s0, p1.s0, p2.s0, p3.s0};
        const D4 P2 = N[1].p - N[0].p, P3 = N[2].p - N[0].p, P4 = N[3].p - N[0].p, n1 = croix(P2, P3), n2 = croix(P4, P2); const Quatre L2 = point(P2, P2), L = racine(L2), a1 = point(n1, n1), a2 = point(n2, n2), i1 = 1 / a1, i2 = 1 / a2, iL = 1 / L2;
        const Quatre in = racine(i1 * i2), sn = point(croix(n1, n2), P2) * (L * iL * in), cs = point(n1, n2) * in, se = sn * c0 - cs * s0, ce = cs * c0 + sn * s0, ec = choisir(ce > 0, se * (1 + se * se * (1.f / 6)), choisir(se > 0, partout(1.2f), partout(-1.2f)));
        Masque oui = ~((a1 < 1e-16f) | (a2 < 1e-16f)) & ~((ec < 2e-3f) & (-ec < 2e-3f)); if (aucun(oui)) return;
        const D4 gc = n1 * (-L * i1), gd = n2 * (-L * i2); const Quatre s1 = point(P3, P2) * iL, s2 = point(P4, P2) * iL; const D4 gb = gc * -s1 + gd * -s2, ga = (gb + gc + gd) * partout(-1);
        const Quatre l[4] = {point(ga, ga), point(gb, gb), point(gc, gc), point(gd, gd)}, D = N[0].w * l[0] + N[1].w * l[1] + N[2].w * l[2] + N[3].w * l[3]; oui &= ~(D < 1e-12f); if (aucun(oui)) return;
        const Quatre v = -.35f * ec, k = choisir(v < -.35f, partout(-.35f), choisir(v > .35f, partout(.35f), v)) / D, k2 = k * k; const D4* G[4] = {&ga, &gb, &gc, &gd};
        for (int j = 0; j < 4; ++j) {
            const D4 y = choisir(oui, N[j].p + *G[j] * (k * N[j].w), N[j].p); const Masque e = oui & (l[j] * k2 > float(BOUGE * BOUGE)); const bool calme = aucun(e); Quatre r[4]; tourner(y.x, y.y, y.z, N[j].w, r);
            for (int m = 0; m < n; ++m) { const Pli& p = plis[q[m]]; const size_t i = size_t(j == 0 ? p.a : j == 1 ? p.b : j == 2 ? p.c : p.d); std::memcpy(f + 4 * i, &r[m], 16); if (!calme && e[m]) eveil[i] = VEILLE; }
        }
    };
    for (size_t v = 0; v + 1 < z.bornes.size(); ++v) {
        uint32_t q[4]; int n = 0; for (uint32_t i = z.bornes[v]; i < z.bornes[v + 1]; ++i) { const uint32_t c = z.ordre[i]; const Pli& p = plis[c]; if (!(eveil[size_t(p.a)] | eveil[size_t(p.b)] | eveil[size_t(p.c)] | eveil[size_t(p.d)])) continue; q[n++] = c; if (n == 4) { quatre(q, 4); n = 0; } }
        if (n) { for (int k = n; k < 4; ++k) q[k] = q[0]; quatre(q, n); }
    }
}
void Tole::tendreVague(const Vagues& z) {
    float* f = souple.data();
    auto quatre = [&](const uint32_t* q, int n) {
        const Arete &a0 = aretes[q[0]], &a1 = aretes[q[1]], &a2 = aretes[q[2]], &a3 = aretes[q[3]]; const N4 A = lire(f, a0.a, a1.a, a2.a, a3.a), B = lire(f, a0.b, a1.b, a2.b, a3.b); const Quatre l0 = {a0.l0, a1.l0, a2.l0, a3.l0};
        D4 d = B.p - A.p; const Quatre l = racine(point(d, d)), ec = l - l0; const Masque oui = ~(l < 1e-9f); d = d * (ec / (l * (A.w + B.w)) * .95f); const Masque e = oui & (point(d, d) > float(BOUGE * BOUGE)); const D4 x = choisir(oui, A.p + d * A.w, A.p), y = choisir(oui, B.p - d * B.w, B.p); const bool calme = aucun(e);
        Quatre r[4], s[4]; tourner(x.x, x.y, x.z, A.w, r); tourner(y.x, y.y, y.z, B.w, s);
        for (int m = 0; m < n; ++m) { const Arete& a = aretes[q[m]]; std::memcpy(f + 4 * size_t(a.a), &r[m], 16); std::memcpy(f + 4 * size_t(a.b), &s[m], 16); if (!calme && e[m]) eveil[size_t(a.a)] = eveil[size_t(a.b)] = VEILLE; }
    };
    for (size_t v = 0; v + 1 < z.bornes.size(); ++v) {
        uint32_t q[4]; int n = 0; for (uint32_t i = z.bornes[v]; i < z.bornes[v + 1]; ++i) { const uint32_t c = z.ordre[i]; const Arete& a = aretes[c]; if (!(eveil[size_t(a.a)] | eveil[size_t(a.b)])) continue; q[n++] = c; if (n == 4) { quatre(q, 4); n = 0; } }
        if (n) { for (int k = n; k < 4; ++k) q[k] = q[0]; quatre(q, n); }
    }
}

double Tole::avancer(double dt, const std::vector<Outil>& outils, const std::vector<Plan>& appuis, int tours) {
    if (repos && outils.empty()) return 0;
    repos = false; const int n = int(x.size()); avantPas = x; const auto& avant = avantPas; const double frein = std::exp(-dt * (outils.empty() ? 250 : 60));
    for (int i = 0; i < n; ++i) if (eveil[i]) { v[i] = v[i] * frein; x[i] = x[i] + v[i] * dt; }
    const double Mp = LIMITE * e * e / 4, Ty = 2 * LIMITE / (YOUNG * e), Ny = LIMITE * e; double W = 0;
    // La toile contre elle-même : deux parois qui se rejoignent s'arrêtent l'une sur l'autre.
    const double c = .0042, garde = .0021; D3 bas{1e9, 1e9, 1e9}, haut2{-1e9, -1e9, -1e9}; for (auto& q : x) { bas = {std::min(bas.x, q.x), std::min(bas.y, q.y), std::min(bas.z, q.z)}; haut2 = {std::max(haut2.x, q.x), std::max(haut2.y, q.y), std::max(haut2.z, q.z)}; }
    // Une grille pleine, bordée d'une case vide : les voisins d'un nœud tiennent en neuf rangées de trois cases qui se suivent.
    auto large = [&](double a, double b) { return std::clamp(int((b - a) / c), 0, 60) + 3; }; const int lx = large(bas.x, haut2.x), ly = large(bas.y, haut2.y), lz = large(bas.z, haut2.z);
    auto range = [&](double a, double b, int l) { return std::clamp(int((a - b) / c) + 1, 1, l - 2); }; cases.assign(size_t(lx * ly * lz) + 1, 0); maison.resize(size_t(n)); voisins.resize(size_t(n));
    for (int i = 0; i < n; ++i) ++cases[size_t(maison[size_t(i)] = (range(x[i].z, bas.z, lz) * ly + range(x[i].y, bas.y, ly)) * lx + range(x[i].x, bas.x, lx)) + 1]; for (size_t i = 1; i < cases.size(); ++i) cases[i] += cases[i - 1];
    for (int i = n - 1; i >= 0; --i) voisins[size_t(--cases[size_t(maison[size_t(i)]) + 1])] = i;  // cases[k + 1] : où commence la case k
    rangees.resize((size_t(n) + 4) * 3); float *px = rangees.data(), *py = px + n + 4, *pz = py + n + 4; for (int u = 0; u < n; ++u) { const D3& q = x[size_t(voisins[size_t(u)])]; px[u] = float(q.x); py[u] = float(q.y); pz[u] = float(q.z); }
    cases.push_back(n); proches.clear(); for (int i = 0; i < n; ++i) if (eveil[i]) for (int r = 0; r < 9; ++r) {  // un seul fil pour tout le pas : réveiller les autres coûterait plus que ces boucles
        const int k = maison[size_t(i)] + (r % 3 - 1) * lx + (r / 3 - 1) * lx * ly; const Quatre ax = partout(float(x[i].x)), ay = partout(float(x[i].y)), az = partout(float(x[i].z)); for (int de = cases[size_t(k)], fin = cases[size_t(k) + 3]; de < fin; de += 4) {
            Quatre bx, by, bz; std::memcpy(&bx, px + de, 16); std::memcpy(&by, py + de, 16); std::memcpy(&bz, pz + de, 16); bx -= ax; by -= ay; bz -= az; const Masque pres = bx * bx + by * by + bz * bz < float(garde * garde * 2.5 * 1.001); if (aucun(pres)) continue;
            for (int u = de; u < std::min(fin, de + 4); ++u) { const int j = voisins[size_t(u)]; if (!pres[u - de] || j == i || (j > i && eveil[j])) continue;
            const D3 q = x[i] - x[j]; if (point(q, q) < garde * garde * 2.5 && norme(x0[i] - x0[j]) > 3 * garde) proches.push_back({i, j}); } }
    }
    struct Sens { const Outil* o; D3 d; V3 lo, hi; }; std::vector<Sens> pousses; for (auto& o : outils) pousses.push_back({&o, unite(o.v), {}, {}});
    for (int tour = 0; tour < tours; ++tour) {
        for (auto& p : proches) { D3 q = x[p.first] - x[p.second]; double l = norme(q); if (l < garde && l > 1e-9) { q = q * (.5 * (garde - l) / l); eveil[p.first] = eveil[p.second] = VEILLE; x[p.first] = x[p.first] + q; x[p.second] = x[p.second] - q; } }
        souple.resize(size_t(n) * 4); for (int i = 0; i < n; ++i) { float* f = &souple[size_t(i) * 4]; f[0] = float(x[i].x); f[1] = float(x[i].y); f[2] = float(x[i].z); f[3] = w[i]; }
        for (int relance = 0; relance < 6; ++relance) {
            plierVague(relance ? plisFond : plisTout); tendreVague(relance ? aretesFond : aretesTout);
        }
        for (int i = 0; i < n; ++i) if (eveil[i]) { const float* f = &souple[size_t(i) * 4]; x[i] = {f[0], f[1], f[2]}; }
        // Ce qui pousse a le dernier mot.
        for (size_t i = 0; i < size_t(n); ++i) {
            for (auto& z : pousses) { const Outil& o = *z.o;
                double pr = 1e9; const Plan* f = nullptr; double bi = 1e9;
                for (auto& s : *o.faces) { double d = s.d + .0003 - point(s.n, x[i]); if (d <= 0) { f = nullptr; break; } double biais = d + .006 * (1 - point(s.n, z.d)); if (biais < bi) { bi = biais; pr = d; f = &s; } }
                if (f) { eveil[i] = VEILLE; D3 av = avant[i]; x[i] = x[i] + f->n * pr; D3 g = x[i] - av - o.v * dt; g = g - f->n * point(g, f->n); x[i] = x[i] - g * .2; }
            }
            if (eveil[i]) for (auto& s : appuis) { double d = s.d + .0003 - point(s.n, x[i]); if (d > 0) { D3 g = x[i] - avant[i]; g = g - s.n * point(g, s.n); x[i] = x[i] + s.n * d - g * .5; } }
        }
    }
    // Ce que les plis et les étirements gardent, et ce que cela a coûté.
    const double garderPli = 1 - std::pow(.5, dt * 1920), garderLong = 1 - std::pow(.7, dt * 1920); const bool libre = outils.empty(); double bourse = libre ? credit : 0; for (auto& o : outils) bourse += o.energie;
    auto prendre = [&](double j) { if (bourse < j) return false; bourse -= j; W += j; return true; };  // plier coûte : sans énergie, la tôle revient
    // Presque aucun pli ne cède : quatre à la fois, le sinus écarte ceux qui sont loin du seuil ; les autres se calculent exactement.
    for (int i = 0; i < n; ++i) { float* f = &souple[size_t(i) * 4]; f[0] = float(x[i].x); f[1] = float(x[i].y); f[2] = float(x[i].z); } const float* so = souple.data(); cedent.clear();
    for (size_t i = 0; i < plis.size(); i += 4) {
        const size_t k[4] = {i, std::min(i + 1, plis.size() - 1), std::min(i + 2, plis.size() - 1), std::min(i + 3, plis.size() - 1)}; const Pli &p0 = plis[k[0]], &p1 = plis[k[1]], &p2 = plis[k[2]], &p3 = plis[k[3]]; auto veille = [&](const Pli& p) { return eveil[size_t(p.a)] | eveil[size_t(p.b)] | eveil[size_t(p.c)] | eveil[size_t(p.d)]; };
        if (!(veille(p0) | veille(p1) | veille(p2) | veille(p3))) continue;
        const D4 A = lire(so, p0.a, p1.a, p2.a, p3.a).p, P2 = lire(so, p0.b, p1.b, p2.b, p3.b).p - A, n1 = croix(P2, lire(so, p0.c, p1.c, p2.c, p3.c).p - A), n2 = croix(lire(so, p0.d, p1.d, p2.d, p3.d).p - A, P2); const Quatre c0 = {p0.c0, p1.c0, p2.c0, p3.c0}, s0 = {p0.s0, p1.s0, p2.s0, p3.s0}, h = {p0.h, p1.h, p2.h, p3.h};
        const Quatre sn = point(croix(n1, n2), P2), cs = point(n1, n2), L2 = point(P2, P2), L = racine(L2), v = float(Ty) * h + .01f, y = .95f * choisir(v < .3f, v, partout(.3f)), se = sn * c0 - cs * L * s0, ce = cs * c0 * L + sn * s0; const Masque loin = (ce > 0) & (se * se < y * y * (sn * sn + cs * cs * L2));
        for (size_t z = 0; z < 4 && i + z < plis.size(); ++z) if (!loin[z] && veille(plis[i + z])) cedent.push_back(uint32_t(i + z));
    }
    for (uint32_t i : cedent) {
        auto& p = plis[i]; const double d = angle(x[p.a], x[p.b], x[p.c], x[p.d]) - p.t0, ec = std::fabs(d) <= M_PI ? d : std::remainder(d, 2 * M_PI), y = Ty * p.h * 1.0 + .01; if (std::fabs(ec) <= y) continue;
        double g = (std::fabs(ec) - y) * garderPli; if (prendre(Mp * p.l * g)) { p.t0 = float(p.r0 + std::clamp(std::remainder(p.t0 + (ec > 0 ? g : -g) - p.r0, 2 * M_PI), double(-p.borne), double(p.borne))); p.c0 = std::cos(p.t0); p.s0 = std::sin(p.t0); }
    }
    for (auto& a : aretes) if (eveil[a.a] | eveil[a.b]) {
        const D3 q = x[a.b] - x[a.a]; const double l2 = point(q, q), m = .01199 * a.l; if (l2 < (a.l0 + m) * (a.l0 + m) && l2 > (a.l0 - m) * (a.l0 - m)) continue;  // sans racine : presque aucune ne cède
        double l = std::sqrt(l2), ec = l - a.l0, y = .012 * a.l; if (std::fabs(ec) <= y) continue;
        double g = (std::fabs(ec) - y) * garderLong, but = std::clamp(a.l0 + (ec > 0 ? g : -g), .86 * a.l, 1.10 * a.l); if (prendre(.12 * Ny * a.aire * std::fabs(but - a.l0))) a.l0 = float(but);
    }
    travail += W; credit = libre ? bourse : std::min(credit + .1 * W, .3); double vif = 0; D3 C; int debout = 0;
    for (int i = 0; i < n; ++i) { C = C + x[i]; if (!eveil[i]) { v[i] = {}; continue; } v[i] = (x[i] - avant[i]) * (1 / dt); if (point(v[i], v[i]) > .02 * .02) eveil[i] = VEILLE; else --eveil[i]; ++debout; vif = std::max(vif, point(v[i], v[i])); }
    for (int i = 0; i < n; ++i) sale[i] |= eveil[i] != 0;
    C = C * (1. / n); if (debout > .85 * n) { D3 P; for (auto& q : v) P = P + q; P = P * (1. / n); for (auto& q : v) q = q - P; }  // toute la toile bouge : ce qu'elle a de commun revient au corps
    centre = C;
    for (auto& o : outils) { bool connu = false; for (auto& g : gardes) connu |= g.size() == o.faces->size() && norme(g[0].n - (*o.faces)[0].n) < 1e-9 && std::fabs(g[0].d - (*o.faces)[0].d) < 1e-9; if (!connu) { if (gardes.size() > 2) gardes.erase(gardes.begin()); gardes.push_back(*o.faces); } }
    libreDepuis = libre ? libreDepuis + dt : 0; calmeDepuis = libre && (vif < .03 * .03 || !debout) ? calmeDepuis + dt : 0; if (calmeDepuis > .01 || libreDepuis > .12) {
        repos = true; credit = 0; gardes.clear(); for (auto& q : v) q = {}; std::fill(eveil.begin(), eveil.end(), uint8_t(0)); }
    return W;
}

double Tole::perce() const { return .6 * 1.1 * LIMITE * e * .020; }
double Tole::prix(double demi, double fond) const { return 2 * demi * e * DECHIRE + perce() * .0008 + 4 * demi * LIMITE * e * e / 4 * (fond / .003); }
double Tole::percer(D3 p, D3 dehors, D3 large, double demi, double fond) {
    std::vector<D3> q; habiller(q); size_t m = 0; double b = 1e9; for (size_t i = 0; i < q.size(); ++i) { double d = norme(q[i] - p); if (d < b) { b = d; m = i; } } if (b > .01) return 0;
    for (auto& t : lesTrous) if (norme(t.p - peau.p[m]) < .6 * demi) {  // la griffe revient dans son trou : elle l'ouvre
        double d0 = t.demi, f0 = t.fond; t.demi = std::max(t.demi, demi); t.fond = std::min(.9 * t.demi, std::max(t.fond, fond)); std::fill(sale.begin(), sale.end(), uint8_t(1)); return (t.demi - d0) * 2 * e * DECHIRE + (t.fond - f0) * 4 * t.demi * LIMITE * e * e / 4 / .003; }
    // La fente se fait dans la peau au repos : le trou suit ensuite tous les plis.
    D3 n0 = geo0[m], g = geo0[m]; { D3 f; for (auto& t : peau.t) if (t.p[0] == m || t.p[1] == m || t.p[2] == m) f = f + croix(q[t.p[1]] - q[t.p[0]], q[t.p[2]] - q[t.p[0]]); g = unite(f); } if (point(g, dehors) < 0) { n0 = n0 * -1; g = g * -1; }
    D3 u = tourner(g, n0, large); u = unite(u - n0 * point(u, n0)); Trou t{peau.p[m], n0, u, demi, fond}; Solide s = peau; const uint32_t gr = graine + uint32_t(trous) * 97; const double ep = e;
    Nappe c; c.matiere = "boite/bord"; c.cote = .02; c.u = u; c.v = n0; c.n = croix(u, n0); c.o = t.p; c.pas = .0008; c.h = [gr](double a, double) { return .0007 * bruit(a / .0022, .5, gr) + .0003 * bruit(a / .0008, .5, gr + 1); }; c.hmin = -.002; c.hmax = .002;
    if (!fissurer(s, c, [=](double a, double b) { return std::fabs(a) < demi && std::fabs(b) < 8 * ep + .002 ? 4e-5 : 0; })) return 0;
    // Rattacher les points neufs, tout au long de la nappe : elle traverse la boîte entière.
    std::vector<Lien> l2(s.p.size()); std::vector<D3> g2(s.p.size()); std::vector<float> tr(s.p.size()); std::vector<size_t> pres; for (size_t i = 0; i < peau.p.size(); ++i) if (std::fabs(point(peau.p[i] - t.p, c.n)) < .005) pres.push_back(i);
    std::vector<size_t> meme; { std::vector<std::pair<double, size_t>> o; for (size_t i = 0; i < peau.p.size(); ++i) o.push_back({peau.p[i].x, i}); std::sort(o.begin(), o.end());
        for (size_t i = 0; i < s.p.size(); ++i) { size_t k = ~size_t(0); for (auto it = std::lower_bound(o.begin(), o.end(), std::make_pair(s.p[i].x, size_t(0))); it != o.end() && it->first == s.p[i].x; ++it) { D3 w2 = peau.p[it->second]; if (w2.y == s.p[i].y && w2.z == s.p[i].z) { k = it->second; break; } } meme.push_back(k); } }
    std::vector<D3> nx; normales(x0, nx);
    std::vector<D3> gs(s.p.size()); for (auto& z : s.t) if (s.matieres[z.m] != c.matiere) { const D3 N = croix(s.p[z.p[1]] - s.p[z.p[0]], s.p[z.p[2]] - s.p[z.p[0]]); for (uint32_t i : z.p) gs[i] = gs[i] + N; }  // chaque point neuf regarde du côté de sa propre face
    for (size_t i = 0; i < s.p.size(); ++i) {
        size_t k = meme[i]; if (k != ~size_t(0)) { l2[i] = liens[k]; g2[i] = geo0[k]; tr[i] = trace[k]; continue; }
        l2[i] = accrocher(s.p[i], nx); double b2 = 1e9; k = 0; for (size_t j : pres) if (std::fabs(peau.p[j].x - s.p[i].x) < b2) { double d = norme(peau.p[j] - s.p[i]); if (d < b2 ) { b2 = d; k = j; } } g2[i] = norme(gs[i]) > 0 ? unite(gs[i]) : geo0[k]; tr[i] = trace[k];
    }
    peau = std::move(s); liens = std::move(l2); geo0 = std::move(g2); trace = std::move(tr); lesTrous.push_back(t); ++trous; neuve = true;
    const double W = prix(demi, fond); travail += W; return W;
}

void Tole::preparer() {
    if (!neuve) return; neuve = vue = false; tenue = {}; coin.clear(); std::unordered_map<uint64_t, uint32_t> vus; vus.reserve(peau.a.size() * 2); place.assign(peau.p.size(), {}); std::fill(sale.begin(), sale.end(), uint8_t(1));
    for (uint8_t m = 0; m < peau.matieres.size(); ++m) {
        const uint32_t debut = uint32_t(tenue.indices.size());
        for (auto& t : peau.t) if (t.m == m) for (int z = 0; z < 3; ++z) {
            auto [it, neuf] = vus.try_emplace(uint64_t(t.p[z]) << 32 | t.a[z], uint32_t(coin.size())); if (neuf) { coin.push_back({t.p[z], t.a[z]}); auto& a = peau.a[t.a[z]]; tenue.sommets.push_back({{}, a.n, a.u, a.v, a.t, a.libre}); }
            tenue.indices.push_back(it->second);
        }
        if (tenue.indices.size() > debut) tenue.lots.push_back({debut, uint32_t(tenue.indices.size()) - debut, peau.matieres[m]});
    }
    tourDe.assign(peau.p.size() + 1, 0); for (auto& t : peau.t) for (uint32_t k : t.p) ++tourDe[k + 1]; for (size_t i = 1; i < tourDe.size(); ++i) tourDe[i] += tourDe[i - 1];
    tourT.resize(peau.t.size() * 3); auto ou = tourDe; for (uint32_t i = 0; i < peau.t.size(); ++i) for (uint32_t k : peau.t[i].p) tourT[ou[k]++] = i;
    // Ce que chaque triangle de la toile porte de la peau, et les nœuds et triangles de chaque coque.
    portesDe.assign(tri.size() + 1, 0); for (auto& l : liens) ++portesDe[size_t(l.t) + 1]; for (size_t i = 1; i < portesDe.size(); ++i) portesDe[i] += portesDe[i - 1]; portes.resize(liens.size()); { auto o2 = portesDe; for (uint32_t i = 0; i < liens.size(); ++i) portes[o2[size_t(liens[i].t)]++] = i; }
    morceaux.clear(); const int C = 8, H = 3; std::vector<uint8_t> dans(x.size());
    auto ranger = [&](std::vector<int> l) { std::fill(dans.begin(), dans.end(), 0); for (int i : l) dans[size_t(i)] = 1; Morceau z; z.noeuds = std::move(l); for (int k = 0; k < int(tri.size()); ++k) if (dans[size_t(tri[k][0])] && dans[size_t(tri[k][1])] && dans[size_t(tri[k][2])]) z.faces.push_back(k); morceaux.push_back(std::move(z)); };
    for (int h = 0; h < H; ++h) for (int c = 0; c < C; ++c) { std::vector<int> l; for (int j = h * ny / H; j <= (h + 1) * ny / H; ++j) for (int i = c * nt / C; i <= (c + 1) * nt / C; ++i) l.push_back(j * nt + i % nt); ranger(std::move(l)); }
    { std::vector<int> l; for (int i = 0; i < nt; ++i) l.push_back(i); for (int i = (ny + 1) * nt; i < int(x.size()); ++i) l.push_back(i); ranger(std::move(l)); }
    // À chaque point du dedans, celui du dehors qui lui fait face.
    { double H = 0; for (auto& q : peau.p) H = std::max(H, q.y); std::unordered_map<uint64_t, std::vector<int>> grille; auto cel = [](double a) { return uint64_t(int64_t(std::floor(a / .0012)) + 4096); }; auto dehors = [&](size_t i) { return point(geo0[i], peau.p[i] - D3{0, H / 2, 0}) > 0; };
      envers.assign(peau.p.size(), -1); for (size_t i = 0; i < peau.p.size(); ++i) if (dehors(i)) { auto& q = peau.p[i]; grille[cel(q.x) << 32 | cel(q.y) << 16 | cel(q.z)].push_back(int(i)); }
      for (size_t i = 0; i < peau.p.size(); ++i) if (!dehors(i)) { auto& q = peau.p[i]; double b = .0012; for (int k = 0; k < 27; ++k) { auto it = grille.find((cel(q.x) + uint64_t(k % 3) - 1) << 32 | (cel(q.y) + uint64_t(k / 3 % 3) - 1) << 16 | (cel(q.z) + uint64_t(k / 9) - 1)); if (it == grille.end()) continue; for (int z : it->second) { const double d = norme(peau.p[size_t(z)] - q); if (d < b && point(geo0[size_t(z)], geo0[i]) < -.7 && point(peau.p[size_t(z)] - q, geo0[size_t(z)]) > .0001) { b = d; envers[i] = z; } } } } }
}
const Forme& Tole::image(uint32_t id, uint32_t version, std::vector<Sommet>* copie) {
    preparer(); vue = true;
    tenue.id = id; tenue.version = version; auto& n = nn; normales(x, n); const size_t N = peau.p.size(); refait.assign(N, 0); voisin.assign(N, 0); pris.assign(x.size(), 0);
    for (auto& q : tri) if (sale[q[0]] | sale[q[1]] | sale[q[2]]) for (int k : q) pris[k] = 1;  // la normale d'un nœud dépend de ses voisins
    // Un pli serré est plus épais qu'une paroi : sans cela les deux faces se croiseraient sur son arête.
    serre.assign(x.size(), 0); plie.resize(plis.size());
    partager(plis.size(), [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) { auto& q = plis[i]; plie[i] = float(std::min(1., std::fabs(std::remainder(angle(x[q.a], x[q.b], x[q.c], x[q.d]), 2 * M_PI)) / 1.8)); } });
    for (size_t i = 0; i < plis.size(); ++i) { auto& q = plis[i]; const float t = plie[i]; for (int k : {q.a, q.b}) serre[size_t(k)] = std::max(serre[size_t(k)], t); }
    // Par triangle de la toile : sa normale, et les outils dont la trace peut l'atteindre. Presque aucun : la peau ne les cherche pas pour rien.
    faces.resize(tri.size()); visees.assign(tri.size(), 0); partager(tri.size(), [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) { auto& q = tri[i]; if (!(pris[q[0]] | pris[q[1]] | pris[q[2]])) continue;
        faces[i] = unite(croix(x[q[1]] - x[q[0]], x[q[2]] - x[q[0]])); if (!repos) for (size_t g = 0; g < gardes.size(); ++g) { bool pres = true; for (auto& s : gardes[g]) if (s.d - std::min({point(s.n, x[q[0]]), point(s.n, x[q[1]]), point(s.n, x[q[2]])}) < -.006) { pres = false; break; } if (pres) visees[i] |= uint8_t(1 << g); } } });
    partager(N, [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) {
        auto& l = liens[i]; auto& q = tri[l.t]; if (!(pris[q[0]] | pris[q[1]] | pris[q[2]])) continue;
        refait[i] = 1; D3 p = habit(i, n); const D3 n1 = faces[size_t(l.t)]; p = p + n1 * trace[i]; { const double u = serre[size_t(q[0])] * l.b[0] + serre[size_t(q[1])] * l.b[1] + serre[size_t(q[2])] * l.b[2]; if (u > .2 && std::fabs(l.r.z) < .0004f) p = p + unite(n[q[0]] * l.b[0] + n[q[1]] * l.b[1] + n[q[2]] * l.b[2]) * (l.r.z > 0 ? .0004 * (u - .2) : -.0004 * (u - .2)); }
        // La trace nette : là où l'outil est passé, la peau garde son arête, plus fine que la toile.
        // Les deux faces de la tôle bougent d'autant : l'épaisseur reste.
        const D3 ame = p - n1 * double(l.r.z); if (visees[size_t(l.t)] && std::fabs(trace[i]) < .0015f) for (size_t o = 0; o < gardes.size(); ++o) if (visees[size_t(l.t)] >> o & 1) { auto& g = gardes[o]; double m = 1e9; const Plan* f = nullptr; for (auto& s : g) { double d = s.d - point(s.n, ame); if (d < 0) { f = nullptr; break; } if (d < m) { m = d; f = &s; } } if (f && m < .0015 && std::fabs(point(f->n, n1)) > .5) { const double d = std::clamp(m / point(f->n, n1), -.0015 - trace[i], .0015 - trace[i]); p = p + n1 * d; trace[i] += float(d); break; } }
        // Les lèvres des trous rentrent autour de leur charnière.
        for (auto& t : lesTrous) {
            D3 r = peau.p[i] - t.p; if (std::fabs(point(r, t.n)) > .004) continue; double b = point(r, t.u); D3 s = croix(t.u, t.n); double d = point(r, s), m = 1 - b * b / (t.demi * t.demi); if (m <= 0) continue;
            double L = t.fond * std::sqrt(m) * (1 + .12 * bruit(b / .003, d > 0 ? 3 : 8, graine)), g = L - std::fabs(d); if (g <= 0) continue;
            D3 n0 = unite(croix(x0[q[1]] - x0[q[0]], x0[q[2]] - x0[q[0]])), no = tourner(n0, n1, t.n), ax = tourner(n0, n1, s);
            double ry = .0012, an = std::min(1.25, g / ry), rl = g - ry * an, S = ry * std::sin(an) + rl * std::cos(an), H = ry * (1 - std::cos(an)) + rl * std::sin(an), c = d > 0 ? 1 : -1; p = p + ax * (c * (g - S)) - no * H;
        }
        place[i] = p;
    } });
    // La face du dedans reste derrière celle du dehors, même dans un pli plus serré que la toile.
    { recul.resize(N); auto derriere = [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) if (recul[i] = {}; envers[i] >= 0 && (refait[i] | refait[size_t(envers[i])])) { const int j = envers[i];
        D3 g; for (uint32_t k = tourDe[size_t(j)]; k < tourDe[size_t(j) + 1]; ++k) { auto& q = peau.t[tourT[k]].p; g = g + croix(place[q[1]] - place[q[0]], place[q[2]] - place[q[0]]); } g = unite(g);
        const double m = .00018 - point(place[size_t(j)] - place[i], g); if (m > 0) recul[i] = g * -std::min(m, .003); } };
      partager(N, derriere); partager(N, [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) if (point(recul[i], recul[i]) > 0) { place[i] = place[i] + recul[i]; refait[i] = 1; } }); }
    // Chaque triangle de la peau garde son tour d'une fois sur l'autre : seuls ceux qui ont bougé se recalculent.
    tourne.resize(N); pans.resize(peau.t.size()); bouge.resize(peau.t.size());
    partager(peau.t.size(), [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) { auto& q = peau.t[i].p; if ((bouge[i] = refait[q[0]] | refait[q[1]] | refait[q[2]])) pans[i] = croix(place[q[1]] - place[q[0]], place[q[2]] - place[q[0]]); } });
    partager(N, [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) {
        bool v = refait[i]; for (uint32_t k = tourDe[i]; !v && k < tourDe[i + 1]; ++k) v = bouge[tourT[k]]; if (!v) continue;
        voisin[i] = 1; D3 g; for (uint32_t k = tourDe[i]; k < tourDe[i + 1]; ++k) g = g + pans[tourT[k]]; tourne[i] = unite(g);
    } });
    partager(coin.size(), [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) {
        const auto [k, z] = coin[i]; if (!voisin[k]) continue; Sommet& s = tenue.sommets[i]; auto& o = peau.a[z]; s.p = v3(place[k]);
        const D3 m = unite(tourner(geo0[k], tourne[k], d3(o.n))), t = tourner(geo0[k], tourne[k], d3(o.t)); s.n = v3(m); s.t = v3(unite(t - m * point(t, m))); if (copie) (*copie)[i] = s;
    } });
    std::fill(sale.begin(), sale.end(), uint8_t(0)); return tenue;
}
/// Les coques enveloppent la peau telle qu'elle se voit, sertis et plis compris : la boîte repose sur ce qu'on voit.
/// Chacune garde ses points extrêmes dans 26 directions ; à égalité, le premier : nœuds de la toile, puis peau, dans l'ordre.
std::vector<std::vector<V3>> Tole::coques() {
    preparer(); normales(x, nn); const std::vector<D3>& vraie = vue ? place : peau.p; constexpr int D = 26;
#ifndef TOLE_SSE2
    typedef double Quatre __attribute__((vector_size(32))); typedef long long Q64 __attribute__((vector_size(32)));
#endif
    static const std::array<D3, D> dir = [] { std::array<D3, D> d{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}}; for (int i = 0, n = D - 6; i < n; ++i) { double y = 1 - 2 * (i + .5) / n, r = std::sqrt(1 - y * y), t = i * 2.399963; d[size_t(i) + 6] = {r * std::cos(t), y, r * std::sin(t)}; } return d; }();
    std::vector<std::vector<V3>> tout(morceaux.size());
    Equipe::commune().faire(morceaux.size(), [&](size_t k) {
        static thread_local std::vector<double> X, Y, Z; static thread_local std::vector<uint32_t> rang; X.clear(); Y.clear(); Z.clear(); rang.clear(); auto& mo = morceaux[k]; uint32_t r = 0;
        auto mettre = [&](D3 p, uint32_t q) { X.push_back(p.x); Y.push_back(p.y); Z.push_back(p.z); rang.push_back(q); };
        for (int i : mo.noeuds) for (double c : {1., -1.}) mettre(x[size_t(i)] + nn[size_t(i)] * (c * .0003), r++);
        for (int f : mo.faces) for (uint32_t j = portesDe[size_t(f)]; j < portesDe[size_t(f) + 1]; ++j) mettre(vraie[portes[j]], r + portes[j]);
        while (X.size() % 4) mettre({X[0], Y[0], Z[0]}, rang[0]);
        std::array<std::pair<uint32_t, uint32_t>, D> gagne; const size_t n = X.size();
        for (size_t q = 0; q < D; ++q) {
            const D3 d = dir[q];
#ifdef TOLE_SSE2
            // Deux doubles par registre en SSE2. À égalité, le premier point reste retenu.
            auto lire = [&](size_t i) {
                auto p = _mm_mul_pd(_mm_loadu_pd(&X[i]), _mm_set1_pd(d.x));
                p = _mm_add_pd(p, _mm_mul_pd(_mm_loadu_pd(&Y[i]), _mm_set1_pd(d.y)));
                return _mm_add_pd(p, _mm_mul_pd(_mm_loadu_pd(&Z[i]), _mm_set1_pd(d.z)));
            };
            auto b = _mm_set1_pd(-1e9);
            for (size_t i = 0; i < n; i += 2) b = _mm_max_pd(b, lire(i));
            const auto h = _mm_max_pd(b, _mm_shuffle_pd(b,b,1));
            uint32_t m = ~0u, ou = 0;
            for (size_t i = 0; i < n; i += 2) {
                const int v = _mm_movemask_pd(_mm_cmpeq_pd(lire(i), h));
                if (v) for (int j = 0; j < 2; ++j) if ((v & (1 << j)) && rang[i+j] < m) {
                    m = rang[i+j]; ou = uint32_t(i+j);
                }
            }
#else
            Quatre b = {-1e9, -1e9, -1e9, -1e9}; auto lire = [&](size_t i) { Quatre a, e, c; std::memcpy(&a, &X[i], 32); std::memcpy(&e, &Y[i], 32); std::memcpy(&c, &Z[i], 32); return a * d.x + e * d.y + c * d.z; };
            for (size_t i = 0; i < n; i += 4) { const Quatre a = lire(i); const Q64 v = a > b; b = Quatre((v & Q64(a)) | (~v & Q64(b))); }
            const double h = std::max({b[0], b[1], b[2], b[3]}); uint32_t m = ~0u, ou = 0; for (size_t i = 0; i < n; i += 4) { const Q64 v = lire(i) == h; if (v[0] | v[1] | v[2] | v[3]) for (size_t z = 0; z < 4; ++z) if (v[z] && rang[i + z] < m) { m = rang[i + z]; ou = uint32_t(i + z); } }
#endif
            gagne[q] = {m, ou};
        }
        std::sort(gagne.begin(), gagne.end()); const auto fin = std::unique(gagne.begin(), gagne.end(), [](auto& a, auto& b) { return a.first == b.first; }); if (fin - gagne.begin() < 4) return;
        for (auto it = gagne.begin(); it != fin; ++it) tout[k].push_back(v3({X[it->second], Y[it->second], Z[it->second]}));
    });
    std::erase_if(tout, [](auto& c) { return c.empty(); }); return tout;
}
}  // namespace etabli::casse
