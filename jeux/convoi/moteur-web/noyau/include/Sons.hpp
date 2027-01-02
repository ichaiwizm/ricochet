#pragma once
// Ce qui fait du bruit : la liste que le noyau tient pendant que le monde bouge. Elle dit quoi, où, quand, avec quelle force ;
// ce que ça donne à l'oreille est l'affaire du module `son/`. Même liste au ralenti et en vitesse réelle.
#include <array>
#include <cstdint>

namespace sm {

// Ce qui vibre : la pièce touchée (une planche, une brique, un éclat), pas l'objet entier.
struct Vibrant {
    int cle = -1;               // son premier grain ; -1 : le sol, trop grand pour sonner
    float densite = 2300, module = 3e10f, perte = .02f;     // ce qui fixe la note et sa durée
    float rigidite = 3e10f, resistance = 3e7f;              // ce qui fixe la durée du choc et la cavité d'une balle
    std::array<float, 3> taille{0, 0, 0};                   // m, du plus long au plus mince
    float masse = 0, tenue = 0;                             // kg ; tenue : part de l'objet à laquelle elle est encore collée, 0 libre
    int exemplaire = -1;
    float feuille = 0;                                      // m : un feuillage, et la longueur de ses feuilles ; il ne sonne pas, il froisse
};
// Un moteur au travail, relevé plusieurs fois par image. Les tours se comptent depuis le premier lancer : chaque combustion garde ainsi
// son rang et son heure, au ralenti comme après un retour en arrière.
struct Regime {
    int exemplaire = -1, bloc = -1, pot = -1, silencieux = -1;  // grains
    int cylindres = 0, rapport = 0;
    bool injection = false, tourne = false, lance = false, debraye = false;  // injection : ni bougie ni étincelle ; lance : le démarreur le mène
    double tours = 0;
    float regime = 0, regimeMax = 3000, cylindree = 0;  // tr/min, m3
    float charge = 0, gaz = 0, frein = 0, vitesse = 0;  // part du couple que donnent les pistons ; pédales ; m/s
    float cuve = 1, demultiplie = 0;                    // ce qui reste à brûler, 0 à 1 ; tours du moteur par tour de roue
    std::array<float, 3> sortie{};                      // le bout du pot d'échappement
};
// Ce que l'arme qui tire a de mesurable ; canon nul : personne ne la tient, seule la munition est connue.
struct Mecanisme { float canon = 0, culasse = 0; float cadence = 0; bool main = false; };  // m, kg, s depuis le coup d'avant ; main : c'est la main qui réarme
// Jet : un gaz qui sort par un trou ; `energie` W, `vitesse` du gaz, `longueur` le trou ; avec une `duree`, une seule bouffée, et `energie` en J.
// Feu : `energie` W, `longueur` sa largeur, `vitesse` sa hauteur en m, `fin` la part du bois. Lames : un ressort à lames qui travaille, `energie` W.
// Freine : une garniture sur son tambour ; `energie` W, `vitesse` de glissement. Feuillage : des feuilles dans l'air qui passe ; `energie` W perdus à y traîner, `vitesse` de cet air, `longueur` une feuille. Tous relevés soixante fois par seconde.
struct Bruit {
    enum Genre : uint8_t { Choc, Frotte, Roule, Casse, Tranche, Perce, Explose, Tire, Moteur, Jet, Feu, Lames, Freine, Feuillage } genre;
    double t = 0;
    std::array<float, 3> p{}, d{};  // lieu ; direction (tir)
    float masse = 0;                // choc : masse mise en jeu ; balle : la sienne
    float vitesse = 0, fin = 0;     // m/s ; balle : à l'entrée et à la sortie
    float energie = 0;              // J : perdue au choc, laissée par la balle, dépensée à casser, libérée ; frottement : W
    float longueur = 0;             // m : rayon du contact, trajet dans la matière, étendue de la casse, longueur de la balle
    float calibre = 0, pression = 0, duree = 0;  // tir : souffle à 3 m dans l'axe, Pa et s ; choc : combien il dure quand `b` est un battant qui porte sur tout un bord, 0 si les deux pièces se touchent en un point
    int nombre = 1;                 // liens rompus, grains tranchés
    Vibrant a, b;                   // moteur : le bloc, le silencieux
    Regime moteur;
    Mecanisme arme;                 // tir
};
// Entre une source et l'oreille.
struct Obstacle { float surfacique = 0, detour = 0; bool la = false; };  // kg/m2 traversés ; m de chemin en plus par le bord
struct Paroi { std::array<float, 3> c, u, v, n; float hu, hv, surfacique; };  // un grand pan qui renvoie le son

}  // namespace sm
