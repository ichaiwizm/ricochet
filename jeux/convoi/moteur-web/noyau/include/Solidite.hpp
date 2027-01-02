#pragma once
#include "Noyau.hpp"
#include <algorithm>

namespace sm {
// Ce qu'il faut pour abîmer un objet entier, mesuré en l'abîmant dans un monde à part. [0] il se fend, [1] il part en morceaux.
struct Solidite { double explosion[2]{}, coup[2]{}, sol[2]{}, limite = 0; };  // J au centre, m/s d'un marteau à sa taille, m/s contre le sol ; limite : la plus grande vitesse en tombant dans l'air
Solidite mesurerSolidite(const std::shared_ptr<const Type>&);
// Pour préparer seulement la glissière du souffle, sans essais de chute ni de marteau.
std::array<double,2> mesurerSouffle(const std::shared_ptr<const Type>&);
constexpr double CASSE = .9, BRISE = .6;  // part d'un seul tenant en dessous de laquelle un objet est cassé, puis en morceaux
constexpr double CHARGE_MAX = 5e7;  // J, douze kilos de TNT
double energiePour(const Simulation&, V3 p, const std::vector<int>& exemplaires);  // J qu'il faut en ce point pour les casser tous, abris compris ; 0 s'ils le sont déjà
inline float marteau(float masse) { return std::clamp(masse, .3f, 20.f); }  // kg, à la taille de ce qu'il frappe
}  // namespace sm
