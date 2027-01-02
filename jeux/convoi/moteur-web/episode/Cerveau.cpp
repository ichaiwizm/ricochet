#include "Cerveau.hpp"
#include "Outils.hpp"
#include "Json.hpp"

namespace ep {
bool lireReglage(const std::string& texte, const std::string& taille, Reglage& r) {
    sm::Json j; if (!sm::Json::lire(texte, j)) return false;
    const sm::Json* s = nullptr; for (auto& [k, v] : j.o) if (k == taille) s = &v;
    if (!s) return false;
    r = {}; r.nom = taille;
    for (auto& [k, v] : s->o) {
        if (k == "vehicules") { r.vehicules.clear(); for (auto& x : v.l) r.vehicules.push_back(x.t); }
        else if (k == "soldats") { r.soldats.clear(); for (auto& x : v.l) r.soldats.push_back(int(x.n)); }
        else {
            bool su = false;
            for (auto [n, x] : std::initializer_list<std::pair<const char*, float*>>{{"allure", &r.allure}, {"intervalle", &r.intervalle}, {"halte", &r.halte}, {"reactionMin", &r.reactionMin}, {"reactionMax", &r.reactionMax}, {"voix", &r.voix}, {"ecartCouvre", &r.ecartCouvre}, {"ecartVise", &r.ecartVise}, {"premieres", &r.premieres}, {"apprend", &r.apprend}, {"fixe", &r.fixe}, {"difficulte", &r.difficulte}, {"patienceMin", &r.patienceMin}, {"patienceMax", &r.patienceMax}, {"montre", &r.montre}, {"cache", &r.cache}, {"blessure", &r.blessure}, {"guerit", &r.guerit}, {"attendGuerir", &r.attendGuerir}, {"flair", &r.flair}, {"oubli", &r.oubli}, {"seul", &r.seul}, {"vue", &r.vue}, {"renforts", &r.renforts}, {"segments", &r.segments}, {"soins", &r.soins}, {"soigne", &r.soigne}, {"rend", &r.rend}, {"calme", &r.calme}, {"justes", &r.justes}, {"chargeur", &r.chargeur}, {"reserve", &r.reserve}})
                if (k == n) *x = float(v.n), su = true;
            if (!su) return false;  // une faute de frappe dans le fichier se voit tout de suite
        }
    }
    return !r.vehicules.empty() && r.vehicules.size() == r.soldats.size();
}

struct Section::Dedans {
    struct Esprit {
        Soldat s; Humeur h = Ignore; double depuis = 0, reveil = 0; Idee idee; Hasard x{1};
        std::vector<Signal> attend;                 // en route vers lui
        std::vector<char> tombes; bool alerte = false, dehors = false; int touches = 0; double mal = -1;  // les balles encaissées sans tomber ; quand il aura fini de l'accuser
        Abri abri; bool aAbri = false; double expose = 0, tirSuivant = 0, tombe = -1, autre = 0, cri = -99, regardeTout = 0;
        int rafale = 0, chargeur = 30, tirs = 0, coups = 0; double tempsPas = 0; float peur = 0, patience = 0; V3 cible{}, fuite{}, par{}; int aide = -1; bool allonge = false, vise = false;
        double arrete = -1, dernierDebout = -1, seul = -1, doute = 0; bool reparti = false; float cotePremier = 1, pas = 0; int rate = 0, aveugle = 0;
        double nouvelle = -99, feu = -99, face = 0, bond = 0, juste = 0; float de = 0, haut = 0, devance = 1; V3 ancre{}, dernier{}, bloque{}; double actif = 0, bloqueA = 0; bool sait = false; float fixe = 0;  // dernier : où il a cru l'autre en dernier ; actif : son dernier tir ou déplacement
          // fixe : s qu'il voit l'autre rester là, à `ancre`
        V3 donne{}; int vides = 0, saute = 0; V3 place{1e6f, 0, 0}, pres{}; std::vector<V3> passages; struct Quittee { V3 p; double a; bool change; }; std::vector<Quittee> quittes; V3 marque{}; int tiennent = 0, restaient = 0; double avance = 0, ecarte = 0, crie = 0, libre = 0; bool va = false; bool gene = false, proche_ = false;  // proche_ : il fait face sans abri
        int vu = 0, salve = 0; double garde = -99;  // vu : `Section::vu` ; salve : ses balles vers l'autre depuis qu'il s'en est pris à lui ; garde : passé cette heure sans tirer, il recommence par avertir
    };
    const Lieu& lieu; Corps& corps; std::vector<Vehicule*> veh; Reglage r; std::vector<Esprit> l; std::vector<Voix> voix; Hasard x;
    double t = 0; bool monte;  // monte : ces corps savent marcher sur le relief
    std::vector<char> halte = std::vector<char>(veh.size(), 0);  // ceux qui font leur pause
    uint64_t graine = 1;
    std::vector<char> repart = std::vector<char>(veh.size(), 0);  // ceux dont le conducteur a crié qu'il repartait : personne ne reste devant

    // Il est là où ce véhicule va passer, dans les `loin_` premiers mètres.
    bool devantLui(const Vehicule& v, V3 p, float loin_) const {
        const V3 d = v.devant(), u = plat(p) - plat(v.position()); const float x = dot(u, d); if (x > -.5f && x < std::min(loin_, 8.f) && std::fabs(dot(u, droite(d))) < 2.1f) return true;
        if (x < 0) return false;
        const auto& r = lieu.route(); for (size_t k = 1; k < r.size(); ++k) { const float f = proche(plat(r[k - 1]), plat(r[k]), plat(p)); const V3 q = mele(plat(r[k - 1]), plat(r[k]), f); if (loin(q, plat(p)) < 2.1f && loin(q, plat(v.position())) < loin_) return true; }
        return false;
    }
    bool surSaVoie(V3 p) const { for (size_t k = 0; k < veh.size(); ++k) if (repart[k] && veh[k]->peutRouler() && devantLui(*veh[k], p, 16)) return true; return false; }
    // Un des siens, debout ou à terre, est encore devant.
    bool barree(const Vehicule& v, float loin_) const { for (auto& o : l) if (const Etat a = corps.etat(o.s.qui); a != Etat::Mort && a != Etat::ABord && devantLui(v, pied(o), loin_)) return true; return false; }

    bool voir(V3 a, V3 b) const { return degage(lieu, veh, a, b); }
    V3 pied(const Esprit& e) const { return corps.position(e.s.qui); }
    // Un point à cette hauteur au-dessus de la terre.
    V3 sur(V3 p, float y) const { return {p[0], lieu.hauteur(p[0], p[2]) + y, p[2]}; }
    bool sol(V3 p) const { return monte || lieu.hauteur(p[0], p[2]) < .05f; }
    // Il peut y aller tout droit : pas de pente trop raide, et rien à hauteur de genou. `marge` : m, le but peut être contre une pierre.
    bool passe(V3 a, V3 b, float marge = 1) const {
        const float l = loin(plat(a), plat(b)); const int n = 1 + int(l / 1.5f); float y = lieu.hauteur(a[0], a[2]); V3 q = a;
        for (int k = 1; k <= n; ++k) { const V3 p = mele(a, b, float(k) / float(n)); if (!sol(p)) return false; const float h = lieu.hauteur(p[0], p[2]); if (std::fabs(h - y) > .65f * l / float(n) + .05f) return false; if (l * (1 - float(k) / float(n)) > marge && !lieu.voit(sur(q, .55f), sur(p, .55f))) return false; y = h; q = p; }
        return true;
    }
    // Où il croit que l'autre est maintenant : là où il l'a vu, porté un instant par son élan.
    V3 la(const Esprit& e) const { return e.idee.ou + e.idee.vitesse * float(std::clamp(t - e.idee.quand, 0., 1.2)); }
    bool voitLa(const Esprit& e) const { return t - e.idee.vu < .6; }
    bool capable(const Esprit& e) const { return e.h != HorsCombat && e.h != Parti; }
    void changer(Esprit& e, Humeur h, double duree) { e.h = h; e.depuis = t; e.reveil = t + duree; }

