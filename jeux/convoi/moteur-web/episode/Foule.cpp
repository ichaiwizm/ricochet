#include "Foule.hpp"
#include "Balistique.hpp"
#include "Equipe.hpp"
#include "Outils.hpp"
#include "Souffle.hpp"
#include "Terrain.hpp"
#include <chrono>
#include <map>
#include <climits>

namespace ep {
namespace {
constexpr int BLOC = 512;                                 // hommes d'un même morceau de travail : ce que l'un d'eux produit se range dans l'ordre des morceaux, quel que soit le fil qui l'a fait
constexpr int TOUR = 6;                                   // pas entre deux regards d'un homme sur ses voisins ; un sur deux, il réfléchit
constexpr float COURSE = 3.4f, MARCHE = 1.35f, FOULEE = 1.537f, BOND = 2.355f;   // m/s ; m : deux pas en marchant, en courant
constexpr float CASE = 1.5f, ECART = 1.05f;               // m : les cases où l'on cherche ses voisins, et la place que chacun garde
constexpr float VUE = 140, VUE_TIREUR = 260;              // m : d'où il tire
constexpr int EN_VOL = 8; constexpr float CADENCE = 9;    // vraies balles vers le joueur : en l'air à la fois, et par seconde
constexpr int JUSTES = 2;                                 // combien, au plus, visent vraiment le joueur en même temps ; les autres tirent à côté
constexpr float OUBLI = 8;                                // s sans tirer sur lui : le prochain coup est de nouveau un avertissement
constexpr float ROQUETTES = 1.6f;                         // s au moins entre deux
constexpr size_t TRAITS = 4096, SANGS = 512, CHUTES = 4096;
constexpr double GARDE = 2;                               // s : ce que les listes gardent
constexpr float PRES = 48;                                // m : au-delà, personne n'a besoin d'un vrai corps

struct Ame {                                              // ce que l'image n'a pas à lire
    float vx = 0, vz = 0, sx = 0, sz = 0;                 // son allure ; ce qui l'écarte de ses voisins
    float ax = 0, az = 0, large = 20;                     // la place qu'on lui a donnée
    float bx = 0, bz = 0, wx = 0, wz = 0, cx = 0, cz = 0, dx = 0, dz = 0;  // où il va de lui-même, sans suivre le champ ; et le point qu'il doit d'abord rejoindre, s'il y a quelque chose à contourner ; où était sa cible au dernier regard ; par où l'emmène le champ
    float vie = 1, precision = .5f, loin = 60;            // à quelle distance il s'arrête pour tirer
    float tir = 0, peur = 0, poste = 0, coince = 0, bras = 0, haut = 0, tourne = 0;  // quand il tirera ; jusqu'à quand il se baisse, tient ce poste, contourne, garde ce geste ; en l'air : m/s vers le haut, rad/s
    int cible = -2, abri = -1, corps = -1;                // -1 : le joueur ; -2 : personne
    uint32_t alea = 1; double surLui = -99;               // quand il a tiré sur le joueur
    float garde = -1, repos = 0, cote = 1.2f, avance = 1; // jusqu'à quand il se souvient de lui avoir tiré dessus, avant quand il ne revise pas juste ; m : à combien de lui, et devant ou derrière, tombe ce qu'il tire à côté
    int8_t avertit = 1;                                   // les coups qu'il doit encore manquer avant d'avoir le droit de le toucher
    int16_t reste = 3, chargeur = 30;                     // les coups de cette rafale ; ceux du chargeur
    uint8_t mission = 0, voit = 0, veut = Homme::Arret, suit = 0, veutAbri = 0, court = 1, mort = 0, bute = 0, colle = 0;  // bute : quelque chose l'arrête ; colle : trop près d'un mur pour épauler
    uint32_t tire() { alea ^= alea << 13; alea ^= alea >> 17; return alea ^= alea << 5; }
    float un() { return float(tire() >> 8) / float(1 << 24); }
    float entre(float a, float b) { return a + (b - a) * un(); }
    float cloche() { return (un() + un() + un() - 1.5f) * 2; }  // écart type 1
};
uint32_t brouille(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return (x ^ (x >> 16)) | 1; }
float tour(float a) { return a - 6.2831853f * std::round(a / 6.2831853f); }
float hautDe(int etat) { return etat == Homme::Ventre ? .38f : etat == Homme::Genou ? 1.2f : 1.75f; }
}  // namespace

struct Foule::Dedans {
    static constexpr float PAS = Foule::PAS;              // why: Simulation en a un aussi, celui de la physique
    const Lieu& lieu; sm::Simulation& s; Vrais v; Hasard x{1};
    std::shared_ptr<Carte> carte = std::make_shared<Carte>(); Carte& sol = *carte; Equipe equipe; Champ champ[2];           // champ[camp] : vers qui ce camp marche
    std::vector<Homme> h; std::vector<Ame> a;
    std::vector<uint32_t> cases, dans; int nx = 0, nz = 0;  // les vivants rangés par case : cases[c] à cases[c + 1] dans `dans`
    std::vector<int> libres, morts; size_t vieux = 0;     // places vides ; les morts dans l'ordre, le plus ancien en `vieux`
    std::vector<Trait> traits; std::vector<Sang> sangs; std::vector<Chute> chutes; uint64_t tombes = 0;
    std::vector<int> pris; std::vector<V3> chez; std::vector<char> bon;  // de chaque abri : l'homme qui l'a, -1 ; où l'on s'y tient sans toucher la pierre ; on peut y aller
    struct Coup { int qui; V3 de; }; struct Sortie { std::vector<Coup> coups; }; std::vector<Sortie> sorties;
    struct Vol { size_t rang; double t; int camp; int perce = 0; bool mienne = false, lue = false; std::vector<int> deja; }; std::vector<Vol> vols; size_t connus = 0, entendus = 0; int monde = -1;
    struct Fusee { V3 a, b; double t0, t1; int camp; }; std::vector<Fusee> fusees; double derniereFusee = -9;
    // Un vrai corps : son rang dans Soldats, l'homme qui l'a, -1 s'il attend sous terre ; `mort` : quand il est tombé, -1 s'il tient.
    struct Vrai { int qui, homme = -1; uint8_t genre = 0; double mort = -1, couche = -9; int blesse = -1; bool onde = false; V3 choc{}; float force = 0; }; std::vector<Vrai> bassin;  // blesse : la dernière balle entrée en lui ; onde : la dernière explosion qui l'a secoué, s'il en meurt plus tard
    std::vector<Atteint> atteints; std::vector<std::pair<V3, double>> eclatees; int cibleVrais = 0, chauds = 0; double dernierNeuf = -9; bool epuise = false;
    std::vector<size_t> miennes; std::vector<std::pair<int, float>> justes;  // qui a le droit de toucher le joueur, jusqu'à quand
    Presence j; V3 regard{1, 0, 0}; bool vise = true; float dur[2] = {1, 1}; double reste = 0; float t = 0, credit = 0; uint64_t pas = 0; float ms = 0; int vifs[2] = {0, 0};
    sm::Projectile balle, fine;

    Dedans(const Lieu& l, sm::Simulation& s_, const Vrais& v_, uint64_t g) : lieu(l), s(s_), v(v_), x(g), balle(sm::munitions()[0]) {
        for (auto& k : sm::munitions()) { if (k.nom.find("39") != std::string::npos) balle = k; if (k.nom.find("308") != std::string::npos) fine = k; } if (fine.nom.empty()) fine = balle;
        sol.lire(l, s.decor().get(), equipe); for (auto& c : champ) c.preparer(sol);
        nx = int(sol.n * sol.pas / CASE) + 1; nz = nx; pris.assign(l.abris().size(), -1);
        for (auto& c : l.abris()) { V3 p = c.p - unite(plat(c.dos)) * .3f; if (!sol.libre(p[0], p[2])) p = c.p; const bool ok = sol.proche(p[0], p[2], 1.5f, p[0], p[2]); const int k = ok ? sol.casier(p[0], p[2]) : -1; chez.push_back(p); bon.push_back(k >= 0 && sol.relie[size_t(k)]); }
        if (v.corps) v.corps->guider(carte);
        vider(g);
    }
    void vider(uint64_t g) {
        if (v.corps && monde == s.monde()) for (auto& V : bassin) v.corps->retirer(V.qui);
        x = Hasard(g); h.clear(); a.clear(); libres.clear(); morts.clear(); vieux = 0; traits.clear(); sangs.clear(); chutes.clear(); atteints.clear(); eclatees.clear(); tombes = 0; std::fill(pris.begin(), pris.end(), -1);
        vols.clear(); fusees.clear(); bassin.clear(); miennes.clear(); justes.clear(); connus = s.tirs().size(); entendus = s.premierBruit() + s.bruits().size(); monde = s.monde(); derniereFusee = dernierNeuf = -9; epuise = false; reste = 0; t = 0; credit = 0; pas = 0; vifs[0] = vifs[1] = 0; cibleVrais = v.corps ? std::min(v.max, 6) : 0;
        for (auto& c : champ) c.oublier(); ranger();
    }

