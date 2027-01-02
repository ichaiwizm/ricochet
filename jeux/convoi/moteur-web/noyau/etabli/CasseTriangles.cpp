// Delaunay contraint, pour habiller une face de rupture : contour imposé, intérieur régulier.
#include "CasseMaille.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace etabli::casse {
namespace {
struct T { int v[3], n[3]; };  // n[i] : voisin en face de v[i]
// Le signe d'une aire ou d'un cercle décide de la topologie : une seule erreur et la toile se retourne. Le calcul simple suffit presque
// toujours ; quand l'arrondi pourrait mentir, on recommence avec deux doubles par nombre (Dekker, Knuth), pareil sur toutes les machines.
struct DD { double h, b; };
DD somme(double a, double b) { const double s = a + b, t = s - a; return {s, (a - (s - t)) + (b - t)}; }
DD operator+(DD a, DD b) { DD s = somme(a.h, b.h), t = somme(a.b, b.b); s = somme(s.h, s.b + t.h); return somme(s.h, s.b + t.b); }
DD operator-(DD a, DD b) { return a + DD{-b.h, -b.b}; }
DD operator*(DD a, DD b) { const double p = a.h * b.h; return somme(p, std::fma(a.h, b.h, -p) + (a.h * b.b + a.b * b.h)); }
double signe(DD a) { return a.h != 0 ? a.h : a.b; }
double aire(const P2& a, const P2& b, const P2& c) {
    const double g = (b.x - a.x) * (c.y - a.y), d = (b.y - a.y) * (c.x - a.x), r = g - d;
    if (std::fabs(r) > 4e-16 * (std::fabs(g) + std::fabs(d))) return r;
    return signe(somme(b.x, -a.x) * somme(c.y, -a.y) - somme(b.y, -a.y) * somme(c.x, -a.x));
}
bool dedans(const P2& a, const P2& b, const P2& c, const P2& d) {
    const double ax = a.x - d.x, ay = a.y - d.y, bx = b.x - d.x, by = b.y - d.y, cx = c.x - d.x, cy = c.y - d.y;
    const double A = ax * ax + ay * ay, B = bx * bx + by * by, C = cx * cx + cy * cy;
    const double det = ax * (by * C - B * cy) - ay * (bx * C - B * cx) + A * (bx * cy - by * cx);
    const double doute = 2e-15 * ((std::fabs(bx * cy) + std::fabs(by * cx)) * A + (std::fabs(ax * cy) + std::fabs(ay * cx)) * B + (std::fabs(ax * by) + std::fabs(ay * bx)) * C);
    if (std::fabs(det) > doute) return det > 0;
    const DD Ax = somme(a.x, -d.x), Ay = somme(a.y, -d.y), Bx = somme(b.x, -d.x), By = somme(b.y, -d.y), Cx = somme(c.x, -d.x), Cy = somme(c.y, -d.y);
    const DD r = (Ax * Ax + Ay * Ay) * (Bx * Cy - By * Cx) + (Bx * Bx + By * By) * (Cx * Ay - Cy * Ax) + (Cx * Cx + Cy * Cy) * (Ax * By - Ay * Bx);
    return signe(r) > 1e-28 * doute;  // quatre points sur un même cercle : on ne retourne pas
}
uint64_t cle(uint32_t a, uint32_t b) { return a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; }
struct Toile {
    std::vector<P2>& p; std::vector<T> t; std::vector<int> vt; int ou = 0;
    int rang(int k, int voisin) const { for (int i = 0; i < 3; ++i) if (t[k].n[i] == voisin) return i; return -1; }
    int coin(int k, int s) const { for (int i = 0; i < 3; ++i) if (t[k].v[i] == s) return i; return -1; }
    void relier(int k, int ancien, int neuf) { if (k >= 0) { int i = rang(k, ancien); if (i >= 0) t[k].n[i] = neuf; } }
    // Retourne l'arête en face du coin i de k. Ne vérifie rien.
    void retourner(int k, int i) {
        int o = t[k].n[i], j = rang(o, k), a = t[k].v[i], b = t[k].v[(i + 1) % 3], c = t[k].v[(i + 2) % 3], d = t[o].v[j];
        int nb = t[k].n[(i + 1) % 3], nc = t[k].n[(i + 2) % 3];            // en face de b (arête ca), de c (arête ab)
        int ob = t[o].n[coin(o, b)], oc = t[o].n[coin(o, c)];              // en face de b (arête cd), de c (arête bd)
        t[k] = {{a, b, d}, {oc, o, nc}}; t[o] = {{a, d, c}, {ob, nb, k}};
        relier(oc, o, k); relier(nb, k, o); vt[a] = k; vt[b] = k; vt[d] = k; vt[c] = o;
    }
    bool legaliser(std::vector<int>& pile, int s) {
        for (size_t pas = 0; !pile.empty();) {
            if (++pas > 8 * t.size() + 1000) return false;
            int k = pile.back(); pile.pop_back();
            int i = coin(k, s); if (i < 0) continue;
            int o = t[k].n[i]; if (o < 0) continue;
            int d = t[o].v[rang(o, k)];
            const P2 &a = p[s], &b = p[t[k].v[(i + 1) % 3]], &c = p[t[k].v[(i + 2) % 3]];  // jamais sur un quadrilatère rentrant ou plat : un triangle s'y retournerait et la toile ne ferait plus le tour de ses points
            if (aire(a, b, p[d]) > 0 && aire(a, p[d], c) > 0 && dedans(p[t[k].v[0]], p[t[k].v[1]], p[t[k].v[2]], p[d])) { retourner(k, i); pile.push_back(k); pile.push_back(o); }
        }
        return true;
    }
    bool poser(int s) {
        int k = ou; const P2 q = p[s];
        for (int pas = 0;; ++pas) {
            if (pas > int(t.size()) + 100 || k < 0) return false;
            int pire = -1; double m = 0;
            for (int i = 0; i < 3; ++i) {
                double A = aire(p[t[k].v[(i + 1) % 3]], p[t[k].v[(i + 2) % 3]], q);
                if (A < m) { m = A; pire = i; }
            }
            if (pire < 0) break;
            k = t[k].n[pire];
        }
        std::vector<int>& pile = tas; pile.clear();
        int bord = -1;
        for (int i = 0; i < 3; ++i) {
            const P2 &a = p[t[k].v[(i + 1) % 3]], &b = p[t[k].v[(i + 2) % 3]];
            if ((q.x - a.x) * (q.x - a.x) + (q.y - a.y) * (q.y - a.y) < 1e-26) return false;
            if (aire(a, b, q) == 0) bord = i;
        }
        if (bord >= 0 && t[k].n[bord] >= 0) {  // sur une arête : quatre triangles
            int o = t[k].n[bord], j = rang(o, k), a = t[k].v[bord], b = t[k].v[(bord + 1) % 3], c = t[k].v[(bord + 2) % 3], d = t[o].v[j];
            int nb = t[k].n[(bord + 1) % 3], nc = t[k].n[(bord + 2) % 3], ob = t[o].n[coin(o, b)], oc = t[o].n[coin(o, c)];
            int e = int(t.size()), f = e + 1; t.resize(t.size() + 2);
            t[k] = {{s, a, b}, {nc, f, e}};   // a b s
            t[e] = {{s, c, a}, {nb, k, o}};   // en face de c : s-a → k ; en face de a : s-c → o
            t[o] = {{s, d, c}, {ob, e, f}};
            t[f] = {{s, b, d}, {oc, o, k}};
            relier(nb, k, e); relier(oc, o, f);
            vt[s] = k; vt[a] = k; vt[b] = k; vt[c] = e; vt[d] = o; pile = {k, e, o, f};
        } else {
            int a = t[k].v[0], b = t[k].v[1], c = t[k].v[2], na = t[k].n[0], nb = t[k].n[1], nc = t[k].n[2], e = int(t.size()), f = e + 1; t.resize(t.size() + 2);
            t[k] = {{s, a, b}, {nc, e, f}}; t[e] = {{s, b, c}, {na, f, k}}; t[f] = {{s, c, a}, {nb, k, e}};
            relier(na, k, e); relier(nb, k, f); vt[s] = k; vt[a] = k; vt[b] = k; vt[c] = e; pile = {k, e, f};
        }
        if (!legaliser(pile, s)) return false; ou = vt[s]; return true;
    }
    std::vector<int> tas{};
    // Triangle dont un côté va de a vers b, dans ce sens. −1 sinon.
    int arete(int a, int b) const {
        int k = vt[a], d = k; size_t pas = 0;
        do { if (++pas > t.size()) return -1; int i = coin(k, a); if (t[k].v[(i + 1) % 3] == b) return k; k = t[k].n[(i + 1) % 3]; } while (k != d && k >= 0);
        return -1;
    }
    bool forcer(int a, int b, const std::unordered_set<uint64_t>& fixes, Tirage& h) {
        for (int tour = 0; tour < 400; ++tour) {
            if (arete(a, b) >= 0 || arete(b, a) >= 0) return true;
            int k = vt[a], d = k, i = -1; size_t pas = 0;
            do {
                if (++pas > t.size()) return false;
                i = coin(k, a); int b1 = t[k].v[(i + 1) % 3], c1 = t[k].v[(i + 2) % 3];
                if (aire(p[a], p[b], p[b1]) < 0 && aire(p[a], p[b], p[c1]) >= 0 && aire(p[b1], p[c1], p[b]) < 0) break;
                i = -1; k = t[k].n[(i + 2) % 3 == 1 ? (coin(k, a) + 1) % 3 : (coin(k, a) + 1) % 3];
            } while (k != d && k >= 0);
            if (i < 0) return false;
            int choix = -1, ci = 0, second = -1, si = 0, vus = 0;  // une arête traversée qui peut se retourner, de préférence pour de bon
            for (pas = 0;;) {
                if (++pas > t.size()) return false;
                int b1 = t[k].v[(i + 1) % 3], c1 = t[k].v[(i + 2) % 3], a1 = t[k].v[i], o = t[k].n[i];
                if (o < 0 || fixes.count(cle(b1, c1))) return false;
                int e = t[o].v[rang(o, k)];
                if (aire(p[a1], p[b1], p[e]) > 0 && aire(p[a1], p[e], p[c1]) > 0) {
                    double A = aire(p[a], p[b], p[a1]), B = aire(p[a], p[b], p[e]);
                    if (a1 == a || e == b || A * B > 0) { choix = k; ci = i; break; }
                    if (h.un() * ++vus < 1) { second = k; si = i; }
                }
                if (e == b) break;
                int avant = k; k = o;
                double E = aire(p[a], p[b], p[e]);  // le côté par lequel la ligne ressort
                i = coin(k, E < 0 ? b1 : c1); if (t[k].n[i] == avant) return false;
            }
            if (choix < 0) { choix = second; ci = si; }
            if (choix < 0) return false;
            retourner(choix, ci);
        }
        return false;
    }
};
bool essayer(std::vector<P2>& pts, const std::vector<std::array<uint32_t, 2>>& bord, double pas, std::vector<std::array<uint32_t, 3>>& tris) {
    if (bord.size() < 3) return false;
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    for (auto& s : bord) for (uint32_t i : s) { x0 = std::min(x0, pts[i].x); x1 = std::max(x1, pts[i].x); y0 = std::min(y0, pts[i].y); y1 = std::max(y1, pts[i].y); }
    pas = std::max(pas, std::sqrt((x1 - x0) * (y1 - y0) / 40000));
    // Intérieur : rangées décalées, gardées à distance du contour.
    const double dy = pas * .866; const int nl = int((y1 - y0) / dy) + 1, nc = int((x1 - x0) / pas) + 3;
    std::vector<std::vector<double>> traverse(nl); std::vector<std::vector<uint32_t>> cases(size_t(nl + 2) * size_t(nc + 2));
    auto colonne = [&](double x) { return std::clamp(int((x - x0) / pas) + 1, 0, nc + 1); };
    auto ligne = [&](double y) { return std::clamp(int((y - y0) / dy) + 1, 0, nl + 1); };
    for (uint32_t k = 0; k < bord.size(); ++k) {
        P2 a = pts[bord[k][0]], b = pts[bord[k][1]];
        int l0 = int(std::ceil((std::min(a.y, b.y) - y0) / dy - .5)), l1 = int(std::floor((std::max(a.y, b.y) - y0) / dy - .5));
        for (int l = std::max(l0, 0); l <= std::min(l1, nl - 1); ++l) {
            double y = y0 + (l + .5) * dy; if ((a.y > y) == (b.y > y)) continue;
            traverse[l].push_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y));
        }
        int n = 1 + int(std::hypot(b.x - a.x, b.y - a.y) / (.5 * pas)), avant = -1;
        for (int i = 0; i <= n; ++i) {
            double f = double(i) / n; int c = ligne(a.y + (b.y - a.y) * f) * (nc + 2) + colonne(a.x + (b.x - a.x) * f);
            if (c != avant) { cases[c].push_back(k); avant = c; }
        }
    }
    const uint32_t nbord = uint32_t(pts.size());
    Tirage h{uint32_t(bord.size() * 7919 + 17)};
    for (int l = 0; l < nl; ++l) {
        auto& c = traverse[l]; std::sort(c.begin(), c.end());
        double y = y0 + (l + .5) * dy;
        for (size_t i = 0; i + 1 < c.size(); i += 2)
            for (double x = x0 + pas * ((l & 1) * .5 + std::ceil((c[i] - x0) / pas - (l & 1) * .5)); x < c[i + 1]; x += pas) {
                P2 q{x + pas * .13 * (h.un() - .5) * 2, y + pas * .10 * (h.un() - .5) * 2};
                bool loin = true; int cx = colonne(q.x), cy = ligne(q.y);
                for (int j = std::max(cy - 1, 0); loin && j <= std::min(cy + 1, nl + 1); ++j)
                    for (int k = std::max(cx - 1, 0); loin && k <= std::min(cx + 1, nc + 1); ++k)
                        for (uint32_t s : cases[size_t(j) * (nc + 2) + k]) {
                            P2 a = pts[bord[s][0]], b = pts[bord[s][1]]; double ex = b.x - a.x, ey = b.y - a.y, L = ex * ex + ey * ey;
                            double t = L > 0 ? std::clamp(((q.x - a.x) * ex + (q.y - a.y) * ey) / L, 0., 1.) : 0;
                            double gx = q.x - a.x - t * ex, gy = q.y - a.y - t * ey;
                            if (gx * gx + gy * gy < .36 * pas * pas) { loin = false; break; }
                        }
                if (loin) pts.push_back(q);
            }
    }
    const int n = int(pts.size()); std::vector<char> utile(n, 0);
    for (auto& s : bord) utile[s[0]] = utile[s[1]] = 1;
    for (int i = int(nbord); i < n; ++i) utile[i] = 1;
    double D = std::max(x1 - x0, y1 - y0) + pas, mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    pts.push_back({mx - 20 * D, my - 11 * D}); pts.push_back({mx + 20 * D, my - 12 * D}); pts.push_back({mx + D, my + 22 * D});
    Toile w{pts, {}, std::vector<int>(pts.size(), -1), 0, {}}; w.t.reserve(size_t(n) * 2 + 8);
    w.t.push_back({{n, n + 1, n + 2}, {-1, -1, -1}}); w.vt[n] = w.vt[n + 1] = w.vt[n + 2] = 0;
    // Ordre serpentin : chaque point se pose à côté du précédent.
    const double maille = std::max(pas * 2.5, D / 200); std::vector<std::pair<uint64_t, int>> ordre;
    for (int i = 0; i < n; ++i) if (utile[i]) {
        uint32_t c = uint32_t((pts[i].x - x0) / maille), l = uint32_t((pts[i].y - y0) / maille);
        ordre.push_back({uint64_t(l) << 32 | (l & 1 ? 100000 - c : c), i});
    }
    std::sort(ordre.begin(), ordre.end());
    for (auto& o : ordre) if (!w.poser(o.second)) { pts.resize(nbord); return false; }
    std::unordered_set<uint64_t> fixes; fixes.reserve(bord.size() * 2);
    for (auto& s : bord) {
        if (!w.forcer(int(s[0]), int(s[1]), fixes, h)) { pts.resize(nbord); return false; }
        fixes.insert(cle(s[0], s[1]));
    }
    // Le dedans est à gauche de chaque segment.
    std::vector<char> pris(w.t.size(), 0); std::vector<int> pile;
    for (auto& s : bord) { int k = w.arete(int(s[0]), int(s[1])); if (k < 0) { pts.resize(nbord); return false; } if (!pris[k]) { pris[k] = 1; pile.push_back(k); } }
    while (!pile.empty()) {
        int k = pile.back(); pile.pop_back();
        for (int i = 0; i < 3; ++i) {
            int o = w.t[k].n[i]; if (fixes.count(cle(w.t[k].v[(i + 1) % 3], w.t[k].v[(i + 2) % 3]))) continue;
            if (o < 0) { pts.resize(nbord); return false; }
            if (!pris[o]) { pris[o] = 1; pile.push_back(o); }
        }
    }
    for (auto& s : bord) { int k = w.arete(int(s[1]), int(s[0])); if (k >= 0 && pris[k]) { pts.resize(nbord); return false; } }
    for (size_t k = 0; k < w.t.size(); ++k) if (pris[k]) tris.push_back({uint32_t(w.t[k].v[0]), uint32_t(w.t[k].v[1]), uint32_t(w.t[k].v[2])});
    pts.resize(n); return true;
}
/// Une pointe sans épaisseur (le contour revient sur ses pas, ou deux points au même endroit) se ferme par un triangle nul : la maille reste
/// fermée, l'aire ne change pas, et le contour restant ne se touche plus.
std::vector<std::array<uint32_t, 2>> deplier(const std::vector<P2>& p, const std::vector<std::array<uint32_t, 2>>& bord, std::vector<std::array<uint32_t, 3>>& tris) {
    constexpr uint32_t rien = ~0u; std::vector<uint32_t> suit(p.size(), rien), vient(p.size(), rien); std::vector<char> double_(p.size(), 0);
    for (auto& s : bord) { if (suit[s[0]] != rien) double_[s[0]] = 1; if (vient[s[1]] != rien) double_[s[1]] = 1; suit[s[0]] = s[1]; vient[s[1]] = s[0]; }
    for (auto d : double_) if (d) return bord;
    auto colle = [&](uint32_t q, uint32_t i, uint32_t j) {  // q à moins d'un dixième de micron du segment ij
        const P2 a = p[i], b = p[j], c = p[q]; const double ex = b.x - a.x, ey = b.y - a.y, L = ex * ex + ey * ey;
        const double t = L > 0 ? std::clamp(((c.x - a.x) * ex + (c.y - a.y) * ey) / L, 0., 1.) : 0;
        return std::hypot(c.x - a.x - t * ex, c.y - a.y - t * ey) < 1e-7;
    };
    std::vector<uint32_t> pile; for (auto& s : bord) pile.push_back(s[0]);
    std::reverse(pile.begin(), pile.end());
    while (!pile.empty()) {
        const uint32_t b = pile.back(); pile.pop_back(); if (suit[b] == rien || vient[b] == rien) continue;
        const uint32_t a = vient[b], c = suit[b]; if (a == c || suit[c] == a) continue;
        if (!colle(c, a, b) && !colle(a, b, c)) continue;
        tris.push_back({a, b, c}); suit[a] = c; vient[c] = a; suit[b] = vient[b] = rien; pile.push_back(c); pile.push_back(a);
    }
    std::vector<std::array<uint32_t, 2>> reste; for (auto& s : bord) if (suit[s[0]] != rien) reste.push_back({s[0], suit[s[0]]});
    return reste;
}
}  // namespace

