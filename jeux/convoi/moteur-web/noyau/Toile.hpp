#pragma once
// La toile en mouvement : des points reliés par des fils qui ne s'allongent pas, posés sur les coques des corps.
#include "Mecanique.hpp"
#include "Tissu.hpp"
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <map>
#include <memory>
#include <set>
#include <span>

namespace sm {
class Tissu {
public:
    static constexpr double TIC = 1 / 240.;  // s : deux pas du monde
    using Coquille = std::function<const JPH::Shape*(int grain, JPH::Vec3& centre)>;
    using Coutures = std::function<std::set<std::pair<int, int>>(int exemplaire)>;  // les grains encore cousus, deux à deux, le plus petit d'abord
    Tissu(Monde m, Coquille c, Coutures l, std::function<V3(V3, double)> vent) : m_(std::move(m)), coque_(std::move(c)), cousus_(std::move(l)), vent_(std::move(vent)) {}
    void vider() { toiles_.clear(); }
    void ajouter(int exemplaire, double t);  // posée comme elle tombe, avant qu'on la voie
    void avancer(double t, size_t epoque, bool vent);
    void emporter(int corps, JPH::Vec3 p, JPH::Quat q);  // la main vient de poser ce corps ailleurs : ce qui y pend va avec lui, sans élan
    void oublier(double avant);
    bool calme(bool vent) const;
    bool vide() const { return toiles_.empty(); }
    bool a(int exemplaire) const { return toiles_.count(exemplaire); }
    // Les os de la toile dans le monde, en unités du patron. `corps` : la pose d'un grain à cette heure ; `porte` : son porteur l'emporte encore ; `segments` : ceux du corps, déjà placés.
    void os(int exemplaire, double t, const std::function<Pose(int)>& corps, const std::function<bool(int)>& porte, std::vector<Pose>& os) const;
    // Un bout tranché garde sa toile : le rang de ses os à cette heure, -1 s'il n'en a pas encore.
    int bloc(int grain, double t) const;
    bool duCote(int grain, JPH::Vec3 patron) const;
    void trancher(double t);  // la lame vient de passer : chaque bout prend ses points sans attendre
    // Là où la lame rencontre la toile telle qu'elle est, et le plan qui la coupe au patron.
    struct Section { std::vector<JPH::Vec3> points; JPH::Vec3 centre = JPH::Vec3::sZero(), n = centre; float d = 0, surface = 0; };
    bool section(int grain, JPH::Vec3 o, JPH::Vec3 n, Section&) const;
    bool milieu(int grain, V3&) const;  // le milieu de ce morceau tel qu'il pend, dans son corps
    bool boite(int exemplaire, V3& bas, V3& haut) const;  // à la tête du temps
    void frapper(int grain, V3 p, V3 elan);               // une balle passe : N.s
    void souffler(V3 p, float r0, float r1, const std::function<float(float)>& poussee);  // N.s/m2 à cette distance
    double allongement(int* prise = nullptr) const;  // du fil le plus tiré, en part de sa longueur
    double energie() const;  // J, mouvement et hauteur
    size_t octets() const;
    double vitesse(int* prise = nullptr) const;  // m/s, du point le plus vif
    double ms = 0;           // le dernier tic
    bool lent = false;       // l'épave d'un véhicule bouge encore : un tic sur deux suffit à l'étoffe
    // why: douze vareuses à deux cents mètres coûtaient à elles seules le tiers d'un champ de bataille. Dans une foule, à plus de LOIN de l'œil, l'étoffe se calcule soixante fois par seconde, autant que l'image.
    // Deux fois plus loin, trente ; quand le calcul se resserre (`serre`), ces distances raccourcissent.
    bool foule = false; int serre = 0; JPH::Vec3 oeil = JPH::Vec3::sZero(); static constexpr float LOIN = 30;  // m
private:
    using Vec3 = JPH::Vec3;
    struct Montage;
    struct Contact { Vec3 n, v; float c, mu; bool pris = false; float appui = 0; };
    struct Coque_ { const JPH::Plane* plans; int n; Vec3 centre; JPH::AABox boite; int corps, grain; float mu; const JPH::Shape* forme; bool segment; };
    struct Place { JPH::BodyID id; JPH::Mat44 avant, apres; };
    struct Voisin { int coque; float ecart; };
    struct Vue { double t; std::shared_ptr<const Montage> m; std::vector<std::array<int16_t, 3>> p; };
    struct Toile {
        int ex; const Nappe* n; float e;
        std::shared_ptr<const Montage> m; std::vector<std::pair<int, int>> tacites;
        std::vector<Vec3> x, x0, v, N, lieux, fins; std::vector<float> abri, tire; std::vector<char> glisse, bat;  // tire : ce que le fil le plus tendu de ce point a de trop ; glisse : accroché, il se dégage ; bat : combien de fois, depuis que tout est calme
        std::vector<std::array<Contact, 2>> contacts;
        std::vector<std::vector<std::pair<int, float>>> retraits;  // par prise : ce qui l'entourait déjà au repos
        std::set<int> evite;  // au chargement : les membres qu'elle ne voit pas encore
        std::vector<Coque_> coques; std::vector<std::array<JPH::Plane, 6>> boites; std::vector<Place> places; std::vector<Voisin> voisins; std::vector<int> debut;
        std::vector<Pose> segments; std::vector<Vue> film; std::map<int, std::pair<Vec3, int>> milieux;  // par morceau, la somme de ses points dans son corps
        uint64_t etat = 0;  // de quoi elle a été refaite la dernière fois
        double t = 0; size_t epoque = 0; int tics = 0; float pose = 0, fige = 0, calme = 0, unite = 1e-4f; bool dort = false, dit = false; int loin = 0;  // tics d'un coup : 0 de près, sinon 4 ou 8
       
    };
    void refaire(Toile&);
    uint64_t etat(const Toile&) const;
    void entourer(Toile&, bool vent);
    void tic(Toile&, float h, double t, bool vent);
    void toucher(Toile&, size_t i, bool fin, float h);
    bool toucher(Toile&, size_t i, Contact&, float h);
    void placer(Toile&, bool neuf);
    Pose appui(const Toile&, int prise, const std::vector<Pose>& segments, const std::vector<Pliure>& plis, Vec3 repos, const Pose& corps, bool porte) const;
    void noter(Toile&, double t);
    bool eveille(const Toile&) const;
    int corps(int g) const { return size_t(g) < m_.corpsDe.size() ? m_.corpsDe[g] : -1; }
    Monde m_; Coquille coque_; Coutures cousus_; std::function<V3(V3, double)> vent_;
    std::map<int, Toile> toiles_;
};
}  // namespace sm
