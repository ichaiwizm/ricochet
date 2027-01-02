#pragma once
// Liquides, vapeurs, feu, fumée et souffle. Rien de l'image ici : ce fichier dit où sont les choses, à l'heure demandée.
// Tout avance à pas fixe à la tête du temps et s'enregistre ; tout se relit à une heure passée.
#include "Noyau.hpp"
#include "Meche.hpp"
#include "Brulis.hpp"
#include <algorithm>
#include <cmath>
#include <functional>

namespace sm {

// Ce qui coule et ce qui brûle. Valeurs et sources dans Feu.cpp.
struct Liquide {
    const char* id;
    float densite, viscosite, tension;       // kg/m3, m2/s, N/m
    float molaire, vapeur20, latente;        // kg/mol, pression de vapeur à 20 °C (Pa), J/kg
    float bas, haut;                         // limites où la vapeur s'enflamme, part du volume ; 0 : ne brûle pas
    float combustion, regression, kbeta;     // J/kg, kg/m2/s d'une grande flaque, 1/m
    float suie, rayonne, capacite;           // kg de suie par kg brûlé, part de la chaleur rayonnée, J/kg/K
    float spontanee;                         // K, s'enflamme seul
    float pressionVapeur(float T) const;     // Pa
    float eclair() const;                    // K : en dessous, pas assez de vapeur pour prendre
};
const Liquide& liquide(const std::string& id);

// Ce que le feu demande au monde solide. La simulation le remplit ; Feu ne connaît pas le moteur de chocs.
struct Solide {
    virtual ~Solide() = default;
    virtual bool grain(int g, Pose& repos, V3& centre, V3& vitesse, int& corps) const = 0;  // faux si absent ; à la tête du temps
    virtual float rayon(V3 o, V3 d, float portee, int saufExemplaire) const = 0;            // distance, ou -1
    virtual void eclater(int exemplaire, V3 p, float energie, bool soudure) = 0;            // de l'intérieur ; par la soudure si c'est la pression
    virtual bool souffler(const struct Souffle&, double t0, double t1, float& donne) = 0;  // l'onde passe de front(t0) à front(t1) ; donne : J qu'elle a cédés ; faux s'il lui reste à faire : à rappeler tel quel
    virtual void peser(int exemplaire, float kilos, V3 centre) = 0;                         // le liquide qu'il contient encore, et où il est dans l'objet
    virtual void pousser(int exemplaire, V3 elan, V3 p) = 0;                               // N.s que le liquide rend aux parois
    virtual void semer(int grain, float pas, std::vector<V3>&) const = 0;                    // des points réguliers dans sa matière, au repos
    virtual float kilos(int grain) const = 0;
    // Le corps qui porte son liquide, liquide compris : `haut`, la hauteur de son centre un demi-pas (`dt`) plus tôt, celle qui va avec sa vitesse ; mouvement en J ; t, son heure ; poids, ce que son liquide lui a donné en pesant de côté, J.
    struct Cuve { Pose pose; V3 centre{}, v{}, w{}; float masse = 0; double mouvement = 0, haut = 0, dt = 0, t = 0, poids = 0; };
    virtual bool cuve(int exemplaire, Cuve&) const = 0;
    virtual V3 tourne(int exemplaire, V3 couple) const = 0;                                  // ce qu'il prend de rotation, rad/s par N.m.s
    virtual float freiner(int exemplaire, double J) = 0;  // lui ôte cette énergie de mouvement ; rend la part de vitesse gardée
    virtual void alleger(int grain, float kilos) = 0;                                       // ce que ce morceau a perdu
    virtual void raboter(int grain, V3 n, float d) = 0;                                      // ce sable est parti : au repos, tout ce qui passe n.p = d ; n nul, tout le morceau. Fait après ce pas, puis `Feu::rabote`
    virtual void affaisser(const std::vector<int>& toile, V3 p, V3 n, float rayon, float creux, float epais) = 0;  // cette toile n'est plus portée ici : au repos, elle descend vers n de `creux` en p, de moins en moins jusqu'à `rayon` autour et `epais` dessous. Fait après ce pas
    virtual void dechirer(int grain, V3 n, float d) = 0;                                    // une étoffe mangée d'un bord à l'autre se sépare selon ce plan de son repère au repos
    virtual void ronger(int grain, float reste) = 0;                                        // ce qu'il reste de sa solidité, 0 à 1
};

struct Souffle {
    V3 p; double t0; float energie;
    int dedans = -1;                     // l'exemplaire qui l'a contenue, déjà ouvert
    float rayons[48]; float heures[48];  // l'onde : où elle est, quand
    float donne = 0;                     // J déjà passés à ce qu'elle a poussé
    float front(double t) const;         // m
    float surpression(float r) const;    // Pa
    float poussee(float r, float largeur) const;  // Pa.s reçus de face par une chose de cette largeur
};
Souffle souffle(V3 p, double t, float energie);

struct Lampe { V3 p; float rayon, watts; V3 couleur; bool meche = false; };   // watts rayonnés
struct Volute {                                          // un paquet de gaz chaud, de suie ou de poussière
    V3 p, v; float r, feu, chaud, suie, poussiere, age, coeur; uint32_t id; bool souffle = false; float sombre = 0; bool solide = false, vapeur = false, tuyau = false;  // tuyau : passé par un foyer fermé, il sort serré au bout de son conduit ; vapeur : l'eau qui part d'un objet arrosé ; souffle : né d'une explosion, pas d'un foyer ; sombre : la couleur de sa fumée, 0 claire (bois, toile), 1 noire (pneu, essence) ; solide : sorti d'un objet qui brûle, sa flamme est dans `foyers` ; feu : W/m3 qui brûlent ; chaud : K ; suie, poussière : kg/m3 ; coeur : part du rayon où il reste à brûler
};
// Une flamme tenue par des objets qui brûlent : au pied de ce qu'elle brûle, de la taille de la chaleur qui en sort. Les flaques n'en font pas : elles se lisent dans les volutes.
struct FoyerFeu { V3 p{}, n{}; float large = 0, monte = 0, haut = 0, watts = 0, sombre = 0; V3 couche{}; uint32_t id = 0; float part = 1, abri = 0, pousse = 1; bool souffle = false, clos = false; V3 pan{};  // abri : mètres au-dessus de son pied où l'air est arrêté par l'objet, elle s'y tient droite ; part : ce que la borne lui laisse de ses langues
    float taille() const { return std::min(std::max(haut / .85f, .05f), 1.9f * large + .25f + .35f * monte); }  // d'une langue : une grande paroi en porte beaucoup, étagées, jamais une seule géante
    int langues() const { float L = taille(); return std::max(1, int(part * std::floor(std::min(9.f, std::max(2.f, std::min(large, 1.3f * L) / L * 14 * (1 + .9f * monte / L) + .5f))))); }
};  // m : demi-largeur, hauteur de paroi qui brûle, hauteur de flamme ; n : vers où regarde la paroi, court s'il n'y en a pas ; couche : mètres de côté par mètre de haut ; pan : perpendiculaire au mur que dessine ce qui brûle, d'autant plus long que c'est plat, sans dire de quel côté, et en y l'épaisseur de ce mur (m) ; clos : dans un foyer fermé, elle n'en sort pas
constexpr int FOYERS_SOLIDES = 18, LANGUES_SOLIDES = 54;  // au plus, pour toute la scène
constexpr int SABLE = 9;  // `Filet::liquide` du sable : son rang parmi les liquides de Feu.cpp
struct Filet { V3 a, b; float ra, rb; float feu; int liquide; bool tas = false; float age = 0, ageB = 0, heure = 0; bool crete = false; };    // un bout de jet ou une goutte ; sable : depuis quand il tombe en a et en b, et quand il est sorti en a (age négatif : ce que lève son arrivée au sol) ; crete : la crête qui joint deux tas, de sa hauteur en a à celle en b ; tas : un cône posé au sol, de a à sa pointe b, large de ra
struct Braise { V3 a, b; float r, chaud; int sorte; };               // étincelle (0), débris de terre (1)
struct Flaque {                                                     // le sol vu d'en haut, cases de `pas` mètres
    static constexpr int N = 160; static constexpr float pas = .05f;
    V3 coin{}; double t = 0;
    int x0 = 0, y0 = 0, l = 0, h = 0;            // la partie utile
    std::vector<uint8_t> cases;                  // par case utile : épaisseur (1/40 mm), feu, roussi, liquide
};
struct EtatReservoir { const Liquide* liquide; float litres, pression, temperature, vapeur, air; bool ouvert, eclate; };  // Pa au-dessus de l'air, K, parts du volume

class Feu {
public:
    explicit Feu(Solide&);
    ~Feu();
    static constexpr double PAS = 1.0 / 120.0;

