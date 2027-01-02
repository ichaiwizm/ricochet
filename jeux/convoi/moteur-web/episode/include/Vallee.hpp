#pragma once
// La vallée du premier épisode : une route de terre, une colline d'où le joueur tire, de quoi se cacher au bord de la route.
#include "Decor.hpp"
#include "Episode.hpp"

namespace ep {
struct Vallee final : Lieu {
    std::shared_ptr<const sm::Decor> decor;   // à donner à Simulation::decor et au moteur
    float hauteur(float x, float z) const override { return decor->hauteur(x, z); }
    float herbe(float x, float z) const override { return decor->herbe(x, z); }
    bool voit(V3 a, V3 b) const override { return decor->voit(a, b); }
    const std::vector<V3>& route() const override { return route_; }
    const std::vector<Abri>& abris() const override { return abris_; }
    V3 poste() const override { return poste_; }
    float appui(V3 p) const override;
    V3 marcher(V3 pieds, V3 d, float haut = 1.8f, float rayon = .3f, bool enLAir = false) const override;
    bool place(V3 pieds, float haut, float rayon) const override;
    bool dedans(V3 p) const override; V3 bas() const override; V3 haut() const override;
    // Les mots : route, colline, ravin, crete, herbes, sentier, abri ; dans un lieu fabriqué, aussi tranchee, cratere, barbeles, ruine, bunker, village, foret, riviere, eau, pont, epave.
    bool endroit(const std::string& mot, float hasard, V3& ou) const override;
    std::vector<V3> route_; std::vector<Abri> abris_; V3 poste_{};
    std::vector<V3> sentiers_[2], planques_;  // de la colline à la route, à gauche et à droite, un point tous les 2 m ; ce qui y abrite un homme accroupi
    enum { CRETE, RAVIN, HERBES }; std::vector<V3> approches_[3];  // trois autres façons d'approcher : par la crête, au fond du ravin, d'une herbe haute à l'autre
    // Une tranchée : son fond, tous les 2 m, et par où l'on en sort à pied (du fond au bord, la menace devant). `face` : d'où elle protège, unitaire.
    struct Tranchee { std::vector<V3> fond; std::vector<std::array<V3, 2>> sorties; V3 face{}; float large = 1.6f; }; std::vector<Tranchee> tranchees_;
    struct Endroit { std::string mot; V3 p; float rayon; }; std::vector<Endroit> endroits_;  // ce qui a un nom ici : tranchee, cratere, ruine, bunker, village, foret, eau…
    bool fabrique = false; float demi = 234;  // fabriqué d'après une demande ; m, du milieu au bord où l'on s'arrête
    struct Rebord { V3 pied, haut; }; std::vector<Rebord> rebords_;  // une marche de pierre à hauteur de poitrine : où l'on est avant de grimper, où l'on est après
};
// Le rocher et l'arbre du jeu ; sans eux, des formes simples de même taille les remplacent (essais).
std::shared_ptr<const Vallee> vallee(const sm::Actif* rocher = nullptr, const sm::Actif* arbre = nullptr);
}  // namespace ep