    // Il recoupe ce qu'il vient d'apprendre avec ce qu'il croyait.
    static void croire(Idee& i, V3 ou, float flou, double t) {
        if (!i.la()) { i.ou = ou; i.flou = flou; i.quand = t; return; }
        if (loin(i.ou, ou) > 3.5f * (i.flou + flou)) { if (flou < i.flou * 1.5f) i.ou = ou, i.flou = flou * 1.3f, i.quand = t; return; }  // trop différent : il se fie au plus net
        const float a = i.flou * i.flou, b = flou * flou, k = a / (a + b);
        i.ou = mele(i.ou, ou, k); i.flou = std::max(std::sqrt(a * b / (a + b)), std::min(i.flou, .2f * flou)); i.quand = t;
    }
    // Il le voit : ce qu'il croyait suit d'abord l'élan de l'autre, puis se recale.
    void apercevoir(Esprit& e, const Signal& s) {
        auto& i = e.idee; const double q = s.quand > 0 ? s.quand : t;
        if (i.la()) { const float dt = float(std::clamp(q - i.quand, 0., 3.)); i.ou = i.ou + i.vitesse * std::min(dt, 1.f); i.flou = std::hypot(i.flou, (1 + .4f * norme(i.vitesse)) * dt); }
        croire(i, s.ou, s.flou, q); i.quand = i.vu = q; i.vitesse = mele(i.vitesse, plat(s.vitesse), .6f); i.haut = s.haut;
    }
    // Un tireur ne flotte pas en l'air : le point est ramené sur le relief, là où on le verrait d'ici.
    V3 surRelief(const Esprit& e, V3 p) const {
        const float d = loin(plat(p), plat(pied(e))); p[1] = lieu.hauteur(p[0], p[2]) + (t - e.idee.vu < 20 && e.idee.haut > 0 ? e.idee.haut : d < 60 ? .9f : .25f); const V3 o = sur(pied(e), 1.6f);  // comme il le verra une fois levé : pas de derrière son abri, qui lui ferait viser le ciel
        auto voir = [&](V3 a, V3 b) { return lieu.voit(a, b); };  // le relief seul : un véhicule entre eux ne change rien à l'endroit où est l'autre
        const float sol = p[1]; int k = 0; for (; k < 10 && !voir(o, p); ++k) p[1] += .5f;
        if (k == 10) { p[1] = sol; return p; }  // d'ici on ne le verrait pas : il reste au sol, et l'autre cherchera un autre endroit
        // Juste assez haut : un tireur couché ne dépasse que de la tête.
        if (k) for (float a = p[1] - .5f, b = p[1], i = 0; i < 4; ++i) { p[1] = (a + b) / 2; if (voir(o, p)) b = p[1]; else a = p[1]; if (i == 3) p[1] = b; }
        return p;
    }
    void crier(size_t i, Voix::Mot m) {
        auto& e = l[i]; if (t - e.cri < 2.5) return;
        e.cri = t; voix.push_back({e.s.qui, t, m});
        const V3 o = pied(e);
        for (size_t k = 0; k < l.size(); ++k) if (k != i && capable(l[k])) {
            const float d = loin(o, pied(l[k])), porte = r.voix * (e.h == AuVolant || l[k].h == AuVolant || corps.etat(l[k].s.qui) == Etat::ABord ? .5f : 1.f);
            if (d < porte) { Signal s{Signal::Cri, t + d / 340 + l[k].x.entre(.3f, .8f), la(e), e.idee.la() ? e.idee.flou * 1.4f + std::min(6.f, 1 + .06f * loin(o, e.idee.ou)) : 1e3f, int(i), d}; s.quand = e.idee.quand; l[k].attend.push_back(s); }
        }
    }
    // Vers où est le danger, pour autant qu'il le sache ; sans rien savoir, le côté d'où la première balle semblait venir.
    V3 vers(const Esprit& e) const { return unite(plat(la(e) - pied(e))); }

    void entendre(size_t i, const Signal& s) {
        auto& e = l[i]; const bool neuf = !e.alerte; if (s.genre == Signal::Cri && s.quand > 0) { if (t - s.quand > .4f * r.calme) return; e.nouvelle = std::max(e.nouvelle, s.quand); } else e.nouvelle = t;  // une vieille nouvelle n'en est pas une
        if (s.genre != Signal::Cri && s.genre != Signal::Chute) e.vides = 0;
        switch (s.genre) {
            case Signal::Claque: if (s.pres < 4) e.peur += .18f; else if (s.pres < 12) e.peur += .06f; if (s.flou < 200) croire(e.idee, s.ou, s.flou, t); e.alerte = true; break;
            case Signal::Impact: if (s.pres < 3) { e.peur += .15f; ++e.coups; } else if (s.pres < 8) e.peur += .05f; e.alerte = true; break;
            case Signal::Chute: if (s.de >= 0 && !e.tombes[size_t(s.de)]) { e.tombes[size_t(s.de)] = 1; e.peur += .22f; e.alerte = true; if (!neuf && e.h != Fuit) crier(i, Voix::Touche); } break;
            case Signal::Cri: if (s.flou < 150 && (!e.idee.la() || s.flou < e.idee.flou)) croire(e.idee, s.ou, s.flou, s.quand > 0 ? s.quand : t); e.alerte = true; break;
            case Signal::Pas: case Signal::Doute: if (!voitLa(e)) croire(e.idee, s.ou, s.flou, t); e.alerte = true; break;
            case Signal::Detonation: case Signal::Eclair: case Signal::Vu: {
                const bool perdu = !e.idee.la() || e.idee.flou > 12; if (s.genre == Signal::Vu) apercevoir(e, s); else croire(e.idee, s.ou, s.flou, t); e.alerte = true;
                if (perdu && e.idee.flou < 6) crier(i, Voix::La);
            }
        }
        e.peur = std::min(e.peur, 1.f);
        if (e.alerte && (e.h == Ignore || e.h == Veille)) changer(e, Surpris, s.genre == Signal::Detonation ? e.x.entre(r.reactionMin, r.reactionMax) + .5f : e.x.entre(r.reactionMin, r.reactionMax));
    }

