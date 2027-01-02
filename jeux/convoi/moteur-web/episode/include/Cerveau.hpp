#pragma once
// Ce que pense chaque soldat. Il ne sait que ce qu'il a vu ou entendu : tout lui arrive par un `Signal`, avec son retard et son erreur.
// Rien ici ne lit où est le joueur ; Mission.cpp, qui le sait, fabrique les signaux.
#include "Episode.hpp"
#include <memory>

namespace ep {
struct Signal {
    enum Genre { Claque, Detonation, Eclair, Vu, Impact, Chute, Cri, Pas, Doute } genre;
    double t;          // quand il lui parvient
    V3 ou{};           // d'où il croit que ça vient ; Impact, Chute : l'endroit même
    float flou = 1e3f; // m, de combien il peut se tromper
    int de = -1;       // qui tombe, ou qui crie
    float pres = 1e3f; // m, à quelle distance de lui
    V3 vitesse{};      // Vu : m/s, où il va
    float haut = 0;    // Vu : m, ce qu'il en voit est à cette hauteur au-dessus de la terre
    double quand = -1; // Vu : l'instant de ce qu'il voit
};
struct Idee { V3 ou{}; float flou = 1e3f; double quand = -1; V3 vitesse{}; float haut = 0; double vu = -99; bool la() const { return flou < 150; } };
struct Voix { int de; double t; enum Mot { Alerte, La, Touche, Couvrez, Recharge, Repli } mot; };  // ce qui se crie, pour le son et l'image

// Ce qui se règle, par taille de partie (episode/convoi.json).
struct Reglage {
    std::string nom = "petite";
    std::vector<std::string> vehicules{"camion"};
    std::vector<int> soldats{4};            // par véhicule, conducteur compris
    float allure = 9, intervalle = 24;      // m/s, m
    float halte = 0;                        // m sur la route : il s'y arrête, les hommes descendent et se reposent autour ; 0 : il traverse
    float reactionMin = .3f, reactionMax = 1;  // s
    float voix = 35;                        // m, jusqu'où un cri s'entend
    float ecartCouvre = 7, ecartVise = 2.6f;   // milliradians
    float premieres = 3;                    // les premières balles de chacun passent à côté, de 1,5 à 4 m ; une de plus s'il n'est pas sur l'écran du joueur, trois dans son dos ; 0 : aucune
    float apprend = 7;                      // tirs avant de tirer le plus juste
    float fixe = 6;                         // s à le voir sans qu'il change de place : ils tirent alors au plus juste et au plus vite
    float patienceMin = 80, patienceMax = 120;  // s, avant que le conducteur ne reparte
    float montre = 1;                       // combien de temps ils restent découverts, 1 : normal
    float cache = 1;                        // et cachés entre deux
    float blessure = .34f;                  // ce qu'une balle prend, au plus près du corps
    float guerit = .06f, attendGuerir = 5;  // par seconde, le segment entamé, tant de secondes après la dernière
    float segments = 4, soins = 3, soigne = 2.5f, rend = .5f;  // la vie en tant de parts ; de quoi se soigner tant de fois, en tant de secondes, et ce que ça rend
    float calme = 40;                       // s sans rien voir ni entendre : ils cessent de chercher
    float renforts = 600;                   // s : passé ce temps depuis l'alerte, des renforts arrivent et la partie est perdue
    float chargeur = 5, reserve = 40;       // les balles du joueur
    float oubli = 1;                        // à quelle vitesse ils perdent le fil quand le tireur se tait
    float vue = .3f;                        // par seconde, à 200 m : la chance de voir le tireur quand on regarde droit sur lui
    float seul = 60;                        // s : resté presque seul, il finit par partir
    float difficulte = 1;                   // le seul chiffre à toucher : 1.3, ils règlent leur tir plus vite et visent plus fin ; .7, l'inverse
    float justes = 1;                       // combien, au plus, visent vraiment juste en même temps
    float flair = 1;                        // finesse de leur oreille et de leur œil ; plus petit, ils trouvent plus vite
    std::shared_ptr<const struct Niveau> niveau;  // nul : le convoi
};
bool lireReglage(const std::string& json, const std::string& taille, Reglage&);

struct Soldat {
    int qui, vehicule; bool conducteur;
    // Ce qui suit ne sert qu'à un niveau ; tel quel, un homme du convoi.
    int ordre = -1;                         // `Ordre` de Niveau.hpp ; -1 : il n'a que son véhicule et sa peau
    V3 chez{}; float rayon = 5;             // sans rien à combattre, il se tient autour de là
    float precision = .5f, large = 1;       // de 0 à 1, .5 : comme au convoi ; large : fois ce dont ses balles passent à côté
    float vie = 1;
};

class Section {
public:
    enum Humeur { Ignore, Surpris, Descend, Court, Cache, Cherche, Couvre, Vise, Secourt, Fuit, AuVolant, Parti, HorsCombat, Fouille, Veille };
    Section(const Lieu&, Corps&, std::vector<Vehicule*>, const std::vector<Soldat>&, const Reglage&, uint64_t graine);
    ~Section();
    void recevoir(int i, const Signal&);     // i : rang dans la section
    void gene(int i);                        // sa balle a frappé tout de suite ce qui est devant son canon : il le voit
    void vu(int i, int comment);             // 0 : le joueur l'a sur son écran, pas trop loin ; 1 : non ; 2 : il est dans son dos. Il n'en sait rien : ça ne règle que combien de balles passent à côté avant la première qui peut toucher, et son attente
    void penser(double t, float dt);
    // Pendant la partie : un homme, un véhicule de plus ; un homme retiré ne compte plus et ne manque à personne.
    void ajouter(const Soldat&);
    void ajouter(Vehicule*);
    void retirer(int i);
    int nombre() const;
    bool combat(int i) const;                // encore debout et là
    Humeur humeur(int i) const;
    const Idee& idee(int i) const;
    V3 cible(int i) const;  // le point qu'il a donné à viser à son corps
    const Soldat& soldat(int i) const;
    const std::vector<Voix>& voix() const;
    float alerte() const;                    // 0 : personne ne se doute, 1 : ils savent où il est
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace ep
