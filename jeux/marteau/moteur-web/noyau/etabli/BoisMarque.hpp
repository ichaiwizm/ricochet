#pragma once
// La marque d'un coup dans le bois : relief calculé depuis la vraie forme et la vraie pose de l'outil.
// Fonctions pures : même entrée, même sortie. Mètres, joules, newtons, pascals. Aucune dépendance à Jolt.
#include "Etabli.hpp"
#include <algorithm>
#include <cmath>

namespace etabli::bois {
/// Vecteur double, à part de V3 pour ne pas gêner les opérateurs des autres lots.
struct W {
    double x = 0, y = 0, z = 0;
    W() = default; W(double a, double b, double c) : x(a), y(b), z(c) {}
    W(V3 a) : x(a.x), y(a.y), z(a.z) {}
    operator V3() const { return {float(x), float(y), float(z)}; }
};
inline W operator+(W a, W b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline W operator-(W a, W b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline W operator-(W a) { return {-a.x, -a.y, -a.z}; }
inline W operator*(W a, double k) { return {a.x * k, a.y * k, a.z * k}; }
inline double dot(W a, W b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline W cross(W a, W b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double norme(W a) { return std::sqrt(dot(a, a)); }
inline W unite(W a, W sinon = {0, 1, 0}) { double l = norme(a); return l > 1e-12 ? a * (1 / l) : sinon; }
inline double borne(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
/// Rotation de v par le vecteur-angle r (axe × radians).
inline W tourner(W v, W r) { double a = norme(r); if (a < 1e-12) return v; W k = r * (1 / a); double c = std::cos(a), s = std::sin(a); return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c)); }
inline W tourner(Q q, W v) { W u{q.x, q.y, q.z}; W t = cross(u, v) * 2; return v + t * q.w + cross(u, t); }
inline Q conj(Q q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Q mul(Q a, Q b) { return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z}; }
inline W placer(const Pose& p, W v) { return W(p.p) + tourner(p.q, v); }
inline Pose dans(const Pose& repere, const Pose& p) { Q c = conj(repere.q); return {tourner(c, W(p.p) - W(repere.p)), mul(c, p.q)}; }  // p, exprimée dans `repere`
uint32_t melange(uint32_t a, uint32_t b = 0, uint32_t c = 0);
inline float hasard(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return float(melange(a, b, c) >> 8) / 16777216.f; }

/// Un bois. Sources dans outils/etabli/essais/bois_sources.md.
struct Essence {
    float travers, fil;        // Pa : dureté Brinell perpendiculaire au fil, et en bout
    float module;              // Pa : raideur sous une empreinte, tirée du retour élastique mesuré
    float densite;             // sèche, volume à 12 % : sert à la tenue des clous
    float ligne;               // Pa : module le long du fil, pour la fente
    float rupture;             // J/m² : ouvrir une fente le long du fil
};
Essence essence(Matiere);
inline constexpr float VIVACITE = 1.3f;  // un choc d'une milliseconde contre un essai de cinq minutes

/// La forme de ce qui frappe, dans son propre repère. Se fabrique une fois, au chargement.
class Outil {
public:
    void ajouter(const Sommet* s, const uint32_t* indices, size_t nombre, const Pose& dansLOutil = {});
    void ajouter(const std::vector<V3>& points, const std::vector<uint32_t>& indices);
    void fermer();                       // range les triangles par petits groupes voisins
    bool vide() const { return t.empty(); }
    struct Tri { V3 a, b, c; }; struct Groupe { V3 centre; float rayon; uint32_t debut, fin; };
    std::vector<Tri> t; std::vector<Groupe> g;
};

/// Une face plane de bois et son relief. Le centre de la case (i, j) est à origine + u·(i+½)·pas + v·(j+½)·pas.
struct Face {
    Relief* r = nullptr; V3 n{0, 1, 0};  // normale sortante
    Essence bois{}; float epaisseur = .028f; uint32_t graine = 1;
    float fil[3]{1, 0, 0};               // le fil dans le repère (u, v, n)
    std::vector<float> mou; int ml = 0, mh = 0;  // dureté relative, une case sur deux ; vide : 1 partout
    void preparer(float (*durete)(float, float, float));  // lit la dureté une fois sur toute la face
    float durete() const;                // Pa, selon l'angle du fil avec la face
    float fondu(int i, int j) const {  // la même, fondue entre les cases : sans cela les veines dures du creux font des marches
        const int a = i >> 1, b = j >> 1, c = i & 1 ? a + 1 : a - 1, d = j & 1 ? b + 1 : b - 1; auto m = [&](int x, int y) { return mou[size_t(std::clamp(y, 0, mh - 1)) * ml + std::clamp(x, 0, ml - 1)]; };
        return mou.empty() ? 1.f : .5625f * m(a, b) + .1875f * (m(c, b) + m(a, d)) + .0625f * m(c, d); }
    float relatif(int i, int j) const { return mou.empty() ? 1.f : mou[size_t(std::min(j >> 1, mh - 1)) * ml + std::min(i >> 1, ml - 1)]; }
    bool ici(W p, int& i, int& j) const;
    void nouvelleImage() { r->x0 = r->y0 = 1 << 30; r->x1 = r->y1 = -1; }  // la zone changée repart de rien
    void change(int x0, int y0, int x1, int y1);
};

/// Ce qui résiste en plus du bois pendant la descente : un clou sous le marteau. F = f0 + f1·δ.
struct Aide { float f0 = 0, f1 = 0; };
/// Un disque poussé par l'outil devant lui : la tête du clou. Repère de la pièce.
struct Disque { bool est = false; W centre, axe; float rayon = 0, trou = 0; };

struct Marque {
    float profondeur = 0;                // descente plastique depuis le premier contact
    float force = 0, absorbe = 0, rendue = 0, duree = 0, aire = 0;  // N, J, J, s, m²
    W centre;                            // milieu de la surface touchée, repère de la pièce
    float creuxMax = 0;                  // le point le plus bas laissé par ce coup, positif
    bool touche = false;
};

/// Un coup : `energie` est l'énergie normale disponible, `glisse` la vitesse tangentielle (repère de la pièce), `masse` la masse effective.
Marque frapper(Face&, const Outil&, const Pose& outilDansPiece, float energie, float masse, W glisse = {}, Aide = {}, Disque = {}, bool ecrire = true);
/// Un appui tenu : l'outil s'enfonce jusqu'à porter `force`. Rejouer à chaque pas ne creuse pas davantage.
Marque appuyer(Face&, const Outil&, const Pose& outilDansPiece, float force, W deplacement = {}, bool ecrire = true);
/// Descente le long de −n avant que l'outil touche le bois (peut être négative), sans rien écrire. `hors` : disque à ignorer.
float distance(const Face&, const Outil&, const Pose& outilDansPiece, float portee = .02f);
/// Ce que `distance` dépasse à coup sûr, lu sur les seuls sommets de l'outil : bien moins de calcul.
float auMoins(const Face&, const Outil&, const Pose& outilDansPiece);

/// Légère empreinte ovale là où le marteau prend appui en levant un clou, allongée selon `axe`. Mille fois moins de calcul qu'un appui entier.
void caler(Face&, W ou, W axe, float force);
/// Trou laissé par un clou sorti, et brins emportés ou relevés autour. `chemin` : ligne moyenne du trou, de la surface vers le fond.
void percer(Face&, const std::vector<W>& chemin, float diametre, bool arrache);
/// Fibres entraînées vers le bas autour d'une tige qui entre.
void entrainer(Face&, W entree, float diametre, float enfonce);
/// Gerce : fente fine dans la face, le long d'une ligne.
void gercer(Face&, const std::vector<W>& ligne, float largeur, float profondeur);
}  // namespace etabli::bois
