#pragma once
// Une toile qui pend : les points mobiles que `outils/tissu/coudre.py` lui a donnés, et ce qui les tient.
// Chaque prise se lit comme un os de plus, après les segments du corps : le dessin et les rayons plient la toile comme une peau.
#include "Peau.hpp"

namespace sm {
struct Nappe {
    struct Prise { int morceau, point; V3 repos; float masse, aire, libre; uint32_t etat; Poids appui; };  // etat : 1 tenue, 2 tendue ; plusieurs prises d'un même point se quittent quand leur couture cède
    struct Fil { int a, b; float longueur; };
    struct Face { int o[3]; };
    struct Pli { int o[4]; float c[4], repos, raideur; };  // courbure au repos (1/m), raideur en J.m2
    std::vector<Prise> prises; std::vector<Fil> fils; std::vector<Face> faces; std::vector<Pli> plis;
    std::vector<char> genre;  // par morceau : 0 raide, 1 il pend, 2 il est tendu et porte ce qu'on y pose
    int segments = 0;         // ceux du corps
    int premier = 0;          // rang de la première prise parmi les os : après les segments et les doigts
    bool molle(int morceau) const { return genre[morceau] == 1; }
    // Ajoute la toile à l'objet et plie ses sommets avec elle. Faux si les fichiers ne vont pas ensemble.
    static bool lire(Actif&, std::span<const char> tissu, std::span<const char> geometrie);
};
}  // namespace sm
