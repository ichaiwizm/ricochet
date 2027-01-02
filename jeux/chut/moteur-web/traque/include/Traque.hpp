#pragma once
// Être cherché par quelque chose qui entend. Aucun nom de lieu, d'objet ou de personnage ici ; rien d'Apple : se compile sur le serveur.
// Mètres, x est, y nord, z haut, angles en radians (cap 0 = est, sens direct). Le hasard part d'une graine, jamais de l'horloge.
#include "../../moteur/Promenade.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace traque {

struct Entrees {
    float avant = 0, cote = 0;                  // -1 à 1
    float cap = 0, site = 0;                    // où l'on regarde
    bool court = false, accroupi = false;
    bool souffle = false;                       // retenir sa respiration, tant que c'est tenu
    bool manivelle = false;                     // tourner la manivelle, tant que c'est tenu
    bool agir = false, passer = false;          // vrais une seule image
    bool tenir = false;                         // vrai tant que la touche d'agir reste enfoncée : une porte s'ouvre doucement
    float tete = 1;                             // mouvement de tête en marchant, 0 : aucun
};

/// Ce qui doit s'entendre. `recette` est un nom connu de son/Scene.hpp. `cle` > 0 : son qui dure, redonné à chaque image, éteint quand il cesse.
struct Bruit { std::string recette, matiere; P3 p; float force = 1; int cle = 0; uint32_t graine = 1; };

/// Un objet du lieu dont la pose change. `cle` est celle de la table des objets de monde.bin.
struct Pose { std::string cle; P3 p; float cap = 0; bool visible = true; float roulis = 0, tangage = 0; };   // roulis : autour de l'axe devant (balancier) ; tangage : autour de l'axe de côté (trappe)

struct Texte { std::string genre, contenu; float reste = 0; };   // genre : note, pensee, telephone, titre

enum class Allure : uint8_t { Absente, Immobile, Ecoute, Marche, Cherche, Poursuit, Saisit };
struct Rodeur { bool visible = false; P3 p; float cap = 0, vitesse = 0, phase = 0, tete = 0, penche = 0; Allure allure = Allure::Absente; };

struct Vue {
    P3 oeil; float cap = 0, site = 0, roulis = 0;
    float lampe = 0;                            // 0 éteinte, 1 pleine ; faiblit seule quand on ne tourne plus
    float manivelle = 0;                        // angle, pour la main
    float courant = 0;                          // lampes du lieu, 0 à 1
    float peur = 0;                             // 0 à 1 : battement, souffle, bord de l'image, choix de la musique
    float noir = 0;                             // 1 : écran noir (réveil, fin)
    std::string piece, viser;                   // la pièce ; le verbe proposé (« Ouvrir »), vide s'il n'y a rien
    bool enMain = false;                        // la lampe est tenue ; faux quand elle est posée dans le lieu
    std::string tient;                          // l'objet tenu dans l'autre main, vide sinon
    std::string moment;                         // calme, attente, menace, poursuite, relache, fin
    bool fini = false;
    std::string lampePosee;                     // clé du mobile qui porte la lampe quand elle n'est pas tenue, vide sinon
    std::vector<float> lampes;                  // une valeur 0 à 1 par lampe de lieu.json, dans son ordre, courant et `force` de la lampe compris
};

class Traque {
public:
    Traque(); ~Traque();
    /// `lieu` : lieu.json. `scenario` : récit. Rend faux et dit pourquoi, sans rien commencer.
    bool charger(const Hauteurs& sol, const std::string& lieu, const std::string& scenario, float intensite, uint32_t graine, std::string& erreur);
    void avancer(const Entrees&, double dt);
    const Vue& vue() const;
    const Rodeur& rodeur() const;
    const std::vector<Pose>& poses() const;     // seulement ce qui diffère du repos
    const std::vector<Bruit>& bruits() const;   // de cette image
    const std::vector<Texte>& textes() const;
    /// 0 : rien entre les deux ; 1 : complètement étouffé. Murs et portes fermées ; sert au son.
    float etouffe(P3 source, P3 oreille) const;
    /// Par où un bruit arrive vraiment : la porte ouverte la plus proche sur son chemin.
    P3 passage(P3 source, P3 oreille) const;
    /// Mètres que le bruit parcourt vraiment jusqu'à l'oreille.
    float chemin(P3 source, P3 oreille) const;
    /// Donner avant `charger` les sons qui existent : un récit qui en demande un autre est refusé. Vide : pas de contrôle.
    static void recettesConnues(std::vector<std::string>);
    std::string etape() const;                  // où en est le récit : identifiant de l'étape
    std::string sauver() const; bool reprendre(const std::string&);
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace traque
