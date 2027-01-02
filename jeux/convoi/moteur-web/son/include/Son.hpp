#pragma once
// Le son du jeu, calculé à partir de la liste des bruits du noyau. Aucune image ici, et aucune sortie : `rendre` remplit des tampons,
// que ce soit pour les haut-parleurs (Sortie.mm) ou pour un fichier. Tout est en pascals à l'oreille jusqu'au dernier étage.
#include "Noyau.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <vector>

namespace sm {

// `avant` : où la tête regarde, y vers le haut. Laissé nul, il se déduit de `droite`, la tête droite : (1, 0, 0) regarde vers -z.
struct Oreille { V3 p{0, 1.6f, 0}, droite{1, 0, 0}, avant{0, 0, 0}; };
struct Ambiance {
    float celsius = 15;
    V3 vent{0, 0, 0};            // m/s : il porte le son, et il souffle dans l'oreille
    float relief = 250;          // m, d'où revient la traîne d'une détonation en plein air
    float pluie = 0, sable = 0;  // 0 à 1 : ce qui tombe et ce qui file autour de l'oreille ; 0 : rien ne se calcule
    float renvoi = .12f;        // part de la pression renvoyée par ce relief (estimation) ; 0 : rien autour
};
struct Foudre { double t = 0; V3 p{}; float haut = 1400, force = 1; uint32_t graine = 1; };  // un éclair : quand, où il touche, d'où il part, 0 à 1
// Ce qui prévient le joueur et que le noyau ne connaît pas : un cri, un sifflet de chef, un projectile qui va tomber là dans `dure` s, le bip d'une mine toute proche, un coup de feu parti de `p` vers `vers`.
struct Appel { enum Quoi : uint8_t { Cri, Sifflet, Chute, Bip, Coup, Precision, Roquette } quoi; double t = 0; V3 p{}, vers{}; float dure = 0; uint32_t graine = 1; uint64_t rang = 0; };
float vitesseDuSon(float celsius);

// Un mode de vibration : ce qu'une pièce sait chanter.
struct Mode { float f, amorti, poids; };  // Hz, 1/s, part de surface qui bouge
int modes(const Vibrant&, Mode* sortie, int max);
float rayonne(float ka, const Vibrant&);  // part rayonnée, 0 à 1 ; ka : 2 pi rayon / longueur d'onde
float dureeChoc(const Bruit&);       // s, deux matières qui s'écrasent l'une sur l'autre (Hertz)
float surpression(float joules, float metres);                       // Pa, explosion à l'air libre
struct Claquement { bool la = false; double t = 0; V3 p{}; float pression = 0, duree = 0, passage = 0; };
Claquement claquement(const Bruit& tir, const Tir&, V3 oreille, float c);  // le passage d'une balle supersonique, là où il touche l'oreille
float masque(const Obstacle&, float f, float c);                     // ce qui reste derrière un obstacle, 0 à 1
float airAbsorbe(float f, float metres);

class Son {
public:
    static constexpr int FREQUENCE = 48000;
    static constexpr double RETARD_S = 1 / 60.0;  // le son suit l'image d'une image : chaque bruit tombe à sa place exacte
    Son();
    ~Son();

    // Fil du jeu, une fois par image, après `avancer`. `allure` : vitesse du temps demandée.
    void suivre(const Simulation&, const Oreille&, double dt, double allure, bool pause);
    void volume(float v) { volume_ = std::min(std::max(v, 0.f), 1.f); }
    float volume() const { return volume_; }
    void air(const Ambiance& a) { air_ = a; }
    const Ambiance& air() const { return air_; }
    void foudre(std::vector<Foudre> l) { foudre_ = std::move(l); }  // les éclairs des quinze dernières secondes, du plus vieux au plus neuf : le tonnerre de chacun arrive quand il a fait le chemin
    void appels(std::vector<Appel> l) { appels_ = std::move(l); }  // ceux des dernières secondes, dans l'ordre de leur rang ; chacun ne sonne qu'une fois
    // why: sous 20 Hz on n'entend plus rien ; au-delà de trois octaves le ralenti étire encore les sons sans les descendre plus
    void grave(float mini) { grave_ = mini; }

