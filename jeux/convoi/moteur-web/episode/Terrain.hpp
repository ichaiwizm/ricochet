#pragma once
// Le lieu tel que tous ses hommes le lisent : une grille d'un mètre pour la terre, une de vingt-cinq centimètres pour ce qui les arrête, décor et objets posés ensemble ; et le chemin vers l'ennemi, le même pour tous ceux d'un camp.
#include "Decor.hpp"
#include "Equipe.hpp"
#include "Outils.hpp"
#include "Soldats.hpp"
#include <cmath>
#include <cstdint>

namespace ep {

inline constexpr int DX[] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[] = {0, 0, 1, -1, 1, -1, 1, -1};

struct Carte final : Guide {
    int n = 512; float pas = 1, x0 = -256, z0 = -256;     // n cases de côté
    std::vector<float> h;                                  // (n+1)² hauteurs
    std::vector<uint8_t> passe, relie;                     // 1 : un homme y tient debout, 2 : il y grimpe ou s'y laisse glisser, une paroi de tranchée ; et l'on peut y aller depuis le reste du lieu
    std::vector<uint8_t> fin; const Lieu* lieu = nullptr;  // la grille y dit mal la terre, plus finement creusée : sa hauteur se demande au lieu
    const sm::Decor* decor = nullptr;
    static constexpr float PAROI = 2.4f;                   // m, la plus haute qu'un homme franchit
    // Où le milieu d'un homme ne peut pas être : F mailles par case. FIXE : le décor ; en dessous, combien d'objets posés la couvrent.
    static constexpr int F = 4; static constexpr float RAYON = .32f; static constexpr uint16_t FIXE = 0x8000; std::vector<uint16_t> plein;
    // why: un chemin tracé de case libre en case libre passait à travers un mur plus mince qu'elles. Chaque case a un point où l'on tient, et la liste des voisines qu'on atteint tout droit de là.
    std::vector<uint8_t> point, arete, serre;              // la maille où l'on tient, 255 : aucune ; un bit par voisine, dans l'ordre de DX ; quelque chose gêne ici ou tout près

