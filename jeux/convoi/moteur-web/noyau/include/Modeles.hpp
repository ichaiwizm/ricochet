#pragma once
// Les modèles posés dans un lieu : rochers, arbres, plantes, champ de bataille, bâti. Faits par outils/nature, lus dans actifs/decor (decor.json, decor.bin) ; la liste : outils/nature/liste.py.
// Un modèle a quatre finesses, de la plus proche à la plus lointaine, une seule matière et sa couleur dans ses sommets : un dessin par exemplaire et par finesse, à répéter pour des milliers d'un coup.
#include "Decor.hpp"
#include <memory>

namespace sm {
// Un sommet, dans l'ordre de `Sommet` (Partage.h) : à copier tel quel. Sa « tangente » n'en est pas une : c'est sa couleur, à ne pas tourner avec l'objet.
struct SommetModele {
    float p[3], n[3];
    float couleur[3], creux;   // linéaire, déjà peinte ; creux : 1 à l'air libre, 0 au fond d'une fente
    float souple, genre;       // souple : m dont le vent de 10 m/s le déplace (0 : rien ne bouge) ; genre : GenreModele
};
enum GenreModele { M_PIERRE, M_BOIS, M_FEUILLE, M_METAL, M_TOILE, M_BATI };   // feuille : ses faces se voient des deux côtés, sa normale est celle de sa touffe et ne se retourne jamais
struct ModeleDecor {
    std::string id, famille, nom, genre;       // genre : rocher, arbre, plante, guerre, bati
    float taille[3] = {}, milieu[3] = {}, rayon = 0;   // m ; le pied est à y = 0, il descend un peu dessous pour ne jamais flotter sur une pente
    float enfoui = 0;                          // m sous y = 0
    int abri = 0; bool casse = false;          // 0 non, 1 accroupi, 2 debout ; casse : actifs/decor/casse/<id> est le même en objet du jeu
    float mouille = 0;                         // m : jusqu'à cette hauteur il supporte d'être dans l'eau
    // ecart : de combien, m, cette finesse s'éloigne de la première : à prendre dès que ecart x pixels / distance passe sous 1.
    struct Finesse { uint32_t sommets = 0, nombreSommets = 0, indices = 0, nombreIndices = 0; float ecart = 0; } finesses[4];
    float coin[3] = {}, pas[3] = {};           // pour lire ses sommets serrés
    Actif actif;                               // son nom, sa matière et ses coques, sans image : pour `Decor::ajouter`
};
struct Modeles {
    std::vector<ModeleDecor> liste;
    bool lire(const std::string& dossier);     // actifs/decor ; faux s'il manque ou ne se lit pas ; les sommets restent dans le fichier jusqu'à `sortir`. Une fois par ouverture de l'app : qui l'appelle garde le résultat
    const ModeleDecor* trouver(const std::string& id) const;
    std::vector<const ModeleDecor*> famille(const std::string&) const;   // toutes ses variantes ; vide si elle n'existe pas (encore)
    // Les sommets et les indices d'une finesse, prêts pour la puce ; les indices partent de 0.
    void sortir(const ModeleDecor&, int finesse, std::vector<SommetModele>&, std::vector<uint32_t>&) const;
private:
    std::shared_ptr<const char> octets_; float souple_ = 1;   // decor.bin, projeté et partagé par les copies
};
}  // namespace sm
