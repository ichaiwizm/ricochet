#pragma once
// Ce qui roule ou marche dans un lieu barre le passage au promeneur : un train, quelqu'un, un chat. Mètres, secondes, degrés. Rien d'Apple ici : se vérifie sur le serveur.
// Personne n'est jamais enfermé : on peut toujours s'éloigner de ce qui vient, et celui qui reste sur la voie est poussé au bord avant le train.
#include "Promenade.hpp"
struct PassageMobile {
    static constexpr float PRESSE = 1.5f;                    // à moins de ce temps, celui qui est sur la route en est poussé
    struct Cle { float t, x, y, cap; };                      // en boucle, le trajet reprend au début après la dernière clé
    /// Un chat qui laisse passer : il se lève quand on approche, va s'asseoir à côté, et revient quand on est loin depuis un moment.
    struct Chemin { std::vector<Cle> aller, retour; };
    struct Ecart {
        std::vector<Chemin> chemins; float declenche = 2, relache = 4.5f, calme = 5;         // mètres, mètres, secondes ; le chemin libre qui sort le mieux de la route est pris
        enum Phase { REPOS, ALLER, AILLEURS, RETOUR } phase = REPOS; int choix = 0; float depuis = 0, loin = 0, avant = 1e9f;      // choix et depuis : quel chemin, et les secondes dans la phase, pour choisir la pose
    };
    struct Mobile {
        std::vector<Cle> trajet; float l = .2f, w = .2f;     // demi-longueur selon le cap, demi-largeur
        float avance = 0;                                    // combien de temps d'avance la place est gardée libre
        bool pousse = false, boucle = true;                  // sans boucle, il reste où finit son trajet
        Ecart ecart{};                                       // vide : il ne s'écarte pas
    };
    std::vector<Mobile> tous; double t = 0; P3 corps{};      // à mettre à jour avant chaque pas
    // Le trajet libre du personnage n'est plus un obstacle. Les chats gardent
    // leur rang dans le paquet, aussi utilisé pour choisir leur animation.
    int pilote = -1;
    P3 origine{};
    bool attend = false;
    P3 dernier{}, marche{};                              // vers où l'on marche : un chat s'assied hors de ce chemin
    void incarnation(const Promenade& p) {
        if (p.sujet.nom.empty()) return;
        origine = corps = p.corps; attend = true;
        pilote = p.sujet.mobile;
    }

