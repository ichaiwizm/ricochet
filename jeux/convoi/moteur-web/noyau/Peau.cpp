#include "Peau.hpp"
#include "Chacune.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm {
namespace {
using Q = std::array<float, 4>;
Q produit(Q a, Q b) {
    return {a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1], a[3]*b[1]+a[1]*b[3]+a[2]*b[0]-a[0]*b[2],
            a[3]*b[2]+a[2]*b[3]+a[0]*b[1]-a[1]*b[0], a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]};
}
Q conjugue(Q a) { return {-a[0], -a[1], -a[2], a[3]}; }
Q vecteur(V3 p) { return {p[0], p[1], p[2], 0}; }
std::array<float, 9> matrice(Q q) { const float x = q[0], y = q[1], z = q[2], w = q[3], n = w*w-x*x-y*y-z*z; return {n+2*x*x, 2*(x*y-w*z), 2*(x*z+w*y), 2*(x*y+w*z), n+2*y*y, 2*(y*z-w*x), 2*(x*z-w*y), 2*(y*z+w*x), n+2*z*z}; }
float scalaire(Q a, Q b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3]; }
}  // namespace

V3 tourner(Pose a, V3 p) {
    auto q = produit(produit(a.q, vecteur(p)), conjugue(a.q));
    return {q[0], q[1], q[2]};
}
V3 placer(Pose a, V3 p) {
    p = tourner(a, p);
    return {p[0]+a.p[0], p[1]+a.p[1], p[2]+a.p[2]};
}
Pose composer(Pose a, Pose b) { return {placer(a, b.p), produit(a.q, b.q)}; }
Pose inverse(Pose a) {
    a.q = conjugue(a.q);
    a.p = tourner(a, {-a.p[0], -a.p[1], -a.p[2]});
    return a;
}

// Quaternions duaux. Un coude plié à angle droit garde sa section. Les parts sont
// sans unité, le facteur 1/2 de la partie duale s'annule à la reconstruction.
static Pose meler(const Pose* os, const float* part) {
    Q q{}, d{}; const Pose* forte = nullptr;
    for (int i = 0; i < 3; ++i) {
        float k = part[i];
        if (k <= 0) continue;
        const Pose& r = os[i];
        if (!forte) forte = &r; else if (scalaire(forte->q, r.q) < 0) k = -k;
        Q t = produit(vecteur(r.p), r.q);
        for (int j = 0; j < 4; ++j) { q[j] += k*r.q[j]; d[j] += k*t[j]; }
    }
    float inv = 1.f/std::sqrt(scalaire(q, q));
    for (auto& x : q) x *= inv;
    Q p = produit(d, conjugue(q));
    return {{inv*p[0], inv*p[1], inv*p[2]}, q};
}
Pose plier(const Poids& w, std::span<const Pose> os) {
    if (!w.souple()) return {};
    if (w.a == 255) return os[w.os[0]];
    const Pose l[3] = {os[w.os[0]], os[w.os[1]], os[w.os[2]]};
    const float part[3] = {float(w.a), float(w.b), float(255-w.a-w.b)};
    return meler(l, part);
}