    void lire(const Lieu& l, const sm::Decor* d, Equipe& e) {
        if (d && d->pres.n) { const float cote = d->pres.n * d->pres.pas; x0 = d->pres.x0; z0 = d->pres.z0; n = std::clamp(int(cote), 64, 1024); pas = cote / n; }
        lieu = &l; decor = d; h.resize(size_t(n + 1) * (n + 1)); passe.assign(size_t(n) * n, 0); relie = fin = arete = passe; serre.assign(passe.size(), 1); point.assign(passe.size(), 255); plein.assign(passe.size() * F * F, FIXE);
        e.faire(n + 1, [&](int k) { for (int i = 0; i <= n; ++i) h[size_t(k) * (n + 1) + i] = l.hauteur(x0 + i * pas, z0 + k * pas); });
        e.faire(n, [&](int k) { for (int i = 0; i < n; ++i) {
            const size_t c = size_t(k) * n + i; const float x = x0 + (i + .5f) * pas, z = z0 + (k + .5f) * pas; float bas = 1e9f, haute = -1e9f;
            for (int q = 0; q < 9; ++q) { const float u = x + (q % 3 - 1) * .35f * pas, w = z + (q / 3 - 1) * .35f * pas, y = l.hauteur(u, w); bas = std::min(bas, y); haute = std::max(haute, y); if (std::fabs(y - grille(u, w)) > .06f) fin[c] = 1; }
            if (i < 2 || k < 2 || i > n - 3 || k > n - 3 || !l.dedans({x, .5f * (bas + haute), z})) continue;
            if (pente(i, k) < .95f * Lieu::PENTE && haute - bas < Lieu::PENTE * pas) passe[c] = 1;
            else {
                for (int b = -1; b <= 2; ++b) for (int a = -1; a <= 2; ++a) { const float y = h[size_t(k + b) * (n + 1) + i + a]; bas = std::min(bas, y); haute = std::max(haute, y); }
                if (haute - bas > .5f && haute - bas < PAROI) passe[c] = 2; else continue;
            }
            // La case d'un coup ; maille par maille seulement si quelque chose s'y trouve.
            const bool grimpe = passe[c] == 2, vide = l.place({x, bas - .05f, z}, 1.8f + haute - bas, RAYON + .72f * pas); bool un = vide;
            for (int q = 0; q < F * F; ++q) { const float u = x0 + (i + (q % F + .5f) / F) * pas, w = z0 + (k + (q / F + .5f) / F) * pas; if (vide || l.place({u, grimpe ? haute + .05f : l.hauteur(u, w), w}, 1.7f, RAYON)) plein[maille(i * F + q % F, k * F + q / F)] = 0, un = true; }
            if (!un) passe[c] = 0;
        } });
        e.faire(n, [&](int k) { for (int i = 0; i < n; ++i) poser(i, k); });
        e.faire(n, [&](int k) { for (int i = 0; i < n; ++i) relier(i, k); });
        e.faire(n, [&](int k) { for (int i = 0; i < n; ++i) gener(i, k); });
        // Le plus grand morceau d'un seul tenant : personne n'est posé sur un rocher d'où l'on ne descend pas, ni dans un enclos.
        std::vector<int> de(passe.size(), 0), file; int mieux = 0, taille = 0, no = 0;
        for (size_t c = 0; c < passe.size(); ++c) if (point[c] < 255 && !de[c]) { file.assign(1, int(c)); de[c] = ++no; for (size_t q = 0; q < file.size(); ++q) for (int o = 0; o < 8; ++o) if (arete[size_t(file[q])] >> o & 1) if (const int v = file[q] + DX[o] + DZ[o] * n; !de[size_t(v)]) de[size_t(v)] = no, file.push_back(v); if (int(file.size()) > taille) taille = int(file.size()), mieux = no; }
        for (size_t c = 0; c < passe.size(); ++c) relie[c] = point[c] < 255 && de[c] == mieux;
    }
    float pente(int i, int k) const { const float* a = &h[size_t(k) * (n + 1) + i]; const float gx = .5f * (a[1] + a[n + 2] - a[0] - a[n + 1]) / pas, gz = .5f * (a[n + 1] + a[n + 2] - a[0] - a[1]) / pas; return long2(gx, gz); }
    float haut(float x, float z) const { const int c = casier(x, z); return c >= 0 && fin[size_t(c)] ? lieu->hauteur(x, z) : grille(x, z); }
    float grille(float x, float z) const {
        const float a = std::clamp((x - x0) / pas, 0.f, n - .001f), b = std::clamp((z - z0) / pas, 0.f, n - .001f); const int i = int(a), k = int(b); const float u = a - i, v = b - k; const float* p = &h[size_t(k) * (n + 1) + i];
        return (p[0] * (1 - u) + p[1] * u) * (1 - v) + (p[n + 1] * (1 - u) + p[n + 2] * u) * v;
    }
    int casier(float x, float z) const { const float a = (x - x0) / pas, b = (z - z0) / pas; if (!(a >= 0 && b >= 0 && a < n && b < n)) return -1; return int(b) * n + int(a); }

    // MARK: ce qui arrête un homme
    size_t maille(int i, int k) const { return size_t(k) * size_t(n * F) + size_t(i); }
    uint16_t la(float x, float z) const { const float a = (x - x0) / pas * F, b = (z - z0) / pas * F; return a >= 0 && b >= 0 && a < n * F && b < n * F ? plein[maille(int(a), int(b))] : FIXE; }
    bool libre(float x, float z) const { return !la(x, z); }
    bool droit(float ax, float az, float bx, float bz) const {  // on y va sans rien contourner
        const float dx = bx - ax, dz = bz - az; const int k = int(long2(dx, dz) / .12f) + 1; for (int q = 1; q <= k; ++q) if (!libre(ax + dx * q / k, az + dz * q / k)) return false; return true;
    }
    // La place libre la plus proche, à moins de `r`.
    bool proche(float x, float z, float r, float& ox, float& oz) const {
        if (libre(x, z)) { ox = x; oz = z; return true; }
        const float m = pas / F; const int i0 = int(std::floor((x - x0) / m)), k0 = int(std::floor((z - z0) / m)), R = int(std::ceil(r / m)); float d = r * r; bool oui = false;
        for (int g = 1; g <= R && !(oui && (g - 1) * m * (g - 1) * m > d); ++g) for (int b = -g; b <= g; ++b) for (int a = -g; a <= g; a += std::abs(b) == g ? 1 : 2 * g) { const float u = x0 + (i0 + a + .5f) * m, w = z0 + (k0 + b + .5f) * m, e = (u - x) * (u - x) + (w - z) * (w - z); if (e < d && libre(u, w)) d = e, ox = u, oz = w, oui = true; }
        return oui;
    }
    // De quoi s'étendre depuis (x, z) dans ce sens : la longueur libre, m, jusqu'à `l`.
    float place(float x, float z, float ux, float uz, float l) const { for (float e = .25f; e < l; e += .25f) if (!libre(x + e * ux, z + e * uz)) return e - .25f; return libre(x + l * ux, z + l * uz) ? l : l - .25f; }
    V3 ou(int c) const { const int q = point[size_t(c)]; return {x0 + (c % n + (q % F + .5f) / F) * pas, 0, z0 + (c / n + (q / F + .5f) / F) * pas}; }

