#pragma once
// Le moteur caché de Mecanique.hpp : rattache les liaisons aux grains, pas aux corps, que chaque casse refait.
#include "Noyau.hpp"
#include "Mains.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <shared_mutex>
#include <utility>

namespace sm {
struct Equilibre;
constexpr float LISSAGE = .004f;           // s ; un pas de choc isolé donne une force que du vrai métal, qui plie un peu, ne verrait pas
constexpr float BOULON = .010f;            // m, à moins de cette distance de son axe, une balle touche un boulon, une soudure ou un pêne
constexpr float CEDE_M = .002f;            // m, ce qu'un axe d'acier s'étire avant de lâcher ; donne l'énergie de sa rupture (estimation)
struct Monde {
    JPH::PhysicsSystem& monde;
    std::vector<int>& corpsDe;
    std::vector<JPH::BodyID>& corps;
    std::vector<std::vector<int>>& membres;
    std::vector<Grain>& grains;
    std::vector<Exemplaire>& exemplaires;
    std::function<void(int grain, JPH::Vec3 dir, float& bas, float& haut)> etendue;  // dans son repère au repos
};

class Mecanique {
public:
    explicit Mecanique(Monde m) : m_(std::move(m)) {}
    void vider();
    void ajouter(int exemplaire);
    bool arracher(int ex, int segment) { bool r = false; for (auto& l : liaisons_) if (l.ex == ex && l.l.muscle > 0 && !l.rompu && m_.grains[l.b].morceau == segment) { l.rompu = r = true; delier(l); } return r; }
    void muscles(int ex, auto f) const { for (auto& l : liaisons_) if (l.ex == ex && l.l.muscle > 0 && !l.rompu) f(l.a, l.b); }  // deux grains qu'une articulation du corps tient encore
    void detacher(JPH::BodyID);              // ce corps va disparaître
    void detacher(const std::vector<char>& dedans);  // par grain : tout ce qui relie le dedans au dehors cède, sans bruit de rupture forcée
    struct Bruitage { bool casse; double t; int a, b; JPH::Vec3 lieu; float energie, vitesse = 0, masse = 0; };
    std::vector<Bruitage> prendreBruits() { return std::exchange(bruits_, {}); }
    void articuler();                        // les corps ont changé : chaque liaison qui tient encore retrouve les siens
    void suivre(int grain, int premier, JPH::Vec3 n, float d);  // un grain vient d'être tranché
    int tenu(int ex) const;  // l'objet que ce personnage a en main, -1 sinon
    bool serre(int main) const { return std::any_of(prises_.begin(), prises_.end(), [&](auto& p) { return p.main == main; }); }  // cette main tient encore
    bool portee(const std::vector<int>& corps) const;  // une main de personnage, ou sa ceinture, tient un de ces corps
    bool sousLesDoigts(const JPH::Body&, const JPH::Body&) const;
    bool traversent(const JPH::Body&, const JPH::Body&) const;
    float calage(const JPH::Body&, JPH::SubShapeID, const JPH::Body&, JPH::SubShapeID, float enfoncement) const;
    Mains mains;                             // la forme des doigts
    void doigts(double t);                   // la choisit d'après ce que chaque main fait
    float etale(const JPH::Body&, JPH::SubShapeID, const JPH::Body&, JPH::SubShapeID, float enfoncement) const;  // de combien les doigts d'une main à plat laissent passer
    int allegee = 0;                        // ce que la foule coûte trop (`Simulation::serrer`), de 0 à 3
    bool epave = false;                     // un véhicule de l'épisode, rendu vrai par un coup, bouge encore
    int finesse(double dt) const;            // choc sur une articulation, en fractions de pas
    void avant(double dt);                   // forces, avant le pas
    void apres(double dt, double t);         // ce qui a trop forcé cède
    void relever(float dt);                 // juste avant que Jolt avance : les vitesses que ses liaisons lisent (`Allure.hpp`)
    void peser(bool fini);                   // juste avant puis juste après que Jolt a avancé : ce que les muscles donnent
    double travail = 0;                      // J : ce qu'ils ont donné depuis le début, moins ce qu'ils ont retenu
    bool tientLAir(int grain) const;         // pneu, jante ou valve d'une roue montée : percé, elle se vide
    void percer(int grain, float energie, JPH::Vec3 entree, JPH::Vec3 sortie, bool ressort, float rayon, double t);  // repère au repos
    void pendre(int porteur, int objet, JPH::Vec3 lieu);  // un étui à une ceinture ; le lieu, dans le repère de l'objet au repos
    void desarmer(int grain, float energie);  // une balle dans un bras : sa main s'ouvre
    void blesser(int grain, float energie);  // une balle dans une jambe : elle ne porte plus
    void encaisser(const std::vector<JPH::Vec3>& choc, const std::vector<float>& recu);  // m/s perdus et J reçus, par grain
    void enregistrer(double t);
    void oublier(double t);
    bool tombe() const;                      // un corps dont les muscles ont lâché bouge encore
    bool repos() const;
    void reserves(double dt, const std::function<void(int a, int b, double J)>&) const;  // ce que chaque ressort a en réserve entre ses deux corps, lu au milieu du dernier pas comme les vitesses
    bool vide() const { return liaisons_.empty(); }
    int groupe(int corps) const { return size_t(corps) < groupe_.size() ? groupe_[corps] : corps; }  // le même pour tous ceux qui sont articulés ensemble
    bool force(int exemplaire) const;        // un muscle y travaille
    float debout(const std::vector<int>& corps) const;  // kg : ceux qui se tiennent sur leurs jambes parmi ces corps
    void donne(double dt, const std::function<void(int corps, double J)>&) const;  // ce qu'un moteur, son démarreur et la direction ont donné pendant ce pas, à chaque corps qu'ils font tourner
    void portes(const std::function<void(int qui, int quoi)>&) const;  // ce que quelqu'un porte, à la main ou pendu à sa ceinture : le corps qui tient, le corps tenu
    std::vector<int> ensemble(int corps) const;  // tous les corps articulés avec celui-ci, lui compris
    std::vector<int> aLacher(int corps) const;  // comprend le contenu libre d'une poche encore portée
    int porteur(int grain) const;                // un corps présent auquel ce grain est lié, ou -1
    JPH::Vec3 axe(int grain) const;              // de la charnière qui le tient, au repos
    JPH::Vec3 bras(int grain) const;             // de cette charnière à son centre
    void pousser(int exemplaire, const Liaison&, float vitesse);  // un battant part dans le sens où ses butées le laissent aller
    bool battre(int exemplaire, const Liaison&, float vitesse, float& part, bool envers = false);  // la main le mène à cette allure, rad/s ; part : 0 fermé, 1 à fond ; envers : fermé, il est au bout de sa course
    void caler(int exemplaire, const Liaison&, bool tient);
    // Les loquets (Loquets.cpp). Une ouverture se dit par son rang.
    void liberer(int exemplaire, int ouverture, const std::function<bool(int, int)>& tient);  // la main tire ses pênes ; tient : le verrou du départ, entre ces deux morceaux, est encore entier
    bool pris(int exemplaire, int ouverture) const;    // un pêne y est dans sa gâche
    bool loquet(int exemplaire, int ouverture) const;  // il en a un, entier
    void main(int corps) { main_ = corps; }                   // ce que la main tient pendant ce pas, ou -1
    // Le seul mouvement que ce corps garde sur ce qui le porte : tourner autour de `axe` en `lieu`, ou glisser le long.
    struct Voie { JPH::Vec3 lieu, axe; bool tourne, libre, ouvre; float ici, bas, haut, frotte; };  // frotte : ce qui la freine, N.m ou N ; libre : sans butée ; ouvre : la fiche en fait une ouverture ; sinon une anse, un volant
    float pression(JPH::BodyID id) const;  // N, ce que retient la bride d'où pend cette pièce
    bool voie(JPH::BodyID, Voie&) const;
    void roues(std::vector<Roue>&) const;
    bool gond(int exemplaire, const std::string& id, Gond&) const;
    std::vector<int> abrites(const std::function<float(int)>& gros) const;  // par corps : celui du véhicule qui le porte et l'abrite du vent, son plus gros ; -1, aucun
    bool roule(JPH::BodyID) const;               // une roue tenue par son moyeu : sa résistance est déjà comptée

