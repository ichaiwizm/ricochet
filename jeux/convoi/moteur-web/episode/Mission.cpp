#include "Mission.hpp"
#include "Outils.hpp"
#include "Souffle.hpp"
#include "Conduite.hpp"
#include "Poser.hpp"
#include "Foule.hpp"
#include "Vallee.hpp"
#include <unordered_map>

namespace ep {
using sm::Simulation; using sm::Tir;
namespace {
constexpr float PENSEE = 1 / 30.f;    // s entre deux pensées
constexpr float SON = 340;            // m/s
constexpr int TETE = 4;               // le rang de ce morceau chez tous les personnages
constexpr float PIED = .45f, FROLE = .25f;  // m d'une mine : le pied qui la fait sauter, la balle
constexpr int MORCEAUX = 3;           // en combien de parts, au plus, un choc recoupe un pas ; contre un vivant, douze
}

struct Episode::Dedans {
    Simulation& s; Poser poser; Reglage r; uint64_t graine; Plateau pl; std::unique_ptr<Section> sec; Tableau tab; Hasard x;
    std::shared_ptr<char> vie = std::make_shared<char>();  // un rappel resté dans la simulation ne touche plus à une partie finie
    double t = 0, tete = 0, reste = 0, sauf = -99, rechargeJusqua = -1, soinJusqua = -1, calme = 0, vide = 0, alerteA = -1; bool retient = false;
    // Chaque balle suivie en vol : la sienne passe près d'eux, les leurs près de lui.
    struct Suivie { size_t rang; bool sienne; double t; std::vector<float> pres; std::vector<double> quand; std::vector<char> dit; bool touche = false, finie = false; float mieux = 1e9f; V3 lieu{}; bool vue = false; int coup = -1; int tireur = -1; bool allie = false; uint8_t genre = 0; };  // coup : les plombs d'un même coup le partagent
    int dernierCoup = -1;
    struct Fait { double tire = -99; bool blesse = false, tete = false, compte = false; }; std::vector<Fait> faits;  // par rang dans la section : quand il a tiré sur le joueur ; une balle du joueur en lui ; sa mort est comptée
    static constexpr int DE_LA_SECTION = 1 << 20;  // `qui` d'un soldat du convoi ; en dessous, un homme de la foule
    std::vector<Suivie> balles; size_t connus = 0, eclats = 0; int monde = -1; std::vector<char> tombes; std::vector<double> entendus; std::vector<char> passes; std::vector<int> tenues;

    std::vector<Vehicule*> veh; Climat climat; Temps ciel;  // ciel : le temps de cette pensée
    float clair(V3 a, V3 b) const { return ciel.portee > 1e8f ? 1 : aTravers(ciel, s.air(tete), a, b); }  // ce que l'air laisse voir de l'un à l'autre
    bool voir(V3 a, V3 b) const { return clair(a, b) >= .05f && degage(*pl.lieu, veh, a, b); }
    // Le joueur : celui qu'on lui place, sinon couché à son poste, face à la route.
    Presence moi_; bool place = false, siennes = false, sec_ = false; struct Vue { bool tient = false; float jauge = 0; double la = -99, dit = 0, pas = 0; V3 biais{}; }; std::vector<Vue> vues; struct Souffle { V3 ou; double t; }; std::vector<Souffle> souffles;
    Presence moi() const { if (place) return moi_; Presence m; const V3 d = versRoute(); m.oeil = pl.lieu->poste(); if (tab.aplati) { m.oeil = m.oeil - d * .35f; m.oeil[1] -= .45f; } m.bas = m.oeil - d * .8f - V3{0, .12f, 0}; m.pieds = m.oeil - d * .3f; m.pieds[1] = pl.lieu->hauteur(m.pieds[0], m.pieds[2]); return m; }
    V3 oeil() const { return moi().oeil; }
    V3 versRoute() const { const auto& r = pl.lieu->route(); const V3 o = pl.lieu->poste(); V3 p = r[0]; float m = 1e9f; for (size_t i = 1; i < r.size(); ++i) { const V3 q = mele(r[i - 1], r[i], proche(r[i - 1], r[i], o)); if (const float d = loin(q, o); d < m) m = d, p = q; } return unite(plat(p - o)); }

    // MARK: un niveau dit par une phrase. Sans lui (`niv` nul), rien d'ici ne sert.
    Reglage base = r; std::shared_ptr<Niveau> niv; Hasard y{1}; float fragile = 1; V3 but{}; double butA = 0;  // base : les réglages tels que donnés ; fragile : fois ce qu'il perd ; butA : depuis quand la durée court
    struct Arrivee { Niveau::Vague v; double quand; int reste, fois; double annonce = -1; bool connue = false; V3 cote{}; std::vector<V3> lieux{}; }; std::vector<Arrivee> arrivees;  // fois : combien de fois encore après celle-ci, négatif : sans fin
    std::unique_ptr<Foule> foule; uint64_t tombesVus = 0; std::vector<int> aLui;  // aLui : par rang dans les tirs, 0 : pas du joueur, sinon le coup, plus deux
    struct Pluie { Niveau::Explosions e; double suivante; }; std::vector<Pluie> pluies; struct Obus { V3 p; double quand; float energie; }; std::vector<Obus> obus;  // ceux qui tombent près de lui : il les entend venir
    double bip = 0;
    std::vector<Mine> mines; std::vector<char> amorcee; std::unordered_map<int64_t, std::vector<int>> cases; std::vector<std::pair<double, int>> meches; size_t ouies = 0;
    std::vector<char> partis;  // par rang dans la section : adopté par la foule ou retiré, il n'est plus à elle
    std::vector<int> objets_; std::vector<char> routier; std::vector<double> nouvelles; Soldats* vrais = nullptr;

