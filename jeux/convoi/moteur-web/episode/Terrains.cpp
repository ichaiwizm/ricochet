// Lire ce qu'une phrase demande au lieu, et ce qu'il faut charger pour le bâtir.
#include "Terrains.hpp"
#include "Familles.hpp"
#include "Recettes.hpp"
#include <cmath>

namespace ep {
namespace {
using sm::Json;
struct Mot { const char* mot; int n; };
constexpr Mot GENRES[] = {{"vallee", 0}, {"prairie", 1}, {"foret", 2}, {"desert", 3}, {"canyon", 4}, {"montagne", 5}, {"neige", 6}, {"plage", 7}, {"marais", 8}, {"champ_de_bataille", 9}, {"village", 10}, {"volcan", 11}, {"savane", 12}, {"ile", 13},
    {"campagne", 1}, {"plaine", 1}, {"colline", 1}, {"jungle", 2}, {"bois", 2}, {"dune", 3}, {"gorge", 4}, {"marecage", 8}, {"champ", 1}, {"bataille", 9}, {"verdun", 9}, {"tranchee", 9}, {"ville", 10}, {"steppe", 12}, {"mer", 7}, {"cote", 7}, {"banquise", 6}, {"arctique", 6}};
constexpr Mot SOLS[] = {{"herbe", SM_HERBE}, {"terre", SM_TERRE}, {"boue", SM_BOUE}, {"sable", SM_SABLE}, {"neige", SM_NEIGE}, {"roche", SM_ROCHE}, {"gravier", SM_GRAVIER}, {"cendre", SM_CENDRE}, {"herbe_seche", SM_HERBE_SECHE}, {"glace", SM_GLACE}, {"feuille", SM_LITIERE}, {"gres", SM_GRES}, {"roche_rouge", SM_GRES}};
constexpr Mot QUOI[] = {{"tranchee", 0}, {"cratere", 1}, {"barbele", 2}, {"ruine", 3}, {"muret", 4}, {"sac", 5}, {"bunker", 6}, {"pont", 7}, {"route", 8}, {"riviere", 9}, {"falaise", 10}, {"foret", 11}, {"souche", 12}, {"epave", 13},
    {"bosquet", 11}, {"bois", 11}, {"arbre", 11}, {"mur", 4}, {"sacs_de_sable", 5}, {"trou_d_obu", 1}, {"trou", 1}, {"blockhau", 6}, {"casemate", 6}, {"char", 13}, {"maison", 3}, {"cour_d_eau", 9}, {"chemin", 8}};
constexpr Mot LIEUX[] = {{"autour", 0}, {"devant", 0}, {"derriere", 0}, {"gauche", 0}, {"droite", 0}, {"partout", 0}, {"route", 0}, {"colline", 0}, {"centre", 0}, {"ravin", 0}, {"herbe", 0}, {"crete", 1}, {"milieu", 2}, {"sommet", 1}, {"riviere", 0}, {"eau", 0}, {"tranchee", 0}, {"village", 0}, {"foret", 0}};
constexpr int BORNES[] = {6, 600, 260, 16, 60, 60, 6, 2, 1, 1, 3, 8, 120, 12};
// Des mots comme on les écrit : sans accent, sans majuscule, au singulier.
std::string net(const std::string& s) {
    std::string r; for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = (unsigned char)s[i]; if (c == 0xC3 && i + 1 < s.size()) { const unsigned char d = (unsigned char)s[++i] | 0x20; r += d >= 0xA0 && d <= 0xA5 ? 'a' : d == 0xA7 ? 'c' : d >= 0xA8 && d <= 0xAB ? 'e' : d >= 0xAC && d <= 0xAF ? 'i' : d >= 0xB2 && d <= 0xB6 ? 'o' : 'u'; }
        else if (c < 0x80) r += c == ' ' || c == '-' || c == '\'' ? '_' : char(std::tolower(c));
    }
    while (r.size() > 2 && (r.back() == 's' || r.back() == 'x')) r.pop_back(); return r;
}
template <size_t N> int mot(const Mot (&l)[N], const std::string& s) { const std::string n = net(s); for (auto& m : l) if (n == m.mot || n == net(m.mot)) return m.n; return -1; }
template <size_t N> std::string permis(const Mot (&l)[N], int n) { std::string r; for (int i = 0; i < n; ++i) r += (i ? ", " : "") + std::string(l[i].mot); return r; }
float part(const Json& j, float defaut, const char* ou, std::string& fautes) {
    if (j.genre == Json::Rien) return defaut; if (j.genre == Json::Vrai) return j.b ? .6f : 0; if (j.genre == Json::Nombre) return float(std::clamp(j.n > 1 && j.n <= 100 && j.n >= 2 ? j.n / 100 : j.n, 0., 1.));
    if (j.genre == Json::Texte) { const std::string m = net(j.t); if (m == "aucun" || m == "rien") return 0; if (m == "peu") return .25f; if (m == "moyen") return .5f; if (m == "beaucoup" || m == "plein") return 1; }
    fautes += std::string("terrain.") + ou + " : un nombre de 0 à 1\n"; return defaut;
}
std::string genreDe(const std::string& s, std::string_view g1, std::string_view g2) {  // une famille connue, écrite au mieux
    const std::string n = net(s); for (auto& f : FAMILLES) if ((f.genre == g1 || f.genre == g2) && net(std::string(f.id)) == n) return std::string(f.id);
    const std::pair<const char*, const char*> autres[] = {{"mousse", "moussu"}, {"gre", "strates"}, {"granit", "bloc"}, {"arbre_mort", "mort"}, {"tronc", "brise"}, {"brule", "brise"}, {"calcine", "brise"}, {"parasol", "pin"}, {"conifere", "sapin"}, {"neige", g1 == "arbre" ? "sapin-neige" : "enneige"}, {"cocotier", "palmier"}, {"feuillu", "chene"}, {"pointu", "aiguille"}, {"arrondi", "rond"}, {"volcanique", "lave"}, {"pierre", "bloc"}};
    for (auto& [a, b] : autres) if (n.starts_with(a)) if (auto* f = famille(b); f && (f->genre == g1 || f->genre == g2)) return b;
    return {};
}
}  // namespace

