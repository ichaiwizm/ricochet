// Les sons d'un monde : la fiche et les prises lues une fois, puis du fil du jeu au fil du son sans verrou.
#include "SonsLieu.hpp"
#include "Garde.hpp"
#include "Json.hpp"
#include "Tete.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <utility>
namespace sm {
namespace {
constexpr int BLOC = 64, VOIX = 48, AMBIANCES = 24, ATTACHES = 24;          // le reste des voix est aux bruits brefs
constexpr float PRES = .35f, LARGE = 2;                      // en deçà, on ne s'approche plus. Une boucle est une étendue, et la fiche peut dire `large` une grosse chose : l'une et l'autre s'arrêtent plus loin
constexpr float ECOUTE = 8;                                  // pascals à l'oreille vers haut-parleur : 60 dB donnent -16 dB d'efficace, avant le volume
constexpr float MAIN[3] = {0, .42f, -.14f};                  // un livre tenu devant les yeux, dans le repère de la tête
constexpr double PASSAGE = 1, RELAIS = 6;                    // une heure de part et d'autre de sa borne, un bruit entre ou sort. Si l'heure saute, il met quand même six secondes
float db(float x) { return std::pow(10.f, x / 20); }

/// Les heures où l'on s'entend, de 0 à 24, par-dessus minuit si la fin vient avant le début. Sans borne, toujours.
struct Heures {
    double de = 0, a = 0; bool toujours = true;
    double part(double h) const {                            // de 0 à 1 ; deux bruits qui partagent une borne se complètent
        if (toujours) return 1;
        const auto tour = [](double x) { return x - 24 * std::floor(x / 24); }; const double l = tour(a - de), x = tour(h - de);
        return x <= l ? std::min(1., .5 + std::min(x, l - x) / (2 * PASSAGE)) : std::max(0., .5 - std::min(x - l, 24 - x) / (2 * PASSAGE));
    }
};
float dose(double part) { return part >= 1 ? 1.f : float(std::sin(part * 1.5707963267948966)); }      // la somme des énergies reste la même pendant le relais

struct Prise { std::string fichier; std::vector<int16_t> x; };
struct Famille { std::string nom; bool boucle = false; float pascals = 0, portee = 1; std::vector<Prise> v; int derniere = -1; };
struct Zone { int famille = -1; float gain = 1; uint32_t matieres = 0; float bas[3] = {-1e9f, -1e9f, -1e9f}, haut[3] = {1e9f, 1e9f, 1e9f}; };
struct Ambiance { int famille = 0, variante = 0, suit = -1; float ou[3] = {}, gain = 1, portee = 1; Heures heures; double part = 1; };
struct Hasard { int famille = 0; float min = 1, max = 1, gain = 1, portee = 1; std::vector<std::array<float, 3>> ou; std::vector<int> suit; double reste = 0; int dernier = -1; bool large = false; Heures heures; };
struct Regle { std::string quand, geste; int famille = 0; float retard = 0, gain = 1, chance = 1; bool main = false, large = false; };

struct Instant { int famille = 0, suit = 0; std::vector<double> quand; float gain = 1, portee = 1, chance = 1, ou[3] = {}; bool pose = false, large = false; Heures heures; };

// MARK: la fiche
struct Refus { std::string dit; };
[[noreturn]] void refuser(const std::string& ou, const std::string& dit) { throw Refus{ou + " : " + dit}; }
std::string cite(const std::string& s) { return "« " + s + " »"; }
void mots(const Json& j, const std::string& ou, const std::set<std::string>& permis) {
    if (j.genre != Json::Objet) refuser(ou, "un objet JSON est attendu.");
    std::set<std::string> vus;
    for (const auto& [cle, valeur] : j.o) {
        if (!permis.count(cle)) refuser(ou, "mot inconnu " + cite(cle) + ".");
        if (!vus.insert(cle).second) refuser(ou, "mot répété " + cite(cle) + ".");
    }
}
bool a(const Json& j, const char* cle) { return j[cle].genre != Json::Rien; }
float nombre(const Json& v, const std::string& ou, const std::string& cle, double bas, double haut) {
    if (v.genre != Json::Nombre || !(v.n >= bas && v.n <= haut)) refuser(ou, cite(cle) + " attend un nombre de " + Json(bas).texte() + " à " + Json(haut).texte() + ".");
    return float(v.n);
}
float nombre(const Json& j, const std::string& ou, const char* cle, double bas, double haut, float defaut) { return a(j, cle) ? nombre(j[cle], ou, cle, bas, haut) : defaut; }
std::string texte(const Json& j, const std::string& ou, const char* cle) { if (j[cle].genre != Json::Texte || j[cle].t.empty()) refuser(ou, cite(cle) + " attend un texte."); return j[cle].t; }
const std::vector<Json>& liste(const Json& j, const std::string& ou, const char* cle, size_t bas, size_t haut) {
    static const std::vector<Json> vide; if (!a(j, cle) && !bas) return vide;
    if (j[cle].genre != Json::Liste || j[cle].l.size() < bas || j[cle].l.size() > haut) refuser(ou, cite(cle) + " attend une liste de " + Json(int(bas)).texte() + " à " + Json(int(haut)).texte() + " éléments.");
    return j[cle].l;
}
void point(const Json& v, const std::string& ou, float (&r)[3]) {
    if (v.genre != Json::Liste || v.l.size() != 3) refuser(ou, "« ou » attend trois coordonnées.");
    for (size_t k = 0; k < 3; ++k) r[k] = nombre(v.l[k], ou, "ou", -4096, 4096);
}
void bornes(const Json& j, const std::string& ou, const char* cle, double bas, double haut, float& x, float& y) {
    if (!a(j, cle)) return;
    const auto& l = liste(j, ou, cle, 2, 2); x = nombre(l[0], ou, cle, bas, haut); y = nombre(l[1], ou, cle, bas, haut);
    if (y < x) refuser(ou, cite(cle) + " attend le plus petit d'abord.");
}
bool contenu(const std::filesystem::path& f, std::string& r) {
    std::ifstream s(f, std::ios::binary); if (!s) return false;
    r.assign(std::istreambuf_iterator<char>(s), std::istreambuf_iterator<char>()); return true;
}
uint32_t entier(const std::string& s, size_t k, int n) { uint32_t r = 0; for (int i = 0; i < n; ++i) r |= uint32_t(uint8_t(s[k + size_t(i)])) << (8 * i); return r; }
std::vector<int16_t> lireWav(const std::filesystem::path& f, const std::string& nom) {
    std::string s; if (!contenu(f, s)) refuser(nom, "prise absente.");
    if (s.size() < 12 || s.compare(0, 4, "RIFF") || s.compare(8, 4, "WAVE")) refuser(nom, "prise illisible.");
    bool bon = false;
    for (size_t k = 12; k + 8 <= s.size();) {
        const size_t n = entier(s, k + 4, 4), o = k + 8; if (n > s.size() - o) break;
        if (!s.compare(k, 4, "fmt ") && n >= 16) bon = entier(s, o, 2) == 1 && entier(s, o + 2, 2) == 1 && entier(s, o + 4, 4) == uint32_t(SonsLieu::FREQUENCE) && entier(s, o + 14, 2) == 16;
        if (!s.compare(k, 4, "data") && bon && n >= 2 * BLOC) { std::vector<int16_t> r(n / 2); for (size_t i = 0; i < r.size(); ++i) r[i] = int16_t(entier(s, o + 2 * i, 2)); return r; }
        k = o + n + (n & 1);
    }
    refuser(nom, "la prise doit être en une voie, 48 kHz, 16 bits.");
}

// MARK: ce qui passe d'un fil à l'autre
struct Oreille { float p[3] = {0, 0, 1.6f}, droite[3] = {1, 0, 0}, devant[3] = {0, 1, 0}, haut[3] = {0, 0, 1}; };
struct Ordre {
    enum Quoi : uint8_t { Situer, Naitre, Bouger, Doser } quoi = Situer; int8_t suit = -1, ambiance = -1;      // suit : l'attache que la voix accompagne ; ambiance : son rang dans la fiche
    Oreille oreille; const Prise* prise = nullptr; bool boucle = false, main = false, large = false;
    float ou[3] = {}, force = 0, portee = 1, retard = 0, pas = 1, part = 0, dose = 1;      // force : pascals à un mètre pour un échantillon plein ; part : où la boucle commence ; dose : ce que l'heure en laisse
};
struct File {  // un seul fil écrit, un seul lit
    static constexpr uint32_t N = 512; std::array<Ordre, N> l; std::atomic<uint32_t> e{0}, s{0};
    bool poser(const Ordre& o) { const uint32_t k = e.load(std::memory_order_relaxed); if (k - s.load(std::memory_order_acquire) >= N) return false; l[k % N] = o; e.store(k + 1, std::memory_order_release); return true; }
    const Ordre* lire() { const uint32_t k = s.load(std::memory_order_relaxed); return k != e.load(std::memory_order_acquire) ? &l[k % N] : nullptr; }
    void lu() { s.store(s.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
};
struct Voix { const Prise* prise = nullptr; bool boucle = false, main = false, large = false; int8_t suit = -1, ambiance = -1; float p[3] = {}, force = 0, portee = 1, dose = 1, gain = -1; double tete = 0, pas = 1; int retard = 0; };
float point3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
}  // namespace

struct SonsLieu::Dedans {
    // La fiche
    std::vector<Famille> familles; std::vector<Ambiance> ambiances; std::vector<Hasard> hasards; std::vector<Regle> regles; std::vector<Instant> instants; std::vector<Zone> sols; int ailleurs = -1;
    std::vector<AttacheLieu> attaches; bool lesMatieres = false;
    float foulee[2] = {.74f, 1.2f}, ensemble = ECOUTE; bool ouvert = false;      // ensemble : le niveau de tout le lieu, sous la musique
    // Fil du jeu
    double temps = 0, heure = 12; float chemin = 0; bool marchait = false, parties = false; uint32_t h = 2463534242u; std::atomic<float> vol{.8f}; Oreille ici; std::vector<EtatAttache> etats;
    File file;
    // Fil du son
    std::array<Voix, VOIX> v; std::array<Oreilles, VOIX> tetes; Oreille oreille; scene::Garde garde; float G[BLOC] = {}, D[BLOC] = {}, gainVol = -1; int reste = 0;