    bool articule(JPH::BodyID id) const { return std::any_of(liaisons_.begin(), liaisons_.end(), [&](auto& l) { return !l.ca.IsInvalid() && (l.ca == id || l.cb == id); }); }  // une liaison le tient ou s'y tient
    void chaque(auto f) const { for (auto& l : liaisons_) if (!l.rompu && retient(l.l.genre)) f(l.l, l.a, l.b); }  // deux grains et l'articulation qui les tient, au repos
    using Portes = std::vector<std::pair<JPH::BodyID, JPH::BodyID>>;  // le porté, puis son porteur
    void portes(Portes& l) const { l.clear(); for (auto& x : liaisons_) if (!x.cb.IsInvalid()) l.push_back({x.cb, x.ca}); std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.first < b.first; }); }  // tous ceux que `tient` dirait portés
    static const JPH::BodyID* porteur(const Portes& l, JPH::BodyID id) { auto k = std::lower_bound(l.begin(), l.end(), id, [](auto& a, JPH::BodyID b) { return a.first < b; }); return k != l.end() && k->first == id ? &k->second : nullptr; }
    bool tient(JPH::BodyID id) const { return std::any_of(liaisons_.begin(), liaisons_.end(), [&](auto& l) { return l.cb == id; }); }  // porté par une liaison

    // Mener.inc : ces exemplaires vont où on les mène ; aucun muscle, aucune prise n'y travaille.
    std::vector<char> menes;
    bool mene(int ex) const { return size_t(ex) < menes.size() && menes[ex]; }
    void mener(int ex, bool oui);
    // Rouler.inc
    bool entier(int ex) const;  bool tourne(int ex) const;                           // aucune de ses liaisons n'a cédé
    int caisse(int ex) const;                            // le morceau qui porte son moteur, -1
    void essieux(int ex, const std::function<void(int roue, JPH::Vec3 axe, float rayon, bool dirige)>&) const;
    void bloc(int ex, float masse, float plat = 0);      // plat : la part de ses pneus à plat ; il va d'un bloc, et pèse cela ; 0 : plus maintenant
    float roulerBloc(int ex, float vitesse, float dt, float& volant);
    void entrainer(int ex, float vitesse, const std::vector<JPH::BodyID>& roues);
    void crisper(int ex, int segment, JPH::Quat vers, float part);
    void reprendre(int ex, int arme, bool mou);          // il a de nouveau ses muscles ; mou : il s'abandonne
    void desserrer(int ex);
    void pendus(int ex, const std::function<void(int de, int quoi)>&) const;  // ce que sa ceinture porte, par grains
    int manche(int ex) const;                            // le morceau de l'arme que ses mains serrent, -1
    void abandonner(int ex);

    // Souffle.cpp : qui est endormi debout, et de quoi le décaler d'un rien.
    bool aller(int ex, V3 ou, float vite);  // m/s ; faux s'il en est empêché
    const char* empechement(int ex, V3 ou, float vite);
    void reculer(int canon, JPH::Vec3 bouche, JPH::Vec3 elan);           // N.s : le coup vient de partir
    bool arcBouter(int canon, JPH::Vec3 force, float duree);             // N, s : il s'attend à une rafale
    Simulation::Marche marche(int ex) const;
    void halte(int ex);
    bool tranquille(int ex) const;
    void debouts(const std::function<void(int)>&);
    bool suspendre(int ex, std::array<V3, 8>& pivots, V3& devant, std::vector<char>& part) const;  // chevilles et hanches, lombes, thorax, épaules, cou

    struct Trou { int grain; bool eau; JPH::Vec3 lieu, sens; float aire, debit = 0, vitesse = 0; bool vapeur = false; };
    struct Machine {
        FicheMachine f;
        EtatMachine e;
        Commande ordre;
        bool contact = false, affaisse = false;
        float embraye = 0, demarreur = 0, passe = 0, depuis = 9, tours = 0, ligne = -9, raide = 0, tubulure = 0, melange = 0;  // tubulure, melange : richesse de ce que le moteur aspire, puis de ce qu'il a dans ses cylindres ; ligne : rad, le cap que tient le conducteur volant droit ; -9, aucun ; raide : s, depuis quand la pente demande l'autre gamme
        float pont() const { return f.pont * (e.courte ? f.courte : 1); }  // ce qui sépare la sortie de boîte des roues
        float masse = 0, pousse = 0, plat = 0;  // mené d'un bloc (Rouler.inc) : kg, tout compris, et ce que son moteur pousse, N ; 0 : ses roues le portent
        double vu = 0;  // s, la dernière fois qu'il a tourné
        std::array<std::vector<int>, ORGANES> grains;
        std::vector<Trou> trous;
        std::vector<size_t> roues;
        int palier = -1, reduction = -1; float demultiplie = 1;  // la direction : liaisons de l'arbre du volant dans son boîtier et des dents qu'il y mène ; tours du volant pour un tour des roues
        std::array<char, ORGANES> arrache{};
        JPH::Vec3 secousse = JPH::Vec3::sZero(); float pire = 0;  // m/s : l'élan que le conducteur vient de perdre, coup sur coup ; et ce que ce choc lui a déjà coûté
        std::array<float, ORGANES> etat{};  // ce qu'il reste de l'organe lui-même, attaché ou non
    };
    std::vector<Machine>& machines() { return machines_; }
    Machine* de(int exemplaire);
    struct Image { double t; std::vector<EtatMachine> etats; std::vector<std::pair<int, Trou>> fuites; };
    const Image* image(double t) const;

    // Gestes.cpp : prendre une arme qu'on lui tend. `tendreVers` se redit à chaque pas ; `gestes` avance ce qui est commencé.
    void tendreVers(int ex, int arme, const Posture* tenue);
    bool prendreArme(int ex, int arme, const Posture* tenue);
    bool enTrainDePrendre(int ex, int arme) const;
    bool ouLaVeutIl(int ex, int arme, JPH::Mat44& ou, float& part) const;  // la main qui la donne l'y amène
    void laisser(int ex);
    bool porteSeul(int ex) const { return charge(ex).masse > 0; }  // ses mains portent ce qu'elles tiennent : une arme, pas un volant
    void gestes(float dt);
    int cartouche(int arme, const std::string& id) const;  // au combien il la met en rechargeant ; -1 : elle n'en est pas
    bool rechargeable(int ex, int arme) const;  // ce qu'il faut y est, l'arme dans sa main droite, un chargeur plein à la ceinture
    bool recharger(int ex, int arme);           // Recharger.inc ; les verrous du départ sont déjà lâchés
    bool recharge(int ex) const;
    int morceauTenu(int quoi, const Poignee&, float echelle) const;  // le morceau de l'objet que cette prise serre, -1 s'il n'y est plus