    bool pris(const Esprit& e, V3 p) const { for (auto& o : l) if (&o != &e && capable(o) && ((o.aAbri && loin(plat(o.abri.p), plat(p)) < 1.1f) || loin(plat(pied(o)), plat(p)) < .9f)) return true; return false; }
    // De combien on est caché, là, de ce qu'il croit être l'autre : 0, on ne l'est pas ; sinon la hauteur sous laquelle on l'est.
    float cachette(V3 p, V3 menace) const { float h = 0; for (float y : {.35f, .6f, .95f, 1.4f}) { if (voir(menace, sur(p, y))) break; h = y; } return h; }
    // Il laisse cette place : il n'y revient pas tant que rien n'a changé, ni avant quarante secondes s'il n'a pas été touché.
    void quitter(Esprit& e) {
        if (e.h != Cache && e.h != Cherche && e.h != Couvre && e.h != Vise) return;
        if (e.quittes.empty()) e.marque = plat(e.idee.ou); if (e.quittes.size() > 7) e.quittes.erase(e.quittes.begin()); e.quittes.push_back({plat(pied(e)), t, false});
    }
    bool quitte(const Esprit& e, V3 p) const { for (auto& q : e.quittes) if (loin(q.p, plat(p)) < 2.5f && !(q.change && t > q.a + 40)) return true; return false; }
    // Où se mettre. Avec `but`, il cherche à s'en rapprocher.
    bool choisir(Esprit& e, float portee, bool change, const V3* but = nullptr) {
        std::vector<Abri> a = lieu.abris(); for (auto* v : veh) if (!v->brule()) v->abris(a);
        const V3 ici = pied(e); const bool sait = e.idee.la(), net = sait && e.idee.flou < 60; const V3 cible = sait ? sur(la(e), std::max(.45f, std::min(1.6f, e.idee.haut + .3f))) : V3{}, menace = vers(e);
        if (net) {  // derrière les mêmes pierres, mais du bon côté ; et sur la terre nue, un creux ou l'herbe
            const size_t n = a.size(); for (size_t k = 0; k < n; ++k) if (!a[k].vehicule && loin(plat(a[k].p), plat(ici)) < portee + 4) { const V3 m = a[k].p + a[k].dos * 1.1f, d = unite(plat(cible - m)); for (float r : {1.1f, 2.f}) a.push_back({m - d * r, d, 1.4f}); }
            const V3 centre = but ? *but : ici; const float ouvre = but ? 9 : std::min(portee, 16.f); for (int k = 0; k < 10; ++k) a.push_back({centre + V3{ouvre * e.x.cloche() * .6f, 0, ouvre * e.x.cloche() * .6f}, menace, .5f});
        }
        float mieux = 1e9f; Abri bon;
        for (auto k : a) {
            const float d = loin(plat(k.p), plat(ici)); if (d > portee || (change && ((e.aAbri && loin(plat(k.p), plat(e.abri.p)) < 2) || loin(plat(k.p), plat(ici)) < 3.5f || quitte(e, k.p))) || pris(e, k.p) || !sol(k.p) || surSaVoie(k.p)) continue;
            float cout = (!change && quitte(e, k.p) ? 14 : 0) + d + e.x.entre(0, 5) + (but ? 2.2f * loin(plat(k.p), plat(*but)) - d : 0);
            if (cout > mieux) continue;
            if (net) {
                const float h = cachette(k.p, cible); cout += h > 1 ? 0 : h > .5f ? 4 : h > 0 ? 12 : but ? 22 : 45; if (loin(plat(k.p), plat(cible)) < 9) cout += 25; if (cout > mieux) continue;
                k.dos = unite(plat(cible - k.p)); k.haut = std::max(.3f, h);
            } else { const float garde = sait ? dot(k.dos, menace) : .3f; cout += 26 * (1 - std::max(garde, 0.f)) + (garde < .25f ? 40 : 0) + (k.haut < .7f ? 5 : 0); }
            if (cout > mieux) continue;
            if (V3 p = etape(ici, k.p); !passe(ici, p) || (loin(plat(p), plat(k.p)) > .3f && !passe(p, k.p))) { if (k.vehicule && !monte) cout += 6; else continue; }
            if (cout < mieux) mieux = cout, bon = k;
        }
        if (mieux > 1e8f) return false;
        e.abri = bon; e.abri.p = sur(bon.p, 0); e.aAbri = true; e.coups = 0; e.saute = 0; return true;
    }
    // Il contourne les véhicules et les pierres : par quel coin passer d'abord pour aller là.
    V3 etape(V3 ici, V3 but) const {
        ici = plat(ici); but = plat(but); const V3 h{0, .6f, 0};
        for (auto* v : veh) {
            const float a = (1 + v->longueur()) / 2, b = 1.2f; const V3 d = v->devant(), g = droite(d), c = plat(v->position()) + d * ((1 - v->longueur()) / 2); const Boite k{c, d, a + .6f, b + .65f, 3};
            // Collé à sa tôle, il s'en écarte d'abord.
            if (const V3 u = ici - c; std::fabs(dot(u, d)) < k.a && std::fabs(dot(u, g)) < k.b) { if (!coupe({c, d, a, b, 3}, ici + h, but + h)) continue; const float x = dot(u, d), z = dot(u, g); return k.b - std::fabs(z) < k.a - std::fabs(x) ? c + d * x + g * std::copysign(b + .95f, z) : c + d * std::copysign(a + .95f, x) + g * z; }
            if (const V3 w = but - c; !coupe(std::fabs(dot(w, d)) < k.a && std::fabs(dot(w, g)) < k.b ? Boite{c, d, a, b, 3} : k, ici + h, but + h)) continue;
            float mieux = 1e9f; V3 par = but;
            for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) { const V3 p = c + d * (x * (a + 1.f)) + g * (z * (b + .95f)); if (loin(p, ici) < .5f || coupe(k, ici + h, p + h)) continue; if (const float l = loin(ici, p) + loin(p, but) + (coupe(k, p + h, but + h) ? 4 : 0); l < mieux) mieux = l, par = p; }
            return par;
        }
        if (loin(ici, but) > 2 && !passe(ici, but)) {
            const V3 g = droite(unite(but - ici)); float mieux = 1e9f; V3 par = but;
            for (float k : {.5f, .25f, .75f}) for (float c : {2.f, -2.f, 4.f, -4.f, 8.f, -8.f}) { const V3 p = mele(ici, but, k) + g * c; const float l = loin(ici, p) + loin(p, but); if (l < mieux && passe(ici, p, 0) && passe(p, but)) mieux = l, par = p; }
            return par;
        }
        return but;
    }
    void courir(Esprit& e) { quitter(e); corps.tenue(e.s.qui, Tenue::Debout); e.proche_ = false; e.par = etape(pied(e), e.abri.p); e.passages = {e.par}; corps.aller(e.s.qui, e.par, true); changer(e, Court, 3 + loin(e.abri.p, pied(e)) / 2.5f); }
    void baisser(Esprit& e, bool plat_ = false) {
        corps.arreter(e.s.qui); const bool bas = e.aAbri && e.abri.haut < 1.1f;
        if (e.pas != 0 && e.aAbri) corps.aller(e.s.qui, e.abri.p, true);
        e.pas = 0;
        corps.tenue(e.s.qui, plat_ || bas || !e.aAbri ? Tenue::Couche : Tenue::Accroupi);
        if (e.idee.la()) corps.regarder(e.s.qui, sur(la(e), 1));
        e.proche_ = false; changer(e, Cache, r.cache * (e.x.entre(1.6f, 4.2f) + 6 * e.peur));
    }
    // Pour voir et tirer il se découvre le moins possible : par-dessus à genoux, puis debout, sinon d'un pas de côté.
    bool lever(Esprit& e) {
        const V3 ici = plat(e.aAbri ? e.abri.p : pied(e)), c = droite(e.idee.la() ? vers(e) : e.aAbri ? e.abri.dos : plat(corps.regard(e.s.qui))); const V3 but = e.idee.la() ? surRelief(e, la(e)) : ici + (e.aAbri ? e.abri.dos : V3{0, 0, 1}) * 150 + V3{0, 20, 0};
        const float k = e.x.un() < .5f ? 1.f : -1.f; int gene = e.saute;  // `saute` : les façons de se montrer où son canon bute dans l'abri
        for (float cote : {0.f, k * .9f, -k * .9f, k * 1.8f, -k * 1.8f}) for (auto [y, h] : {std::pair{.35f, Tenue::Couche}, {.95f, Tenue::Accroupi}, {1.6f, Tenue::Debout}}) {
            const V3 p = ici + c * cote; if (cote != 0 && (!sol(p) || !voir(sur(ici, .7f), sur(p, .7f)))) break;
            if (!voir(sur(p, y), but)) continue;
            if (const V3 a = sur(p, y - .12f), d = unite(but - a); !voir(a, a + d * 7) || gene-- > 0) continue;
            e.pas = cote; if (cote != 0) { corps.tenue(e.s.qui, Tenue::Debout); corps.aller(e.s.qui, p, false); } corps.tenue(e.s.qui, h); return true;
        }
        e.pas = 0; return false;
    }

