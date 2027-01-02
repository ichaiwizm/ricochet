#pragma once
// Les armes du joueur : laquelle il a en main, ce qu'il lui reste, quand le coup part et comment l'arme bouge. Les balles sont celles du noyau.
// Aucune image ni touche ici ; il ne tire pas lui-même : il dit d'où, vers où et quoi, l'épisode le lance.
#include "Episode.hpp"
#include "Balistique.hpp"

namespace ep {
struct Arme {                               // episode/joueur.json, "armes"
    std::string objet, balle;               // l'actif ; la munition du noyau, ou "chevrotine", ou "roquette"
    std::string nom;                        // à l'écran
    int plombs = 1; bool automatique = false;
    float cadence = 1;                      // coups par seconde
    int chargeur = 1, reserve = 0;
    bool uneParUne = false;                 // il glisse les cartouches une à une ; un tir l'interrompt
    float recharge = 2, rechargeVide = 0;   // s ; par cartouche si uneParUne ; vide : 0, la même
    float sortie = .5f, range = .3f, viser = .25f;  // s
    float grossit = 1;                      // en visant
    float gerbe = 0;                        // milliradians, l'arme elle-même
    float hanche = 25, marche = 20, enLAir = 40, chauffe = 0;  // milliradians, sans viser ; ajoutés à pleine allure, en l'air, par coup qui se suit
    float monte = 6, cote = 2, revient = 9; // milliradians par coup ; part du recul rendue par seconde
    float poids = 1;                        // sur l'allure du joueur
    float charge = 0;                       // J, une roquette
};
constexpr int PORTEES = 5;                  // il part avec les premières du fichier
struct Posture { Tenue tenue = Tenue::Debout; float allure = 0; bool enLAir = false, court = false; };  // allure : m/s

class Arsenal {
public:
    enum class Geste { Prete, Sort, Range, Recharge, Attend };  // Attend : entre deux coups
    Arsenal(std::vector<Arme>, uint64_t graine = 1);
    void remplir();                         // tout à neuf, la première en main
    // La main.
    bool choisir(int rang);
    void suivante(int sens);
    void gachette(bool);
    void viser(bool);
    bool recharger();
    // Le temps. Rend combien de coups partent pendant dt ; pour chacun, `coup` donne ses projectiles.
    int avancer(float dt, const Posture&);
    struct Trait { V3 vers; const sm::Projectile* balle; };
    void coup(V3 vers, std::vector<Trait>&);      // vers : unitaire, où il regarde

    int rang() const; const Arme& arme() const; const std::vector<Arme>& armes() const;
    int balles() const, reserve() const;          // de celle en main
    int balles(int rang) const, reserve(int rang) const;
    void rendre(int rang, int cartouches);        // trouvées par terre
    bool vide() const;                            // plus rien à tirer, toutes armes comprises
    Geste geste() const; float part() const;      // où en est ce geste, 0 à 1
    float visee() const;                          // 0 : à la hanche ; 1 : l'œil au viseur
    float ecart() const;                          // milliradians, le rayon où peut partir la balle : la croix à l'écran
    float reculH() const, reculC() const;         // milliradians à ajouter au regard, vers le haut et vers la droite
    int coups() const;                            // tirés depuis le début
private:
    struct Dedans; std::shared_ptr<Dedans> d_;
};
// "armes" et "corps" de episode/joueur.json. Faux : illisible, rien n'est changé.
struct Allures;
bool lireJoueur(const std::string& json, std::vector<Arme>&, Allures&);
}  // namespace ep
