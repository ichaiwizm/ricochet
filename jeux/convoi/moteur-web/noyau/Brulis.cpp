// Le feu de surface. Chaque case chauffe par ce qui la touche, prend à la température de sa matière, se consume, et passe le feu à ses voisines ;
// ses flammes lèchent ce qui est au-dessus et à côté, sur son morceau comme sur un autre. Rien n'est tiré au sort.
#include "Brulis.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <utility>

namespace sm {
namespace {
constexpr float PI = 3.14159265f, T0 = 293.15f, STEF = 5.67e-8f;
constexpr float COTE = .045f;                 // m, une case ; plus grande si le morceau en demande plus de CASES
constexpr int CASES = 3000;
constexpr float CUBE = .10f;                  // m, ce que les flammes remplissent
constexpr float LECHE = 60e3f;                // W/m2 dans la flamme d'une voisine (25 à 75 kW/m2 mesurés contre une paroi qui brûle)
const V3 COTES[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
constexpr float PEINTURE = 1.6e6f;             // J/m2 : 80 g/m2 à 20 MJ/kg (estimation)
constexpr float RELEVE = .1f;                 // s
V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float norme(V3 a) { return std::sqrt(dot(a, a)); }
float borne(float x, float a, float b) { return std::min(b, std::max(a, x)); }
float carre(float x) { return x * x; }
V3 tourner(const std::array<float, 4>& q, V3 v) {
    V3 u{q[0], q[1], q[2]}, t{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}; t = t * 2;
    return v + t * q[3] + V3{u[1] * t[2] - u[2] * t[1], u[2] * t[0] - u[0] * t[2], u[0] * t[1] - u[1] * t[0]};
}
int64_t cle(int x, int y, int z) { return (int64_t(x & 0x1fffff) << 42) | (int64_t(y & 0x1fffff) << 21) | int64_t(z & 0x1fffff); }
int signe(int64_t k) { return int((k & 0x1fffff) ^ 0x100000) - 0x100000; }  // l'une des trois parts d'une clé
int64_t cubeDe(V3 p) { return cle(int(std::floor(p[0] / CUBE)), int(std::floor(p[1] / CUBE)), int(std::floor(p[2] / CUBE))); }
uint8_t octet(float x) { return uint8_t(borne(x, 0, 1) * 255 + .5f); }
// Une table par cube : ses valeurs se suivent en mémoire, et la vider ne rend rien.
template <class T> struct Table {
    std::vector<std::pair<int64_t, T>> l; std::vector<uint32_t> rang;
    static size_t melange(int64_t k) { return size_t((uint64_t(k) * 0x9E3779B97F4A7C15ull) >> 32); }
    const T* chercher(int64_t k) const { if (rang.empty()) return nullptr; for (size_t m = rang.size() - 1, q = melange(k) & m;; q = (q + 1) & m) { if (!rang[q]) return nullptr; if (l[rang[q] - 1].first == k) return &l[rang[q] - 1].second; } }
    T& operator[](int64_t k) {
        if ((l.size() + 1) * 2 > rang.size()) { rang.assign(std::max<size_t>(256, rang.size() * 2), 0); const size_t m = rang.size() - 1; for (size_t i = 0; i < l.size(); ++i) { size_t q = melange(l[i].first) & m; while (rang[q]) q = (q + 1) & m; rang[q] = uint32_t(i + 1); } }
        for (size_t m = rang.size() - 1, q = melange(k) & m;; q = (q + 1) & m) { if (!rang[q]) { l.push_back({k, T{}}); rang[q] = uint32_t(l.size()); return l.back().second; } if (l[rang[q] - 1].first == k) return l[rang[q] - 1].second; }
    }
    void clear() { l.clear(); std::fill(rang.begin(), rang.end(), 0); }
    auto begin() const { return l.begin(); } auto end() const { return l.end(); } size_t size() const { return l.size(); }
};
}  // namespace

int NappeBrulis::face(V3 q) const { int f = 0; float m = -1; for (int k = 0; k < 3; ++k) { const float d = dot(q, axes[k]); if (std::fabs(d) > m) { m = std::fabs(d); f = 2 * k + (d < 0); } } return f; }
int NappeBrulis::chercher(V3 p, V3 q) const {
    const int f = face(q), k = f / 2, a = (k + 1) % 3, b = (k + 2) % 3; const V3 e = p - centre;
    auto rang = [&](int c) { return std::clamp(int((dot(e, axes[c]) / std::max(demi[c], 1e-6f) * .5f + .5f) * n[c]), 0, n[c] - 1); };
    return debut[f] + rang(b) * n[a] + rang(a);
}

struct Brulis::Interne {
    struct Case { float S = 0, reste = 1, noir = 0, flamme = 0, avance = 0, age = 0, elan = 0; };  // S : carré de l'échauffement ; avance : ce que le front a parcouru vers elle ; age : s passées en flamme ; elan : dans l'herbe, ce qu'il reste au front pour aller plus loin
    struct Vue { double t; uint64_t numero; std::vector<EtatBrulis> e; };
    struct Instant { Gaz g; Table<float> lu; std::vector<Pose> places; std::vector<char> la; };
    struct Morceau {
        bool la = false; Matiere m; Corps c; float rayon = 0; Bilan b; bool vif = false, neuf = false; int tour = 0;
        std::unique_ptr<NappeBrulis> nappe; std::vector<Case> q; std::vector<char> cache, fente; std::vector<V3> ou, vers; Pose posee; bool pose = false, calme = false; float du = 0; std::vector<std::pair<int64_t, std::pair<V3, float>>> donne; std::vector<float> aire, bord; std::vector<int> voisins, premier; std::vector<int> section; int sections = 1;
        std::vector<Vue> vues;
        int parent = -1; V3 cn{}; float cd = 0; int cote = 0; int mince = -1; bool fendu = false; std::vector<float> use;  // une étoffe : son petit axe, si elle s'est déjà déchirée, et combien elle est usée sous chaque case
        struct Contre { int j; V3 ou; std::vector<int> cases; }; std::vector<Contre> contre;  // qui le couvre, où il était vu d'ici, et les cases qu'il cache
        struct Recu { std::shared_ptr<Instant> gaz; Pose ps; }; std::vector<Recu> recus; double joules = 0;  // ce qu'une explosion lui a donné et qui n'est pas encore calculé, dans l'ordre ; gaz nul : là, un souffle l'a éteint
    };
    std::vector<Morceau> l; std::vector<int> vifs; long pas = 0, vues = -1; uint64_t numero = 0; int touche = 0;
    struct Lueur { float tout = 0, objet = 0; }; Table<Lueur> lueur, prochaine; Table<float> memoire;  // W/m2 des flammes par cube ; flux du dehors déjà demandé à ce pas
    using Foyers = Table<std::pair<V3, float>>; Foyers foyers, vus; size_t curseur = 0; long faites = 0, prevues = 0;  // où en est le tour des morceaux, et les cases calculées à celui-ci et au précédent
    std::vector<std::pair<V3, float>> chauds; Foyers amas;  // où sont les flammes d'ici, par blocs d'un demi-mètre

