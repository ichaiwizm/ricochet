// La toile : points à pas fixe, fils inextensibles, plis, air, et les coques des corps qu'elle touche. Rien de l'image ici.
// Jolt sait aussi plier des corps souples ; ici les fils ne s’allongent pas et les plis restent nets.
#include "Toile.hpp"
#include "Chacune.hpp"
#include "Coque.hpp"
#include <Jolt/Geometry/RayAABox.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numeric>
#include <queue>

namespace sm {
using namespace JPH;
namespace {
constexpr int TOURS = 4, TOURS_MAX = 10;  // passes sur les fils par tic, et tant qu'un choc en tire un de plus de TIRE
constexpr float TIRE = .06f;
constexpr float RAYON = .004f;        // m : la toile et l'air qu'elle garde sous elle
constexpr float MOU = .15f;           // une maille se tasse sans résister : entre deux points la vraie toile fait un pli trop petit pour eux
constexpr float AIR = 1.2f;           // kg/m3
constexpr float FACE = 1.2f, FROLE = .04f;  // traînée d'une plaque de face, et le long d'elle
constexpr float REMOUS = .4f;         // m/s : une plaque qui va et vient brasse l'air qu'elle vient de remuer, et freine d'autant plus qu'elle bat court (Keulegan-Carpenter)
constexpr float FROTTE = .4f;         // m/s2 : ses plis et ses pans glissent l'un sur l'autre ; un vingt-cinquième du poids, elle s'arrête à deux degrés près de l'aplomb
constexpr float VIEILLIT = 2;           // s : laissée tranquille, elle accroche de plus en plus ; ce qui glissait encore finit par tenir
// why: à 0,8 s, un pan de cape retourné par le vent était arrêté pendant qu'il redescendait : il restait relevé de quatorze centimètres.
constexpr float TIENT = .02f, TIENT_MAX = .03f, TIENT_DES = 1.6f;  // m/s2, m/s, s : ce qu'elle accroche en vieillissant retient chaque tic, et arrête ce qui ne fait plus que ramper ; moins que ce qu'un tic de pesanteur donne, un point en l'air tombe toujours
constexpr float SORTIE = .6f;         // m/s : ce qui commence dans une coque en sort sans être lancé
constexpr float FROISSE = 50;          // 1/m : la courbure que le frottement des fils retient (Kawabata, coton : 2HB / 2B)
constexpr float CHARNIERES = 3;       // les trois charnières d'un triangle comptent chacune toute la courbure (Bergou 2006) : une toile courbée d'un seul côté y porterait trois fois sa raideur
constexpr float BIAIS = .5f;          // N/m : la trame qui se met de travers frotte (Kawabata, cisaillement, 2HG ~ 0,1 a 0,5 N/m)
constexpr float CORDE = 1.01f;        // l'allongement du coton sous son poids
constexpr float CALME = .012f;        // m/s : en dessous, un corps ne la réveille pas
constexpr float TREMBLE = .006f;      // m : aucun point ne s'éloigne de plus pendant POSEE, elle est posée
constexpr double SEULE = .08;          // ms : un tic plus court ne vaut pas de réveiller un autre cœur
constexpr float POSEE = .4f;          // s sans bouger avant de dormir
constexpr float VU = .0005f, FIGEE = .2f;  // m, s : un mouvement qui ne se voit plus ; deux dixièmes, pour ne pas prendre le bout d'un balancement pour l'arrêt
constexpr float COULE = 8, COULE_DES = .2f;  // 1/s, s : laissée tranquille, ses plis perdent leur élan ; moins que l'amorti juste d'un pan d'un demi-mètre, elle revient à l'aplomb
constexpr float LASSE = 3;            // 1/s : après une seconde de calme, on l'excuse de plus en plus. Un pli qui s'affaisse à quelques centimètres par seconde, sans fin, tient dans la vraie toile
constexpr int BAT = 3;                // reprises par la même coque, tranquille, avant de rester dégagée
constexpr int REVOIR = 8;             // tics entre deux recherches de ce qui est autour
constexpr float AUTOUR = .05f;        // m
constexpr float ACCROC = .18f, DEGAGE = .05f;  // le coton ne tient pas plus : elle se dégage de la coque qui la retient, jusqu'à DEGAGE
constexpr double RIDEAU = 4;          // s au plus pour tomber en place au chargement
constexpr int THORAX = 2;
constexpr float DEBORDE = .4f, FLANC = .2f, RAMENE = .3f;  // m, m, m/s : couché, une toile qui déborde à plus de DEBORDE du milieu du corps y est ramenée jusqu'à FLANC
constexpr double RANGE = 1.5;         // s
Vec3 v(const V3& a) { return Vec3(a[0], a[1], a[2]); }
V3 v(Vec3Arg a) { return {a.GetX(), a.GetY(), a.GetZ()}; }
Quat tour(const Pose& p) { return Quat(p.q[0], p.q[1], p.q[2], p.q[3]); }
Pose pose(Vec3Arg p, QuatArg q) { return {v(p), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}}; }
Vec3 porter(const Pose& a, Vec3Arg p) { return v(a.p) + tour(a) * p; }
// Un repère à partir d'une normale et d'un fil de la toile.
Quat repere(Vec3Arg n0, Vec3Arg fil) {
    Vec3 n = n0.NormalizedOr(Vec3::sAxisY()), t = (fil - n * fil.Dot(n)).NormalizedOr(n.GetNormalizedPerpendicular());
    return Mat44(Vec4(t, 0), Vec4(n, 0), Vec4(t.Cross(n), 0), Vec4(0, 0, 0, 1)).GetQuaternion().Normalized();
}
template <class T> bool prendre(std::span<const char>& b, std::vector<T>& l, size_t n) {
    if (b.size() < n * sizeof(T)) return false;
    l.resize(n); if (n) std::memcpy(l.data(), b.data(), n * sizeof(T));
    b = b.subspan(n * sizeof(T)); return true;
}
}  // namespace

bool Nappe::lire(Actif& a, std::span<const char> b, std::span<const char> geo) {
    static_assert(sizeof(Prise) == 44 && sizeof(Fil) == 12 && sizeof(Pli) == 40);
    uint32_t n[6];
    if (b.size() < 32 || std::memcmp(b.data(), "SMTISS01", 8)) return false;
    std::memcpy(n, b.data() + 8, 24); b = b.subspan(32);
    auto r = std::make_shared<Nappe>();
    struct Plage { uint32_t premier, nombre; }; std::vector<Plage> plages; std::vector<Poids> poids;
    if (!prendre(b, r->prises, n[0]) || !prendre(b, r->fils, n[1]) || !prendre(b, r->faces, n[2]) || !prendre(b, r->plis, n[3]) || !prendre(b, plages, n[4]) || !prendre(b, poids, n[5]) || !b.empty()) return false;
    while (size_t(r->segments) < a.morceaux.size() && a.morceaux[r->segments].inertie[0] > 0) ++r->segments;
    r->premier = r->segments + a.menus();
    const int np = int(r->prises.size()); auto dans = [&](int o) { return o >= 0 && o < np; };
    r->genre.assign(a.morceaux.size(), 0);
    for (auto& p : r->prises) {
        if (p.morceau < 0 || size_t(p.morceau) >= a.morceaux.size() || !(p.masse >= 0)) return false;
        if (p.appui.souple()) for (int s : p.appui.os) if (s >= r->segments) return false;
        r->genre[p.morceau] = p.etat & 2 ? 2 : 1;
    }
    for (auto& x : r->fils) if (!dans(x.a) || !dans(x.b)) return false;
    for (auto& x : r->faces) for (int o : x.o) if (!dans(o)) return false;
    for (auto& x : r->plis) for (int o : x.o) if (!dans(o)) return false;
    constexpr size_t pas = 12 * sizeof(float);
    if (np + r->premier >= 65535 || geo.size() != a.nombreSommets * pas + size_t(a.nombreIndices) * 4) return false;
    auto p = a.peau ? std::make_shared<Peau>(*a.peau) : std::make_shared<Peau>();
    if (!a.peau) {
        p->poids.assign(a.nombreSommets, Poids{{65535, 65535, 65535}, 255, 0}); p->points.resize(a.nombreSommets); p->indices.resize(a.nombreIndices);
        std::memcpy(p->indices.data(), geo.data() + a.nombreSommets * pas, p->indices.size() * 4);
    }
    size_t k = 0;
    for (auto& g : plages) for (uint32_t i = g.premier; i < g.premier + g.nombre; ++i, ++k) {
        if (i >= a.nombreSommets || k >= poids.size()) return false;
        Poids w = poids[k];
        if (int(w.a) + w.b > 255 || !w.a) return false;
        for (auto& o : w.os) { if (o >= np) return false; o = uint16_t(o + r->premier); }
        p->poids[i] = w; std::memcpy(p->points[i].data(), geo.data() + i * pas, sizeof(V3));
    }
    if (k != poids.size()) return false;
    p->preparer(a); a.peau = p; a.nappe = r; return true;
}

