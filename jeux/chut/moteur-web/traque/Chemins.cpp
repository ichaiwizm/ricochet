#include "Lieu.hpp"
#include <queue>
namespace traque {
static constexpr int DU[] = {1, -1, 0, 0, 1, 1, -1, -1}, DV[] = {0, 0, 1, -1, 1, -1, 1, -1};
void Chemins::preparer(const Lieu& l) {
    l_ = &l; const auto& s = l.marche.sol; s_ = std::max(1, int(.2f / s.pas + .01f)); m_ = s.n / s_; const size_t n = size_t(m_) * m_; g_.assign(n, 0); pere_.assign(n, -1); marque_.assign(n, 0); tour_ = 0;
    cases_.assign(n, {}); const std::vector<EtatPorte> libres(l.portes.size());
    for (size_t c = 0; c < n; ++c) { auto& k = cases_[c]; const P3 p = noeud(int(c)); if (p.z == Hauteurs::RIEN) continue; k.z = p.z; k.bord = l.bord(p.x, p.y); k.piece = int16_t(l.pieceEn(p)); k.porte = int16_t(l.porteEn(p.x, p.y)); }
    for (int c = 0; c < int(n); ++c) if (cases_[size_t(c)].z != Hauteurs::RIEN) for (int k = 0; k < 8; ++k) { const int u = c % m_ + DU[k], v = c / m_ + DV[k]; if (u < 0 || v < 0 || u >= m_ || v >= m_) continue; const int o = v * m_ + u; if (cases_[size_t(o)].z != Hauteurs::RIEN && passe(noeud(c), noeud(o), libres, {}, nullptr)) cases_[size_t(c)].voisins |= uint8_t(1 << k); }
}
P3 Chemins::noeud(int c) const { const auto& s = l_->marche.sol; const int i = c % m_ * s_ + s_ / 2, j = c / m_ * s_ + s_ / 2; return {s.x0 + (i + .5f) * s.pas, s.y0 + (j + .5f) * s.pas, s.brut(i, j)}; }
bool Chemins::passe(P3 a, P3 b, const std::vector<EtatPorte>& e, const std::vector<uint8_t>& zone, const P3* evite) const {
    const auto& s = l_->marche.sol; const float l = plat(a, b); const int n = std::max(1, int(std::ceil(l / (s.pas * .7f)))); float z = a.z;
    for (int i = 1; i <= n; ++i) {
        const P3 p = a + (b - a) * (float(i) / n); if (!l_->marche.tient(p.x, p.y, z)) return false; z = s.en(p.x, p.y);
        if (const int d = l_->porteEn(p.x, p.y); d >= 0 && e[size_t(d)].verrou && e[size_t(d)].part < .6f) return false;
        if (!zone.empty()) { const int k = l_->pieceEn(p); if (k >= 0 && !zone[size_t(k)]) return false; }
        if (evite && plat(p, *evite) < EPAULE && plat(p, *evite) < plat(a, *evite)) return false;
    }
    return true;
}
bool Chemins::trouver(P3 de, P3 a, const std::vector<EtatPorte>& e, const std::vector<uint8_t>& zoneVoulue, const P3* evite, std::vector<P3>& trajet) const {
    trajet.clear(); const auto& s = l_->marche.sol; static const std::vector<uint8_t> partout;
    const int ici = l_->pieceEn(de); const bool dehors = !zoneVoulue.empty() && ici >= 0 && !zoneVoulue[size_t(ici)]; const auto& zone = dehors ? partout : zoneVoulue;   // hors de sa zone, il peut la rejoindre
    auto lieu = [&](int c) { return noeud(c); };
    auto rang = [&](int u, int v) { return u < 0 || v < 0 || u >= m_ || v >= m_ ? -1 : v * m_ + u; };
    const float cote = s_ * s.pas; ++tour_;
    struct Ouvert { float f; int c; bool operator<(const Ouvert& o) const { return f > o.f || (f == o.f && c > o.c); } }; std::priority_queue<Ouvert> q;
    const int u0 = int((de.x - s.x0) / cote), v0 = int((de.y - s.y0) / cote);
    for (int large = 0; large < 2 && q.empty(); ++large) for (int v = -3; v <= 3; ++v) for (int u = -3; u <= 3; ++u) {
        const int c = rang(u0 + u, v0 + v); if (c < 0) continue; const P3 p = lieu(c); if (p.z == Hauteurs::RIEN || !l_->tient(p) || (!large && !passe(de, p, e, zone, evite))) continue;
        g_[size_t(c)] = plat(de, p); pere_[size_t(c)] = -1; marque_[size_t(c)] = tour_; q.push({g_[size_t(c)] + plat(p, a), c});
    }
    int proche = -1, but = -1, vus = 0; float pres = 1e9f;
    while (!q.empty() && vus < 60000) {
        const Ouvert o = q.top(); q.pop(); const P3 p = lieu(o.c); const float h = plat(p, a); if (o.f > g_[size_t(o.c)] + h + 1e-3f) continue;
        ++vus; if (h < pres) pres = h, proche = o.c;
        if (h < 1.5f * cote && (plat(p, a) < .05f || passe(p, a, e, zone, evite) || !l_->marche.tient(a.x, a.y, s.en(a.x, a.y)))) { but = o.c; break; }
        for (int k = 0; k < 8; ++k) if (cases_[size_t(o.c)].voisins & (1 << k)) {
            const int c = o.c + DV[k] * m_ + DU[k]; const Case& q2 = cases_[size_t(c)]; const int d = q2.porte; const P3 r = lieu(c);
            if ((d >= 0 && e[size_t(d)].verrou && e[size_t(d)].part < .6f) || (!zone.empty() && q2.piece >= 0 && !zone[size_t(q2.piece)]) || (evite && plat(r, *evite) < EPAULE && plat(r, *evite) < plat(p, *evite))) continue;
            const float g = g_[size_t(o.c)] + plat(p, r) + (d >= 0 && e[size_t(d)].part < .6f ? .6f : 0) + (q2.bord < .4f ? .05f : 0);
            if (marque_[size_t(c)] != tour_ || g < g_[size_t(c)] - 1e-4f) marque_[size_t(c)] = tour_, g_[size_t(c)] = g, pere_[size_t(c)] = o.c, q.push({g + plat(r, a), c});
        }
    }
    const int fin = but >= 0 ? but : proche; if (fin < 0) return false;
    std::vector<P3> brut; if (but >= 0 && l_->tient({a.x, a.y, s.en(a.x, a.y)})) brut.push_back({a.x, a.y, s.en(a.x, a.y)});
    for (int c = fin; c >= 0; c = pere_[size_t(c)]) brut.push_back(lieu(c));
    std::reverse(brut.begin(), brut.end()); P3 p = de;   // tendre le fil, sans raser les angles de trop loin
    for (size_t i = 0; i < brut.size();) { size_t k = i; for (size_t t = std::min(brut.size() - 1, i + 60); t > i; --t) if (passe(p, brut[t], e, zone, evite)) { k = t; break; } trajet.push_back(brut[k]); p = brut[k]; i = k + 1; }
    return but >= 0;
}
bool Chemins::longer(P3 de, float loin, float longueur, const std::vector<EtatPorte>& e, const std::vector<uint8_t>& zone, std::vector<P3>& trajet) const {
    trajet.clear(); const auto& s = l_->marche.sol; P3 p; float mieux = 1e9f;
    for (float y = -loin; y <= loin; y += .1f) for (float x = -loin; x <= loin; x += .1f) {
        const float d = std::hypot(x, y); if (d > loin || d >= mieux) continue; const P3 q{de.x + x, de.y + y, s.en(de.x + x, de.y + y)};
        if (q.z == Hauteurs::RIEN || std::abs(l_->bord(q.x, q.y) - MUR) > .05f || !l_->tient(q) || !passe(de, q, e, zone, nullptr)) continue;
        mieux = d; p = q;
    }
    if (mieux > loin) return false;
    trajet.push_back(p); const float h = std::max(.06f, s.pas); float fait = 0;
    while (fait < longueur) {
        float gx = l_->bord(p.x + h, p.y) - l_->bord(p.x - h, p.y), gy = l_->bord(p.x, p.y + h) - l_->bord(p.x, p.y - h); const float g = std::hypot(gx, gy); if (g < .15f * h) break;
        gx /= g; gy /= g;   // vers le large ; le mur est à l'opposé, et doit rester à gauche
        P3 q{p.x - gy * .1f, p.y + gx * .1f, 0}; const float f = std::clamp(MUR - l_->bord(q.x, q.y), -.06f, .06f); q.x += gx * f; q.y += gy * f; q.z = s.en(q.x, q.y);
        if (q.z == Hauteurs::RIEN || std::abs(l_->bord(q.x, q.y) - MUR) > .12f || !passe(p, q, e, zone, nullptr)) break;
        const float d = plat(p, q); if (d < .04f) break; fait += d; p = q; trajet.push_back(p);
    }
    return fait > .5f;
}
}  // namespace traque