bool lireTerrain(const Json& j, Terrain& t, std::string& fautes, std::string& manque) {
    if (j.genre == Json::Rien) return true;
    const size_t avant = fautes.size(); if (j.genre != Json::Objet && j.genre != Json::Texte) { fautes += "terrain : un objet {\"genre\": …}\n"; return false; }
    t.dit = true; auto nombre = [](const Json& x, float d) { return x.genre == Json::Nombre && std::isfinite(x.n) ? float(x.n) : d; };
    if (const Json& g = j.genre == Json::Texte ? j : j["genre"]; g.genre == Json::Texte) { if (const int k = mot(GENRES, g.t); k >= 0) t.genre = Terrain::Genre(k); else fautes += "terrain.genre : " + permis(GENRES, 14) + "\n"; }
    else if (g.genre != Json::Rien) fautes += "terrain.genre : " + permis(GENRES, 14) + "\n";
    if (j.genre == Json::Texte) return fautes.size() == avant;
    if (const Json& g = j["graine"]; g.genre == Json::Nombre) t.graine = uint32_t(int64_t(std::clamp(g.n, -1e9, 1e9)));
    t.relief = part(j["relief"], t.relief, "relief", fautes); t.taille = std::clamp(nombre(j["taille"], t.taille), .5f, 1.2f);
    if (const Json& s = j["sol"]; s.genre == Json::Texte && !s.t.empty()) { if (const int k = mot(SOLS, s.t); k >= 0) t.sol = k; else fautes += "terrain.sol : " + permis(SOLS, 11) + "\n"; }
    auto semis = [&](const char* nom, Terrain::Semis& s, std::string_view a, std::string_view b, const char* dit) {
        const Json& x = j[nom]; if (x.genre == Json::Nombre || x.genre == Json::Vrai) { s.quantite = part(x, -1, nom, fautes); return; }
        const Json& g = x.genre == Json::Texte ? x : x["genre"]; if (x.genre == Json::Objet) s.quantite = part(x["quantite"], s.quantite, nom, fautes);
        if (g.genre == Json::Texte && !g.t.empty()) { const std::string n = net(g.t); if (n == "aucun" || n == "rien") s.quantite = 0; else if (auto f = genreDe(g.t, a, b); !f.empty()) s.genre = f; else manque += std::string("Ces ") + dit + " n'existent pas encore (" + g.t + ") : ceux du lieu les remplacent.\n"; }
    };
    semis("rochers", t.rochers, "rocher", "rocher", "rochers"); semis("arbres", t.arbres, "arbre", "plante", "arbres");
    if (const Json& e = j["eau"]; e.genre == Json::Objet) t.eau = part(e["quantite"], e["genre"].genre == Json::Texte && net(e["genre"].t) == "aucun" ? 0 : .5f, "eau.quantite", fautes); else if (e.genre == Json::Texte) t.eau = net(e.t) == "aucun" || net(e.t) == "rien" ? 0 : .5f; else t.eau = part(e, t.eau, "eau", fautes);
    if (const Json& l = j["elements"]; l.genre == Json::Liste) {
        t.elements.clear(); for (auto& x : l.l) {
            const Json& g = x.genre == Json::Texte ? x : x["genre"]; Terrain::Element e; if (g.genre != Json::Texte) { fautes += "terrain.elements : chacun a un \"genre\"\n"; continue; }
            const int k = mot(QUOI, g.t); if (k < 0) { fautes += "terrain.elements.genre « " + g.t + " » : " + permis(QUOI, 14) + "\n"; continue; } e.quoi = Terrain::Quoi(k);
            if (x.genre == Json::Objet) {
                if (const Json& n = x["nombre"]; n.genre == Json::Nombre) { e.nombre = int(std::clamp(n.n, 0., 1e6)); if (e.nombre > BORNES[k]) { manque += "Trop de choses au même endroit (" + g.t + ") : " + std::to_string(BORNES[k]) + " au plus.\n"; e.nombre = BORNES[k]; } }
                e.etendue = std::clamp(nombre(x["etendue"], 0), 0.f, 230.f);
                if (const Json& o = x["ou"]; o.genre == Json::Objet) { e.ou.mot = "point"; e.ou.x = std::clamp(nombre(o["x"], 0), -400.f, 400.f); e.ou.z = std::clamp(nombre(o["z"], 0), -400.f, 400.f); }
                else if (o.genre == Json::Texte && !o.t.empty()) { const std::string n = net(o.t); for (auto& m : LIEUX) if (n == net(m.mot)) e.ou.mot = m.n == 1 ? "colline" : m.n == 2 ? "centre" : m.mot; }  // un mot inconnu ici : là où c'est bien
            }
            t.elements.push_back(e);
        }
    } else if (l.genre != Json::Rien) fautes += "terrain.elements : une liste\n";
    return fautes.size() == avant;
}

