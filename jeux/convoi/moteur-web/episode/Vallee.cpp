#include "Vallee.hpp"
#include "Relief.hpp"
#include "Lointain.hpp"
#include "Rafales.h"
#include "Route.h"
#include <algorithm>
#include <cmath>

namespace ep {
namespace {
constexpr float POSTE_X = -20, POSTE_U = 162, PIED = 28, HAUT = 34;   // m : où est le tireur le long de la route et en travers, où commence sa colline, sa hauteur
constexpr float OEIL = .45f;                                          // m au-dessus de la terre, allongé sur les coudes
constexpr float BOUT = 234;                                           // m : dans les gorges, la route continue sans lui
constexpr int FIN = 512, LARGE = 256; constexpr float PAS_LARGE = 16;

float travers(float x, float z) { const float p = smRoutePente(x); return (z - smRoute(x)) / std::sqrt(1 + p * p); }  // du milieu de la route, positif du côté du tireur

// Les bosses de terre au bord de la route : le long, en travers, demi-longueur, demi-largeur, hauteur.
struct Bosse { float x, u, l, e, h; };
const Bosse BOSSES[] = {{-172, -9.5f, 9, 2.808f, 2.f}, {-98, -9, 8, 2.652f, 1.85f}, {-52, 9.5f, 9, 2.73f, 1.8f}, {-14, -10, 10, 2.964f, 2.1f}, {37, 10, 8, 2.652f, 1.8f}, {78, -9, 9, 2.73f, 1.95f}, {126, -10, 10, 2.964f, 2.1f}, {166, 9.5f, 8, 2.652f, 1.8f}};

// Le point à `u` du milieu : au bord de la route, d'équerre ; loin d'elle, l'inverse de `travers`.
V3 surRoute(float x, float u) { const float p = smRoutePente(x), l = std::sqrt(1 + p * p); if (std::fabs(u) > 20) return {x, 0, smRoute(x) + u * l}; return {x - p * u / l, 0, smRoute(x) + u / l}; }

float bosses(float x, float z) {
    float r = 0;
    for (auto& b : BOSSES) {
        const V3 c = surRoute(b.x, b.u); const float p = smRoutePente(b.x), l = std::sqrt(1 + p * p), dx = x - c[0], dz = z - c[2];
        const float a = (dx + dz * p) / l / b.l, t = (dz - dx * p) / l / b.e, q = a * a + t * t;
        if (q < 1) r = std::max(r, b.h * (1 - q) * (1 - q) * (1 + .5f * q));
    }
    return r;
}

// Une ligne sur la vallée : x, u, et ce qu'elle porte. À quelle distance on en est, m, et ce qu'elle porte là.
struct Point { float x, u, v; };
// La crête : du poste elle part à droite, domine la route de flanc, puis descend en éperon. v : sa hauteur.
const Point CRETE[] = {{4, 153, 31.5f}, {34, 143, 29}, {66, 126, 27}, {97, 104, 24.5f}, {122, 80, 21}, {131, 62, 17.5f}, {129, 44, 9}, {123, 27, 0}};
// Le ravin : à gauche, assez creux pour y marcher debout sans être vu. v : sa part creusée.
const Point RAVIN[] = {{-42, 151, 0}, {-49, 142, 1}, {-60, 130, 1}, {-76, 112, 1}, {-88, 94, 1}, {-104, 74, 1}, {-119, 56, 1}, {-131, 40, 1}, {-136, 29, 1}, {-139, 19, 0}};
template <size_t N> float ligne(const Point (&l)[N], float x, float u, float& v) {
    float d2 = 1e9f; for (size_t i = 0; i + 1 < N; ++i) { const float a = l[i + 1].x - l[i].x, b = l[i + 1].u - l[i].u, t = std::clamp(((x - l[i].x) * a + (u - l[i].u) * b) / (a * a + b * b), 0.f, 1.f), p = x - l[i].x - t * a, q = u - l[i].u - t * b, e = p * p + q * q; if (e < d2) d2 = e, v = l[i].v + t * (l[i + 1].v - l[i].v); }
    return std::sqrt(d2);
}
// Les herbes hautes : une chaîne le long du sentier de droite, d'une tache à l'autre jusqu'à la route ; d'autres là où une approche débouche, et en face. Milieu, demi-tailles.
struct Tache { float x, u, a, b; };
const Tache TACHES[] = {{22, 129, 9, 10}, {28, 111, 10, 11}, {33, 92, 11, 11}, {43, 74, 11, 10}, {55, 57, 12, 10}, {68, 41, 11, 10}, {79, 26, 11, 9}, {85, 13, 9, 6}, {112, 15, 9, 7}, {-139, 13, 9, 7}, {-62, 42, 12, 9}, {-55, 23, 10, 8}, {-12, 62, 14, 9}, {4, 38, 12, 9}, {8, 17, 11, 6}, {-34, -24, 12, 8}, {48, -29, 13, 9}, {104, -27, 12, 8}, {-112, -27, 13, 8}};
float haute(float x, float z, float u) { float r = 0; for (auto& t : TACHES) { const float p = (x - t.x) / t.a, q = (u - t.u) / t.b, d = std::sqrt(p * p + q * q) + .22f * smOnde(x / 5.5f, z / 5.5f, 111) + .10f * smOnde(x / 2, z / 2, 112); r = std::max(r, lisse((1.05f - d) / .2f)); } return r; }

// Les bords : une falaise tout autour, que personne ne monte ; la route entre et sort par deux gorges. m, hors du fond : positif au-delà du pied.
float dehors(float x, float z, float u) {
    const float a = u - 188 - 7 * smOnde(x / 26, 1.5f, 91) - 2 * smOnde(x / 7, 4.5f, 92), b = -u - 84 - 9 * smOnde(x / 29, 2.5f, 93) - 2 * smOnde(x / 8, 5.5f, 94);
    const float c = std::min(std::fabs(x) - 213 - 5 * smOnde(z / 23, 3.5f, 95) - 1.5f * smOnde(z / 7, 6.5f, 96), std::fabs(u) - 13.5f - 2 * smOnde(x / 13, 7.5f, 97));
    return std::max({a, b, c});
}

// Où l'on grimpe, la paroi reste d'un seul tenant sous les saillies. Départ, direction, longueur.
struct Montee { float x, u, dx, du, course; uint32_t g; };
const Montee MONTEES[] = {{66, 101, 5, 8.5f, 26, 5}, {97, 78, 6, 7, 28, 6}, {105, 54, 24, 4, 24, 7} /* de l'herbe haute à la crête */, {-76, 112, 1.2f, -1, 8, 8}, {-104, 74, 1.2f, -1, 8, 9}, {-111, 65.5f, -1.2f, 1, 8, 10} /* hors du ravin */};
float horsMontee(float x, float u) { float r = 1; for (auto& m : MONTEES) { const float l = std::hypot(m.dx, m.du), a = m.dx / l, b = m.du / l, t = std::clamp((x - m.x) * a + (u - m.u) * b, -2.f, m.course + 2); r = std::min(r, lisse((std::hypot(x - m.x - t * a, u - m.u - t * b) - 3.2f) / 3)); } return r; }

float relief(float x, float z) {
    const float u = travers(x, z), loin = std::max(std::fabs(x), std::fabs(z)), ouvre = 15 * lisse((std::fabs(x) - 185) / 45);
    float h = 0;
    if (u >= 0) {
        const float s = u - PIED - ouvre - 4 * smOnde(x / 37, 3.5f, 11) * lisse((std::fabs(x - POSTE_X) - 25) / 40), L = POSTE_U - PIED;
        if (s > 0) {
            const float t = std::min(s / L, 1.f), q = (x - POSTE_X) / 78, colline = .42f + .58f * std::exp(-q * q);
            h = HAUT * colline * t * (.35f + .65f * t);
            h += 1.1f * bruit(x / 27, z / 27, 21) * lisse(s / 45) * lisse((std::fabs(x - POSTE_X) - 16) / 40);
            h += (70 + 75 * bruit(x / 420, z / 420, 31)) * lisse((s - 150) / 800) + 9 * bruit(x / 90, z / 90, 41) * lisse((s - 160) / 120);
        }
    } else {
        const float s = -u - 15 - ouvre - 4 * smOnde(x / 31, 9.5f, 12);
        if (s > 0) {
            h = (6 + 3 * bruit(x / 55, z / 55, 51)) * lisse(s / 24);
            h += (17 + 13 * bruit(x / 120, z / 120, 61)) * lisse((s - 22) / 130) + 1.2f * bruit(x / 21, z / 21, 71) * lisse(s / 30);
            h += (95 + 95 * bruit(x / 380, z / 380, 81)) * lisse((s - 140) / 850);
        }
    }
    if (loin < 230 && u > 0) {
        float v; if (float r = ligne(CRETE, x, u, v); r < 24) { r += 2.3f * pans(x, z, 7.5f, 1) * lisse((r - 5) / 3) * horsMontee(x, u) * lisse((std::fabs(x - smSentier(u, 1)) - 5) / 4); h += std::max(0.f, v - h) * (1 - lisse((r - 4.2f) / 16)); }
        if (float r = ligne(RAVIN, x, u, v); r < 10 && v > 0) { r += .75f * pans(x, z, 3.6f, 2) * lisse((r - 1.5f) / .8f) * (1 - lisse((r - 4.5f) / 3)) * horsMontee(x, u); const float fond = std::max(0.f, h - 2.9f * v), berge = fond + 3.4f * v; h = r < 4.2f ? fond + (berge - fond) * lisse((r - 1.5f) / 2.7f) : berge + (h - berge) * lisse((r - 4.2f) / 5.8f); }
    }
    if (loin < 260) h = std::max(h, bosses(x, z));
    if (loin < 300) if (const float d = dehors(x, z, u); d > 0) {  // une falaise en deux ressauts, cassée en piliers qui avancent, reculent et ne montent pas tous aussi haut
        float haut; const float e = std::max(0.f, d + 1.9f * pans(x, z, 8.5f, 3, &haut) * lisse(d / .8f) + .6f * pans(x, z, 3.4f, 4)), H = 10 + 3.6f * smOnde(x / 40, z / 40, 98) + 2.2f * haut * (1 - lisse((d - 6) / 7)); h += H * (.55f * lisse(e / 2.1f) + .45f * lisse((e - 3) / 2.2f)); }
    if (loin > 300) h += lointain(x, z, std::fabs(u));
    return h > .004f ? h : 0;
}
}  // namespace
float reliefVallee(float x, float z) { return relief(x, z); }

std::shared_ptr<const Vallee> vallee(const sm::Actif* rocher, const sm::Actif* arbre) {
    auto v = std::make_shared<Vallee>(); auto d = std::make_shared<sm::Decor>();
    const V3 poste = surRoute(POSTE_X, POSTE_U);
    // MARK: le relief
    auto& G = d->loin; G.n = LARGE; G.pas = PAS_LARGE; G.x0 = G.z0 = -.5f * LARGE * PAS_LARGE; G.trou = .5f * FIN; G.h.resize(size_t(LARGE + 1) * (LARGE + 1));
    for (int j = 0; j <= LARGE; ++j) for (int i = 0; i <= LARGE; ++i) G.h[size_t(j) * (LARGE + 1) + i] = relief(G.x0 + i * PAS_LARGE, G.z0 + j * PAS_LARGE);
    auto& F = d->pres; F.n = FIN; F.pas = 1; F.x0 = F.z0 = -.5f * FIN; F.h.resize(size_t(FIN + 1) * (FIN + 1));
    const float px = std::round(poste[0]), pz = std::round(poste[2]), ici = relief(px, pz);
    for (int j = 0; j <= FIN; ++j) for (int i = 0; i <= FIN; ++i) {
        const float x = F.x0 + i, z = F.z0 + j; float h = relief(x, z);
        // La place où il est couché : à plat, avec une rupture juste devant les coudes.
        const float q = std::max(std::fabs(x - px) / 2, z > pz ? (z - pz) / 3.5f : (pz - z) / 1.01f); if (q < 2.2f) h += (ici - h) * (1 - lisse((q - 1) / 1.2f));
        // why: au bord, les deux grilles doivent donner la même hauteur, sinon on voit le ciel entre elles
        if (const float bord = .5f * FIN - std::max(std::fabs(x), std::fabs(z)); bord < 24) { const float g = G.hauteur(std::min(x, .5f * LARGE * PAS_LARGE - 1), z); h = g + (h - g) * lisse(bord / 24); }
        F.h[size_t(j) * (FIN + 1) + i] = h > .004f ? h : 0;
    }
    v->poste_ = {px, ici + OEIL, pz}; d->couche = {px, ici, pz};
    // MARK: ce qui est posé dessus
    auto remplacant = [&](const char* id, float densite, float resistance, std::vector<V3> pts) {
        sm::Matiere m; m.id = id; m.densite = densite; m.resistance = resistance; m.interieur = {.55f, .5f, .45f}; d->matieres.push_back(m);
        d->modeles.push_back({id, {{std::move(pts), int(d->matieres.size()) - 1, false}}}); return int(d->modeles.size()) - 1;
    };
    auto boite = [](float x0, float x1, float y0, float y1, float z0, float z1) { std::vector<V3> l; for (int k = 0; k < 8; ++k) l.push_back({k & 1 ? x1 : x0, k & 2 ? y1 : y0, k & 4 ? z1 : z0}); return l; };
    const int R = rocher ? d->ajouter(*rocher) : remplacant("rocher", 2650, 2e8f, boite(-.9f, 1.5f, 0, 1.05f, -.6f, .9f));
    const int A = arbre ? d->ajouter(*arbre) : remplacant("arbre", 950, 4.7e7f, boite(-.25f, .25f, 0, 5, -.25f, .25f));
    auto poser = [&](int modele, float x, float u, float lacet, float ech, float enfonce) {
        V3 p = surRoute(x, u); const float r = .9f * ech;
        p[1] = std::min({relief(p[0] - r, p[2]), relief(p[0] + r, p[2]), relief(p[0], p[2] - r), relief(p[0], p[2] + r), relief(p[0], p[2])}) - enfonce * ech;
        d->objets.push_back({modele, {p, {0, std::sin(lacet / 2), 0, std::cos(lacet / 2)}}, ech});
    };
    struct Place { float x, u, lacet, ech; };
    // Au bord de la route, de quoi se cacher ; plus haut, des blocs plus gros qui donnent l'échelle.
    for (auto& p : std::initializer_list<Place>{{-152, -7.5f, .4f, 1.62f}, {-148.6f, -8.8f, 2.2f, 0.84f}, {-120, 9, 1.2f, 1.5f}, {-72, -8, 2.8f, 1.8f}, {-69, -9.6f, .3f, 0.96f}, {-37, -7.2f, 5.1f, 1.56f}, {-9, 8.6f, 3.6f, 1.44f}, {14, -8.5f, .9f, 1.74f}, {17, -7.3f, 4, 0.72f}, {62, 8.2f, 2.1f, 1.56f}, {99, -7.6f, 5.7f, 1.68f}, {108, 9.5f, .2f, 1.38f}, {148, -8.2f, 1.7f, 1.62f}, {151, -9.7f, 3.1f, 0.9f}, {186, 8.4f, 4.4f, 1.5f},
         {-190, -44, 1, 3.2f}, {-128, -58, 2.3f, 2.4f}, {-88, -39, 4, 2.1f}, {-30, -66, .7f, 3.6f}, {-24, -60, 3.2f, 1.7f}, {38, -46, 5.2f, 2.6f}, {93, -74, 1.9f, 3.1f}, {144, -48, 3.7f, 2.2f}, {-140, 58, .5f, 2.5f}, {-42, 90, 2.9f, 3}, {54, 66, 1.4f, 2.7f}, {146, 106, 4.6f, 3.3f}, {-37, 143, 2, 1.5f}, {-7.5f, 155, 5, 1.1f}})
        poser(R, p.x, p.u, p.lacet, p.ech, p.u > 20 || p.u < -20 ? .16f : .05f);
    for (auto& p : std::initializer_list<Place>{{-138, -10.5f, .3f, 1}, {-60, 11.5f, 2, 1.1f}, {27, -11.5f, 4.1f, 1.15f}, {112, -12, 1.1f, .95f}, {176, -11, 5.2f, 1.1f},
         {-205, -36, 2, 1.2f}, {-176, -52, .8f, 1.3f}, {-165, -41, 3, 1}, {-112, -45, 5, 1.25f}, {-104, -56, 1.5f, 1.1f}, {-58, -50, 2.6f, 1.35f}, {-46, -43, 4.4f, 1.05f}, {4, -52, .2f, 1.2f}, {12, -61, 3.3f, 1.3f}, {60, -57, 1.8f, 1.15f}, {72, -44, 5.5f, 1}, {120, -52, 2.4f, 1.3f}, {128, -63, 4.8f, 1.1f}, {170, -46, .9f, 1.25f}, {205, -55, 3.8f, 1.2f},
         {-170, 50, 1.3f, 1.2f}, {-150, 72, 4.2f, 1.1f}, {-136, 76, 2.2f, 1.3f}, {92, 60, 3, 1.2f}, {160, 84, .6f, 1.3f}, {164, 58, 5, 1.1f}, {190, 64, 2.7f, 1.2f}})
        poser(A, p.x, p.u, p.lacet, p.ech, .06f);
    // Au loin, des bosquets : ils donnent l'échelle des collines. Jamais entre le tireur et la route.
    struct Bosquet { float x, u, r; int n; };
    for (auto& b : std::initializer_list<Bosquet>{{-235, -120, 17, 6}, {-150, -105, 14, 5}, {-86, -150, 22, 8}, {-20, -118, 13, 5}, {48, -165, 24, 9}, {104, -122, 15, 5}, {176, -150, 22, 8}, {255, -110, 18, 6}, {-300, -250, 34, 9}, {-170, -270, 30, 9}, {-40, -290, 36, 10}, {96, -300, 32, 9}, {220, -265, 34, 9}, {340, -230, 30, 7},
         {-255, 40, 16, 5}, {-215, 130, 20, 6}, {240, 48, 16, 5}, {215, 135, 22, 6}, {310, -60, 18, 5}, {-320, -50, 20, 6}})
        for (int i = 0; i < b.n; ++i) { const float a = 2.4f * i + b.x, r = b.r * std::sqrt((i + .4f) / b.n), t = .5f + .5f * std::sin(b.x * .37f + i * 2.9f); poser(A, b.x + 1.25f * r * std::cos(a), b.u + .8f * r * std::sin(a), a * 1.7f, 1.05f + .55f * t, .06f); }
    for (auto& p : std::initializer_list<Place>{{-118, -128, 1, 5.5f}, {10, -146, 2.6f, 6.5f}, {17, -139, .4f, 3.4f}, {140, -118, 4, 5}, {-205, -160, 3.3f, 6}, {70, -235, 5, 8}, {-105, -230, .8f, 7}, {200, -205, 2, 7.5f}}) poser(R, p.x, p.u, p.lacet, p.ech, .22f);
    // Les ruines : des murs de moellons tombés, une pierre à la fois.
    sm::Matiere pierre; pierre.id = "moellon"; pierre.densite = 2350; pierre.resistance = 4.2e8f; pierre.rupture = 100; pierre.rigidite = 2e10f; pierre.elasticite = .3f; pierre.frottement = .65f; pierre.interieur = {.62f, .57f, .48f}; pierre.teinte = {.58f, .54f, .46f}; pierre.rugosite = .9f;
    d->matieres.push_back(pierre); const int P = int(d->matieres.size()) - 1;
    pierre.id = "paroi"; pierre.densite = 2650; d->matieres.push_back(pierre); const int ROCHE = int(d->matieres.size()) - 1;
    struct Mur { float x0, z0, x1, z1, h0, h1; };
    // pente : le mur suit le sol sur lequel il est monté ; sinon il est posé d'aplomb.
    auto ruine = [&](float x, float u, float lacet, uint32_t g, std::initializer_list<Mur> murs, bool pente = false) {
        const V3 o = surRoute(x, u); const float cl = std::cos(lacet), sl = std::sin(lacet), bas = relief(o[0], o[2]); auto sol = [&](float a, float b) { return pente ? relief(o[0] + cl * a + sl * b, o[2] - sl * a + cl * b) - bas : 0.f; };
        sm::Decor::Modele m; auto un = [&] { g = g * 747796405u + 2891336453u; const uint32_t w = ((g >> ((g >> 28) + 4)) ^ g) * 277803737u; return float(((w >> 22) ^ w) >> 8) / 16777216.f; };
        for (auto& k : murs) {
            const float L = std::hypot(k.x1 - k.x0, k.z1 - k.z0), ax = (k.x1 - k.x0) / L, az = (k.z1 - k.z0) / L; float y = pente ? -.34f : -.12f;
            for (int rang = 0; y < std::max(k.h0, k.h1); ++rang) {
                const float e = .2f + .13f * un(), ep = .27f;
                for (float s = rang % 2 ? -.18f * un() : 0; s < L - .08f;) {
                    float l = .34f + .42f * un(); if (L - s - l < .2f) l = L - s;
                    const float c = (s + l / 2) / L, haut = k.h0 + (k.h1 - k.h0) * c + .16f * (un() - .5f);
                    if (y + .5f * e < haut) {
                        std::vector<V3> q; for (int i = 0; i < 8; ++i) {
                            const float a = std::max(0.f, s) + (i & 1 ? l - .012f : 0) + .018f * (un() - .5f), b = y + (i & 2 ? e - .01f : 0) + .014f * (un() - .5f), t = (i & 4 ? ep : -ep) + .045f * (un() - .5f);
                            const float X = k.x0 + ax * a, Z = k.z0 + az * a; q.push_back({X - az * t, b + sol(X, Z), Z + ax * t});
                        }
                        m.coques.push_back({std::move(q), P, false});
                    }
                    s += l;
                }
                y += e;
            }
        }
        // Ce qui est tombé au pied.
        for (int i = 0; i < 9; ++i) {
            auto& k = *(murs.begin() + i % murs.size()); const float c = un(), cote = un() < .5f ? -1 : 1, x0 = k.x0 + (k.x1 - k.x0) * c, z0 = k.z0 + (k.z1 - k.z0) * c, L = std::hypot(k.x1 - k.x0, k.z1 - k.z0), r = cote * (.55f + .8f * un()), t = 6.283f * un(), a = .15f + .13f * un(), b = .11f + .1f * un();
            const float X = x0 - (k.z1 - k.z0) / L * r, Z = z0 + (k.x1 - k.x0) / L * r; std::vector<V3> q;
            for (int j = 0; j < 8; ++j) { const float s = (j & 1 ? a : -a) + .04f * (un() - .5f), w = (j & 4 ? b : -b) + .04f * (un() - .5f); q.push_back({X + s * std::cos(t) - w * std::sin(t), (j & 2 ? 1.5f * b : -.05f) + .03f * (un() - .5f) + sol(X, Z), Z + s * std::sin(t) + w * std::cos(t)}); }
            m.coques.push_back({std::move(q), P, false});
        }
        d->modeles.push_back(std::move(m)); poser(int(d->modeles.size()) - 1, x, u, lacet, 1, 0); if (pente) d->objets.back().pose.p[1] = bas;
    };
    ruine(46, -9.5f, -.25f, 7, {{-3.2f, 1.9f, 2.6f, 1.9f, 1.75f, .75f}, {-3.2f, 1.6f, -3.2f, -2.2f, 1.7f, 1.1f}, {2.4f, 1.6f, 2.4f, -.4f, .8f, .45f}});
    ruine(-101, 11, .2f, 19, {{-2.4f, -1.5f, 2.8f, -1.5f, 1.05f, 1.5f}, {2.8f, -1.2f, 2.8f, 2, 1.45f, .7f}});
    // Le long des deux sentiers, un abri tous les quinze pas : un muret de pierres sèches ou deux rochers, tour à tour d'un bord et de l'autre, en travers de ce qui monte de la route.
    const int routiers = int(d->objets.size());
    for (int c = 0; c < 2; ++c) for (int i = 0; i < 11; ++i) {
        const float cote = c ? 1.f : -1.f, u = 147 - 12.6f * i - 2.5f * smOnde(i * 1.7f, c * 5.f, 101), bord = (i + c) % 2 ? 1.f : -1.f, x = smSentier(u, cote), v1 = .5f + .5f * smOnde(i * 2.3f, c * 3.f + 1, 102); float ou;
        const float jeu = .8f + .9f * std::fabs(smSentier(u + .5f, cote) - smSentier(u - .5f, cote)); const V3 en = surRoute(x, u); const bool raide = relief(en[0], en[2] + 2) - relief(en[0], en[2] - 2) > 1.1f;   // là, un rocher s'enfonce trop pour cacher
        if (i == 10) { const float L = 4.6f; ou = x + bord * (L / 2 + jeu); ruine(ou, u, 0, uint32_t(31 + 40 * c + i), {{-L / 2, 0, L / 2, 0, 1.6f, 1.6f}, {-L / 2, .3f, -L / 2, 2.6f, 1.6f, 1.35f}, {L / 2, .3f, L / 2, 2.6f, 1.6f, 1.35f}}, true); }  // tout près de la route, qui tourne autour : un angle de mur de chaque côté
        else if (i % 3 != 1 || raide) { const float L = 4 + 1.6f * v1, h = 1.22f + .2f * v1; ou = x + bord * (L / 2 + jeu); ruine(ou, u, .25f * smOnde(i * 3.1f, c * 7.f, 103), uint32_t(31 + 40 * c + i), {{-L / 2, 0, L / 2, 0, bord > 0 ? h : h - .25f, bord > 0 ? h - .25f : h}}, true); }
        else { const float e = 2.05f + .3f * v1; ou = x + bord * (.95f * e + jeu); poser(R, ou, u, bord * .5f + 3 * v1, e, .1f); poser(R, ou + bord * 1.9f, u + 1.1f, 2.4f + i, .75f, .1f); }
        v->planques_.push_back(surRoute(ou, u + (i == 10 || i % 3 != 1 || raide ? .75f : 1.9f)));
    }
    // Sur la crête, de quoi se coucher derrière tous les quinze pas, du côté de la route ; au bout, un guet.
    for (size_t i = 0; i < 5; ++i) for (float t : {.25f, .75f}) { const auto &a = CRETE[i], &b = CRETE[i + 1]; const float X = b.x - a.x, U = b.u - a.u, l = std::hypot(X, U), e = 1.05f + .3f * smOnde(i * 2.1f, t * 9, 104); poser(R, a.x + X * t + U / l * 3.6f, a.u + U * t - X / l * 3.6f, i * 1.9f + t * 5, e, .12f); }
    ruine(134.4f, 60.5f, -.1f, 91, {{-1.9f, 0, 1.6f, 0, .75f, 1.3f}, {1.6f, .2f, 1.9f, 3.2f, 1.25f, .6f}}, true);
    // MARK: les rebords : là où la pente est trop raide pour des pieds, des bancs de pierre qu'on grimpe l'un après l'autre
    auto grimpee = [&](float x, float u, float dx, float du, float course, uint32_t g) {
        const V3 a = surRoute(x, u), b = surRoute(x + dx, u + du); const float l = std::hypot(b[0] - a[0], b[2] - a[2]), ex = (b[0] - a[0]) / l, ez = (b[2] - a[2]) / l; auto sol = [&](float s, float w = 0) { return relief(a[0] + ex * s - ez * w, a[2] + ez * s + ex * w); };
        auto un = [&] { g = g * 747796405u + 2891336453u; const uint32_t w = ((g >> ((g >> 28) + 4)) ^ g) * 277803737u; return float(((w >> 22) ^ w) >> 8) / 16777216.f; };
        sm::Decor::Modele m; const float bas = sol(0); float s = 0, pied = -1e9f, cote = 0, pente[2] = {};
        while (s < course) {
            // La montée serpente : chaque saillie part d'un côté ou de l'autre de celle d'avant, dont la pente donne la hauteur du pied.
            const float c0 = cote; if (!v->rebords_.empty()) cote = std::clamp(cote + (un() < .5f ? -1 : 1) * (.35f + .5f * un()), -1.9f, 1.9f);
            if (pied > -1e8f) pied -= pente[cote > c0] * std::fabs(cote - c0); auto sol = [&](float s, float w = NAN) { return relief(a[0] + ex * s - ez * (w == w ? w : cote), a[2] + ez * s + ex * (w == w ? w : cote)); };
            const float y = std::max(sol(s), pied); if (pied < -1e8f && sol(s + .9f) - sol(s) < .8f) { s += .15f; cote = c0; continue; }   // là, il monte à pied
            const float h = std::min(y + 1.12f + .16f * un(), std::max(sol(s - .5f), pied) + 1.36f); float f = s + 1.1f; while (f > s + .88f && sol(f + .45f) > h + 1.25f) f -= .04f; while (f < course + 3 && sol(f) < h - .12f) f += .1f;
            // Une saillie : deux coins de roche qui sortent de la paroi, larges et plats au milieu, et s'y renfoncent de chaque côté ; parfois une bosse à côté, plus basse.
            auto bloc = [&](float w0, float w1, float av0, float av1, float h0, float h1, float jeu) {
                std::vector<V3> q; for (int i = 0; i < 8; ++i) { const bool b = i & 1; const float W = (b ? w1 : w0) + jeu * (un() - .5f), S = i & 4 ? f + .55f : s + (b ? av1 : av0) - (i & 2 ? 0 : .16f) + jeu * (un() - .5f), Y = i & 2 ? (b ? h1 : h0) + (i & 4 ? .06f : 0) * (un() - .5f) : std::min({sol(s, w0), sol(s, w1), y}) - .6f; q.push_back({ex * S - ez * W, Y - bas, ez * S + ex * W}); }
                m.coques.push_back({std::move(q), ROCHE, false}); };
            for (float o : {-1.f, 1.f}) { const float W = 1.35f + 1.7f * un(), av = .35f + .5f * un(), dh = .08f + .20f * un(); pente[o > 0] = dh / W; o < 0 ? bloc(cote - W, cote + .06f, av, 0, h - dh, h, .05f) : bloc(cote - .06f, cote + W, 0, av, h, h - dh, .05f);
                if (un() < .7f) { const float w = cote + o * (W + .1f), l = .8f + 1.4f * un(), b = h - .35f - .5f * un(); o < 0 ? bloc(w - l, w + .5f, .55f, .1f + .3f * un(), b - .3f, b, .22f) : bloc(w - .5f, w + l, .1f + .3f * un(), .55f, b, b - .3f, .22f); } }
            const float c = cote; float t = .42f; while (t > .14f && sol(s + t, c) > h + .04f) t -= .04f;  /* on tient au bord là où la terre dépasse */ v->rebords_.push_back({{a[0] + ex * (s - .5f) - ez * c, y, a[2] + ez * (s - .5f) + ex * c}, {a[0] + ex * (s + t) - ez * c, h, a[2] + ez * (s + t) + ex * c}});
            pied = h; s = f; if (sol(s + .9f) - sol(s) < .8f) pied = -1e9f;
        }
        if (m.coques.empty()) return; d->modeles.push_back(std::move(m)); d->objets.push_back({int(d->modeles.size()) - 1, {{a[0], bas, a[2]}, {0, 0, 0, 1}}, 1});
    };
    for (auto& g : MONTEES) grimpee(g.x, g.u, g.dx, g.du, g.course, g.g);
    // MARK: ce qui pousse
    auto& H = d->pousse; H.n = FIN; H.pas = 1; H.x0 = H.z0 = -.5f * FIN; H.h.resize(F.h.size());
    for (int j = 0; j <= FIN; ++j) for (int i = 0; i <= FIN; ++i) {
        const float x = F.x0 + i, z = F.z0 + j, u = travers(x, z), a = F.en(std::min(i + 1, FIN), j) - F.en(std::max(i - 1, 0), j), b = F.en(i, std::min(j + 1, FIN)) - F.en(i, std::max(j - 1, 0)), n = 1 / std::sqrt(1 + .25f * (a * a + b * b)); float w = 1;
        if (u > SM_SENTIER_BAS - 2 && u < SM_SENTIER_HAUT) for (float c : {-1.f, 1.f}) { const float m = (smSentier(u + .5f, c) - smSentier(u - .5f, c)); w = std::min(w, .1f + .9f * lisse((std::fabs(x - smSentier(u, c)) / std::sqrt(1 + m * m) - .35f) / 1.1f)); }
        if (u > 0) { float t; const float r = ligne(RAVIN, x, u, t); w = std::min(w, 1 - .6f * t * (1 - lisse((r - .7f) / 1.4f))); const float s = ligne(CRETE, x, u, t); w = std::min(w, .35f + .65f * lisse((s - .3f) / 1.1f)); }
        if (std::fabs(u) > 5.5f && w > .9f && std::hypot(x - px, z - pz) > 22) w += haute(x, z, u) * lisse((n - .80f) / .08f);
        H.h[size_t(j) * (FIN + 1) + i] = (w + 1.6f) * lisse((n - .775f) / .05f) - 1.6f;   // rien ne pousse sur la roche ; bien au-dessous de zéro, pour que l'herbe finisse net à son pied au lieu de s'y clairsemer
    }
    d->fixer();
    // Où s'accroupir derrière chaque abri : l'endroit le moins vu de la route, à deux pas de là.
    for (auto& p : v->planques_) { int moins = 99; const V3 c = p; for (float r : {0.f, .7f, 1.4f, 2.1f}) for (int k = 0; k < (r > 0 ? 8 : 1) && moins; ++k) {
        float x = c[0] + r * std::cos(k * .785f), z = c[2] + r * std::sin(k * .785f); const float x0 = x, z0 = z, y = d->hauteur(x, z); if (!d->degager(x, z, y + .45f, y + 1.3f, .3f) || x != x0 || z != z0 || d->appui(x, z, y + .45f, .1f) > y + .1f) continue;
        int vu = 0; for (float a = -36; a <= 36; a += 12) vu += d->voit({x + a, 1.6f, smRoute(x + a)}, {x, y + 1, z}); if (vu < moins) moins = vu, p = {x, y, z}; } }
    // MARK: la route et les abris
    for (float x = -200; x <= 200.01f; x += 4) v->route_.push_back({x, 0, smRoute(x)});
    auto touche = [&](V3 p) { for (int k = 0; k < 8; ++k) { sm::Decor::Passage q; if (d->couper({p[0], .3, p[2]}, {std::cos(k * .785), 0, std::sin(k * .785)}, .34, q)) return true; } return false; };
    auto abriter = [&](V3 c) {
        const float dx = v->poste_[0] - c[0], dz = v->poste_[2] - c[2], l = std::hypot(dx, dz); const V3 dos{dx / l, 0, dz / l};
        for (float s = 0; s < 8; s += .1f) {
            const V3 p{c[0] - dos[0] * s, 0, c[2] - dos[2] * s}; if (d->hauteur(p[0], p[2]) > 0 || touche(p)) continue;
            auto cache = [&](float y) { for (float w : {-.22f, 0.f, .22f}) if (d->voit(v->poste_, {p[0] - dos[2] * w, y, p[2] + dos[0] * w})) return false; return true; };
            float h = 0; for (float y = .25f; y < 2.3f && cache(y); y += .05f) h = y;
            if (h < .7f) continue;
            for (auto& a : v->abris_) if (std::hypot(a.p[0] - p[0], a.p[2] - p[2]) < 1.1f) return;
            v->abris_.push_back({p, dos, h}); return;
        }
    };
    for (auto& b : BOSSES) for (float a : {-.4f, 0.f, .4f}) abriter(surRoute(b.x + a * b.l, b.u));
    for (int i = 0; i < routiers; ++i) if (auto& o = d->objets[size_t(i)]; o.modele == R && std::fabs(travers(o.pose.p[0], o.pose.p[2])) < 14) abriter(o.pose.p);
    for (int i = 0; i < routiers; ++i) if (auto& o = d->objets[size_t(i)]; o.modele > A) for (float s : {-2.2f, -.8f, .6f, 1.9f}) { const float c = o.pose.q[3] * o.pose.q[3] - o.pose.q[1] * o.pose.q[1], n = 2 * o.pose.q[1] * o.pose.q[3]; abriter({o.pose.p[0] + c * s, 0, o.pose.p[2] - n * s}); }
    // MARK: les sentiers
    for (int c = 0; c < 2; ++c) for (float u = SM_SENTIER_HAUT; u >= SM_SENTIER_BAS; u -= 2) { V3 p = surRoute(smSentier(u, c ? 1.f : -1.f), u); p[1] = d->hauteur(p[0], p[2]); v->sentiers_[c].push_back(p); }
    auto suivre = [&](const auto& l, std::vector<V3>& r) { for (size_t i = 0; i + 1 < std::size(l); ++i) { const float n = std::ceil(std::hypot(l[i + 1].x - l[i].x, l[i + 1].u - l[i].u) / 2); for (float k = 0; k < n; ++k) { V3 p = surRoute(l[i].x + (l[i + 1].x - l[i].x) * k / n, l[i].u + (l[i + 1].u - l[i].u) * k / n); p[1] = d->hauteur(p[0], p[2]); r.push_back(p); } } };
    suivre(CRETE, v->approches_[Vallee::CRETE]); suivre(RAVIN, v->approches_[Vallee::RAVIN]); { Point l[8]; for (int i = 0; i < 8; ++i) l[i] = {TACHES[i].x, TACHES[i].u, 0}; suivre(l, v->approches_[Vallee::HERBES]); }
    v->decor = d; return v;
}

bool Vallee::dedans(V3 p) const {
    if (std::fabs(p[0]) > (fabrique ? demi : 205) || std::fabs(p[2]) > 234) return false;
    if (fabrique) return std::fabs(p[2]) <= demi && hauteur(p[0], p[2]) > -SM_GUE;
    const float u = travers(p[0], p[2]); return u < 176 && u > -72 && dehors(p[0], p[2], u) <= 0;
}
V3 Vallee::bas() const { return fabrique ? V3{-demi, 0, -demi} : V3{-200, 0, -90}; }
V3 Vallee::haut() const { return fabrique ? V3{demi, std::max(decor->pres.haut, 1.f), demi} : V3{200, 40, 200}; }
bool Vallee::endroit(const std::string& mot, float t, V3& ou) const {
    t = std::clamp(t, 0.f, .9999f); auto un = [&](const std::vector<V3>& l) { if (l.empty()) return false; ou = l[size_t(t * float(l.size()))]; ou[1] = hauteur(ou[0], ou[2]); return true; };
    if (mot == "route") return un(route_);
    if (mot == "sentier") return un(sentiers_[t < .5f]);
    if (mot == "crete") return un(approches_[CRETE]);
    if (mot == "ravin") return un(approches_[RAVIN]);
    if (mot == "herbes") return un(approches_[HERBES]);
    if (mot == "abri") return un(planques_);
    if (mot == "colline") { const float a = t * 6.283f * 7, r = 3 + 11 * t; ou = {poste_[0] + r * std::cos(a), 0, poste_[2] + 6 + r * std::sin(a)}; ou[1] = hauteur(ou[0], ou[2]); return dedans(ou); }
    if (mot == "tranchee" && !tranchees_.empty()) { size_t n = 0; for (auto& k : tranchees_) n += k.fond.size(); size_t i = size_t(t * float(n)); for (auto& k : tranchees_) { if (i < k.fond.size()) { ou = k.fond[i]; return true; } i -= k.fond.size(); } }
    std::vector<const Endroit*> l; for (auto& e : endroits_) if (e.mot == mot) l.push_back(&e); if (l.empty()) return false;
    const float k = t * float(l.size()); const auto& e = *l[size_t(k)]; const float reste = k - std::floor(k);
    for (int essai = 0; essai < 14; ++essai) {  // un peu plus loin s'il y a là un mur ou un arbre
        const float a = reste * 6.283f * 5 + 2.4f * essai, r = e.rayon * std::sqrt(reste) + .35f * essai; ou = {e.p[0] + r * std::cos(a), 0, e.p[2] + r * std::sin(a)}; ou[1] = hauteur(ou[0], ou[2]); if (dedans(ou) && place(ou, 1.8f, .3f)) break;
    }
    return true;
}

float Vallee::appui(V3 p) const { return decor->appui(p[0], p[2], p[1] + MARCHE, .1f); }
bool Vallee::place(V3 p, float haut, float r) const { float x = p[0], z = p[2]; const float bas = std::min(MARCHE, .5f * haut); return decor->degager(x, z, p[1] + bas, p[1] + haut, r) && x == p[0] && z == p[2]; }
V3 Vallee::marcher(V3 p, V3 d, float haut, float r, bool enLAir) const {
    const float L = std::hypot(d[0], d[2]); const int n = std::clamp(int(std::ceil(std::max(L / (.4f * r), std::fabs(d[1]) / .2f))), 1, 64); const float bas = std::min(MARCHE, .5f * haut);
    for (int k = 0; k < n; ++k) {
        float dx = d[0] / n, dz = d[2] / n; const float y = p[1] + (enLAir ? d[1] / n : 0);
        for (int tour = 0; tour < 2; ++tour) {  // trop raide : il ne garde que ce qui longe la pente
            const float X = p[0] + dx, Z = p[2] + dz, h = hauteur(X, Z), e = .3f, gx = (hauteur(X + e, Z) - hauteur(X - e, Z)) / (2 * e), gz = (hauteur(X, Z + e) - hauteur(X, Z - e)) / (2 * e), g2 = gx * gx + gz * gz, m = dx * gx + dz * gz;
            if (g2 < PENTE * PENTE || m <= 0 || h < p[1] - 1.5f) break;
            if (tour) dx = dz = 0; else dx -= gx * m / g2, dz -= gz * m / g2;
        }
        float x = p[0] + dx, z = p[2] + dz; if (std::fabs(x) > (fabrique ? demi : BOUT)) x = p[0];
        if (fabrique) { if (std::fabs(z) > demi) z = p[2]; if (const float h = hauteur(x, z); h < -SM_GUE && h < hauteur(p[0], p[2])) x = p[0], z = p[2]; }  // le bord du lieu, et l'eau trop profonde
        else if (const float u = travers(x, z); u > 170 || u < -65 || std::fabs(x) > 200) if (const float a = dehors(x, z, u); a > 1.6f && a > dehors(p[0], p[2], travers(p[0], p[2]))) x = p[0], z = p[2];   // à mi-falaise, même perché sur un bloc
        if (!decor->degager(x, z, y + bas, y + haut, r)) { float a = p[0], b = p[2]; if (decor->degager(a, b, y + bas, y + haut, r) && a == p[0] && b == p[2]) x = a, z = b; }  // coincé : il reste où il était
        const float s = decor->appui(x, z, y + MARCHE, .1f);
        // Une marche de plus que le pied ne se monte pas en passant dessous : la terre, elle, porte toujours.
        p = {x, enLAir ? std::max(s, y) : s >= y - MARCHE ? s : y, z}; if (!enLAir && s < y - MARCHE) enLAir = true, d[1] = 0;
    }
    return p;
}
}  // namespace ep
