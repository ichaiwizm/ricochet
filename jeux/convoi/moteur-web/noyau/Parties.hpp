#pragma once
// Les parties d'un gros objet, par leur nom simple : « porte gauche », « capot », « réservoir ». Un camion a plus de mille pièces ; personne ne dit « secteur de lève-vitre ».
#include "Noyau.hpp"
#include <string>
#include <vector>

namespace sm {
constexpr size_t BEAUCOUP = 40;  // au-delà, la scène donnée au modèle nomme des parties et non chaque pièce

std::string nommer(const std::string&);  // tel qu'on l'écrit dans une formule : minuscules, sans accent, tout le reste en « _ »

struct Partie { std::string nom; std::vector<int> pieces; };
std::vector<Partie> parties(const Actif&);
// Les pièces que ce nom désigne : une partie, sinon le début d'un nom de pièce, sinon des mots de ce nom. Vide : rien ne s'appelle ainsi.
std::vector<int> designer(const Actif&, const std::string& nom);
// Les ouvertures (portière, capot, hayon) que ces pièces désignent ; celle qui en porte une autre passe seule.
std::vector<int> ouvrants(const Actif&, const std::vector<int>& pieces);
}  // namespace sm
