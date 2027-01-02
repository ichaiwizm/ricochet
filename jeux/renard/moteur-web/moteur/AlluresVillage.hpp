#pragma once
// Animation des habitants d'une maquette. Une instance par pose, partagée entre les passes de dessin.
// Mètres, secondes et radians. À cap nul, l'avant du dessin est -Y, la verticale +Z.
#include <algorithm>
#include <cmath>

struct AllureVillage {
    enum Type { SUR_PLACE = 0, APPROCHE = 1, TRAJET = 2 };
    struct Fiche {
        int images = 0;
        float cadence = 30;
        int type = SUR_PLACE;
        float rayon = 0, foulee = 0;
        int aller = 0, attente = 0, retour = 0, fin = 0;
    };
    struct Visiteur { float x = 0, y = 0, z = 0, vitesse = 0; bool present = false, parle = false; };
    struct Pose {
        int i = 0, j = 0;
        float k = 0;
        int q0 = 0, q1 = 0;
        float qk = 0, fondu = 1;
        float x = 0, y = 0, z = 0, cap = 0;
    };

    static bool valide(const Fiche& f) {
        if (f.images <= 0 || !std::isfinite(f.cadence) || f.cadence <= 0 ||
            !std::isfinite(f.rayon) || f.rayon < 0 || !std::isfinite(f.foulee)) return false;
        if (f.type == SUR_PLACE || f.type == TRAJET) return true;
        return f.type == APPROCHE && f.foulee > 0 && 0 < f.aller && f.aller < f.attente &&
               f.attente < f.retour && f.retour < f.fin && f.fin == f.images;
    }

    // Sol(x,y) rend la hauteur praticable ou -1e9. Les coordonnées de départ viennent de la pose,
    // notamment son altitude exacte pour un siège ou un perchoir absent de la carte de marche.
    // La route éventuelle est une suite locale de [dx,dy,dz,dcap] synchronisée aux os.
    template<class Sol>
    Pose avancer(double t, const Fiche& f, float x, float y, float z, float cap,
                 const Visiteur& v, Sol sol, const float* route = nullptr) {
        Pose origine{};
        origine.x = x; origine.y = y; origine.z = z; origine.cap = cap;
        if (!valide(f) || !std::isfinite(t)) return origine;
        if (!commence || t < precedent) {
            *this = AllureVillage{};
            commence = true;
            montree = origine;
            precedent = t;
            horloge = t;
        } else if (t == precedent) return montree;
        const double dt = t - precedent;
        precedent = t;
        if (f.type == APPROCHE)
            return approcher(t, float(std::min(dt, .25)), f, origine, v, sol);
        if (f.type == TRAJET && route) {
            // Le déplacement et la pose s'arrêtent ensemble si quelqu'un coupe la route.
            const auto pose = [&](double u) {
                Pose p = image(origine, 0, f.images, u * f.cadence);
                const float* a = route + 4 * p.i;
                const float* b = route + 4 * p.j;
                const float dx = a[0] + (b[0] - a[0]) * p.k, dy = a[1] + (b[1] - a[1]) * p.k;
                const float c = std::cos(cap), s = std::sin(cap);
                p.x += c * dx - s * dy;
                p.y += s * dx + c * dy;
                p.z += a[2] + (b[2] - a[2]) * p.k;
                p.cap += a[3] + angle(b[3] - a[3]) * p.k;
                return p;
            };
            const Pose ici = pose(horloge), devant = pose(horloge + .38);
            const auto distance = [&](const Pose& p) { return std::hypot(p.x - v.x, p.y - v.y); };
            const bool gene = v.parle || (v.present && std::abs(ici.z - v.z) < .7f &&
                              distance(devant) < f.rayon + .46f && distance(devant) < distance(ici));
            vitesse = std::clamp(vitesse + float(dt) * (gene ? -4.5f : 2.4f), 0.f, 1.f);
            horloge += dt * vitesse;
            return montree = pose(horloge);
        }
        return montree = image(origine, 0, f.images, t * f.cadence);
    }

private:
    static constexpr float PI = 3.14159265358979323846f;
    static float angle(float a) { return std::remainder(a, 2.f * PI); }
    static Pose image(Pose p, int debut, int fin, double u) {
        const int n = fin - debut;
        u = std::fmod(u, double(n));
        if (u < 0) u += n;
        const int i = std::min(int(u), n - 1);
        p.i = debut + i; p.j = debut + (i + 1) % n; p.k = float(u - i);
        p.fondu = 1;
        return p;
    }

    bool commence = false;
    double precedent = 0, horloge = 0;
    float vitesse = 1;
    Pose montree{}, quittee{};
    enum Phase { ABRI, ORIENTER, VENIR, FROTTER, DEMI_TOUR, REVENIR, RANGER };
    Phase phase = ABRI;
    float calme = 0, delai = 0, temps = 0, longueur = 0, chemin = 0, direction = 0, depart = 0;
    float visiteX = 0, visiteY = 0;

