#pragma once
// Ouvrir un maillage fermé par une nappe rugueuse. Les deux côtés reçoivent exactement la même face de rupture :
// rien ne se perd, rien ne se chevauche, et la bosse de l'un est le creux de l'autre.
#include "Etabli.hpp"
#include <array>
#include <cmath>
#include <functional>
#include <memory>

namespace etabli::casse {
struct D3 { double x = 0, y = 0, z = 0; };
inline D3 operator+(D3 a, D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline D3 operator-(D3 a, D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline D3 operator*(D3 a, double k) { return {a.x * k, a.y * k, a.z * k}; }
inline double point(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3 croix(D3 a, D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double norme(D3 a) { return std::sqrt(point(a, a)); }
inline D3 unite(D3 a) { double l = norme(a); return l > 1e-15 ? a * (1 / l) : D3{0, 1, 0}; }
inline D3 d3(V3 a) { return {a.x, a.y, a.z}; }
inline V3 v3(D3 a) { return {float(a.x), float(a.y), float(a.z)}; }
inline double lisse(double a, double b, double x) { double t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
inline void repere(D3 n, D3& u, D3& v) { u = unite(croix(std::fabs(n.y) < .9 ? D3{0, 1, 0} : D3{1, 0, 0}, n)); v = croix(n, u); }

/// Un tirage rejouable : la même frappe sur le même objet rend toujours les mêmes morceaux.
struct Tirage {
    uint32_t s = 1;
    double un() { s = s * 747796405u + 2891336453u; uint32_t w = ((s >> ((s >> 28) + 4)) ^ s) * 277803737u; return double(((w >> 22) ^ w) >> 8) / 16777216.; }
    double entre(double a, double b) { return a + (b - a) * un(); }
    double signe() { return un() < .5 ? -1 : 1; }
};
/// Bruit lisse entre −1 et 1, période environ 1.
double bruit(double x, double y, uint32_t graine);

struct Attribut { V3 n; float u = 0, v = 0; V3 t; float libre = 0; };
struct Tri { uint32_t p[3], a[3]; uint8_t m; };
/// Un solide fermé : positions soudées d'un côté, habillage par coin de l'autre.
struct Solide {
    std::vector<D3> p; std::vector<Attribut> a; std::vector<Tri> t; std::vector<std::string> matieres;
    double volume = -1;  // m3, tenu par `couper` ; négatif : pas encore compté (voir `volume`)
};
Solide souder(const Sommet* s, size_t ns, const uint32_t* idx, size_t ni, const std::vector<Lot>& lots, double tol = 1e-6);
Forme forme(const Solide&, uint32_t id, uint32_t version = 1);

struct Masse { double volume = 0; D3 centre; double inertie[6] = {}; };  // xx yy zz xy yz zx au centre, densité 1
Masse peser(const Solide&);
double volume(const Solide&);
/// Un solide qui ne change plus : partagé sans copie entre les fils, pesé et rangé une fois. Les réponses sont exactement celles d'un parcours complet.
struct Fige {
    explicit Fige(Solide);
    Solide s; Masse m; double volume = 0, etendue = 0;  // etendue : du centre au point le plus loin
    D3 pres(D3 x) const;                                 // son point le plus proche
    void portee(D3 o, D3 n, double& lo, double& hi) const;  // de o, le long de n
private:
    struct Bloc { D3 lo, hi; }; std::vector<uint32_t> ordre; std::vector<Bloc> blocs;  // 64 points voisins par bloc
};
using Corps3 = std::shared_ptr<const Fige>;
size_t bordsLibres(const Solide&);  // arêtes qui n'ont pas exactement deux triangles : 0 pour un solide fermé

/// La nappe : w = h(a, b) au-dessus du plan (u, v) passant par o. `axe` déroule d'abord l'espace autour de Y :
/// (x, y, z) devient (rayon0 · angle, y, distance à l'axe), l'angle partant de `theta0`.
struct Nappe {
    D3 o, u{1, 0, 0}, v{0, 1, 0}, n{0, 0, 1};
    bool axe = false; double rayon0 = .04, theta0 = 0;
    std::function<double(double, double)> h; double hmin = 0, hmax = 0;  // bornes de h − courbe·a² : loin d'elles, h n'est pas calculée
    double courbe = 0;
    double pas = .0012;                      // finesse de la face neuve
    std::string matiere;                     // « objet/matiere » de la face neuve
    enum Uv { Plan, Chant, Anneau } uv = Plan;  // Chant : bord de verre le long de a ; Anneau : bord qui fait le tour de Y
    double cote = .16;
    D3 carte(D3) const; D3 lieu(double a, double b, double w) const;
    double phi(D3) const;
};
/// Rend les morceaux sous la nappe puis au-dessus, séparés s'ils ne se touchent plus. Faux si la nappe ne coupe pas proprement : `s` est intact.
bool couper(const Solide& s, const Nappe&, std::vector<Solide>& dessous, std::vector<Solide>& dessus);
/// Une fissure ouverte de `ouverture(a, b)` mètres, nulle au-delà de son front. La peau reste d'un seul tenant plus loin.
bool fissurer(Solide& s, const Nappe&, const std::function<double(double, double)>& ouverture);

/// Points d'appui de l'enveloppe convexe, bornés en nombre. `tranche` > 0 : une paroi courbe se découpe par angle autour de Y,
/// et à chacune des hauteurs `niveaux`.
std::vector<std::vector<V3>> coques(const Solide&, double tranche = 0, const std::vector<double>& niveaux = {}, int points = 32);

/// Triangulation de Delaunay contrainte du domaine à gauche des segments orientés. Faux si les segments se croisent.
struct P2 { double x, y; };
bool trianguler(std::vector<P2>& pts, const std::vector<std::array<uint32_t, 2>>& bord, double pas, std::vector<std::array<uint32_t, 3>>& tris);
}  // namespace etabli::casse