// Ce qui tient avec quoi, jusqu'à la prochaine déchirure. Le film garde celui de son heure.
struct Tissu::Montage {
    struct Point { int prise, grain, ancre = -1; float w, m, corde = 0; bool tenu, seul = false; Vec3 repos, place; Quat forme; int fil0 = -1, fil1 = -1; };  // seul : plus rien de raide ne le tient, il garde dans son corps la place où il pendait
    struct Fil { int a, b; float l; };
    struct Pli { int p[4]; float c[4], repos, souplesse, frotte, inv; };  // frotte : l'angle dont le frottement des fils retient la charnière
    // Une case par prise de la fiche, puis, pour chaque bout tranché, une par prise de son morceau : le fil qui dépasse la coupe d'une maille y tient le bord.
    struct Case { int prise, grain; char ici; };  // ici : 1 de ce côté de la coupe, 2 juste derrière, 0 absente
    std::vector<Case> cases; std::map<int, int> blocs;  // bout tranché -> sa première case
    std::vector<int> de, comme;  // case -> point, -1 absente ; et le point qui la remplace alors
    std::vector<Point> points; std::vector<Fil> fils; std::vector<std::array<int, 3>> faces; std::vector<Pli> plis;
    void normales(const std::vector<Vec3>& x, std::vector<Vec3>& N) const {
        N.assign(points.size(), Vec3::sZero());
        for (auto& f : faces) { Vec3 n = (x[f[1]] - x[f[0]]).Cross(x[f[2]] - x[f[0]]) * (1 / 6.f); for (int i : f) N[i] += n; }
    }
    // why: une prise emporte la toile sur toute une maille autour d'elle ; tournée par ses seules faces, elle la dresse en pointe dès que la toile se plisse
    void adoucir(std::vector<Vec3>& N) const {
        for (int k = 0; k < 2; ++k) { const auto avant = N; for (auto& f : fils) { N[f.a] += .5f * avant[f.b]; N[f.b] += .5f * avant[f.a]; } }
    }
};

