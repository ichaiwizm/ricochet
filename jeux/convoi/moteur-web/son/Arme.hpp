#pragma once
// La voix d'une arme, inclus par Son.cpp : ce qui reste de pression quand la balle sort du canon fait le souffle, le canon qui se vide souffle après lui,
// puis la culasse va et vient, et l'étui tombe. Sans arme dans la scène, seule la munition parle, tirée du canon qu'elle a d'ordinaire.
namespace sm {
namespace {
struct Canon { float ame, longueur, usuelle, reste, vide; bool fusil, roquette, grenaille, poing; };  // m ; Pa à la bouche ; s pour se vider
Canon canon(const Bruit& b) {
    Canon c{}; c.roquette = b.calibre > .03f; c.grenaille = !c.roquette && b.masse < .005f && b.calibre > .007f; c.ame = c.grenaille ? .0185f : b.calibre;
    float E = .5f * b.masse * b.vitesse * b.vitesse * (c.grenaille ? 9 : 1);
    c.poing = !c.grenaille && !c.roquette && b.calibre > .008f && b.vitesse < 600; c.fusil = !c.poing && !c.grenaille && !c.roquette && b.vitesse > 600;
    c.usuelle = c.roquette ? 1.f : c.poing ? .12f : c.grenaille ? .5f : .58f; c.longueur = b.arme.canon > 0 ? b.arme.canon : c.usuelle;
    // La poudre donne un tiers de sa chaleur à la balle ; un quart se perd dans l'acier ; le reste est encore là quand elle sort.
    auto pression = [&](float L) { float poudre = E / 1.2e6f, S = .785f * c.ame * c.ame; return .25f * std::max(poudre * 3e6f - 1.1f * E, 1.f) / (S * L + poudre / 900); };
    c.reste = pression(c.longueur) / pression(c.usuelle); c.vide = c.roquette ? .025f : 2.2f * c.longueur / 900;
    return c;
}
}  // namespace

void Son::arme(const Simulation& s, const Bruit& b, const Oreille& o) {
    const Canon k = canon(b);
    const float c = vitesseDuSon(air_.celsius), r = std::max(ecart(b.p, o.p), .15f), g = 9.81f;
    const uint32_t h = melange(uint32_t(b.t * 48000));
    auto sur = [&](float x) { return V3{b.p[0] + b.d[0] * x, b.p[1] + b.d[1] * x, b.p[2] + b.d[2] * x}; };
    // Le souffle part vers l'avant : quatre fois moins fort derrière le tireur (Maher et Routh, 3 m, 0 à 180°). Un tube ouvert des deux bouts souffle autant derrière.
    auto pression = [&](V3 p, V3 q, float x) {
        float l = std::max(ecart(p, q), .05f), a = 0; x = std::max(x, .8f);  // la bouche du canon n'est jamais collée à l'oreille
        for (int i = 0; i < 3; ++i) a += b.d[i] * (q[i] - p[i]) / l;
        return b.pression * std::sqrt(k.reste) * std::pow(3 / x, 1.1f) * std::pow(10.f, k.roquette ? -.2f * (1 - std::fabs(a)) : -.3f * (1 - a));
    };
    const float duree = b.duree * std::pow(k.reste, .15f);
    detonation(s, b.p, b.t, o, pression, duree);
    const Obstacle ob = s.obstacle(b.p, o.p); const double t = arrivee(b.t, b.p, o.p);
    const float P = pression(b.p, o.p, r) * masque(ob, 500, c), haut = coupure(ob, r, c);
    // Les gaz qui suivent rattrapent l'air et le poussent une deuxième fois, à peine plus mollement : trois grammes de poudre ne déplacent pas plus de vingt
    // grammes d'air. Étirée, cette poussée en remuait davantage que le coup lui-même, et tout le grave en trop venait d'elle.
    souffle(b.p, t + 1.9 * duree + .3 * k.vide, P * (k.grenaille ? .30f : k.fusil ? .24f : .16f), r, duree * 1.4f, std::min(haut, 5000.f));
    // Le canon se vide : un jet, très large bande, d'autant plus clair que l'âme est étroite.
    bruine(b.p, t + .1 * duree, P * (k.roquette ? .55f : .22f), r, k.roquette ? 50 : 500, std::clamp(90.f / k.ame, 2500.f, 14000.f), k.roquette ? .003f : 1.2e-4f, k.vide * 1.6f, h | 1, ob);
    // Et la colonne de gaz qui reste dedans sonne : bouchée d'un côté dans un fusil, ouverte aux deux bouts dans un tube.
    {
        Voix v; v.t = t + k.vide; v.p = b.p; v.r = r; const float cg = k.roquette ? 520 : 600, L = k.longueur + .6f * k.ame;
        for (int i = 0; i < 5; ++i) { float f = k.roquette ? cg * float(i + 1) / (2 * L) : cg * float(2 * i + 1) / (4 * L); if (f > haut || f > 6000) break; v.f[v.n] = f; v.am[v.n] = 45 + .05f * f + 2e4f * k.ame * k.ame * 10; v.re[v.n] = P * .055f * std::min(k.ame / .0185f, 2.f) / (1 + .5f * float(i)); v.im[v.n] = 0; v.niveau += v.re[v.n++]; }
        if (v.n && v.niveau > SEUIL) deposer(v);
    }
    if (k.roquette) {  // elle file : l'air siffle sur ses ailettes
        for (int i = 1; i < 12; ++i) { V3 p = sur(b.vitesse * .06f * float(i)); float x = std::max(ecart(p, o.p), .5f); double q = b.t + .06 * i; if (p[1] < 0 || (size_t(b.nombre) < s.tirs().size() && q > s.tirs()[size_t(b.nombre)].fin)) break;
            bruine(p, arrivee(q, p, o.p), 1.4f / x * std::exp(-.12f * float(i)), x, 350, 3500, .03f, .05f, h + uint32_t(i) * 77, {}); }
        return;
    }

    // Le mécanisme. Les pièces d'acier vont et viennent sur la longueur d'une cartouche, à la vitesse que le recul ou la main leur donne.
    const bool main = b.arme.canon > 0 ? b.arme.main : k.grenaille || (k.fusil && b.calibre > .007f && b.masse > .0105f), carabine = main && !k.grenaille;
    if (b.calibre < .0065f) return;  // une petite carabine : rien ne bouge
    const float masse = b.arme.culasse > 0 ? b.arme.culasse * (main ? 1.4f : 1.8f) : k.poing ? .28f : k.grenaille ? .4f : .35f, course = k.poing ? .045f : k.grenaille ? .085f : .105f;
    const V3 la = sur(-k.longueur - (k.poing ? 0 : .06f)); const Vibrant sol = [&] { Vibrant v; auto& m = s.leSol(); v.densite = m.densite; v.module = v.rigidite = m.rigidite; v.perte = m.perte; v.resistance = m.resistance; return v; }();
    auto acier = [&](V3 taille, float m, float tenue, int cle) { Vibrant v; v.cle = cle; v.densite = 7850; v.module = v.rigidite = 2e11f; v.perte = .012f; v.resistance = 1.2e9f; v.taille = taille; v.masse = m; v.tenue = tenue; return v; };
    Vibrant boite = acier({.22f, .055f, .0022f}, .45f, .55f, 50001), piece = b.a.masse > 0 ? b.a : acier({.1f, .024f, .018f}, .3f, .5f, 50002);
    auto cogne = [&](double q, float m, float v, float rend, const Vibrant& a, const Vibrant& b_, V3 ou, float rayon) { Bruit x{Bruit::Choc}; x.t = q; x.p = ou; x.masse = m; x.vitesse = v; x.energie = .5f * m * v * v * (1 - rend * rend); x.longueur = rayon; x.a = a; x.b = b_; placer(s, x, o); };
    auto claque = [&](double q, float m, float v) { cogne(q, m, v, .35f, piece, boite, la, .004f); };
    double sort;  // l'heure à laquelle l'étui s'en va
    if (main) {
        const double q = b.t + (carabine ? .48 : .30), jeu = .02 * (alea(h) - .5);
        if (carabine) { claque(q, .12f, .7f); claque(q + .13 + jeu, masse, .9f); claque(q + .33 + jeu, masse, 1.f); claque(q + .43, .12f, .9f); sort = q + .12; }
        else { claque(q, .15f, .6f); claque(q + .085 + jeu, masse, 1.7f); claque(q + .22 + jeu, masse * 1.2f, 2.1f); claque(q + .235 + jeu, .05f, 1.2f); sort = q + .08; }
        for (int i = 0; i < 2; ++i) { const double d = q + (carabine ? (i ? .22 : .04) : (i ? .13 : .01)); bruine(la, arrivee(d, la, o.p), .035f / std::max(ecart(la, o.p), .15f), std::max(ecart(la, o.p), .15f), 700, 5200, .02f, .035f, h + 91u * uint32_t(i + 1), {}); }  // acier sur acier, gras
    } else {
        const float va = k.poing ? 4.5f : 6.5f, vb = .6f * va; const double recule = .0012 + course / va, ferme = recule + course / vb;
        claque(b.t + recule, masse, va * .55f); claque(b.t + ferme, masse, vb); sort = b.t + .6 * recule;
    }
    // L'étui : un petit tube de laiton, ou de plastique au culot de laiton, jeté sur le côté.
    Vibrant etui; etui.cle = 50010 + int(h % 5); etui.densite = 8500; etui.module = etui.rigidite = 1.05e11f; etui.perte = .003f; etui.resistance = 4e8f;
    etui.taille = k.poing ? std::array<float, 3>{.019f, .016f, 4.5e-4f} : std::array<float, 3>{.051f, .019f, 5e-4f}; etui.masse = k.poing ? .004f : .0115f;
    if (k.grenaille) { etui.densite = 1500; etui.module = etui.rigidite = 3e9f; etui.perte = .04f; etui.resistance = 5e7f; etui.taille = {.065f, .032f, .0011f}; etui.masse = .0098f; }
    const bool mou = sol.rigidite < 1e8f; V3 cote{-b.d[2], 0, b.d[0]};
    auto tombe = [&](const Vibrant& v, double q, float hop, float travers, uint32_t n) {
        V3 p = la; float y = std::max(p[1], .01f), w = hop; const float ex = (alea(h + n) - .5f) * .8f;
        for (int i = 0; i < (mou ? 2 : 6); ++i) {
            const float chute = (w + std::sqrt(w * w + 2 * g * y)) / g, vi = std::sqrt(w * w + 2 * g * y); q += chute;
            for (int j = 0; j < 3; j += 2) p[j] += (cote[j] * travers + b.d[j] * ex) * chute; p[1] = .003f;
            const float rend = (mou ? .12f : .42f) * (.7f + .6f * alea(h + n + 13 * uint32_t(i)));
            cogne(q, v.masse, vi, rend, v, sol, p, v.taille[1] * .2f);
            w = vi * rend; y = 0; travers *= mou ? .2f : .6f; if (w < .12f) break;
        }
    };
    tombe(etui, sort, main ? .8f : 1.6f, main ? 1.2f : k.poing ? 1.8f : 3.2f, 3);
    if (!main && k.fusil && k.longueur > .5f) tombe(acier({.02f, .014f, .0009f}, .0068f, 0, 50020), sort, .4f, 1.1f, 57);  // le maillon de la bande
}
}  // namespace sm
