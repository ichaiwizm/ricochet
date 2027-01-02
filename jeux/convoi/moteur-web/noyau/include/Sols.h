#pragma once
// Ce dont un sol est fait, et les morceaux de relief fin : écrit une seule fois, le calcul (C++) et l'image (Metal) lisent ces mêmes nombres.
#ifdef __METAL_VERSION__
#define SM_DEV device
#else
#define SM_DEV
#endif
enum SmSol { SM_HERBE, SM_TERRE, SM_BOUE, SM_SABLE, SM_NEIGE, SM_ROCHE, SM_GRAVIER, SM_CENDRE, SM_HERBE_SECHE, SM_GLACE, SM_LITIERE /* feuilles et aiguilles, sous les arbres */, SM_GRES /* la roche rouge des déserts et des canyons */, SM_SOLS };
// Ce qui remplit les creux. La terre plus basse que 0 est sous l'eau : sa surface est le plan y = 0, sa profondeur est l'opposé de la hauteur. Balles, corps et objets s'y arrêtent, un homme à pied y marche au fond.
enum SmEau { SM_SEC, SM_MER, SM_RIVIERE, SM_MARAIS, SM_LAVE };
#define SM_GUE 1.1f        // m : plus profond, personne n'y entre
// Le relief fin : des carrés de 8 m, en cases de 25 cm, là où une tranchée ou un trou d'obus demande une paroi nette. `rang` : un par carré de la grille de près, -1 s'il n'y en a pas ; `h` : 33 x 33 hauteurs par rang.
#define SM_FIN_COTE 8
#define SM_FIN_N 32
#define SM_FIN_H ((SM_FIN_N + 1) * (SM_FIN_N + 1))
// La hauteur à (x, z) m du coin de la grille de près, `n` carrés par côté ; `sinon` : celle de la grille de près, si aucun carré fin n'est là. Mêmes triangles que Relief : coupés de (0,0) à (1,1).
inline float smFin(const SM_DEV int* rang, const SM_DEV float* h, int n, float x, float z, float sinon) {
    const int I = int(x / SM_FIN_COTE), J = int(z / SM_FIN_COTE); if (x < 0 || z < 0 || I >= n || J >= n) return sinon;
    const int r = rang[J * n + I]; if (r < 0) return sinon;
    const float a = (x - float(I * SM_FIN_COTE)) * (float(SM_FIN_N) / SM_FIN_COTE), b = (z - float(J * SM_FIN_COTE)) * (float(SM_FIN_N) / SM_FIN_COTE);
    const int i = int(a) < SM_FIN_N ? int(a) : SM_FIN_N - 1, j = int(b) < SM_FIN_N ? int(b) : SM_FIN_N - 1; const float u = a - float(i), v = b - float(j);
    const SM_DEV float* q = h + r * SM_FIN_H + j * (SM_FIN_N + 1) + i; const float h00 = q[0], h10 = q[1], h01 = q[SM_FIN_N + 1], h11 = q[SM_FIN_N + 2];
    return v >= u ? h00 + v * (h01 - h00) + u * (h11 - h01) : h00 + u * (h10 - h00) + v * (h11 - h10);
}
