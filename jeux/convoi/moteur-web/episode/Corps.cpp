#include "Soldats.hpp"
#include "Souffle.hpp"
#include "Siege.hpp"
#include "Balistique.hpp"
#include <algorithm>
#include <cmath>
#include <map>

namespace ep {
namespace {
constexpr int TOUS = 8;                                  // pas de la physique entre deux poses : soixante par seconde
constexpr int CHARGEUR = 30;
constexpr float COURSE = 3.2f, MARCHE = 1.3f;            // m/s
constexpr float FROLE = 25;                             // J : cinq kilos à trois mètres par seconde ; en dessous, il ne s'en ressent pas
constexpr float POIDS = 80, SOUFFLE = 2;                 // kg ; J : poussé d'un bloc à un quart de mètre par seconde, l'onde l'assomme et le couche : un kilo d'explosif à cinq mètres
constexpr float HAUT = 8;                                // m/s : ce qu'un souffle arrache ne monte pas plus vite
constexpr float MORTEL = 250, BUSTE = 40, GRAVE = 120, BRAS = 900;   // J laissés dans la tête ou le tronc pour mourir, pour tomber d'une balle, d'autre chose ou d'une jambe, d'un bras
Vec3 vec(V3 a) { return {a[0], a[1], a[2]}; }
V3 v3(Vec3 a) { return {a.GetX(), a.GetY(), a.GetZ()}; }

struct Un {
    std::shared_ptr<const Moule> m; Geste g;
    int ex = -1, arme = -1, canon = -1;
    Etat etat = Etat::Arret; Tenue tenue = Tenue::Debout;
    bool court = false, vise = false; V3 cible{};
    double reglee = -9, onde = -9; Vec3 pousse = Vec3::sZero();  // de quand date la dernière onde, et l'élan qu'elle lui a donné
    float vie = 1, dur = 1; int plein = CHARGEUR, balles = CHARGEUR; bool charge = false; int tire = -1;  // dur : fois ce qu'il encaisse ; tire : sa munition dans `autres`, -1 : celle de tous
    double percee = -9; int touches = 0;  // la dernière balle, et les balles encaissées debout
    float ecart = -1;                                     // un coup demandé, milliradians
    bool flanche = false;                                 // touché à mort, ses genoux plient
    bool souffre = false, pris = false; int perdu = -1; float terre = -9; double chute = -1;  // un membre arraché : il titube ; le premier segment qui manque ; depuis quand il est au sol ; quand il est tombé
    // À bord : le véhicule, sa place, et depuis quand il en descend.
    int vehicule = -1; Siege siege; float descend = -1; Repere avant, fige; bool ouvert = false; float attente = 0, retard = 0; int rang = 0;
    bool parti = false, attend = false; Vec3 la = Vec3::sZero(); float versOu = 0;  // `replacer` : sous terre, où il est, vers où il est tourné
    uint64_t alea = 0;
    float hasard() { alea = alea * 6364136223846793005ull + 1442695040888963407ull; return float(alea >> 40) / float(1 << 24); }
};

struct Troupe final : Soldats {
    sm::Simulation& s; std::shared_ptr<const sm::Prises> prises; std::function<void(V3, float)> voir;
    std::map<std::pair<const void*, const void*>, std::shared_ptr<Moule>> moules;
    std::vector<Un> l; std::vector<sm::Projectile> autres; sm::Projectile balle; double attend = sm::Simulation::PAS; size_t entendus = 0, ouis = 0; int monde = -1, mondeOui = -1; std::vector<std::pair<int, double>> souffles;
    // Les véhicules à l'arrêt ou presque : leur caisse, qu'un homme à pied contourne.
    struct Garee { int grain; Vec3 a, b, avant = Vec3::sZero(); bool su = false; }; std::vector<Garee> garees; std::vector<Geste::Caisse> caisses; size_t vus = 0;
    void garer(float dt) {
        auto& E = s.exemplaires(); if (vus > E.size()) vus = 0, garees.clear();
        for (; vus < E.size(); ++vus) {
            sm::EtatMachine m; if (!s.machine(int(vus), m)) continue; auto& x = E[vus]; int gros = 0; Vec3 a = Vec3::sReplicate(1e9f), b = -a;
            for (size_t i = 0; i < x.actif->morceaux.size(); ++i) { auto& k = x.actif->morceaux[i]; if (k.masse > x.actif->morceaux[size_t(gros)].masse) gros = int(i); if (k.masse > 6) for (auto& q : k.coque) if (q[1] > .35f && q[1] < 1.7f) a = Vec3::sMin(a, vec(q)), b = Vec3::sMax(b, vec(q)); }
            if (a.GetX() < b.GetX()) garees.push_back({x.premierGrain + gros, a, b});
        }
        caisses.clear();
        for (auto& g : garees) {
            const Repere r = repere(s.pose(g.grain)); const Vec3 c = r * (.5f * (g.a + g.b)); const bool va = g.su && (c - g.avant).Length() > 1.2f * dt; g.avant = c; g.su = true; Vec3 x = r.q * Vec3::sAxisX(); if (va || (r.q * Vec3::sAxisY()).GetY() < .8f) continue;
            x.SetY(0); caisses.push_back({Vec3(c.GetX(), 0, c.GetZ()), x.Normalized(), .5f * (g.b.GetX() - g.a.GetX()), .5f * (g.b.GetZ() - g.a.GetZ())});
        }
    }

