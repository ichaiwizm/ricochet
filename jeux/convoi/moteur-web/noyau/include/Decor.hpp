#pragma once
// Ce qui entoure la scène et ne bouge jamais : un relief et des choses posées dessus. Les balles, les objets, la vue et l'image lisent tous les mêmes nombres.
// Sans décor, la scène reste un plan à y = 0 et rien d'ici ne se calcule.
#include "Noyau.hpp"
#include "Route.h"
#include "Sols.h"

namespace sm {

// Un sol en grille : (n+1)² hauteurs, rangées par z puis par x. Chaque case fait deux triangles, coupés de (0,0) à (1,1), pour l'image comme pour les balles.
// Les cases toutes à zéro n'existent pas : c'est le plan y = 0 qui est là.
struct Relief {
    int n = 0; float pas = 1, x0 = 0, z0 = 0;
    float trou = 0;             // m : plus près du centre que cela, un relief plus fin le remplace
    std::vector<float> h;
    float haut = 0;             // la plus grande
    float en(int i, int j) const { return h[size_t(j) * (n + 1) + i]; }
    // De petits carrés bien plus fins par endroits (Sols.h) : `rang` vide, aucun. La grille y garde ses propres hauteurs, plus grossières : assez pour l'image de loin.
    std::vector<int> rang; std::vector<float> fins; int carres() const { return int(n * pas) / SM_FIN_COTE; }
    int fin(int i, int j) const { return rang.empty() ? -1 : rang[size_t(int(j * pas) / SM_FIN_COTE) * carres() + size_t(int(i * pas) / SM_FIN_COTE)]; }  // le carré fin qui couvre cette case, ou -1
    Relief carre(int r, int I, int J) const;  // un carré fin, seul
    bool plein(int i, int j) const;  // cette case a des triangles
    bool dans(float x, float z) const { return n && x >= x0 && z >= z0 && x < x0 + n * pas && z < z0 + n * pas; }
    float hauteur(float x, float z) const;
    // Où ce segment entre dans la terre : distance, ou -1 ; 0 s'il en part.
    double couper(const std::array<double, 3>& o, const std::array<double, 3>& d, double longueur, V3& normale) const;
};

struct Decor {
    struct Coque { std::vector<V3> points; int matiere = 0; bool feuillage = false; };  // feuillage : il cache, mais n'arrête ni balle ni objet
    struct Modele { std::string actif; std::vector<Coque> coques; };                    // actif : l'objet du jeu dont c'est la copie ; vide : ses coques sont ce qu'on voit
    struct Objet { int modele = 0; Pose pose; float echelle = 1; };
    Relief pres, loin; V3 couche{0, -1e9f, 0};   // où l'herbe est foulée : là où il est couché
    // L'herbe, sur la grille fine : 0 ou moins rien n'y pousse, 1 le pré ; au-delà, l'herbe haute, entière à 2. L'image et ceux qui s'y cachent lisent la même.
    Relief pousse; float herbe(float x, float z) const; static constexpr float HERBE = .15f, HERBE_HAUTE = 1.2f;   // m
    // Le sol en chaque sommet de `pres` et de `loin` : ce dont il est fait, ce qui s'y mêle et de combien, ce qu'il a d'eau en surface (255 : une flaque). Vides : la vallée du convoi, l'herbe partout.
    struct Sol { uint8_t sol = SM_HERBE, autre = SM_HERBE, part = 0, mouille = 0; }; std::vector<Sol> sols, solsLoin;
    int eau = SM_SEC;                          // SmEau : ce qui est au-dessus de la terre plus basse que 0
    SmTrace route = SM_TRACE_VALLEE;                             // la route peinte ; demi à 0 : aucune
    struct Bois { std::string famille; float part = -1; } bois;  // les arbres au loin, hors d'atteinte : leur famille et combien, de 0 à 1 ; -1 : ceux de la vallée
    std::vector<Matiere> matieres;
    std::vector<Modele> modeles; std::vector<Objet> objets;

    int ajouter(const Actif&);                 // un modèle de plus, fait des morceaux de cet objet
    void fixer();                              // à appeler une fois tout posé : prépare les rayons
    float hauteur(float x, float z) const;     // du relief seul
    // La première chose rencontrée. De la terre on ne ressort pas : b vaut alors 1e9. objet et matiere -1 : le relief, fait de la terre du sol.
    struct Passage { double a = 0, b = 0; V3 n{}; int objet = -1, matiere = -1; };
    bool couper(const std::array<double, 3>& o, const std::array<double, 3>& d, double longueur, Passage&, bool feuilles = false) const;
    bool voit(V3 a, V3 b) const;               // les feuilles cachent
    // À pied. Le haut de ce qui porte sous ce point, terre ou pierre, sans rien chercher plus haut que `y`.
    float appui(float x, float z, float y, float rayon) const;
    // Un corps debout, de `bas` à `haut`, sorti de ce qui est solide par le plus court ; faux s'il n'y a pas la place.
    bool degager(float& x, float& z, float bas, float haut, float rayon) const;
    bool libre(const std::array<V3, 8>& boite) const;  // cette boîte, donnée par ses coins (le i-ème : bit 0 en haut, bit 1 et bit 2 au bout de ses côtés), n'entre dans aucune pierre
private:
    struct Taille { std::array<double, 4> plan; };
    struct Bloc { int objet, matiere; bool feuillage; V3 centre; float rayon; int premier, nombre; };
    struct Boule { V3 centre; float rayon; int premier, nombre; };
    std::vector<Taille> plans_; std::vector<Bloc> blocs_; std::vector<Boule> boules_;   // une boule par objet, un bloc par coque, dans le monde
    // why: une balle interrogeait tous les arbres et tous les rochers du lieu à chaque pas de son vol. Vus d'en haut, ils se rangent par cases.
    static constexpr int CASES = 48; float case0_[2] = {0, 0}, pasCase_[2] = {1, 1}; std::vector<std::vector<int>> cases_;
    static constexpr size_t FOULE = 600;       // objets : au-delà, tout se cherche par cases ; en deçà, la liste entière comme toujours
    void autour(float x, float z, float rayon, std::vector<int>& l) const;
};
}  // namespace sm
