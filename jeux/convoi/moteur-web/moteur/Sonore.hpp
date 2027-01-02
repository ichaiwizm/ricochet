#pragma once
// Le son vu du moteur : coupé tant qu'on ne l'allume pas ; `prise` le range dans un fichier au lieu de le faire entendre.
#include "Son.hpp"
#include "Sortie.hpp"
#include <chrono>
#include <cstdio>
#include <vector>
namespace sm {
struct Ciel { float pluie = 0, sable = 0; std::vector<Foudre> eclairs; };  // le temps qu'il fait, à l'oreille ; vide : beau
struct Sonore {
    Son son; Sortie sortie{son};
    bool prise = false; std::vector<float> g, d; double reste = 0, ms = 0; int images = 0, voix = 0;
    void image(const Simulation& s, V3 oeil, V3 cible, double dt, double allure, bool pause, Ciel ciel = {}) {
        if (!prise && !sortie.ouverte()) return;
        auto t = std::chrono::steady_clock::now();
        float x = cible[0] - oeil[0], y = cible[1] - oeil[1], z = cible[2] - oeil[2], l = std::max(std::sqrt(x * x + z * z), 1e-6f), L = std::max(std::sqrt(x * x + y * y + z * z), 1e-6f);
        Ambiance a = son.air(); a.vent = s.vent(oeil, s.vue()); a.pluie = ciel.pluie; a.sable = ciel.sable; son.air(a); son.foudre(std::move(ciel.eclairs));  // le même vent que l'herbe et les objets, là où est l'oreille
        son.suivre(s, {oeil, {-z / l, 0, x / l}, {x / L, y / L, z / L}}, dt, allure, pause);
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); ++images;
        if (!prise) return;
        reste += dt * Son::FREQUENCE; int n = int(reste); reste -= n;
        g.resize(g.size() + size_t(n)); d.resize(g.size());
        son.rendre(g.data() + g.size() - n, d.data() + d.size() - n, n);
        voix = std::max(voix, son.voix());
    }
    // Une fois la sortie fermée : rien de ce qui sonnait ne doit ressortir au prochain allumage.
    void finir() {
        prise = false; if (sortie.ouverte()) return;
        float a[2048], b[2048]; son.taire(); son.rendre(a, b, 2048);
    }
    bool ecrire(const char* chemin) const {
        FILE* f = std::fopen(chemin, "wb");
        if (!f) return false;
        auto e4 = [&](uint32_t x) { std::fwrite(&x, 4, 1, f); }; auto e2 = [&](uint16_t x) { std::fwrite(&x, 2, 1, f); };
        uint32_t n = uint32_t(g.size()) * 8;
        std::fwrite("RIFF", 1, 4, f); e4(36 + n); std::fwrite("WAVEfmt ", 1, 8, f); e4(16); e2(3); e2(2); e4(Son::FREQUENCE); e4(Son::FREQUENCE * 8); e2(8); e2(32); std::fwrite("data", 1, 4, f); e4(n);
        for (size_t i = 0; i < g.size(); ++i) { std::fwrite(&g[i], 4, 1, f); std::fwrite(&d[i], 4, 1, f); }
        return std::fclose(f) == 0;
    }
};
}  // namespace sm
