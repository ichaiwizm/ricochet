#pragma once
// La flamme d'une lampe : une mèche qui boit le liquide de sa cuve, une flamme qui dit ce que l'air, le verre et l'eau lui font.
// Tout avance au pas du feu et s'enregistre. Rien de l'image ici.
#include "Noyau.hpp"
#include <functional>

namespace sm {

struct Solide;
// Ce qu'on en voit à une heure donnée.
struct Flammeche {
    int exemplaire = -1; bool allumee = false;
    V3 pied{}, vers{0, 1, 0}, cote{1, 0, 0};   // là où elle tient, où elle pointe, le sens de la largeur de la mèche
    float haut = 0, large = 0, epais = 0;      // m
    float watts = 0, lumens = 0, fume = 0;     // fume : 0 claire, 1 elle file en suie
    float sortie = 0, tour = 0;                // m de mèche hors du bec ; radians tournés à la molette
};

class Meches {
public:
    // Ce que le feu sait et que la mèche demande.
    struct Autour {
        const Solide* monde = nullptr; double t = 0; float g = 9.81f;
        std::function<V3(V3)> vent; std::function<float(V3)> flux;                              // m/s ; W/m2, sans sa propre flamme
        std::function<bool(int, float&)> niveau;                                                // hauteur du liquide de cet exemplaire ; faux s'il n'en reste pas
        std::function<void(int, float)> boire;                                                  // kg pris à sa cuve
        std::function<void(V3, V3, float)> toucher;                                             // sa flamme nue passe là : lieu, sens, longueur
        std::function<void(V3, float)> fumer;                                                   // kg de suie lâchés
        std::function<bool(V3, double, V3&)> onde;                                              // l'air qu'une onde vient de lancer ici, m/s
    };
    void ajouter(int exemplaire, int premier, const Actif&, const Foyer&, float echelle, const Solide&);
    void avancer(float dt, const Autour&);
    bool regler(int exemplaire, float radians, double t);      // la molette ; faux si elle ne tient plus à la mèche
    void mouiller(V3 lieu, float kilos, bool passe);           // de l'eau : passe devant, ou éclate là
    bool vivantes() const;                                     // une flamme, ou quelque chose qui bouge encore
    bool vide() const { return l_.empty(); }
    bool brule(V3 a, V3 b) const;                              // ce segment traverse-t-il une flamme ?
    float contact(V3) const;                                   // 0 à 1
    bool allumee(V3 p) const;                                  // une mèche brûle ici
    bool viser(V3 p, V3& meche, int* grain = nullptr) const;                         // une flamme de briquet tenue près de la lampe va à la mèche
    int molette(int grain) const;  // le grain de mèche que cette molette commande, ou -1
    // À l'heure affichée
    void lire(double t, std::vector<Flammeche>&) const;
    bool bouge(int grain, double t, V3& centre, V3& axe, float& angle, V3& glisse) const;  // la molette et la mèche ont bougé dans leur objet
private:
    struct M {
        int ex, premier, grain, pied; float ech; Foyer f; std::vector<int> abri, tournent, meche; V3 axe{}, centre{};
        float sortie, tour = 0, bu = 0, eau = 0, chaleur = 0, vie = 0, haut = 0, watts = 0, suie = 0, ouvert = 0; bool feu = false, vu = false; double remue = -1;
        V3 p{}, avant{}, vit{}, air{}, acc{}, vers{0, 1, 0}, cote{1, 0, 0}; Pose pose; float fume = 0, limite = 1;
    };
    std::vector<M> l_;
    struct Prise { double t; std::vector<Flammeche> l; };
    std::vector<Prise> prises_; long pas_ = 0;
    void prendre(double t);
    V3 pointe(const M&) const;
};

}  // namespace sm