    V3 face() const { const V3 d = plat(moi().regard); return norme(d) > .1f ? unite(d) : versRoute(); }
    // Le milieu d'un endroit ; `loin_` : m, ce que « devant » veut dire ici.
    V3 centre(const Ou& o, Ou::Mot sinon, float loin_) {
        const V3 ici = plat(moi().pieds), d = face(), g = droite(d);
        switch (const auto mot = o.mot == Ou::Defaut ? sinon : o.mot; mot) {
        case Ou::Autour: return ici; case Ou::Devant: return ici + d * loin_; case Ou::Derriere: return ici - d * loin_; case Ou::Gauche: return ici - g * loin_; case Ou::Droite: return ici + g * loin_;
        case Ou::Colline: return plat(pl.lieu->poste());
        case Ou::Point: { const V3 p = plat(pl.lieu->poste()); return {p[0] + o.x, 0, p[2] + o.z}; }
        case Ou::Partout: return plat((pl.lieu->bas() + pl.lieu->haut()) * .5f);
        case Ou::Route: { V3 p = ici, mieux = ici; float m = 1e9f; for (int k = 0; k < 24; ++k) if (pl.lieu->endroit("route", y.un(), p)) { const float e = std::fabs(loin(plat(p), ici) - y.entre(0, 70)); if (e < m) m = e, mieux = p; } return plat(mieux); }  // le bout de route qui passe près de lui
        case Ou::Defaut: return ici;
        default: { V3 p; if (pl.lieu->endroit(motDe(mot), y.un(), p) || auHasard(p)) return plat(p); return ici; }  // ce lieu n'en a pas : ailleurs, au hasard
        }
    }
    bool auHasard(V3& p) { const V3 a = pl.lieu->bas(), b = pl.lieu->haut(); for (int k = 0; k < 40; ++k) if (p = {y.entre(a[0], b[0]), 0, y.entre(a[2], b[2])}; pl.lieu->dedans(p)) return true; return false; }
    // Un endroit où tenir debout, dans ce rond ou dans tout le lieu ; il s'élargit tant que rien n'y va.
    bool trouver(V3 c, float etendue, bool partout, float loinDeLui, float haut, float rayon, V3& p) {
        const V3 lui = plat(moi().pieds);
        for (int k = 0; k < 60; ++k) {
            if (partout) { if (!auHasard(p)) return false; } else { const float a = y.entre(0, 6.283f), l = (etendue + .6f * float(k / 6 * k / 6)) * std::sqrt(y.un()); p = c + V3{l * std::cos(a), 0, l * std::sin(a)}; }
            if (!pl.lieu->dedans(p) || loin(plat(p), lui) < loinDeLui) continue;
            const float h = pl.lieu->hauteur(p[0], p[2]); bool plan = true; for (auto [a, b] : {std::pair{.6f, 0.f}, {-.6f, 0.f}, {0.f, .6f}, {0.f, -.6f}}) plan &= std::fabs(pl.lieu->hauteur(p[0] + a, p[2] + b) - h) < .5f;
            p[1] = h; if (plan && (haut <= 0 || pl.lieu->place(p, haut, rayon))) return true;
        }
        return false;
    }
    // MARK: ce qui se pose
    bool poserEngin(const Niveau::Engins& e, int rang, int combien, bool enPartie) {
        const Modele m = pl.type ? pl.type(e.genre) : Modele{}; if (!m.type || !vrais) return false;
        sm::Pose p; const Engin* avant = nullptr; const bool surRoute = e.roule || e.ou.mot == Ou::Defaut || e.ou.mot == Ou::Route;
        if (e.roule) { for (size_t k = 0; k < pl.vehicules.size(); ++k) if (routier[k] && pl.vehicules[k]->avancee() >= 0) avant = static_cast<const Engin*>(pl.vehicules[k].get()); p = Engin::place(*pl.lieu, 8 + r.intervalle * float(combien - 1 - rang)); if (enPartie && avant && avant->avancee() < 24) return false; }
        else if (surRoute) { const V3 lui = moi().pieds; const auto& l = pl.lieu->route(); float s = 0, la = 0, mieux = 1e9f; for (size_t i = 1; i < l.size(); ++i) { if (const float d = loin(plat(l[i]), plat(lui)); d < mieux) mieux = d, la = s; s += loin(l[i - 1], l[i]); } p = Engin::place(*pl.lieu, std::clamp(la + 14 * float(pl.vehicules.size()) - 10, 20.f, s - 20)); }
        else {
            // Le plus plat des endroits essayés.
            const V3 c = centre(e.ou, Ou::Devant, 30); float mieux = 1e9f; V3 la{}; float cap = 0;
            for (int k = 0; k < 40; ++k) { V3 q; if (!trouver(c, 12 + float(k), e.ou.mot == Ou::Partout, 9, 2.2f, 1.6f, q)) continue; const float a = y.entre(0, 6.283f), x = std::cos(a), z = -std::sin(a); float lo = 1e9f, hi = -1e9f; bool libre = true;
                for (float u : {-6.f, -4.f, -2.f, 0.f, 1.5f}) for (float w : {-1.2f, 1.2f}) { const V3 b{q[0] + x * u - z * w, 0, q[2] + z * u + x * w}; const float h = pl.lieu->hauteur(b[0], b[2]); lo = std::min(lo, h); hi = std::max(hi, h); }
                for (auto& o : pl.vehicules) libre &= loin(plat(o->position()), plat(q)) > 10; if (libre && hi - lo < mieux) mieux = hi - lo, la = {q[0], hi + .03f, q[2]}, cap = a; if (mieux < .2f) break; }
            if (mieux > 1e8f) return false; p = {la, {0, std::sin(cap / 2), 0, std::cos(cap / 2)}};
        }
        const int ex = s.ajouter(m.type, p); if (ex < 0) return false;
        auto v = std::make_shared<Engin>(s, ex, *pl.lieu, avant); const int k = int(pl.vehicules.size()); pl.vehicules.push_back(v); veh.push_back(v.get()); passes.push_back(0); routier.push_back(e.roule); if (sec) sec->ajouter(v.get()); v->rouler(e.roule ? r.allure : 0);
        for (int i = 0; i < e.soldats; ++i) if (const int q = vrais->ajouterABord(pl.type("soldat"), pl.type("fusil-assaut"), ex, i == 0 ? Place::Conducteur : i == 1 ? Place::Passager : Place::Banc, std::max(0, i - 2)); q >= 0) inscrire({q, k, i == 0});
        return true;
    }
    void inscrire(const Soldat& x) {
        pl.soldats.push_back(x); vrais->vigueur(x.qui, x.vie / niv->joueur.degats); tombes.push_back(0); partis.push_back(0); tenues.push_back(-1); vues.push_back({}); faits.push_back({}); nouvelles.push_back(t + y.entre(.5f, 4)); if (sec) sec->ajouter(x);
    }
    void poserMines(const Niveau::Mines& m) {
        const float e = m.etendue > 0 ? m.etendue : std::max(6.f, 3.2f * std::sqrt(float(m.nombre))); const V3 c = centre(m.ou, Ou::Devant, 20 + e);
        for (int k = 0; k < m.nombre && int(mines.size()) < Niveau::MINES * 4; ++k) { V3 p; if (!trouver(c, e, m.ou.mot == Ou::Partout, 4, .3f, .2f, p)) continue; const auto [a, b] = casier(p); cases[cle(a, b)].push_back(int(mines.size())); mines.push_back({p, Niveau::GRENADE * m.puissance, m.visibles}); amorcee.push_back(0); }
    }
    void poserObjets(const Niveau::Objets& o) {
        const Modele m = pl.type(o.actif); if (!m.type) return; const float e = o.etendue > 0 ? o.etendue : 1.5f + 1.6f * std::sqrt(float(o.nombre)); const V3 c = centre(o.ou, Ou::Devant, 8 + e);
        // why: un arbre posé par hasard en pleine route arrêtait le convoi, qui poussait contre lui sans fin. Sur la route, seulement ce qu'on y demande.
        const auto surRoute = [&](V3 p) { const auto& l = pl.lieu->route(); for (size_t i = 1; i < l.size(); ++i) if (loin(plat(mele(l[i - 1], l[i], proche(plat(l[i - 1]), plat(l[i]), plat(p)))), plat(p)) < 4) return true; return false; };
        float bas = 1e9f, haut = 0; bool racines = false; for (auto& x : m.actif->morceaux) { haut = std::max(haut, x.centre[1]); racines |= x.ancre > 0; for (V3 c : x.coque) bas = std::min(bas, c[1]); }
        if (haut < 1.6f && !racines) { poserLourds(o, m, c, e, bas, surRoute); return; }
        for (int k = 0; k < o.nombre; ++k) { V3 p; bool la = trouver(c, e, o.ou.mot == Ou::Partout, 2.5f, 1, .5f, p); if (o.ou.mot != Ou::Route) for (int m = 0; la && m < 12 && surRoute(p); ++m) la = trouver(c, e + float(m), o.ou.mot == Ou::Partout, 2.5f, 1, .5f, p); if (!la || (o.ou.mot != Ou::Route && surRoute(p))) continue; sm::Pose q = s.placeLibre(*m.type, p); const float a = y.entre(0, 6.283f); q.q = {0, std::sin(a / 2), 0, std::cos(a / 2)};
            // why: posé d'après son milieu, il flottait par endroits de dix à trente centimètres. Ce qui est haut, un arbre, reste droit et descend jusqu'à ce que son point le plus bas touche, sauf s'il est posé sur un autre.
            { float vide = 1e9f;
              for (auto& x : m.actif->morceaux) for (V3 c : x.coque) { const V3 w = tourne(q.q, c) + q.p; vide = std::min(vide, w[1] - pl.lieu->hauteur(w[0], w[2])); }
              if (std::fabs(q.p[1] + bas - p[1]) < .02f && vide < 1.5f && vide > -1.5f) q.p[1] -= vide - .002f;
              // Ce qui a des racines s'enfonce jusqu'à ce que toutes soient en terre, celles d'en bas comprises.
              float creux = 0; for (auto& x : m.actif->morceaux) if (x.ancre > 0) for (V3 c : x.coque) if (c[1] < bas + .05f) { const V3 w = tourne(q.q, c) + q.p; creux = std::max(creux, w[1] - pl.lieu->hauteur(w[0], w[2])); }
              q.p[1] = std::max(q.p[1] - creux, std::min(q.p[1], pl.lieu->hauteur(q.p[0], q.p[2]) - .7f)); }
            if (const int ex = s.ajouter(m.type, q); ex >= 0) objets_.push_back(ex), s.reposer(ex); }
    }
    // Ce qui est bas et lourd, un rocher, des sacs, naît posé : à une place où il tient, couché comme le sol, à côté des autres. Le plus plat des endroits essayés.
    // why: huit tas de sacs dans douze mètres naissaient les uns sur les autres, tournés sans regarder leurs voisins, ou penchés sur un bord de tranchée ; endormis, ils avaient l'air posés, et s'écroulaient au premier souffle.
    void poserLourds(const Niveau::Objets& o, const Modele& m, V3 c, float e, float bas, const std::function<bool(V3)>& surRoute) {
        const Assise assise(*m.actif); const auto sol = [&](float x, float z) { return pl.lieu->hauteur(x, z); }; const bool entasse = m.actif->pieces.size() > 12;  // sans mortier : il lui faut un sol presque plat
        for (int k = 0; k < o.nombre; ++k) {
            std::vector<std::pair<float, sm::Pose>> places; const float assez = entasse ? .06f : .25f, large = assise.rayon * .8f;  // m, ce que le sol monte et descend sous lui
            for (int essai = 0; essai < 40 && std::none_of(places.begin(), places.end(), [&](auto& x) { return x.first < assez; }); ++essai) {
                V3 p; if (!trouver(c, e + .15f * float(essai), o.ou.mot == Ou::Partout, 2.5f, 1, .5f, p) || (o.ou.mot != Ou::Route && surRoute(p))) continue;
                sm::Pose q = s.placeLibre(*m.type, p); const bool dessus = std::fabs(q.p[1] + bas - p[1]) > .02f; const float a = y.entre(0, 6.283f); q.q = {0, std::sin(a / 2), 0, std::cos(a / 2)};
                const V3 g = q.p + tourne(q.q, assise.centre); bool libre = !dessus;
                for (auto& [w, r] : lourds) libre &= std::hypot(w[0] - g[0], w[2] - g[2]) > r + assise.rayon;
                float lo = 1e9f, hi = -1e9f; for (int d = 0; d < 9; ++d) { const float h = sol(g[0] + (d ? large * std::cos(.785f * float(d)) : 0), g[2] + (d ? large * std::sin(.785f * float(d)) : 0)); lo = std::min(lo, h), hi = std::max(hi, h); }
                places.push_back({libre ? hi - lo : 1e8f, q});  // plus une place à terre : sur les autres
            }
            std::stable_sort(places.begin(), places.end(), [](auto& a, auto& b) { return a.first < b.first; }); sm::Pose mieux; float note = 1e9f;
            for (auto& [n, q] : places) if (n > 1e7f || assise.asseoir(q, sol)) { mieux = q, note = n; break; }
            // why: un tas doublé d'un autre, posé droit à la hauteur exacte, fait un mètre soixante-dix pour cinquante centimètres d'épaisseur : trente-deux essais sur trente-deux, il s'écroule dès qu'on le réveille. Chaque tas garde donc ses quatre rangs, à terre.
            if (note > 2e8f) continue; if (const int ex = s.ajouter(m.type, mieux); ex >= 0) { objets_.push_back(ex), s.reposer(ex); lourds.push_back({mieux.p + tourne(mieux.q, assise.centre), assise.rayon}); }
        }
    }
    std::vector<std::pair<V3, float>> lourds;  // ce qui tient déjà une place à terre, et jusqu'où
    void poserTout(const Niveau& n, bool enPartie) {
        for (auto& e : n.vehicules) for (int k = 0; k < e.nombre; ++k) if (!poserEngin(e, k, e.nombre, enPartie) && e.roule && enPartie) enRoute.push_back({e, k});
        for (auto& o : n.objets) poserObjets(o); for (auto& m : n.mines) poserMines(m);
        for (auto& e : n.explosions) { Pluie p{e, 0}; p.e.de += t; p.e.a += t; p.suivante = p.e.de + y.un() / e.parSeconde; pluies.push_back(p); }
        for (auto& v : n.vagues) arrivees.push_back({v, t + v.quand, v.nombre, v.fois ? v.fois - 1 : -1});
        std::stable_sort(arrivees.begin(), arrivees.end(), [](auto& a, auto& b) { return a.quand < b.quand; });
    }
    std::vector<std::pair<Niveau::Engins, int>> enRoute;  // ceux qui attendent que la route soit libre devant eux