private:
    struct Vive {
        Liaison l;
        float donne = 0;                // J : ce que le moteur vient de donner à cette roue
        int ex, a, b;
        bool rompu = false, souple = false;  // souple : l'une de ses deux pièces est de cuir ou de toile
        JPH::Vec3 tire = JPH::Vec3::sZero();  // N, ce que cette bride retient, étalé par son étirement
        JPH::Ref<JPH::TwoBodyConstraint> c;
        JPH::BodyID ca, cb;
        JPH::Vec3 tour = JPH::Vec3::sZero(); JPH::Quat axes = JPH::Quat::sIdentity();  // `peser` : sa rotation et ses axes au début du pas
        float doute = 0; bool vue = false, sorti = false; JPH::Vec3 va, vb;  // s qu'il lui reste à passer à sa place depuis un choc ; où en étaient ses deux moitiés au pas d'avant, m/s ; `sorti` : un ressort étiré hors de sa course
        float effort = 0, dehors = 0, cote = 0, angle = 0, w = 0, cale = 0;  // cale : N·m, ce que tient sa béquille ; dehors : s passées hors de sa place ; cote : N, ce qui appuie une glissière de côté
        int pivot[3] = {-1, -1, -1};  // les liaisons qui portent ses roues dentées ; pour un différentiel, le porte-satellites en dernier
        JPH::Ref<JPH::TwoBodyConstraint> came; int guide = -1;  // Came : ce qui borne son angle selon celui de la liaison `guide`
        int jumelle = -1;             // Differentiel : l'autre demi-arbre
        JPH::BodyID cc;               // et son corps
        JPH::Quat tenue = JPH::Quat::sIdentity(), seul = tenue;  // Tenue.cpp : ce qu'un muscle ajoute à la posture, avec l'arme puis sans
        bool mou = false;             // une balle a coupé ce qui le tendait
        float dent = 0;               // et l'angle de la première au bout duquel elles se retrouvent dent pour dent
        JPH::Vec3 decale = JPH::Vec3::sZero();  // un chargeur de rechange a pris la place de l'autre : de combien il en est loin dans la fiche
        JPH::Quat vire = JPH::Quat::sIdentity();  // et de combien elle y est tournée : ses axes, vus de b
        float rentre = 0;             // N : ce qui la mène à sa place, sans la main
        bool cran = false;            // une glissière prise par son cran, au bout où elle est fermée
        JPH::Vec3 chez() const { return JPH::Vec3(l.lieu[0], l.lieu[1], l.lieu[2])+decale; }  // `lieu`, vu de b
    };
    struct Bouts { JPH::RVec3 pa, pb; JPH::Vec3 axe; float f, vit; };  // les deux bouts d'un ressort, son sens, sa force sans l'amorti, et à quelle allure il se comprime
    Bouts bouts(const Vive&) const;
    // Clos : le verrou du départ tient encore, battant et bâti ne font qu'un. Tire : la main garde le pêne rentré.
    enum class Pene { Clos, Libre, Tire, Pris };
    enum class Appui { Aucun, Passe, Bute, Tient };
    struct Verrou {
        Loquet l;
        int ex, a, b;
        std::vector<int> ouvertures;  // celles qu'il ferme : le dessus d'un capot est tenu par la joue qui pend à son bord
        Pene etat = Pene::Libre;
        Appui appui = Appui::Aucun;
        bool rompu = false, lie = false, tenu = false, vu = false;  // lie : un lien de la fiche double ce loquet ; tenu : la main y est ; vu : jugé à ce pas
        JPH::Ref<JPH::TwoBodyConstraint> c;
        JPH::BodyID ca, cb;
        JPH::Vec3 avant = JPH::Vec3::sZero();  // le pêne vu de la gâche au début du pas : x, ce qu'il a dépassé ; y et z, de côté
        float vite = 0, effort = 0, mene = 0;  // m/s vers la gâche ; N ; s pendant lesquelles un geste referme encore le battant
    };
    std::vector<Verrou> loquets_;
    int main_ = -1;
    void poserLoquets(int exemplaire);
    void reprendreLoquets();
    void lacherLoquet(Verrou&);
    void percerLoquets(int grain, float energie, JPH::Vec3 entree, JPH::Vec3 sortie, double t);
    void appuyer(Verrou&, Appui);
    JPH::Vec3 penetre(const Verrou&, float* vite = nullptr) const;
    bool enFace(const Verrou&, JPH::Vec3) const;
    void prendre(Verrou&, double t);
    void loquetsAvant(float h);
    void loquetsApres(float h, double t);
    Monde m_;
    std::vector<Vive> liaisons_;
    size_t oublie_ = 0;  // la dernière liaison qui a oublié son effort
    struct Maintien {
        int ex, racine;
        bool tient = true;
        JPH::Ref<JPH::GroupFilterTable> contacts;
        std::shared_ptr<Equilibre> equilibre;
        int monture = -1; float loin = 0;  // ce qui l'emporte : un morceau du véhicule qu'il a pris en main, et à quelle distance de lui
        JPH::Quat assis = JPH::Quat::sIdentity();  // son bassin, vu de ce morceau, quand il l'a pris
    };
    std::vector<Maintien> muscles_;
    Maintien* tireur(int canon);
    struct Saisie {
        int main, objet;
        JPH::Vec3 paume, manche;
        JPH::Quat orientation;
        float force, course;
        JPH::Vec3 axe;         // du manche, vu de la main ; nul s'il n'est pas donné
        JPH::Vec3 centre, tour;  // du cercle tenu, dans son repère ; `tour` nul sinon
        JPH::Ref<JPH::TwoBodyConstraint> c;
        int age = 0;           // en pas
        float large = .018f;   // m, demi-largeur de ce qui le retient de tourner
        bool leger = false;    // la main libre qui recharge : ce qu'elle a pris n'est pas l'arme qu'il porte
        bool cale = false;     // pas une main : une crosse serrée sous son bras, qui y pivote, le temps de recharger
        bool jante = false, barre = false;    // le volant d'une machine : la main le suit et se reprend
        float file = 0;        // rad, ce que la jante a filé dans cette main depuis qu'elle l'a prise ; de là partaient `manche0`, `orientation0`
        JPH::Vec3 manche0 = JPH::Vec3::sZero(); JPH::Quat orientation0 = JPH::Quat::sIdentity();
    };
    std::vector<Saisie> prises_;
    struct Ouverte { int main, objet; JPH::Vec3 paume, manche; int age = 0; };
    std::vector<Ouverte> ouvertes_;  // les mains qui viennent de lâcher : leurs doigts s'écartent devant ce qui en sort
    void ouvrir(Saisie&);
    void filer(Saisie&);
    void suivreJante(Saisie&);
    bool volant(const Machine&, float& angle, float* tourne = nullptr) const;  // rad depuis les roues droites, plusieurs tours compris, autour de l'axe du palier ; faux : la direction est rompue
    static float place(int cote, float angle);  // où se tient cette main quand le volant a tourné d'autant, rad depuis sa place
    JPH::Vec3 emporte(const Maintien&) const;
    const JPH::Body* monture(const Maintien&) const;
    // De combien l'enveloppe d'un corps entrait dans ce qu'il tient quand il l'a pris.
    mutable std::map<std::array<uint32_t, 4>, float> calages_;
    mutable std::shared_mutex verrouCalages_;
    struct Paume { JPH::BodyID id; float sens = 1, fond = 0, large = 0; bool ouverte = false; int cran = 0; bool operator<(const Paume& o) const { return id < o.id; } };
    std::vector<Paume> plates_;  // les mains qui se sont mises à plat, triées
    mutable std::map<std::array<uint32_t, 4>, float> etales_;
    int posee(const JPH::Body&, int ex, int cote, int etait) const;
    Mains::Geste epouser(const JPH::Body& main, const JPH::Body& objet, const Doigts&, int cote, float echelle) const;
    void aplatir(int grain, int cote, bool plat);
    std::vector<JPH::BodyID> pendus_;  // clé, pince, gourde : ce qui pend par une articulation à un personnage, relu à chaque pas et trié
    void saisir(int ex);
    bool prendre(int qui, int quoi);
    void serrer();
    void ouvrirLesMains(JPH::BodyID corps = {});
    void musculature(int ex);
    void rotule(Vive&, JPH::Body&, JPH::Body&);
    void equilibre(float dt);
    void preparerEquilibre(Maintien&);
    struct Porteur { JPH::Vec3 allure = JPH::Vec3::sZero(); float lacet = 0; bool la = false; };
    Porteur porteur(const JPH::Body&, JPH::Vec3 depuis, float loin) const;  // ce qui porte ce corps : un véhicule l'emmène, le sol non
    bool equilibrer(Maintien&, float dt);    // Equilibre.cpp ; faux s'il n'est pas debout ou ne se tient plus
    bool contreMachine(int ex) const;        // une machine touche ou frôle ce corps
    static JPH::SixDOFConstraint& pivot(Vive&);
    // Tenue.cpp : ce que portent les muscles au-dessus des hanches
    struct Charge { float masse = 0; JPH::Vec3 centre = JPH::Vec3::sZero(), vitesse = centre; };
    Charge charge(int ex) const;
    JPH::Quat cible(const Vive&) const;
    void viser(Vive&);
    void porter(int ex);
    void alleger(int main);
    // Gestes.cpp
    struct Geste;
    std::vector<std::shared_ptr<Geste>> gestes_;
    Geste* geste(int ex);
    bool brasEnGeste(int ex, JPH::BodyID corps) const;  // ce membre va vers une arme, la ramène ou retombe
    void conduit(int ex);                               // ses bras suivront le volant qu'il tient
    bool tournerLeVolant(Geste&);
    Geste* commencerGeste(int ex, int arme, const Posture* tenue);
    float atteindre(Geste&, int cote, JPH::Vec3 epaule, JPH::Vec3 paume, JPH::Vec3 vers, JPH::Quat main, int essais) const;
    float mainsVers(Geste&, JPH::Vec3 ecart, int essais) const;
    void brasDe(Geste&, const Posture&) const;
    void refermer(Geste&, float dt);
    struct Recharge;
    bool changer(Geste&, float dt);  // un pas de la recharge ; faux quand elle est finie
    Vive* coulisse(int ex, const char* id);
    const Vive* coulisse(int ex, const char* id) const { return const_cast<Mecanique*>(this)->coulisse(ex, id); }
    bool enRecharge(const JPH::Body&, const JPH::Body&) const;
    JPH::Vec3 ecartDePlace(const Geste&, float plafond) const;
    void passes(double dt); bool allege_ = false;
    bool contacts(int ex, int c);
    std::vector<Machine> machines_;
    std::vector<uint32_t> releve_;  // laissé par le dernier `articuler`
    void releve(std::vector<uint32_t>&) const;
    std::vector<int> groupe_;  // par corps : à quel ensemble articulé il appartient
    JPH::Ref<JPH::GroupFilterTable> filtre_ = new JPH::GroupFilterTable(1);
    std::vector<Image> images_;
    std::vector<Bruitage> bruits_;
    double heure_ = 0;  // du dernier pas
    void ecouter(Vive&, double t);
    float deboite(const Vive&, float dt) const;

    JPH::Body* corps(int grain) const;
    void lier(Vive&);
    void delier(Vive&);
    void caler();
    void conduire(Machine&, float dt);
    void tourner(Machine&, float dt);
    void couler(Machine&, float dt);
    bool relie(const Machine&, Organe) const;
    bool a(const Machine& m, Organe o) const { return !m.grains[int(o)].empty(); }
};
}  // namespace sm
