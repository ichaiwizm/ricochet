#pragma once
// Un niveau dit par une phrase : ce que le modèle rend, lu et vérifié. Mission.cpp le joue, l'image lit les mines, le pont lit ce qui touche aux armes et à l'allure du joueur.
// Tout est facultatif : un champ absent a un défaut jouable. Le format envoyé au modèle est dans Dire.cpp.
#include "Episode.hpp"
#include "Meteo.hpp"
#include "Terrains.hpp"
#include <memory>
#include <string>
#include <vector>

namespace ep {
// Un endroit, dit en un mot ou en mètres. Tout se pose sur le relief, là où un homme tient debout.
struct Ou {
    enum Mot { Defaut, Autour, Devant, Derriere, Gauche, Droite, Colline, Route, Ravin, Crete, Herbes, Partout, Point, Sentier, Abri, Tranchee, Cratere, Barbeles, Ruine, Bunker, Village, Foret, Riviere, Eau, Pont, Epave } mot = Defaut;  // Autour, Devant… : du joueur, au moment où ça se pose ; un mot que ce lieu n'a pas : n'importe où
    float x = 0, z = 0;                     // Point : m depuis son poste sur la colline, qui regarde vers les z négatifs
};
const char* motDe(Ou::Mot);                 // celui du niveau écrit, et de Lieu::endroit
enum class Camp : uint8_t { Ennemi, Allie };
enum class Genre : uint8_t { Soldat, Tireur, Roquette };
enum class Ordre : uint8_t { Attaque, Garde, Patrouille };

struct Niveau {
    std::string nom;
    struct But { enum Quoi { ToutTuer, Survivre, Detruire, Atteindre, Libre } quoi = ToutTuer; float duree = 0; Ou ou; } but;  // duree : s ; 0 : sans limite
    struct Joueur {
        bool immortel = false, munitions = false;       // munitions : sans fin
        float vie = 1, vitesse = 1, saut = 1, degats = 1;  // fois la normale
        std::vector<std::string> armes; std::string arme;  // vides : toutes, la première en main
        Ou depart;                                      // Defaut : son poste, sur la colline
    } joueur;
    struct Vague {
        double quand = 0; int nombre = 10; Genre genre = Genre::Soldat; Ou ou; float etendue = 0;  // m, le rayon ; 0 : selon leur nombre
        Ordre mission = Ordre::Attaque; Camp camp = Camp::Ennemi; float vie = 1, precision = .5f;   // precision : 0 à 1 ; .5, celle du convoi
        double repete = 0; int fois = 1;                // s entre deux arrivées ; combien en tout, 0 : sans fin
    };
    struct Engins { std::string genre = "camion"; int nombre = 1; Ou ou; int soldats = 0; bool roule = false; };  // roule : sur la route
    struct Mines { int nombre = 20; Ou ou; float etendue = 0, puissance = 1; bool visibles = true; };             // puissance : fois une grenade
    struct Explosions { float parSeconde = 1; double de = 0, a = 1e9; Ou ou; float etendue = 0, puissance = 1; };
    struct Objets { std::string actif; int nombre = 1; Ou ou; float etendue = 0; };
    std::vector<Vague> vagues; std::vector<Engins> vehicules; std::vector<Mines> mines; std::vector<Explosions> explosions; std::vector<Objets> objets;
    struct Monde { float heure = -1, gravite = 9.81f, temps = 1, vent = -1; } monde; Terrain terrain; Meteo meteo;  // terrain : le lieu, fabriqué avant la partie, il n'y change plus ; l'heure dite par la météo est celle du monde ; heure : 0 à 24, -1 : celle du jeu ; temps : 1, la normale ; vent : m/s, -1 : celui du jeu
    // Seulement dans un changement en cours : ce qui s'en va d'abord.
    bool retireSoldats = false, retireAllies = false, retireMines = false, retireExplosions = false, retireVehicules = false, retireObjets = false, retireVagues = false, butChange = false, meteoChange = false;
    int pris = 0;                                   // la place que tout ceci demande dans la simulation, en morceaux ; ce qui a disparu ne la rend pas

    static constexpr int HOMMES = 10000, ENSEMBLE = 24, MINES = 2000, VEHICULES = 4, OBJETS = 40;  // tenus en même temps ; ENSEMBLE : ceux qui ont un vrai corps, les autres attendent leur tour
    static constexpr float EXPLOSIONS = 20, GRENADE = 3e5f;                         // par seconde ; J
};

// Faux : le modèle doit recommencer, `fautes` lui dit quoi, une par ligne, avec ce qui est permis. Vrai : jouable ; `manque` dit au joueur ce qui n'y sera pas, en français simple, vide si rien.
bool lireNiveau(const std::string& json, Niveau&, std::string& fautes, std::string& manque);
// Le même format, partiel, sur un niveau en cours : un champ écrit remplace ; `plus` ne garde des listes que ce qui s'ajoute, et `Niveau` les a toutes ; "retire" est lu dans `plus`.
bool changerNiveau(const std::string& json, Niveau&, Niveau& plus, std::string& fautes, std::string& manque);
std::vector<std::string> objets(const Niveau&);         // les actifs à lire avant de le poser, véhicules et armes des soldats compris
std::string butDit(const Niveau&, int ennemis);         // une phrase pour l'écran d'avant ; `ennemis` : le nombre tenu

// Une mine posée. L'image la dessine tant qu'elle est là et visible.
struct Mine { V3 p; float energie; bool visible, la = true; };
}  // namespace ep