    Troupe(sm::Simulation& s_, std::shared_ptr<const sm::Prises> p, std::function<void(V3, float)> f) : s(s_), prises(std::move(p)), voir(std::move(f)), balle(sm::munitions()[0]) {
        for (auto& k : sm::munitions()) if (k.nom.find("39") != std::string::npos) { balle = k; break; }
        s.quandAtteint([this](const sm::Simulation::Atteinte& a) { return atteint(a); });
    }
    ~Troupe() override { s.quandAtteint({}); }
    std::shared_ptr<const Guide> guide; void guider(std::shared_ptr<const Guide> g) override { guide = std::move(g); }
    void munition(const sm::Projectile& p) override { balle = p; }
    const sm::Projectile& sienne(const Un& u) const { return u.tire < 0 ? balle : autres[size_t(u.tire)]; }
    // Une arme qui n'est pas celle du convoi tire la sienne.
    void armer(Un& u, const std::string& arme) {
        sm::Projectile p; if (arme == "lance-roquettes") p = sm::roquette(ROQUETTE), u.plein = 1; else if (arme == "fusil-sniper") p = sm::munitions()[3], u.plein = 5; else return;
        u.balles = u.plein; for (size_t k = 0; k < autres.size(); ++k) if (autres[k].nom == p.nom) { u.tire = int(k); return; }
        u.tire = int(autres.size()); autres.push_back(p);
    }
    // Il reprend tout ailleurs, sans que son corps soit refait. Sous terre, il attend.
    bool replacer(int q, V3 ou, float cap) override {
        if (!la(q)) return false; auto& u = l[size_t(q)]; if (u.ex < 0 || !debout(u) || u.vehicule >= 0 || !s.mene(u.ex) || s.demembre(u.ex)) return false;
        s.allerA(s.tete()); const bool dort = ou[1] < terre(vec(ou)) - 20; if (!dort) ou[1] = terre(vec(ou));
        const Vec3 p = u.attend ? u.la : u.g.pieds(); const float tour = cap - (u.attend ? u.versOu : u.g.cap()); std::vector<int> tout;
        for (int e : {u.ex, u.arme}) for (int g = s.exemplaires()[size_t(e)].premierGrain, n = int(s.exemplaires()[size_t(e)].actif->morceaux.size()); n-- > 0; ++g) if (s.corps(g) >= 0) tout.push_back(g);
        s.deplacer(tout, v3(vec(ou) - p), pose(Repere{p, Quat::sRotation(Vec3::sAxisY(), tour)}), false);
        std::array<Repere, 19> os; const int h0 = grain(u, 0); for (int i = 0; i < 19; ++i) os[size_t(i)] = repere(s.pose(h0 + i));
        u.la = vec(ou); u.versOu = cap; u.attend = dort; u.g = Geste{}; u.g.commencer(u.m, os, cap, &s.dehors().relief);
        if (dort) { sm::Simulation::Mene m; for (size_t i = 0; i < 19; ++i) m.os[i] = pose(os[i]); m.arme = s.pose(s.exemplaires()[size_t(u.arme)].premierGrain); s.mener(u.ex, m, 1e-3); }
        u.etat = Etat::Arret; u.tenue = Tenue::Debout; u.court = u.vise = u.charge = false; u.reglee = u.onde = u.percee = -9; u.vie = u.dur = 1; u.balles = u.plein; u.touches = 0; u.ecart = -1; return true;
    }
    void vigueur(int q, float f) override { if (la(q)) l[size_t(q)].dur = std::max(f, .02f); }
    void retirer(int q) override {
        if (!la(q)) return; auto& u = l[size_t(q)]; if (u.vehicule >= 0) { s.embarquer(u.ex, -1); s.embarquer(u.arme, -1); u.vehicule = -1; }
        u.etat = Etat::Mort; u.flanche = u.souffre = false; u.terre = -9; u.ecart = -1; u.perdu = std::max(u.perdu, 0); s.rendre(u.ex); s.effacer(grain(u, 0), sm::Part::Objet, false); s.effacer(s.exemplaires()[size_t(u.arme)].premierGrain, sm::Part::Objet, false); u.parti = true;
    }

