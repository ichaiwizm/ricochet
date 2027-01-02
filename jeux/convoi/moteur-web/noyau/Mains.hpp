#pragma once
// La forme des mains : trente phalanges calculées dans la peau, sans un corps de plus. Le dessin, les rayons et les balles les lisent
// comme des os, après les segments. Une forme n'est écrite que lorsqu'elle change ; toute heure du film se recalcule d'après elle.
#include "Noyau.hpp"
#include "Peau.hpp"
#include <map>

namespace sm {
class Mains {
public:
    enum Forme { Relachee, Poing, Plat, Ouverte };
    static constexpr int PHALANGES = 15;            // par main ; les 30 os d'un personnage viennent après ses segments
    using Geste = std::array<V3, PHALANGES>;        // la rotation de chaque phalange dans celle qui la porte, rad ; nulle : la main telle que la fiche la dessine

    // Une forme voulue pour ce pas, à redire tant qu'on la veut. `part` : 0 relâchée, 1 toute la forme. cote : 0 gauche, 1 droite.
    // Une main qui tient quelque chose reste fermée dessus.
    void demander(int ex, int cote, Forme, float part = 1);
    // Venue du dehors : elle tient jusqu'à la suivante, au repos aussi ; Relachee rend la main à elle-même.
    void garder(int ex, int cote, Forme, float part = 1);
    void os(int ex, const Actif&, double t, std::vector<Pose>& os) const;   // ajoute les 30 os, puis ceux des coiffes, aux segments déjà placés, en unités du patron
    Geste geste(int ex, int cote, double t) const;  // la forme à cette heure
    bool calme(double t) const { return t >= fin_ && !neuve_; }  // plus une main ne change
    size_t ecrits() const;                          // combien de changements sont gardés

private:
    friend class Mecanique;
    struct But { int genre = -1; const void* quoi = nullptr; bool operator==(const But&) const = default; };  // genre : 0-3 une forme et sa part, 4 un objet tenu
    struct Passage { double t; float duree; But but; Geste de, vers, allure; };  // d'où, où, et la vitesse au départ
    struct Main { std::vector<Passage> film; };
    But but(int ex, int cote) const { auto k = mains_.find({ex, cote}); return k == mains_.end() || k->second.film.empty() ? But{} : k->second.film.back().but; }
    static void lire(const Passage&, double t, Geste& g, Geste* vitesse);
    void vouloir(int ex, int cote, double t, But, const Geste&, float duree);
    void vider() { mains_.clear(); demandes_.clear(); gardees_.clear(); neuve_ = false; fin_ = vu_ = -1; }
    void oublier(double avant);
    struct Demande { int ex, cote; Forme forme; float part; };
    std::vector<Demande> demandes_, gardees_;
    bool neuve_ = false;                            // une demande gardée que la main n'a pas encore reçue
    std::map<std::pair<int, int>, Main> mains_;
    double fin_ = -1, vu_ = -1;
};
}  // namespace sm
