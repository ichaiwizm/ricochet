#pragma once
#include "Encre.h"
#include <algorithm>
#include <cmath>

// Un habitant lève les yeux vers qui lui parle ou passe près de lui, puis reprend.
// La prise garde son mouvement : on ajoute seulement ce qui manque à la tête, puis au
// haut du corps quand la tête ne suffit pas. Mètres, secondes, radians ; avant du dessin -Y.
struct RegardHabitant {
    // Données de la maquette. Un masque nul laisse la prise telle quelle.
    JPUInt tete = 0, haut = 0;       // os tournés, un bit par os ; « haut » comprend la tête
    float y = 0, z = 0;              // base du crâne dans le dessin

    static constexpr float COU = 1.13f, SITE = .52f, TRONC = .58f, AISE = .42f;
    static constexpr float PRES = 2.7f, LOIN = 3.9f, DERRIERE = 1.95f;
    static constexpr float PIEDS = 1.35f;   // au-delà, celui qui parle debout se tourne tout entier

    bool actif() const { return tete; }

    /// Les trois mots libres de l'en-tête d'un acteur : tête, haut du corps, base du crâne en millimètres.
    bool lire(const JPUInt* mots, unsigned os) {
        tete = mots[0]; haut = mots[1];
        y = float(std::int16_t(mots[2] & 0xffff)) * .001f; z = float(mots[2] >> 16) * .001f;
        if (!tete) return !haut && !mots[2];
        if (os < 32 && ((tete | haut) >> os)) return false;
        return z > 0 && z < 3 && std::abs(y) < 1 && (!haut || (haut & tete) == tete);
    }

    /// `oeil` est donné dans le repère du personnage. Une image relue ne fait pas avancer le regard.
    void tourner(double t, bool parle, bool present, JPVec4 oeil, unsigned n, JPRigide* os) {
        using namespace jpMouvement;
        if (!tete) return;
        const float dt = t < precedent ? 0.f : float(std::min(t - precedent, .1));
        if (t < precedent) { lacet = site = tronc = pieds = Angle{}; reste = repos = 0; proche = false; }
        precedent = t;
        const JPRigide& h = os[premier(tete)];
        const JPVec4 cou{jpLigne(h.x, JPVec4{0,y,z,1}), jpLigne(h.y, JPVec4{0,y,z,1}), jpLigne(h.z, JPVec4{0,y,z,1}), 1};
        const float ici = std::atan2(-h.x.y, h.y.y), niveau = std::atan2(-h.z.y, std::hypot(h.x.y, h.y.y));
        const float x = oeil.x - cou.x, v = oeil.y - cou.y, d = std::hypot(x, v);
        const float vers = std::atan2(x, -v), monte = std::atan2(oeil.z - cou.z * 1.07f, std::max(.15f, d));
        float ecart = std::remainder(vers - ici, TOUR);
        // Derrière lui, il garde l'épaule par laquelle il a commencé.
        const float deja = lacet.a + tronc.a + pieds.a;
        if (std::abs(ecart) > 2.5f && std::abs(deja) > .15f && (ecart > 0) != (deja > 0)) ecart -= std::copysign(TOUR, ecart);

        const bool visible = present && std::abs(monte) < .95f;
        repos = std::max(0.f, repos - dt);
        if (d > LOIN) proche = false;
        if (parle) { reste = .9f; repos = 9; proche = true; }
        else if (reste > 0) { reste -= dt; if (reste <= 0) repos = std::max(repos, 7.f); }
        else if (visible && d < PRES && repos <= 0 && !proche && std::abs(ecart) < DERRIERE) { reste = 2.9f; proche = true; }
        const bool regarde = parle || (reste > 0 && visible && std::abs(ecart) < 2.5f);

        float b = 0, l = 0, s = 0, q = 0;
        if (regarde) {
            if (haut && parle) {
                q = std::copysign(std::max(0.f, std::abs(ecart) - PIEDS), ecart);
                const float reste = ecart - pieds.a;
                b = std::copysign(std::clamp(std::abs(reste) - AISE, 0.f, TRONC), reste);
            }
            const JPRigide& r = os[premier(haut ? haut : tete)];
            const float buste = haut ? std::atan2(-r.x.y, r.y.y) : 0.f, pose = std::remainder(ici - buste, TOUR);
            l = std::clamp(pose + ecart - pieds.a - tronc.a, -COU, COU) - pose;
            s = std::clamp(monte, -SITE, SITE) - niveau;
        }
        // La tête part, le buste suit plus lentement, puis les pieds.
        pieds.suivre(q, 3.6f, dt); tronc.suivre(b, 3.6f, dt); lacet.suivre(l, 7.f, dt); site.suivre(s, 6.2f, dt);
        if (std::abs(pieds.a) + std::abs(tronc.a) + std::abs(lacet.a) + std::abs(site.a) < 1e-5f) return;
        const JPVec4 pivot{cou.x, cou.y, 0, 0};
        const auto corps = rotation(JPVec4{0,0,1,0}, pivot, pieds.a);
        const auto buste = suite(rotation(JPVec4{0,0,1,0}, JPVec4{}, tronc.a), corps);
        const float face = ici + pieds.a + tronc.a + lacet.a;
        const JPVec4 c{jpLigne(buste.x, cou), jpLigne(buste.y, cou), jpLigne(buste.z, cou), 1};
        const auto crane = suite(rotation(JPVec4{-std::cos(face), -std::sin(face), 0, 0}, c, site.a),
                                 suite(rotation(JPVec4{0,0,1,0}, c, lacet.a), buste));
        for (unsigned k = 0; k < n; ++k) {
            if (k < 32 && tete >> k & 1) os[k] = suite(crane, os[k]);
            else if (k < 32 && haut >> k & 1) os[k] = suite(buste, os[k]);
            else if (pieds.a) os[k] = suite(corps, os[k]);
        }
    }

    /// Ce qui sépare le visage de ce point, en radians.
    float ecart(JPVec4 oeil, const JPRigide* os) const {
        if (!tete) return TOUR;
        const JPRigide& h = os[premier(tete)];
        const JPVec4 v{oeil.x - jpLigne(h.x, JPVec4{0,y,z,1}), oeil.y - jpLigne(h.y, JPVec4{0,y,z,1}), oeil.z - jpLigne(h.z, JPVec4{0,y,z,1}) - z * .07f, 0};
        return std::acos(std::clamp(-(v.x * h.x.y + v.y * h.y.y + v.z * h.z.y) / std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z), -1.f, 1.f));
    }

private:
    static constexpr float TOUR = 6.28318530717958647692f;
    // Ressort amorti résolu exactement : même regard à 12 comme à 180 images par seconde.
    struct Angle {
        float a = 0, v = 0;
        void suivre(float but, float w, float dt) {
            const float e = std::exp(-w * dt), x = a - but, b = v + w * x;
            a = but + (x + b * dt) * e; v = (v - w * b * dt) * e;
        }
    };
    static unsigned premier(JPUInt m) { unsigned k = 0; while (!(m >> k & 1)) ++k; return k; }

    Angle lacet, site, tronc, pieds;
    double precedent = -1e9;
    float reste = 0, repos = 0;
    bool proche = false;
};
