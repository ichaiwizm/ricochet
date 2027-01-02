#pragma once
#include "Encre.h"
#include "Flottaison.hpp"
#include "Sillage.hpp"
#include "Promenade.hpp"
#include "PointageMonde.hpp"

// Raccord d'une maquette navigable. La physique ne connaît ni le regard ni la souris.
// Dans les autres mondes, pas de grille, pas de sélection ni de pas de simulation.
class Barque {
public:
    bool ouvrir(const JPMonde& monde, const char* donnees, const std::vector<JPBloc>& blocs,
                const JPAnimationMonde& jeu);
    bool disponible() const { return coque.actif(); }
    bool prise() const { return coque.etat().saisi && !remorque; }
    bool sous(const Promenade& visite, const JPAnimationMonde& jeu, float x, float y, float allonge,
              P3* rencontre = nullptr) const;
    bool prendre(Promenade& visite, const JPAnimationMonde& jeu, float x, float y, float allonge);
    void glisser(const Promenade& visite, float x, float y, float allonge);
    // Un clic sans glisser dans le bassin tire le bateau par le pied du mât.
    // La même prise physique reste interruptible par la main.
    bool haler(P3 destination);
    bool enRoute() const { return remorque; }
    // Une pression brève peut commencer et finir entre deux images.
    unsigned numeroDePrise() const { return prises; }
    void lever(float metres);
    void lacher();
    void avancer(const Promenade& visite, double dt);
    void placer(JPAnimationMonde& jeu, double t, const std::vector<JPPoseGuidee>& autres = {});
    const sm::Sillage& sillage() const { return vagues; }
    const sm::Flottaison& mobile() const { return coque; }

private:
    sm::Flottaison coque;
    sm::Sillage vagues;
    unsigned prises = 0;
    bool remorque = false;
    float reste = 0;
    P3 destination{};
    bool traction = false, doitLacher = false;
    struct Charniere { JPVec4 pivot, axe; };
    std::vector<Charniere> charnieres;
    std::vector<JPPoseGuidee> guidees;
    std::size_t clapets = 0;
    JPUInt pose = 0;
    PointageMonde pointage;
    float hauteurBord = 0, levee = 0, portee = 0;
    P3 accroche{}, cible{}, depart{};
    Promenade::Vue vueInitiale{};
    void accompagner(const Promenade& visite);
};
