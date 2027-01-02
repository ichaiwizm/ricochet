#pragma once
// Le bois de la planche de l'établi, en tout point de son volume, écrit une seule fois : le noyau (C++) et la puce (Metal) lisent ces mêmes formules.
// Un tronc qui grossit d'année en année et des branches qui grossissent avec lui. Le nœud, le fil qui le contourne et les cernes en sortent ensemble,
// donc le dessus, le chant, le bout, le fond d'une marque et la face fendue racontent le même arbre.
// Repère de la planche au repos, mètres : x le fil (-0,30..0,30), y l'épaisseur (0..0,028), z la largeur (-0,0725..0,0725). Aucun état, aucune allocation.
// Dureté : printemps 0,6 et été 1,9 pour une moyenne de 1, nœud 2,5 ; rapports supposés d'après l'écart de masse volumique entre bois de printemps et d'été du pin.
#ifdef __METAL_VERSION__
#define FP_CONST constant
#define FP_F metal
#define FP_U uint
#else
#include <cmath>
#include <cstdint>
#define FP_CONST inline constexpr
#define FP_F std
#define FP_U uint32_t
#endif

struct FilPin {
    float couleur[3];   // bois frais, linéaire
    float durete;       // moyenne 1
    float fil[3];       // unitaire, x toujours positif
    float noeud;        // 0..1
    float cerne;        // l'année, continue ; la partie entière change à la fin du bois d'été
};

// Une branche : où elle quitte la moelle, de quel côté, de combien elle monte, sa grosseur par an, l'année où elle meurt.
struct FilPinBranche { float x, cote, haut, monte, parAn, mort; };
FP_CONST FilPinBranche FP_BRANCHES[6] = {
    {-.1950f, -.3710f, .9287f, .34f, .00030f, 999.f},   // étage du bas : gros nœud vivant du dessus
    {-.1900f, .9500f, .3123f, .30f, .00024f, 999.f},    // le même étage, sort par le chant
    {.1960f, .2580f, .9661f, .36f, .00036f, 19.5f},     // étage du haut : nœud mort, cerné d'écorce
    {.2040f, -.8110f, .5850f, .28f, .00021f, 999.f},    // le même étage, sort près de l'arête
    {.0200f, -.6120f, .7909f, .42f, .000075f, 999.f},   // petit nœud d'épingle entre les étages
    {-.0560f, .6000f, .8000f, .40f, .00010f, 14.f}      // brindille morte tôt
};
FP_CONST float FP_AN = .0021f;   // largeur moyenne d'un cerne, m

inline float fpDoux(float a, float b, float x) { float t = (x - a) / (b - a); t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t); return t * t * (3.f - 2.f * t); }
inline float fpMel(float a, float b, float t) { return a + (b - a) * t; }
inline FP_U fpHache(int x, int y, int z) {
    FP_U h = FP_U(x) * 0x9E3779B1u ^ FP_U(y) * 0x85EBCA77u ^ FP_U(z) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; return h ^ (h >> 15);
}
inline float fpPart(FP_U h) { return float(h & 0xFFFFu) / 65535.f; }
inline float fpCoin(int x, int y, int z, float a, float b, float c) {   // pente au hasard en un coin de la maille
    const FP_U h = fpHache(x, y, z);
    return (float(h & 1023u) / 511.5f - 1.f) * a + (float(h >> 10 & 1023u) / 511.5f - 1.f) * b + (float(h >> 20 & 1023u) / 511.5f - 1.f) * c;
}
/// Bruit de pente, environ de -1 à 1.
inline float fpBruit(float x, float y, float z) {
    const float fx = FP_F::floor(x), fy = FP_F::floor(y), fz = FP_F::floor(z); const int i = int(fx), j = int(fy), k = int(fz);
    const float a = x - fx, b = y - fy, c = z - fz, u = a * a * a * (a * (a * 6.f - 15.f) + 10.f), v = b * b * b * (b * (b * 6.f - 15.f) + 10.f), w = c * c * c * (c * (c * 6.f - 15.f) + 10.f);
    const float p = fpMel(fpMel(fpCoin(i, j, k, a, b, c), fpCoin(i + 1, j, k, a - 1.f, b, c), u), fpMel(fpCoin(i, j + 1, k, a, b - 1.f, c), fpCoin(i + 1, j + 1, k, a - 1.f, b - 1.f, c), u), v);
    const float q = fpMel(fpMel(fpCoin(i, j, k + 1, a, b, c - 1.f), fpCoin(i + 1, j, k + 1, a - 1.f, b, c - 1.f), u), fpMel(fpCoin(i, j + 1, k + 1, a, b - 1.f, c - 1.f), fpCoin(i + 1, j + 1, k + 1, a - 1.f, b - 1.f, c - 1.f), u), v);
    return 1.35f * fpMel(p, q, w);
}

// Ce que la dureté et la couleur ont en commun.
struct FilPinLieu { float an, ete, noeud, ecorce, halo, branche, ty, tz, coeur, fx, fy, fz; };

