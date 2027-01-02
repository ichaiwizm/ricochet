#pragma once
// Lire les objets de l'établi ; tant qu'un objet manque, des coques simples aux mêmes cotes tiennent sa place.
#include "Dedans.hpp"

namespace etabli {
struct Depart { std::string objet; Pose pose; bool fixe = false; float enfonce = 0; };
Modele lireModele(const std::string& dossier, const std::string& id);
std::vector<Depart> lireScene(const std::string& dossier);
Matiere matiereDe(const std::string& nom, const std::string& objet);
bool lireMaillage(const std::string& dossier, const Modele&, uint32_t rang, Forme&);
}  // namespace etabli
