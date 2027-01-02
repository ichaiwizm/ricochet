#pragma once
// Les haut-parleurs du Mac. Rien ne s'ouvre et rien ne sort tant que `ouvrir` n'est pas appelé.
#include <memory>
namespace sm {
class Son;
class Sortie {
public:
    explicit Sortie(Son&);
    ~Sortie();
    bool ouvrir();
    void fermer();
    bool ouverte() const;
    struct Latence { double tampon = 0, appareil = 0, traitement = 0, image = 0; double total() const { return tampon + appareil + traitement + image; } };  // ms
    static Latence latence();  // lue sur l'appareil choisi, sans l'ouvrir
private:
    struct Interne; std::unique_ptr<Interne> in_;
};
}  // namespace sm
