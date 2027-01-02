#include "Objet.hpp"
#include "FicheActif.hpp"
#include "Peau.hpp"
#include "Tissu.hpp"
#include "Json.hpp"
#include <array>
#include <cmath>
#include <list>
#include <mutex>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <span>

namespace ricochet {
namespace {
namespace fs = std::filesystem;

// Un identifiant de catalogue n'est pas un chemin fourni par la personne.
bool valide(const std::string& id) {
    auto debut = id.starts_with("decor/casse/") ? 12u : 0u;
    return id.size() > debut && std::all_of(id.begin() + debut, id.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

void exiger(bool ok, const wchar_t* message) {
    if (!ok) throw message;
}

std::string lire(const fs::path& nom, size_t maximum, const wchar_t* message) {
    std::ifstream f(nom, std::ios::binary | std::ios::ate);
    const auto taille = f.tellg();
    exiger(taille > 0 && uint64_t(taille) <= maximum, message);
    std::string t(size_t(taille), '\0');
    exiger(bool(f.seekg(0).read(t.data(), std::streamsize(t.size()))), message);
    return t;
}

struct Voisin {
    std::string id;
    sm::Pose place;
};

std::vector<Voisin> ensemble(const fs::path& ressources, const std::string& id, const std::string& suffixe) {
    constexpr auto erreur = L"Cet ensemble ne correspond pas au catalogue.";
    const auto actifs = ressources / "actifs";
    const auto index = actifs / "objets.json";
    sm::Json table;
    const sm::Json* groupes = nullptr;
    if (fs::is_regular_file(index)) {
        exiger(sm::Json::lire(lire(index, 16u << 20, erreur), table) && table["version"].n == 1, erreur);
        for (const auto& entree : table["objets"].l)
            if (entree["id"].t == id) { groupes = &entree["ensembles"]; break; }
    } else {
        // Avant la construction du paquet, chaque ensemble vit auprès de sa fiche.
        exiger(sm::Json::lire(lire(actifs / id / "ensembles.json", 16u << 20, erreur), table), erreur);
        groupes = &table;
    }
    exiger(groupes, erreur);
    std::vector<Voisin> voisins;
    for (const auto& groupe : groupes->l) if (groupe["id"].t == suffixe) {
        exiger(!groupe["objets"].l.empty() && voisins.empty(), erreur);
        for (const auto& entree : groupe["objets"].l) {
            const auto& nom = entree["objet"].t;
            const auto& p = entree["p"].l;
            exiger(valide(nom) && p.size() == 3, erreur);
            sm::Pose place;
            for (size_t j = 0; j < 3; ++j) {
                exiger(p[j].genre == sm::Json::Nombre && std::isfinite(p[j].n)
                        && std::abs(p[j].n) <= std::numeric_limits<float>::max(), erreur);
                place.p[j] = float(p[j].n);
            }
            voisins.push_back({nom, place});
        }
    }
    exiger(!voisins.empty(), erreur);
    return voisins;
}

// Seuls les objets complets sont réutilisés. Aucun verrou pendant la lecture du
// disque ou le calcul des coques. Une mise à jour des données invalide l'entrée.
struct Memoire {
    struct Cle {
        fs::path dossier;
        std::array<fs::file_time_type,5> dates{};
        std::array<uintmax_t,5> octets{};
        bool operator==(const Cle&) const = default;
    };
    struct Entree { Cle cle; size_t poids; std::shared_ptr<Objet> objet; };
    std::list<Entree> objets;
    std::mutex verrou;
    size_t total = 0;
    static constexpr size_t CAPACITE = 256u << 20;  // octets des tampons en mémoire CPU
    static Cle identifier(const fs::path& dossier, const fs::path& poses) {
        Cle cle{fs::absolute(dossier).lexically_normal()};
        size_t k = 0;
        for (const auto& f : {dossier/"fiche.json", dossier/"vue.bin", poses}) {
            if (fs::is_regular_file(f)) {
                cle.dates[k] = fs::last_write_time(f);
                cle.octets[k] = fs::file_size(f);
            }
            ++k;
        }
        return cle;
    }
    std::shared_ptr<Objet> retrouver(const Cle& cle) {
        std::lock_guard garde(verrou);
        for (auto i = objets.begin(); i != objets.end(); ++i) if (i->cle == cle) {
            objets.splice(objets.begin(), objets, i);
            return objets.front().objet;
        }
        return {};
    }
    void ranger(Cle cle, const std::shared_ptr<Objet>& objet) {
        size_t poids = size_t(cle.octets[0]) + size_t(cle.octets[1]);
        if (const auto& p = objet->actif.peau) poids += p->poids.size() * sizeof(sm::Poids)
            + p->points.size() * sizeof(sm::V3) + p->indices.size() * sizeof(uint32_t);
        if (poids > CAPACITE) return;
        std::list<Entree> liberes;
        std::lock_guard garde(verrou);
        for (auto i = objets.begin(); i != objets.end(); ++i) if (i->cle.dossier == cle.dossier) {
            total -= i->poids;
            liberes.splice(liberes.end(), objets, i);
            break;
        }
        objets.push_front({std::move(cle), poids, objet});
        total += poids;
        while (total > CAPACITE) {
            total -= objets.back().poids;
            liberes.splice(liberes.end(), objets, std::prev(objets.end()));
        }
    }
};

// La page et la simulation lisent le même fichier serré : sommets de 20 octets, indices globaux, puis les prises de la peau.
// Seule la peau a besoin de points ici, pour que les balles la trouvent ; le reste se dessine sans passer par ce calcul.
void geometrie(const fs::path& dossier, Objet& o, bool peau) {
    constexpr auto incomplet = L"La géométrie ne correspond pas à la fiche de l’objet.";
    if (!peau) return;
    const size_t n = o.actif.nombreSommets, m = o.actif.nombreIndices;
    const auto vue = lire(dossier / "vue.bin", 128u << 20, incomplet);
    exiger(vue.size() == n * 28 + m * 4, incomplet);
    sm::Json fiche; exiger(sm::Json::lire(lire(dossier / "vue.json", 8u << 20, incomplet), fiche), incomplet);
    float p0[3], p1[3];
    for (size_t k = 0; k < 3; ++k) { p0[k] = float(fiche["p"].l[0].l[k].n); p1[k] = float(fiche["p"].l[1].l[k].n); }
    std::vector<char> geo(n * sizeof(SommetObjet) + m * 4);
    auto* s = reinterpret_cast<SommetObjet*>(geo.data());
    for (size_t i = 0; i < n; ++i) { uint16_t q[3]; std::memcpy(q, vue.data() + i * 20, 6); for (int k = 0; k < 3; ++k) s[i].position[k] = p0[k] + (p1[k] - p0[k]) * float(q[k]) / 65535; }
    std::vector<uint32_t> ix(m); std::memcpy(ix.data(), vue.data() + n * 20, m * 4);
    auto local = [&](const sm::Maillage& t) { for (auto& g : t.groupes) for (size_t k = 0; k < g.nombreIndices; ++k) ix[g.premierIndice + k] -= t.premierSommet; };
    for (auto& p : o.actif.pieces) for (auto& t : p.niveaux) local(t);
    for (auto& t : o.actif.morceaux) local(t.maillage);
    std::memcpy(geo.data() + n * sizeof(SommetObjet), ix.data(), m * 4);
    std::string prise = "SMPEAU01"; prise.append(vue.data() + n * 20 + m * 4, n * 8);
    constexpr auto message = L"Les attaches de la peau ne correspondent pas au personnage.";
    o.actif.peau = sm::Peau::lire(o.actif, prise, geo);
    exiger(bool(o.actif.peau), message);
}
}

std::shared_ptr<Objet> chargerObjet(const fs::path& ressources, const std::string& choix,
                                   std::wstring& erreur, bool physique, bool garder) {
    erreur.clear();
    try {
        static Memoire memoire;
        const auto arobase = choix.find('@');
        const auto id = choix.substr(0, arobase);
        const bool groupe = arobase != std::string::npos;
        exiger(valide(id) && (!groupe || valide(choix.substr(arobase+1))), L"Cet identifiant d’objet est inconnu.");
        const auto dossier = ressources / "actifs" / id;
        auto poses = ressources / "episode" / "passager.json";
        if (!fs::is_regular_file(poses)) poses = ressources / "outils" / "humains" / "passager.json";
        Memoire::Cle cle;
        if (physique && garder && !groupe) {
            cle = Memoire::identifier(dossier, poses);
            if (auto pret = memoire.retrouver(cle)) return pret;
        }
        const auto texte = lire(dossier / "fiche.json", 128u << 20, L"La fiche de cet objet est introuvable.");
        auto fiche = sm::lireFicheActif(texte);
        exiger(fiche && fiche->actif.id == dossier.filename().string(), L"La fiche de cet objet est incompatible.");
        auto objet = std::make_shared<Objet>();
        objet->actif = std::move(fiche->actif);
        objet->actif.id = id;
        if (fiche->peau && fs::is_regular_file(poses))
            sm::completerPassagers(objet->actif, lire(poses, 4u << 20, L"Les places des passagers sont illisibles."));
        geometrie(dossier, *objet, fiche->peau);
        if (physique) {
            objet->type = sm::Simulation::preparer(objet->actif);
            exiger(bool(objet->type), L"Les formes de collision de cet objet sont indisponibles.");
        }
        if (groupe) {
            for (const auto& voisin : ensemble(ressources, id, choix.substr(arobase+1))) {
                auto autre = chargerObjet(ressources, voisin.id, erreur, physique, garder);
                if (!autre) return {};
                objet->voisins.push_back({std::move(autre), voisin.place});
            }
        } else if (physique && garder) memoire.ranger(std::move(cle), objet);
        return objet;
    } catch (const wchar_t* message) {
        erreur = message;
    } catch (const std::bad_alloc&) {
        erreur = L"La mémoire est insuffisante pour ouvrir cet objet.";
    } catch (const std::exception&) {
        erreur = L"Une ressource de cet objet est illisible.";
    }
    return {};
}
}
