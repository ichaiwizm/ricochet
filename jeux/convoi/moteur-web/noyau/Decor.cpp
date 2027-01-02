// Les rayons dans le décor : une grille parcourue case par case, et des coques convexes coupées plan par plan.
#include "Decor.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Core/Memory.h>
#include <Jolt/Geometry/ConvexHullBuilder.h>
#include <algorithm>
#include <cmath>

namespace sm {
using D3 = std::array<double, 3>;

bool Relief::plein(int i, int j) const { return fin(i, j) < 0 && (en(i, j) != 0 || en(i + 1, j) != 0 || en(i, j + 1) != 0 || en(i + 1, j + 1) != 0); }

Relief Relief::carre(int r, int I, int J) const {
    Relief k; k.n = SM_FIN_N; k.pas = float(SM_FIN_COTE) / SM_FIN_N; k.x0 = x0 + I * SM_FIN_COTE; k.z0 = z0 + J * SM_FIN_COTE; k.h.assign(fins.begin() + size_t(r) * SM_FIN_H, fins.begin() + size_t(r + 1) * SM_FIN_H); k.haut = *std::max_element(k.h.begin(), k.h.end()); return k;
}

float Relief::hauteur(float x, float z) const {
    if (!dans(x, z)) return 0;
    if (!rang.empty() && fin(std::min(int((x - x0) / pas), n - 1), std::min(int((z - z0) / pas), n - 1)) >= 0) return smFin(rang.data(), fins.data(), carres(), x - x0, z - z0, 0);
    const float a = (x - x0) / pas, b = (z - z0) / pas; const int i = std::min(int(a), n - 1), j = std::min(int(b), n - 1);
    const float u = a - i, v = b - j, h00 = en(i, j), h11 = en(i + 1, j + 1);
    if (v >= u) { const float h01 = en(i, j + 1); return h00 + v * (h01 - h00) + u * (h11 - h01); }
    const float h10 = en(i + 1, j); return h00 + u * (h10 - h00) + v * (h11 - h10);
}

double Relief::couper(const D3& o, const D3& d, double L, V3& normale) const {
    if (!n) return -1;
    // La part du segment au-dessus de la grille, et sous le plus haut sommet.
    double t0 = 0, t1 = L; const double c0[2] = {x0, z0}, taille = double(n) * pas;
    for (int k = 0; k < 2; ++k) {
        const double p = o[2 * k], q = d[2 * k];
        if (std::fabs(q) < 1e-12) { if (p < c0[k] || p >= c0[k] + taille) return -1; continue; }
        double a = (c0[k] - p) / q, b = (c0[k] + taille - p) / q; if (a > b) std::swap(a, b);
        t0 = std::max(t0, a); t1 = std::min(t1, b);
    }
    if (o[1] + d[1] * t0 > haut) { if (d[1] >= 0) return -1; t0 = std::max(t0, (haut - o[1]) / d[1]); }
    else if (d[1] > 0) t1 = std::min(t1, (haut - o[1]) / d[1] + 1e-6);
    if (t0 >= t1) return -1;
    const double milieu = .5 * n;
    // Case après case, entre deux distances : la même marche pour la grille et pour un carré fin.
    auto marche = [&](auto&& soi, const float* H, int n, double pas, double x0, double z0, double t0, double t1, bool fine) -> double {
        auto borne = [&](double x) { return std::clamp(int(std::floor(x)), 0, n - 1); };
        const double gx = (o[0] - x0) / pas, gz = (o[2] - z0) / pas, dx = d[0] / pas, dz = d[2] / pas;
        int i = borne(gx + dx * (t0 + 1e-9)), j = borne(gz + dz * (t0 + 1e-9));
        const int pi = dx > 0 ? 1 : -1, pj = dz > 0 ? 1 : -1;
        double t = t0;
        while (t < t1) {
            const double ti = std::fabs(dx) < 1e-15 ? 1e30 : ((dx > 0 ? i + 1 : i) - gx) / dx, tj = std::fabs(dz) < 1e-15 ? 1e30 : ((dz > 0 ? j + 1 : j) - gz) / dz;
            const double fin = std::min({ti, tj, t1});
            if (const int r = fine ? -1 : this->fin(i, j); r >= 0) {
                const int I = int(i * pas) / SM_FIN_COTE, J = int(j * pas) / SM_FIN_COTE;
                if (const double a = soi(soi, fins.data() + size_t(r) * SM_FIN_H, SM_FIN_N, double(SM_FIN_COTE) / SM_FIN_N, x0 + I * SM_FIN_COTE, z0 + J * SM_FIN_COTE, t, fin, true); a >= 0) return a;
            } else if (fine || (plein(i, j) && !(trou > 0 && std::fabs((i + .5 - milieu) * pas) < trou && std::fabs((j + .5 - milieu) * pas) < trou))) {
                const float* q = H + size_t(j) * (n + 1) + i; const double h00 = q[0], h10 = q[1], h01 = q[n + 1], h11 = q[n + 2];
                // De part et d'autre de la diagonale, la hauteur au-dessus du triangle varie droit : un signe qui change est un choc.
                const double pente = dx - dz, diag = std::fabs(pente) < 1e-15 ? -1 : -((gx - i) - (gz - j)) / pente;
                double bouts[3] = {t, fin, fin}; int m = 1; if (diag > t && diag < fin) { bouts[1] = diag; m = 2; }
                for (int k = 0; k < m; ++k) {
                    const double a = bouts[k], b = bouts[k + 1]; if (b - a < 1e-12 && k + 1 < m) continue;
                    const double mi = .5 * (a + b), u = gx + dx * mi - i, v = gz + dz * mi - j;
                    const double hu = v >= u ? h11 - h01 : h10 - h00, hv = v >= u ? h01 - h00 : h11 - h10;
                    auto g = [&](double s) { return o[1] + d[1] * s - (h00 + (gx + dx * s - i) * hu + (gz + dz * s - j) * hv); };
                    const double ga = g(a), gb = g(b);
                    if (gb >= 0 && ga >= -1e-6) continue;
                    const double l = 1 / std::sqrt(hu * hu + hv * hv + pas * pas); normale = {float(-hu * l), float(pas * l), float(-hv * l)};
                    return ga > 0 ? a + (b - a) * ga / (ga - gb) : a;
                }
            }
            if (fin >= t1) break;
            t = fin;
            if (ti <= tj) { i += pi; if (i < 0 || i >= n) break; } else { j += pj; if (j < 0 || j >= n) break; }
        }
        return -1;
    };
    return marche(marche, h.data(), n, pas, x0, z0, t0, t1, false);
}

static V3 tourne(const std::array<float, 4>& q, V3 v) {
    const V3 u{q[0], q[1], q[2]}, a{2 * (u[1] * v[2] - u[2] * v[1]), 2 * (u[2] * v[0] - u[0] * v[2]), 2 * (u[0] * v[1] - u[1] * v[0])};
    return {v[0] + q[3] * a[0] + u[1] * a[2] - u[2] * a[1], v[1] + q[3] * a[1] + u[2] * a[0] - u[0] * a[2], v[2] + q[3] * a[2] + u[0] * a[1] - u[1] * a[0]};
}

int Decor::ajouter(const Actif& a) {
    Modele m; m.actif = a.id; const int base = int(matieres.size());
    matieres.insert(matieres.end(), a.matieres.begin(), a.matieres.end());
    for (auto& k : a.morceaux) if (k.coque.size() >= 4) m.coques.push_back({k.coque, base + k.matiere, a.matieres[k.matiere].densite < 100});
    modeles.push_back(std::move(m)); return int(modeles.size()) - 1;
}

void Decor::fixer() {
    JPH::RegisterDefaultAllocator();  // le lieu se prépare parfois avant la première simulation
    plans_.clear(); blocs_.clear(); boules_.clear();
    for (auto* r : {&pres, &loin}) { r->haut = r->h.empty() ? 0 : *std::max_element(r->h.begin(), r->h.end()); if (!r->fins.empty()) r->haut = std::max(r->haut, *std::max_element(r->fins.begin(), r->fins.end())); }
    struct Face { V3 n, p; };
    std::vector<std::vector<std::vector<Face>>> faces(modeles.size());
    for (size_t k = 0; k < modeles.size(); ++k) for (auto& c : modeles[k].coques) {
        auto& l = faces[k].emplace_back(); JPH::Array<JPH::Vec3> pts; for (auto& p : c.points) pts.push_back(JPH::Vec3(p[0], p[1], p[2]));
        JPH::ConvexHullBuilder b(pts); const char* err = nullptr; b.Initialize(INT_MAX, 1e-4f, err);
        for (auto* f : b.GetFaces()) if (!f->mRemoved) { const auto n = f->mNormal.Normalized(), p = pts[f->mFirstEdge->mStartIdx]; l.push_back({{n.GetX(), n.GetY(), n.GetZ()}, {p.GetX(), p.GetY(), p.GetZ()}}); }
    }
    for (size_t o = 0; o < objets.size(); ++o) {
        auto& x = objets[o]; auto& m = modeles[x.modele]; Boule B{{}, 0, int(blocs_.size()), int(m.coques.size())};
        auto monde = [&](V3 p) { V3 r = tourne(x.pose.q, {p[0] * x.echelle, p[1] * x.echelle, p[2] * x.echelle}); for (int i = 0; i < 3; ++i) r[i] += x.pose.p[i]; return r; };
        auto entoure = [](const std::vector<V3>& l, V3& c, float& r) {
            V3 a{1e9f, 1e9f, 1e9f}, b{-1e9f, -1e9f, -1e9f}; for (auto& p : l) for (int i = 0; i < 3; ++i) { a[i] = std::min(a[i], p[i]); b[i] = std::max(b[i], p[i]); }
            r = 0; for (int i = 0; i < 3; ++i) c[i] = .5f * (a[i] + b[i]);
            for (auto& p : l) r = std::max(r, std::hypot(p[0] - c[0], p[1] - c[1], p[2] - c[2]));
        };
        std::vector<V3> tous;
        for (size_t c = 0; c < m.coques.size(); ++c) {
            std::vector<V3> l; for (auto& p : m.coques[c].points) l.push_back(monde(p));
            Bloc b{int(o), m.coques[c].matiere, m.coques[c].feuillage, {}, 0, int(plans_.size()), int(faces[x.modele][c].size())}; entoure(l, b.centre, b.rayon);
            for (auto& f : faces[x.modele][c]) { const V3 n = tourne(x.pose.q, f.n), p = monde(f.p); plans_.push_back({{n[0], n[1], n[2], double(n[0]) * p[0] + double(n[1]) * p[1] + double(n[2]) * p[2]}}); }
            blocs_.push_back(b); tous.insert(tous.end(), l.begin(), l.end());
        }
        entoure(tous, B.centre, B.rayon); boules_.push_back(B);
    }
    cases_.assign(CASES * CASES, {}); float bas[2] = {1e9f, 1e9f}, haut[2] = {-1e9f, -1e9f};
    for (auto& B : boules_) if (B.nombre) for (int k = 0; k < 2; ++k) bas[k] = std::min(bas[k], B.centre[2 * k] - B.rayon - .01f), haut[k] = std::max(haut[k], B.centre[2 * k] + B.rayon + .01f);
    for (int k = 0; k < 2; ++k) case0_[k] = bas[k], pasCase_[k] = std::max((haut[k] - bas[k]) / CASES, 1e-3f);
    for (size_t i = 0; i < boules_.size(); ++i) if (auto& B = boules_[i]; B.nombre) {
        int c[2][2]; for (int k = 0; k < 2; ++k) for (int s = 0; s < 2; ++s) c[k][s] = std::clamp(int((B.centre[2 * k] + (s ? 1 : -1) * (B.rayon + .01f) - case0_[k]) / pasCase_[k]), 0, CASES - 1);
        for (int x = c[0][0]; x <= c[0][1]; ++x) for (int z = c[1][0]; z <= c[1][1]; ++z) cases_[x * CASES + z].push_back(int(i));
    }
}

float Decor::hauteur(float x, float z) const { return pres.dans(x, z) ? pres.hauteur(x, z) : loin.hauteur(x, z); }

float Decor::herbe(float x, float z) const { const float v = pousse.hauteur(x, z); return v <= 1 ? HERBE * std::max(v, 0.f) : HERBE + (HERBE_HAUTE - HERBE) * std::min(v - 1, 1.f); }

bool Decor::couper(const D3& o, const D3& d, double L, Passage& r, bool feuilles) const {
    bool la = false; double pres_ = L;
    for (auto* g : {&pres, &loin}) { V3 n; const double a = g->couper(o, d, pres_, n); if (a >= 0) { la = true; pres_ = a; r = {a, 1e9, n, -1, -1}; } }
    auto loinDe = [&](const V3& c, float rayon) {
        const double x = c[0] - o[0], y = c[1] - o[1], z = c[2] - o[2], t = std::clamp(x * d[0] + y * d[1] + z * d[2], 0., pres_), u = x - d[0] * t, v = y - d[1] * t, w = z - d[2] * t;
        return u * u + v * v + w * w > double(rayon) * rayon;
    };
    // Un bout court ne lit que les cases qu'il survole, dans le même ordre que la liste entière ; un long la lit toute.
    int c[2][2]; bool court = !cases_.empty(), dehors = false;
    for (int k = 0; k < 2 && court; ++k) {
        const double a = o[2 * k], b = a + d[2 * k] * pres_, x0 = (std::min(a, b) - .01 - case0_[k]) / pasCase_[k], x1 = (std::max(a, b) + .01 - case0_[k]) / pasCase_[k];
        if (x1 < 0 || x0 > CASES) dehors = true; else c[k][0] = int(std::clamp(x0, 0., CASES - 1.)), c[k][1] = int(std::clamp(x1, 0., CASES - 1.)), court = c[k][1] - c[k][0] < 4;
    }
    if (dehors) return la;
    // why: un champ de bataille porte des milliers de choses ; un rayon de deux cents mètres les interrogeait toutes. Au-delà de FOULE, il suit les cases qu'il traverse.
    static thread_local std::vector<int> suivies; bool tri = false;
    if (!court && boules_.size() > FOULE) {
        tri = true; suivies.clear(); double t0 = 0, t1 = pres_;
        for (int k = 0; k < 2; ++k) { const double p = o[2 * k] - case0_[k], q = d[2 * k], taille = CASES * double(pasCase_[k]); if (std::fabs(q) < 1e-12) continue; double a = -p / q, b = (taille - p) / q; if (a > b) std::swap(a, b); t0 = std::max(t0, a); t1 = std::min(t1, b); }
        int i[2], sens[2]; double suite[2], saut[2];
        for (int k = 0; k < 2; ++k) { const double p = (o[2 * k] + d[2 * k] * t0 - case0_[k]) / pasCase_[k], q = d[2 * k] / pasCase_[k]; i[k] = std::clamp(int(std::floor(p)), 0, CASES - 1); sens[k] = q > 0 ? 1 : -1; saut[k] = std::fabs(q) < 1e-12 ? 1e30 : 1 / std::fabs(q); suite[k] = std::fabs(q) < 1e-12 ? 1e30 : t0 + (q > 0 ? i[k] + 1 - p : p - i[k]) * saut[k]; }
        for (double t = t0; t <= t1;) { for (int b : cases_[i[0] * CASES + i[1]]) if (!loinDe(boules_[b].centre, boules_[b].rayon)) suivies.push_back(b); const int k = suite[0] <= suite[1] ? 0 : 1; t = suite[k]; suite[k] += saut[k]; i[k] += sens[k]; if (i[k] < 0 || i[k] >= CASES) break; }
        std::sort(suivies.begin(), suivies.end()); suivies.erase(std::unique(suivies.begin(), suivies.end()), suivies.end());
    }
    int pretes[64]; int n = 0;
    if (court) for (int x = c[0][0]; x <= c[0][1] && court; ++x) for (int z = c[1][0]; z <= c[1][1] && court; ++z) for (int i : cases_[x * CASES + z]) { if (loinDe(boules_[i].centre, boules_[i].rayon)) continue; if (n == 64) { court = false; break; } pretes[n++] = i; }
    if (court) { std::sort(pretes, pretes + n); n = int(std::unique(pretes, pretes + n) - pretes); }
    for (size_t rang = 0, tous = court ? size_t(n) : tri ? suivies.size() : boules_.size(); rang < tous; ++rang) {
        auto& B = boules_[court ? size_t(pretes[rang]) : tri ? size_t(suivies[rang]) : rang];
        if (!B.nombre || loinDe(B.centre, B.rayon)) continue;
        for (int k = B.premier; k < B.premier + B.nombre; ++k) {
            auto& b = blocs_[k]; if (!b.nombre || (b.feuillage && !feuilles) || loinDe(b.centre, b.rayon)) continue;
            double a = -1e9, f = 1e9; const std::array<double, 4>* entree = nullptr;
            for (int i = b.premier; i < b.premier + b.nombre && a < f; ++i) {
                auto& p = plans_[i].plan; const double h = p[0] * o[0] + p[1] * o[1] + p[2] * o[2] - p[3], v = p[0] * d[0] + p[1] * d[1] + p[2] * d[2];
                if (std::fabs(v) < 1e-12) { if (h > 0) f = -1e9; continue; }
                const double t = -h / v; if (v < 0) { if (t > a) { a = t; entree = &p; } } else f = std::min(f, t);
            }
            if (f - a < 1e-5 || f <= 2e-5 || std::max(a, 0.) >= pres_ || !entree) continue;
            la = true; pres_ = std::max(a, 0.); r = {pres_, f, {float((*entree)[0]), float((*entree)[1]), float((*entree)[2])}, b.objet, b.matiere};
        }
    }
    return la;
}

void Decor::autour(float x, float z, float rayon, std::vector<int>& l) const {
    l.clear(); if (cases_.empty()) return;
    int c[2][2]; for (int k = 0; k < 2; ++k) for (int s = 0; s < 2; ++s) { const float q = ((k ? z : x) + (s ? rayon : -rayon) - case0_[k]) / pasCase_[k]; if (s ? q < 0 : q >= CASES) return; c[k][s] = std::clamp(int(q), 0, CASES - 1); }
    for (int i = c[0][0]; i <= c[0][1]; ++i) for (int j = c[1][0]; j <= c[1][1]; ++j) { auto& q = cases_[i * CASES + j]; l.insert(l.end(), q.begin(), q.end()); }
    std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end());
}

