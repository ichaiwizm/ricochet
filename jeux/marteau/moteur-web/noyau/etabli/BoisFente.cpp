#include "BoisFente.hpp"
#include <algorithm>
#include <unordered_map>

namespace etabli::bois {
using namespace casse;
namespace {
constexpr double TENACITE = .5e6, COIN = 2.2, TETE = .6, FROTTEMENT = .4, MAILLE = .003;  // Pa√m ; pression au passage de la pointe sur pression de tenue : réglée pour un seuil à 8 diamètres du bout (l'Eurocode 5 en demande 10 sans avant-trou) ; part que la tête noyée ajoute (supposé) ; bois sur acier
constexpr int RANGS = 7; constexpr double LEVRE = 3e-4;
constexpr double PAS_MAILLE[] = {.0012, .0013, .0011, .00125, .0014, .0012, .0015, .0012, .0016, .0013};
}

double Planche::Fente::lieu(double x, double y) const {
    double a = borne((x - x0) / (x1 - x0) * (n - 1), 0, n - 1.0001), b = borne((y - y0) / (y1 - y0) * (m - 1), 0, m - 1.0001); int i = int(a), j = int(b); a -= i; b -= j;
    auto q = [&](int u, int v) { return double(z[size_t(v) * n + u]); }; return (q(i, j) * (1 - a) + q(i + 1, j) * a) * (1 - b) + (q(i, j + 1) * (1 - a) + q(i + 1, j + 1) * a) * b;
}
double Planche::Fente::ouverture(double x) const {
    double s = clou > pointe ? 1 : -1, L = std::fabs(clou - pointe), k = (x - pointe) * s / std::max(L, 1e-4); if (k <= 0) return 0; return ecart * (k < 1 ? .5 * k * k * (3 - k) : 1 + 1.5 * (k - 1));
}
namespace {
/// Une peau en longs triangles minces ne se fend pas proprement : aucune arête ne reste plus longue que `but`. Le solide reste fermé.
void affiner(Solide& s, double but) {
    auto cle = [](uint32_t a, uint32_t b) { return a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; };
    for (int tour = 0; tour < 40; ++tour) {
        std::unordered_map<uint64_t, uint32_t> mp, ma; auto l2 = [&](uint32_t a, uint32_t b) { const D3 q = s.p[a] - s.p[b]; return point(q, q) * (1 + 1e-9 * ((a ^ b) & 255)); };
        for (auto& t : s.t) { int m = 0; double l = 0; for (int k = 0; k < 3; ++k) if (const double q = l2(t.p[k], t.p[(k + 1) % 3]); q > l) { l = q; m = k; } if (l < but * but) continue; const uint32_t i = t.p[m], j = t.p[(m + 1) % 3]; if (mp.emplace(cle(i, j), uint32_t(s.p.size())).second) s.p.push_back((s.p[i] + s.p[j]) * .5); }
        if (mp.empty()) return;
        std::vector<Tri> n; n.reserve(s.t.size() * 2); std::vector<Tri> pile; for (auto& t0 : s.t) { pile.push_back(t0); while (!pile.empty()) { const Tri t = pile.back(); pile.pop_back(); int m = -1; double l = 0; for (int k = 0; k < 3; ++k) if (mp.count(cle(t.p[k], t.p[(k + 1) % 3]))) if (const double q = l2(t.p[k], t.p[(k + 1) % 3]); q > l) { l = q; m = k; }
            if (m < 0) { n.push_back(t); continue; } const int b = (m + 1) % 3, c = (m + 2) % 3; const uint32_t P = mp[cle(t.p[m], t.p[b])]; auto [it, neuf] = ma.emplace(cle(t.a[m], t.a[b]), uint32_t(s.a.size()));
            if (neuf) { Attribut x = s.a[t.a[m]]; const Attribut y = s.a[t.a[b]]; x.n = V3(unite(W(x.n) + W(y.n), W(x.n))); x.t = V3(unite(W(x.t) + W(y.t), W(x.t))); x.u = (x.u + y.u) / 2; x.v = (x.v + y.v) / 2; x.libre = (x.libre + y.libre) / 2; s.a.push_back(x); }
            const uint32_t A = it->second; pile.push_back({{t.p[m], P, t.p[c]}, {t.a[m], A, t.a[c]}, t.m}); pile.push_back({{P, t.p[b], t.p[c]}, {A, t.a[b], t.a[c]}, t.m}); } }
        s.t.swap(n);
    }
}
}  // namespace
void Planche::fermer() {
    affiner(entier, .016);
    x0 = y0 = z0 = 1e9; x1 = y1 = z1 = -1e9; for (auto& q : entier.p) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); z0 = std::min(z0, q.z); z1 = std::max(z1, q.z); }
}