    // MARK: les cases
    // Le point de la surface sous ce point de la boîte : la coque se referme sur lui, dans le sens de la face.
    static void nappe(Morceau& o) {
        auto N = std::make_unique<NappeBrulis>(); auto& c = o.c; N->centre = c.centre; N->demi = c.demi; N->sorte = o.m.sorte == 5 ? 1 : o.m.sorte;  // une feuille se dessine comme une toile : elle roussit, noircit, puis se troue
        for (int k = 0; k < 3; ++k) N->axes[k] = c.axes[k];
        float pas = std::max(c.demi[0], std::max(c.demi[1], c.demi[2])) > .30f && c.demi[0] + c.demi[1] + c.demi[2] - std::max(c.demi[0], std::max(c.demi[1], c.demi[2])) > .12f ? .06f : COTE; for (;;) { int s = 0; for (int k = 0; k < 3; ++k) N->n[k] = std::max(1, int(std::lround(2 * c.demi[k] / pas))); for (int k = 0; k < 3; ++k) s += 2 * N->n[(k + 1) % 3] * N->n[(k + 2) % 3]; if (s <= CASES) break; pas *= 1.15f; }
        // Les points de la coque dans ses axes : la profondeur d'une face se lit sur ses plus proches voisins.
        std::vector<V3> pts; for (auto& p : c.coque) { V3 e = p - c.centre; pts.push_back({dot(e, c.axes[0]), dot(e, c.axes[1]), dot(e, c.axes[2])}); }
        const int grand = c.demi[0] >= c.demi[1] && c.demi[0] >= c.demi[2] ? 0 : c.demi[1] >= c.demi[2] ? 1 : 2; o.sections = N->n[grand];
        for (int f = 0; f < 6; ++f) {
            const int k = f / 2, a = (k + 1) % 3, b = (k + 2) % 3; const float cote = f % 2 ? -1.f : 1.f; N->debut[f] = int(N->cases.size());
            const float da = 2 * c.demi[a] / N->n[a], db = 2 * c.demi[b] / N->n[b];
            for (int v = 0; v < N->n[b]; ++v) for (int u = 0; u < N->n[a]; ++u) {
                V3 q{}; q[a] = -c.demi[a] + (u + .5f) * da; q[b] = -c.demi[b] + (v + .5f) * db; q[k] = cote * c.demi[k]; V3 n = c.axes[k] * cote;
                if (c.rond) {  // une roue : les faces du tour suivent le cercle
                    int m = 0; for (int i = 1; i < 3; ++i) if (c.demi[i] < c.demi[m]) m = i; const int x = (m + 1) % 3, y = (m + 2) % 3; const float r = std::hypot(q[x] / c.demi[x], q[y] / c.demi[y]);
                    if (k != m) { q[x] /= r; q[y] /= r; n = c.axes[x] * q[x] + c.axes[y] * q[y]; n = n * (1 / std::max(norme(n), 1e-6f)); } else if (r > .97f) { q[x] *= .97f / r; q[y] *= .97f / r; }
                } else if (pts.size() > 8) {  // une forme taillée : le plus haut de ce que ses points portent près d'ici
                    float haut = 0, poids = 0; for (auto& p : pts) { const float w = 1 / (carre((p[a] - q[a]) / std::max(c.demi[a], 1e-4f)) + carre((p[b] - q[b]) / std::max(c.demi[b], 1e-4f)) + .02f); if (p[k] * cote > 0) { haut += w * w * std::fabs(p[k]); poids += w * w; } }
                    if (poids > 0) q[k] = cote * std::min(c.demi[k], haut / poids);
                }
                CaseBrulis x; x.p = c.centre + c.axes[0] * q[0] + c.axes[1] * q[1] + c.axes[2] * q[2]; x.n = n; x.taille = std::sqrt(da * db); N->cases.push_back(x); o.aire.push_back(da * db);
                // Sur une arête, deux faces prennent la chaleur pour la même matière.
                int pres = (u == 0) + (u + 1 == N->n[a]) + (v == 0) + (v + 1 == N->n[b]); o.bord.push_back(1 + .35f * std::min(pres, 2));
                o.section.push_back(std::clamp(int((q[grand] / std::max(c.demi[grand], 1e-6f) * .5f + .5f) * o.sections), 0, o.sections - 1));
            }
        }
        N->debut[6] = int(N->cases.size()); const int n = N->debut[6]; o.q.assign(n, {});
        // Ses voisines : à moins d'une case et demie, sans traverser le morceau s'il est épais.
        const float loin = 1.6f * std::max(pas, .01f); const bool feuille = 2 * std::min({c.demi[0], c.demi[1], c.demi[2]}) < .004f; Table<int> grille; std::vector<int> suite(size_t(n), -1);  // par maille, la première ; puis de l'une à la suivante, dans l'ordre
        auto k3 = [&](V3 p, int d) { return int(std::floor(p[d] / loin)); };
        for (int i = n - 1; i >= 0; --i) { auto& p = N->cases[i].p; int& k = grille[cle(k3(p, 0), k3(p, 1), k3(p, 2))]; suite[i] = k - 1; k = i + 1; }
        for (int i = 0; i < n; ++i) { o.premier.push_back(int(o.voisins.size())); auto& A = N->cases[i];
            for (int x = -1; x < 2; ++x) for (int y = -1; y < 2; ++y) for (int z = -1; z < 2; ++z) if (auto* g = grille.chercher(cle(k3(A.p, 0) + x, k3(A.p, 1) + y, k3(A.p, 2) + z)))
                for (int j = *g - 1; j >= 0; j = suite[j]) if (j != i && norme(N->cases[j].p - A.p) < loin && (feuille || dot(N->cases[j].n, A.n) > -.5f)) o.voisins.push_back(j); }
        o.premier.push_back(int(o.voisins.size())); if (o.m.etoffe && !c.rond) etoffe(o, *N); o.nappe = std::move(N);
    }
    // MARK: les étoffes
    // Une étoffe n'a pas la même épaisseur partout : usée ici, doublée d'un pli là. Le feu la traverse d'abord où elle est mince, et c'est par là qu'elle se troue puis se déchire. De 0,5 à 1,6 fois la vitesse moyenne, par taches et par plis de neuf centimètres (estimation).
    static float usure(V3 p) {
        auto fil = [](float x, uint32_t g) { x /= .09f; const int i = int(std::floor(x)); const float a = x - i, b = a * a * (3 - 2 * a); return alea(i, 0, g) * (1 - b) + alea(i + 1, 0, g) * b; };
        auto tache = [](float x, float y, uint32_t g) { x /= .07f; y /= .07f; const int i = int(std::floor(x)), j = int(std::floor(y)); return melange(i, j, x - i, y - j, g); };
        return .2f + .4f * (tache(p[0], p[2], 41) + tache(p[1], p[0] + p[2], 42)) + .267f * (fil(p[0], 43) + fil(p[1], 44) + fil(p[2], 45));
    }
    static void etoffe(Morceau& o, const NappeBrulis& N) {
        auto& d = N.demi; const int m = d[0] <= d[1] && d[0] <= d[2] ? 0 : d[1] <= d[2] ? 1 : 2; if (d[m] < .5f * std::min(d[(m + 1) % 3], d[(m + 2) % 3])) o.mince = m;
        for (auto& c : N.cases) o.use.push_back(usure(c.p));
    }
    static int enFace(const NappeBrulis& N, int m, int i) { const int f = i < N.debut[2 * m + 1] ? 2 * m : 2 * m + 1; return i >= N.debut[2 * m] && i < N.debut[2 * m + 2] ? N.debut[f ^ 1] + i - N.debut[f] : -1; }
    // Mangée presque d'un bord à l'autre, elle ne tient plus que par des fils : elle se sépare là, si chaque côté est encore un vrai lambeau.
    static void fendre(Morceau& o) {
        constexpr float FILS = .22f, LAMBEAU = .08f; auto& N = *o.nappe; auto& B = o.b; const float c = o.m.cendre; float pire = FILS;
        for (int q = 1; q < 3; ++q) { const int a = (o.mince + q) % 3, n = N.n[a], b = (o.mince + 3 - q) % 3; if (o.c.demi[a] < LAMBEAU) continue;
            for (int s = 0; s < n; ++s) { const float x = o.c.demi[a] * (2 * (s + .5f) / n - 1); if (o.c.demi[a] - std::fabs(x) < LAMBEAU) continue;
                float r = 0; const int nu = N.n[(o.mince + 1) % 3]; for (int f = 0; f < 2; ++f) for (int t = 0; t < N.n[b]; ++t) r += o.q[N.debut[2 * o.mince + f] + (q == 1 ? t * nu + s : s * nu + t)].reste;
                r = (r / float(2 * N.n[b]) - c) / (1 - c); if (r < pire) { pire = r; B.fn = o.c.axes[a]; B.fd = dot(o.c.centre, B.fn) + x; B.fend = true; } } }
        o.fendu = B.fend;
    }
    void ouvrir(int g) {
        auto& o = l[g]; if (o.nappe) return; nappe(o);
        float s = 0; for (float a : o.aire) s += a; const float k = o.c.surface > 0 ? o.c.surface / std::max(s, 1e-9f) : 1; for (float& a : o.aire) a *= k;  // sa vraie surface, partagée entre ses cases
        if (o.parent >= 0 && l[o.parent].nappe) { auto& p = l[o.parent]; for (size_t i = 0; i < o.q.size(); ++i) { const auto& c = o.nappe->cases[i];
            if (std::fabs(dot(c.p, o.cn) - o.cd) < .3f * c.taille && std::fabs(dot(c.n, o.cn)) > .8f) continue;  // la tranche : du bois neuf
            o.q[i] = p.q[p.nappe->chercher(c.p, c.n)]; } o.neuf = true; }
    }

    // MARK: ce qui se touche
    // Deux planches clouées l'une sur l'autre n'ont pas d'air entre elles : ce qui est contre un autre morceau ne reçoit rien et ne flambe pas, jusqu'à ce qu'il s'écarte. Revu toutes les deux secondes.
    static constexpr float MAILLE = .3f; static constexpr int REVOIR = 20;
    struct Place { V3 c, a[3], d; Pose ps; }; std::vector<Place> places; std::vector<char> placee; std::unordered_map<int64_t, std::vector<int>> serre;
    static int64_t maille(V3 p) { return cle(int(std::floor(p[0] / MAILLE)), int(std::floor(p[1] / MAILLE)), int(std::floor(p[2] / MAILLE))); }
    void placerTout(const Monde& m) {
        serre.clear(); places.resize(l.size()); placee.assign(l.size(), 0); Pose ps; V3 v;
        for (size_t g = 0; g < l.size(); ++g) { auto& o = l[g]; if (!o.la || o.c.rond || o.m.sorte == 5 || !m.pose(int(g), ps, v)) continue; auto& p = places[g];  // un feuillage est surtout de l'air : il ne met rien à l'abri
             placee[g] = 1; p.ps = ps; p.c = tourner(ps.q, o.c.centre) + ps.p; p.d = o.c.demi; V3 r{}; for (int k = 0; k < 3; ++k) { p.a[k] = tourner(ps.q, o.c.axes[k]); for (int i = 0; i < 3; ++i) r[i] += std::fabs(p.a[k][i]) * p.d[k]; }
            int lo[3], hi[3]; long n = 1; for (int i = 0; i < 3; ++i) { lo[i] = int(std::floor((p.c[i] - r[i] - .01f) / MAILLE)); hi[i] = int(std::floor((p.c[i] + r[i] + .01f) / MAILLE)); n *= hi[i] - lo[i] + 1; } if (n > 4000) continue;
            for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) serre[cle(x, y, z)].push_back(int(g)); }
    }
    bool plein(V3 p, int sauf) const { return dans(p, sauf) >= 0; }
    int dans(V3 p, int sauf) const {  // le morceau qui tient ce point ; -1 : personne
        auto k = serre.find(maille(p)); if (k == serre.end()) return -1;
        for (int j : k->second) if (j != sauf) { auto& b = places[j]; const V3 e = p - b.c; if (std::fabs(dot(e, b.a[0])) < b.d[0] + .001f && std::fabs(dot(e, b.a[1])) < b.d[1] + .001f && std::fabs(dot(e, b.a[2])) < b.d[2] + .001f) return j; }
        return -1;
    }
    // Une planche se compte en plusieurs morceaux, et un panneau en plusieurs planches : une arête n'est vraie que si rien ne la prolonge à un centimètre. Une fente, c'est un autre morceau juste en face, où deux flammes se chauffent l'une l'autre.
    void cacher(int g, Pose ps) {
        if (size_t(g) < places.size() && placee[g]) ps = places[g].ps;  // lui et les autres au même instant
        auto& o = l[g]; o.contre.clear(); auto& N = *o.nappe; auto& d = o.c.demi; o.cache.assign(o.q.size(), 0); o.fente.assign(o.q.size(), 0);
        for (size_t i = 0; i < o.q.size(); ++i) {
            const auto& c = N.cases[i]; const V3 r = tourner(ps.q, c.n), p = tourner(ps.q, c.p) + ps.p; if (const int j = dans(p + r * .008f, g); j >= 0) { size_t k = 0; while (k < o.contre.size() && o.contre[k].j != j) ++k; if (k == o.contre.size()) o.contre.push_back({j, tourner({-ps.q[0], -ps.q[1], -ps.q[2], ps.q[3]}, places[j].c - ps.p), {}}); o.contre[k].cases.push_back(int(i)); o.cache[i] = 1; continue; }
            o.fente[i] = plein(p + r * .03f, g); int libres = 0; const int k = N.face(c.n) / 2;
            if (!o.c.rond) for (int q = 1; q < 3; ++q) { const int a = (k + q) % 3; const float x = dot(c.p - o.c.centre, o.c.axes[a]), pas = 2 * d[a] / N.n[a];
                for (int s = -1; s < 2; s += 2) if (x * s > d[a] - .6f * pas) { const V3 u = tourner(ps.q, o.c.axes[a]) * float(s), bord = p + u * (d[a] - x * s) - r * std::min(.003f, d[k]); if (!plein(bord + u * .002f, g) && !plein(bord + u * .012f, g)) ++libres; } }
            o.bord[i] = 1 + .35f * std::min(libres, 2);
        }
    }
    // Le charbon freine ce qui brûle dessous : au milieu d'une face, la flamme tient une demi-minute, baisse, puis lâche entre cinquante-cinq et quatre-vingts secondes et laisse la braise. Elle tient sur une arête, dans une fente,
    // où une autre flamme la chauffe d'en face, et en quelques langues, toujours aux mêmes endroits. Du bois en feu dont on baisse la chaleur met de 40 à 100 s à s'éteindre (cône calorimètre à deux chaleurs, hal-03513551) ; la forme de la baisse est une estimation ; une planche seule s'éteint souvent d'elle-même.
    static float sortDe(int g, int i) { uint32_t h = uint32_t(g) * 2654435761u ^ uint32_t(i + 1) * 3266489917u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return float(h >> 8) / (1 << 24); }  // propre à la case, toujours le même
    // Du bois vert ne nourrit pas sa flamme, arêtes comprises : elle tient quelques secondes, le temps de sécher sa peau, puis seulement dans le feu d'un autre (durées : estimation).
    static bool vert(const Matiere& m) { return m.sorte == 0 && m.cendre > .45f; }
    float vivacite(const Morceau& o, int g, int i, float aide) const {
        if (vert(o.m)) return std::min(1.f, float(std::exp(-std::max(0.f, o.q[i].age - 5) / (14 + 12 * sortDe(g, i)))) + aide);
        const float arete = std::min((o.bord[i] - 1) / .35f, 2.f), sort = sortDe(g, i);
        const float tau = (14 + 12 * sort) * (1 + 1.6f * arete + (o.fente[i] ? .8f : 0)), fond = (sort > .95f ? .4f : 0) + .18f * arete;
        return std::min(1.f, std::max(fond, float(std::exp(-std::max(0.f, o.q[i].age - 30) / tau))) + aide);
    }

