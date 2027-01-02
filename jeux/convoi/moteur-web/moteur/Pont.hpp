#pragma once
// Du jeu vers l'épisode : ce qu'il faut lire, et comment poser la scène avec les vrais objets.
#include "Arsenal.hpp"
#include "Conduite.hpp"
#include "Mission.hpp"
#include "Soldats.hpp"
#include "../episode/Outils.hpp"
#include "Vallee.hpp"

struct Pont {
    static std::vector<std::string> objets(const ep::Reglage& r, const std::vector<ep::Arme>& armes) {
         std::vector<std::string> l{"soldat", "fusil-assaut"}; for (auto& a : armes) if (std::find(l.begin(), l.end(), a.objet) == l.end()) l.push_back(a.objet); for (auto& v : r.vehicules) if (std::find(l.begin(), l.end(), v) == l.end()) l.push_back(v);
        if (r.niveau) for (auto& v : ep::objets(*r.niveau)) if (std::find(l.begin(), l.end(), v) == l.end()) l.push_back(v);
        return l;
    }
    // `mouvements` : la table des gestes. `type` : l'objet déjà lu. `vider` : la scène et ce que l'image en garde.
    static ep::Poser poser(std::shared_ptr<const ep::Vallee> lieu, std::shared_ptr<const std::string> mouvements, std::function<ep::Modele(const std::string&)> type, std::function<void()> vider) {
        return [=](sm::Simulation& s, const ep::Reglage& r) {
            vider(); ep::Plateau p; p.type = type; p.lieu = std::const_pointer_cast<ep::Vallee>(lieu);
            const size_t n = r.vehicules.size(); std::vector<int> rang; std::vector<sm::Pose> ou;
            for (size_t i = 0; i < n; ++i) { ou.push_back(ep::Engin::place(*lieu, 8 + r.intervalle * float(n - 1 - i))); rang.push_back(s.ajouter(type(r.vehicules[i]).type, ou.back())); }
            std::shared_ptr<ep::Soldats> c = ep::soldats(s, std::span<const char>(*mouvements)); const ep::Modele homme = type("soldat"), arme = type("fusil-assaut"); const ep::Engin* avant = nullptr;
            for (size_t i = 0; i < n; ++i) {
                auto v = std::make_shared<ep::Engin>(s, rang[i], *lieu, avant); avant = v.get(); p.vehicules.push_back(v);
                for (int k = 0; k < r.soldats[i]; ++k) if (const int q = c ? c->ajouterABord(homme, arme, rang[i], k == 0 ? ep::Place::Conducteur : k == 1 ? ep::Place::Passager : ep::Place::Banc, std::max(0, k - 2)) : -1; q >= 0) p.soldats.push_back({q, int(i), k == 0});
            }
            p.corps = c; return p;
        };
    }
};