    // MARK: ce qui prévient l'oreille
    std::vector<Appel> appels, attendus; std::vector<Trait> traces; std::vector<size_t> tracesDe; double dernierTrait = -1e9; float coups = 0; size_t voixLues = 0;
    static uint64_t suivant() { static uint64_t n = 0; return ++n; }
    void appeler(Appel::Quoi q, V3 p, double dans = 0, float dure = 0, V3 vers = {}) { attendus.push_back({q, tete + dans, p, vers, dure, uint32_t(x.tire()) | 1, 0}); }
    void ecouter(float dt) {
        // Les coups de feu de la foule : quatorze par seconde au plus ; d'abord ceux qui passent près de lui, puis les plus proches.
        coups = std::min(5.f, coups + 14 * dt);
        if (foule) {
            const auto l = foule->traits(); const V3 o = oeil(); std::vector<std::pair<float, const Trait*>> neufs; double vu = dernierTrait;
            for (size_t k = l.size(); k-- > 0 && l[k].t > dernierTrait;) { auto& q = l[k]; vu = std::max(vu, q.t); neufs.push_back({(loin(mele(q.a, q.b, proche(q.a, q.b, o)), o) < 6 ? 0 : 200) + loin(q.a, o) - (q.genre == uint8_t(Genre::Roquette) ? 1000 : 0), &q}); }
            dernierTrait = vu; std::sort(neufs.begin(), neufs.end(), [](auto& a, auto& b) { return a.first < b.first; });
            for (auto& [_, q] : neufs) { if (coups < 1) break; coups -= 1; appeler(q->genre == uint8_t(Genre::Roquette) ? Appel::Roquette : q->genre == uint8_t(Genre::Tireur) ? Appel::Precision : Appel::Coup, q->a, q->t - tete, 0, q->b); }
        }
        const auto& V = sec->voix(); for (; voixLues < V.size(); ++voixLues) appeler(Appel::Cri, pl.corps->yeux(V[voixLues].de));
        for (size_t k = 0; k < attendus.size();) if (attendus[k].t <= tete + PENSEE) { appels.push_back(attendus[k]); appels.back().rang = suivant(); attendus.erase(attendus.begin() + long(k)); } else ++k;
        size_t k = 0; while (k < appels.size() && (appels[k].t < tete - 3 || appels.size() - k > 256)) ++k; appels.erase(appels.begin(), appels.begin() + long(k));
        for (k = 0; k < traces.size() && traces[k].t < tete - 2;) ++k; traces.erase(traces.begin(), traces.begin() + long(k)); tracesDe.erase(tracesDe.begin(), tracesDe.begin() + long(k));
    }

    // Une vague arrive ; ceux qui n'ont pas de place attendent que d'autres tombent.
    static constexpr double PREVIENT = 2.5;  // s entre le cri et ceux qui le poussent
    int peuvent(const Arrivee& a) const { const int n = std::min(a.reste, Foule::VIVANTS - foule->restants(Camp::Ennemi) - foule->restants(Camp::Allie)); return n < std::min(a.reste, 20) ? 0 : n; }
    std::vector<V3> lieuxDe(const Niveau::Vague& v, int n) {
        const int parts = v.ou.mot >= Ou::Tranchee && v.etendue <= 0 ? std::clamp(n / 8, 1, 8) : 1;  // plusieurs tranchées, plusieurs maisons : ils s'y répartissent
        std::vector<V3> l; for (int k = 0; k < parts; ++k) l.push_back(centre(v.ou, v.camp == Camp::Allie ? Ou::Autour : Ou::Devant, v.mission == Ordre::Attaque ? 130 : 90)); return l;
    }
    // Le sifflet, les cris, de là où ils vont paraître. « Autour » et « partout » : une vague vient d'un seul côté, la suivante d'un autre.
    void annoncer(Arrivee& a) {
        const int n = peuvent(a); if (!n) return; const V3 lui = plat(moi().pieds); V3 ou;
        a.cote = {}; a.lieux = lieuxDe(a.v, n); a.annonce = t; a.connue = true;
        if (a.v.ou.mot == Ou::Autour || a.v.ou.mot == Ou::Partout) { const float q = y.entre(-1.35f, 1.35f); const V3 f = face(); a.cote = f * std::cos(q) + droite(f) * std::sin(q); ou = lui + a.cote * 60; }
        else { ou = plat(a.lieux[0]); for (auto& l : a.lieux) if (loin(plat(l), lui) < loin(ou, lui)) ou = plat(l); if (const float l = loin(ou, lui); l > 60) ou = lui + (ou - lui) * (60 / l); }  // de plus loin il ne l'entendrait pas
        ou[1] = pl.lieu->hauteur(ou[0], ou[2]) + 1.6f; if (a.v.camp == Camp::Ennemi) tab.vague = {ou, tete, n};
        if (n >= 6) appeler(Appel::Sifflet, ou);
        for (int k = 0, m = std::clamp(1 + n / 5, 1, 6); k < m; ++k) appeler(Appel::Cri, ou + V3{y.entre(-7, 7), 0, y.entre(-7, 7)}, (n >= 6 ? .7 : 0) + .28 * k + y.entre(0, .15f));
    }
    void venir(Arrivee& a) {
        const auto& v = a.v; const int n = peuvent(a); if (!n) return; foule->avancer(0, moi(), face());  // qu'elle sache où il est avant de les placer
        const bool autour = v.ou.mot == Ou::Autour, partout = v.ou.mot == Ou::Partout, ami = v.camp == Camp::Allie; Groupe g;
        const V3 cote = pl.lieu->haut() - pl.lieu->bas(); const auto lieux = a.lieux.empty() ? lieuxDe(v, n) : std::move(a.lieux); a.lieux.clear(); const int parts = int(lieux.size());
        const float etalee = float((n + parts - 1) / parts); g.etendue = partout ? .575f * std::max(cote[0], cote[2]) : v.etendue > 0 ? v.etendue : autour && !ami ? std::max(75.f, 2.2f * std::sqrt(etalee)) : std::max(10.f, 2.2f * std::sqrt(etalee));
        g.camp = v.camp; g.genre = v.genre; g.mission = v.mission; g.vie = v.vie; g.precision = v.precision;
        g.loin = ami ? 3 : v.etendue > 0 ? std::clamp(.5f * v.etendue, 12.f, 35.f) : 35; g.cote = a.cote; g.arrive = t > 1; a.annonce = -1;
        int venus = 0; for (int k = 0; k < parts; ++k) { g.nombre = n / parts + (k < n % parts); g.ou = lieux[size_t(k)]; venus += foule->ajouter(g); }
        a.reste = venus < n ? 0 : a.reste - n;  // l'endroit est plein : le nombre affiché est celui de ceux qui sont là
    }
    long attendent(Camp c) const { long n = 0; for (auto& a : arrivees) if (a.v.camp == c) n += a.reste + long(std::max(0, a.fois)) * a.v.nombre; return n; }
    bool sansFin() const { return std::any_of(arrivees.begin(), arrivees.end(), [](auto& a) { return a.fois < 0 && a.v.camp == Camp::Ennemi; }); }

    // MARK: les mines
    static std::pair<int, int> casier(V3 p) { return {int(std::floor(p[0] / 2)), int(std::floor(p[2] / 2))}; }
    static int64_t cle(int a, int b) { return int64_t(a) * 100003 + b; }
    template <class F> void minesVers(V3 p, float rayon, F f) {
        const auto [a0, b0] = casier(p - V3{rayon, 0, rayon}); const auto [a1, b1] = casier(p + V3{rayon, 0, rayon});
        for (int a = a0; a <= a1; ++a) for (int b = b0; b <= b1; ++b) if (auto c = cases.find(cle(a, b)); c != cases.end()) for (int k : c->second) if (mines[size_t(k)].la && !amorcee[size_t(k)] && loin(mines[size_t(k)].p, p) < rayon) f(k);
    }
    void amorcer(int k, double dans) { amorcee[size_t(k)] = 1; meches.push_back({t + dans, k}); }
    void marcherDessus(V3 p, float rayon) { if (!cases.empty()) minesVers(p, rayon, [&](int k) { amorcer(k, 0); }); }
    // Une balle qui passe au ras d'une mine. `sienne` : ceux qu'elle couche lui sont comptés.
    void balleSurMines(V3 a, V3 b, bool sienne) {
        if (cases.empty()) return; const float l = loin(a, b); const int n = 1 + int(l);
        for (int k = 0; k <= n; ++k) if (const V3 p = mele(a, b, float(k) / float(n)); p[1] - pl.lieu->hauteur(p[0], p[2]) < 1.2f) minesVers(p, 1.2f, [&](int i) { const V3 m = mines[size_t(i)].p; if (loin(mele(a, b, proche(a, b, m)), m) < FROLE) { amorcer(i, 0); if (sienne) souffles.push_back({m, t}); } });
    }
    void sauter() {
        if (s.monde() != monde) ouies = 0;
        const auto& B = s.bruits(); const size_t n0 = s.premierBruit(), n = n0 + B.size();
        if (!cases.empty()) for (size_t i = std::max(ouies, n0); i < n; ++i) if (const auto& b = B[i - n0]; b.genre == sm::Bruit::Explose && b.energie > 0) {
            const float porte = std::min(20.f, 2.2f * std::cbrt(b.energie / Niveau::GRENADE)); const bool sienne = std::any_of(souffles.begin(), souffles.end(), [&](auto& z) { return loin(z.ou, b.p) < .6f; });
            const V3 p = b.p; minesVers(p, porte, [&](int k) { amorcer(k, .04 + .03 * loin(mines[size_t(k)].p, p)); if (sienne) souffles.push_back({mines[size_t(k)].p, t}); });
        }
        ouies = n;
        // Une explosion demande du calcul : deux par pensée au plus, les autres attendent la suivante.
        std::stable_sort(meches.begin(), meches.end(), [](auto& a, auto& b) { return a.first < b.first; });
        int k = 0; for (; k < int(meches.size()) && k < 2 && meches[size_t(k)].first <= t; ++k) { auto& m = mines[size_t(meches[size_t(k)].second)]; m.la = false; s.exploser(m.p + V3{0, .08f, 0}, m.energie); }
        meches.erase(meches.begin(), meches.begin() + k);
        for (size_t i = 0; i < obus.size() && k < 3;) if (t >= obus[i].quand) s.exploser(obus[i].p, obus[i].energie), obus.erase(obus.begin() + long(i)), ++k; else ++i;
        for (auto& p : pluies) for (int c = 0; k < 3 && c < 3 && t >= p.suivante && t < p.e.a; ++c, ++k) {
            p.suivante = std::max(p.suivante, t - .5) - std::log(std::max(1e-4f, y.un())) / p.e.parSeconde;
            const bool partout = p.e.ou.mot == Ou::Partout, pres = partout && y.un() < .5f; V3 o; if (!trouver(pres ? plat(moi().pieds) : centre(p.e.ou, Ou::Autour, 60), p.e.etendue > 0 ? p.e.etendue : pres ? 90 : 60, partout && !pres, 0, 0, 0, o)) continue;
            const float E = Niveau::GRENADE * p.e.puissance; o[1] += .3f; if (loin(o, moi().pieds) < std::max(35.f, 12 * portee(E))) { obus.push_back({o, t + 1.5, E}); appeler(Appel::Chute, o, 0, 1.5f); --k; continue; }
            s.exploser(o, E);
        }
    }

