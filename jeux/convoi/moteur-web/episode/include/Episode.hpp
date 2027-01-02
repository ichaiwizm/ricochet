#pragma once
// L'épisode : une scène à jouer posée sur le bac à sable. Ici, aucun dessin ni fenêtre ; tout se joue et s'essaie sans écran.
// Le lieu, les corps et les véhicules sont vus à travers trois interfaces : chacun s'écrit et s'essaie sans attendre les autres.
#include "Noyau.hpp"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace ep {
using sm::V3;

// Le lieu. La route et tout ce qui roule ou marche restent sur le sol plat (y = 0) ; le relief est autour.
struct Abri { V3 p; V3 dos; float haut; bool vehicule = false; };  // où se tenir, d'où il protège (unitaire, vers la menace), sa hauteur en m
struct Lieu {
    virtual ~Lieu() = default;
    virtual float hauteur(float x, float z) const = 0;       // m
    virtual float herbe(float, float) const { return 0; }    // m, la hauteur de l'herbe à cet endroit : de quoi s'y cacher
    virtual bool voit(V3 a, V3 b) const = 0;                 // rien du décor entre les deux ; les objets de la scène se lisent dans Simulation
    virtual const std::vector<V3>& route() const = 0;        // du point d'arrivée des véhicules à celui où ils s'échappent
    virtual const std::vector<Abri>& abris() const = 0;
    virtual V3 poste() const = 0;                            // l'œil du joueur, allongé
    // Le joueur à pied. Le décor seul : véhicules et corps se lisent dans Simulation. Rien n'est gardé d'un appel à l'autre.
    virtual float appui(V3 p) const { return hauteur(p[0], p[2]); }  // où ses pieds se posent sous p, dessus de rocher ou de mur compris ; pas plus haut que p + MARCHE
    // Ses pieds déplacés de d, m (d[1] ne compte qu'en l'air) : il glisse le long de ce qui est solide, monte seul une marche, refuse le trop raide et les bords. En l'air la chute est à qui l'appelle ; il est posé quand p[1] <= appui(p) + .01.
    virtual V3 marcher(V3 pieds, V3 d, float haut = 1.8f, float rayon = .3f, bool enLAir = false) const { (void)haut, (void)rayon; const float x = pieds[0] + d[0], z = pieds[2] + d[2], h = hauteur(x, z); return {x, enLAir ? std::max(h, pieds[1] + d[1]) : h, z}; }
    virtual bool place(V3 pieds, float haut, float rayon) const { (void)pieds, (void)haut, (void)rayon; return true; }  // un corps de cette taille y tient sans rien toucher
    // Ce qu'un niveau demande au lieu. `endroit` : un point où un homme tient debout, tiré par `hasard` (0 à 1), dans ce que dit ce mot ; faux : ce lieu n'en a pas.
    virtual bool dedans(V3 p) const { (void)p; return true; }                                   // on peut y jouer
    virtual V3 bas() const { return {-200, 0, -200}; } virtual V3 haut() const { return {200, 100, 200}; }  // la boîte où tirer un point au hasard
    virtual bool endroit(const std::string& mot, float hasard, V3& ou) const { (void)mot, (void)hasard, (void)ou; return false; }
    static constexpr float MARCHE = .45f, PENTE = 1.0355f;  // m qu'il monte d'un pas ; la montée la plus raide, 46 degrés
};

// Le corps d'un soldat, arme en main.
enum class Tenue { Debout, Accroupi, Couche };
enum class Humeur { Combat, Calme, Recherche };           // l'arme prête ; basse, le regard qui va et vient ; crosse à l'épaule, canon bas, il fouille des yeux
enum class Etat { ABord, Descend, Arret, Marche, Court, Tombe, Mort };
struct Corps {
    virtual ~Corps() = default;
    virtual void aller(int qui, V3 ou, bool court) = 0;
    virtual void arreter(int qui) = 0;
    virtual void tenue(int qui, Tenue) = 0;
    virtual void regarder(int qui, V3 ou) = 0;               // la tête et le buste
    virtual void viser(int qui, V3 ou) = 0;                  // l'arme à l'épaule
    virtual bool pretATirer(int qui) const = 0;              // l'arme est sur ce qu'il vise
    virtual void tirer(int qui, float ecart) = 0;            // une vraie balle, de son canon ; écart en milliradians
    virtual void descendre(int qui) = 0;                     // du véhicule, par son côté
    virtual Etat etat(int qui) const = 0;
    virtual V3 position(int qui) const = 0;                  // ses pieds
    virtual V3 yeux(int qui) const = 0;
    virtual V3 regard(int qui) const = 0;
    // Ce qui suit a une réponse par défaut : qui n'en a pas besoin ne l'écrit pas.
    virtual void avancer(double) {}                          // à chaque pas fixe, avant ceux qui pensent
    virtual void humeur(int, Humeur) {}                      // sa manière de se tenir et de regarder tant qu'il ne vise pas
    virtual bool grimpe() const { return false; }            // il sait marcher sur le relief ; sinon il reste où la terre est à y = 0
    virtual int blessures(int) const { return 0; }           // les balles qu'il a encaissées sans tomber
    virtual int exemplaire(int) const { return -1; }         // son rang dans Simulation : de quoi compter touches et têtes
    virtual bool touche(const sm::Tir&, int& /*qui*/, bool& /*tete*/) const { return false; }  // pour un corps qui n'est pas dans Simulation
};

