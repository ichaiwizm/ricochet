#pragma once
// L'établi : prendre un outil, le soulever, frapper, marquer, planter, arracher, casser. Aucune image ni aucun son ici.
// Mètres, kilos, secondes, joules. Y vers le haut, dessus de l'établi à y = 0. Repère direct.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace etabli {
struct V3 { float x = 0, y = 0, z = 0; };
struct Q { float x = 0, y = 0, z = 0, w = 1; };
struct Pose { V3 p; Q q; };

enum class Matiere : uint8_t { Acier, Frene, Pin, Chene, TerreCuite, Verre, FerBlanc, Autre };

/// Les gestes, dans l'espace du monde. La fenêtre les remplit, la simulation en tire une main de force limitée.
struct Commande {
    V3 oeil, vers{0, 0, -1};          // rayon du pointeur, `vers` unitaire
    V3 droite{1, 0, 0}, haut{0, 1, 0};  // repère de la caméra
    bool appui = false;               // bouton principal tenu : saisir ce qui est dessous, ou lever puis abattre l'outil tenu
    bool tourner = false;             // bouton secondaire tenu : tourner l'objet dans la main
    float dx = 0, dy = 0;             // déplacement du pointeur depuis l'image précédente, en part de la hauteur de l'image
    float approche = 0;               // molette ou pincement : éloigner, rapprocher la main
    bool retourner = false;           // une image : passer de la frappe à la griffe
    bool lacher = false;              // une image : ouvrir la main
    bool annuler = false;             // une image : rabaisser l'outil levé sans frapper
    bool reposer = false;             // une image : remettre l'outil à sa place, doucement
};

/// Une pièce rigide à l'image. `forme` désigne une forme du fichier de l'objet ou une forme née pendant le jeu.
struct Piece { uint32_t id; uint32_t forme; Pose pose; bool visible = true; };

/// Une forme née ou changée pendant le jeu : planche fendue, clou tordu, tesson, boîte enfoncée.
struct Sommet { V3 p, n; float u, v; V3 t; float libre = 0; };  // t : fil du bois ou sens du brossage ; libre : épaisseur locale du verre, en mètres
static_assert(sizeof(Sommet) == 48);                       // même rangement que objet.bin
struct Lot { uint32_t debut, nombre; std::string matiere; };  // indices, puis « objet/matiere »
struct Forme { uint32_t id = 0, version = 0; std::vector<Sommet> sommets; std::vector<uint32_t> indices; std::vector<Lot> lots; };

/// Le relief gravé par les coups dans une face plane, en mètres, négatif vers la matière. Lu à la fois par la physique et l'image.
struct Relief {
    uint32_t piece = 0, version = 0; int largeur = 0, hauteur = 0; float pas = .00025f;
    V3 origine, u, v;                                       // coin, puis axes unitaires, dans le repère de la pièce
    std::vector<float> creux; std::vector<uint8_t> ecrase;  // fibre écrasée 0..255 : elle fonce et devient lisse
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;                     // zone changée depuis la version précédente, x1 et y1 exclus
};

enum class Genre : uint8_t { Choc, Frotte, Enfonce, Tord, Fend, Casse, Arrache, Saisit, Pose };
struct Evenement {
    Genre genre; double t; V3 p, n; Matiere a, b; uint32_t pieceA, pieceB;
    float vitesse, energie, impulsion, duree;  // m/s, J dissipés, N·s, s de contact
    float profondeur;                          // clou enfoncé ou marque, en mètres
};

struct Survol { bool vise = false; uint32_t piece = 0; std::string verbe; V3 p; };
struct Tenue { bool tient = false; uint32_t piece = 0; Pose main; float leve = 0, force = 0; bool griffe = false, retournable = false; };  // retournable : l'outil a un second côté utile

class Monde {
public:
    explicit Monde(const std::string& dossier);  // mondes/commun/etabli
    ~Monde();
    void avancer(double dt, const Commande&);    // pas interne fixe, indépendant des images
    void remettre();                             // tout comme au départ
    double temps() const;
    float interpolation() const;
    const std::vector<Piece>& pieces() const;    // toutes celles de scene.json, fixes comprises, déjà interpolées à l'instant de l'image
    const Forme* forme(uint32_t id) const;       // seulement celles nées ou changées en jeu
    const std::vector<Relief>& reliefs() const;
    const std::vector<Evenement>& evenements() const;  // depuis le dernier `avancer`
    Survol survol() const;
    Tenue tenue() const;
private:
    struct Dedans; std::unique_ptr<Dedans> d;
};
}  // namespace etabli