    void poser(int i, int k) {
        static constexpr uint8_t ORDRE[] = {5, 6, 9, 10, 1, 2, 4, 7, 8, 11, 13, 14, 0, 3, 12, 15}; const size_t c = size_t(k) * n + i; point[c] = 255; if (!passe[c]) return;
        for (int q : ORDRE) if (!plein[maille(i * F + q % F, k * F + q / F)]) { point[c] = uint8_t(q); return; }
    }
    void relier(int i, int k) {
        const int c = k * n + i; arete[size_t(c)] = 0; if (point[size_t(c)] == 255 || i < 1 || k < 1 || i >= n - 1 || k >= n - 1) return; const V3 a = ou(c); uint8_t l = 0;
        for (int q = 0; q < 8; ++q) if (const int v = c + DX[q] + DZ[q] * n; point[size_t(v)] < 255) { const V3 b = ou(v); if (droit(a[0], a[2], b[0], b[2]) && droit(b[0], b[2], a[0], a[2])) l |= uint8_t(1 << q); }
        arete[size_t(c)] = l;
    }
    bool net(int i, int k) const { for (int b = 0; b < F; ++b) for (int a = 0; a < F; ++a) if (plein[maille(i * F + a, k * F + b)]) return false; return true; }
    void gener(int i, int k) { bool g = i < 1 || k < 1 || i >= n - 1 || k >= n - 1; for (int b = -1; b <= 1 && !g; ++b) for (int a = -1; a <= 1 && !g; ++a) g = !net(i + a, k + b); serre[size_t(k) * n + i] = g; }