    // MARK: qui est là
    bool enVie(int i) const { return i >= 0 && size_t(i) < h.size() && (h[size_t(i)].vivant() || (h[size_t(i)].etat == Homme::Vrai && !a[size_t(i)].mort)); }
    int caseDe(float px, float pz) const { const int i = std::clamp(int((px - sol.x0) / CASE), 0, nx - 1), k = std::clamp(int((pz - sol.z0) / CASE), 0, nz - 1); return k * nx + i; }
    void ranger() {
        cases.assign(size_t(nx) * nz + 1, 0); dans.resize(h.size());
        for (size_t i = 0; i < h.size(); ++i) if (enVie(int(i))) ++cases[size_t(caseDe(h[i].p[0], h[i].p[2])) + 1];
        for (size_t c = 1; c < cases.size(); ++c) cases[c] += cases[c - 1];
        ici = cases; for (size_t i = 0; i < h.size(); ++i) if (enVie(int(i))) dans[ici[size_t(caseDe(h[i].p[0], h[i].p[2]))]++] = uint32_t(i);
    }
    std::vector<uint32_t> ici;
    // Ceux des cases que ce rond touche ; `f` rend faux pour arrêter.
    template <class F> void voisins(float px, float pz, float r, F&& f) const {
        const int i0 = std::clamp(int((px - r - sol.x0) / CASE), 0, nx - 1), i1 = std::clamp(int((px + r - sol.x0) / CASE), 0, nx - 1), k0 = std::clamp(int((pz - r - sol.z0) / CASE), 0, nz - 1), k1 = std::clamp(int((pz + r - sol.z0) / CASE), 0, nz - 1);
        for (int k = k0; k <= k1; ++k) for (uint32_t q = cases[size_t(k * nx + i0)], z = cases[size_t(k * nx + i1) + 1]; q < z; ++q) if (!f(int(dans[q]))) return;
    }
    V3 pieds(int i) const { auto& p = h[size_t(i)].p; return {p[0], p[1], p[2]}; }
    V3 crane(int i) const { auto& m = h[size_t(i)]; const int q = a[size_t(i)].corps; return m.etat == Homme::Vrai && q >= 0 ? v.corps->yeux(q) : pieds(i) + V3{0, .95f * hautDe(m.etat), 0}; }  // vrai ou léger, là où est sa tête
    V3 oeil(int i) const { V3 p = pieds(i); p[1] += .9f * hautDe(h[size_t(i)].etat); return p; }

    int place() {
        if (!libres.empty()) { const int i = libres.back(); libres.pop_back(); return i; }
        if (h.size() < size_t(PLACES)) { h.push_back({}); a.push_back({}); return int(h.size()) - 1; }
        while (vieux < morts.size()) { const int i = morts[vieux++]; if (h[size_t(i)].etat >= Homme::Tombe && h[size_t(i)].etat <= Homme::Mort) { if (vieux > 4096) morts.erase(morts.begin(), morts.begin() + long(vieux)), vieux = 0; return i; } }
        return -1;
    }
    int naitre(const Groupe& g, float px, float pz) {
        const int i = place(); if (i < 0) return -1; const float ox = g.ou[0], oz = g.ou[2];
        Homme m{}; Ame b; m.graine = brouille(uint32_t(x.tire())); b.alea = brouille(m.graine * 31 + 7); m.p[0] = px; m.p[2] = pz; m.p[1] = sol.haut(px, pz); m.camp = uint8_t(g.camp); m.genre = uint8_t(g.genre); m.etat = Homme::Arret; m.cap = std::atan2(-(j.pieds[2] - pz), j.pieds[0] - px) + (g.mission == Ordre::Attaque ? .4f * b.cloche() : 3 * b.cloche());
        b.ax = b.bx = ox; b.az = b.bz = oz; b.large = std::max(g.etendue, 4.f); if (g.mission == Ordre::Garde) b.ax = b.bx = px, b.az = b.bz = pz;
        b.vie = g.vie; b.precision = std::clamp(g.precision, 0.f, 1.f); b.mission = uint8_t(g.mission); b.loin = g.genre == Genre::Tireur ? b.entre(90, 220) : g.genre == Genre::Roquette ? b.entre(50, 110) : b.entre(12, 85); b.tir = t + b.entre(.5f, 4); b.court = b.un() < .8f;
        h[size_t(i)] = m; a[size_t(i)] = b; ++vifs[m.camp]; return i;
    }
    int ajouter(const Groupe& g) {
        sol.relever(s, true); int mis = 0; const float serre = std::sqrt(float(std::max(1, g.nombre)) * 1.3f / 3.1416f);  // m : à moins, ils se marcheraient dessus
        float r = std::max(g.etendue, serre); const float ox = g.ou[0], oz = g.ou[2];
        std::vector<char> plein(size_t(sol.n) * sol.n, 0);  // un homme par mètre carré
        // Aucun ne surgit dans son dos à courte distance, ni sous ses yeux, ni d'un autre côté que celui qui a été annoncé ; quand il n'y a vraiment pas d'autre place, tant pis pour la règle, pas pour l'homme.
        int regards = 3000; const bool dirige = norme(plat(g.cote)) > .5f, ennemi = g.camp == Camp::Ennemi;
        auto convient = [&](float px, float pz, int essai) {
            if (!ennemi || essai >= 48) return true; const V3 p{px, sol.haut(px, pz), pz}, d = plat(p - j.pieds); const float l = norme(d);
            if (dirige && dot(unite(d), g.cote) < .82f) return false;
            const float a = devant(p); if (a < .25f && l < 65) return false;
            return !(g.arrive && a > .5f && l < 120 && essai < 40 && regards-- > 0 && sol.ouvert(j.oeil, p + V3{0, 1.2f, 0}));
        };
        for (size_t i = 0; i < h.size(); ++i) if (enVie(int(i))) if (const int c = sol.casier(h[i].p[0], h[i].p[2]); c >= 0) plein[size_t(c)] = 1;
        for (int k = 0; k < g.nombre && vifs[0] + vifs[1] < VIVANTS; ++k) {
            float px = 0, pz = 0; bool bon = false;
            // Rien de libre là où on le demande : le rond s'agrandit jusqu'à trouver.
            for (int essai = 0; essai < 60 && !bon; ++essai) { if (essai % 12 == 11) r = std::min(r * 1.25f, sol.n * sol.pas); const float d = r * std::sqrt(x.un()), q = 6.2831853f * x.un(); px = ox + d * std::cos(q); pz = oz + d * std::sin(q); const int c = sol.casier(px, pz); bon = c >= 0 && sol.relie[size_t(c)] && sol.passe[size_t(c)] == 1 && !plein[size_t(c)] && sol.libre(px, pz) && atteint(c, px, pz) && (g.loin <= 0 || long2(px - j.pieds[0], pz - j.pieds[2]) >= g.loin) && convient(px, pz, essai); if (bon) plein[size_t(c)] = 1; }
            if (!bon) continue;
            if (naitre(g, px, pz) < 0) break; ++mis;
        }
        ranger(); return mis;
    }
    bool atteint(int c, float px, float pz) const { if (sol.point[size_t(c)] == 255) return false; const V3 o = sol.ou(c); return sol.droit(px, pz, o[0], o[2]); }  // du même côté du mur que le reste
    void quitter(int i) { auto& b = a[size_t(i)]; if (b.abri >= 0) { if (pris[size_t(b.abri)] == i) pris[size_t(b.abri)] = -1; b.abri = -1; } }
    int retirer(Camp c, int combien) {
        std::vector<std::pair<float, int>> l; for (size_t i = 0; i < h.size(); ++i) if (enVie(int(i)) && h[i].camp == uint8_t(c)) l.push_back({-loin(pieds(int(i)), j.pieds), int(i)});
        std::sort(l.begin(), l.end()); int n = 0;
        for (auto& [d, i] : l) { if (n >= combien) break; if (a[size_t(i)].corps >= 0) { const int q = a[size_t(i)].corps; rendre(i, false); v.corps->replacer(q, {j.pieds[0], -60, j.pieds[2]}, 0); } quitter(i); h[size_t(i)].etat = Homme::Absent; libres.push_back(i); --vifs[uint8_t(c)]; ++n; }
        ranger(); return n;
    }

