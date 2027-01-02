#pragma once
// Comment une articulation se plie, écrit une seule fois : le noyau (C++) et la puce (Metal) lisent ces mêmes formules.
// Tout se calcule dans la forme au repos, d'après les angles du moment et rien d'autre : ni mémoire, ni image d'avant, donc aucun saut.
#ifdef __METAL_VERSION__
#define PL_LU constant
#define PL_REF thread float&
#define PL_F metal
#else
#include <algorithm>
#include <cmath>
#define PL_LU const
#define PL_REF float&
#define PL_F std
#endif

// L'articulation dont ce segment est le bout qui tourne. Longueurs en mètres du personnage.
struct Pliure {
    float p[3], angle;    // pivot au repos ; flexion, rad, positive quand le membre se ferme
    float axe[3], tors;   // le long du segment, vers le bas ; ce qu'il a tourné autour de lui-même, rad
    float debut, fin;     // d'où à où cette torsion se répartit le long du segment ; fin nulle : d'un bloc
    float k;              // taille du personnage, 1 pour 1,78 m
    int parent, genre;    // genre : 0 rien, 1 genou, 2 coude, 3 épaule
    float vers[3];        // l'épaule : de quel côté le bras se lève, en travers de lui, au repos
};

inline float plDoux(float t) { t = PL_F::min(1.f, PL_F::max(0.f, t)); return t * t * (3 - 2 * t); }
inline float plPlus(float a, float b, float k) { const float h = PL_F::max(k - PL_F::fabs(a - b), 0.f); return PL_F::max(a, b) + (k > 0 ? h * h / (4 * k) : 0.f); }
// Un disque net : plat au milieu, le bord descend sur la moitié de son rayon.
inline float plDisque(float d2, float r) { return 1 - plDoux((PL_F::sqrt(d2) / r - .45f) / .75f); }

// La part de torsion que ce point n'a pas encore reçue, rad.
inline float plTorsion(PL_LU Pliure& j, float x, float y, float z) {
    const float a = (x - j.p[0]) * j.axe[0] + (y - j.p[1]) * j.axe[1] + (z - j.p[2]) * j.axe[2];
    return -j.tors * (1 - plDoux((a - j.debut) / (j.fin - j.debut)));
}