    // Deux pièces qu'une explosion sépare ne se couvrent plus, sans attendre qu'on relève toutes les places.
    template <class F> void decouvrir(int g, const Pose& ps, F&& pose) {
        auto& o = l[g]; for (size_t k = 0; k < o.contre.size();) { auto& x = o.contre[k]; Pose q; if (pose(x.j, q) && l[x.j].la && norme(tourner({-ps.q[0], -ps.q[1], -ps.q[2], ps.q[3]}, tourner(q.q, l[x.j].c.centre) + q.p - ps.p) - x.ou) < .02f) { ++k; continue; }
            for (int i : x.cases) o.cache[i] = 0; o.contre.erase(o.contre.begin() + long(k)); }
    }

    // MARK: ce que les flammes d'ici donnent autour d'elles
    Table<float>* lit = nullptr;  // la mémoire de l'instant qu'on rejoue ; nul : maintenant
    float dehors(V3 p, const Monde& m) { const int64_t q = cubeDe(p); auto& memoire = lit ? *lit : this->memoire; if (auto* v = memoire.chercher(q)) return *v; V3 c; for (int k = 0; k < 3; ++k) c[k] = (std::floor(p[k] / CUBE) + .5f) * CUBE; return memoire[q] = m.flux(c); }
    float leche(V3 p) const { auto* v = lueur.chercher(cubeDe(p)); return v ? v->tout : 0; }
    // Les flammes voisines n'en font qu'une : leur hauteur vient des watts réunis à vingt centimètres autour (Heskestad), et le vent les couche.
    void allumerAutour(const Foyers& foyers, size_t de, size_t a_, const Monde& m, bool objet) {
        for (size_t rang = de; rang < a_; ++rang) { auto& f = foyers.l[rang].second; if (f.second <= 0) continue;  // soufflée
            float W = 0; const int x = int(std::floor(f.first[0] / CUBE)), y = int(std::floor(f.first[1] / CUBE)), z = int(std::floor(f.first[2] / CUBE));
            for (int a = -1; a < 2; ++a) for (int b = -1; b < 2; ++b) for (int c = -1; c < 2; ++c) if (auto* v = foyers.chercher(cle(x + a, y + b, z + c))) W += v->second;
            const float haut = borne(.235f * std::pow(W / 1000, .4f) - .10f, .04f, 3); V3 w = m.vent(f.first); w[1] = 0; const V3 penche = w * std::min(.35f, 1.2f / std::max(norme(w), 1e-3f) * .5f);
            { const int64_t gros = cle(int(std::floor(f.first[0] * 2)), int(std::floor(f.first[1] * 2)), int(std::floor(f.first[2] * 2))); auto& c = amas[gros]; c.first = {(std::floor(f.first[0] * 2) + .5f) * .5f, (std::floor(f.first[1] * 2) + .5f) * .5f, (std::floor(f.first[2] * 2) + .5f) * .5f}; c.second = std::max(c.second, haut + 2 * CUBE + .44f); if (objet && m.herbe) { auto& r = rayonnent[gros]; r.p = c.first; r.watts += f.second; } }
            auto poser = [&](V3 p, float v) { Lueur& q = prochaine[cubeDe(p)]; q.tout = std::max(q.tout, v); if (objet) q.objet = std::max(q.objet, v); };
            poser(f.first, .35f * LECHE);
            for (float h = CUBE; h < haut + CUBE; h += CUBE) { const V3 p = f.first + V3{0, h, 0} + penche * h; const float v = LECHE * borne(1.15f - .75f * h / std::max(haut, CUBE), 0, 1); poser(p, v); for (int s = 0; s < 4; ++s) poser(p + COTES[s] * CUBE, .45f * v); }
            for (int s = 0; s < 4; ++s) poser(f.first + COTES[s] * CUBE, .3f * LECHE);
        }
    }

