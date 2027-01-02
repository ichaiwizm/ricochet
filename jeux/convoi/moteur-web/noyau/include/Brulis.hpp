#pragma once
// Ce qui brûle, à la surface : chaque morceau atteint par le feu porte des cases de 3 à 6 cm, dans son repère au repos.
// Rien de l'image ici. Une case dit où elle est, vers où elle regarde, et à l'heure demandée : sa chaleur, son charbon, ce qui lui reste, sa flamme.
// Position dans le monde : la pose du morceau (`Simulation::pose(grain)`) appliquée à `p`, sa rotation seule à `n`.
#include "Noyau.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace sm {

struct CaseBrulis { V3 p{}, n{0, 1, 0}; float taille = .045f; };  // au milieu de sa surface ; vers dehors ; côté, m
// L'état d'une case, quatre octets, prêts pour une texture RGBA8. 0 partout : intacte.
struct EtatBrulis {
    static constexpr float CHAUD = 1000;          // K au-dessus de l'air pour 255 ; le rouge sombre commence vers 500, l'orange vers 750
    uint8_t chaleur = 0, charbon = 0;             // charbon : 0 neuf, 255 noir jusqu'au cœur ; sur une tôle, la suie
    uint8_t mange = 0;                            // la part de matière partie : 255, il n'y a plus rien ici (la toile est trouée, le bois est cendre)
    uint8_t flamme = 0;                           // 0 : aucune ; 255 : elle brûle en plein
    float kelvins() const { return chaleur * (CHAUD / 255); }
    bool operator==(const EtatBrulis&) const = default;
};
// Les cases d'un morceau : une boîte dépliée. Six faces, chacune une grille ; tout point de la surface se range dans la face qu'il regarde.
struct NappeBrulis {
    V3 centre{}, axes[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, demi{};  // m, au repos
    int n[3]{1, 1, 1};                            // cases le long de chaque axe
    int debut[7]{};                               // première case de chaque face ; face 2k : du côté +axes[k], 2k+1 : du côté -axes[k] ; debut[6] : leur nombre
    int sorte = -1;                               // -1 : ne flambe pas (tôle, pierre), 0 bois, 1 toile, 2 gomme, 3 plastique, 4 peinture sur tôle ; un feuillage (5) se montre comme une toile
    std::vector<CaseBrulis> cases;
    // Dans la face f, l'axe k = f / 2 ; u suit l'axe (k + 1) % 3, v l'axe (k + 2) % 3. Case (u, v) : debut[f] + v * n[(k + 1) % 3] + u.
    int face(V3 normale) const;                   // celle que regarde cette normale, au repos
    int chercher(V3 p, V3 normale) const;         // la case sous ce point, au repos
    int cotes(int f, int& nu, int& nv) const { const int k = f / 2; nu = n[(k + 1) % 3]; nv = n[(k + 2) % 3]; return debut[f]; }
};
// Une case en flamme, dans le monde ou dans le repère de son morceau.
struct FlammeBrulis { int grain = -1, rang = 0; V3 p{}, n{0, 1, 0}; float taille = 0, watts = 0, force = 0, suie = 0, arete = -1; };  // arete : du bois seulement, 1 sur une arête ou un joint de la planche (`p` est alors sur ce joint), 0 au milieu d'une face ; -1 : la matière brûle par toute sa surface ; grain -1 : l'herbe ; force : 0 à 1 ; suie : 0 fumée claire, 1 noire
// Là où la fumée d'une pièce fermée sort : le haut d'une porte ou d'une fenêtre, un trou du toit, une fente du bois. Dans le monde.
struct FuiteFumee { V3 p{}, n{0, 1, 0}; int grain = -1; float largeur = 0, debit = 0, sombre = 0; };  // n : vers dehors ; grain : le morceau dont c'est la fente, -1 une ouverture ; debit : W des flammes dont la fumée passe là ; sombre : comme `suie`
// L'herbe qui brûle, par dalles de cases dans le monde. Même état que les morceaux ; `chaleur` y est celle des pointes et de la terre.
struct DalleBrulis {
    static constexpr int COTE = 32; static constexpr float PAS = .05f;  // m
    int x = 0, z = 0;                             // son coin : (x * COTE * PAS, z * COTE * PAS)
    uint64_t numero = 0;                          // change dès que son état change
    std::vector<EtatBrulis> cases;                // rangée par rangée selon z : cases[z * COTE + x]
};

class Brulis {
public:
    Brulis(); ~Brulis(); Brulis(Brulis&&) noexcept; Brulis& operator=(Brulis&&) noexcept;

    // MARK: à l'heure affichée. Tout se relit à une heure passée ; entre deux relevés (dix par seconde) l'état glisse de l'un à l'autre.
    const NappeBrulis* nappe(int grain) const;    // nul : le feu ne l'a jamais atteint. La forme ne change plus ensuite
    uint64_t numero(int grain, double t) const;   // 0 : intact à cette heure. Sinon il change quand son état change : rien à renvoyer à la puce s'il est le même
    bool lire(int grain, double t, EtatBrulis* vers) const;  // `nappe(grain)->cases.size()` états ; faux et rien d'écrit si intact
    void atteints(double t, std::vector<int>& grains) const;  // ceux qui portent une trace à cette heure, dans l'ordre
    void flammes(double t, std::vector<FlammeBrulis>&, bool herbe = true) const;  // toutes les cases en flamme : p et n au repos pour un morceau, dans le monde pour l'herbe
    void herbe(double t, std::vector<DalleBrulis>&) const;     // les dalles atteintes
    static float sec(V3 p);                                    // le gazon à cet endroit : 0 vert, un front s'y essouffle, 1 tout à fait sec
    void fuites(double t, std::vector<FuiteFumee>&) const;     // la fumée de l'intérieur ; refait environ toutes les secondes et demie, vide sans pièce fermée
    size_t octets() const;