    // MARK: tomber
    void toucher(int i, int tir, bool tete) { if (atteints.size() < 1024) atteints.push_back({i, tir, tete, h[size_t(i)].camp}); }
    void saigner(V3 p, V3 v_, float force) { sangs.push_back({p, v_, s.tete(), force}); }
    static uint8_t cote(const Homme& m, V3 vers) { const float c = std::cos(m.cap), z = -std::sin(m.cap), f = vers[0] * c + vers[2] * z, d = -vers[0] * z + vers[2] * c; return std::fabs(f) > std::fabs(d) ? (f > 0 ? Homme::Avant : Homme::Arriere) : d > 0 ? Homme::Droite : Homme::Gauche; }
    void compter(int i, Chute::Cause cause, int tir, bool tete, float energie, V3 ou) {
        quitter(i); --vifs[h[size_t(i)].camp]; ++tombes; morts.push_back(i); chutes.push_back({i, pieds(i), s.tete(), tir, h[size_t(i)].camp, cause, tete, energie, ou});
    }
    // De quel côté il se couche : là où le coup le pousse s'il y a la place, sinon du côté le plus libre ; `manque` : m qui dépassent encore.
    static V3 sens(const Homme& m, int g) { const float c = std::cos(m.cap), z = -std::sin(m.cap); return g == Homme::Avant ? V3{c, 0, z} : g == Homme::Arriere ? V3{-c, 0, -z} : g == Homme::Droite ? V3{-z, 0, c} : V3{z, 0, -c}; }
    uint8_t allonger(const Homme& m, uint8_t g, float& manque) const {
        constexpr float L = 1.5f; static constexpr uint8_t ORDRE[4][4] = {{0, 3, 2, 1}, {1, 2, 3, 0}, {2, 0, 1, 3}, {3, 1, 0, 2}}; manque = 0; const int c = sol.casier(m.p[0], m.p[2]); if (c < 0) return g;
        float mieux = -1; uint8_t b = g; for (uint8_t q : ORDRE[g]) { const V3 u = sens(m, q); const float l = sol.place(m.p[0], m.p[2], u[0], u[2], L); if (l > mieux + .01f) mieux = l, b = q; if (l >= L) break; } manque = L - mieux; return b;
    }
    // La place d'être à plat ventre ici, tourné ainsi.
    bool etendu(const Homme& m) const { const int k = sol.casier(m.p[0], m.p[2]); if (k >= 0 && !sol.serre[size_t(k)]) return true; const float c = std::cos(m.cap), z = -std::sin(m.cap); for (float e : {-.8f, -.55f, -.3f, .3f, .55f, .8f}) if (!sol.libre(m.p[0] + e * c, m.p[2] + e * z)) return false; return true; }
    // `elan` : m/s, ce que le coup lui donne. vole : l'onde l'arrache au sol.
    void tomber(int i, V3 elan, bool vole, uint8_t manque, Chute::Cause cause, int tir = -1, bool tete = false, float energie = 0, V3 ou = {}) {
        auto& m = h[size_t(i)]; auto& b = a[size_t(i)]; compter(i, cause, tir, tete, energie, ou);
        const bool bas = m.etat == Homme::Ventre; m.geste = uint8_t(cote(m, elan) | manque | Homme::Saigne); m.phase = bas ? .8f : 0;
        if (!vole) { float reste_; const uint8_t g = allonger(m, m.geste & Homme::SENS, reste_); m.geste = uint8_t((m.geste & ~Homme::SENS) | g); if (bas) elan = {}, b.vx = b.vz = 0; else if (g != cote(m, elan) || reste_ > 0) { const V3 u = sens(m, g); b.vx = b.vz = 0; elan = u * -(std::min(reste_, .9f) / .238f); } }  // il glisse en arrière de ce qui dépasse
        if (vole) { m.etat = Homme::Vole; m.p[1] += bas ? .3f : .9f; m.phase = 0; b.vx = elan[0]; b.vz = elan[2]; b.haut = elan[1]; b.tourne = b.entre(2, 9); }
        else { m.etat = Homme::Tombe; b.vx = .6f * b.vx + elan[0]; b.vz = .6f * b.vz + elan[2]; b.haut = 0; static constexpr float DUREE[] = {1.65f, 2.5f, 2.5f, 1.7f}; b.tourne = 1 / DUREE[m.geste & Homme::SENS]; }  // s, celle de la chute que l'image joue
    }
    void effrayer(V3 p, float r, float duree) { voisins(p[0], p[2], r, [&](int i) { auto& b = a[size_t(i)]; if (long2(h[size_t(i)].p[0] - p[0], h[size_t(i)].p[2] - p[2]) < r) b.peur = std::max(b.peur, t + duree * b.entre(.4f, 1.2f)), b.veutAbri = 1; return true; }); }

    int souffle(V3 p, float energie) {
        const float k = portee(energie), r = RENVERSE * k; int n = 0; std::vector<int> l;
        voisins(p[0], p[2], r + 1, [&](int i) { if (h[size_t(i)].vivant()) l.push_back(i); return true; });
        for (int i : l) {
            auto& b = a[size_t(i)]; const float H = hautDe(h[size_t(i)].etat); const V3 c = pieds(i) + V3{0, .55f * H, 0}, d = c - p; const float dist = std::max(.3f, norme(d)), f = dist / k; if (f > RENVERSE) continue;
            if (dist > .6f && !sol.ouvert(p + V3{0, .15f, 0}, c) && !sol.ouvert(p + V3{0, .15f, 0}, pieds(i) + V3{0, .92f * H, 0})) continue;  // la pierre l'a pris pour lui
            const bool tue = f <= TUE; b.vie -= (tue ? 1.2f * TUE * TUE / std::max(.3f, f * f) : b.entre(.7f, 1.3f)) / dur[h[size_t(i)].camp]; if (b.vie > 0) { b.peur = t + 2; continue; }
            uint8_t manque = 0; if (tue && sm::Simulation::gore) for (uint8_t q : {Homme::SansBrasG, Homme::SansBrasD, Homme::SansJambeG, Homme::SansJambeD, Homme::SansTete}) if (b.un() < .55f * (1 - f / TUE) * (q == Homme::SansTete ? .5f : 1)) manque |= q;
            const V3 u = unite(plat(d) + V3{.01f, 0, 0}); const float vite = std::clamp((tue ? 9.f : 5.f) * (1.25f - f / RENVERSE), 1.5f, 10.f) * b.entre(.7f, 1.2f);
            tomber(i, u * vite + V3{0, std::min(8.f, vite * b.entre(.6f, 1.1f)), 0}, true, manque, Chute::Explosion, -1, false, energie, p); ++n;
            saigner(c, u * (.6f * vite) + V3{0, 2, 0}, manque ? 1.f : .5f);
        }
        effrayer(p, 2.2f * SECOUE * k, 2.5f); return n;
    }
    // Un bout de trajet : qui s'y trouvait. Rend combien.
    int percer(V3 p0, V3 p1, const sm::Tir& k, float vite, int rang, Vol& w) {
        int n = 0; const V3 d = p1 - p0; const float L = norme(d); if (L < 1e-4f) return 0; const V3 u = d * (1 / L); const float masse = k.balle.masse; float bas = 1e9f;
        struct T { float a; int i; float y; }; std::vector<T> l;
        for (float q = 0; q < L; q += CASE) {  // de case en case ; un homme vu de deux cases ne compte qu'une fois
            const V3 c = p0 + u * std::min(L, q + .5f * CASE); bas = c[1] - sol.haut(c[0], c[2]); if (bas > 4 && std::fabs(u[1]) < .3f) continue;
            voisins(c[0], c[2], .5f * CASE + .5f, [&](int i) {
                auto& m = h[size_t(i)]; if (!m.vivant() || (w.mienne && m.camp == w.camp)) return true;
                float y, dist, au; const V3 f = pieds(i); if (m.etat == Homme::Ventre) { const V3 e{std::cos(m.cap), 0, -std::sin(m.cap)}, A = f + e * .75f + V3{0, .2f, 0}, B = f - e * .85f + V3{0, .15f, 0}; dist = 9; au = 0; y = 1; for (int z = 0; z <= 6; ++z) { const V3 c2 = mele(A, B, z / 6.f); const float o = std::clamp(dot(c2 - p0, u), 0.f, L); if (const float e2 = loin(p0 + u * o, c2); e2 < dist) dist = e2, au = o, y = z == 0 ? 1.6f : z < 4 ? 1.1f : .4f; } if (dist > .2f) return true; }
                else { const float hx = u[0], hz = u[2], q2 = hx * hx + hz * hz; au = q2 > 1e-5f ? std::clamp(((f[0] - p0[0]) * hx + (f[2] - p0[2]) * hz) / q2, 0.f, L) : 0; const V3 o = p0 + u * au; dist = long2(o[0] - f[0], o[2] - f[2]); y = (o[1] - f[1]) * 1.75f / hautDe(m.etat); if (y < 0 || y > 1.78f || dist > (y > 1.5f ? .12f : y > .85f ? .25f : .2f)) return true; }
                if (std::find(w.deja.begin(), w.deja.end(), i) == w.deja.end() && std::none_of(l.begin(), l.end(), [&](auto& e) { return e.i == i; })) l.push_back({au, i, y}); return true;
            });
        }
        std::sort(l.begin(), l.end(), [](auto& a_, auto& b_) { return a_.a != b_.a ? a_.a < b_.a : a_.i < b_.i; });
        for (auto& e : l) {
            if (w.perce >= 4) break; auto& m = h[size_t(e.i)]; auto& b = a[size_t(e.i)]; const float E = .5f * masse * vite * vite / float(1 << w.perce); if (E < 40) break;
            ++w.perce; w.deja.push_back(e.i); ++n; const bool tete = e.y > 1.5f, jambe = e.y < .85f; if (rang >= 0) toucher(e.i, rang, tete); b.vie -= (tete ? 2.5f : jambe ? .8f : std::min(2.f, E / 1500 + .55f)) / dur[m.camp]; const V3 ici = p0 + u * e.a;
            saigner(ici, u * 4 + V3{0, .6f, 0}, tete ? .7f : std::min(.7f, E / 5000));
            if (b.vie > .25f) { m.geste = Homme::Sursaute; b.bras = t + .35f; b.peur = t + 1.5f; continue; }
            uint8_t manque = 0; if (E > 2400 && sm::Simulation::gore && b.un() < (tete ? .5f : jambe ? .3f : .12f)) manque = tete ? Homme::SansTete : jambe ? (b.un() < .5f ? Homme::SansJambeG : Homme::SansJambeD) : (b.un() < .5f ? Homme::SansBrasG : Homme::SansBrasD);
            if (manque) saigner(ici, u * 5 + V3{0, 1.5f, 0}, 1);
            tomber(e.i, plat(u) * std::min(1.6f, E / 2200), false, manque, Chute::Balle, rang, tete, E);
        }
        if (bas < 5) effrayer(p1, 3, 1.2f);
        return n;
    }

