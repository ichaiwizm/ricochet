#pragma once
// Le lieu tel que la mécanique le lit : pièces, portes, places, mobiles. Où l'on tient, ce qui cache, ce qui étouffe.
#include "Traque.hpp"
#include "Json.hpp"
#include <map>
#include <optional>
namespace traque {
constexpr float PI = 3.14159265f, RAD = PI / 180;
inline float plat(P3 a, P3 b) { return std::hypot(a.x - b.x, a.y - b.y); }
inline float ecart(P3 a, P3 b) { return Promenade::norme(a - b); }
inline float tour(float a) { return std::remainder(a, 2 * PI); }
inline float vers(float a, float b, float pas) { return a < b ? std::min(b, a + pas) : std::max(b, a - pas); }

/// Tout le hasard du jeu. Une graine, une suite.
struct Hasard {
    uint32_t e = 1;
    uint32_t brut() { e ^= e << 13; e ^= e >> 17; e ^= e << 5; return e; }
    float un() { return float(brut() >> 8) / 16777216.f; }
    float entre(float a, float b) { return a + (b - a) * un(); }
    int parmi(int n) { return n > 0 ? int(brut() % uint32_t(n)) : 0; }
};

struct Boite { float x0, y0, x1, y1; bool dedans(float x, float y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
    float loin(float x, float y) const { return std::hypot(std::max({x0 - x, 0.f, x - x1}), std::max({y0 - y, 0.f, y - y1})); } };
struct Piece { std::string id, sol; std::vector<Boite> boites; float bas = 0, haut = 2.5f, absorbe = .3f; };
struct Porte { std::string id, mobile; P3 p, a, b, milieu; float cap = 0, largeur = .88f, ouvre = 1.6f; int de = -1, vers = -1, mob = -1; };
struct Place { std::string id; P3 p, vise; float cap = 0, rayon = 1.3f; int piece = -1; std::vector<std::string> etiquettes;
    bool est(const char* e) const { for (auto& x : etiquettes) if (x == e) return true; return false; } };
struct Mobile { std::string id; P3 p; float cap = 0, rayon = 0; int porte = -1; };
struct Lampe { std::string id; P3 p; int piece = -1; float force = 1; };
struct Ronde { std::string id; std::vector<int> places; };
/// Un passage entre deux pièces, avec ou sans porte.
struct Seuil { P3 p; int a, b, porte = -1; };

struct EtatPorte { float part = 0, but = 0, vite = 1; bool verrou = false, claque = false, muet = false; int essais = 0; bool attend = false; };

class Lieu {
public:
    std::vector<Piece> pieces; std::vector<Porte> portes; std::vector<Place> places; std::vector<Mobile> mobiles;
    std::vector<Lampe> lampes; std::vector<Ronde> rondes; std::vector<Seuil> seuils;
    std::vector<std::pair<Boite, std::string>> sols;
    P3 depart; float capDepart = 0;
    Promenade marche;                            // sol et cases libres : les mêmes règles que toutes les promenades

    /// Sans grille (`sol.n` nul), tout est lu sauf ce qui dépend des distances.
    bool lire(const Hauteurs& sol, const std::string& texte, std::string& erreur);
    template <class T> static int cherche(const std::vector<T>& v, const std::string& id) { for (size_t i = 0; i < v.size(); ++i) if (v[i].id == id) return int(i); return -1; }

    int caseDe(float x, float y) const { const auto& s = marche.sol; const int i = int(std::floor((x - s.x0) / s.pas)), j = int(std::floor((y - s.y0) / s.pas)); return i < 0 || j < 0 || i >= s.n || j >= s.n ? -1 : j * s.n + i; }
    int pieceEn(P3 p) const;
    const std::string& matiere(P3 p) const;      // le dernier rectangle qui contient le pied, sinon le sol de la pièce
    /// Porte dont l'ouverture passe sous ce point, ou -1.
    int porteEn(float x, float y) const { const int c = caseDe(x, y); return c < 0 || porteDe_.empty() ? -1 : porteDe_[size_t(c)]; }
    /// Distance au premier obstacle ou à la première porte : ce qu'une main peut longer.
    float bord(float x, float y) const;
    /// Ligne droite : faux si un mur coupe. `ouvert` reçoit la moindre ouverture des portes franchies.
    bool droit(P3 a, P3 b, const std::vector<EtatPorte>&, float* ouvert = nullptr) const;
    /// Un corps peut-il aller tout droit ? Ne regarde ni portes ni pièces.
    bool libre(P3 a, P3 b) const;
    bool tient(P3 p) const { return marche.tient(p.x, p.y, p.z); }
private:
    std::vector<int16_t> pieceDe_, porteDe_; std::vector<float> bord_;
    bool situer(Porte&, std::string& erreur);
    void decouper(); void border(); void percer();
};

/// Le trajet d'un bruit de pièce en pièce, vu d'une oreille.
class Echos {
public:
    static constexpr float PORTE = 5;            // ce que coûte une porte fermée, en mètres
    void preparer(const Lieu& l) { l_ = &l; for (auto& c : champs_) c.vieux = true; }
    float etouffe(P3 source, P3 oreille, const std::vector<EtatPorte>&) const;
    P3 passage(P3 source, P3 oreille, const std::vector<EtatPorte>&) const;
    /// `cout` : avec ce que mangent les portes ; sinon, les seuls mètres.
    float chemin(P3 source, P3 oreille, const std::vector<EtatPorte>&, bool cout) const;
private:
    struct Champ { bool vieux = true; P3 o; int piece = -1; std::vector<float> parts, d; std::vector<int> suite; uint32_t usage = 0; };
    const Champ& champ(P3 oreille, const std::vector<EtatPorte>&) const;
    int sortie(const Champ&, P3 source, float& d) const;
    const Lieu* l_ = nullptr; mutable Champ champs_[4]; mutable uint32_t horloge_ = 0;
};

/// Où un corps peut aller à pied.
class Chemins {
public:
    void preparer(const Lieu&);
    /// Rend toujours un trajet praticable, au plus près du but si celui-ci ne s'atteint pas. `zone` vide : partout. `evite` : une chose à contourner.
    bool trouver(P3 de, P3 a, const std::vector<EtatPorte>&, const std::vector<uint8_t>& zone, const P3* evite, std::vector<P3>& trajet) const;
    /// Longer un mur, main gauche dessus, sur `longueur` mètres au plus. Le premier point est à moins de `loin` de `de`.
    bool longer(P3 de, float loin, float longueur, const std::vector<EtatPorte>&, const std::vector<uint8_t>& zone, std::vector<P3>& trajet) const;
    static constexpr float MUR = .45f, EPAULE = .56f;   // du mur qu'il longe ; d'un corps qu'il contourne
private:
    bool passe(P3 a, P3 b, const std::vector<EtatPorte>&, const std::vector<uint8_t>& zone, const P3* evite) const;
    const Lieu* l_ = nullptr; int s_ = 1, m_ = 0;
    P3 noeud(int c) const;
    struct Case { float z = Hauteurs::RIEN, bord = 0; int16_t piece = -1, porte = -1; uint8_t voisins = 0; };   // ce qui ne change jamais, calculé une fois
    std::vector<Case> cases_;
    mutable std::vector<float> g_; mutable std::vector<int> pere_; mutable std::vector<uint32_t> marque_; mutable uint32_t tour_ = 0;
};
}  // namespace traque
