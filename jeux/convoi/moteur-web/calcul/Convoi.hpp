#pragma once
#include "Objet.hpp"
#include "Decor.hpp"
#include "Episode.hpp"
#include "Bras.hpp"
#include "Son.hpp"
#include <map>

namespace ricochet {
struct CommandesConvoi {
    // Mouvements de cette image. dx et dy sont exprimés en hauteurs de fenêtre, y vers le bas.
    float dx = 0, dy = 0, avant = 0, cote = 0;  // +1 en avant et à droite
    bool courir = false, viser = false, tirer = false, jumelles = false;
    // À transmettre une seule fois à chaque pression.
    bool sauter = false, baisser = false, allonger = false, recharger = false, soigner = false;
    int arme = -1, suivante = 0;  // indice à partir de zéro, ou déplacement +1 ou -1
    float zoom = 1;              // multiplicateur du grossissement de la lunette
    int hauteur = 0, lateral = 0; // crans demandés par les flèches dans la lunette
};

struct VueConvoi : ep::Tableau {  // phase, vie, souffle, ennemis, vehicules, tirs, touches, balles, reserve, fin…
    sm::V3 oeil{}, direction{};   // axes de l'atelier. Champ vertical = 2 * atan(1 / focale)
    float focale = 1.92f, visee = 0, grossissement = 1, distance = 0;
    int arme = 0, chargeur = 0, nombreArmes = 0;
    float reglage = 0, derive = 0;
    bool jumelles = false, lunette = false, surEnnemi = false;
    std::string nom, message;  // UTF-8
};

struct DessinConvoi {
    const Objet* objet;
    sm::Pose pose;
    const sm::Maillage* maillage;
    float echelle;
    bool main;  // arme au premier plan
};

class Convoi {
public:
    // À charger hors du fil de la fenêtre. La partie avance dès le premier appel à avancer.
    static std::unique_ptr<Convoi> ouvrir(const std::filesystem::path& ressources,
        const std::string& taille, std::wstring& erreur);
    ~Convoi();
    const std::map<std::string,std::shared_ptr<Objet>>& objets() const;
    const sm::Decor& decor() const;  // terrain et objets fixes du paysage, à préparer une fois
    const std::vector<DessinConvoi>& dessins();  // exemplaires mobiles et arme en main
    const VueConvoi& vue() const;
    void avancer(double dt, const CommandesConvoi& commandes);  // secondes réelles, 0 en pause
    void rejouer(unsigned long long graine);
    bool son(bool actif);
    // Pour la page : le monde, ce qu'on entend, et les mains du joueur avec leur avance devant l'œil.
    const sm::Simulation& monde() const;
    sm::Son& voix();
    const ep::Bras& bras() const;
    sm::V3 avance() const;
    bool enMain() const;
    const std::string& arme() const;  // l'objet qu'il a en main
private:
    Convoi();
    struct Interne;
    std::unique_ptr<Interne> in_;
};
}
