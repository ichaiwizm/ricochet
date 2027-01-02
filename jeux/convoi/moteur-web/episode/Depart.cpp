#include "Depart.hpp"
#include "Conduite.hpp"
#include <algorithm>

namespace ep {
std::vector<std::string> objets(const Reglage& r) {
    std::vector<std::string> l{SOLDAT, ARME}; if (r.niveau) for (auto& a : objets(*r.niveau)) if (std::find(l.begin(), l.end(), a) == l.end()) l.push_back(a);
    for (auto& v : r.vehicules) if (std::find(l.begin(), l.end(), v) == l.end()) l.push_back(v); return l;
}
Poser depart(std::shared_ptr<const Vallee> lieu, std::shared_ptr<const std::string> mouvements, std::function<Modele(const std::string&)> type, std::function<void(sm::Simulation&)> vider, std::function<void(V3, float)> voir) {
    return [=](sm::Simulation& s, const Reglage& r) {
        vider(s); Plateau p; p.type = type; p.lieu = std::const_pointer_cast<Vallee>(lieu);
        std::shared_ptr<Soldats> c = soldats(s, std::span<const char>(*mouvements), voir); p.corps = c;
        const size_t n = r.vehicules.size(); std::vector<int> rang; const Engin* avant = nullptr;
        for (size_t i = 0; i < n; ++i) rang.push_back(s.ajouter(type(r.vehicules[i]).type, Engin::place(*lieu, 8 + r.intervalle * float(n - 1 - i))));
        for (size_t i = 0; i < n; ++i) {
            auto v = std::make_shared<Engin>(s, rang[i], *lieu, avant); avant = v.get(); p.vehicules.push_back(v);
            for (int k = 0; k < r.soldats[i]; ++k) if (const int q = c->ajouterABord(type(SOLDAT), type(ARME), rang[i], k == 0 ? Place::Conducteur : k == 1 ? Place::Passager : Place::Banc, std::max(0, k - 2)); q >= 0) p.soldats.push_back({q, int(i), k == 0});
        }
        return p;
    };
}
}  // namespace ep