    // MARK: l'herbe
    // Un gazon sec et court : 150 g/m2, 13 MJ/kg rendus. Un front y avance d'un centimètre et demi par seconde sans vent ; le vent le pousse, 0,058 m/s de plus par m/s (Cheney, herbe coupée), et le retient de l'autre côté.
    // Chaque case brûle une dizaine de secondes, puis reste noire. Seules les cases qui brûlent ou qui chauffent se calculent.
    static constexpr float PIED = .015f, VENT = .058f, CHARGE = .15f, CHALEUR = 13e6f, DUREE = 9, PREND_HERBE = 240; static constexpr size_t DALLES = 1500;
    struct Dalle { int x, z; std::vector<Case> q = std::vector<Case>(DalleBrulis::COTE * DalleBrulis::COTE); std::vector<Vue> vues; bool neuf = false; std::vector<float> morts; };
    std::vector<std::unique_ptr<Dalle>> dalles; std::unordered_map<int64_t, int> ou; std::vector<std::pair<int, int>> chaudes; double releveHerbe = -1;  // chaudes : (dalle, case) à suivre
    static int coupe(int i) { return i >= 0 ? i / DalleBrulis::COTE : -((DalleBrulis::COTE - 1 - i) / DalleBrulis::COTE); }
    Case* herbeEn(int i, int j, std::pair<int, int>& qui) {
        const int C = DalleBrulis::COTE, x = coupe(i), z = coupe(j); auto k = ou.find(cle(x, 0, z));
        if (k == ou.end()) { if (dalles.size() >= DALLES) return nullptr; k = ou.emplace(cle(x, 0, z), int(dalles.size())).first; dalles.push_back(std::make_unique<Dalle>()); dalles.back()->x = x; dalles.back()->z = z; }
        qui = {k->second, (j - z * C) * C + i - x * C}; return &dalles[qui.first]->q[qui.second];
    }
    // Une case froide se suit dès qu'elle chauffe ; `avance` y porte ce que le front a parcouru, `S` son échauffement, pas son carré.
    float rosee = 0, averse = 0; float eauSol(const Monde& m, V3 p) const { return std::max(rosee, m.solMouille ? m.solMouille(p) : 0.f); }  // l'eau du ciel, partout ; celle qu'on a versée, ici
    std::function<float(float, float)> terre; float solEn(float x, float z) const { return terre ? terre(x, z) : 0.f; }
    V3 brin(int i, int j) const { const float P = DalleBrulis::PAS, x = (i + .5f) * P, z = (j + .5f) * P; return {x, solEn(x, z) + .02f, z}; }  // le pied des brins de cette case
    int tiedir(int i, int j, float flux, float dt, bool bref = false) {  // 0 rien, 1 elle chauffe, 2 elle flambe
        std::pair<int, int> qui; Case* q = herbeEn(i, j, qui); if (!q || q->flamme > 0 || q->reste < 1) return q && q->flamme > 0 ? 2 : 0;
        const float perte = 1.2e3f + 25 * q->S; if (flux <= perte) return 0; if (q->S <= 0) chaudes.push_back(qui); q->S += (flux - perte) * dt / (CHARGE * 1700 * 1.6f); if (!bref) q->elan = 1; else if (q->S > PREND_HERBE && q->elan <= 0) q->elan = -1; dalles[qui.first]->neuf = true; return 1;  // un gazon garde un peu d'eau : 1,6 fois sa chaleur ; ce qu'une flamme tenue chauffe part comme un vrai feu, même quand son propre gaz l'allume avant elle
    }
    // Un gazon n'est pas partout aussi serré : le front y va de 0,6 à 1,5 fois sa vitesse, selon l'endroit seul, par taches d'une quinzaine de centimètres (estimation).
    static float alea(int x, int z, uint32_t graine) { uint32_t k = uint32_t(x) * 2654435761u ^ uint32_t(z) * 2246822519u ^ graine * 3266489917u; k ^= k >> 15; k *= 3266489917u; k ^= k >> 13; return float(k >> 8) / (1 << 24); }
    static float melange(int x, int z, float a, float b, uint32_t graine) { return (alea(x, z, graine) * (1 - a) + alea(x + 1, z, graine) * a) * (1 - b) + (alea(x, z + 1, graine) * (1 - a) + alea(x + 1, z + 1, graine) * a) * b; }
    static float inegal(int i, int j) {
        const int G = 3, x = i >= 0 ? i / G : -((G - 1 - i) / G), z = j >= 0 ? j / G : -((G - 1 - j) / G);
        return .6f + .9f * borne(.5f + 1.3f * (melange(x, z, float(i - x * G) / G, float(j - z * G) / G, 0) - .5f), 0, 1);
    }
    // Ni aussi sec : par bosses de deux mètres et demi, grillées, entre des creux qui gardent l'eau et restent verts, larges d'une vingtaine à une quarantaine de centimètres (estimation). En pour cent de brins morts.
    static float brinsMorts(int i, int j) {
        auto doux = [](float X, float Z, uint32_t graine) { const int x = int(std::floor(X)), z = int(std::floor(Z)); const float a = X - x, b = Z - z; return melange(x, z, a * a * (3 - 2 * a), b * b * (3 - 2 * b), graine); };
        constexpr float L = 2.4f; const float x = (i + .5f) * DalleBrulis::PAS, z = (j + .5f) * DalleBrulis::PAS, u = x / L, v = z / L;
        const float X = u + .55f * (doux(u * 1.7f + 7, v * 1.7f, 15) - .5f) + .22f * (doux(u * 5 + 3, v * 5, 17) - .5f), Z = v + .55f * (doux(u * 1.7f, v * 1.7f + 7, 16) - .5f) + .22f * (doux(u * 5, v * 5 + 3, 18) - .5f);
        const int I = int(std::floor(X)), J = int(std::floor(Z)); float a = 9, b = 9;  // les deux sommets de bosse les plus proches ; à mi-chemin, le creux
        for (int m = -1; m < 2; ++m) for (int n = -1; n < 2; ++n) { const float d = std::hypot(I + m + .12f + .76f * alea(I + m, J + n, 12) - X, J + n + .12f + .76f * alea(I + m, J + n, 13) - Z); if (d < a) { b = a; a = d; } else if (d < b) b = d; }
        return borne(320 * (b - a) * L - 44 + 96 * (doux(x / .35f, z / .35f, 14) - .5f), 0, 100);
    }
    // Ce que des brins morts en telle part laissent d'allant à un front, de 0 sous 20 % à 1 (Cruz et al. 2015, CSIRO).
    static float allant(float morts) { return morts < 20 ? 0 : std::min(1.f, 1.036f / (1 + 103.989f * std::exp(-.0996f * (morts - 20)))); }
    // Un feu de gazon s'essouffle : parti d'un vrai feu, il a un élan de 1, qu'il use en avançant, peu dans l'herbe sèche, deux fois plus dans le vert dont il doit faire bouillir l'eau. Il passe donc un creux, ralentit, puis meurt deux mètres plus loin ; le vent, qui couche la flamme sur les brins, le porte plus loin (estimations).
    static constexpr float USE_SEC = .45f, USE_VERT = .8f;  // par mètre ; la seconde s'ajoute dans le vert
    static float vite(float elan, float sec) { return (1 - .55f * (1 - sec) * std::min(1.f, 2 * (1 - elan))) * std::min(1.f, .5f + elan); }  // près du départ, le vert ne le retient pas encore
    // Un objet qui brûle sèche le vert autour de lui : trois dixièmes de ses watts partent en rayons. Il faut faire bouillir l'eau des brins verts, deux kilos par kilo d'herbe, 2,6 MJ chacun.
    // Seul compte ce qui dépasse ce que des brins à cent degrés rendent à l'air (la perte de `tiedir`) : plus loin ils tiédissent sans sécher, aussi longtemps que l'objet brûle.
    static constexpr float SECHE = 1.2e3f + 25 * 75; static constexpr int CARRE = 4, TOURS = 8;  // un carré de vingt centimètres se revoit tous les huit tours
    struct Rayonne { V3 p{}; float watts = 0; }; Table<Rayonne> rayonnent; std::vector<std::array<float, 4>> sources;  // par blocs d'un demi-mètre : le tour en cours, puis le dernier fini (place, W/m2 à un mètre)
    Table<float> recuIci, seches; Table<char> verts; int coinSec[2]{}, largeSec[2]{}, tourSec = 0;  // W/m2 reçus maintenant ; J/m2 qui ont séché ; les cases où le front s'est arrêté
    static int carreDe(int i) { return i >= 0 ? i / CARRE : -((CARRE - 1 - i) / CARRE); }
    float recuEn(int x, int z) const { const float X = (x + .5f) * CARRE * DalleBrulis::PAS, Z = (z + .5f) * CARRE * DalleBrulis::PAS, bas = solEn(X, Z); float W = 0; for (auto& s : sources) { const float a = s[0] - X, b = s[1] - .02f - bas, c = s[2] - Z; W += s[3] / (a * a + b * b + c * c + .15f); } return W; }
    float recuDe(int i, int j) { if (sources.empty()) return 0; const int x = carreDe(i), z = carreDe(j); const int64_t k = cle(x, 0, z); if (auto* v = recuIci.chercher(k)) return *v; return recuIci[k] = recuEn(x, z); }
    void rassembler() {
        recuIci.clear(); sources.clear(); float W = 0, a[2] = {1e9f, 1e9f}, b[2] = {-1e9f, -1e9f};
        for (auto& [k, r] : rayonnent.l) { const float w = .3f * r.watts / 12.566f; W += w; sources.push_back({r.p[0], r.p[1], r.p[2], w}); for (int q = 0; q < 2; ++q) { a[q] = std::min(a[q], r.p[2 * q]); b[q] = std::max(b[q], r.p[2 * q]); } }
        rayonnent.clear(); const float R = std::sqrt(W / SECHE), C = CARRE * DalleBrulis::PAS; ++tourSec;  // au-delà, même toutes ensemble ne sèchent plus rien
        for (int q = 0; q < 2; ++q) { coinSec[q] = W > 0 ? int(std::floor((a[q] - R) / C)) : 0; largeSec[q] = W > 0 ? int(std::floor((b[q] + R) / C)) + 1 - coinSec[q] : 0; }
    }
    void secher(float dt, int part, int parts) {
        const long n = (long(largeSec[0]) * largeSec[1] + TOURS - 1) / TOURS; for (long u = n * part / parts; u < n * (part + 1) / parts; ++u) { const long k = u * TOURS + tourSec % TOURS; const int x = coinSec[0] + int(k % largeSec[0]), z = coinSec[1] + int(k / largeSec[0]); const float W = recuEn(x, z); if (W > SECHE) seches[cle(x, 0, z)] += (W - SECHE) * dt * TOURS; }
    }
    float secIci(Dalle& d, int k, int i, int j) {
        if (d.morts.empty()) d.morts.assign(d.q.size(), -1); float& m = d.morts[k]; if (m < 0) m = brinsMorts(i, j); if (m >= 100) return 1;
        const float verte = 1 - m / 100; auto* e = seches.chercher(cle(carreDe(i), 0, carreDe(j))); return allant(m + (100 - m) * std::min(1.f, (e ? *e : 0) / (CHARGE * verte * 2 * 2.6e6f)));
    }
    // Le même calcul, d'un trait ou étalé sur le tour : d'abord ce que les objets lèchent, puis les cases qui brûlent, puis où va le front, enfin ce que ces flammes éclairent, que le tour suivant voit.
    struct Pousse { int i, j; float v, elan, use; bool operator<(const Pousse& o) const { return std::tie(i, j, v, elan) < std::tie(o.i, o.j, o.v, o.elan); } }; std::vector<Pousse> pousse; size_t la = 0, garde = 0; Foyers gazon;
    void herbe(float dt, const Monde& m, int part, int parts) {
        const int A = std::max(1, parts / 5), B = std::max(A + 1, parts * 3 / 5);
        if (part == 0) gazon.clear();
        if (!m.herbe) return; secher(dt, part, parts);
        if (part < A) lecher(dt, lueur.size() * part / A, lueur.size() * (part + 1) / A);
        else if (part < B) { if (part == A) { la = chaudes.size(); garde = 0; pousse.clear(); } bruler(dt, m, la * (part - A) / (B - A), la * (part + 1 - A) / (B - A)); }
        else { if (part == B) pousser(m); allumerAutour(gazon, gazon.size() * (part - B) / (parts - B), gazon.size() * (part + 1 - B) / (parts - B), m, false); }
    }
    void lecher(float dt, size_t de, size_t a_) {
        const float P = DalleBrulis::PAS;
        // Ce que les flammes d'ici lèchent au ras du sol, sauf celles de l'herbe : son front se calcule à part.
        for (size_t r = de; r < a_; ++r) if (auto& [k, v] = lueur.l[r]; v.objet > 15e3f) { const int X = signe(k >> 42), Z = signe(k), n = int(CUBE / P + .5f); if (const int e = signe(k >> 21) - int(std::floor(solEn((X + .5f) * CUBE, (Z + .5f) * CUBE) / CUBE)); e != 0 && !(terre && e == 1)) continue;  // dans une pente, la terre traverse deux étages
            for (int a = 0; a < n; ++a) for (int b = 0; b < n; ++b) tiedir(X * n + a, Z * n + b, v.objet, dt); }
    }
    bool noire(const Dalle& d, int i, int j) const {  // déjà brûlée : le front n'y va plus
        const int C = DalleBrulis::COTE, x = i - d.x * C, z = j - d.z * C; if (x >= 0 && z >= 0 && x < C && z < C) return d.q[z * C + x].reste < 1;
        const int X = coupe(i), Z = coupe(j); auto k = ou.find(cle(X, 0, Z)); return k != ou.end() && dalles[k->second]->q[(j - Z * C) * C + i - X * C].reste < 1;
    }
    void bruler(float dt, const Monde& m, size_t de, size_t a_) {
        const int C = DalleBrulis::COTE; const float P = DalleBrulis::PAS; auto& foyers = gazon;
        for (size_t c = de; c < a_; ++c) {
            const auto qui = chaudes[c]; auto& d = *dalles[qui.first]; Case& q = d.q[qui.second]; const int i = d.x * C + qui.second % C, j = d.z * C + qui.second / C; const V3 p = brin(i, j); const float eau = eauSol(m, p); d.neuf = true;
            if (q.flamme <= 0 && q.reste >= 1 && q.S > PREND_HERBE && eau < .3f) q.flamme = .05f;
            if (q.flamme > 0) {
                if (q.elan < 0) {  // un gaz qui passe n'a laissé que des brins allumés : un seul s'éteint sur place, une plaque de trente centimètres part comme un vrai feu
                    int n = 0; for (int b = -3; b < 4; ++b) for (int a = -3; a < 4; ++a) { const int X = coupe(i + a), Z = coupe(j + b); auto k = ou.find(cle(X, 0, Z)); n += k != ou.end() && dalles[k->second]->q[(j + b - Z * C) * C + i + a - X * C].flamme > 0; }
                    if (q.flamme > .5f) q.elan = std::min(1.f, n / 40.f); }
                // Tant qu'il reste de l'essence ici, c'est elle qui brûle : les brins font mèche, le sol dessous reste frais et ne noircit pas ; ce qui l'entoure prend.
                const bool meche = m.essence && m.essence(p) > 2e-5f;
                const float age = 1 - q.reste, vise = std::min(1.f, q.reste / .35f); q.flamme += (vise - q.flamme) * std::min(1.f, dt / .5f); if (!meche) { q.S = std::min(650.f, q.S + 700 * dt); q.noir = std::max(q.noir, std::min(1.f, q.noir + dt / 1.5f)); q.noir = std::min(q.noir, std::min(1.f, .3f + 2 * age)); }
                const float part = meche ? 0 : std::min(q.reste, 1.5f * q.flamme * dt / DUREE); q.reste -= part; const float W = part / dt * CHARGE * CHALEUR * P * P;
                if (q.reste < .03f || eau > .5f) { q.flamme = 0; if (eau <= .5f) { q.reste = 0; q.noir = 1; } }
                else {
                    auto& f = foyers[cubeDe(p)]; if (W > 0) { if (f.second <= 0) f.first = p; f.second += W; }
                    V3 w = m.vent({p[0], terre ? p[1] + .28f : .3f, p[2]}); w[1] = 0; const float U = std::min(norme(w), 12.f);
                    for (int b = -1; b < 2; ++b) for (int a = -1; a < 2; ++a) if ((a || b) && !noire(d, i + a, j + b)) { const float L = std::sqrt(float(a * a + b * b)), sous = U > .1f ? (a * w[0] + b * w[2]) / (L * U) : 0;
                        // L'ellipse d'un feu poussé : le front file, le talon recule face au vent, les flancs entre les deux.
                        const float tete = PIED + VENT * U, talon = PIED * .7f, e = (tete - talon) / (tete + talon), v = U > .1f ? tete * (1 - e) / (1 - e * sous) : PIED; if (q.elan > 0) pousse.push_back({i + a, j + b, v * std::min(1.f, 1.3f * q.flamme) * dt / (L * P), q.elan, L * P / std::sqrt(std::max(1.f, v / PIED))}); }
                }
            } else { q.S -= q.S * std::min(1.f, dt / (q.reste < 1 ? 7.f : 4.f)); if (q.S < (q.reste < 1 ? 25 : 8)) { q.S = q.elan = 0; continue; } }
            chaudes[garde++] = qui;
        }
    }
    // Là où le front s'était arrêté, l'herbe que l'objet a séchée reprend tant qu'il la chauffe assez pour la garder prête à flamber : près de lui seulement.
    void reprendre(const Monde& m) {
        const float P = DalleBrulis::PAS; if (sources.empty()) return; const auto l = verts.l; verts.clear();
        for (auto& [k, un] : l) { const int i = signe(k >> 42), j = signe(k); std::pair<int, int> qui; Case* q = herbeEn(i, j, qui); if (!q || q->flamme > 0 || q->reste < 1) continue;
            const V3 p = brin(i, j); if (recuDe(i, j) < 1.2e3f + 25 * PREND_HERBE || secIci(*dalles[qui.first], qui.second, i, j) <= 0 || eauSol(m, p) > .3f) { verts[k] = 1; continue; }
            if (q->S <= 0) chaudes.push_back(qui); q->S = std::max(q->S, PREND_HERBE + 10); q->flamme = .05f; q->elan = .2f; dalles[qui.first]->neuf = true; }
    }
    void pousser(const Monde& m) {
        const float P = DalleBrulis::PAS;
        chaudes.erase(chaudes.begin() + garde, chaudes.begin() + la); reprendre(m);
        std::sort(pousse.begin(), pousse.end()); for (size_t k = 0, de = 0; k < pousse.size(); ++k) if (k + 1 == pousse.size() || pousse[k + 1].i != pousse[k].i || pousse[k + 1].j != pousse[k].j) {
            const size_t d = std::exchange(de, k + 1); const int i = pousse[k].i, j = pousse[k].j; std::pair<int, int> qui; Case* q = herbeEn(i, j, qui); if (!q || q->flamme > 0 || q->reste < 1) continue;
            const float sec = secIci(*dalles[qui.first], qui.second, i, j); float elan = 0; for (size_t u = d; u <= k; ++u) elan = std::max(elan, pousse[u].elan - (USE_SEC + USE_VERT * (1 - sec)) * pousse[u].use); if (elan <= 0) { verts[cle(i, 0, j)] = 1; continue; }
            q->avance += pousse[k].v * vite(elan, sec) * inegal(i, j); dalles[qui.first]->neuf = true;
            if (q->avance < 1 && q->S < 200 * q->avance) { if (q->S <= 0) chaudes.push_back(qui); q->S = 200 * q->avance; }  // les brins jaunissent avant la flamme
            if (q->avance >= 1) { const V3 p = brin(i, j); if (eauSol(m, p) > .3f) continue; if (q->S <= 0) chaudes.push_back(qui); q->S = std::max(q->S, PREND_HERBE + 10); q->flamme = .05f; q->elan = std::max(q->elan, elan); dalles[qui.first]->neuf = true; } }
    }
    void garderHerbe(double t) {
        for (auto& p : dalles) if (p->neuf) { auto& o = *p; o.neuf = false; std::vector<EtatBrulis> e; e.reserve(o.q.size()); bool un = false; for (auto& q : o.q) { e.push_back({octet(q.S / EtatBrulis::CHAUD), octet(q.noir), octet(1 - q.reste), octet(q.flamme)}); un |= !(e.back() == EtatBrulis{}); } if (un || !o.vues.empty()) inscrire(o.vues, t, HERBE, std::move(e)); }
    }
    static constexpr double HERBE = .3;  // s, entre deux relevés de l'herbe

#include "BrulisFumee.inc"