    float terre(Vec3 p) const { auto& f = s.dehors().relief; return f ? f(p.GetX(), p.GetZ()) : 0; }
    bool grimpe() const { return true; }
    int ajouter(const Modele& soldat, const Modele& arme, V3 ou, float cap) override { ou[1] = terre(vec(ou)); return dresser(soldat, arme, ou, cap); }
    int dresser(const Modele& soldat, const Modele& arme, V3 ou, float cap) {
        auto& m = moules[{soldat.actif, arme.actif}]; if (!m) m = Moule::lire(*soldat.actif, *arme.actif, prises); if (!m) return -1;
        // L'arme d'abord, là où ses mains l'attendent : la posture de sa fiche les y referme.
        Un u; u.m = m; armer(u, arme.actif->id); const Repere ici{vec(ou), Quat::sRotation(Vec3::sAxisY(), cap)};
        if ((u.arme = s.ajouter(arme.type, pose(ici * m->repos.arme))) < 0) return -1;
        if ((u.ex = s.ajouter(soldat.type, pose(ici), 1, true, false, arme.actif->id + "-repos")) < 0) { s.effacer(s.exemplaires()[size_t(u.arme)].premierGrain, sm::Part::Objet); return -1; }
        s.allerA(s.tete());
        const int g0 = s.exemplaires()[size_t(u.arme)].premierGrain; float long_ = 0;
        for (size_t i = 0; i < arme.actif->morceaux.size(); ++i) { const auto& k = arme.actif->morceaux[i]; if (arme.actif->pieces[size_t(k.piece)].id != "canon") continue; float a = 1e9f, b = -1e9f; for (auto& q : k.coque) a = std::min(a, q[0]), b = std::max(b, q[0]); if (b - a > long_) long_ = b - a, u.canon = g0 + int(i); }
        V3 bouche, axe; const Repere tenue = ici * m->repos.arme;
        if (u.canon >= 0 && s.ame(u.canon, v3(tenue.q * Vec3::sAxisX()), bouche, axe)) { m->bouche = tenue.inverse() * vec(bouche); m->axe = (tenue.q.Conjugated() * vec(axe)).Normalized(); }
        std::array<Repere, 19> la; const int h0 = s.exemplaires()[size_t(u.ex)].premierGrain; for (int i = 0; i < 19; ++i) la[size_t(i)] = repere(s.pose(h0 + i));
        u.g.commencer(m, la, cap, &s.dehors().relief); u.alea = uint64_t(u.ex) * 7919 + 17; l.push_back(std::move(u)); return int(l.size()) - 1;
    }
    // Assis dès la première image, à la place qu'il occupera tant que rien ne l'en sort.
    int ajouterABord(const Modele& soldat, const Modele& arme, int vehicule, Place place, int rang) override {
        if (vehicule < 0 || size_t(vehicule) >= s.exemplaires().size()) return -1;
        auto& m = moules[{soldat.actif, arme.actif}]; if (!m) m = Moule::lire(*soldat.actif, *arme.actif, prises); if (!m) return -1;
        Siege g; if (!Siege::lire(*m, *s.exemplaires()[size_t(vehicule)].actif, place, rang, g)) return -1;
        s.allerA(s.tete()); const Repere V = porteur(vehicule, g); const Vec3 h = V * (g.os[0] * m->corps.lien[0]), x = V.q * Vec3::sAxisX();
        const int q = dresser(soldat, arme, v3(h - Vec3(0, m->corps.lien[0].GetY(), 0)), std::atan2(-x.GetZ(), x.GetX())); if (q < 0) return -1;
        auto& u = l[size_t(q)]; u.vehicule = vehicule; u.siege = std::move(g); u.rang = rang; u.avant = V; u.etat = Etat::ABord; s.embarquer(u.ex, vehicule); s.embarquer(u.arme, vehicule);
        asseoir(u, V, 1.f / 60); s.mener(u.ex, u.g.mene(), sm::Simulation::PAS); return q;
    }
    Repere porteur(int vehicule, const Siege& g) const { return repere(s.pose(s.exemplaires()[size_t(vehicule)].premierGrain + g.assise)); }
    void asseoir(Un& u, const Repere& V, float dt) { std::array<Repere, 19> os; for (size_t i = 0; i < 19; ++i) os[i] = V * u.siege.os[i]; u.g.incarner(os, V * u.siege.arme, u.siege.volant ? 0.f : 2.f, dt); }
    // À bord, puis hors du véhicule par son côté ; faux quand il a les deux pieds au sol.
    bool transporter(Un& u, float dt) {
        s.allerA(s.tete()); const Repere la = porteur(u.vehicule, u.siege), V = la * (u.avant.inverse() * la); u.avant = la;  // où le véhicule sera quand ce geste sera fait
        if (u.descend < 0) { asseoir(u, V, dt); return true; }
        if (u.retard > 0) { u.retard -= dt; asseoir(u, V, dt); return true; }  // chacun à son moment
        // Sa portière d'abord, ou le hayon : il ne passe que lorsqu'elle est ouverte.
        if (u.siege.ouverture >= 0 && !u.ouvert) {
            float part = 0; u.ouvert = !s.battre(u.vehicule, u.siege.ouverture, u.siege.banc ? 2.2f : 3.2f, part) || part > (u.siege.banc ? .6f : .85f) || u.attente > 1.8f;
            u.attente += dt; if (!u.ouvert) { asseoir(u, V, dt); return true; }
        }
        u.descend += dt; const float t = u.descend, fin = u.siege.duree(); if (t >= fin) { u.g.debarquer(); s.embarquer(u.ex, -1); s.embarquer(u.arme, -1); u.vehicule = -1; return false; }
        // En l'air, le véhicule ne l'emmène plus : il retombe au sol, là où il l'a quitté.
        Repere R = V; if (t < u.siege.vide) u.fige = V; else { const Vec3 x = u.fige.q * Vec3::sAxisX(); const Repere sol{Vec3(u.fige.p.GetX(), terre(u.fige.p), u.fige.p.GetZ()), Quat::sRotation(Vec3::sAxisY(), std::atan2(-x.GetZ(), x.GetX()))}; R = mele(u.fige, sol, std::min(1.f, (t - u.siege.vide) / .3f)); }
        Vec3 main = Vec3::sZero(); float tient = 0; auto os = u.siege.descendre(*u.m, t, &main, &tient); for (auto& o : os) o = R * o;
        const float leve = 1 - std::min(1.f, t / .45f); u.g.incarner(os, R * u.siege.arme, u.siege.volant ? std::min(1.f, t / .4f) : 1 + leve, dt, R * main, tient); return true;
    }
    int nombre() const override { return int(l.size()); }
    int arme(int q) const override { return l[size_t(q)].arme; }
    int balles(int q) const override { return l[size_t(q)].balles; }

