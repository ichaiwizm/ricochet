#pragma once
// Ce que l'air chargé cache entre deux points, écrit une seule fois : l'œil des soldats (C++) et l'image (Metal) lisent cette même formule. Qui ne se voit pas à l'écran ne voit pas non plus.
#include "Rafales.h"
struct BrouillardGPU {
    float dense;     // part perdue par mètre au fond de la vallée, dans une nappe moyenne ; 0 : air clair
    float haut;      // m, au-dessus de quoi il s'éclaircit
    float partout;   // part perdue par mètre à toute hauteur : pluie, neige, sable
    float nappes;    // 0 : égal partout ; 1 : des nappes épaisses et des trous clairs
};
#define SM_NAPPE 48.f  // m, la taille d'une nappe ; 256 nappes font un tour des grandes rafales, donc rien ne saute quand leur chemin y revient
inline float smNappe(float x, float z) {  // de -1 à 1, lisse
#ifdef __METAL_VERSION__
    float fx = metal::floor(x), fz = metal::floor(z);
#else
    float fx = std::floor(x), fz = std::floor(z);
#endif
    int i = int(fx), j = int(fz); float a = x - fx, b = z - fz; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
    float h0 = smHasard(i & 255, j & 255, 61), h1 = smHasard((i + 1) & 255, j & 255, 61), h2 = smHasard(i & 255, (j + 1) & 255, 61), h3 = smHasard((i + 1) & 255, (j + 1) & 255, 61);
    return (h0 + (h1 - h0) * a) * (1 - b) + (h2 + (h3 - h2) * a) * b;
}
// Combien de fois la nappe moyenne, en ce lieu : elles glissent avec les grandes rafales, à la vitesse du vent.
inline float smEpais(SM_ESPACE BrouillardGPU& b, float gx, float gz, float x, float z) {
    float n = smNappe((x - gx) / SM_NAPPE, (z - gz) / SM_NAPPE) * 1.5f; n = n < -1 ? -1 : n > 1 ? 1 : n;
    return 1 + b.nappes * .92f * n;
}
// L'épaisseur traversée de a vers b (l mètres dans la direction d) ; ce qu'on voit encore vaut exp(-elle).
inline float smVoile(SM_ESPACE BrouillardGPU& b, float gx, float gz, float ax, float ay, float az, float dx, float dy, float dz, float l) {
    float s = b.partout * l; if (b.dense <= 0) return s;
    float y0 = ay > 0 ? ay : 0, y1 = ay + dy * l; y1 = y1 > 0 ? y1 : 0; float k = (y1 - y0) / b.haut;
#ifdef __METAL_VERSION__
    float e0 = metal::exp(-y0 / b.haut), e1 = metal::exp(-y1 / b.haut);
#else
    float e0 = std::exp(-y0 / b.haut), e1 = std::exp(-y1 / b.haut);
#endif
    float moyen = k > .001f || k < -.001f ? (e0 - e1) / k : e0;
    // Les nappes se lisent là où elles comptent : passé trois profondeurs de vue, on ne voit déjà plus rien.
    float vu = 3 / b.dense, L = l < vu ? l : vu, n = 0;
    if (b.nappes > 0) { for (int i = 0; i < 4; ++i) { float t = L * (i + .5f) * .25f; n += .25f * smEpais(b, gx, gz, ax + dx * t, az + dz * t); } } else n = 1;
    return s + b.dense * moyen * l * n;
}
#if defined(__METAL_VERSION__) || defined(SM_OMBREURS)
// Ce qui reste d'un feu ou d'une fumée vus de `o` à travers `l` mètres d'air chargé ; `v` : un BrouillardGPU, `g` : le chemin des nappes. 1 par beau temps.
inline float smReste(float4 v, float2 g, float3 o, float3 d, float l) { if (v.x + v.z <= 0) return 1; const BrouillardGPU b{v.x, v.y, v.z, v.w}; return metal::exp(-smVoile(b, g.x, g.y, o.x, o.y, o.z, d.x, d.y, d.z, l)); }
#endif
