#pragma once
#include "Noyau.hpp"
#include "Pliure.h"
#include <span>

namespace sm {
// Un sommet garde trois prises. La troisième reçoit le reste, exactement 255 au total.
// 65535 au premier indice désigne les pièces qui ne se plient pas.
struct Poids {
    uint16_t os[3];
    uint8_t a, b;
    bool souple() const { return os[0] != 65535; }
};
static_assert(sizeof(Poids) == 8);

Pose composer(Pose a, Pose b);
Pose inverse(Pose a);
V3 tourner(Pose a, V3 p);
V3 placer(Pose a, V3 p);
Pose plier(const Poids&, std::span<const Pose>);
// Les articulations d'un corps, une par segment, d'après leurs pivots au repos ; puis leurs angles dans cette pose.
constexpr int SEGMENTS_CORPS = 19;
std::vector<Pliure> articuler(std::span<const V3> pivots);
void mesurer(std::vector<Pliure>&, std::span<const Pose> os);
// Comme `plier`, l'articulation en plus : p, au repos, reçoit la forme de ce pli. Sans articulations, rien ne change.
Pose plier(const Poids&, V3& p, std::span<const Pose>, std::span<const Pliure>);
struct Peau {
    std::vector<Poids> poids;
    std::vector<V3> points;
    std::vector<uint32_t> indices;
    std::vector<Pliure> articulations;  // vide : une fiche d'avant, qui se plie sans elles
    std::vector<Pliure> pliures(std::span<const Pose> os) const { auto l = articulations; if (!l.empty()) mesurer(l, os); return l; }
    void entrainer(std::vector<uint16_t>& cites) const;  // une articulation se forme aussi d'après l'os qui la porte
    static std::shared_ptr<const Peau> lire(const Actif&, std::span<const char> prise, std::span<const char> geometrie);
    bool souple(const Maillage&) const;
    struct Passage { int morceau; float a, b; V3 n, lieu, sens; };
    // Les points déjà pliés d'une pose : une balle qui traverse un corps y tire des dizaines de rayons sans qu'il bouge.
    struct Pli {
        struct Boite { V3 centre, demi; };
        struct Volume { bool vu = false; Boite tout; std::vector<Boite> lots, amas; std::vector<char> plies; };  // lots : par LOT_FACES triangles ; amas : par LOTS_AMAS lots ; plies : 0 le lot n'est pas placé, 1 sa boîte est large, 2 ses points sont pliés
        const Peau* peau = nullptr;
        std::vector<Pose> os;
        std::vector<V3> points; std::vector<char> la;  // la : ce point est plié
        std::vector<Volume> volumes;  // par pièce, puis par morceau
        std::vector<Pliure> plis; bool mesure = false;  // les articulations de cette pose, une fois mesurées
        std::vector<std::array<float, 9>> tours;        // les mêmes os en matrices, pour les boîtes seulement
    };
    // Au repos, ce que chaque os cité tient d'un lot de triangles : assez pour savoir où le lot peut être sans plier un seul point.
    // poids : ce qu'il tient de ses points, du moins au plus. tours, loin : la part de torsion que ses points gardent, du moins au plus, et à quelle distance de l'os ; cede : de combien l'articulation les déplace, par tranche de `CRAN` d'angle.
    static constexpr int CRANS = 8; static constexpr float CRAN = .4f;
    struct Part { uint16_t os; Pli::Boite b; float poids[2] = {0, 1}, tours[2] = {0, 0}, loin = 0; std::array<float, CRANS> cede{}; };
    struct Repos { std::vector<uint16_t> cites; std::vector<Part> tout, parts, amas; std::vector<uint32_t> debut, debutAmas, faces; };  // debut : de chaque lot dans `parts` ; faces : les triangles rangés par voisinage
    std::vector<Repos> repos;  // dans l'ordre de Pli::volumes ; vide : tout se plie d'avance
    void preparer(const Actif&);
    // Os et rayon dans le monde en unités du patron. Numéro négatif pour un panneau détaché.
    void sonder(const Actif&, std::span<const Pose> os, std::span<const int> porte, V3 o, V3 d, float l,
                const std::vector<Pose>* decalage, const std::vector<bool>* visible, std::vector<Passage>&, Pli&, bool memes = false) const;  // memes : les os sont ceux du dernier appel sur ce Pli
};
}  // namespace sm