    // MARK: à la tête du temps, pour Feu
    struct Matiere { int sorte = -1; float krc = 5e5f, allume = 330, propre = 2.2e4f, cendre = .22f, front = .006f, braise = 40, regression = .012f, combustion = 13e6f, capacite = 1700, suie = 0; bool etoffe = false; };
    struct Corps { V3 centre{}, axes[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, demi{}; std::vector<V3> coque; float masse = 1, surface = 1; bool rond = false; };
    struct Monde {                                // ce que le feu sait autour des morceaux
        std::function<bool(int, Pose&, V3&)> pose;             // faux : absent ; la vitesse
        std::function<float(V3)> flux;                         // W/m2 reçus de ce qui n'est pas ici : gaz chauds, briquet, mèches
        std::function<float(V3)> pointe;                       // le même, d'une flamme plus fine qu'une case (briquet, mèche) ; nul s'il n'y en a pas
        std::function<bool(V3, float)> proche;                 // une source de `flux` compte à moins de cette distance
        std::function<V3(V3)> vent;
        std::function<float(int)> mouille;                     // 0 sec, 1 trempé : l'eau boit la chaleur
        std::function<float(V3)> solMouille;                   // le même, pour l'herbe
        std::function<float(V3)> essence;                      // m de liquide qui brûle encore au sol, ici ; nul s'il n'y en a pas
        std::function<float(V3, V3)> suie;                     // ce qu'une boule de feu noircit au passage, en ce point, vu de cette normale : 0 à .2, un voile ; nul s'il n'y en a pas
        bool herbe = false;                                    // le sol en porte
    };
    struct Bilan { float watts = 0, reste = 1, faible = 1, noir = 0, rouge = 0, chaud = 0, recu = 0, brule = 0, portee = 0; bool feu = false; V3 p{}, n{0, 1, 0}; int rang = -1; bool fend = false; V3 fn{}; float fd = 0; };  // faible : ce qui reste à l'endroit le plus mangé ; recu : W/m2 ; brule : kg partis depuis le début ; p, n : le milieu du feu, au repos ; rang : une case en flamme, chacune son tour
    const Corps* corps(int grain) const;           // sa boîte au repos ; nul s'il n'est pas déclaré
    void declarer(int grain, const Matiere&, const Corps&, int parent = -1, V3 coupeN = {}, float coupeD = 0, int cote = 0);
    static constexpr int PARTS = 12;               // un tour se fait en douze appels, un par pas ; quand beaucoup de cases brûlent, en 24, 36 ou 48 (`parts`, lu avant chaque tour) : `part` de 0 au dernier, `dt` est celui du tour. Au dernier, `bilan` et `touche` sont ceux du tour
    int parts() const;                            // de combien de pas sera le prochain tour ; ne dépend que de ce qui brûle, jamais de la machine
    void avancer(double t, float dt, const Monde&, int part, int parts);
    // Les gaz d'une explosion tels qu'ils sont à cet instant, pour `dt` secondes. Chaque morceau proche les garde avec la place où il est, et les reçoit joule pour joule quand vient son tour, même s'il s'est envolé entre-temps.
    struct Gaz { float dt = 0; std::function<float(V3)> flux; std::function<bool(V3, float)> proche; std::function<float(V3, V3)> suie; std::function<void(V3, float)> viser; };  // viser : les demandes qui suivent restent dans cette boule-là ; peut manquer
    void recevoir(Gaz&&, const Monde&);
    void digerer(double t, const Monde&);         // à chaque pas : une part de ce qui a été reçu, le bois avant la tôle
    void sansEtaler(bool) const;                      // pour les essais : tout se calcule d'un coup, à chaque tour
    double chaleurDuDehors(int grain) const;      // J reçus de `flux` et de `Gaz` depuis le début
    const Bilan& bilan(int grain) const;
    bool couverte(int g, int i) const;            // cette case est contre un autre morceau : rien ne l'atteint
    int touche() const;                           // ce que `pointe` a touché à ce pas : 0 rien qui brûle, 1 ça chauffe, 2 ça flambe
    bool vivant() const;                          // quelque chose flambe, rougeoie ou chauffe encore
    void pleuvoir(float herbe, float reste);      // l'eau que le ciel laisse partout, 0 à 1 comme `mouille` : l'herbe trempée ne prend plus, le reste brûle moins fort
    void terre(std::function<float(float, float)>);  // la hauteur du sol dans un lieu ; nul : le plan. À donner avec le décor
    float sol(float x, float z) const;
    int chaufferHerbe(V3 p, float rayon, float flux, float dt, bool bref = false);  // comme `touche` ; W/m2, venus de ce qui n'est pas ici : essence qui brûle au sol, briquet, gaz chauds ; bref : des gaz qui passent
    void eteindreHerbe(const std::function<bool(V3)>& soufflee);
    void eteindre(int grain);                     // soufflé : la flamme part, la braise reste
    void enregistrer(double t); void oublierAvant(double t);

private:
    struct Interne; std::unique_ptr<Interne> in_;
};

}  // namespace sm