    // MARK: les objets posés, les engins, les épaves : ce qui est dans la scène et pas au décor
    struct Objet { int grain; V3 bas, haut; bool engin = false; int de = -1; bool la = false, su = false; sm::Pose pose{}; V3 c{}, x[3]{}; };  // sa boîte, dans son repère ; où il était la dernière fois, son milieu et ses trois demi-côtés ; `de` : l'engin dont il est un morceau
    std::vector<Objet> objets; size_t vus = 0, tour = 0; int poses = 0; int monde = -1;
    static V3 tourner(const std::array<float, 4>& q, V3 p) { const V3 u{q[0], q[1], q[2]}; auto x = [](V3 a, V3 b) { return V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }; const V3 t = x(u, p) * 2.f; return p + t * q[3] + x(u, t); }
    static bool dedans(const Objet& o, V3 p, float marge) { for (int k : {0, 2}) { const float l = norme(o.x[k]); if (std::fabs(dot(p - o.c, o.x[k])) > l * (l + marge)) return false; } return true; }
    void marquer(const Objet& o, int sens) {
        poses += sens;
        float nx[5] = {1, 0}, nz[5] = {0, 1}, r[5]; int m = 2; for (auto& e : o.x) if (const float l = long2(e[0], e[2]); l > .02f) nx[m] = -e[2] / l, nz[m++] = e[0] / l;
        for (int q = 0; q < m; ++q) { r[q] = RAYON; for (auto& e : o.x) r[q] += std::fabs(e[0] * nx[q] + e[2] * nz[q]); }
        const float t = pas / F; const int M = n * F, i0 = std::clamp(int((o.c[0] - r[0] - x0) / t), 0, M - 1), i1 = std::clamp(int((o.c[0] + r[0] - x0) / t), 0, M - 1), k0 = std::clamp(int((o.c[2] - r[1] - z0) / t), 0, M - 1), k1 = std::clamp(int((o.c[2] + r[1] - z0) / t), 0, M - 1);
        for (int k = k0; k <= k1; ++k) for (int i = i0; i <= i1; ++i) { const float u = x0 + (i + .5f) * t - o.c[0], w = z0 + (k + .5f) * t - o.c[2]; bool d = true; for (int q = 0; q < m && d; ++q) d = std::fabs(u * nx[q] + w * nz[q]) <= r[q]; if (d) plein[maille(i, k)] = uint16_t(plein[maille(i, k)] + sens); }
        const int a0 = std::max(2, i0 / F), a1 = std::min(n - 3, i1 / F), b0 = std::max(2, k0 / F), b1 = std::min(n - 3, k1 / F);
        for (int k = b0; k <= b1; ++k) for (int i = a0; i <= a1; ++i) poser(i, k);
        for (int k = b0 - 1; k <= b1 + 1; ++k) for (int i = a0 - 1; i <= a1 + 1; ++i) relier(i, k), gener(i, k);
    }
    void suivre(const sm::Simulation& s, Objet& o) {
        const bool present = s.corps(o.grain) >= 0; if (!present) { if (o.la) marquer(o, -1); o.la = o.su = false; return; }
        const sm::Pose p = s.pose(o.grain); float dp = 0, dq = 0; for (int i = 0; i < 3; ++i) dp = std::max(dp, std::fabs(p.p[i] - o.pose.p[i])); for (int i = 0; i < 4; ++i) dq = std::max(dq, std::fabs(p.q[i] - o.pose.q[i]));
        if (o.su && dp < .04f && dq < .02f && o.de < 0) return;
        Objet v = o; v.pose = p; v.su = true; const V3 m = (o.bas + o.haut) * .5f, d = (o.haut - o.bas) * .5f; v.c = tourner(p.q, m) + V3{p.p[0], p.p[1], p.p[2]}; float haute = 0; for (int k = 0; k < 3; ++k) { V3 e{}; e[k] = d[k]; v.x[k] = tourner(p.q, e); haute += std::fabs(v.x[k][1]); }
        const float g = haut(v.c[0], v.c[2]); v.la = v.c[1] + haute > g + Lieu::MARCHE && v.c[1] - haute < g + 1.6f;  // plus bas il l'enjambe, plus haut il passe dessous
        if (v.la && o.de >= 0) if (auto& e = objets[size_t(o.de)]; e.la && dedans(e, v.c, .1f)) v.la = false;  // encore sur l'engin, dont la caisse compte déjà
        if (o.su && o.la == v.la && dp < .04f && dq < .02f) return;
        if (o.la) marquer(o, -1); o = v; if (o.la) marquer(o, 1);
    }
    // Un seizième des objets à chaque appel, les engins à chaque fois ; tout : au début, et quand des hommes arrivent.
    void relever(const sm::Simulation& s, bool tout) {
        auto& E = s.exemplaires(); if (monde != s.monde() || vus > E.size()) { for (auto& o : objets) if (o.la) marquer(o, -1); objets.clear(); vus = 0; monde = s.monde(); }
        const size_t neufs = objets.size();
        for (; vus < E.size(); ++vus) {
            auto& A = *E[vus].actif; if (A.peau) continue; auto& M = A.morceaux; float masse = 0; size_t gros = 0; for (size_t q = 0; q < M.size(); ++q) { masse += M[q].masse; if (M[q].masse > M[gros].masse) gros = q; } if (masse < 12) continue;  // ni les hommes, ni leurs armes
            auto boite = [&](size_t q, Objet& o) { for (auto& p : M[q].coque) for (int i = 0; i < 3; ++i) o.bas[size_t(i)] = std::min(o.bas[size_t(i)], p[size_t(i)]), o.haut[size_t(i)] = std::max(o.haut[size_t(i)], p[size_t(i)]); };
            const V3 loin_{1e9f, 1e9f, 1e9f}; int de = -1; const int g0 = E[vus].premierGrain;
            if (A.machine.presente) { Objet o{g0 + int(gros), loin_, loin_ * -1.f}; for (size_t q = 0; q < M.size(); ++q) if (M[q].masse > 6) boite(q, o); if (o.bas[0] < o.haut[0]) o.engin = true, de = int(objets.size()), objets.push_back(o); }
            for (size_t q = 0; q < M.size(); ++q) if (M[q].masse >= 4 && !M[q].coque.empty()) { Objet o{g0 + int(q), loin_, loin_ * -1.f}; boite(q, o); o.de = de; objets.push_back(o); }
        }
        for (size_t q = 0; q < objets.size(); ++q) if (tout || q >= neufs || objets[q].engin || q % 16 == tour % 16) suivre(s, objets[q]);
        ++tour;
    }