std::vector<Pliure> articuler(std::span<const V3> pivots) {
    constexpr int PERES[SEGMENTS_CORPS] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 0, 9, 10, 2, 12, 13, 14, 0, 16, 17};
    std::vector<Pliure> l;
    if (pivots.size() < SEGMENTS_CORPS) return l;
    const float k = pivots[10][1]/.504f;
    for (int i = 0; i < SEGMENTS_CORPS; ++i) {
        const auto& p = pivots[i];
        l.push_back({{p[0], p[1], p[2]}, 0, {0, -1, 0}, 0, 0, 0, k, PERES[i], i == 10 || i == 17 ? 1 : i == 7 || i == 14 ? 2 : i == 6 || i == 13 ? 3 : 0, {0, 0, 0}});
    }
    // L'avant-bras et le bras tournent sur leur longueur, comme le radius autour du cubitus : le coude, lui, ne se tord pas.
    for (int i : {6, 13, 7, 14}) {
        auto& j = l[i]; const auto &p = pivots[i], &b = pivots[i+1];
        V3 d{b[0]-p[0], b[1]-p[1], b[2]-p[2]}; const float n = std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
        for (int c = 0; c < 3; ++c) j.axe[c] = d[c]/n;
        const bool coude = j.genre == 2; j.debut = (coude ? .035f : .03f)*k; j.fin = (coude ? .195f : .235f)*k;
    }
    return l;
}
void mesurer(std::vector<Pliure>& l, std::span<const Pose> os) {
    for (size_t i = 0; i < l.size(); ++i) {
        auto& j = l[i]; if (j.parent < 0 || (!j.genre && j.fin <= 0)) continue;
        Q r = produit(conjugue(os[j.parent].q), os[i].q);
        if (r[3] < 0) for (auto& x : r) x = -x;
        j.tors = 0;
        if (j.fin > 0) {
            j.tors = 2*std::atan2(r[0]*j.axe[0]+r[1]*j.axe[1]+r[2]*j.axe[2], r[3]);
            const float s = std::sin(-.5f*j.tors); r = produit(r, {s*j.axe[0], s*j.axe[1], s*j.axe[2], std::cos(.5f*j.tors)});
        }
        if (j.genre == 3) {
            const V3 l{j.axe[0], j.axe[1], j.axe[2]}, d = tourner({{}, r}, l); const float c = l[0]*d[0]+l[1]*d[1]+l[2]*d[2];
            const V3 w{d[0]-c*l[0], d[1]-c*l[1], d[2]-c*l[2]}; const float s = std::sqrt(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);
            for (int k = 0; k < 3; ++k) j.vers[k] = s > 1e-4f ? w[k]/s : 0;
            j.angle = std::atan2(s, c);
        } else j.angle = 2*std::atan2(j.genre == 1 ? -r[2] : r[2], r[3]);
        // Un membre arraché garde sa forme : plus il s'éloigne de ce qui le portait, moins l'articulation compte.
        const V3 c{j.p[0], j.p[1], j.p[2]}, x = placer(os[i], c), y = placer(os[j.parent], c);
        const float loin = std::sqrt((x[0]-y[0])*(x[0]-y[0])+(x[1]-y[1])*(x[1]-y[1])+(x[2]-y[2])*(x[2]-y[2]))/j.k, tient = 1-plDoux((loin-.03f)/.05f);
        j.angle *= tient; j.tors *= tient;
    }
}
void Peau::entrainer(std::vector<uint16_t>& cites) const {
    for (size_t i = 0, n = cites.size(); i < n; ++i) if (cites[i] < articulations.size())
        if (auto& j = articulations[cites[i]]; j.parent >= 0 && (j.genre || j.fin > 0) && std::find(cites.begin(), cites.end(), j.parent) == cites.end()) cites.push_back(uint16_t(j.parent));
}
Pose plier(const Poids& w, V3& p, std::span<const Pose> os, std::span<const Pliure> plis) {
    if (!w.souple()) return {};
    if (plis.empty()) return plier(w, os);
    Pose l[3]; float part[3] = {float(w.a), float(w.b), float(255-w.a-w.b)};
    const V3 repos = p; const size_t n = plis.size();
    const float avant[3] = {part[0], part[1], part[2]};
    for (int i = 0; i < 3; ++i) {
        if (avant[i] <= 0) continue;
        l[i] = os[w.os[i]];
        if (w.os[i] >= n) continue;
        const auto& j = plis[w.os[i]];
        if (j.fin > 0) if (const float t = plTorsion(j, repos[0], repos[1], repos[2]); t != 0) {
            const float s = std::sin(.5f*t); Pose r{{}, {s*j.axe[0], s*j.axe[1], s*j.axe[2], std::cos(.5f*t)}};
            const V3 c{j.p[0], j.p[1], j.p[2]}, q = tourner(r, c); r.p = {c[0]-q[0], c[1]-q[1], c[2]-q[2]};
            l[i] = composer(l[i], r);
        }
        if (j.genre == 3) { if (j.angle > 0) plEpaule(j, avant[i]/255, p[0], p[1], p[2]); }
        else if (j.genre) for (int k = 0; k < 3; ++k) if (k != i && int(w.os[k]) == j.parent && avant[k] > 0) {
            const float tout = avant[i]+avant[k], u = plPoids(plCharniere(j, p[0], p[1], p[2]), j.angle);
            part[i] = tout*u; part[k] = tout*(1-u);
        }
    }
    return meler(l, part);
}

