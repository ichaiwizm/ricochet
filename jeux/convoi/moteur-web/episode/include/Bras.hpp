#pragma once
// Les bras du joueur, vus par ses yeux : ses mains sur l'arme, ce qu'elles font quand il la sort, la vise, tire et la recharge, et où est l'arme elle-même.
// Rien n'entre dans la physique : des places à dessiner, refaites à chaque image. Aucun champ de vision n'est appliqué ici.
#include "Episode.hpp"
#include <memory>

namespace ep {
struct Allure {                             // le joueur à cette image
    V3 oeil{}; float lacet = 0, tangage = 0, roulis = 0;   // comme son regard : lacet 0 vers -Z, vers la droite ; tangage vers le haut ; rad
    Tenue tenue = Tenue::Debout; float vitesse = 0; double chemin = 0;  // m/s ; m parcourus
    bool court = false, glisse = false, auSol = true;
    float pris = 0, mur = 0;                // 0 à 1 : ses mains font autre chose, l'arme sort de l'image ; un mur devant le canon
};

class Bras {
public:
    // Les armes qu'il porte ; une arme que le soldat ne sait pas tenir est ignorée, `sait` le dit.
    Bras(const sm::Actif& soldat, const std::vector<const sm::Actif*>& armes);
    ~Bras();
    bool sait(const std::string& objet) const;
    // Une fois par image, après l'Arsenal.
    template <class Arsenal> void poser(float dt, const Arsenal& a, const Allure& l) {
        poser(dt, Main{a.arme().objet, int(a.geste()), a.part(), a.visee(), a.arme().monte, a.coups(), a.balles(), a.arme().uneParUne}, l);
    }
    struct Main { std::string objet; int geste = 0; float part = 0, visee = 0, monte = 6; int coups = 0, balles = 1; bool uneParUne = false; };  // geste : prête, sort, range, recharge, entre deux coups
    void poser(float dt, const Main&, const Allure&);

    const std::vector<sm::Pose>& os() const;        // une place par morceau du soldat, dans l'ordre de `Actif::morceaux`, comme `Simulation::poseVue` à l'échelle 1
    const std::vector<sm::Pose>& menus() const;     // à leur suite pour plier la peau : ses trente phalanges, puis le bord de la coiffe ; l'ordre de `Simulation::toile`
    const std::vector<int>& montres() const;        // les morceaux à dessiner : bras, manches, gants
    sm::Pose arme() const;
    bool porte(const std::string& piece) const;     // faux : cette pièce de l'arme n'est pas dans ses mains à cet instant (bipied, bouclier, roquette hors de la recharge)
    sm::Pose piece(const std::string& id) const;    // le déplacement de cette pièce, dans le repère de l'arme : place = composer(arme(), piece(id))
    // Pour les contrôles : le repère de l'arme, m et rad.
    struct Mesure { float etire = 0, tourne = 0; V3 coude[2]{}, poignet[2]{}, epaule[2]{}; float plie[2]{}, casse[2]{}; };  // ce qui manque à ses bras pour atteindre sa prise ; ce dont la main tourne sur elle pour ménager le poignet, rad ; pliure du coude ; pliure du poignet
    Mesure mesure() const;
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace ep
