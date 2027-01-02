// De pièce en pièce, par les seuils : quelques dizaines de points, un calcul par oreille et par image.
#include "Lieu.hpp"
namespace traque {
namespace {
float cherte(float part) { return Echos::PORTE * (1 - std::min(1.f, part / .4f)); }
float bouche(float part) { return .6f * (1 - std::min(1.f, part / .5f)); }   // ce qu'une porte retire, 0 dès la moitié ouverte
}
const Echos::Champ& Echos::champ(P3 o, const std::vector<EtatPorte>& e) const {
    Champ* r = &champs_[0]; ++horloge_;
    for (auto& c : champs_) {
        if (!c.vieux && c.o.x == o.x && c.o.y == o.y && c.o.z == o.z) { bool meme = c.parts.size() == e.size(); for (size_t i = 0; i < e.size() && meme; ++i) meme = c.parts[i] == e[i].part; if (meme) { c.usage = horloge_; return c; } }
        if (c.vieux || (!r->vieux && c.usage < r->usage)) r = &c;
    }
    Champ& c = *r; c.vieux = false; c.o = o; c.usage = horloge_; c.piece = l_->pieceEn(o); c.parts.resize(e.size()); for (size_t i = 0; i < e.size(); ++i) c.parts[i] = e[i].part;
    const auto& s = l_->seuils; const size_t n = s.size(); c.d.assign(n, 1e9f); c.suite.assign(n, -1);
    static thread_local std::vector<uint8_t> fait; fait.assign(n, 0);
    auto poids = [&](size_t i) { return s[i].porte < 0 ? 0.f : cherte(e[size_t(s[i].porte)].part); };
    for (size_t i = 0; i < n; ++i) if (s[i].a == c.piece || s[i].b == c.piece) c.d[i] = ecart(s[i].p + P3{0, 0, 1}, o) + poids(i);
    for (size_t t = 0; t < n; ++t) {
        size_t m = n; for (size_t i = 0; i < n; ++i) if (!fait[i] && c.d[i] < 1e8f && (m == n || c.d[i] < c.d[m])) m = i;
        if (m == n) break;
        fait[m] = 1;
        for (size_t i = 0; i < n; ++i) if (!fait[i] && (s[i].a == s[m].a || s[i].a == s[m].b || s[i].b == s[m].a || s[i].b == s[m].b)) { const float d = c.d[m] + ecart(s[i].p, s[m].p) + poids(i); if (d < c.d[i]) c.d[i] = d, c.suite[i] = int(m); }
    }
    return c;
}
int Echos::sortie(const Champ& c, P3 p, float& d) const {
    const int k = l_->pieceEn(p); int r = -1; d = 1e9f;
    for (size_t i = 0; i < l_->seuils.size(); ++i) { const auto& s = l_->seuils[i]; if ((s.a == k || s.b == k) && c.d[i] < 1e8f) { const float v = c.d[i] + ecart(s.p + P3{0, 0, 1}, p); if (v < d) d = v, r = int(i); } }
    return r;
}
float Echos::chemin(P3 p, P3 o, const std::vector<EtatPorte>& e, bool cout) const {
    float ouvert; if (l_->droit(p, o, e, &ouvert)) return ecart(p, o) + (cout ? cherte(ouvert) : 0);
    const Champ& c = champ(o, e); if (l_->pieceEn(p) == c.piece) return ecart(p, o) * 1.15f;   // un pilier, un recoin
    float d; int i = sortie(c, p, d); if (i < 0) return 1e9f;
    if (!cout) for (; i >= 0; i = c.suite[size_t(i)]) if (const int q = l_->seuils[size_t(i)].porte; q >= 0) d -= cherte(e[size_t(q)].part);
    return d;
}
float Echos::etouffe(P3 p, P3 o, const std::vector<EtatPorte>& e) const {
    float ouvert; const float direct = ecart(p, o); if (l_->droit(p, o, e, &ouvert)) return bouche(ouvert);
    const float mur = std::min(1.f, .84f + .012f * direct); const Champ& c = champ(o, e); if (l_->pieceEn(p) == c.piece) return .15f;
    float d, passe = .92f; P3 avant = p; int i = sortie(c, p, d); if (i < 0) return mur;
    for (; i >= 0; i = c.suite[size_t(i)]) {   // chaque coude et chaque porte retirent leur part
        const auto& s = l_->seuils[size_t(i)]; const int j = c.suite[size_t(i)]; const P3 u = s.p - avant, v = (j >= 0 ? l_->seuils[size_t(j)].p : o) - s.p;
        const float lu = std::hypot(u.x, u.y), lv = std::hypot(v.x, v.y), coude = lu > .05f && lv > .05f ? std::acos(std::clamp((u.x * v.x + u.y * v.y) / (lu * lv), -1.f, 1.f)) / PI : 0;
        passe *= (1 - .3f * coude) * (s.porte < 0 ? 1 : 1 - bouche(e[size_t(s.porte)].part)); avant = s.p;
    }
    return std::min(mur, 1 - passe);
}
P3 Echos::passage(P3 p, P3 o, const std::vector<EtatPorte>& e) const {
    float ouvert; if (l_->droit(p, o, e, &ouvert)) return p;
    const Champ& c = champ(o, e); if (l_->pieceEn(p) == c.piece) return p;
    float d; int i = sortie(c, p, d); if (i < 0) return p;
    while (c.suite[size_t(i)] >= 0) i = c.suite[size_t(i)];
    return l_->seuils[size_t(i)].p + P3{0, 0, 1};
}
}  // namespace traque
