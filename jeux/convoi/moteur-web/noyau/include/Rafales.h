#pragma once
// Le vent en un point, écrit une seule fois : le noyau (C++) et la puce (Metal) lisent cette même formule.
#ifdef __METAL_VERSION__
#define SM_ESPACE thread const
#define SM_SORTIE thread
#else
#include <cmath>
#include <cstdint>
#define SM_ESPACE const
#define SM_SORTIE
#endif

// Tout ce qu'il faut pour connaître le vent à un instant : direction et force, où en sont les rafales, hauteur d'herbe.
struct AirGPU {
    float ux, uz;    // vent moyen à 10 m du sol, m/s
    float rafales;   // 0 régulier, 1 très haché
    float herbe;     // hauteur des brins, m ; 0 sur un sol nu
    float gx, gz;    // chemin déjà parcouru par les grandes rafales, m
    float fx, fz;    // et par les vagues courtes qui courent sur l'herbe, m
};

inline float smHasard(int x, int z, int k) {
    unsigned a = unsigned(x & 1023) * 374761393u + unsigned(z & 1023) * 668265263u + unsigned(k) * 974711u;
    a = (a ^ (a >> 13)) * 1274126177u; a ^= a >> 16;
    return float(a & 0xffffffu) * (2.f / 16777215.f) - 1.f;
}
// Une onde lisse et sans répétition visible, entre -1 et 1.
inline float smOnde(float x, float z, int k) {
#ifdef __METAL_VERSION__
    float fx = metal::floor(x), fz = metal::floor(z);
#else
    float fx = std::floor(x), fz = std::floor(z);
#endif
    int i = int(fx), j = int(fz); float a = x - fx, b = z - fz;
    a = a * a * a * (a * (a * 6 - 15) + 10); b = b * b * b * (b * (b * 6 - 15) + 10);
    float h0 = smHasard(i, j, k), h1 = smHasard(i + 1, j, k), h2 = smHasard(i, j + 1, k), h3 = smHasard(i + 1, j + 1, k);
    return (h0 + (h1 - h0) * a) * (1 - b) + (h2 + (h3 - h2) * a) * b;
}
#define SM_RAFALE 12.f   // m, longueur des grandes rafales (estimation)
#define SM_VAGUE 8.1f    // écart des vagues sur l'herbe, en longueurs de cisaillement (Raupach, Finnigan et Brunet 1996)
inline float smLongueurVague(float h) { return SM_VAGUE * .5f * (h > .01f ? h : .01f); }  // cisaillement : la moitié de la hauteur d'herbe

// Part du vent à 10 m qui reste à la hauteur y : profil logarithmique au-dessus, extinction entre les brins.
inline float smProfil(float y, float h) {
    float r = h > .003f ? h : .003f, haut = y > r ? y : r;
#ifdef __METAL_VERSION__
    float p = metal::log((haut - .7f * r) / (.1f * r)) / metal::log(10.f / (.1f * r));
    return y < r ? p * metal::exp(-2.f * (1 - (y > 0 ? y : 0) / r)) : p;
#else
    float p = std::log((haut - .7f * r) / (.1f * r)) / std::log(10.f / (.1f * r));
    return y < r ? p * std::exp(-2.f * (1 - (y > 0 ? y : 0) / r)) : p;
#endif
}
inline void smVent(SM_ESPACE AirGPU& a, float x, float y, float z, SM_SORTIE float& vx, SM_SORTIE float& vz) {
    float g = (x - a.gx) / SM_RAFALE, k = (z - a.gz) / SM_RAFALE;
    float f = 1 + a.rafales * (1.1f * smOnde(g, k, 1) + .55f * smOnde(g * 4, k * 4, 2));
    float tourne = a.rafales * .35f * smOnde(g * 2, k * 2, 3);
    if (a.herbe > 0 && y < 4 * a.herbe) {  // les vagues qu'on voit courir sur un pré : l'air qui roule au ras des brins
        float l = smLongueurVague(a.herbe), o = smOnde((x - a.fx) / l * 2, (z - a.fz) / l * 2, 4);
        f += a.rafales * .8f * o * (1 - y / (4 * a.herbe));
    }
    if (f < 0) f = 0;
    float p = smProfil(y, a.herbe) * f;
    vx = p * (a.ux - tourne * a.uz); vz = p * (a.uz + tourne * a.ux);
}
