#pragma once
// L'heure d'un lieu, de 0 à 24, commune aux bruits et à la musique : midi 12, soir 18, heure bleue 20, nuit 22. Rien d'Apple.
#include <cmath>
#include <iterator>
namespace sm {
/// La ville de la comète : d'une seconde de son ciel (jpHeureCiel, 180 par journée) à l'heure. Le soleil s'y couche à 58, la nuit est à moitié tombée à 92, le jour à moitié levé à 160.
inline double heureDeLaVille(double ciel) {
    constexpr double C[][2] = {{0, 10}, {40, 17}, {58, 19}, {92, 20}, {105, 21.5}, {150, 29}, {160, 30}, {175, 31.5}, {180, 34}};
    const double s = ciel - 180 * std::floor(ciel / 180); size_t i = 1; while (i + 1 < std::size(C) && s > C[i][0]) ++i;
    const double h = C[i - 1][1] + (C[i][1] - C[i - 1][1]) * (s - C[i - 1][0]) / (C[i][0] - C[i - 1][0]); return h - 24 * std::floor(h / 24);
}
}  // namespace sm