    // Un signe pour l'oreille du joueur, hors du monde : sa balle a touché, a touché une tête, a tué. Toujours à la même hauteur, même au ralenti.
    enum Signe { Touche = 1, Tete, Mort };
    void signe(Signe s) { signe_ = int(s); }
    void taire();  // tout ce qui sonne s'éteint, et le prochain `suivre` reprend là où en est le monde

    // Fil du son. Ajoute rien, remplace : n échantillons à gauche et à droite.
    void rendre(float* gauche, float* droite, int n);
    void brut(bool b) { brut_ = b; }  // pour les mesures : les pascals, sans l'étage de l'oreille

    int voix() const { return actives_; }          // en train de sonner
    static int voixPleines();                      // au plus tant de voix, les plus fortes, ont la direction complète ; les autres n'ont que gauche et droite
    int perdues() const { return perdues_; }
    static int retardInterne();                    // échantillons entre l'arrivée d'un son et sa sortie

private:
    struct Voix; struct Ordre; struct File; struct Table;
    std::unique_ptr<File> file_;
    std::unique_ptr<Table> table_;
    std::atomic<float> volume_{.8f}, grave_{.125f};
    std::atomic<bool> brut_{false}; std::atomic<int> signe_{0}; int sonne_ = 0, depuis_ = 0;  // les deux derniers : au fil du son
    std::atomic<int> actives_{0}, perdues_{0};
    Ambiance air_; std::vector<Foudre> foudre_; double tonne_ = -1e9;  // le dernier éclair dont le tonnerre est en route
    std::vector<Appel> appels_; uint64_t appele_ = 0;  // le rang du dernier qui a sonné
    // Fil du jeu : le temps du son avance avec celui du monde, et continue seul quand le monde est au repos.
    double son_ = 0, decalage_ = 0, vue_ = -1; size_t suivant_ = 0; int monde_ = -1; bool pause_ = true, sauter_ = true;
    struct Filtre { int compte = 0; float coupe[2] = {20000, 20000}, passe[2] = {1, 1}; };
    std::array<Filtre, 8> filtres_{};  // ce qui étouffe chaque moteur d'ici
    float fond_ = 0; double fondA_ = -1e9;  // ce que le moteur le plus fort donne à l'oreille, Pa, et quand
    void placer(const Simulation&, const Bruit&, const Oreille&);
    // why: trente débris qui sonnent au même endroit demandaient trente fois ce qu'il y a entre eux et l'oreille, et une image de bataille y passait quarante millisecondes. Quand il en tombe beaucoup d'un coup, ceux qui sont côte à côte partagent la réponse, le temps d'une image.
    Obstacle entre(const Simulation&, const Bruit&, const Oreille&);
    std::map<std::array<int, 4>, Obstacle> entre_; bool nombreux_ = false;
    void arme(const Simulation&, const Bruit& tir, const Oreille&);  // Arme.hpp
    void tonner(const Foudre&, const Oreille&);
    void appeler(const Simulation&, const Appel&, const Oreille&);
    void claquer(const Simulation&, const Bruit&, const Tir&, const Oreille&);  // l'onde d'une balle plus rapide que le son
    void deposer(Voix&);
    // `impulsion` en N.s, ou négative : c'est alors `energie` qui met la pièce en branle.
    void sonner(const Vibrant&, V3 p, double t, float impulsion, float duree, float energie, const Obstacle&, float r, int max, float clic = 0);
    void bruine(V3 p, double t, float pression, float r, float bas, float haut, float monte, float tombe, uint32_t graine, const Obstacle&);
    void tenir(int cle, V3 p, double t, float pression, float r, float bas, float haut, float bat, uint32_t graine, const Vibrant* corps = nullptr, float chante = 0);
    void souffle(V3 p, double t, float pression, float r, float duree, float coupure);
    template <class F> void detonation(const Simulation&, V3 p, double t, const Oreille&, F pression, float duree);
    double arrivee(double t, V3 p, V3 q) const;
};

}  // namespace sm