    // MARK: ce que la simulation a fait
    void ecouter() {
        if (s.monde() != monde) { monde = s.monde(); entendus = connus = 0; vols.clear(); miennes.clear(); }
        auto& T = s.tirs(); if (connus > T.size()) connus = 0, vols.clear(), miennes.clear();
        for (; connus < T.size(); ++connus) { Vol w{connus, T[connus].depart, 0}; vols.push_back(w); }
        const double tete = s.tete();
        for (auto& w : vols) {
            auto& k = T[w.rang]; if (!w.mienne && !miennes.empty()) if (auto q = std::find(miennes.begin(), miennes.end(), w.rang); q != miennes.end()) w.mienne = true;
            if (!w.mienne && w.t == k.depart && !k.trajet.empty()) for (auto& V : bassin) if (V.homme >= 0 && V.mort < 0 && loin(k.trajet[0].p0, oeil(V.homme)) < 1.6f) { w.mienne = true; w.camp = h[size_t(V.homme)].camp; break; }  // celle d'un vrai corps ne part pas dans le dos des siens
            for (auto& g : k.trajet) { if (g.t1 <= w.t || g.t0 >= tete || g.t1 <= g.t0) continue; const float A = float((std::max(g.t0, w.t) - g.t0) / (g.t1 - g.t0)), Z = float((std::min(g.t1, tete) - g.t0) / (g.t1 - g.t0)); percer(mele(g.p0, g.p1, A), mele(g.p0, g.p1, Z), k, g.v, int(w.rang), w); }
            w.t = tete;
            // Dans un vrai corps encore debout.
            if (!w.lue && k.impact >= 0 && k.impact <= tete) { w.lue = true; for (auto& V : bassin) if (V.homme >= 0 && V.mort < 0) { const int ex = v.corps->exemplaire(V.qui); bool la = false, crane = false; for (auto& x : k.traversees) if (auto& g = s.grains()[size_t(x.grain)]; g.exemplaire == ex) la = true, crane |= g.segment() && g.morceau == 4; if (la) V.blesse = int(w.rang), toucher(V.homme, int(w.rang), crane); } }
        }
        std::erase_if(vols, [&](auto& w) { const bool fini = tete >= T[w.rang].fin && (T[w.rang].trajet.empty() || T[w.rang].trajet.back().t1 <= tete); if (fini && w.mienne) std::erase(miennes, w.rang); return fini; });
        auto& B = s.bruits(); const size_t n0 = s.premierBruit(), n = n0 + B.size(); for (size_t i = std::max(entendus, n0); i < n; ++i) if (const auto b = B[i - n0]; b.genre == sm::Bruit::Explose && b.energie > 0) { souffle(b.p, b.energie); for (auto& V : bassin) if (V.homme >= 0 && V.mort < 0 && loin(b.p, pieds(V.homme)) < SECOUE * portee(b.energie) + 2) V.onde = true, V.choc = b.p, V.force = b.energie; } entendus = n;
    }
    // Un engin qui roule passe sur eux ; arrêté, ils le contournent.
    void engins() {
        sol.relever(s, false);
        for (auto& o : sol.objets) if (o.engin && o.la) {
            const V3 w = s.vitesseTete(o.grain); const float vite = long2(w[0], w[2]); if (vite < 2.5f) continue;
            std::vector<int> l; voisins(o.c[0], o.c[2], long2(norme(o.x[0]), norme(o.x[2])), [&](int i) { if (h[size_t(i)].vivant() && Carte::dedans(o, pieds(i), .1f)) l.push_back(i); return true; });
            for (int i : l) { saigner(oeil(i), w * .5f, .7f); tomber(i, plat(w) * .8f + V3{0, std::min(5.f, .3f * vite), 0}, vite > 5, 0, Chute::Autre); }
        }
    }

    // MARK: réfléchir. Chacun lit les autres tels qu'ils étaient au début du pas et n'écrit que dans sa propre Ame.
    void sentir(int i) {
        auto& m = h[size_t(i)]; auto& b = a[size_t(i)]; float sx = 0, sz = 0; int n = 0; const float px = m.p[0], pz = m.p[2];
        voisins(px, pz, ECART, [&](int k) { if (k == i) return true; const float dx = px - h[size_t(k)].p[0], dz = pz - h[size_t(k)].p[2], d2 = dx * dx + dz * dz; if (d2 > ECART * ECART) return true; const float d = std::sqrt(d2); if (d < .02f) { const float q = float(i % 64) * .098f; sx += std::cos(q), sz += std::sin(q); } else { const float f = (ECART - d) / (ECART * d); sx += dx * f, sz += dz * f; } return ++n < 10; });
        const float jx = px - j.pieds[0], jz = pz - j.pieds[2], jd = long2(jx, jz); if (jd < 1.6f && jd > .01f) sx += 2 * jx / jd, sz += 2 * jz / jd;  // personne ne lui rentre dedans
        b.sx = 2.4f * sx; b.sz = 2.4f * sz;
    }
    Temps temps; AirGPU air{};
    bool net(float d, V3 de, V3 vers) const { return temps.portee > 1e8f || (d < 4 * temps.portee && aTravers(temps, air, de, vers) > .05f); }  // il voit comme l'image, brouillard compris
    V3 lieuCible(int c) const { return c == -1 ? j.oeil : oeil(c); }
    float vue(const Homme& m) const { return m.genre == uint8_t(Genre::Tireur) ? VUE_TIREUR : VUE; }
    void penser(int i) {
        auto& m = h[size_t(i)]; auto& b = a[size_t(i)]; const float px = m.p[0], pz = m.p[2], V = vue(m); const bool ennemi = m.camp == uint8_t(Camp::Ennemi);
        // Qui viser : le plus proche, revu une fois par seconde.
        if (b.cible >= 0 && !enVie(b.cible)) b.cible = -2, b.voit = 0; if (b.cible == -1 && !vise) b.cible = -2, b.voit = 0;
        if (b.cible == -2 || (pas / TOUR + size_t(i)) % 8 == 0) {
            float d = 1e9f; int c = -2; if (ennemi && vise) d = long2(px - j.pieds[0], pz - j.pieds[2]), c = -1;
            if (vifs[!m.camp]) for (float r : {8.f, 25.f, 70.f}) { int vus = 0; voisins(px, pz, r, [&](int k) { if (h[size_t(k)].camp != m.camp) if (const float e = long2(px - h[size_t(k)].p[0], pz - h[size_t(k)].p[2]); e < d) d = e, c = k; return ++vus < 600; }); if (c >= 0) break; }
            b.cible = c; b.voit = c != -2 && d < V && net(d, oeil(i), lieuCible(c)) && sol.ouvert(oeil(i), lieuCible(c));
        }
        const V3 but = b.cible != -2 ? lieuCible(b.cible) : V3{b.ax, 0, b.az}; const float d = b.cible == -2 ? 1e9f : long2(px - but[0], pz - but[2]);
        const bool attaque = b.mission == uint8_t(Ordre::Attaque), peur = t < b.peur; b.suit = 0; b.veutAbri = 0;
        auto vers = [&](float x_, float z_) { b.bx = x_; b.bz = z_; V3 p{}; if (sol.mener({px, 0, pz}, {x_, 0, z_}, p) < 0) return false; b.wx = p[0]; b.wz = p[2]; b.suit = 2; return true; };
        const bool bute = b.bute; b.bute = 0;
        if (b.abri >= 0) {  // il court à sa pierre, puis tire d'à côté
            auto& c = lieu.abris()[size_t(b.abri)]; const V3 o = chez[size_t(b.abri)]; const bool la = long2(px - o[0], pz - o[2]) <= .5f; if (!la && !bute && vers(o[0], o[2])) { b.veut = Homme::Court; return; }
            if (la && t < b.poste) { b.veut = peur || (b.voit && b.un() < .25f) ? Homme::Genou : c.haut > 1.1f ? Homme::Arret : Homme::Genou; return; }
            b.abri = -2 - b.abri;  // rendu dans l'ordre, après le travail en commun
        }
        if (b.voit && d < (attaque ? b.loin : V)) {
            // En place pour tirer : une balle ou une explosion près de lui, il se baisse ou cherche une pierre.
            if (t > b.poste) { b.poste = t + b.entre(3, 9); if (attaque) b.loin = std::max(m.genre == uint8_t(Genre::Soldat) ? 6.f : 40.f, b.loin * b.entre(.55f, .95f)); if (b.un() < .5f) b.veutAbri = 1; }
            const uint32_t q = m.graine >> 7 & 3; b.veut = peur ? (q & 1 ? Homme::Ventre : Homme::Genou) : d > 35 && q == 0 ? Homme::Ventre : d > 14 && q < 3 ? Homme::Genou : Homme::Arret; return;
        }
        if (peur && b.un() < .5f) { b.veut = (m.graine >> 9 & 1) && d > 20 ? Homme::Ventre : Homme::Genou; if (b.un() < .3f) b.veutAbri = 1; return; }
        if (attaque) { if (b.cible == -2 && !champ[m.camp].pret()) { b.veut = Homme::Arret; return; } b.suit = 1; b.veut = b.court || d < 60 ? Homme::Court : Homme::Marche; return; }
        // Il garde sa place, ou tourne autour d'elle.
        const float ici = long2(px - b.bx, pz - b.bz);
        if (b.mission == uint8_t(Ordre::Patrouille)) { if (ici < 1.5f || bute || t > b.coince + 40) { for (int k = 0; k < 4; ++k) { const float q = 6.2831853f * b.un(), r = b.large * std::sqrt(b.un()); b.bx = b.ax + r * std::cos(q); b.bz = b.az + r * std::sin(q); if (sol.libre(b.bx, b.bz) && sol.droit(px, pz, b.bx, b.bz)) break; } b.coince = t; } if (vers(b.bx, b.bz)) b.veut = Homme::Marche; else b.coince = -99, b.veut = Homme::Arret; }
        else if (ici > 2 && !bute && vers(b.bx, b.bz)) b.veut = Homme::Marche; else { if (ici > 2) b.bx = px, b.bz = pz; b.veut = Homme::Arret; }  // on ne l'y laisse pas aller : sa place est ici
    }
    // Les pierres se prennent une à une, dans l'ordre des hommes.
    void abriter() {
        auto& L = lieu.abris(); if (L.empty()) return;
        for (size_t i = size_t(pas % TOUR); i < a.size(); i += TOUR) {
            auto& b = a[i]; if (b.abri <= -2) { const int k = -2 - b.abri; b.abri = -1; if (size_t(k) < pris.size() && pris[size_t(k)] == int(i)) pris[size_t(k)] = -1; }
            if (!b.veutAbri || b.abri >= 0 || b.cible == -2 || !h[i].vivant()) continue; b.veutAbri = 0;
            const V3 p = pieds(int(i)), vers = unite(plat(lieuCible(b.cible) - p)); int mieux = -1; float d = 14;
            for (size_t k = 0; k < L.size(); ++k) if (pris[k] < 0 && bon[k] && !L[k].vehicule) { const float e = long2(chez[k][0] - p[0], chez[k][2] - p[2]); if (e < d && dot(L[k].dos, vers) > .5f) d = e, mieux = int(k); }
            if (V3 o{}; mieux >= 0) if (const float l = sol.mener(p, chez[size_t(mieux)], o); l < 0 || l > 1.6f * d + 3) mieux = -1;  // de l'autre côté d'un mur
            if (mieux >= 0) pris[size_t(mieux)] = int(i), b.abri = mieux, b.poste = t + b.entre(5, 14);
        }
    }

