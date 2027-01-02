#pragma once
// Ce qui fait un genre de lieu : ses sols, ce qui y pousse, ce qu'on y trouve. Une ligne par genre ; le relief est dans Plan.cpp.
#include "Terrains.hpp"
#include <string_view>

namespace ep {
struct Recette {
    int sol, autre;                                   // SmSol : le sol, et ce qui s'y mêle par plages
    float herbe, haute;                               // de l'herbe sur combien du sol, et combien d'herbe haute, 0 à 1
    int eau; float butte;                             // m : la hauteur de la butte d'où l'on part
    std::string_view rochers[4]; int nRochers;        // familles, la première la plus fréquente ; combien, quantité pleine
    std::string_view arbres[4]; int nArbres;
    std::string_view plantes[4]; int nPlantes;
    float qRochers, qArbres;                          // ce qu'il y en a sans rien demander, 0 à 1
    float bois;                                       // les bois au loin
    int elements[Terrain::QUOIS];                     // combien de chacun, sans rien demander
};
//                                                                                                                                                                                                                                 tran crat barb ruin mure sacs bunk pont rout rivi fala bosq souc epav
inline const Recette RECETTES[Terrain::GENRES] = {
    {SM_HERBE, SM_HERBE, 1, .25f, SM_SEC, 0, {"bloc", "rond", "dalle"}, 160, {"chene", "bouleau", "pin"}, 220, {"buisson"}, 120, .5f, .5f, .55f, {0, 0, 0, 1, 4, 0, 0, 0, 0, 0, 0, 2, 2, 0}},
    {SM_HERBE, SM_HERBE_SECHE, 1, .35f, SM_RIVIERE, 14, {"rond", "bloc", "dalle"}, 120, {"chene", "bouleau"}, 200, {"buisson"}, 160, .4f, .35f, .4f, {0, 0, 0, 1, 10, 0, 0, 0, 0, 0, 0, 4, 2, 0}},
    {SM_LITIERE, SM_HERBE, .55f, .12f, SM_RIVIERE, 15, {"moussu", "bloc", "rond"}, 200, {"sapin", "bouleau", "chene", "sapin"}, 1700, {"fougere", "buisson", "couche"}, 420, .5f, .75f, 1, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 26, 0}},
    {SM_SABLE, SM_GRAVIER, 0, 0, SM_SEC, 11, {"strates", "vent", "dalle"}, 90, {"palmier", "mort"}, 90, {"cactus", "buisson-sec", "agave"}, 220, .45f, .15f, 0, {0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
    {SM_TERRE, SM_GRES, .10f, 0, SM_RIVIERE, 0, {"strates", "eboulis", "bloc", "vent"}, 170, {"pin", "mort"}, 90, {"buisson-sec", "cactus", "agave"}, 200, .5f, .3f, .05f, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
    {SM_HERBE, SM_ROCHE, .8f, .08f, SM_RIVIERE, 18, {"bloc", "eboulis", "aiguille", "dalle"}, 260, {"sapin", "pin"}, 340, {"buisson"}, 120, .6f, .4f, .6f, {0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 1, 2, 6, 0}},
    {SM_NEIGE, SM_GLACE, 0, 0, SM_SEC, 14, {"enneige", "bloc"}, 160, {"sapin-neige", "sapin-neige", "mort"}, 1000, {"couche"}, 24, .45f, .5f, .7f, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 8, 0}},
    {SM_SABLE, SM_HERBE_SECHE, .45f, .2f, SM_MER, 8, {"rond", "galets", "basalte"}, 130, {"palmier", "pin"}, 170, {"buisson", "agave"}, 120, .4f, .5f, .5f, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0}},
    {SM_HERBE, SM_BOUE, .85f, .45f, SM_MARAIS, 6, {"moussu", "rond"}, 70, {"saule", "mort", "bouleau"}, 230, {"roseau", "nenuphar", "couche"}, 420, .35f, .5f, .5f, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 14, 0}},
    {SM_BOUE, SM_TERRE, .13f, 0, SM_SEC, 8, {"bloc", "eboulis"}, 60, {"brise", "mort"}, 170, {"couche"}, 26, .2f, .22f, .18f, {4, 1900, 700, 6, 0, 16, 2, 0, 0, 0, 0, 8, 30, 3}},
    {SM_HERBE, SM_TERRE, 1, .22f, SM_RIVIERE, 13, {"rond", "bloc"}, 70, {"chene", "bouleau"}, 200, {"buisson"}, 160, .3f, .4f, .4f, {0, 0, 0, 12, 22, 0, 0, 0, 0, 0, 0, 2, 2, 0}},
    {SM_CENDRE, SM_ROCHE, 0, 0, SM_LAVE, 11, {"lave", "basalte"}, 260, {"brise", "mort"}, 120, {"couche"}, 16, .6f, .35f, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 10, 0}},
    {SM_HERBE_SECHE, SM_TERRE, .9f, .6f, SM_RIVIERE, 9, {"rond", "vent"}, 90, {"acacia", "acacia", "mort"}, 110, {"buisson-sec", "buisson"}, 200, .35f, .45f, .25f, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1}},
    {SM_HERBE, SM_SABLE, .9f, .25f, SM_MER, 13, {"basalte", "rond", "galets"}, 150, {"palmier", "pin", "chene"}, 330, {"agave", "buisson", "fougere"}, 260, .45f, .55f, .6f, {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 2, 0}},
};
// La recette d'un lieu : celle de son genre ; sous une neige demandée, plus rien n'a de feuilles vertes.
inline Recette recetteDe(const Terrain& t) {
    Recette r = RECETTES[t.genre]; if (t.sol != SM_NEIGE || r.sol == SM_NEIGE) return r;
    if (r.sol == SM_HERBE) r.sol = SM_HERBE_SECHE;  // ce qui perce la neige a jauni
    if (r.arbres[0] != "brise") r.arbres[0] = r.arbres[1] = "sapin-neige", r.arbres[2] = "mort", r.arbres[3] = {};
    r.plantes[0] = "couche"; r.plantes[1] = r.plantes[2] = r.plantes[3] = {}; r.nPlantes = std::min(r.nPlantes, 24); return r;
}
// Combien il en faut de chacun : ce qui est demandé, sinon ce que le genre a de lui-même.
constexpr int AU_MIEUX[Terrain::QUOIS] = {4, 260, 90, 6, 14, 16, 2, 1, 1, 1, 1, 3, 26, 3};  // demandé sans dire combien
inline int auMieux(const Terrain& t, Terrain::Quoi q) { return std::max(AU_MIEUX[q], RECETTES[t.genre].elements[q]); }  // jamais moins que ce que le lieu a de lui-même
inline int combien(const Terrain& t, Terrain::Quoi q) { int n = -1; for (auto& e : t.elements) if (e.quoi == q) n = std::max(n, 0) + (e.nombre < 0 ? auMieux(t, q) : e.nombre); return n < 0 ? RECETTES[t.genre].elements[q] : n; }
inline std::vector<std::string_view> famillesDe(const Terrain& t) {
    std::vector<std::string_view> l; const Recette r = recetteDe(t); auto met = [&](std::string_view f) { if (!f.empty() && std::find(l.begin(), l.end(), f) == l.end()) l.push_back(f); };
    if (t.rochers.quantite != 0) { if (!t.rochers.genre.empty()) met(t.rochers.genre); else for (auto f : r.rochers) met(f); }
    if (t.arbres.quantite != 0) { if (!t.arbres.genre.empty()) met(t.arbres.genre); else for (auto f : r.arbres) met(f); }
    for (auto f : r.plantes) met(f);
    auto si = [&](Terrain::Quoi q, std::initializer_list<std::string_view> f) { if (combien(t, q)) for (auto x : f) met(x); };
    si(Terrain::Tranchee, {"planches", "etai", "caillebotis", "echelle", "abri", "munitions", "sacs-mur", "obus"}); si(Terrain::Barbeles, {"barbeles", "ribard", "cheval-frise"}); si(Terrain::Muret, {"muret", "cloture"}); si(Terrain::Sacs, {"sacs-mur", "sacs-coin", "sacs-nid", "sacs-tas"}); si(Terrain::Bunker, {"bunker"});
    if (combien(t, Terrain::Ruine)) for (auto x : t.genre == Terrain::Village ? std::initializer_list<std::string_view>{"maison", "charrette"} : std::initializer_list<std::string_view>{"ruine-mur", "ruine-coin", "gravats"}) met(x);
    si(Terrain::Souche, {"souche"}); if (combien(t, Terrain::Epave)) { if (t.genre == Terrain::ChampDeBataille) for (auto x : {"char", "canon", "charrette", "croix", "poteau"}) met(x); else met("epave"); }
    return l;
}
}  // namespace ep
