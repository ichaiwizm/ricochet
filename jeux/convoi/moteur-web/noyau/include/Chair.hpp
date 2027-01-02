#pragma once
// Un corps ouvert : la peau continue se taille au repos, tronçon par tronçon, et chaque ouverture se referme sur de la chair et de l'os.
// Rien d'ici ne change le mouvement ; l'image du jeu et les planches du serveur lisent la même forme.
#include "Peau.hpp"
#include <array>
#include <functional>
#include <map>

namespace sm {
struct Chair {
    struct Sommet { V3 p, n; float t[4], uv[2]; };  // comme dans geometrie.bin
    struct G { int matiere; std::vector<uint32_t> indices; };
    std::vector<Sommet> sommets; std::vector<Poids> poids; std::vector<G> groupes;
    std::vector<std::array<uint32_t, 3>> bords; bool taillee = false;  // les arêtes que la dernière coupe vient d'ouvrir, et si c'est de l'os
    uint32_t joints = 0;  // les articulations dont il porte le couvercle : lui seul change quand l'une d'elles lâche
};
struct Couleurs { int chair = -1, sombre = -1, os = -1, moelle = -1; explicit operator bool() const { return chair >= 0; } };  // rangs dans la fiche
Couleurs couleursDe(const Actif&);
// Un morceau de la peau, ouvert à ses deux bouts. `sommets` et `indices` : ceux de toute la fiche.
Chair detacher(const Actif&, const Peau&, const Chair::Sommet* sommets, int morceau);
// Le côté gardé d'une coupe, n.p > d si `cote` est positif. `dents` : m, de combien le bord s'écarte du plan, de la même façon des deux côtés.
Chair tailler(const Chair&, V3 n, float d, int cote, float dents, const Couleurs&);
// Referme toutes les ouvertures d'un morceau du corps : bord sombre, chair, et l'os qui dépasse. `segment` : de 0 à 18.
void refermer(Chair&, const Actif&, int segment, const Couleurs&, const std::function<int(V3)>& couvercle = nullptr);
// L'envers d'une étoffe déchirée, pour qu'on ne voie pas au travers.
void doubler(Chair&, float epais);
// Les morceaux d'une fiche, détachés et refermés une fois pour toutes à la lecture ; vide si elle n'a ni peau ni chair.
std::vector<Chair> entiers(const Actif&, const Chair::Sommet* sommets, const Couleurs&);
// Ce que montrent les grains voulus d'un corps ouvert : leur morceau, taillé par toutes les coupes dont ils sortent, refermé s'il est de chair, doublé s'il est d'étoffe. À plier par Simulation::osDe.
// `arraches` : Simulation::arraches. `faites` : les coupes déjà calculées de ce corps, par grain ; chacune ne l'est qu'une fois.
std::vector<Chair> lambeaux(const Actif&, const std::vector<Chair>& entiers, const std::vector<Grain>&, const std::vector<int>& voulus, float echelle, const Couleurs&, uint32_t arraches, std::map<int, Chair>& faites);
// Les coupes seules, rangées dans `faites` : de quoi avancer sans rien montrer.
void couper(const Actif&, const std::vector<Chair>& entiers, const std::vector<Grain>&, const std::vector<int>& voulus, float echelle, const Couleurs&, std::map<int, Chair>& faites);
// Une roquette ouvre cent bouts d'un coup : ils se taillent sur quelques images, les plus proches d'abord, puis les plus gros, et jamais un morceau à moitié.
// En attendant, `montrer` dit quelle forme déjà prête tient la place, et sur quel grain la poser. `prets` : les grains dont la forme existe ; `sommets` : de ce qu'il taille, par morceau d'un grain.
struct Attente { std::vector<int> faire, couper; std::vector<std::pair<int, int>> montrer; };  // couper : à avancer sans montrer ; (grain à suivre, grain montré)
Attente etaler(const std::vector<Grain>&, const std::vector<int>& manquent, const std::function<bool(int)>& prets, const std::function<bool(int)>& taillee, const std::function<size_t(int)>& sommets, const std::function<float(int)>& loin, size_t budget);  // taillee : sa coupe est déjà faite ; loin : le plus petit passe d'abord
}  // namespace sm
