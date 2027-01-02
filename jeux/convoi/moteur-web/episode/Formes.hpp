#pragma once
// Une forme simple à la taille de chaque famille, tant que son modèle n'est pas là : des coins de matière, huit points chacun.
#include "Decor.hpp"
#include "Familles.hpp"
#include <cmath>

namespace ep {
using sm::V3;
struct Formes {
    std::vector<sm::Decor::Coque> l; int matiere = 0;
    // Une boîte : son milieu, ses côtés, tournée de `lacet` puis penchée le long de x ; `fin` : de combien le haut se resserre.
    void boite(V3 c, V3 t, float lacet = 0, float penche = 0, float fin = 1, bool feuilles = false) {
        std::vector<V3> p; for (int k = 0; k < 8; ++k) { const bool h = k & 2; const float x = (k & 1 ? .5f : -.5f) * t[0] * (h ? fin : 1), y = (h ? .5f : -.5f) * t[1], z = (k & 4 ? .5f : -.5f) * t[2] * (h ? fin : 1), a = x * std::cos(penche) - y * std::sin(penche), b = x * std::sin(penche) + y * std::cos(penche);
            p.push_back({c[0] + a * std::cos(lacet) + z * std::sin(lacet), c[1] + b, c[2] - a * std::sin(lacet) + z * std::cos(lacet)}); }
        l.push_back({std::move(p), matiere, feuilles});
    }
    void faire(const Famille& f, int n) {
        const float L = f.l, H = f.h, P = f.p, v = .5f + .5f * std::sin(n * 2.4f); const auto id = f.id; auto est = [&](auto... a) { return ((id == a) || ...); };
        if (est("barbeles", "ribard")) { for (int k = -1; k <= 1; ++k) boite({k * .46f * L, .42f * H, .2f * k * v}, {.06f, H, .06f}, 0, .1f * k); for (int k = 0; k < 5; ++k) boite({0, .15f * H + .19f * H * k, (k % 2 ? .24f : -.24f) * P * (id == "ribard" ? .3f : 1)}, {L, .025f, .025f}, .1f * (k % 3 - 1), .06f * (k % 2 ? 1 : -1)); }
        else if (est("cheval-frise")) { boite({0, .5f * H, 0}, {L, .1f, .1f}); for (int k = -1; k <= 1; ++k) { boite({k * .4f * L, .5f * H, 0}, {1.35f * H, .07f, .07f}, 1.57f, .8f); boite({k * .4f * L, .5f * H, 0}, {1.35f * H, .07f, .07f}, 1.57f, -.8f); } }
        else if (est("sacs-mur", "sacs-nid", "sacs-tas")) { const int r = std::max(1, int(H / .21f)); for (int y = 0; y < r; ++y) for (float x = -.5f * L + (y % 2 ? .25f : 0); x < .5f * L - .2f; x += .5f) boite({x + .25f, (y + .5f) * H / r, id == "sacs-nid" ? .7f - 1.4f * std::pow(2 * x / L, 2.f) : .03f * (y % 3 - 1)}, {.49f, H / r, .55f * std::min(P, 1.f)}, .05f * (y % 2 ? 1 : -1), 0, .84f); }
        else if (est("sacs-coin")) for (int y = 0; y < 5; ++y) for (int k = 0; k < 3; ++k) { boite({.5f * L - .3f - .5f * k, (y + .5f) * .21f, .5f * P - .25f}, {.49f, .21f, .45f}, 0, 0, .85f); if (k) boite({.5f * L - .3f, (y + .5f) * .21f, .5f * P - .25f - .5f * k}, {.45f, .21f, .49f}, 0, 0, .85f); }
        else if (est("planches")) { for (int k = 0; k < 4; ++k) boite({0, (k + .5f) * H / 4, 0}, {L - .02f, H / 4 - .025f, .045f}, 0, .008f * (k % 3 - 1)); for (float s : {-1.f, 1.f}) boite({s * .42f * L, .5f * H, .06f}, {.1f, H + .1f, .08f}); }
        else if (est("etai")) { for (float s : {-1.f, 1.f}) boite({s * .47f * L, .5f * H, 0}, {.12f, H, .12f}); boite({0, H - .06f, 0}, {L + .3f, .12f, .13f}); }
        else if (est("caillebotis")) { for (int k = 0; k < 9; ++k) boite({-.5f * L + (k + .5f) * L / 9, .5f * H, 0}, {.8f * L / 9, .5f * H, P}); }
        else if (est("echelle")) { for (float s : {-1.f, 1.f}) boite({s * .45f * L, .5f * H, 0}, {.07f, H, .06f}); for (int k = 0; k < 6; ++k) boite({0, .25f + k * .36f, 0}, {.9f * L, .05f, .05f}); }
        else if (est("abri")) { for (float s : {-1.f, 1.f}) boite({s * .47f * L, .45f * H, 0}, {.14f, .9f * H, P}); boite({0, .45f * H, -.45f * P}, {L, .9f * H, .12f}); boite({0, .95f * H, 0}, {1.1f * L, .2f, 1.1f * P}); }
        else if (est("bunker")) { const float e = .55f, f0 = 1.25f, f1 = 1.62f; boite({0, .5f * f0 - .3f, .5f * P - e / 2}, {L, f0 + .6f, e}); boite({0, .5f * (f1 + H), .5f * P - e / 2}, {L, H - f1, e}); for (float s : {-1.f, 1.f}) { boite({s * (.5f * L - e / 2), .5f * H - .3f, 0}, {e, H + .6f, P}); boite({s * (.25f * L + .3f), .5f * H - .3f, -.5f * P + e / 2}, {.5f * L - .6f, H + .6f, e}); boite({s * .5f * L * .55f, .5f * (f0 + f1), .5f * P - e / 2}, {.5f, f1 - f0, e}); } boite({0, H - .1f, 0}, {L + .4f, .6f, P + .4f}, 0, 0, .96f); }
        else if (est("ruine-mur", "ruine-coin")) { auto mur = [&](float o, float lacet) { const float W = id == "ruine-mur" ? L : .95f * L; float x = -.5f * W; for (int k = 0; k < 5; ++k) { const float w = W / 5, h = H * std::clamp(.95f - .17f * std::fabs(k - 1.2f - 2 * v) + .1f * std::sin(k * 5.f + n), .22f, 1.f); boite({lacet ? -.5f * L + .2f : x + w / 2, .5f * h - .2f, lacet ? x + w / 2 : o}, {w, h + .4f, .42f}, lacet, 0, .97f); x += w; } }; mur(id == "ruine-coin" ? -.5f * P + .2f : 0, 0); if (id == "ruine-coin") mur(0, 1.5708f); }
        else if (est("gravats", "eboulis", "galets")) for (int k = 0; k < 7; ++k) { const float a = 2.4f * k + n, r = .38f * std::sqrt(k / 7.f), h = H * (1 - .1f * k); boite({L * r * std::cos(a), .35f * h, P * r * std::sin(a)}, {.42f * L, h, .4f * P}, a, .15f * std::sin(a), .55f); }
        else if (est("char", "epave")) { const bool c = id == "char"; boite({0, .28f * H, 0}, {L, .42f * H, P}, 0, 0, .94f); boite({c ? -.2f : -.24f * L, .72f * H, 0}, {c ? .45f * L : .4f * L, .5f * H, .8f * P}, 0, 0, .85f); if (c) boite({.42f * L, .68f * H, 0}, {.5f * L, .16f, .16f}, 0, .06f); else for (float s : {-1.f, 1.f}) boite({.25f * L, .55f * H, s * .46f * P}, {.45f * L, .3f * H, .08f}); }
        else if (est("canon", "charrette")) { const bool c = id == "canon"; for (float s : {-1.f, 1.f}) for (int k = 0; k < 2; ++k) boite({0, .55f, s * .42f * P}, {1.1f, 1.1f, .09f}, 0, .785f * k, 1); boite({0, c ? 1.f : .9f, 0}, {c ? L : .8f * L, c ? .24f : .16f, c ? .24f : .7f * P}, 0, c ? .15f : -.08f); if (c) boite({.2f, 1.f, 0}, {.08f, 1.1f, .9f * P}, 0, .12f); else boite({.6f * L, .5f, 0}, {.8f * L, .09f, .09f}, 0, -.3f); }
        else if (est("croix")) { boite({0, .5f * H, 0}, {.09f, H, .07f}, 0, .06f * (n - 2)); boite({0, .72f * H, .01f}, {L, .09f, .06f}, 0, .06f * (n - 2)); }
        else if (est("poteau")) { boite({0, .5f * H, 0}, {.2f, H, .2f}, 0, .06f * (n - 2), .8f); boite({0, .92f * H, .1f}, {L, .1f, .1f}, 0, .06f * (n - 2)); }
        else if (est("muret")) { for (int y = 0; y < 3; ++y) for (int k = 0; k < 5; ++k) boite({-.5f * L + (k + .5f + (y % 2 ? .3f : 0) * (k < 4)) * L / 5, (y + .5f) * H / 3 - .05f, .03f * ((k + y) % 3 - 1)}, {L / 5 - .02f, H / 3, P}, 0, 0, .95f); }
        else if (est("cloture")) { for (float s : {-1.f, 0.f, 1.f}) boite({s * .47f * L, .45f * H, 0}, {.1f, H, .1f}); for (float y : {.45f, .85f}) boite({0, y * H, .06f}, {L, .1f, .04f}); }
        else if (est("pont")) { boite({0, .1f, 0}, {L, .22f, P}); for (float s : {-1.f, 1.f}) { boite({0, 1.05f, s * .47f * P}, {L, .1f, .1f}); for (int k = -2; k <= 2; ++k) boite({k * .23f * L, .6f, s * .47f * P}, {.12f, .9f, .12f}); } }
        else if (est("maison")) { const float e = .4f, m = .55f * H; boite({0, .5f * m - .5f, -.5f * P + e / 2}, {L, m + 1, e}); for (float s : {-1.f, 1.f}) { boite({s * (.5f * L - e / 2), .5f * m - .5f, 0}, {e, m + 1, P}); boite({s * (.25f * L + .28f), .5f * m - .5f, .5f * P - e / 2}, {.5f * L - .56f, m + 1, e}); }
            boite({0, m - .3f, .5f * P - e / 2}, {1.2f, .7f, e}); std::vector<V3> t; for (int k = 0; k < 8; ++k) t.push_back({(k & 1 ? .5f : -.5f) * (L + .6f), k & 2 ? H : m - .05f, (k & 4 ? .5f : -.5f) * (k & 2 ? .12f : P + .7f)}); l.push_back({std::move(t), matiere + 1, false}); }
        else if (est("couche")) boite({0, .5f * H - .1f, 0}, {L, .55f, .55f}, .05f, .03f); else if (est("souche")) boite({0, .5f * H - .1f, 0}, {.7f * L, H + .2f, .7f * P}, 0, 0, .7f);
        else if (est("brise")) { boite({0, .45f * H, 0}, {.42f, H, .4f}, 0, .05f * (n - 3), .55f); boite({.35f, .72f * H, 0}, {.9f, .13f, .13f}, n * 1.f, .7f); }
        else if (est("mort")) { boite({0, .45f * H, 0}, {.4f, H, .4f}, 0, .04f * (n - 2), .4f); for (int k = 0; k < 4; ++k) { const float a = 1.7f * k + n; boite({.8f * std::cos(a), (.55f + .1f * k) * H, -.8f * std::sin(a)}, {2, .12f, .12f}, a, .6f); } }
        else if (est("cactus")) { boite({0, .5f * H - .1f, 0}, {.42f, H, .42f}, 0, 0, .85f); boite({.45f, .5f * H, 0}, {.6f, .26f, .26f}); boite({.65f, .68f * H, 0}, {.27f, .4f * H, .27f}); boite({-.42f, .38f * H, 0}, {.5f, .24f, .24f}); boite({-.58f, .52f * H, 0}, {.25f, .32f * H, .25f}); }
        else if (est("munitions", "obus")) for (int k = 0; k < 3; ++k) boite({(k - 1) * .3f * L * (k < 2 ? 1 : 0), (k == 2 ? .75f : .25f) * H, 0}, {.5f * L, .48f * H, .75f * P}, .08f * k);
        else if (est("barque")) { boite({0, .1f, 0}, {.8f * L, .12f, .7f * P}); for (float s : {-1.f, 1.f}) boite({0, .5f * H, s * .42f * P}, {L, .7f * H, .08f}); }
        else if (f.genre == "arbre") { const bool pointu = est("sapin", "sapin-neige"), palme = est("palmier"); boite({0, .4f * H, 0}, {.36f, .9f * H, .36f}, 0, palme ? .08f : 0, .6f); ++matiere; const int e = pointu ? 4 : palme ? 1 : 2; for (int k = 0; k < e; ++k) { const float a = (k + .5f) / e; boite({pointu || palme ? 0 : (k ? -.12f : .1f) * L, H * (pointu ? .2f + .75f * a : palme ? .92f : .5f + .4f * a), 0}, {L * (pointu ? 1.05f - .8f * a : .85f), H * (pointu ? .34f : palme ? .16f : .42f), P * (pointu ? 1.05f - .8f * a : .85f)}, .6f * k + n, 0, pointu ? .35f : .6f, true); } --matiere; }
        else boite({0, .45f * H, 0}, {L * .8f, H, P * .8f}, n * 1.3f, 0, .6f, f.matiere == "feuilles");
    }
    static sm::Matiere de(std::string_view m) {
        sm::Matiere x; x.id = x.nom = "decor-" + std::string(m); x.rugosite = .9f; auto met = [&](float d, float r, V3 c) { x.densite = d; x.resistance = r; x.teinte = c; x.interieur = {1.15f * c[0], 1.12f * c[1], 1.05f * c[2]}; };
        if (m == "granit") met(2650, 2e8f, {.42f, .41f, .39f}); else if (m == "gres") met(2300, 9e7f, {.60f, .38f, .22f}); else if (m == "basalte") met(2900, 2.5e8f, {.13f, .125f, .13f}); else if (m == "bois") met(650, 4.7e7f, {.24f, .17f, .11f}); else if (m == "feuilles") met(40, 1e6f, {.16f, .26f, .08f}); else if (m == "cactus") met(850, 3e6f, {.18f, .32f, .14f});
        else if (m == "fil") met(7800, 9e8f, {.20f, .13f, .09f}); else if (m == "sable") met(1600, 3e7f, {.44f, .37f, .25f}); else if (m == "beton") met(2400, 3e8f, {.45f, .44f, .40f}); else if (m == "brique") met(1900, 1.2e8f, {.40f, .19f, .13f}); else met(7800, 1.5e9f, {.17f, .16f, .14f});
        return x;
    }
};
}  // namespace ep
