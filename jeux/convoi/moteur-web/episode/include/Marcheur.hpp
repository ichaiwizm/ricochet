#pragma once
// Le corps du joueur à pied : où il est, à quelle allure, dans quelle posture. Aucune image, aucune touche ni arme ici.
// Il lit le sol dans Lieu::hauteur, et ce qui l'arrête ou le porte (rochers, arbres, véhicules, objets, soldats) dans la physique ; il ne pousse rien.
#include "Episode.hpp"

namespace ep {
// Ce que la main demande. Gardé tant qu'on ne le change pas.
struct Elan {
    float avant = 0, cote = 0;              // -1 à 1 ; cote : positif à droite
    float lacet = 0;                        // rad, où il regarde : 0 vers -Z, positif à droite
    Tenue tenue = Tenue::Debout;            // ce qu'il veut ; il attend d'avoir la place pour se relever
    bool court = false;                     // seulement vers l'avant ; debout
    bool vise = false;                      // l'arme à l'œil : il ralentit
};
struct Allures {                            // episode/joueur.json, "corps"
    float marche = 4.2f, course = 6.4f, accroupi = 2.1f, couche = .8f, vise = .55f;  // m/s ; vise : part de l'allure
    float recule = .8f, saut = .55f;        // part de l'allure en reculant ; m, la hauteur d'un saut
    float elan = 11, freine = 14, enLAir = 1.6f;  // à quelle vitesse il prend l'allure voulue, la perd, et la change en l'air ; 1/s
    float glissade = 7.4f, tient = .85f;    // m/s au départ, s : s'accroupir en pleine course le fait glisser
    float grimpe = 1.5f;                    // m : le plus haut rebord où il se hisse en sautant vers lui
    float poids = 1;                        // de l'arme : multiplie toutes les allures
};

class Marcheur {
public:
    Marcheur(const Lieu&, sm::Simulation&, Allures = {});
    void placer(V3 pieds, Tenue = Tenue::Debout);     // l'y pose, arrêté ; la hauteur donnée est remontée au sol si elle est dessous
    void vouloir(const Elan&);
    void sauter();                                    // couché ou accroupi : il se relève d'abord ; devant un rebord, il s'y hisse
    void avancer(double dt);                          // par petits pas égaux : l'image peut être rapide ou lente, le chemin est le même
    void allures(const Allures&);

    V3 oeil() const;                                  // lisse entre deux pas : à lire à chaque image
    V3 pieds() const;
    V3 vitesse() const;                               // m/s
    Tenue tenue() const;                              // celle où il est vraiment
    float haut() const;                               // m, de ses pieds au sommet du crâne, en ce moment
    void corps(V3& tete, V3& reins) const;            // l'axe où une balle le touche : couché, il s'étend derrière lui
    bool auSol() const;
    bool glisse() const;                              // la pente est trop raide
    bool court() const;                               // il court vraiment
    bool glissade() const;                            // accroupi, lancé par sa course
    float grimpe() const;                             // il se hisse : 0 à 1, ses mains sont prises ; 0 : non
    int porte() const;                                // l'exemplaire sous ses pieds, -1 : le sol ou le décor

    double chemin() const;                            // m marchés au sol depuis le début : le pas, pour le balancement et le bruit
    float chute();                                    // m/s verticaux du dernier atterrissage, 0 ensuite : à lire une fois
    float heurt();                                    // m/s du véhicule ou de l'objet qui vient de le bousculer, 0 ensuite

    static constexpr float RAYON = .28f, DEBOUT = 1.80f, ACCROUPI = 1.20f, COUCHE = .60f;  // m
    static constexpr float YEUX = .13f;               // m, des yeux au sommet du crâne
private:
    struct Dedans; std::shared_ptr<Dedans> d_;
};
}  // namespace ep
