#pragma once
#include "Encre.h"
#include "Promenade.hpp"

// Interroger une forme opaque par sa pose. La géométrie complète reste dans
// le monde. Seules les limites des petits groupes de triangles sont conservées.
class PointageMonde {
public:
    bool ouvrir(const JPMonde& m, const char* octets, const std::vector<JPBloc>& blocs,
                const JPAnimationMonde& jeu);
    float distance(const JPAnimationMonde& jeu, const std::vector<JPPoseGuidee>& cibles,
                   P3 oeil, P3 direction) const;
    /// Quelque chose d'opaque se tient-il entre l'œil et un point ? Les cibles elles-mêmes ne comptent pas.
    bool masque(const JPAnimationMonde& jeu, const std::vector<JPPoseGuidee>& cibles, P3 oeil, P3 point) const;

private:
    bool parcourir(const JPAnimationMonde& jeu, const std::vector<JPPoseGuidee>& cibles, bool cible,
                   P3 oeil, P3 direction, float& t) const;
    struct Groupe { P3 centre,demi; JPUInt debut,fin; float margeVent; };
    struct Forme { JPBloc bloc; std::vector<Groupe> groupes; float margeVent = 0; };
    std::vector<Forme> formes;
    const JPSommet* sommets = nullptr;
    const JPUInt* indices = nullptr;
};
