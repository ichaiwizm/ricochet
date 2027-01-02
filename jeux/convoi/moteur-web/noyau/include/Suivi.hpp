#pragma once
// La vue accompagne un objet : de combien le regard se déplace à chaque image. Ne lit que le monde, ne le change jamais.
#include <vector>
#include "Noyau.hpp"
namespace sm {

class Suivi {
public:
    // L'objet suivi, -1 pour aucun. Le regard ne saute pas : il part d'où il est.
    void viser(const Simulation&, int exemplaire);
    void renommer(int exemplaire) { ex_ = exemplaire; suite_.clear(); bouts_ = -1; }  // le même, dans la scène remise à neuf
    int objet() const { return ex_; }
    // L'essentiel de sa masse n'est plus d'un seul tenant, à l'heure affichée : le regard s'arrête où c'est arrivé.
    bool perdu(const Simulation&) const;
    V3 centre(const Simulation&) const;  // du plus gros bout, à l'heure affichée ; là où il s'est défait, ensuite
    // Ce qu'il faut de recul pour qu'il tienne `part` de l'image, vu de la direction `n` ; largeur et hauteur : demi-image par mètre de recul.
    float recul(const Simulation&, V3 n, float largeur, float hauteur, float part) const;
    float rayon() const { return rayon_; }
    // L'heure a sauté (retour en arrière, remise à neuf) : l'objet garde sa place dans l'image.
    V3 sauter(const Simulation&);
    // `dt` : le temps de l'écran. `demi` : la place entre l'objet et le bord de l'image, m. Rend le pas du regard.
    V3 avancer(const Simulation&, float dt, float demi);
    V3 freiner(float dt);  // on ne suit plus : le regard finit son élan
    bool bouge() const;    // il est en route
    V3 regard() const { return x_; }  // où en serait un regard posé en plein sur lui
    void poser() { u_ = {0, 0, 0}; }

private:
    struct Etat { double t; int grain; V3 centre; bool perdu; V3 lieu; };
    void relever(const Simulation&);
    const Etat* a(double t) const;
    int ex_ = -1, bouts_ = -1, absents_ = -1; size_t grains_ = 0;
    float rayon_ = 0;
    std::vector<Etat> suite_;  // ce qui reste d'un seul tenant, chaque fois que ça change
    V3 p_{}, x_{}, u_{};       // où il est, où le regard en est, et à quelle vitesse
    double vue_ = 0; bool vu_ = false;
};

}  // namespace sm