    void vider();
    void reservoir(int exemplaire, const std::vector<Grain>&, const Reservoir&, float echelle);
    void matiere(int grain, const Grain&, const Matiere&, const std::vector<V3>* coque = nullptr, float echelle = 1, bool tient = false);   // chaque grain, à son arrivée ; sans coque, il tient sa forme de son parent ; tient : un vêtement ou une mèche, que le feu ne met pas en lambeaux
    void conduit(int exemplaire, const std::vector<Grain>&, const Actif&, const Conduit&, float echelle);
    void meche(int exemplaire, int premierGrain, const Actif&, const Foyer&, float echelle);
    void sol(bool herbe) { herbe_ = herbe; }
    void pleuvoir(float herbe, float reste);         // voir Brulis
    void terre(std::function<float(float, float)>);  // le relief d'un lieu, pour l'herbe qui brûle ; nul : le plan
    void gravite(float g) { g_ = g; }
    std::function<V3(V3, double)> vent;                      // nul : air calme

    // À la tête du temps
    void verser(V3 lieu, V3 jet, float kilos, const char* liquide);
    void fumer(V3 p, V3 jet, float rayon, float kilos);      // une bouffée de fumée claire, tiède
    void etincelle(V3 p);                                    // assez chaude pour allumer, si le mélange s'y prête
    bool regler(int exemplaire, float radians);              // la molette d'une lampe
    void flamme(V3 p, double duree = 0, int grain = -1);     // une flamme de briquet tenue là, contre ce morceau s'il est dit : la durée dite, ou jusqu'à la prise
    static constexpr double BRIQUET = 10;                    // s, ce que le briquet attend avant de renoncer
    struct Refus { double t = -1; int grain = -1; bool combustible = false; };  // la dernière flamme de briquet éteinte sans que rien ait pris : quand, contre quoi (-1 : aucun objet)
    const Refus& refus() const; int briquets() const;        // briquets : les flammes encore tenues
    float corde(int exemplaire, V3 o, V3 d, float a, float b, float& densite) const;  // mètres de liquide traversés entre a et b
    void percer(int exemplaire, V3 pRepos, float rayon);     // un trou dans une paroi
    void trouer(int grain, V3 a, V3 b, float rayon);         // un trou dans la toile d'un sac, d'un bout à l'autre du passage, au repos
    void denuder(const std::vector<int>& toiles);            // ces morceaux viennent d'être ôtés : ce qui était de la toile ne retient plus son sable
    void fendre(int grain, V3 oeil, V3 d0, V3 b0, float t0, float t1, float loin, float large);  // la toile fendue par la lame, dans le plan (d0, b0), entre deux angles et jusqu'à cette distance ; large : m
    void rabote(int avant, int parti, int reste);            // ce morceau de sable est devenu ces deux-là, le premier n'est plus ; -1 : rien
    void impact(V3 p, V3 d, const Matiere&, const Projectile&);       // étincelles d'une balle ; sa poussière est dans Eclats.cpp
    void coupBelier(int exemplaire, V3 p, float energie);    // la balle freinée par le liquide le chasse contre les parois
    void exploser(V3 p, float energie, int dedans);          // onde, boule de gaz, terre soulevée
    bool avancer(double tete);                               // faux s'il dort : ses ondes ne passent pas non plus
    bool souffler(double tete, bool attendre = false);       // puis les ondes, jusqu'à cette heure ; faux s'il leur reste à faire : à rappeler avec la même. attendre : pas tout de suite
    struct Cout { double tout = 0, pire = 0, solides = 0, pireSolides = 0; long pas = 0; int part = 0, parts = 0; };  // ms : le feu entier par pas de feu, et la part de ce qui brûle sur les objets
    Cout cout();                                             // depuis la dernière fois qu'on l'a demandé
    bool actif() const;                                      // il reste quelque chose qui bouge
    float fumee(V3 p) const;                                 // kg/m3 de suie
    float flux(V3 p) const;                                  // W/m2 reçus du feu
    EtatReservoir etat(int exemplaire) const;
    float puissance() const;                                 // W dégagés
    float hauteurFlamme() const;                             // m, là où la flamme est présente la moitié du temps
    double ballottement(int exemplaire) const;               // J que le liquide a de plus que s'il suivait sa cuve d'un bloc, au centre de l'objet
    V3 surface(int exemplaire) const;  // la normale du liquide dans sa cuve : droite au repos, penchée quand il ballotte
    double sableAuSol() const; double sableEnVol() const;    // kg
    int enVol() const;                                       // gouttes, sable compris
    float surfaceFlaque() const; float litresAuSol() const; float surfaceEnFeu() const;
    float vapeurs(V3 p) const;                               // part du volume, près du sol

