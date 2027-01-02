#pragma once
// Les vraies prises de mondes/commun/etabli/sons : « famille-numéro.wav », une voie, 48 kHz, 16 bits. L'attaque est au tout début, crête à −1 dB.
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace etabli::son {
struct Prise { std::vector<float> x; };                          // deux zéros de garde à la fin
struct Famille {
    std::vector<Prise> v; int avant[4] = {-1, -1, -1, -1};
    const Prise* tirer(uint32_t hasard) {                        // jamais l'une des dernières jouées : quatre si la famille est grande
        const int n = int(v.size()); if (!n) return nullptr; int k = int(hasard % uint32_t(n));
        const int garde = n < 2 ? 0 : n < 6 ? 1 : n < 10 ? 2 : 4; auto vue = [&] { for (int j = 0; j < garde; ++j) if (avant[j] == k) return true; return false; };
        for (int i = 0; i < n && vue(); ++i) k = (k + 1) % n;
        for (int j = 3; j > 0; --j) avant[j] = avant[j - 1]; avant[0] = k; return &v[size_t(k)];
    }
};
class Prises {
public:
    void lire(const std::string& dossier);                       // un dossier absent laisse tout vide
    Famille* famille(const std::string& nom) { auto i = f_.find(nom); return i == f_.end() ? nullptr : &i->second; }
private:
    std::map<std::string, Famille> f_;
};
}  // namespace etabli::son
