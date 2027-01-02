#pragma once
#include <array>
#include <cstddef>
#include <vector>

namespace sm {

// Petite embarcation libre sur les six axes. Les coordonnées du lieu sont en mètres, Z vers
// le haut. En local, X pointe vers la proue et Z = 0 est la flottaison à vide.
class Flottaison {
public:
    using Point = std::array<float, 3>;
    struct Appui { float x,y,impulsion; };  // impulsion normale par kg au dernier pas
    struct Colonne { Point bas; float aire, haut; }; // bas et altitude haute locaux, aire en m²
    struct Couple { float x, demiFlot, zQuille, demiMax, zPlatBord; };
    struct Section {
        float x;                     // abscisse locale en m
        std::vector<std::array<float, 2>> paroi;  // [demi-largeur, z] en m, du plat-bord au centre
    };
    struct Rectangle { float xmin, xmax, ymin, ymax; };
    struct Fond {
        float x0 = 0, y0 = 0, pas = 0;
        int nx = 0, ny = 0;
        std::vector<float> hauteurs;  // [y * nx + x], diagonale SO–NE. Eau profonde hors grille.
    };
    struct Dalot { Point seuil, sortie; };
    struct Flotteur {
        Point pivot, axe;           // axe de suspension dans le repère du bateau
        std::vector<Point> centres; // sections de même volume
        float rayon, densite, butee; // m, kg/m³, radians
    };
    struct Donnees {
        std::vector<Couple> couples;  // de la poupe à la proue
        Rectangle limites{};
        std::vector<Rectangle> quais;
        Fond fond;
        float eau = 0;               // altitude moyenne de la surface
        Point depart{};
        float cap = 0;               // cap initial en degrés, de +X vers +Y
        std::vector<std::array<float, 2>> profil;  // [hauteur, demi-largeur] relatives, depuis la quille
        float houle = .042f;         // amplitude en mètres de la vague principale, 0 pour une eau calme
        std::vector<Section> cale;   // intérieur symétrique, de la poupe à la proue, facultatif
        std::vector<Flotteur> flotteurs;
        std::vector<Dalot> dalots;   // coordonnées locales du seuil et de la sortie en m
        float largeurDalot = 0, hauteurDalot = 0;  // ouverture utile en m
        float plancher = 0;          // dessus des planches au-dessus du fond intérieur en m
    };
    struct Etat {
        Point position{}, axeX{1, 0, 0}, axeY{0, 1, 0}, axeZ{0, 0, 1};
        Point vitesse{};             // translation du centre de masse à vide en m/s, verticale signée en [2]
        float impact = 0;            // m/s à l'entrée dans l'eau, pic du dernier appel à avancer
        float appui = 0;             // fraction du poids portée par le fond, entre 0 et 1
        float immersion = 0;         // volume déplacé / déplacement à vide, 0 dans l'air
        bool saisi = false;
        float eauABord = 0;          // volume réellement embarqué en m³
        float niveau = 0, penteX = 0, penteY = 0;  // z local en m = niveau + penteX*x + penteY*y
        std::vector<float> clapets, flotteurs;  // angles autour des charnières en radians
        std::vector<float> debits;   // m³/s sortis au dernier pas, dans l'ordre des dalots
    };

    bool ouvrir(Donnees donnees);    // faux si les données ou la pose de départ sont incompatibles
    bool actif() const { return !colonnes.empty(); }
    const Etat& etat() const { return e; }
    const std::vector<Appui>& appuis() const { return pressions; }
    const std::vector<Colonne>& carene() const { return colonnes; }
    const Donnees& bassinInitial() const { return d; }
    float profondeur(float x, float y) const;  // négative à sec, 2 m hors grille
    float surface(float x, float y) const;  // altitude monde de la houle en m, niveau moyen à sec
    double temps() const { return heure; }  // secondes jouées à pas fixe
    Point monde(Point local) const;  // du repère métrique de la coque au repère du lieu
    Point vitesseEn(Point p) const;  // en m/s au point du monde, rotations comprises
    void avancer(double secondes);   // durée écoulée de la scène, découpée ici en pas fixes

    // Un obstacle rond et mobile, par exemple quelqu'un au bord de l'eau.
    // Les deux directions du contact utilisent la même enveloppe horizontale.
    bool passage(float x, float y, float rayon) const;
    void obstacle(float x, float y, float rayon); // rayon nul pour le retirer
    void saisir(Point monde);        // ancre le point touché sans déplacer le bateau
    Point prise() const;             // point d'ancrage courant dans le monde
    void glisser(float x, float y, float elevation = 0); // cible monde, levée en m, enfoncement jusqu'à −0,72
    void lacher();                   // conserve les vitesses

private:
    static constexpr float G = 9.81f;
    struct Plan { float x, y, limite; };
    struct Contact {
        float ecart, penteX, penteY, brasR, brasT, brasL;
        float x, y, ux, uy;  // coordonnée du point et déplacement pour un radian de lacet
        float impulsion = 0, fx = 0, fy = 0;
    };
    Donnees d;
    Etat e;
    std::vector<Colonne> colonnes;
    std::vector<Contact> contacts;
    std::vector<Appui> pressions;
    std::array<Plan, 32> contour{};
    Rectangle bassin{};
    Point disque{}; // x, y, rayon
    float limiteObstacle(const Plan& f, std::size_t i) const;
    Point ancre{}, cible{};
    float cap = 0, dCap = 0, cosCap = 1, sinCap = 0;
    float roulis = 0, tangage = 0, dRoulis = 0, dTangage = 0;
    float volume = 0, centreX = 0, inertieX = 0, inertieY = 0, inertieZ = 0;
    float support = 0, momentR = 0, momentT = 0;
    float assise = 0;                // altitude du bateau au premier contact de la quille avec le sable
    float capacite = 0, fondCale = 0, largeurCale = 0;  // m³, m, m
    float dPenteX = 0, dPenteY = 0;                    // variation de pente par seconde
    float eauR = 0, eauT = 0;                          // moments de volume embarqué en m⁴
    struct Suspension {
        std::vector<Point> centres;  // position courante des sections dans le repère du bateau
        Point vitesse{};
        float rotation = 0;
    };
    std::vector<Suspension> attaches;
    Point origineJet{};                               // position du bateau à la rentrée dans l'eau
    float jet = 0, vitesseJet = 0;                      // hauteur de la gerbe en m et vitesse en m/s
    double heure = 0, reste = 0;

    void orienter();
    void preparerCoque();
    float sonderCoque();
    bool preparerCale();
    bool preparerFlotteurs();
    void placerFlotteur(std::size_t i, float angle);
    void balancer(float dt);
    void embarquer(float dt, float choc, float ax, float ay);
    void niveler();
    bool libre();
    void incliner(float dt);
    void pivoter(float dt);
    void appuyer(float dt);
    void deplacer(float dt);
    void pas(float dt);
};

}  // namespace sm