inline FilPinLieu fpLieu(float x, float y, float z) {
    FilPinLieu r;
    // La moelle passe sous la planche et ondule : c'est elle qui dessine les ogives du dessus.
    const float my = -.0450f + .0032f * FP_F::sin(9.1f * x + .6f) + .0011f * FP_F::sin(23.f * x + 2.1f), mz = .0150f + .0030f * FP_F::sin(6.7f * x + 1.9f) + .0008f * FP_F::sin(19.f * x);
    const float py = .0291f * FP_F::cos(9.1f * x + .6f) + .0253f * FP_F::cos(23.f * x + 2.1f), pz = .0201f * FP_F::cos(6.7f * x + 1.9f) + .0152f * FP_F::cos(19.f * x);
    const float dy = y - my, dz = z - mz, rho = FP_F::sqrt(dy * dy + dz * dz) + 1e-6f, ry = dy / rho, rz = dz / rho;
    const float onde = .00125f * fpBruit(x * 7.f, y * 34.f, z * 34.f) + .00024f * fpBruit(x * 34.f, y * 210.f, z * 210.f) + .00005f * fpBruit(x * 70.f, y * 1300.f, z * 1300.f);
    float s = (rho * (1.f + .035f * (ry * ry - rz * rz) + .02f * ry * rz) + .0105f * x + onde) / FP_AN;
    s += .36f * FP_F::sin(.83f * s) + .16f * FP_F::sin(2.1f * s + 1.f);         // années grasses et maigres
    float an = s, noeud = 0.f, ecorce = 0.f, halo = 0.f, anB = 0.f, ty = y, tz = z - .012f * x, fx = 1.f, fy = py * .7f, fz = pz * .7f + .012f;
    for (int i = 0; i < 6; ++i) {
        const FilPinBranche b = FP_BRANCHES[i];
        const float loin = dy * b.haut + dz * b.cote;                            // le long de la branche
        if (loin < 0.f) continue;
        const float X = (x - b.x - b.monte * loin - .0011f * FP_F::sin(140.f * loin + float(i))), S = -dy * b.cote + dz * b.haut;
        const float age = loin / .0024f, vie = age < b.mort ? age : b.mort, R = b.parAn * vie + .0006f, d2 = X * X * .87f + S * S;
        if (d2 > 81.f * R * R) continue;
        const float pres = 1.f - fpDoux(16.f * R * R, 81.f * R * R, d2);        // l'effet s'éteint avant la limite : aucune marche dans la teinte
        const float mort = age > b.mort ? 1.f : 0.f, d = FP_F::sqrt(d2) + 1e-7f;
        const float bosse = 1.f + .10f * X / d + .07f * S * X / d2, dd = d * bosse;  // un nœud n'est jamais rond
        // Les cernes se soulèvent autour de la branche, plus loin dans le sens du fil.
        const float k = 1.5f * R, q = (X * X * .45f + S * S) / (k * k), ample = (mort > 0.f ? .9f : 2.3f) * (R < .003f ? R / .003f : 1.f) * pres, g = 1.f / (1.f + q * q), leve = ample * g;
        an -= leve; const float pente = -ample * 1.8f * q * X / (k * k) * g * g * FP_AN;
        fy += pente * ry; fz += pente * rz;
        // Le fil passe de part et d'autre, comme l'eau autour d'une pile.
        const float a2 = R * R * 1.15f, D2 = (X * X + S * S > a2 ? X * X + S * S : a2), dev = pres * a2 / D2, tour = -2.f * pres * a2 * X * S / (D2 * D2);
        ty += b.cote * S * dev; tz -= b.haut * S * dev; fy += -b.cote * tour; fz += b.haut * tour;
        const float dans = 1.f - fpDoux(-.00035f, .00035f, dd - R);
        if (dans > noeud) { noeud = dans; anB = dd / b.parAn; }
        const float bord = (dd - R) / .00042f, e = mort * FP_F::exp(-bord * bord) * (.65f + .35f * fpBruit(x * 420.f, y * 420.f, z * 420.f));
        ecorce = e > ecorce ? e : ecorce;
        const float h = FP_F::exp(-(X * X * .35f + S * S) / (3.2f * R * R + .000002f)) * (R < .004f ? R / .004f : 1.f); halo = h > halo ? h : halo;
        fx = fpMel(fx, b.monte, dans); fy = fpMel(fy, b.haut, dans); fz = fpMel(fz, b.cote, dans);
    }
    fx = fx < .05f ? .05f : fx;
    const float l = 1.f / FP_F::sqrt(fx * fx + fy * fy + fz * fz); r.fx = fx * l; r.fy = fy * l; r.fz = fz * l;
    // Le bois d'été fonce peu à peu puis s'arrête net : l'hiver.
    const float n = FP_F::floor(an), f = an - n; const FP_U h = fpHache(int(n), 7, 3); const float force = .55f + .45f * fpPart(h), debut = .38f + .26f * fpPart(h >> 16);
    float ete = fpDoux(debut, .93f, f); ete = ete * (.55f + .45f * ete) * (1.f - fpDoux(.955f, 1.f, f)) * force;
    r.ete = ete; r.an = an; r.noeud = noeud; r.ecorce = ecorce; r.halo = halo; r.branche = anB; r.ty = ty; r.tz = tz;
    r.coeur = 1.f - fpDoux(24.5f, 27.f, an + .5f * FP_F::sin(5.f * x + 60.f * z));
    return r;
}