    // Une pensée d'un niveau : qui arrive, ce qui saute, ce que savent ceux qui attaquent.
    void vivre() {
        for (auto& m : enRoute) if (poserEngin(m.first, 0, 1, true)) { enRoute.erase(enRoute.begin() + (&m - enRoute.data())); break; }
        for (size_t i = 0; i < arrivees.size();) {
            auto& a = arrivees[i]; if (a.reste > 0 && a.v.camp == Camp::Ennemi && (a.quand > 3 || t > 3) && !(a.connue && a.v.repete < 5 && a.annonce < 0)) {  // ceux qui se suivent de près arrivent par où les premiers se sont annoncés
                if (a.annonce < 0) { if (a.quand <= t + PREVIENT) annoncer(a); ++i; continue; }
                if (t < a.annonce + PREVIENT) { ++i; continue; }
            }
            if (a.quand > t + 1e-6) { ++i; continue; }
            if (a.reste > 0) venir(a); if (a.reste > 0) { ++i; continue; }
            if (a.fois) { a.fois -= a.fois > 0; a.reste = a.v.nombre; a.quand += a.v.repete; ++i; } else arrivees.erase(arrivees.begin() + long(i));
        }
        // Ses balles dans quelqu'un d'encore en vie, puis ceux que ses balles et ses explosions ont couchés.
        for (auto& c : foule->atteints()) if (c.camp == uint8_t(Camp::Ennemi) && size_t(c.tir) < aLui.size() && aLui[size_t(c.tir)]) {
            const auto& h = foule->hommes()[size_t(c.homme)].p; const V3 la{h[0], h[1], h[2]}; ++tab.portes; tab.portesTete += c.tete; if (const int coup = aLui[size_t(c.tir)]; coup == 1 || coup != dernierCoup) dernierCoup = coup, ++tab.touches, tab.tetes += c.tete, tab.plusLoin = std::max(tab.plusLoin, loin(la, oeil()));
        }
        if (const uint64_t n = foule->tombes(); n > tombesVus) {
            const auto l = foule->chutes(); for (size_t k = l.size() - std::min<uint64_t>(l.size(), n - tombesVus); k < l.size(); ++k) {
                const auto& c = l[k]; if (c.camp != uint8_t(Camp::Ennemi)) continue; bool lui = c.tir >= 0 && size_t(c.tir) < aLui.size() && aLui[size_t(c.tir)];
                if (c.cause == Chute::Explosion) for (auto& z : souffles) lui |= loin(z.ou, c.ou) < 1.5f;
                if (!lui) continue; ++tab.tues; tab.plusLoin = std::max(tab.plusLoin, loin(c.p, oeil())); if (c.cause == Chute::Explosion) ++tab.touches;
            }
            tombesVus = n;
        }
        const V3 lui = moi().pieds; if (!cases.empty()) {
            // Une mine qu'il ne voit pas se dit de près : des bips, de plus en plus serrés.
            if (t >= bip) { float d = 5; V3 ou{}; minesVers(lui, 5, [&](int k) { if (const float e = loin(mines[size_t(k)].p, lui); !mines[size_t(k)].visible && e < d) d = e, ou = mines[size_t(k)].p; }); if (d < 5) appeler(Appel::Bip, ou), bip = t + std::clamp(.22f * d - .02f, .12f, 1.1f); }
            marcherDessus(lui, PIED); for (size_t k = 0; k < mines.size(); ++k) if (mines[k].la && !amorcee[k] && foule->autour(mines[k].p, PIED)) amorcer(int(k), 0);
            for (int i = 0; i < sec->nombre(); ++i) if (sec->combat(i)) { const int q = sec->soldat(i).qui; if (const Etat e = pl.corps->etat(q); e != Etat::ABord && e != Etat::Descend) marcherDessus(pl.corps->position(q), PIED); }
            for (auto& v : pl.vehicules) if (v->roule()) { const V3 d = v->devant(), g = droite(d), p = v->position(); for (float x = 1; x > -v->longueur(); x -= .6f) for (float c : {-.85f, .85f}) { V3 q = p + d * x + g * c; q[1] = pl.lieu->hauteur(q[0], q[2]); marcherDessus(q, .4f); } }
        }
        sauter();
        // Les pieds au sol, un homme venu en véhicule rejoint la foule : les alliés le voient, et lui les voit.
        for (int i = 0; i < sec->nombre(); ++i) if (!partis[size_t(i)] && sec->combat(i)) {
            const Soldat& o = sec->soldat(i); if (const Etat e = pl.corps->etat(o.qui); e == Etat::ABord || e == Etat::Descend) continue;
            Groupe g; g.ou = pl.corps->position(o.qui); g.etendue = 30; g.vie = o.vie; if (foule->adopter(o.qui, g) >= 0) sec->retirer(i), tombes[size_t(i)] = partis[size_t(i)] = 1;
        }
        // Qui attaque sait à peu près où aller ; il ne le voit pas pour autant.
        for (int i = 0; i < sec->nombre(); ++i) if (sec->soldat(i).ordre == int(Ordre::Attaque) && t > nouvelles[size_t(i)] && sec->combat(i)) {
            nouvelles[size_t(i)] = t + y.entre(7, 11); const auto& d = sec->idee(i); if (d.la() && d.flou < 15) continue;
            sec->recevoir(i, {Signal::Doute, t, lui + V3{y.cloche(), 0, y.cloche()} * 8, 14, -1, 1e3f});
        }
        // Arrivé au bout de la route quand il n'est pas là pour s'enfuir : il s'arrête, les hommes descendent.
        if (niv->but.quoi != Niveau::But::Detruire) { const auto& l = pl.lieu->route(); float longue = 0; for (size_t i = 1; i < l.size(); ++i) longue += loin(l[i - 1], l[i]);
            for (size_t k = 0; k < pl.vehicules.size(); ++k) if (routier[k] && !passes[k] && pl.vehicules[k]->avancee() > longue - 40) { passes[k] = 1; pl.vehicules[k]->stopper(); for (int i = 0; i < sec->nombre(); ++i) if (sec->soldat(i).vehicule == int(k)) sec->recevoir(i, {Signal::Doute, t + .5, lui + V3{y.cloche(), 0, y.cloche()} * 20, 25, -1, 1e3f}); } }
    }
    void regler() {
        const auto& u = niv->joueur; fragile = u.immortel ? 0 : 1 / u.vie; tab.immortel = u.immortel; tab.munitionsInfinies = u.munitions; s.gravite(niv->monde.gravite);
        if (u.immortel) tab.vie = 1;
        for (size_t i = 0; i < pl.soldats.size(); ++i) if (!partis[i]) vrais->vigueur(pl.soldats[i].qui, pl.soldats[i].vie / u.degats);
        foule->vigueur(1 / u.degats);
    }
    void viserLeBut() {
        butA = t; tab.rejoindre = niv->but.quoi == Niveau::But::Atteindre; if (!tab.rejoindre) return;
        if (niv->but.ou.mot == Ou::Route || niv->but.ou.mot == Ou::Colline || niv->but.ou.mot == Ou::Point || !trouver(centre(niv->but.ou, Ou::Crete, 100), 4, niv->but.ou.mot == Ou::Partout, 20, 1.8f, .4f, but)) but = centre(niv->but.ou, Ou::Crete, 100);
        but[1] = pl.lieu->hauteur(but[0], but[2]); tab.lieu = but;
    }
    // Avant la première pensée : tout ce qui est déjà là.
    void ouvrir() {
        y = Hasard(graine * 6007 + 11); arrivees.clear(); pluies.clear(); obus.clear(); bip = 0; mines.clear(); amorcee.clear(); cases.clear(); meches.clear(); objets_.clear(); lourds.clear(); routier.assign(pl.vehicules.size(), 0); nouvelles.assign(pl.soldats.size(), 0); enRoute.clear(); fragile = 1; climat = {}; ciel = {}; ouies = eclats; foule.reset(); tombesVus = 0; aLui.clear(); vrais = dynamic_cast<Soldats*>(pl.corps.get());
        s.pleuvoir(0, 0); if (!niv) return;
        tab.niveau = true; climat.poser(niv->meteo, graine); climat.souffler(s, t); ciel = climat.a(t); s.pleuvoir(std::max(ciel.mouille, .8f * ciel.blanc), ciel.pluie);
        if (vrais && pl.type) { const auto n = objets(*niv); auto lire = [&](const char* a) { return std::find(n.begin(), n.end(), a) == n.end() ? Modele{} : pl.type(a); }; foule = std::make_unique<Foule>(*pl.lieu, s, Vrais{vrais, pl.type("soldat"), {pl.type("fusil-assaut"), lire("fusil-sniper"), lire("lance-roquettes")}, Niveau::ENSEMBLE, true}, graine); foule->ciel(ciel); }
        if (const auto& o = niv->joueur.depart; o.mot != Ou::Defaut && o.mot != Ou::Colline) { V3 p; if (trouver(centre(o, Ou::Colline, 60), 3, o.mot == Ou::Partout, 0, 1.8f, .35f, p)) { moi_ = {}; moi_.pieds = p; moi_.oeil = p + V3{0, 1.65f, 0}; moi_.bas = p + V3{0, .2f, 0}; moi_.tenue = Tenue::Debout; place = true; } }
    }
    bool changer(const std::string& json, std::string& fautes, std::string& manque) {
        Niveau n = *niv, plus; if (!changerNiveau(json, n, plus, fautes, manque)) return false;
        if (plus.retireVagues) { std::erase_if(arrivees, [&](auto& a) { return a.quand > t; }); const size_t k = n.vagues.size() - plus.vagues.size(); size_t i = 0; std::erase_if(n.vagues, [&](auto& v) { return i++ < k && v.quand > t; }); i = 0; for (auto& v : n.vagues) if (i++ < k) { if (v.repete > 0) v.fois = std::max(1, std::min(v.fois ? v.fois : 1 << 20, 1 + int((t - v.quand) / v.repete))); } }
        if (plus.retireSoldats) { const size_t k = n.vagues.size() - plus.vagues.size(); size_t i = 0; std::erase_if(n.vagues, [&](auto& v) { return i++ < k && v.quand <= t && v.camp == Camp::Ennemi; }); }
        // La demande est acceptée. Un changement de météo peut ensuite imposer son propre vent.
        if (n.monde.vent >= 0 && n.monde.vent != niv->monde.vent) s.souffler(n.monde.vent, 90, .5f);
        *niv = std::move(n); if (plus.meteoChange) climat.changer(plus.meteo, t);
        auto partir = [&](int i) { if (tombes[size_t(i)]) return; tombes[size_t(i)] = partis[size_t(i)] = 1; sec->retirer(i); vrais->retirer(sec->soldat(i).qui); };
        if (plus.retireSoldats) { std::erase_if(arrivees, [&](auto& a) { return a.quand <= t && a.v.camp == Camp::Ennemi; }); foule->retirer(Camp::Ennemi, Foule::VIVANTS); for (int i = 0; i < sec->nombre(); ++i) if (sec->combat(i)) partir(i); }
        if (plus.retireAllies) { std::erase_if(arrivees, [&](auto& a) { return a.v.camp == Camp::Allie; }); foule->retirer(Camp::Allie, Foule::VIVANTS); }
        if (plus.retireVehicules) { enRoute.clear(); for (int i = 0; i < sec->nombre(); ++i) if (const Etat e = pl.corps->etat(sec->soldat(i).qui); sec->combat(i) && (e == Etat::ABord || e == Etat::Descend)) partir(i); for (auto& v : pl.vehicules) static_cast<Engin*>(v.get())->partir(); }
        if (plus.retireObjets) { for (int ex : objets_) { const auto& G = s.grains(); std::vector<int> l; for (size_t i = size_t(s.exemplaires()[size_t(ex)].premierGrain); i < G.size() && G[i].exemplaire == ex; ++i) l.push_back(int(i)); s.effacer(l); } objets_.clear(); lourds.clear(); }
        if (plus.retireMines) mines.clear(), amorcee.clear(), cases.clear(), meches.clear();
        if (plus.retireExplosions) pluies.clear(), obus.clear();
        regler(); if (plus.butChange) viserLeBut(); poserTout(plus, true); if (tab.phase == Phase::EnCours) compter(0); return true;
    }

