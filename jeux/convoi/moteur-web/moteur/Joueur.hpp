#pragma once
// Le joueur à pied : ce que ses mains demandent, son regard, son souffle, et comment son œil et son arme bougent. Aucune image ici.
// Son corps est `ep::Marcheur`, ses armes `ep::Arsenal` ; il ne tire pas lui-même.
#include "Arsenal.hpp"
#include "Episode.hpp"
#include "Marcheur.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

struct Joueur {
    using V3 = sm::V3; using Tenue = ep::Tenue;
    static constexpr float MIN = 4, MAX = 16;             // grossissement de la lunette
    static constexpr float CHAMP = 1.92f, ARME = 2.15f;   // focale de l'œil nu : 55 degrés de haut ; l'arme se dessine comme à 50
    static constexpr float JUMELLES = 7;                  // fois
    static constexpr float MAIN = 1.7f;                   // à l'œil nu, une main qui tourne la tête plutôt qu'elle ne vise
    static constexpr float ALLONGE = .32f;                // s : C tenu, il s'allonge

    // Ce que ses mains demandent.
    float avant = 0, cote = 0; bool veutCourir = false, veutViser = false, veutTirer = false, jumelles = false;
    Tenue veut = Tenue::Debout;
    std::optional<ep::Marcheur> corps; std::optional<ep::Arsenal> armes;
    const ep::Tableau* t = nullptr;                       // souffle, soin : l'épisode les tient
    bool mort = false;

    float lacet = 0, tangage = 0;                         // rad ; lacet 0 : vers -Z, positif à droite
    float voulu = 6, grossi = 6;
    float reglage = 0, derive = 0;                        // m ajoutés à la distance visée ; molette de côté, milliradians vers la droite
    void reglerLunette(int hauteur, int cote) {
        reglage = std::clamp(reglage + 25 * float(hauteur), -300.f, 600.f);
        derive = std::clamp(derive + .1f * float(cote), -10.f, 10.f);
        if (std::abs(derive) < .05f) derive = 0;
    }
    float ampleur = .3f;                                  // de la respiration, milliradians
    bool aBout = false, tient = false;                    // tient : l'air est vraiment retenu
    float sursautH = 0, sursautHv = 0, sursautC = 0, sursautCv = 0;  // milliradians : une balle le frôle ou le touche
    // Son pas et son arme : tout ce qui suit ne fait que se voir.
    float pas = 0, allant = 0, course = 0;                // phase du pas, rad ; 0 à 1 ; 0 à 1
    float plonge = 0, plongeV = 0;                        // m, l'œil au bout d'un saut
    float traineC = 0, traineH = 0, tourneC = 0, tourneH = 0;  // rad : l'arme suit le regard avec un peu de retard
    float choc = 0, baisse = 0, loin = 0, mur = 0, tombe = 0;  // le coup dans l'épaule ; l'arme baissée : ses mains sont prises ; les jumelles devant les yeux ; un mur devant le canon ; il est à terre
    double horloge = 0, marche = 0;

