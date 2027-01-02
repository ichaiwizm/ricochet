#pragma once
// Les sons d'un monde où l'on se promène : de vraies prises, placées par sa fiche `sons.json`. Sans fiche, rien ne s'ouvre. Rien d'Apple.
#include <memory>
#include <string>
#include <vector>
namespace sm {
/// D'où l'on entend. Mètres, x est, y nord, z haut ; les trois axes sont ceux du regard.
struct EcouteLieu {
    float oreille[3] = {0, 0, 1.6f}, droite[3] = {1, 0, 0}, devant[3] = {0, 1, 0}, haut[3] = {0, 0, 1};
    float pieds[3] = {0, 0, 0}, vitesse = 0;      // vitesse : ce que le corps parcourt vraiment, en m/s
    bool aPied = false;
    int matiere = -1;                             // ce qu'il y a sous les pieds, un rang de `matieres()` ; -1 : on ne sait pas
};
/// Un objet animé dont la fiche se sert. `mouvement` : lequel de ses mouvements, à partir de 1.
struct AttacheLieu { std::string objet; int mouvement = 1; };
/// Où il est à cette image, et combien de périodes son mouvement a faites depuis toujours.
struct EtatAttache { float ou[3] = {}; double tours = 0; float allure = 1; };
class SonsLieu {
public:
    static constexpr int FREQUENCE = 48000;
    /// Les mots que la fiche peut mettre dans `quand`.
    static const std::vector<std::string>& moments();
    /// Les mots de `matieres`, à leur rang dans la maquette.
    static const std::vector<std::string>& matieres();
    SonsLieu(); ~SonsLieu();
    /// Lit `<monde>/sons.json` et les prises de `<monde>/../commun/sons`. Rend la raison d'un refus, vide si tout va ou s'il n'y a pas de fiche.
    /// `gestes` : les identifiants de la fiche des gestes, pour refuser un geste qui n'existe pas.
    std::string ouvrir(const std::string& monde, const std::vector<std::string>& gestes);
    bool disponible() const;
    void fermer();                                                                      // tout se tait, comme sans fiche
    const std::vector<AttacheLieu>& attaches() const;                                   // vide si aucun son ne suit un objet
    bool lesMatieres() const;                                                           // la fiche regarde-t-elle ce qu'il y a sous les pieds
    void geste(const std::string& quand, const std::string& id, const float ou[3]);     // fil du jeu
    /// L'heure du lieu, de 0 à 24 : midi 12, soir 18, heure bleue 20, nuit 22. Peut sauter d'un coup, le son passe en douceur. Jamais dite, c'est celle de la fiche.
    void heure(double);
    /// Fil du jeu, à chaque image. `etats` : un par attache, dans l'ordre d'`attaches()`.
    void suivre(const EcouteLieu&, double dt, const EtatAttache* etats = nullptr);
    void rendre(float* G, float* D, int n);                                             // fil du son : ni verrou, ni allocation
    void volume(float v);
    /// Les prises parties depuis l'ouverture, dans l'ordre : pour la vérification sur le serveur.
    struct Depart { double t; std::string fichier; float ou[3], niveau; double retard = 0; };      // niveau : dB à un mètre ; retard : ce que `t` compte de voyage ou d'attente
    std::vector<Depart>* journal = nullptr;
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace sm