    // MARK: bouger. Chacun n'écrit que lui-même ; ses coups partent dans la liste de son morceau.
    void bouger(int i, Sortie& out) {
        auto& m = h[size_t(i)]; auto& b = a[size_t(i)];
        if (m.etat == Homme::Absent || m.etat == Homme::Mort) return;
        if (m.etat == Homme::Vole) {
            b.haut -= 9.81f * PAS; m.phase += b.tourne * PAS; m.p[1] += b.haut * PAS; glisser(m, b); const float g = sol.haut(m.p[0], m.p[2]) + .15f;
            if (m.p[1] < g) { m.p[1] = g - .15f; if (b.haut < -3) { m.p[1] = g + .02f; b.haut *= -.18f; b.vx *= .45f; b.vz *= .45f; b.tourne *= .4f; } else { m.etat = Homme::Mort; m.phase = 1; b.vx = b.vz = 0; float q; const uint8_t g = allonger(m, m.geste & Homme::SENS, q); m.geste = uint8_t((m.geste & ~Homme::SENS) | g); if (q > 0) { const V3 u = sens(m, g); const float l = sol.place(m.p[0], m.p[2], -u[0], -u[2], q); m.p[0] -= l * u[0]; m.p[2] -= l * u[2]; m.p[1] = sol.haut(m.p[0], m.p[2]); } } } return;
        }
        if (m.etat == Homme::Tombe) { m.phase += b.tourne * PAS; b.vx *= .93f; b.vz *= .93f; glisser(m, b); m.p[1] = sol.haut(m.p[0], m.p[2]); if (m.phase >= 1) m.phase = 1, m.etat = Homme::Mort, b.vx = b.vz = 0; return; }
        if (m.etat == Homme::Vrai) { if (!b.mort) feu(i, m, b, out); return; }
        // Où il va.
        float wx = 0, wz = 0; const bool va = b.veut == Homme::Marche || b.veut == Homme::Court;
        if (va) {
            const float vite = b.veut == Homme::Court ? COURSE * (.9f + .2f * float(m.graine >> 20 & 255) / 255) : MARCHE;
            if (b.suit == 1 && t >= b.coince) { if ((pas + uint64_t(i)) % 3 == 0) champ[m.camp].vers(sol, m.p[0], m.p[2], b.dx, b.dz); wx = b.dx; wz = b.dz; const int k0 = sol.casier(m.p[0], m.p[2]); const float q = k0 >= 0 && sol.serre[size_t(k0)] ? 0 : (float(m.graine & 255) / 255 - .5f) * .7f, c = std::cos(q), z = std::sin(q), ox = wx; wx = c * wx - z * wz; wz = z * ox + c * wz; }  // chacun un peu de biais : ils arrivent en nappe, pas en file
            else if (b.suit == 1) { const float q = float(m.graine >> 3 & 63) * .098f + b.coince; wx = std::cos(q); wz = std::sin(q); }
            else if (b.suit == 2) { wx = b.wx - m.p[0]; wz = b.wz - m.p[2]; float l = long2(wx, wz); if (l < .3f && (b.wx != b.bx || b.wz != b.bz)) wx = b.bx - m.p[0], wz = b.bz - m.p[2], l = long2(wx, wz); if (l > .3f) wx /= l, wz /= l; else wx = wz = 0; }
            const int c = sol.casier(m.p[0], m.p[2]); const float allure = c >= 0 && sol.passe[size_t(c)] == 2 ? .4f * vite : vite; wx *= allure; wz *= allure;  // une paroi se grimpe
        }
        const float sur = va ? 1.f : .6f; wx += sur * b.sx; wz += sur * b.sz; if (!va && long2(wx, wz) < .25f) wx = wz = 0;
        const float k = 7 * PAS; b.vx += (wx - b.vx) * k; b.vz += (wz - b.vz) * k; float l = long2(b.vx, b.vz); if (l > 4.2f) b.vx *= 4.2f / l, b.vz *= 4.2f / l, l = 4.2f; if (!va && l < .05f) b.vx = b.vz = 0, l = 0;
        const float ox = m.p[0], oz = m.p[2]; if (l > 0) { glisser(m, b); const float fait = long2(m.p[0] - ox, m.p[2] - oz); if (va && fait < .25f * (b.veut == Homme::Court ? COURSE : MARCHE) * PAS && b.un() < .02f) { if (b.suit == 1 && t >= b.coince) b.coince = t + b.entre(.6f, 1.6f); else b.bute = 1; } }  // il bute depuis un moment : un pas de côté, ou il va ailleurs
        m.p[1] += (sol.haut(m.p[0], m.p[2]) - m.p[1]) * .5f;
        // Son allure, sa posture, vers où il se tourne.
        const bool tire = b.voit && b.cible != -2; uint8_t e = l > 2.2f ? Homme::Court : l > .35f ? Homme::Marche : va ? Homme::Arret : b.veut;
        if (m.etat == Homme::Ventre && e != Homme::Ventre && b.un() > .06f) e = Homme::Ventre, b.vx *= .5f, b.vz *= .5f;  // se relever prend un moment
        if (e == Homme::Ventre && !etendu(m)) e = Homme::Genou;
        m.etat = e; if (l > .35f) { m.phase += l * PAS / (e == Homme::Court ? BOND : FOULEE); m.phase -= std::floor(m.phase); }
        float vers = m.cap; if (l > .8f) vers = std::atan2(-b.vz, b.vx); else if (b.cible != -2) vers = std::atan2(-(b.cz - m.p[2]), b.cx - m.p[0]);
        const float dc = tour(vers - m.cap); m.cap = tour(m.cap + std::clamp(dc, -5 * PAS, 5 * PAS));
        if (tire && l < .8f && std::fabs(dc) < .15f && !b.colle) { if (m.geste == Homme::Porte) m.geste = Homme::Vise; feu(i, m, b, out); } else if (t > b.bras) m.geste = l < .8f && tire && !b.colle ? Homme::Vise : Homme::Porte;
    }
    // Son arme épaulée dépasse de près d'un mètre : contre un mur plus haut qu'elle, il la garde contre lui.
    bool canon(const Homme& m) const {
        const float c = std::cos(m.cap), z = -std::sin(m.cap); if (const int k = sol.casier(m.p[0], m.p[2]); (k >= 0 && !sol.serre[size_t(k)]) || sol.place(m.p[0], m.p[2], c, z, .75f) >= .75f) return true;
        const V3 a_{m.p[0], m.p[1] + .82f * hautDe(m.etat), m.p[2]}; return sol.ouvert(a_, a_ + V3{c, 0, z} * .95f);
    }
    void glisser(Homme& m, Ame& b) {
        const float dx = b.vx * PAS, dz = b.vz * PAS; if (sol.libre(m.p[0] + dx, m.p[2] + dz)) { m.p[0] += dx; m.p[2] += dz; return; }
        if (V3 o{}; sol.sortir(pieds(int(&m - h.data())), o)) { const float x_ = o[0] - m.p[0], z_ = o[2] - m.p[2], l = long2(x_, z_), k = std::min(1.f, 3 * PAS / std::max(l, 1e-4f)); m.p[0] += k * x_; m.p[2] += k * z_; return; }  // quelque chose est venu sur lui
        if (sol.libre(m.p[0] + dx, m.p[2])) { m.p[0] += dx; b.vz *= .7f; } else if (sol.libre(m.p[0], m.p[2] + dz)) { m.p[2] += dz; b.vx *= .7f; } else b.vx *= .5f, b.vz *= .5f;
    }
    // Il s'en prend au joueur. Qui n'est pas sur son écran, ou loin, attend et manque plusieurs fois avant de pouvoir le toucher ; qui est dans son dos, plus encore.
    void alerter(int i, const Homme& m, Ame& b) {
        const V3 p = pieds(i); const float a = devant(p); const int quoi = a < 0 ? 2 : a < .6f || loin(p, j.pieds) > 90 ? 1 : 0; const bool rafale = m.genre == uint8_t(Genre::Soldat);
        b.avertit = int8_t(rafale ? (quoi == 2 ? 7 : quoi ? 5 : 3) : m.genre == uint8_t(Genre::Tireur) ? 1 + quoi : quoi == 2 ? 2 : 1);
        b.tir = t + (quoi == 2 ? b.entre(2.2f, 4.5f) : quoi ? b.entre(1, 2.4f) : b.entre(.3f, 1.1f)); b.garde = b.tir + OUBLI; decaler(i, b);
    }
    // Où tombe ce qu'il tire à côté : tout près, et de préférence du côté où le joueur regarde.
    void decaler(int i, Ame& b) {
        const V3 u = unite(plat(j.pieds - pieds(i))); const float vers = dot(droite(u), unite(plat(regard) + V3{1e-4f, 0, 0})), signe = std::fabs(vers) > .3f ? (vers > 0 ? 1.f : -1.f) : b.un() < .5f ? -1.f : 1.f;
        b.cote = signe * (b.avertit > 0 ? b.entre(.95f, 1.7f) : b.entre(1.1f, 3)); b.avance = b.entre(-1, 2.5f);
    }
    V3 aCote(int i, const Ame& b) const {
        const V3 u = unite(plat(j.pieds - pieds(i))); V3 p = j.pieds + droite(u) * b.cote + u * b.avance; const float y = sol.haut(p[0], p[2]); p[1] = std::fabs(y - j.pieds[1]) < 1.2f ? y : j.pieds[1]; return p;
    }
    bool juste(int i) const { return std::any_of(justes.begin(), justes.end(), [&](auto& x) { return x.first == i && t < x.second; }); }
    // Le droit de le toucher : à deux au plus, chacun son tour, quelques secondes.
    bool prendre(int i, Ame& b) {
        if (juste(i)) return true; std::erase_if(justes, [&](auto& x) { return t >= x.second || !enVie(x.first) || a[size_t(x.first)].cible != -1; });
        if (int(justes.size()) >= JUSTES || t < b.repos) return false; const float dure = b.entre(3, 6); justes.push_back({i, t + dure}); b.repos = t + dure + b.entre(4, 9); return true;
    }
    void feu(int i, Homme& m, Ame& b, Sortie& out) {
        if (t < b.tir) { if (t > b.bras && m.etat != Homme::Vrai) m.geste = Homme::Vise; return; }
        if (!b.voit || b.cible == -2) return;
        if (b.cible == -1 && t > b.garde) { alerter(i, m, b); return; }
        const bool rafale = m.genre == uint8_t(Genre::Soldat);
        out.coups.push_back({i, oeil(i)}); if (m.etat != Homme::Vrai) m.geste = Homme::Tire; b.bras = t + .09f; --b.chargeur;
        if (b.chargeur <= 0) { b.chargeur = 30; b.tir = t + 3.02f; b.bras = b.tir; if (m.etat != Homme::Vrai) m.geste = Homme::Recharge; return; }
        if (rafale && --b.reste > 0) { b.tir = t + .1f; return; }
        if (b.cible == -1) decaler(i, b);
        b.reste = int16_t(2 + b.tire() % 3); b.tir = t + (rafale ? b.entre(.9f, 3.2f) : m.genre == uint8_t(Genre::Tireur) ? b.entre(2.5f, 5) : b.entre(7, 16));
    }