std::shared_ptr<const Peau> Peau::lire(const Actif& a, std::span<const char> prise, std::span<const char> geo) {
    const size_t n = a.nombreSommets, m = a.nombreIndices;
    constexpr size_t pas = 12*sizeof(float);
    if (prise.size() != 8+n*sizeof(Poids) || (std::memcmp(prise.data(), "SMPEAU01", 8) && std::memcmp(prise.data(), "SMPEAU02", 8)) ||
        geo.size() != n*pas + m*sizeof(uint32_t) || n == 0 || !m) return {};
    size_t segments = 0; while (segments < a.morceaux.size() && a.morceaux[segments].inertie[0] > 0) ++segments;
    auto p = std::make_shared<Peau>();
    p->poids.resize(n); p->points.resize(n); p->indices.resize(m);
    std::memcpy(p->poids.data(), prise.data()+8, n*sizeof(Poids));
    std::memcpy(p->indices.data(), geo.data()+n*pas, m*sizeof(uint32_t));
    for (size_t i = 0; i < n; ++i) {
        auto& w = p->poids[i];
        if (!w.souple()) continue;
        if (int(w.a)+w.b > 255 || w.a == 0) return {};
        for (auto s : w.os) if (s >= segments+a.menus()) return {};
        std::memcpy(p->points[i].data(), geo.data()+i*pas, sizeof(V3));
    }
    if (prise[7] == '2' && segments == SEGMENTS_CORPS) {
        std::vector<V3> pivots(segments);
        for (auto& l : a.liaisons) if (l.b > 0 && size_t(l.b) < segments && size_t(l.a) < segments) pivots[l.b] = l.lieu;
        if (pivots[10][1] <= 0) return {};  // les liaisons de la fiche se lisent avant sa peau : sans le genou, tout point devient illisible et une balle traverse la jambe sans la toucher
        p->articulations = articuler(pivots);
    }
    auto correct = [&](const Maillage& t) {
        if (size_t(t.premierSommet)+t.nombreSommets > n) return false;
        for (auto& g : t.groupes) {
            if (size_t(g.premierIndice)+g.nombreIndices > m || g.nombreIndices % 3) return false;
            for (size_t k = 0; k < g.nombreIndices; ++k)
                if (p->indices[g.premierIndice+k] >= t.nombreSommets) return false;
        }
        return true;
    };
    for (auto& x : a.pieces) for (auto& b : x.niveaux) if (!correct(b)) return {};
    for (auto& x : a.morceaux) if (!correct(x.maillage) || (x.porteur >= 0 && size_t(x.porteur) >= a.morceaux.size())) return {};
    p->preparer(a);
    return p;
}
bool Peau::souple(const Maillage& m) const {
    return m.nombreSommets && m.premierSommet < poids.size() && poids[m.premierSommet].souple();
}
namespace {
V3 plus(V3 a, V3 b, float k = -1) { return {a[0]+k*b[0], a[1]+k*b[1], a[2]+k*b[2]}; }
V3 croix(V3 a, V3 b) { return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]}; }
float dot(V3 a, V3 b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
constexpr uint32_t LOT_FACES = 24, LOTS_AMAS = 16;
constexpr float MARGE = .001f;  // m du patron, mille fois l'arrondi du calcul : écarter un lot n'écarte aucun triangle touché
// La droite entière, dans les deux sens : ce qui est derrière le départ dit s'il est déjà dans le volume.
bool passe(const Peau::Pli::Boite& b, V3 o, V3 d) {
    const V3 t{b.centre[0]-o[0], b.centre[1]-o[1], b.centre[2]-o[2]}, c = croix(t, d);
    const V3 u{std::abs(d[0]), std::abs(d[1]), std::abs(d[2])};
    return std::abs(c[0]) <= b.demi[1]*u[2]+b.demi[2]*u[1] && std::abs(c[1]) <= b.demi[2]*u[0]+b.demi[0]*u[2] && std::abs(c[2]) <= b.demi[0]*u[1]+b.demi[1]*u[0];
}
}  // namespace

