#pragma once
// Le départ d'une partie avec les vrais objets : les véhicules à la file sur la route, les soldats assis dedans.
#include "Mission.hpp"
#include "Soldats.hpp"
#include "Vallee.hpp"

namespace ep {
constexpr const char *SOLDAT = "soldat", *ARME = "fusil-assaut";
std::vector<std::string> objets(const Reglage&);  // ce que `type` devra savoir rendre
// `mouvements` : outils/mouvements/mouvements.bin. `type` : un objet déjà lu, qui vit au moins autant que la scène. `vider` : la scène, décor compris, prête à recevoir le convoi.
// `voir` : la bouche et l'énergie du feu quand un ennemi tire ; peut être vide.
Poser depart(std::shared_ptr<const Vallee>, std::shared_ptr<const std::string> mouvements, std::function<Modele(const std::string&)> type, std::function<void(sm::Simulation&)> vider, std::function<void(V3, float)> voir = {});
}  // namespace ep