    // MARK: voir et tirer
    // Jusqu'où va ce trait avant un objet posé, de 0 à 1.
    float objet(V3 a, V3 b) const {
        if (!poses) return 1; const V3 d = b - a; const int k = int(long2(d[0], d[2]) / .4f) + 1; bool un = poses < 48; for (int q = 0; q <= k && !un; ++q) { const uint16_t c = la(a[0] + d[0] * q / k, a[2] + d[2] * q / k); un = c & (FIXE - 1) && c != FIXE; }
        float m = 1; if (un) for (auto& o : objets) if (o.la) {
            float t0 = -1e9f, t1 = m; for (auto& e : o.x) { const float l2 = std::max(1e-6f, dot(e, e)), p = dot(a - o.c, e) / l2, v = dot(d, e) / l2; if (std::fabs(v) < 1e-7f) { if (std::fabs(p) > 1) t0 = 2; continue; } const float u = (-1 - p) / v, w = (1 - p) / v; t0 = std::max(t0, std::min(u, w)); t1 = std::min(t1, std::max(u, w)); }
            if (t0 < t1 && t0 > 0) m = t0;
        }
        return m;
    }
    bool ouvert(V3 a, V3 b) const { return lieu->voit(a, b) && objet(a, b) >= 1; }
    V3 arret(V3 a, V3 b) const {  // où une balle partie de `a` s'arrête, au plus loin en `b`
        float m = objet(a, b); const V3 d = b - a; const float l = norme(d); if (l < 1e-3f) return b;
        if (decor) { sm::Decor::Passage p; if (decor->couper({a[0], a[1], a[2]}, {double(d[0]) / l, double(d[1]) / l, double(d[2]) / l}, l * m, p)) m = std::min(m, float(p.a) / l); } return a + d * std::max(0.f, m);
    }

    // MARK: mener quelqu'un quelque part, au plus court autour de ce qui gêne : jusqu'à une trentaine de mètres, plus loin au mieux
    float mener(V3 ici, V3 but, V3& par) const override {
        const auto dist = [](V3 a, V3 b) { return long2(b[0] - a[0], b[2] - a[2]); }; par = but; if (droit(ici[0], ici[2], but[0], but[2])) return dist(ici, but);
        if (dist(ici, but) < .6f && proche(but[0], but[2], .5f, par[0], par[2])) { par = but; return std::max(.01f, dist(ici, but)); }  // une place au ras d'une tôle ou d'une pierre : il s'y colle
        par = but; if (!libre(ici[0], ici[2])) { V3 p = ici; if (!proche(ici[0], ici[2], 5, p[0], p[2])) return -1; par = p; return dist(ici, p) + dist(p, but); }  // d'abord dehors
        V3 g = but; if (proche(but[0], but[2], 4, g[0], g[2]) && droit(ici[0], ici[2], g[0], g[2])) { par = dist(ici, g) < .5f && dist(g, but) < .5f ? but : g; return std::max(.01f, dist(ici, par)); }
        constexpr int W = 64, H = W / 2; struct Noeud { float d; int16_t de; uint8_t ferme; }; static thread_local std::vector<Noeud> N; static thread_local std::vector<std::pair<float, int>> tas; N.assign(W * W, {1e9f, -1, 0}); tas.clear();
        const int c = casier(ici[0], ici[2]); if (c < 0) return -1; const int i0 = c % n - H, k0 = c / n - H; auto vers = [&](int q) { return (k0 + q / W) * n + i0 + q % W; };
        auto ouvrir = [&](int q, float d, int de) { if (d >= N[size_t(q)].d) return; N[size_t(q)].d = d; N[size_t(q)].de = int16_t(de); tas.push_back({d + dist(ou(vers(q)), g), q}); std::push_heap(tas.begin(), tas.end(), std::greater<>()); };
        for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) { const int q = (H + b) * W + H + a, i = i0 + H + a, k = k0 + H + b; if (i < 1 || k < 1 || i >= n - 1 || k >= n - 1 || point[size_t(vers(q))] == 255) continue; const V3 p = ou(vers(q)); if (droit(ici[0], ici[2], p[0], p[2])) ouvrir(q, dist(ici, p), -1); }
        int fin_ = -1; float mieux = 1e9f; bool arrive = false;
        for (int tours = 0; !tas.empty() && tours < 2500; ++tours) {
            std::pop_heap(tas.begin(), tas.end(), std::greater<>()); const int q = tas.back().second; tas.pop_back(); auto& o = N[size_t(q)]; if (o.ferme) continue; o.ferme = 1; const int v = vers(q); const V3 p = ou(v); const float r = dist(p, g);
            if (r < mieux) mieux = r, fin_ = q; if (r < 1.5f && droit(p[0], p[2], g[0], g[2])) { fin_ = q; arrive = true; break; }
            const int a = q % W, b = q / W; if (a < 1 || b < 1 || a >= W - 1 || b >= W - 1) continue;
            for (int e = 0; e < 8; ++e) if (arete[size_t(v)] >> e & 1) ouvrir(q + DX[e] + DZ[e] * W, o.d + (e > 3 ? 1.414f : 1.f) * pas * (passe[size_t(v)] == 2 ? 2.5f : 1.f), q);
        }
        if (fin_ < 0) return -1; const float l = N[size_t(fin_)].d + mieux; if (arrive && droit(ici[0], ici[2], g[0], g[2])) { par = g; return l; }
        for (int q = fin_; q >= 0; q = N[size_t(q)].de) { par = ou(vers(q)); if (droit(ici[0], ici[2], par[0], par[2])) break; }
        if (!arrive && dist(ici, par) < .4f) return -1;  // il est déjà au plus près
        return std::max(l, .01f);
    }
    bool sortir(V3 ici, V3& ou_) const override { if (libre(ici[0], ici[2])) return false; ou_ = ici; return proche(ici[0], ici[2], 5, ou_[0], ou_[2]); }
};

