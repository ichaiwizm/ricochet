#include "Chacune.hpp"
#include "Parties.hpp"
#include "Peau.hpp"
#include "Script.hpp"
#include "Feu.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <set>

namespace sm {
const std::vector<Projectile>& munitions(); Projectile roquette(float charge); Projectile chevrotine();  // Balistique.hpp
namespace {

// MARK: petits outils
V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float scal(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float lon(V3 a) { return std::sqrt(scal(a, a)); }
V3 croix(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 unite(V3 a, V3 sinon = {0, 1, 0}) { float l = lon(a); return l > 1e-6f ? a * (1 / l) : sinon; }
const V3 HAUT{0, 1, 0};
float site(V3 d) { return std::atan2(d[1], std::hypot(d[0], d[2])); }

std::string nb(double x) { return Json(x).texte(); }
double arrondi(double x) { if (x == 0 || !std::isfinite(x)) return 0; double p = std::pow(10, 2 - std::floor(std::log10(std::fabs(x)))); return std::round(x * p) / p; }

// MARK: valeurs
enum class T { Nombre, Point, Objets, Condition };
const char* nomT(T t) { switch (t) { case T::Nombre: return "un nombre"; case T::Point: return "un point ou une direction"; case T::Objets: return "un objet"; default: return "une condition"; } }
struct Val {
    T t = T::Nombre;
    double n = 0;
    V3 v{};
    std::vector<int> g;     // les grains désignés, présents
    bool precis = false;    // des objets montrés en un point exact
    static Val nombre(double x) { Val r; r.n = std::isfinite(x) ? x : 0; return r; }
    static Val point(V3 p) { Val r; r.t = T::Point; r.v = p; return r; }
    static Val condition(bool b) { Val r; r.t = T::Condition; r.n = b; return r; }
    static Val objets(std::vector<int> g) { Val r; r.t = T::Objets; r.g = std::move(g); return r; }
    bool vrai() const { return n != 0; }
};
struct Memoire { bool prete = false, vrai = false; double a = 0; int n = 0; V3 v{}; float haut = 0; };
struct Fonction;
struct Noeud {
    enum Genre { Nombre, Nom, Appel, Membre, Un, Deux } genre = Nombre;
    T t = T::Nombre;
    double n = 0;
    std::string s, piece;
    char op = 0;
    const Fonction* f = nullptr;
    std::vector<std::shared_ptr<Noeud>> k;
    mutable Memoire m;  // pour ce qui se guette : sommet, choc, repos
};
using N = std::shared_ptr<Noeud>;
}  // namespace

struct Acte;
struct Capacite;
struct Arme;
struct Curseur { std::string nom, variable, unite; double valeur, mini, maxi; };
struct Acte {
    const Capacite* c = nullptr;
    std::map<std::string, N> f;            // formules
    std::map<std::string, std::string> m;  // mots et noms
    std::vector<Acte> dedans, sinon;
    const N& operator[](const char* k) const { static const N rien; auto i = f.find(k); return i == f.end() ? rien : i->second; }
};
struct Continu {
    enum Genre { Souffler, Attirer, Tenir, Conduire, Battre, Tirer, Pointer, Marcher } genre; const Acte* a; double fin; int bouts; std::vector<int> g; V3 p{}, d{};
    int ouverture = 0; bool ouvre = true, aFond = false; double prochain = 0; Commande ordre{0, 0, 0, 2};  // Conduire, Battre : `bouts` est le rang de l'exemplaire ; aFond : le battant est au bout de sa course ; Tirer : `bouts` coups encore à partir, le prochain à cette heure
};
// Ce qu'un acte devait faire à un objet, pour dire après coup ce qui n'a pas eu lieu.
struct Attente { int ex; double t; V3 ou; bool casse, bouge; };
struct Cadre { const std::vector<Acte>* l; size_t k; int tour, fois; bool boucle; };

struct Script::Interne {
    Simulation& s;
    Hote& h;
    std::vector<Capacite> capacites;
    std::string phrase, manque;
    std::vector<Curseur> reglages;
    std::vector<Acte> programme;
    bool charge = false;
    // En route
    bool court = false;
    std::vector<Cadre> pile;
    std::vector<Continu> continus;
    std::map<std::string, std::vector<int>> noms;  // exemplaires
    std::vector<int> dernier;
    const Acte* attend = nullptr;
    double jusqua = 0, ecoule = 0, avant = 0;
    V3 ventAvant{};              // vent de la scène avant qu'on souffle : x, z, rafales
    double pose = 0;             // ce que l'acte en cours demande d'attendre
    int joues = 0, tirage = 0, agi = 0;
    std::vector<std::string> notes;
    std::vector<int> bout;       // le bout dont on parle, dans « pousser » et les autres
    int clicGrain = -1; V3 clicLocal{};
    std::vector<Attente> attentes;
    std::set<int> tournait;      // les moteurs en marche que rien n'a demandé d'arrêter
    Interne(Simulation& s, Hote& h);

    // MARK: lire l'état
    mutable std::map<std::pair<const Actif*, std::string>, std::vector<char>> designees;  // relu sans cesse par ce qui se guette ; vidé à chaque script
    const std::vector<char>& pieces(const Actif& a, const std::string& nom) const {
        auto [i, neuf] = designees.try_emplace({&a, nom});
        if (neuf) { i->second.assign(a.pieces.size(), 0); for (int p : designer(a, nom)) i->second[p] = 1; }
        return i->second;
    }
    std::vector<int> grains(const std::vector<int>& ex, const std::string& piece) const {
        std::vector<int> r;
        auto& G = s.grains(); auto& E = s.exemplaires();
        for (size_t i = 0; i < G.size(); ++i) {
            if (s.corps(int(i)) < 0 || std::find(ex.begin(), ex.end(), G[i].exemplaire) == ex.end()) continue;
            if (!piece.empty() && !pieces(*E[G[i].exemplaire].actif, piece)[G[i].piece]) continue;
            r.push_back(int(i));
        }
        return r;
    }
    std::vector<int> tous() const { std::vector<int> r; for (size_t i = 0; i < s.exemplaires().size(); ++i) if (!s.exemplaires()[i].poids) r.push_back(int(i)); return r; }
    std::map<int, std::vector<int>> parBout(const std::vector<int>& g) const { std::map<int, std::vector<int>> m; for (int i : g) if (s.corps(i) >= 0) m[s.corps(i)].push_back(i); return m; }
    // De chaque objet désigné, le plus gros bout : c'est lui qu'on suit quand le reste a volé. Fendu mais encore en place, il compte entier.
    std::vector<int> principal(const std::vector<int>& g) const {
        std::map<int, std::pair<double, const std::vector<int>*>> mieux;
        auto m = parBout(g);
        std::map<int, std::vector<int>> parObjet;
        for (int i : g) parObjet[s.grains()[i].exemplaire].push_back(i);
        std::set<int> groupes;
        for (auto& [e, l] : parObjet) {
            V3 c = milieu(l); float r = s.exemplaires()[e].rayon * 1.25f; bool la = true;
            for (int i : l) if (lon(s.positionTete(i) - c) > r) { la = false; break; }
            if (la) { groupes.insert(e); mieux[e] = {1e9, &l}; }
        }
        for (auto& [c, l] : m) { if (groupes.count(s.grains()[l[0]].exemplaire)) continue; double x = 0; for (int i : l) x += s.grains()[i].masse; auto& r = mieux[s.grains()[l[0]].exemplaire]; if (x > r.first) r = {x, &l}; }
        std::vector<int> r;
        for (auto& [e, x] : mieux) r.insert(r.end(), x.second->begin(), x.second->end());
        return r;
    }
    double masse(const std::vector<int>& g) const { double m = 0; for (int i : g) m += s.grains()[i].masse; return m; }
    V3 milieu(const std::vector<int>& g) const { V3 r{}; double m = 0; for (int i : g) { float x = s.grains()[i].masse; r = r + s.positionTete(i) * x; m += x; } return m > 0 ? r * float(1 / m) : V3{0, .04f, 0}; }
    V3 vitesse(const std::vector<int>& g) const { V3 r{}; double m = 0; for (int i : g) { float x = s.grains()[i].masse; r = r + s.vitesseTete(i) * x; m += x; } return m > 0 ? r * float(1 / m) : V3{}; }
    void boite(const std::vector<int>& g, V3& b, V3& h) const {
        b = {1e9f, 1e9f, 1e9f}; h = b * -1;
        for (int i : g) { V3 x, y; s.bornes(i, x, y); for (int k = 0; k < 3; ++k) { b[k] = std::min(b[k], x[k]); h[k] = std::max(h[k], y[k]); } }
        if (g.empty()) b = h = {0, 0, 0};
    }
    V3 point(const Val& v) const { return v.t != T::Objets || v.precis ? v.v : milieu(principal(v.g)); }
    V3 droite() const { auto r = h.regard(); V3 f = r.cible - r.oeil; f[1] = 0; return croix(unite(f, {0, 0, -1}), HAUT); }
    V3 fond() const { auto r = h.regard(); V3 f = r.cible - r.oeil; f[1] = 0; return unite(f, {0, 0, -1}); }
    V3 cote(const Val& q, V3 d) const {  // le milieu de la face tournée vers d
        if (q.t == T::Point || q.precis) return q.v;
        auto g = principal(q.g); V3 b, h; boite(g, b, h);
        V3 c = (b + h) * .5f, e = (h - b) * .5f;
        float k = 1e9f;
        for (int i = 0; i < 3; ++i) if (std::fabs(d[i]) > 1e-4f) k = std::min(k, e[i] / std::fabs(d[i]));
        return c + d * (k < 1e8f ? k : 0);
    }
    float hasard() { unsigned x = unsigned(++tirage) * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return float(x % 100000) / 100000.f; }
    Hote::Objet* objet(const Actif* a) const { for (auto& o : h.objets) if (o.actif == a) return &o; return nullptr; }
    // Ce qu'il faut pour abîmer ces objets-là, à leur taille et sous la gravité du moment.
    double solidite(const Val& q, int quoi, int degre) const {
        double r = 0;
        for (auto& [e, un] : [&] { std::map<int, int> m; for (int i : q.g) m[s.grains()[i].exemplaire] = 1; return m; }()) {
            auto& x = s.exemplaires()[e]; auto* o = objet(x.actif);
            if (!o) continue;
            if (o->aMesurer) { o->solidite = mesurerSolidite(o->type); o->aMesurer = false; }
            double k = x.echelle;
            r = std::max(r, quoi == 0 ? o->solidite.explosion[degre] * k * k : quoi == 1 ? o->solidite.coup[degre] * k : quoi == 2 ? o->solidite.sol[degre] : chute(o->solidite.sol[degre], o->solidite.limite * std::sqrt(k)));
        }
        return r;
    }
    // La hauteur d'où tomber pour arriver à cette vitesse ; l'air plafonne la vitesse. 400 : on n'y arrive pas.
    double chute(double v, double limite) const {
        double g = std::max(.5, double(std::fabs(s.gravite()))), l2 = limite * limite * g / 9.81;
        return v * v > .98 * l2 ? 400 : std::min(400., -l2 / (2 * g) * std::log(1 - v * v / l2));
    }
    bool abime(const std::vector<int>& g) const {
        std::map<int, std::vector<int>> parObjet;
        for (int i : g) parObjet[s.grains()[i].exemplaire].push_back(i);
        for (auto& [e, l] : parObjet) {
            std::map<int, std::vector<int>> debut; for (int i : l) debut[s.grains()[i].bout].push_back(i);
            double m = 0; for (auto& [_, d] : debut) { double r = 0; for (auto& [c, b] : parEnsemble(d)) r = std::max(r, masse(b)); m += r; }  // why: une suspension est faite de vingt bouts tenus par des axes ; tant qu'ils tiennent elle est entière
            if (m < CASSE * masse(l)) return true;
        }
        return false;
    }
    // Ce qui tient encore ensemble : une roue sur son moyeu ne fait qu'un avec la voiture.
    std::map<int, std::vector<int>> parEnsemble(const std::vector<int>& g) const { auto t = s.ensembles(); std::map<int, std::vector<int>> m; for (int i : g) if (t[i] >= 0) m[t[i]].push_back(i); return m; }
    // Combien de bouts se sont détachés depuis le départ
    int detaches(const std::vector<int>& g) const { std::set<int> debut; for (int i : g) if (s.corps(i) >= 0) debut.insert(s.grains()[i].bout); return std::max(0, int(parEnsemble(g).size()) - int(debut.size())); }
    // Ce qui n'est plus sur l'objet, nommé par sa pièce la plus lourde : « moyeu avant gauche »
    std::string partis(const std::vector<int>& g) const {
        std::map<int, std::vector<int>> debut; for (int i : g) if (s.corps(i) >= 0) debut[s.grains()[i].bout].push_back(i);
        std::vector<std::string> l; size_t n = 0;
        for (auto& [_, d] : debut) {
            auto e = parEnsemble(d); int gros = -1; double m = -1; for (auto& [c, b] : e) if (masse(b) > m) { m = masse(b); gros = c; }
            for (auto& [c, b] : e) if (c != gros) {
                ++n; const int i = *std::max_element(b.begin(), b.end(), [&](int x, int y) { return s.grains()[x].masse < s.grains()[y].masse; });
                auto& a = *s.exemplaires()[s.grains()[i].exemplaire].actif; const int o = s.grains()[i].morceau;
                std::string t = size_t(o) < a.morceaux.size() ? a.pieces[a.morceaux[o].piece].nom : ""; if (!t.empty() && l.size() < 4 && std::find(l.begin(), l.end(), t) == l.end()) l.push_back(t);
            }
        }
        std::string t = std::to_string(n) + (n > 1 ? " bouts détachés" : " bout détaché"); for (size_t k = 0; k < l.size(); ++k) t += (k ? ", " : " : ") + l[k];
        return t;
    }

    Val valeur(const N& n);
    double nombre(const Acte& a, const char* k);
    std::string mot(const Acte& a, const char* k) const { auto i = a.m.find(k); return i == a.m.end() ? "" : i->second; }
    V3 lieu(const Acte& a, const char* k) { return point(valeur(a[k])); }
    // Une direction. Un objet donné à sa place est un but : on va vers lui depuis `de`, et non selon le point où il se trouve compté depuis le milieu de la scène.
    V3 sens(const Acte& a, const char* k, const V3* de = nullptr) { const Val v = valeur(a[k]); return unite(de && v.t == T::Objets ? point(v) - *de : point(v)); }
    void note(std::string t) { if (notes.size() < 6 && std::find(notes.begin(), notes.end(), t) == notes.end()) notes.push_back(std::move(t)); }
    void liberer(const std::vector<int>& g) {  // ce qu'on tenait et qu'on lance n'est plus tenu
        std::erase_if(continus, [&](auto& c) { return c.genre == Continu::Tenir && std::any_of(g.begin(), g.end(), [&](int i) { return std::find(c.g.begin(), c.g.end(), i) != c.g.end(); }); });
    }
    void durer(Continu c) {
        double d = nombre(*c.a, "duree");
        c.fin = ecoule + d; continus.push_back(std::move(c)); ++agi;
        if (mot(*continus.back().a, "attend") == "oui") pose = d;
    }
    // Le premier véhicule parmi ces objets, ou -1
    int vehicule(const std::vector<int>& g) const { for (int i : g) if (s.exemplaires()[s.grains()[i].exemplaire].actif->machine.presente) return s.grains()[i].exemplaire; return -1; }
    V3 devant(int e) const {  // droit devant un personnage, à plat
        auto& E = s.exemplaires()[e]; const Pose P0{{}, E.posture ? E.posture->segments[0].q : std::array<float, 4>{0, 0, 0, 1}};
        V3 d = tourner(composer(s.pose(E.premierGrain), inverse(P0)), V3{1, 0, 0}); d[1] = 0; return unite(d, {1, 0, 0});
    }
    V3 cap(const std::vector<int>& g) const;  // où il va quand il avance
    bool viserVraiment(const std::vector<int>& g, bool bouge, V3& o, V3& p);
    bool pas();
    struct Canon { int grain = -1; V3 p{}, d{}; };                       // sa bouche, et où il pointe
    struct Tireur { int qui = -1, ex = -1; std::vector<int> g; const Arme* w = nullptr; };  // le personnage qui la tient, l'arme et ses pièces
    bool canonDe(const std::vector<int>& g, Canon& r) const;
    int tient(int e) const;
    bool desarmer(int e);
    Tireur tireur(const Acte& a, const char* champ = "depuis");
    V3 cible(const N& n, V3 de);
    std::array<float, 4> face(const Posture& p, V3 but, float taille) const;
    int poser(int e, const std::string& pose, const V3* but);
    double epauler(const Acte& a, bool tire = true);
    double arcBouter(const Acte& a, const Arme& w, int n, double avant);
    bool incliner(int e, const std::vector<int>& arme, const Canon& c, V3 but);
    void eclairer(const Tireur& t, const Canon& c, const Projectile& b, int plombs);
    const Arme* armeDe(const Acte& a);
    bool tirer(const Acte& a);  // un coup ; faux s'il n'y a rien à viser
    bool percer(const std::vector<int>& g, float taille);
    bool flamme = false;  // ce script a allumé quelque chose
    std::set<const Acte*> touchants;  // les tirs dont une balle au moins a touché : la suite d'une rafale peut se perdre sans qu'on le dise
    bool mouvoir(int e, int k, float v, float& part);
    bool pointer(Continu& c);  // vrai quand l'arme est au bout de son geste
    void forces(double dt);
    void finir(const Continu&);
    void montrer(const Acte& a);
    void guetter(const Acte& a);
    std::string recit() const;
    void oublier(const N& n) { if (!n) return; n->m = {}; for (auto& k : n->k) oublier(k); }
};
using I = Script::Interne;

namespace {
// MARK: les fonctions des formules — la seule liste, la consigne en est tirée
struct Fonction { const char* nom; std::vector<T> args; T rend; const char* doc; Val (*f)(I&, const Noeud&, std::vector<Val>&); };
}  // namespace
#define F(...) [](I& x, const Noeud& n, std::vector<Val>& a) -> Val { (void)x; (void)n; (void)a; __VA_ARGS__ }
static const std::vector<Fonction>& fonctions() {
    const T Nb = T::Nombre, P = T::Point, O = T::Objets, C = T::Condition;
    static const std::vector<Fonction> l = {
        {"centre", {O}, P, "au cœur de l'objet ; un objet écrit seul là où il faut un point vaut son centre", F(return Val::point(x.milieu(x.principal(a[0].g)));)},
        {"dessus", {O}, P, "au sommet de l'objet", F(return Val::point(x.cote(a[0], HAUT));)},
        {"dessous", {O}, P, "sous l'objet, au ras de sa base", F(return Val::point(x.cote(a[0], HAUT * -1));)},
        {"gauche", {O}, P, "sur son côté gauche, vu de la caméra", F(return Val::point(x.cote(a[0], x.droite() * -1));)},
        {"droite", {O}, P, "sur son côté droit", F(return Val::point(x.cote(a[0], x.droite()));)},
        {"devant", {O}, P, "sur sa face tournée vers la caméra", F(return Val::point(x.cote(a[0], x.fond() * -1));)},
        {"derriere", {O}, P, "sur sa face cachée", F(return Val::point(x.cote(a[0], x.fond()));)},
        {"sol", {P}, P, "le point du sol à la verticale", F(V3 p = x.point(a[0]); return Val::point({p[0], 0, p[2]});)},
        {"vec", {Nb, Nb, Nb}, P, "vec(vers la droite, vers le haut, vers le fond), en mètres : à ajouter à un point ou comme direction", F(return Val::point(x.droite() * float(a[0].n) + HAUT * float(a[1].n) + x.fond() * float(a[2].n));)},
        {"vers", {P, P}, P, "la direction qui va du premier au second", F(return Val::point(unite(x.point(a[1]) - x.point(a[0])));)},
        {"autour", {P, Nb, Nb}, P, "autour(point, rayon, degrés) : sur un cercle horizontal ; 0 = à droite, 90 = au fond", F(float t = float(a[2].n * M_PI / 180), r = float(a[1].n); return Val::point(x.point(a[0]) + x.droite() * (r * std::cos(t)) + x.fond() * (r * std::sin(t)));)},
        {"cap", {O}, P, "la direction où va un véhicule quand il avance, ou droit devant un personnage, à plat ; -1 * cap(o1) = derrière lui. « devant le camion » = o1 + 6 * cap(o1)", F(return Val::point(x.cap(a[0].g));)},
        {"hasard", {Nb, Nb}, Nb, "un nombre au hasard entre les deux", F(return Val::nombre(a[0].n + (a[1].n - a[0].n) * x.hasard());)},
        {"hauteur", {O}, Nb, "m entre le sol et sa base ; 0 quand il est posé", F(V3 b, h; x.boite(x.principal(a[0].g), b, h); return Val::nombre(std::max(0.f, b[1]));)},
        {"taille", {O}, Nb, "m, sa hauteur de bas en haut", F(V3 b, h; x.boite(x.principal(a[0].g), b, h); return Val::nombre(h[1] - b[1]);)},
        {"largeur", {O}, Nb, "m", F(V3 b, h; x.boite(x.principal(a[0].g), b, h); return Val::nombre(std::max(h[0] - b[0], h[2] - b[2]));)},
        {"masse", {O}, Nb, "kg", F(return Val::nombre(x.masse(a[0].g));)},
        {"vitesse", {O}, Nb, "m/s", F(return Val::nombre(lon(x.vitesse(x.principal(a[0].g))));)},
        {"distance", {P, P}, Nb, "m", F(return Val::nombre(lon(x.point(a[0]) - x.point(a[1])));)},
        {"bouts", {O}, Nb, "en combien de bouts il est", F(return Val::nombre(double(x.parEnsemble(a[0].g).size()));)},
        {"gros", {O}, O, "son plus gros bout", F(return Val::objets(x.principal(a[0].g));)},
        {"petits", {O}, O, "tous ses bouts sauf le plus gros", F(auto p = x.principal(a[0].g); std::vector<int> r; std::sort(p.begin(), p.end()); for (int i : a[0].g) if (!std::binary_search(p.begin(), p.end(), i)) r.push_back(i); return Val::objets(r);)},
        {"moitie", {O, P}, O, "moitie(objet, direction) : la part de l'objet de ce côté, par exemple moitie(o1, haut)", F(V3 c = x.milieu(a[0].g), d = x.point(a[1]); std::vector<int> r; for (int i : a[0].g) if (scal(x.s.positionTete(i) - c, d) > 0) r.push_back(i); return Val::objets(r);)},
        {"sauf", {O, O}, O, "le premier sans le second : sauf(o1, o1.trognon)", F(std::set<int> s(a[1].g.begin(), a[1].g.end()); std::vector<int> r; for (int i : a[0].g) if (!s.count(i)) r.push_back(i); return Val::objets(r);)},
        {"avec", {O, O}, O, "les deux ensemble", F(std::set<int> s(a[0].g.begin(), a[0].g.end()); s.insert(a[1].g.begin(), a[1].g.end()); return Val::objets({s.begin(), s.end()});)},
        {"explosion_fend", {O}, Nb, "J qu'il faut à une explosion en son centre pour le fendre", F(return Val::nombre(x.solidite(a[0], 0, 0));)},
        {"explosion_brise", {O}, Nb, "J pour le mettre en morceaux", F(return Val::nombre(x.solidite(a[0], 0, 1));)},
        {"coup_fend", {O}, Nb, "m/s d'un marteau à sa taille pour le fendre ; 300 = il n'y suffit pas", F(return Val::nombre(x.solidite(a[0], 1, 0));)},
        {"coup_brise", {O}, Nb, "m/s pour le mettre en morceaux", F(return Val::nombre(x.solidite(a[0], 1, 1));)},
        {"chute_fend", {O}, Nb, "m de chute pour le fendre ; 400 = il ne casse pas en tombant, l'air le freine trop : le jeter contre le sol (pousser vers bas)", F(return Val::nombre(x.solidite(a[0], 3, 0));)},
        {"chute_brise", {O}, Nb, "m de chute pour le mettre en morceaux", F(return Val::nombre(x.solidite(a[0], 3, 1));)},
        {"sol_fend", {O}, Nb, "m/s qu'il lui faut en touchant le sol ou un mur pour se fendre", F(return Val::nombre(x.solidite(a[0], 2, 0));)},
        {"sol_brise", {O}, Nb, "m/s pour s'y mettre en morceaux", F(return Val::nombre(x.solidite(a[0], 2, 1));)},
        {"sommet", {O}, C, "vrai quand il finit de monter et va redescendre", F(
            auto g = x.principal(a[0].g); double v = x.vitesse(g)[1]; auto& m = n.m;
            if (!m.prete) { m.prete = true; m.a = v; m.n = v > .05; return Val::condition(false); }
            if (v > .05) m.n = 1;
            if (m.n && v <= 0) m.vrai = true;
            return Val::condition(m.vrai);)},
        {"choc", {O}, C, "vrai au premier choc : sol, autre objet, balle", F(
            auto g = x.principal(a[0].g); V3 v = x.vitesse(g); auto& m = n.m; double t = x.s.tete(); int b = int(x.parBout(a[0].g).size());
            if (!m.prete) { m.prete = true; m.v = v; m.a = t; m.n = b; return Val::condition(false); }
            if (t > m.a) { V3 e = v - m.v; e[1] += x.s.gravite() * float(t - m.a); if (lon(e) > .25f || b > m.n) m.vrai = true; m.v = v; m.a = t; }
            return Val::condition(m.vrai);)},
        {"repos", {O}, C, "vrai quand il ne bouge plus", F(
            auto& m = n.m; double t = x.s.tete(), v = 0;
            for (int i : a[0].g) v = std::max(v, double(lon(x.s.vitesseTete(i))));
            if (!m.prete || v > .03) { m.prete = true; m.a = t; }
            return Val::condition(t - m.a > .1);)},
        {"casse", {O}, C, "vrai s'il n'est plus entier", F(return Val::condition(x.abime(a[0].g));)},
        {"existe", {O}, C, "vrai s'il en reste quelque chose", F(return Val::condition(!a[0].g.empty());)},
        {"min", {Nb, Nb}, Nb, "", F(return Val::nombre(std::min(a[0].n, a[1].n));)},
        {"max", {Nb, Nb}, Nb, "", F(return Val::nombre(std::max(a[0].n, a[1].n));)},
        {"abs", {Nb}, Nb, "", F(return Val::nombre(std::fabs(a[0].n));)},
        {"racine", {Nb}, Nb, "racine carrée", F(return Val::nombre(std::sqrt(std::max(0., a[0].n)));)},
        {"sin", {Nb}, Nb, "degrés", F(return Val::nombre(std::sin(a[0].n * M_PI / 180));)},
        {"cos", {Nb}, Nb, "degrés", F(return Val::nombre(std::cos(a[0].n * M_PI / 180));)},
    };
    return l;
}
#undef F

// Les noms qui valent quelque chose sans parenthèses
struct Nomme { const char* nom; T t; const char* doc; };
static const std::vector<Nomme>& nommes() {
    static const std::vector<Nomme> l = {
        {"haut", T::Point, "direction"}, {"bas", T::Point, "direction"}, {"gauche", T::Point, "direction, vue de la caméra"}, {"droite", T::Point, "direction"}, {"devant", T::Point, "direction, vers la caméra"}, {"fond", T::Point, "direction, à l'opposé de la caméra"},
        {"camera", T::Point, "où est l'œil"}, {"tout", T::Objets, "tous les objets"}, {"clic", T::Objets, "l'objet entier que la personne montre, au point exact montré ; clic.piece = seulement la pièce montrée (la queue, un pépin…)"}, {"dernier", T::Objets, "le dernier apparu"},
        {"bout", T::Objets, "dans pousser, tourner et jeter : chaque bout tour à tour, pour lui donner sa propre direction ou vitesse"}, {"i", T::Nombre, "le tour de la répétition, à partir de 1"}, {"j", T::Nombre, "le tour de la répétition qui l'entoure"}, {"temps", T::Nombre, "s depuis le début du script"}};
    return l;
}

// MARK: les capacités — la seule liste : la consigne, le schéma et la vérification en sortent
enum class G { Formule, Mot, Nom };
struct Param {
    const char* nom;
    G g; T t;
    double mini, maxi;
    const char* unite;
    std::string defaut;  // vide : obligatoire
    const char* doc;
    std::vector<std::string> mots;
};
// Ce que tire chaque arme de l'atelier. Le cône est la dispersion, rad ; la cadence, en coups par seconde. Une roquette éclate où elle touche.
struct Arme { const char *nom, *balle; int plombs; float cone; double cadence; };
static const Arme ARMES[] = {  // cadences et dispersions usuelles, estimations ; chevrotine 00 : neuf grains de 3,5 g à 400 m/s
    {"pistolet", "9 mm", 1, 0, 4}, {"fusil_pompe", "", 9, .022f, 1.2}, {"fusil_assaut", "7,62 × 39 M43", 1, .006f, 10}, {"fusil_sniper", ".308 Winchester", 1, 0, .8}, {"mitrailleuse", "7,62 OTAN M80", 1, .009f, 12}, {"lance_roquettes", "", 0, 0, .3}};
static const Arme* arme(const std::string& n) { for (auto& a : ARMES) if (n == a.nom) return &a; return nullptr; }
struct Capacite {
    std::string nom, doc;
    std::vector<Param> params;
    std::function<void(I&, const Acte&)> faire;  // absente : attente ou bloc, tenus par le déroulement
    int blocs = 0;                               // 1 : actes ; 2 : alors et sinon
};
static const char* AXE = "droit devant son canon";         // une cible qu'on peut taire quand c'est une arme qui tire
static bool direction(const N& n);
static const char* REGARD = "là où il regarde déjà";
static const char* VISE = "ce qui est dans ou, sinon tout";
static Param reel(const char* n, double a, double b, const char* u, const char* d, const char* doc) { return {n, G::Formule, T::Nombre, a, b, u, d, doc, {}}; }
static Param endroit(const char* n, const char* d, const char* doc) { return {n, G::Formule, T::Point, 0, 0, "", d, doc, {}}; }
static Param quoi(const char* doc, const char* d = "") { return {"quoi", G::Formule, T::Objets, 0, 0, "", d, doc, {}}; }
static Param choixDe(const char* n, std::string d, const char* doc, std::vector<std::string> l) { return {n, G::Mot, T::Nombre, 0, 0, "", d, doc, std::move(l)}; }

static Param attente() { return choixDe("attend", "oui", "oui : la suite se joue à la fin ; non : la suite se joue pendant", {"oui", "non"}); }

static void parBouts(I& x, const Acte& a, const std::function<void(const std::vector<int>&)>& f, bool lache = true) {
    Val q = x.valeur(a["quoi"]);
    if (q.g.empty()) { x.note("rien à " + a.c->nom + " : ce morceau n'est plus là"); return; }
    if (lache) x.liberer(q.g);
    // why: les pièces d'un objet coupé débordent un peu d'un bout à l'autre ; un bout ne bouge que s'il est surtout fait de ce qui est désigné
    auto m = x.parBout(q.g);
    bool surtout = false;
    auto part = [&](int c, const std::vector<int>& l) { return x.masse(l) > .4 * x.s.masse(c); };
    for (auto& [c, l] : m) surtout |= part(c, l);
    for (auto& [c, l] : m) if (!surtout || part(c, l)) { x.bout = l; f(l); }
    x.bout.clear(); ++x.agi;
}

// Une arme montée : la liaison qui la fait tourner à plat, celle qui la lève, et le sens de son canon au repos.
struct Affut { int azimut = -1, site = -1; V3 canon{1, 0, 0}; };
static Affut affutDe(const Actif& a) {
    Affut r; auto finit = [](const std::string& s, const char* f) { return nommer(s).ends_with(f); };
    for (size_t i = 0; i < a.liaisons.size(); ++i) if (a.liaisons[i].genre == Genre::Charniere) { if (finit(a.liaisons[i].id, "affut_azimut")) r.azimut = int(i); if (finit(a.liaisons[i].id, "affut_site")) r.site = int(i); }
    if (r.azimut < 0 || r.site < 0) return {};
    V3 c{}, b{}; for (auto& m : a.morceaux) { if (finit(a.pieces[m.piece].id, "_canon")) c = m.centre; if (finit(a.pieces[m.piece].id, "_bouche")) b = m.centre; }
    r.canon = unite(b - c, {1, 0, 0}); return r;
}

// L'arme que ces pièces forment : elle-même, ou celle montée sur un véhicule, dont les pièces portent son nom.
static const Arme* armeFaite(const Actif& a, const std::vector<int>& pieces) {
    if (auto* w = arme(nommer(a.id))) return w;
    for (auto& w : ARMES) if (!pieces.empty() && std::all_of(pieces.begin(), pieces.end(), [&](int p) { return nommer(a.pieces[p].id).starts_with(std::string(w.nom) + "_"); })) return &w;
    return nullptr;
}
static bool personnage(const Actif& a) { return a.postures.size() > 1; }
// La marche vient d'un autre atelier : la capacité s'ouvre d'elle-même le jour où le noyau sait faire partir quelqu'un, l'arrêter et dire où il en est.
template <class S> constexpr bool MARCHE = requires(S& s) { s.marcher(0, V3{}, 1.f); s.marche(0); s.empechement(0, V3{}, 1.f); };
template <class S> constexpr bool RECHARGE = requires(S& s) { s.recharger(0); s.recharge(0); };
template <class S> bool faireRecharger(S& s, int e) { if constexpr (RECHARGE<S>) return s.recharger(e); else return false; }
template <class S> bool enRecharge(S& s, int e) { if constexpr (RECHARGE<S>) return s.recharge(e); else return false; }
template <class S> std::string empeche(S& s, int e, V3 ou, float vite) { if constexpr (MARCHE<S>) if (const char* r = s.empechement(e, ou, vite)) return r; return "il ne peut pas marcher"; }
template <class S> bool faireMarcher(S& s, int e, V3 ou, float vite) { if constexpr (MARCHE<S>) return s.marcher(e, ou, vite); else return false; }

I::Interne(Simulation& s_, Hote& h_) : s(s_), h(h_) {
    auto& C = capacites;
    std::vector<std::string> types, poids, balles;
    for (auto& o : h.objets) (o.poids ? poids : types).push_back(nommer(o.actif->id));
    for (auto& p : h.projectiles) balles.push_back(nommer(p.nom));
    C.push_back({"exploser", "Bombe, dynamite, grenade, pétard, faire péter, « faire sauter » quelque chose (sauf en l'air ou d'une hauteur : c'est jeter) : une charge explose en un point. Le moteur calcule l'énergie qui casse tout ce qui est visé, d'après la distance, les abris et la solidité de chacun ; le reste est soufflé selon sa place. Plusieurs objets dans ou : une charge au cœur de chacun, en même temps.",
        {endroit("ou", "", "o1 = au cœur ; tout = une charge au cœur de chaque objet ; un point = une seule charge là : dessous(o1), au milieu de plusieurs…"), {"vise", G::Formule, T::Objets, 0, 0, "", VISE, "ce qui doit éclater : o1, un nom donné à plusieurs, tout. « tout peter » = tout", {}}, reel("force", .01, 20, "×", "1", "1 = ce qui est visé casse ; 2 ou 3 = projeté hors de vue ; .1 = une petite charge, qui secoue sans briser")},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["ou"]); std::map<int, std::vector<int>> par;
            if (q.t == T::Objets) for (int i : q.g) par[x.s.grains()[i].exemplaire].push_back(i);
            ++x.agi; std::vector<std::pair<V3, double>> charges; const double f = a["energie"] ? 1 : x.nombre(a, "force");
            if (a["energie"]) { if (par.size() > 1 && !q.precis) for (auto& [e, g] : par) charges.push_back({x.milieu(x.principal(g)), x.nombre(a, "energie")}); else charges.push_back({x.point(q), x.nombre(a, "energie")}); }  // les essais gardés d'avant
            else {
                std::vector<int> v; for (int i : x.valeur(a["vise"]).g) if (int e = x.s.grains()[i].exemplaire; !x.s.exemplaires()[e].poids && std::find(v.begin(), v.end(), e) == v.end()) v.push_back(e);
                const bool autres = par.size() < 2 && std::any_of(v.begin(), v.end(), [&](int e) { return !par.count(e); });
                for (auto& [e, g] : par) { Val o = Val::objets(g); charges.push_back({par.size() > 1 && !q.precis ? x.milieu(x.principal(g)) : x.point(q), autres ? 0 : x.solidite(o, 0, 1)}); if (q.precis) break; }
                if (par.empty()) charges.push_back({x.point(q), 0});
                if (charges[0].second <= 0) charges[0].second = energiePour(x.s, charges[0].first, v);
                if (charges[0].second <= 0) charges[0].second = 1e5;  // dans le vide : une grenade
            }
            for (auto& [p, E] : charges) x.s.exploser(p, float(std::min(CHARGE_MAX, f * E)));
        }});
    C.push_back({"allumer", "Tient la flamme d'un briquet en un point. Prend si c'est du bois ou un liquide qui brûle ; une balle « incendiaire » allume aussi. Un liquide ou une mèche prend en 2 s ; du bois ne prend qu'au bout de 10 s, sur une arête, puis le feu grandit lentement : 40 s pour le voir bien en feu. Ne bloque pas.",
        {endroit("ou", "", "o1 = sur lui, à son arête du bas s'il est en bois ; un point du sol = la flaque qui s'y trouve"), reel("duree", 1, 60, "s", "10", "")},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["ou"]); V3 p = x.point(q);
            if (q.t == T::Objets && !q.precis && !q.g.empty()) {  // une planche ne s'enflamme que par son arête ; au cœur de l'objet la flamme ne touche rien
                double bois = 0; const auto l = x.principal(q.g); for (int g : l) { auto& G = x.s.grains()[g]; auto& m = x.s.exemplaires()[G.exemplaire].actif->matieres[G.matiere]; if (m.fil > 0) bois += G.masse; }
                if (bois > .5 * x.masse(l)) { V3 b, h; x.boite(l, b, h); const V3 f = x.cote(q, x.fond() * -1); p = {f[0], b[1] + .03f, f[2]}; }
            }
            x.s.allumer(p); if (const double d = x.nombre(a, "duree"); d > 2) x.s.feu().flamme(p, d); ++x.agi; }});
    C.push_back({"verser", "Verse un liquide en un filet d'une demi-seconde : l'eau mouille, et éteint une petite flaque en feu s'il y en a bien plus qu'elle (quinze fois plus) ; les autres coulent, s'étalent et brûlent si on les allume. Pour l'éteindre ensuite, ne verser que 0.2 l d'essence, puis 5 l d'eau.",
        {endroit("ou", "", "où tombe le filet"), choixDe("liquide", "eau", "", {"eau", "petrole", "essence", "gazole"}), reel("litres", .001, 5, "l", ".1", "")},
        [](I& x, const Acte& a) { std::string l = x.mot(a, "liquide"); const Val q = x.valeur(a["ou"]);
            x.s.verser(q.t == T::Objets && !q.precis && !q.g.empty() ? x.cote(q, HAUT) : x.point(q), float(x.nombre(a, "litres")) * liquide(l).densite / 1000, l.c_str()); ++x.agi; }});
    bool meche = false; for (auto& o : h.objets) meche |= !o.actif->foyers.empty();
    if (meche) C.push_back({"regler_meche", "Tourne la molette d'une lampe à mèche : la mèche monte et la flamme grandit, ou elle rentre et s'éteint. N'allume pas : pour cela, allumer.",
        {quoi("la lampe"), reel("tours", -1, 1, "tours", "", "0.05 = un peu plus haute, 0.1 = elle file et fume, -0.05 = plus basse, -0.5 = rentrée, éteinte")},
        [](I& x, const Acte& a) { std::set<int> l; for (int g : x.valeur(a["quoi"]).g) l.insert(x.s.grains()[g].exemplaire); bool un = false; for (int e : l) un |= x.s.regler(e, float(x.nombre(a, "tours") * 2 * M_PI)); if (un) ++x.agi; else x.note("rien à régler ici"); }});
    bool amorce = false; for (auto& o : h.objets) amorce |= std::any_of(o.actif->explosifs.begin(), o.actif->explosifs.end(), [](auto& e) { return e.goupille >= 0; });
    if (amorce) C.push_back({"degoupiller", "Retire la goupille d'une grenade ou d'un fumigène : son levier saute, puis elle part après quelques secondes. Ne bloque pas.",
        {quoi("la grenade : o1.grenade_1… ; o1 = toutes celles de l'objet")},
        [](I& x, const Acte& a) { std::set<std::pair<int, int>> l; Val q = x.valeur(a["quoi"]); std::set<std::pair<int, int>> dites; for (int g : q.g) dites.insert({x.s.grains()[g].exemplaire, x.s.grains()[g].piece});
            for (auto& e : x.s.explosifs()) { auto& f = x.s.exemplaires()[e.exemplaire].actif->explosifs[e.rang]; for (int p : {f.piece, f.goupille, f.levier}) if (dites.count({e.exemplaire, p})) l.insert({e.exemplaire, e.rang}); }
            // why: désignée par son corps ou son anneau, c'est celle dont il est solidaire ; rangées ensemble, elles le sont toutes, et l'on ne prend que celles qui sont nommées
            if (l.empty()) { const auto tient = x.s.ensembles(); std::set<int> bouts; for (int g : q.g) bouts.insert(tient[g]);
                for (auto& e : x.s.explosifs()) for (size_t g = 0; g < x.s.grains().size(); ++g) if (auto& G = x.s.grains()[g]; G.exemplaire == e.exemplaire && G.piece == x.s.exemplaires()[e.exemplaire].actif->explosifs[e.rang].piece && tient[g] >= 0 && bouts.count(tient[g])) l.insert({e.exemplaire, e.rang}); }
            bool un = false; for (auto [e, k] : l) un |= x.s.degoupiller(e, k); if (un) ++x.agi; else x.note("aucune goupille à retirer ici"); }});
    C.push_back({"jeter", "Lance en cloche : la vitesse est calculée pour monter à cette hauteur et retomber à cette distance. Pour envoyer droit et fort contre quelque chose : pousser. Ne bloque pas : attendre_que sommet, choc ou repos.",
        {quoi("ce qui est lancé"), reel("hauteur", 0, 60, "m", "", "au-dessus de là où il est ; 1 = lancer courant"), endroit("vers", "droite", "direction à plat, utile si distance > 0"), reel("distance", 0, 60, "m", "0", "à plat"), reel("tours", 0, 30, "tours/s", "1", "sur lui-même")},
        [](I& x, const Acte& a) { parBouts(x, a, [&](auto& l) {
            float g = std::max(.5f, std::fabs(x.s.gravite())), h = float(x.nombre(a, "hauteur")), vy = std::sqrt(2 * g * h), d = float(x.nombre(a, "distance")), w = float(x.nombre(a, "tours") * 2 * M_PI);
            const V3 de = x.milieu(l); V3 c = x.sens(a, "vers", &de); c[1] = 0; c = unite(c, x.droite());
            float t = std::max(.25f, 2 * vy / g);
            x.s.elan(l, HAUT * vy + c * (d / t), unite(d > 0 ? croix(HAUT, c) : V3{x.hasard() - .5f, .15f, x.hasard() - .5f}) * w, true);
        }); }});
    C.push_back({"detacher", "Arrache une pièce ou une moitié du reste de l'objet, sans la bouger. Pousser une pièce encore accrochée entraîne tout l'objet : la détacher d'abord. « enlève la roue » : la détacher, puis la pousser vers vers(o1, o1.roue…) à 2.", {quoi("ce qui se détache")},
        [](I& x, const Acte& a) { Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à détacher"); return; } x.s.detacher(q.g); ++x.agi; }});
    C.push_back({"demonter", "Défait un objet entier en toutes ses pièces, sans rien casser : une arme, un moteur, un meuble. Elles sautent et retombent côte à côte. Pour une seule partie (la lunette, le chargeur, une roue) : detacher.", {quoi("ce qui se démonte, objet entier"), reel("elan", 0, 10, "m/s", "1", "1 = étalées autour, 0 = elles restent en place, 4 = elles volent")},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à démonter"); return; }
            x.liberer(q.g); std::map<int, int> rang; auto cle = [&](int g) { return x.s.exemplaires()[x.s.grains()[g].exemplaire].premierePiece + x.s.grains()[g].piece; };
            for (int g : q.g) rang.emplace(cle(g), int(rang.size()));
            // why: détacher pièce par pièce regroupe tout le monde à chaque fois ; par chiffre de leur rang, dix passes suffisent à mille pièces
            for (int b = 0; (1 << b) < int(rang.size()); ++b) { std::vector<int> l; for (int g : q.g) if (rang[cle(g)] >> b & 1) l.push_back(g); x.s.detacher(l); }
            if (const float v = float(x.nombre(a, "elan")); v > 0) { int k = 0; for (auto& [c, l] : x.parBout(q.g)) { const float t = 2.39996f * float(k++), f = .35f + .65f * x.hasard(); x.s.elan({l[0]}, V3{std::cos(t) * v * f, 1.3f * v, std::sin(t) * v * f}, {}, false); } }
            ++x.agi;
        }});
    bool contenu = false; for (auto& o : h.objets) contenu |= !o.actif->reservoirs.empty();
    if (contenu) C.push_back({"percer", "Perce des trous nets, sans rien secouer, dans ce qui contient du sable, de l'eau ou de l'essence : cela coule par là. « vide le sac », « vide le bidon », « fais couler », « éventre » : taille 0.05. « perce », « une fuite » : 0.012.", {quoi("ce qui est percé : o1.sac_3, o1 ; un sac du dessus se vide mieux que celui qui porte les autres"), reel("taille", .003, .08, "m", "0.012", "largeur du trou ; à 0.05 un sac se vide en dix secondes")},
        [](I& x, const Acte& a) { Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à percer"); return; } if (x.percer(q.g, float(x.nombre(a, "taille")))) ++x.agi; else x.note("rien ne coule d'ici"); }});
    C.push_back({"lacher", "Laisse tomber sans élan, après l'avoir soulevé de cette hauteur ; 0 = de là où il est, s'il est déjà en l'air : ce qui est posé ne tomberait pas.",
        {quoi("ce qui tombe"), reel("hauteur", 0, 400, "m", "", "à régler sur chute_brise s'il doit casser ; si elle vaut 400, tomber ne suffit pas, même de très haut ; il faut un acte pousser juste après, vers le bas, à 1.2 × sol_brise")},
        [](I& x, const Acte& a) { Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à lâcher"); return; }
            // Une arme en main ne tombe que si les mains s'ouvrent.
            for (int e : x.tous()) if (const int w = x.tient(e); w >= 0 && std::all_of(q.g.begin(), q.g.end(), [&](int g) { return x.s.grains()[g].exemplaire == w; })) { if (x.desarmer(e)) ++x.agi; return; }
            x.liberer(q.g); x.s.deplacer(q.g, HAUT * float(x.nombre(a, "hauteur"))); ++x.agi; }});
    if (std::any_of(h.objets.begin(), h.objets.end(), [](auto& o) { return o.actif->postures.size() > 1; })) C.push_back({"desarmer", "Un personnage se défait de l'arme qu'il a en main (« tient » dans la scène) et reste debout, les bras le long du corps : « il lâche son arme », « il jette son fusil par terre », « il pose son fusil », « enlève-lui son arme ». L'arme reste là, par terre. lacher ferait tomber autre chose qu'une arme tenue ; prendre_pose sert à en prendre une.",
        {quoi("le personnage : o1"), choixDe("comment", "lache", "lache : ses mains s'ouvrent, elle tombe à ses pieds ; pose : on demande qu'il la pose (« il pose », « il dépose », « doucement ») ; il ne sait pas encore se baisser, il la lâche et la ligne le dit", {"lache", "pose"})},
        [](I& x, const Acte& a) {
            std::set<int> l; for (int g : x.valeur(a["quoi"]).g) l.insert(x.s.grains()[g].exemplaire);
            const bool pose = x.mot(a, "comment") == "pose"; bool un = false;
            std::erase_if(l, [&](int e) { return !personnage(*x.s.exemplaires()[e].actif); }); if (l.empty()) { x.note("aucun personnage ici"); return; }
            for (int e : l) un |= x.desarmer(e);
            if (un) ++x.agi;
            // why: menée jusqu'au sol sans ses mains, l'arme flottait
            if (un && pose) x.note("personne ne sait encore se baisser pour la poser : l'arme est lâchée");
        }});
    if constexpr (RECHARGE<Simulation>) if (std::any_of(h.objets.begin(), h.objets.end(), [](auto& o) { return o.actif->postures.size() > 1; })) C.push_back({"recharger", "Un personnage change le chargeur de l'arme qu'il a en main (« tient » dans la scène) : « il recharge », « recharge ton arme », « change de chargeur ». L'acte dure le temps du geste, ce qui suit attend. Les mains vides, il prend d'abord son arme (prendre_pose) : celle que la personne nomme, sinon le pistolet. Le jouer quelle que soit l'arme : si elle ne se recharge pas encore à la main, la ligne le dit.",
        {quoi("le personnage : o1")},
        [](I& x, const Acte& a) {
            std::set<int> l; for (int g : x.valeur(a["quoi"]).g) l.insert(x.s.grains()[g].exemplaire);
            std::erase_if(l, [&](int e) { return !personnage(*x.s.exemplaires()[e].actif); }); if (l.empty()) { x.note("aucun personnage ici"); return; }
            bool un = false; for (int e : l) if (x.tient(e) < 0) x.note("il n'a pas d'arme en main"); else if (faireRecharger(x.s, e)) un = true; else x.note("il ne peut pas recharger cette arme");
            if (un) { ++x.agi; x.pose = 8; }  // au plus : l'attente finit avec le geste
        }});
    C.push_back({"placer", "Pose d'un coup l'objet à cet endroit, à l'arrêt ; il tombe si rien ne le porte.",
        {quoi("ce qui change de place"), endroit("ou", "", "où sera sa base")},
        [](I& x, const Acte& a) { Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à placer"); return; } x.liberer(q.g); V3 b, h; x.boite(q.g, b, h); V3 p = x.lieu(a, "ou"); p[1] = std::max(p[1], 0.f); x.s.deplacer(q.g, p - V3{(b[0] + h[0]) / 2, b[1], (b[2] + h[2]) / 2}); ++x.agi; }});
    C.push_back({"pousser", "Donne une vitesse à chaque bout, en plus de la sienne. Une force venue du dehors, d'un coup : faire glisser, rouler, bousculer, renverser, écarter, rapprocher. Ce n'est pas se déplacer soi-même : poussé, un personnage tombe.",
        {quoi("ce qui est poussé"), endroit("vers", "", "direction ; vers(o1, bout) écarte les bouts les uns des autres"), reel("vitesse", 0, 300, "m/s", "", "le frottement freine : sous 1 un objet posé bouge à peine, 2 = roule sur un mètre environ, 15 = lancé fort ; un personnage : 3 le renverse, 5 à 6 = fort, il tombe et reste dans l'image ; « de toutes tes forces », « le plus fort possible » = 12, il sort de l'image")},
        [](I& x, const Acte& a) { parBouts(x, a, [&](auto& l) { const V3 de = x.milieu(l); x.s.elan(l, x.sens(a, "vers", &de) * float(x.nombre(a, "vitesse")), {}, false); }); }});
    C.push_back({"tourner", "Fait tourner sur lui-même.",
        {quoi("ce qui tourne"), endroit("axe", "haut", "haut = comme une toupie"), reel("tours", 0, 50, "tours/s", "", "posé au sol, le frottement l'arrête vite ; pour que ça dure, le tenir un peu en l'air en même temps")},
        [](I& x, const Acte& a) { parBouts(x, a, [&](auto& l) { x.s.elan(l, {}, x.sens(a, "axe") * float(x.nombre(a, "tours") * 2 * M_PI), false); }, false); }});
    C.push_back({"frapper", "Un coup de marteau.",
        {endroit("ou", "", "l'objet ou le point touché : dessus(o1), clic…"), endroit("vers", "", "sens du coup : bas = d'en haut, haut = par en dessous"), reel("vitesse", 0, 300, "m/s", "", "à régler sur coup_fend et coup_brise ; en dessous, il est seulement poussé"), reel("masse", 0, 50, "kg", "0", "0 = un marteau à la taille de l'objet, celui de coup_fend et coup_brise")},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["ou"]); V3 p = x.point(q), d = x.sens(a, "vers", &p); float r;
            std::vector<int> l = q.t == T::Objets ? q.g : x.grains(x.tous(), "");
            int g = -1; V3 o = p;
            if (q.t == T::Objets && !q.precis) {  // tout l'objet dont ce morceau fait partie encaisse
                std::vector<int> ex; for (int i : l) ex.push_back(x.s.grains()[i].exemplaire);
                o = p - d * 3; g = x.s.toucher(x.grains(ex, ""), o, d, r); if (g >= 0) p = o + d * r;
            } else { o = p - d * .03f; g = x.s.toucher(l, o, d, r); if (g >= 0 && r < .08f) p = o + d * r; else g = -1; }
            if (g < 0) { float m = .06f; for (int i : l) { float e = lon(x.s.positionTete(i) - p); if (e < m) { m = e; g = i; } } }
            if (g < 0) { x.note("le coup est passé à côté"); return; }
            x.liberer(x.s.membres(x.s.corps(g)));
            float m = float(x.nombre(a, "masse"));
            if (m <= 0) { m = 0; auto& E = x.s.exemplaires()[x.s.grains()[g].exemplaire]; for (auto& k : E.actif->morceaux) m += k.masse; m = marteau(m * E.echelle * E.echelle * E.echelle); }
            if (x.h.touche) x.h.touche({g});
            x.s.cogner(g, p, d, m, float(x.nombre(a, "vitesse"))); ++x.agi;
        }});
    std::vector<std::string> armes{"aucune"}; for (auto& a : ARMES) if (std::find(types.begin(), types.end(), a.nom) != types.end()) armes.push_back(a.nom);
    if (!balles.empty()) {
        balles.insert(balles.begin(), "celle_de_l_arme");
        std::vector<Param> q{endroit("depuis", "camera", "camera = la personne qui parle. Une arme de la scène (o1) = le coup part de sa bouche, avec ses munitions, et elle recule ; quand c'est elle qu'on vise (« tire dans la crosse »), c'est camera. Un personnage = l'arme qu'il a en main (« tient » dans la scène), qu'il épaule d'abord"), endroit("vers", AXE, "ce qui est visé : l'arme, ou celui qui la tient, se tourne d'abord vers lui. À taire quand une arme tire sans cible nommée. Une partie ou une pièce se vise là où la balle peut l'atteindre, et une roue dans son pneu"),
            choixDe("balle", "celle_de_l_arme", "seulement si la personne en nomme une ; de la plus faible à la plus forte. Sans arme, l'habituelle est la .308 Winchester", balles)};
        if (armes.size() > 1) q.push_back(choixDe("arme", "aucune", "pour un tir depuis camera : l'arme que la personne nomme ; elle n'a pas à être dans la scène et n'y apparaît pas. pistolet = 9 mm ; fusil_pompe = gerbe de neuf plombs ; fusil_assaut = kalachnikov, AK, M16 ; fusil_sniper ; mitrailleuse = mitraillette, sulfateuse ; lance_roquettes = roquette, bazooka, RPG : elle éclate où elle touche, sans acte exploser", armes));
        q.push_back(reel("coups", 1, 40, "", "1", "combien à la suite, à la cadence de l'arme : une rafale = 6, un chargeur = 7 au pistolet, 5 au sniper, 30 au fusil d'assaut"));
        C.push_back({"tirer", "Tire une balle, une rafale, une roquette. Quand la phrase dit qui tire (« le fusil tire », « il tire »), c'est depuis lui. Vise d'elle-même un point visible du morceau nommé. Crever un pneu = tirer dans sa roue, une balle par roue, jamais une explosion.", q,
        [](I& x, const Acte& a) {
            const int n = std::max(1, int(std::lround(x.nombre(a, "coups")))); double avant = x.epauler(a); const Arme* w = x.armeDe(a);
            if (w) avant = x.arcBouter(a, *w, n, avant);
            if (!avant && !x.tirer(a)) return;
            ++x.agi; const int reste = avant ? n : n - 1; const double p = 1 / (w ? w->cadence : 4);
            if (reste) { Continu c{Continu::Tirer, &a, x.ecoule + avant + n * p + 1, reste}; c.prochain = x.ecoule + (avant ? avant : p); x.continus.push_back(c); x.pose = avant + (n - 1) * p + .02; }
        }});
    }
    C.push_back({"couper", "Une lame traverse tout ce qui se trouve là, d'un trait net, selon un plan. Les deux moitiés restent en place : les pousser ensuite pour les écarter.",
        {endroit("par", "centre(o1)", "le point où passe la lame, au cœur de ce qui est coupé ; vec(0, 0, 0) est au ras du sol, sous l'objet"), endroit("face", "", "direction perpendiculaire à la lame : droite = coupe debout qui sépare gauche et droite ; haut = coupe à plat ; fond = sépare l'avant de l'arrière. Trois lames au même point, droite, fond et haut, font huit parts ; des quartiers debout : autour(vec(0,0,0), 1, angle)"), reel("largeur", .02, 3, "m", "0.5", "longueur de la lame")},
        [](I& x, const Acte& a) {
            V3 p = x.lieu(a, "par"), n = x.sens(a, "face"), u = std::fabs(n[1]) > .9f ? x.fond() : HAUT;
            u = unite(u - n * scal(u, n)); V3 w = croix(n, u);
            float l = .5f * float(x.nombre(a, "largeur"));
            V3 o = p - u * (3 * l);
            size_t avant = size_t(x.s.groupes());
            x.s.couper(o, unite(u * (3 * l) - w * l), unite(u * (3 * l) + w * l), 1e9f);
            if (size_t(x.s.groupes()) == avant) x.note("la lame n'a rien séparé"); else ++x.agi;
        }});
    if (!poids.empty()) C.push_back({"ecraser", "Pose un poids dessus en le lâchant de tout près : lourd il écrase, léger il se pose.",
        {quoi("ce qui est écrasé"), choixDe("poids", poids[0], "", poids), reel("masse", .1, 2000, "kg", "", "celle que la personne dit, de cent grammes (0.1) à deux tonnes")},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["quoi"]); std::string m = x.mot(a, "poids"); auto g = x.principal(q.g);
            if (g.empty()) { x.note("rien à écraser"); return; }
            for (auto& o : x.h.objets) if (o.poids && nommer(o.actif->id) == m) { x.liberer(g); if (x.s.ecraser(g[0], x.cote(q, HAUT), o.type, float(x.nombre(a, "masse"))) >= 0) { if (x.h.ne) x.h.ne(o.type.get()); ++x.agi; } return; }
        }});
    C.push_back({"souffler", "Du vent pendant un moment. Plus c'est léger, plus ça part ; une flamme se couche, la fumée file. « souffle dessus » = depuis camera, vers vers(camera, o1).",
        {endroit("depuis", "tout", "tout = le vent passe partout (bourrasque, tempête) ; un point = une bouche qui souffle devant elle"), endroit("vers", "", "direction"), reel("force", 0, 400, "m/s", "", "vitesse de l'air : 8 = souffle, 15 = une pomme roule, 30 = tempête qui l'emporte, 60 = la projette très loin"), reel("duree", .02, 20, "s", "1", ""), attente()},
        [](I& x, const Acte& a) { const std::string& n = a["depuis"]->s;  // « depuis la gauche » est un côté, pas une bouche posée à un mètre
            bool partout = n == "tout" || n == "gauche" || n == "droite" || n == "haut" || n == "bas" || n == "fond" || n == "devant" || n == "avant";
            const V3 bouche = partout ? V3{} : x.lieu(a, "depuis"); Continu c{Continu::Souffler, &a, 0, partout, {}, bouche, x.sens(a, "vers", partout ? nullptr : &bouche)};
            // L'air de la scène suit : la flamme se couche, la fumée file, l'herbe plie. Celui d'avant revient à la fin.
            if (std::none_of(x.continus.begin(), x.continus.end(), [](auto& k) { return k.genre == Continu::Souffler; })) { auto v = x.s.air(x.s.tete()); x.ventAvant = {v.ux, v.uz, v.rafales}; }
            const float f = float(x.nombre(a, "force")) / (partout ? 1 : std::max(1.f, lon(x.milieu(x.grains(x.tous(), "")) - c.p) / .5f));
            x.s.souffler(std::min(f, 40.f) * std::hypot(c.d[0], c.d[2]), std::atan2(c.d[0], c.d[2]) * 180 / float(M_PI), .3f);
            x.durer(c); }});
    C.push_back({"attirer", "Tire tout vers un point pendant un moment, comme un aimant ou un trou noir, et l'y garde rassemblé tant que ça dure ; force négative = repousse.",
        {quoi("ce qui est attiré"), endroit("vers", "", "le point, fixé au début"), reel("force", -500, 500, "m/s²", "", "10 = autant que la pesanteur, 40 = nettement plus"), reel("duree", .02, 20, "s", "", ""), attente()},
        [](I& x, const Acte& a) { x.liberer(x.valeur(a["quoi"]).g); x.durer({Continu::Attirer, &a, 0, 0, {}, x.lieu(a, "vers")}); }});
    C.push_back({"tenir", "Une main invisible amène l'objet à ce point (3 m/s) et l'y garde en l'air, puis le lâche. Le lâche aussi s'il casse ou s'il est lancé.",
        {quoi("ce qui est tenu"), endroit("ou", "", "où son centre doit être ; relu sans cesse, il peut dépendre de temps"), reel("duree", .02, 20, "s", "", "la montée comprise"), attente()},
        [](I& x, const Acte& a) { Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à tenir"); return; } x.liberer(q.g); x.durer({Continu::Tenir, &a, 0, int(x.parBout(q.g).size()), q.g}); }});
    C.push_back({"disparaitre", "Efface sans bruit un objet, une pièce ou des bouts.", {quoi("ce qui s'efface")},
        [](I& x, const Acte& a) { Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("c'est déjà parti"); return; } x.liberer(q.g); x.s.effacer(q.g); ++x.agi; }});
    C.push_back({"revenir", "Ce qui a disparu reprend sa place.", {}, [](I& x, const Acte&) { if (!x.s.absents()) { x.note("rien n'avait disparu"); return; } x.s.revenir(); ++x.agi; }});
    if (!types.empty()) C.push_back({"apparaitre", "Un objet entier de plus, posé là ou juste au-dessus si la place est prise. Un personnage arrive debout sur ce qui est sous ce point, à moins de deux mètres. Pour empiler : ou = dessus(du précédent).",
        {choixDe("objet", types[0], "les seuls objets qui existent", types), {"nom", G::Nom, T::Objets, 0, 0, "", "", "un nom neuf avec un chiffre (p2, caisse1, m1), qui le désigne ensuite dans les formules ; réutilisé dans une répétition, il désigne tous ceux-là ; celui qui aura son propre sort (celle du milieu, la dernière) se pose à part, sous son propre nom", {}}, endroit("ou", "", "où sera sa base"), reel("taille", .2, 5, "fois", "1", "")},
        [](I& x, const Acte& a) {
            int n = 0; for (size_t i = 0; i < x.s.exemplaires().size(); ++i) n += !x.grains({int(i)}, "").empty();
            if (n >= 30) { x.note("pas plus de trente objets à la fois"); return; }
            std::string m = x.mot(a, "objet");
            for (auto& o : x.h.objets) if (nommer(o.actif->id) == m && !o.poids) {
                float t = float(x.nombre(a, "taille")); V3 p = x.lieu(a, "ou"); p[1] = std::max(p[1], 0.f);
                if (!o.actif->postures.empty()) { float r; const V3 haut = p + HAUT * .02f; const float bas = x.s.toucher(x.grains(x.tous(), ""), haut, HAUT * -1, r) >= 0 ? haut[1] - r : 0; if (p[1] - bas < 2) p[1] = std::max(0.f, bas); }  // un personnage naît debout sur ce qu'il a sous les pieds
                Pose ici = x.s.placeLibre(*o.type, p, t);
                // Là où quelqu'un ne tient pas debout, il se met à côté, au plus près : personne n'arrive par le haut.
                if (!o.actif->postures.empty()) for (int k = 0; ici.p[1] - p[1] > .05f && k < 48; ++k) { const float R = .4f * float(1 + k / 8), T_ = float(k % 8) * .7854f; const V3 q = p + V3{R * std::cos(T_), 0, R * std::sin(T_)}; if (const Pose P = x.s.placeLibre(*o.type, q, t); P.p[1] - q[1] < .05f) ici = P; }
                int e = x.s.ajouter(o.type, ici, t, false); if (e < 0) { x.note("la scène est pleine"); return; }
                if (x.h.ne) x.h.ne(o.type.get());
                x.dernier = {e}; x.noms[x.mot(a, "nom")].push_back(e); ++x.agi;
                if (x.h.touche) x.h.touche({x.s.exemplaires()[e].premierGrain});
                return;
            }
        }});
    // Un personnage change de pose d'un coup : ses os ne se plient pas à la main, il est reposé là dans l'autre pose.
    std::vector<std::string> poses; std::string qui;
    for (auto& o : h.objets) if (o.actif->postures.size() > 1) {
        // Conduire, c'est tenir le volant : on dit de chacun s'il le sait, sinon une autre place du véhicule passe pour celle du conducteur.
        std::string volants, sans; for (auto& v : h.objets) if (v.actif->machine.presente) {
            const bool sait = std::any_of(o.actif->postures.begin(), o.actif->postures.end(), [&](auto& p) { return p.appui == v.actif->id && std::any_of(p.prises.begin(), p.prises.end(), [](auto& k) { return k.piece.find("volant") != std::string::npos; }); });
            if (sait) volants += (volants.empty() ? " (sait conduire " : ", ") + nommer(v.actif->id);
            else sans += ", mais ne sait pas conduire " + nommer(v.actif->id) + " (aucune de ces poses n'y tient le volant : manque)";
        }
        qui += (qui.empty() ? "" : " ; ") + nommer(o.actif->id) + (volants.empty() ? "" : volants + ")") + " :";
        for (auto& p : o.actif->postures) {
            if (!p.appui.empty() && !p.prises.empty() && std::none_of(h.objets.begin(), h.objets.end(), [&](auto& x) { return x.actif->id == p.appui; })) continue;
            std::string tenu; if (!p.prises.empty()) for (auto& x : h.objets) if (x.actif->id == p.appui && x.actif->machine.presente) tenu = ", tient " + nommer(p.prises[0].piece);
            const std::string n = nommer(p.nom); qui += " " + n + (p.appui.empty() ? "" : " (" + nommer(p.appui) + tenu + ")"); if (std::find(poses.begin(), poses.end(), n) == poses.end()) poses.push_back(n); }
        qui += sans;
    }
    if (!poses.empty()) C.push_back({"prendre_pose", "Met un personnage dans une autre pose, là où il est : assieds-toi, accroupi, à genoux, couché, debout, une arme en main. Entre parenthèses, l'objet avec lequel la pose se prend : un véhicule doit être dans la scène, il s'y installe, prêt à conduire s'il tient le volant (c'est aussi monter dedans) ; une arme va dans ses mains, au repos (canon vers le sol) ou en joue. C'est l'acte de prendre, recevoir, tenir, épauler ou baisser une arme : il prend celle de la scène, et si elle n'y est pas elle apparaît dans ses mains, ce qui convient aussi. Un personnage absent : apparaitre d'abord. " + qui + ".",
        {quoi("le personnage entier : o1"), choixDe("pose", poses[0], "", poses), endroit("vers", REGARD, "ce qu'il a en face ou en joue, s'il doit se tourner")},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["quoi"]); const std::string m = x.mot(a, "pose"); std::set<int> l; for (int g : q.g) l.insert(x.s.grains()[g].exemplaire);
            if (l.empty()) { x.note("ce personnage n'est plus là"); return; }
            for (int e : l) {
                const V3 but = a["vers"] ? x.cible(a["vers"], x.milieu(x.grains({e}, ""))) : V3{};
                if (x.poser(e, m, a["vers"] ? &but : nullptr) == -2) return;
            }
        }});
    if constexpr (MARCHE<Simulation>) if (!poses.empty()) C.push_back({"marcher", "Un personnage se déplace sur ses jambes, tout droit, sans contourner, sur plus d'un mètre. Il part de debout, les mains vides : dans une autre pose, il se relève d'abord (prendre_pose). Arrivé, il se tient là.",
        {quoi("le personnage entier : o1"), endroit("vers", REGARD, "où il va : un point, un objet, ou une direction. Il ne va que devant lui : « il avance de trois mètres » = o1 + 3 * cap(o1)"), reel("allure", .4, 1.05, "m/s", "1", "0.5 = lentement, 1 = il marche ; courir, il ne le sait pas encore : manque"), reel("duree", 0, 30, "s", "0", "au bout, il s'arrête où il en est ; 0 = jusqu'à l'arrivée si un but est nommé, sinon quatre secondes"), attente()},
        [](I& x, const Acte& a) {
            std::set<int> l; for (int g : x.valeur(a["quoi"]).g) if (personnage(*x.s.exemplaires()[x.s.grains()[g].exemplaire].actif)) l.insert(x.s.grains()[g].exemplaire);
            if (l.empty()) { x.note("aucun personnage ici"); return; }
            const double voulu = x.nombre(a, "duree"); double pire = 0; bool un = false;
            for (int e : l) {
                const V3 ici = x.milieu(x.grains({e}, ""));
                const V3 but = a["vers"] ? x.cible(a["vers"], ici) : ici + x.devant(e) * 20;
                std::erase_if(x.continus, [&](auto& c) { return c.genre == Continu::Marcher && c.bouts == e; });
                if (!faireMarcher(x.s, e, but, float(x.nombre(a, "allure")))) { x.note(empeche(x.s, e, but, float(x.nombre(a, "allure")))); continue; }
                V3 reste = but - ici; reste[1] = 0; const double d = voulu > 0 ? voulu : a["vers"] && !direction(a["vers"]) ? std::min(30., lon(reste) / .7 + 3) : 4;
                x.continus.push_back({Continu::Marcher, &a, x.ecoule + d, e}); pire = std::max(pire, d); un = true;
            }
            if (un) { ++x.agi; if (x.mot(a, "attend") == "oui") x.pose = pire; }
        }});
    if (armes.size() > 1 || std::any_of(h.objets.begin(), h.objets.end(), [](auto& o) { return affutDe(*o.actif).site >= 0; })) C.push_back({"pointer", "Vise sans tirer : « il vise », « tourne la mitrailleuse vers », « braque ». Une arme montée pivote sur son affût en deux secondes au plus et reste pointée ; une arme posée se tourne à plat ; un personnage armé épaule et se tourne. Tirer vise déjà tout seul : pointer d'abord n'est pas nécessaire.",
        {quoi("l'arme (o1, o1.mitrailleuse) ou le personnage qui la tient"), endroit("vers", AXE, "ce qui est visé ; sans cible nommée, à taire, ou un point loin de ce côté : o1 + vec(-5, 1, 0) = vers la gauche")},
        [](I& x, const Acte& a) {
            const auto t = x.tireur(a, "quoi"); if (!t.w) { x.note(t.qui >= 0 ? "il n'a pas d'arme en main" : "aucune arme ici"); return; }
            ++x.agi; x.pose = x.epauler(a, false);
        }});
    bool ouvre = false, roule = false; for (auto& o : h.objets) { ouvre |= !o.actif->ouvertures.empty(); roule |= o.actif->machine.presente; }
    if (ouvre) C.push_back({"ouvrir", "Une main ouvre, ou referme, ce qui tient par une charnière ou une glissière : porte, capot, hayon ; sur une arme, la détente (« appuie dessus »), la glissière, la culasse, la pompe, le couvercle, le chien, le bipied. Dure une seconde et demie. Refermé, cela tient tout seul, et par son loquet s'il en a un.",
        {quoi("ce qui s'ouvre : o1.porte_gauche, o1.capot, o1.hayon…"), choixDe("sens", "ouvrir", "fermer = revenir à la place de départ ; rabattre, abaisser ou relever une pièce qui y est déjà = ouvrir", {"ouvrir", "fermer"})},
        [](I& x, const Acte& a) {
            Val q = x.valeur(a["quoi"]); std::map<int, std::vector<int>> par; bool un = false; const bool oui = x.mot(a, "sens") == "ouvrir";
            if (q.g.empty()) { x.note("rien à " + x.mot(a, "sens") + " : ce morceau n'est plus là"); return; }
            for (int g : q.g) par[x.s.grains()[g].exemplaire].push_back(x.s.grains()[g].piece);
            for (auto& [e, l] : par) for (int k : ouvrants(*x.s.exemplaires()[e].actif, l)) {
                float part; if (!x.mouvoir(e, k, 0, part)) { x.note("cette pièce ne tient plus à rien, il n'y a plus rien à " + x.mot(a, "sens")); continue; }
                if (oui || (part > .1f && x.s.loquet(e, k))) x.s.deverrouiller(e, k);  // une mallette livrée ouverte est d'un bloc elle aussi
                if (!oui) x.s.caler(e, k, false);
                x.continus.push_back({Continu::Battre, &a, x.ecoule + 2.5, e, {}, {}, {}, k, oui}); un = true;
            }
            if (un) { ++x.agi; x.pose = 1.5; }
        }});
    if (roule) {
        const char* QUI = "le véhicule";
        C.push_back({"demarrer", "Tourne la clé d'un véhicule : son moteur démarre, ou s'arrête. Il ne bouge pas encore : pour cela, conduire.", {quoi(QUI, "tout"), choixDe("moteur", "marche", "", {"marche", "arret"})},
            [](I& x, const Acte& a) {
                int e = x.vehicule(x.valeur(a["quoi"]).g); if (e < 0) { x.note("aucun moteur ici"); return; }
                ++x.agi; if (x.mot(a, "moteur") == "arret") { x.s.arreter(e); return; }
                x.s.demarrer(e); x.continus.push_back({Continu::Conduire, &a, x.ecoule + 2.5, e}); x.pose = 2.5;
            }});
        C.push_back({"conduire", "Conduit un véhicule pendant un moment, puis lâche tout : il continue sur son élan. Démarre le moteur s'il est arrêté. Accélérer, rouler, freiner, tourner, reculer passent par là ; plusieurs à la suite font un trajet.",
            {quoi(QUI, "tout"), reel("gaz", 0, 1, "", "0", "la pédale : 0.4 = tranquille, 1 = à fond ; un camion met 5 s à atteindre 5 m/s"), reel("frein", 0, 1, "", "0", "1 = il pile ; 3 s de frein à fond l'arrêtent"), reel("volant", -1, 1, "", "0", "-1 = à gauche toute, 1 = à droite toute, vu du conducteur ; il ne tourne qu'en roulant : gaz à 0.4 en même temps"), choixDe("sens", "avant", "", {"avant", "arriere"}), reel("duree", .1, 20, "s", "5", ""), attente()},
            [](I& x, const Acte& a) {
                int e = x.vehicule(x.valeur(a["quoi"]).g); if (e < 0) { x.note("aucun véhicule à conduire ici"); return; }
                std::erase_if(x.continus, [&](auto& c) { return c.genre == Continu::Conduire && c.bouts == e; });
                if (EtatMachine m; x.s.machine(e, m) && !m.tourne && x.nombre(a, "gaz") > 0) x.s.demarrer(e);
                x.durer({Continu::Conduire, &a, 0, e});
            }});
    }
    C.push_back({"gravite", "Change la pesanteur pour tout, jusqu'à nouvel ordre.", {reel("valeur", -30, 60, "m/s²", "", "Terre 9.81, Lune 1.62, 0 = plus aucune, tout flotte ; pour quitter le sol il suffit alors de le pousser vers haut à 0.2 ; négatif = tout tombe vers le ciel et disparaît")},
        [](I& x, const Acte& a) { x.s.gravite(float(x.nombre(a, "valeur"))); ++x.agi; }});
    if (h.ralenti) C.push_back({"ralenti", "Vitesse à laquelle on regarde. Les durées du script restent en secondes de la scène : attendre 1 s dure 10 s à l'écran avec 0.1.",
        {reel("vitesse", .001, 1, "×", "", "1 = réel, 0.1 = ralenti, 0.02 = très lent")}, [](I& x, const Acte& a) { x.h.ralenti(float(x.nombre(a, "vitesse"))); ++x.agi; }});
    if (h.cadrer) C.push_back({"camera", "Place la caméra. Seulement si la demande parle de l'image (zoome, filme, tourne autour, de près, d'en haut…) : sinon la vue reste où la personne l'a mise.",
        {endroit("regarde", "", "ce qu'elle montre"), reel("distance", .03, 10, "m", "0.6", "0.15 = tout près, 0.6 = l'objet entier, 3 = loin"), reel("tour", -360, 360, "degrés", "0", "tourne autour, par rapport à maintenant"), reel("hauteur", 0, 88, "degrés", "12", "0 = au ras du sol, 88 = d'en haut")},
        [](I& x, const Acte& a) {
            x.h.cadrer(x.lieu(a, "regarde"), float(x.nombre(a, "distance")), float(x.nombre(a, "tour")), float(x.nombre(a, "hauteur"))); ++x.agi;
        }});
    if (h.suivre) C.push_back({"suivre", "La vue accompagne un objet partout où il va, ou ne suit plus rien. Seulement si la demande le dit (« suis la pomme », « garde la caisse à l'image », « arrête de suivre »).",
        {{"quoi", G::Formule, T::Objets, 0, 0, "", "tout", "l'objet à suivre", {}}, choixDe("etat", "oui", "non : la vue ne suit plus rien", {"oui", "non"})},
        [](I& x, const Acte& a) {
            if (x.mot(a, "etat") == "non") { x.h.suivre(-1); ++x.agi; return; }
            Val q = x.valeur(a["quoi"]); if (q.g.empty()) { x.note("rien à suivre"); return; }
            x.h.suivre(x.principal(q.g)[0]); ++x.agi;
        }});
    for (size_t k = 0; k < h.choix.size(); ++k) {
        auto& c = h.choix[k];
        C.push_back({c.nom, c.doc, {choixDe("choix", c.mots[0], "", c.mots)}, [k](I& x, const Acte& a) { auto& c = x.h.choix[k]; auto i = std::find(c.mots.begin(), c.mots.end(), x.mot(a, "choix")); if (i != c.mots.end()) { c.faire(int(i - c.mots.begin())); ++x.agi; } }});
    }
    if (h.lumiere.lire) {
        auto n = [](const char* doc, double mini = 1, const char* d = "") { return reel("numero", mini, 100, "", d, doc); };
        auto teinte = [](const char* d) { return reel("kelvins", 1000, 12000, "K", d, "1900 = bougie, 2700 = ampoule chaude, 4000 = blanc neutre, 6500 = blanc froid"); };
        // why: un vec tourne avec la vue ; une couleur est trois nombres
        auto rouge = [] { return reel("rouge", 0, 1, "", "0", "la couleur de la lumière, avec vert et bleu : bleu = 0.1, 0.25, 1 ; rouge = 1, 0.1, 0.1 ; violet = 0.7, 0.2, 1. Toute couleur demandée s'écrit ici ; les trois à 0 = lumière blanche, réglée par kelvins"); };
        auto vert = [] { return reel("vert", 0, 1, "", "0", ""); }; auto bleu = [] { return reel("bleu", 0, 1, "", "0", ""); };
        auto couleur = [](I& x, const Acte& a) { return V3{float(x.nombre(a, "rouge")), float(x.nombre(a, "vert")), float(x.nombre(a, "bleu"))}; };
        const char* NUMERO = "1, 2, 3… : un numéro libre pour une lampe de plus (voir lumiere.lampes) ; un numéro déjà pris remplace cette lampe-là";
        auto connue = [](I& x, int k) { for (auto& l : x.h.lumiere.lire().lampes) if (l.n == k) return true; x.note("pas de lampe " + std::to_string(k)); return false; };
        C.push_back({"heure", "L'heure qu'il est dehors : le soleil, la lune et le ciel suivent. « la nuit », « le jour », « le matin », « coucher de soleil », « plus sombre », « il est 8 heures » passent par là.", {reel("valeur", 0, 24, "h", "", "0 = pleine nuit sous la lune, 5.6 = aube, 7 = petit matin, 12 = midi, 18 = soleil bas et doré, 18.7 = juste après le coucher, 21 = nuit")},
            [](I& x, const Acte& a) { x.h.lumiere.heure(float(x.nombre(a, "valeur"))); ++x.agi; }});
        C.push_back({"brume", "La brume, le brouillard dans l'air. « plus de brume », « enlève le brouillard » = 0.", {reel("visibilite", 0, 5000, "m", "", "jusqu'où l'on voit : 0 = aucune brume, 200 = voile léger, 40 = brouillard, 8 = très épais"), reel("couche", .2, 1000, "m", "40", "son épaisseur au-dessus du sol ; 0.5 = nappe rasante")},
            [](I& x, const Acte& a) { x.h.lumiere.brume(float(x.nombre(a, "visibilite")), float(x.nombre(a, "couche"))); ++x.agi; }});
        C.push_back({"lampe", "Allume une ampoule nue qui flotte en un point et éclaire tout autour. En plein jour elle se remarque à peine : sauf demande contraire elle garde l'heure qu'il est.",
            {n(NUMERO), endroit("ou", "o1 + vec(0.3, 0.4, -0.3)", "jamais dans un objet ; la valeur habituelle est juste au-dessus et devant"), reel("lumens", 1, 1000000, "lm", "800", "12 = bougie, 800 = ampoule de maison, 5000 = projecteur"), teinte("2700"), rouge(), vert(), bleu()},
            [couleur](I& x, const Acte& a) { x.h.lumiere.lampe(int(x.nombre(a, "numero")), x.lieu(a, "ou"), float(x.nombre(a, "lumens")), float(x.nombre(a, "kelvins")), couleur(x, a)); ++x.agi; }});
        C.push_back({"phare", "Allume un faisceau : lampe torche, projecteur, spot, phare.",
            {n(NUMERO), endroit("ou", "o1 + vec(-0.8, 0.8, -0.8)", "d'où il éclaire"), endroit("cible", "o1", "le point qu'il éclaire"), reel("candelas", 1, 10000000, "cd", "3000", "3000 = lampe torche, 20000 = phare de voiture"), reel("ouverture", 1, 80, "degrés", "18", "du milieu au bord du faisceau"), teinte("4300"), rouge(), vert(), bleu()},
            [couleur](I& x, const Acte& a) { V3 p = x.lieu(a, "ou"); x.h.lumiere.phare(int(x.nombre(a, "numero")), p, unite(x.lieu(a, "cible") - p, HAUT * -1), float(x.nombre(a, "candelas")), float(x.nombre(a, "ouverture")), float(x.nombre(a, "kelvins")), couleur(x, a)); ++x.agi; }});
        C.push_back({"eclair", "Une lumière brève : un flash, la foudre. Rien ne brûle et rien ne bouge.",
            {endroit("ou", "o1 + vec(-2, 6, -2)", "d'où elle vient ; la foudre éclate en l'air, au moins 5 m au-dessus, même quand elle tombe « à côté »"), reel("candelas", 100, 100000000, "cd", "3000000", "50000 = flash tout près, 3000000 = la foudre, à 5 m au moins"), teinte("7000"), rouge(), vert(), bleu(), reel("duree", .001, 2, "s", "0.12", "0.004 = flash, 0.12 = foudre")},
            // why: au repos l'heure de la scène ne passe plus, et l'éclair avec elle : l'acte dure ce que dure sa lumière
            [couleur](I& x, const Acte& a) { double t = x.nombre(a, "duree"); x.h.lumiere.eclair(x.lieu(a, "ou"), float(x.nombre(a, "candelas")), float(x.nombre(a, "kelvins")), float(t), couleur(x, a)); x.pose = 4 * t + .02; ++x.agi; }});
        C.push_back({"deplacer_lampe", "Change de place une lampe ou un phare déjà allumé. Pour qu'il bouge : répéter avec de petites attentes.", {n("celui de la lampe"), endroit("ou", "", "sa nouvelle place"), endroit("cible", "o1", "ce qu'éclaire un phare ; sans effet sur une lampe")},
            [connue](I& x, const Acte& a) { int k = int(x.nombre(a, "numero")); if (!connue(x, k)) return; V3 p = x.lieu(a, "ou"); x.h.lumiere.deplacer(k, p, unite(x.lieu(a, "cible") - p, HAUT * -1)); ++x.agi; }});
        C.push_back({"eteindre", "Éteint et retire une lampe ou un phare, ou tous.", {n("celui de la lampe ; 0 = toutes", 0, "0")},
            [connue](I& x, const Acte& a) { int k = int(x.nombre(a, "numero")); if (k && !connue(x, k)) return; x.h.lumiere.eteindre(k); ++x.agi; }});
    }
    if (h.zero) C.push_back({"tout_a_zero", "L'app entière comme à l'ouverture : une pomme neuve seule, plus rien d'ajouté, et la vue, la vitesse, la gravité, la lumière et tous les réglages d'origine. Seulement si la personne demande de tout remettre à zéro, de tout réinitialiser ou de repartir de zéro ; « comme au début », « comme neuf », « comme avant » = remettre ; toujours le premier acte, sans remettre. Remettre un objet à neuf, c'est remettre.", {}, [](I& x, const Acte&) { ++x.agi; }});
    C.push_back({"remettre", "La scène de départ, intacte : seuls restent les objets marqués depart. À mettre en premier quand l'objet est abîmé et que la demande suppose qu'il est entier.", {},
        [](I& x, const Acte&) {
            std::vector<int> ou(x.s.exemplaires().size(), -1); int n = 0;
            for (size_t i = 0; i < ou.size(); ++i) if (x.s.exemplaires()[i].scene) ou[i] = n++;
            // Le morceau montré du doigt retrouve son rang de départ : un bout tranché depuis n'en a plus.
            const int ex = x.clicGrain < 0 ? -1 : ou[x.s.grains()[x.clicGrain].exemplaire], morceau = ex < 0 ? 0 : x.s.grains()[x.clicGrain].morceau;
            x.continus.clear(); if (x.h.remettre) x.h.remettre(); else x.s.remettre(); x.s.gravite(x.h.gravite);
            if (const int g = ex < 0 ? -1 : x.s.exemplaires()[ex].premierGrain + morceau; g != x.clicGrain) { x.clicGrain = g; x.clicLocal = {}; }
            for (auto& [nom, l] : x.noms) { std::vector<int> r; for (int e : l) if (ou[e] >= 0) r.push_back(ou[e]); l = r; }
            x.dernier.clear(); ++x.agi;
        }});
    C.push_back({"attendre", "", {reel("duree", 0, 20, "s", "", "")}, nullptr});
    C.push_back({"attendre_que", "Attend que ce soit vrai, ou que le temps soit passé.", {{"condition", G::Formule, T::Condition, 0, 0, "", "", "", {}}, reel("au_plus", .01, 20, "s", "5", "")}, nullptr});
    C.push_back({"repeter", "", {reel("fois", 1, 60, "", "", "")}, nullptr, 1});
    C.push_back({"si", "", {{"condition", G::Formule, T::Condition, 0, 0, "", "", "", {}}}, nullptr, 2});
    C.push_back({"arreter", "Fin du script, même au milieu d'une répétition.", {}, nullptr});
}

double I::nombre(const Acte& a, const char* k) {
    double x = valeur(a[k]).n;
    for (auto& p : a.c->params) if (std::string(p.nom) == k) return std::clamp(x, p.mini, p.maxi);
    return x;
}

// MARK: évaluer
Val I::valeur(const N& n) {
    if (!n) return {};
    switch (n->genre) {
    case Noeud::Nombre: return Val::nombre(n->n);
    case Noeud::Nom: {
        auto& s0 = n->s;
        for (auto& r : reglages) if (r.variable == s0) return Val::nombre(r.valeur);
        if (s0 == "i" || s0 == "j") { int saut = s0 == "j"; for (size_t k = pile.size(); k-- > 0;) if (pile[k].boucle && saut-- == 0) return Val::nombre(pile[k].tour + 1); return Val::nombre(1); }
        if (s0 == "temps") return Val::nombre(ecoule);
        if (n->t == T::Point) {
            V3 d = s0 == "haut" ? HAUT : s0 == "bas" ? HAUT * -1 : s0 == "droite" ? droite() : s0 == "gauche" ? droite() * -1 : s0 == "fond" ? fond() : s0 == "devant" ? fond() * -1 : h.regard().oeil;
            return Val::point(d);
        }
        if (s0 == "bout") return Val::objets(bout);
        if (s0 == "clic") {
            if (clicGrain < 0) return Val::objets({});
            int ex = s.grains()[clicGrain].exemplaire;
            Val v = Val::objets(grains({ex}, n->piece == "piece" ? nommer(s.exemplaires()[ex].actif->pieces[s.grains()[clicGrain].piece].id) : n->piece));
            if (n->piece.empty() && s.corps(clicGrain) >= 0) { v.precis = true; v.v = s.positionTete(clicGrain) + clicLocal; }
            return v;
        }
        if (s0 == "tout") return Val::objets(grains(tous(), n->piece));
        if (s0 == "dernier") return Val::objets(grains(dernier, n->piece));
        auto i = noms.find(s0);
        if (i != noms.end()) return Val::objets(grains(i->second, n->piece));
        std::vector<int> l;  // un type : tous ceux de ce type
        for (size_t e = 0; e < s.exemplaires().size(); ++e) if (nommer(s.exemplaires()[e].actif->id) == s0) l.push_back(int(e));
        return Val::objets(grains(l, n->piece));
    }
    case Noeud::Membre: { V3 p = point(valeur(n->k[0])); return Val::nombre(n->s == "x" ? scal(p, droite()) : n->s == "y" ? p[1] : scal(p, fond())); }
    case Noeud::Un: { Val a = valeur(n->k[0]); if (n->op == '!') return Val::condition(!a.vrai()); if (n->t == T::Point) return Val::point(point(a) * -1); return Val::nombre(-a.n); }
    case Noeud::Deux: {
        // why: les deux côtés se guettent toujours, même quand le premier suffit
        Val a = valeur(n->k[0]), b = valeur(n->k[1]);
        switch (n->op) {
        case '&': return Val::condition(a.vrai() && b.vrai());
        case '|': return Val::condition(a.vrai() || b.vrai());
        case '<': return Val::condition(a.n < b.n);
        case '>': return Val::condition(a.n > b.n);
        case 'l': return Val::condition(a.n <= b.n);
        case 'g': return Val::condition(a.n >= b.n);
        case '=': return Val::condition(std::fabs(a.n - b.n) < 1e-6);
        case '#': return Val::condition(std::fabs(a.n - b.n) >= 1e-6);
        case '+': return n->t == T::Point ? Val::point(point(a) + point(b)) : Val::nombre(a.n + b.n);
        case '-': return n->t == T::Point ? Val::point(point(a) - point(b)) : Val::nombre(a.n - b.n);
        case '*': return n->t == T::Point ? (a.t == T::Nombre ? Val::point(point(b) * float(a.n)) : Val::point(point(a) * float(b.n))) : Val::nombre(a.n * b.n);
        case '/': return n->t == T::Point ? Val::point(point(a) * float(b.n ? 1 / b.n : 0)) : Val::nombre(b.n ? a.n / b.n : 0);
        case '%': return Val::nombre(b.n ? std::fmod(a.n, b.n) : 0);
        case '^': return Val::nombre(std::pow(a.n, b.n));
        }
        return {};
    }
    case Noeud::Appel: { std::vector<Val> a; for (auto& k : n->k) a.push_back(valeur(k)); return n->f->f(*this, *n, a); }
    }
    return {};
}

// MARK: lire une formule
namespace {
struct Portee { std::set<std::string> nombres; std::map<std::string, std::set<const Actif*>> objets; int boucles = 0; bool bout = false; };
struct Analyse {
    const std::string& s; const Portee& p; size_t k = 0; std::string e; int fond = 0;
    void blanc() { while (k < s.size() && (s[k] == ' ' || s[k] == '\n' || s[k] == '\t')) ++k; }
    bool faute(const std::string& m) { if (e.empty()) e = m; return false; }
    bool prend(const char* m) {
        blanc(); size_t l = std::strlen(m);
        if (s.compare(k, l, m) != 0) return false;
        if (std::isalpha((unsigned char)m[0]) && k + l < s.size() && (std::isalnum((unsigned char)s[k + l]) || s[k + l] == '_')) return false;
        k += l; return true;
    }
    static bool lieu(T t) { return t == T::Point || t == T::Objets; }
    N un(char op, N a, T t) { auto n = std::make_shared<Noeud>(); n->genre = Noeud::Un; n->op = op; n->t = t; n->k = {a}; return n; }
    N deux(char op, N a, N b) {
        auto n = std::make_shared<Noeud>(); n->genre = Noeud::Deux; n->op = op; n->k = {a, b};
        T x = a->t, y = b->t; bool ok = false;
        switch (op) {
        case '&': case '|': n->t = T::Condition; ok = x == T::Condition && y == T::Condition; break;
        case '<': case '>': case 'l': case 'g': case '=': case '#': n->t = T::Condition; ok = x == T::Nombre && y == T::Nombre; break;
        case '+': case '-': if (x == T::Nombre && y == T::Nombre) ok = true; else if (lieu(x) && lieu(y)) { n->t = T::Point; ok = true; } break;
        case '*': if (x == T::Nombre && y == T::Nombre) ok = true; else if ((lieu(x) && y == T::Nombre) || (x == T::Nombre && lieu(y))) { n->t = T::Point; ok = true; } break;
        case '/': if (x == T::Nombre && y == T::Nombre) ok = true; else if (lieu(x) && y == T::Nombre) { n->t = T::Point; ok = true; } break;
        default: ok = x == T::Nombre && y == T::Nombre;
        }
        if (!ok) { faute(std::string("on ne peut pas combiner ") + nomT(x) + " et " + nomT(y) + " ici"); return nullptr; }
        return n;
    }
    N ou() { N a = et(); while (a && (prend("||") || prend("ou") || prend("or"))) { N b = et(); if (!b) return b; a = deux('|', a, b); } return a; }
    N et() { N a = non(); while (a && (prend("&&") || prend("et") || prend("and"))) { N b = non(); if (!b) return b; a = deux('&', a, b); } return a; }
    N non() {
        blanc();
        if (prend("non") || prend("not") || (k < s.size() && s[k] == '!' && s.compare(k, 2, "!=") != 0 && ++k)) { N a = non(); if (!a) return a; if (a->t != T::Condition) { faute("« non » demande une condition"); return nullptr; } return un('!', a, T::Condition); }
        N a = somme(); if (!a) return a;
        char op = prend("<=") ? 'l' : prend(">=") ? 'g' : prend("==") ? '=' : prend("!=") ? '#' : prend("<") ? '<' : prend(">") ? '>' : prend("=") ? '=' : 0;
        if (!op) return a;
        N b = somme(); return b ? deux(op, a, b) : b;
    }
    N somme() { N a = produit(); while (a) { char op = prend("+") ? '+' : prend("-") ? '-' : 0; if (!op) break; N b = produit(); if (!b) return b; a = deux(op, a, b); } return a; }
    N produit() { N a = signe(); while (a) { char op = prend("**") ? '^' : prend("*") || prend("×") ? '*' : prend("/") ? '/' : prend("%") ? '%' : 0; if (!op) break; N b = signe(); if (!b) return b; a = deux(op, a, b); } return a; }
    N signe() { if (prend("-")) { N a = signe(); if (!a) return a; if (a->t == T::Condition) { faute("signe moins devant une condition"); return nullptr; } return un('-', a, a->t == T::Nombre ? T::Nombre : T::Point); } prend("+"); N a = atome(); if (a && prend("^")) { N b = signe(); return b ? deux('^', a, b) : b; } return a; }
    N atome() {
        blanc();
        if (++fond > 60) { faute("formule trop longue"); return nullptr; }
        if (k >= s.size()) { faute("formule incomplète"); return nullptr; }
        N r;
        if (prend("(")) { r = ou(); if (!r) return r; if (!prend(")")) { faute("il manque une parenthèse"); return nullptr; } }
        else if (std::isdigit((unsigned char)s[k]) || s[k] == '.') {
            char* f; double x = std::strtod(s.c_str() + k, &f); k = size_t(f - s.c_str());
            r = std::make_shared<Noeud>(); r->n = x;
            blanc(); if (k < s.size() && (std::isalpha((unsigned char)s[k])) && s.compare(k, 2, "et") && s.compare(k, 2, "ou")) { faute("un nombre s'écrit sans unité"); return nullptr; }
        } else if (std::isalpha((unsigned char)s[k]) || s[k] == '_') r = nom();
        else { faute(std::string("signe inattendu « ") + s[k] + " »"); return nullptr; }
        while (r && k < s.size() && s[k] == '.') { ++k; r = attribut(r, ident()); }
        return r;
    }
    std::string ident() { size_t d = k; while (k < s.size() && (std::isalnum((unsigned char)s[k]) || s[k] == '_')) ++k; return s.substr(d, k - d); }
    N appel(const std::string& nom, std::vector<N> args) {
        for (auto& f : fonctions()) if (nom == f.nom) {
            if (args.size() != f.args.size()) { faute(nom + "(…) prend " + std::to_string(f.args.size()) + " valeur(s)"); return nullptr; }
            for (size_t i = 0; i < args.size(); ++i) if (args[i]->t != f.args[i] && !(f.args[i] == T::Point && args[i]->t == T::Objets)) { faute(nom + "(…) attend " + nomT(f.args[i]) + ", pas " + nomT(args[i]->t)); return nullptr; }
            auto n = std::make_shared<Noeud>(); n->genre = Noeud::Appel; n->t = f.rend; n->f = &f; n->k = std::move(args); return n;
        }
        faute("la fonction « " + nom + " » n'existe pas"); return nullptr;
    }
    N attribut(N r, const std::string& a) {
        if (r->genre == Noeud::Nom && r->t == T::Objets && r->piece.empty()) {  // une pièce de l'objet
            if (r->s == "clic" && a == "piece") { r->piece = a; return r; }
            auto i = p.objets.find(r->s);
            if (i != p.objets.end()) for (auto* x : i->second) if (!designer(*x, a).empty()) { r->piece = a; return r; }
        }
        if ((a == "x" || a == "y" || a == "z") && lieu(r->t)) { auto n = std::make_shared<Noeud>(); n->genre = Noeud::Membre; n->s = a; n->k = {r}; return n; }
        for (auto& f : fonctions()) if (a == f.nom && f.args.size() == 1) return appel(a, {r});
        std::string l;
        if (r->genre == Noeud::Nom) { auto i = p.objets.find(r->s); if (i != p.objets.end()) for (auto* x : i->second) { if (x->pieces.size() > BEAUCOUP) for (auto& q : parties(*x)) l += (l.empty() ? "" : ", ") + q.nom; else for (auto& q : x->pieces) l += (l.empty() ? "" : ", ") + nommer(q.id); } }
        faute("« " + a + " » n'existe pas dans « " + (r->s.empty() ? "cet objet" : r->s) + " »" + (l.empty() ? "" : " ; ses pièces : " + l)); return nullptr;
    }
    N nom() {
        std::string a = ident();
        if (prend("(")) {
            std::vector<N> l;
            if (!prend(")")) for (;;) { N x = ou(); if (!x) return x; l.push_back(x); if (prend(")")) break; if (!prend(",")) { faute("il manque une virgule ou une parenthèse dans " + a + "(…)"); return nullptr; } }
            return appel(a, l);
        }
        auto n = std::make_shared<Noeud>(); n->genre = Noeud::Nom; n->s = a;
        if (p.nombres.count(a)) return n;
        if (std::string m = nommer(a); m != a && p.objets.count(m)) { n->s = m; n->t = T::Objets; return n; }  // les noms donnés n'ont pas de majuscules
        if (a == "vrai" || a == "faux") { n->genre = Noeud::Un; n->op = '!'; n->t = T::Condition; auto z = std::make_shared<Noeud>(); z->t = T::Condition; z->n = a == "faux"; n->k = {z}; return n; }
        if (p.objets.count(a)) { n->t = T::Objets; return n; }
        for (auto& x : nommes()) if (a == x.nom) {
            if ((a == "i" && p.boucles < 1) || (a == "j" && p.boucles < 2)) { faute("« " + a + " » n'a de sens que dans une répétition"); return nullptr; }
            if (a == "clic" || a == "dernier") { faute(a == "clic" ? "la personne ne montre aucun objet : « clic » n'est pas utilisable" : "« dernier » : rien n'est encore apparu"); return nullptr; }
            if (a == "bout" && !p.bout) { faute("« bout » n'existe que dans pousser, tourner et jeter"); return nullptr; }
            n->t = x.t; return n;
        }
        if (auto o = p.objets.find("o1"); o != p.objets.end() && a.size() > 3) for (auto* x : o->second) if (!designer(*x, a).empty()) { n->s = "o1"; n->t = T::Objets; n->piece = a; return n; }  // une pièce sans son objet
        std::string l; for (auto& [o, z] : p.objets) l += (l.empty() ? "" : ", ") + o;
        faute("« " + a + " » n'existe pas ; objets : " + l); return nullptr;
    }
};
bool constante(const N& n, const std::vector<Curseur>& r) {
    if (n->genre == Noeud::Nom) return std::any_of(r.begin(), r.end(), [&](auto& x) { return x.variable == n->s; });
    if (n->genre == Noeud::Membre) return false;
    if (n->genre == Noeud::Appel && std::string(n->f->nom) == "hasard") return false;
    return n->t == T::Nombre && std::all_of(n->k.begin(), n->k.end(), [&](auto& k) { return constante(k, r); });
}

// MARK: vérifier un script
struct Verif {
    I& x; std::vector<std::string> fautes; int total = 0;
    void faute(const std::string& ou, const std::string& m) { if (fautes.size() < 8) fautes.push_back(ou + " : " + m); }
    N formule(const std::string& ou, const std::string& texte, T voulu, const Portee& p) {
        std::string s;  // les accents d'un nom s'enlèvent, le reste ne bouge pas
        for (size_t i = 0; i < texte.size();) { if ((unsigned char)texte[i] < 128) { s += texte[i++]; continue; } size_t l = (unsigned char)texte[i] >= 0xE0 ? 3 : 2; std::string c = texte.substr(i, l); s += c == "×" ? "*" : c == "²" ? "^2" : c == "≥" ? ">=" : c == "≤" ? "<=" : c == "−" ? "-" : nommer(c); i += l; }
        Analyse a{s, p};
        N n = a.ou(); a.blanc();
        if (n && a.k < s.size()) { a.faute("la suite « " + s.substr(a.k, 20) + " » ne se comprend pas"); n = nullptr; }
        if (n && n->t != voulu && !(voulu == T::Point && n->t == T::Objets)) { a.faute(std::string("il faut ") + nomT(voulu) + ", pas " + nomT(n->t)); n = nullptr; }
        if (!n) { faute(ou, a.e + " (« " + texte + " »)"); return nullptr; }
        return n;
    }
    std::set<std::string> armes;  // ceux à qui ce script donne une arme
    // Ce nom est-il une arme, ou quelqu'un qui peut en tenir une ?
    static bool arme(I& x, const N& n, const Portee& p) {
        if (!n || n->genre != Noeud::Nom || n->t != T::Objets) return false;
        auto i = p.objets.find(n->s); if (i == p.objets.end() || i->second.empty()) return false;
        return std::all_of(i->second.begin(), i->second.end(), [&](auto* o) { std::vector<int> l; if (!n->piece.empty()) for (size_t k = 0; k < o->pieces.size(); ++k) if (x.pieces(*o, n->piece)[k]) l.push_back(int(k)); return personnage(*o) || armeFaite(*o, l); });
    }
    // Ce qui ne s'ouvre pas ou n'a pas de moteur se dit avant de jouer.
    void impossible(const std::string& ou, const std::string& acte, const std::string& texte, const N& n, const Portee& p) {
        const bool ouvrir = acte == "ouvrir"; if (!ouvrir && acte != "demarrer" && acte != "conduire") return;
        std::set<const Actif*> l; if (auto i = p.objets.find(n->s); i != p.objets.end()) l = i->second; else return;
        std::set<const Actif*> la; for (auto& e : x.s.exemplaires()) la.insert(e.actif);  // « tout » nomme aussi ce qui pourrait apparaître
        std::string s;
        for (auto* a : l) {
            if (!ouvrir) { if (a->machine.presente && (n->s != "tout" || la.count(a) || p.objets.count("dernier"))) return; continue; }
            std::vector<int> q; for (size_t i = 0; i < a->pieces.size(); ++i) if (n->piece.empty() || x.pieces(*a, n->piece)[i]) q.push_back(int(i));
            if (!ouvrants(*a, q).empty()) return;
            for (auto& y : parties(*a)) if (auto o = ouvrants(*a, y.pieces); y.pieces.size() <= BEAUCOUP && (o.size() == 1 || y.nom == "capot")) s += (s.empty() ? "" : ", ") + y.nom;
        }
        faute(ou, "« " + texte + " » " + (ouvrir ? "ne s'ouvre pas" + (s.empty() ? "" : " ; ce qui s'ouvre : " + s) : "n'a pas de moteur, rien ici ne se conduit") + " ; si c'est ce qui est demandé, le dire dans « manque »");
    }
    std::vector<Acte> liste(const Json& l, const std::string& ou, Portee& p, int fond) {
        std::vector<Acte> r;
        if (l.genre != Json::Liste) { faute(ou, "il faut une liste d'actes"); return r; }
        if (fond > 4) { faute(ou, "trop de blocs les uns dans les autres (4 au plus)"); return r; }
        for (size_t k = 0; k < l.l.size(); ++k) {
            if (++total > 80) { faute(ou, "script trop long : 80 actes écrits au plus, utiliser repeter"); return r; }
            const Json& j = l.l[k];
            std::string nom = nommer(j["fait"].texte()), ici = ou + "[" + std::to_string(k) + "] " + nom;
            const Capacite* c = nullptr;
            for (auto& y : x.capacites) if (y.nom == nom) c = &y;
            if (!c) { faute(ici, "cette capacité n'existe pas ; si rien ne la remplace, le dire dans « manque »"); continue; }
            Acte a; a.c = c;
            Portee q = p; q.bout = nom == "pousser" || nom == "tourner" || nom == "jeter";
            for (auto& pr : c->params) {
                std::string t = j[pr.nom].texte(), la = ici + "." + pr.nom;
                if (pr.defaut == VISE && t.empty()) t = a.f["ou"] && a.f["ou"]->t == T::Objets ? j["ou"].texte() : "tout";
                if (pr.defaut == AXE && (t.empty() || t == "null" || t == AXE)) { if (!arme(x, a.f[nom == "tirer" ? "depuis" : "quoi"], p)) faute(la, "manque : dire ce qui est visé"); continue; }
                if (pr.defaut == REGARD && (t.empty() || t == "null" || t == REGARD)) continue;
                if (t.empty() || t == "null") t = pr.defaut;
                if (t.empty()) { faute(la, "manque"); continue; }
                if (pr.g == G::Mot) { std::string m = nommer(t); if (std::find(pr.mots.begin(), pr.mots.end(), m) == pr.mots.end()) { std::string s; for (auto& w : pr.mots) s += (s.empty() ? "" : ", ") + w; faute(la, "« " + t + " » n'existe pas ; possibles : " + s); } a.m[pr.nom] = m; continue; }
                if (pr.g == G::Nom) {
                    std::string m = nommer(t);
                    bool pris = p.nombres.count(m) || m.find('.') != std::string::npos || !std::isalpha((unsigned char)m[0]);
                    for (auto& n : nommes()) pris |= m == n.nom;
                    for (auto& o : x.h.objets) pris |= m == nommer(o.actif->id);
                    if (pris || x.noms.count(m)) faute(la, "le nom « " + t + " » est déjà pris : donne-lui un nom neuf avec un chiffre, partout où il sert");
                    a.m[pr.nom] = m; continue;
                }
                N n = formule(la, t, pr.t, q);
                if (n && std::string(pr.nom) == "quoi" && n->genre == Noeud::Nom) impossible(la, nom, t, n, p);
                if (n && pr.t == T::Nombre && constante(n, x.reglages)) {
                    double v = x.valeur(n).n;
                    if (v < pr.mini - 1e-9 || v > pr.maxi + 1e-9) faute(la, nb(v) + " est hors limites : de " + nb(pr.mini) + " à " + nb(pr.maxi) + " " + pr.unite);
                }
                a.f[pr.nom] = n;
            }
            if (nom == "prendre_pose" && a.f["quoi"] && a.f["quoi"]->genre == Noeud::Nom) if (auto i = p.objets.find(a.f["quoi"]->s); i != p.objets.end() && !i->second.empty()) {
                bool sait = false; std::string l;
                for (auto* o : i->second) for (auto& u : o->postures) { sait |= nommer(u.nom) == a.m["pose"]; l += (l.empty() ? "" : ", ") + nommer(u.nom); }
                if (!sait) faute(ici + ".pose", l.empty() ? "« " + a.f["quoi"]->s + " » n'est pas un personnage, il ne prend pas de pose" : "ce personnage ne connaît que : " + l + " ; si c'est ce qui est demandé, le dire dans « manque »");
            }
            // Pousser d'en dehors quelqu'un qui n'a pas d'arme ne le fait pas tirer : une balle sortie de son ventre ferait croire le contraire.
            // L'arme se lit dans la pose, pas dans son nom : couchée, la tireuse a son fusil de sniper en main et la pose s'appelle « couche ».
            if (nom == "prendre_pose" && a.f["quoi"]) if (auto i = p.objets.find(a.f["quoi"]->s); i != p.objets.end())
                for (auto* o : i->second) for (auto& u : o->postures) if (nommer(u.nom) == a.m["pose"] && !u.prises.empty() && ::sm::arme(nommer(u.appui))) armes.insert(a.f["quoi"]->s);
            if (const N& qui = a.f[nom == "pointer" ? "quoi" : "depuis"]; (nom == "tirer" || nom == "pointer") && qui) {
                const Noeud* k = qui.get(); while (k->genre == Noeud::Membre && !k->k.empty()) k = k->k[0].get();
                if (auto i = p.objets.find(k->s); k->genre == Noeud::Nom && i != p.objets.end() && !i->second.empty() && std::all_of(i->second.begin(), i->second.end(), [](auto* o) { return personnage(*o); }) && !armes.count(k->s)) {
                    bool en = false; if (auto n = x.noms.find(k->s); n != x.noms.end()) for (int e : n->second) en |= x.tient(e) >= 0;
                    if (!en) faute(ici + (nom == "tirer" ? ".depuis" : ".quoi"), "« " + k->s + " » n'a pas d'arme en main : la lui donner d'abord (prendre_pose, en joue), celle que la personne nomme, sinon celle de la scène, sinon le fusil d'assaut");
                }
            }
            // Une arme libre ne se tourne pas vers elle-même : la viser, c'est tirer d'ailleurs.
            if (const N &d = a.f["depuis"], &v = a.f["vers"]; nom == "tirer" && d && v && (v->genre == Noeud::Membre || v->genre == Noeud::Nom)) {
                auto racine = [](const Noeud* k) { while (k->genre == Noeud::Membre && !k->k.empty()) k = k->k[0].get(); return k->genre == Noeud::Nom ? k->s : std::string(); };
                if (const std::string w = racine(d.get()); !w.empty() && w == racine(v.get())) if (auto i = p.objets.find(w); i != p.objets.end() && !i->second.empty() && std::all_of(i->second.begin(), i->second.end(), [](auto* o) { return affutDe(*o).site < 0; }))
                    faute(ici + ".depuis", "« " + w + " » ne peut pas se tirer dessus : pour toucher une de ses pièces, le coup part d'ailleurs, « camera » quand c'est la personne qui tire");
            }
            if (nom == "exploser" && !j["energie"].texte().empty() && j["force"].texte().empty()) a.f["energie"] = formule(ici + ".energie", j["energie"].texte(), T::Nombre, q);
            if (nom == "apparaitre") { for (auto& o : x.h.objets) if (nommer(o.actif->id) == a.m["objet"]) { p.objets[a.m["nom"]].insert(o.actif); p.objets["dernier"] = {o.actif}; } }
            if (nom == "remettre") for (auto& [n, l] : x.noms) if (std::none_of(l.begin(), l.end(), [&](int e) { return x.s.exemplaires()[e].scene; })) p.objets.erase(n);
            if (c->blocs == 1) { Portee d = p; ++d.boucles; a.dedans = liste(j["actes"], ici + ".actes", d, fond + 1); for (auto& [n, s] : d.objets) p.objets[n] = s; }
            if (c->blocs == 2) { Portee d = p; a.dedans = liste(j["alors"], ici + ".alors", d, fond + 1); Portee e = p; if (j["sinon"].genre == Json::Liste) a.sinon = liste(j["sinon"], ici + ".sinon", e, fond + 1); for (auto& [n, s] : d.objets) p.objets[n] = s; }
            r.push_back(std::move(a));
        }
        return r;
    }
};
}  // namespace

// MARK: dérouler
void I::forces(double dt) {
    const float t = float(dt);
    for (size_t k = 0; k < continus.size(); ++k) {
        auto c = continus[k];
        const Acte& a = *c.a;
        if (c.genre == Continu::Souffler) {
            V3 o = c.p, d = c.d; float force = float(nombre(a, "force"));
            for (int b = 0; b < s.groupes(); ++b) {
                auto& m = s.membres(b); V3 r = milieu(m) - o; float l = lon(r), av = scal(r, d);
                if (!c.bouts && (av < -.02f || (l > .05f && av < .8f * l))) continue;  // un cône devant la bouche
                double vol = 0; for (int i : m) vol += s.grains()[i].volume;
                float aire = 1.2f * std::pow(float(vol), 2 / 3.f), v0 = c.bouts ? force : force / std::max(1.f, l / .5f), masse = float(this->masse(m));
                V3 rel = d * v0 - vitesse(m); float vr = lon(rel), acc = .5f * 1.2f * aire * vr * vr / masse;
                if (acc > .3f) s.elan({m[0]}, unite(rel) * std::min(acc * t, vr * .5f), {}, false);
            }
        } else if (c.genre == Continu::Attirer) {
            Val q = valeur(a["quoi"]); V3 p = c.p; float f = float(nombre(a, "force"));
            for (auto& [b, l] : parBout(q.g)) { V3 r = p - milieu(l); float d = lon(r);
                if (f < 0) { s.elan({l[0]}, unite(r) * (f * t * std::min(1.f, d / .03f)), {}, false); continue; }
                V3 w = vitesse(l), dv = unite(r) * std::sqrt(f * d) - w; float n = lon(dv), mx = f * t * (scal(dv, w) < 0 ? 2 : 1);  // freine en arrivant : sinon tout traverse le point et repart
                s.elan({l[0]}, n > mx ? dv * (mx / n) : dv, {}, false); }
        } else if (c.genre == Continu::Tenir) {
            auto m = parBout(c.g);
            if (m.empty() || int(m.size()) > c.bouts) { continus[k].fin = 0; continue; }
            V3 e = lieu(a, "ou") - milieu(principal(c.g)), v = e * std::min(12.f, 3 / std::max(1e-4f, lon(e)));
            for (auto& [b, l] : m) { V3 d = v - vitesse(l); float n = lon(d), mx = 80 * t; s.elan({l[0]}, (n > mx ? d * (mx / n) : d) + HAUT * (s.gravite() * t), {}, false); }
        }
    }
    for (size_t k = 0; k < continus.size(); ++k) if (continus[k].genre == Continu::Tirer) {
        const Acte& a = *continus[k].a; const Arme* w = armeDe(a); const double p = 1 / (w ? w->cadence : 4);
        while (continus[k].bouts > 0 && continus[k].prochain <= ecoule) { continus[k].prochain += p; --continus[k].bouts; s.allerA(s.tete()); if (!tirer(a)) continus[k].bouts = 0; }
        if (!continus[k].bouts) continus[k].fin = 0;
    }
    for (auto& c : continus) {
        const Acte& a = *c.a; const int e = c.bouts;
        if (c.genre == Continu::Battre) {
            float part; if (c.aFond) continue;
            if (!mouvoir(e, c.ouverture, c.ouvre ? 1.6f : -1.6f, part)) { c.fin = 0; continue; }
            // Un battant à loquet va jusqu'au bout : le pêne se prend en place, pas avant.
            const bool loquet = s.loquet(e, c.ouverture);
            if (c.ouvre ? part > .96f : loquet ? s.pris(e, c.ouverture) || std::fabs(part) < 5e-4f : part < .03f) { mouvoir(e, c.ouverture, 1e-4f, part); if (c.ouvre) s.caler(e, c.ouverture, true); c.aFond = true; c.fin = std::min(c.fin, ecoule); }
        } else if (c.genre == Continu::Pointer) {
            if (pointer(c)) c.fin = std::min(c.fin, ecoule);
        } else if (c.genre == Continu::Conduire && a.c->nom == "conduire") {
            Commande o{float(nombre(a, "gaz")), float(nombre(a, "frein")), float(nombre(a, "volant")), mot(a, "sens") == "arriere" ? -1 : 1};
            if (o.gaz != c.ordre.gaz || o.frein != c.ordre.frein || o.volant != c.ordre.volant || o.sens != c.ordre.sens) { s.conduire(e, o); c.ordre = o; }
        }
    }
    for (size_t k = 0; k < continus.size(); ++k) if (continus[k].fin <= ecoule) finir(continus[k]);
    std::erase_if(continus, [&](auto& c) { return c.fin <= ecoule; });
}
// Les pieds quittent les pédales ; ce qui n'a pas marché se dit.
void I::finir(const Continu& c) {
    if (c.genre == Continu::Marcher) { if constexpr (MARCHE<Simulation>) if (s.marche(c.bouts) == Simulation::Marche::Tombe) note("il est tombé en marchant"); s.arreter(c.bouts); return; }  // il finit son pas
    if (c.genre == Continu::Souffler && std::count_if(continus.begin(), continus.end(), [](auto& k) { return k.genre == Continu::Souffler; }) < 2) s.souffler(std::hypot(ventAvant[0], ventAvant[1]), std::atan2(ventAvant[0], ventAvant[1]) * 180 / float(M_PI), ventAvant[2]);
    if (c.genre != Continu::Conduire) return;
    const Acte& a = *c.a; EtatMachine m; if (!s.machine(c.bouts, m)) return;
    if (a.c->nom == "conduire") s.conduire(c.bouts, {0, 0, 0, c.ordre.sens == -1 ? -1 : 1});
    if (!m.tourne && (a.c->nom == "demarrer" || c.ordre.gaz > 0)) {
        static const char* POURQUOI[] = {"", "il n'a pas pris", "il a calé", "plus de carburant", "plus rien ne l'allume", "il n'a plus d'air", "il a serré, trop chaud", "le contact est coupé"};
        note(std::string("le moteur ne tourne pas : ") + POURQUOI[int(m.arret)]);
    } else if (c.ordre.gaz > .2f && c.ordre.frein < .1f && std::fabs(m.vitesse) < .2f) note("il n'arrive pas à avancer");
}
V3 I::cap(const std::vector<int>& g) const {
    const int e = vehicule(g);
    if (e < 0) for (int i : g) if (auto& E = s.exemplaires()[s.grains()[i].exemplaire]; personnage(*E.actif)) return devant(s.grains()[i].exemplaire);
    if (e < 0) return fond();
    auto& E = s.exemplaires()[e]; float bas = 1e9f, haut = -1e9f; V3 p{}, q{};
    for (auto& l : E.actif->liaisons) if (l.genre == Genre::Roue && s.corps(E.premierGrain + l.a) >= 0) {
        const float x = scal(l.lieu, croix(l.axe, HAUT)); V3 ici = s.positionTete(E.premierGrain + l.a);
        if (x < bas) { bas = x; p = ici; } if (x >= haut) { haut = x; q = ici; }
    }
    // why: deux roues du même côté, sinon la direction part en travers
    for (auto& l : E.actif->liaisons) if (l.genre == Genre::Roue && s.corps(E.premierGrain + l.a) >= 0 && std::fabs(scal(l.lieu, croix(l.axe, HAUT)) - bas) < .1f) { V3 ici = s.positionTete(E.premierGrain + l.a); if (lon(ici - q) < lon(p - q)) p = ici; }
    V3 d = q - p; d[1] = 0; return unite(d, fond());
}
// Un point de ces grains que la balle atteint avant tout le reste. `bouge` : si rien ne se voit de là, elle part d'où il se voit, au plus près de l'œil.
bool I::viserVraiment(const std::vector<int>& g, bool bouge, V3& o, V3& p) {
    std::vector<int> l = g; std::vector<V3> ou;
    const size_t entier = s.exemplaires()[s.grains()[g[0]].exemplaire].actif->morceaux.size();
    if (g.size() * 2 < entier) for (auto& q : s.roues()) {  // une roue se crève dans son pneu, pas dans son moyeu
        std::vector<int> gomme; for (int i : g) if (s.grains()[i].exemplaire == q.exemplaire && s.grains()[i].piece == q.piece) gomme.push_back(i);
        if (gomme.empty()) continue;
        l = gomme; const auto& E = s.exemplaires()[q.exemplaire]; const auto& P = E.actif->pieces[q.piece]; const V3 c = s.positionTete(E.premierGrain + P.morceaux[0]);
        V3 b, h; boite(gomme, b, h); const float r = .5f * (h[1] - b[1]) * .5f * (1 + q.jante / q.rayon); const V3 d = cap(g);
        for (float t : {90.f, 45.f, 135.f, 0.f, 180.f, 225.f, 315.f}) ou.push_back(c + d * (r * std::cos(t * float(M_PI) / 180)) + HAUT * (r * std::sin(t * float(M_PI) / 180)));
        break;
    }
    if (ou.empty() && g.size() <= BEAUCOUP) {  // un pare-brise se vise dans son verre, pas dans son montant ; une portière, dans sa tôle
        std::vector<int> verre; float clair = 0, total = 0;
        for (int i : g) {
            V3 b, h; boite({i}, b, h); V3 t = h - b; std::sort(t.begin(), t.end()); const float aire = t[1] * t[2]; total += aire;
            const auto& m = s.exemplaires()[s.grains()[i].exemplaire].actif->matieres[s.grains()[i].matiere]; if (m.trempe > 0 || m.etoile > 0) { clair += aire; verre.push_back(i); }
        }
        if (clair > .4f * total) { l = verre; for (int i : verre) ou.push_back(s.positionTete(i)); }
    }
    const V3 c = milieu(l);
    if (ou.empty()) {
        std::vector<int> tri = l; std::sort(tri.begin(), tri.end(), [&](int a, int b) { return lon(s.positionTete(a) - c) < lon(s.positionTete(b) - c); });
        ou.push_back(c); for (size_t i = 0; i < tri.size() && ou.size() < 12; i += std::max<size_t>(1, tri.size() / 11)) ou.push_back(s.positionTete(tri[i]));
    }
    const std::set<int> voulu(l.begin(), l.end()); const auto tout = grains(tous(), "");
    auto voir = [&](V3 de) { for (V3 q : ou) { V3 d = unite(q - de); float r; if (voulu.count(s.toucher(tout, de, d, r))) { p = de + d * r; return true; } } return false; };
    if (voir(o)) return true;
    p = c; if (!bouge) return false;
    V3 b, h; boite(tout, b, h); const float loin = std::clamp(lon(o - c), 1.f, 6.f) , depart = std::atan2(o[2] - c[2], o[0] - c[0]);
    for (float haut : {.1f, .6f, -.12f, 1.3f}) for (int k = 1; k <= 12; ++k) {
        const float t = depart + float(M_PI) / 6 * float(k / 2) * (k % 2 ? 1 : -1); V3 de = c + V3{std::cos(t) * std::cos(haut), std::sin(haut), std::sin(t) * std::cos(haut)} * loin; de[1] = std::max(de[1], .05f);
        if (voir(de)) { o = de; return true; }
    }
    return false;
}

// La vue suit ce que l'acte met en mouvement.
void I::montrer(const Acte& a) {
    static const std::set<std::string> meut{"exploser", "jeter", "lacher", "placer", "pousser", "tourner", "frapper", "ecraser", "attirer", "tenir", "conduire", "demarrer", "ouvrir", "desarmer"};
    if (!h.touche || !meut.count(a.c->nom)) return;
    int garde = tirage;  // le hasard de l'acte reste celui qu'il aurait eu
    for (auto& p : a.c->params) if (std::string(p.nom) == "quoi" || std::string(p.nom) == "ou") { Val q = valeur(a[p.nom]); if (q.t == T::Objets && !q.g.empty()) h.touche(q.g); break; }
    tirage = garde;
}
// Avant l'acte : ce qu'il devrait casser ou faire bouger, d'après sa dose et la solidité mesurée.
void I::guetter(const Acte& a) {
    const std::string& c = a.c->nom;
    if (c == "remettre") { attentes.clear(); tournait.clear(); return; }
    for (size_t e = 0; e < s.exemplaires().size(); ++e) if (EtatMachine m; s.exemplaires()[e].actif->machine.presente && s.machine(int(e), m) && m.tourne) tournait.insert(int(e));
    if (c == "demarrer" && mot(a, "moteur") == "arret") { for (int g : valeur(a["quoi"]).g) tournait.erase(s.grains()[g].exemplaire); return; }
    static const std::set<std::string> suivis{"exploser", "frapper", "ecraser", "lacher", "pousser", "souffler", "attirer", "jeter"};
    if (c == "allumer") flamme = true;
    if (!suivis.count(c) || (c == "souffler" && (flamme || s.feu().puissance() > 30))) return;  // souffler sur le feu : c'est lui qui bouge
    const int garde = tirage;
    const char* k = c == "exploser" ? "vise" : c == "frapper" ? "ou" : "quoi";
    Val q = c == "souffler" ? Val::objets(grains(tous(), "")) : valeur(a[k]);
    if (q.t == T::Objets && !q.g.empty()) {
        std::map<int, std::vector<int>> par; for (int g : q.g) par[s.grains()[g].exemplaire].push_back(g);
        for (auto& [e, g] : par) {
            if (s.exemplaires()[e].poids || abime(grains({e}, ""))) continue;
            Val v = Val::objets(g); Attente t{e, s.tete(), milieu(principal(g)), false, false};
            // why: une dose voulue trop faible pour casser ne promet rien
            auto assez = [&](const char* p, int quoi, double plafond) { const double x = solidite(v, quoi, 0); return x > 0 && x < plafond && nombre(a, p) >= .95 * x; };
            if (c == "exploser") t.casse = a["energie"] ? assez("energie", 0, 1e12) : nombre(a, "force") >= .95; else if (c == "frapper") t.casse = nombre(a, "masse") <= 0 && nombre(a, "vitesse") >= .95 * solidite(v, 1, 0); else if (c == "ecraser") t.casse = nombre(a, "masse") >= 5;
            else if (c == "lacher") t.casse = assez("hauteur", 3, 400); else if (c == "pousser") { bout = g; t.casse = sens(a, "vers")[1] < -.7f && assez("vitesse", 2, 1e6); t.bouge = nombre(a, "vitesse") > .05; bout.clear(); }
            else if (c == "souffler" || c == "attirer") t.bouge = std::fabs(nombre(a, "force")) > .1;
            attentes.push_back(t);
        }
    }
    for (auto& [_, n] : a.f) oublier(n);
    tirage = garde;
}
// Une pose vue du sol : son point le plus bas, le milieu de ses appuis, et si le poids tombe dedans. Une pose dessinée sur un siège n'a rien sous elle ailleurs.
struct AuSol { V3 pied{}; bool tient = true; };
static AuSol auSol(const Actif& a, const Posture& p) {
    std::vector<V3> l; V3 c{}; float M = 0, bas = 1e9f;
    for (size_t i = 0; i < a.morceaux.size() && i < p.segments.size(); ++i) { auto& m = a.morceaux[i]; M += m.masse; c = c + placer(p.segments[i], m.centre) * m.masse; for (auto& q : m.coque) { l.push_back(placer(p.segments[i], q)); bas = std::min(bas, l.back()[1]); } }
    if (l.empty() || M <= 0) return {};
    c = c * (1 / M); V3 b{1e9f, 0, 1e9f}, h{-1e9f, 0, -1e9f}; for (auto& q : l) if (q[1] < bas + .05f) for (int j : {0, 2}) { b[j] = std::min(b[j], q[j]); h[j] = std::max(h[j], q[j]); }
    return {{c[0], bas, c[2]}, c[0] > b[0] - .02f && c[0] < h[0] + .02f && c[2] > b[2] - .02f && c[2] < h[2] + .02f};
}
// Remet un personnage là où il est dans cette autre pose, tourné vers `but` s'il y en a un, avec l'arme qu'elle demande. Rend son nouveau rang ; -1 : rien de fait, -2 : la scène est pleine.
int I::poser(int e, const std::string& m, const V3* but) {
    const auto E = s.exemplaires()[e]; const Posture* p = nullptr; std::string sait;
    for (auto& u : E.actif->postures) { if (nommer(u.nom) == m) p = &u; sait += (sait.empty() ? "" : ", ") + u.nom; }
    auto la = [&](const std::string& id) { return std::any_of(h.objets.begin(), h.objets.end(), [&](auto& o) { return o.actif->id == id && !o.actif->machine.presente; }) || std::any_of(s.exemplaires().begin(), s.exemplaires().end(), [&](auto& x) { return x.actif->id == id; }); };
    if (p && !p->appui.empty() && !p->prises.empty() && !la(p->appui)) for (auto& u : E.actif->postures) if (!u.prises.empty() && u.prises[0].piece == p->prises[0].piece && la(u.appui)) { p = &u; break; }  // le même geste, dans le véhicule qui est là
    if (!p) { if (sait.empty()) { note("seul un personnage prend une pose"); } else note(E.actif->nom + " ne connaît que ces poses : " + sait); return -1; }
    const auto g = grains({e}, ""); V3 b, c; boite(principal(g), b, c); Pose P{{(b[0] + c[0]) / 2, std::max(b[1], 0.f), (b[2] + c[2]) / 2}, E.depart.q}; const float sol = P.p[1];
    Hote::Objet* arme = nullptr; int posee = -1;
    if (!p->appui.empty()) {
        int sur = -1; float pres = 1e9f; V3 ici = milieu(g);
        for (int k : tous()) if (s.exemplaires()[k].actif->id == p->appui) if (auto w = grains({k}, ""); !w.empty()) if (float d = lon(milieu(w) - ici); d < pres) { pres = d; sur = k; }
        for (auto& o : h.objets) if (o.actif->id == p->appui && !o.actif->machine.presente) arme = &o;
        if (sur < 0 && !arme && p->prises.empty()) sur = -2;  // rien à tenir : la pose se prend aussi sans lui
        if (sur == -1 && !arme) { note("pour cette pose il faut un objet « " + nommer(p->appui) + " » dans la scène"); return -1; }
        if (arme) posee = sur; else if (sur >= 0) {  // un véhicule reste où il est, on va à lui ; une arme vient dans les mains
        auto& S = s.exemplaires()[sur]; int porte = S.premierGrain;  // le repère de l'appui, lu sur ce que la main tient
        for (auto& k : p->prises) if (!k.piece.empty()) for (size_t i = 0; i < S.actif->morceaux.size(); ++i) if (S.actif->pieces[S.actif->morceaux[i].piece].id == k.piece) porte = S.premierGrain + int(i);
        s.allerA(s.tete()); P = composer(s.pose(porte), inverse(p->place)); }
    }
    if (but && !(p->appui.size() && !arme)) P.q = face(*p, *but - P.p, E.echelle);
    if (!arme && (p->appui.empty() || P.p[1] == sol)) {  // posé par terre, sous son propre poids, où que la pose ait été dessinée
        const AuSol t = auSol(*E.actif, *p); if (std::hypot(t.pied[0], t.pied[2]) > .5f || std::fabs(t.pied[1]) > .1f) P.p = P.p - tourner(Pose{{}, P.q}, t.pied * E.echelle);
        if (!t.tient) note("rien ne le porte dans cette pose : il tombe");
    }
    auto* o = objet(E.actif); if (!o) return -1;
    liberer(g); s.chasser(g);
    const int n = s.ajouter(o->type, P, E.echelle, false, false, p->nom); if (n < 0) { note("la scène est pleine"); return -2; }
    if (h.ne) h.ne(o->type.get());
    auto suit = [&](int de, int a) { for (auto& [_, v] : noms) std::replace(v.begin(), v.end(), de, a); std::replace(dernier.begin(), dernier.end(), de, a); };
    suit(e, n); ++agi;
    if (arme) {  // why: les mains ne se referment que sur ce qui arrive juste après elles
        if (posee >= 0) { auto w = grains({posee}, ""); liberer(w); s.chasser(w); }
        Pose A = composer(P, p->place); A.p = placer(P, p->place.p * E.echelle);
        const int w = s.ajouter(arme->type, A, E.echelle, false); if (w < 0) { note("la scène est pleine"); return -2; }
        if (h.ne) h.ne(arme->type.get()); if (posee >= 0) suit(posee, w);
    }
    if (h.touche) h.touche({s.exemplaires()[n].premierGrain});
    return n;
}
// Le canon d'une arme, lu sur sa fiche : la plus longue pièce de ce nom. Il va du côté opposé à la crosse, où est le poids.
bool I::canonDe(const std::vector<int>& g, Canon& r) const {
    if (g.empty()) return false;
    auto& E = s.exemplaires()[s.grains()[g[0]].exemplaire]; auto& A = *E.actif; V3 c{}; float M = 0, long_ = 0; int axe = 0;
    for (const char* nom : {"canon", "tube"}) { if (long_ > 0) break;
        for (int i : g) { const int k = s.grains()[i].morceau; if (size_t(k) >= A.morceaux.size() || A.morceaux[k].coque.empty()) continue;
            const std::string id = nommer(A.pieces[A.morceaux[k].piece].id); if (id != nom && !id.ends_with(std::string("_") + nom)) continue;
            V3 b{1e9f, 1e9f, 1e9f}, h = b * -1; for (auto& q : A.morceaux[k].coque) for (int j = 0; j < 3; ++j) { b[j] = std::min(b[j], q[j]); h[j] = std::max(h[j], q[j]); }
            for (int j = 0; j < 3; ++j) if (h[j] - b[j] > long_) { long_ = h[j] - b[j]; axe = j; r.grain = i; r.p = (b + h) * .5f; } } }
    if (long_ <= 0) return false;
    for (int i : g) { M += s.grains()[i].masse; c = c + s.grains()[i].centre * s.grains()[i].masse; }
    // why: un long tube est fait de plusieurs morceaux ; lu sur le plus long, qui est à l'arrière, l'avant du lance-roquettes passait derrière et la roquette partait dans le dos du tireur
    float m0 = 1e9f, m1 = -1e9f; for (int i : g) if (const int k = s.grains()[i].morceau; size_t(k) < A.morceaux.size() && A.morceaux[k].piece == A.morceaux[s.grains()[r.grain].morceau].piece) for (auto& q : A.morceaux[k].coque) { m0 = std::min(m0, q[axe]); m1 = std::max(m1, q[axe]); }
    V3 u{}; u[axe] = .5f * (m0 + m1) >= c[axe] / std::max(M, 1e-6f) ? 1.f : -1.f;
    const Pose P = s.pose(r.grain); r.d = unite(tourner(P, u)); r.p = placer(P, r.p * E.echelle);
    // why: le fusil à pompe est couché dans l'herbe sur sa fiche, le nez quatre degrés plus bas que l'objet ; prise dans l'axe de l'objet, sa balle partait au-dessus de son canon
    s.ame(r.grain, r.d, r.p, r.d);
    // Une bouche percée laisse passer un rayon : le bout se lit sur les pièces qui entourent l'axe.
    const V3 c0 = r.p; float bout = 0; for (int i : g) if (const int k = s.grains()[i].morceau; size_t(k) < A.morceaux.size()) for (auto& q : A.morceaux[k].coque) { const V3 e = placer(P, q * E.echelle) - c0; const float x = scal(e, r.d); if (lon(e - r.d * x) < .03f) bout = std::max(bout, x); }
    r.p = c0 + r.d * bout;
    return true;
}
// L'objet que ce personnage a dans les mains, ou -1.
int I::tient(int e) const {
    auto& E = s.exemplaires()[e]; if (!E.posture || E.posture->appui.empty()) return -1;
    if (std::none_of(E.posture->prises.begin(), E.posture->prises.end(), [&](auto& p) { return p.main >= 0 && s.serre(E.premierGrain + p.main); })) return -1;
    int r = -1; float pres = 1e9f; const V3 ici = milieu(grains({e}, ""));
    for (int k : tous()) if (s.exemplaires()[k].actif->id == E.posture->appui) if (auto g = grains({k}, ""); !g.empty()) if (float d = lon(milieu(g) - ici); d < pres) { pres = d; r = k; }
    return pres < 1.5f * E.echelle ? r : -1;
}
bool I::desarmer(int e) {
    const int w = tient(e); if (w < 0) { note("il n'a rien en main"); return false; }
    std::erase_if(continus, [&](auto& c) { return c.genre == Continu::Pointer && c.bouts == w; });
    if (!s.lacherArme(e)) { note("il ne peut pas la lâcher"); return false; }
    return true;
}
// Qui tire : une arme seule, montée ou dans des mains ; rien quand la balle part d'un point.
I::Tireur I::tireur(const Acte& a, const char* champ) {
    Tireur r; Val q = valeur(a[champ]); if (q.t != T::Objets || q.g.empty()) return r;
    const int e = s.grains()[q.g[0]].exemplaire; auto& A = *s.exemplaires()[e].actif;
    if (personnage(A)) { r.qui = e; if (r.ex = tient(e); r.ex < 0) return r; r.g = grains({r.ex}, ""); }
    else { r.ex = e; for (int i : q.g) if (s.grains()[i].exemplaire == e) r.g.push_back(i); }
    std::vector<int> l; for (int i : r.g) l.push_back(s.grains()[i].piece);
    auto& B = *s.exemplaires()[r.ex].actif; r.w = armeFaite(B, l);
    if (r.w && B.id == A.id && arme(nommer(A.id))) r.g = grains({r.ex}, "");  // « o1.canon » tire comme l'arme entière
    if (r.w && r.qui < 0) for (size_t k = 0; k < s.exemplaires().size(); ++k) if (s.exemplaires()[k].posture && tient(int(k)) == r.ex) r.qui = int(k);
    return r;
}
const Arme* I::armeDe(const Acte& a) { if (auto t = tireur(a); t.ex >= 0) return t.w; return arme(mot(a, "arme")); }  // la sienne, quoi qu'on ait écrit d'autre
// Une direction se suit depuis celui qui agit ; un point ou un objet se vise.
static bool direction(const N& n) {
    if (!n || n->t != T::Point) return false;
    switch (n->genre) {
    case Noeud::Nom: return n->s != "camera";
    case Noeud::Appel: { const std::string f = n->f->nom; return f == "vec" || f == "vers" || f == "cap"; }
    case Noeud::Un: return direction(n->k[0]);
    case Noeud::Deux: return std::all_of(n->k.begin(), n->k.end(), [](auto& k) { return k->t == T::Nombre || direction(k); });
    default: return false; }
}
V3 I::cible(const N& n, V3 de) { const V3 p = point(valeur(n)); return direction(n) ? de + unite(p) * 20 : p; }
// De quel côté tourner un personnage pour que ce but soit devant lui, ou au bout de son canon s'il vise : l'arme n'est pas dans l'axe de son corps.
std::array<float, 4> I::face(const Posture& p, V3 d, float taille) const {
    V3 a{}, b{1, 0, 0}; if (!p.appui.empty() && !p.prises.empty()) { a = p.place.p * taille; b = unite(tourner(p.place, V3{1, 0, 0})); }
    a[1] = b[1] = 0; b = unite(b, {1, 0, 0}); const float D = std::hypot(d[0], d[2]), ab = scal(a, b), c = ab * ab - scal(a, a) + D * D;
    const V3 q = c > 0 ? a + b * (std::sqrt(c) - ab) : b; const float t = std::atan2(q[2], q[0]) - std::atan2(d[2], d[0]);
    return {0, std::sin(t / 2), 0, std::cos(t / 2)};
}
// Pour viser plus haut ou plus bas, tout ce qui est au-dessus des hanches bascule avec l'arme, de quarante degrés au plus. L'équilibre le redresse ensuite. Faux s'il n'y avait rien à faire.
bool I::incliner(int e, const std::vector<int>& arme, const Canon& c, V3 but) {
    const auto& E = s.exemplaires()[e]; const V3 hanche = s.positionTete(E.premierGrain), cote = unite(croix(c.d, HAUT), {0, 0, 1});
    float a = 0; for (int k = 0; k < 6; ++k) { const Pose T{{}, {cote[0] * std::sin(a / 2), cote[1] * std::sin(a / 2), cote[2] * std::sin(a / 2), std::cos(a / 2)}}; a = std::clamp(a + site(but - (hanche + tourner(T, c.p - hanche))) - site(tourner(T, c.d)), -.7f, .7f); }
    if (std::fabs(a) < .02f) return false;
    std::vector<int> l = arme; for (int g : grains({e}, "")) if (const int k = s.corps(g); k >= 0 && milieu(s.membres(k))[1] > hanche[1] + .04f * E.echelle) l.push_back(g);
    s.deplacer(l, {}, {hanche, {cote[0] * std::sin(a / 2), cote[1] * std::sin(a / 2), cote[2] * std::sin(a / 2), std::cos(a / 2)}}); s.allerA(s.tete()); return true;
}
// Avant de tirer, l'arme se met dans l'axe : au bout des bras, sur son affût ou là où elle est posée. Rend le temps que cela prend.
double I::epauler(const Acte& a, bool tire) {
    Tireur t = tireur(a, tire ? "depuis" : "quoi"); Canon c; if (!t.w || !canonDe(t.g, c)) return 0;
    const bool but = bool(a["vers"]); V3 p = but ? cible(a["vers"], c.p) : V3{};
    if (t.qui >= 0) {
        const auto& E = s.exemplaires()[t.qui]; const std::string ici = nommer(E.posture->nom), joue = nommer(E.posture->appui) + "_joue";
        const bool sait = std::any_of(E.actif->postures.begin(), E.actif->postures.end(), [&](auto& u) { return nommer(u.nom) == joue; }), leve = sait && ici.ends_with("_repos");
        V3 d = p - c.p, k = c.d; d[1] = k[1] = 0; const bool droit = !but || scal(unite(d), unite(k)) > .9994f;
        const V3 corps = s.positionTete(E.premierGrain); auto plat = [](V3 v) { v[1] = 0; return v; };
        // De si près la bouche dépasserait la cible, ou il faudrait se plier en deux : il recule d'abord. Vers le bas, trente-quatre degrés au plus.
        const float manque = but ? lon(plat(c.p - corps)) + std::max(.5f, 1.5f * std::fabs(p[1] - c.p[1])) - lon(plat(p - corps)) : 0;
        if (!leve && droit && manque <= 0 && !(but && std::fabs(site(p - c.p) - site(c.d)) > .02f)) return 0;
        if (manque > 0) { auto l = grains({t.qui}, ""); l.insert(l.end(), t.g.begin(), t.g.end()); liberer(l); s.deplacer(l, unite(plat(corps - p), k * -1) * manque); s.allerA(s.tete()); }
        const int n = leve || !droit || manque > 0 ? poser(t.qui, leve ? joue : ici, but ? &p : nullptr) : t.qui; if (n < 0) return .4;
        t = tireur(a, tire ? "depuis" : "quoi"); if (!but || !t.w || !canonDe(t.g, c)) return .4;
        return incliner(n, t.g, c, p) ? 0 : .4;
    }
    if (!but || scal(unite(p - c.p), c.d) > .9994f) return 0;
    if (affutDe(*s.exemplaires()[t.ex].actif).site >= 0) {
        std::erase_if(continus, [&](auto& c) { return c.genre == Continu::Pointer && c.bouts == t.ex; });
        Continu k{Continu::Pointer, &a, ecoule + 2, t.ex}; k.p = p; continus.push_back(k); return 2;
    }
    // Posée : elle pivote à plat, et ne lève le nez que si la cible est plus haut ou plus bas que son canon.
    V3 pivot = milieu(t.g), d = p - pivot, k = c.d; d[1] = k[1] = 0; if (lon(d) < .01f) d = k; if (lon(k) < .01f) return 0; d = unite(d); k = unite(k);
    const float cap = std::atan2(k[2], k[0]) - std::atan2(d[2], d[0]); liberer(t.g);
    s.deplacer(t.g, {}, {pivot, {0, std::sin(cap / 2), 0, std::cos(cap / 2)}}); s.allerA(s.tete()); canonDe(t.g, c);
    const Val q = valeur(a["vers"]); float r; if (q.t == T::Objets && !q.precis && s.toucher(q.g, c.p, c.d, r) >= 0) return .3;
    if (!tire) return .3;
    const V3 cote = croix(HAUT, d); const float h = std::asin(std::clamp(c.d[1], -1.f, 1.f)) - std::atan2(p[1] - c.p[1], std::max(.05f, scal(p - c.p, d)));
    s.deplacer(t.g, {}, {pivot, {cote[0] * std::sin(h / 2), cote[1] * std::sin(h / 2), cote[2] * std::sin(h / 2), std::cos(h / 2)}}); s.allerA(s.tete());
    V3 b, e; boite(t.g, b, e); if (b[1] < .002f) s.deplacer(t.g, HAUT * (.002f - b[1])); s.allerA(s.tete());
    return 0;  // le nez en l'air elle ne tient pas toute seule : le coup part tout de suite
}
// Un coup s'attend : celui qui tient l'arme passe son poids devant avant le premier. Un seul coup se reprend en un cinquième de seconde. Rend le temps que cela prend.
double I::arcBouter(const Acte& a, const Arme& w, int n, double avant) {
    const Tireur t = tireur(a); Canon c; if (t.qui < 0 || !t.w || !canonDe(t.g, c)) return avant;
    const double cale = std::max(avant, .35);
    Projectile b = chevrotine(); for (auto& k : munitions()) if (k.nom == w.balle) b = k;
    return s.arcBouter(c.grain, c.d * float(-std::max(1, w.plombs) * (b.masse * b.vitesse + b.elanGaz) * (n > 1 ? w.cadence : 5)), float(cale + n / w.cadence)) ? cale : avant;
}
// Ce qui se voit du coup : l'arme, elle, recule dans `Simulation::tirer`.
void I::eclairer(const Tireur& t, const Canon& c, const Projectile& b, int plombs) {
    const float J = s.flamber(c.grain, c.d, b, plombs); if (J > 0 && h.lumiere.bouche) h.lumiere.bouche(c.p, J);
    if (h.touche && t.qui < 0) h.touche({c.grain});
}
bool I::tirer(const Acte& a) {
    const Tireur t = tireur(a); const Arme* w = armeDe(a); Canon c; const bool arme_ = t.w && canonDe(t.g, c);
    if (t.qui >= 0 && t.ex < 0) { note("il n'a pas d'arme en main"); return false; }
    if (t.w && !arme_) { note("cette arme n'a plus de canon"); return false; }
    // why: le centre d'une tour de guet ou d'une cabane est vide ; tirer au centre d'un objet, c'est tirer dedans
    auto vise = [&] { if (!a["vers"]) return Val::point({}); const N& n = a["vers"]; if (n->genre == Noeud::Appel && n->f && n->f->nom == std::string("centre")) if (const Val o = valeur(n->k[0]); o.t == T::Objets) return o; return valeur(n); };
    const Val q = vise(), de = valeur(a["depuis"]); V3 o = arme_ ? c.p + c.d * .02f : point(de), p = arme_ && !a["vers"] ? o + c.d * 20 : cible(a["vers"], o);
    const bool dessus = q.t == T::Objets && !q.precis, camera = a["depuis"]->genre == Noeud::Nom && a["depuis"]->s == "camera";
    if (dessus && q.g.empty()) { note("rien à viser : ce morceau n'est plus là"); return false; }
    if (!arme_) {  // Tiré par un objet : la balle part de sa face tournée vers la cible, pas de son cœur.
        if (de.t == T::Objets && !de.precis && !de.g.empty()) { const V3 d = unite(p - o); float r; if (s.toucher(de.g, o + d * 5, d * -1, r) >= 0) o = o + d * (5 - r + .02f); }
        if (dessus) { const V3 ici = o; if (!viserVraiment(q.g, camera, o, p)) note("ce morceau est caché de partout"); else if (lon(o - ici) > .01f) note("caché d'ici : la balle est partie d'un autre côté"); }
    }
    const V3 d = arme_ ? c.d : unite(p - o, {0, 0, -1});  // une arme tire où pointe son canon, jamais de travers
    if (w && !w->plombs) {  // la roquette ; le tube, ouvert derrière, ne recule pas
        float r; const int g = s.toucher(grains(tous(), ""), o, d, r); V3 ou = o + d * r;
        if (g < 0) { if (d[1] > -.01f) { if (a["vers"]) note("la roquette est passée à côté"); s.tirer(o, d, roquette(3e4f)); if (arme_) eclairer(t, c, roquette(3e4f), 1); return true; } ou = o + d * (-o[1] / d[1]); }
        else if (h.touche) h.touche({g});
        const double E = g < 0 ? 0 : energiePour(s, ou, {s.grains()[g].exemplaire});
        // Elle part, vole et éclate où elle touche ; le tir se relève de ce qu'elle tombe en route.
        const Projectile p = roquette(float(std::clamp(1.1 * E, 3e4, CHARGE_MAX))); const float vol = lon(ou - o) / p.vitesse;  // juste ce qui l'éventre ; au moins une petite grenade
        s.tirer(o, unite(ou + V3{0, .5f * std::fabs(s.gravite()) * vol * vol, 0} - o, d), p); if (arme_) eclairer(t, c, p, 1); return true;
    }
    auto trouver = [&](const std::string& m) -> const Projectile* { for (auto* l : {std::as_const(h).projectiles.empty() ? &munitions() : &std::as_const(h).projectiles, &munitions()}) for (auto& k : *l) if (nommer(k.nom) == m) return &k; return nullptr; };
    Projectile b = chevrotine(); const Projectile *sienne = w ? trouver(nommer(w->balle)) : trouver(nommer(".308 Winchester")), *dite = trouver(mot(a, "balle"));
    if (dite && w && (!sienne || std::fabs(dite->calibre - sienne->calibre) > 1e-5f)) { note("cette arme ne tire pas de " + dite->nom); dite = nullptr; }
    if (dite) b = *dite; else if (sienne) b = *sienne;
    const Projectile pleine = b;
    const V3 u = unite(croix(d, HAUT), {1, 0, 0}), v = croix(u, d); bool touche = false, atteint = false;
    for (int k = 0; k < (w ? w->plombs : 1); ++k) {
        const float t = 2 * float(M_PI) * hasard(), e = w ? w->cone * std::sqrt(hasard()) : 0;
        auto& r = s.tirer(o, unite(d + u * (e * std::cos(t)) + v * (e * std::sin(t))), b, arme_ ? c.grain : -1); b.souffle = 0;  // une seule détonation par coup
        if (r.touche && !touche && h.touche && !r.traversees.empty()) h.touche({r.traversees[0].grain});
        touche |= r.touche; atteint |= std::any_of(r.traversees.begin(), r.traversees.end(), [&](auto& y) { return std::find(q.g.begin(), q.g.end(), y.grain) != q.g.end(); });
    }
    if (arme_) eclairer(t, c, pleine, w->plombs);
    if (touche) touchants.insert(&a);
    if (!a["vers"]) return true;  // rien n'était visé, rien n'est manqué
    if (!touche) { if (!touchants.count(&a)) note(arme_ && dessus ? std::string("la balle est passée ") + (scal(p - o, d) > 0 && (o + d * scal(p - o, d))[1] > p[1] + .05f ? "au-dessus" : "à côté") : "la balle est passée à côté"); } else if (dessus && !atteint) note(arme_ ? "la balle a touché autre chose" : "la balle s'est arrêtée avant ce morceau");
    return true;
}
// Le long de sa glissière, au rythme d'une main : sa course en une demi-seconde ; lâchée, son ressort la ramène.
bool glisser(Simulation& s, int e, const Liaison& q, float v, float& part) {
    auto& E = s.exemplaires()[e]; const int a = E.premierGrain + q.a, b = E.premierGrain + q.b; part = 0; const float taille = E.echelle;
    if (s.corps(a) < 0 || s.corps(b) < 0) return false;
    if (s.corps(a) == s.corps(b)) return true;
    const Pose A = s.pose(a), B = s.pose(b); const V3 axe = unite(tourner(A, q.axe)), d = B.p + tourner(B, q.lieu * taille) - A.p - tourner(A, q.lieu * taille);
    const float bout = (q.max >= -q.min ? q.max : q.min) * E.echelle, x = scal(d, axe); part = x / bout;
    if (lon(d - axe * x) > .03f * std::max(1.f, E.echelle) || std::fabs(x) > 1.6f * std::fabs(bout) + .02f) return false;
    if (v != 0) {  // une main tient l'objet, l'autre tire : à elles deux elles ne le lancent pas
        const V3 dv = axe * (2 * bout * v / 1.6f - scal(s.vitesseTete(b) - s.vitesseTete(a), axe)); const float A_ = s.masse(s.corps(a)), B_ = s.masse(s.corps(b));
        s.elan({b}, dv * (A_ / (A_ + B_)), {}, false); s.elan({a}, dv * (-B_ / (A_ + B_)), {}, false);
    }
    return true;
}
bool I::mouvoir(int e, int k, float v, float& part) {
    auto& a = *s.exemplaires()[e].actif; auto& q = a.liaisons[a.ouvertures[k].liaisons[0]];
    if (q.genre != Genre::Suspension) return s.battre(e, k, v, part);
    s.allerA(s.tete()); return glisser(s, e, q, v, part);
}
// Deux mains sur la poignée : l'arme tourne à plat puis se lève, au plus d'un quart de tour par demi-seconde, et ralentit en arrivant.
bool I::pointer(Continu& c) {
    auto& E = s.exemplaires()[c.bouts]; const Affut f = affutDe(*E.actif); auto &z = E.actif->liaisons[f.azimut], &t = E.actif->liaisons[f.site];
    const int socle = E.premierGrain + z.a, fourche = E.premierGrain + z.b, arme = E.premierGrain + t.b;
    if (s.corps(socle) < 0 || s.corps(fourche) < 0 || s.corps(arme) < 0 || s.corps(fourche) == s.corps(socle) || s.corps(arme) == s.corps(fourche)) { note("l'arme ne tient plus sur son affût"); return true; }
    s.allerA(s.tete()); const Pose S = s.pose(socle), F = s.pose(fourche), A = s.pose(arme);
    auto angle = [](V3 axe, V3 de, V3 a) { de = de - axe * scal(de, axe); a = a - axe * scal(a, axe); return std::atan2(scal(croix(de, a), axe), scal(de, a)); };
    const V3 haut = unite(tourner(S, z.axe)), cote = unite(tourner(F, t.axe)), canon = tourner(A, f.canon), pivot = placer(A, t.lieu * E.echelle), but = c.p - pivot;
    const float ici = angle(haut, tourner(S, f.canon), tourner(F, f.canon)), leve = angle(cote, tourner(F, f.canon), canon);
    float vise = ici + angle(haut, tourner(F, f.canon), but); if (vise > z.max) vise -= 2 * float(M_PI); if (vise < z.min) vise += 2 * float(M_PI);
    // why: la hausse se compte une fois l'arme tournée, sinon elle se perd tant que la cible est de côté
    const float voulu = std::atan2(scal(but, haut), lon(but - haut * scal(but, haut))) - std::asin(std::clamp(scal(tourner(F, f.canon), haut), -1.f, 1.f)), sens = scal(croix(cote, tourner(F, f.canon)), haut) >= 0 ? 1.f : -1.f, hausse = std::clamp(voulu * sens, t.min, t.max);
    const float ez = std::clamp(vise, z.min, z.max) - ici, et = hausse - leve; const bool la = std::fabs(ez) < .012f && std::fabs(et) < .012f, trop = std::fabs(hausse - voulu * sens) > .03f;
    const V3 base = s.vitesseTete(socle), wz = haut * (la ? 0.f : std::clamp(6 * ez, -3.2f, 3.2f)), wt = cote * (la ? 0.f : std::clamp(6 * et, -1.5f, 1.5f)), pied = placer(S, z.lieu * E.echelle);
    auto mener = [&](int g, V3 w, V3 v) { s.elan({g}, base + v + croix(w, milieu(s.membres(s.corps(g))) - pied), w, true); };
    mener(fourche, wz, {}); mener(arme, wz + wt, croix(wt, pied - pivot));
    if ((la || c.fin - ecoule < .03) && !c.aFond) { c.aFond = true; if (trop) note(voulu * sens > hausse ? "l'arme ne se lève pas plus haut sur son affût" : "l'arme ne se baisse pas plus sur son affût"); }
    return la;
}
// Un poinçon, du dehors vers le dedans, au bas de la face qu'on voit : ce qui est au-dessus coule.
bool I::percer(const std::vector<int>& g, float taille) {
    const V3 vue = h.regard ? unite(h.regard().oeil - milieu(g)) : fond() * -1; std::map<std::pair<int, int>, std::vector<int>> par;
    for (int i : g) { auto& E = *s.exemplaires()[s.grains()[i].exemplaire].actif; for (size_t r = 0; r < E.reservoirs.size(); ++r) {
        auto& R = E.reservoirs[r]; const int p = s.grains()[i].piece; if (R.contenu < 0 ? r == 0 : p == R.contenu || std::find(R.toile.begin(), R.toile.end(), p) != R.toile.end()) par[{s.grains()[i].exemplaire, int(r)}].push_back(i); } }
    bool un = false; const V3 cote = unite(V3{vue[0], 0, vue[2]}, {0, 0, 1});
    for (auto& [_, l] : par) {
        V3 b, ha; boite(l, b, ha); float niveau = .28f; auto& E = s.exemplaires()[_.first]; auto& R = E.actif->reservoirs[_.second];
        if (R.contenu < 0) {  // un liquide : sous sa surface, là où est la cuve
            const Pose P = s.pose(E.premierGrain); b = {1e9f, 1e9f, 1e9f}; ha = b * -1; niveau = std::min(.28f, .5f * R.part);
            for (int i = 0; i < 8; ++i) { const V3 q = P.p + tourner(P, (R.centre + V3{i & 1 ? R.demi[0] : -R.demi[0], i & 2 ? R.demi[1] : -R.demi[1], i & 4 ? R.demi[2] : -R.demi[2]}) * E.echelle); for (int j = 0; j < 3; ++j) { b[j] = std::min(b[j], q[j]); ha[j] = std::max(ha[j], q[j]); } }
        }
        const V3 c = (b + ha) * .5f, u = croix(HAUT, cote);
        Projectile p = munitions()[2]; p.nom = "poinçon"; p.calibre = taille; p.expansion = 1; p.masse = .02f; p.vitesse = 120; p.longueur = .05f; p.ecrasement = p.eclatement = 1e12f; p.souffle = 0;
        for (float x : {0.f, -.22f, .22f}) { if (taille < .03f && x != 0) break;
            const V3 vise = c + u * (x * lon(ha - b)) - HAUT * ((.5f - niveau) * (ha[1] - b[1])), o = vise + cote * 2; float r;
            if (s.toucher(l, o, cote * -1, r) < 0) continue; un |= s.tirer(o + cote * (.03f - r), cote * -1, p).touche; }
    }
    return un;
}
namespace {
std::string minuscule(std::string s) { if (s.rfind("É", 0) == 0) return "é" + s.substr(2); if (s.rfind("Œ", 0) == 0) return "œ" + s.substr(2); if (!s.empty()) s[0] = char(std::tolower((unsigned char)s[0])); return s; }
std::string majuscule(std::string s) { if (s.rfind("é", 0) == 0) return "É" + s.substr(2); if (!s.empty()) s[0] = char(std::toupper((unsigned char)s[0])); return s; }
// Le genre se lit sur le premier mot ; les rares noms qui trompent sont ici.
bool feminin(const std::string& s) {
    std::string m = s.substr(0, s.find(' ')); static const std::set<std::string> M{"socle", "couvercle", "verre", "cadre", "cube", "arbre", "casque", "vase", "livre", "meuble",
        "butyle", "câble", "chanvre", "chrome", "cuivre", "feutre", "frêne", "hêtre", "jute", "plastique", "prisme", "sable", "tremble", "visage", "repère"}, F{"peau", "chair", "fleur"};
    return F.count(m) || (!M.count(m) && !m.empty() && m.back() == 'e');
}
std::string pluriel(const std::string& s) { size_t k = s.find(' '); std::string m = s.substr(0, k), r = k == std::string::npos ? "" : s.substr(k); const char c = m.back(); return m + (c == 's' || c == 'x' || c == 'z' ? "" : m.size() > 3 && m.compare(m.size() - 3, 3, "eau") == 0 ? "x" : "s") + r; }
bool plusieurs(const std::string& s) { const size_t k = s.find(' '); if (const auto m = s.substr(0, k); m == "bois" || m == "bas" || m == "Bois" || m == "Bas") return false; return s[(k == std::string::npos ? s.size() : k) - 1] == 's'; }  // « sacs de sable »
std::string le(const std::string& s) { return (plusieurs(s) ? "les " : (std::string("aeiouh").find(s[0]) != std::string::npos && s.rfind("hêtre", 0) != 0) || s.rfind("é", 0) == 0 || s.rfind("œ", 0) == 0 ? "l'" : feminin(s) ? "la " : "le ") + s; }
}  // namespace
// Pourquoi le briquet s'est éteint sans rien allumer : la matière touchée le dit, son nom sans sa mesure.
std::string motDuBriquet(const Simulation& s) {
    const auto& r = s.feu().refus(); if (r.t < 0) return ""; if (r.grain < 0 || r.grain >= int(s.grains().size())) return "Rien ne prend ici.";
    auto& g = s.grains()[r.grain]; std::string m = minuscule(s.exemplaires()[g.exemplaire].actif->matieres[g.matiere].nom);
    for (size_t k = 0; (k = m.find(" de ", k)) != std::string::npos; k += 4) if (k + 4 < m.size() && std::isdigit((unsigned char)m[k + 4])) { m.resize(k); break; }
    if (m.empty()) return "Rien ne prend ici.";
    const bool l = plusieurs(m); return majuscule(le(m)) + (r.combustible ? l ? " ne prennent pas." : " ne prend pas." : l ? " ne brûlent pas." : " ne brûle pas.");
}
// La ligne montrée après une demande. Ce qui se voit ne se dit pas : seulement ce qui n'a pas eu lieu, ou s'est passé hors de l'image.
std::string I::recit() const {
    std::vector<std::string> l; if (!manque.empty()) l.push_back(manque);
    for (auto& n : notes) l.push_back(n);
    std::map<int, Attente> par;
    for (auto& t : attentes) { auto [i, neuf] = par.try_emplace(t.ex, t); if (!neuf) { i->second.casse |= t.casse; i->second.bouge |= t.bouge; i->second.t = t.t; } }
    std::vector<int> tenu, reste, loin; int casser = 0, bouger = 0; bool pret = !court;
    const auto r = h.regard ? h.regard() : Regard{}; const V3 f = unite(r.cible - r.oeil);
    for (auto& [e, t] : par) {
        auto g = grains({e}, ""); casser += t.casse; bouger += t.bouge;
        if (g.empty() || abime(g)) continue;
        auto p = principal(g); if (lon(vitesse(p)) > .3f || (!s.auRepos() && s.tete() - t.t < 1)) { pret = false; continue; }  // au repos l'heure n'avance plus : ce qui s'est endormi avant une seconde n'en verrait jamais la fin
        const V3 c = milieu(p), d = c - r.oeil; const float fond = scal(d, f);
        if (t.casse) { if (masse(p) > .9 * masse(g) && !detaches(g)) tenu.push_back(e); } else if (t.bouge && lon(c - t.ou) < .03f) reste.push_back(e);
        if (lon(c - t.ou) > 1 && (fond <= 0 || std::fabs(scal(d, droite())) > .55f * fond || std::fabs(scal(d, croix(droite(), f))) > .35f * fond)) loin.push_back(e);
    }
    // « la pomme », « 2 pommes sur 6 », « 3 objets sur 7 »
    auto dire = [&](const std::vector<int>& q, int sur, const char* un, const char* plus, const char* aucun) {
        if (q.empty()) return;
        std::set<const Actif*> a; for (int e : q) a.insert(s.exemplaires()[e].actif); const std::string m = a.size() == 1 ? minuscule((*a.begin())->nom) : "objet";
        if (sur == 1) l.push_back(le(m) + " " + (plusieurs(m) ? plus : un)); else if (int(q.size()) == sur) l.push_back(aucun);
        else l.push_back(std::to_string(q.size()) + " " + (q.size() > 1 ? pluriel(m) : m) + " sur " + std::to_string(sur) + " " + (q.size() > 1 ? plus : un));
    };
    if (pret) {
        dire(tenu, casser, "a tenu", "ont tenu", "rien n'a cassé"); dire(reste, bouger, "n'a pas bougé", "n'ont pas bougé", "rien n'a bougé");
        if (loin.size() == 1) { auto& t = par.at(loin[0]); const double x = lon(milieu(principal(grains({loin[0]}, ""))) - t.ou); l.push_back(le(minuscule(s.exemplaires()[loin[0]].actif->nom)) + (plusieurs(s.exemplaires()[loin[0]].actif->nom) ? " sont à " : " est à ") + nb(std::round(x)) + " m, hors de l'image"); }
        else if (loin.size() > 1) { const Actif* m = s.exemplaires()[loin[0]].actif; const bool meme = std::all_of(loin.begin(), loin.end(), [&](int e) { return s.exemplaires()[e].actif == m; }); l.push_back(std::to_string(loin.size()) + " " + (meme ? pluriel(minuscule(m->nom)) : "objets") + " sont hors de l'image"); }
    }
    static const char* POURQUOI[] = {"", "", " : il a calé", " : plus de carburant", " : plus rien ne l'allume", " : il n'a plus d'air", " : il a serré, trop chaud", " : le contact est coupé"};
    if (notes.empty()) for (int e : tournait) if (EtatMachine m; size_t(e) < s.exemplaires().size() && !abime(grains({e}, "")) && s.machine(e, m) && !m.tourne) l.push_back(std::string("le moteur s'est arrêté") + POURQUOI[int(m.arret)]);
    std::string t; for (size_t k = 0; k < l.size() && k < 2; ++k) { t += (k ? " " : "") + majuscule(l[k]); if (t.back() != '.') t += "."; }
    return t;
}
// Un pas du script : ce qui agit dans la durée, puis les actes jusqu'à la prochaine attente. Rend faux quand tout est fini.
bool I::pas() {
    if (!court) return false;
    double dt = std::max(0., s.tete() - avant);
    ecoule += dt; avant = s.tete();
    if (dt > 0) forces(dt);
    if (ecoule > 60) { note("arrêté au bout d'une minute"); return court = false; }
    if (attend) {
        bool fini = ecoule >= jusqua - 1e-6;
        if ((*attend)["condition"] && valeur((*attend)["condition"]).vrai()) fini = true;
        if (attend->c->nom == "recharger") { const auto t = tous(); fini |= std::none_of(t.begin(), t.end(), [&](int e) { return enRecharge(s, e); }); }
        if (!fini) return true;
        attend = nullptr;
    }
    while (!pile.empty()) {
        auto& c = pile.back();
        if (c.k >= c.l->size()) { if (++c.tour < c.fois) { c.k = 0; continue; } pile.pop_back(); continue; }
        const Acte& a = (*c.l)[c.k++];
        if (++joues > 800) { note("arrêté après 800 actes"); return court = false; }
        if (a.c->faire) { for (auto& [k, n] : a.f) oublier(n); s.allerA(s.tete()); pose = 0; montrer(a); guetter(a); a.c->faire(*this, a); avant = s.tete(); if (pose > 0) { jusqua = ecoule + pose; attend = &a; return true; } continue; }
        auto& nom = a.c->nom;
        if (nom == "arreter") { for (auto& c : continus) finir(c); pile.clear(); continus.clear(); break; }
        if (nom == "attendre") { jusqua = ecoule + nombre(a, "duree"); attend = &a; return true; }
        if (nom == "attendre_que") { oublier(a["condition"]); jusqua = ecoule + nombre(a, "au_plus"); if (!valeur(a["condition"]).vrai()) { attend = &a; return true; } continue; }
        if (nom == "si") { oublier(a["condition"]); pile.push_back({valeur(a["condition"]).vrai() ? &a.dedans : &a.sinon, 0, 0, 1, false}); continue; }
        if (nom == "repeter") { int n = int(std::lround(nombre(a, "fois"))); if (n > 0) pile.push_back({&a.dedans, 0, 0, n, true}); continue; }
    }
    if (!continus.empty()) return true;
    return court = false;
}

// MARK: l'extérieur
Script::Script(Simulation& s, Hote& h) : in_(std::make_unique<Interne>(s, h)) {}
Script::~Script() { arreter(); }
bool Script::enCours() const { return in_->court; }
double Script::depuis() const { return in_->ecoule; }
std::string Script::recit() const { return in_->charge ? in_->recit() : ""; }
int Script::actes() const { return in_->agi; }
const std::vector<std::string>& Script::notes() const { return in_->notes; }
void Script::arreter() { if (in_->court) in_->s.aChaquePas(nullptr); for (auto& c : in_->continus) if (c.genre == Continu::Conduire && c.a->c->nom == "conduire") in_->s.conduire(c.bouts, {}); in_->court = false; in_->continus.clear(); in_->pile.clear(); in_->attend = nullptr; }

static void nommerObjets(I& x) {
    x.noms.clear(); x.designees.clear();
    for (size_t e = 0; e < x.s.exemplaires().size(); ++e) if (!x.s.exemplaires()[e].poids && !x.grains({int(e)}, "").empty()) x.noms["o" + std::to_string(e + 1)] = {int(e)};
    // why: tout a pu être effacé ; l'objet du début garde son nom pour qu'on puisse le remettre
    if (!x.s.exemplaires().empty()) x.noms["o1"] = {0};
}

std::string Script::charger(const Json& j) {
    auto& x = *in_;
    arreter();
    x.charge = false; x.reglages.clear(); x.programme.clear(); x.pile.clear(); x.bout.clear();
    nommerObjets(x);
    x.phrase = j["phrase"].texte(); x.manque = j["manque"].texte();
    Verif v{x};
    Portee p;
    for (auto& r : j["reglages"].l) {
        Curseur g{r["nom"].texte(), nommer(r["variable"].texte()), r["unite"].texte(), r["valeur"].n, r["mini"].n, r["maxi"].n};
        if (g.variable.empty() || g.variable.find('.') != std::string::npos || !std::isalpha((unsigned char)g.variable[0])) { v.faute("reglages", "« " + r["variable"].texte() + " » n'est pas un nom de variable"); continue; }
        for (auto& n : nommes()) if (g.variable == n.nom) v.faute("reglages", "« " + g.variable + " » veut déjà dire autre chose dans les formules : donne un autre nom à ce réglage, partout où il sert");
        if (g.mini > g.maxi) std::swap(g.mini, g.maxi);
        g.mini = std::min(g.mini, g.valeur); g.maxi = std::max(g.maxi, g.valeur);
        x.reglages.push_back(g); p.nombres.insert(g.variable);
    }
    for (auto& [n, l] : x.noms) for (int e : l) p.objets[n].insert(x.s.exemplaires()[e].actif);
    for (auto& o : x.h.objets) if (!o.poids) { p.objets[nommer(o.actif->id)].insert(o.actif); p.objets["tout"].insert(o.actif); }
    if (x.h.clicGrain >= 0) p.objets["clic"].insert(x.s.exemplaires()[x.s.grains()[x.h.clicGrain].exemplaire].actif);
    x.programme = v.liste(j["actes"], "actes", p, 1);
    if (v.fautes.empty() && x.programme.empty() && x.manque.empty()) v.faute("actes", "vide : écrire les actes, ou dire dans « manque » ce qui n'existe pas");
    std::string t;
    for (auto& f : v.fautes) t += f + "\n";
    x.charge = t.empty();
    return t;
}

void Script::jouer() {
    auto& x = *in_;
    if (!x.charge || x.programme.empty()) return;
    x.s.allerA(x.s.tete());
    x.pile = {{&x.programme, 0, 0, 1, false}};
    x.continus.clear(); x.attend = nullptr; x.dernier.clear(); x.notes.clear(); x.flamme = false; x.touchants.clear(); x.attentes.clear(); x.tournait.clear();
    x.ecoule = 0; x.avant = x.s.tete(); x.joues = x.tirage = x.agi = 0; x.court = true;
    x.clicGrain = x.h.clicGrain;
    if (x.clicGrain >= 0) x.clicLocal = x.h.clicPoint - x.s.positionTete(x.clicGrain);
    if (x.pas()) x.s.aChaquePas([&x] { return x.pas(); });
}

static bool deLumiere(const Json& a) { static const char* L[] = {"lumiere", "heure", "brume", "lampe", "phare", "deplacer_lampe", "eteindre"}; return std::any_of(std::begin(L), std::end(L), [&](auto n) { return a["fait"].t == n; }); }
bool Script::eclaire(const Json& j) { auto& l = j["actes"].l; return std::any_of(l.begin(), l.end(), deLumiere); }
bool Script::seulementVue(const Json& j) { auto& l = j["actes"].l; return !l.empty() && std::all_of(l.begin(), l.end(), [](auto& a) { return a["fait"].t == "ralenti" || a["fait"].t == "suivre" || deLumiere(a); }); }

// MARK: ce que lit le modèle
static std::string typeParam(const Param& p) {
    std::string s;
    if (p.g == G::Mot) { for (auto& m : p.mots) s += (s.empty() ? "" : " | ") + m; return s; }
    if (p.g == G::Nom) return "un nom simple";
    s = p.t == T::Nombre ? "nombre, de " + nb(p.mini) + " à " + nb(p.maxi) + (*p.unite ? std::string(" ") + p.unite : "") : p.t == T::Point ? "point ou direction" : p.t == T::Objets ? "objet" : "condition";
    return s;
}
Json Script::outil() const {
    auto chaine = [](std::string d) { Json j = Json::objet({{"type", "string"}}); if (!d.empty()) j.ajouter("description", d); return j; };
    auto objet = [](std::vector<std::pair<std::string, Json>> p) { Json r = Json::liste(); for (auto& x : p) r.l.push_back(Json(x.first)); return Json::objet({{"type", "object"}, {"properties", Json::objet(p)}, {"required", r}, {"additionalProperties", false}}); };
    Json suite = Json::objet({{"type", "array"}, {"items", Json::objet({{"$ref", "#/$defs/acte"}})}});
    Json l = Json::liste();
    for (auto& c : in_->capacites) {
        std::vector<std::pair<std::string, Json>> p{{"fait", Json::objet({{"type", "string"}, {"enum", Json::liste({Json(c.nom)})}})}};
        for (auto& q : c.params) {
            if (q.g == G::Mot) { Json m = Json::liste(); for (auto& w : q.mots) m.l.push_back(Json(w)); p.push_back({q.nom, Json::objet({{"type", "string"}, {"enum", m}})}); }
            else p.push_back({q.nom, chaine("")});
        }
        if (c.blocs == 1) p.push_back({"actes", suite});
        if (c.blocs == 2) { p.push_back({"alors", suite}); p.push_back({"sinon", suite}); }
        l.l.push_back(objet(p));
    }
    Json nombre = Json::objet({{"type", "number"}});
    Json reglage = objet({{"nom", chaine("mot affiché à côté du curseur : Hauteur, Force…")}, {"variable", chaine("mot simple utilisé dans les formules, qui n'y existe pas déjà : hauteur, force, vitesse, rayon ; jamais haut, bas, i, temps")}, {"valeur", nombre}, {"mini", nombre}, {"maxi", nombre}, {"unite", chaine("m, J, m/s, ou × pour un multiple")}});
    Json racine = objet({{"manque", chaine("vide si la demande est faisable ; sinon une phrase simple qui dit ce qui n'existe pas encore, et actes reste vide")},
        {"reglages", Json::objet({{"type", "array"}, {"items", reglage}, {"description", "une ou deux valeurs principales, utilisées dans les formules des actes"}})},
        {"actes", suite}});
    racine.ajouter("$defs", Json::objet({{"acte", Json::objet({{"anyOf", l}})}}));
    return Json::objet({{"type", "function"}, {"function", Json::objet({{"name", "jouer"}, {"strict", true}, {"description", "Joue un petit script dans la scène."}, {"parameters", racine}})}});
}

std::string Script::consigne() const {
    std::string s =
        "Tu transformes ce qu'une personne demande, en français parlé, en un petit script joué dans un bac à sable de physique vraie sur son Mac. Tu réponds toujours en appelant `jouer`, une seule fois.\n\n"
        "Unités : mètres, secondes, kilos, joules, m/s. Y est vers le haut, le sol est à 0. Les actes se jouent l'un après l'autre sans délai ; seuls attendre et attendre_que laissent passer le temps. La casse, les chocs et les chutes viennent de la physique : ne les imite pas.\n\n"
        "RÈGLES\n"
        "- Fais ce qui est demandé, tout, dans l'ordre dit, rien de plus. « tout » veut dire tous les objets présents, pas seulement le premier. Une demande vague (« fais un truc cool ») te laisse inventer une mise en scène courte et spectaculaire.\n"
        "- Ce qu'on t'a demandé de changer (gravité, lumière, vue) reste changé à la fin, sauf si on te dit de revenir.\n"
        "- Les phrases sont tapées vite : comprends malgré les fautes, l'argot et les mots manquants. « elle », « la », « ça », « ce truc » = clic si la personne a cliqué un objet, sinon le premier qui n'a pas disparu (o1 au début). « ça », « ce bout », « ce machin » après un clic = clic.piece, la pièce montrée et pas tout l'objet. À l'oral le « ne » saute : « plus de X », « pu de X », « y a plus X » veulent dire sans X, et non davantage ; le reste de la phrase tranche (ce qu'elle décrit arrive-t-il sans X, ou avec beaucoup de X ?).\n"
        "- Un objet déjà abîmé, déplacé ou incomplet, alors que la demande le suppose entier : commence par remettre. Une demande qui prolonge ce qu'on voit (« souffle sur les morceaux », « encore un coup », « fais revenir ») : ne remets pas.\n"
        "- « remets tout comme au début », « comme neuf », « comme avant », « répare-le » : remettre, seul ; l'objet d'ici reste. tout_a_zero le fait disparaître au profit d'une pomme : seulement pour « tout à zéro », « réinitialise », « repars de zéro ».\n"
        "- « pareil », « encore », « plus fort », « moins haut » : reprends le script précédent en entier, avec remettre en premier, et change la valeur nettement (au moins ×2, ou ÷2). S'il s'agissait déjà d'un prolongement sans remettre, prolonge encore.\n"
        "- Dose avec la solidité de l'objet, jamais au hasard : une explosion se règle seule (vise et force ; « grosse explosion » = force 2 à 3), « doucement » = 0.1 à 0.3 × coup_fend, « fort » ou « casse » = 1 à 1.5 × coup_brise, sol_brise ou chute_brise. Un objet dont chute_brise vaut 400 ne casse jamais en tombant, même de très haut (l'air le freine) : pour qu'il s'écrase, le soulever (lacher) puis aussitôt le pousser vers bas à 1.2 × sol_brise. Pour qu'une chose lancée contre une autre casse : vitesse = 1.2 × sol_brise. Beaucoup plus et tout part hors de vue : seulement si on te le demande. « De plus en plus fort » part bien en dessous : 0.3 × coup_fend.\n"
        "- Pour agir au bon moment : jeter puis attendre_que sommet(o1) ; lâcher puis attendre_que choc(o1). Après avoir jeté, une hauteur se guette aussi : hauteur(o1) > 1.\n"
        "- Vitesse à laquelle on regarde, acte ralenti. Trois cas :\n"
        "  demandée avec un geste (« explose la au ralenti », « en slow motion », « montre-la tomber trois fois moins vite », « lentement ») : ralenti est le tout premier acte (juste après remettre s'il y en a un), avant que quoi que ce soit bouge, et tu ne reviens jamais à 1 : l'app rend seule la vitesse d'avant quand tout s'est posé. Si la personne dit à partir de quel moment, attendre_que ce moment, puis ralenti.\n"
        "  demandée seule (« ralentis », « plus lent », « remets la vitesse normale », « tout au ralenti à partir de maintenant ») : un seul acte, ralenti, et rien d'autre ; ce qui bouge continue de bouger.\n"
        "  La vitesse de la demande précédente ne se reprend que si la phrase la rejoue ou la corrige sans nommer de geste (« refais-la », « plus haut »). Un geste nommé à nouveau est une nouvelle demande, à la vitesse normale : sans acte ralenti s'il n'en parle pas.\n"
        "  pas demandée : tu peux ralentir de toi-même juste avant un instant trop bref pour être vu (explosion, balle, casse), 0.1 à 0.3 s, puis ralenti à 1.\n"
        "  Valeurs : « ralenti » = 0.1, « très », « super ralenti » = 0.02, « deux fois moins vite » = 0.5, « 100 fois », « x100 » = 0.01, « à 10 % » = 0.1 ; « encore plus lent » = vitesse_montree ÷ 5. Revoir au ralenti ce qui vient d'être joué : le script précédent en entier, remettre puis ralenti d'abord.\n"
        "- Tomber, basculer, rouler, glisser, tourner, s'envoler, casser ne sont pas des gestes mais ce qui arrive à un corps, objet ou personnage : « il tombe », « il tourne » se font toujours, avec les forces du dehors (pousser renverse ce qui est debout ; ce qui est couché ou posé à plat ne peut que tomber de plus haut : lacher, d'un demi-mètre ; tourner), jamais « manque ».\n"
        "- Qui fait l'action ? Quand le sujet de la phrase est l'objet ou le personnage (« il… », « elle… », « le fusil… »), c'est à lui de la faire, avec ce que les actes lui permettent : une arme tire, un véhicule roule, un personnage prend une pose. Viser ou tirer les mains vides : il prend d'abord une arme en joue, celle de la scène, sinon le fusil d'assaut, puis il le fait. Ce qu'aucun acte ne lui permet" + std::string(" (") + (MARCHE<Simulation> ? "" : "marcher, ") + "courir, sauter, danser, " + (RECHARGE<Simulation> ? "" : "recharger, ") + "parler)" + " va dans « manque », avec la raison : un personnage ne sait pas encore le faire ; un objet n'a ni jambes ni bras et ne le fera jamais. pousser, jeter et tourner sont des forces venues du dehors : elles ne remplacent jamais un geste.\n"
        "- La seule chose qui change vraiment la réponse quand la demande suppose ce que la table n'a pas (son, couleur, fondre, manger, un personnage qui prend ou utilise autre chose qu'une arme, un objet absent de la liste, une autre matière…) : remplis « manque », laisse actes et reglages vides. N'imite jamais une chose par une autre. Mais ce qui se compose avec plusieurs actes est faisable : cherche d'abord. Ce qu'une main fait à un objet se fait dès qu'un acte le permet : ne juge jamais d'avance que la matière résistera, le monde montrera lui-même ce qui brûle, casse ou tient. Un bout de l'objet qui n'a pas de nom (le haut, un coin, une tranche) s'enlève en le coupant.\n"
        "- reglages : une ou deux valeurs que la personne aurait envie de changer. La variable doit servir dans une formule. Pour une force liée à la solidité, le réglage est un multiple : vitesse = \"force * coup_brise(o1)\", unite × ; pour exploser, force = \"force\".\n"
        "- camera.voit dit ce que l'image montre (mètres, autour de camera.regarde). La vue suit toute seule un seul objet, le dernier mis en mouvement, si camera.suit n'est pas null ; tout ce qui sort de l'image à part lui est perdu pour la personne. Tant qu'elle ne donne ni hauteur, ni distance, ni « loin », « haut », « fort », « à fond », reste dedans : un objet qui apparaît s'y trouve, un saut monte à 0.6 × voit.hauteur, ce qui roule ou glisse part à 1 × voit.largeur par seconde. Dès qu'elle en donne un, c'est lui qui compte.\n\n"
        "FORMULES\nTous les paramètres sont des textes contenant une formule : \"1.5\", \"2 * coup_brise(o1)\", \"dessus(o1) + vec(0, 0.1, 0)\". Opérations : + - * / % ^, comparaisons, et, ou, non. Un nombre s'écrit sans unité, avec un point. D'un point p, p.x, p.y et p.z donnent les trois nombres. Un texte vide prend la valeur habituelle quand il y en a une.\n"
        "Objets : o1, o2… (voir la scène), le nom donné à un objet apparu, un nom d'objet (tous ceux de ce genre), et leurs pièces : o1.trognon ; le début d'un nom suffit pour en prendre plusieurs : o1.pepin = tous les pépins. Un gros objet a trop de pièces pour les dire toutes : la scène donne ses parties, et un mot d'une pièce la trouve aussi (o1.clignotant, o1.pneu_avant_gauche).\nNoms :\n";
    for (auto& n : nommes()) s += std::string("- ") + n.nom + " : " + n.doc + "\n";
    s += "Fonctions (point = un lieu ou une direction ; un objet y vaut son centre) :\n";
    static const char* ARG[] = {"nombre", "point", "objet", "condition"};
    for (auto& f : fonctions()) {
        s += std::string("- ") + f.nom + "(";
        for (size_t i = 0; i < f.args.size(); ++i) s += std::string(i ? ", " : "") + ARG[int(f.args[i])];
        s += std::string(") → ") + ARG[int(f.rend)] + (*f.doc ? std::string(" : ") + f.doc : "") + "\n";
    }
    s += "\nACTES\n";
    for (auto& c : in_->capacites) {
        s += "- " + c.nom + (c.doc.empty() ? "" : " : " + c.doc) + "\n";
        for (auto& p : c.params) s += std::string("    ") + p.nom + " (" + typeParam(p) + (p.defaut.empty() ? "" : " ; habituel " + p.defaut) + ")" + (*p.doc ? std::string(" : ") + p.doc : "") + "\n";
        if (c.blocs == 1) s += "    actes : la liste à répéter\n";
        if (c.blocs == 2) s += "    alors, sinon : des listes d'actes\n";
    }
    return s;
}

Json Script::scene() const {
    auto& x = *in_;
    auto v = [&](V3 p) { return Json::liste({Json(arrondi(scal(p, x.droite()))), Json(arrondi(p[1])), Json(arrondi(scal(p, x.fond())))}); };
    nommerObjets(x);
    Json l = Json::liste();
    for (size_t e = 0; e < x.s.exemplaires().size(); ++e) {
        auto& E = x.s.exemplaires()[e];
        auto g = x.grains({int(e)}, "");
        if (g.empty() && e) continue;
        Json o = Json::objet({{"nom", E.poids ? std::string("un poids") : "o" + std::to_string(e + 1)}, {"objet", nommer(E.actif->id)}, {"depart", E.scene}});
        if (g.empty()) { o.ajouter("etat", "disparu"); l.l.push_back(o); continue; }
        auto p = x.principal(g); V3 b, h; x.boite(p, b, h);
        auto bouts = x.parEnsemble(g);
        double total = 0; for (auto& m : E.actif->morceaux) total += m.masse * E.echelle * E.echelle * E.echelle;
        double reste = x.masse(g) / total;
        o.ajouter("etat", x.abime(g) ? "cassé en " + std::to_string(bouts.size()) + " bouts" : x.detaches(g) ? "presque entier, " + x.partis(g) : reste > .999 ? "entier" : "entier, il lui manque des pièces");
        o.ajouter("centre", v(x.milieu(p))).ajouter("taille", Json::liste({Json(arrondi(h[0] - b[0])), Json(arrondi(h[1] - b[1])), Json(arrondi(h[2] - b[2]))})).ajouter("grammes", arrondi(x.masse(g) * 1000)).ajouter("vitesse", arrondi(lon(x.vitesse(p))));
        if (bouts.size() > 1) o.ajouter("plus_gros_bout_grammes", arrondi(x.masse(p) * 1000));
        if (EtatMachine m; E.actif->machine.presente && x.s.machine(int(e), m)) o.ajouter("vehicule", Json::objet({{"moteur", m.tourne ? "tourne" : "arrêté"}, {"cap", v(x.cap(g))}, {"avance_a", arrondi(m.vitesse)}}));
        auto pointe = [&](const std::vector<int>& w) { I::Canon c; return x.canonDe(w, c) ? v(c.d) : Json(); };
        if (auto* w = arme(nommer(E.actif->id))) { o.ajouter("arme", Json::objet({{"munition", w->plombs == 9 ? "chevrotine" : w->plombs ? w->balle : "roquette"}, {"canon_vers", pointe(g)}})); for (size_t k = 0; k < x.s.exemplaires().size(); ++k) if (x.s.exemplaires()[k].posture && x.tient(int(k)) == int(e)) o.ajouter("dans_les_mains_de", "o" + std::to_string(k + 1)); }
        if (personnage(*E.actif)) { const int w = x.tient(int(e)); o.ajouter("personnage", Json::objet({{"pose", E.posture ? nommer(E.posture->nom) : "debout"}, {"tient", w < 0 ? Json("rien") : Json("o" + std::to_string(w + 1))}})); }
        Json ps = Json::liste();
        const auto gros = parties(*E.actif);
        for (auto& q : gros) {
            std::vector<int> w; std::set<int> dedans(q.pieces.begin(), q.pieces.end()); double neuf = 0;
            for (int i : g) if (dedans.count(x.s.grains()[i].piece)) w.push_back(i);
            for (auto& k : E.actif->morceaux) if (dedans.count(k.piece)) neuf += k.masse * E.echelle * E.echelle * E.echelle;
            if (w.empty()) { ps.l.push_back(Json(q.nom + " (disparu)")); continue; }
            Json r = Json::objet({{"nom", q.nom}, {"centre", v(x.milieu(w))}, {"kilos", arrondi(x.masse(w))}});
            if (x.masse(w) < .7 * neuf) r.ajouter("etat", "il en manque");
            for (auto& k : x.s.roues()) if (k.exemplaire == int(e) && k.crevee && q.pieces.size() < BEAUCOUP && dedans.count(k.piece)) r.ajouter("etat", "crevée");
            // Sur un véhicule d'un bloc, battre le séparerait même à vitesse nulle.
            if (auto l = ouvrants(*E.actif, q.pieces); !x.s.dUnBloc(int(e)) && q.pieces.size() <= BEAUCOUP && !l.empty() && (l.size() == 1 || q.nom == "capot")) { float part = 0; r.ajouter("etat", !x.mouvoir(int(e), l[0], 0, part) ? "arrachée" : part > .1f ? "ouverte" : "fermée"); }
            ps.l.push_back(r);
        }
        if (gros.empty()) for (auto& q : E.actif->pieces) {
            auto w = x.grains({int(e)}, nommer(q.id));
            ps.l.push_back(w.empty() ? Json(nommer(q.id) + " (disparu)") : Json::objet({{"nom", nommer(q.id)}, {"centre", v(x.milieu(w))}, {"grammes", arrondi(x.masse(w) * 1000)}}));
        }
        o.ajouter(gros.empty() ? "pieces" : "parties", ps);
        if (!E.poids) { Val q = Val::objets(g); auto n = [&](int a, int d) { return Json(arrondi(x.solidite(q, a, d))); };
            o.ajouter("solidite", Json::objet({{"explosion_fend", n(0, 0)}, {"explosion_brise", n(0, 1)}, {"coup_fend", n(1, 0)}, {"coup_brise", n(1, 1)}, {"chute_fend", n(3, 0)}, {"chute_brise", n(3, 1)}, {"sol_fend", n(2, 0)}, {"sol_brise", n(2, 1)}})); }
        l.l.push_back(o);
    }
    Json s = Json::objet({{"axes", "droite, haut, fond, vus de la caméra"}, {"objets", l}, {"gravite", arrondi(x.s.gravite())}, {"vitesse_montree", arrondi(x.h.vitesse)}});
    auto r = x.h.regard();
    s.ajouter("camera", Json::objet({{"oeil", v(r.oeil)}, {"regarde", v(r.cible)}, {"distance", arrondi(lon(r.oeil - r.cible))}, {"voit", Json::objet({{"largeur", arrondi(lon(r.oeil - r.cible))}, {"hauteur", arrondi(.63 * lon(r.oeil - r.cible))}})}, {"suit", x.h.suivi >= 0 ? Json("o" + std::to_string(x.h.suivi + 1)) : Json()}}));
    if (x.h.lumiere.lire) {
        auto L = x.h.lumiere.lire(); Json k = Json::liste();
        for (auto& e : L.lampes) { Json o = Json::objet({{"numero", e.n}, {"genre", e.phare ? "phare" : "lampe"}, {"ou", v(e.p)}}); o.ajouter(e.phare ? "candelas" : "lumens", arrondi(e.phare ? e.candelas : e.candelas * 4 * M_PI)); k.l.push_back(o); }
        s.ajouter("lumiere", Json::objet({{"heure", L.heure < 0 ? Json("éclairage de studio, en plein jour") : Json(arrondi(L.heure))}, {"brume", arrondi(L.brume)}, {"lampes", k}}));
    }
    if (x.h.clicGrain >= 0 && x.s.corps(x.h.clicGrain) >= 0) {
        auto& g = x.s.grains()[x.h.clicGrain];
        s.ajouter("clic", Json::objet({{"objet", "o" + std::to_string(g.exemplaire + 1)}, {"piece", nommer(x.s.exemplaires()[g.exemplaire].actif->pieces[g.piece].id)}, {"point", v(x.h.clicPoint)}, {"comment", x.h.clique ? "cliqué par la personne" : "au milieu de l'image, rien n'a été cliqué"}}));
    } else s.ajouter("clic", Json());
    if (x.s.absents()) s.ajouter("a_disparu", x.s.absents() > 0 ? "des morceaux effacés peuvent revenir" : "");
    return s;
}

std::string Script::bilan() const {
    auto& x = *in_;
    std::string s;
    for (size_t e = 0; e < x.s.exemplaires().size(); ++e) {
        if (x.s.exemplaires()[e].poids) continue;
        auto g = x.grains({int(e)}, "");
        s += (s.empty() ? "" : " ; ") + std::string("o") + std::to_string(e + 1) + " ";
        if (g.empty()) { s += "disparu"; continue; }
        auto b = x.parEnsemble(g);
        s += x.abime(g) ? "cassé en " + std::to_string(b.size()) + " bouts, le plus gros " + nb(arrondi(x.masse(x.principal(g)) * 1000)) + " g" : x.detaches(g) ? "presque entier, " + x.partis(g) : "entier";
        V3 c = x.milieu(x.principal(g));
        s += ", à " + nb(arrondi(std::hypot(c[0], c[2]))) + " m du départ";
        if (e > 6) { s += " ; …"; break; }
    }
    for (auto& n : x.notes) s += " ; " + n;
    return s;
}

// Le corps de la demande au modèle. Ce qui ne change pas vient d'abord : le service le garde en mémoire et le compte cinquante fois moins cher.
Json Script::demande(const std::string& phrase, const std::vector<Echange>& avant, const Json* refuse, const std::string& fautes) const {
    auto message = [](const char* r, std::string t) { return Json::objet({{"role", r}, {"content", std::move(t)}}); };
    std::string t;
    if (!avant.empty()) {
        t = "Ce qui vient d'être joué, du plus ancien au plus récent :\n";
        for (auto& e : avant) t += "« " + e.phrase + " » → " + e.script.ecrire() + "\nRésultat : " + e.bilan + "\n";
        t += "\n";
    }
    t += "La scène à l'instant : " + scene().ecrire() + "\n\nLa demande : « " + phrase + " »";
    if (refuse) t += "\n\nTa première réponse : " + refuse->ecrire() + "\nElle ne peut pas être jouée :\n" + fautes + "Corrige-la et renvoie le script entier.";
    return Json::objet({{"messages", Json::liste({message("system", consigne()), message("user", t)})}, {"tools", Json::liste({outil()})}, {"tool_choice", "required"}, {"temperature", 0}, {"thinking", Json::objet({{"type", "disabled"}})}});
}

}  // namespace sm