    // Un des siens est dans sa ligne de tir.
    bool masque(const Esprit& e) const {
        const V3 o = corps.yeux(e.s.qui), b = o + unite(e.cible - o) * std::min(60.f, loin(e.cible, o));
        for (auto& c : l) if (&c != &e && corps.etat(c.s.qui) != Etat::Mort) { const V3 h = corps.yeux(c.s.qui), p = pied(c); for (float k : {.15f, .5f, 1.f}) { const V3 m = mele(p, h, k); const float u = proche(o, b, m); if (u > 0 && loin(mele(o, b, u), m) < .5f) return true; } }
        return false;
    }
    bool entiers() const { for (auto& o : l) if (o.h == HorsCombat) return false; return true; }  // un des leurs est tombé : ils ne se rassoient plus
    // Combien, à sa connaissance, tiennent encore.
    int restent(const Esprit& e) const { int n = 0; for (size_t k = 0; k < l.size(); ++k) n += !e.tombes[k]; return n; }

    // Ses premières balles passent à côté, tout près : celui qu'elles visent doit pouvoir comprendre d'où elles viennent. Resté longtemps sans tirer, il recommence.
    bool premiere(const Esprit& e) const { return r.premieres > 0 && (t > e.garde || e.salve < int(r.premieres) + (e.vu == 2 ? 3 : e.vu)); }
    // Hors de sa vue, il attend plus avant de tirer.
    float attendre(Esprit& e) const { return !premiere(e) || r.premieres <= 0 ? 0 : e.vu == 2 ? e.x.entre(1.6f, 3) : e.vu ? e.x.entre(.4f, 1.2f) : 0; }
    // 0 : il vient de le voir là ; 1 : l'autre n'a pas bougé depuis assez longtemps pour qu'il ait réglé son tir. `cadence` : il tire plus vite avant de tirer plus juste.
    float cadence(const Esprit& e) const { return r.fixe > 0 ? std::min(1.f, e.fixe * r.difficulte / r.fixe) : 0; }
    float regle(const Esprit& e) const { return premiere(e) ? 0 : cadence(e); }
    // De combien il vise plus mal, ou mieux, qu'un homme du convoi.
    static float manque(const Esprit& e) { return std::exp2(3 * (.5f - e.s.precision)); }
    void viserUnPoint(Esprit& e, bool juste) {
        const float l = loin(plat(la(e)), plat(pied(e))), f = std::min(e.idee.flou, 30.f); const float ecart = e.x.un() < .5f ? 1.f : -1.f;
        if (premiere(e)) {  // les premières passent à côté, derrière lui s'il bouge
            const float va = dot(e.idee.vitesse, droite(vers(e))), cote = std::fabs(va) > .8f ? (va > 0 ? -1.f : 1.f) : l > 60 || e.tirs ? e.cotePremier : ecart; e.cotePremier = cote;  // toujours du même côté : son arme ne balaie pas l'autre
            e.de = cote * (std::min(4.f, 1.1f + .012f * l) * e.x.entre(.85f, 1.25f) + std::min(f, 3.f)); e.haut = e.x.entre(-.35f, .2f) * std::min(4.f, .02f * l);
        }
        else if (juste) e.de = e.x.cloche() * (.05f + .25f * f), e.haut = e.x.cloche() * (.05f + .08f * std::min(f, 6.f));
        else e.de = ecart * e.x.entre(.5f, 1.6f) * (.3f + .003f * l) + e.x.cloche() * .6f * f, e.haut = e.x.cloche() * (.12f + .18f * std::min(f, 6.f));  // il couvre : assez près pour qu'on baisse la tête
        if (!juste) e.de = std::copysign(std::max(std::fabs(e.de), .75f), e.de);  // qui ne vise pas juste ne touche pas
        if (e.s.ordre >= 0) { const float k = e.s.large * manque(e); e.de *= k; e.haut *= k; if (!juste) e.de = std::copysign(std::max(std::fabs(e.de), .75f), e.de); }
        e.devance = 1 + (juste ? .25f : .5f) * e.x.cloche(); e.donne = {}; pointer(e);
    }
    // Il garde son arme sur l'autre, qui bouge : un peu devant lui, le temps que la balle arrive.
    void pointer(Esprit& e) {
        V3 p = la(e); const float l = loin(p, pied(e)); if (t - e.idee.quand < 1.5) p = p + e.idee.vitesse * ((l / 700 + .06f) * e.devance * (1 - .75f * std::clamp((l - 35) / 25, 0.f, 1.f)));  // de loin, il tire derrière quelqu'un qui court
        float de = e.de; if (e.tirs < 1) if (const float x = dot(plat(e.idee.ou - la(e)), droite(vers(e))); x * de > 0) de += std::clamp(x, -6.f, 6.f);  // l'autre s'est peut-être arrêté là où il l'a vu : la première passe derrière cette place aussi
        p = surRelief(e, p + droite(vers(e)) * de); p[1] += e.haut; if (loin(p, e.donne) < .02f + .0004f * l) return;
        e.cible = e.donne = p; corps.viser(e.s.qui, p);
    }
    // Au plus `justes` (un seul) tirent vraiment juste en même temps ; les autres les couvrent.
    bool prendre(Esprit& e) { int n = 0; for (auto& o : l) n += &o != &e && t < o.juste && capable(o); const bool pres = loin(la(e), pied(e)) < 60; if (n >= int(r.justes) || e.idee.flou > 5 || premiere(e)) return false; if (t > e.juste) e.juste = t + (pres ? e.x.entre(5, 10) : e.x.entre(12, 22)); return true; }
    // De près et à découvert, il n'a pas le temps de chercher un abri : il fait face.
    bool faireFace(Esprit& e) {
        if (!voitLa(e) || t < e.face || e.chargeur <= 0 || e.peur > .95f) return false;
        const float l = loin(la(e), pied(e)); if (l > (e.h == Fouille ? 90 : e.h == Court ? (e.fixe > 1 && e.peur < .4f ? 50 : 18) : 45 + 30 * regle(e)) || !voir(corps.yeux(e.s.qui), surRelief(e, la(e)))) return false;
        corps.arreter(e.s.qui); const V3 a = sur(pied(e), .83f); corps.tenue(e.s.qui, l < 25 || !voir(a, a + unite(surRelief(e, la(e)) - a) * 7) ? Tenue::Debout : Tenue::Accroupi); e.pas = 0; e.tempsPas = 0; e.vise = prendre(e); viserUnPoint(e, e.vise);
        e.rafale = 3 + int(e.x.un() * 3); const float attend = attendre(e); e.tirSuivant = t + e.x.entre(.45f, .9f) + attend; e.face = t + e.x.entre(5, 8) * (1 - .5f * cadence(e)); changer(e, e.vise ? Vise : Couvre, e.x.entre(2.8f, 4.2f) + attend); e.proche_ = true; return true;
    }
    // Il gagne du terrain, d'abri en abri, par le côté. Jamais tous à la fois : il en faut pour le couvrir.
    bool gagner(Esprit& e) {
        int bougent = 0, restent_ = 0; for (auto& o : this->l) if (&o != &e && capable(o) && o.dehors) (o.h == Court || o.h == Fouille ? bougent : restent_)++;
        if (!restent_ || bougent > restent_ || e.peur > .5f || !e.idee.la() || e.idee.flou > 30 || t < e.bond) return false;
        const V3 ici = plat(pied(e)), eux = plat(la(e)), m = vers(e); const float l = loin(ici, eux); if (l < 16) return false;
        V3 but = eux - m * std::max(11.f, .5f * l) + droite(m) * (e.cotePremier * std::min(28.f, .4f * l));
        for (int k = 0; k < 12 && !sol(but); ++k) but = mele(but, ici, .15f);
        if (loin(but, ici) < 6) return false;
        const Abri avant = e.abri; const bool avait = e.aAbri; e.bond = t + (e.s.ordre == 0 ? e.x.entre(3, 7) : e.x.entre(8, 16)); const V3 vise = loin(but, ici) > 24 ? ici + unite(but - ici) * 24 : but;
        if (!choisir(e, 30, true, &vise)) return false;
        if (loin(plat(e.abri.p), but) > loin(ici, but) - 4) { e.abri = avant; e.aAbri = avait; return false; }
        crier(size_t(&e - this->l.data()), Voix::Couvrez); courir(e); return true;
    }
    // L'autre s'est tu : il va voir, l'arme levée, là où il l'a vu ou entendu en dernier ; puis autour.
    bool fouiller(Esprit& e) {
        int n = 0; for (auto& o : l) n += &o != &e && o.h == Fouille; if (n >= 2 || !e.idee.la() || e.vides > 3 || !e.dehors) return false;
        const V3 ici = plat(pied(e)); V3 but = plat(la(e)); const bool pres = loin(but, ici) < 20;  // à quelques pas de lui, caché par le véhicule ou la pierre : il en fait le tour
        if (e.peur > (pres ? .7f : .4f) || (!pres && t - e.idee.quand < 9)) return false; if (e.vides) but = but + V3{e.x.cloche(), 0, e.x.cloche()} * 7;
        if (loin(but, ici) > 45) { const V3 d = unite(but - ici); but = ici + d * 30; } for (int k = 0; k < 12 && !sol(but); ++k) but = mele(but, ici, .15f);
        if (loin(but, ici) < 2.5f) { ++e.vides; return false; }
        const V3 p = etape(ici, but); if (!passe(ici, p)) { ++e.vides; return false; }
        quitter(e); e.aAbri = false; e.fuite = but; e.par = p; corps.tenue(e.s.qui, Tenue::Debout); corps.aller(e.s.qui, p, false); changer(e, Fouille, 6 + loin(p, ici) / .9f + loin(but, p) / .9f); e.tirSuivant = 0; return true;
    }
    // Quelques pas, là où ça passe ; si rien ne semble passer, il essaie quand même.
    void errer(Esprit& e) {
        const V3 ici = plat(pied(e)); V3 but = ici; float d = 0;
        for (int k = 0; k < 17; ++k) { const float a = e.x.entre(0, 6.283f); d = e.x.entre(4, 12); but = ici + V3{d * std::cos(a), 0, d * std::sin(a)}; if (sol(but) && passe(ici, but)) break; }
        quitter(e); e.aAbri = false; e.fuite = e.par = but; corps.tenue(e.s.qui, Tenue::Debout); corps.aller(e.s.qui, but, false); changer(e, Fouille, 6 + d / .9f); e.tirSuivant = 0;
    }
    // Le véhicule repart et il est devant : il court sur le côté le plus proche.
    bool degager(Esprit& e) {
        const V3 ici = plat(pied(e)); for (size_t k = 0; k < veh.size(); ++k) {
            if (!repart[k] || !veh[k]->peutRouler() || !devantLui(*veh[k], ici, 16)) continue;
            const V3 g = droite(veh[k]->devant()); const float z = dot(ici - plat(veh[k]->position()), g);
            for (float c : {4.f, 6.f, 8.f}) for (float cote : {z < 0 ? -1.f : 1.f, z < 0 ? 1.f : -1.f}) {
                const V3 but = ici + g * (cote * c); if (!sol(but) || surSaVoie(but) || !passe(ici, but)) continue;
                e.abri = {sur(but, 0), e.idee.la() ? vers(e) : g * -cote, .5f, false}; e.aAbri = true; e.ecarte = t + 3; courir(e); return true;
            }
        }
        return false;
    }
    // Il ne passe pas : une autre destination.
    void renoncer(Esprit& e) { e.avance = e.bloqueA = t; e.aide = -1; e.allonge = false; if (sEcarter(e)) return; if (choisir(e, 20, true)) courir(e); else errer(e); }
    // Bloqué contre un véhicule : il s'en éloigne d'abord, droit devant la tôle.
    bool sEcarter(Esprit& e) {
        const V3 ici = plat(pied(e)); for (auto* v : veh) {
            const V3 d = v->devant(), g = droite(d), u = ici - (plat(v->position()) + d * ((1 - v->longueur()) / 2)); const float x = dot(u, d), z = dot(u, g), a = (1 + v->longueur()) / 2; if (std::fabs(x) > a + 1.6f || std::fabs(z) > 2.8f) continue;
            const bool bout = std::fabs(x) > a; const V3 but = ici + (bout ? d * std::copysign(4.f, x) : g * std::copysign(4.f, z)); if (!sol(but)) continue;
            e.aAbri = false; e.fuite = e.par = but; corps.tenue(e.s.qui, Tenue::Debout); corps.aller(e.s.qui, but, false); changer(e, Fouille, 5); e.tirSuivant = 0; return true;
        }
        return false;
    }
    // Trop longtemps sans rien faire : il va vers la dernière place connue de l'autre, tout droit s'il peut, sinon d'abri en abri ; à défaut il change de place, ou se dresse et regarde.
    void bouger(Esprit& e) {
        e.actif = t; const V3 ici = plat(pied(e)); e.saute = 0; e.vides = 0;
        if (e.sait) {
            V3 but = plat(e.idee.la() ? la(e) : e.dernier) + V3{e.x.cloche(), 0, e.x.cloche()} * 5; const float d = loin(but, ici); if (d > 24) but = ici + unite(but - ici) * 24; for (int k = 0; k < 12 && !sol(but); ++k) but = mele(but, ici, .15f);
            const V3 par = etape(ici, but); if (d > 3 && passe(ici, par)) { quitter(e); e.aAbri = false; e.fuite = but; e.par = par; corps.tenue(e.s.qui, Tenue::Debout); corps.aller(e.s.qui, par, false); changer(e, Fouille, 6 + loin(par, ici) / .9f + loin(but, par) / .9f); e.tirSuivant = 0; return; }
            if (d > 6 && choisir(e, 30, true, &but)) { courir(e); return; }
        }
        if (choisir(e, 28, true)) { courir(e); return; }
        // Nulle part où aller qu'il n'ait déjà quitté : il reste à couvert, se montre et tire vers là où il l'a cru.
        if (e.aAbri && e.idee.la() && e.chargeur > 0 && e.peur < .8f && lever(e)) { e.tempsPas = t + std::fabs(e.pas) / 1.2f; e.vise = false; viserUnPoint(e, false); e.rafale = 2 + int(e.x.un() * 2); e.tirSuivant = t + e.x.entre(.6f, 1.2f); changer(e, Couvre, r.montre * 4); return; }
        errer(e);
    }
    // Rien depuis longtemps : il se relève et retourne près de son véhicule.
    void calmer(Esprit& e) {
        e.alerte = false; e.idee = {}; e.peur = 0; e.aAbri = false; e.vides = 0; e.coups = 0; corps.arreter(e.s.qui); corps.tenue(e.s.qui, Tenue::Debout); e.tirSuivant = 0; changer(e, Veille, 0);
    }
    void tirer(Esprit& e, bool juste) {
        const float neuf = std::exp(-float(e.tirs) / r.apprend);
        corps.tirer(e.s.qui, premiere(e) ? r.ecartVise : (juste ? r.ecartVise : r.ecartCouvre) * (1 + 1.5f * neuf + .8f * e.peur) * (juste ? (1.6f - 1.1f * regle(e)) / std::max(.2f, r.difficulte) : 1) * manque(e));
        if (t > e.garde) e.salve = 0; ++e.salve; e.garde = t + 15; ++e.tirs; --e.chargeur; e.actif = e.feu = t;
    }