    float hasard() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return float(h >> 8) * (1.f / 16777216); }
    bool permet(const Heures& l) { const double p = l.part(heure); return p >= 1 || (p > 0 && double(hasard()) < p); }      // un bruit bref se raréfie, il ne faiblit pas
    int variante(Famille& f) {                                  // jamais la même deux fois de suite
        const int n = int(f.v.size()); if (n == 1) return 0;
        int k = int(hasard() * float(f.derniere < 0 ? n : n - 1)); if (f.derniere >= 0 && k >= f.derniere) ++k;
        return f.derniere = std::min(k, n - 1);
    }
    void partir(std::vector<Depart>* journal, int famille, const float* ou, float gain, float portee, float retard, bool main, int choisie = -1, int suit = -1, int ambiance = -1, bool large = false) {
        Famille& f = familles[size_t(famille)]; const int k = choisie >= 0 ? choisie : variante(f);
        Ordre o; o.quoi = Ordre::Naitre; o.prise = &f.v[size_t(k)]; o.boucle = f.boucle; o.main = main; o.large = f.boucle || large; std::copy_n(ou, 3, o.ou); o.portee = portee; o.part = hasard(); o.suit = int8_t(suit); if (ambiance >= 0) { o.ambiance = int8_t(ambiance); o.dose = dose(ambiances[size_t(ambiance)].part); }
        // Un bruit bref ne revient jamais tout à fait pareil : ±2,5 % de hauteur, ±1,5 dB.
        const float ecart = f.boucle ? 0 : (hasard() - .5f) * 3; if (!f.boucle) o.pas = 1 + (hasard() - .5f) * .05f;
        o.force = f.pascals * gain * db(ecart);
        float d[3]; for (int i = 0; i < 3; ++i) d[i] = ou[i] - ici.p[i];
        o.retard = retard + (main || f.boucle ? 0 : std::sqrt(point3(d, d)) / 343);
        if (file.poser(o) && journal) journal->push_back({temps + o.retard, o.prise->fichier, {ou[0], ou[1], ou[2]}, 20 * std::log10(gain * db(ecart)), double(o.retard)});
    }
    void lire(const Json&, const Json& index, const std::filesystem::path& prises, const std::vector<std::string>& gestes);
    void naitre(const Ordre&); void bloc();
};

const std::vector<std::string>& SonsLieu::moments() {
    static const std::vector<std::string> l{"s-asseoir", "assis", "se-lever", "debout", "ouvre", "ferme", "lit", "page", "referme", "prend", "pose", "regarde"};
    return l;
}
const std::vector<std::string>& SonsLieu::matieres() {
    static const std::vector<std::string> l{"pierre", "bois", "toit", "enduit", "tissu", "feuillage", "metal", "terre", "eau", "", "", "neige"};
    return l;
}
SonsLieu::SonsLieu() : d_(std::make_unique<Dedans>()) {}
SonsLieu::~SonsLieu() = default;
bool SonsLieu::disponible() const { return d_->ouvert; }
void SonsLieu::fermer() { const float v = d_->vol; d_ = std::make_unique<Dedans>(); d_->vol = v; }
const std::vector<AttacheLieu>& SonsLieu::attaches() const { return d_->attaches; }
bool SonsLieu::lesMatieres() const { return d_->lesMatieres; }
void SonsLieu::volume(float v) { d_->vol = std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : 0; }

void SonsLieu::Dedans::lire(const Json& j, const Json& index, const std::filesystem::path& prises, const std::vector<std::string>& gestes) {
    const auto famille = [&](const Json& x, const std::string& ou, const char* cle, bool boucle) {
        const std::string nom = texte(x, ou, cle);
        int k = 0; while (k < int(familles.size()) && familles[size_t(k)].nom != nom) ++k;
        if (k == int(familles.size())) {
            const Json& s = index["sons"][nom]; if (s.genre != Json::Objet) refuser(ou, "son inconnu " + cite(nom) + ".");
            Famille f; f.nom = nom; f.boucle = s["boucle"].b; f.pascals = nombre(s["pascals"], nom, "pascals", 1e-6, 1e4); f.portee = nombre(s["portee"], nom, "portee", .5, 2000);
            for (const auto& v : liste(s, nom, "variantes", 1, 32)) { const std::string n = texte(v, nom, "fichier"); if (n.find('/') != std::string::npos) refuser(nom, "nom de prise invalide."); f.v.push_back({n, lireWav(prises / n, n)}); }
            familles.push_back(std::move(f));
        }
        if (familles[size_t(k)].boucle != boucle) refuser(ou, cite(nom) + (boucle ? " ne tourne pas en boucle." : " tourne en boucle."));
        return k;
    };
    const auto gain = [](const Json& x, const std::string& ou) { return db(nombre(x, ou, "gain", -30, 12, 0)); };
    const auto suivre = [&](const Json& x, const Json& nom, const std::string& ou) {      // un objet et l'un de ses mouvements, comptés une fois
        AttacheLieu q; q.objet = nom.t; if (nom.genre != Json::Texte || q.objet.empty()) refuser(ou, "« suit » attend le nom d'un objet."); const float n = nombre(x, ou, "mouvement", 1, 8, 1); if (n != std::floor(n)) refuser(ou, "« mouvement » attend un rang entier."); q.mouvement = int(n);
        size_t k = 0; while (k < attaches.size() && (attaches[k].objet != q.objet || attaches[k].mouvement != q.mouvement)) ++k;
        if (k == attaches.size()) { if (k == ATTACHES) refuser(ou, "trop d'objets suivis."); attaches.push_back(q); }
        return int(k);
    };
    const auto heures = [&](const Json& x, const std::string& ou, Heures& h) {
        if (!a(x, "heures")) return;
        const auto& l = liste(x, ou, "heures", 2, 2); h.de = nombre(l[0], ou, "heures", 0, 24); h.a = nombre(l[1], ou, "heures", 0, 24); h.toujours = false;
        if (h.de == h.a || std::abs(h.de - h.a) == 24) refuser(ou, "« heures » attend un début et une fin différents.");
    };
    const auto large = [&](const Json& x, const std::string& ou) { if (a(x, "large") && x["large"].genre != Json::Vrai) refuser(ou, "« large » attend true ou false."); return x["large"].b; };
    mots(j, "fiche", {"version", "niveau", "heure", "ambiances", "hasards", "instants", "pas", "gestes"});
    if (j["version"].genre != Json::Nombre || j["version"].n != 1) refuser("fiche", "version inconnue.");
    ensemble = ECOUTE * db(nombre(j, "fiche", "niveau", -40, 0, 0)); heure = nombre(j, "fiche", "heure", 0, 24, 12);
    for (const auto& x : liste(j, "fiche", "ambiances", 0, AMBIANCES)) {
        const std::string ou = "ambiance " + Json(int(ambiances.size() + 1)).texte(); mots(x, ou, {"son", "variante", "ou", "suit", "gain", "portee", "heures"});
        Ambiance m; m.famille = famille(x, ou, "son", true); const Famille& f = familles[size_t(m.famille)];
        const float n = nombre(x, ou, "variante", 1, double(f.v.size()), 1); if (n != std::floor(n)) refuser(ou, "« variante » attend un rang entier."); m.variante = int(n) - 1;
        if (a(x, "suit")) { if (a(x, "ou")) refuser(ou, "« ou » et « suit » ne vont pas ensemble."); m.suit = suivre(x, x["suit"], ou); } else point(x["ou"], ou, m.ou);
        m.gain = gain(x, ou); m.portee = nombre(x, ou, "portee", .5, 2000, f.portee); heures(x, ou, m.heures); ambiances.push_back(m);
    }
    for (const auto& x : liste(j, "fiche", "hasards", 0, 32)) {
        const std::string ou = "hasard " + Json(int(hasards.size() + 1)).texte(); mots(x, ou, {"son", "attente", "ou", "suit", "gain", "portee", "large", "heures"});
        Hasard m; m.famille = famille(x, ou, "son", false); if (!a(x, "attente")) refuser(ou, "« attente » manque."); bornes(x, ou, "attente", .5, 3600, m.min, m.max);
        if (a(x, "suit")) { if (a(x, "ou")) refuser(ou, "« ou » et « suit » ne vont pas ensemble."); for (const auto& q : liste(x, ou, "suit", 1, 32)) m.suit.push_back(suivre(x, q, ou)); }
        else for (const auto& p : liste(x, ou, "ou", 1, 32)) { float q[3]; point(p, ou, q); m.ou.push_back({q[0], q[1], q[2]}); }
        m.gain = gain(x, ou); m.portee = nombre(x, ou, "portee", .5, 2000, familles[size_t(m.famille)].portee); m.reste = m.min * hasard(); m.large = large(x, ou); heures(x, ou, m.heures); hasards.push_back(m);
    }
    for (const auto& x : liste(j, "fiche", "instants", 0, 32)) {
        const std::string ou = "instant " + Json(int(instants.size() + 1)).texte(); mots(x, ou, {"son", "suit", "mouvement", "quand", "ou", "gain", "portee", "chance", "large", "heures"});
        Instant m; m.famille = famille(x, ou, "son", false); m.suit = suivre(x, x["suit"], ou);
        if (a(x, "ou")) { point(x["ou"], ou, m.ou); m.pose = true; }
        for (const auto& q : liste(x, ou, "quand", 1, 16)) { m.quand.push_back(nombre(q, ou, "quand", 0, 1)); if (m.quand.back() == 1) refuser(ou, "« quand » attend une part de la période, de 0 à moins de 1."); }
        m.gain = gain(x, ou); m.portee = nombre(x, ou, "portee", .5, 2000, familles[size_t(m.famille)].portee); m.chance = nombre(x, ou, "chance", 0, 1, 1); m.large = large(x, ou); heures(x, ou, m.heures); instants.push_back(m);
    }
    if (a(j, "pas")) {
        const Json& p = j["pas"]; mots(p, "pas", {"foulee", "sols", "ailleurs"}); bornes(p, "pas", "foulee", .3, 2.5, foulee[0], foulee[1]);
        for (const auto& x : liste(p, "pas", "sols", 0, 64)) {
            const std::string ou = "sol " + Json(int(sols.size() + 1)).texte(); mots(x, ou, {"son", "x", "y", "z", "matieres", "gain"});
            Zone z; z.famille = famille(x, ou, "son", false); z.gain = gain(x, ou); const char* const axes[] = {"x", "y", "z"}; for (int k = 0; k < 3; ++k) bornes(x, ou, axes[k], -4096, 4096, z.bas[k], z.haut[k]);
            if (a(x, "matieres")) for (const auto& q : liste(x, ou, "matieres", 1, 12)) {
                const auto& l = matieres(); const auto i = std::find(l.begin(), l.end(), q.t); if (q.t.empty() || i == l.end()) refuser(ou, "matière inconnue " + cite(q.t) + ".");
                z.matieres |= 1u << (i - l.begin()); lesMatieres = true;
            }
            sols.push_back(z);
        }
        if (a(p, "ailleurs")) ailleurs = famille(p, "pas", "ailleurs", false);
        if (sols.empty() && ailleurs < 0) refuser("pas", "aucun sol.");
    }
    for (const auto& x : liste(j, "fiche", "gestes", 0, 64)) {
        const std::string ou = "geste " + Json(int(regles.size() + 1)).texte(); mots(x, ou, {"quand", "geste", "son", "retard", "gain", "chance", "main", "large"});
        Regle r; r.quand = texte(x, ou, "quand"); const auto& l = moments(); if (std::find(l.begin(), l.end(), r.quand) == l.end()) refuser(ou, "moment inconnu " + cite(r.quand) + ".");
        if (a(x, "geste")) { r.geste = texte(x, ou, "geste"); if (std::find(gestes.begin(), gestes.end(), r.geste) == gestes.end()) refuser(ou, "ce lieu n'a pas de geste " + cite(r.geste) + "."); }
        r.famille = famille(x, ou, "son", false); r.retard = nombre(x, ou, "retard", 0, 5, 0); r.gain = gain(x, ou); r.chance = nombre(x, ou, "chance", 0, 1, 1); r.large = large(x, ou);
        if (a(x, "main")) { if (x["main"].genre != Json::Vrai) refuser(ou, "« main » attend true ou false."); r.main = x["main"].b; }
        regles.push_back(r);
    }
    if (familles.empty()) refuser("fiche", "aucun son.");
}

/// Un défaut connu d'un lieu déjà livré se corrige dans `corrections.json`, éteint tant que `actif` n'y est pas vrai : sa fiche ne bouge pas.
static void corriger(Json& fiche, const Json& c) {
    if (!c["actif"].b) return;
    const auto mettre = [](Json& j, const char* k, const Json& v) { for (auto& [nom, x] : j.o) if (nom == k) { x = v; return; } j.ajouter(k, v); };
    for (auto& [partie, liste] : fiche.o) if (partie == "ambiances" || partie == "hasards" || partie == "instants") for (auto& x : liste.l) {
        if (const Json& g = c["gains"][x["son"].t]; g.genre == Json::Nombre) mettre(x, "gain", g);
        if (partie != "ambiances") for (const auto& q : c["large"].l) if (q.t == x["son"].t) mettre(x, "large", true);
    }
}

std::string SonsLieu::ouvrir(const std::string& monde, const std::vector<std::string>& gestes) {
    namespace fs = std::filesystem; const fs::path fiche = fs::path(monde) / "sons.json", prises = fs::path(monde).parent_path() / "commun" / "sons";
    std::error_code e; if (!fs::exists(fiche, e) && !e) return "";
    std::string s; Json j, index;
    if (!contenu(fiche, s) || !Json::lire(s, j)) return "La fiche des sons de ce monde est illisible.";
    if (!contenu(prises / "sons.json", s) || !Json::lire(s, index) || index["version"].n != 1) return "L'index des sons est illisible.";
    if (Json c; contenu(prises / "corrections.json", s)) { if (!Json::lire(s, c)) return "Les corrections des sons sont illisibles."; corriger(j, c["lieux"][fs::path(monde).filename().string()]); }
    auto d = std::make_unique<Dedans>(); d->vol = d_->vol.load();
    try { d->lire(j, index, prises, gestes); } catch (const Refus& r) { return "Fiche des sons, " + r.dit; }
    d->ouvert = true; d_ = std::move(d); return "";
}

// MARK: fil du jeu
void SonsLieu::geste(const std::string& quand, const std::string& id, const float ou[3]) {
    auto& d = *d_; if (!d.ouvert) return;
    for (const auto& r : d.regles) if (r.quand == quand && (r.geste.empty() || r.geste == id) && (r.chance >= 1 || d.hasard() < r.chance))
        d.partir(journal, r.famille, ou, r.gain, d.familles[size_t(r.famille)].portee, r.retard, r.main, -1, -1, -1, r.large);
}
void SonsLieu::heure(double h) { if (std::isfinite(h) && h >= 0) d_->heure = h; }
void SonsLieu::suivre(const EcouteLieu& a, double dt, const EtatAttache* etats) {
    auto& d = *d_; if (!d.ouvert) return;
    dt = std::clamp(dt, 0., .1); d.temps += dt;
    std::copy_n(a.oreille, 3, d.ici.p); std::copy_n(a.droite, 3, d.ici.droite); std::copy_n(a.devant, 3, d.ici.devant); std::copy_n(a.haut, 3, d.ici.haut);
    Ordre o; o.oreille = d.ici; d.file.poser(o);
    // Les objets suivis : leur place d'abord, puis ce que leur mouvement a franchi depuis l'image d'avant.
    const bool neufs = d.etats.empty(); std::vector<EtatAttache>& avant = d.etats;
    if (!d.attaches.empty() && etats) {
        if (neufs) avant.assign(etats, etats + d.attaches.size());
        for (size_t i = 0; i < d.attaches.size(); ++i) {
            float q[3]; for (int k = 0; k < 3; ++k) q[k] = etats[i].ou[k] - avant[i].ou[k];
            if (neufs || point3(q, q) > 1e-8f) { Ordre b; b.quoi = Ordre::Bouger; b.suit = int8_t(i); std::copy_n(etats[i].ou, 3, b.ou); d.file.poser(b); std::copy_n(etats[i].ou, 3, avant[i].ou); }
        }
        for (const auto& m : d.instants) {
            const double u = avant[size_t(m.suit)].tours, v = etats[m.suit].tours; if (std::abs(v - u) > .5) continue;       // l'heure a sauté : rien n'a été traversé
            const float* ou = m.pose ? m.ou : etats[m.suit].ou; float q[3]; for (int k = 0; k < 3; ++k) q[k] = ou[k] - d.ici.p[k];
            for (const double part : m.quand) if (std::floor(v - part) != std::floor(u - part) && (m.chance >= 1 || d.hasard() < m.chance) && point3(q, q) < m.portee * m.portee && d.permet(m.heures))
                d.partir(journal, m.famille, ou, m.gain, m.portee, 0, false, -1, m.pose ? -1 : m.suit, -1, m.large);
        }
        for (size_t i = 0; i < d.attaches.size(); ++i) avant[i].tours = etats[i].tours;
    }
    if (!d.parties) {
        d.parties = true;
        for (size_t i = 0; i < d.ambiances.size(); ++i) { auto& m = d.ambiances[i]; m.part = m.heures.part(d.heure); if (m.suit < 0 || etats) d.partir(journal, m.famille, m.suit < 0 ? m.ou : etats[m.suit].ou, m.gain, m.portee, 0, false, m.variante, m.suit, int(i)); }
    } else for (size_t i = 0; i < d.ambiances.size(); ++i) {
        auto& m = d.ambiances[i]; const double veut = m.heures.part(d.heure); if (veut == m.part) continue;
        Ordre b; b.quoi = Ordre::Doser; b.ambiance = int8_t(i); const double p = std::clamp(veut, m.part - dt / RELAIS, m.part + dt / RELAIS); b.dose = dose(p); if (d.file.poser(b)) m.part = p;
    }
    for (auto& m : d.hasards) if ((m.reste -= dt) <= 0) {
        const int n = int(m.suit.empty() ? m.ou.size() : m.suit.size()); int k = int(d.hasard() * float(n > 1 && m.dernier >= 0 ? n - 1 : n)); if (n > 1 && m.dernier >= 0 && k >= m.dernier) ++k;
        m.dernier = std::min(k, n - 1); const int suit = m.suit.empty() ? -1 : m.suit[size_t(m.dernier)];
        if ((suit < 0 || etats) && d.permet(m.heures)) d.partir(journal, m.famille, suit < 0 ? m.ou[size_t(m.dernier)].data() : etats[suit].ou, m.gain, m.portee, 0, false, -1, suit, -1, m.large);
        m.reste = m.min + d.hasard() * (m.max - m.min);
    }
    // Un pied se pose à chaque foulée parcourue. Le premier arrive vite : on part d'un pied déjà levé.
    if (!a.aPied || a.vitesse < .25f) { d.marchait = false; return; }
    const float k = std::clamp((a.vitesse - 1.6f) / 1.8f, 0.f, 1.f), foulee = d.foulee[0] + k * (d.foulee[1] - d.foulee[0]);
    if (!d.marchait) { d.marchait = true; d.chemin = .6f * foulee; }
    if ((d.chemin += a.vitesse * float(dt)) < foulee) return;
    d.chemin = std::fmod(d.chemin, foulee);
    int sol = d.ailleurs; float force = 1;
    for (const auto& z : d.sols) { bool dans = !z.matieres || (a.matiere >= 0 && a.matiere < 32 && (z.matieres >> a.matiere & 1)); for (int i = 0; i < 3; ++i) dans = dans && a.pieds[i] >= z.bas[i] && a.pieds[i] <= z.haut[i]; if (dans) { sol = z.famille; force = z.gain; break; } }
    if (sol >= 0) d.partir(journal, sol, a.pieds, force * db(4 * k), d.familles[size_t(sol)].portee, 0, false);          // on court : 4 dB de plus
}

// MARK: fil du son
void SonsLieu::Dedans::naitre(const Ordre& o) {
    size_t i = 0; while (i < VOIX && v[i].prise) ++i;
    if (i == VOIX) return;                                          // tout est pris : un bruit bref de plus ne s'entendrait pas
    Voix& x = v[i]; x = Voix{}; x.prise = o.prise; x.boucle = o.boucle; x.main = o.main; x.large = o.large; x.suit = o.suit; std::copy_n(o.ou, 3, x.p); x.force = o.force; x.portee = o.portee; x.ambiance = o.ambiance; x.dose = o.dose;
    x.pas = o.pas; x.retard = int(o.retard * FREQUENCE); x.tete = o.boucle ? std::floor(double(o.part) * double(o.prise->x.size() - 1)) : 0; tetes[i].vider();
}
void SonsLieu::Dedans::bloc() {
    std::memset(G, 0, sizeof G); std::memset(D, 0, sizeof D);
    while (const Ordre* o = file.lire()) { 
        if (o->quoi == Ordre::Situer) oreille = o->oreille; else if (o->quoi == Ordre::Naitre) naitre(*o);
        else if (o->quoi == Ordre::Doser) { for (auto& x : v) if (x.prise && x.ambiance == o->ambiance) x.dose = o->dose; }
        else for (auto& x : v) if (x.prise && x.suit == o->suit) std::copy_n(o->ou, 3, x.p);
        file.lu();
    }
    const float veut = vol.load(std::memory_order_relaxed);
    for (size_t i = 0; i < VOIX; ++i) {
        Voix& x = v[i]; if (!x.prise) continue;
        if (x.retard >= BLOC) { x.retard -= BLOC; continue; }
        float r[3], q[3]; for (int k = 0; k < 3; ++k) q[k] = x.p[k] - oreille.p[k];
        if (x.main) std::copy_n(MAIN, 3, r); else r[0] = point3(q, oreille.droite), r[1] = point3(q, oreille.devant), r[2] = point3(q, oreille.haut);
        const float l = std::sqrt(point3(r, r)), t = std::clamp((l / x.portee - .6f) / .4f, 0.f, 1.f);
        const float but = ensemble * x.force * x.dose / std::max(x.large ? LARGE : PRES, l) * (1 - t * t * (3 - 2 * t)) / 32768;     // en 1/distance, éteint au bout de sa portée
        if (x.gain < 0) x.gain = x.boucle ? 0 : but;
        const auto& s = x.prise->x; const int64_t n = int64_t(s.size()); float m[BLOC] = {}; bool fini = false;
        const float g0 = x.gain, pente = (std::clamp(but, g0 - .02f / 32768 - .06f * g0, g0 + .02f / 32768 + .06f * g0) - g0) / BLOC;      // un pas de côté ou un demi-tour ne claque pas
        const auto en = [&](int64_t k) -> float { if (x.boucle) return s[size_t(((k % n) + n) % n)]; return k < 0 || k >= n ? 0.f : s[size_t(k)]; };
        // Hors de portée, la boucle avance sans être lue. Son silence passe quand même par l'oreille : le filtre s'y vide à son rythme, et ne rend rien d'ancien au retour.
        if (x.boucle && g0 == 0 && but == 0) x.tete = std::fmod(x.tete + (BLOC - std::exchange(x.retard, 0)) * x.pas, double(n));
        else for (int k = std::exchange(x.retard, 0); k < BLOC; ++k) {
            const int64_t b = int64_t(x.tete); if (!x.boucle && b >= n) { fini = true; break; }
            const float f = float(x.tete - double(b)), p0 = en(b - 1), p1 = en(b), p2 = en(b + 1), p3 = en(b + 2);
            const float y = f == 0 ? p1 : p1 + .5f * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)));
            m[k] = y * (g0 + pente * float(k)); x.tete += x.pas; if (x.boucle && x.tete >= double(n)) x.tete -= double(n);
        }
        x.gain = g0 + pente * BLOC;
        const float u = l > 1e-4f ? 1 / l : 0; tetes[i].rendre(m, BLOC, r[0] * u, l > 1e-4f ? r[1] * u : 1, r[2] * u, 1, G, D);
        if (fini) x.prise = nullptr;
    }
    if (gainVol < 0) gainVol = veut * veut;
    for (int k = 0; k < BLOC; ++k) { gainVol += (veut * veut - gainVol) * .0008f; G[k] *= gainVol; D[k] *= gainVol; garde.passer(G[k], D[k]); }
}
void SonsLieu::rendre(float* G, float* D, int n) {
    auto& d = *d_;
    while (n > 0) {
        if (!d.reste) { d.bloc(); d.reste = BLOC; }
        const int k = std::min(n, d.reste), o = BLOC - d.reste; std::copy_n(d.G + o, k, G); std::copy_n(d.D + o, k, D);
        G += k; D += k; n -= k; d.reste -= k;
    }
}
}  // namespace sm