/// Un contour peut se replier sur lui-même. On ferme d'abord ses pointes nulles, puis on écarte ce qui se touche encore de quelques
/// nanomètres, le temps de choisir les triangles ; les points rendus sont ceux qu'on a reçus.
bool trianguler(std::vector<P2>& pts, const std::vector<std::array<uint32_t, 2>>& bord, double pas, std::vector<std::array<uint32_t, 3>>& tris) {
    const size_t n = pts.size(), deja = tris.size(); if (essayer(pts, bord, pas, tris)) return true;
    tris.resize(deja); const auto reste = deplier(pts, bord, tris); const size_t plies = tris.size();
    if (plies > deja && essayer(pts, reste, pas, tris)) return true;
    const std::vector<P2> vrais = pts; std::vector<double> court(n, 1e-8);
    for (auto& s : reste) { const double l = .2 * std::hypot(pts[s[0]].x - pts[s[1]].x, pts[s[0]].y - pts[s[1]].y); for (uint32_t i : s) court[i] = std::min(court[i], l); }
    for (uint32_t tour = 1; tour <= 2; ++tour) {
        Tirage h{tour * 7919 + 1}; for (size_t i = 0; i < n; ++i) { const double a = 6.283185307179586 * h.un(); pts[i] = {vrais[i].x + court[i] * std::cos(a), vrais[i].y + court[i] * std::sin(a)}; }
        tris.resize(plies); const bool bon = essayer(pts, reste, pas, tris); std::copy(vrais.begin(), vrais.end(), pts.begin()); if (bon) return true;
    }
    tris.resize(deja); return false;
}
}  // namespace etabli::casse
