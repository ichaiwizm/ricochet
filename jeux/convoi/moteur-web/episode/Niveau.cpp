// Lire un niveau : chaque faute dit où, et ce qui est permis, pour que le modèle la corrige ; une demande trop grosse n'en est pas une, elle est ramenée à ce qui tient.
#include "Niveau.hpp"
#include "Json.hpp"
#include <cmath>
#include <functional>

namespace ep {
using sm::Json;
namespace {
// Ce que véhicules et objets peuvent prendre dans la simulation, en morceaux : elle s'arrête à quarante-huit mille ; le reste est aux vrais corps de la foule, aux armes du joueur et à ce qui casse.
constexpr int PLACE = 34000, HOMME = 346, POUR_OBJETS = 12000;
struct Poids { const char* nom; int morceaux; };
constexpr Poids ACTIFS[] = {{"arbre", 220}, {"baril", 400}, {"bidon", 33}, {"cabane", 578}, {"caisse", 434}, {"camion", 1797}, {"chassis", 75}, {"cible", 400}, {"coffre", 83}, {"essieu", 36}, {"etagere", 90}, {"fusil-assaut", 150}, {"fusil-pompe", 150}, {"fusil-sniper", 150}, {"grenades", 380}, {"groupe", 400}, {"jarre", 367}, {"jeep", 1255}, {"jumelles", 224}, {"lance-roquettes", 150}, {"lanterne", 399}, {"lit", 70}, {"mallette", 281}, {"mitrailleuse", 166}, {"mur", 382}, {"parebrise", 54}, {"pasteque", 388}, {"pistolet", 150}, {"poele", 65}, {"pomme", 83}, {"portiere", 616}, {"ratelier", 389}, {"reservoir", 50}, {"rocher", 40}, {"roue", 386}, {"sacs", 400}, {"table", 41}, {"tabouret", 12}, {"tour", 597}, {"vitre", 526}};
int morceaux(const std::string& a) { for (auto& k : ACTIFS) if (a == k.nom) return k.morceaux; return 0; }
// Les arbres des lieux fabriqués qui se cassent : le mot du niveau, la famille du décor, l'objet du jeu, ses morceaux.
// Il se nomme par son chemin sous actifs/ : « chene-1 » seul est déjà l'arbre du décor, que le lieu demande sous ce nom.
struct Cassable { std::string_view mot, famille; const char* actif; int morceaux; };
constexpr Cassable CASSABLES[] = {{"chene", "chene", "decor/casse/chene-1", 25}, {"pin", "pin", "decor/casse/pin-1", 22}, {"bouleau", "bouleau", "decor/casse/bouleau-1", 10}, {"sapin", "sapin", "decor/casse/sapin-1", 11}, {"palmier", "palmier", "decor/casse/palmier-1", 12}, {"arbre-mort", "mort", "decor/casse/mort-1", 19}};
// Le nom d'un arbre dans ce lieu-ci. La vallée garde le sien, quel que soit l'arbre demandé ; ailleurs « arbre » est le premier de ceux du lieu qui se casse.
std::string arbreDe(const std::string& a, const Terrain& t) {
    const Cassable* c = nullptr; for (auto& x : CASSABLES) if (a == x.mot) c = &x;
    if (!c && a != "arbre") return a;
    if (!t.dit || t.genre == Terrain::Vallee) return "arbre";
    if (!c) for (auto& id : actifs(t)) { const auto f = std::string_view(id).substr(0, id.rfind('-')); for (auto& x : CASSABLES) if (f == x.famille) { c = &x; break; } if (c) break; }
    return c ? c->actif : "arbre";
}
int morceauxDe(const std::string& a) { for (auto& x : CASSABLES) if (a == x.actif) return x.morceaux; return morceaux(a); }

constexpr std::pair<const char*, Ou::Mot> MOTS[] = {{"autour", Ou::Autour}, {"devant", Ou::Devant}, {"derriere", Ou::Derriere}, {"gauche", Ou::Gauche}, {"droite", Ou::Droite}, {"colline", Ou::Colline}, {"route", Ou::Route}, {"ravin", Ou::Ravin}, {"crete", Ou::Crete}, {"herbes", Ou::Herbes}, {"partout", Ou::Partout}, {"sentier", Ou::Sentier}, {"abri", Ou::Abri},
    {"tranchee", Ou::Tranchee}, {"cratere", Ou::Cratere}, {"barbeles", Ou::Barbeles}, {"ruine", Ou::Ruine}, {"bunker", Ou::Bunker}, {"village", Ou::Village}, {"foret", Ou::Foret}, {"riviere", Ou::Riviere}, {"eau", Ou::Eau}, {"pont", Ou::Pont}, {"epave", Ou::Epave}};
// Sans majuscule, sans accent, d'un seul tenant.
std::string nu(const std::string& t) {
    static const std::pair<const char*, char> A[] = {{"é", 'e'}, {"è", 'e'}, {"ê", 'e'}, {"ë", 'e'}, {"à", 'a'}, {"â", 'a'}, {"î", 'i'}, {"ï", 'i'}, {"ô", 'o'}, {"û", 'u'}, {"ù", 'u'}, {"ç", 'c'}, {"É", 'e'}, {"À", 'a'}};
    std::string r; for (size_t i = 0; i < t.size();) {
        bool vu = false; for (auto& [a, b] : A) if (t.compare(i, 2, a) == 0) { r += b; i += 2; vu = true; break; }
        if (vu) continue;
        const char c = t[i++]; r += c >= 'A' && c <= 'Z' ? char(c + 32) : c == ' ' || c == '-' ? '_' : c;
    }
    return r;
}
std::string milliers(long n) { std::string t = std::to_string(n); for (int i = int(t.size()) - 3; i > 0; i -= 3) t.insert(size_t(i), " "); return t; }
void dire(std::string& t, const std::string& x) { if (!t.empty()) t += ' '; t += x; }

// Un lieu fermé rend la vallée telle quelle : rien de ce qui allait avec lui n'y est posé.
constexpr const char* FERMES[Terrain::GENRES] = {"", "", "", "", "Le canyon", "", "", "", "", "", "", "Le volcan"};
void garderOuvert(Terrain& t, std::string& fautes, std::string& manque) {
    if (!t.dit) return;
    if (const auto g = t.genre; !ouvert(g)) {  // une faute sur le mot même du lieu revient au modèle
        if (g == Terrain::Vallee) manque = t.elements.empty() && t.sol < 0 && t.eau < 0 && t.rochers.genre.empty() && t.arbres.genre.empty() && t.rochers.quantite < 0 && t.arbres.quantite < 0 ? "" : "La vallée ne se transforme pas encore : elle reste comme elle est.";
        else { const std::string nom = FERMES[g]; fautes.clear(); manque = nom + " n'est pas encore prêt" + (nom.starts_with("La") ? "e" : "") + " : la partie se joue dans la vallée."; }
        t = {}; return;
    }
    // why: arbres d'été et chaume sec sur la neige, tant que ses modèles d'hiver n'existent pas
    if (t.genre == Terrain::Village && t.sol == SM_NEIGE) { fautes.clear(); manque = "Le village sous la neige n'est pas encore prêt : la partie se joue dans la vallée."; t = {}; return; }
    if (!FALAISES && std::erase_if(t.elements, [](auto& e) { return e.quoi == Terrain::Falaise && e.nombre != 0; })) dire(manque, "La falaise n'est pas encore prête : le lieu est sans elle.");
}

struct Lecture {
    std::string fautes;
    using Lire = std::function<void(const Json&, const std::string&)>; using Champs = std::vector<std::pair<const char*, Lire>>;
    void faute(const std::string& ou, const std::string& quoi) { fautes += ou + " : " + quoi + "\n"; }
    template <class T> Lire nombre(T& x, double a, double b) { return [this, &x, a, b](const Json& j, const std::string& ou) { if (j.genre != Json::Nombre || !std::isfinite(j.n)) return faute(ou, "un nombre attendu"); x = T(std::clamp(j.n, a, b)); }; }
    Lire oui(bool& x) { return [this, &x](const Json& j, const std::string& ou) { const std::string t = nu(j.t); if (j.genre == Json::Vrai) x = j.b; else if (j.genre == Json::Texte && (t == "oui" || t == "non")) x = t == "oui"; else faute(ou, "true ou false attendu"); }; }
    Lire texte(std::string& x) { return [this, &x](const Json& j, const std::string& ou) { if (j.genre != Json::Texte) return faute(ou, "un texte attendu"); x = j.t; }; }
    template <class E> Lire mot(E& x, std::vector<std::pair<const char*, E>> l) {
        return [this, &x, l](const Json& j, const std::string& ou) {
            const std::string t = nu(j.t); if (j.genre == Json::Texte) for (auto& [n, v] : l) if (t == nu(n)) { x = v; return; }
            std::string p; for (auto& k : l) p += (p.empty() ? "" : ", ") + std::string(k.first); faute(ou, "un de ces mots attendu : " + p);
        };
    }
    Lire lieu(Ou& o) {
        return [this, &o](const Json& j, const std::string& ou) {
            if (j.genre == Json::Objet) { if (j["x"].genre != Json::Nombre || j["z"].genre != Json::Nombre) return faute(ou, "x et z attendus, en mètres"); o = {Ou::Point, float(std::clamp(j["x"].n, -400., 400.)), float(std::clamp(j["z"].n, -400., 400.))}; return; }
            mot(o.mot, std::vector<std::pair<const char*, Ou::Mot>>(std::begin(MOTS), std::end(MOTS)))(j, ou);
        };
    }
    void objet(const Json& j, const std::string& ou, const Champs& l) {
        if (j.genre != Json::Objet) return faute(ou.empty() ? "le niveau" : ou, "un objet attendu");
        for (auto& [k, v] : j.o) {
            if (v.genre == Json::Rien) continue;
            const std::string la = ou.empty() ? k : ou + "." + k; bool su = false; for (auto& [n, f] : l) if (k == n) { f(v, la); su = true; break; }
            if (!su) { std::string p; for (auto& x : l) p += (p.empty() ? "" : ", ") + std::string(x.first); faute(la, "champ inconnu ; permis : " + p); }
        }
    }
    template <class T, class F> Lire liste(std::vector<T>& r, F un) {
        return [this, &r, un](const Json& j, const std::string& ou) {
            if (j.genre != Json::Liste) return faute(ou, "une liste attendue");
            for (size_t i = 0; i < j.l.size() && i < 200; ++i) { T x; un(x, j.l[i], ou + "[" + std::to_string(i) + "]"); r.push_back(std::move(x)); }
        };
    }