    void demarrer() {
        r = base; if (r.niveau) { niv = std::make_shared<Niveau>(*r.niveau); r.vehicules.clear(); r.soldats.clear(); r.halte = 0; }  // `base` garde le niveau tel qu'il a été changé : rejouer le rend
        sec.reset(); foule.reset(); veh.clear(); pl = {}; pl = poser(s, r); tab = {};  // l'ancienne scène rend la main avant que la neuve ne la prenne
        tab.phase = Phase::EnCours; tab.balles = int(r.chargeur); tab.reserve = int(r.reserve); tab.segments = int(r.segments); tab.soins = int(r.soins); soinJusqua = -1; x = Hasard(graine * 7919 + 3);
        veh.clear(); for (auto& k : pl.vehicules) veh.push_back(k.get()); const auto& v = veh;
        sec = std::make_unique<Section>(*pl.lieu, *pl.corps, v, pl.soldats, r, graine);
        appels.clear(); attendus.clear(); traces.clear(); tracesDe.clear(); dernierTrait = s.tete(); coups = 0; voixLues = 0;
        balles.clear(); connus = s.tirs().size(); eclats = s.premierBruit() + s.bruits().size(); monde = s.monde(); tombes.assign(pl.soldats.size(), 0); partis.assign(pl.soldats.size(), 0); tenues.assign(pl.soldats.size(), -1); passes.assign(v.size(), 0); t = reste = 0; tete = s.tete(); sauf = -99; rechargeJusqua = -1; calme = vide = 0; alerteA = -1; retient = false; vues.assign(pl.soldats.size(), {}); faits.assign(pl.soldats.size(), {}); dernierCoup = -1; mort_.clear(); souffles.clear(); place = siennes = sec_ = false;
        for (auto* k : v) k->rouler(r.allure);
        ouvrir(); if (foule) { poserTout(*niv, false); regler(); vivre(); viserLeBut(); compter(0); tab.but = butDit(*niv, tab.restants); }
        compter(0);
        s.aChaquePas([this, w = std::weak_ptr<char>(vie)] { return !w.expired() && pas(); }, {MORCEAUX, bool(niv)});
    }

    bool pas() {
        const double dt = s.tete() - tete; tete = s.tete(); if (dt <= 0) return true;
        t += dt; tab.duree = tab.phase == Phase::EnCours ? t : tab.duree;
        pl.corps->avancer(dt); for (auto& v : pl.vehicules) v->avancer(dt);
        if (foule) { if (tab.phase != Phase::EnCours) foule->joueurVise(false); foule->avancer(dt, moi(), face()); }
        if ((reste += dt) < PENSEE - 1e-6) return true;
        const float d = float(reste); reste = 0; if (!climat.rien()) { climat.souffler(s, t); ciel = climat.a(t); s.pleuvoir(std::max(ciel.mouille, .8f * ciel.blanc), ciel.pluie); if (foule) foule->ciel(ciel); }
        suivre(); if (foule && tab.phase == Phase::EnCours) vivre(); souffler(); sentir(d); jauger(); sec->penser(t, d); ecouter(d); tenir(); noterLesLeurs(); joueur(d); if (tab.phase == Phase::EnCours) compter(d);
        return true;
    }

    // Une balle neuve. La sienne : le coup part dans leurs oreilles, et l'éclair dans les yeux de qui regarde par là.
    void suivreBalle(size_t rang, bool sienne, int coup = -1, bool muette = false) {
        if (sienne) { if (aLui.size() <= rang) aLui.resize(rang + 1, 0); aLui[rang] = coup + 2; }
        const Tir& b = s.tirs()[rang]; const size_t n = sienne ? pl.soldats.size() : 1;
        balles.push_back({rang, sienne, b.depart, std::vector<float>(n, 1e9f), std::vector<double>(n, 0), std::vector<char>(n, 0)}); balles.back().coup = coup;
        // Un ennemi dont la balle bute, à la sortie du canon ou bien avant sa cible, dans la pierre ou la tôle qu'il a devant lui le voit tout de suite.
        if (!sienne && !b.trajet.empty()) {
            const V3 o = b.trajet[0].p0; V3 ou = b.trajet.back().p1; if (b.impact >= 0) for (auto& g : b.trajet) if (b.impact <= g.t1 + 1e-6) { ou = g.t1 > g.t0 ? mele(g.p0, g.p1, float(std::clamp((b.impact - g.t0) / (g.t1 - g.t0), 0., 1.))) : g.p0; break; }
            int qui = -1; float m = 2.5f; for (int i = 0; i < sec->nombre(); ++i) if (const float d = loin(pl.corps->yeux(sec->soldat(i).qui), o); d < m) m = d, qui = i;
            auto& w = balles.back(); if (qui >= 0) w.tireur = DE_LA_SECTION + qui, faits[size_t(qui)].tire = t;
            if (foule) { uint8_t camp = 0, genre = 0; if (const int k = foule->tireur(o, camp, genre); k >= 0) w.tireur = k, w.allie = camp == uint8_t(Camp::Allie), w.genre = genre; }
            traces.push_back({o, ou, b.depart, std::max(b.trajet[0].v, 1.f), uint8_t(w.allie ? Camp::Allie : Camp::Ennemi), w.genre}); tracesDe.push_back(rang);
            if (qui >= 0 && loin(o, ou) < .5f * loin(o, sec->cible(qui))) sec->gene(qui);
        }
        if (!sienne || muette || b.trajet.empty()) return;
        const V3 d = b.trajet[0].p0;
        for (int i = 0; i < sec->nombre(); ++i) if (sec->combat(i)) {
            const int q = sec->soldat(i).qui; const V3 o = pl.corps->yeux(q), v = d - o; const float l = norme(v);
            // Une détonation se situe à une dizaine de degrés près, mieux à mesure qu'elles se suivent ; dans un moteur qui tourne, bien plus mal.
            const bool aBord = pl.corps->etat(q) == Etat::ABord; const float f = r.flair * std::max(std::min(8.f, .25f * l), .1f * l) * (aBord ? 1.7f : 1) * (1 + ciel.bruit);
            sec->recevoir(i, {Signal::Detonation, t + l / SON, d + V3{x.cloche() * f, 0, x.cloche() * f}, f, -1, l});
            const float angle = std::acos(std::clamp(dot(unite(v), unite(pl.corps->regard(q))), -1.f, 1.f)) * 57.3f;
            if (!aBord && angle < 50 && x.un() < .7f * (1 - angle / 50) && voir(o, d)) { const float e = r.flair * (2.f + l * .006f); sec->recevoir(i, {Signal::Eclair, t + .15, d + V3{x.cloche() * e, 0, x.cloche() * e}, e, -1, l}); }
        }
    }
    // Qui est sur son écran, à une distance où il le remarque ; qui est dans son dos.
    void jauger() {
        const V3 o = oeil(), f = face(); for (int i = 0; i < sec->nombre(); ++i) if (!partis[size_t(i)] && sec->combat(i)) {
            const V3 d = plat(pl.corps->position(sec->soldat(i).qui) - o); const float a = dot(unite(d), f); sec->vu(i, a < 0 ? 2 : a < .6f || norme(d) > 250 ? 1 : 0);
        }
    }
    // Leur manière de se tenir suit ce qu'ils pensent.
    void tenir() {
        for (int i = 0; i < sec->nombre(); ++i) {
            if (partis[size_t(i)]) continue; const auto h = sec->humeur(i); const Humeur k = h == Section::Ignore || h == Section::Veille ? Humeur::Calme : h == Section::Fouille || h == Section::Cherche ? Humeur::Recherche : Humeur::Combat;
            if (int(k) != tenues[size_t(i)]) tenues[size_t(i)] = int(k), pl.corps->humeur(sec->soldat(i).qui, k);
        }
    }
    void noterLesLeurs() { for (; connus < s.tirs().size(); ++connus) suivreBalle(connus, false); }

