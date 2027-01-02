#pragma once
// Le temps qu'il fait. `Meteo` : ce qu'un niveau demande. `Climat` : ce qu'il en est à une heure donnée ; la même heure rend toujours le même temps, au ralenti comme en remontant.
// Rien ici ne dessine, ne sonne ni ne pense : l'image, le son, la mission et le feu lisent tous le même `Temps`. Beau et sans vent dit : tout vaut zéro et rien ne coûte.
#include "Air.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sm { struct Json; class Simulation; }
namespace ep {
struct Meteo {
    enum Genre : uint8_t { Beau, Nuages, Pluie, Orage, Brouillard, Neige, Sable, Cendres, GENRES };
    struct Etat { std::array<bool, GENRES> genre{true}; float force = .6f, vent = -1, cap = -1, brouillard = -1; };  // plusieurs genres à la fois : pluie et brouillard ; vent : m/s à 10 m, -1 : celui du genre ; cap : degrés où il va, 0 vers +z, 90 vers +x, -1 : au choix du jeu ; brouillard : 0 à 1, -1 : selon le genre
    Etat depart; float heure = -1;                       // 0 à 24, -1 : celle du jeu
    struct Change { double quand = 60, duree = 20; Etat vers; }; std::vector<Change> change;  // s depuis le début, ou depuis la demande si elle arrive en cours de partie ; duree : s pour y passer
    bool dit = false;                                    // quelque chose est demandé
    bool rien() const { return !dit; }
};
// Lit l'objet « meteo ». Un champ écrit remplace, le reste demeure ; `change` écrit remplace toute la liste. Faux : `fautes` dit quoi et ce qui est permis, une par ligne.
bool lireMeteo(const sm::Json&, Meteo&, std::string& fautes, std::string& manque);

// Le temps à un instant. Tout de 0 à 1 sauf ce qui est dit.
struct Temps {
    float nuages = 0, pluie = 0, orage = 0, brouillard = 0, neige = 0, sable = 0, cendres = 0;  // ce qui est dans l'air
    float mouille = 0, flaques = 0;                      // le sol : sa terre foncée et luisante ; l'eau dans ses creux, plus lente à venir et à partir
    float blanc = 0, gris = 0, poudre = 0;               // ce qui s'est déposé : neige, cendre, sable
    float vent = 0, cap = 0, rafales = 0; bool ventDit = false;  // m/s à 10 m ; faux : le vent du jeu ne change pas
    float portee = 1e9f;                                 // m, jusqu'où un homme en distingue un autre ; 1e9 : rien ne gêne
    float bruit = 0;                                     // ce que la pluie et le vent couvrent : 0 rien, 1 on n'entend plus que ce qui est tout près
    bool rien() const { return nuages + pluie + orage + brouillard + neige + sable + cendres + mouille + flaques + blanc + gris + poudre <= 0; }
};
// Le brouillard et ce qui tombe, tels que l'image et les yeux les traversent.
BrouillardGPU brouillard(const Temps&);
// Ce qu'on voit encore de b depuis a, 1 : tout, 0 : rien ; sous 0,05 un homme ne s'y distingue plus. `air` : Vent::air à cet instant, les nappes avancent avec lui.
float aTravers(const Temps&, const AirGPU& air, const std::array<float, 3>& a, const std::array<float, 3>& b);
struct Eclair { double t; float x, z, haut; float force; uint32_t graine; };  // où il tombe, m ; haut : d'où il part ; force 0 à 1

class Climat {
public:
    void poser(const Meteo&, uint64_t graine);           // au début de la partie, à l'heure zéro
    void changer(const Meteo&, double t);                // en cours de partie : on y passe en `duree` du premier changement, vingt secondes sinon
    Temps a(double t) const;
    void eclairs(double de, double jusque, std::vector<Eclair>&) const;  // ceux qui tombent dans ]de, jusque]
    void souffler(sm::Simulation&, double t);            // donne son vent à la simulation quand il a changé : c'est le seul vent, herbe, arbres, fumée, feu, pluie et balles le lisent
    bool rien() const { return etapes_.empty(); }
private:
    struct Etape { double t, duree; std::array<float, 8> avant, vers; float vent0, vent1, cap, rafales; bool ventDit; };  // nuages, pluie, orage, brouillard, neige, sable, cendres
    std::vector<Etape> etapes_; uint64_t graine_ = 1; float vent_ = -1, cap_ = -1;
    void ajouter(double t, double duree, const Meteo::Etat&);
    std::array<float, 8> air(const Etape&, double t) const;
};
}  // namespace ep
