// Marcher : la personne, ce qui rôde, et ce qui marche au-dessus. Un pas est une suite : talon, déroulé, pointe, sortie ; chaque temps change à chaque fois.
#include "SceneCommun.hpp"
namespace sm::scene {
static Mat sol(Mat m) { return m <= Gravier ? m : Parquet; }

// Ce que le sol répond, sans les contacts : les lames changent d'un pas à l'autre, le plancher dessous reste le même.
static void plancher(Voix& v, Commune& a, Mat m, float gain) {
    const auto& B = *a.corps; auto& h = v.h;
    switch (m) {
    case Parquet: {
        a.planche = (a.planche + 1 + int(h.u() * 4.99f)) % 6;                       // jamais deux fois de suite la même lame
        charger(v.b, B.planche[a.planche], 14, h.autour(1, .05f), .75f * gain, h.dans(1.6f, 2.8f), 26);
        v.b.mode(h.autour(74, .06f), 24, .42f * gain); v.b.mode(h.autour(121, .07f), 30, .45f * gain); v.b.mode(h.autour(187, .08f), 38, .45f * gain); break;
    }
    case Tapis: v.b.mode(h.autour(68, .06f), 34, 1.1f * gain); v.b.mode(h.autour(112, .08f), 44, .8f * gain); v.b.mode(h.autour(176, .1f), 62, .35f * gain); break;
    case Carrelage:
        charger(v.b, B.dalle, 10, h.autour(1, .07f), .55f * gain, 9, 130);              // scellée : elle claque sans tinter
        v.b.mode(h.autour(142, .08f), 70, .5f * gain); v.b.mode(h.autour(310, .1f), 95, .45f * gain); break;
    case Terre: v.b.mode(h.autour(66, .1f), 60, 1.1f * gain); v.b.mode(h.autour(105, .12f), 78, .6f * gain); break;
    default: v.b.mode(h.autour(82, .1f), 75, .7f * gain); v.b.mode(h.autour(150, .12f), 95, .4f * gain); break;
    }
}

void pasPrepare(Voix& v, Commune& a) {
    auto& h = v.h; const Mat m = v.matiere = sol(v.matiere);
    const float F = std::clamp(v.force, .12f, 2.2f), leger = std::min(1.f, F), roule = h.autour(entre(.17f, .075f, std::min(F / 2, 1.f)), .16f);  // plus on va vite, plus la pointe suit de près le talon
    const float n = std::pow(F, 1.25f) * h.autour(1, .16f), dur = std::pow(F, -.3f);
    const bool pointe = F < .42f || h.u() < .06f;                                   // accroupi, on pose la pointe d'abord
    if (!v.fantome) { const double e = a.t - a.dernierPas; if (e > .22 && e < 1.4) a.cadence += .4f * (float(e) - a.cadence); a.dernierPas = a.t; a.solDuPas = m; a.forceDuPas = F; }
    v.force = 1;
    plancher(v, a, m, 1);
    auto poser = [&](float t, float k, float d, float corps, float clic, float bruit, float bas, float haut, float tombe) {
        Coup c; c.t = t; c.d = d * dur; c.corps = corps * k * n; c.clic = clic * k * n / dur; c.bruit = bruit * k * n; c.bas = bas; c.haut = std::min(haut / dur, 14000.f); c.monte = .0006f; c.tombe = tombe; c.ou = h.dans(.08f, .92f); v.coup(c);
    };
    const float t1 = pointe ? 0 : roule, k1 = pointe ? .75f : h.dans(.3f, .62f);
    Frottis r; r.la = true; r.id = melange(v.graine + 3); r.t0 = pointe ? .02f : .012f; r.dure = roule * h.dans(1.3f, 1.9f); r.monte = .35f;
    Frottis s = r; s.id = melange(v.graine + 5); s.t0 = roule + h.dans(.13f, .2f) * dur; s.dure = h.dans(.05f, .12f); s.monte = .5f;   // la semelle qui quitte le sol
    switch (m) {
    case Parquet:
        if (!pointe) { poser(0, 1, h.dans(.0028f, .0046f), 1, .28f, .26f, 350, 4600, .007f); if (h.u() < .7f) poser(h.dans(.004f, .011f), h.dans(.15f, .4f), .0021f, .7f, .26f, .13f, 700, 5600, .004f); }
        poser(t1, k1, h.dans(.004f, .007f), .9f, .15f, .22f, 280, 3600, .010f);
        r.amp = .010f * n; r.f0 = 420; r.f1 = 900; r.corps = .02f; s.amp = .008f * n; s.f0 = 1500; s.f1 = 2300;
        if (h.u() < .16f) poser(h.dans(.012f, .03f), h.dans(.2f, .45f), .0016f, .8f, .05f, .03f, 500, 4200, .005f);                 // une lame décollée retombe
        if (h.u() < .17f + .1f * leger) {                                                                                          // une lame qui frotte sa voisine sous la charge, toujours brève
            Grippe& g = v.g[0]; g.la = true; g.id = melange(v.graine + 9); g.t0 = h.dans(.03f, .12f); g.dure = h.dans(.09f, .3f); g.v = h.dans(.25f, .9f); g.rang = h.dans(130, 420); g.irr = .45f; g.corps = .10f * n * h.dans(.3f, 1); g.clic = .07f * n; g.large = h.dans(.0004f, .0009f);
        }
        break;
    case Tapis:
        if (!pointe) poser(0, 1, h.dans(.011f, .017f), 1, .05f, .05f, 90, 620, .020f);
        poser(t1, k1, h.dans(.013f, .02f), .8f, .03f, .05f, 100, 700, .026f);
        r.amp = .008f * n; r.f0 = 900; r.f1 = 1500; r.q = .5f; s.amp = .007f * n; s.f0 = 1300; s.f1 = 2100; s.dure *= 1.5f; break;
    case Carrelage:
        if (!pointe) { poser(0, 1, h.dans(.0011f, .0019f), .9f, .50f, .30f, 700, 7000, .005f); poser(h.dans(.003f, .008f), h.dans(.2f, .5f), .0011f, .6f, .36f, .20f, 900, 9000, .003f); }
        poser(t1, k1, h.dans(.0016f, .003f), .8f, .28f, .24f, 600, 6000, .006f);
        r.amp = .012f * n; r.f0 = 1100; r.f1 = 1900; s.amp = .012f * n; s.f0 = 2300; s.f1 = 3200;
        if (h.u() < .3f) { Foule& f = v.fo[0]; f.la = true; f.t0 = .01f; f.dure = roule * 1.5f; f.cadence = 60; f.f0 = 2500; f.f1 = 9000; f.tombe = .0012f; f.amp = .06f * n; f.rares = 4; }   // un grain de sable sous la semelle
        break;
    case Terre: case Gravier: {
        const bool g = m == Gravier;
        if (!pointe) poser(0, 1, g ? .008f : .013f, 1, .05f, g ? .11f : .10f, 120, g ? 2600 : 900, g ? .018f : .024f);
        poser(t1, k1, g ? .009f : .014f, .8f, .03f, g ? .09f : .08f, 140, g ? 2800 : 1000, g ? .022f : .028f);
        Foule& f = v.fo[0]; f.la = true; f.t0 = .002f; f.dure = roule * h.dans(1.5f, 2.1f); f.cadence = (g ? 900.f : 260.f) * h.dans(.7f, 1.3f) * std::sqrt(F); f.f0 = g ? 1300 : 700; f.f1 = g ? 7500 : 3400; f.tombe = g ? .0016f : .0012f; f.amp = (g ? .24f : .06f) * n; f.rares = 2.6f;
        Foule& q = v.fo[1]; q = f; q.t0 = s.t0; q.dure = h.dans(.07f, .15f); q.cadence *= .5f; q.amp *= .6f;                             // le pied pivote et pousse : d'autres grains roulent
        r.amp = (g ? .02f : .012f) * n; r.f0 = g ? 1400 : 500; r.f1 = g ? 2200 : 800; s.amp = .5f * r.amp; s.f0 = s.f1 = r.f1; break;
    }
    default: break;
    }
    v.fr[0] = r; v.fr[1] = s;
    Frottis& w = v.fr[2]; w.la = true; w.id = melange(v.graine + 13); w.t0 = std::max(0.f, roule - .05f); w.dure = h.dans(.18f, .32f); w.amp = .0035f * h.dans(.4f, 1.3f) * std::sqrt(F); w.f0 = 1700; w.f1 = 2900; w.q = .5f; w.relief = .7f; w.cadence = 28;  // ce qu'on porte suit la jambe
}

// Ce qui rôde ne pose pas le talon : la plante, puis trois os secs, puis l'autre jambe qu'on tire. Enfin plus rien, trop longtemps.
static void poser(Voix& v, float t, float F, Mat m) {
    auto& h = v.h; const bool mou = m == Tapis || m == Terre;
    const float n = std::pow(F, .9f) * h.autour(1, .12f);
    Coup c; c.t = t; c.d = mou ? .02f : h.dans(.009f, .013f); c.corps = 1.25f * n; c.clic = .05f * n; c.bruit = .055f * n; c.bas = 90; c.haut = mou ? 420 : 900; c.monte = .003f; c.tombe = .03f; c.ou = h.dans(.2f, .8f); v.coup(c);
    Coup p = c; p.t = t + h.dans(.05f, .085f); p.d *= 1.5f; p.corps = .7f * n; p.clic = 0; p.bruit = 0; v.coup(p);                       // le poids arrive après le pied
    for (int i = 0; i < 3; ++i) { Coup o; o.t = t + .012f + .023f * float(i) + h.dans(0, .012f); o.d = mou ? .003f : h.dans(.0007f, .0013f); o.corps = (mou ? .02f : .10f) * n * h.dans(.4f, 1); o.clic = (mou ? .012f : .07f) * n * h.dans(.4f, 1); o.bruit = (mou ? .012f : .075f) * n; o.bas = 2200; o.haut = 9500; o.tombe = .003f; o.ou = h.u(); v.coup(o); }
}
static void trainer(Voix& v, int k, float t, float dure, float F, Mat m) {
    auto& h = v.h; const bool mou = m == Tapis || m == Terre; const float n = std::pow(F, .7f);
    Frottis& f = v.fr[k]; f = {}; f.la = true; f.id = melange(v.h.g); f.t0 = t; f.dure = dure; f.amp = (mou ? .035f : .05f) * n * h.dans(.75f, 1.2f); f.f0 = mou ? 380 : 620; f.f1 = mou ? 520 : 980; f.q = .8f; f.relief = .75f; f.cadence = h.dans(17, 27); f.monte = .5f; f.corps = mou ? .01f : .05f;
    Grippe& g = v.g[k & 1]; g = {}; g.la = !mou; g.id = melange(v.h.g + 1); g.t0 = t + .1f * dure; g.dure = .85f * dure; g.v = h.dans(.3f, .55f); g.rang = h.dans(60, 105); g.irr = .8f; g.corps = .11f * n; g.clic = .05f * n; g.large = .0011f;
    Frottis& e = v.fr[2]; e = f; e.id = melange(v.h.g + 2); e.f0 = 3300; e.f1 = 4700; e.q = .6f; e.amp = .034f * n; e.relief = .85f; e.cadence = 41; e.corps = 0;   // l'ongle et l'étoffe : ce qui dit de quel côté elle est
    Coup c; c.t = t + dure; c.d = .012f; c.corps = .28f * n * h.dans(.5f, 1); c.bruit = .014f * n; c.bas = 120; c.haut = 1100; c.tombe = .018f; c.ou = h.u(); v.coup(c);   // elle s'arrête contre l'autre pied
}
void rodeurPrepare(Voix& v, Commune& a) {
    v.matiere = sol(v.matiere); plancher(v, a, v.matiere, 1); for (int k = 0; k < v.b.n; ++k) if (v.b.f[k] > 700) v.b.po[k] *= .4f;
    v.b.mode(47, 13, .8f);                                                          // le poids de quelque chose de grand
    if (v.cle > 0) { v.a[0] = 0; v.e[0] = 0; v.e[1] = 3 + int(v.h.u() * 3); return; }
    // Un appel par pas : le frottement tient dans le temps qu'il lui reste avant le pas suivant.
    const float F = std::clamp(v.force, .15f, 2.f), intervalle = v.a[1] > 0 ? std::clamp(v.a[1], .28f, 2.2f) : 1.3f; v.force = 1;
    const bool traque = intervalle < .75f; const float attend = traque ? .32f * intervalle : v.h.u() < .2f ? v.h.dans(.75f, 1.05f) : v.h.dans(.38f, .55f);
    poser(v, 0, F, v.matiere); trainer(v, 0, attend, traque ? .4f * intervalle : v.h.dans(.42f, .72f), F, v.matiere);
}
void rodeurRend(Voix& v, Commune&, float* m) {
    v.force = 1;
    if (v.cle > 0 && !v.lache && v.t + BLOC * DT >= v.a[0]) {
        const float F = std::clamp(v.voulue, .15f, 2.f), vite = doux(1.05f, 1.7f, F); auto& h = v.h; const float t = v.a[0];
        poser(v, t, F, v.matiere);
        const float attend = entre(h.dans(.42f, .6f), .14f, vite), dure = entre(h.dans(.45f, .75f), .17f, vite);
        trainer(v, v.e[0] & 1, t + attend, dure, F, v.matiere);
        float vide = entre(h.dans(.7f, 1.25f), .1f, vite);
        if (vite < .5f && --v.e[1] <= 0) { vide = h.dans(3.1f, 5.2f); v.e[1] = 3 + int(h.u() * 4); }   // l'attente trop longue : elle écoute
        v.a[0] = t + attend + dure + vide; ++v.e[0];
    }
    commun(v, m);
}
// À travers un plafond il ne reste que le poids, le plâtre, et parfois une solive.
static void auDessus(Voix& v, float t, float F) {
    auto& h = v.h; const float n = F * h.autour(1, .15f);
    Coup c; c.t = t; c.d = h.dans(.012f, .018f); c.corps = 1.2f * n; c.bruit = .035f * n; c.bas = 70; c.haut = 380; c.monte = .004f; c.tombe = .045f; c.ou = h.u(); v.coup(c);
    c.t += h.dans(.09f, .14f); c.corps *= .5f; c.bruit *= .5f; v.coup(c);
    Foule& q = v.fo[v.e[7]++ & 1]; q = {}; q.la = true; q.t0 = t + .015f; q.dure = h.dans(.25f, .6f); q.cadence = 70; q.f0 = 2600; q.f1 = 9500; q.tombe = .0011f; q.amp = .36f * n; q.rares = 3;   // la poussière du plafond retombe
    for (int i = 0; i < 2; ++i) { Coup o; o.t = t + h.dans(.01f, .16f); o.d = h.dans(.0006f, .0012f); o.corps = .10f * n; o.clic = .16f * n; o.bruit = .28f * n; o.bas = 2800; o.haut = 10000; o.tombe = .003f; o.ou = h.u(); v.coup(o); }   // le plâtre travaille
    if (h.u() < .35f) { Coup p; p.t = t + h.dans(.05f, .3f); p.d = .0012f; p.bruit = .10f * n; p.bas = 3000; p.haut = 9000; p.tombe = .02f; p.monte = .006f; v.coup(p); }   // une pincée de plâtre
    Frottis& f = v.fr[int(h.u() * 2.99f)]; f = {}; f.la = true; f.id = h.g; f.t0 = t + h.dans(.4f, .62f); f.dure = h.dans(.4f, .7f); f.amp = .05f * n; f.f0 = 170; f.f1 = 260; f.q = .9f; f.relief = .8f; f.cadence = 19; f.monte = .5f; f.corps = .05f;
    if (h.u() < .3f) { Grippe& g = v.g[0]; g = {}; g.la = true; g.id = h.g; g.t0 = t + .06f; g.dure = h.dans(.25f, .6f); g.v = .3f; g.rang = 90; g.irr = .7f; g.corps = .12f * n; g.large = .0016f; }
}
void dessusPrepare(Voix& v, Commune& a) {
    charger(v.b, a.corps->poutre, 10, v.h.autour(1, .04f), .6f, 2, 16); v.b.mode(58, 14, 1); v.b.mode(96, 18, .9f); v.b.mode(143, 22, .8f); v.b.mode(214, 30, .5f);
    if (v.cle > 0) { v.e[1] = 2 + int(v.h.u() * 3); return; }
    const float F = std::clamp(v.force, .15f, 2.f); v.force = 1; auDessus(v, 0, F);
}
void dessusRend(Voix& v, Commune&, float* m) {
    v.force = 1;
    if (v.cle > 0 && !v.lache && v.t + BLOC * DT >= v.a[0]) { auDessus(v, v.a[0], std::clamp(v.voulue, .15f, 2.f)); const bool ecoute = --v.e[1] <= 0; if (ecoute) v.e[1] = 2 + int(v.h.u() * 4); v.a[0] += ecoute ? v.h.dans(3.4f, 6) : v.h.dans(1.5f, 2.3f); }
    commun(v, m);
}
}  // namespace sm::scene