    // Où sont passées les balles depuis la dernière fois.
    void suivre() {
        noterLesLeurs();
        for (auto& b : balles) if (!b.finie) {
            const Tir& k = s.tirs()[b.rang]; const double t0 = b.t, t1 = tete;
            for (auto& g : k.trajet) {
                if (g.t1 <= t0 || g.t0 >= t1 || g.t1 <= g.t0) continue;
                const float a = float((std::max(g.t0, t0) - g.t0) / (g.t1 - g.t0)), z = float((std::min(g.t1, t1) - g.t0) / (g.t1 - g.t0)); const V3 p0 = mele(g.p0, g.p1, a), p1 = mele(g.p0, g.p1, z);
                if (niv) balleSurMines(p0, p1, b.sienne);
                if (b.sienne) for (size_t i = 0; i < b.pres.size(); ++i) { const V3 c = pl.corps->yeux(pl.soldats[i].qui); const float u = proche(p0, p1, c), d = loin(mele(p0, p1, u), c); if (d < b.pres[i]) b.pres[i] = d, b.quand[i] = t; }
                else {
                    // Le corps du joueur : de sa tête à ses reins, ou à ses pieds. `mieux` : à quelle distance de sa peau, comptée comme si tout son corps avait l'épaisseur TOUCHE.
                    const Presence j = moi(); const bool couche = j.tenue == Tenue::Couche; const V3 recul = j.vitesse * float(tete - .5 * (std::max(g.t0, t0) + std::min(g.t1, t1))), o = j.oeil - recul, reins = j.bas - recul; const int M = couche ? 4 : 8;
                    for (int m = 0; m <= M; ++m) {
                        const V3 c = mele(o, reins, float(m) / float(M)); const float u = proche(p0, p1, c), epais = couche ? TOUCHE : m == 0 ? CRANE : m <= 4 ? BUSTE : JAMBES; const V3 ici = mele(p0, p1, u); const float d = std::max(0.f, loin(ici, c) + TOUCHE - epais); if (d >= b.mieux) continue;
                        // Arrêtée juste avant lui par la terre ou une pierre, elle ne le touche pas.
                        b.mieux = d; b.lieu = ici; b.vue = d < 8 && (d > TOUCHE || &g != &k.trajet.back() || u * z < .999f || pl.lieu->voit(ici, mele(ici, c, .9f)));
                    }
                }
            }
            b.t = t1; const bool fini = t1 >= k.fin && (k.trajet.empty() || k.trajet.back().t1 <= t1);
            if (b.sienne) {
                for (size_t i = 0; i < b.pres.size(); ++i) if (!b.dit[i] && b.pres[i] < 25 && (fini || t - b.quand[i] > .05)) { b.dit[i] = 1; claquer(int(i), k, b.pres[i]); }
                int qui; bool crane; if (!b.touche && ((k.impact >= 0 && k.impact <= t1) || pl.corps->touche(k, qui, crane))) toucher(b, k);  // pas avant le choc : d'ici là, un homme qui bouge peut encore l'éviter
                if (fini) for (int i = 0; i < sec->nombre(); ++i) if (!k.trajet.empty()) if (const float d = loin(k.trajet.back().p1, pl.corps->yeux(sec->soldat(i).qui)); d < 10) sec->recevoir(i, {Signal::Impact, t + .03 + d / SON, k.trajet.back().p1, 1e3f, -1, d});
            } else if (!b.touche && b.mieux < 1e8f && (fini || loin(k.trajet[0].p0, b.lieu) > 0) && passee(k, b)) { b.touche = true; arriver(b, k); }
            b.finie = fini;
        }
        balles.erase(std::remove_if(balles.begin(), balles.end(), [](auto& b) { return b.finie; }), balles.end());
    }
    // Elle s'éloigne maintenant de lui.
    bool passee(const Tir& k, const Suivie& b) const { if (tete >= k.fin) return true; for (auto& g : k.trajet) if (tete >= g.t0 && tete <= g.t1) return dot(oeil() - mele(g.p0, g.p1, float((tete - g.t0) / (g.t1 - g.t0))), g.p1 - g.p0) < 0; return false; }
    void arriver(const Suivie& b, const Tir& k) {
        if (b.mieux > 8) return;
        const bool touche = b.mieux < TOUCHE && b.vue;
        if (b.allie && !touche) return;  // une balle amie qui passe n'est pas une attaque
        const float mal = touche ? r.blessure * (1 - .5f * b.mieux / TOUCHE) : 0; const V3 de = k.trajet[0].p0;
        recevoir({de, tete, touche, b.mieux, b.tireur, mal});
        if (!touche || tab.phase != Phase::EnCours) return;
        ++tab.blessures; tab.vie = std::max(0.f, tab.vie - fragile * mal); sauf = t;
        if (tab.vie <= 0) tuer(de, b.allie ? "Une balle alliée t'a tué" : b.tireur < 0 ? "Une balle t'a tué" : b.genre == uint8_t(Genre::Tireur) ? "Un tireur d'élite t'a tué" : "Un soldat t'a tué");
    }
    void recevoir(const Tableau::Coup& c) { ++tab.arrivees; tab.recus.push_back(c); if (tab.recus.size() > 40) tab.recus.erase(tab.recus.begin()); }
    // Ce qui vient de l'achever, à quelle distance et de quel côté de son regard.
    std::string mort_;
    void tuer(V3 de, const char* quoi) {
        const V3 v = plat(de - oeil()), f = face(); const float l = norme(v), a = l > .1f ? dot(v, f) / l : 1, g = dot(v, droite(f)); tab.tue = true; tab.tueur = de; mort_ = quoi;
        if (l < 2) mort_ += ", à tes pieds."; else { char m[24]; std::snprintf(m, sizeof m, ", à %d m ", int(l + .5f)); mort_ += m; mort_ += a > .7f ? "devant toi." : a < -.7f ? "derrière toi." : g > 0 ? "sur ta droite." : "sur ta gauche."; }
    }
    const char* achevee() const { return mort_.empty() ? "Tu as été touché trop de fois." : mort_.c_str(); }
    const char* explosionDe(V3 p) const {
        if (foule && foule->roquette(p)) return "Une roquette t'a tué";
        for (auto& m : mines) if (loin(m.p, p) < .4f) return "Une mine t'a tué";
        const auto& T = s.tirs(); for (size_t k = T.size(), n = 0; k-- > 0 && n < 60; ++n) if (k < aLui.size() && aLui[k] && T[k].balle.charge > 0 && !T[k].trajet.empty() && loin(T[k].trajet.back().p1, p) < 1.5f) return "Ta propre roquette t'a tué";
        return "Une explosion t'a tué";
    }
    // Ce qui éclate, sa propre roquette comprise : aux mêmes distances et derrière les mêmes abris que pour un soldat. Passé trois mètres, il en réchappe s'il avait toute sa vie : à quatre il lui en reste un quart, à cinq un tiers.
    void souffler() {
        if (s.monde() != monde) monde = s.monde(), eclats = 0;
        const auto& B = s.bruits(); const size_t n0 = s.premierBruit(), n = n0 + B.size(); const Presence j = moi(); const V3 la[] = {j.oeil, mele(j.oeil, j.bas, .25f), mele(j.oeil, j.bas, .5f), mele(j.oeil, j.bas, .75f), j.bas};
        for (size_t i = std::max(eclats, n0); i < n; ++i) if (const auto& b = B[i - n0]; b.genre == sm::Bruit::Explose && b.energie > 0 && loin(b.p, la[2]) < SECOUE * portee(b.energie) + 2) {
            const float l = ressenti(s, b.p, b.energie, la); if (l > SECOUE || tab.phase != Phase::EnCours) continue;
            const float perd = l <= TUE ? 1 : l <= RENVERSE ? .85f - .15f * (l - TUE) / (RENVERSE - TUE) : .3f * (SECOUE - l) / (SECOUE - RENVERSE);
            recevoir({b.p, tete, true, 0, -1, perd});
            ++tab.blessures; tab.vie = std::max(0.f, tab.vie - fragile * perd); sauf = t; if (tab.vie <= 0) tuer(b.p, explosionDe(b.p));
        }
        eclats = n;
    }
    // Une balle qui claque : on croit l'entendre venir de sa route, sans savoir de quelle distance.
    void claquer(int i, const Tir& k, float pres) {
        if (partis[size_t(i)]) return;
        const V3 o = pl.corps->yeux(pl.soldats[size_t(i)].qui), d = unite(plat(k.trajet[0].p0 - k.trajet.back().p1)); const float a = x.cloche() * .4f * r.flair, l = x.entre(110, 280);
        const V3 v{d[0] * std::cos(a) - d[2] * std::sin(a), 0, d[0] * std::sin(a) + d[2] * std::cos(a)};
        sec->recevoir(i, {Signal::Claque, t + pres / SON, o + v * l, 90, -1, pres});
    }
    void toucher(Suivie& b, const Tir& k) {
        int qui = -1, rang = -1; bool tete_ = false; V3 ou{};
        if (pl.corps->touche(k, qui, tete_)) {}
        else for (auto& u : k.traversees) { const auto& g = s.grains()[size_t(u.grain)]; for (size_t i = 0; i < pl.soldats.size() && qui < 0; ++i) if (pl.corps->exemplaire(pl.soldats[i].qui) == g.exemplaire && g.exemplaire >= 0) { qui = pl.soldats[i].qui; tete_ = g.morceau == TETE || (g.porteur >= 0 && s.grains()[size_t(g.porteur)].morceau == TETE); } if (qui >= 0) break; }
        if (qui < 0) return;
        b.touche = true; for (size_t i = 0; i < pl.soldats.size(); ++i) if (pl.soldats[i].qui == qui && !partis[i]) rang = int(i);
        if (rang < 0 || tombes[size_t(rang)]) return;  // la foule compte les siens ; et il était déjà à terre avant cette balle
        faits[size_t(rang)].blesse = true; faits[size_t(rang)].tete = tete_; ++tab.portes; tab.portesTete += tete_;
        if (b.coup >= 0 && b.coup + 2 == dernierCoup) return;
        dernierCoup = b.coup + 2; ++tab.touches; tab.tetes += tete_; ou = pl.corps->position(qui); if (!k.trajet.empty()) tab.plusLoin = std::max(tab.plusLoin, loin(ou, k.trajet[0].p0));
    }

