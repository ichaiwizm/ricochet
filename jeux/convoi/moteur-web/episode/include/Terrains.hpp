#pragma once
// Un lieu entier fabriqué d'après `terrain`, dans la description d'un niveau : relief, sols, route, eau, ce qui est creusé, bâti, posé et planté. Même graine, même lieu.
// Il se rend comme une Vallee : tout ce qui sait se jouer dans la vallée du convoi s'y joue sans rien savoir de plus.
#include "Json.hpp"
#include "Sols.h"
#include "Vallee.hpp"
#include <functional>

namespace ep {
struct Terrain {
    enum Genre { Vallee, Prairie, Foret, Desert, Canyon, Montagne, Neige, Plage, Marais, ChampDeBataille, Village, Volcan, Savane, Ile, GENRES } genre = Vallee;
    bool dit = false;                       // faux : personne n'a rien demandé, c'est la vallée du convoi, telle quelle
    uint32_t graine = 1; float relief = .5f, taille = 1;  // relief : 0 plat, 1 très marqué ; taille : fois la normale, de .5 à 1.2 (la normale : 470 m de côté)
    int sol = -1;                           // SmSol ; -1 : celui du genre
    struct Semis { std::string genre; float quantite = -1; } rochers, arbres;  // genre vide et -1 : ceux du lieu ; quantite : 0 aucun, 1 beaucoup
    float eau = -1;                         // de même ; 0 : sec
    // Un endroit : un mot (autour, devant, derriere, gauche, droite, partout, route, colline, centre), ou des mètres depuis le poste du joueur, qui regarde vers les z négatifs.
    struct Ou { std::string mot; float x = 0, z = 0; };
    enum Quoi { Tranchee, Cratere, Barbeles, Ruine, Muret, Sacs, Bunker, Pont, Route, Riviere, Falaise, Bosquet, Souche, Epave, QUOIS };
    struct Element { Quoi quoi = Cratere; int nombre = -1; Ou ou; float etendue = 0; };  // nombre 0 : aucun, même si le genre en a ; etendue : m, 0 : selon leur nombre
    std::vector<Element> elements;
};
// why: un lieu ne s'ouvre au joueur qu'une fois regardé ; les autres lui rendent la vallée, et le lui disent
constexpr bool ouvert(Terrain::Genre g) { return g != Terrain::Vallee && g != Terrain::Canyon && g != Terrain::Volcan; }
constexpr bool FALAISES = false;            // de même pour la falaise qu'une phrase ajoute à un lieu
// Faux : `fautes` dit au modèle quoi corriger, une par ligne. `manque` : ce qui n'y sera pas, en français simple. Même usage que lireNiveau.
bool lireTerrain(const sm::Json&, Terrain&, std::string& fautes, std::string& manque);
const std::string& formatTerrain();         // le format, à mettre tel quel dans la consigne du modèle
std::vector<std::string> actifs(const Terrain&);  // les modèles qu'il pose, sous leur nom dans actifs/decor ; `type` les donne à `lieu`, un absent y est remplacé par une forme simple de même taille
std::shared_ptr<const Vallee> lieu(const Terrain&, const std::function<const sm::Actif*(const std::string&)>& type = {});
}  // namespace ep
