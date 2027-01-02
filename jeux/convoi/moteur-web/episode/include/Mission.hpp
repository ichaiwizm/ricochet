#pragma once
// La partie : elle pose la scène, donne à chaque soldat ce qu'il peut voir et entendre, compte, et dit quand c'est gagné ou perdu.
#include "Cerveau.hpp"
#include "Niveau.hpp"
#include "Soldats.hpp"
#include <functional>

namespace ep {
// Une scène posée, prête à jouer. Le premier soldat de chaque véhicule en est le conducteur.
struct Plateau {
    std::shared_ptr<Lieu> lieu;
    std::shared_ptr<Corps> corps;
    std::vector<std::shared_ptr<Vehicule>> vehicules;
    std::vector<Soldat> soldats;            // les ennemis ; le rang ici est celui de `section()`
    std::function<Modele(const std::string&)> type;  // de quoi en ajouter en route ; un niveau en a besoin
};
using Poser = std::function<Plateau(sm::Simulation&, const Reglage&)>;  // vide la simulation, y pose tout, à l'arrêt au bout de la route

class Episode {
public:
    Episode(sm::Simulation&, Poser, Reglage, uint64_t graine = 1);
    ~Episode();
    void demarrer();                        // pose la scène et lance le convoi
    void rejouer(uint64_t graine);          // la même chose, une autre partie ; la même graine : la même partie
    // Tout se joue au pas de la physique, par Simulation::aChaquePas : que l'image soit rapide ou lente, la partie est la même.
    void avancer(double dt, double budgetMs = 1e9);
    void finir();                           // se retire de la simulation

    // Le joueur.
    const sm::Tir* tirer(V3 depuis, V3 vers, const sm::Projectile&, int arme = -1);  // nul : chargeur vide, ou en train de recharger
    void aTire(int combien = 1);            // les derniers tirs de la simulation sont les siens : un seul coup, même de neuf plombs
    void explose(V3 ou);                    // sa roquette ou sa grenade vient d'éclater là : ceux qu'elle couche lui sont comptés
    void placer(const Presence&);           // où il est, avant chaque `avancer` ; jamais appelé : couché à son poste
    const Presence& presence() const;
    bool soigner();                         // faux : rien pour, déjà en train, ou il va bien
    void munitions(int balles, int reserve, bool recharge, bool vide);  // il compte lui-même : celles de l'arme en main ; vide : plus rien dans aucune
    bool recharger();
    void aplatir(bool);                     // derrière sa crête : rien ne le touche, il ne voit rien
    void retenir(bool);                     // son souffle
    V3 oeil() const;

    // Un niveau (Reglage::niveau) : le changer pendant qu'il se joue. Faux : rien n'a changé, `fautes` dit pourquoi.
    bool changer(const std::string& json, std::string& fautes, std::string& manque);
    const Niveau* niveau() const;           // tel qu'il est maintenant ; nul : le convoi
    const std::vector<Mine>& mines() const;
    const Climat& climat() const;           // le temps qu'il fait : climat().a(heure()) ; vide sans météo dite
    const class Foule* foule() const;       // nul sans niveau, ou tant que les hommes sont tous de vrais corps

    bool ennemiVise(V3 oeil, V3 vers, float loin) const;  // un ennemi en vie sur ce trait, jusqu'à cette distance ; lu dans le même état que le compte des morts
    const std::vector<Appel>& appels() const;       // ceux des trois dernières secondes
    const std::vector<struct Trait>& traces() const; // une par vraie balle qui n'est pas du joueur, dans un niveau comme au convoi : ce qu'on en voit ; celles des deux dernières secondes
    double maintenant() const;              // l'heure de ces listes : celle de la simulation

    const Tableau& tableau() const;
    const Section* section() const;
    const Plateau& plateau() const;
    const Reglage& reglage() const;
    double heure() const;                   // s depuis le début
    static constexpr float TOUCHE = .30f;   // m du corps du joueur, couché
    static constexpr float BUSTE = .24f, CRANE = .15f, JAMBES = .15f;  // m de son axe, debout ou à genoux
private:
    struct Dedans; std::unique_ptr<Dedans> d_;
};
}  // namespace ep