// Ce grain est encore dans le corps de l'os qui le porte.
static bool porteParCorps(const Monde& m, int g, int c) { const int b = m.grains[g].porteur; return b >= 0 && c >= 0 && m.corpsDe[b] == c; }
// Tout ce que `refaire` lit de la scène : quels morceaux de cet objet vont encore ensemble, ce qui est cousu, ce qui est raide.
uint64_t Tissu::etat(const Toile& T) const {
    const int g0 = m_.exemplaires[T.ex].premierGrain, fin = g0 + int(T.n->genre.size()); uint64_t h = 1; std::map<int, int> noms;
    auto et = [&](uint64_t x) { h ^= x + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); h *= 0xff51afd7ed558ccdull; h ^= h >> 32; };
    auto un = [&](int g) {
        const int c = corps(g); et(uint64_t(g)); if (c < 0) return et(0);
        auto [k, neuf] = noms.try_emplace(c, int(noms.size()) + 1); et(uint64_t(k->second) * 2 + porteParCorps(m_, g, c));
        if (neuf) et(std::any_of(m_.membres[c].begin(), m_.membres[c].end(), [&](int x) { return !m_.grains[x].molle; }));
    };
    for (int g = g0; g < fin; ++g) un(g);
    for (int g = fin; g < int(m_.grains.size()); ++g) if (m_.grains[g].exemplaire == T.ex) un(g);
    for (auto& [a, b] : cousus_(T.ex)) et(uint64_t(a)), et(uint64_t(b));
    return h | 1;
}
void Tissu::refaire(Toile& T) {
    auto& ex = m_.exemplaires[T.ex]; auto& n = *T.n; const int np = int(n.prises.size()), g0 = ex.premierGrain; const float e = T.e;
    if (T.m && T.m->points.empty() && std::none_of(n.prises.begin(), n.prises.end(), [&](auto& p) { return corps(g0 + p.morceau) >= 0; })) return;  // plus rien de lui dans la scène
    auto M = std::make_shared<Montage>(); auto& P = M->points;
    std::vector<int> pere(np); std::iota(pere.begin(), pere.end(), 0);
    auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    auto& C = M->cases; for (int i = 0; i < np; ++i) C.push_back({i, g0 + n.prises[i].morceau, char(corps(g0 + n.prises[i].morceau) >= 0)});
    std::vector<int> rangDe(np); std::map<int, std::vector<int>> parMorceau; for (int i = 0; i < np; ++i) { auto& l = parMorceau[n.prises[i].morceau]; rangDe[i] = int(l.size()); l.push_back(i); }
    for (int g = g0 + int(n.genre.size()); g < int(m_.grains.size()); ++g) if (auto& G = m_.grains[g]; G.exemplaire == T.ex && G.parent >= 0 && corps(g) >= 0 && n.genre[G.morceau]) {
        const auto& l = parMorceau[G.morceau]; const int b = M->blocs[g] = int(C.size()); bool vide = true;
        for (int i : l) { const bool ici = duCote(g, v(n.prises[i].repos) * e); vide &= !ici; C.push_back({i, g, char(ici)}); }
        if (vide) { size_t m = 0; float d = 1e9f; for (size_t i = 0; i < l.size(); ++i) if (const float q = (v(n.prises[l[i]].repos) * e - v(G.centre)).LengthSq(); q < d) { d = q; m = i; } C[b + m].ici = 1; }
        for (auto& f : n.fils) if (n.prises[f.a].morceau == G.morceau && n.prises[f.b].morceau == G.morceau) { auto &x = C[b + rangDe[f.a]].ici, &y = C[b + rangDe[f.b]].ici; if (x == 1 && !y) y = 2; else if (y == 1 && !x) x = 2; }
    }
    const int nc = int(C.size()); pere.resize(nc); std::iota(pere.begin(), pere.end(), 0);
    std::map<int, std::vector<int>> ensemble; for (int i = 0; i < nc; ++i) if (C[i].ici == 1) ensemble[n.prises[C[i].prise].point].push_back(i);
    const auto liens = cousus_(T.ex);
    for (auto& [k, l] : ensemble) for (size_t i = 0; i < l.size(); ++i) for (size_t j = i + 1; j < l.size(); ++j) {
        int a = C[l[i]].grain, b = C[l[j]].grain; if (liens.count({std::min(a, b), std::max(a, b)})) pere[racine(l[j])] = racine(l[i]);
    }
    // Un point commun à deux morceaux qu'aucune couture ne déclare tient tant qu'un même corps les emporte, ou que chacun reste sur l'os qui le porte.
    auto ensembles = [&](int a, int b) { const int c = corps(a), d = corps(b); return c == d || (porteParCorps(m_, a, c) && porteParCorps(m_, b, d)); };
    if (!T.m) for (auto& [k, l] : ensemble) for (int i : l) if (racine(i) != racine(l[0])) { T.tacites.push_back({l[0], i}); pere[racine(i)] = racine(l[0]); }
    if (T.m) for (auto& [a, b] : T.tacites) for (int x : ensemble[n.prises[a].point]) if (C[x].prise == a) for (int y : ensemble[n.prises[b].point]) if (C[y].prise == b && ensembles(C[x].grain, C[y].grain)) pere[racine(y)] = racine(x);
    M->de.assign(nc, -1); std::vector<int> rang(nc, -1);
    // Un bout tranché reprend chaque point là où l'avait celui dont il vient.
    auto ancien = [&](const Montage::Case& c) {
        for (int g = c.grain; T.m && g >= 0; g = m_.grains[g].parent) { int k = c.prise; if (m_.grains[g].parent >= 0) { auto b = T.m->blocs.find(g); if (b == T.m->blocs.end()) continue; k = b->second + rangDe[c.prise]; } if (T.m->de[k] >= 0) return T.m->de[k]; }
        return -1;
    };
    std::vector<Vec3> x, v0; std::vector<float> abri; std::vector<int> nb;
    const bool neuf = !T.m;
    // Un point tenu l'est par quelque chose de raide ; ce que la lame ou un choc a séparé de tout ce qui l'est n'est plus tenu.
    std::map<int, bool> raides; auto dur = [&](int c) { auto [k, neuf] = raides.try_emplace(c, false); if (neuf) k->second = std::any_of(m_.membres[c].begin(), m_.membres[c].end(), [&](int g) { return !m_.grains[g].molle; }); return k->second; };
    for (int i = 0; i < nc; ++i) {
        const auto& p = n.prises[C[i].prise]; if (!C[i].ici) continue;
        int& r = rang[racine(i)];
        if (r < 0) {
            r = int(P.size()); Montage::Point q{}; q.prise = C[i].prise; q.grain = C[i].grain; q.repos = v(p.repos) * e; q.tenu = C[i].ici == 1 && (p.etat & 1) && dur(corps(q.grain)); P.push_back(q);
            const int avant = ancien(C[i]); const bool su = avant >= 0;
            x.push_back(su ? T.x[avant] : Vec3::sReplicate(NAN)); v0.push_back(su ? T.v[avant] : Vec3::sZero()); abri.push_back(su ? T.abri[avant] : 0);
        }
        P[r].m += p.masse * e * e * e; M->de[i] = r;
    }
    float moyen = 0; for (auto& p : P) moyen += p.m / P.size();
    for (auto& p : P) p.m = std::max(p.m, .08f * moyen);
    std::map<std::pair<int, int>, float> vus;
    // La trame d'un morceau, et celle de chacun de ses bouts.
    auto trame = [&](auto&& de) {
    for (auto& f : n.fils) {
        int a = de(f.a), b = de(f.b); if (a < 0 || b < 0 || a == b || corps(P[a].grain) != corps(P[b].grain)) continue;
        if (vus.emplace(std::pair{std::min(a, b), std::max(a, b)}, 0).second) M->fils.push_back({a, b, f.longueur * e});
    }
    for (auto& f : n.faces) { std::array<int, 3> q; bool ok = true; for (int i = 0; i < 3; ++i) ok &= (q[i] = de(f.o[i])) >= 0; if (ok) M->faces.push_back(q); }
    for (auto& f : n.plis) {
        Montage::Pli q{}; bool ok = true; for (int i = 0; i < 4; ++i) { ok &= (q.p[i] = de(f.o[i])) >= 0; q.c[i] = f.c[i] / e; }
        if (ok) { q.repos = f.repos / e; q.souplesse = CHARNIERES / (f.raideur * e * e); q.frotte = FROISSE * .5f * (1 / std::fabs(q.c[2]) + 1 / std::fabs(q.c[3])); M->plis.push_back(q); }
    }
    };
    trame([&](int i) { return M->de[i]; });
    for (auto& [g, b] : M->blocs) trame([&, g = g, b = b](int i) { return n.prises[i].morceau == m_.grains[g].morceau ? M->de[b + rangDe[i]] : -1; });
    M->comme = M->de;
    for (auto& [g, b] : M->blocs) for (int k = b; k < nc && C[k].grain == g; ++k) if (M->de[k] < 0) { float d = 1e9f; for (int j = b; j < nc && C[j].grain == g; ++j) if (M->de[j] >= 0) if (const float q = (v(n.prises[C[j].prise].repos) - v(n.prises[C[k].prise].repos)).LengthSq(); q < d) { d = q; M->comme[k] = M->de[j]; } }
    // Un bout de toile sans plus rien qui le tienne suit le corps qui l'emporte, par son milieu.
    std::vector<int> ilot(P.size()); std::iota(ilot.begin(), ilot.end(), 0); auto tete = [&](int i) { while (ilot[i] != i) i = ilot[i] = ilot[ilot[i]]; return i; };
    for (auto& f : M->fils) ilot[tete(f.a)] = tete(f.b);
    { std::map<int, std::pair<Vec3, int>> c; std::map<int, bool> tenu; for (size_t i = 0; i < P.size(); ++i) { auto& q = c[tete(int(i))]; q.first = (q.second ? q.first : Vec3::sZero()) + P[i].repos; ++q.second; tenu[tete(int(i))] |= P[i].tenu; }
      for (auto& [k, q] : c) if (!tenu[k]) { int m = -1; float d = 1e9f; for (size_t i = 0; i < P.size(); ++i) if (tete(int(i)) == k) if (float l = (P[i].repos - q.first / float(q.second)).LengthSq(); l < d) { d = l; m = int(i); } auto& p = P[m]; p.tenu = true; if ((p.seul = !x[m].IsNaN())) { auto& bi = m_.monde.GetBodyInterfaceNoLock(); const BodyID b = m_.corps[corps(p.grain)]; p.place = bi.GetRotation(b).Conjugated() * (x[m] - Vec3(bi.GetPosition(b))); } } }
    for (auto& p : P) p.w = p.tenu ? 0 : 1 / p.m;
    for (auto& q : M->plis) { q.inv = 0; for (int i = 0; i < 4; ++i) q.inv += q.c[i] * q.c[i] * P[q.p[i]].w; }
    // La longueur de toile jusqu'à ce qui la tient : elle ne la dépasse jamais.
    std::vector<std::vector<std::pair<int, float>>> pres(P.size()); for (auto& f : M->fils) { pres[f.a].push_back({f.b, f.l}); pres[f.b].push_back({f.a, f.l}); }
    using E = std::pair<float, int>; std::priority_queue<E, std::vector<E>, std::greater<E>> file; std::vector<float> d(P.size(), 1e9f);
    for (size_t i = 0; i < P.size(); ++i) if (P[i].tenu) { d[i] = 0; P[i].ancre = int(i); file.push({0, int(i)}); }
    while (!file.empty()) { auto [l, i] = file.top(); file.pop(); if (l > d[i]) continue; for (auto& [j, u] : pres[i]) if (l + u < d[j]) { d[j] = l + u; P[j].ancre = P[i].ancre; file.push({d[j], j}); } }
    for (size_t i = 0; i < P.size(); ++i) P[i].corde = d[i] * CORDE;
    // why: du point d'attache vers le bas, une passe porte la tension d'un bout à l'autre
    std::stable_sort(M->fils.begin(), M->fils.end(), [&](auto& a, auto& b) { return std::min(d[a.a], d[a.b]) < std::min(d[b.a], d[b.b]); });
    std::vector<Vec3> rep, N; for (auto& p : P) rep.push_back(p.repos); M->normales(rep, N); M->adoucir(N);
    for (size_t i = 0; i < P.size(); ++i) {
        // Le fil le plus long qui passe par lui : de son voisin à celui d'en face.
        float s = -1; auto& l = pres[i];
        for (auto& [a, u] : l) for (auto& [b, w] : l) if (a <= b) if (float k = (rep[a] - (a == b ? rep[i] : rep[b])).LengthSq(); k > s) { s = k; P[i].fil0 = a; P[i].fil1 = a == b ? int(i) : b; }
        P[i].forme = s > 0 ? repere(N[i], rep[P[i].fil0] - rep[P[i].fil1]) : Quat::sIdentity();
    }
    T.m = M; T.x = x; T.v = v0; T.abri = abri; T.x0 = x; T.contacts.assign(P.size(), {}); T.glisse.assign(P.size(), 0); T.bat.assign(P.size(), 0); T.tire.assign(P.size(), 0); T.tics = 0; T.pose = T.fige = 0; T.dort = false;
}

// Une prise tenue suit ce qui la porte : la peau tant que son morceau est sur le corps, son propre bout ensuite.
Pose Tissu::appui(const Toile& T, int prise, const std::vector<Pose>& segments, const std::vector<Pliure>& plis, Vec3 repos, const Pose& corps, bool porte) const {
    auto& p = T.n->prises[prise];
    if (porte && p.appui.souple()) {
        V3 q = v(repos / T.e); const V3 q0 = q; Pose r = plier(p.appui, q, segments, plis); const V3 d = tourner(r, {q[0]-q0[0], q[1]-q0[1], q[2]-q0[2]});
        for (int k = 0; k < 3; ++k) r.p[k] = (r.p[k] + d[k]) * T.e;
        return r;
    }
    return corps;
}
// De quel côté de chacune des coupes dont il vient tombe ce point du patron.
bool Tissu::duCote(int g, Vec3 p) const {
    for (; m_.grains[g].parent >= 0; g = m_.grains[g].parent) { auto& c = m_.grains[g].coupe; if ((v(c.n).Dot(p) - c.d) * c.cote < 0) return false; }
    return true;
}