    // MARK: tirer. Dans l'ordre des hommes, d'un seul fil.
    void coup(const Coup& c) {
        auto& m = h[size_t(c.qui)]; auto& b = a[size_t(c.qui)]; if (!enVie(c.qui) || b.cible == -2 || (b.cible >= 0 && !enVie(b.cible))) return;
        const bool lui = b.cible == -1; if (lui) b.surLui = s.tete(), b.garde = t + OUBLI;
        // Un avertissement de moins à donner ; ensuite seulement, et s'il en a le droit, il vise juste.
        const auto droit = [&] { if (!lui) return true; if (b.avertit > 0) { --b.avertit; return false; } return prendre(c.qui, b); };
        if (b.corps >= 0 && m.genre != uint8_t(Genre::Roquette)) { if (v.corps->pretATirer(b.corps)) { const bool vise = !lui || juste(c.qui); droit(); v.corps->tirer(b.corps, !vise ? 3 : (m.genre == uint8_t(Genre::Tireur) ? 3.f : 9.f) * (1.7f - 1.3f * b.precision)); } return; }  // le droit pris maintenant vaut pour le coup d'après : son arme est encore pointée à côté
        const V3 cible = b.cible == -1 ? mele(j.oeil, j.bas, .35f) : pieds(b.cible) + V3{0, .62f * hautDe(h[size_t(b.cible)].etat), 0}; const V3 d = cible - c.de; const float l = norme(d); if (l < .5f) return; const V3 u = d * (1 / l), o = c.de + u * .75f + V3{0, -.12f, 0};
        if (m.genre == uint8_t(Genre::Roquette)) {
            if (s.tete() - derniereFusee < ROQUETTES) return; derniereFusee = s.tete(); const float e = .05f * l * (1.4f - b.precision); const bool averti = b.avertit <= 0; V3 p = droit() ? cible + V3{b.cloche() * e, 0, b.cloche() * e} : j.pieds + droite(unite(plat(u))) * std::copysign(averti ? b.entre(4.6f, 7) : b.entre(7.5f, 10), b.cote) + plat(u) * b.entre(-2, 3); p[1] = sol.haut(p[0], p[2]) + .1f; p = sol.arret(o, p);
            fusees.push_back({o, p, s.tete(), s.tete() + loin(o, p) / 120, m.camp}); traits.push_back({o, p, s.tete(), 120, m.camp, m.genre}); return;
        }
        const bool tireur = m.genre == uint8_t(Genre::Tireur); const float vite = tireur ? fine.vitesse : balle.vitesse;
        if (lui) {
            // Quelques vraies balles : celles qui l'avertissent, celles qui le visent, puis celles des plus proches ; les autres se voient et s'entendent passer.
            const bool avertit = b.avertit > 0, vise = droit(), vraie = credit >= 1 && miennes.size() < size_t(EN_VOL) && (avertit || vise || b.un() < std::clamp(40 / l, .15f, 1.f)); const float vole = l / vite;
            if (!vise) {
                const V3 p = aCote(c.qui, b) + j.vitesse * vole;  // il voit la terre sauter à côté de lui
                if (vraie) credit -= 1, miennes.push_back(s.tirs().size()), s.tirer(o, unite(p + V3{0, .5f * s.gravite() * vole * vole, 0} - o), tireur ? fine : balle); else traits.push_back({o, p, s.tete(), vite, m.camp, m.genre});
                return;
            }
            if (vraie) {
                credit -= 1; const float large = std::max(.45f, .011f * l) * (tireur ? .7f : 1) * (1.6f - 1.2f * b.precision), T = l / vite; const V3 z = unite(droite(u)), y{0, 1, 0};
                const V3 vers = unite(cible + z * (large * b.cloche()) + y * (.7f * large * b.cloche() + .5f * s.gravite() * T * T) + j.vitesse * T - o); miennes.push_back(s.tirs().size()); s.tirer(o, vers, tireur ? fine : balle); return;
            }
            const V3 z = unite(droite(u)); const float e = b.entre(1, 4.5f) * (b.un() < .5f ? -1 : 1); V3 p = cible + z * e + V3{0, b.entre(-.6f, 2.2f), 0} + u * b.entre(5, 30); traits.push_back({o, sol.arret(o, p), s.tete(), vite, m.camp, m.genre}); return;
        }
        auto& k = h[size_t(b.cible)]; auto& kb = a[size_t(b.cible)]; const float bas = k.etat == Homme::Ventre ? .35f : k.etat == Homme::Genou ? .6f : 1; const bool touche = b.un() < (tireur ? .55f : .22f) * (.3f + 1.4f * b.precision) * bas * std::exp(-l / (tireur ? 300.f : 90.f)) && sol.ouvert(o, cible);
        kb.peur = std::max(kb.peur, t + .5f); const bool vraie = touche && k.etat == Homme::Vrai && s.tirs().size() < 100000 && miennes.size() < size_t(EN_VOL);
        if (!vraie) { const V3 p = touche ? cible : sol.arret(o, cible + V3{b.cloche(), .5f * b.cloche(), b.cloche()} + u * b.entre(2, 25)); traits.push_back({o, p, s.tete(), vite, m.camp, m.genre}); }
        if (!touche || k.etat == Homme::Vrai) { if (vraie) miennes.push_back(s.tirs().size()), s.tirer(o, u, balle); return; }  // un vrai corps, une vraie balle
        kb.vie -= (tireur ? 1.6f : 1) / dur[k.camp]; saigner(cible, u * 3.5f, .4f); if (kb.vie <= .25f) tomber(b.cible, plat(u) * .8f, false, 0, Chute::Balle); else k.geste = Homme::Sursaute, kb.bras = t + .3f;
    }

