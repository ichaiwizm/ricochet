#pragma once
#include "PassageMobile.hpp"
#include <array>
#include <cmath>
#include <vector>

/// Les poses de qui se repose, s'écarte, attend à côté et revient, rangées bout à bout dans son fichier (`corps_suites`).
/// Une ligne par chemin, dans l'ordre de la fiche de la marche : première image de l'aller, de l'attente, du retour, puis celle qui suit la dernière. Le repos va de 0 à l'aller de la première ligne.
struct Suites {
    static constexpr float FONDU = .2f;                            // on part de n'importe où dans le repos : la pose quittée se fond dans la suivante
    std::vector<std::array<int, 4>> lignes; double cadence = 30;
    struct Pose { int i, j; float k; int q0, q1; float qk, fondu; };     // entre les images i et j ; tant que fondu < 1, mêlée à ce qui était montré entre q0 et q1

    /// `t` : l'heure du monde. À appeler une fois par image.
    Pose a(const PassageMobile::Ecart& e, double t) {
        using E = PassageMobile::Ecart;
        if (e.phase != phase_ || e.choix != choix_) {
            if (e.phase != phase_) quittee_ = montree_, debut_ = t - (e.phase == E::REPOS ? 0 : double(e.depuis)), fondre_ = e.phase == E::ALLER || e.phase == E::RETOUR;
            phase_ = e.phase; choix_ = e.choix;
        }
        const auto& l = lignes[size_t(std::min(std::max(choix_, 0), int(lignes.size()) - 1))]; const bool boucle = phase_ == E::REPOS || phase_ == E::AILLEURS;
        const int de = phase_ == E::REPOS ? 0 : l[size_t(phase_) - 1], n = (phase_ == E::REPOS ? lignes[0][0] : l[size_t(phase_)]) - de;
        const double s = boucle ? std::max(0., t - debut_) : double(e.depuis), x = boucle ? std::fmod(s * cadence, double(n)) : std::min(s * cadence, double(n - 1));
        const int i = std::min(int(x), n - 1); Pose p{de + i, de + (boucle ? (i + 1) % n : std::min(i + 1, n - 1)), float(x - i), quittee_.i, quittee_.j, quittee_.k, 1};
        if (fondre_ && s < FONDU) { const float u = float(s / FONDU); p.fondu = u * u * (3 - 2 * u); }
        montree_ = p; return p;
    }
    bool valides(int images) const { for (const auto& l : lignes) if (lignes[0][0] < 1 || l[0] < 1 || l[1] <= l[0] || l[2] <= l[1] || l[3] <= l[2] || l[3] > images) return false; return !lignes.empty(); }
private:
    PassageMobile::Ecart::Phase phase_ = PassageMobile::Ecart::REPOS; int choix_ = 0; double debut_ = 0; bool fondre_ = false; Pose montree_{0, 0, 0, 0, 0, 0, 1}, quittee_{0, 0, 0, 0, 0, 0, 1};
};