void Tissu::placer(Toile& T, bool neuf) {
    auto& bi = m_.monde.GetBodyInterfaceNoLock(); auto& ex = m_.exemplaires[T.ex];
    auto lieu = [&](int g) { const BodyID b = m_.corps[corps(g)]; return pose(Vec3(bi.GetPosition(b)), bi.GetRotation(b)); };
    T.segments.resize(T.n->segments); for (int i = 0; i < T.n->segments; ++i) { T.segments[i] = corps(ex.premierGrain + i) >= 0 ? lieu(ex.premierGrain + i) : Pose{}; for (auto& f : T.segments[i].p) f /= T.e; }
    auto& P = T.m->points; const auto plis = ex.actif->peau->pliures(T.segments);
    for (size_t i = 0; i < P.size(); ++i) if (P[i].tenu || neuf || T.x[i].IsNaN()) {
        const int g = P[i].grain; T.x[i] = P[i].seul && !neuf ? porter(lieu(g), P[i].place) : porter(appui(T, P[i].prise, T.segments, plis, P[i].repos, lieu(g), porteParCorps(m_, g, corps(g))), P[i].repos);
        if (!neuf) T.x[i].SetY(std::max(T.x[i].GetY(), std::min(T.x0[i].GetY(), RAYON)));  // un habit couché sous le corps s'écrase, il n'entre pas dans le sol
        if (neuf) { T.x0[i] = T.x[i]; T.v[i] = Vec3::sZero(); }
    }
}

// Ce qui est autour : les coques du même objet, et celles de tout corps qui passe à portée.
void Tissu::entourer(Toile& T, bool vent) {
    auto& ex = m_.exemplaires[T.ex]; auto& P = T.m->points; auto& verrou = m_.monde.GetBodyLockInterfaceNoLock();
    auto anciennes = std::move(T.places); T.places.clear(); T.coques.clear(); T.boites.clear(); T.voisins.clear(); T.debut.assign(P.size() + 1, 0);
    AABox zone; float vite = 0; for (size_t i = 0; i < P.size(); ++i) { zone.Encapsulate(T.x[i]); if (!T.dit) vite = std::max(vite, T.v[i].LengthSq()); }
    // why: douze hommes assis dans un camion à neuf mètres par seconde cherchaient à un demi-mètre autour de chaque pli tout ce qui, en fait, roulait avec eux : le quart du calcul d'avant la bataille.
    if (T.dit) { Vec3 m = Vec3::sZero(); for (auto& u : T.v) m += u; m /= float(std::max<size_t>(1, P.size())); for (auto& u : T.v) vite = std::max(vite, (u - m).LengthSq()); }  // dans un niveau dit, seulement ce qu'elle bouge par rapport à celui qui la porte
    const float marge = AUTOUR + std::min(T.loin ? .25f : .5f, std::sqrt(vite) * float(REVOIR * TIC)); zone.ExpandBy(Vec3::sReplicate(marge));
    AllHitCollisionCollector<CollideShapeBodyCollector> l; m_.monde.GetBroadPhaseQuery().CollideAABox(zone, l);
    std::vector<int> qui; for (auto& id : l.mHits) if (auto* b = verrou.TryGetBody(id); !b || b->IsStatic()) id = BodyID();
    std::sort(l.mHits.begin(), l.mHits.end()); if (!l.mHits.empty()) for (size_t c = 0; c < m_.corps.size(); ++c) if (!m_.corps[c].IsInvalid() && std::binary_search(l.mHits.begin(), l.mHits.end(), m_.corps[c])) qui.push_back(int(c));
    T.boites.reserve(256);
    for (int c : qui) {
        if (T.evite.count(c)) continue;
        const Body& b = *verrou.TryGetBody(m_.corps[c]); const Mat44 M = b.GetWorldTransform().ToMat44(); const int place = int(T.places.size());
        auto k = std::find_if(anciennes.begin(), anciennes.end(), [&](auto& p) { return p.id == b.GetID(); });
        T.places.push_back({b.GetID(), k == anciennes.end() ? M : k->avant, M});
        const AABox dans = zone.Transformed(M.InversedRotationTranslation());
        for (int g : m_.membres[c]) {
            auto& G = m_.grains[g]; auto& x = m_.exemplaires[G.exemplaire]; if (x.actif->nappe && x.actif->nappe->genre[G.morceau]) continue;  // toile contre toile : ignoré
            Vec3 o; const Shape* f = coque_(g, o); const float mu = std::sqrt(x.actif->matieres[G.matiere].frottement * .5f);
            auto une = [&](const Shape* s, Vec3Arg centre) {
                Coque_ q{nullptr, 0, centre, s->GetLocalBounds(), place, g, mu, s, G.segment()}; AABox b = q.boite; b.Translate(centre); if (!b.Overlaps(dans)) return;
                if (auto* h = Coque::de(s)) { q.plans = h->GetPlanes().data(); q.n = int(h->GetPlanes().size()); }
                else {
                    if (T.boites.size() == T.boites.capacity()) return;
                    auto& p = T.boites.emplace_back(); for (int i = 0; i < 6; ++i) { Vec3 a = Vec3::sZero(); a.SetComponent(i / 2, i & 1 ? 1.f : -1.f); p[i] = Plane(a, -(i & 1 ? q.boite.mMax[i / 2] : -q.boite.mMin[i / 2])); }
                    q.plans = p.data(); q.n = 6;
                }
                T.coques.push_back(q);
            };
            if (f->GetSubType() == EShapeSubType::StaticCompound) { auto* k = static_cast<const StaticCompoundShape*>(f); for (auto& s : k->GetSubShapes()) une(s.mShape, o + s.GetPositionCOM()); } else une(f, o);
        }
    }
    std::vector<Mat44> inv; for (auto& p : T.places) inv.push_back(p.apres.InversedRotationTranslation());
    const bool ici = T.n->segments > 0; const Vec3 u0 = vent && !P.empty() ? v(vent_(v(zone.GetCenter()), T.t)) : Vec3::sZero();
    // why: chaque point mesurait sa distance à chaque coque alentour ; près d'un camion soufflé, une toile en faisait cent mille à la fois, le sixième du calcul. Une coque écarte d'abord, seize à la fois, ceux que sa boîte droite, un peu grossie, ne contient pas ; seuls les autres se mesurent.
    static constexpr float SUR = 1e-3f;  // m, plus que tous les arrondis
    static constexpr size_t LOT = 16; struct Paquet { alignas(32) float x[3][LOT]; int i[LOT]; AABox boite; };
    static thread_local std::vector<Paquet> paquets; static thread_local std::vector<std::pair<int, int>> pres; static thread_local std::vector<int> rang; paquets.clear(); pres.clear(); size_t libres = 0;
    for (size_t i = 0; i < P.size(); ++i) if (!P[i].tenu) {
        const size_t k = libres++ % LOT; if (!k) { auto& p = paquets.emplace_back(); for (auto& x : p.x) std::fill(x, x + LOT, 1e30f); p.boite = AABox(); }
        auto& p = paquets.back(); for (int j = 0; j < 3; ++j) p.x[j][k] = T.x[i][j]; p.i[k] = int(i); if (T.x[i].IsNaN()) p.boite = AABox(Vec3::sReplicate(-1e29f), Vec3::sReplicate(1e29f)); else p.boite.Encapsulate(T.x[i]);  // une prise revenue n'a pas encore de place : elle garde toutes les coques
    }
    for (size_t c = 0; c < T.coques.size(); ++c) {
        auto& q = T.coques[c]; AABox b = q.boite; b.Translate(q.centre); b = b.Transformed(T.places[q.corps].apres); b.ExpandBy(Vec3::sReplicate(marge + SUR));
        const float bas[3] = {b.mMin.GetX(), b.mMin.GetY(), b.mMin.GetZ()}, haut[3] = {b.mMax.GetX(), b.mMax.GetY(), b.mMax.GetZ()};
        for (auto& p : paquets) if (p.boite.Overlaps(b)) {
            int dans[LOT]; for (size_t k = 0; k < LOT; ++k) dans[k] = !(p.x[0][k] < bas[0]) & !(p.x[0][k] > haut[0]) & !(p.x[1][k] < bas[1]) & !(p.x[1][k] > haut[1]) & !(p.x[2][k] < bas[2]) & !(p.x[2][k] > haut[2]);
            for (size_t k = 0; k < LOT; ++k) if (dans[k]) { const Vec3 a = inv[q.corps] * T.x[p.i[k]] - q.centre; if (!(q.boite.GetSqDistanceTo(a) > marge * marge)) pres.push_back({p.i[k], int(c)}); }
        }
    }
    rang.assign(P.size() + 1, 0); for (auto& [i, c] : pres) ++rang[i + 1];
    for (size_t i = 0; i < P.size(); ++i) rang[i + 1] += rang[i];
    static thread_local std::vector<int> leurs; leurs.resize(pres.size()); { auto ou = rang; for (auto& [i, c] : pres) leurs[ou[i]++] = c; }  // par point, puis dans l'ordre des coques
    struct Boule { int c; Vec3 o; float r; }; std::vector<Boule> os; if (ici) for (size_t c = 0; c < T.coques.size(); ++c) if (auto& q = T.coques[c]; q.segment) os.push_back({int(c), T.places[q.corps].apres * (q.boite.GetCenter() + q.centre), q.boite.GetExtent().Length() + SUR});
    for (size_t i = 0; i < P.size(); ++i) {
        T.debut[i] = int(T.voisins.size()); if (P[i].tenu) continue;
        for (int k = rang[i]; k < rang[i + 1]; ++k) {
            const int c = leurs[k]; auto& q = T.coques[c];
            float r = RAYON; if (m_.grains[q.grain].exemplaire == T.ex) { int g = q.grain; while (m_.grains[g].parent >= 0) g = m_.grains[g].parent; for (auto& [m, d] : T.retraits[P[i].prise]) if (m == g - ex.premierGrain) r = std::min(r, d); }
            T.voisins.push_back({c, r});
        }
        // À l'abri du corps, l'air va avec lui.
        float couvert = 0; const Vec3 va = P[i].ancre >= 0 ? T.v[P[i].ancre] : Vec3::sZero(), rel = u0 - va;
        if (const float s = rel.Length(); ici && s > .3f) {
            const Vec3 d = rel * (-.6f / s);
            for (auto& b : os) { const Vec3 e = b.o - (T.x[i] + d * .03f); if ((e - d * std::clamp(e.Dot(d) / .36f, 0.f, 1.f)).LengthSq() > b.r * b.r) continue; auto& q = T.coques[b.c]; RayCastResult r; const Mat44& m = inv[q.corps]; const Vec3 o = m * (T.x[i] + d * .03f) - q.centre, l = m.Multiply3x3(d); if (RayAABox(o, RayInvDirection(l), q.boite.mMin, q.boite.mMax) < 1 && q.forme->CastRay(RayCast{o, l}, SubShapeIDCreator(), r)) { couvert = std::max(couvert, 1 - .5f * r.mFraction); } }
        }
        T.abri[i] += .4f * (couvert - T.abri[i]);
    }
    T.debut[P.size()] = int(T.voisins.size());
}