const std::string& formatTerrain() {
    static const std::string s = "\"terrain\": {\"genre\": " + permis(GENRES, 14) + " ; \"graine\": un entier, change le lieu ; \"relief\": 0 plat à 1 très marqué ; \"taille\": 0.5 à 1.2 ; \"sol\": " + permis(SOLS, 11)
        + " ; \"rochers\": {\"genre\": bloc, rond, moussu, dalle, aiguille, strates, vent, basalte, lave, enneige, \"quantite\": 0 à 1} ; \"arbres\": {\"genre\": chene, bouleau, pin, sapin, sapin-neige, palmier, acacia, saule, mort, brise, buisson, cactus, roseau, \"quantite\": 0 à 1} ; \"eau\": 0 à 1 ; "
        "\"elements\": [{\"genre\": " + permis(QUOI, 14) + ", \"nombre\", \"ou\": autour, devant, derriere, gauche, droite, partout, route, colline, centre ou {\"x\",\"z\"} en mètres depuis le joueur (z négatif : devant lui), \"etendue\": m}]}. Tout est facultatif : chaque genre a déjà son sol, ses rochers, ses arbres et ses éléments.";
    return s;
}

std::vector<std::string> actifs(const Terrain& t) {
    std::vector<std::string> l{"rocher", "arbre"}; if (!t.dit) return l;
    for (auto& f : famillesDe(t)) if (auto* x = famille(f)) for (int k = 1; k <= x->n; ++k) if (std::string id = std::string(f) + "-" + std::to_string(k); std::find(l.begin(), l.end(), id) == l.end()) l.push_back(id);
    return l;
}
}  // namespace ep