    void niveau(const Json& j, Niveau& n, bool change, std::string& manque) {
        auto& b = n.but; auto& u = n.joueur; auto& m = n.monde; bool duree = false; std::string rien;
        Champs c{
            {"nom", texte(n.nom)}, {"manque", texte(rien)},
            {"but", [&](const Json& j, const std::string& ou) { const auto avant = b.quoi; b = {}; if (change) b.quoi = avant; n.butChange = true; duree = j["duree"].genre == Json::Nombre;
                objet(j, ou, {{"genre", mot(b.quoi, {{"tuer_tout", Niveau::But::ToutTuer}, {"survivre", Niveau::But::Survivre}, {"detruire", Niveau::But::Detruire}, {"atteindre", Niveau::But::Atteindre}, {"libre", Niveau::But::Libre}})}, {"duree", nombre(b.duree, 0, 7200)}, {"ou", lieu(b.ou)}}); }},
            {"joueur", [&](const Json& j, const std::string& ou) {
                objet(j, ou, {{"immortel", oui(u.immortel)}, {"munitions_infinies", oui(u.munitions)}, {"vie", nombre(u.vie, .1, 100)}, {"vitesse", nombre(u.vitesse, .2, 6)}, {"saut", nombre(u.saut, .2, 20)}, {"degats", nombre(u.degats, .1, 100)}, {"depart", lieu(u.depart)}, {"arme", [&](const Json& j, const std::string& ou) { arme(u.arme, j, ou); }},
                    {"armes", [&](const Json& j, const std::string& ou) { u.armes.clear(); liste(u.armes, [this](std::string& a, const Json& j, const std::string& ou) { arme(a, j, ou); })(j, ou); }}}); }},
            {"vagues", liste(n.vagues, [this](Niveau::Vague& v, const Json& j, const std::string& ou) {
                objet(j, ou, {{"quand", nombre(v.quand, 0, 7200)}, {"nombre", nombre(v.nombre, 1, 1e6)}, {"genre", mot(v.genre, {{"soldat", Genre::Soldat}, {"tireur", Genre::Tireur}, {"roquette", Genre::Roquette}})}, {"ou", lieu(v.ou)}, {"etendue", nombre(v.etendue, 0, 250)}, {"mission", mot(v.mission, {{"attaque", Ordre::Attaque}, {"garde", Ordre::Garde}, {"patrouille", Ordre::Patrouille}})}, {"camp", mot(v.camp, {{"ennemi", Camp::Ennemi}, {"allie", Camp::Allie}})}, {"vie", nombre(v.vie, .1, 100)}, {"precision", nombre(v.precision, 0, 1)}, {"repete", nombre(v.repete, 0, 3600)}, {"fois", nombre(v.fois, 1, 1000)}});
                if (v.repete <= 0) v.fois = 1; else if (v.repete < 1) v.repete = 1;
                if (v.repete > 0 && j["fois"].genre != Json::Nombre) v.fois = 0; })},
            {"vehicules", liste(n.vehicules, [this](Niveau::Engins& v, const Json& j, const std::string& ou) { objet(j, ou, {{"genre", mot(v.genre, std::vector<std::pair<const char*, std::string>>{{"camion", "camion"}, {"jeep", "jeep"}})}, {"nombre", nombre(v.nombre, 1, 1000)}, {"ou", lieu(v.ou)}, {"soldats", nombre(v.soldats, 0, 1000)}, {"roule", oui(v.roule)}}); })},
            {"mines", liste(n.mines, [this](Niveau::Mines& v, const Json& j, const std::string& ou) { objet(j, ou, {{"nombre", nombre(v.nombre, 1, 1e6)}, {"ou", lieu(v.ou)}, {"etendue", nombre(v.etendue, 0, 250)}, {"puissance", nombre(v.puissance, .1, 60)}, {"visibles", oui(v.visibles)}}); })},
            {"explosions", liste(n.explosions, [this](Niveau::Explosions& v, const Json& j, const std::string& ou) { objet(j, ou, {{"par_seconde", nombre(v.parSeconde, .01, 1e4)}, {"de", nombre(v.de, 0, 7200)}, {"a", nombre(v.a, 0, 1e9)}, {"ou", lieu(v.ou)}, {"etendue", nombre(v.etendue, 0, 250)}, {"puissance", nombre(v.puissance, .1, 60)}}); if (v.a <= v.de) faute(ou + ".a", "doit être plus grand que `de`"); })},
            {"objets", liste(n.objets, [this](Niveau::Objets& v, const Json& j, const std::string& ou) { objet(j, ou, {{"actif", texte(v.actif)}, {"nombre", nombre(v.nombre, 1, 10000)}, {"ou", lieu(v.ou)}, {"etendue", nombre(v.etendue, 0, 250)}}); if (v.actif.empty()) faute(ou + ".actif", "le nom de l'objet attendu"); })},
            {"monde", [&](const Json& j, const std::string& ou) { objet(j, ou, {{"heure", nombre(m.heure, 0, 24)}, {"gravite", nombre(m.gravite, .3, 60)}, {"vitesse_du_temps", nombre(m.temps, .05, 3)}, {"vent", nombre(m.vent, 0, 40)}}); }},
            {"terrain", [&](const Json& j, const std::string&) { if (change) return dire(manque, "Le lieu reste le même tant que la partie dure."); std::string m, f; lireTerrain(j, n.terrain, f, m); garderOuvert(n.terrain, f, m); fautes += f; for (auto& k : m) if (k == '\n') k = ' '; while (!m.empty() && m.back() == ' ') m.pop_back(); if (!m.empty()) dire(manque, m); }},
            {"meteo", [&](const Json& j, const std::string&) { n.meteoChange = lireMeteo(j, n.meteo, fautes, manque); }}};
        if (change) c.push_back({"retire", [&](const Json& j, const std::string& ou) {
            if (j.genre != Json::Liste) return faute(ou, "une liste attendue");
            for (auto& x : j.l) { bool* q = nullptr; mot(q, {{"soldats", &n.retireSoldats}, {"allies", &n.retireAllies}, {"mines", &n.retireMines}, {"explosions", &n.retireExplosions}, {"vehicules", &n.retireVehicules}, {"objets", &n.retireObjets}, {"vagues", &n.retireVagues}})(x, ou); if (q) *q = true; } }});
        objet(j, "", c);
        if (n.meteoChange && j["meteo"]["heure"].genre == Json::Nombre) m.heure = n.meteo.heure;
        if (b.quoi == Niveau::But::Survivre && !duree && b.duree <= 0) b.duree = 180;
        if (b.quoi == Niveau::But::Survivre && b.duree < 1) faute("but.duree", "des secondes attendues, plus que 0");
    }
    void arme(std::string& a, const Json& j, const std::string& ou) { mot(a, std::vector<std::pair<const char*, std::string>>{{"fusil-assaut", "fusil-assaut"}, {"fusil-sniper", "fusil-sniper"}, {"lance-roquettes", "lance-roquettes"}, {"pistolet", "pistolet"}, {"fusil-pompe", "fusil-pompe"}})(j, ou); }
};

// Ramène ce qui s'ajoute à ce que le jeu tient, `pris` étant déjà là, et le dit.
void tenir(Niveau& n, const Terrain& terrain, int& pris, std::string& manque, int minesLa, float pluieLa) {
    // Les véhicules d'abord, avec leurs hommes.
    int v = 0, tenus = 0; for (auto& e : n.vehicules) {
        const int p = morceaux(e.genre), places = e.genre == "jeep" ? 2 : 10; e.soldats = std::clamp(e.soldats, e.roule ? 1 : 0, places); int k = 0;
        for (; k < e.nombre && tenus < Niveau::VEHICULES && pris + p + e.soldats * HOMME <= PLACE; ++k, ++tenus) pris += p + e.soldats * HOMME;
        v += e.nombre; e.nombre = k;
    }
    std::erase_if(n.vehicules, [](auto& e) { return e.nombre < 1; });
    if (tenus < v) dire(manque, tenus ? "Il y aura " + std::to_string(tenus) + (tenus > 1 ? " véhicules" : " véhicule") + " au lieu de " + milliers(v) + "." : "Il n'y a plus de place pour un véhicule.");
    int o = 0, poses = 0, place = std::min(POUR_OBJETS, PLACE - pris); std::string inconnus; for (auto& e : n.objets) {
        std::string a = nu(e.actif); for (auto& c : a) if (c == '_') c = '-'; e.actif = arbreDe(a, terrain); const int p = morceauxDe(e.actif);
        if (!p) { inconnus += (inconnus.empty() ? "" : ", ") + e.actif; e.nombre = 0; continue; }
        int k = 0; for (; k < e.nombre && poses < Niveau::OBJETS && p <= place; ++k, ++poses) place -= p, pris += p;
        o += e.nombre; e.nombre = k;
    }
    std::erase_if(n.objets, [](auto& e) { return e.nombre < 1; });
    if (!inconnus.empty()) dire(manque, "Le jeu n'a pas : " + inconnus + ".");
    if (poses < o) dire(manque, poses ? "Il y aura " + std::to_string(poses) + (poses > 1 ? " objets" : " objet") + " au lieu de " + milliers(o) + "." : "Il n'y a plus de place pour ces objets.");
    double ensemble = 0; for (auto& w : n.vagues) ensemble = std::max(ensemble, double(w.nombre)); { double d = 0; for (auto& w : n.vagues) if (w.quand <= 0) d += w.nombre; ensemble = std::max(ensemble, d); }
    if (ensemble > Niveau::HOMMES) dire(manque, "Ils seront " + milliers(Niveau::HOMMES) + " à la fois : les autres arrivent à mesure qu'ils tombent.");
    double m = 0; for (auto& e : n.mines) m += e.nombre;
    if (const double c = std::max(0, Niveau::MINES - minesLa); m > c) { for (auto& e : n.mines) e.nombre = int(e.nombre * c / m); std::erase_if(n.mines, [](auto& e) { return e.nombre < 1; }); dire(manque, "Il y aura " + milliers(long(c)) + " mines au lieu de " + milliers(long(m)) + "."); }
    float x = 0; for (auto& e : n.explosions) x += e.parSeconde;
    if (const float c = std::max(.01f, Niveau::EXPLOSIONS - pluieLa); x > c) { for (auto& e : n.explosions) e.parSeconde *= c / x; dire(manque, "Il y aura " + std::to_string(int(std::round(c))) + " explosions par seconde, pas plus."); }
}
std::string duree(float s) { const int t = int(std::round(s)), m = t / 60, r = t % 60; std::string a = m ? std::to_string(m) + (m > 1 ? " minutes" : " minute") : ""; if (r) a += (a.empty() ? "" : " et ") + std::to_string(r) + (r > 1 ? " secondes" : " seconde"); return a; }
bool ennemis(const Niveau& n) { for (auto& v : n.vagues) if (v.camp == Camp::Ennemi) return true; for (auto& v : n.vehicules) if (v.soldats) return true; return false; }
template <class T> void joindre(std::vector<T>& a, const std::vector<T>& b) { a.insert(a.end(), b.begin(), b.end()); }
}  // namespace

const char* motDe(Ou::Mot m) { for (auto& [n, v] : MOTS) if (v == m) return n; return ""; }
bool lireNiveau(const std::string& texte, Niveau& r, std::string& fautes, std::string& manque) {
    Json j; fautes.clear(); manque.clear(); if (!Json::lire(texte, j)) { fautes = "ce n'est pas du JSON"; return false; }
    Niveau n; Lecture l; l.niveau(j, n, false, manque); using B = Niveau::But; const bool dit = j["but"]["genre"].genre != Json::Rien, hommes = ennemis(n);
    if (dit && n.but.quoi == B::ToutTuer && !hommes) l.faute("but.genre", "tuer_tout demande au moins une vague d'ennemis ; sinon libre");
    if (n.but.quoi == B::Detruire && n.vehicules.empty()) l.faute("but.genre", "detruire demande au moins un véhicule dans vehicules");
    if (!l.fautes.empty()) { fautes = std::move(l.fautes); return false; }
    // Un champ de bataille s'ouvre sous un ciel couvert et bas ; dès que la phrase dit le temps qu'il fait, c'est elle.
    if (const Json& t = j["meteo"]; n.terrain.dit && n.terrain.genre == Terrain::ChampDeBataille && t["genre"].genre == Json::Rien) {
        auto& e = n.meteo.depart; n.meteo.dit = true; e.genre = {}; e.genre[Meteo::Nuages] = true;
        if (t["force"].genre == Json::Rien) e.force = 1;
        if (t["brouillard"].genre == Json::Rien) e.brouillard = .25f;
    }
    tenir(n, n.terrain, n.pris, manque, 0, 0);
    if (n.but.quoi == B::ToutTuer && !ennemis(n)) n.but.quoi = B::Libre;
    r = std::move(n); return true;
}
bool changerNiveau(const std::string& texte, Niveau& n, Niveau& plus, std::string& fautes, std::string& manque) {
    Json j; fautes.clear(); manque.clear(); if (!Json::lire(texte, j)) { fautes = "ce n'est pas du JSON"; return false; }
    Niveau p; p.nom = n.nom; p.but = n.but; p.joueur = n.joueur; p.monde = n.monde; p.meteo = n.meteo; p.pris = n.pris; Lecture l; l.niveau(j, p, true, manque);
    if (p.butChange && p.but.quoi == Niveau::But::Detruire && p.vehicules.empty() && (n.vehicules.empty() || p.retireVehicules)) l.faute("but.genre", "detruire demande au moins un véhicule dans vehicules");
    if (!l.fautes.empty()) { fautes = std::move(l.fautes); return false; }
    // « vagues » ne retire que ce qui n'est pas arrivé : la partie le sait, pas ce qui est écrit ; recommencée, elle les rejoue.
    // De même pour « soldats » : ceux qui sont là.
    if (p.retireAllies) std::erase_if(n.vagues, [](auto& w) { return w.camp == Camp::Allie; });
    if (p.retireMines) n.mines.clear(); if (p.retireExplosions) n.explosions.clear(); if (p.retireVehicules) n.vehicules.clear(); if (p.retireObjets) n.objets.clear();
    int mines = 0; for (auto& e : n.mines) mines += e.nombre; float pluie = 0; for (auto& e : n.explosions) pluie += e.parSeconde;
    tenir(p, n.terrain, p.pris, manque, mines, pluie);
    n.nom = p.nom; n.but = p.but; n.joueur = p.joueur; n.monde = p.monde; n.meteo = p.meteo; n.pris = p.pris;
    joindre(n.vagues, p.vagues); joindre(n.vehicules, p.vehicules); joindre(n.mines, p.mines); joindre(n.explosions, p.explosions); joindre(n.objets, p.objets);
    plus = std::move(p); return true;
}
std::vector<std::string> objets(const Niveau& n) {
    std::vector<std::string> l{"soldat", "fusil-assaut"}; auto mettre = [&](const std::string& a) { if (std::find(l.begin(), l.end(), a) == l.end()) l.push_back(a); };
    for (auto& v : n.vagues) if (v.genre != Genre::Soldat) mettre(v.genre == Genre::Tireur ? "fusil-sniper" : "lance-roquettes");
    for (auto& v : n.vehicules) mettre(v.genre); for (auto& o : n.objets) mettre(o.actif); return l;
}
std::string butDit(const Niveau& n, int e) {
    using B = Niveau::But; const std::string d = n.but.duree > 0 ? " en moins de " + duree(n.but.duree) : "";
    switch (n.but.quoi) {
    case B::ToutTuer: for (auto& v : n.vagues) if (!v.fois && v.camp == Camp::Ennemi) return "Abats-en le plus possible : il en arrive toujours" + d + "."; return e == 1 ? "Abats le soldat" + d + "." : "Abats les " + milliers(e) + " soldats" + d + ".";
    case B::Survivre: return "Tiens " + duree(n.but.duree) + ".";
    case B::Detruire: { int v = 0; bool roule = false; for (auto& x : n.vehicules) v += x.nombre, roule |= x.roule; return (v > 1 ? "Arrête les " + std::to_string(v) + " véhicules" : std::string(!n.vehicules.empty() && n.vehicules[0].genre == "jeep" ? "Arrête la jeep" : "Arrête le camion")) + d + (roule ? std::string(v > 1 ? " avant qu'ils ne s'échappent." : n.vehicules[0].genre == "jeep" ? " avant qu'elle ne s'échappe." : " avant qu'il ne s'échappe.") : "."); }
    case B::Atteindre: { const char* l = "le lieu marqué"; switch (n.but.ou.mot) { case Ou::Colline: l = "la colline"; break; case Ou::Route: l = "la route"; break; case Ou::Ravin: l = "le ravin"; break; case Ou::Tranchee: l = "la tranchée"; break; case Ou::Ruine: l = "la ruine"; break; case Ou::Bunker: l = "le bunker"; break; case Ou::Village: l = "le village"; break; case Ou::Foret: l = "la forêt"; break; case Ou::Riviere: l = "la rivière"; break; case Ou::Pont: l = "le pont"; break; case Ou::Defaut: case Ou::Crete: l = "la crête d'en face"; break; default:; } return std::string("Rejoins ") + l + d + "."; }
    case B::Libre: break;
    }
    return "Rien à gagner : fais ce que tu veux.";
}
}  // namespace ep
