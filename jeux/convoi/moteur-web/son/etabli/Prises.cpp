#include "Prises.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include "Chemin.hpp"
#include <iterator>
namespace etabli::son {
void Prises::lire(const std::string& dossier) {
    std::error_code e; std::vector<std::filesystem::path> l;
    for (auto& f : std::filesystem::directory_iterator(sm::cheminUTF8(dossier), e)) if (f.path().extension() == ".wav") l.push_back(f.path());
    std::sort(l.begin(), l.end());
    for (auto& chemin : l) {
        std::ifstream f(chemin, std::ios::binary); const std::vector<char> o((std::istreambuf_iterator<char>(f)), {});
        if (o.size() < 44 || std::memcmp(o.data(), "RIFF", 4) || std::memcmp(o.data() + 8, "WAVE", 4)) continue;
        Prise p; bool bon = false;
        for (size_t i = 12; i + 8 <= o.size();) {
            uint32_t n; std::memcpy(&n, &o[i + 4], 4); const char* d = o.data() + i + 8; const size_t reste = o.size() - i - 8;
            if (!std::memcmp(&o[i], "fmt ", 4) && n >= 16 && reste >= 16) {
                uint16_t genre, voies, bits; uint32_t f0; std::memcpy(&genre, d, 2); std::memcpy(&voies, d + 2, 2); std::memcpy(&f0, d + 4, 4); std::memcpy(&bits, d + 14, 2);
                bon = genre == 1 && voies == 1 && f0 == 48000 && bits == 16;
            } else if (!std::memcmp(&o[i], "data", 4) && bon) {
                const size_t k = std::min<size_t>(n, reste) / 2; p.x.resize(k + 2);
                for (size_t j = 0; j < k; ++j) { int16_t s; std::memcpy(&s, d + 2 * j, 2); p.x[j] = float(s) / 32768; }
            }
            if (n > reste) break; i += 8 + n + (n & 1);
        }
        const std::string nom = chemin.stem().string(); const size_t t = nom.rfind('-');
        if (p.x.size() > 16 && t != std::string::npos) f_[nom.substr(0, t)].v.push_back(std::move(p));
    }
    // Dix prises à la même crête ne sont pas aussi fortes : on égalise ce qui s'entend, les 80 premières millisecondes, et toutes poussent d'abord du même côté que les notes calculées.
    for (auto& [_, g] : f_) {
        std::vector<float> forces; auto force = [](const Prise& p) { double s = 0; const size_t n = std::min<size_t>(p.x.size(), 3840); for (size_t i = 0; i < n; ++i) s += double(p.x[i]) * p.x[i]; return float(std::sqrt(s / 3840) + 1e-5); };
        for (auto& p : g.v) forces.push_back(force(p));
        std::vector<float> rang = forces; std::nth_element(rang.begin(), rang.begin() + long(rang.size() / 2), rang.end()); const float milieu = rang[rang.size() / 2];
        for (size_t i = 0; i < g.v.size(); ++i) {
            auto& x = g.v[i].x; const auto haut = std::max_element(x.begin(), x.begin() + long(std::min<size_t>(x.size(), 96)), [](float a, float b) { return std::fabs(a) < std::fabs(b); });
            const float k = std::clamp(std::pow(milieu / forces[i], .6f), .5f, 1.2f) * (*haut < 0 ? -1.f : 1.f); for (float& v : x) v *= k;
        }
    }
}
}  // namespace etabli::son