    // Le premier s'arrête à la halte ; les autres derrière lui.
    void pause() {
        if (r.halte > 0) for (size_t k = 0; k < veh.size(); ++k) if (!halte[k] && veh[k]->peutRouler() && (k ? halte[k - 1] && !veh[k]->roule() : veh[k]->avancee() > r.halte - 10)) {
            bool calmes = true; for (auto& e : l) calmes &= !e.alerte; if (!calmes) return;
            halte[k] = 1; veh[k]->stopper();
        }
    }

    void penser(size_t i, float dt) {
        auto& e = l[i]; const int q = e.s.qui; const Etat etat = corps.etat(q);
        Vehicule* v = e.s.vehicule >= 0 ? veh[size_t(e.s.vehicule)] : nullptr;
        // Tombé : il ne pense plus. S'il se relève, il se remet à couvert.
        if (etat == Etat::Mort || etat == Etat::Tombe) {
            if (e.tombe < 0) { e.tombe = t; if (e.s.conducteur && !e.dehors && v) v->conducteur(false); }
            if (etat == Etat::Mort || t - e.tombe > 3) { e.h = HorsCombat; e.aAbri = false; }
            return;
        }
        if (e.tombe >= 0) { e.tombe = -1; e.peur = 1; if (e.h == HorsCombat) { e.aAbri = false; changer(e, Surpris, 1); } }
        if (e.h == Parti) return;
        // Touché sans tomber : il l'accuse, puis se remet à couvert, là où il est s'il y est déjà.
        if (const int n = corps.blessures(q); n > e.touches) { e.touches = n; e.peur = std::max(e.peur, .7f); e.alerte = true; e.nouvelle = t; if (etat == Etat::ABord && e.h == Ignore) changer(e, Surpris, e.x.entre(r.reactionMin, r.reactionMax)); if (e.dehors && e.h != Fuit) corps.arreter(q), e.mal = t + .45; }
        if (e.mal > 0 && t > e.mal) { e.mal = -1; if (e.aAbri && loin(plat(pied(e)), plat(e.abri.p)) < 2.2f) baisser(e); else if (choisir(e, 16, false)) courir(e); else baisser(e, true); return; }
        if (e.mal > 0) return;

        e.peur = std::max(0.f, e.peur - .075f * dt);
        if (!voitLa(e)) e.fixe = std::max(0.f, e.fixe - .15f * dt); else if (norme(e.idee.vitesse) > 1.5f || loin(plat(e.idee.ou), plat(e.ancre)) > 4) e.ancre = e.idee.ou, e.fixe = 0; else e.fixe += dt;
        if (e.idee.la()) {
            const double q = t - e.idee.quand; if (q > 1) e.idee.flou += r.oubli * .4f * norme(e.idee.vitesse) * dt; if (q > 6) e.idee.flou += r.oubli * (.1f + .006f * e.idee.flou) * dt; e.idee.flou = std::min(e.idee.flou, 120.f);
            if (q > 8 && e.idee.vitesse[0] != 0) e.idee.ou = la(e), e.idee.vitesse = {};
        }
        std::stable_sort(e.attend.begin(), e.attend.end(), [](auto& a, auto& b) { return a.t < b.t; });
        while (!e.attend.empty() && e.attend.front().t <= t) { const Signal s = e.attend.front(); e.attend.erase(e.attend.begin()); entendre(i, s); }
        // Il regarde autour de lui, de temps en temps : qui est à terre.
        if ((e.alerte || e.h == Veille) && t > e.regardeTout) {
            e.regardeTout = t + e.x.entre(1.2f, 2.4f); const V3 o = corps.yeux(q);
            for (size_t k = 0; k < l.size(); ++k) if (k != i && !e.tombes[k] && l[k].h == HorsCombat && loin(pied(l[k]), o) < 40 && voir(o, pied(l[k]) + V3{0, .4f, 0})) e.tombes[k] = 1, e.peur = std::min(1.f, e.peur + .12f);
        }

        const bool aBord = etat == Etat::ABord;
        if (v && v->brule() && aBord && e.h != Surpris) { corps.descendre(q); e.alerte = true; changer(e, Descend, 6); return; }
        // Quand ils ne sont plus que quelques-uns et que ça claque encore, certains s'en vont.
        if (!aBord && e.s.ordre < 0 && l.size() > 2 && e.h != Fuit && e.h != Ignore && e.h != Surpris && e.h != Descend && restent(e) <= std::max(1, int(l.size()) / 4) && t > e.doute) {
            if (e.seul < 0) e.seul = t + r.seul * e.x.entre(.6f, 1.6f);
            e.doute = t + 6; if (e.x.un() < (t > e.seul ? .5f : e.peur > .75f ? .25f : 0.f)) {
                const V3 menace = e.idee.la() ? vers(e) : V3{0, 0, 1}, c = droite(menace); const float k = e.x.un() < .5f ? 1.f : -1.f;
                e.fuite = plat(pied(e) - menace * 70 + c * (k * 60)); e.aAbri = false; corps.tenue(q, Tenue::Debout); corps.aller(q, e.fuite, true); crier(i, Voix::Repli); changer(e, Fuit, 45);
                return;
            }
        }

        if (!aBord && e.dehors && t > e.ecarte && e.h != Fuit && etat != Etat::Descend && surSaVoie(pied(e)) && degager(e)) return;
        if (!aBord && (e.h == Cherche || e.h == Cache || e.h == Fouille || e.h == Court) && faireFace(e)) return;
        if (e.idee.la()) e.dernier = e.idee.ou, e.sait = true;
        // Touché, toutes les places quittées redeviennent bonnes ; un des siens tombé, ou l'autre ailleurs qu'il ne le croyait, elles le redeviennent avec le temps.
        if (e.touches != e.tiennent) e.tiennent = e.touches, e.quittes.clear();
        if (const int n = restent(e); n != e.restaient || (e.idee.la() && e.idee.flou < 20 && loin(plat(e.idee.ou), e.marque) > 10)) { e.restaient = n; e.marque = plat(e.idee.ou); for (auto& q : e.quittes) q.change = true; }
        // why: se lever et se recoucher au même endroit comptait pour un déplacement ; un blessé restait trente secondes sur place.
        if (aBord || !e.dehors || !e.alerte || e.h == Secourt || e.h == Surpris || loin(plat(pied(e)), e.place) > 2.5f) e.actif = t, e.place = plat(pied(e));
        // Quand il a avancé pour la dernière fois : un blessé boite, il lui faut plus longtemps.
        if ((e.h != Court && e.h != Fouille) || loin(plat(pied(e)), e.pres) > .5f) e.pres = plat(pied(e)), e.avance = t;
        // En route, mais arrêté par quelque chose depuis cinq secondes : une autre destination.
        if (aBord || (e.h != Court && e.h != Fouille && e.h != Secourt) || loin(plat(pied(e)), e.bloque) > 1.5f) e.bloque = plat(pied(e)), e.bloqueA = t;
        else if (t - e.bloqueA > 5 || (t - e.avance > 2.5 && etat == Etat::Arret && (e.h == Court || (e.h == Fouille && loin(plat(pied(e)), plat(e.fuite)) > 1.6f)))) { renoncer(e); return; }
        if ((e.h == Cache || e.h == Cherche) && t - e.actif > 12 + 5 * e.peur) { bouger(e); return; }
        if (!aBord && e.dehors && entiers() && t - e.nouvelle > r.calme && (e.h == Cache || e.h == Cherche || e.h == Fouille)) { calmer(e); return; }

        switch (e.h) {
        case Ignore:
            // La halte : ils descendent l'un après l'autre et se dégourdissent ; le conducteur reste au volant. Si la route est barrée ou le véhicule en panne, tous descendent, lui aussi.
            if (!v || v->roule() || (!v->cale() && (e.s.conducteur || !halte[size_t(e.s.vehicule)]))) break;
            if (aBord) { if (e.tirSuivant <= 0) e.tirSuivant = t + e.x.entre(.8f, 4); else if (t > e.tirSuivant) { e.tirSuivant = 1e9; corps.descendre(q); } }
            else if (etat != Etat::Descend) { e.dehors = true; calmer(e); }
            break;
        case Veille:
            // Il marche de long en large près de son véhicule et regarde autour.
            if (t < e.tirSuivant) break;
            e.tirSuivant = t + e.x.entre(4, 9);
            if (const V3 ici = plat(pied(e)), chez = v ? plat(v->position()) : e.s.ordre >= 0 ? plat(e.s.chez) : ici, but = chez + V3{e.x.cloche(), 0, e.x.cloche()} * e.s.rayon; e.x.un() < .5f && loin(ici, but) > 2 && sol(but) && passe(ici, etape(ici, but))) corps.aller(q, etape(ici, but), false);
            else { const float a = e.x.entre(0, 6.283f); corps.arreter(q); corps.regarder(q, corps.yeux(q) + V3{std::cos(a), 0, std::sin(a)} * 20); }
            break;
        case Fouille: {
            const V3 ici = plat(pied(e));
            if (t > e.tirSuivant) { e.tirSuivant = t + 1.1; const V3 b = e.idee.la() ? plat(la(e)) : e.fuite, d = loin(b, ici) > 3 ? unite(b - ici) : plat(corps.regard(q)); const float a = e.x.cloche() * (loin(ici, e.fuite) < 3 ? 1.3f : .35f); const V3 w{d[0] * std::cos(a) - d[2] * std::sin(a), 0, d[0] * std::sin(a) + d[2] * std::cos(a)}; corps.viser(q, sur(ici + w * std::max(8.f, std::min(30.f, loin(b, ici))), 1)); }
            if (loin(e.par, plat(e.fuite)) > .3f && loin(ici, plat(e.par)) < .8f) { e.par = e.fuite; corps.aller(q, e.par, false); }
            if (loin(ici, plat(e.fuite)) < 1.5f && e.reveil > t + 4.5) { corps.arreter(q); e.reveil = t + 4; }
            if (t > e.reveil) { ++e.vides; if (e.vides > 3 && e.idee.la()) e.idee.flou = 1e3f; e.idee.quand = t - 9; if (choisir(e, 14, false)) courir(e); else baisser(e, true); }
            break; }
        case Surpris:
            if (t < e.reveil || etat == Etat::Descend) break;
            crier(i, Voix::Alerte); if (!aBord) e.dehors = true;
            if (aBord) { if (e.s.conducteur && v) { v->stopper(); corps.tenue(q, Tenue::Accroupi); changer(e, AuVolant, 0); } else changer(e, Descend, e.x.entre(.1f, .9f)); }
            else if (choisir(e, 40, false)) courir(e); else baisser(e, true);
            break;
        case AuVolant:
            // Il freine, laisse descendre les autres, se tasse derrière son volant ; puis il tente de sauver le véhicule.
            if (!v || !aBord) { e.dehors = true; if (choisir(e, 40, false)) courir(e); break; }
            if (e.arrete < 0) { if (!v->roule()) { e.arrete = t; e.patience = e.x.entre(r.patienceMin, r.patienceMax); } if (e.reparti) break; }
            if (!v->peutRouler()) { if (!v->roule()) { corps.descendre(q); e.dehors = true; changer(e, Descend, 5); } break; }
            if (e.reparti) {
                // Il a crié ; il n'avance que la voie libre, et freine si l'un des siens traverse. Un blessé reste couché devant lui : il descend se battre.
                if (!barree(*v, 9 + 2 * std::max(0.f, v->vitesse()))) { e.libre = t; if (!e.va && t - e.crie > 1.2) e.va = true, v->fuir(); break; }
                if (e.va) e.va = false, v->stopper();
                if (t - e.libre > 15 && !v->roule()) { repart[size_t(e.s.vehicule)] = 0; corps.descendre(q); e.dehors = true; changer(e, Descend, 5); }
                break;
            }
            if (e.arrete >= 0) {
                // Sous le feu il part plus tôt ; seul, aussi.
                // Les siens se sont calmés : rien ne presse, il reprend son attente au début.
                { bool calmes = l.size() > 1; for (auto& o : l) calmes &= &o == &e || (capable(o) && !o.alerte); if (calmes) e.arrete = t; }
                // Dernier debout, il n'attend pas derrière son volant : il prend son arme et descend se battre.
                bool seul = l.size() > 1; for (auto& o : l) seul &= &o == &e || !capable(o);  // plus personne ne lui répond
                if (seul) { if (e.dernierDebout < 0) e.dernierDebout = t + e.x.entre(8, 15); else if (t > e.dernierDebout) { corps.tenue(q, Tenue::Debout); corps.descendre(q); e.dehors = true; changer(e, Descend, 5); break; } }
                e.patience -= dt * (.6f * e.peur + (restent(e) * 2 <= int(l.size()) ? .5f : 0.f));
                if (e.idee.la() && e.idee.flou < 8 && loin(la(e), pied(e)) < 30) e.patience -= 8 * dt;  // l'autre est à côté de sa portière
                double combat = -99; for (auto& o : l) combat = std::max({combat, o.nouvelle, o.feu});  // tant qu'on se bat, il attend les siens
                if (t - e.arrete > e.patience && t - combat > 60) { e.reparti = true; e.crie = e.libre = t; repart[size_t(e.s.vehicule)] = 1; corps.tenue(q, Tenue::Debout); crier(i, Voix::Repli); }
            }
            break;
        case Descend:
            if (aBord) {
                // Le conducteur est mort et le véhicule avance encore, au ralenti : celui d'à côté serre le frein à main.
                if (v && !v->peutRouler() && t - e.depuis > 1.5 && i > 0 && l[i - 1].s.conducteur && l[i - 1].s.vehicule == e.s.vehicule) v->stopper();
                if (t >= e.reveil && (!v || std::fabs(v->vitesse()) < (t - e.depuis > 4 ? 4.5f : 1.2f))) { corps.descendre(q); e.reveil = t + 4; } break; }
            if (etat == Etat::Descend) break;
            e.dehors = true; e.bond = t + e.x.entre(10, 20);  // à terre, il commence par tenir son abri
            if (choisir(e, 40, false)) courir(e); else baisser(e, true);
            break;
        case Court: {
            const float d = loin(plat(pied(e)), plat(e.abri.p));
            if (loin(e.par, plat(e.abri.p)) > .3f && (loin(plat(pied(e)), e.par) < .6f || (etat == Etat::Arret && t - e.depuis > .5))) { 
                // why: d'un coin du camion à l'autre et retour, sans fin, quand aucun des deux ne mène à l'abri.
                const V3 p = etape(pied(e), e.abri.p); bool deja = false; if (loin(p, e.par) > 1) { if (loin(p, plat(e.abri.p)) > .3f) for (auto& x : e.passages) deja |= loin(x, p) < 1; e.passages.push_back(p); }
                if (deja) { renoncer(e); break; }
                e.par = p; corps.aller(q, e.par, true); }
            if (d < .7f || (d < 2 && etat == Etat::Arret && t - e.depuis > .5)) { e.rate = 0; baisser(e); break; }
            if (t > e.reveil && (t - e.avance > 1.5 || t - e.depuis > 3 * (e.reveil - e.depuis))) { if (++e.rate < 3 && choisir(e, 30, true)) courir(e); else { e.aAbri = false; e.rate = 0; baisser(e, true); } }
            break; }
        case Cache: {
            if (t < e.reveil) break;
            // Touché de trop près deux fois, ou découvert à cause de ce qu'il vient d'apprendre : ailleurs.
            const bool mal = !e.aAbri || (e.abri.vehicule && ![&] { std::vector<Abri> a; for (auto* w : veh) w->abris(a); for (auto& k : a) if (loin(k.p, e.abri.p) < 1) return true; return false; }()) || (e.idee.la() && e.idee.flou < 50 && (dot(e.abri.dos, vers(e)) < .2f || (!e.abri.vehicule && cachette(e.abri.p, sur(la(e), 1)) <= 0)));
            // L'autre est là, debout devant lui, et ne lui fait pas peur : il tire, il ne change pas de place.
            const bool tient = t - e.idee.vu < 3 && e.fixe > 1 && e.peur < .4f && e.coups < 2 && loin(la(e), pied(e)) < 90;
            if (!tient && (mal || e.coups >= 2 || t > e.autre + 35) && t > e.autre && e.peur < .8f) { e.autre = t + e.x.entre(8, 20); if (choisir(e, 28, true)) { crier(i, Voix::Couvrez); courir(e); break; } }
            if (!tient && (gagner(e) || fouiller(e))) break;
            // Un camarade à terre qui bouge encore, et le tireur s'est tu.
            if (e.peur < .3f && restent(e) >= 3 && e.x.un() < .35f) {
                int qui = -1; float pres = 22; for (size_t k = 0; k < l.size(); ++k) if (k != i && e.tombes[k] && corps.etat(l[k].s.qui) == Etat::Tombe) if (const float d = loin(pied(l[k]), pied(e)); d < pres) { bool deja = false; for (auto& o : l) deja |= o.aide == int(k); if (!deja) pres = d, qui = int(k); }
                if (qui >= 0) { e.aide = qui; e.aAbri = false; corps.tenue(q, Tenue::Debout); corps.aller(q, pied(l[size_t(qui)]), true); crier(i, Voix::Couvrez); changer(e, Secourt, 14); break; }
            }
            if (e.chargeur <= 0) { e.chargeur = 30; crier(i, Voix::Recharge); e.reveil = t + 3; break; }
            if (!e.idee.la() || e.idee.flou > 32) { if (!lever(e) && ++e.aveugle > 1) { e.aveugle = 0; e.coups = 2; e.autre = std::min(e.autre, t); baisser(e); break; } if (e.idee.la()) corps.regarder(q, surRelief(e, la(e))); changer(e, Cherche, r.montre * e.x.entre(1.6f, 3.4f)); break; }
            if (!lever(e)) { if (++e.aveugle > 1) e.aveugle = 0, e.coups = 2, e.autre = std::min(e.autre, t); baisser(e); break; }
            e.aveugle = 0; e.tempsPas = t + std::fabs(e.pas) / 1.2f; e.vise = prendre(e); viserUnPoint(e, e.vise); e.rafale = e.vise ? 1 + (e.x.un() < .4f) + int(2.9f * cadence(e)) : 2 + int(e.x.un() * 3); const float attend = attendre(e); e.tirSuivant = t + (e.vise ? e.x.entre(1.1f, 2.2f) * (1 - .5f * cadence(e)) : e.x.entre(.45f, 1.f)) + attend;
            changer(e, e.vise ? Vise : Couvre, r.montre * (e.vise ? 5.5f : 3.6f) * (1 + .5f * cadence(e)) + attend);
            break; }
        case Cherche:
            // Il balaie du regard autour de là où il croit que c'est.
            if (e.idee.la() && t > e.tirSuivant) { e.tirSuivant = t + .7; corps.regarder(q, surRelief(e, la(e) + droite(vers(e)) * (e.x.cloche() * .5f * e.idee.flou))); }
            if (t > e.reveil || e.peur > .6f) baisser(e);
            break;
        case Couvre: case Vise:
            if (t < e.tempsPas) break;  // le pas de côté d'abord
            if (e.tempsPas > 0) { e.tempsPas = 0; if (e.pas != 0) { corps.arreter(q); corps.viser(q, e.cible); e.reveil += 1.2; e.tirSuivant = std::max(e.tirSuivant, t + .3); } }
            if (!e.proche_ && e.peur > (e.vise ? .85f : .7f) && t - e.depuis > .4) { baisser(e); break; }
            if (voitLa(e) || e.tirs < 1) pointer(e);  // sa première balle doit passer à côté : il suit même celui qu'il ne fait qu'entendre
            // De tout près il n'attend pas que son arme soit posée sur l'autre.
            if (e.rafale > 0 && e.chargeur > 0 && t >= e.tirSuivant && (corps.pretATirer(q) || (t > e.tirSuivant + .5 && t - e.depuis > 1 && voitLa(e) && loin(la(e), pied(e)) < 45))) {
                if (e.gene) { e.gene = false; ++e.saute; e.rafale = 0; if (e.saute > 2) e.coups = 2, e.autre = std::min(e.autre, t); baisser(e); break; }
                if (masque(e)) { e.tirSuivant = t + .25; break; }
                tirer(e, e.vise); --e.rafale; e.tirSuivant = t + (e.proche_ ? e.x.entre(.22f, .5f) : e.vise ? e.x.entre(1.f, 1.6f) * (1 - .5f * cadence(e)) : e.x.entre(.14f, .3f));
                if (e.vise && e.rafale) viserUnPoint(e, true);
            }
            if (t > e.reveil || ((!e.rafale || e.chargeur <= 0) && t > e.tirSuivant)) { if (e.proche_ && choisir(e, 22, false)) courir(e); else baisser(e); }
            break;
        case Secourt: {
            const float d = loin(plat(pied(e)), plat(pied(l[size_t(e.aide)])));
            if (d < 1.4f && !e.allonge) { e.allonge = true; corps.arreter(q); corps.tenue(q, Tenue::Accroupi); corps.regarder(q, pied(l[size_t(e.aide)])); e.reveil = t + 5; }
            if (t > e.reveil || e.peur > .55f) { e.aide = -1; e.allonge = false; if (choisir(e, 40, false)) courir(e); else baisser(e, true); }
            break; }
        case Fuit:
            if (loin(plat(pied(e)), plat(e.fuite)) < 3 || t > e.reveil) { corps.arreter(q); changer(e, Parti, 0); }
            break;
        case Parti: case HorsCombat: break;
        }
    }
};

