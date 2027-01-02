#pragma once
// Ce qu'on demande en français devient un petit script : une liste d'actes en JSON, vérifiée puis jouée au temps de la physique.
// Les capacités et les fonctions vivent dans deux tables (Script.cpp) ; la consigne, le schéma et la vérification en sortent.
#include "Json.hpp"
#include "Noyau.hpp"
#include "Solidite.hpp"
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace sm {

// Une chose de l'image que le script peut choisir par son nom : la lumière…
struct Choix { std::string nom, doc; std::vector<std::string> mots; std::function<void(int)> faire; };
// L'heure, l'air et les lampes de l'app. Une lampe se désigne par son numéro : la reposer la remplace, donc rejouer un script n'en ajoute pas.
struct Eclairages {
    struct Lampe { int n; V3 p, vers; float candelas; bool phare; };
    struct Vu { float heure = -1, brume = 0; std::vector<Lampe> lampes; };  // heure négative : un des éclairages posés
    std::function<Vu()> lire;             // absente : l'app ne sait pas éclairer
    std::function<void(float)> heure;
    std::function<void(float vue, float couche)> brume;
    // couleur : rouge, vert, bleu de 0 à 1 ; nulle, la teinte suit les kelvins
    std::function<void(int n, V3 p, float lumens, float kelvins, V3 couleur)> lampe;
    std::function<void(int n, V3 p, V3 vers, float candelas, float demiAngle, float kelvins, V3 couleur)> phare;
    std::function<void(V3 p, float candelas, float kelvins, float duree, V3 couleur)> eclair;
    std::function<void(V3 p, float joules)> bouche;  // un coup vient de partir : la flamme et sa lueur se lisent dans Debris
    std::function<void(int n, V3 p, V3 vers)> deplacer;
    std::function<void(int)> eteindre;    // 0 : toutes
};
struct Regard { V3 oeil{0, .15f, .65f}, cible{0, .06f, 0}; };

// Ce que l'app met à disposition du script.
struct Hote {
    struct Objet { const Actif* actif; std::shared_ptr<const Type> type; Solidite solidite; bool poids = false, aMesurer = false; };  // aMesurer : sa solidité n'est pas encore connue, elle se mesure à la première question
    std::vector<Objet> objets;            // ceux qu'on peut faire apparaître, et les poids
    std::vector<Projectile> projectiles;
    std::vector<Choix> choix;
    Eclairages lumiere;
    std::function<Regard()> regard;
    std::function<void(V3 cible, float distance, float tour, float hauteur)> cadrer;  // m, degrés ; tour : par rapport au regard d'avant
    std::function<void(int)> suivre;      // la vue accompagne l'objet de ce grain ; -1 : elle ne suit plus
    std::function<void(const std::vector<int>&)> touche;  // les grains sur lesquels un acte vient d'agir
    std::function<void(float)> ralenti;   // 1 = vitesse réelle
    std::function<void()> remettre;       // à la place de Simulation::remettre, si l'image a des choses à remettre aussi
    std::function<void(const Type*)> ne;  // un exemplaire de plus vient de naître
    int suivi = -2;                       // l'objet que la vue suit ; -1 aucun, -2 : l'app ne sait pas suivre
    bool zero = false;                    // l'app sait revenir comme à l'ouverture
    float gravite = 9.81f;                // celle de la scène de départ
    float vitesse = 1;                    // celle à laquelle on regarde, à l'instant de la demande
    int clicGrain = -1;                   // le grain montré, et où
    V3 clicPoint{};
    bool clique = false;                  // vrai : cliqué ; faux : au milieu de l'image
};

struct Echange { std::string phrase; Json script; std::string bilan; };

// Ce qui coulisse dans cet objet : où en est sa course, de 0 à 1 ; `vitesse` non nulle : la main le mène. Faux s'il est parti.
bool glisser(Simulation&, int exemplaire, const Liaison&, float vitesse, float& part);

class Script {
public:
    Script(Simulation&, Hote&);
    ~Script();
    static bool eclaire(const Json&);       // il touche à la lumière
    static bool seulementVue(const Json&);  // « ralentis », « suis la pomme » : on regarde autrement ce qui se joue, sans l'arrêter
    // Ce qu'on envoie au modèle : la consigne ne change qu'avec les capacités, la scène à chaque demande.
    std::string consigne() const;
    Json outil() const;   // la fonction `jouer`, schéma strict
    Json scene() const;   // lue dans le moteur à l'instant
    std::string bilan() const;  // ce que le dernier script a donné
    Json demande(const std::string& phrase, const std::vector<Echange>& avant, const Json* refuse = nullptr, const std::string& fautes = "") const;

    // Lit et vérifie. Rend les erreurs, une par ligne ; vide si le script peut se jouer.
    std::string charger(const Json&);
    void jouer();         // à l'instant présent ; la suite se fait pas à pas avec la physique
    void arreter();
    bool enCours() const;
    double depuis() const;
    const std::vector<std::string>& notes() const;  // ce qui n'a pas pu se faire en route
    std::string recit() const;  // la ligne montrée : ce qui n'a pas eu lieu ou ne se voit pas, lu dans le monde à l'instant ; vide quand tout se voit
    int actes() const;

    struct Interne;
private:
    std::unique_ptr<Interne> in_;
};

std::string motDuBriquet(const Simulation&);  // vide si le briquet n'a rien refusé
}  // namespace sm