    bool la(int q) const { return q >= 0 && size_t(q) < l.size(); }
    bool debout(const Un& u) const { return u.etat != Etat::Tombe && u.etat != Etat::Mort; }
    int grain(const Un& u, int segment) const { return s.exemplaires()[size_t(u.ex)].premierGrain + segment; }

    void aller(int q, V3 ou, bool court) override { if (!la(q)) return; auto& u = l[size_t(q)]; u.court = court; u.g.aller(vec(ou), court ? COURSE : MARCHE); }
    void humeur(int q, Humeur h) override { if (la(q)) l[size_t(q)].g.humeur(h == Humeur::Calme ? Geste::Humeur::Calme : h == Humeur::Recherche ? Geste::Humeur::Recherche : Geste::Humeur::Combat); }
    void arreter(int q) override { if (la(q)) l[size_t(q)].g.arreter(); }
    void tenue(int q, Tenue t) override { if (la(q)) l[size_t(q)].tenue = t, l[size_t(q)].g.baisser(t == Tenue::Debout ? Geste::Bas::Debout : t == Tenue::Accroupi ? Geste::Bas::Genou : Geste::Bas::Ventre); }
    void regarder(int q, V3 ou) override { if (!la(q)) return; auto& u = l[size_t(q)]; const Vec3 p = vec(ou); u.vise = false; u.g.viser(nullptr); u.g.regarder(&p); }
    void viser(int q, V3 ou) override { if (!la(q)) return; auto& u = l[size_t(q)]; const Vec3 p = vec(ou); if (!u.vise || (vec(u.cible) - p).LengthSq() > 1) u.reglee = -9; u.vise = true; u.cible = ou; u.g.viser(&p); }
    bool pretATirer(int q) const override { return la(q) && l[size_t(q)].vehicule < 0 && debout(l[size_t(q)]) && l[size_t(q)].canon >= 0 && l[size_t(q)].balles > 0 && l[size_t(q)].g.pret(); }
    void tirer(int q, float ecart) override { if (la(q) && debout(l[size_t(q)]) && l[size_t(q)].balles > 0) l[size_t(q)].ecart = std::max(0.f, ecart); }
    void descendre(int q) override {
        if (!la(q)) return; auto& u = l[size_t(q)]; if (u.etat != Etat::ABord) return;
        u.etat = Etat::Descend; u.descend = 0; u.attente = 0; u.retard = u.siege.banc ? .85f * float(u.rang) + .3f * u.hasard() : .45f * u.hasard(); u.ouvert = false; if (u.siege.ouverture >= 0) s.deverrouiller(u.vehicule, u.siege.ouverture);
    }
    Etat etat(int q) const override { return la(q) ? l[size_t(q)].etat : Etat::Mort; }
    int blessures(int q) const override { return la(q) ? l[size_t(q)].touches : 0; }
    int exemplaire(int q) const override { return la(q) ? l[size_t(q)].ex : -1; }
    V3 position(int q) const override { if (!la(q) || l[size_t(q)].parti) return {}; auto& u = l[size_t(q)]; if (u.vehicule >= 0) { const Vec3 p = u.g.os()[0] * u.m->corps.lien[0]; return {p.GetX(), std::max(terre(p), p.GetY() - .5f), p.GetZ()}; } if (debout(u)) return v3(u.g.pieds()); V3 p = s.positionTete(grain(u, 0)); p[1] = terre(vec(p)); return p; }
    V3 yeux(int q) const override { if (!la(q) || l[size_t(q)].parti) return {}; auto& u = l[size_t(q)]; return debout(u) ? v3(u.g.yeux()) : s.positionTete(grain(u, 4)); }
    V3 regard(int q) const override { return la(q) ? v3(l[size_t(q)].g.regard()) : V3{1, 0, 0}; }

