#pragma once
// Les sons d'un lieu où l'on marche, sans simulation physique. Tout est calculé, aucun fichier. Rien d'Apple.
#include "Tete.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace sm {
struct Emission {
    std::string recette, matiere;                // voir Scene::recettes()
    float p[3] = {0, 0, 0};                      // là d'où on l'entend (déjà ramené au passage)
    float force = 1, etouffe = 0; int cle = 0;   // cle > 0 : dure tant qu'elle est redonnée
    uint32_t graine = 1;
};
struct Auditeur { float p[3] = {0, 0, 1.6f}, cap = 0, site = 0; Salle piece; float peur = 0; };
class Scene {
public:
    static constexpr int FREQUENCE = 48000;
    Scene(); ~Scene();
    void suivre(const Auditeur&, const std::vector<Emission>&, double dt, bool pause);   // fil du jeu
    void rendre(float* G, float* D, int n);                                              // fil du son : ni verrou, ni allocation
    void volume(float v);
    void taire();
    static const std::vector<std::string>& recettes();
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace sm
