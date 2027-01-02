#pragma once
// Le langage `recit`, version 1 : RECIT.md. Ici, sa forme lue ; les mots n'existent plus que dans Recit.cpp.
#include "Lieu.hpp"
#include <set>
namespace traque {
/// Quelque chose du lieu qu'on désigne : une porte, une place, un mobile.
struct Cible { enum Genre : uint8_t { Rien, Porte, Place, Mobile } genre = Rien; int i = -1; bool operator==(const Cible& o) const { return genre == o.genre && i == o.i; } };
struct Ou { enum Genre : uint8_t { Rien, Chose, Joueur, Rodeur, Point } genre = Rien; Cible c; P3 p; float derriere = 0; };   // p : décalage, ou le point

enum class SiC : uint8_t { Toujours, Tous, Un, Non, Dans, Pres, Lu, Tient, Agi, Regarde, AVu, Quitte, HorsChamp, Temps, Depuis, Bruit, Silence, Rodeur, Ouverte, Fermee, Verrouillee, Essaye, Marque, Lampe, Tourne, Accroupi, Retient, Manivelle, Courant, Saisi, Intensite };
struct Condition {
    SiC mot = SiC::Toujours; std::vector<Condition> c; std::vector<int> ids; Cible cible; int vue = -1, combien = 0; float x = 0, distance = 2; bool oui = true;
    // rodeur
    int present = -1, alerte = -1, vu = -1; float moins = -1, plus = -1; uint32_t allures = 0; std::vector<int> pieces;
};

enum class Fais : uint8_t { Attendre, Si, Choix, Marquer, Effacer, Aller, Bouger, Pencher, Balancer, Montrer, Cacher, Ouvrir, Fermer, Verrouiller, Deverrouiller, Bruit, Taire, Echo, Courant, Lampes, LampeMain, Donner, Retirer, Texte, Moment, Peur, Repere, Noir, Fin, Rodeur };
enum class LampeMain : uint8_t { Donner, Retirer, Eteindre, Pleine, Poser, Tourner, Arreter };
enum class Ordre : uint8_t { Present, Absent, Ronde, Passer, Garder, Zone, Attirer, Sourd, Inoffensif };
struct Acte {
    Fais mot = Fais::Attendre; Condition si; std::vector<int> listes, ids; int id = -1, sorte = 0, combien = 1; Ou ou; bool aOu = false, aCap = false, vu = false, claque = false, muet = false, vacille = false, attire = false, ecrit = false, immobile = false, sursaut = false, actif = true, roulis = false;
    float x = 0, en = 0, cap = 0, force = 1, portee = 0, couvre = 0, dure = -1, marche = 0, arret = 0, retard = 1; std::string recette, matiere, nom;
};
using Actes = std::vector<Acte>;

struct Ecrit { std::string id, genre, contenu; float duree = 4; };
struct Objet { std::string id, verbe; int mobile = -1; Condition si; int actes = -1; };
struct Geste { std::string id, verbe; Cible ou; Condition si; float duree = 0, portee = 0; std::string recette, matiere; int actes = -1, refus = -1, fois = 1; };
struct Suivi { Condition si; bool toujours = false; int actes = -1, vers = -1; };
struct Etape { std::string id; int entree = -1; std::vector<Suivi> quand; };
struct Regle { std::string id; Condition si; std::vector<int> pendant; int actes = -1, fois = 1; float repos = 0; };

/// Ce qui est arrivé, et quand : gestes, puis objets, textes, règles, étapes, marques, à la suite dans un seul tableau.
enum class Fait : uint8_t { Geste, Objet, Texte, Regle, Etape, Marque };

struct Recit {
    std::string titre; int debut = 0, depart = -1; uint32_t empreinte = 0;
    bool lampe = false; int lampeMobile = -1; float courant = 0; int moment = 0; std::vector<int> verrous, caches; std::vector<std::pair<int, float>> ouvertes;
    std::map<int, int> cles;                     // porte vers objet
    std::vector<Ecrit> textes; std::vector<Objet> objets; std::vector<Geste> gestes; std::vector<Etape> etapes; std::vector<Regle> regles; std::vector<int> reveils;
    std::vector<std::string> marques, tenus; std::vector<Actes> listes; std::vector<Cible> vues;   // vues : ce qu'il faut suivre des yeux
    int fait(Fait f, int i) const { const size_t n[] = {gestes.size(), objets.size(), textes.size(), regles.size(), etapes.size(), marques.size()}; size_t s = size_t(i); for (int k = 0; k < int(f); ++k) s += n[k]; return int(s); }
    int faits() const { return fait(Fait::Marque, int(marques.size())); }

    bool lire(const Lieu&, const std::string& texte, const std::vector<std::string>& recettes, std::string& erreur);
    /// L'histoire peut-elle toujours finir, en ne faisant que le strict nécessaire ? (Issue.cpp)
    bool finissable(const Lieu&, std::string& erreur) const;
};
extern const std::vector<std::string> MOMENTS;   // calme, attente, menace, poursuite, relache, fin
}  // namespace traque
