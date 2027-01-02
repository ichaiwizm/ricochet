// Une maison qu'on touche : portes, poignées, murs, chaises, charpente, papier, clés, verre.
#include "SceneCommun.hpp"
namespace sm::scene {
static void contact(Voix& v, float t, float d, float corps, float clic, float bruit, float bas, float haut, float tombe) {
    Coup c; c.t = t; c.d = d; c.corps = corps; c.clic = clic; c.bruit = bruit; c.bas = bas; c.haut = haut; c.tombe = tombe; c.ou = v.h.dans(.1f, .9f); v.coup(c);
}
// Une porte. Lente, ses gonds lâchent un à un ; vite, les accrocs se rejoignent et font une plainte. Même porte, même graine : les mêmes accrocs aux mêmes endroits.
void grincePrepare(Voix& v, Commune& a) {
    const uint32_t id = v.identite; const bool laine = v.matiere == Laine; auto q = [&](int k) { return alea(id * 977u + uint32_t(k)); };
    charger(v.b, a.corps->porte, 9, .94f + .12f * q(1), .5f, 1.6f, 22); charger(v.b, a.corps->panneau, 8, .9f + .2f * q(2), .7f, 1.7f, 30);
    if (!laine) { v.b.mode(1180 + 500 * q(3), 85, 1.1f); v.b.mode(1900 + 700 * q(4), 120, .9f); v.b.mode(3000 + 900 * q(5), 190, .55f); }   // l'axe et ses pattes
    for (int k = 0; k < 2; ++k) {                                                   // deux gonds, jamais d'accord
        Grippe& g = v.g[k]; g.la = true; g.id = melange(id + 71u * uint32_t(k)); g.rang = (k ? 330 : 205) * (.75f + .6f * q(6 + k)); g.irr = k ? .55f : .42f; g.corps = (k ? .16f : .3f) * (laine ? .35f : 1); g.clic = laine ? 0 : k ? .10f : .16f; g.large = (laine ? 2.4f : 1) * (k ? .00015f : .00024f);
    }
    if (v.cle > 0) { for (auto& g : v.g) g.v = 0; }
    else { const float d = v.h.dans(1.3f, 2.1f) / std::sqrt(std::clamp(v.force, .3f, 2.f)); v.a[1] = d; }
    v.fr[0].la = true; v.fr[0].id = id; v.fr[0].amp = 0; v.fr[0].f0 = v.fr[0].f1 = 480; v.fr[0].relief = .6f;
}
void grinceRend(Voix& v, Commune&, float* m) {
    float vit;
    if (v.cle > 0) vit = std::clamp(v.voulue, 0.f, 1.6f) * (v.lache ? std::exp(-v.tl * 14) : 1);
    else { const float u = v.t / v.a[1]; vit = u < 1 ? std::clamp(v.voulue, .1f, 1.6f) * std::pow(std::sin(.5f * PI2 * u), 1.4f) : 0; if (u > 1.6f) v.finie = true; }
    vit *= 1 + .22f * std::sin(v.t * 9.1f + 3 * alea(v.identite)) * std::sin(v.t * 3.7f);   // une main ne pousse jamais tout droit
    for (auto& g : v.g) g.v = vit;
    v.fr[0].amp = .012f * vit; v.fr[0].cadence = 60 * vit;
    v.force = 1; commun(v, m);
}
// Un sursaut : l'air chassé, le bois contre le bâti en trois temps, la serrure, puis la maison qui répond. Bref ; c'est le contraste qui frappe, pas le niveau.
void claquePrepare(Voix& v, Commune& a) {
    const float F = std::clamp(v.force, .15f, 1.5f), k = std::pow(F, 1.1f); auto& h = v.h; v.force = 1;
    charger(v.b, a.corps->porte, 9, h.autour(1, .03f), 1, 1.3f, 16); charger(v.b, a.corps->panneau, 6, h.autour(1, .04f), .7f, 1.5f, 26); v.b.mode(54, 9, 1.3f); v.b.mode(83, 11, 1.1f); v.b.mode(131, 16, .8f); v.b.mode(204, 21, .6f);
    contact(v, 0, .014f, 0, .20f * k, .16f * k, 40, 500, .035f);                    // l'air passe avant le bois
    contact(v, .011f, .0030f, 2.0f * k, .8f * k, .8f * k, 120, 5200, .016f); contact(v, .011f + h.dans(.004f, .007f), .0021f, 1.1f * k, .35f * k, .25f * k, 400, 7500, .008f); contact(v, .011f + h.dans(.013f, .02f), .0035f, .7f * k, .15f * k, .12f * k, 200, 3200, .014f);
    contact(v, h.dans(.03f, .036f), .0008f, .25f * k, .25f * k, .14f * k, 1500, 10000, .004f); contact(v, h.dans(.05f, .062f), .0008f, .12f * k, .12f * k, .06f * k, 1500, 9000, .004f);   // le pêne
    for (int i = 0; i < 7; ++i) contact(v, .07f + .055f * float(i) * h.dans(.7f, 1.3f), h.dans(.001f, .003f), .13f * k * std::exp(-.45f * float(i)) * h.u(), .03f * k * std::exp(-.5f * float(i)), .02f * k * std::exp(-.5f * float(i)), 700, 5000, .005f);
    Foule& f = v.fo[0]; f.la = true; f.t0 = .05f; f.dure = 1.1f; f.cadence = 26; f.f0 = 1700; f.f1 = 6500; f.tombe = .011f; f.amp = .07f * k; f.rares = 3;     // vitres et vaisselle
}
// Tout l'air de la pièce est poussé d'un coup : la crête s'aplatit, le corps reste. C'est ce qui la rend forte sans que rien ne dépasse.
void claqueRend(Voix& v, Commune&, float* m) {
    float s[BLOC] = {}; commun(v, s); for (int k = 0; k < BLOC; ++k) m[k] += .40f * std::tanh(s[k] / .40f);
    if (v.t > 1.6f) v.finie = true;
}
void poigneePrepare(Voix& v, Commune& a) {
    const float F = std::clamp(v.force, .15f, 2.f); auto& h = v.h; v.force = 1; const float lent = 1 / std::sqrt(F);
    charger(v.b, a.corps->levier, 8, h.autour(1, .02f), .5f, 5, 60); charger(v.b, a.corps->panneau, 6, h.autour(1, .03f), .8f, 2, 35); charger(v.b, a.corps->ressort, 5, h.autour(1, .03f), .12f, 3, 40);
    const float bas = h.dans(.16f, .24f) * lent, retour = bas + h.dans(.22f, .42f) * lent;
    contact(v, 0, .0024f, .12f * F, .05f * F, .02f, 500, 4000, .005f);              // la main s'y pose
    Grippe& g = v.g[0]; g.la = true; g.id = v.identite; g.t0 = .03f; g.dure = bas; g.v = .7f; g.rang = 95; g.irr = .5f; g.corps = .05f * F; g.clic = .035f * F; g.large = .0004f;   // le ressort se tend
    contact(v, bas, .0012f, .7f * F, .32f * F, .12f * F, 700, 7000, .004f); contact(v, bas + h.dans(.006f, .012f), .0009f, .3f * F, .18f * F, .06f * F, 1200, 9000, .003f);
    contact(v, retour, .0011f, .55f * F, .26f * F, .10f * F, 800, 8000, .004f); contact(v, retour + h.dans(.012f, .02f), .0012f, .2f * F, .09f * F, .03f * F, 900, 7000, .003f); contact(v, retour + h.dans(.035f, .05f), .0015f, .08f * F, .03f * F, .01f, 900, 6000, .003f);
}
void loquetPrepare(Voix& v, Commune& a) {
    const float F = std::clamp(v.force, .15f, 2.f); auto& h = v.h; v.force = 1;
    charger(v.b, a.corps->levier, 7, h.autour(1.3f, .03f), .45f, 6, 80); charger(v.b, a.corps->panneau, 7, h.autour(1, .03f), .8f, 2, 38);
    contact(v, 0, .0011f, .5f * F, .24f * F, .09f * F, 900, 8000, .003f); contact(v, h.dans(.028f, .05f), .0014f, .95f * F, .32f * F, .13f * F, 500, 6500, .005f); contact(v, h.dans(.058f, .075f), .001f, .16f * F, .09f * F, .03f * F, 1200, 9000, .003f);
}
// Une main, une épaule, le long d'un papier peint.
void murPrepare(Voix& v, Commune& a) {
    charger(v.b, a.corps->platre, 8, 1, .4f, 2, 40);
    for (int k = 0; k < 2; ++k) { Frottis& f = v.fr[k]; f.la = true; f.id = melange(v.identite + uint32_t(k)); f.f0 = f.f1 = k ? 2300 : 640; f.q = k ? .55f : .8f; f.relief = k ? .85f : .6f; f.corps = k ? 0 : .10f; }
    v.a[1] = v.h.dans(1.1f, 1.9f); v.a[2] = .4f;
}
void murRend(Voix& v, Commune&, float* m) {
    float vit = std::clamp(v.voulue, 0.f, 2.f) * (.7f + .3f * std::sin(v.t * 2.3f + v.a[1])); if (v.cle == 0) { const float u = v.t / v.a[1]; vit *= u < 1 ? std::sin(.5f * PI2 * u) : 0; if (u > 1.5f) v.finie = true; }
    if (v.lache) vit *= std::exp(-v.tl * 9);
    v.fr[0].amp = .05f * std::sqrt(vit) * (vit > .01f); v.fr[0].cadence = 34 * vit; v.fr[1].amp = .028f * vit; v.fr[1].cadence = 75 * vit; v.fr[1].f0 = v.fr[1].f1 = 1500 + 1100 * vit;
    if (vit > .15f && v.t > v.a[2]) { contact(v, v.t + .001f, .0018f, .12f * vit, .02f * vit, .012f, 800, 4500, .004f); v.a[2] = v.t + v.h.dans(.35f, 1.6f); }   // un joint, un ongle
    v.force = 1; commun(v, m);
}
// Une chaise qu'on tire : quatre pieds qui accrochent sur la lame, et tout le bois au-dessus.
void chaisePrepare(Voix& v, Commune& a) {
    charger(v.b, a.corps->pied, 8, v.h.autour(1, .03f), .8f, 2, 30); charger(v.b, a.corps->assise, 8, v.h.autour(1, .03f), 1, 1.8f, 26); v.b.mode(118, 26, .9f); v.b.mode(176, 30, .8f);
    const bool feutre = v.matiere == Tapis || v.matiere == Laine, dur = v.matiere == Carrelage;
    for (int k = 0; k < 2; ++k) { Grippe& g = v.g[k]; g.la = !feutre; g.id = melange(v.identite + 7u * uint32_t(k)); g.rang = (k ? 168 : 112) * (dur ? 1.9f : 1); g.irr = .6f; g.corps = k ? .24f : .34f; g.clic = dur ? .2f : .1f; g.large = dur ? .0002f : .0004f; g.v = 0; }
    Frottis& f = v.fr[0]; f.la = true; f.id = v.identite; f.f0 = f.f1 = feutre ? 420 : 900; f.relief = .6f; f.corps = .05f; f.amp = 0;
    v.a[1] = v.h.dans(.45f, .8f); v.a[3] = feutre;
}
void chaiseRend(Voix& v, Commune&, float* m) {
    const float F = std::clamp(v.voulue, 0.f, 1.8f); float vit = F;
    if (v.cle == 0) { const float u = v.t / v.a[1]; vit *= u < 1 ? std::pow(std::sin(.5f * PI2 * std::pow(u, .7f)), .7f) : 0; }
    if (v.lache) vit *= std::exp(-v.tl * 20);
    for (auto& g : v.g) g.v = vit; v.fr[0].amp = (v.a[3] > 0 ? .05f : .022f) * vit; v.fr[0].cadence = 50 * vit;
    if (!v.e[0] && (v.lache || (v.cle == 0 && v.t > v.a[1]))) { v.e[0] = 1; const float k = v.a[3] > 0 ? .3f : 1; contact(v, v.t + .004f, .004f, .7f * k * F, .06f * k, .05f * k, 200, 2600, .008f); contact(v, v.t + v.h.dans(.07f, .12f), .004f, .35f * k * F, .03f * k, .02f * k, 200, 2600, .008f); }   // elle retombe sur ses pieds
    v.force = 1; commun(v, m);
}
// La charpente se détend. Rare : une fois par appel ; tenue, au moins neuf secondes entre deux.
static void craque(Voix& v, float t, float F) {
    auto& h = v.h; const int n = 1 + int(h.u() * h.u() * 4);
    for (int i = 0; i < n; ++i) { const float k = F * (i ? h.dans(.15f, .6f) : 1); contact(v, t, h.dans(.0008f, .0022f), k, .14f * k, .05f * k, 500, 4500, .004f); t += h.dans(.03f, .22f); }
    if (h.u() < .4f) { Grippe& g = v.g[0]; g = {}; g.la = true; g.id = h.g; g.t0 = t; g.dure = h.dans(.5f, 1.5f); g.v = h.dans(.1f, .3f); g.rang = h.dans(60, 130); g.irr = .8f; g.corps = .22f * F; g.clic = .04f * F; g.large = .0004f; }
}
void boisPrepare(Voix& v, Commune& a) {
    charger(v.b, a.corps->poutre, 12, v.h.autour(1, .12f), 1, 1.7f, 18); charger(v.b, a.corps->planche[int(v.h.u() * 5.99f)], 8, v.h.autour(1, .06f), .6f, 2, 30);
    if (v.cle == 0) { const float F = std::clamp(v.force, .1f, 2.f); v.force = 1; craque(v, 0, F); } else v.a[0] = v.h.dans(2, 14);
}
void boisRend(Voix& v, Commune&, float* m) {
    v.force = 1;
    if (v.cle > 0 && !v.lache && v.t >= v.a[0]) { craque(v, v.t, std::clamp(v.voulue, .1f, 2.f) * v.h.dans(.35f, 1)); v.a[0] = v.t + 9 - 17 * std::log(std::max(v.h.u(), .02f)); }
    commun(v, m);
}
void papierPrepare(Voix& v, Commune&) {
    const float F = std::clamp(v.force, .15f, 2.f); auto& h = v.h; v.force = 1; float t = 0;
    for (int k = 0; k < 2; ++k) {                                                   // on la prend, puis on la tourne
        Foule& f = v.fo[k]; f.la = true; f.t0 = t; f.dure = h.dans(.18f, .42f); f.cadence = h.dans(140, 300) * F; f.f0 = 1600; f.f1 = 9500; f.tombe = .0009f; f.amp = .15f * F; f.rares = 4;
        Frottis& r = v.fr[k]; r.la = true; r.id = h.g; r.t0 = t + .02f; r.dure = f.dure * h.dans(.7f, 1); r.amp = .016f * F; r.f0 = h.dans(1500, 2300); r.f1 = h.dans(2600, 4200); r.q = .5f; r.relief = .9f; r.cadence = h.dans(35, 80); r.monte = .4f;
        t += f.dure + h.dans(.08f, .3f);
    }
    v.b.mode(h.dans(260, 330), 90, .5f); v.b.mode(h.dans(540, 700), 130, .4f); contact(v, t - .06f, .004f, .05f * F, .02f * F, .03f * F, 300, 2500, .02f);
}
void clePrepare(Voix& v, Commune& a) {
    const float F = std::clamp(v.force, .15f, 2.f); auto& h = v.h; v.force = 1; const bool serrure = v.matiere == Serrure;
    for (int k = 0; k < 3; ++k) charger(v.b, a.corps->cle[k], serrure ? 4 : 6, h.autour(1, .015f), serrure ? .35f : .6f, serrure ? 6 : 2, serrure ? 50 : 14);
    if (serrure) {
        charger(v.b, a.corps->panneau, 6, 1, .8f, 2, 38); Grippe& g = v.g[0]; g.la = true; g.id = v.identite; g.dure = .22f; g.v = .6f; g.rang = 70; g.irr = .6f; g.corps = .1f * F; g.clic = .07f * F; g.large = .0002f;   // les dents passent les goupilles
        float t = .45f; for (int k = 0; k < 2; ++k) { contact(v, t, .0014f, .9f * F, .3f * F, .1f * F, 500, 6000, .005f); contact(v, t + h.dans(.03f, .06f), .001f, .3f * F, .14f * F, .04f * F, 900, 8000, .003f); t += h.dans(.34f, .5f); }
    } else { float t = 0; const int n = 5 + int(h.u() * 5); for (int i = 0; i < n; ++i) { const float k = F * h.dans(.2f, 1) * std::exp(-.12f * float(i)); contact(v, t, h.dans(.00012f, .0004f), .32f * k, .10f * k, .03f * k, 2500, 13000, .0015f); t += h.dans(.012f, .11f); } }
}
void verrePrepare(Voix& v, Commune&) {
    const float F = std::clamp(v.force, .1f, 2.f); auto& h = v.h; v.force = 1; const float f = 1380 + 900 * alea(v.identite);
    static constexpr float R[5] = {1, 2.32f, 4.25f, 6.63f, 9.38f};                   // un bord de verre qui ploie, mesures publiées sur les verres à pied
    for (int k = 0; k < 5; ++k) { v.b.mode(f * R[k] * h.autour(1, .002f), 5 + 5 * float(k), .5f / (1 + .6f * float(k))); v.b.mode(f * R[k] * 1.0045f, 6 + 5 * float(k), .3f / (1 + .6f * float(k))); }
    const float g = f * 1.19f; for (int k = 0; k < 4; ++k) v.b.mode(g * R[k], 8 + 7 * float(k), .24f / (1 + .6f * float(k)));   // son voisin
    float t = 0, e = h.dans(.04f, .09f); const int n = 2 + int(h.u() * 5); for (int i = 0; i < n; ++i) { contact(v, t, h.dans(.00015f, .0004f), .4f * F * std::pow(.62f, float(i)), .03f * F * std::pow(.6f, float(i)), .012f * F, 3000, 12000, .001f); t += e; e *= h.dans(.6f, .85f); }
}
}  // namespace sm::scene