    static Cle a(const Mobile& m, double t) {
        if (!m.ecart.chemins.empty()) { const Ecart& e = m.ecart; const Chemin& c = e.chemins[e.choix];
            return e.phase == Ecart::REPOS ? c.aller.front() : e.phase == Ecart::ALLER ? entre(c.aller, e.depuis) : e.phase == Ecart::AILLEURS ? c.aller.back() : entre(c.retour, e.depuis); }
        const auto& c = m.trajet; const float fin = c.back().t; if (c.size() < 2 || fin <= 0) return c.front();
        return entre(c, m.boucle ? float(std::fmod(std::fmod(t, double(fin)) + fin, double(fin))) : float(t));
    }
    static Cle entre(const std::vector<Cle>& c, float u) {
        u = std::clamp(u, 0.f, c.back().t); size_t k = 1; if (c.size() < 2) return c.front(); while (k + 1 < c.size() && c[k].t < u) ++k;
        const Cle &p = c[k - 1], &q = c[k]; const float s = q.t > p.t ? std::clamp((u - p.t) / (q.t - p.t), 0.f, 1.f) : 1, d = std::remainder(q.cap - p.cap, 360.f);
        return {u, p.x + (q.x - p.x) * s, p.y + (q.y - p.y) * s, p.cap + d * s};
    }
    /// Personne sur le chemin, à un corps et un chat près. Être tout contre le départ n'empêche pas de partir de l'autre côté.
    bool degage(const std::vector<Cle>& c) const {
        const float X = c.back().x - c[0].x, Y = c.back().y - c[0].y, L = X * X + Y * Y, u = L > 0 ? ((corps.x - c[0].x) * X + (corps.y - c[0].y) * Y) / L : 0;
        return u <= 0 || std::hypot(corps.x - c[0].x - X * std::min(u, 1.f), corps.y - c[0].y - Y * std::min(u, 1.f)) > .5f;
    }
    /// À appeler une fois par pas, avant d'avancer : les chats voient venir. Un chat finit toujours ce qu'il a commencé. En route, il n'arrête personne : il se glisse à côté.
    void suivre(float dt) {
        if (attend && std::hypot(corps.x - origine.x, corps.y - origine.y) < .035f) return;
        attend = false;
        const P3 pas = corps - dernier; dernier = corps;
        const float l = std::hypot(pas.x, pas.y);
        if (l > 1e-4f && l < .5f) marche = pas * (1 / l);
        for (Mobile& m : tous) { Ecart& e = m.ecart; if (e.chemins.empty()) continue; const Chemin& c = e.chemins[e.choix]; const Cle ici = a(m, t); const float d = std::hypot(corps.x - ici.x, corps.y - ici.y);
            const P3 vers = marche.x || marche.y ? marche : P3{(ici.x - corps.x) / std::max(d, .01f), (ici.y - corps.y) / std::max(d, .01f), 0};
            const float vite = dt > 0 ? (e.avant - d) / dt : 0; e.avant = d;      // on court vers lui : il part plus tôt
            const auto passe = [&](Ecart::Phase p) { e.phase = p; e.depuis = e.loin = 0; };
            switch (e.phase) {
                case Ecart::REPOS: if (d < e.declenche || (vite < 6 && d < 1.7f * vite)) { float mieux = -1; for (size_t k = 0; k < e.chemins.size(); ++k) { const Cle& b = e.chemins[k].aller.back(); const float cote = std::abs((b.x - corps.x) * vers.y - (b.y - corps.y) * vers.x);
                    if (degage(e.chemins[k].aller) && cote > mieux) mieux = cote, e.choix = int(k); } if (mieux >= 0) passe(Ecart::ALLER); } break;      // il sort de la route de qui arrive, par le côté
                case Ecart::ALLER: case Ecart::RETOUR: { const auto& r = e.phase == Ecart::ALLER ? c.aller : c.retour; e.depuis += dt; if (e.depuis >= r.back().t) passe(e.phase == Ecart::ALLER ? Ecart::AILLEURS : Ecart::REPOS); break; }
                case Ecart::AILLEURS: { const Cle& b = c.retour.back(); e.depuis += dt; e.loin = d > e.relache && std::hypot(corps.x - b.x, corps.y - b.y) > e.relache ? e.loin + dt : 0; if (e.loin > e.calme) passe(Ecart::RETOUR); break; }
            } }
    }
    /// De combien on est loin du bord d'un mobile, négatif dedans ; le côté le plus proche dans (nx, ny).
    static float ecart(const Mobile& m, const Cle& c, float x, float y, float r, float* nx = nullptr, float* ny = nullptr) {
        const float p = c.cap * Promenade::PI / 180, co = std::cos(p), si = std::sin(p), u = (x - c.x) * co + (y - c.y) * si, v = (y - c.y) * co - (x - c.x) * si;
        const float a = std::abs(u) - m.l - r, b = std::abs(v) - m.w - r, s = v < 0 ? -1.f : 1.f; if (nx) *nx = -si * s, *ny = co * s;
        return a > 0 && b > 0 ? std::hypot(a, b) : std::max(a, b);
    }
    /// Le long du trajet des `avance` prochaines secondes : le plus près que le mobile passera, mesuré en travers de sa route. Rien n'est copié : ceci se joue à chaque pas.
    static bool garde(const Mobile& m, float avance, double t, float x, float y, float r, float& travers, float* nx = nullptr, float* ny = nullptr) {
        const int n = std::max(1, int(std::ceil(avance / .1f))); bool dedans = false; travers = 1e9f;
        for (int k = 0; k <= n; ++k) { const Cle c = a(m, t + avance * k / n); if (ecart(m, c, x, y, r) >= 0) continue;
            const float p = c.cap * Promenade::PI / 180, v = avance > 0 && m.trajet.size() > 1 ? std::abs((y - c.y) * std::cos(p) - (x - c.x) * std::sin(p)) : std::hypot(x - c.x, y - c.y);
            if (v < travers) { travers = v; if (nx) ecart(m, c, x, y, r, nx, ny); } dedans = true; }
        return dedans;
    }
    /// Pour Promenade::passage.
    bool libre(float x, float y, float r) const {
        for (size_t i = 0; i < tous.size(); ++i) {
            if (int(i) == pilote) continue;
            const Mobile& m = tous[i];
            if (m.ecart.phase == Ecart::ALLER || m.ecart.phase == Ecart::RETOUR) continue;
            float la, ici; if (!garde(m, m.avance, t, x, y, r, la)) continue;
            if (!garde(m, m.avance, t, corps.x, corps.y, r, ici)) return false;              // on n'entre pas sur sa route
            float d;                                       // déjà engagé : on finit de traverser tant qu'il est loin, ensuite on ne peut que s'éloigner
            if ((m.avance <= PRESSE || garde(m, PRESSE, t, corps.x, corps.y, r, d)) && la <= ici) return false;
        }
        return true;
    }
    /// À appeler après chaque pas : le corps à pousser cette fois-ci, nul s'il n'est sur la route de rien. On quitte la voie à la vitesse d'un pas pressé.
    P3 pousser(float dt, float r) const {
        for (const Mobile& m : tous) { if (!m.pousse) continue; float d, nx = 0, ny = 0; if (garde(m, std::min(m.avance, PRESSE), t, corps.x, corps.y, r, d, &nx, &ny)) return P3{nx, ny, 0} * (2.4f * dt); }
        return {};
    }
};
