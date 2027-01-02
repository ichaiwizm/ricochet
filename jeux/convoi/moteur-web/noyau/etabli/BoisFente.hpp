#pragma once
// Fendre une planche le long de son fil : quand un clou est trop près d'un bout ou d'un bord, la fente s'ouvre, puis la planche se sépare.
#include "BoisMarque.hpp"
#include "CasseMaille.hpp"

namespace etabli::bois {
/// Le bois en un point : fil unitaire (x > 0) et part de nœud. Nul : fil droit.
using Fil = void (*)(float x, float y, float z, float fil[3], float& noeud);
/// L'année du bois en un point, continue : une fente longe les cernes autant que les fibres.
using Cerne = float (*)(float x, float y, float z);

/// Une planche posée à plat, fil selon X, face frappée à +Y.
struct Planche {
    casse::Solide entier;                         // sans fente ouverte : la vérité
    double x0 = -.3, x1 = .3, y0 = 0, y1 = .028, z0 = -.0725, z1 = .0725; Essence bois{}; uint32_t graine = 1; Fil fil = nullptr; Cerne cerne = nullptr;
    struct Fente {
        int n = 0, m = 0; std::vector<float> z;   // nappe : z de la fente, n colonnes en x, m rangs en y
        double bouche = 0, clou = 0, pointe = 0;  // x du bout ouvert, du clou, du fond de fente
        double ecart = 0, energie = 0; bool nette = false;      // ouverture au clou (m) ; J dépensés ; vrai : la pointe est sortie du bois
        double bras[2] = {0, 0};                  // largeur de bois de chaque côté
        uint32_t graine = 0;
        double lieu(double x, double y) const; double x0 = 0, x1 = 0, y0 = 0, y1 = 0; double zmin = 0, zmax = 0;
        double ouverture(double x) const;         // m, à cette abscisse
    };
    std::vector<Fente> fentes;
    struct Gerce { W ou; double depuis = 0, longueur = 0; };  // la fente qui commence : où, à quel enfoncement, jusqu'où
    std::vector<Gerce> gerces;
    void fermer();                                // affine la peau et relève les dimensions sur `entier`
};
/// Le danger au bord d'un clou : poussée de la tige, poussée qui fend, distance au bout et au bord.
struct Danger { double pousse = 0, tient = 1, bout = 0, bord = 0; int cote = 1; double rapport() const { return pousse / tient; } };
/// `noyee` : de combien la tête est passée sous la face ; elle écarte alors le bois comme un coin.
Danger danger(const Planche&, W entree, double diametre, double dedans, double noyee = 0);

struct Fendu {
    enum Quoi { Rien, Gerce, Ouvre, Separe } quoi = Rien;
    double energie = 0, longueur = 0; W lieu; uint32_t fente = 0;
    std::vector<W> ligne;                         // de la bouche à la pointe, sur la face
};
/// À appeler après chaque enfoncement. N'écrit que dans `fentes` et `gerces`. Rien de neuf : `Rien`.
Fendu fendre(Planche&, W entree, double diametre, double dedans, double noyee = 0);
/// Écarter une fente déjà ouverte : griffe ou second clou dedans, coup porté à côté.
Fendu ecarter(Planche&, uint32_t fente, double ecart);
/// La séparation a été refusée : les dernières fibres tiennent encore, le prochain coup réessaie.
void retenir(Planche&, uint32_t fente);
/// Fente la plus proche d'un point de la face, à moins de `rayon`, ou −1.
int fenteProche(const Planche&, W p, double rayon);
/// La forme à montrer : planche entière avec ses fentes ouvertes. Faux si le maillage refuse : garder l'ancienne.
bool montrer(const Planche&, Forme& sortie, const std::string& matiere);
/// Deux planches nouvelles, même repère que l'ancienne. Faux si le maillage refuse.
bool separer(const Planche&, uint32_t fente, const std::string& matiere, Planche& moins, Planche& plus);
/// Remet uv et fil sur la face neuve d'une forme.
void habiller(Forme&, const Planche&, const std::string& matiere);
}  // namespace etabli::bois