    // Ceux qui viennent de tirer sur lui et que rien ne cache, les plus proches d'abord.
    std::vector<Attaquant> qui_;
    void montrerQuiTire() {
        tab.attaquants.clear(); qui_.clear(); if (tab.phase != Phase::EnCours) return;
        for (int i = 0; i < sec->nombre(); ++i) if (!partis[size_t(i)] && t - faits[size_t(i)].tire < 2 && debout(i)) qui_.push_back({DE_LA_SECTION + i, pl.corps->yeux(sec->soldat(i).qui) + V3{0, .35f, 0}});
        if (foule) foule->attaquants(qui_, 2);
        const V3 o = oeil(), f = face(); std::erase_if(qui_, [&](auto& x) { return dot(plat(x.ou - o), f) <= 0; }); std::sort(qui_.begin(), qui_.end(), [&](auto& a, auto& b) { const float x = loin(a.ou, o), y = loin(b.ou, o); return x != y ? x < y : a.homme < b.homme; });
        for (size_t k = 0; k < qui_.size() && k < 12 && tab.attaquants.size() < 6; ++k) if (voir(o, qui_[k].ou)) tab.attaquants.push_back({qui_[k].homme, qui_[k].ou});
    }
    bool debout(int i) const { const Etat e = pl.corps->etat(sec->soldat(i).qui); return sec->combat(i) && e != Etat::Mort && e != Etat::Tombe; }
    void compterTouche(int qui) { ++tab.touches; tab.plusLoin = std::max(tab.plusLoin, loin(pl.corps->position(qui), oeil())); }
    // Ce que chacun voit : un camarade qui tombe, et le tireur lui-même s'il regarde au bon endroit assez longtemps.
    void sentir(float dt) {
        for (int k = 0; k < sec->nombre(); ++k) {
            if (partis[size_t(k)]) continue; const int q = sec->soldat(k).qui; const Etat e = pl.corps->etat(q); const bool bas = e == Etat::Mort || e == Etat::Tombe;
            if (bas && !tombes[size_t(k)]) {
                auto& f = faits[size_t(k)]; bool lui = f.blesse; for (auto& z : souffles) if (t - z.t < .6 && loin(z.ou, pl.corps->position(q)) < 14) { compterTouche(q); lui = true; break; }
                if (lui && !f.compte) f.compte = true, ++tab.tues;
            }
            if (bas && !tombes[size_t(k)]) for (int i = 0; i < sec->nombre(); ++i) if (i != k && sec->combat(i)) {
                const V3 o = pl.corps->yeux(sec->soldat(i).qui), v = pl.corps->position(q) + V3{0, .8f, 0} - o; const float d = norme(v);
                if (d < 5 || (d < 60 && dot(unite(plat(v)), unite(plat(pl.corps->regard(sec->soldat(i).qui)))) > -.2f && voir(o, o + v))) sec->recevoir(i, {Signal::Chute, t + .1, pl.corps->position(q), 1e3f, k, d});
            }
            tombes[size_t(k)] = bas;
        }
        montrerQuiTire();
        while (!souffles.empty() && t - souffles[0].t > 20) souffles.erase(souffles.begin());
        tab.guets.clear(); if (!place && tab.aplati) { for (auto& v : vues) v.tient = false, v.jauge = 0; return; }
        const float haut = moi().oeil[1] + .13f - pl.lieu->hauteur(moi().oeil[0], moi().oeil[2]), herbe = place ? pl.lieu->herbe(moi().oeil[0], moi().oeil[2]) : 0, sort = std::clamp((haut - herbe) / std::max(haut, .1f), .1f, 1.f);  // ce qui dépasse de l'herbe
        const Presence j = moi(); const float va = norme(plat(j.vitesse)); const V3 buste = mele(j.oeil, j.bas, j.tenue == Tenue::Couche ? .2f : .35f);
        for (int i = 0; i < sec->nombre(); ++i) {
            auto& v = vues[size_t(i)]; if (!sec->combat(i)) { v.tient = false; v.jauge = 0; continue; }
            const int q = sec->soldat(i).qui; const Etat e = pl.corps->etat(q); if (e == Etat::Mort || e == Etat::Tombe) { v.tient = false; v.jauge = 0; continue; }
            struct Dit { Tableau& t; Vue& v; V3 o; ~Dit() { if (v.jauge > .02f || v.tient) t.guets.push_back({o, v.tient ? 1.f : v.jauge, v.tient}); } } dit{tab, v, pl.corps->yeux(q)};
            const V3 o = pl.corps->yeux(q); const float l = std::max(.5f, loin(j.oeil, o)); const bool aBord = e == Etat::ABord, ignore = sec->humeur(i) == Section::Ignore || sec->humeur(i) == Section::Veille;
            // Ses pas : on l'entend courir à trente mètres, marcher à dix ; dans un moteur qui tourne, de tout près.
            if (va > 1.2f && t > v.pas) { v.pas = t + .5; const float porte = (va > 3.2f ? 30.f : j.tenue == Tenue::Debout ? 10.f : 4.f) * (aBord ? .3f : 1.f) * (1 - ciel.bruit); if (l < porte) { const float f = r.flair * (1 + .2f * l); sec->recevoir(i, {Signal::Pas, t + .2 + l / SON, j.pieds + V3{x.cloche(), 0, x.cloche()} * f, f, -1, l}); } }
            const float c = dot(unite(j.oeil - o), unite(pl.corps->regard(q)));
            const bool buste_ = c > .25f && voir(o, buste); if (!buste_ && !(c > .25f && voir(o, j.oeil))) { if (t - v.la > .4) v.tient = false; if (!v.tient) v.jauge = std::max(0.f, v.jauge - .12f * dt); continue; }
            v.la = t;
            // Il lui faut un moment pour le remarquer : plus vite de près, debout, en mouvement, et là où il regarde. Ensuite il ne le lâche plus tant qu'il le voit.
            if (!v.tient) {
                const float pres = std::min(std::pow(200 / l, 1.5f), 20.f), corps = j.tenue == Tenue::Couche ? 1.f : j.tenue == Tenue::Accroupi ? 2.f : 3.5f, angle = c > .985f ? 1.f : std::max(c > .9f ? .3f : .08f, .5f - .03f * l);
                const float monte = r.vue * clair(o, buste) * pres * corps * sort * (1 + .6f * va) * angle * (ignore ? .1f : 1.f) * (aBord ? .4f : 1.f), avant = v.jauge;
                v.jauge = std::clamp(v.jauge + (monte - .12f) * dt, 0.f, 1.f); v.tient = v.jauge >= 1;
                // À moitié : quelque chose a bougé par là ; il tourne la tête et va voir.
                if (avant < .5f && v.jauge >= .5f) { const float f = r.flair * (2 + .05f * l); Signal s{Signal::Doute, t + .3, j.oeil + V3{x.cloche(), 0, x.cloche()} * f, f, -1, l}; sec->recevoir(i, s); }
                if (!v.tient) continue;
                v.dit = 0; v.biais = {x.cloche(), 0, x.cloche()};
            }
            if (t < v.dit) continue;
            v.dit = t + .2; v.biais = v.biais * .9f + V3{x.cloche(), 0, x.cloche()} * .436f;  // il se trompe toujours du même côté pendant une seconde ou deux
            const float f = r.flair * (.08f + .004f * l); const V3 ou = (buste_ ? buste : j.oeil); Signal s{Signal::Vu, t + .25, ou + v.biais * f, f, -1, l}; s.vitesse = j.vitesse; s.haut = ou[1] - pl.lieu->hauteur(ou[0], ou[2]); s.quand = t; sec->recevoir(i, s);
        }
    }

