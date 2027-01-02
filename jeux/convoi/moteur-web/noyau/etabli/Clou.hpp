#pragma once
// Un clou dans le bois : enfoncement par coup, pliage plastique, tenue, arrachage, forme tordue. Fonctions pures, repère de la planche.
#include "BoisMarque.hpp"
#include <array>

namespace etabli::bois {
/// Pointe d'acier 3,0 × 70. Repère du clou : dessous de tête à y = 0, bout à y = −longueur.
struct FormeClou { double longueur = .070, diametre = .003, tete = .0065, epaisseur = .0012, pointe = .0055, rupture = 600e6; };  // EN 14592 : 600 MPa au moins

struct Noeud { W p; Q q; };              // q : du repère du clou vers la planche, à cette section
class Clou {
public:
    static constexpr int N = 70;
    FormeClou f; std::array<W, N> pli{}; // rotation de ce qui est au-dessus par rapport à ce qui est dessous, dans le repère de la section, radians
    double dedans = 0;                   // mètres de tige dans le bois
    W entree; Q axe;                     // où la tige perce la face, et sa direction à cet endroit
    double usure = 1;                    // part de tenue restante : un trou qui a déjà servi tient moins
    W souple;                            // flexion élastique retenue par le marteau, radians
    uint32_t version = 0;                // monte quand la forme change

    double pas() const { return f.longueur / N; }
    double sortie() const { return f.longueur - dedans; }          // mètres de tige dehors
    void ligne(std::array<Noeud, N + 1>&) const;                    // de la tête au bout, dans la planche
    Pose tete() const;                                              // pose du clou (origine sous la tête)
    double courbure() const;                                        // somme des plis, radians
    bool droit() const { return courbure() < .004; }

    double cede() const;                                            // N·m : moment plastique de la tige
    double tient() const;                                           // N·m : ce que le trou peut retenir avant que le clou bascule en bloc
    double enfoncer(const Essence&, double relatif = 1) const;      // N : résistance à l'enfoncement, choc
    double retenue(const Essence&) const;                           // N : résistance à l'arrachage
    void avancer(double dl);                                        // + dedans, − dehors
    /// Tourner ce qui dépasse autour de `r` (vecteur-angle, repère de la planche). Plie la tige, ou bascule le clou si le trou est trop court.
    void courber(W r);
    void plier(W r, double s, double large);                        // pli réparti autour de l'abscisse s
    double frequence() const;                                       // Hz : premier mode de la tige libre ; monte quand elle raccourcit
};
double longueurDeFlexion(const Clou&);                              // radians par N·m à la surface

struct CoupClou {
    bool touche = false, tete = false;   // la tête a reçu le coup ; sinon le flanc de la tige
    double enfonce = 0, plie = 0, bascule = 0;   // m, rad, rad
    double energie = 0, force = 0, duree = 0, rendue = 0; bool arrive = false, tombe = false;  // tête au bois ; clou chassé
    Marque bois;                         // ce que le marteau ou la tête a laissé dans la planche
    W contact;
};
/// Un coup de marteau. `pose` : marteau dans la planche à l'instant du contact ; `v` : vitesse au contact ; p, n : contact vu par la simulation (n sort du clou).
/// `durete` : dureté relative du bois en un point, ou nul.
CoupClou coup(Face&, Clou&, const Outil&, const Pose& pose, W v, double energie, double masse, W p, W n, float (*durete)(float, float, float) = nullptr);

/// Planter d'avance, sans marteau (scene.json « enfonce »).
Clou planter(const FormeClou&, W entree, W direction, double enfonce);
/// Un clou sorti laisse son trou. Appeler avant de le détacher, avec la ligne qu'il occupait à son plus profond.
void laisserTrou(Face&, const Clou& auPlusProfond);

/// Le maillage livré du clou, tordu selon l'état. uv gardés, normales et fil tournés avec la section.
void tordre(const Clou&, const std::vector<Sommet>& droit, std::vector<Sommet>& tordu);
}  // namespace etabli::bois
