#pragma once
#include "Noyau.hpp"

namespace sm {
// La fiche seule suffit pour préparer la physique à la construction. Le chargement
// des images, du tissu et de la peau reste à la charge de l'appareil.
struct FicheActif {
    Actif actif;
    bool peau = false, tissu = false;
};
std::optional<FicheActif> lireFicheActif(const std::string& texte);
// Les poses de passager manquantes des fiches antérieures, avec la table de fabrication.
void completerPassagers(Actif&, const std::string& texte);
}
