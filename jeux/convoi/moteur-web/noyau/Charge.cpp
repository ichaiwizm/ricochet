#include "Solidite.hpp"
#include "Chacune.hpp"
#include <cmath>
#include <map>

// L'énergie d'une charge posée à côté de ce qu'elle doit briser : la scène est copiée hors image et l'explosion y est vraiment jouée.
namespace sm {
double energiePour(const Simulation& s, V3 p, const std::vector<int>& vises) {
    struct Copie { std::shared_ptr<const Type> type; Pose pose; float echelle; bool vise; };
    std::vector<Copie> scene; double loin = 0; bool un = false;
    const auto tient = s.ensembles();
    for (size_t e = 0; e < s.exemplaires().size(); ++e) {
        std::map<int, double> m; double total = 0, gros = 0; int g = -1; float r = 0;
        for (size_t i = 0; i < s.grains().size(); ++i) if (s.grains()[i].exemplaire == int(e)) {
            total += s.grains()[i].masse; if (tient[i] < 0) continue;
            if (double x = m[tient[i]] += s.grains()[i].masse; x > gros) { gros = x; if (g < 0 || s.masse(s.corps(int(i))) > s.masse(s.corps(g))) g = int(i); }
            V3 q = s.positionTete(int(i)); r = std::max(r, std::hypot(q[0] - p[0], q[1] - p[1], q[2] - p[2]));
        }
        if (g < 0 || gros < CASSE * total) continue;  // déjà cassé : il n'y a plus rien à y doser
        const bool v = std::find(vises.begin(), vises.end(), int(e)) != vises.end();
        scene.push_back({s.exemplaires()[e].type, s.pose(g), s.exemplaires()[e].echelle, v}); if (v) { un = true; loin = std::max(loin, double(r)); }
    }
    if (!un) return 0;
    auto tous = [&](double E) {
        Simulation m; std::vector<int> v;
        for (auto& c : scene) if (int e = m.ajouter(c.type, c.pose, c.echelle); e >= 0 && c.vise) v.push_back(e);
        m.exploser(p, float(E)); m.avancer(loin / 340 + .008);
        const auto t = m.ensembles();
        for (int e : v) {
            std::map<int, double> bout; double total = 0, gros = 0;
            for (size_t i = 0; i < t.size(); ++i) if (m.grains()[i].exemplaire == e) { total += m.grains()[i].masse; if (t[i] >= 0) gros = std::max(gros, bout[t[i]] += m.grains()[i].masse); }
            if (gros >= (CASSE - .02) * total) return false;  // why: l'onde chasse bien plus qu'elle n'émiette ; réduire en miettes de côté demande quarante fois l'énergie qui casse, et tout part à cent mètres
        }
        return true;
    };
    // Sept énergies à la fois, trois tours : la plus petite qui suffit, à 5 % près.
    double lo = 0, hi = std::log(CHARGE_MAX);
    for (int tour = 0; tour < 3; ++tour) {
        bool ok[7]; const double pas = (hi - lo) / 8;
        chacune<1>(7, [&](size_t k) { ok[k] = tous(std::exp(lo + pas * double(k + 1))); });
        int k = 0; while (k < 7 && !ok[k]) ++k;
        hi = lo + pas * (k + 1); lo = hi - pas;
    }
    return std::exp(hi);
}
}  // namespace sm
