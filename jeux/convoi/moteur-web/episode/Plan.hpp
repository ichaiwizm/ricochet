#pragma once
// Le plan d'un lieu fabriqué : ce qui en décide la terre, avant que rien n'y soit posé. TerrainsFaire.cpp le remplit et le bâtit.
#include "Relief.hpp"
#include "Terrains.hpp"

namespace ep {
struct Des { uint32_t g; float un() { g = g * 747796405u + 2891336453u; const uint32_t w = ((g >> ((g >> 28) + 4)) ^ g) * 277803737u; return float(((w >> 22) ^ w) >> 8) / 16777216.f; } float entre(float a, float b) { return a + (b - a) * un(); } };

struct Plan {
    using P = std::array<float, 2>;
    struct Fosse { std::vector<P> l; P face{0, -1}; bool front = true; float x0 = 0, x1 = 0, z0 = 0, z1 = 0; };        // une tranchée, de coude en coude ; front : une marche pour tirer, un parapet
    struct Rampe { float x, z, dx, dz; };                                       // une sortie : du fond, vers où elle monte
    struct Trou { float x, z, r, prof, eau = 0; };  // eau : m, la hauteur de la flaque restée au fond, 0 sans
    static constexpr float FLAQUE = .52f;           // sa largeur, en part de celle du trou
    struct Butte { float x, z, a, b, cap, h; bool paroi; };                     // demi-axes ; paroi : son bord est une falaise, sauf d'un côté
    struct Chemin { float x0, z0, h0, x1, z1, h1, l; };                         // taillé dans la pente, d'une hauteur à l'autre
    struct Cours { std::vector<P> l; float demi, prof; };                       // rivière ou coulée
    Terrain t; int K = 0; float R = .5f, T = 1; SmTrace route{}; int eau = SM_SEC; V3 poste{}; float butte = 9;
    std::vector<Fosse> fosses; std::vector<Rampe> rampes; std::vector<Trou> trous; std::vector<Butte> buttes; std::vector<Chemin> chemins; std::vector<Cours> cours;
    std::vector<std::vector<int>> parCase; // les trous, par carré de 16 m
    static constexpr float FOND = 1.7f, DEMI = .8f, MARCHE = .42f, PAROI = .28f, RECUL = .26f, LOIN = 1e3f;  // m : creux, demi-largeur du fond, banquette, épaisseur de la paroi, sa place derrière les planches

    float ecart(float x, float z) const { const float p = smRoutePente(x, route); return (z - smRoute(x, route)) / std::sqrt(1 + p * p); }
    float o(float x, float z, int k) const { return smOnde(x, z, k + K); }
    float b(float x, float z, int k) const { return bruit(x, z, k + K); }
    static float segment(P a, P b, float x, float z, P* q = nullptr) { const float u = b[0] - a[0], v = b[1] - a[1], s = std::clamp(((x - a[0]) * u + (z - a[1]) * v) / std::max(u * u + v * v, 1e-6f), 0.f, 1.f); const P c{a[0] + s * u, a[1] + s * v}; if (q) *q = c; return std::hypot(x - c[0], z - c[1]); }
    static float ligne(const std::vector<P>& l, float x, float z, P* q = nullptr) { float r = LOIN; P c; for (size_t i = 0; i + 1 < l.size(); ++i) if (const float d = segment(l[i], l[i + 1], x, z, &c); d < r) { r = d; if (q) *q = c; } return r; }
    float fosse(float x, float z, float portee) const { float r = LOIN; for (auto& f : fosses) if (x > f.x0 - portee && x < f.x1 + portee && z > f.z0 - portee && z < f.z1 + portee) r = std::min(r, ligne(f.l, x, z)); return r; }

    float socle(float x, float z) const;      // le genre du lieu, sans rien de creusé ni de bâti
    float lointain(float x, float z) const;   // ce qui monte à l'horizon
    float terre(float x, float z) const;      // tout, sauf les tranchées
    float creuse(float x, float z, float h) const;  // h, une fois les tranchées creusées
    float hauteur(float x, float z) const { return creuse(x, z, terre(x, z)); }
    void ranger();                            // une fois le plan fait, avant toute hauteur
    // Où tombe ce qu'on demande quelque part : un rond écrasé, ou les bords de la route.
    struct Zone { float x, z, rx, rz; bool bord = false; };
    Zone zone(const Terrain::Ou&, float etendue, Zone defaut) const;
    P tirer(const Zone&, Des&) const;
    // Chaque demande de cette sorte : combien, où. Rien de demandé : ce que le genre a de lui-même.
    std::vector<std::pair<int, Zone>> demandes(Terrain::Quoi, Zone defaut) const;
    float canyon() const { return std::max(T, .85f); }  // sa largeur, en parts de la pleine
    float demi() const { return std::min(234.f, 234 * T); }
};
Plan tracer(const Terrain&);                  // tout le plan d'un lieu, prêt pour ses hauteurs
}  // namespace ep