// Le genou et le coude. a : le long du membre, vers le bas ; f : vers la rotule ou la pointe du coude ; s : de côté. Mètres du patron.
// Rend la part de rotation que prend ce point. Dehors, tout tourne près du pivot et la surface suit le coin de l'os. Dedans, chaque
// chair reste droite jusqu'à toucher l'autre, puis s'écrase contre le plan qui les sépare : elle ne le passe jamais, et le dessous reste sous le dessus.
inline float plCharniere(PL_LU Pliure& j, PL_REF x, PL_REF y, PL_REF z) {
    const bool genou = j.genre == 1;
    const float sens = genou ? 1.f : -1.f, R = genou ? .056f : .041f, k = j.k;
    float a = (j.p[1] - y) / k, f = sens * (x - j.p[0]) / k, s = (z - j.p[2]) / k;
    const float phi = PL_F::max(j.angle, 0.f), large = PL_F::max(phi, 1.05f);
    // la part de rotation
    const float W = genou ? .044f : .034f, dehors = plDoux(.5f + .5f * a / W);
    const float h = PL_F::atan2(PL_F::fabs(a), PL_F::max(-f, .55f * R)), q = .5f - .93f * h / large, d = genou ? .11f : .07f;
    const float haut = q > d ? q : q < -d ? 0.f : (q + d) * (q + d) / (4 * d), dedans = a < 0 ? haut : 1 - haut;
    const float u = dedans + (dehors - dedans) * plDoux((f + .5f * R) / (.85f * R));
    if (phi > 0) {
        // dehors : la cuisse, la jambe, et entre elles la face de la rotule ; au coude, l'os sort en pointe
        const float devant = plDoux(f / (.7f * R)), delta = PL_F::atan2(a, PL_F::max(f, 1e-4f)), psi = u * phi + delta;
        const float m = PL_F::sin(.5f * phi), C = 1 + (genou ? .27f : .15f) * m * m, doux = (genou ? .13f : .19f) * phi;
        const float t = plPlus(plPlus(PL_F::cos(psi), PL_F::cos(phi - psi), doux), PL_F::cos(psi - (genou ? .46f : .56f) * phi) / C, doux);
        float K = PL_F::cos(delta) / PL_F::max(t, .05f) - 1;
        K *= devant;
        // plié, le bout de l'os se montre de toute sa largeur, d'un condyle à l'autre : une pointe large, jamais un cône
        const float bout = devant * (1 - plDoux((PL_F::fabs(psi - .5f * phi) - .1f) / 1.0f)) * plDoux(phi / 1.6f);
        // la rotule reste au bout de son tendon : sur l'os qui plie, elle glisse vers le bas
        const float p0 = genou ? -.020f : .004f, r = genou ? .027f : .020f, e = genou ? .0075f : .003f;
        const float ici = R * psi - R * (genou ? .40f : .56f) * phi - p0 * (1 - .6f * m), repos = R * delta - p0;
        const float bord = PL_F::max((PL_F::fabs(s) - (genou ? .036f : .030f)) / (genou ? .017f : .015f), 0.f);  // plein entre les deux condyles : deux crêtes feraient deux bosses
        const float bosse = (genou ? .004f : .005f) * bout * PL_F::exp(-bord * bord) + e * devant * ((1 + (genou ? .15f : .5f) * m) * plDisque(ici * ici + s * s, r) - plDisque(repos * repos + s * s, r));
        // dedans, la chair pressée s'élargit de part et d'autre du pli
        const float serre = plDoux((phi - .8f) / 1.4f) * (1 - plDoux((PL_F::fabs(a) - .02f) / (genou ? .11f : .08f))) * plDoux((-f + .1f * R) / R);
        const float l = 1 / PL_F::max(PL_F::sqrt(a * a + f * f), 1e-4f);
        a += K * a + bosse * a * l; f += K * f + bosse * f * l;
        // derrière le genou, le bas de la cuisse rentre avec ses tendons : droit, il surplomberait le mollet d'une marche
        if (genou) f *= 1 - .15f * plDoux(phi / 1.0f) * (1 - plDoux(PL_F::fabs(a + .015f) / .19f)) * plDoux(-f / R);
        s *= 1 + (genou ? .07f : .11f) * serre + (genou ? .02f : .11f) * bout;
    }
    x = j.p[0] + sens * f * k; y = j.p[1] - a * k; z = j.p[2] + s * k;
    return u;
}
// L'épaule : le bras levé, le deltoïde se ramasse en boule du côté où il monte, là où deux os seuls laisseraient un creux. part : ce que le bras tient du point.
inline void plEpaule(PL_LU Pliure& j, float part, PL_REF x, PL_REF y, PL_REF z) {
    const float X = (x - j.p[0]) / j.k, Y = (y - j.p[1]) / j.k, Z = (z - j.p[2]) / j.k;
    const float a = X * j.axe[0] + Y * j.axe[1] + Z * j.axe[2], w = X * j.vers[0] + Y * j.vers[1] + Z * j.vers[2];
    const float n = PL_F::sqrt(PL_F::max(X * X + Y * Y + Z * Z - a * a - w * w, 0.f)), m = PL_F::sin(.5f * j.angle);
    const float cote = plDoux(1.6f * j.vers[2] * (j.p[2] < 0 ? -1 : 1) - .6f);  // devant, le bras plié ne creuse rien
    const float h = .080f * cote * m * m * (1 - .55f * m * m) * plDoux((3.05f - j.angle) / .5f) * plDoux(part * 2.2f) * plDoux(w / .055f + .1f)
        * (1 - plDoux(n / .085f)) * (1 - plDoux(PL_F::fabs(a - .050f) / .150f)) * j.k;
    x += h * j.vers[0]; y += h * j.vers[1]; z += h * j.vers[2];
}
// Le poids qui, dans le mélange des deux os, donne exactement cette part de l'angle.
inline float plPoids(float u, float angle) {
    const float a = PL_F::sin(.5f * u * angle), b = PL_F::sin(.5f * (1 - u) * angle);
    return PL_F::fabs(angle) < 1e-3f ? u : a / (a + b);
}
#undef PL_LU
#undef PL_REF
#undef PL_F