// Le chemin d'un point pendant ce tic, dans le repère de chaque coque qu'il pourrait toucher : la face par où il entre l'arrête, même s'il a tout traversé.
void Tissu::toucher(Toile& T, size_t i, bool fin, float h) {
    auto& C = T.contacts[i]; const auto avant = C; C[0].pris = C[1].pris = false;
    const bool pince = toucher(T, i, C[0], h) && toucher(T, i, C[1], h);
    // Pincée entre deux coques, elle ne va ni d'un côté ni de l'autre : elle suit celle qui la tient.
    if (pince && C[0].n.Dot(C[1].n) < -.2f) { T.x[i] = T.x0[i] + .5f * (C[0].v + C[1].v); C[0].pris = C[1].pris = false; return; }
    // Coulomb, sur le glissement de tout ce tic et l'appui qu'il a fallu.
    if (fin) for (auto& l : {avant, C}) for (auto& c : l) if (c.pris) { Vec3 g = T.x[i] - T.x0[i] - c.v; g -= c.n * g.Dot(c.n); if (const float s = g.Length(); s > 0) T.x[i] -= g * std::min(1.f, c.mu * c.appui / s); }
}
bool Tissu::toucher(Toile& T, size_t i, Contact& C, float h) {
    C.pris = false; const Vec3 x = T.x[i], a0 = T.x0[i]; float pire = 0;
    if (const float d = RAYON - x.GetY(); d > 0) { pire = d; C = {Vec3::sAxisY(), Vec3::sZero(), RAYON, .5f, true}; }
    int ici = -1; Vec3 b0 = Vec3::sZero(), a1 = Vec3::sZero();  // le point dans le repère du corps de la coque : le même pour toutes celles de ce corps, qui se suivent
    if (!T.glisse[i]) for (int k = T.debut[i]; k < T.debut[i + 1]; ++k) {
        auto& q = T.coques[T.voisins[k].coque]; auto& L = T.places[q.corps]; const float r = T.voisins[k].ecart;
        if (ici != q.corps) { ici = q.corps; b0 = L.apres.Multiply3x3Transposed(x - L.apres.GetTranslation()); a1 = L.avant.Multiply3x3Transposed(a0 - L.avant.GetTranslation()); }
        const Vec3 b = b0 - q.centre, a = a1 - q.centre;
        AABox chemin(Vec3::sMin(a, b), Vec3::sMax(a, b)); chemin.ExpandBy(Vec3::sReplicate(std::max(r, 0.f))); if (!chemin.Overlaps(q.boite)) continue;
        float entre = -1, sort = 1, haut = -1e9f; int par = -1, plus = -1; bool dehors = false;
        for (int j = 0; j < q.n; ++j) {
            const float d0 = q.plans[j].SignedDistance(a) - r, d1 = q.plans[j].SignedDistance(b) - r;
            if (d1 > haut) { haut = d1; plus = j; }
            if (d0 > 0) { if (d1 >= 0) { dehors = true; break; } const float u = d0 / (d0 - d1); if (u > entre) { entre = u; par = j; } }
            else if (d1 > 0) sort = std::min(sort, d0 / (d0 - d1));
        }
        if (dehors || (par >= 0 ? entre > sort : haut >= 0)) continue;
        const bool dedans = par < 0; if (dedans) par = plus;
        const Vec3 n = L.apres.Multiply3x3(q.plans[par].GetNormal()); float d = r - q.plans[par].SignedDistance(b);
        const Vec3 bouge = L.apres * (a + q.centre) - a0;  // où ce point de la coque a emmené la toile
        if (dedans) d = std::min(d, std::max(0.f, bouge.Dot(n)) + std::max(0.f, q.plans[par].SignedDistance(a) - q.plans[par].SignedDistance(b)) + SORTIE * h);  // jamais plus profond qu'elle n'était
        if (d > pire) { pire = d; C = {n, bouge, n.Dot(x) + d, q.mu, true}; }
    }
    if (!C.pris) return false;
    T.x[i] += C.n * pire; C.appui = pire;
    return true;
}