inline float duretePin(float x, float y, float z) {
    const FilPinLieu l = fpLieu(x, y, z);
    return fpMel(fpMel(.62f, 2.15f, l.ete) * (1.f + .35f * l.halo), 2.5f, l.noeud) * (1.f - .6f * l.ecorce);
}

inline FilPin filPin(float x, float y, float z) {
    const FilPinLieu l = fpLieu(x, y, z); FilPin r;
    const float large = fpBruit(x * 5.f, l.ty * 46.f, l.tz * 46.f), veine = fpBruit(x * 13.f, l.ty * 620.f, l.tz * 620.f), fibre = fpBruit(x * 60.f, l.ty * 2600.f, l.tz * 2600.f), long2 = fpBruit(x * 7.f, l.ty * 1500.f, l.tz * 1500.f);
    // Canaux à résine : un point sur le bout, un trait fin sur la longueur.
    const float cy = (l.ty * .951f + l.tz * .309f) * 640.f, cz = (l.tz * .951f - l.ty * .309f) * 640.f, cx = x * 48.f; const int iy = int(FP_F::floor(cy)), iz = int(FP_F::floor(cz)); const FP_U hc = fpHache(iy, iz, 11);
    const float glisse = cx + 5.f * fpPart(hc >> 7); const int ix = int(FP_F::floor(glisse)); const FP_U hs = fpHache(ix, iy, iz * 3 + 1);
    const float ey = cy - float(iy) - .2f - .6f * fpPart(hc), ez = cz - float(iz) - .2f - .6f * fpPart(hc >> 13), bx = glisse - float(ix), long_ = .12f + .45f * fpPart(hs) * fpPart(hs >> 5);
    const float canal = (fpPart(hs >> 9) < .22f + .5f * l.ete ? 1.f : 0.f) * (1.f - fpDoux(.0012f, .0048f, ey * ey + ez * ez)) * fpDoux(0.f, .06f, bx) * (1.f - fpDoux(long_ - .1f, long_, bx));
    const float n = FP_F::floor(l.an), annee = fpPart(fpHache(int(n), 19, 5)) - .5f, e = l.ete;
    float R = fpMel(.735f, .455f, e), V = fpMel(.500f, .190f, e), B = fpMel(.255f, .056f, e);          // printemps, été
    const float c = l.coeur; R *= 1.f - .09f * c; V *= 1.f - .19f * c; B *= 1.f - .27f * c;             // le cœur rougit
    const float ton = 1.f + .06f * large + .075f * veine + .09f * fibre + .085f * long2 + .07f * annee; R *= ton; V *= ton * (1.f + .02f * veine - .02f * large); B *= ton * (1.f + .05f * veine - .05f * large);
    const float ha = .62f * l.halo; R = fpMel(R, R * .80f, ha); V = fpMel(V, V * .60f, ha); B = fpMel(B, B * .40f, ha);   // bois gorgé de résine autour du nœud
    R = fpMel(R, R * .66f, .55f * canal); V = fpMel(V, V * .52f, .55f * canal); B = fpMel(B, B * .42f, .55f * canal);
    if (l.noeud > 0.f) {
        const float gros = fpBruit(x * 230.f, y * 90.f, z * 230.f), fin = fpBruit(x * 1700.f, y * 300.f, z * 1700.f), tr = l.branche * .62f + .9f * gros + .12f * fin + .5f * FP_F::sin(l.branche * .9f), fb = tr - FP_F::floor(tr), an2 = fpDoux(.2f, .85f, fb) * (1.f - fpDoux(.88f, 1.f, fb)) * (.25f + .75f * fpPart(fpHache(int(FP_F::floor(tr)), 3, 9))), m = 1.f + .24f * gros + .16f * fin;
        const float kR = fpMel(.42f, .235f, an2) * m, kV = fpMel(.185f, .080f, an2) * m, kB = fpMel(.060f, .023f, an2) * m;
        R = fpMel(R, kR, l.noeud); V = fpMel(V, kV, l.noeud); B = fpMel(B, kB, l.noeud);
    }
    R = fpMel(R, .050f, l.ecorce); V = fpMel(V, .026f, l.ecorce); B = fpMel(B, .014f, l.ecorce);
    r.couleur[0] = R; r.couleur[1] = V; r.couleur[2] = B;
    r.durete = fpMel(fpMel(.62f, 2.15f, e) * (1.f + .35f * l.halo), 2.5f, l.noeud) * (1.f - .6f * l.ecorce);
    r.fil[0] = l.fx; r.fil[1] = l.fy; r.fil[2] = l.fz; r.noeud = l.noeud; r.cerne = l.an; return r;
}
