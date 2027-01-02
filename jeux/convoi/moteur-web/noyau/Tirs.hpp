#pragma once
// Interne au cœur : une balle partie, de son départ à son arrêt.
#include "Balistique.hpp"

namespace sm {
struct Simulation::EnVol {
    Projectile pr;
    Balle b;                   // à sa sortie du canon ou de la dernière chose traversée
    std::vector<Balle> air;    // la suite s'il n'y a rien sur sa route, un point par pas
    Tir reel;                  // ce qui est vraiment arrivé jusqu'à `b`
    double prevu = -1;         // la prochaine rencontre attendue
    int quitte = -1;           // l'objet qu'elle vient de quitter
    double libre = 0;          // et l'heure à partir de laquelle elle peut le retoucher
    bool terre = false;        // au bout de `air`, il y a le sol ou le décor
    bool finie = false, eclate = false;  // eclate : sa charge vient de toucher
};
}