void Tissu::tic(Toile& T, float h, double t, bool vent) {
    // why: chercher ce qui est autour d'elle faisait le tiers du calcul d'un champ de bataille où personne n'était encore tombé. De loin, elle cherche deux à trois fois moins souvent : son corps, qu'elle suit, reste le même.
    if (T.tics++ % (T.loin == 8 ? 3 : T.loin ? 4 : lent ? REVOIR / 2 : REVOIR) == 0) entourer(T, vent);
    auto& bi = m_.monde.GetBodyInterfaceNoLock(); auto& M = *T.m; auto& P = M.points; const size_t n = P.size();
    for (auto& p : T.places) p.apres = bi.GetWorldTransform(p.id).ToMat44();
    T.x0 = T.x; placer(T, false);
    M.normales(T.x0, T.N);
    const Vec3 g = m_.monde.GetGravity(); Vec3 u = Vec3::sZero(); 
    for (size_t i = 0; i < n; ++i) {
        auto& p = P[i]; if (p.tenu) { T.v[i] = (T.x[i] - T.x0[i]) / h; continue; }
        Vec3 V = T.v[i] + g * h;
        if (vent) u = v(vent_(v(T.x[i]), t));
        const Vec3 air = u + (T.v[p.ancre >= 0 ? p.ancre : i] - u) * T.abri[i];
        if (const float A = T.N[i].Length(); A > 1e-9f) {
            const Vec3 rel = air - V, N = T.N[i] / A, rn = N * rel.Dot(N); const float k = .5f * AIR * (rel.Length() + REMOUS) * A * p.w * h, kn = k * FACE, kt = k * FROLE;
            V += rn * (kn / (1 + kn)) + (rel - rn) * (kt / (1 + kt));  // implicite : l'air freine, il ne renverse jamais
        }
        if (p.ancre >= 0) { const Vec3 r = V - g * h - T.v[p.ancre]; if (const float s = r.Length(); s > 0) V -= r * std::min(1.f, FROTTE * (1 + T.calme / VIEILLIT) * h / s + std::clamp(2 * (T.calme - COULE_DES), 0.f, 1.f) * COULE * h); }
        T.x[i] = T.x0[i] + V * h;
    }
    for (size_t i = 0; i < n; ++i) if (!P[i].tenu) toucher(T, i, false, h);
    const float hh = 1 / (h * h);
    float tire = 0;
    for (int k = 0; k < TOURS || (k < TOURS_MAX && tire > TIRE); ++k) {
        tire = 0;
        for (auto& q : M.plis) {
            Vec3 C = Vec3::sZero(), D = Vec3::sZero(); for (int i = 0; i < 4; ++i) { C += T.x[q.p[i]] * q.c[i]; D += (T.x[q.p[i]] - T.x0[q.p[i]]) * q.c[i]; }
            if (q.inv <= 0) continue;
            Vec3 s = Vec3::sZero(); const float l = C.Length(), d = D.Length();
            if (d > 1e-9f) s -= D * std::min(1 / q.inv, q.frotte * h * h / (TOURS * q.souplesse * d));  // les fils frottent l'un sur l'autre : le pli se fait et se défait en perdant
            if (l > 1e-6f) s -= C * ((l - q.repos) / (l * (q.inv + q.souplesse * hh * TOURS)));
            for (int i = 0; i < 4; ++i) T.x[q.p[i]] += s * (q.c[i] * P[q.p[i]].w);
        }
        for (auto& f : M.fils) {
            const float wa = P[f.a].w, wb = P[f.b].w; if (wa + wb <= 0) continue;
            const Vec3 d = T.x[f.b] - T.x[f.a]; const float l = d.Length(); if (l < 1e-7f) continue;
            tire = std::max(tire, l / f.l - 1);
            float s = (l - f.l) * (l < f.l ? MOU : 1.f);
            if (l < f.l) { const float bouge = (d - (T.x0[f.b] - T.x0[f.a])).Dot(d) / l, tient = BIAIS * f.l * h * h * (wa + wb) / TOURS; s += std::clamp(bouge, -tient, tient); }
            const Vec3 c = d * (s / (l * (wa + wb))); T.x[f.a] += c * wa; T.x[f.b] -= c * wb;
        }
        for (size_t i = 0; i < n; ++i) if (!P[i].tenu) {
            if (P[i].ancre >= 0) { const Vec3 d = T.x[i] - T.x[P[i].ancre]; const float l = d.LengthSq(); if (l > P[i].corde * P[i].corde) T.x[i] = T.x[P[i].ancre] + d * (P[i].corde / std::sqrt(l)); }
            for (auto& C : T.contacts[i]) if (C.pris) if (const float d = C.c - C.n.Dot(T.x[i]); d > 0) { T.x[i] += C.n * d; C.appui += d; }
        }
    }
    const float rampe = std::min(TIENT_MAX, TIENT * std::max(0.f, T.calme - TIENT_DES)) * h;
    for (size_t i = 0; i < n; ++i) if (!P[i].tenu) { toucher(T, i, true, h); T.x[i].SetY(std::max(T.x[i].GetY(), std::min(T.x0[i].GetY(), RAYON))); if (rampe > 0) { const Vec3 d = T.x[i] - T.x0[i]; const float l = d.Length(); T.x[i] = l > rampe ? T.x[i] - d * (rampe / l) : T.x0[i]; } T.v[i] = (T.x[i] - T.x0[i]) / h; }  // pincée au sol, elle n'y entre pas
    std::fill(T.tire.begin(), T.tire.end(), 0.f);
    for (auto& f : M.fils) { const float s = (T.x[f.b] - T.x[f.a]).Length() / f.l - 1; T.tire[f.a] = std::max(T.tire[f.a], s); T.tire[f.b] = std::max(T.tire[f.b], s); }
    // Autour d'elle plus rien ne bouge : ce qui s'est dégagé le reste jusqu'à ce qu'on la secoue. Sinon la coque le reprend, le fil l'en tire, sans fin.
    const float reprise = T.calme > VIEILLIT ? -1 : DEGAGE;
    for (size_t i = 0; i < n; ++i) { const bool avant = T.glisse[i]; if (T.calme <= 0) T.bat[i] = 0; T.glisse[i] = T.tire[i] > (avant ? T.bat[i] >= BAT ? -1 : reprise : ACCROC); if (T.glisse[i] && !avant && T.calme > 0) ++T.bat[i]; }
    for (auto& p : T.places) p.avant = p.apres;
    auto tenir = [&](std::vector<Vec3>& lieux, float& pose, float ecart) {
        pose += h; if (lieux.size() != n) { lieux = T.x; pose = 0; }
        for (size_t i = 0; i < n; ++i) if ((T.x[i] - lieux[i]).LengthSq() > ecart * ecart) { lieux = T.x; pose = 0; break; }
    };
    tenir(T.lieux, T.pose, TREMBLE * (1 + LASSE * std::max(0.f, T.calme - 1))); tenir(T.fins, T.fige, VU);
}

bool Tissu::eveille(const Toile& T) const {
    auto& verrou = m_.monde.GetBodyLockInterfaceNoLock();
    auto bouge = [&](BodyID id) { auto* b = verrou.TryGetBody(id); return b && (b->IsActive() || (foule && b->IsKinematic())) && b->GetLinearVelocity().LengthSq() + b->GetAngularVelocity().LengthSq() > CALME * CALME; };
    for (auto& p : T.m->points) if (p.tenu && bouge(m_.corps[corps(p.grain)])) return true;
    for (int i = 0; i < T.n->segments; ++i) if (int c = corps(m_.exemplaires[T.ex].premierGrain + i); c >= 0 && bouge(m_.corps[c])) return true;
    AABox zone; for (auto& x : T.x) zone.Encapsulate(x); zone.ExpandBy(Vec3::sReplicate(AUTOUR));
    AllHitCollisionCollector<CollideShapeBodyCollector> l; m_.monde.GetBroadPhaseQuery().CollideAABox(zone, l);
    for (auto& id : l.mHits) if (bouge(id)) return true;
    return false;
}