    // À l'heure affichée
    void bouffees(double t, std::vector<Volute>&) const;
    void brumes(double t, std::vector<Volute>&) const;
    void filets(double t, std::vector<Filet>&) const;
    void eclats(double t, std::vector<Braise>&) const;
    void lampes(double t, std::vector<Lampe>&) const;        // 8 au plus
    void foyers(double t, std::vector<FoyerFeu>&) const;     // FOYERS_SOLIDES au plus
    const Flaque* flaque(double t) const;
    const Meches& meches() const;
    const Brulis& brulis() const;                            // où ça brûle, case par case
    float roussi(int grain, double t) const;                 // 0 à 1
    float braise(int grain, double t) const;                 // 0 à 1 : il rougeoie
    // Les deux d'un coup pour tous les grains à cette heure, 0 à 255 ; nuls si rien n'a brûlé. Vaut jusqu'au prochain pas.
    struct Suie { const std::vector<uint8_t>*roussi = nullptr, *braise = nullptr; float lire(const std::vector<uint8_t>* l, size_t g) const { return l && g < l->size() ? (*l)[g] / 255.f : 0; } };
    Suie suie(double t) const;
    bool tole(int grain) const;                              // il ne brûle pas : il se couvre de suie au lieu de se consumer
    static V3 pencher(V3 v, float large, float watts, float prise = 1) {    // ce qu'un vent couche une flamme : mètres de côté par mètre de haut ; loi de l'AGA, 1974 : U / (g m D / rho)^(1/3) ; prise : une flamme tenue par une paroi se couche moins que celle d'une flaque (estimation)
        v[1] = 0; const float U = std::sqrt(v[0] * v[0] + v[2] * v[2]); if (U < .05f) return {}; const float D = std::max(2 * large, .05f), m = watts / 20e6f / (3.14159f * D * D / 4), u = U / std::cbrt(std::max(9.81f * m * D / 1.2f, 1e-4f));
        const float k = std::max(std::min(prise * std::sqrt(std::max(0.f, u - 1)), 1.8f + 1.4f * (1 - prise)), std::min(U * .25f, .35f)) / U; return {v[0] * k, 0, v[2] * k};  // un souffle léger la penche déjà un peu
    }
    bool ondeEnRoute() const;                               // une onde court encore vers les objets
    const std::vector<Souffle>& souffles() const;            // chacun se lit une fois, puis `front`
    size_t octets() const;

private:
    struct Interne;
    std::unique_ptr<Interne> in_;
    bool herbe_ = false; float g_ = 9.81f;
    void souffler_(V3 p, float energie, int dedans);
    bool f_sol() const;
    bool vivant_() const;
    friend struct Interne;
};

}  // namespace sm