float Decor::appui(float x, float z, float y, float rayon) const {
    float h = hauteur(x, z);
    static thread_local std::vector<int> ici; const bool tri = boules_.size() > FOULE; if (tri) autour(x, z, rayon, ici);
    for (size_t rang = 0, tous = tri ? ici.size() : boules_.size(); rang < tous; ++rang) {
        auto& B = boules_[tri ? size_t(ici[rang]) : rang];
        if (const float r = B.rayon + rayon; !B.nombre || std::hypot(B.centre[0] - x, B.centre[2] - z) > r || B.centre[1] + B.rayon < h) continue;
        for (int k = B.premier; k < B.premier + B.nombre; ++k) {
            auto& b = blocs_[k]; if (!b.nombre || b.feuillage || std::hypot(b.centre[0] - x, b.centre[2] - z) > b.rayon + rayon || b.centre[1] + b.rayon < h) continue;
            for (int i = 0; i < 5; ++i) {  // sous le milieu du pied et autour : il tient encore au bord d'une pierre
                const double X = x + (i == 1 ? rayon : i == 2 ? -rayon : 0), Z = z + (i == 3 ? rayon : i == 4 ? -rayon : 0); double lo = -1e9, hi = 1e9;
                for (int q = b.premier; q < b.premier + b.nombre && lo < hi; ++q) { auto& p = plans_[q].plan; const double s = p[3] - p[0] * X - p[2] * Z; if (std::fabs(p[1]) < 1e-9) { if (s < 0) hi = -1e9; } else if (p[1] > 0) hi = std::min(hi, s / p[1]); else lo = std::max(lo, s / p[1]); }
                if (lo < hi && hi <= y) h = std::max(h, float(hi));
            }
        }
    }
    return h;
}

