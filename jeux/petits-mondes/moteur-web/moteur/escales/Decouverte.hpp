#pragma once
#include "../Barque.hpp"
#include "Tableau.hpp"
#include <map>
#include <memory>
#include <set>

namespace escales {
class Regle;

// Le lieu, ses objets et la caméra continuent de vivre dans le lecteur natif.
// Ce raccord ne garde que le déroulement facultatif de la visite.
class Decouverte {
    std::unique_ptr<Regle> regle;
    std::map<std::string,std::string> anglais;
public:
    Decouverte();
    ~Decouverte();
    std::string ouvrir(const char* fichier, const JPMonde&, const char* octets,
        std::vector<JPBloc>&, JPAnimationMonde&, const Barque&);
    bool disponible() const { return bool(regle); }
    void avancer(Promenade&, const Barque&, double dt);
    void animer(Barque&,JPAnimationMonde&,double);
    std::vector<Bruit> entendre();        // depuis l'appel précédent
    double horloge(double) const;
    float roulement() const;
    std::vector<int> souvenirs() const;
    void rappeler(size_t,int);
    void placer(JPAnimationMonde&) const;
    bool agir(Promenade&, const JPAnimationMonde&, Barque&, float x, float y, float allonge);
    bool survol(const Promenade&, const JPAnimationMonde&, float x, float y, float allonge) const;
    Tableau tableau(const Promenade&, const JPAnimationMonde&, float allonge) const;
    // Le lieu apporte ses mots dans anglais.json, à côté de sa fiche. Un # y tient
    // la place d’un nombre. Une phrase absente reste en français.
    void traduire(Tableau&, std::set<std::string>* absents=nullptr) const;
};
}
