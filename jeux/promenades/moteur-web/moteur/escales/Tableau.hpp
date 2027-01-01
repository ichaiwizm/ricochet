#pragma once
#include <string>
#include <vector>

// Un repère suit un point réel du décor. Coordonnées rapportées à la vue.
// Le dessin des repères ne fait pas partie des photos brutes de la maquette.
namespace escales {
enum Aspect { Etincelle = 1, Juste, Erreur, Arrivee, Piste, Survol, Trajet };
struct Repere {
    float x, y, taille;
    int aspect;
    bool relie;
    bool operator==(const Repere&) const = default;
};
struct Tableau {
    std::string titre, phrase;
    std::vector<Repere> reperes;
    bool enHaut=false;
    bool operator==(const Tableau&) const = default;
};
}
