// La page joue elle-même les échantillons : ici la sortie n'est qu'un interrupteur.
#include "Sortie.hpp"
#include "Son.hpp"
namespace sm {
struct Sortie::Interne { bool ouverte = false; };
Sortie::Sortie(Son&) : in_(std::make_unique<Interne>()) {}
Sortie::~Sortie() = default;
bool Sortie::ouvrir() { return in_->ouverte = true; }
void Sortie::fermer() { in_->ouverte = false; }
bool Sortie::ouverte() const { return in_->ouverte; }
Sortie::Latence Sortie::latence() { return {}; }
}