Danger danger(const Planche& P, W e, double d, double L, double noyee) {
    Danger r; double a0 = e.x - P.x0, a1 = P.x1 - e.x; r.cote = a1 < a0 ? 1 : -1; r.bout = std::max(.001, std::min(a0, a1)); r.bord = std::max(.001, std::min(e.z - P.z0, P.z1 - e.z));
    double serre = 54.12e6 * std::pow(double(P.bois.densite), 2.5) / (FROTTEMENT * 3.14159265);  // pression radiale qui explique la tenue mesurée
    double part = borne(L / (.8 * (P.y1 - P.y0)), 0, 1); r.pousse = serre * d * COIN * part * (1 + TETE * borne(noyee / .002, 0, 1));
    double k = std::min(2.5, 1 + .35 * r.bout / r.bord); if (r.bout > 4 * r.bord + 20 * d) k = 1e-3;  // trop loin du bout : la fissure reste prise des deux côtés
    r.tient = TENACITE * std::sqrt(3.14159265 * r.bout) / 2.6 / k * (.8 + .4 * hasard(P.graine, uint32_t(int(e.x * 2000)), uint32_t(int(e.z * 2000)))); return r;
}

namespace {
/// Suit le fil depuis le clou, vers les deux bouts, à sept hauteurs.
Planche::Fente tracer(const Planche& P, W e, int cote) {
    Planche::Fente f; f.x0 = P.x0 - .002; f.x1 = P.x1 + .002; f.y0 = P.y0; f.y1 = P.y1; f.n = std::max(8, int((f.x1 - f.x0) / MAILLE)) + 1; f.m = RANGS; f.z.assign(size_t(f.n) * f.m, 0); f.graine = melange(P.graine, uint32_t(int(e.x * 4000)), uint32_t(int(e.z * 4000)));
    double h = (f.x1 - f.x0) / (f.n - 1); int c = int(borne(std::round((e.x - f.x0) / h), 0, f.n - 1));
    auto pente = [&](double x, double y, double z) { float q[3] = {1, 0, 0}, n = 0; if (P.fil) P.fil(float(borne(x, P.x0, P.x1)), float(y), float(borne(z, P.z0, P.z1)), q, n); double s = q[2] / std::max(.2f, q[0]);
        if (P.cerne) {  // le bois de printemps cède avant le bois d'été : là où les cernes coupent la face, la fente les longe
            const float X = float(borne(x, P.x0, P.x1)), Y = float(y), Z = float(borne(z, P.z0, P.z1)), e = 1.5e-3f; const double a = P.cerne(X + 4 * e, Y, Z) - P.cerne(X - 4 * e, Y, Z), b = P.cerne(X, Y + e, Z) - P.cerne(X, Y - e, Z), c = P.cerne(X, Y, Z + e) - P.cerne(X, Y, Z - e), g = b * b + c * c;
            if (g > 1e-6 && std::fabs(c) > 1e-4) { const double suit = std::sqrt(c * c / g); s += (borne(-a / (4 * c), -.3, .3) - s) * suit; } }
        return borne(s, -.5, .5); };  // plus raide, la fente casse les fibres au lieu de les suivre
    // À moins de 3 mm du chant, les dernières fibres cassent en travers : la fente sort d'un coup.
    auto chant = [&](double z) { for (int q : {-1, 1}) { const double reste = q < 0 ? z - P.z0 : P.z1 - z, large = std::min(.003, .7 * (q < 0 ? e.z - P.z0 : P.z1 - e.z)); if (reste < large) { const double r = large - (large - reste) * 3; return borne(q < 0 ? P.z0 + r : P.z1 - r, P.z0 - .02, P.z1 + .02); } } return z; };
    const double haut = (f.y1 - f.y0) / (f.m - 1); for (int j = 0; j < f.m; ++j) f.z[size_t(j) * f.n + c] = float(e.z);
    for (int s : {-1, 1}) { double z[RANGS], t[RANGS]; for (double& q : z) q = e.z; int dehors = 0;
        for (int i = c + s; i >= 0 && i < f.n; i += s) { const double x = f.x0 + i * h;
            for (int j = 0; j < f.m; ++j) t[j] = z[j] + (dehors ? dehors * .0012 : s * h * pente(x - s * h * .5, borne(f.y0 + haut * j, P.y0 + 5e-4, P.y1 - 5e-4), z[j]));
            // un seul front : ce qui contourne un nœud d'un côté entraîne le reste de l'épaisseur
            for (int j = 0; j < f.m; ++j) z[j] = t[j] * .5 + .25 * (t[std::max(0, j - 1)] + t[std::min(f.m - 1, j + 1)]); const int m = f.m / 2; for (int j = m + 1; j < f.m; ++j) z[j] = borne(z[j], z[j - 1] - .3 * haut, z[j - 1] + .3 * haut); for (int j = m - 1; j >= 0; --j) z[j] = borne(z[j], z[j + 1] - .3 * haut, z[j + 1] + .3 * haut);
            for (int j = 0; j < f.m; ++j) { const double q = chant(z[j]); f.z[size_t(j) * f.n + i] = float(q); if (!dehors && q != z[j]) dehors = q < z[j] ? -1 : 1; } } }  // entré dans les 3 derniers mm, le front sort sans revenir : jamais une fente qui frôle le chant
    f.zmin = *std::min_element(f.z.begin(), f.z.end()); f.zmax = *std::max_element(f.z.begin(), f.z.end());
    f.clou = e.x; f.bouche = cote > 0 ? P.x1 : P.x0; f.pointe = f.bouche; f.bras[0] = e.z - P.z0; f.bras[1] = P.z1 - e.z; return f;
}
/// Jusqu'où une ouverture donnée au clou fait courir la fente : poutres encastrées au fond, énergie de rupture doublée par les fibres qui pontent la fente (supposé).
double courir(const Planche& P, const Planche::Fente& f, double w) {
    double H = 1 / (1 / std::pow(std::max(f.bras[0], .002), 3) + 1 / std::pow(std::max(f.bras[1], .002), 3)); return std::pow(3 * P.bois.ligne * H * w * w / (8 * 2 * P.bois.rupture), .25);
}
Fendu pousser(Planche& P, uint32_t k, double w) {
    auto& f = P.fentes[k]; Fendu r; r.fente = k; if (w <= f.ecart || f.nette) return r;
    double L = courir(P, f, w), s = f.bouche > f.clou ? -1 : 1, avant = std::fabs(f.pointe - f.bouche), x = f.clou, fin = f.clou + s * L, ym = .5 * (P.y0 + P.y1); bool sort = false;
    for (double d = 0; d < L; d += MAILLE) { x = f.clou + s * d; if (x <= P.x0 || x >= P.x1) { sort = true; break; } double z = f.lieu(x, ym); if (z <= P.z0 + 5e-4 || z >= P.z1 - 5e-4) { sort = true; break; }
        if (P.fil) { float q[3], n = 0; P.fil(float(x), float(ym), float(z), q, n); if (n > .55f && w < .004) { fin = x; break; } } }  // un nœud arrête une fente peu ouverte
    if (!sort && (fin - P.x0 < .12 * (P.x1 - P.x0) || P.x1 - fin < .12 * (P.x1 - P.x0)) && std::fabs(fin - f.clou) > .5 * (P.x1 - P.x0)) sort = true;  // il ne reste presque rien à ouvrir
    if (!sort && w > .006) { sort = true; x = s > 0 ? P.x1 : P.x0; }  // à six millimètres d'ouverture, les dernières fibres lâchent d'un coup (supposé)
    f.ecart = w; if (std::fabs(fin - f.bouche) > avant) f.pointe = fin; if (sort) { f.nette = true; f.pointe = x; }
    double L1 = std::fabs(f.pointe - f.bouche); r.energie = P.bois.rupture * (P.y1 - P.y0) * std::max(0., L1 - avant); f.energie += r.energie; r.longueur = L1; r.quoi = sort ? Fendu::Separe : Fendu::Ouvre; r.lieu = {f.clou, P.y1, f.lieu(f.clou, P.y1)};
    int n = std::max(2, int(L1 / .002)); for (int i = 0; i <= n; ++i) { double q = f.bouche + (f.pointe - f.bouche) * i / n; r.ligne.push_back({q, P.y1, f.lieu(q, P.y1)}); }
    return r;
}
/// Un maillage refusé se retente : la nappe se décale vers l'intérieur de quelques dixièmes de mm, puis perd sa rugosité, puis ne suit plus le fil que d'une seule ligne dans l'épaisseur.
Nappe nappe(const Planche& P, const Planche::Fente& f, const std::string& m, int essai = 0) {
    static constexpr double DECALE[] = {0, 4e-5, -4e-5, 2.5e-4, 5e-4, 8e-4, 1.1e-3, 3e-4, 7e-4, 1.2e-3}; const double decale = DECALE[std::min(essai, 9)] * (f.bras[0] < f.bras[1] ? 1 : -1), rude = essai < 4 ? 1 : essai < 6 ? .5 : .15; const bool simple = essai >= 7;
    const Cerne cerne = essai < 6 ? P.cerne : nullptr; Nappe c; c.o = {}; c.u = {1, 0, 0}; c.v = {0, 1, 0}; c.n = {0, 0, 1}; c.matiere = m; c.pas = PAS_MAILLE[std::min(essai, 9)]; c.hmin = f.zmin - .0034; c.hmax = f.zmax + .0034; uint32_t g = f.graine;
    c.h = [&f, g, decale, rude, simple, cerne](double x, double y) {  // la déchirure saute d'une fibre à l'autre : longue dans le fil, courte en travers
        double z = 0; if (simple) { for (int j = 0; j < 5; ++j) z += f.lieu(x, f.y0 + (f.y1 - f.y0) * (.1 + .2 * j)) / 5; } else z = f.lieu(x, y);
        if (cerne) {  // d'une année à l'autre la déchirure change de plan : des marches qui suivent les cernes
            const double an = cerne(float(x), float(y), float(z)), n = std::floor(an), t = borne((an - n - .7) / .3, 0, 1); auto pas = [&](double k) { return double(hasard(g, 71, uint32_t(int(k)))) - .5; }; z += rude * .0007 * (pas(n) + (pas(n + 1) - pas(n)) * t * t * (3 - 2 * t)); }
        return z + decale + rude * (.0008 * bruit(x / .038, y / .009, g) + .0004 * bruit(x / .015, y / .003, g + 1) + .00016 * bruit(x / .006, y / .0011, g + 2)); };
    return c;
}
}  // namespace

