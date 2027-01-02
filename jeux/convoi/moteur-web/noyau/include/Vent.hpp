#pragma once
// Le champ de vent : une direction, une force, des rafales qui avancent en vagues.
// La même heure rend toujours le même vent, même au ralenti ou en remontant le temps.
#include "Rafales.h"
#include <array>
#include <vector>

namespace sm {
using V3 = std::array<float, 3>;

class Vent {
public:
    static constexpr double ETABLIT = 1;  // s pour passer d'un réglage au suivant
    // À partir de `t` : force à 10 m du sol (m/s), cap où il va (degrés, 0 vers +z, 90 vers +x), rafales de 0 à 1.
    void regler(double t, float force, float cap, float rafales = .5f);
    void herbe(float hauteur) { herbe_ = hauteur; }
    void oublier();  // garde le réglage, repart de l'heure zéro
    V3 operator()(V3 p, double t) const { AirGPU a = air(t); float x, z; smVent(a, p[0], p[1], p[2], x, z); return {x, 0, z}; }
    // Le même, plus les tourbillons courts d'un mètre qu'il emporte : ils ne pèsent sur rien de lourd, mais c'est eux qui font battre une toile tendue.
    V3 tourbillonnant(V3 p, double t) const;
    AirGPU air(double t) const;
    std::array<float, 3> demande(double t) const;  // ux, uz, rafales : là où l'air de `t` se dirige, une fois établi
    bool souffle() const { return !etapes_.empty() && (etapes_.back().u1[0] != 0 || etapes_.back().u1[1] != 0); }
private:
    struct Etape { double t; std::array<double, 2> u0, u1, chemin; double r0, r1; };
    std::array<double, 2> allure(const Etape&, double t) const, chemin(const Etape&, double t) const;
    const Etape* a(double t) const;
    std::vector<Etape> etapes_;
    float herbe_ = 0;
};
}  // namespace sm