    // Un temps de repos indépendant, un cycle de pas, un geste de joue et un pivot.
    // L'horloge des pattes est la distance ou l'angle réellement parcouru.
    template<class Sol>
    Pose approcher(double t, float dt, const Fiche& f, Pose o, const Visiteur& v, Sol sol) {
        constexpr float PAS_ANGLE = PI / 3.f;    // même angle par cycle que dans chats.py
        const float d = std::hypot(v.x - o.x, v.y - o.y);
        const bool present = v.present && std::abs(v.z - o.z) < .22f;
        const bool arret = present && v.vitesse < .11f;
        const auto passer = [&](Phase suite) {
            quittee = montree; depart = montree.cap;
            phase = suite; temps = 0;
        };
        delai = std::max(0.f, delai - dt);
        if (present && d < 4.f && v.vitesse > 2.1f) delai = 3.2f;
        if (phase == ABRI) {
            calme = arret && d > .59f && d < 3.15f && delai == 0 ? calme + dt : 0;
            if (calme > .88f) {
                calme = 0;
                // La jambe arrive du côté de la joue, légèrement en travers de la marche.
                constexpr float cote = .154f, devant = .282f;
                direction = std::atan2(v.x - o.x, o.y - v.y) - std::asin(cote / d);
                longueur = std::sqrt(d * d - cote * cote) - devant;
                visiteX = v.x; visiteY = v.y;
                const int n = int(std::ceil(longueur / .055f));
                const float c = std::cos(direction), s = std::sin(direction);
                bool libre = true;
                for (int i = 0; libre && i <= n; ++i) {
                    const float u = longueur * i / n;
                    for (int a = -1; a <= 1; ++a) {
                        const float h = sol(o.x + u * s + a * .105f * c, o.y - u * c + a * .105f * s);
                        if (!std::isfinite(h) || std::abs(h - o.z) > .035f) { libre = false; break; }
                    }
                }
                if (libre) passer(ORIENTER);
            }
        }
        const bool reste = arret && std::hypot(v.x - visiteX, v.y - visiteY) < .115f;
        if (!reste && (phase == ORIENTER || phase == VENIR || phase == FROTTER))
            passer(chemin > .001f ? DEMI_TOUR : RANGER);

        temps += dt;
        Pose p = o;
        const float c = std::cos(direction), s = std::sin(direction);
        const auto placer = [&] {
            p.x = o.x + chemin * s; p.y = o.y - chemin * c;
            const float h = sol(p.x, p.y);
            if (std::abs(h - o.z) < .035f) p.z = h;
        };
        Phase suite = phase;
        if (phase == ORIENTER || phase == DEMI_TOUR || phase == RANGER) {
            const float cible = phase == ORIENTER ? direction : phase == RANGER ? o.cap : direction + PI;
            const float arc = angle(cible - depart);
            const float tourne = std::copysign(std::min(std::abs(arc), temps * PAS_ANGLE * f.cadence / (f.fin - f.retour)), arc);
            p.cap = depart + tourne;
            if (chemin > 0) placer();
            p = image(p, f.retour, f.fin, tourne * (f.fin - f.retour) / PAS_ANGLE);
            if (std::abs(tourne - arc) < 1e-5f)
                suite = phase == ORIENTER ? VENIR : phase == RANGER ? ABRI : REVENIR;
        } else if (phase == VENIR || phase == REVENIR) {
            const bool retour = phase == REVENIR;
            const float pas = dt * f.foulee * f.cadence / (f.attente - f.aller);
            chemin = std::clamp(chemin + (retour ? -pas : pas), 0.f, longueur);
            placer();
            p.cap = direction + (retour ? PI : 0);
            p = image(p, f.aller, f.attente, (retour ? longueur - chemin : chemin) * (f.attente - f.aller) / f.foulee);
            if (retour && chemin <= 0) suite = RANGER;
            if (!retour && chemin >= longueur) suite = FROTTER;
        } else if (phase == FROTTER) {
            placer();
            p.cap = direction;
            p = image(p, f.attente, f.retour, temps * f.cadence);
            if (temps * f.cadence >= (f.retour - f.attente) * 2) suite = DEMI_TOUR;
        } else {
            p = image(p, 0, f.aller, t * f.cadence);
        }
        if (temps < .16f) {
            const float u = temps / .16f;
            p.q0 = quittee.i; p.q1 = quittee.j; p.qk = quittee.k;
            p.fondu = u * u * (3.f - 2.f * u);
        }
        montree = p;
        if (suite != phase) {
            if (suite == ABRI) delai = 6.f;
            passer(suite);
        }
        return p;
    }
};