Fendu fendre(Planche& P, W e, double d, double L, double noyee) {
    Fendu r; double ep = P.y1 - P.y0, part = borne(L / ep, 0, 1); int k = fenteProche(P, e, d);
    if (k >= 0) {  // un clou dans la fente fait coin : elle s'ouvre là où il est de trois quarts de son diamètre (supposé), donc bien davantage à la bouche
        const auto& f = P.fentes[k]; const double ici = f.ecart > 0 ? borne(f.ouverture(e.x) / f.ecart, .25, 1) : 1, coin = std::fabs(e.x - f.clou) > 3 * d ? .75 * d * part / ici : 0;
        return pousser(P, uint32_t(k), std::max({f.ecart + .05 * d, d * (.15 + .3 * part), coin})); }
    Planche::Gerce* deja = nullptr; for (auto& g : P.gerces) if (norme(g.ou - e) < d) deja = &g;
    Danger g = danger(P, e, d, L, noyee); double q = g.rapport(); if (deja) q *= 1 + .3 * std::max(0., L - deja->depuis) / ep;  // le fond de la gerce court un peu à chaque coup (supposé)
    if (q < .8) return r;
    if (q < 1 || L < .5 * ep) {
        const double l = std::min(g.bout, .004 + .03 * (q - .75) + L * .4); if (deja && l < deja->longueur + .001) return r;
        if (!deja) { P.gerces.push_back({e, L, 0}); deja = &P.gerces.back(); } r.energie = P.bois.rupture * (l - deja->longueur) * .003; deja->longueur = l;
        Planche::Fente f = tracer(P, e, g.cote); r.quoi = Fendu::Gerce; r.lieu = e; r.longueur = l; int n = std::max(2, int(l / .001)); for (int i = 0; i <= n; ++i) { double x = borne(e.x + g.cote * (d * .4 + l * i / n), P.x0, P.x1); r.ligne.push_back({x, P.y1, f.lieu(x, P.y1)}); } return r;
    }
    if (P.fentes.size() >= 3) return r;
    P.fentes.push_back(tracer(P, e, g.cote)); return pousser(P, uint32_t(P.fentes.size() - 1), d * (.12 + .2 * part));
}
void retenir(Planche& P, uint32_t k) {
    if (k >= P.fentes.size()) return; auto& f = P.fentes[k]; f.nette = false; f.pointe = f.bouche + .93 * (f.pointe - f.bouche); f.graine = melange(f.graine, 11);
}
Fendu ecarter(Planche& P, uint32_t k, double w) { return k < P.fentes.size() ? pousser(P, k, w) : Fendu{}; }
int fenteProche(const Planche& P, W p, double R) {
    int m = -1; double d = R; for (size_t k = 0; k < P.fentes.size(); ++k) { auto& f = P.fentes[k]; double a = std::min(f.bouche, f.pointe), b = std::max(f.bouche, f.pointe); if (p.x < a - R || p.x > b + R) continue; double q = std::fabs(p.z - f.lieu(borne(p.x, a, b), P.y1)); if (q < d) { d = q; m = int(k); } } return m;
}