    static float adoucir(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
    const ep::Arme& arme() const { return armes->arme(); }
    bool aLunette() const { return arme().objet == "fusil-sniper"; }
    float visee() const { return adoucir(armes->visee()); }
    bool dansLeVerre() const { return aLunette() && armes->visee() > .94f && loin < .1f && !mort; }
    bool regardeLoin() const { return loin > .9f; }
    bool prises() const { return jumelles || (t && t->soin > 0) || corps->grimpe() > 0 || mort; }  // ses mains font autre chose

    // La main : le même geste déplace l'image d'autant, quel que soit le grossissement.
    void tourner(float dx, float dy) {  // en hauteurs d'image
        if (mort) return;
        const float parHauteur = 2 / focale() * (dansLeVerre() || regardeLoin() ? 1 : MAIN + (1 - MAIN) * visee());
        lacet = std::remainder(lacet + dx * parHauteur, 2 * float(M_PI)); tangage = std::clamp(tangage - dy * parHauteur, -1.48f, 1.48f);
        tourneC += dx * parHauteur; tourneH -= dy * parHauteur;
    }
    float focale() const {
        if (dansLeVerre()) return grossi * .93f / std::tan(10.75f * float(M_PI) / 180);
        const float k = visee(), vise = aLunette() ? 1.6f : arme().grossit;
        return CHAMP * (1 - .06f * course) * (1 + (vise - 1) * k) * std::pow(JUMELLES, adoucir(loin));
    }
    // C : un appui change de hauteur, tenu il s'allonge. `fini` : la touche est relâchée, ou tenue assez longtemps.
    void baisser() { if (veut == Tenue::Debout) veut = Tenue::Accroupi; else if (veut == Tenue::Couche) veut = Tenue::Accroupi; else veut = Tenue::Debout; }
    void allonger() { veut = Tenue::Couche; }
    void sauter() { if (veut != Tenue::Debout) veut = Tenue::Debout; else corps->sauter(); }

    void avancer(float dt) {
        horloge += dt;
        auto aller = [&](float& x, bool oui, float duree) { x = std::clamp(x + (oui ? dt : -dt) / duree, 0.f, 1.f); };
        auto ressort = [&](float& x, float& v, float raide, float frein) { for (int i = 0; i < 4; ++i) { const float h = dt / 4; v += (-raide * x - frein * v) * h; x += v * h; } };
        const bool vise = veutViser && !prises(), court = veutCourir && avant > 0 && !vise && !veutTirer && !mort && !jumelles;
        if (court && veut == Tenue::Accroupi && corps->tenue() == Tenue::Accroupi && !corps->glissade() && corps->auSol()) veut = Tenue::Debout;  // il se relève pour courir
        ep::Elan e; if (!mort) { e.avant = avant; e.cote = cote; } e.lacet = lacet; e.tenue = mort ? Tenue::Couche : veut; e.court = court; e.vise = vise || jumelles;
        const double avantPas = corps->chemin(); corps->vouloir(e); corps->avancer(dt);
        const auto v = corps->vitesse(); const float allure = std::hypot(v[0], v[2]), fait = float(corps->chemin() - avantPas);
        const float but = corps->auSol() && !corps->glissade() ? std::min(1.f, allure / 4.2f) : 0; allant += (but - allant) * (1 - std::exp(-dt * 9)); aller(course, corps->court(), .16f);
        pas += float(M_PI) * fait / (corps->tenue() == Tenue::Debout ? .85f + .16f * allure : .75f);
        if (const float c = corps->chute(); c > 1.5f) plongeV -= .16f * std::min(c, 9.f);
        ressort(plonge, plongeV, 170, 17);
        if (corps->heurt() > 1) sursautHv += 400, sursautCv += 500;

        aller(loin, jumelles && !mort, .28f); aller(baisse, prises(), .22f); aller(tombe, mort, .9f);
        armes->viser(vise); armes->gachette(veutTirer && !prises());
        grossi += (voulu - grossi) * (1 - std::exp(-dt * 14)); choc *= std::exp(-dt * 13);
        ressort(sursautH, sursautHv, 190, 21); ressort(sursautC, sursautCv, 190, 21);
        for (auto [x, d] : {std::pair{&traineC, &tourneC}, {&traineH, &tourneH}}) { const float vite = std::clamp(*d / std::max(dt, 1e-3f), -6.f, 6.f); *x += (vite * .012f - *x) * (1 - std::exp(-dt * 12)); *d = 0; }
        // Le souffle : retenu, l'image se calme ; à bout, elle bouge plus qu'avant et il faut attendre pour recommencer.
        const float s = t ? t->souffle : 1; tient = veutCourir && !aBout && dansLeVerre();
        if (s <= .02f) aBout = true; else if (s > .35f) aBout = false;
        const float pose = corps->tenue() == Tenue::Couche ? .55f : corps->tenue() == Tenue::Accroupi ? .8f : 1.15f, but2 = (tient ? .045f : aBout ? 1.05f : .34f + .5f * (1 - s)) * pose + 1.6f * allant;
        ampleur += (but2 - ampleur) * (1 - std::exp(-dt * (tient ? 5 : 2.2f)));
    }

    ep::Posture posture() const { const auto v = corps->vitesse(); return {corps->tenue(), std::hypot(v[0], v[2]), !corps->auSol(), corps->court() || corps->grimpe() > 0 || prises()}; }
    ep::Presence presence() const { ep::Presence p; p.pieds = corps->pieds(); p.vitesse = corps->vitesse(); p.tenue = corps->tenue(); corps->corps(p.oeil, p.bas); p.oeil = corps->oeil(); p.regard = vers(lacet, tangage); return p; }

    V3 oeil() const {
        V3 o = corps->oeil(); const float calme = 1 - .85f * visee(), k = allant * calme, cc = std::cos(lacet), ss = std::sin(lacet);
        const float bas = (.011f + .02f * course) * k * (std::cos(2 * pas) - 1) * .5f, lat = (.007f + .009f * course) * k * std::sin(pas);
        o[0] += cc * lat; o[2] += ss * lat; o[1] += bas + std::clamp(plonge, -.34f, .06f);
        if (tombe > 0) { const V3 p = corps->pieds(); o[1] += (p[1] + .22f - o[1]) * adoucir(tombe); }
        return o;
    }
    static V3 vers(float l, float t) { return {std::sin(l) * std::cos(t), std::sin(t), -std::cos(l) * std::cos(t)}; }
    // La main qui ouvre la culasse bouscule un peu l'image, deux fois.
    float bouscule() const { if (!aLunette() || armes->geste() != ep::Arsenal::Geste::Attend) return 0; const float p = armes->part(); return 1.6f * (std::exp(-std::pow((p - .38f) / .07f, 2.f)) - std::exp(-std::pow((p - .72f) / .07f, 2.f))); }
    V3 regard(float tremblX = 0, float tremblY = 0) const {  // milliradians
        const float b = bouscule();
        return vers(lacet + (tremblX + sursautC + armes->reculC() + b) * .001f, std::clamp(tangage + (tremblY + sursautH + armes->reculH() - b * .7f) * .001f, -1.5f, 1.5f));
    }
    void coup() { choc = 1; }
};
