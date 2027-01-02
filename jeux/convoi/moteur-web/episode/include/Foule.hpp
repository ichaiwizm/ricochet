#pragma once
// La foule : jusqu'à dix mille hommes légers, sans corps dans la simulation. Ils marchent sur le relief, s'écartent, contournent, se couvrent, tirent, tombent.
// Près du joueur, l'un d'eux prend un vrai corps (Soldats.hpp) et le rend en s'éloignant. À graine et à nombre de vrais corps égaux, la même foule.
#include "Meteo.hpp"
#include "Niveau.hpp"
#include "Soldats.hpp"
#include <cstdint>
#include <span>

namespace ep {
// Ce que l'image lit, tel quel, pour chaque homme. Son rang ne change pas tant qu'il vit ; celui d'un mort ancien sert à un nouveau, qui a alors une autre graine.
struct Homme {
    float p[3];      // ses pieds, m ; `Vole` : le milieu de son corps
    float cap;       // rad, comme partout : il regarde vers (cos cap, 0, -sin cap)
    uint8_t etat, camp, genre, geste;  // camp, genre : `Camp` et `Genre` de Niveau.hpp
    float phase;     // Marche, Court : où il en est de ses deux pas, 0 à 1 ; Tombe : de sa chute, 0 à 1 ; Vole : rad, de combien il a tourné sur lui-même ; Mort : 1
    uint32_t graine; // la sienne : sa taille, son teint, sa pose
    enum Etat : uint8_t { Absent, Arret, Marche, Court, Genou, Ventre, Tombe, Vole, Mort, Vrai };  // Absent : place vide ; Vrai : son corps est dans la simulation. Ces deux-là ne se dessinent pas ici
    enum Geste : uint8_t { Porte, Vise, Tire, Recharge, Sursaute };                 // vivant : l'arme portée, à l'épaule, le coup part, il change de chargeur, il est touché
    enum Chute : uint8_t { Avant, Arriere, Gauche, Droite, SENS = 3,               // Tombe, Vole, Mort : `geste & SENS` dit de quel côté, vu de lui
                           SansBrasG = 4, SansBrasD = 8, SansJambeG = 16, SansJambeD = 32, SansTete = 64, Saigne = 128 };  // et ce qui lui manque ; Saigne : une flaque s'étend sous lui
    bool vivant() const { return etat >= Arret && etat <= Ventre; }                 // léger et en vie ; un `Vrai` l'est aussi, voir `restants`
};
static_assert(sizeof(Homme) == 28);

// Un coup de feu, ce qu'on en voit. Ceux de la foule ne sont que cela, et un bruit ; ceux de `Episode::traces` doublent une vraie balle, qui a déjà le sien : parti de `a` à l'instant `t`, il est en a + (b - a) * min(1, (maintenant - t) * vite / |b - a|). Rien n'est touché par lui.
struct Trait { V3 a, b; double t; float vite; uint8_t camp, genre; };
// Du sang qui jaillit : d'où, vers où et à quelle allure (m/s), depuis quand ; force de 0 à 1, au-delà de 0,8 un membre est parti.
struct Sang { V3 p, v; double t; float force; };
// Un homme de moins, léger ou vrai. tir : le rang dans Simulation::tirs() de la balle qui l'a tué, -1 si c'est autre chose.
struct Chute { enum Cause : uint8_t { Balle, Explosion, Autre }; int homme; V3 p; double t; int tir; uint8_t camp; Cause cause; bool tete; float energie; V3 ou; };  // Explosion : l'énergie et le lieu de celle qui l'a tué

// Une balle entrée dans un homme encore en vie ; s'il en meurt, une `Chute` suit. tir : comme dans `Chute`.
struct Atteint { int homme, tir; bool tete; uint8_t camp; };
// Qui vient de tirer sur le joueur : le dessus de sa tête.
struct Attaquant { int homme; V3 ou; };

struct Groupe {
    int nombre = 1; V3 ou{}; float etendue = 20;                   // m, le rayon du rond où ils sont posés au hasard, hors des pierres et du trop raide
    Camp camp = Camp::Ennemi; Genre genre = Genre::Soldat;
    Ordre mission = Ordre::Attaque;                                 // Attaque : va à l'ennemi ; Garde : tient sa place ; Patrouille : tourne autour d'elle
    float vie = 1, precision = .5f;                                // celles d'une `Vague`
    float loin = 0;                                                // m : personne n'est posé plus près du joueur que cela
    V3 cote{};                                                     // unitaire, à plat : ils arrivent tous de ce côté du joueur ; nul : d'où l'on veut
    bool arrive = false;                                           // la partie est en cours : personne ne paraît sous ses yeux. Un ennemi ne paraît jamais près de lui dans son dos
};

// Les vrais corps : nul, tout le monde reste léger. `max` : jamais plus que cela à la fois ; en dessous, le nombre suit le temps que le calcul prend. `armes` : par `Genre` ; vide, celle du soldat.
struct Vrais { Soldats* corps = nullptr; Modele soldat{}, armes[3]{}; int max = 12; bool ajuste = true; };

class Foule {
public:
    static constexpr int VIVANTS = 10000, PLACES = 16384;          // en même temps ; avec les corps au sol, dont les plus anciens laissent leur place
    static constexpr float PAS = 1.f / 60;                         // s : tous avancent à ce pas, quel que soit celui de l'image
    Foule(const Lieu&, sm::Simulation&, const Vrais& = {}, uint64_t graine = 1);  // prépare le lieu une fois ; il doit vivre plus longtemps qu'elle
    ~Foule();
    void vider(uint64_t graine = 1);                               // plus personne, plus de corps ; à appeler aussi quand la simulation vient d'être vidée

