#pragma once
// La main : une masse au bout d'un bras de force limitée, reliée à l'outil par une prise qui a du jeu.
// Bras (repère idéal) — ressort borné en newtons et en N·m — main (0,9 kg) — prise bornée — outil. Rien d'autre ne déplace l'outil.
#include "Dedans.hpp"
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>

namespace etabli {
class Main {
public:
    explicit Main(Interieur& i) : in(i) {}
    void preparer();                                 // après la scène : les corps invisibles du bras
    void ordre(const Commande& debut, const Commande& fin, int k, int n);  // la commande au pas k d'une image de n pas
    void avant(double dt);                           // place le bras, avant Jolt
    void apres(double dt);                           // relit la main, après Jolt
    void choc(const Contact&);                       // l'outil vient de toucher
    void perdre(uint32_t corps);                     // ce corps disparaît
    void refaire(uint32_t corps);                    // sa forme a changé : la prise se refait
    void ouvrirDoigts();
    Survol survol() const { return survol_; }
    Tenue tenue() const;
    JPH::Vec3 elanDonne(uint32_t corps) const;       // N·s donnés par la main à ce corps pendant le pas : à retirer du bilan des chocs

private:
    using V = JPH::Vec3; using R = JPH::Quat;
    enum class Phase : uint8_t { Vide, Prend, Plane, Leve, Frappe, Rebond, Admire, Repose };
    enum class Genre : uint8_t { Outil, Objet, Clou };
    struct But { V p = V::sZero(); R q = R::sIdentity(); };
    struct Suiveur { V p = V::sZero(), v = V::sZero(), w = V::sZero(); R q = R::sIdentity(); };
    struct Prise { JPH::Ref<JPH::SixDOFConstraint> bras, serre; JPH::BodyID ancre, main; Suiveur s; bool active = false; uint32_t corps = RIEN; };

    void saisir(uint32_t corps, V point);
    void lier(Prise&, uint32_t corps, V local, float serreN, float serreNm);
    void delier(Prise&);
    void raideur(Prise&, float hz, float hzTour, float force, float couple, float forceBas = -1);
    void suivre(Suiveur&, const But&, float w, float vmax, float wmax, float dt);
    void mener(Prise&, float dt);                    // le repère idéal devient la vitesse de l'ancre
    void lacher(bool doux);
    void viser();
    float dessus(V p, float rayon, float depart) const;
    But plane(float leve, bool aDistance) const;     // l'outil au-dessus de ce qu'on vise, levé de `leve`
    But outil(V t, float phi, float psi, float haut) const;
    struct Degage { uint32_t outil, clou; double des; }; std::vector<Degage> degage_;  // sortis de la griffe, pas encore séparés d'elle
    std::pair<JPH::Vec3, JPH::Vec3> bout() const; void plaquer(float); But coup(float) const; void annoncer(); void prevenir(); float duree(float leve) const; JPH::Vec3 mord(uint32_t) const; JPH::Vec3 mord_ = JPH::Vec3::sZero();
    But prise0_{}; V pivot_ = V::sZero(), axe_ = V::sAxisX(); // la griffe engagée, et l'appui sur lequel elle roule
    But avantTour_{};                                // la main à l'instant où l'outil se retourne
    But griffe(float tire, V ecart) const;
    void griffer(float dt);
    void decrocher();
    void evenement(etabli::Genre g, float v);

    Interieur& in; Commande c_; Survol survol_;
    Prise droite_, gauche_; Phase phase_ = Phase::Vide; Genre genre_ = Genre::Objet;
    V local_ = V::sZero(), cible_ = V::sZero(), vCible_ = V::sZero(), viseBrut_ = V::sZero(), versSoi_{0, 0, 1};
    float haut_ = 0;                                 // hauteur du premier obstacle sous l'outil
    R depart_ = R::sIdentity(), tour_ = R::sIdentity(); bool griffe_ = false, perce_ = false, attend_ = false, appuiAvant_ = false, frappeVoulue_ = false, pose_ = false, suivant_ = false;
    double t_ = 0; float leve_ = 0, vLeve_ = 0, voulu_ = 0, leve0_ = 0, duree_ = .2f, loin_ = .42f, approche_ = 0, tire_ = 0, passe_ = 1;
    V ecartP_ = V::sZero(), ecartQ_ = V::sZero(); uint32_t vise_ = RIEN, clou_ = RIEN; double accroche_ = 0;
    JPH::Ref<JPH::SixDOFConstraint> croc_; float inertie_ = .04f, serrage_ = 0;
};
}  // namespace etabli
