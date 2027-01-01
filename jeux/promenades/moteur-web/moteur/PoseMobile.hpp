#pragma once
#include "Encre.h"
#include "Promenade.hpp"

// Le même découpage isole les pièces tenues à pied et celles des maquettes interactives.
namespace poseMonde {
/// Étendre une boîte à ce qu'un bloc contient, dans le dessin de l'objet. Faux si le fichier est incohérent.
inline bool etendre(const JPMonde& m, const char* o, const JPBloc& b, P3& bas, P3& haut) {
    const auto point = [&](float x, float y, float z, float r) {
        bas = {std::min(bas.x, x-r), std::min(bas.y, y-r), std::min(bas.z, z-r)};
        haut = {std::max(haut.x, x+r), std::max(haut.y, y+r), std::max(haut.z, z+r)};
    };
    const uint64_t fin = uint64_t(b.premier[0]) + b.nombre[0];
    if (b.type == JPTraits) {
        if (fin > m.traits.nombre) return false;
        const auto* t = reinterpret_cast<const JPTrait*>(o + m.traits.octet);
        for (uint64_t i = b.premier[0]; i < fin; ++i) for (const auto& p : {t[i].a, t[i].b}) point(p.x, p.y, p.z, t[i].a.w);
        return true;
    }
    if (fin > m.indices.nombre) return false;
    const auto* v = reinterpret_cast<const JPSommet*>(o + m.sommets.octet);
    const auto* l = reinterpret_cast<const JPUInt*>(o + m.indices.octet);
    for (uint64_t i = b.premier[0]; i < fin; ++i) { if (l[i] >= m.sommets.nombre) return false; point(v[l[i]].x, v[l[i]].y, v[l[i]].z, 0); }
    return true;
}
inline bool contient(const JPBloc& b, int pose) { return uint32_t(pose) >= b.premierePose && uint32_t(pose) - b.premierePose < b.poses; }
inline P3 milieu(P3 a, P3 b) { return (a + b)*.5f; }

/// Rendre une pose mobile : elle quitte le groupe de ses voisines, sa boîte passe dans son propre repère.
inline bool detacher(const JPMonde& m, const char* o, int pose, std::vector<JPBloc>& blocs, JPAnimationMonde& jeu) {
    std::vector<JPBloc> suivants; suivants.reserve(blocs.size() + 4);
    for (const auto& b : blocs) {
        if (!contient(b, pose)) { suivants.push_back(b); continue; }
        const uint32_t rang = uint32_t(pose) - b.premierePose;
        JPBloc part = b;
        if (rang) { part.poses = rang; suivants.push_back(part); }
        part.premierePose = uint32_t(pose) + 1; part.poses = b.poses - rang - 1;
        if (part.poses) suivants.push_back(part);
        P3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f};
        if (!etendre(m, o, b, bas, haut)) return false;
        const P3 c = milieu(bas, haut), d = (haut - bas)*.5f;
        part = b; part.premierePose = uint32_t(pose); part.poses = 1;
        part.centre = JPVec4{c.x, c.y, c.z, Promenade::norme(d)};
        part.demi = JPVec4{d.x, d.y, d.z, jeu.poses[size_t(pose)].base.w};
        suivants.push_back(part);
    }
    blocs = std::move(suivants);
    jeu.animations.push_back({JPUInt(jeu.mouvements.size()), 0, JPUInt(pose), 0});
    jeu.mobiles.push_back({jpMouvement::identite(), jpMouvement::identite(), {}});
    jeu.parPose[size_t(pose)] = JPUInt(jeu.animations.size());
    return true;
}
}