void Tissu::ajouter(int e, double t) {
    auto& X = m_.exemplaires[e]; if (!X.actif->nappe) return;
    Toile& T = toiles_[e]; T.ex = e; T.n = X.actif->nappe.get(); T.e = X.echelle; T.t = t;
    float loin = 1; for (auto& p : T.n->prises) loin = std::max(loin, v(p.repos).Length() * T.e); T.unite = 1.5f * (loin + 1) / 32767;
    T.retraits.resize(T.n->prises.size());
    for (size_t m = 0; m < X.actif->morceaux.size(); ++m) if (!T.n->genre[m]) {
        Vec3 o; const Shape* f = coque_(X.premierGrain + int(m), o);
        auto une = [&](const Shape* s, Vec3Arg c) {
            auto* h = Coque::de(s); AABox b = s->GetLocalBounds(); b.ExpandBy(Vec3::sReplicate(RAYON));
            for (size_t i = 0; i < T.n->prises.size(); ++i) { const Vec3 a = v(T.n->prises[i].repos) * T.e - c; if (!b.Contains(a)) continue; float d = -1e9f; if (h) for (auto& p : h->GetPlanes()) d = std::max(d, p.SignedDistance(a)); else d = -(Vec3(b.GetExtent()) - (a - b.GetCenter()).Abs()).ReduceMin() + RAYON;
                if (T.n->prises[i].etat & 2) d += 2 * RAYON;  // tendue sur ce qui la porte, elle garde son air : l'arête ne perce pas entre deux points
                if (d < RAYON) T.retraits[i].push_back({int(m), d}); }
        };
        if (f->GetSubType() == EShapeSubType::StaticCompound) { auto* k = static_cast<const StaticCompoundShape*>(f); for (auto& s : k->GetSubShapes()) une(s.mShape, o + s.GetPositionCOM()); } else une(f, o);
    }
    refaire(T); placer(T, true);
    // Debout, un membre peut se trouver là où la fiche a dessiné la toile : elle pend d'abord sans lui, puis il reprend sa place. Sinon elle resterait accrochée de part et d'autre.
    entourer(T, false);
    for (auto& q : T.coques) if (q.segment) {
        const Mat44 m = T.places[q.corps].apres.InversedRotationTranslation(); auto& P = T.m->points;
        auto dedans = [&](Vec3Arg a, Vec3Arg b) { float u = 0, w = 1; for (int j = 0; j < q.n; ++j) { const float x = q.plans[j].SignedDistance(a), y = q.plans[j].SignedDistance(b); if (x > 0 && y > 0) return 0.f; if (x > 0) u = std::max(u, x / (x - y)); else if (y > 0) w = std::min(w, x / (x - y)); } return std::max(0.f, w - u) * (b - a).Length(); };
        for (auto& f : T.m->fils) if (dedans(m * T.x[f.a] - q.centre, m * T.x[f.b] - q.centre) > 3 * RAYON && dedans(P[f.a].repos - q.centre, P[f.b].repos - q.centre) < RAYON) { T.evite.insert(corps(q.grain)); break; }
    }
    if (!T.evite.empty()) { for (double u = 0; u < RIDEAU / 2 && T.pose < POSEE; u += TIC) { tic(T, float(TIC), t, false); for (auto& q : T.v) q *= .97f; } T.evite.clear(); T.tics = 0; T.pose = T.fige = 0; for (auto& q : T.v) q = Vec3::sZero(); }
    // Couché, il ramène contre lui ce qui déborde, puis la toile se pose : un pan resté plus loin dans l'herbe paraît décroché.
    if (T.n->segments > THORAX) if (const Vec3 a = porter(T.segments[0], v(X.actif->morceaux[0].centre)) * T.e, l = porter(T.segments[THORAX], v(X.actif->morceaux[THORAX].centre)) * T.e - a; l.GetY() < .5f * l.Length()) {
        const Vec3 c = Vec3(-l.GetZ(), 0, l.GetX()).NormalizedOr(Vec3::sAxisZ());
        bool deborde = false; for (size_t i = 0; i < T.x.size(); ++i) deborde |= !T.m->points[i].tenu && std::abs((T.x[i] - a).Dot(c)) > DEBORDE * T.e;
        for (double u = 0; deborde && u < RANGE; u += TIC) {
            for (size_t i = 0; i < T.x.size(); ++i) if (!T.m->points[i].tenu) if (const float d = (T.x[i] - a).Dot(c), trop = std::abs(d) - FLANC * T.e; trop > 0) T.x[i] -= c * std::copysign(std::min(trop, RAMENE * float(TIC)), d);
            tic(T, float(TIC), t, false); for (auto& q : T.v) q *= .97f;
        }
        if (deborde) T.pose = T.fige = 0;
    }
    for (double u = 0; u < RIDEAU && T.pose < POSEE; u += TIC) { tic(T, float(TIC), t, false); for (auto& q : T.v) q *= .97f; }  // elle se range sans se balancer
    T.dort = T.pose >= POSEE; T.epoque = 0; T.pose = T.fige = 0; for (auto& q : T.v) q = Vec3::sZero();
    noter(T, t);
}

// Une toile ne lit que les corps, jamais une autre toile : `chacune` les fait avancer sur plusieurs cœurs, et le résultat est le même au bit près.
void Tissu::avancer(double t, size_t epoque, bool vent) {
    auto debut = std::chrono::steady_clock::now(); std::vector<Toile*> dues;
    for (auto& [e, T] : toiles_) {
        if (T.epoque != epoque) { const bool neuf = T.epoque == 0; T.epoque = epoque;
            // why: chaque sac crevé, chaque éclat de caisse faisait refaire les habits de tous les soldats du niveau : le dixième du calcul autour d'une explosion, pour des toiles à qui rien n'était arrivé.
            const uint64_t e = foule && !neuf ? etat(T) : 0;
            if (e && e == T.etat) { T.contacts.assign(T.x.size(), {}); T.tics = 0; }
            else if (!neuf) refaire(T);
            T.etat = e;
        }
        { const float d = foule && !T.x.empty() ? (T.x[0] - oeil).Length() * (serre > 1 ? 4 : serre ? 2 : 1) : 0; T.loin = d > 2 * LOIN ? 8 : d > LOIN ? 4 : 0; T.dit = foule; } if (t - T.t < (T.loin ? T.loin : lent ? 2 : 1) * TIC - 1e-7) continue;
        if (T.m->points.empty()) { T.t = t; continue; }
        dues.push_back(&T);
    }
    if (dues.empty()) return;
    std::atomic<bool> fait = false;
    auto une = [&](size_t k) {
        Toile& T = *dues[k]; const bool leve = vent || eveille(T);
        if (T.dort && !leve) { T.t = t; return; }
        if (T.dort) { T.dort = false; T.tics = 0; T.t = t - TIC; }
        T.calme = leve ? 0 : T.calme + float(t - T.t);
        const int n = T.loin ? 1 : std::max(1, int(std::lround((t - T.t) / TIC * .7))); const float h = float((t - T.t) / n);
        for (int i = 0; i < n; ++i) tic(T, h, T.t + (i + 1) * h, vent);
        T.t = t; fait = true;
        if (!leve && (T.pose >= POSEE || T.fige >= FIGEE)) { T.dort = true; for (auto& q : T.v) q = Vec3::sZero(); }
        noter(T, t);
    };
    if (ms > SEULE && dues.size() > 1) chacune<1, 2>(dues.size(), une); else for (size_t k = 0; k < dues.size(); ++k) une(k);
    if (fait) ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - debut).count();
}
bool Tissu::calme(bool vent) const { for (auto& [e, T] : toiles_) if (!T.m->points.empty() && (vent || !T.dort)) return false; return true; }

// MARK: le film
void Tissu::noter(Toile& T, double t) {
    auto& bi = m_.monde.GetBodyInterfaceNoLock(); Vue q{t, T.m, {}}; q.p.resize(T.x.size()); for (auto& [g, c] : T.milieux) c = {};
    for (size_t i = 0; i < T.x.size(); ++i) {
        const BodyID b = m_.corps[corps(T.m->points[i].grain)]; const Vec3 l = bi.GetRotation(b).Conjugated() * (T.x[i] - Vec3(bi.GetPosition(b)));
        for (int k = 0; k < 3; ++k) q.p[i][k] = int16_t(std::lround(std::clamp(l[k] / T.unite, -32767.f, 32767.f)));
        auto& c = T.milieux[T.m->points[i].grain]; c.first += l; ++c.second;
    }
    T.film.push_back(std::move(q));
}
void Tissu::oublier(double avant) {
    for (auto& [e, T] : toiles_) { size_t k = 0; while (k + 2 < T.film.size() && T.film[k + 2].t <= avant) ++k; T.film.erase(T.film.begin(), T.film.begin() + k); }
}
size_t Tissu::octets() const { size_t n = 0; for (auto& [e, T] : toiles_) for (auto& q : T.film) n += sizeof(Vue) + q.p.size() * 6; return n; }