Section::Section(const Lieu& l, Corps& c, std::vector<Vehicule*> v, const std::vector<Soldat>& s, const Reglage& r, uint64_t graine) : d_(new Dedans{l, c, std::move(v), r, {}, {}, Hasard(graine), 0, c.grimpe()}) {
    d_->graine = graine; for (auto& x : s) ajouter(x);
}
void Section::ajouter(const Soldat& x) {
    auto& l = d_->l; Dedans::Esprit e; e.s = x; e.x = Hasard(d_->graine * 1000 + l.size() + 1); e.dehors = x.vehicule < 0; e.cotePremier = e.x.un() < .5f ? -1.f : 1.f; if (x.ordre >= 0) e.h = Veille, e.depuis = d_->t;
    e.tombes.assign(l.size(), 0); for (size_t k = 0; k < l.size(); ++k) e.tombes[k] = !d_->capable(l[k]);
    l.push_back(std::move(e)); for (auto& o : l) o.tombes.resize(l.size(), 0);
}
void Section::ajouter(Vehicule* v) { d_->veh.push_back(v); d_->halte.push_back(0); d_->repart.push_back(0); }
void Section::retirer(int i) { auto& e = d_->l[size_t(i)]; d_->changer(e, Parti, 0); e.aAbri = false; for (auto& o : d_->l) o.tombes[size_t(i)] = 1; }
Section::~Section() = default;
void Section::recevoir(int i, const Signal& s) { d_->l[size_t(i)].attend.push_back(s); }
void Section::penser(double t, float dt) { d_->t = t; d_->pause(); for (size_t i = 0; i < d_->l.size(); ++i) d_->penser(i, dt); }
void Section::vu(int i, int c) { d_->l[size_t(i)].vu = c; }
void Section::gene(int i) { d_->l[size_t(i)].gene = true; }
int Section::nombre() const { return int(d_->l.size()); }
bool Section::combat(int i) const { return d_->capable(d_->l[size_t(i)]); }
Section::Humeur Section::humeur(int i) const { return d_->l[size_t(i)].h; }
const Idee& Section::idee(int i) const { return d_->l[size_t(i)].idee; }
V3 Section::cible(int i) const { return d_->l[size_t(i)].cible; }
const Soldat& Section::soldat(int i) const { return d_->l[size_t(i)].s; }
const std::vector<Voix>& Section::voix() const { return d_->voix; }
float Section::alerte() const {
    float a = 0; for (auto& e : d_->l) if (d_->capable(e) && e.alerte) a = std::max(a, e.idee.la() ? .3f + .7f * std::clamp(1 - (e.idee.flou - 2) / 40, 0.f, 1.f) : .3f);
    return a;
}
}  // namespace ep
