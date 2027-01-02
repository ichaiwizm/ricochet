#pragma once
// Comment la matière garde sa forme cédée : des marques datées, dans le repère au repos de l'objet. La physique et l'image lisent la même forme.
#include "Noyau.hpp"

namespace sm {

struct Point { V3 p; float etat; };  // etat : 0 intact, vers 1 meurtri, vers -1 mis à nu
// Où est passé ce point du repos, sous ces marques (dans l'ordre du temps).
Point deplacer(const std::vector<const Marque*>&, V3 repos);
// Vrai si la matière a été arrachée ici : fente entre deux pétales, bouchon emporté par la balle.
bool dechire(const Marque&, V3 repos);
// Jusqu'où cette marque change la forme autour de `p`, et la finesse qu'il faut au plus près pour la montrer.
float portee(const Marque&);
float finesse(const Marque&, float distance);
// Un pneu sur le sol : `bas` est la direction du sol au repos, `h` la hauteur de l'axe. Rend le point écrasé.
V3 rouler(const Pneu&, V3 repos, V3 bas, float h);

// Ce qu'un choc fait à une tôle : profondeur et rayon de la bosse pour cette énergie, et ce qu'il en reste quand elle se déchire.
struct Bosse { float creux = 0, rayon = 0, reste = 0; };
Bosse bosseler(const Matiere&, float energie, float contact, float largeur, float bord, float deja);
// Débit d'une fuite : pression relative après `dt`, pour un trou d'aire donnée.
float fuir(float pression, float volume, float aire, float dt);
// Énergie pour séparer deux morceaux, J/m2, selon le sens du fil et la direction qui les sépare.
float tenir(const Matiere&, V3 fil, V3 normale);

}  // namespace sm
