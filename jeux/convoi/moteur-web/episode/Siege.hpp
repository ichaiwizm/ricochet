#pragma once
// À bord d'un véhicule : où l'on est assis, et comment on en descend, par son côté, sans traverser la tôle.
#include "Geste.hpp"
#include "Soldats.hpp"

namespace ep {
struct Siege {
    bool volant = false, banc = false; float cote = 1;                      // 1 à droite, -1 à gauche
    std::array<Repere, 19> os; Repere arme;                                 // assis, dans le repère du véhicule ; `arme` : là où le conducteur l'a calée
    int assise = -1, ouverture = -1;                                        // le morceau qui le porte ; la portière, ou le hayon
    // Les moments de sa descente, dans le repère du véhicule. Un pied `leve` passe au-dessus de ce qui le sépare de sa place.
    struct Moment { float t; Vec3 hanches; float cap, penche; Vec3 pied[2]; float leve[2]; Vec3 main = Vec3::sZero(); float tient = 0; };  // `main` : où sa main gauche s'appuie, `tient` de 0 à 1
    std::vector<Moment> descente; float vide = 0;                           // s : à partir d'où il n'est plus qu'à la pesanteur, dehors
    static bool lire(const Moule&, const sm::Actif& vehicule, Place, int rang, Siege&);  // rang : le combientième sur les bancs
    float duree() const { return descente.empty() ? 0 : descente.back().t; }
    std::array<Repere, 19> descendre(const Moule&, float t, Vec3* main = nullptr, float* tient = nullptr) const;          // à cet instant de sa descente
};
}  // namespace ep