    // MARK: les vrais corps
    // Ce corps n'est plus à lui : vivant, il redevient léger là où il est ; mort, il reste couché comme il est tombé.
    void rendre(int i, bool mort) {
        auto& m = h[size_t(i)]; auto& b = a[size_t(i)]; const int q = b.corps; b.corps = -1; if (q < 0) return;
        for (auto& V : bassin) if (V.homme == i) V.homme = -1;
        if (!mort) { m.etat = Homme::Arret; m.geste = Homme::Porte; b.vx = b.vz = 0; sol.proche(m.p[0], m.p[2], 2, m.p[0], m.p[2]); return; }
        const int g0 = s.exemplaires()[size_t(v.corps->exemplaire(q))].premierGrain, ex = v.corps->exemplaire(q); const V3 bas = s.positionTete(g0), tete = s.positionTete(g0 + 2), d = unite(plat(tete - bas) + V3{1e-4f, 0, 0});
        const sm::Pose P = s.pose(g0 + 2); const bool dos = 2 * (P.q[0] * P.q[1] + P.q[2] * P.q[3]) > 0; const V3 c = dos ? d * -1.f : d;  // sa poitrine regarde le ciel : il est tombé en arrière
        m.p[0] = bas[0] - .85f * d[0]; m.p[2] = bas[2] - .85f * d[2]; m.p[1] = sol.haut(m.p[0], m.p[2]); m.cap = std::atan2(-c[2], c[0]); m.etat = Homme::Mort; m.phase = 1; uint8_t geste = uint8_t((dos ? Homme::Arriere : Homme::Avant) | Homme::Saigne);
        const std::pair<int, uint8_t> membres[] = {{4, Homme::SansTete}, {7, Homme::SansBrasG}, {14, Homme::SansBrasD}, {10, Homme::SansJambeG}, {17, Homme::SansJambeD}}; for (auto& [k, bit] : membres) if (s.manque(ex, k)) geste |= bit; m.geste = geste;
    }
    void incarner(Vrai& V, int i) { V.homme = i; V.mort = V.blesse = -1; V.couche = -9; V.onde = false; auto& m = h[size_t(i)]; m.etat = Homme::Vrai; m.geste = Homme::Porte; a[size_t(i)].corps = V.qui; v.corps->vigueur(V.qui, std::max(.05f, a[size_t(i)].vie * dur[m.camp])); v.corps->humeur(V.qui, Humeur::Combat); }
    int adopter(int q, const Groupe& g) {
        if (!v.corps || corpsPris(q) || vifs[0] + vifs[1] >= VIVANTS) return -1; const Etat e = v.corps->etat(q); if (e != Etat::Arret && e != Etat::Marche && e != Etat::Court) return -1;
        const V3 p = v.corps->position(q); const int i = naitre(g, p[0], p[2]); if (i < 0) return -1; bassin.push_back({q, -1, uint8_t(g.genre)}); incarner(bassin.back(), i); return i;
    }
    bool corpsPris(int q) const { return std::any_of(bassin.begin(), bassin.end(), [&](auto& V) { return V.qui == q; }); }
    float devant(V3 p) const { return dot(unite(plat(p - j.pieds)), unite(plat(regard) + V3{1e-4f, 0, 0})); }
    // À quel point on le remarque : ce qui est dans son dos compte pour plus loin.
    float remarque(int i) const { const V3 p = pieds(i); const float d = long2(p[0] - j.pieds[0], p[2] - j.pieds[2]); return d * (d < 6 || devant(p) > .45f ? 1 : 2.2f); }
    // why: étendu sur une pente, un corps remuait encore dix secondes sans qu'on le voie et coûtait à lui seul autant que les huit hommes debout.
    void coucher(Vrai& V) {
        const double dt = s.tete() - V.mort; const int ex = v.corps->exemplaire(V.qui); const bool foule = chauds > 3; if (dt < (foule ? .8 : 1.2) || (s.demembre(ex) && dt < (foule ? 3 : 9))) return;  // blessé, il se traîne encore
        const int g = s.exemplaires()[size_t(ex)].premierGrain; const float vite = std::max(norme(s.vitesseTete(g)), norme(s.vitesseTete(g + 2))); if (vite > (foule ? 1.2f : dt < 3 ? .25f : 1.2f)) return;
        s.reposer(ex); s.reposer(v.corps->arme(V.qui)); V.couche = s.tete();  // réveillé depuis par un choc, il se recouchera
    }
    // Où le monde en est : tombé, déplacé, et ce qu'on lui demande.
    void suivreVrais() {
        chauds = 0; for (auto& V : bassin) chauds += V.mort >= 0 && V.couche < 0;
        for (auto& V : bassin) {
            if (V.homme >= 0 && V.mort >= 0 && s.tete() - V.couche > 2 && (pas + uint64_t(V.qui)) % 6 == 0) coucher(V);
            if (V.homme < 0 || V.mort >= 0) continue; const int i = V.homme; auto& m = h[size_t(i)]; auto& b = a[size_t(i)]; auto& C = *v.corps; const Etat e = C.etat(V.qui);
            const V3 p = C.position(V.qui); m.p[0] = p[0]; m.p[1] = p[1]; m.p[2] = p[2]; const V3 r = C.regard(V.qui); m.cap = std::atan2(-r[2], r[0]);
            if (e == Etat::Tombe || e == Etat::Mort) {
                V.mort = s.tete(); b.mort = 1; const int ex = C.exemplaire(V.qui); int tir = -1; bool tete = false; float E = 0; auto& T = s.tirs();
                for (size_t k = T.size(); k-- > 0 && tir < 0 && T.size() - k < 60;) for (auto& x : T[k].traversees) { if (T[k].impact < 0 || T[k].impact < s.tete() - .4) break; if (auto& g = s.grains()[size_t(x.grain)]; g.exemplaire == ex) tir = int(k), tete |= g.segment() && g.morceau == 4, E += x.energie; }
                Chute::Cause cause = tir >= 0 ? Chute::Balle : Chute::Autre; V3 ou{}; if (tir < 0) { auto& B = s.bruits(); for (size_t k = B.size(); k-- > 0;) { if (B[k].t < s.tete() - .4) break; if (B[k].genre == sm::Bruit::Explose && B[k].energie > 0 && loin(B[k].p, p) < SECOUE * portee(B[k].energie) + 2) { cause = Chute::Explosion; ou = B[k].p; E = B[k].energie; break; } } }
                if (cause == Chute::Autre) { if (V.blesse >= 0) cause = Chute::Balle, tir = V.blesse; else if (V.onde) cause = Chute::Explosion, ou = V.choc, E = V.force; }  // saigné à mort : c'est à qui l'a blessé
                compter(i, cause, tir, tete, E, ou); morts.pop_back(); continue;  // sa place ne se reprend pas tant que son corps est là
            }
            if ((pas + uint64_t(V.qui)) % 6) continue;
            const bool va = b.veut == Homme::Marche || b.veut == Homme::Court; C.tenue(V.qui, va || b.veut == Homme::Arret ? Tenue::Debout : b.veut == Homme::Genou ? Tenue::Accroupi : Tenue::Couche);
            if (va) { float x = 0, z = 0; if (b.suit == 1) { champ[m.camp].vers(sol, p[0], p[2], x, z); x = p[0] + 4 * x + b.sx; z = p[2] + 4 * z + b.sz; if (!sol.droit(p[0], p[2], x, z)) { const V3 o = champ[m.camp].plusLoin(sol, p[0], p[2], 6); x = o[0]; z = o[2]; } } else x = b.bx, z = b.bz; C.aller(V.qui, {x, sol.haut(x, z), z}, b.veut == Homme::Court); } else C.arreter(V.qui);
            if (b.voit && b.cible != -2) C.viser(V.qui, b.cible == -1 ? (juste(i) ? mele(j.oeil, j.bas, .35f) : aCote(i, b)) : pieds(b.cible) + V3{0, 1.1f, 0}); else if (b.cible != -2) C.regarder(V.qui, lieuCible(b.cible));
        }
    }
    void vigueur(Camp c, float f) { dur[uint8_t(c)] = std::max(f, .02f); for (auto& V : bassin) if (V.homme >= 0 && V.mort < 0 && h[size_t(V.homme)].camp == uint8_t(c)) v.corps->vigueur(V.qui, std::max(.05f, a[size_t(V.homme)].vie * dur[uint8_t(c)])); }
    // Qui a un vrai corps. Une chose à la fois : poser un homme de plus prend plusieurs millisecondes.
    void echanger() {
        if (!v.corps) return; suivreVrais(); if (pas % 6) return; auto& C = *v.corps; const double maintenant = s.tete();
        if (v.ajuste && pas % 30 == 0) { const double part = s.msParPas() / (1000 * sm::Simulation::PAS); if (part > .55 && cibleVrais > 2) --cibleVrais; else if (part < .32 && cibleVrais < v.max) ++cibleVrais; } else if (!v.ajuste) cibleVrais = v.max;
        // Trop de morts en vrai : le plus ancien que l'on ne regarde pas devient une image ; vieux ou en surnombre, même sous ses yeux s'il est à plus de six mètres.
        int gisants = 0; for (auto& V : bassin) gisants += V.mort >= 0;
        if (gisants > 0) {
            Vrai* pire = nullptr; float note = 0; for (auto& V : bassin) if (V.mort >= 0 && maintenant - V.mort > 5) { const V3 p = pieds(V.homme); const float d = loin(p, j.pieds), n = float(maintenant - V.mort) + d * (devant(p) < .3f || d > 40 ? 3 : 1) - (d < 6 ? 60 : 0) + 12 * float(gisants - 6); if (n > 75 && n > note) note = n, pire = &V; }
            if (pire) { const int i = pire->homme; rendre(i, true); a[size_t(i)].mort = 0; morts.push_back(i); C.retirer(pire->qui); bassin.erase(bassin.begin() + (pire - bassin.data())); return; }
        }
        const int place = std::max(2, cibleVrais - chauds);  // un corps qui tombe coûte autant que plusieurs hommes debout
        // Le plus remarquable de ceux qui n'en ont pas, et le moins de ceux qui en ont.
        int mieux = -1; float n0 = PRES; const V3 o = j.pieds; for (float r : {12.f, PRES}) { voisins(o[0], o[2], r, [&](int i) { if (h[size_t(i)].vivant()) if (const float n = remarque(i); n < n0 || (n == n0 && i < mieux)) n0 = n, mieux = i; return true; }); if (mieux >= 0 && n0 < r) break; }
        int vivants = 0; Vrai *moins = nullptr, *libre = nullptr; float n1 = 0; for (auto& V : bassin) { if (V.mort >= 0) continue; if (V.homme < 0) { if (mieux >= 0 && V.genre == h[size_t(mieux)].genre) libre = &V; continue; } ++vivants; if (const float n = remarque(V.homme); n > n1) n1 = n, moins = &V; }
        auto ranger = [&](Vrai& V) { rendre(V.homme, false); C.replacer(V.qui, {o[0], -60, o[2]}, 0); };
        if (moins && (vivants > place || n1 > 1.5f * PRES)) { ranger(*moins); return; }
        if (mieux < 0) return;
        if (vivants >= place) { if (!moins || n1 < 1.35f * n0 + 2) return; if (moins->genre != h[size_t(mieux)].genre) { ranger(*moins); return; } rendre(moins->homme, false); libre = moins; }
        auto& m = h[size_t(mieux)];
        if (!sol.libre(m.p[0], m.p[2])) return;  // il en sort d'abord
        if (libre) { if (C.replacer(libre->qui, pieds(mieux), m.cap)) incarner(*libre, mieux); else C.retirer(libre->qui), bassin.erase(bassin.begin() + (libre - bassin.data())); return; }  // abîmé, il ne sert plus
        if (epuise || maintenant - dernierNeuf < .35) return;
        const Modele& arme = v.armes[m.genre].actif ? v.armes[m.genre] : v.armes[0]; if (!arme.actif || !v.soldat.actif) return; dernierNeuf = maintenant;
        const int q = C.ajouter(v.soldat, arme, pieds(mieux), m.cap); if (q < 0) { epuise = true; return; } bassin.push_back({q, -1, m.genre}); incarner(bassin.back(), mieux);
    }

