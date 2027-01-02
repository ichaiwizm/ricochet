#pragma once
// Un niveau dit en une phrase : ce qu'on envoie au modèle, et ce qu'on garde de sa réponse. Le format lui-même est lu par Niveau.
#include "Json.hpp"
#include <string>

namespace ep {
// Ajoute le niveau à une demande du bac à sable : le même aller-retour choisit entre `jouer` et `niveau`.
void proposerNiveau(sm::Json& demande);
// Pendant la partie : `courant`, le niveau joué ; `etat`, où il en est, en une ligne. La réponse ne contient que ce qui change.
sm::Json demanderChangement(const std::string& phrase, const std::string& courant, const std::string& etat, const std::string& refuse = "", const std::string& fautes = "");
// La réponse sans ce que le modèle n'a pas dit ; vide si elle est illisible.
std::string nettoyer(const std::string& reponse);
}  // namespace ep