// why: la vue a un tic de retard sur la toile, dans le repère de ce qui la porte ; l'image d'après existe donc toujours, et le direct, le ralenti et le retour montrent la même chose
void Tissu::os(int e, double t, const std::function<Pose(int)>& corps, const std::function<bool(int)>& porte, std::vector<Pose>& os) const {
    auto it = toiles_.find(e); if (it == toiles_.end() || it->second.film.empty()) return;
    auto& T = it->second; const auto& F = T.film; size_t k = std::upper_bound(F.begin(), F.end(), t + 1e-9, [](double x, auto& q) { return x < q.t; }) - F.begin(); k = k ? k - 1 : 0;
    const Vue &B = F[k], *A = k && F[k - 1].m == B.m ? &F[k - 1] : nullptr; const auto& P = B.m->points;
    const float u = A ? float(std::clamp((t - B.t) / std::min(B.t - A->t, (foule ? 8.5 : 1.5) * TIC), 0., 1.)) : 1;
    const std::vector<Pose> segments(os.begin(), os.begin() + T.n->segments); const auto plis = m_.exemplaires[T.ex].actif->peau->pliures(segments);
    std::map<int, Pose> lieux; std::vector<Vec3> x(P.size()), N; std::vector<const Pose*> de(P.size());
    for (size_t i = 0; i < P.size(); ++i) {
        auto [q, neuf] = lieux.try_emplace(P[i].grain); if (neuf) q->second = corps(P[i].grain); de[i] = &q->second;
        auto lu = [&](const Vue& f) { return Vec3(f.p[i][0], f.p[i][1], f.p[i][2]) * T.unite; };
        Vec3 l = lu(B); if (A) { const Vec3 a = lu(*A); l = a + (l - a) * u; } x[i] = porter(q->second, l);
    }
    B.m->normales(x, N); B.m->adoucir(N); std::vector<Pose> r(P.size());
    for (size_t i = 0; i < P.size(); ++i) {
        auto& p = P[i]; const Quat q = p.fil0 < 0 ? tour(*de[i]) : (repere(N[i], x[p.fil0] - x[p.fil1]) * p.forme.Conjugated()).Normalized();
        r[i] = pose((x[i] - q * p.repos) / T.e, q);
        if (p.tenu && !p.seul && (T.n->prises[p.prise].etat & 1)) { r[i] = appui(T, p.prise, segments, plis, p.repos, *de[i], porte(p.grain)); r[i].p[1] += std::max(0.f, x[i].GetY() - porter(r[i], p.repos).GetY()); for (auto& f : r[i].p) f /= T.e; }
    }
    for (int i : B.m->comme) os.push_back(i < 0 ? Pose{} : r[i]);
}
int Tissu::bloc(int g, double t) const {
    auto it = toiles_.find(m_.grains[g].exemplaire); if (it == toiles_.end() || it->second.film.empty()) return -1;
    const auto& F = it->second.film; size_t k = std::upper_bound(F.begin(), F.end(), t + 1e-9, [](double x, auto& q) { return x < q.t; }) - F.begin();
    const auto& B = F[k ? k - 1 : 0].m->blocs; auto b = B.find(g); return b == B.end() ? -1 : it->second.n->premier + b->second;
}
void Tissu::trancher(double t) {
    for (auto& [e, T] : toiles_) {
        bool neuf = false; for (size_t g = m_.exemplaires[e].premierGrain + T.n->genre.size(); g < m_.grains.size() && !neuf; ++g) neuf = m_.grains[g].exemplaire == e && m_.grains[g].parent >= 0 && corps(int(g)) >= 0 && T.n->genre[m_.grains[g].morceau] && !T.m->blocs.count(int(g));
        if (neuf) { refaire(T); placer(T, false); T.epoque = 0; noter(T, t); }
    }
}
bool Tissu::section(int g, Vec3 o, Vec3 n, Section& s) const {
    auto it = toiles_.find(m_.grains[g].exemplaire); if (it == toiles_.end()) return false;
    auto& T = it->second; auto& P = T.m->points; s = {}; Vec3 m = Vec3::sZero(), c = Vec3::sZero(); float surface = 0; int nb = 0; std::vector<Vec3> l;
    for (size_t i = 0; i < P.size(); ++i) if (P[i].grain == g) { s.centre += T.x[i]; ++nb; surface += T.n->prises[P[i].prise].aire * T.e * T.e; }
    if (!nb) return false; s.centre /= float(nb); s.surface = surface;
    for (auto& f : T.m->fils) if (P[f.a].grain == g && P[f.b].grain == g) {
        const float a = (T.x[f.a] - o).Dot(n), b = (T.x[f.b] - o).Dot(n); if ((a < 0) == (b < 0)) continue;
        const float u = a / (a - b); s.points.push_back(T.x[f.a] + (T.x[f.b] - T.x[f.a]) * u); l.push_back(P[f.a].repos + (P[f.b].repos - P[f.a].repos) * u); c += l.back();
        const Vec3 d = P[f.b].repos - P[f.a].repos; m += b > a ? d : -d;  // au patron, du côté où la lame laisse l'autre moitié
    }
    if (l.size() < 2) return false;
    c /= float(l.size()); Vec3 axe = Vec3::sZero(); for (auto& a : l) if (const Vec3 d = a - l[0]; d.LengthSq() > axe.LengthSq()) axe = d;
    axe = axe.NormalizedOr(Vec3::sZero()); const Vec3 q = m - axe * m.Dot(axe); if (q.LengthSq() < 1e-12f) return false;
    s.n = q.Normalized(); s.d = s.n.Dot(c); return true;
}
bool Tissu::milieu(int g, V3& p) const {
    auto it = toiles_.find(m_.grains[g].exemplaire); if (it == toiles_.end() || corps(g) < 0) return false;
    auto c = it->second.milieux.find(g); if (c == it->second.milieux.end() || !c->second.second) return false;
    p = v(c->second.first / float(c->second.second)); return true;
}
bool Tissu::boite(int e, V3& bas, V3& haut) const {
    auto it = toiles_.find(e); if (it == toiles_.end() || it->second.x.empty()) return false;
    AABox b; for (auto& x : it->second.x) b.Encapsulate(x); b.ExpandBy(Vec3::sReplicate(.05f)); bas = v(b.mMin); haut = v(b.mMax); return true;
}

// MARK: ce qui la secoue
void Tissu::emporter(int c, Vec3 p, Quat q) {
    for (auto& [e, T] : toiles_) {
        auto& P = T.m->points; bool touche = false;
        for (size_t i = 0; i < P.size(); ++i) if (corps(P[i].grain) == c) { T.x[i] = p + q * T.x[i]; T.v[i] = Vec3::sZero(); T.contacts[i] = {}; touche = true; }
        if (touche) { T.x0 = T.x; T.places.clear(); T.tics = 0; T.dort = false; T.pose = T.fige = 0; }
    }
}
void Tissu::frapper(int g, V3 p, V3 elan) {
    auto it = toiles_.find(m_.grains[g].exemplaire); if (it == toiles_.end()) return; auto& T = it->second; auto& P = T.m->points;
    std::vector<std::pair<size_t, float>> l; float s = 0;
    for (size_t i = 0; i < P.size(); ++i) if (!P[i].tenu && P[i].grain == g) { const float d = (T.x[i] - v(p)).Length(), k = std::max(0.f, 1 - d / .10f); if (k > 0) { l.push_back({i, k}); s += k; } }
    for (auto& [i, k] : l) { const Vec3 a = v(elan) * (k / s * P[i].w); T.v[i] += a * std::min(1.f, 60 / std::max(a.Length(), 1e-6f)); }
    if (!l.empty()) { T.dort = false; T.pose = T.fige = 0; }
}
void Tissu::souffler(V3 p, float r0, float r1, const std::function<float(float)>& poussee) {
    for (auto& [e, T] : toiles_) {
        auto& P = T.m->points; if (P.empty()) continue; T.m->normales(T.x, T.N);
        for (size_t i = 0; i < P.size(); ++i) if (!P[i].tenu) { const Vec3 d = T.x[i] - v(p); const float r = d.Length(); if (r < r0 || r >= r1 || r < 1e-3f) continue; const float k = poussee(r) * std::fabs(T.N[i].Dot(d / r)) * P[i].w * (1 - T.abri[i]); T.v[i] += d * (std::min(k, 60.f) / r); T.dort = false; T.pose = T.fige = 0; }
    }
}
double Tissu::vitesse(int* prise) const {
    double m = 0; for (auto& [k, T] : toiles_) for (size_t i = 0; i < T.v.size(); ++i) if (const double u = T.v[i].Length(); u > m && !T.m->points[i].tenu) { m = u; if (prise) *prise = T.m->points[i].prise; }
    return m;
}
double Tissu::allongement(int* de) const {
    double m = 0; for (auto& [k, T] : toiles_) for (auto& f : T.m->fils) if (!T.m->points[f.a].tenu || !T.m->points[f.b].tenu) if (const double l = (T.x[f.a] - T.x[f.b]).Length() / f.l - 1; l > m) { m = l; if (de) *de = T.m->points[f.a].prise; }
    return m;
}
double Tissu::energie() const { double e = 0; for (auto& [k, T] : toiles_) for (size_t i = 0; i < T.x.size(); ++i) e += T.m->points[i].m * (.5 * T.v[i].LengthSq() - m_.monde.GetGravity().GetY() * T.x[i].GetY()); return e; }
}  // namespace sm