    // why: comptées en pas de la physique, ses poses allaient deux fois trop lentement quand le noyau double la durée des siens
    void avancer(double h) override {
        borner(); if ((attend -= h) > .5 * sm::Simulation::PAS) return; attend = std::max(attend, 0.) + TOUS * sm::Simulation::PAS;
        constexpr float dt = float(TOUS * sm::Simulation::PAS); s.allerA(s.tete()); eclats(); garer(dt); for (auto& u : l) u.g.contourner(&caisses), u.g.guider(guide.get()), u.g.murs(s.decor().get());
        for (auto& u : l) {
            if (u.perdu < 0 && !s.mene(u.ex) && s.demembre(u.ex)) perdre(u);
            if (u.souffre) { u.souffre = (s.mene(u.ex) || !u.pris) && u.g.souffrir(dt) && s.mener(u.ex, u.g.mene(), dt); u.pris = true; if (!u.souffre) s.rendre(u.ex), u.terre = 0; }
            else if (u.terre > -1 && !u.flanche) agoniser(u, dt);
            if (u.flanche) { u.flanche = u.g.flancher(dt) && s.mener(u.ex, u.g.mene(), dt); if (!u.flanche) { s.rendre(u.ex); if (u.perdu >= 0) u.terre = -.35f; } }
            if (!debout(u) || u.attend) { u.ecart = -1; continue; }
            if (u.vehicule >= 0) { u.ecart = -1; if (transporter(u, dt)) { if (!s.mener(u.ex, u.g.mene(), dt)) tomber(u); continue; } u.etat = Etat::Arret; }
            if (u.ecart >= 0) feu(u);
            // Son chargeur vide, il en met un autre ; plein quand sa main revient sur l'arme.
            if (u.charge && !u.g.recharge()) u.charge = false, u.balles = u.plein;
            if (u.balles <= 0 && !u.charge) u.charge = true, u.g.recharger();
            // La hausse : de combien lever le canon pour que la balle retombe sur ce qu'il vise.
            if (u.vise && s.tete() - u.reglee > .7) {
                const Vec3 d = vec(u.cible) - u.g.yeux(); const auto r = sm::regler(sienne(u), s.dehors(), std::max(5.f, d.Length())); u.reglee = s.tete();
                if (r.atteint) u.g.hausse(r.hausse, r.cote); else u.g.hausse(0, 0);
            }
            u.g.avancer(dt);
            if (!s.mener(u.ex, u.g.mene(), dt)) { tomber(u); continue; }
            const float v = u.g.vitesse(); u.etat = v > 2.1f ? Etat::Court : v > .2f ? Etat::Marche : Etat::Arret;
        }
    }
    // Une vraie balle, dans l'axe où pointe son canon à cet instant.
    void feu(Un& u) {
        s.allerA(s.tete()); V3 o, d; const Vec3 vers = u.g.arme().q * u.m->axe;
        if (u.canon < 0 || !s.ame(u.canon, v3(vers), o, d)) { u.ecart = -1; return; }
        const float a = 6.2831853f * u.hasard(), e = .001f * u.ecart * std::sqrt(-2 * std::log(std::max(1e-4f, 1 - u.hasard()))) * .7071f; u.ecart = -1;
        const Vec3 D = vec(d).Normalized(), x = D.Cross(Vec3::sAxisY()).NormalizedOr(Vec3::sAxisZ()), y = x.Cross(D), T = (D + x * (e * std::cos(a)) + y * (e * std::sin(a))).Normalized();
        s.tirer(v3(vec(o) + D * .02f), v3(T), sienne(u), u.canon);
        const float J = s.flamber(u.canon, d, sienne(u)); if (J > 0 && voir) voir(o, J);
        u.g.reculer(1); --u.balles;
    }
    // Le coup lui a pris un membre. Un bras : il titube. Une jambe : il s'écroule de ce côté, puis se traîne. Le tronc atteint ou une explosion : rien de plus que sa chute.
    void perdre(Un& u) {
        const int g0 = grain(u, 0); int seg = -1, membres = 0; for (int m : {5, 9, 12, 16}) { int k = 0; const int n = m == 5 || m == 12 ? 4 : 3; while (k < n && !s.manque(u.ex, m + k)) ++k; if (k < n) ++membres, seg = m + k; }
        for (int k = 0; k < 5; ++k) if (s.manque(u.ex, k)) membres = 9;
        float tronc = 0, tout = 0; Vec3 d = Vec3::sZero(); if (auto* t = s.dernierTir()) for (auto& x : t->traversees) { auto& g = s.grains()[size_t(x.grain)]; if (g.exemplaire != u.ex || !g.segment()) continue; tout += x.energie; if (g.morceau < 5) tronc += x.energie; d = vec(x.p1) - vec(x.p0); }
        const bool abord = u.vehicule >= 0, tenait = debout(u) || s.tete() - u.chute < .05; tomber(u); u.perdu = std::max(seg, 0); u.pris = u.flanche = false; if (!tenait) return;  // il était déjà à terre
        u.etat = Etat::Tombe; if (membres != 1 || tout <= 0 || tronc > BUSTE || abord || g0 < 0) { if (membres > 1 || tronc > BUSTE) u.etat = Etat::Mort; return; }
        const bool jambe = (seg >= 9 && seg <= 11) || seg >= 16; d = d.NormalizedOr(Vec3::sZero()) * 6;
        if (jambe) u.g.lacher(seg, d), u.flanche = true; else u.g.perdre(seg, d), u.souffre = true;
    }
    void agoniser(Un& u, float dt) {
        u.terre += dt; if (s.mene(u.ex)) return; bool vit = false;
        for (int m = 1; m < 19; ++m) if (!s.manque(u.ex, m)) { Quat q; float part = 0; vit = Geste::agoniser(u.perdu, u.terre, m, q, part); s.crisper(u.ex, m, pose(Repere{Vec3::sZero(), q}), vit ? part : 0); }
        const bool jambe = (u.perdu >= 9 && u.perdu <= 11) || u.perdu >= 16;
        if (vit && jambe && u.terre > .8f) { Vec3 d = vec(s.positionTete(grain(u, 4))) - vec(s.positionTete(grain(u, 0))); d.SetY(0); if (d.Length() > .3f) { const float o = std::sin(4.8f * u.terre); if (o > 0) s.trainer(u.ex, v3(d.Normalized()), .42f * o * std::min(1.f, (7 - u.terre) / 2), 620, dt); } }
        if (!vit) u.terre = -9, u.etat = Etat::Mort;
    }
    // Ce qu'un souffle arrache part à une allure d'homme projeté. why: l'onde poussait une tête de quelques kilos à plus de cent mètres par seconde ; on la voyait disparaître.
    void borner() {
        if (s.monde() != mondeOui) mondeOui = s.monde(), ouis = 0, souffles.clear();
        auto& B = s.bruits(); const size_t n0 = s.premierBruit(); const size_t debut = std::max(ouis, n0); ouis = n0 + B.size();
        for (size_t i = debut; i < n0 + B.size(); ++i) if (const auto& b = B[i - n0]; b.genre == sm::Bruit::Explose && b.energie > 0)
            for (auto& u : l) if (!u.parti && (vec(s.positionTete(grain(u, 0))) - vec(b.p)).Length() < SECOUE * portee(b.energie) + 2) souffles.push_back({u.ex, s.tete() + .25});
        if (souffles.empty()) return;
        std::erase_if(souffles, [&](auto& x) { return x.second < s.tete(); });
        std::map<int, std::pair<Vec3, std::array<int, 3>>> vite;  // corps : la somme des vitesses de ses grains, leur nombre, un d'eux, et s'il tient au tronc
        auto& G = s.grains(); for (size_t i = 0; i < G.size(); ++i) if (std::any_of(souffles.begin(), souffles.end(), [&](auto& x) { return x.first == G[i].exemplaire; })) if (const int c = s.corps(int(i)); c >= 0) {
            auto [it, neuf] = vite.try_emplace(c, Vec3::sZero(), std::array<int, 3>{0, int(i), 0}); it->second.first += vec(s.vitesseTete(int(i))); ++it->second.second[0]; it->second.second[2] |= G[i].morceau < 3;
        }
        for (auto& [c, x] : vite) { const Vec3 v = x.first / float(x.second[0]); const float V = v.Length(), au = x.second[2] ? 12.f : 20.f; Vec3 w = V > au ? v * (au / V) : v; w.SetY(std::min(w.GetY(), HAUT)); if (w != v) s.elan({x.second[1]}, v3(w - v), {}, false); }
    }
    // Ce qui vient d'éclater. why: l'onde seule le couchait à trois mètres et demi et ne lui faisait rien au-delà ; les éclats, que le noyau ne lance pas, portent plus loin qu'elle. Ce qui est entre eux deux l'en protège.
    void eclats() {
        if (s.monde() != monde) monde = s.monde(), entendus = 0;
        auto& B = s.bruits(); const size_t n0 = s.premierBruit(); const size_t debut = std::max(entendus, n0); entendus = n0 + B.size();
        for (size_t i = debut; i < n0 + B.size(); ++i) if (const auto b = B[i - n0]; b.genre == sm::Bruit::Explose && b.energie > 0) for (auto& u : l) if (u.etat != Etat::Mort) {
            const Vec3 p = vec(b.p); if ((vec(s.positionTete(grain(u, 0))) - p).Length() > SECOUE * portee(b.energie) + 2) continue;
            const V3 la[] = {s.positionTete(grain(u, 4)), s.positionTete(grain(u, 2)), s.positionTete(grain(u, 0)), s.positionTete(grain(u, 10)), s.positionTete(grain(u, 17))};
            const float loin = ressenti(s, b.p, b.energie, la, u.ex, u.arme) * (u.dur == 1 ? 1.f : std::cbrt(u.dur)); Vec3 vers = vec(la[1]) - p; vers.SetY(0); vers = vers.NormalizedOr(Vec3::sAxisX());
            if (loin > SECOUE) continue;
            if (loin > RENVERSE) { if (debout(u) && !u.flanche) u.vie = std::max(.05f, u.vie - .3f * (SECOUE - loin) / (SECOUE - RENVERSE)), u.g.sursauter(60 * vers, 19); continue; }
            const bool tenait = debout(u) || u.flanche || u.souffre; u.vie = loin > TUE ? std::min(u.vie, .1f) : 0; if (u.souffre) u.terre = 0; u.flanche = u.souffre = false; tomber(u); if (loin <= TUE) u.etat = Etat::Mort, u.perdu = std::max(u.perdu, 0), u.terre = -9;  // tué net : ce qui lui manque n'y change plus rien
            if (!tenait) continue;
            s.rendre(u.ex); std::vector<int> tout; for (int k = 0; k < 19; ++k) tout.push_back(grain(u, k)); s.elan(tout, v3(vers * (3.f - .4f * loin) + Vec3(0, .6f, 0)), {}, false);
        }
    }
    void tomber(Un& u) { if (u.chute < 0) u.chute = s.tete(); if (u.etat != Etat::Mort) u.etat = Etat::Tombe; if (u.vehicule >= 0) { s.embarquer(u.ex, -1); s.embarquer(u.arme, -1); u.vehicule = -1; } }
    // Ce que la balle arrêtée par l'arme aurait touché : la tête, le tronc, ou rien (19).
    int derriere(const Un& u, const sm::Simulation::Atteinte& a) const {
        const Vec3 o = vec(a.ou), d = vec(a.elan).NormalizedOr(Vec3::sZero()); int qui = 19; float pres = 1e9f;
        for (int k = 0; k <= 4; ++k) { const Vec3 e = vec(s.positionTete(grain(u, k))) - o; const float l = e.Dot(d), r = (e - l * d).Length() / (k == 4 ? .13f : k == 3 ? .09f : .19f); if (l > 0 && r < 1 && r < pres) pres = r, qui = k; }
        return qui;
    }
    sm::Simulation::Sort atteint(const sm::Simulation::Atteinte& a) {
        using S = sm::Simulation::Sort; using A = sm::Simulation::Atteinte;
        for (auto& u : l) if (u.ex == a.exemplaire) {
            if (!debout(u)) { if ((u.flanche && a.cause == A::Balle) || ((u.souffre || u.perdu >= 0) && a.cause == A::Choc && a.energie < 60)) return S::Mene; u.flanche = u.souffre = false; u.terre = -9; return S::Tombe; }  // son arme et son bras qui tombent ne le renversent pas
            // Son arme arrête la balle devant sa poitrine : le coup et les éclats l'atteignent là où elle allait. why: une balle de précision au buste, encaissée sans un geste, passe pour un tir volé
            const int m = a.cause == A::Balle && a.segment == 19 && a.energie > 1000 ? derriere(u, a) : a.segment; const bool tronc = m <= 4, jambe = (m >= 9 && m <= 11) || (m >= 16 && m <= 18);
            // why: un frottement contre une tôle est rendu à chaque pas ; compté chaque fois, il le tuait en une demi-minute sans une balle, et le faisait sursauter sans fin
            if (a.cause == A::Choc && a.energie < FROLE) return S::Mene;
            // L'onde met quelques pas à passer sur lui : l'élan qu'elle lui donne s'ajoute.
            float recu = a.energie; if (a.cause == A::Souffle) { if (s.tete() - u.onde > .1) u.pousse = Vec3::sZero(); u.onde = s.tete(); u.pousse += vec(a.elan); recu = u.pousse.LengthSq() / (2 * POIDS); }
            float tient = a.cause == A::Souffle ? SOUFFLE : a.cause == A::Choc ? 60 : m == 19 ? 1e9f : tronc ? (a.cause == A::Balle ? BUSTE : GRAVE) : jambe ? .6f * GRAVE : BRAS;
            if (u.dur != 1) tient *= u.dur;
            if (a.cause == A::Balle && m < 19) u.vie -= a.energie / u.dur / (tronc ? MORTEL : jambe ? 2500.f : 4000.f);
            else if (a.cause != A::Balle) u.vie -= a.energie / u.dur / 4000;
            if (u.vie <= 0 || recu >= tient) {
                if (u.vie <= 0) u.etat = Etat::Mort;
                const bool plie = a.cause == A::Balle && u.vehicule < 0; tomber(u); if (!plie) return S::Tombe;  // un choc, un souffle l'emportent d'un bloc
                u.g.lacher(m, vec(a.elan)); u.flanche = true; return S::Mene;
            }
            if (jambe && a.cause == A::Balle) u.g.boiter(m >= 16);
            if (a.cause != A::Balle) { u.g.sursauter(vec(a.elan), 19); return S::Mene; }
            // La même balle qui ressort de sa manche un pas plus tard n'est pas une deuxième blessure.
            if (s.tete() - u.percee < .1 || a.energie < 1) return S::Mene;
            u.percee = s.tete(); u.g.sursauter(vec(a.elan), m); ++u.touches; return S::Mene;
        }
        return S::Tombe;
    }
};
}  // namespace

std::unique_ptr<Soldats> soldats(sm::Simulation& s, std::span<const char> mouvements, std::function<void(V3, float)> voir) {
    auto p = sm::Prises::lire(mouvements); if (!p) return nullptr;
    return std::make_unique<Troupe>(s, std::move(p), std::move(voir));
}
}  // namespace ep