    void unPas() {
        const auto debut = std::chrono::steady_clock::now();
        t += PAS; ++pas; credit = std::min(3.f, credit + CADENCE * PAS);
        ranger(); if (pas % 4 == 0) engins(); ecouter();
        for (size_t k = 0; k < fusees.size();) if (s.tete() >= fusees[k].t1) { s.exploser(fusees[k].b, ROQUETTE * .5f); eclatees.push_back({fusees[k].b, s.tete()}); if (eclatees.size() > 8) eclatees.erase(eclatees.begin()); fusees.erase(fusees.begin() + long(k)); } else ++k;
        for (int c = 0; c < 2; ++c) if (vifs[c]) champ[c].avancer(sol, 2400, [&](auto&& poser) {
            if (c == int(Camp::Ennemi) && vise) poser(j.pieds[0], j.pieds[2]);
            for (size_t i = 0; i < h.size(); ++i) if (h[i].camp != c && enVie(int(i))) poser(h[i].p[0], h[i].p[2]); });
        const int n = int(h.size()), blocs = (n + BLOC - 1) / BLOC; sorties.resize(size_t(blocs)); const int r = int(pas % TOUR);
        equipe.faire(blocs, [&](int k) { for (int i = k * BLOC, z = std::min(n, i + BLOC); i < z; ++i) if (i % TOUR == r && enVie(i)) { sentir(i); if ((pas / TOUR + size_t(i / TOUR)) % 2 == 0 || a[size_t(i)].cible == -2) penser(i); auto& b = a[size_t(i)]; if (b.cible != -2) { const V3 c = b.cible == -1 ? j.pieds : pieds(b.cible); b.cx = c[0]; b.cz = c[2]; } b.colle = b.voit && !canon(h[size_t(i)]); } });
        abriter();
        equipe.faire(blocs, [&](int k) { sorties[size_t(k)].coups.clear(); for (int i = k * BLOC, z = std::min(n, i + BLOC); i < z; ++i) bouger(i, sorties[size_t(k)]); });
        for (auto& o : sorties) for (auto& c : o.coups) coup(c);
        echanger(); oublier();
        ms += (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - debut).count() - ms) * .05f;
    }
    template <class L> void court(L& l, size_t max) { const double avant = s.tete() - GARDE; size_t k = l.size() > max ? l.size() - max : 0; while (k < l.size() && l[k].t < avant) ++k; if (k > l.size() / 4) l.erase(l.begin(), l.begin() + long(k)); }
    void oublier() { court(traits, TRAITS); court(sangs, SANGS); court(chutes, CHUTES); }
};

Foule::Foule(const Lieu& l, sm::Simulation& s, const Vrais& v, uint64_t g) : d_(std::make_unique<Dedans>(l, s, v, g)) {}
Foule::~Foule() = default;
void Foule::vider(uint64_t g) { d_->vider(g); }
int Foule::ajouter(const Groupe& g) { return d_->ajouter(g); }
int Foule::retirer(Camp c, int n) { return d_->retirer(c, n); }
void Foule::avancer(double dt, const Presence& j, V3 regard) { auto& d = *d_; d.j = j; d.regard = regard; d.reste += dt; for (int n = 0; d.reste >= PAS - 1e-7; ++n) { d.reste -= PAS; if (n < 8) d.unPas(); } }
void Foule::vigueur(float f, Camp c) { d_->vigueur(c, f); }
void Foule::ciel(const Temps& t) { d_->temps = t; if (t.portee <= 1e8f) d_->air = d_->s.air(d_->s.tete()); }
int Foule::adopter(int q, const Groupe& g) { return d_->adopter(q, g); }
void Foule::joueurVise(bool b) { d_->vise = b; }
int Foule::souffle(V3 p, float e) { return d_->souffle(p, e); }
int Foule::balle(const sm::Tir& k, int rang) { Dedans::Vol w{0, 0, 0}; int n = 0; for (auto& g : k.trajet) n += d_->percer(g.p0, g.p1, k, g.v, rang, w); return n; }
std::span<const Homme> Foule::hommes() const { return d_->h; }
std::span<const Trait> Foule::traits() const { return d_->traits; }
std::span<const Sang> Foule::sangs() const { return d_->sangs; }
std::span<const Chute> Foule::chutes() const { return d_->chutes; }
uint64_t Foule::tombes() const { return d_->tombes; }
std::vector<Atteint> Foule::atteints() { return std::exchange(d_->atteints, {}); }
void Foule::attaquants(std::vector<Attaquant>& l, double depuis) const { auto& d = *d_; for (size_t i = 0; i < d.h.size(); ++i) if (d.a[i].surLui > d.s.tete() - depuis && d.h[i].camp == uint8_t(Camp::Ennemi) && d.enVie(int(i))) l.push_back({int(i), d.crane(int(i)) + V3{0, .3f, 0}}); }
int Foule::tireur(V3 p, uint8_t& camp, uint8_t& genre) const { auto& d = *d_; int qui = -1; float m = 1.9f; d.voisins(p[0], p[2], 2, [&](int i) { if (const float e = std::min(loin(d.oeil(i), p), loin(d.crane(i), p)); e < m) m = e, qui = i; return true; }); if (qui >= 0) camp = d.h[size_t(qui)].camp, genre = d.h[size_t(qui)].genre; return qui; }
bool Foule::roquette(V3 p) const { return std::any_of(d_->eclatees.begin(), d_->eclatees.end(), [&](auto& e) { return d_->s.tete() - e.second < .5 && loin(e.first, p) < 1; }); }
bool Foule::vise(V3 o, V3 u, float L) const {
    auto& d = *d_;
    for (size_t i = 0; i < d.h.size(); ++i) {
        const V3 f = d.pieds(int(i)), v = f - o; const float a = dot(v, u); if (a < -2 || a > L + 2 || dot(v, v) - a * a > 5 || d.h[i].camp != uint8_t(Camp::Ennemi) || !d.enVie(int(i))) continue;
        const V3 e{std::cos(d.h[i].cap), 0, -std::sin(d.h[i].cap)}; const bool ventre = d.h[i].etat == Homme::Ventre; const V3 A = ventre ? f + e * .75f + V3{0, .2f, 0} : f + V3{0, .1f, 0}, B = ventre ? f - e * .85f + V3{0, .15f, 0} : d.crane(int(i));
        for (int k = 0; k <= 8; ++k) { const V3 c = mele(A, B, float(k) / 8) - o; const float z = dot(c, u); if (z > .3f && z < L + .8f && dot(c, c) - z * z < .07f + .000004f * z * z) return true; }
    }
    return false;
}
double Foule::maintenant() const { return d_->s.tete(); }
int Foule::restants(Camp c) const { return d_->vifs[int(c)]; }
int Foule::autour(V3 p, float r, int camp) const { int n = 0; d_->voisins(p[0], p[2], r, [&](int i) { auto& m = d_->h[size_t(i)]; n += d_->enVie(i) && (camp < 0 || m.camp == camp) && long2(m.p[0] - p[0], m.p[2] - p[2]) < r; return true; }); return n; }
int Foule::vrais() const { int n = 0; for (auto& v : d_->bassin) n += v.homme >= 0 && !d_->a[size_t(v.homme)].mort; return n; }
bool Foule::enVie(int i) const { return d_->enVie(i); }
int Foule::corpsDe(int i) const { return size_t(i) < d_->a.size() ? d_->a[size_t(i)].corps : -1; }
float Foule::ms() const { return d_->ms; }
}  // namespace ep