    // MARK: un pas
    // Le tour de tous les morceaux tient en dix parts ou plus, une par pas, à nombre de cases égal ; l'avant-dernière relève les places, la dernière rassemble les flammes, que le tour suivant voit ; l'herbe avance à côté, un peu à chaque pas. Aucun pas ne porte tout.
    void avancer(double t, float dt, const Monde& m, int part, int parts) {
        const int DIX = parts - 2; fumer(t);
        if (part == 0) { ++pas; touche = 0; if (pas % 3 == 0 || m.pointe) memoire.clear(); std::swap(foyers, vus); foyers.clear(); curseur = 0; prevues = faites; faites = 0; }
        if (part == DIX && t >= releveHerbe + HERBE - 1e-6) { releveHerbe = t; garderHerbe(t); }
        if (part == DIX && !l.empty() && vues >= 0 && pas - vues >= REVOIR && bois.empty() && reste.empty()) { placerTout(m); vues = pas; }
        if (!entier && part < DIX) herbe(dt, m, part, DIX);
        if (part == DIX + 1) { if (entier) for (int k = 0; k < 3; ++k) herbe(dt, m, k, 3); std::swap(lueur, prochaine); prochaine.clear(); rassembler(); chauds.clear(); for (auto& [k, c] : amas) chauds.push_back(c); amas.clear(); }
        if (part >= DIX) return;
        allumerAutour(vus, vus.size() * part / DIX, vus.size() * (part + 1) / DIX, m, true);  // le halo des flammes du tour d'avant
        // Ce qui dépasse la part prévue, quand le feu grandit d'un coup, garde son temps pour le tour suivant et y passe en premier.
        const size_t n = l.size(); const long assez = prevues * (part + 1) / DIX + 300 * (part + 1) / DIX, avant = faites; int ouvertes = 0; if (part == 0) { depart = n ? (depart + reprise) % n : 0; reprise = 0; }
        for (; curseur < n && (entier || faites < assez || (curseur < n * (part + 1) / DIX && faites - avant < 1500)); ++curseur) { const size_t g = (depart + curseur) % n; avancerUn(g, dt, m, ouvertes); if (l[g].neuf && l[g].nappe) garder(l[g], t); }
        if (part == DIX - 1 && curseur < n) { reprise = curseur; for (; curseur < n; ++curseur) attendre(l[(depart + curseur) % n], dt); }
    }
    size_t depart = 0, reprise = 0;

