#pragma once
#include "../Barque.hpp"
#include "Tableau.hpp"
#include <memory>

namespace escales {
class Regle;

// Le lieu, ses objets et la caméra continuent de vivre dans le lecteur natif.
// Ce raccord ne garde que le déroulement facultatif de la visite.
class Decouverte {
    std::unique_ptr<Regle> regle;
public:
    Decouverte();
    ~Decouverte();
    std::string ouvrir(const char* fichier, const JPMonde&, const char* octets,
        std::vector<JPBloc>&, JPAnimationMonde&, const Barque&);
    bool disponible() const { return bool(regle); }
    void avancer(Promenade&, const Barque&, double dt);
    void placer(JPAnimationMonde&) const;
    bool agir(Promenade&, const JPAnimationMonde&, Barque&, float x, float y, float allonge);
    bool survol(const Promenade&, const JPAnimationMonde&, float x, float y, float allonge) const;
    Tableau tableau(const Promenade&, const JPAnimationMonde&, float allonge) const;
};
}
