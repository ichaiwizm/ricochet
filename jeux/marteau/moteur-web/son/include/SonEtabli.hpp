#pragma once
// Les bruits de l'établi : chaque événement de noyau/Etabli.hpp devient un choc, un frottement ou une casse, placé autour de la tête.
// Aucune image et aucune sortie : `rendre` remplit des tampons. Se compile aussi sur le serveur. Fichiers : son/etabli/*.cpp, son/Tete.cpp, noyau/Json.cpp.
#include "Etabli.hpp"
#include <memory>
#include <string>
#include <vector>
namespace etabli {
/// La caméra, dans l'espace du monde. `droite` et `haut` unitaires.
struct OreilleEtabli { V3 p{0, .45f, .6f}, droite{1, 0, 0}, haut{0, 1, 0}; };
class SonEtabli {
public:
    static constexpr int FREQUENCE = 48000;
    /// Hors du fil de l'écran. `dossier` : mondes/commun/etabli. Lit `scene.json`, les `objet.json` et `sons/`. Un fichier absent n'empêche rien : le calcul seul répond.
    explicit SonEtabli(const std::string& dossier);
    ~SonEtabli();
    /// Fil du jeu, une fois par image, juste après `Monde::avancer`. En pause, ne plus appeler `rendre` ou passer `pause`.
    void suivre(const Monde& m, const OreilleEtabli& o, bool pause = false) { suivre(Image{m.evenements(), m.pieces(), m.tenue(), m.temps(), &m}, o, pause); }
    /// Fil du son : ni verrou, ni allocation. Remplace n échantillons à gauche et à droite.
    void rendre(float* G, float* D, int n);
    void volume(float v);           // 0 à 1
    void taire();                   // après `Monde::remettre` : tout s'éteint en quelques millisecondes

    /// La même chose sans simulation, pour les fichiers d'écoute du serveur.
    struct Image { const std::vector<Evenement>& evenements; const std::vector<Piece>& pieces; const Tenue& tenue; double temps; const Monde* monde = nullptr; };
    void suivre(const Image&, const OreilleEtabli&, bool pause);
    int voix() const;               // en train de sonner
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace etabli
