#pragma once
// Ce qu'une balle arrache : des éclats qui volent et retombent, et une gerbe de grains et de poudre que l'air freine puis emporte.
// Tout est calculé à la naissance ; la même heure rend la même place, au ralenti comme en remontant le temps.
#include "Noyau.hpp"
#include <algorithm>

namespace sm {
struct Instant { float t; V3 p, v; };  // t depuis la naissance
struct Eclat {
    enum Genre { Morceau, Esquille, Goutte, Tache } genre;  // une tache est posée, plate, là où du sang est tombé
    double t0;
    V3 demi;             // demi-côtés, m
    V3 axe; float tour;  // rad/s, en l'air
    V3 couleur;
    uint32_t graine;
    std::vector<Instant> route;  // la dernière place est celle où il reste
    std::array<float, 4> plat{0, 0, 0, 1};  // d'une tache : son axe y sort de la surface
    bool sang = false;
    double jusque = 1e30;        // une goutte tombée n'est plus que sa tache
    float filet = 0;             // m/s dont s'allonge une goutte prise dans un filet de sang ; au bout d'un quart de seconde elle s'en détache et se ramasse
    float croit = 0;             // s, qu'une tache met à s'étendre
    V3 taille(double t) const { if (filet > 0) { const float s = float(t - t0), a = std::clamp((.36f - s) / .14f, 0.f, 1.f); return {demi[0] + .5f * filet * s * a, demi[1], demi[2]}; } if (genre != Tache || croit <= 0) return demi; const float a = std::min(1.f, float(t - t0) / croit), k = .3f + .7f * a * (2 - a); return {demi[0] * k, demi[1], demi[2] * k}; }
    Pose pose(double t) const;
    bool la(double t) const { return t >= t0 && t < jusque; }
};
// La matière en grains et en poudre : trop de grains pour les suivre un à un. On garde ce qui les lance ; la place de chacun se calcule à toute heure, frein de l'air, chute et vent compris.
struct Gerbe {
    double t0; float duree;  // s
    V3 p, axe;               // d'où elle sort, et vers où
    float ouverture;         // rad, écart type autour de l'axe
    float vitesse;           // m/s, des plus rapides
    float rayon;             // du trou d'où elle sort, m
    float gros, fin;         // m2 cachés par ses grains, puis par sa poudre, si aucun n'en cachait un autre
    float pesanteur;
    bool humide;             // des gouttes au lieu de grains
    V3 vent, couleur, poudre;
    uint32_t graine, groupe; // groupe : le coup dont elle vient
    bool sang = false;
    int voiles = 420;        // de combien de touches sa poudre est faite
};
// Le feu qui sort d'un canon : les gaz, trop riches, brûlent en rencontrant l'air. Sa taille vient de leur énergie et de la longueur du canon, sa forme de ce que porte la bouche.
struct Depart {
    double t0; V3 p, axe;    // la bouche, et vers où
    float longueur, large;   // de la langue, et sa plus grande demi-largeur, m
    float ame;               // rayon du trou d'où elle sort, m
    float energie;           // des gaz, J
    int jets;                // que le cache-flamme lui fait faire ; 0 : canon nu
    uint32_t graine;
    static constexpr float DUREE = .024f;  // s
};
struct Debris {
    std::vector<Eclat> eclats; std::vector<Gerbe> gerbes; std::vector<Depart> departs;
    uint32_t coups = 0;
    double fin = 0;  // plus rien ne bouge après
    void naitre(const Impact&, const Matiere&, const Milieu&);
    void effeuiller(V3 centre, V3 demi, V3 vitesse, int combien, const Matiere&, const Milieu&, double t, uint32_t graine);  // des feuilles, prises au hasard dans cette boîte
    void jaillir(V3 p, V3 axe, float vitesse, float ouverture, float cache, float duree, float rayon, V3 couleur, const Milieu&, double t, uint32_t graine, uint32_t groupe);  // un jet d'air et de poussière ; cache : m2
    void arracher(V3 p, V3 vitesse, int combien, float taille, V3 couleur, const Milieu&, double t, uint32_t graine);  // des lambeaux de gomme
    void flamber(Depart, const Milieu&);  // la flamme, et la fumée qui reste
    // Le sang : `force` 1 pour une balle de fusil qui sort. `ouverture` en radians autour de l'axe.
    void saigner(V3 p, V3 axe, float force, float ouverture, const Milieu&, double t, uint32_t graine);
    void gicler(V3 p, V3 axe, float force, const Milieu&, double t, uint32_t graine);  // un jet serré, de gros filets : ce qui se voit de loin
    void goutter(V3 p, V3 vitesse, int combien, float gros, const Milieu&, double t, uint32_t graine);
    void tacher(V3 p, V3 n, V3 sens, float rayon, const Milieu&, double t, float croit, uint32_t graine);
    void borner(double t);  // au-delà du nombre permis : d'abord les gouttes déjà tombées, puis les plus anciens
    void vider() { eclats.clear(); gerbes.clear(); departs.clear(); fin = 0; }
    static constexpr size_t MAX_ECLATS = 1500, MAX_GERBES = 160, MAX_DEPARTS = 48;  // au-delà les plus anciens s'effacent
};
}  // namespace sm