void habiller(Forme& f, const Planche& P, const std::string& matiere) {
    for (auto& l : f.lots) if (l.matiere == matiere) for (uint32_t i = l.debut; i < l.debut + l.nombre; ++i) { auto& s = f.sommets[f.indices[i]]; float q[3] = {1, 0, 0}, n = 0; if (P.fil) P.fil(s.p.x, s.p.y, s.p.z, q, n);
        W t{q[0], q[1], q[2]}; s.t = unite(t - W(s.n) * dot(t, s.n), {1, 0, 0}); s.u = s.p.x / .6f + .5f; s.v = s.p.y / .15f; }
}
namespace {
/// Une fibre qui tient encore aux deux lèvres d'une fente ouverte : elle traverse en biais, sous la face.
struct Echarde { W de, a; double large, haut, fleche; };
void echardes(const Planche& P, const Planche::Fente& f, const Nappe& c, double a, std::vector<Echarde>& l) {
    const double s = f.pointe > f.bouche ? 1 : -1; double x = f.clou + s * .012; uint32_t k = 0;
    while ((f.pointe - x) * s > .006 && l.size() < 40) { ++k; auto h = [&](uint32_t q) { return double(hasard(f.graine, 900 + k, q)); }; const double w = f.ouverture(x), L = (.006 + .014 * h(1)) * (.6 + .4 * borne(w / .001, 0, 1)), fin = x + s * L;
        if (w > 1.5e-4 && w < .003 && h(2) < .75) { const bool sens = h(3) < .5; const double y = P.y1 - .0004 - .0035 * h(4) * h(4), y2 = y - .0012 * h(5); auto levre = [&](double X, double Y, bool plus) { const double o = f.ouverture(X); return c.h(X, Y) + (plus ? (1 - a) * o + 2.5e-4 : -a * o - 2.5e-4); };
            l.push_back({{x, y, levre(x, y, sens)}, {fin, y2, levre(fin, y2, !sens)}, .0003 + .0005 * h(6), .0003 + .0009 * h(7), .0004 * (h(8) - .5)}); }
        x += s * (.002 + .011 * h(9)); }
}
void tendre(Forme& f, const Echarde& e, const std::string& matiere) {
    constexpr int N = 7; const uint32_t b = uint32_t(f.sommets.size()), d = uint32_t(f.indices.size()); const W v = e.a - e.de, t = unite(v), c = unite(cross(t, {0, 1, 0})), h = cross(c, t);
    for (int i = 0; i <= N; ++i) { const double u = double(i) / N, g = .45 + .55 * std::sin(3.14159265 * u); const W p = e.de + v * u + h * (e.fleche * 4 * u * (1 - u)); for (int k = 0; k < 4; ++k) { const W o = k == 0 ? c : k == 1 ? h : k == 2 ? -c : -h; Sommet s{}; s.p = p + o * ((k & 1 ? e.haut : e.large) * .5 * g); s.n = o; f.sommets.push_back(s); } }
    for (int i = 0; i < N; ++i) for (int k = 0; k < 4; ++k) { const uint32_t a = b + i * 4 + k, q = b + i * 4 + (k + 1) % 4; const W m = W(f.sommets[a].n) + W(f.sommets[q].n); const bool droit = dot(cross(W(f.sommets[q].p) - W(f.sommets[a].p), t), m) > 0; for (uint32_t z : droit ? std::initializer_list<uint32_t>{a, q, q + 4, a, q + 4, a + 4} : std::initializer_list<uint32_t>{a, q + 4, q, a, a + 4, q + 4}) f.indices.push_back(z); }
    const uint32_t n = uint32_t(f.indices.size()) - d; if (!f.lots.empty() && f.lots.back().matiere == matiere && f.lots.back().debut + f.lots.back().nombre == d) f.lots.back().nombre += n; else f.lots.push_back({d, n, matiere});
}
}  // namespace
bool montrer(const Planche& P, Forme& sortie, const std::string& matiere) {
    Solide s = P.entier; bool une = false; std::vector<Echarde> ponts;
    for (auto& f : P.fentes) { Nappe c; bool fait = false; const double fond = f.pointe + (f.pointe > f.bouche ? .003 : -.003), sens = f.pointe > f.bouche ? 1 : -1; int essai = 0;
        for (; essai < 10; ++essai) { c = nappe(P, f, matiere, essai); c.h = [brute = c.h, fond, sens](double x, double y) { return brute((x - fond) * sens > 0 ? fond : x, y); };  // passé le fond, la nappe file droit : elle ne sort pas du chant là où rien n'est ouvert
            if ((fait = fissurer(s, c, [&](double x, double) { return std::min(f.ouverture(x), LEVRE); }))) break; }
        if (!fait) continue; une = true;
        // Les lèvres sont coupées presque bord à bord, puis tout le bois s'écarte avec elles : ni veine étirée, ni marche à la surface
        double H0 = std::pow(f.bras[1], 3), H1 = std::pow(f.bras[0], 3), a = H0 / (H0 + H1);  // le bras le plus mince plie le plus
        for (auto& p : s.p) { const double w = f.ouverture(p.x) - LEVRE; if (w <= 0) continue; p.z += (p.z < c.h(p.x, p.y) ? -a : 1 - a) * w; }
        echardes(P, f, c, a, ponts); }
    if (!une) return false;
    uint32_t id = sortie.id, v = sortie.version; sortie = forme(s, id, v + 1); for (auto& e : ponts) tendre(sortie, e, matiere); habiller(sortie, P, matiere); return true;
}
bool separer(const Planche& P, uint32_t k, const std::string& matiere, Planche& A, Planche& B) {
    std::vector<Solide> bas, haut; bool fait = false; int essai = 0; for (; essai < 10; ++essai) { Nappe c = nappe(P, P.fentes[k], matiere, essai); bas.clear(); haut.clear(); if ((fait = couper(P.entier, c, bas, haut) && !bas.empty() && !haut.empty())) break; } if (!fait) return false;
    auto gros = [](std::vector<Solide>& l) { size_t m = 0; double v = -1; for (size_t i = 0; i < l.size(); ++i) { double q = peser(l[i]).volume; if (q > v) { v = q; m = i; } } return std::move(l[m]); };  // les miettes de maillage se perdent
    for (Planche* q : {&A, &B}) { *q = Planche{}; q->bois = P.bois; q->fil = P.fil; q->cerne = P.cerne; q->graine = melange(P.graine, q == &A ? 1u : 2u); q->entier = q == &A ? gros(bas) : gros(haut); q->fermer(); }
    return true;
}
}  // namespace etabli::bois