// Un véhicule du convoi.
struct Vehicule {
    virtual ~Vehicule() = default;
    virtual void rouler(float vitesse) = 0;                  // m/s, le long de la route
    virtual void fuir() = 0;
    virtual void stopper() = 0;
    virtual float avancee() const = 0;                       // m parcourus sur la route
    virtual bool roule() const = 0;
    virtual bool peutRouler() const = 0;                     // faux : moteur, pneus ou conducteur perdus
    virtual bool cale() const { return false; }              // un homme au volant, mais il n'ira pas plus loin : route barrée, moteur ou pneus perdus
    virtual bool barre() const { return false; }             // il a renoncé devant ce qui barre la route, et rien d'autre ne l'empêche de rouler ; faux dès que le moteur, les pneus ou le conducteur sont perdus, ou qu'il brûle
    virtual V3 position() const = 0;
    virtual V3 devant() const { return {1, 0, 0}; }          // unitaire, à plat
    virtual float vitesse() const { return 0; }              // m/s
    virtual float longueur() const { return 7; }             // m, derrière `position`
    virtual void avancer(double) {}                          // à chaque pas fixe
    virtual int exemplaire() const { return -1; }
    virtual void conducteur(bool) {}                         // faux : plus personne au volant
    virtual bool brule() const { return false; }
    virtual void abris(std::vector<Abri>&) const {}          // derrière lui, s'il est arrêté
    virtual bool cache(V3, V3) const { return false; }       // sa caisse est entre ces deux points
};

// Le joueur tel qu'il est à cet instant.
struct Presence {
    V3 pieds{}, oeil{};                                      // m ; pieds : au sol, sous lui ; couché, sous sa poitrine
    V3 bas{};                                                // l'autre bout de l'axe où une balle le touche : debout, près des pieds ; couché, ses reins, derrière lui
    V3 vitesse{};                                            // m/s
    Tenue tenue = Tenue::Couche;
    V3 regard{};                                             // unitaire, où il regarde ; nul : vers la route
};

// Ce qui prévient l'oreille du joueur : d'où vient ce qui le menace. `t` : l'heure de la simulation ; `rang` ne fait que croître, d'une partie à l'autre aussi : les nouveaux sont ceux qui le dépassent.
struct Appel {
    enum Quoi : uint8_t { Cri, Sifflet, Chute, Bip, Coup, Precision, Roquette } quoi;  // un homme crie ; un sifflet lance la vague ; un projectile tombe là dans `dure` s ; une mine cachée est tout près ; un coup de feu de la foule, selon l'arme : il part de `p` vers `vers`
    double t; V3 p, vers{}; float dure = 0; uint32_t graine = 1; uint64_t rang = 0;
};

// Ce que l'écran montre du joueur et de la mission.
enum class Phase { Avant, EnCours, Gagne, Perdu };
struct Tableau {
    Phase phase = Phase::Avant;
    float vie = 1, souffle = 1;                              // 0 à 1
    int balles = 5, reserve = 20;
    int ennemis = 0, vehicules = 0;                          // encore en état
    float alerte = 0;                                        // 0 : personne ne se doute ; 1 : ils savent où il est
    struct Coup { V3 depuis; double quand; bool touche; float pres = 8; int qui = -1; float degats = 0; };  // pres : m, à quelle distance de lui elle est passée ; qui : le même nombre pour le même tireur, -1 : une explosion ; degats : part de sa vie
    struct Annonce { V3 ou{}; double quand = -99; int nombre = 0; } vague;  // la dernière vague annoncée : de ce côté, à cette heure de la simulation ; elle est là deux secondes et demie après
    std::vector<Coup> recus;                                 // les balles arrivées près du joueur
    uint64_t arrivees = 0;                                   // combien il y en a eu en tout : les nouvelles sont les dernières de la liste
    double duree = 0; int tirs = 0, touches = 0, tetes = 0; float plusLoin = 0;
    std::string fin;                                         // pourquoi c'est fini, en une phrase
    int segments = 4, soins = 0; float soin = 0;             // la vie en segments : celui qui est entamé remonte seul ; de quoi se soigner, et où il en est, 0 à 1
    struct Guet { V3 ou; float jauge; bool vu; };            // ses yeux ; 0 à 1, de combien il l'a repéré ; vu : il l'a vu et ne le lâche plus
    std::vector<Guet> guets;                                 // ceux qui sont en train de le repérer
    // Ce que l'écran signale au moment même. portes : ses balles dans un ennemi en vie ; tues : ceux qui sont morts de sa main, une fois chacun. Un mort ne compte plus dans rien.
    int portes = 0, portesTete = 0, tues = 0;
    struct Attaque { int qui; V3 ou; }; std::vector<Attaque> attaquants;  // ceux qui viennent de tirer sur lui et qu'il peut voir, au-dessus de leur tête ; `qui` : comme dans Coup
    bool tue = false; V3 tueur{};                            // ce qui l'a tué, et d'où
    int blessures = 0; bool aplati = false, recharge = false;
    // Un niveau dit par une phrase (Niveau.hpp) ; sans lui, rien d'ici ne change.
    bool niveau = false, immortel = false, munitionsInfinies = false;
    int restants = 0, allies = 0;                            // ennemis à abattre, ceux qui doivent encore arriver compris ; `ennemis` : ceux qui sont là
    std::string but; double reste = -1;                      // la phrase de l'écran d'avant ; s avant la fin, négatif : pas de durée
    bool rejoindre = false; V3 lieu{};                       // le but est d'arriver là
};

}  // namespace ep
