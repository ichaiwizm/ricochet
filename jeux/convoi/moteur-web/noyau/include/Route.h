#pragma once
// Le tracé de la route de la vallée, écrit une seule fois : le calcul (C++) et l'image (Metal) lisent cette même formule.
// Elle va le long de x ; son milieu est à z = smRoute(x), et ses deux virages sont doux (rayon d'environ 170 m).
#ifdef __METAL_VERSION__
#define SM_SIN metal::sin
#define SM_COS metal::cos
#else
#include <cmath>
#define SM_SIN std::sin
#define SM_COS std::cos
#endif
#define SM_ROUTE_DEMI 2.6f   // m, demi-largeur de la terre roulée
#define SM_ROUTE_VOIE .82f   // m, du milieu à l'ornière
inline float smRoute(float x) { return 20 * SM_SIN(x / 62) + 9 * SM_SIN(x / 171 + .6f) - 5; }
// Les deux sentiers de la colline, cote -1 et 1 : leur x à `u` mètres du milieu de la route, de SM_SENTIER_BAS à SM_SENTIER_HAUT.
#define SM_SENTIER_BAS 5.f
#define SM_SENTIER_HAUT 158.f
inline float smSentier(float u, float cote) { const float t = (SM_SENTIER_HAUT - u) / (SM_SENTIER_HAUT - SM_SENTIER_BAS); return -20 + cote * (4 + 76 * t) + 9 * t * SM_SIN(8.5f * t + cote); }
inline float smRoutePente(float x) { return (20.f / 62) * SM_COS(x / 62) + (9.f / 171) * SM_COS(x / 171 + .6f); }
// Le tracé d'un autre lieu, de la même forme : ses nombres vont avec lui. Sans rien, celui de la vallée.
struct SmTrace { float a, l, p, b, m, q, c, demi; };  // z = a sin(x/l + p) + b sin(x/m + q) + c ; demi : m, demi-largeur de la terre roulée, 0 : pas de route
#ifdef __METAL_VERSION__
#define SM_TRACE device const SmTrace
#else
#define SM_TRACE const SmTrace
constexpr SmTrace SM_TRACE_VALLEE = {20, 62, 0, 9, 171, .6f, -5, SM_ROUTE_DEMI};
#endif
inline float smRoute(float x, SM_TRACE& t) { return t.a * SM_SIN(x / t.l + t.p) + t.b * SM_SIN(x / t.m + t.q) + t.c; }
inline float smRoutePente(float x, SM_TRACE& t) { return t.a / t.l * SM_COS(x / t.l + t.p) + t.b / t.m * SM_COS(x / t.m + t.q); }
