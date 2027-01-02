#pragma once
// La direction d'un son à l'oreille : devant, derrière, dessus, dessous. Commun à Son.cpp et à Scene.cpp. Rien d'Apple.
#include <memory>
namespace sm {
/// Une source vers deux oreilles. `rendre` AJOUTE n échantillons (n <= 128, 48 kHz) à G et D, sans clic quand la direction change.
/// x : droite, y : devant, z : dessus, unitaire, dans le repère de la tête. Aucune allocation dans `rendre`.
class Oreilles {
public:
    Oreilles(); ~Oreilles(); Oreilles(Oreilles&&) noexcept; Oreilles& operator=(Oreilles&&) noexcept;
    void vider();
    void rendre(const float* mono, int n, float x, float y, float z, float gain, float* G, float* D);
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
/// La pièce autour de l'oreille : reçoit la pression de chaque source à un mètre, étouffement compris, et ajoute premiers renvois et traîne aux deux oreilles.
struct Salle { float x = 4, y = 4, z = 2.5f, absorbe = .3f; };   // mètres ; absorbe : 0 carrelage nu, 1 dehors
class Renvoi {
public:
    Renvoi(); ~Renvoi();
    void piece(const Salle&);                    // glisse vers la nouvelle pièce, sans clic
    void rendre(const float* mono, int n, float* G, float* D);
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace sm
