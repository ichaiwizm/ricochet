#pragma once
// La tôle mince d'une boîte vide : elle ne s'étire presque pas, elle plie, et garde ses plis.
//
// La peau livrée est portée par une toile plus large (environ 4 mm). La toile suit ce qui la pousse pas à pas ; l'effort rendu vient du seul
// travail plastique des plis et des étirements qu'elle vient de prendre (analyse limite, par le haut) : il ne dépend pas de la finesse du calcul.
//
// Sources
// - Fer-blanc pour corps de boîte, limite 415 MPa (TH415), 0,16 à 0,49 mm ; DR550 de 0,12 à 0,30 mm : catalogue « Tinplate product range », Tata Steel Packaging.
// - Moment d'un pli plastique par mètre : limite x e2 / 4. Retour élastique d'un pli : courbure 2 limite / (E e). Formules classiques de plaque mince.
// - Supposés : limite retenue 400 MPa, résistance au perçage, énergie de déchirure 60 kJ/m2, frottement des mains et outils 0,2.
#include "CasseMaille.hpp"
#include <unordered_map>

namespace etabli::casse {
struct Plan { D3 n; double d = 0; };                 // dehors : n·x > d
std::vector<Plan> plans(const std::vector<V3>& coque);  // les faces d'une coque convexe

class Tole {
public:
    Tole(Solide fine, double rayon, double hauteur, double yFond, double epaisseur, uint32_t graine);
    struct Outil { const std::vector<Plan>* faces; D3 v; double energie = 1e9; };  // faces et vitesse dans le repère de la boîte ; joules qu'il lui reste
    /// Un pas. Rend le travail plastique en joules ; l'élan passe par le frein que Monde donne à l'outil et, à l'opposé, à la boîte.
    double avancer(double dt, const std::vector<Outil>& outils, const std::vector<Plan>& appuis, int tours = 2);
    double percer(D3 p, D3 dehors, D3 large, double demi, double fond);  // la griffe : fente de largeur 2·demi, lèvres rentrées de `fond`. Rend les joules
    double prix(double demi, double fond) const;     // les joules qu'un trou neuf demande
    bool calme() const { return repos; }
    void preparer();                                 // range la peau pour l'image : long, à faire d'avance sur un autre fil
    const Forme& image(uint32_t id, uint32_t version, std::vector<Sommet>* copie = nullptr);  // `copie` : les sommets de la fois d'avant, chez un autre, à remettre à jour ; tenue d'une fois sur l'autre : seul ce qui a bougé se refait
    bool pareille(const Forme& f) const { return !neuve && vue && f.sommets.size() == tenue.sommets.size() && f.indices.size() == tenue.indices.size(); }
    std::vector<std::vector<V3>> coques();
    D3 centre; double masse = .05, travail = 0; int trous = 0;
    const std::vector<D3>& toile() const { return x; }
    double perce() const;                            // N pour percer avec un tranchant de 10 mm
private:
    struct Arete { int a, b; float l0, l, aire; };     // longueur au repos plastique, longueur du départ, largeur portée
    struct Pli { int a, b, c, d; float t0, l, h, c0 = 1, s0 = 0, r0 = 0, borne = 3; };    // arête ab, sommets opposés c et d, angle gardé, longueur, demi-largeur
    struct Lien { int t; float b[3]; V3 r; };          // triangle de la toile, poids, écart dans le repère du triangle
    struct Trou { D3 p, n, u; double demi, fond; };
    void normales(const std::vector<D3>& p, std::vector<D3>& n) const;
    double rayon = 0, haut = 0, creux = 0; D3 porter(const Lien& l, const std::vector<D3>& x, const std::vector<D3>& n) const; Lien accrocher(D3 q, const std::vector<D3>& n) const;
    D3 habit(size_t i, const std::vector<D3>& n) const; void habiller(std::vector<D3>& p) const;
    Solide peau; std::vector<D3> repNormales; std::vector<D3> geo0;
    std::vector<D3> x, v, x0; std::vector<float> w; std::vector<std::array<int, 3>> tri; std::vector<Arete> aretes; std::vector<Pli> plis; size_t fondA = 0, fondP = 0; std::vector<Lien> liens; std::vector<float> trace;
    std::vector<Trou> lesTrous; std::vector<std::vector<Plan>> gardes; int nt = 48, ny = 22, nr = 6; double e; uint32_t graine; bool repos = true; double calmeDepuis = 0, libreDepuis = 0;  // une tôle mince lâchée cesse de trembler en un dixième de seconde (supposé)
   
    Forme tenue; std::vector<std::array<uint32_t, 2>> coin; std::vector<uint32_t> tourDe, tourT; std::vector<D3> place; std::vector<int> envers; std::vector<uint8_t> sale; bool neuve = true, vue = false; std::vector<uint8_t> refait, voisin, pris; std::vector<D3> nn, recul, tourne, faces, pans; std::vector<uint8_t> visees, bouge; std::vector<float> plie, serre; std::vector<uint32_t> portesDe, portes; struct Morceau { std::vector<int> noeuds, faces; }; std::vector<Morceau> morceaux;  // l'image : sommet -> position et attribut, triangles autour de chaque position
    struct Vagues { std::vector<uint32_t> ordre, bornes; };  // des contraintes rangées par vagues : dans une vague, aucune ne partage un nœud avec une autre, et chacune passe après celles d'avant qui la touchent
    Vagues plisTout, plisFond, aretesTout, aretesFond; template <class T, class N> static Vagues ranger(const std::vector<T>& l, size_t n, size_t noeuds, N deNoeuds);
    void plierVague(const Vagues&); void tendreVague(const Vagues&); std::vector<D3> avantPas; std::vector<float> souple; std::vector<int> maison, voisins; std::vector<std::pair<int, int>> proches; std::vector<float> rangees; std::vector<uint32_t> cedent;
    std::vector<int> cases; std::vector<uint8_t> eveil; double credit = 0;  // ce qui dort ne se calcule pas ; joules que la tôle peut encore prendre une fois l'outil parti
};
}  // namespace etabli::casse