bool Decor::degager(float& x, float& z, float bas, float haut, float rayon) const {
    static thread_local std::vector<int> ici; const bool tri = boules_.size() > FOULE;
    for (int tour = 0; tour < 8; ++tour) {
        double fort = 1e-4, vx = 0, vz = 0; if (tri) autour(x, z, rayon, ici);
        for (size_t rang = 0, tous = tri ? ici.size() : boules_.size(); rang < tous; ++rang) {
            auto& B = boules_[tri ? size_t(ici[rang]) : rang];
            if (!B.nombre || std::hypot(B.centre[0] - x, B.centre[2] - z) > B.rayon + rayon || B.centre[1] + B.rayon < bas || B.centre[1] - B.rayon > haut) continue;
            for (int k = B.premier; k < B.premier + B.nombre; ++k) {
                auto& b = blocs_[k]; if (!b.nombre || b.feuillage || std::hypot(b.centre[0] - x, b.centre[2] - z) > b.rayon + rayon || b.centre[1] + b.rayon < bas || b.centre[1] - b.rayon > haut) continue;
                double court = 1e9, cx = 0, cz = 0; bool dedans = true;
                for (int q = b.premier; q < b.premier + b.nombre; ++q) {  // un cylindre contre chaque face : hors d'une seule, il est hors de la pierre
                    auto& p = plans_[q].plan; const double l = std::hypot(p[0], p[2]), s = p[0] * x + p[1] * (p[1] > 0 ? bas : haut) + p[2] * z - p[3] - rayon * l;
                    if (s >= 0) { dedans = false; break; }
                    if (l > .15 && -s / l < court) court = -s / l, cx = p[0] / l, cz = p[2] / l;
                }
                if (dedans && court < 1e8 && court > fort) fort = court, vx = cx, vz = cz;
            }
        }
        if (fort <= 1e-4) return true;
        x += float(vx * (fort + 1e-3)); z += float(vz * (fort + 1e-3));
    }
    return false;
}

