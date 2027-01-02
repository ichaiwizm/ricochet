#pragma once
#include "Noyau.hpp"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace ricochet {
// Le format commun de geometrie.bin : un indice est local à son maillage.
// DrawIndexed(groupe.nombreIndices, groupe.premierIndice, maillage.premierSommet).
struct SommetObjet { float position[3], normale[3], tangente[4], uv[2]; };
static_assert(sizeof(SommetObjet) == 48);

struct Objet {
    Objet() = default;
    // Le type de Jolt garde l'adresse de l'actif, qui doit rester stable.
    Objet(const Objet&) = delete;
    Objet& operator=(const Objet&) = delete;
    sm::Actif actif;
    std::vector<SommetObjet> sommets;
    std::vector<uint32_t> indices;
    std::shared_ptr<const sm::Type> type;
    struct Voisin { std::shared_ptr<Objet> objet; sm::Pose place; };
    std::vector<Voisin> voisins;  // les autres objets d'un ensemble, avec leurs positions d'origine
};

// ressources contient actifs/<id>/actif.json. Une erreur laisse l'objet précédent intact.
std::shared_ptr<Objet> chargerObjet(const std::filesystem::path& ressources,
    const std::string& id, std::wstring& erreur, bool physique = true, bool garder = true);
}