    // MARK: une explosion
    // La boule passe en quelques dixièmes de seconde sur des centaines de morceaux. Chacun garde ce qu'il a traversé, instant par instant et à sa place d'alors ; ses cases le reçoivent ensuite à leur tour, dans l'ordre, comme s'il avait été calculé sur le moment.
    int souffle = 0, depuisPlaces = 1000;  // tant qu'une boule est relevée, les gaz ne chauffent que par ces relevés
    static constexpr int DIGERE = 2500, PRESSE = 5000, DECOUPE = 3; static constexpr float VISIBLE = .2f; bool entier = false, enOrdre = true; std::vector<int> bois, reste;  // cases par pas ; découper une case coûte comme en chauffer trois (estimation)
    void attend(int g) { const int s = l[g].m.sorte; (s >= 0 && s != 4 ? bois : reste).push_back(g); enOrdre = false; }  // les grandes pièces et celles qui attendent le plus d'abord
    void recevoir(Gaz&& gaz, const Monde& m) {
        if (vues < 0) { placerTout(m); vues = pas; } souffle = 13;
        auto vu = std::make_shared<Instant>(); vu->g = std::move(gaz); vu->places.resize(l.size()); vu->la.assign(l.size(), 0); Pose ps; V3 v;
        for (size_t g = 0; g < l.size(); ++g) vu->la[g] = l[g].la && m.pose(int(g), vu->places[g], v);
        for (size_t g = 0; g < l.size(); ++g) { auto& o = l[g]; ps = vu->places[g]; if (!vu->la[g] || !vu->g.proche(tourner(ps.q, o.c.centre) + ps.p, o.rayon)) continue; if (o.recus.empty()) attend(int(g)); o.recus.push_back({vu, ps}); o.du -= vu->g.dt; }
    }
    void digerer(double t, const Monde& m) {
        long fait = 0; ++depuisPlaces; if (souffle > 0) --souffle;
        if (!enOrdre) { enOrdre = true; for (auto* file : {&bois, &reste}) std::stable_sort(file->begin(), file->end(), [&](int a, int b) { return l[a].rayon * float(l[a].recus.size()) > l[b].rayon * float(l[b].recus.size()); }); }
        for (auto* file : {&bois, &reste}) { size_t k = 0; long assez = PRESSE; const long autre = fait; fait = 0;  // chacun sa part : sinon le bois, que chaque relevé remet en tête, affame la tôle
            for (; k < file->size(); ++k) {
                const int g = (*file)[k]; auto& o = l[g]; if (file == &reste && o.rayon < VISIBLE) assez = std::max(0L, DIGERE - autre); if (!entier && fait >= assez) break;  // ce qui va flamber et les panneaux n'attendent pas : la boule ne les cache qu'une seconde ; la visserie, si
                if (o.recus.empty()) continue; Pose ps; V3 v; if (!o.la || !m.pose(g, ps, v)) { o.recus.clear(); o.du = 0; continue; }
                if (!o.nappe) { ouvrir(g); fait += DECOUPE * long(o.q.size()); }
                if (o.cache.size() != o.q.size()) { if (vues < 0 || (size_t(g) >= places.size() && depuisPlaces >= 24)) { placerTout(m); vues = pas; depuisPlaces = 0; } cacher(g, ps); }
                Monde la = m; la.pointe = nullptr;
                size_t rang = 0; for (; rang < o.recus.size() && (entier || fait < assez); ++rang) { auto& r = o.recus[rang]; if (!r.gaz) { refroidir(g); continue; } decouvrir(g, r.ps, [&](int j, Pose& q) { if (size_t(j) >= r.gaz->la.size() || !r.gaz->la[j]) return false; q = r.gaz->places[j]; return true; }); if (r.gaz->g.viser) r.gaz->g.viser(tourner(r.ps.q, o.c.centre) + r.ps.p, o.rayon + .3f); la.flux = r.gaz->g.flux; la.suie = r.gaz->g.suie; lit = &r.gaz->lu; o.donne.clear(); o.b.watts = o.b.recu = 0; chauffer(g, r.ps, r.gaz->g.dt, la, true); lit = nullptr; fait += long(o.q.size()); }
                const bool fini = rang == o.recus.size(); o.recus.erase(o.recus.begin(), o.recus.begin() + long(rang)); if (rang) { o.calme = false; ranger(o); if (o.neuf) garder(o, t); } if (!fini) break;  // la suite au pas suivant
            }
            file->erase(file->begin(), file->begin() + long(k)); }
    }
    void refroidir(int g) { auto& o = l[g]; o.donne.clear(); for (size_t i = 0; i < o.q.size(); ++i) { auto& q = o.q[i]; q.avance = 0; if (q.flamme > 0 || q.age <= 3 || (o.m.sorte == 0 && !o.bord.empty() && vivacite(o, g, int(i), o.fente[i] ? .5f : .10f) > .14f)) { q.flamme = 0; q.S = std::min(q.S, carre(o.m.allume - 90)); } } }
    // Ses flammes, une fois par cube.
    static void ranger(Morceau& o) { std::stable_sort(o.donne.begin(), o.donne.end(), [](auto& a, auto& b) { return a.first < b.first; }); size_t k = 0; for (size_t i = 0; i < o.donne.size(); ++i) if (k && o.donne[k - 1].first == o.donne[i].first) o.donne[k - 1].second.second += o.donne[i].second.second; else o.donne[k++] = o.donne[i]; o.donne.resize(k); }
    void attendre(Morceau& o, float dt) { if (!o.la || (!o.nappe && o.recus.empty())) return; o.du += dt; for (auto& [k, f] : o.donne) { auto& x = foyers[k]; if (x.second <= 0) x.first = f.first; x.second += f.second; } }  // ses flammes éclairent toujours autour d'elles
    void avancerUn(size_t g, float dt, const Monde& m, int& ouvertes) {
            auto& o = l[g]; if (!o.la) return; Pose ps; if (!o.recus.empty() || dt + o.du < 1e-4f) { o.du += o.nappe || !o.recus.empty() ? 0 : dt; attendre(o, dt); return; }  // ce qu'il a reçu d'une explosion passe d'abord
            // Un morceau dont aucune case ne prend, ne s'éteint ni ne reçoit le front change lentement : un tour sur trois, avec trois fois le temps.
            if (o.calme && !entier && !m.pointe && !m.suie && (pas + long(g)) % 3 && (pas + long(g)) % REVOIR) { V3 v; if (m.pose(int(g), ps, v) && ps.p == o.posee.p && ps.q == o.posee.q) { attendre(o, dt); return; } }
            const float duree = dt + std::exchange(o.du, 0.f); o.calme = false; o.donne.clear(); o.b.watts = o.b.recu = 0; V3 vit; if (!m.pose(int(g), ps, vit)) { o.b.feu = false; o.vif = false; return; }
            const V3 c = tourner(ps.q, o.c.centre) + ps.p; bool pres = m.proche(c, o.rayon);
            for (size_t i = 0; i < chauds.size() && !pres; ++i) pres = norme(chauds[i].first - c) < o.rayon + chauds[i].second;
            if (!pres && !o.vif) return;
            if (!o.nappe && ouvertes > 400 && !entier) return; const bool ferme = !o.nappe; ouvrir(int(g)); if (ferme) ouvertes += int(o.q.size()); faites += long(o.q.size());  // ce que le feu vient d'atteindre se découpe en cases par petits lots
            if (o.cache.size() != o.q.size() || (pas + long(g)) % REVOIR == 0) { if (vues < 0 || places.size() != l.size()) { placerTout(m); vues = pas; } cacher(int(g), ps); }
            if (o.pose && (ps.p != o.posee.p || ps.q != o.posee.q)) decouvrir(int(g), ps, [&](int j, Pose& q) { V3 v; return m.pose(j, q, v); });
            if (souffle > 0) { Monde sans = m; sans.flux = [](V3) { return 0.f; }; sans.suie = nullptr; Table<float> rien; lit = &rien; chauffer(int(g), ps, duree, sans, pres); lit = nullptr; } else chauffer(int(g), ps, duree, m, pres);
            ranger(o);
            for (auto& [c, f] : o.donne) { auto& x = foyers[c]; if (x.second <= 0) x.first = f.first; x.second += f.second; }
    }
    // Une feuille tournée n'importe comment reçoit en moyenne le quart de ce qu'elle recevrait de face, ses deux côtés comptés (Cauchy). À 100 % d'eau et sans vent, un feuillage vivant ne passe pas le feu plus loin (Weise et coll., USDA, AMS 65238, 90 essais).
    static constexpr float FEUILLE_VUE = .25f;
    void chauffer(int g, const Pose& ps, float dt, const Monde& monde, bool pres) {
        auto& o = l[g]; auto& C = o.m; auto& N = *o.nappe; auto& B = o.b; const int n = int(o.q.size()); const float eau = std::max(averse, monde.mouille ? monde.mouille(g) : 0.f);
        const bool brule = C.sorte >= 0 && C.sorte != 4; const V3 w = monde.vent(tourner(ps.q, o.c.centre) + ps.p);
        float surface = 0; for (float a : o.aire) surface += a; float libre = 0; const bool visserie = !brule && C.sorte < 0 && o.rayon < .05f; if (visserie) for (int i = 0; i < n; ++i) libre += o.cache[i] ? 0 : o.aire[i];
        // kg/m2 derrière chaque case. Un clou planté ne chauffe que par sa tête, et l'acier mène cette chaleur dans toute la tige en moins d'une minute : elle a tout le clou à chauffer.
        const float parAire = o.c.masse / std::max(visserie ? std::max(libre, .02f * surface) : surface, 1e-6f);
        bool vif = false; float feu = 0, noir = 0, rouge = 0, resteS = 0; V3 lieu{}, sens{}; B.chaud = 0;
        static thread_local std::vector<float> tranche, plein; tranche.assign(o.sections, 0);
        if (!o.pose || o.posee.p != ps.p || o.posee.q != ps.q || o.ou.size() != o.q.size()) { o.pose = true; o.posee = ps; o.ou.resize(n); o.vers.resize(n); for (int i = 0; i < n; ++i) { o.ou[i] = tourner(ps.q, N.cases[i].p) + ps.p; o.vers[i] = tourner(ps.q, N.cases[i].n); } }
        int64_t cube = 0; bool cherche = false; float luCube = 0, horsCube = 0; int bouge = 0; auto verser = [&](V3 p, float W) { const int64_t k = cubeDe(p); if (o.donne.empty() || o.donne.back().first != k) o.donne.push_back({k, {p, W}}); else o.donne.back().second.second += W; }; plein.assign(o.sections, 0); static thread_local std::vector<std::pair<int, float>> pousse; pousse.clear();
        for (int i = 0; i < n; ++i) {
            Case& q = o.q[i]; const auto& c = N.cases[i]; float th = std::sqrt(q.S), fl = 0, aide = 0, lien = 0; const bool flambait = q.flamme > 0;
            const bool cache = o.cache[i]; if (cache) q.flamme = 0;
            if (!cache && (pres || o.vif)) { const V3 r = o.vers[i], p = o.ou[i] + r * .012f; const float abri = (r[1] < -.5f ? .45f : 1) * (1 - std::min(.6f, .15f * std::max(0.f, -dot(r, w)))) * (o.bord[i] > 1 || C.sorte == 5 ? 1 : .7f);  // le dessous et la face au vent voient moins la flamme ; une face plane n'a que la sienne
                if (const int64_t k = cubeDe(p); !cherche || k != cube) { cherche = true; cube = k; luCube = leche(p); horsCube = dehors(p, monde); } const float lu = luCube, hors = horsCube; lien = hors + lu; fl = C.sorte == 5 ? FEUILLE_VUE * (hors + lu) : hors + lu * abri * (C.sorte < 0 && o.rayon < .05f ? .4f : 1); aide = borne((hors + (o.fente[i] ? .5f * lu : 0) - 10e3f) / 60e3f, 0, o.fente[i] ? .5f : .10f); if (monde.pointe) if (const float v = monde.pointe(p); v > 10e3f) { fl += v; if (C.sorte >= 0 && C.sorte != 4 && q.reste > C.cendre + .06f && eau < .5f) touche = std::max(touche, q.flamme > .3f ? 2 : 1); } }
            B.recu += fl * o.aire[i]; if (cherche && !cache) o.joules += double(horsCube) * o.aire[i] * dt;
            // Le charbon et sa cendre couvrent ce qui a déjà brûlé : les flammes d'à côté ne le rallument guère, et le rouge y passe par plaques, en dix secondes ici, en deux minutes là (estimation).
            const bool croute = C.sorte == 0 && !cache && q.flamme <= 0 && q.age > 3; if (croute) fl -= .8f * std::min(fl, luCube);
            if (q.flamme > 0) fl += C.propre * q.flamme;
            if (eau > 0) { fl *= 1 - eau; if (th > 78) { th = std::max(78.f, th - eau * 1500 * (th - 78) / 1200 * dt); q.S = th * th; } }
            if (fl > 50 || q.S > 1) {
                const float T = T0 + th, net = fl - 12 * th - .9f * STEF * (T * T * T * T - T0 * T0 * T0 * T0), mince = 2 * th * net / std::max(parAire * C.capacite, 1.f);
                if (net > 0) q.S += o.bord[i] * (brule ? std::max(4 * net * net / (PI * C.krc), mince) : std::max(4 * net * net / (PI * 5e7f), mince)) * dt;  // épais, la chaleur s'enfonce ; mince, tout chauffe d'un coup
                else q.S -= q.S * std::min(1.f, (q.noir > .3f && th > 300 ? .5f / std::max(C.braise, 1.f) : .12f) * dt);
                if (croute && th > 200) { const float s = sortDe(g, i); q.S -= q.S * std::min(1.f, dt / (C.braise * (o.fente[i] ? 2.5f : .25f + 2.5f * s * s))); }
                q.S = borne(q.S, 0, carre(brule ? 620.f : 900.f)); if (q.S < 1) q.S = 0; th = std::sqrt(q.S); vif |= q.S > 2500;
            }
            if (C.sorte == 4 && q.reste > 0) {  // soixante microns de peinture : elle cloque, flambe tant qu'on la chauffe, et laisse la tôle nue ; seule, elle s'éteint
                if (th > 330 && fl > 15e3f) { q.flamme += (std::min(1.f, q.reste * 3) - q.flamme) * std::min(1.f, dt / .8f); const float part = std::min(q.reste, borne(fl / 50e3f, .3f, 1.5f) * dt / 14); q.reste -= part; const float W = part / dt * PEINTURE * o.aire[i]; B.watts += W; verser(o.ou[i] + o.vers[i] * .02f, W); }
                else q.flamme = std::max(0.f, q.flamme - dt);
                if (q.reste < .02f) q.reste = q.flamme = 0; q.noir = std::max(q.noir, std::min(1.f, (1 - q.reste) * 2.5f)); q.noir = std::max(q.noir, .75f * borne((th - 130) / 170, 0, 1));  // roussie dès +130, cloquée vers +300 ; refroidie, la marque reste
                vif |= q.flamme > 0;
            }
            // La suie se dépose sans attendre que la tôle chauffe : un voile dans une boule de feu, puis peu à peu dans la flamme et la fumée d'à côté : noire en une demi-minute au coeur des flammes, plus tard ailleurs. Vitesses estimées.
            if (!brule && !cache) { if (monde.suie) if (const float v = monde.suie(o.ou[i], o.vers[i]); v > q.noir) q.noir += (v - q.noir) * (1 - std::exp(-dt / .08f)); if (lien > 5e3f) q.noir = std::max(q.noir, std::min(.9f, q.noir + (lien - 5e3f) / 60e3f * dt / 28)); vif |= (monde.suie && pres) || lien > 5e3f; }
            else {
                const bool frais = vert(C); const float vive = C.sorte == 0 ? vivacite(o, g, i, frais ? borne((lien - 25e3f) / 25e3f, 0, 1) : aide) : 1;  // seul le bois se couvre de charbon ; toile, gomme et plastique coulent ou se trouent
                if (!cache && q.flamme <= 0 && th > C.allume && vive > (frais ? .55f : .16f) && q.reste > C.cendre + .06f && eau < .5f) q.flamme = .05f;
                if (C.sorte == 0 && q.flamme <= 0 && th > 380 && q.reste > C.cendre) { const float part = std::min(q.reste - C.cendre, .13f * C.regression * borne((th - 300) / 300, 0, 1) * dt / std::max(parAire, 1e-4f)); q.reste -= part; B.brule += part * parAire * o.aire[i]; }  // la braise mange encore, sans flamme
                if (q.flamme > 0) {
                    q.age += dt; const float fin = borne((q.reste - C.cendre) / .15f, .1f, 1) * vive, vise = fin * borne((th - C.allume + 90) / 90, 0, 1); q.flamme += (vise - q.flamme) * std::min(1.f, dt / .8f);
                    const float part = std::min(q.reste, .5f * C.regression * borne((th - 200) / 200, 0, 1.4f) * q.flamme * (o.use.empty() ? 1 : o.use[i]) * dt / std::max(parAire, 1e-4f)); q.reste -= part;
                    if (o.mince >= 0 && q.reste < C.cendre + .2f) if (const int f = enFace(N, o.mince, i); f >= 0 && o.q[f].reste > q.reste) { const float passe = std::min(part, .5f * (o.q[f].reste - q.reste)); o.q[f].reste -= passe; q.reste += passe; }  // son côté mangé, la flamme entame l'autre : l'étoffe brûle d'un seul tenant, même posée à plat
                    const float kg = part * parAire * o.aire[i], W = kg / dt * C.combustion * .92f; B.brule += kg; B.watts += W; feu += o.aire[i];
                    if (th < C.allume - 80 || q.reste < C.cendre + (C.sorte == 5 ? .04f : 0) || eau > .6f || (vive < .14f && q.flamme < .2f) || (frais && vive < .5f)) q.flamme = 0;
                    else {
                        verser(o.ou[i] + o.vers[i] * .02f, W); lieu = lieu + c.p * W; sens = sens + c.n * W;
                        // Le front rampe sur la peau : vite vers le haut, où la flamme lèche, lentement vers le bas ; une peau déjà chaude l'appelle.
                        for (int k = o.premier[i]; k < o.premier[i + 1]; ++k) { const int j = o.voisins[k]; Case& v = o.q[j]; if (v.flamme > 0 || o.cache[j] || v.reste < C.cendre + .06f) continue;
                            const V3 e = o.ou[j] - o.ou[i]; const float d = std::max(norme(e), 1e-3f), h = e[1] / d, plan = (o.bord[j] > 1 || o.bord[i] > 1 ? 1 : .65f) * (o.vers[j][1] < -.5f ? .5f : 1), tj = std::sqrt(v.S), appel = std::min(4.f, carre(C.allume / std::max(C.allume - tj, .35f * C.allume)));
                            const float vitesse = plan * C.front * q.flamme * (h > 0 ? .5f + 1.6f * h : .5f + .3f * h) * (1 + .25f * std::max(0.f, dot(w, e) / d)) * o.bord[j] * (1 - .9f * eau) * appel; pousse.push_back({j, vitesse * dt / d}); }
                    }
                }
                q.noir = std::max(q.noir, std::max(.75f * borne((th - 130) / 220, 0, 1), borne((1 - q.reste) * 4, 0, 1)));
                vif |= q.flamme > 0;
            }
            bouge += flambait != (q.flamme > 0); const float a = o.aire[i]; noir += a * q.noir; resteS += a * q.reste; B.chaud = std::max(B.chaud, th); rouge += a * borne((th - 380) / 200, 0, 1) * (q.flamme > 0 ? .75f : 1); tranche[o.section[i]] += a * q.reste; plein[o.section[i]] += a;
        }
        // Le plus rapide des fronts qui l'atteignent compte, pas leur somme : l'ordre des cases n'y change rien.
        std::sort(pousse.begin(), pousse.end()); for (size_t k = 0; k < pousse.size(); ++k) if (k + 1 == pousse.size() || pousse[k + 1].first != pousse[k].first) { Case& v = o.q[pousse[k].first]; v.avance += pousse[k].second; if (v.avance >= 1 && eau < .5f) { v.S = std::max(v.S, carre(C.allume + 15)); v.flamme = std::max(v.flamme, .05f); vif = true; } }
        B.fend = false; if (o.mince >= 0 && !o.fendu && resteS < (C.cendre + .75f * (1 - C.cendre)) * std::max(surface, 1e-6f)) fendre(o);
        surface = std::max(surface, 1e-6f); B.recu /= surface; B.noir = noir / surface; B.reste = resteS / surface; B.rouge = rouge / surface; B.feu = feu > 0; B.portee = std::sqrt(feu / PI);
        B.faible = 1; for (int s = 0; s < o.sections; ++s) if (plein[s] > 0) B.faible = std::min(B.faible, tranche[s] / plein[s]); B.faible = brule ? borne((B.faible - C.cendre) / (1 - C.cendre), 0, 1) : 1;
        if (B.watts > 0) { B.p = lieu * (1 / B.watts); const float k = norme(sens); B.n = k > .2f * B.watts ? sens * (1 / k) : V3{}; B.rang = -1; for (int k = 0; k < n; ++k) { const int i = (o.tour + k) % n; if (o.q[i].flamme > 0) { B.rang = i; o.tour = i + 1; break; } } }
        o.neuf |= vif || o.vif; o.vif = vif; o.calme = !bouge && pousse.empty();
    }
    static EtatBrulis etat(const Morceau& o, const Case& q) { const float c = o.m.sorte >= 0 && o.m.sorte != 4 ? o.m.cendre : 0; return {octet(std::sqrt(q.S) / EtatBrulis::CHAUD), octet(q.noir), octet((1 - q.reste) / (1 - c)), octet(q.flamme)}; }
    void inscrire(std::vector<Vue>& v, double t, double pas, std::vector<EtatBrulis>&& e) {
        if (!v.empty() && v.back().e == e) return;
        if (!v.empty() && t - v.back().t > 1.5 * pas) { Vue x = v.back(); x.t = t - pas; v.push_back(std::move(x)); }  // il n'a pas bougé jusque-là : l'état ne glisse pas pendant tout ce temps
        if (v.empty()) v.push_back({t - pas, 0, std::vector<EtatBrulis>(e.size())});
        v.push_back({t, ++numero, std::move(e)});
    }
    void enregistrer(double t) {
        if (t >= releveHerbe + HERBE - 1e-6) { releveHerbe = t; garderHerbe(t); }
        for (auto& o : l) if (o.neuf && o.nappe) garder(o, t);
    }
    void garder(Morceau& o, double t) {
            o.neuf = false; std::vector<EtatBrulis> e; e.reserve(o.q.size()); bool un = false; for (auto& q : o.q) { e.push_back(etat(o, q)); un |= !(e.back() == EtatBrulis{}); }
            if (un || !o.vues.empty()) inscrire(o.vues, t, 3.5 * RELEVE, std::move(e));
    }
    static size_t apres(const std::vector<Vue>& v, double t) { return size_t(std::upper_bound(v.begin(), v.end(), t, [](double a, auto& b) { return a < b.t; }) - v.begin()); }
};

Brulis::Brulis() : in_(std::make_unique<Interne>()) {}
Brulis::~Brulis() = default; Brulis::Brulis(Brulis&&) noexcept = default; Brulis& Brulis::operator=(Brulis&&) noexcept = default;

void Brulis::declarer(int g, const Matiere& m, const Corps& c, int parent, V3 cn, float cd, int cote) {
    auto& l = in_->l; if (int(l.size()) <= g) l.resize(g + 1);
    auto& o = l[g]; o = {}; o.la = true; o.m = m; o.c = c; o.rayon = norme(c.demi); o.parent = parent; o.cn = cn; o.cd = cd; o.cote = cote;
    if (parent >= 0 && l[parent].nappe) { in_->ouvrir(g); o.vif = l[parent].vif; o.b = l[parent].b; o.b.brule = 0; }
    if (parent >= 0 && !l[parent].recus.empty()) { o.recus = l[parent].recus; o.du = l[parent].du; in_->attend(g); }  // il a traversé la boule avec lui
}
const Brulis::Corps* Brulis::corps(int g) const { return g >= 0 && size_t(g) < in_->l.size() && in_->l[g].la ? &in_->l[g].c : nullptr; }
void Brulis::pleuvoir(float herbe, float reste) { in_->rosee = herbe; in_->averse = reste; }
void Brulis::terre(std::function<float(float, float)> f) { in_->terre = std::move(f); }
float Brulis::sol(float x, float z) const { return in_->solEn(x, z); }
void Brulis::avancer(double t, float dt, const Monde& m, int part, int parts) { in_->avancer(t, dt, m, part, parts); }
void Brulis::recevoir(Gaz&& g, const Monde& m) { in_->recevoir(std::move(g), m); }
void Brulis::digerer(double t, const Monde& m) { in_->digerer(t, m); }
void Brulis::sansEtaler(bool x) const { in_->entier = x; }
double Brulis::chaleurDuDehors(int g) const { return g >= 0 && size_t(g) < in_->l.size() ? in_->l[g].joules : 0; }
float Brulis::sec(V3 p) { return Interne::allant(Interne::brinsMorts(int(std::floor(p[0] / DalleBrulis::PAS)), int(std::floor(p[2] / DalleBrulis::PAS)))); }
int Brulis::parts() const { return in_->entier ? PARTS : PARTS * int(std::clamp(1 + in_->faites / 9000, 1L, 4L)); }  // une caisse entière en a six mille
const Brulis::Bilan& Brulis::bilan(int g) const { static const Bilan rien; return g >= 0 && size_t(g) < in_->l.size() ? in_->l[g].b : rien; }
int Brulis::touche() const { return in_->touche; }
bool Brulis::couverte(int g, int i) const { auto& c = in_->l[g].cache; return size_t(i) < c.size() && c[i]; }
bool Brulis::vivant() const { if (!in_->chaudes.empty() || !in_->bois.empty() || !in_->reste.empty()) return true; for (auto& o : in_->l) if (o.vif) return true; return false; }
void Brulis::eteindre(int g) { auto& o = in_->l[g]; o.calme = false; in_->refroidir(g); if (!o.recus.empty()) o.recus.push_back({nullptr, {}}); o.b.feu = false; o.b.watts = 0; o.neuf = true; }
void Brulis::enregistrer(double t) { in_->enregistrer(t); }
void Brulis::oublierAvant(double t) { auto oublier = [t](auto& o) { size_t k = 0; while (k + 1 < o.vues.size() && o.vues[k + 1].t < t) ++k; if (k > 20) o.vues.erase(o.vues.begin(), o.vues.begin() + k); }; for (auto& o : in_->l) oublier(o); for (auto& d : in_->dalles) oublier(*d);
    auto& f = in_->fumees; size_t k = 0; while (k + 1 < f.size() && f[k + 1].first < t) ++k; f.erase(f.begin(), f.begin() + k); }

const NappeBrulis* Brulis::nappe(int g) const { return g >= 0 && size_t(g) < in_->l.size() ? in_->l[g].nappe.get() : nullptr; }
namespace {
template <class V> uint64_t numeroDe(const V& v, size_t k, double t) {
    if (k == 0 || (!v[k - 1].numero && t <= v[k - 1].t)) return 0; if (k == v.size() || v[k].e == v[k - 1].e) return v[k - 1].numero;
    return (v[k].numero << 8 | uint64_t(borne(float((t - v[k - 1].t) / (v[k].t - v[k - 1].t)), 0, 1) * 254 + 1)) | uint64_t(1) << 63;
}
template <class V> bool lireVues(const V& v, size_t k, double t, EtatBrulis* e) {
    if (k == 0) return false; auto& A = v[k - 1].e; if (k == v.size()) { std::copy(A.begin(), A.end(), e); return v[k - 1].numero > 0; }
    auto& B = v[k].e; const int f = int(borne(float((t - v[k - 1].t) / (v[k].t - v[k - 1].t)), 0, 1) * 254 + 1); auto entre = [&](uint8_t a, uint8_t b) { return uint8_t((a * (255 - f) + b * f + 127) / 255); };
    for (size_t i = 0; i < A.size(); ++i) e[i] = {entre(A[i].chaleur, B[i].chaleur), entre(A[i].charbon, B[i].charbon), entre(A[i].mange, B[i].mange), entre(A[i].flamme, B[i].flamme)};
    return true;
}
}  // namespace
uint64_t Brulis::numero(int g, double t) const { if (!nappe(g)) return 0; auto& v = in_->l[g].vues; return numeroDe(v, Interne::apres(v, t), t); }
bool Brulis::lire(int g, double t, EtatBrulis* e) const { if (!nappe(g)) return false; auto& v = in_->l[g].vues; return lireVues(v, Interne::apres(v, t), t, e); }
void Brulis::atteints(double t, std::vector<int>& s) const { for (size_t g = 0; g < in_->l.size(); ++g) if (numero(int(g), t)) s.push_back(int(g)); }
// Le bois donne ses gaz par ses arêtes et ses joints : la case du bord d'une planche les y porte. Le bout d'un morceau n'en est pas un, une planche se compte en plusieurs morceaux bout à bout.
static float auJoint(const NappeBrulis& N, int i, V3& p) {
    int f = 0; while (f < 5 && i >= N.debut[f + 1]) ++f; const int k = f / 2, axe[2]{(k + 1) % 3, (k + 2) % 3}, r = i - N.debut[f], ou[2]{r % N.n[axe[0]], r / N.n[axe[0]]}; float joint = 0;
    const int grand = N.demi[0] >= N.demi[1] && N.demi[0] >= N.demi[2] ? 0 : N.demi[1] >= N.demi[2] ? 1 : 2;
    for (int d = 0; d < 2; ++d) { const int a = axe[d], n = N.n[a]; if (a == grand) continue; const float pas = 2 * N.demi[a] / n; if (n == 1) { if (pas < .05f) joint = 1; continue; }  // le chant d'une planche mince est tout entier une arête
        if (ou[d] == 0 || ou[d] == n - 1) { joint = 1; p = p + N.axes[a] * ((ou[d] ? .5f : -.5f) * pas); } }
    return joint;
}
void Brulis::flammes(double t, std::vector<FlammeBrulis>& s, bool aussiHerbe) const {
    std::vector<EtatBrulis> e; for (size_t g = 0; g < in_->l.size(); ++g) { auto& o = in_->l[g]; if (o.m.sorte < 0 || !numero(int(g), t)) continue; e.resize(o.q.size()); lire(int(g), t, e.data());
        for (size_t i = 0; i < e.size(); ++i) if (e[i].flamme) { auto& c = o.nappe->cases[i]; const float f = e[i].flamme / 255.f; FlammeBrulis x{int(g), int(i), c.p, c.n, c.taille, (o.m.sorte == 4 ? PEINTURE / 14 : .46f * o.m.regression * o.m.combustion) * o.aire[i] * f, f, o.m.sorte == 4 ? .8f : o.m.suie};
            if (o.m.sorte == 0 && !o.c.rond) x.arete = auJoint(*o.nappe, int(i), x.p); s.push_back(x); } }
    if (!aussiHerbe) return;
    std::vector<DalleBrulis> h; herbe(t, h); const int C = DalleBrulis::COTE; for (auto& d : h) for (int i = 0; i < C * C; ++i) if (d.cases[i].flamme) { const float f = d.cases[i].flamme / 255.f, P = DalleBrulis::PAS; s.push_back({-1, i, in_->brin(d.x * C + i % C, d.z * C + i / C), {0, 1, 0}, P, 1.5f * f / Interne::DUREE * Interne::CHARGE * Interne::CHALEUR * P * P, f, .1f}); }
}
void Brulis::fuites(double t, std::vector<FuiteFumee>& s) const {
    auto& f = in_->fumees; const auto i = std::upper_bound(f.begin(), f.end(), t, [](double a, auto& b) { return a < b.first; }); s.clear(); if (i != f.begin()) s = std::prev(i)->second;
}
void Brulis::herbe(double t, std::vector<DalleBrulis>& s) const {
    for (auto& p : in_->dalles) { const size_t k = Interne::apres(p->vues, t); const uint64_t n = numeroDe(p->vues, k, t); if (!n) continue; s.push_back({p->x, p->z, n, std::vector<EtatBrulis>(p->q.size())}); lireVues(p->vues, k, t, s.back().cases.data()); }
}
int Brulis::chaufferHerbe(V3 p, float rayon, float flux, float dt, bool bref) {
    const float P = DalleBrulis::PAS; const int n = int(rayon / P), i = int(std::floor(p[0] / P)), j = int(std::floor(p[2] / P)); int r = 0; for (int b = -n; b <= n; ++b) for (int a = -n; a <= n; ++a) if (a * a + b * b <= n * n) r = std::max(r, in_->tiedir(i + a, j + b, flux, dt, bref)); return r;
}
void Brulis::eteindreHerbe(const std::function<bool(V3)>& soufflee) {
    // La chaleur que ces flammes donnaient autour d'elles part avec elles : sans cela elle les rallumait au tour suivant.
    auto milieu = [](int64_t k) { return V3{(signe(k >> 42) + .5f) * CUBE, (signe(k >> 21) + .5f) * CUBE, (signe(k) + .5f) * CUBE}; };
    for (auto* T : {&in_->lueur, &in_->prochaine}) for (auto& x : T->l) if ((x.second.tout > 0 || x.second.objet > 0) && soufflee(milieu(x.first))) x.second = {};
    for (auto* T : {&in_->vus, &in_->foyers, &in_->gazon}) for (auto& x : T->l) if (x.second.second > 0 && soufflee(x.second.first)) x.second.second = 0;
    for (auto [d, k] : in_->chaudes) { auto& o = *in_->dalles[d]; Interne::Case& q = o.q[k]; const int C = DalleBrulis::COTE; if (q.flamme > 0 && soufflee(in_->brin(o.x * C + k % C, o.z * C + k / C))) { q.flamme = 0; q.S = std::min(q.S, 150.f); q.reste = std::min(q.reste, .99f); o.neuf = true; } }
}
size_t Brulis::octets() const { size_t n = 0; for (auto& o : in_->l) { for (auto& v : o.vues) n += v.e.size() * sizeof(EtatBrulis) + sizeof v; n += o.q.size() * 80; } for (auto& d : in_->dalles) { n += d->q.size() * sizeof(Interne::Case); for (auto& v : d->vues) n += v.e.size() * sizeof(EtatBrulis) + sizeof v; } return n; }

}  // namespace sm
