#pragma once
// Les soldats de l'épisode : animés tant que rien ne les touche, rendus à la physique dès qu'une balle, un choc ou un souffle les atteint pour de bon.
#include "Episode.hpp"
#include <functional>
#include <memory>
#include <span>

namespace ep {
struct Modele { const sm::Actif* actif; std::shared_ptr<const sm::Type> type; };  // une fiche, et ce que Simulation::preparer en a fait ; la fiche vit au moins autant
enum class Place { Conducteur, Passager, Banc };         // Banc : sous la bâche, à l'arrière d'un camion
// Par où un homme passe : le même relevé des obstacles pour tous, tenu par qui connaît le lieu et ce qui y est posé.
struct Guide {
    virtual ~Guide() = default;
    virtual float mener(V3 ici, V3 but, V3& par) const = 0;  // m qu'il reste à marcher, et le point à rejoindre d'abord, tout droit ; négatif : il ne peut pas s'en approcher davantage
    virtual bool sortir(V3 ici, V3& ou) const = 0;           // il est dans quelque chose : le plus proche endroit où il n'y est plus ; faux : tout va bien
};
struct Soldats : Corps {
    // `ou` : ses pieds, au sol ; `cap` : autour de la verticale, 0 vers +x. Rend son rang, -1 s'il n'a pas pu être posé.
    virtual int ajouter(const Modele& soldat, const Modele& arme, V3 ou, float cap) = 0;
    // Assis à bord de ce véhicule déjà posé (son rang dans Simulation), déjà en `ABord` ; `descendre` l'en fait sortir. `rang` : le combientième sur les bancs, un à droite, un à gauche. -1 si cette place n'existe pas.
    virtual int ajouterABord(const Modele& soldat, const Modele& arme, int vehicule, Place, int rang = 0) = 0;
    virtual int nombre() const = 0;
    virtual int arme(int qui) const = 0;                    // l'exemplaire de son arme
    virtual int balles(int qui) const = 0;                  // dans son chargeur
    virtual void munition(const sm::Projectile&) = 0;       // ce que tirent leurs fusils d'assaut ; sans cela, du 7,62 × 39. Les autres armes ont la leur
    virtual void vigueur(int qui, float) = 0;               // fois ce qu'un homme encaisse ; 1 : la normale
    virtual bool replacer(int qui, V3 ou, float cap) = 0;   // debout, entier et à pied, il reprend tout là, comme neuf ; plus de 20 m sous le sol, il y attend sans rien coûter. Faux : il ne peut pas
    virtual void guider(std::shared_ptr<const Guide>) {}    // tous ceux qui marchent contournent alors ce que ce guide connaît ; nul : les véhicules arrêtés seulement
    virtual void retirer(int qui) = 0;                      // lui et son arme quittent la scène, sans mourir
};
// `mouvements` : outils/mouvements/mouvements.bin ; nul si la table n'est pas bonne. `voir` : à appeler avec la bouche et l'énergie du feu quand un coup part ; peut être vide.
std::unique_ptr<Soldats> soldats(sm::Simulation&, std::span<const char> mouvements, std::function<void(V3, float)> voir = {});
}  // namespace ep