    void joueur(float dt) {
        if (!siennes && rechargeJusqua >= 0 && t >= rechargeJusqua) { const int n = std::min(int(r.chargeur) - tab.balles, tab.reserve); tab.balles += n; tab.reserve -= n; rechargeJusqua = -1; }
        if (!siennes) tab.recharge = rechargeJusqua >= 0;
        tab.souffle = std::clamp(tab.souffle + (retient ? -dt / 6 : dt / 4), 0.f, 1.f); if (tab.souffle <= 0) retient = false;
        if (tab.phase != Phase::EnCours) return;
        if (soinJusqua >= 0) { tab.soin = std::clamp(1 - float(soinJusqua - t) / r.soigne, 0.f, 1.f); if (t >= soinJusqua) soinJusqua = -1, tab.soin = 0, tab.vie = std::min(1.f, tab.vie + r.rend); }
        // Le segment entamé remonte seul, pas les autres.
        if ((place || tab.aplati) && t - sauf > r.attendGuerir && tab.vie > 0) tab.vie = std::max(tab.vie, std::min(std::ceil(tab.vie * r.segments - 1e-3f) / r.segments, tab.vie + r.guerit * dt));
    }

    void compter(float dt) {
        int n = 0, v = 0; for (int i = 0; i < sec->nombre(); ++i) n += sec->combat(i);
        const auto& route = pl.lieu->route(); float longue = 0; for (size_t i = 1; i < route.size(); ++i) longue += loin(route[i - 1], route[i]);
        for (size_t i = 0; i < pl.vehicules.size(); ++i) { v += pl.vehicules[i]->peutRouler() || (foule && pl.vehicules[i]->barre()); if (pl.vehicules[i]->peutRouler() && pl.vehicules[i]->avancee() > longue - 1) passes[i] = 1; }
        // why: un véhicule arrêté par la route seule n'est pas détruit : dans un niveau, le but tomberait sans que le joueur ait rien fait.
        tab.ennemis = n; tab.vehicules = v; tab.alerte = sec->alerte();
        if (foule) return compterNiveau(n, v, dt);
        int camions = 0; for (auto& n : r.vehicules) camions += n != "jeep"; const char* noms[] = {camions > 1 ? "Un camion s'est échappé." : "Le camion s'est échappé.", "La jeep s'est échappée."};
        if (tab.vie <= 0) fin(Phase::Perdu, achevee());
        else for (size_t i = 0; i < passes.size(); ++i) if (passes[i]) { fin(Phase::Perdu, noms[i < r.vehicules.size() && r.vehicules[i] == "jeep"]); break; }
        if (tab.phase != Phase::EnCours) return;
        vide = (siennes ? !sec_ : tab.balles || tab.reserve || tab.recharge) ? 0 : vide + dt;
        if (vide > 4 && n) { fin(Phase::Perdu, "Tu n'as plus de balles."); return; }
        if (tab.alerte > 0 && alerteA < 0) alerteA = t;
        if (t > (alerteA < 0 ? 1.4 * r.renforts : alerteA + r.renforts) && n) { fin(Phase::Perdu, "Des renforts sont arrivés."); return; }
        calme = n ? 0 : calme + dt;  // un homme à terre peut encore se relever
        if (calme > 3) fin(Phase::Gagne, "Le convoi est arrêté, plus personne ne combat.");
    }
    void compterNiveau(int n, int v, float dt) {
        using B = Niveau::But; const auto& b = niv->but; tab.restants = n + foule->restants(Camp::Ennemi) + int(attendent(Camp::Ennemi)); tab.allies = foule->restants(Camp::Allie); tab.ennemis = n + foule->restants(Camp::Ennemi); const double passe = t - butA; tab.reste = b.duree > 0 ? std::max(0., b.duree - passe) : -1; calme = tab.restants || sansFin() ? 0 : calme + dt;
        if (tab.vie <= 0) return fin(Phase::Perdu, achevee());
        if (b.quoi == B::Detruire) {
            for (size_t i = 0; i < passes.size(); ++i) if (routier[i] && passes[i]) return fin(Phase::Perdu, pl.vehicules.size() > 1 ? "Un véhicule s'est échappé." : "Le véhicule s'est échappé.");
            if (!v && enRoute.empty()) return fin(Phase::Gagne, pl.vehicules.size() > 1 ? "Plus un véhicule ne roule." : "Il ne roulera plus.");
        }
        if (b.quoi == B::ToutTuer && calme > 3) return fin(Phase::Gagne, "Plus personne ne combat.");
        if (b.quoi == B::Atteindre && t > .5 && loin(plat(moi().pieds), plat(but)) < 8) return fin(Phase::Gagne, "Tu y es.");
        if (b.duree > 0 && passe >= b.duree) return b.quoi == B::Survivre || b.quoi == B::Libre ? fin(Phase::Gagne, b.quoi == B::Libre ? "C'est fini." : "Tu as tenu.") : fin(Phase::Perdu, "Le temps est écoulé.");
        // Plus une balle, et rien d'autre ici ne peut les arrêter.
        vide = niv->joueur.munitions || !(siennes ? sec_ : !(tab.balles || tab.reserve || tab.recharge)) ? 0 : vide + dt;
        if (vide > 4 && tab.restants && b.quoi == B::ToutTuer && pluies.empty() && mines.empty()) fin(Phase::Perdu, "Tu n'as plus de balles.");
    }
    void fin(Phase p, const char* pourquoi) { tab.phase = p; tab.fin = pourquoi; tab.duree = t; }
};

Episode::Episode(Simulation& s, Poser p, Reglage r, uint64_t g) : d_(new Dedans{s, std::move(p), std::move(r), g, {}, {}, {}, Hasard(g)}) {}
Episode::~Episode() = default;
void Episode::demarrer() { d_->demarrer(); }
void Episode::rejouer(uint64_t g) { d_->graine = g; d_->demarrer(); }
void Episode::avancer(double dt, double budget) { d_->s.avancer(dt, budget); }
bool Episode::changer(const std::string& j, std::string& f, std::string& m) { auto& d = *d_; m.clear(); if (!d.foule || !d.sec) { f = "aucun niveau n'est ouvert"; return false; } if (!d.changer(j, f, m)) return false; d.base.niveau = std::make_shared<Niveau>(*d.niv); return true; }
const Niveau* Episode::niveau() const { return d_->niv.get(); }
const std::vector<Mine>& Episode::mines() const { return d_->mines; }
const Climat& Episode::climat() const { return d_->climat; }
const Foule* Episode::foule() const { return d_->foule.get(); }
void Episode::finir() { d_->vie = std::make_shared<char>(); d_->tab.phase = Phase::Avant; }
void Episode::aTire(int n) {
    auto& d = *d_; d.noterLesLeurs(); n = std::min(n, int(d.balles.size())); if (n < 1) return;
    while (!d.tracesDe.empty() && d.tracesDe.back() + size_t(n) >= d.connus) d.tracesDe.pop_back(), d.traces.pop_back();
    d.balles.resize(d.balles.size() - size_t(n)); ++d.tab.tirs; const int coup = d.tab.tirs; for (int i = 0; i < n; ++i) d.suivreBalle(d.connus - size_t(n - i), true, coup, i > 0);
}
void Episode::explose(V3 ou) {
    auto& d = *d_; d.souffles.push_back({ou, d.t}); if (!d.sec) return;
    for (int i = 0; i < d.sec->nombre(); ++i) if (d.sec->combat(i)) { const float l = loin(ou, d.pl.corps->yeux(d.sec->soldat(i).qui)); if (l < 60) d.sec->recevoir(i, {Signal::Impact, d.t + l / SON, ou, 1e3f, -1, l * .3f}); }
}
void Episode::placer(const Presence& p) { d_->moi_ = p; d_->place = true; d_->s.regarder(p.oeil); }
const Presence& Episode::presence() const { if (!d_->place) d_->moi_ = d_->moi(); return d_->moi_; }
bool Episode::soigner() { auto& d = *d_; if (d.tab.phase != Phase::EnCours || d.soinJusqua >= 0 || d.tab.soins <= 0 || d.tab.vie > .995f) return false; --d.tab.soins; d.soinJusqua = d.t + d.r.soigne; return true; }
void Episode::munitions(int b, int res, bool rech, bool vide) { auto& d = *d_; d.siennes = true; d.tab.balles = b; d.tab.reserve = res; d.tab.recharge = rech; d.sec_ = vide; }
const Tir* Episode::tirer(V3 o, V3 v, const sm::Projectile& p, int arme) {
    auto& d = *d_; if (d.tab.phase != Phase::EnCours || d.tab.balles <= 0 || d.tab.recharge || d.tab.aplati) return nullptr;
    d.noterLesLeurs(); --d.tab.balles; ++d.tab.tirs; d.s.tirer(o, v, p, arme); d.suivreBalle(d.connus++, true);
    return &d.s.tirs().back();
}
bool Episode::recharger() { auto& d = *d_; if (d.tab.recharge || d.tab.balles >= int(d.r.chargeur) || d.tab.reserve <= 0) return false; d.rechargeJusqua = d.t + 2.8; d.tab.recharge = true; return true; }
void Episode::aplatir(bool a) { d_->tab.aplati = a; }
void Episode::retenir(bool a) { d_->retient = a && d_->tab.souffle > .05f; }
V3 Episode::oeil() const { return d_->oeil(); }
const std::vector<Appel>& Episode::appels() const { return d_->appels; }
const std::vector<Trait>& Episode::traces() const { return d_->traces; }
double Episode::maintenant() const { return d_->s.tete(); }
const Tableau& Episode::tableau() const { return d_->tab; }
const Section* Episode::section() const { return d_->sec.get(); }
const Plateau& Episode::plateau() const { return d_->pl; }
const Reglage& Episode::reglage() const { return d_->r; }
bool Episode::ennemiVise(V3 o, V3 u, float l) const {
    auto& d = *d_; if (!d.sec || d.tab.phase != Phase::EnCours) return false; if (d.foule && d.foule->vise(o, u, l)) return true;
    for (int i = 0; i < d.sec->nombre(); ++i) if (!d.partis[size_t(i)] && d.debout(i)) { const int q = d.sec->soldat(i).qui; const V3 a = d.pl.corps->position(q) + V3{0, .1f, 0}, b = d.pl.corps->yeux(q); for (int k = 0; k <= 8; ++k) { const V3 c = mele(a, b, float(k) / 8) - o; const float z = dot(c, u); if (z > .3f && z < l + .8f && dot(c, c) - z * z < .07f + .000004f * z * z) return true; } }
    return false;
}
double Episode::heure() const { return d_->t; }
}  // namespace ep
