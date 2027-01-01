#pragma once
#include "Flottaison.hpp"
#include <vector>

namespace sm {

// Petite nappe libre en coordonnées du bassin. La carène déplace l'eau, puis
// l'onde continue sa course même si l'on retire le bateau. Aucun lien au dessin.
class Sillage {
public:
    struct Grain { float tasse = 0, humide = 0; };
    struct Surface {
        float hauteur = 0;     // écart en mètres au niveau moyen
        float ecume = 0;       // agitation résiduelle
        float bord = 1;        // distance signée au bordé, négative dans la coque
        float onde = 0;        // relief de l'onde seule
    };
    // Une section d'un jet libre, ou une goutte détachée de la crête.
    // Deux sections ne se raccordent que pour des pas consécutifs du même dalot.
    struct EauEnVol {
        Flottaison::Point p, vitesse;
        float volume;
        int dalot, age;
    };
    void ouvrir(const Flottaison& coque);
    void relever(const Flottaison& coque);
    int cote() const { return n; }
    float pas() const { return maille; }
    float x0() const { return x; }
    float y0() const { return y; }
    const std::vector<Surface>& surface() const { return eau; }
    const std::vector<EauEnVol>& enVol() const { return vol; }
    const std::vector<Grain>& greve() const { return sable; }

private:
    struct Case {
        float part = 0, vitesse = 0;
        float chasse = 0, precedent = 0;
        float voile = 0, apport = 0;
    };
    std::vector<Surface> eau;
    std::vector<Case> fond;
    std::vector<std::array<float,4>> phases;
    int n = 0;
    float x = 0, y = 0, maille = 0;
    double heure = 0, echantillon = 0;
    float choc = 0;
    std::vector<EauEnVol> vol;
    std::vector<Grain> sable;
    void marquer(const Flottaison& coque,float x,float y,float pression,float gouttes);
    std::vector<float> ecoule;
    void ruisseler(const Flottaison& coque, float dt);
    void empreinte(const Flottaison& coque);
};
}  // namespace sm
