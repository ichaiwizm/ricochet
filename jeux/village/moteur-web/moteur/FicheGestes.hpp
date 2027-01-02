#pragma once
// Les gestes d'une promenade tels que la fiche du lieu les déclare. Rien d'Apple ici : le serveur
// relit la fiche avec ce même code. Mètres et degrés, dans le repère du monde.
#include "Promenade.hpp"
#include <string>
#include <vector>

/// Un endroit où reposer un objet. `ou` est le point d'appui de sa forme.
struct DepotMonde { std::string id; P3 ou; float cap = 0; };

/// Ce qui se constate à un instant. Sert aux petites histoires et aux réactions.
struct ConditionMonde {
    enum Genre { Fait, Porte, Assis, Tenu, Pose, Pres, Loin } genre = Fait;
    enum Allure { Toute, Arret, Marche, Course } allure = Toute;
    int geste = -1, depot = -1;   // depot : -1 pour la place d'origine
    std::string objet;            // Pres et Loin : l'objet d'une réaction, à défaut d'un geste
    P3 point{};                   // Pres et Loin : un endroit, à défaut de geste et d'objet
    float distance = 0;
    bool ouverte = false;
};

struct GesteMonde {
    enum Genre { Porte, Assise, Lecture, Prise, Regard } genre = Regard;
    std::string id, objet, verbe;
    float portee = 1.5f;
    // Porte : du gond au bord libre, fermée. Elle tourne (degrés) ou glisse (mètres vers le bord libre).
    P3 gond{}, bord{}; float tourne = 0, glisse = 0; bool ouverte = false, passage = true;
    // Assise : vers où l'on regarde, et les yeux au-dessus du siège.
    float cap = 0, site = 0, hauteur = .74f;
    // Lecture, ou prise qui se lit en main. Une conversation utilise les mêmes
    // touches, sans prendre l'objet ni lui faire jouer les bruits d'un livre.
    bool parole = false;
    // Ce qu'elle dit à certaines étapes de l'histoire, à la place de ses répliques.
    struct Suite { std::vector<std::string> etapes, pages; };
    std::vector<Suite> suites;
    std::string titre; std::vector<std::string> pages; bool fixe = false;   // fixe : une affiche se lit sur son mur
    // L'angle de l'objet dans la main, et les places où une prise peut rester.
    float main = 0; std::vector<DepotMonde> depots;
    // Regard : d'où, vers quoi si ce n'est pas un objet, et l'ouverture de l'œil.
    P3 depuis{}, vers{}; float rayon = 1.5f, champ = 30;
};

struct ReactionMonde {
    enum Fait { Tourner, Aller } fait = Tourner;
    std::string objet; float avant = 0;   // avant : l'angle du devant dans le dessin de l'objet
    std::vector<ConditionMonde> quand; float pendant = 0;
    P3 vers{}; float cap = 0, vitesse = 1;
};

struct IssueMonde { std::vector<ConditionMonde> quand; float pendant = 0; int vers = -1; };
struct EtapeMonde { std::string id, dit; std::vector<IssueMonde> issues; bool fin = false; };

struct FicheGestes {
    bool velo = false;                   // le lieu possède un vélo qui peut être emprunté
    std::vector<GesteMonde> gestes;
    std::vector<ReactionMonde> reactions;
    std::vector<EtapeMonde> etapes;       // la première ouvre l'histoire ; vide s'il n'y en a pas
    /// Rend une phrase vide si tout est compris, sinon la raison du refus.
    std::string lire(const std::string& texte);
};
