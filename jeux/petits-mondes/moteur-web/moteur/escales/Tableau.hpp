#pragma once
#include <string>
#include <vector>

// Un repère suit un point réel du décor. Coordonnées rapportées à la vue.
// Le dessin des repères ne fait pas partie des photos brutes de la maquette.
namespace escales {
enum Aspect { Etincelle = 1, Juste, Erreur, Arrivee, Piste, Survol, Trajet, Viseur, Cadre, Photo, Etoiles };
struct Repere {
    float x, y, taille;
    int aspect;
    bool relie;
    bool operator==(const Repere&) const = default;
};
// Ce qu'un geste de la règle fait entendre. Le lieu choisit ses prises dans sa fiche.
// « proche » : dans les mains du joueur, sans place dans le décor.
struct Bruit {
    const char* quand;
    float ou[3];
    bool proche;
};
struct Tableau {
    std::string titre, phrase;
    std::vector<Repere> reperes;
    bool enHaut=false;
    bool operator==(const Tableau&) const = default;
};
}