void Peau::preparer(const Actif& a) {
    repos.assign(a.pieces.size()+a.morceaux.size(), {});
    chacune<1>(repos.size(), [&](size_t rang) {
        const bool piece = rang < a.pieces.size(); if (piece && a.pieces[rang].niveaux.empty()) return;
        const Maillage& b = piece ? a.pieces[rang].niveaux.front() : a.morceaux[rang-a.pieces.size()].maillage; if (!souple(b)) return;
        auto& R = repos[rang];
        // Ce que chaque point tient d'un os : sa place, ce que la torsion lui laisse, et de combien le pli le pousse (Pliure.h).
        struct Tient { V3 p; float poids[2] = {0, 1}, tour = 0, loin = 0; std::array<float, CRANS> cede{}; };
        struct Amas { V3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f}; float poids[2] = {1, 0}, tours[2] = {1, 0}, loin = 0; std::array<float, CRANS> cede{}; uint32_t points = 0; };
        std::vector<std::pair<uint16_t, Amas>> tout, lot, amas;
        auto verser = [](auto& l, uint16_t os, const Tient& t, float r = 0) {
            auto x = std::find_if(l.begin(), l.end(), [&](auto& y) { return y.first == os; }); if (x == l.end()) { l.push_back({os, {}}); x = l.end()-1; }
            auto& a = x->second; ++a.points; for (int k = 0; k < 3; ++k) { a.bas[k] = std::min(a.bas[k], t.p[k]-r); a.haut[k] = std::max(a.haut[k], t.p[k]+r); }
            a.poids[0] = std::min(a.poids[0], t.poids[0]); a.poids[1] = std::max(a.poids[1], t.poids[1]);
            a.tours[0] = std::min(a.tours[0], t.tour); a.tours[1] = std::max(a.tours[1], t.tour); a.loin = std::max(a.loin, t.loin); for (int k = 0; k < CRANS; ++k) a.cede[k] = std::max(a.cede[k], t.cede[k]);
        };
        auto rendre = [](auto& l, std::vector<Part>& r, uint32_t points) { for (auto& [os, x] : l) { Part p{os, {}, {x.points < points ? 0 : x.poids[0], x.poids[1]}, {x.tours[0], x.tours[1]}, x.loin, x.cede}; for (int k = 0; k < 3; ++k) { p.b.centre[k] = .5f*(x.bas[k]+x.haut[k]); p.b.demi[k] = .5f*(x.haut[k]-x.bas[k]); } r.push_back(p); } l.clear(); };
        auto tenir = [&](uint32_t s, int i) {
            const auto& w = poids[s]; const float part[3] = {float(w.a), float(w.b), float(255-w.a-w.b)}; Tient t{points[s], {part[i]/255, part[i]/255}};
            for (int j = 0; j < 3; ++j) for (int k = 0; k < 3; ++k) if (j != k && (i == j || i == k) && part[j] > 0 && part[k] > 0 && w.os[j] < articulations.size()) if (auto& J = articulations[w.os[j]]; (J.genre == 1 || J.genre == 2) && int(w.os[k]) == J.parent) t.poids[0] = 0, t.poids[1] = (part[j]+part[k])/255;  // la charnière partage à sa façon ce que les deux tiennent
            if (w.os[i] >= articulations.size()) return t;
            const auto& J = articulations[w.os[i]]; const V3 e{t.p[0]-J.p[0], t.p[1]-J.p[1], t.p[2]-J.p[2]}, ax{J.axe[0], J.axe[1], J.axe[2]}; const float long_ = e[0]*ax[0]+e[1]*ax[1]+e[2]*ax[2];
            if (J.fin > 0) { t.tour = 1-plDoux((long_-J.debut)/(J.fin-J.debut)); const V3 h{e[0]-long_*ax[0], e[1]-long_*ax[1], e[2]-long_*ax[2]}; t.loin = std::sqrt(h[0]*h[0]+h[1]*h[1]+h[2]*h[2]); }
            if (J.genre == 3) t.cede.fill(.080f*J.k*plDoux(part[i]/255*2.2f)*(1-plDoux(std::abs(long_/J.k-.050f)/.150f)));
            else if (J.genre) for (int k = 0; k < 3; ++k) if (k != i && int(w.os[k]) == J.parent && part[k] > 0) for (int c = 0; c < CRANS; ++c) {
                auto j = J; j.angle = c ? c*CRAN : .02f; V3 q = t.p; plCharniere(j, q[0], q[1], q[2]); t.cede[c] = std::sqrt((q[0]-t.p[0])*(q[0]-t.p[0])+(q[1]-t.p[1])*(q[1]-t.p[1])+(q[2]-t.p[2])*(q[2]-t.p[2]));
            }
            return t;
        };
        // Un lot ne vaut que serré : les triangles se rangent par voisinage, l'ordre du dessin en faisait des anneaux entiers.
        V3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f}; for (uint32_t i = 0; i < b.nombreSommets; ++i) for (int k = 0; k < 3; ++k) { const float x = points[b.premierSommet+i][k]; bas[k] = std::min(bas[k], x); haut[k] = std::max(haut[k], x); }
        const float pas = std::max({haut[0]-bas[0], haut[1]-bas[1], haut[2]-bas[2], 1e-6f})/1023;
        auto ecarter = [](uint32_t x) { x = (x | x << 16) & 0x030000ff; x = (x | x << 8) & 0x0300f00f; x = (x | x << 4) & 0x030c30c3; return (x | x << 2) & 0x09249249; };
        std::vector<std::pair<uint32_t, uint32_t>> rangs;
        for (auto& g : b.groupes) for (uint32_t i = g.premierIndice; i+2 < g.premierIndice+g.nombreIndices; i += 3) { uint32_t c = 0; for (int k = 0; k < 3; ++k) { float m = 0; for (int j = 0; j < 3; ++j) m += points[b.premierSommet+indices[i+j]][k]/3; c |= ecarter(uint32_t(std::clamp((m-bas[k])/pas, 0.f, 1023.f))) << k; } rangs.push_back({c, i}); }
        std::sort(rangs.begin(), rangs.end()); R.faces.reserve(3*rangs.size()); for (auto& [c, i] : rangs) for (int j = 0; j < 3; ++j) R.faces.push_back(indices[i+j]);
        // why: une couture du dessin double ses points ; pour la balle, deux points de même place et de mêmes os n'en font qu'un, plié une fois
        std::vector<uint32_t> cites(R.faces); std::sort(cites.begin(), cites.end()); cites.erase(std::unique(cites.begin(), cites.end()), cites.end());
        auto rang_ = [&](uint32_t x, uint32_t y) { const int c = std::memcmp(&points[b.premierSommet+x], &points[b.premierSommet+y], sizeof(V3)); return c ? c : std::memcmp(&poids[b.premierSommet+x], &poids[b.premierSommet+y], sizeof(Poids)); };
        std::sort(cites.begin(), cites.end(), [&](uint32_t x, uint32_t y) { const int c = rang_(x, y); return c ? c < 0 : x < y; });
        std::vector<uint32_t> seul(b.nombreSommets); for (size_t i = 0; i < cites.size(); ++i) seul[cites[i]] = i && !rang_(cites[i-1], cites[i]) ? seul[cites[i-1]] : cites[i];
        for (auto& f : R.faces) f = seul[f];
        R.debut.push_back(0); R.debutAmas.push_back(0);
        uint32_t nTout = 0, nAmas = 0; const uint32_t fin = uint32_t(R.faces.size()); for (uint32_t i = 0; i < fin; i += 3*LOT_FACES) {
            uint32_t siens[3*LOT_FACES]; uint32_t n = 0; for (uint32_t j = i; j < std::min(fin, i+3*LOT_FACES); ++j) siens[n++] = b.premierSommet+R.faces[j];
            std::sort(siens, siens+n); n = uint32_t(std::unique(siens, siens+n)-siens);
            for (uint32_t j = 0; j < n; ++j) {
                const uint32_t s = siens[j]; auto& w = poids[s]; if (!w.souple()) { const Tient t{points[s]}; verser(lot, 0, t, 1e3f); verser(tout, 0, t, 1e3f); verser(amas, 0, t, 1e3f); continue; }
                const int part[3] = {w.a, w.b, 255-w.a-w.b};
                for (int k = 0; k < 3; ++k) if (part[k] > 0) { const auto t = tenir(s, k); verser(lot, w.os[k], t); verser(tout, w.os[k], t); verser(amas, w.os[k], t); }
            }
            rendre(lot, R.parts, n); nTout += n; nAmas += n; R.debut.push_back(uint32_t(R.parts.size()));
            if ((R.debut.size()-1) % LOTS_AMAS == 0 || i+3*LOT_FACES >= fin) { rendre(amas, R.amas, nAmas); nAmas = 0; R.debutAmas.push_back(uint32_t(R.amas.size())); }
        }
        rendre(tout, R.tout, nTout); for (auto& p : R.tout) R.cites.push_back(p.os); entrainer(R.cites);
    });
}

