#pragma once
// Ce qui se dessine sur la terre d'un lieu : ses murs pierre à pierre, l'arbre qui remplace chacun de ceux du jeu, et ce qui ne sert qu'à l'œil (buissons, éboulis, galets). Le même pour l'app et pour `outils/lieu`.
// Rien d'ici ne change ce qu'on touche : un buisson ne monte haut que loin des pas, pour ne pas cacher à l'œil ce qu'un soldat voit.
#include "Modeles.hpp"
#include "Route.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>

namespace poses {
using sm::V3; using sm::SommetModele;
struct Forme { std::vector<SommetModele> s; std::vector<uint32_t> i; };
inline uint32_t hasard(uint32_t x) { x = x * 747796405u + 2891336453u; const uint32_t w = ((x >> ((x >> 28) + 4)) ^ x) * 277803737u; return (w >> 22) ^ w; }
struct De { uint32_t g; float operator()() { g = hasard(g); return float(g >> 8) / 16777216.f; } };  // de 0 à 1
inline uint32_t graine(float x, float z) { return hasard(uint32_t(int32_t(std::floor(x * 8))) + hasard(uint32_t(int32_t(std::floor(z * 8))))); }
inline float bruit(float x, float z) {
    const float i = std::floor(x), j = std::floor(z); float f = x - i, g = z - j; f *= f * (3 - 2 * f); g *= g * (3 - 2 * g);
    auto h = [](float a, float b) { return float(hasard(uint32_t(int32_t(a)) + hasard(uint32_t(int32_t(b)))) >> 8) / 16777216.f; };
    return (h(i, j) * (1 - f) + h(i + 1, j) * f) * (1 - g) + (h(i, j + 1) * (1 - f) + h(i + 1, j + 1) * f) * g;
}

// Une pierre : ses huit coins, arêtes usées, rangés par leurs trois bits (le long, en haut, en travers). Son tour est sombre et son dessus clair : c'est ce qui la détache de ses voisines.
inline void tailler(Forme& t, const std::vector<V3>& q, V3 teinte, uint32_t g, float use) {
    auto plus = [](V3 a, V3 b, float k) { return V3{a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k}; };
    auto dot = [](V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    auto vec = [](V3 a, V3 b) { return V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
    auto un = [&](V3 a) { const float l = std::sqrt(std::max(dot(a, a), 1e-12f)); return V3{a[0] / l, a[1] / l, a[2] / l}; };
    De de{g}; V3 o{}; for (auto& c : q) o = plus(o, c, .125f);
    uint32_t bord[8][3], dans[8][3];
    for (int a = 0; a < 3; ++a) for (int s = 0; s < 2; ++s) {
        const int A = 1 << a, B = 1 << (a + 1) % 3, D = 1 << (a + 2) % 3, z = s ? A : 0; V3 n = un(vec(plus(q[z | B | D], q[z], -1), plus(q[z | D], q[z | B], -1))); if (dot(n, plus(q[z], o, -1)) < 0) n = {-n[0], -n[1], -n[2]};
        const V3 m = un(plus(n, {de() - .5f, de() - .5f, de() - .5f}, .26f)); const float ton = .90f + .20f * de(), dessus = std::clamp(n[1], 0.f, 1.f);
        for (int k : {0, B, D, B | D}) { const int i = z | k; const V3 e1 = plus(q[i ^ B], q[i], -1), e2 = plus(q[i ^ D], q[i], -1); const float l1 = std::sqrt(dot(e1, e1)), l2 = std::sqrt(dot(e2, e2)), haut = i & 2 ? .86f : .52f;
            for (int r = 0; r < 2; ++r) {
                const float w = r ? use + .045f : use; const V3 p = plus(plus(q[i], e1, std::min(w, .34f * l1) / l1), e2, std::min(w, .34f * l2) / l2), v = r ? m : un(plus(m, un(plus(q[i], o, -1)), .45f)); const float c = r ? ton : ton * (haut + (1.10f - haut) * dessus);
                t.s.push_back({{p[0], p[1], p[2]}, {v[0], v[1], v[2]}, {teinte[0] * c, teinte[1] * c, teinte[2] * c}, r ? 1.f : .55f + .45f * dessus, 0, sm::M_BATI}); (r ? dans : bord)[i][a] = uint32_t(t.s.size() - 1);
            } }
    }
    auto tri = [&](uint32_t a, uint32_t b, uint32_t c) { auto p = [&](uint32_t i) { return V3{t.s[i].p[0], t.s[i].p[1], t.s[i].p[2]}; }; const V3 A = p(a), n = vec(plus(p(b), A, -1), plus(p(c), A, -1)); if (dot(n, plus(A, o, -1)) < 0) std::swap(b, c); t.i.insert(t.i.end(), {a, b, c}); };
    auto carre = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d) { tri(a, b, c); tri(a, c, d); };
    for (int a = 0; a < 3; ++a) { const int A = 1 << a, B = 1 << (a + 1) % 3, D = 1 << (a + 2) % 3, b = (a + 1) % 3, d = (a + 2) % 3;
        for (int z : {0, A}) { const int k[4] = {z, z | B, z | B | D, z | D}; carre(dans[k[0]][a], dans[k[1]][a], dans[k[2]][a], dans[k[3]][a]); for (int j = 0; j < 4; ++j) carre(bord[k[j]][a], bord[k[(j + 1) % 4]][a], dans[k[(j + 1) % 4]][a], dans[k[j]][a]); }
        for (int k : {0, B, D, B | D}) carre(bord[k][b], bord[k | A][b], bord[k | A][d], bord[k][d]); }
    for (int i = 0; i < 8; ++i) tri(bord[i][0], bord[i][1], bord[i][2]);
}
// Le ton d'une pierre dans son mur : ocre, grise, pâle, brune ou verdie.
inline V3 moellon(uint32_t g, V3 base) {
    static const float T[6][3] = {{1, 1, 1}, {.80f, .82f, .86f}, {1.20f, 1.18f, 1.12f}, {.92f, .80f, .68f}, {.74f, .86f, .62f}, {1.10f, 1.02f, .88f}}; g = hasard(g + 5); const uint32_t k = g % 100; const auto& t = T[k < 34 ? 0 : k < 54 ? 1 : k < 68 ? 2 : k < 80 ? 3 : k < 88 ? 4 : 5]; const float f = .90f + .20f * float(g >> 8 & 255u) / 255;
    return {base[0] * t[0] * f, base[1] * t[1] * f, base[2] * t[2] * f};
}
constexpr V3 PIERRE{.44f, .395f, .315f};   // le ton moyen de la roche peinte (`pierreLieu`, ombres/Lieu.metal)
inline bool enPierre(const sm::Decor& d, const sm::Decor::Modele& m) { if (m.coques.empty()) return true; const auto& id = d.matieres[size_t(m.coques[0].matiere)].id; return id == "moellon" || id == "granit" || id == "gres" || id == "basalte" || id == "paroi"; }  // sinon : du bois, de la toile, du fer
inline Forme mur(const sm::Decor& d, const sm::Decor::Modele& m, bool paroi) {  // les coques d'un mur, ou les saillies d'une paroi
    Forme t; uint32_t g = 5; for (auto& c : m.coques) { auto& M = d.matieres[size_t(c.matiere)]; if (c.points.size() != 8 || (M.id == "paroi") != paroi) continue; g = hasard(g); tailler(t, c.points, moellon(g, M.id == "moellon" || paroi ? PIERRE : V3{M.teinte[0], M.teinte[1], M.teinte[2]}), g, paroi ? .10f : .028f); } return t;
}

// Un rocher du jeu, sans son grain : ses sommets voisins se rejoignent, ses cassures se peignent. Ses quatre finesses, m.
constexpr float ROCHER[4] = {.035f, .06f, .11f, .22f};
inline Forme serrer(const Forme& t, float pas) {
    Forme r; std::map<std::array<int, 3>, uint32_t> ou; std::vector<uint32_t> vers(t.s.size()); std::vector<float> k; std::vector<std::array<uint32_t, 3>> l;
    for (size_t i = 0; i < t.s.size(); ++i) {
        auto& p = t.s[i].p; auto [x, neuf] = ou.try_emplace({int(std::floor(p[0] / pas)), int(std::floor(p[1] / pas)), int(std::floor(p[2] / pas))}, uint32_t(r.s.size())); if (neuf) { r.s.push_back({{}, {}, {PIERRE[0], PIERRE[1], PIERRE[2]}, 1, 0, sm::M_PIERRE}); k.push_back(0); }
        vers[i] = x->second; for (int j = 0; j < 3; ++j) r.s[x->second].p[j] += p[j]; k[x->second] += 1;
    }
    for (size_t i = 0; i < r.s.size(); ++i) for (float& q : r.s[i].p) q /= k[i];
    for (size_t i = 0; i + 2 < t.i.size(); i += 3) { std::array<uint32_t, 3> v{vers[t.i[i]], vers[t.i[i + 1]], vers[t.i[i + 2]]}; if (v[0] == v[1] || v[1] == v[2] || v[0] == v[2]) continue; std::rotate(v.begin(), std::min_element(v.begin(), v.end()), v.end()); l.push_back(v); }
    std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end());
    for (auto& v : l) { const auto &A = r.s[v[0]].p, &B = r.s[v[1]].p, &C = r.s[v[2]].p; const float a[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, b[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]}, n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; for (auto i : v) for (int j = 0; j < 3; ++j) r.s[i].n[j] += n[j]; r.i.insert(r.i.end(), v.begin(), v.end()); }
    for (auto& s : r.s) { const float q = std::sqrt(s.n[0] * s.n[0] + s.n[1] * s.n[1] + s.n[2] * s.n[2]); if (q > 1e-9f) for (float& x : s.n) x /= q; else s.n[1] = 1; }
    return r;
}

struct Place { const sm::ModeleDecor* m; float p[3], lacet, echelle; };
constexpr float ARBRE_HAUT = 7.2f;   // m : la hauteur de l'arbre du jeu
// L'arbre qu'on voit là où le jeu en a un : surtout des chênes, des bouleaux par bouquets, des pins où la terre monte.
inline Place arbre(const sm::Modeles& l, const sm::Decor::Objet& o) {
    const float x = o.pose.p[0], z = o.pose.p[2], b = bruit(x * .021f + 7, z * .021f + 3); De de{graine(x, z)}; const float t = de();
    const auto f = l.famille(o.pose.p[1] > 26 + 18 * t ? "pin" : b > .62f && t < .8f ? "bouleau" : t > .93f ? "bouleau" : "chene"); if (f.empty()) return {nullptr, {}, 0, 0};
    auto* m = f[size_t(de() * f.size()) % f.size()]; return {m, {x, o.pose.p[1], z}, 2 * std::atan2(o.pose.q[1], o.pose.q[3]), o.echelle * (.55f + .45f * ARBRE_HAUT / m->taille[1])};
}
// Ce qu'on ajoute pour l'œil, toujours pareil pour une même terre. Un lieu fabriqué a déjà ses arbres, ses buissons et ses rochers : il ne reçoit que le menu, au pied des parois.
inline std::vector<Place> garnir(const sm::Decor& d, const sm::Modeles& l) {
    std::vector<Place> r; if (l.liste.empty()) return r;
    const auto buissons = l.famille("buisson"), eboulis = l.famille("eboulis"), galets = l.famille("galets"), pins = l.famille("pin"), moussus = l.famille("moussu"), souches = l.famille("souche"); if (buissons.empty() || eboulis.empty() || galets.empty() || pins.empty()) return r;
    auto H = [&](float x, float z) { return d.hauteur(x, z); };
    auto pente = [&](float x, float z, float e) { const float a = (H(x + e, z) - H(x - e, z)) / (2 * e), b = (H(x, z + e) - H(x, z - e)) / (2 * e); return std::sqrt(a * a + b * b); };
    auto route = [&](float x, float z) { if (d.route.demi <= 0) return 99.f; const float k = smRoutePente(x, d.route); return std::fabs(z - smRoute(x, d.route)) / std::sqrt(1 + k * k); };
    auto pas = [&](float x, float z, float R) { if (d.pousse.h.empty()) return true; for (int i = 0; i < 9; ++i) { const float a = i * .785f, q = i ? R : 0, w = d.pousse.hauteur(x + q * std::cos(a), z + q * std::sin(a)); if (w < .88f && w > -.5f) return false; } return true; };  // loin d'un sentier
    auto mettre = [&](const std::vector<const sm::ModeleDecor*>& f, float x, float z, float ech, De& de, float enfonce = .04f) { auto* m = f[size_t(de() * f.size()) % f.size()]; const float w = .35f * ech * std::min(m->taille[0], m->taille[2]); r.push_back({m, {x, std::min({H(x, z), H(x + w, z), H(x - w, z), H(x, z + w), H(x, z - w)}) - enfonce, z}, 6.283f * de(), ech}); };
    const bool fait = !d.sols.empty(); auto vert = [&](float x, float z) { if (!fait) return true; const int n = d.pres.n + 1, i = std::clamp(int((x - d.pres.x0) / d.pres.pas + .5f), 0, n - 1), j = std::clamp(int((z - d.pres.z0) / d.pres.pas + .5f), 0, n - 1), s = d.sols[size_t(j) * n + i].sol; return s == SM_HERBE || s == SM_HERBE_SECHE || s == SM_LITIERE; };
    const float COTE = 232, C = 8.5f; const int n = int(COTE / C);
    for (int j = -n; j <= n; ++j) for (int i = -n; i <= n; ++i) {
        De de{graine(i * 31.7f + 4, j * 17.3f - 9)}; const float x = (i + de()) * C, z = (j + de()) * C, t = de(), rt = route(x, z), dx = x - d.couche[0], dz = z - d.couche[2]; if (rt < 5.2f || std::hypot(dx, dz) < 24 || H(x, z) <= .05f) continue;
        const float raide = pente(x, z, 1.2f);
        // Le pied et le haut d'une paroi : autour, la terre monte ou descend d'un coup.
        float monte = 0, descend = 0; for (int k = 0; k < 8; ++k) { const float a = k * .785f, h = H(x + 5 * std::cos(a), z + 5 * std::sin(a)) - H(x, z); monte = std::max(monte, h); descend = std::max(descend, -h); }
        if (raide < .55f && monte > 4.2f) { if (!pas(x, z, 2.5f)) continue; if (fait) { if (t < .30f) mettre(eboulis, x, z, .30f + .35f * de(), de, .10f); else if (t < .55f) mettre(galets, x, z, .8f + .6f * de(), de, 0); else if (t < .75f && vert(x, z)) mettre(buissons, x, z, .25f + .25f * de(), de); continue; } if (t < .36f) mettre(eboulis, x, z, .55f + .65f * de(), de, .10f); else if (t < .52f) mettre(buissons, x, z, .7f + .5f * de(), de); else if (t < .64f) mettre(pins, x, z, .45f + .30f * de(), de); if (de() < .25f) mettre(galets, x + 2 * de() - 1, z + 2 * de() - 1, .8f + .6f * de(), de, 0); continue; }
        if (fait) continue;
        if (raide < .60f && descend > 4.2f) { if (!pas(x, z, 2.5f)) continue; if (t < .26f) mettre(pins, x, z, .42f + .38f * de(), de, .10f); else if (t < .54f) mettre(buissons, x, z, .6f + .6f * de(), de); continue; }
        if (raide > .62f) continue;
        // Le pré : des buissons par bouquets, quelques pierres ; bas près des pas et de la route.
        const float bouquet = bruit(x * .034f + 40, z * .034f + 11); const bool haut = rt > 13 && pas(x, z, 6); if (!haut && !pas(x, z, 1.6f)) continue;
        if (t < (bouquet > .60f ? .50f : .05f)) { mettre(buissons, x, z, haut ? .55f + .55f * de() : .22f + .10f * de(), de); if (bouquet > .60f && de() < .6f) mettre(buissons, x + 2.6f * de() - 1.3f, z + 2.6f * de() - 1.3f, haut ? .35f + .35f * de() : .20f + .08f * de(), de); }
        else if (t > .955f) mettre(galets, x, z, .8f + .8f * de(), de, 0); else if (t > .935f && haut && !moussus.empty()) mettre(moussus, x, z, .28f + .25f * de(), de, .08f); else if (t > .925f && bouquet > .45f && !souches.empty()) mettre(souches, x, z, .45f + .25f * de(), de, .05f);
    }
    // Au pied de chaque rocher et de chaque mur, ce que le temps y a laissé : des cailloux, une touffe serrée contre la pierre.
    for (auto& o : d.objets) { auto& m = d.modeles[size_t(o.modele)]; if (m.actif != "rocher") continue; De de{graine(o.pose.p[0], o.pose.p[2]) + 9}; const float R = 1.25f * o.echelle;
        for (int k = 0; k < 3; ++k) { const float a = 6.283f * de(), x = o.pose.p[0] + R * std::cos(a), z = o.pose.p[2] + R * std::sin(a), u = de(); if (u > .75f || route(x, z) < 4.6f || pente(x, z, 1) > .7f) continue; if (u < .42f) mettre(galets, x, z, .45f + .16f * o.echelle, de, 0); else if (vert(x, z)) mettre(buissons, x, z, std::min(.20f + .05f * o.echelle, .42f), de); } }
    std::stable_sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.m < b.m; }); return r;
}
// La finesse à prendre : la plus légère dont l'écart ne se voit pas. `pixels` : ceux d'un mètre vu à un mètre.
inline int finesse(const sm::ModeleDecor& m, float echelle, float pixels, float loin) { int k = 3; while (k && m.finesses[k].ecart * echelle * pixels > loin) --k; return k; }
}  // namespace poses
