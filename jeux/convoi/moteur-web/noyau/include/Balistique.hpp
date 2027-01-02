#pragma once
// La balle seule : son vol dans l'air, et ce qui lui arrive dans la matière. Ne connaît ni les objets, ni le temps enregistré, ni l'image.
#include "Noyau.hpp"

namespace sm {

using D3 = std::array<double, 3>;

// Densité de l'air, kg/m3, et vitesse du son, m/s.
double densite(const Air&);
double son(const Air&);
// Coefficient de traînée du projectile de référence à ce nombre de Mach.
double coefficient(Loi, double mach);

// L'état d'une balle, en l'air ou dans la matière.
struct Balle {
    D3 p{}, v{};            // m, m/s
    double t = 0, vol = 0;  // l'heure du monde, et la durée passée en l'air depuis le canon
    float masse = 0;
    float ouverture = 1;    // calibre / calibre d'origine : elle s'écrase
    float bascule = 0;      // angle entre l'axe et la trajectoire, rad : au-delà elle se met en travers, puis finit culot devant
    float tour = 0;         // de quel côté elle bascule, tiré du tir lui-même
    bool instable = false;  // elle a déjà traversé quelque chose : elle vole mal
    double vitesse() const;
    double energie() const { double s = vitesse(); return .5 * masse * s * s; }
};
Balle chargee(const Projectile&, V3 origine, V3 direction, double t);

// Avance en l'air de dt secondes : pesanteur, frein de l'air selon la vitesse, vent, dérive due à la rotation.
void voler(Balle&, const Projectile&, const Milieu&, double dt);

// La face par laquelle elle est entrée ; tant qu'elle en est proche, la matière la repousse dehors : c'est de là que viennent ricochet et déviation.
struct Face { D3 p{}, n{}; bool la = false; double reste = 1e9; };  // reste : ce que l'objet a encore devant elle, m
struct Perte { double energie = 0; D3 elan{}; float detachee = 0; };  // ce que la matière reçoit ; `detachee` : masse arrachée à la balle
// Avance de `ds` mètres dans une matière.
float cassant(const Matiere&);  // 0 : se déchire, 1 : vole en éclats
Perte percer(Balle&, const Projectile&, const Matiere&, const Face&, double ds);
// Plus grand pas utile dans cette matière.
double pasPercer(const Balle&, const Projectile&);

// Angle à donner au canon au-dessus de la ligne de visée pour toucher à `distance`, et angle de côté qui annule dérive et vent, rad.
struct Reglage { double hausse = 0, cote = 0, temps = 0, vitesse = 0; bool atteint = false; };
// `montee` : la part de la visée qui va vers le haut (sinus de l'angle). En descente la même hausse porte trop haut : le poids aide la balle à avancer, et la tire moins loin de sa ligne.
Reglage regler(const Projectile&, const Milieu&, double distance, double sousLunette = 0, double montee = 0);
// Une direction de visée devient la direction du canon.
V3 pointer(V3 visee, const Reglage&);

// Les munitions du jeu, valeurs et sources dans Balistique.cpp.
const std::vector<Projectile>& munitions();
Projectile chevrotine();              // un des neuf plombs du fusil à pompe
Projectile roquette(float charge);  // celle du lance-roquettes ; charge : J au contact
}
