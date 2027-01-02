#pragma once
// Les lois de la casse : ce qu'une brique et un verre supportent, et ce qu'ils deviennent. Tout dans le repère de l'objet, sans moteur physique.
//
// Sources
// - Terre cuite, traction 3 N/mm2 et énergie de rupture 0,051 à 0,081 N/mm : Almeida, Lourenço, Barros, « Characterization of brick and brick-mortar
//   interface under uniaxial tension », Universidade do Minho, hdl 1822/12775.
// - Éclat d'arête, P = 9,3 K h^1,5 : Chai et Lawn, « A universal relation for edge chipping from sharp contacts in brittle materials », Acta Materialia 55 (2007). Coefficient cité de mémoire.
// - Fendage sous une charge ponctuelle, P = Is De2, De2 = 4 A / pi : essai Franklin (ISRM 1985). Is pris à ft / 1,25, usuel pour les roches.
// - Verre, nombre de fissures en étoile n = 1,7 racine((E h / G)^(2/3) V / c) : Vandenberghe, Vermorel, Villermaux, PRL 110, 174302 (2013).
// - Énergie de rupture du verre sodocalcique : 8 J/m2, soit K2 / E pour K = 0,75 MPa racine(m) (valeur usuelle citée de mémoire) ; l'article précédent retient 3 J/m2.
// - Supposés : écrasement confiné de la brique 60 MPa, part de l'énergie qui fait de la poudre, seuils de choc du bocal, part de l'énergie qui passe en fissures et en vitesses.
#include "CasseMaille.hpp"
#include <memory>
#include <optional>

namespace etabli::casse {
struct Frappe {
    D3 p, n, d;             // point touché, normale sortante, direction du coup (unitaire, vers la matière)
    double energie = 0;     // J dans le contact, masse effective comprise
    double vitesse = 0;
    double galbe = .05;     // rayon de courbure de ce qui frappe : table d'un marteau peu bombée
    double face = .0125;    // rayon de la face qui frappe
};
struct Suite {
    bool cede = false;      // l'objet n'est plus le même : `morceaux` le remplace
    bool passe = false;     // ce qui frappe continue sa course : plus rien ne le retient
    bool fend = false;      // une fente s'est ouverte ou allongée : seule l'image change
    double absorbe = 0;     // J pris par la matière
    double poudre = 0;      // m3 partis en poudre
    double aire = 0;        // m2 de faces neuves
    double elan = 0;        // J rendus aux morceaux en vitesse
    std::vector<Solide> morceaux;  // le plus gros d'abord
};
constexpr double RHO_BRIQUE = 1750, RHO_VERRE = 2500;

/// Une brique ou un de ses morceaux.
class Brique {
public:
    Brique(Solide s, uint32_t graine) : fige(std::make_shared<Fige>(std::move(s))), graine(graine) {}
    /// Ce que ce coup ferait, sans rien changer : cède ou non, et l'énergie prise. Assez court pour l'intérieur d'un pas.
    Suite juger(const Frappe&) const;
    Suite frapper(const Frappe&, int places);
    Forme image(uint32_t id, uint32_t version) const;
    const Solide& solide() const { return fige->s; }
    const Fige& corps() const { return *fige; }
    void nommer(uint32_t g) { graine = g; }  // un morceau se prépare avant de savoir quel corps il sera
    double fatigue = 0;
private:
    double force(const Frappe&) const; double aFendre(const Frappe&, D3& normale) const;
    Corps3 fige; uint32_t graine, coups = 0; std::optional<Nappe> fente; D3 fenteP; double fenteL = 0;
};
/// Le bocal entier, son reste percé, ou un tesson.
class Verre {
public:
    Verre(Solide s, uint32_t graine, bool entier);
    Suite juger(const Frappe&) const;
    Suite frapper(const Frappe&, int places);
    Forme image(uint32_t id, uint32_t version) const;
    const Solide& solide() const { return fige->s; }
    const Fige& corps() const { return *fige; }
    void nommer(uint32_t g) { graine = g; }
    bool entier() const { return tube; }
    double fatigue = 0;
private:
    double seuil(const Frappe&) const;
    void eclater(const Frappe&, double longueur, int places, Suite&);
    void percer(const Frappe&, double longueur, int places, Suite&);
    Corps3 fige; uint32_t graine, coups = 0; bool tube; double rayon = .04, fond = .006, epaule = .1, haut = .13, epais = .003, volume = 0;
    std::vector<std::pair<Nappe, double>> fentes;  // chacune part de o, sur cette longueur
};
/// Vitesses des morceaux : celles du corps d'avant, plus un écartement qui n'ajoute ni élan ni tour, et coûte exactement `energie`.
struct Lance { D3 v, w; };
std::vector<Lance> elancer(const std::vector<Masse>&, double rho, D3 v, D3 w, D3 centre, D3 p, D3 d, double energie, uint32_t graine);
/// Coupe avec une nappe de moins en moins rugueuse jusqu'à ce qu'elle passe.
bool couperSur(const Solide&, const std::function<Nappe(double rugosite)>&, std::vector<Solide>& dessous, std::vector<Solide>& dessus);
}  // namespace etabli::casse