// Les gestes voient le volume fermé de la peau, et chaque panneau textile encore porté.
// La traversée restitue aussi le rayon au repos pour que le trou suive le pli du vêtement.
void Peau::sonder(const Actif& a, std::span<const Pose> os, std::span<const int> porte, V3 o, V3 d, float L,
                  const std::vector<Pose>* decalage, const std::vector<bool>* visible, std::vector<Passage>& r, Pli& pli, bool memes) const {
    struct Face { int m; float t; V3 n, lieu, sens; bool entre; };
    std::vector<Face> faces; if (repos.empty()) return;
    int segments = 0; while (size_t(segments) < a.morceaux.size() && a.morceaux[segments].inertie[0] > 0) ++segments;
    if (pli.peau != this || pli.os.size() != os.size()) {
        pli.mesure = false; pli.peau = this; pli.os.assign(os.begin(), os.end());
        pli.points.resize(points.size()); pli.la.assign(points.size(), 0); pli.volumes.assign(a.pieces.size()+a.morceaux.size(), {});
    } else if (std::vector<char> bouge; !memes && !os.empty() && std::memcmp(pli.os.data(), os.data(), os.size_bytes())) {
        pli.mesure = false; bouge.resize(os.size());
        // Un volume ne se replie que si l'un de ses os a bougé, au bit près.
        for (size_t i = 0; i < os.size(); ++i) bouge[i] = std::memcmp(&pli.os[i], &os[i], sizeof(Pose)) != 0;
        for (size_t i = 0; i < pli.volumes.size(); ++i) if (auto& u = pli.volumes[i]; u.vu && std::any_of(repos[i].cites.begin(), repos[i].cites.end(), [&](auto k) { return bouge[k]; })) u.vu = false;
        pli.os.assign(os.begin(), os.end());
    }
    auto tous = [&](auto&& f) {
        for (size_t i = 0; i < a.pieces.size(); ++i) {
            auto& b = a.pieces[i];
            if ((visible && !(*visible)[i]) || b.morceaux.empty() || b.niveaux.empty()) continue;
            int m = b.morceaux.front();
            if (a.morceaux[m].inertie[0] > 0) {
                if (porte[m] >= 0) f(b.niveaux.front(), -1, int(i));
            } else for (int j : b.morceaux) if (porte[j] >= 0) f(a.morceaux[j].maillage, j, int(i));
        }
    };
    // why: les angles et les matrices ne changent pas d'une droite à l'autre ; les refaire à chacune coûtait autant que chercher
    auto mesures = [&] {
        if (pli.mesure) return; pli.mesure = true; pli.plis = pliures(os); pli.tours.resize(os.size());
        for (size_t i = 0; i < os.size(); ++i) pli.tours[i] = matrice(os[i].q);
    };
    const auto& plis = pli.plis;
    // why: plier d'avance tout le corps et ses habits coûtait 30 ms à chaque pas où une balle le traverse ; seuls les triangles près d'elle se plient, le reste est écarté par ses os
    // why: assis, le bassin et la cuisse mènent un même point à trente centimètres l'un de l'autre ; ne pas savoir ce que chacun en tient gonflait la boîte d'un demi-mètre, et tout se pliait pour rien
    struct Cadre { std::array<float, 9> R; Q q; V3 t; float glisse; };
    auto serrer = [&](Pli::Boite& r, const Part* un, size_t n, const Cadre* K, float marge) {
        V3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f}; float somme = 0, glisse = 0, part[6]; Pose l[6];
        for (size_t i = 0; i < n; ++i) {
            for (int k = 0; k < 3; ++k) { bas[k] = std::min(bas[k], un[i].b.centre[k]-un[i].b.demi[k]); haut[k] = std::max(haut[k], un[i].b.centre[k]+un[i].b.demi[k]); }
            part[i] = .5f*(un[i].poids[0]+un[i].poids[1]); somme += part[i]; glisse = std::max(glisse, K[i].glisse);
            l[i] = {K[i].t, K[i].q}; if (i && scalaire(l[0].q, l[i].q) < 0) for (auto& x : l[i].q) x = -x;
        }
        const V3 c{.5f*(bas[0]+haut[0]), .5f*(bas[1]+haut[1]), .5f*(bas[2]+haut[2])}, h{.5f*(haut[0]-bas[0]), .5f*(haut[1]-bas[1]), .5f*(haut[2]-bas[2])}; const float rayon = std::sqrt(dot(h, h));
        V3 x[6]; for (size_t i = 0; i < n; ++i) { const auto& R = K[i].R; const auto& t = K[i].t; x[i] = {R[0]*c[0]+R[1]*c[1]+R[2]*c[2]+t[0], R[3]*c[0]+R[4]*c[1]+R[5]*c[2]+t[1], R[6]*c[0]+R[7]*c[1]+R[8]*c[2]+t[2]}; }
        float moins = 1; for (size_t i = 0; i < n; ++i) for (size_t j = i+1; j < n; ++j) moins = std::min(moins, scalaire(l[i].q, l[j].q));
        if (moins < .2f || somme <= 0) return;
        Q q{}, d{}; for (size_t i = 0; i < n; ++i) { const Q t = produit(vecteur(l[i].p), l[i].q); for (int j = 0; j < 4; ++j) q[j] += part[i]*l[i].q[j], d[j] += part[i]*t[j]; }
        const float inv = 1/std::sqrt(scalaire(q, q)); for (auto& z : q) z *= inv; for (auto& z : d) z *= inv; const Q t = produit(d, conjugue(q)); const auto R = matrice(q);
        const V3 m{R[0]*c[0]+R[1]*c[1]+R[2]*c[2]+t[0], R[3]*c[0]+R[4]*c[1]+R[5]*c[2]+t[1], R[6]*c[0]+R[7]*c[1]+R[8]*c[2]+t[2]};
        // Ce qu'un point tient d'un os s'écarte du milieu de `jeu` au plus ; il s'en déplace d'autant de fois la distance où cet os l'aurait mené, un peu plus là où l'arc se parcourt vite.
        float passe = 0; for (size_t i = 0; i < n; ++i) { const float cos = std::min(1.f, std::abs(scalaire(q, l[i].q))), jeu = .5f*(un[i].poids[1]-un[i].poids[0])+part[i]*std::abs(1-1/somme); const V3 e = plus(x[i], m); passe += jeu*(std::sqrt(dot(e, e))+2*std::sqrt(1-cos*cos)*rayon); }
        const float k3 = float(std::min(n, size_t(3))); passe = k3/(1+(k3-1)*moins)*(passe+glisse)+marge+(n > 2 ? 4 : 2)*MARGE;
        for (int k = 0; k < 3; ++k) {
            const float e = std::abs(R[3*k])*h[0]+std::abs(R[3*k+1])*h[1]+std::abs(R[3*k+2])*h[2]+passe;
            const float lo = std::max(r.centre[k]-r.demi[k], m[k]-e), hi = std::max(lo, std::min(r.centre[k]+r.demi[k], m[k]+e)); r.centre[k] = .5f*(lo+hi); r.demi[k] = .5f*(hi-lo);
        }
    };
    auto large = [&](const Part* p, const Part* fin) {
        Pli::Boite r; const Part* un = p; const size_t n = size_t(fin-p); Cadre cadres[6]; const bool fins = n > 1 && n <= 6; V3 c0{}, bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f}; Q q0{}; float ecart = 0, marge = 0, jeu0 = 0; const bool trois = fin-p > 2;
        for (; p != fin; ++p) {
            const float* R = pli.tours[p->os].data(); std::array<float, 9> tourne; Q q = os[p->os].q; V3 t = os[p->os].p; float jeu = 0;  // jeu : de combien la torsion de ses points s'écarte de celle du milieu, rad
            auto lieu = [&](V3 p) { return V3{R[0]*p[0]+R[1]*p[1]+R[2]*p[2]+t[0], R[3]*p[0]+R[4]*p[1]+R[5]*p[2]+t[1], R[6]*p[0]+R[7]*p[1]+R[8]*p[2]+t[2]}; };
            float glisse = 0;
            if (p->os < plis.size()) {
                const auto& J = plis[p->os];
                if (J.fin > 0 && J.tors != 0 && p->tours[1] > 0) {
                    const float a = -.25f*J.tors*(p->tours[0]+p->tours[1]), s = std::sin(a); jeu = .5f*std::abs(J.tors)*(p->tours[1]-p->tours[0]); glisse = std::min(jeu, 2.f)*p->loin;
                    const V3 c{J.p[0], J.p[1], J.p[2]}, ou = lieu(c); q = produit(q, {s*J.axe[0], s*J.axe[1], s*J.axe[2], std::cos(a)}); tourne = matrice(q); R = tourne.data();
                    t = {0, 0, 0}; const V3 la = lieu(c); t = {ou[0]-la[0], ou[1]-la[1], ou[2]-la[2]};
                }
                if (J.angle > 0) {
                    if (J.genre == 3) { const float m = std::sin(.5f*J.angle); marge += p->cede[0]*m*m*(1-.55f*m*m); }
                    else if (J.genre) { const float x = J.angle/CRAN; const int c = int(x); marge += c+1 < CRANS ? 1.25f*std::max(p->cede[c], p->cede[c+1]) : .1f*J.k; }
                }
            }
            if (fins) { auto& x = cadres[p-un]; std::copy(R, R+9, x.R.begin()); x.q = q; x.t = t; x.glisse = glisse; }
            const V3 c = lieu(p->b.centre);
            for (int k = 0; k < 3; ++k) { const float h = std::abs(R[3*k])*p->b.demi[0]+std::abs(R[3*k+1])*p->b.demi[1]+std::abs(R[3*k+2])*p->b.demi[2]+glisse; bas[k] = std::min(bas[k], c[k]-h); haut[k] = std::max(haut[k], c[k]+h); }
            // Deux os qui se partagent un point le mènent sur un arc, et il s'écarte de la corde : de sa moitié fois tan(tour/4). À trois, deux d'entre eux tournent jusqu'au double.
            if (p == un) { c0 = c; q0 = q; jeu0 = jeu; continue; }
            const V3 e = plus(lieu(un->b.centre), c0);
            float cos = std::min(1.f, std::abs(scalaire(q, q0))), sin = std::sqrt(1-cos*cos);
            if (const float j = .5f*(jeu+jeu0); j > 0) { const float a = std::min(std::atan2(sin, cos)+j, 1.5708f); cos = std::cos(a); sin = std::sin(a); }
            const float rayon = std::sqrt(dot(un->b.demi, un->b.demi))+std::sqrt(dot(p->b.demi, p->b.demi));
            const float corde = std::sqrt(dot(e, e))+2*sin*rayon; ecart = std::max(ecart, corde*(trois ? std::min(1.f, sin/std::max(cos, 1e-3f)) : .5f*sin/(1+cos)));
        }
        for (int k = 0; k < 3; ++k) { r.centre[k] = .5f*(bas[k]+haut[k]); r.demi[k] = .5f*(haut[k]-bas[k])+ecart+marge+(trois ? 4 : 2)*MARGE; }
        if (fins) serrer(r, un, n, cadres, marge);
        return r;
    };
    auto volume = [&](const Maillage& b, int m, int piece) {
        if (!souple(b)) return;
        auto D = decalage ? (*decalage)[piece] : Pose{};
        auto O = placer(inverse(D), o), V = tourner(inverse(D), d);
        const V3* p = pli.points.data()+b.premierSommet;
        const size_t rang = m < 0 ? size_t(piece) : a.pieces.size()+size_t(m); auto& u0 = pli.volumes[rang]; auto& R = repos[rang];
        if (!u0.vu) {
            mesures(); u0.vu = true; u0.tout = large(R.tout.data(), R.tout.data()+R.tout.size()); u0.lots.clear();
            std::fill(pli.la.begin()+b.premierSommet, pli.la.begin()+b.premierSommet+b.nombreSommets, 0);
        }
        // Hors du bout de droite demandé, un volume entier ne rend rien : ses deux faces sont du même côté.
        if (!passe(u0.tout, O, V)) return;
        { const V3 t = plus(u0.tout.centre, O); const float m = dot(t, V), h = u0.tout.demi[0]*std::abs(V[0])+u0.tout.demi[1]*std::abs(V[1])+u0.tout.demi[2]*std::abs(V[2])+MARGE; if (m+h < 0 || m-h > L) return; }
        mesures();
        if (u0.lots.empty()) { const size_t n = R.debutAmas.size()-1; u0.lots.resize(R.debut.size()-1); u0.plies.assign(R.debut.size()-1, 0); u0.amas.resize(n); for (size_t i = 0; i < n; ++i) u0.amas[i] = large(R.amas.data()+R.debutAmas[i], R.amas.data()+R.debutAmas[i+1]); }
        // Un lot que la droite approche : ses points se plient, et sa vraie place remplace la large.
        auto touche = [&](size_t l, const uint32_t* t, uint32_t n) {
            auto& c = u0.lots[l]; auto& etat = u0.plies[l]; if (!etat) c = large(R.parts.data()+R.debut[l], R.parts.data()+R.debut[l+1]), etat = 1;  // d'abord large, puis à sa vraie place
            if (!passe(c, O, V)) return false; if (etat == 2) return true;
            etat = 2; V3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f};
            for (uint32_t j = 0; j < n; ++j) {
                const uint32_t k = b.premierSommet+t[j]; if (!pli.la[k]) { pli.la[k] = 1; V3 q = points[k]; const Pose r = plier(poids[k], q, os, plis); pli.points[k] = placer(r, q); }
                for (int i = 0; i < 3; ++i) { bas[i] = std::min(bas[i], pli.points[k][i]); haut[i] = std::max(haut[i], pli.points[k][i]); }
            }
            for (int k = 0; k < 3; ++k) { c.centre[k] = .5f*(bas[k]+haut[k]); c.demi[k] = .5f*(haut[k]-bas[k])+MARGE; }
            return passe(c, O, V);
        };
        faces.clear(); const uint32_t fin = uint32_t(R.faces.size());
        for (uint32_t l = 0; l*3*LOT_FACES < fin; ++l) if (l % LOTS_AMAS == 0 && !passe(u0.amas[l/LOTS_AMAS], O, V)) l += LOTS_AMAS-1; else if (const uint32_t de = l*3*LOT_FACES, a_ = std::min(fin, de+3*LOT_FACES); touche(l, R.faces.data()+de, a_-de)) for (uint32_t i = de; i < a_; i += 3) {
            auto* t = R.faces.data()+i;
            V3 A = p[t[0]], U = plus(p[t[1]], A), W = plus(p[t[2]], A);
            V3 H = croix(V, W);
            float det = dot(U, H);
            if (std::abs(det) < 1e-12f) continue;
            V3 T = plus(O, A);
            float u = dot(T, H)/det;
            if (u < -1e-6f || u > 1.000001f) continue;
            V3 Q = croix(T, U);
            float v = dot(V, Q)/det;
            if (v < -1e-6f || u+v > 1.000001f) continue;
            float s = dot(W, Q)/det;
            auto k = b.premierSommet + t[(1-u-v >= std::max(u, v)) ? 0 : (u >= v ? 1 : 2)];
            V3 repos = points[k]; auto dir = tourner(inverse(plier(poids[k], repos, os, plis)), V);
            auto P = points[b.premierSommet+t[0]];
            auto x = plus(P, plus(points[b.premierSommet+t[1]], P), u);
            x = plus(x, plus(points[b.premierSommet+t[2]], P), v);
            auto N = tourner(D, croix(U, W));
            float inv = 1/std::sqrt(dot(N, N));
            for (auto& z : N) z *= inv;
            // une phalange est de sa main : 8 la gauche, 15 la droite
            const int os0 = poids[k].os[0], doigt = int(a.doigts.pivots.size()), moi = os0 < segments ? os0 : os0 < segments+doigt/2 ? 8 : os0 < segments+doigt || os0 >= segments+a.menus() ? 15 : a.revers[os0-segments-doigt].porteur;
            faces.push_back({m < 0 ? moi : m, s, N, plus(x, dir, -s), dir, det > 0});
        }
        std::stable_sort(faces.begin(), faces.end(), [](auto& a, auto& b) { return a.t < b.t; });
        const Face* debut = nullptr;
        for (auto& f : faces) {
            if (f.entre) { if (!debut) debut = &f; continue; }
            if (!debut) continue;
            float lo = std::max(0.f, debut->t), hi = std::min(f.t, L);
            if (hi > lo+1e-6f) r.push_back({debut->m, lo, hi, debut->n, debut->lieu, debut->sens});
            debut = nullptr;
        }
    };
    tous(volume);
}
}  // namespace sm
