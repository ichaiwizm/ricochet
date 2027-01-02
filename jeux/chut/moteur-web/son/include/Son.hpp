#pragma once
// Ce qu'une pièce de la maison sait chanter : ses modes de vibration, calculés depuis sa matière et ses dimensions.
#include <array>
#include <cmath>
namespace sm {
struct Vibrant {
    int cle = -1;                                           // -1 : trop grand pour sonner
    float densite = 2300, module = 3e10f, perte = .02f;     // ce qui fixe la note et sa durée
    std::array<float, 3> taille{0, 0, 0};                   // m, du plus long au plus mince
    float masse = 0, tenue = 0;                             // kg ; tenue : part de l'objet à laquelle elle est encore collée, 0 libre
};
struct Mode { float f, amorti, poids; };                    // Hz, 1/s, part de surface qui bouge
int modes(const Vibrant&, Mode* sortie, int max);
float rayonne(float ka, const Vibrant&);                    // part rayonnée, 0 à 1 ; ka : 2 pi rayon / longueur d'onde
}  // namespace sm
