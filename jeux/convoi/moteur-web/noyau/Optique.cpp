#include "Decor.hpp"
#include "Optique.hpp"
#include "Mecanique.hpp"
#include "Noyau.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
namespace sm {
namespace {
constexpr float ACCOMMODE = 4;    // dioptries : ce qu'un œil de trente ans rapproche sans fatigue, la moitié de ce qu'il peut
constexpr float ENFONCEE = .5f;   // part de la course où le contact de la touche se ferme
constexpr double HORIZON = 5000;  // m : l'air y a déjà mangé l'image

V3 plus(V3 a, V3 b, float k = 1) { return {a[0] + k * b[0], a[1] + k * b[1], a[2] + k * b[2]}; }
float norme(V3 a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
V3 tourner(const std::array<float, 4>& r, V3 c, float sens = 1) {
    const V3 q{sens * r[0], sens * r[1], sens * r[2]};
    auto croix = [](V3 a, V3 b) { return V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
    V3 t = croix(q, c); t = plus(t, t);
    return plus(plus(c, t, r[3]), croix(q, t));
}
V3 coeur(const Actif& a, int piece) { V3 c{}; float m = 0; for (int k : a.pieces[piece].morceaux) c = plus(c, a.morceaux[k].centre, a.morceaux[k].masse), m += a.morceaux[k].masse; return m > 0 ? V3{c[0] / m, c[1] / m, c[2] / m} : c; }
}  // namespace

// L'oculaire doit être à sa focale de l'image que fait l'objectif, et cette image recule quand la scène approche : f²/(d-f).
void mettreAuPoint(const Optique& o, float chemin, float molette, float bague, float distance, float pupille, Vue& v) {
    const float f = chemin * o.grossit / (o.grossit + 1), oeil = f / o.grossit, dioptrie = oeil * oeil;  // m d'oculaire par dioptrie
    auto image = [&](float d) { return d < 0 ? 0 : f * f / std::max(d - f, 1e-3f); };
    const float loin = -o.marge * dioptrie, sorti = loin + (image(o.pres) - loin) * molette + (2 * bague - 1) * o.dioptries * dioptrie;
    const float ecart = (sorti - image(distance)) / dioptrie;
    // Trop rentré, la lumière diverge comme d'un objet proche, et l'œil sait faire ; trop sorti, elle converge, et il ne peut rien.
    v.defaut = ecart > 0 ? ecart : std::min(0.f, ecart + ACCOMMODE);
    v.grossit = o.grossit; v.distance = distance;
    v.flou = std::fabs(v.defaut) * std::min(pupille, o.ouverture / o.grossit);
}

float Simulation::droitDevant(int ex, V3 o, V3 d) const {
    double pres = HORIZON; if (d[1] < 0 && o[1] > 0) pres = std::min(pres, double(-o[1] / d[1]));
    bool sol = pres < HORIZON;
    if (Decor::Passage q; decor_ && decor_->couper({o[0], o[1], o[2]}, {d[0], d[1], d[2]}, pres, q, true)) { pres = q.a; sol = true; }
    for (auto& c : coupes({o[0], o[1], o[2]}, {d[0], d[1], d[2]}, pres, ex)) if (c.a > 0) return float(c.a);
    return sol ? float(pres) : -1;
}

// Un verre ne sert que tenu avec les autres : tombé, tourné ou parti avec un bout de coque, il n'est plus sur le chemin.
bool Simulation::regarderDans(int ex, int k, Vue& v, float pupille) const {
    v = {}; auto& x = exemplaires_[ex]; auto& a = *x.actif; if (k >= int(a.optiques.size())) return false;
    auto& o = a.optiques[k]; std::vector<int> suite{o.objectif}; suite.insert(suite.end(), o.prismes.begin(), o.prismes.end()); suite.push_back(o.oculaire);
    std::vector<std::map<int, float>> la(suite.size());  // pour chaque verre : le corps qui en tient, et quelle part
    std::map<int, int> temoin;
    for (size_t i = 0; i < suite.size(); ++i) {
        float tout = 0; for (int m : a.pieces[suite[i]].morceaux) tout += grains_[x.premierGrain + m].volume;
        for (size_t g = 0; g < grains_.size(); ++g) if (grains_[g].exemplaire == ex && grains_[g].piece == suite[i] && present(int(g))) if (int c = corps(int(g)); c >= 0) la[i][c] += grains_[g].volume / tout, temoin[c] = int(g);
    }
    int porte = -1; float mieux = -1;
    for (auto [c, g] : temoin) { float s = 0; for (auto& l : la) if (auto q = l.find(c); q != l.end()) s += q->second; if (s > mieux) mieux = s, porte = c; }
    if (porte < 0) return true;
    auto part = [&](size_t i) { auto q = la[i].find(porte); return q == la[i].end() ? 0.f : std::min(1.f, q->second); };
    float prismes = 1; for (size_t i = 1; i + 1 < suite.size(); ++i) prismes *= part(i);
    const float verres = part(0) * part(suite.size() - 1);
    auto angle = [&](const std::string& id, float sinon) { Gond g; return !id.empty() && meca_->gond(ex, id, g) && g.max > g.min ? std::clamp((g.angle - g.min) / (g.max - g.min), 0.f, 1.f) : sinon; };
    float chemin = 0; for (size_t i = 1; i < suite.size(); ++i) chemin += norme(plus(coeur(a, suite[i]), coeur(a, suite[i - 1]), -1));
    const Pose p = pose(temoin[porte]); const V3 axe = tourner(p.q, o.axe);
    V3 c = coeur(a, o.objectif); for (float& f : c) f *= x.echelle;
    const V3 devant = plus(tourner(p.q, c), p.p);
    mettreAuPoint(o, chemin * x.echelle, angle(o.molette, .5f), angle(o.bague, .5f), droitDevant(ex, devant, axe), pupille, v);
    v.lumiere = prismes * verres; v.voile = prismes * (1 - verres);
    const std::set<int> siens(suite.begin(), suite.end());
    for (auto& l : liens_) if (l.rompu && grains_[l.a].exemplaire == ex && grains_[l.a].piece == grains_[l.b].piece && siens.count(grains_[l.a].piece) && corps(l.a) == porte && corps(l.b) == porte) ++v.felures;
    return true;
}

bool Simulation::mesurer(int ex, Mesure& m) const {
    m = {}; auto& x = exemplaires_[ex]; auto& a = *x.actif; auto& t = a.telemetre; if (t.emetteur < 0 || t.touche < 0) return false;
    auto entier = [&](int piece, int& c) { for (int k : a.pieces[piece].morceaux) { const int g = x.premierGrain + k, o = present(g) ? corps(g) : -1; if (o < 0 || (c >= 0 && o != c)) return false; c = o; } return true; };
    int c = -1; m.marche = entier(t.emetteur, c); for (int p : t.courant) m.marche = m.marche && entier(p, c);
    if (c < 0) return true;
    const int g = x.premierGrain + a.pieces[t.emetteur].morceaux[0], b = x.premierGrain + a.pieces[t.touche].morceaux[0];
    const Pose p = pose(g); auto monde = [&](const Pose& q, V3 l) { for (float& f : l) f *= x.echelle; return plus(tourner(q.q, l), q.p); };
    if (present(b)) {  // de combien elle est rentrée, vue du boîtier
        const V3 r = coeur(a, t.touche), l = tourner(p.q, plus(monde(pose(b), r), p.p, -1), -1); const float e = norme(plus(l, r, -x.echelle)) / x.echelle;
        m.appuye = e > ENFONCEE * t.course && e < 2 * t.course;  // plus loin, elle est arrachée
    }
    if (!m.appuye || !m.marche) return true;
    // L'écho tombe comme le carré de la distance et se ramasse sur ce qui reste du verre.
    float verre = 0, tout = 0; for (int k : a.pieces[t.verre].morceaux) { const int i = x.premierGrain + k; tout += grains_[i].volume; if (present(i) && corps(i) == c) verre += grains_[i].volume; }
    const float d = droitDevant(ex, monde(p, coeur(a, t.verre)), tourner(p.q, t.axe));
    if (d >= t.pres && d <= t.loin * std::sqrt(verre / tout)) m.distance = d;
    return true;
}
}
