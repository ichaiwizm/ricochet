#pragma once
// Ce que chaque chose de l'établi sait chanter, selon sa taille, ses appuis et l'endroit touché. Des notes, jamais un fichier.
#include "Voix.hpp"
namespace etabli::son {
enum class Nature : uint8_t { Autre, Marteau, Clou, Planche, Billot, Etabli, Enclume, Brique, Bocal, Boite, Tesson, Gravat, Copeau };
struct Chose {
    Nature nature = Nature::Autre; Matiere matiere = Matiere::Autre; V3 bas, haut; float masse = 0; Pose pose; std::string objet;
    V3 taille() const { return {haut.x - bas.x, haut.y - bas.y, haut.z - bas.z}; }
    float volume() const { auto t = taille(); return t.x * t.y * t.z; }
};
V3 chezLui(const Chose&, V3 monde);                              // le point touché, dans le repère de l'objet
/// `ou` : dans le repère de l'objet. `fort` : crête d'un bon coup. Le corps reçoit ce qui tient dans ses places libres.
void corpsDe(Corps&, const Chose&, V3 ou, float fort, float tenue, Hasard&);
void corpsDuMarteau(Corps&, float fort, float tenue, bool parLeBois, Hasard&);   // tenue : 0 posé ou en l'air, puis 0,3 à 1 selon la poigne
void corpsDuClou(Corps&, float sorti, float longueur, float fort, bool tordu, Hasard&);
void corpsDeLEtabli(Corps&, V3 ou, float fort, int combien, Hasard&);
float contact(const Chose& a, const Chose& b, bool parLeBois, float vitesse);    // s, durée de la demi-sinus
}  // namespace etabli::son
