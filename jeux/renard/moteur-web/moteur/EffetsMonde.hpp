#pragma once
#include "Json.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

/// Ce qu'un lieu demande en plus dans sa fiche : `"effets": {"pieds": [1, 1, 0.6]}`. Sans demande, rien n'est calculé ni alloué.
/// Les bornes sont vérifiées par outils/catalogue.py. Les noms et leur ordre sont ceux de outils/japon/rendu/nuancier.py.
struct EffetsMonde {
    enum Rang { Pieds, Fenetres, Eau, Ecume, Reflet, Trait, Tons, Littoral, Foyers, Nombre };
    static constexpr const char* NOMS[]{"pieds", "fenetres", "eau", "ecume", "reflet", "trait", "tons", "littoral", "foyers"};
    static_assert(sizeof NOMS / sizeof *NOMS == Nombre);
    static constexpr std::size_t CONSTANTE = 45, NIVEAU = 52;
    static constexpr std::size_t constante(unsigned i) {
        return CONSTANTE + i + (CONSTANTE + i >= NIVEAU ? 1 : 0);
    }
    float valeurs[Nombre][3]{};
    std::vector<std::array<float, 12>> fenetres;                   // les vitres allumées, écrites par outils/japon/rendu/baies.py

    bool demande(Rang r) const { return valeurs[r][0] > 0 || valeurs[r][1] > 0 || valeurs[r][2] > 0; }
    bool demande() const { for (int r = 0; r < Nombre; ++r) if (demande(Rang(r))) return true; return false; }

    bool sousEau() const { return demande(Eau) || demande(Ecume); }   // il faut garder l'image d'avant l'eau

    /// Une fiche absente ne demande rien. Rend une raison si un effet est mal écrit.
    std::string ouvrir(const char* monde) {
        std::ifstream flux(std::filesystem::path(monde).parent_path() / "monde.json"); if (!flux) return {};
        sm::Json fiche; const std::string texte{std::istreambuf_iterator<char>(flux), std::istreambuf_iterator<char>()};
        if (!sm::Json::lire(texte, fiche)) return "La fiche de ce monde est illisible.";
        for (int r = 0; r < Nombre; ++r) {
            const auto& v = fiche["effets"][NOMS[r]]; if (v.genre == sm::Json::Rien) continue;
            if (v.l.size() != 3) return std::string("Un effet de ce monde est mal écrit : ") + NOMS[r];
            for (int k = 0; k < 3; ++k) valeurs[r][k] = float(v.l[k].n);
        }
        return demande(Fenetres) ? lireFenetres(monde) : std::string{};
    }

    /// Les huit plus proches de l'œil. La dernière s'éteint avant de céder sa place. Même choix que proches() dans baies.py.
    JPBaies proches(float x, float y, float z) const {
        constexpr std::size_t GARDEES = 8; constexpr float PORTEE = 45;
        JPBaies sortie{}; if (fenetres.empty()) return sortie;
        std::vector<std::pair<float, std::size_t>> loin; loin.reserve(fenetres.size());
        for (std::size_t k = 0; k < fenetres.size(); ++k) { const auto& b = fenetres[k]; loin.push_back({std::hypot(b[0] - x, b[1] - y, b[2] - z), k}); }
        const std::size_t garde = std::min(GARDEES, loin.size());
        std::partial_sort(loin.begin(), loin.begin() + std::min(GARDEES + 1, loin.size()), loin.end());
        const float bout = loin.size() > GARDEES ? std::min(PORTEE, loin[GARDEES].first) : PORTEE;
        std::size_t n = 0;
        for (std::size_t i = 0; i < garde; ++i) {
            const float force = std::clamp((bout - loin[i].first) / (.12f * bout), 0.f, 1.f); if (force <= 0) continue;
            const auto& b = fenetres[loin[i].second];
            for (int k = 0; k < 3; ++k) sortie.baie[3 * n + k] = {b[4 * k], b[4 * k + 1], b[4 * k + 2], b[4 * k + 3] * (k == 2 ? force : 1.f)};
            ++n;
        }
        sortie.combien.x = float(n);
        return sortie;
    }

private:
    std::string lireFenetres(const char* monde) {
        std::ifstream flux(std::filesystem::path(monde).parent_path() / "fenetres.json");
        sm::Json fiche; const std::string texte{std::istreambuf_iterator<char>(flux), std::istreambuf_iterator<char>()};
        if (!flux || !sm::Json::lire(texte, fiche)) return "Les fenêtres de ce monde sont illisibles.";
        for (const auto& v : fiche["fenetres"].l) {
            if (v.l.size() != 12) return "Une fenêtre de ce monde est mal écrite.";
            auto& b = fenetres.emplace_back(); for (int k = 0; k < 12; ++k) b[k] = float(v.l[k].n);
        }
        return {};
    }
};