    int ajouter(const Groupe&);                                    // combien ont vraiment trouvé place
    int adopter(int qui, const Groupe&);                           // ce soldat de `Vrais::corps`, debout et à pied, devient un des siens là où il est : ne plus le commander, ni le retirer. Son rang ici ; -1 : non, il est tombé ou à bord
    int retirer(Camp, int combien);                                // les plus loin du joueur d'abord, sans qu'ils meurent ; combien sont partis

    // À chaque pas de la physique, ou moins souvent : le temps s'accumule. Elle suit d'elle-même les balles et les explosions de la simulation.
    void avancer(double dt, const Presence& joueur, V3 regard);
    void vigueur(float, Camp = Camp::Ennemi);                      // fois ce que tout ce camp encaisse, en plus de la `vie` de chacun ; en jouant : 0,1, un rien les tue. Reste après `vider`
    void ciel(const Temps&);                                       // le temps qu'il fait : ce que le brouillard cache à l'image, il le cache à eux aussi
    void joueurVise(bool);                                         // faux : l'ennemi l'ignore (il est mort, ou la partie n'a pas commencé)
    // Ce qui n'est pas dans la simulation.
    int souffle(V3 p, float energie);                              // J ; combien il en a couché
    int balle(const sm::Tir&, int rang = -1);                      // tout son trajet d'un coup ; combien il en a touché

    // À lire entre deux `avancer`.
    std::span<const Homme> hommes() const;
    std::span<const Trait> traits() const;                         // ceux d'il y a moins de deux secondes, du plus ancien au plus récent
    std::span<const Sang> sangs() const;                           // pareil
    std::span<const Chute> chutes() const;                         // pareil ; `tombes` en compte le total depuis le début : les nouvelles sont les dernières
    uint64_t tombes() const;
    std::vector<Atteint> atteints();                               // ceux d'après le dernier appel
    void attaquants(std::vector<Attaquant>&, double depuis) const; // en vie, et qui ont tiré sur le joueur il y a moins de `depuis` s ; s'ajoutent à la liste
    int tireur(V3 bouche, uint8_t& camp, uint8_t& genre) const;    // l'homme en vie d'où cette balle est partie ; -1 : aucun
    bool vise(V3 oeil, V3 vers, float loin) const;                 // un ennemi en vie, léger ou vrai, sur ce trait
    bool roquette(V3 ou) const;                                    // l'une des leurs vient d'éclater là
    double maintenant() const;                                     // l'heure de ces listes : celle de la simulation
    int restants(Camp) const;                                      // en vie, vrais compris
    int autour(V3 p, float rayon, int camp = -1) const;            // en vie dans ce rond, vrais compris ; -1 : les deux camps. Presque gratuit : fait pour deux mille mines
    bool enVie(int homme) const;                                   // faux dès le pas où il tombe, léger ou vrai : le même instant pour `restants`, `vise`, `chutes` et l'image
    int vrais() const;                                             // combien ont un vrai corps en ce moment
    int corpsDe(int homme) const;                                  // son rang dans Soldats, -1 s'il est léger
    float ms() const;                                              // ce que coûte un pas de la foule, moyenne lissée
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace ep