// De chaque case, par où marcher pour rejoindre au plus court le but le plus proche. Refait sans arrêt, un peu à chaque pas : l'ancien sert tant que le neuf n'est pas fini.
struct Champ {
    static constexpr int SEAUX = 128; static constexpr uint32_t LOIN = 0xffffffffu;
    int n = 0; float pas = 1, x0 = 0, z0 = 0; std::vector<uint8_t> cout; std::vector<uint32_t> d; struct Sens { int8_t x, z; uint8_t suite; }; std::vector<Sens> sens, neuf;  // suite : la voisine d'après, dans l'ordre de DX ; 8 : aucune
    std::vector<int> seau[SEAUX]; uint32_t ici = 0; int reste = 0, ligne = -1; bool la = false;
    void preparer(const Carte& t) {
        n = t.n; pas = t.pas; x0 = t.x0; z0 = t.z0; cout.assign(size_t(n) * n, 0); sens.assign(cout.size(), {0, 0, 8}); neuf = sens; d.assign(cout.size(), LOIN);
        for (int k = 0; k < n; ++k) for (int i = 0; i < n; ++i) { const size_t c = size_t(k) * n + i; cout[c] = uint8_t(10 + 14 * std::min(t.pente(i, k), 1.f) + 30 * (t.passe[c] == 2)); }
    }
    void oublier() { la = false; reste = 0; ligne = -1; for (auto& s : seau) s.clear(); }
    bool pret() const { return la; }
    template <class F> void avancer(const Carte& t, int combien, F&& buts) {
        if (!reste && ligne < 0) {  // un nouveau départ
            std::fill(d.begin(), d.end(), LOIN); ici = 0;
            buts([&](float x, float z) {
                int c = t.casier(x, z); if (c < 0) return; if (t.point[size_t(c)] == 255) { V3 p{}; if (!t.proche(x, z, 4, p[0], p[2]) || (c = t.casier(p[0], p[2])) < 0 || t.point[size_t(c)] == 255) return; }
                if (d[size_t(c)]) { d[size_t(c)] = 0; seau[0].push_back(c); ++reste; } });
            if (!reste) { la = false; return; }
        }
        const int alloue = combien;
        while (reste && combien > 0) {
            auto& s = seau[ici % SEAUX]; if (s.empty()) { ++ici; continue; }
            const int c = s.back(); s.pop_back(); --reste; if (d[size_t(c)] != ici) continue; --combien; const int l = t.arete[size_t(c)];
            for (int q = 0; q < 8; ++q) if (l >> q & 1) { const int v = c + DX[q] + DZ[q] * n, p = cout[size_t(v)] + 4 * t.serre[size_t(v)]; const uint32_t e = ici + uint32_t(q > 3 ? p * 7 / 5 : p); if (e < d[size_t(v)]) d[size_t(v)] = e, seau[e % SEAUX].push_back(v), ++reste; }
        }
        if (reste) return; if (ligne < 0) ligne = 1;
        for (int fin = std::min(n - 1, ligne + std::max(1, std::max(combien, alloue / 2) * 6 / n)); ligne < fin; ++ligne) for (int i = 1; i < n - 1; ++i) {
            const size_t c = size_t(ligne) * n + i; neuf[c] = {0, 0, 8}; if (d[c] == LOIN) continue; float x = 0, z = 0; const int m = t.arete[c]; uint32_t bas = d[c];
            for (int q = 0; q < 8; ++q) if (m >> q & 1) if (const uint32_t e = d[c + DX[q] + DZ[q] * n]; e < d[c]) { const float w = float(d[c] - e) * (q > 3 ? .5f : 1); x += w * DX[q]; z += w * DZ[q]; if (e < bas) bas = e, neuf[c].suite = uint8_t(q); }
            const float l = long2(x, z); if (l > 0) neuf[c].x = int8_t(std::lround(120 * x / l)), neuf[c].z = int8_t(std::lround(120 * z / l));
        }
        if (ligne >= n - 1) sens.swap(neuf), ligne = -1, la = true;
    }
    // Loin de tout obstacle, une direction continue ; près de l'un d'eux, le point le plus avancé du chemin que l'on voit d'ici. `loin` : jusqu'où, en cases ; rend ce point s'il y en a un.
    bool vers(const Carte& t, float x, float z, float& vx, float& vz, int loin = 4, V3* ou = nullptr) const {
        vx = vz = 0; int c = t.casier(x, z); if (c < 0) return false;
        if (!t.serre[size_t(c)]) {
            const float a = std::clamp((x - x0) / pas - .5f, 0.f, n - 1.01f), b = std::clamp((z - z0) / pas - .5f, 0.f, n - 1.01f); const int i = int(a), k = int(b); const float u = a - i, v = b - k; const Sens* s = &sens[size_t(k) * n + i]; const float w[] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v}; const Sens q[] = {s[0], s[1], s[n], s[n + 1]};
            for (int e = 0; e < 4; ++e) vx += w[e] * q[e].x, vz += w[e] * q[e].z;
        } else {
            V3 p{}; if (t.point[size_t(c)] < 255 && (p = t.ou(c), t.droit(x, z, p[0], p[2]))) {} else {
                int m = -1; float d0 = 1e9f; for (int q = 0; q < 8; ++q) { const int i = c % n + DX[q], k = c / n + DZ[q]; if (i < 0 || k < 0 || i >= n || k >= n) continue; const int v = k * n + i; if (t.point[size_t(v)] == 255 || sens[size_t(v)].suite > 7) continue; const V3 o = t.ou(v); const float e = long2(o[0] - x, o[2] - z); if (e < d0 && t.droit(x, z, o[0], o[2])) d0 = e, m = v, p = o; }
                if (m < 0) return false; c = m;
            }
            for (int k = 0; k < loin; ++k) { const int q = sens[size_t(c)].suite; if (q > 7 || !(t.arete[size_t(c)] >> q & 1)) break; const int v = c + DX[q] + DZ[q] * n; const V3 o = t.ou(v); if (!t.droit(x, z, o[0], o[2])) break; c = v; p = o; }
            vx = p[0] - x; vz = p[2] - z; if (ou) *ou = p;
        }
        const float l = long2(vx, vz); if (l > 1e-3f) vx /= l, vz /= l; else vx = vz = 0; return l > 1e-3f;
    }
    // Où ce chemin sera dans `m` cases, par les voisines l'une après l'autre.
    V3 plusLoin(const Carte& t, float x, float z, int m) const { int c = t.casier(x, z); if (c < 0) return {x, 0, z}; if (sens[size_t(c)].suite > 7) { float u, w; V3 p{x, 0, z}; if (!vers(t, x, z, u, w, 1, &p)) return p; c = t.casier(p[0], p[2]); if (c < 0) return p; } for (; m-- > 0 && sens[size_t(c)].suite < 8 && t.arete[size_t(c)] >> sens[size_t(c)].suite & 1;) { const int q = sens[size_t(c)].suite; c += DX[q] + DZ[q] * n; } return t.point[size_t(c)] < 255 ? t.ou(c) : V3{x, 0, z}; }
};
}  // namespace ep
