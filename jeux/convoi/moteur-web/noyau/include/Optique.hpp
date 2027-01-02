// Regarder dans des jumelles ou une longue-vue, et mesurer au télémètre. Des grandeurs vraies : l'image et l'affichage se font ailleurs.
#pragma once
#include <array>
#include <string>
#include <vector>
namespace sm {
// Un côté. Rangs de pièces ; la lumière va de l'objectif à l'oculaire par les prismes, dans l'ordre.
struct Optique {
    std::string id;
    int objectif = -1, oculaire = -1;
    std::vector<int> prismes;
    std::string molette, bague;  // les charnières qui avancent l'oculaire : pour les deux yeux, pour celui-ci
    std::array<float, 3> axe{0, 0, 1};    // où il regarde, au repos
    float grossit = 7, ouverture = .05f;  // fois, m
    float pres = 5;               // m : le plus près où la molette met au point
    float marge = 4;              // dioptries au-delà de l'infini, pour un myope sans ses lunettes
    float dioptries = 5;          // d'un bout de la bague à son milieu
    bool complete() const { bool la = objectif >= 0 && oculaire >= 0; for (int p : prismes) la = la && p >= 0; return la; }
};
template <class N, class W, class T, class P, class L> void lireOptique(Optique& o, N nombre, W vecteur, T texte, P piece, L liste) {
    texte("id", o.id); o.objectif = piece("objectif"); o.oculaire = piece("oculaire"); liste("prismes", o.prismes); texte("molette", o.molette); texte("bague", o.bague);
    vecteur("axe", o.axe); nombre("grossit", o.grossit); nombre("ouverture", o.ouverture); nombre("pres", o.pres); nombre("marge", o.marge); nombre("dioptries", o.dioptries);
}
struct Telemetre {
    int emetteur = -1, verre = -1, touche = -1;
    std::vector<int> courant;     // la pile et le circuit
    std::array<float, 3> axe{0, 0, 1};
    float course = .0014f;        // m, la touche à fond
    float pres = 5, loin = 1800;  // m : en deçà l'écho revient avant que l'œil écoute, au-delà il est trop faible
};
template <class N, class W, class P, class L> void lireTelemetre(Telemetre& t, N nombre, W vecteur, P piece, L liste) {
    t.emetteur = piece("emetteur"); t.verre = piece("verre"); t.touche = piece("touche"); liste("courant", t.courant);
    vecteur("axe", t.axe); nombre("course", t.course); nombre("pres", t.pres); nombre("loin", t.loin);
}
struct Vue {
    float lumiere = 0;   // part de la lumière qui fait encore l'image ; 0 : on ne voit rien
    float voile = 0;     // part qui passe par les trous des verres sans faire d'image
    int felures = 0;     // cassures dans les verres encore en place
    float grossit = 0;
    float distance = -1; // m, ce qu'il y a dans l'axe ; -1 : le ciel
    float defaut = 0;    // dioptries que l'œil n'arrive pas à rattraper
    float flou = 0;      // rad, à l'œil : la tache que devient un point ; sous 3e-4, l'œil ne la voit pas
};
struct Mesure {
    bool appuye = false, marche = false;
    float distance = -1;  // m ; -1 : pas d'écho
};
// Ce que l'œil reçoit d'un point à `distance` (négatif : l'infini). `molette` et `bague` de 0 à 1, 0 le plus loin ; `chemin` : m, de l'objectif à l'oculaire.
void mettreAuPoint(const Optique&, float chemin, float molette, float bague, float distance, float pupille, Vue&);
}