bool Decor::libre(const std::array<V3, 8>& l) const {
    V3 a = l[0], b = l[0]; for (auto& p : l) for (int i = 0; i < 3; ++i) a[i] = std::min(a[i], p[i]), b[i] = std::max(b[i], p[i]);
    auto pres = [&](const V3& c, float r) { for (int i = 0; i < 3; ++i) if (c[i] + r < a[i] || c[i] - r > b[i]) return false; return true; };
    static thread_local std::vector<int> ici; const bool tri = boules_.size() > FOULE; if (tri) autour(.5f * (a[0] + b[0]), .5f * (a[2] + b[2]), .5f * std::max(b[0] - a[0], b[2] - a[2]), ici);
    for (size_t rang = 0, tous = tri ? ici.size() : boules_.size(); rang < tous; ++rang) if (auto& B = boules_[tri ? size_t(ici[rang]) : rang]; B.nombre && pres(B.centre, B.rayon)) for (int k = B.premier; k < B.premier + B.nombre; ++k) {
        auto& q = blocs_[k]; if (!q.nombre || q.feuillage || !pres(q.centre, q.rayon)) continue;
        bool dehors = false;  // tout entier devant une de ses faces
        for (int i = q.premier; i < q.premier + q.nombre && !dehors; ++i) { auto& p = plans_[i].plan; dehors = std::all_of(l.begin(), l.end(), [&](auto& x) { return p[0] * x[0] + p[1] * x[1] + p[2] * x[2] >= p[3]; }); }
        // why: ses faces seules ne disent pas qu'une petite pierre est à côté d'un corps long : il dépasse de chacune. Celles de la boîte aussi séparent.
        if (!dehors) {
            const auto& o = objets[q.objet]; const auto& c = modeles[o.modele].coques[size_t(k - B.premier)].points;
            for (int j : {1, 2, 4}) {
                V3 n; for (int i = 0; i < 3; ++i) n[i] = l[j][i] - l[0][i];
                if (j == 4) { const V3 u{l[1][0] - l[0][0], l[1][1] - l[0][1], l[1][2] - l[0][2]}, v{l[2][0] - l[0][0], l[2][1] - l[0][1], l[2][2] - l[0][2]}; n = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}; }
                auto sur = [&](const V3& p) { return p[0] * n[0] + p[1] * n[1] + p[2] * n[2]; };
                float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f; for (auto& p : l) a0 = std::min(a0, sur(p)), a1 = std::max(a1, sur(p));
                for (auto& p : c) { V3 r = tourne(o.pose.q, {p[0] * o.echelle, p[1] * o.echelle, p[2] * o.echelle}); for (int i = 0; i < 3; ++i) r[i] += o.pose.p[i]; b0 = std::min(b0, sur(r)), b1 = std::max(b1, sur(r)); }
                if (b0 >= a1 || b1 <= a0) { dehors = true; break; }
            }
        }
        if (!dehors) return false;
    }
    return true;
}

bool Decor::voit(V3 a, V3 b) const {
    D3 d{double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]}; const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); if (l < 1e-6) return true;
    for (auto& x : d) x /= l; Passage p; return !couper({a[0], a[1], a[2]}, d, l, p, true);
}
}  // namespace sm
