#pragma once
// Regarder un monde posé comme une maquette, y descendre à pied, en remonter. Mètres, x est, y nord, z haut. Rien d'Apple ici : se vérifie sur le serveur.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <functional>
#include <string>
#include "Allure.hpp"
struct P3 { float x = 0, y = 0, z = 0; };
inline P3 operator+(P3 a, P3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P3 operator-(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P3 operator*(P3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }

/// Une hauteur par case, lignes du sud au nord ; `RIEN` là où il n'y a rien où se tenir.
struct Hauteurs {
    static constexpr float RIEN = -1e9f;
    int n = 0; float x0 = 0, y0 = 0, pas = 1; std::vector<float> h;
    float brut(int i, int j) const { return i < 0 || j < 0 || i >= n || j >= n ? RIEN : h[size_t(j) * n + i]; }
    float en(float x, float y) const { return brut(int(std::floor((x - x0) / pas)), int(std::floor((y - y0) / pas))); }
    /// Entre les quatre cases voisines, sans jamais mêler ce qui est séparé par un vide ou une marche trop haute.
    float douce(float x, float y) const {
        const float u = (x - x0) / pas - 0.5f, v = (y - y0) / pas - 0.5f, ici = en(x, y); if (ici == RIEN) return RIEN;
        const int i = int(std::floor(u)), j = int(std::floor(v)); const float a = u - i, b = v - j; float s = 0;
        for (int k = 0; k < 4; ++k) { float c = brut(i + (k & 1), j + (k >> 1)); if (std::abs(c - ici) > 0.4f) c = ici; s += c * ((k & 1) ? a : 1 - a) * ((k >> 1) ? b : 1 - b); }
        return s;
    }
};

struct Promenade {
    static constexpr float CORPS = 0.28f, MARCHE = 0.36f, PI = 3.14159265f;
    Hauteurs sol, dessus;            // où marcher, obstacles retirés ; le plus haut de tout, toits compris
    std::function<bool(float,float,float)> passage;  // complément mobile à la carte des obstacles
    P3 depart{-11, -11, 1.2f}; float capDepart = PI / 2, siteDepart = 0;   // où l'on descend sans rien choisir, et vers où l'on regarde
    P3 centre{0, 0, 1.5f}; float demi = 24, recul = 150, plafond = 16, taille = 1.62f;   // taille : du sol aux yeux

    // La maquette : autour de quoi, d'où et de combien. `but…` est ce que la main demande, le reste le rejoint.
    struct Orbite { P3 cible; float azimut, hauteur, distance; };
    Orbite but{centre, -PI / 4, 0.56f, recul}, orbite = but;
    static constexpr float CHAMP_LOIN = 0.40f, CHAMP_PIED = 1.13f;  // une longue focale fait la miniature

    float champOrbite = CHAMP_LOIN, champPied = CHAMP_PIED;
    bool pied = false; float part = 0;   // 0 la maquette, 1 à pied ; entre les deux, on descend ou l'on remonte
    P3 corps{}; float cap = 0, site = 0, butCap = 0, butSite = 0, yeux = 0; P3 vitesse{};
    float avant = 0, cote = 0; bool court = false;
    float detour = 0;                // secondes pendant lesquelles un contournement commencé se poursuit du même côté
    float arc = 1;                   // 1 : on descend tout droit ; plus grand : on arrive plus à la verticale
    float survol = 0;                // hauteur supplémentaire si les deux extrémités sont plus basses qu’un toit

    // Dans un lieu qui confie un personnage au visiteur, corps reste le point de contact
    // au sol. Le cap du personnage est indépendant de celui du regard.
    struct Sujet {
        std::string nom;
        Allure allure;
        int mobile = -1;
        float orientation = 0, marche = 0;
        double metres = 0, temps = 0;
        float epaule = 0, distance = 0, hauteur = 0, portee = 1;
    } sujet;

    bool sujetCompatible(const std::string& nom, size_t nombre) const {
        return !sujet.nom.empty() && sujet.nom == nom && sujet.allure.nombreOs() == nombre;
    }
    bool poserSujet(const std::string& nom, float* matrices, size_t nombre) const {
        if (!sujetCompatible(nom, nombre)) return false;
        return sujet.allure.poser(matrices, nombre, corps.x, corps.y, corps.z, sujet.orientation,
            sujet.metres, sujet.marche, sujet.temps, [this](float x, float y) {
                const float h = sol.en(x, y);
                return std::abs(h - corps.z) <= MARCHE ? h : corps.z;
            });
    }

    static P3 vers(float azimut, float hauteur) { return {std::cos(hauteur) * std::cos(azimut), std::cos(hauteur) * std::sin(azimut), std::sin(hauteur)}; }

    void tourner(float dx, float dy) { but.azimut -= dx; but.hauteur = std::clamp(but.hauteur + dy, std::min(.10f, hauteurAccueil), 1.45f); }
    void zoomer(float f, P3 sous, bool touche) {
        const float d = std::clamp(but.distance * f, 9.f, recul + 80), k = 1 - d / but.distance;
        if (touche && k > 0) but.cible = but.cible + (sous - but.cible) * k;           // on s'approche de ce qu'on montre
        else if (k < 0) but.cible = but.cible + (centre - but.cible) * std::min(1.f, -k * 0.6f);  // en reculant, la maquette se recentre
        but.distance = d; borner();
    }
    void glisser(float dx, float dy) {  // en parts de la hauteur de l'image
        const float k = 2 * but.distance * std::tan(champOrbite / 2); const P3 d{-std::sin(but.azimut), std::cos(but.azimut), 0}, h{-std::sin(but.hauteur) * std::cos(but.azimut), -std::sin(but.hauteur) * std::sin(but.azimut), std::cos(but.hauteur)};
        but.cible = but.cible - d * (dx * k) + h * (dy * k); borner();
    }
    void borner() { but.cible = {std::clamp(but.cible.x, -demi, demi), std::clamp(but.cible.y, -demi, demi), std::clamp(but.cible.z, -4.f, plafond)}; }
    float azimutAccueil = -PI / 4, hauteurAccueil = .56f;
    void recentrer() {
        const float t = std::round((orbite.azimut - azimutAccueil) / (2 * PI)) * 2 * PI;
        but = {centre, t + azimutAccueil, hauteurAccueil, recul};
    }
    /// Le cadrage d'ouverture d'un autre monde : où il est centré, d'où on le tient tout entier.
    void cadrer(P3 c, float d) { centre = c; recul = d; recentrer(); orbite = but; }

    /// Où le corps tient, su d'avance : ni mur, ni vide, ni marche trop haute à moins de sa largeur. Décidé une fois, on ne peut pas entrer quelque part et y rester pris.
    std::vector<uint8_t> libre;
    void preparer() {
        const int n = sol.n, r = int(std::ceil(CORPS / sol.pas)); libre.assign(size_t(n) * n, 1);
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
            const float h = sol.brut(i, j); bool bord = h == Hauteurs::RIEN;
            for (int k = 0; k < 4 && !bord; ++k) { const float v = sol.brut(i + (k == 0) - (k == 1), j + (k == 2) - (k == 3)); bord = v == Hauteurs::RIEN || std::abs(v - h) > MARCHE; }
            if (!bord) continue;
            for (int b = -r; b <= r; ++b) for (int a = -r; a <= r; ++a)
                if (float(a * a + b * b) * sol.pas * sol.pas < CORPS * CORPS && i + a >= 0 && j + b >= 0 && i + a < n && j + b < n) libre[size_t(j + b) * n + i + a] = 0;
        }
    }
    bool tient(float x, float y, float z) const {
        const int i = int(std::floor((x - sol.x0) / sol.pas)), j = int(std::floor((y - sol.y0) / sol.pas));
        return i >= 0 && j >= 0 && i < sol.n && j < sol.n && libre[size_t(j) * sol.n + i] && std::abs(sol.brut(i, j) - z) <= MARCHE
            && (!passage || passage(x,y,CORPS));
    }
    /// De face, un poteau, un montant de porte ou quelqu'un n'arrête pas net : si le
    /// chemin reprend juste à côté, le pas glisse vers lui. Un mur continue d'arrêter.
    bool contourner(float dx, float dy) {
        const float l = std::hypot(dx, dy); if (l < 1e-6f) return false;
        const float ax = dx/l, ay = dy/l, large = passage && !passage(corps.x + dx, corps.y + dy, CORPS) ? 1.05f : .6f;
        // De côté, ou de côté en reculant un peu : le bord d'un obstacle posé de biais avance vers soi.
        float proche = large + 1, vx = 0, vy = 0;
        for (float recul : {0.f, .36f}) for (float cote : {-1.f, 1.f}) {
            const float k = 1 / std::sqrt(1 + recul*recul), lx = (-cote*ay - recul*ax)*k, ly = (cote*ax - recul*ay)*k;
            for (float d = .05f; d <= large && d < proche - .05f; d += .05f) {
                const float x = corps.x + lx*d, y = corps.y + ly*d, z = sol.en(x, y);
                if (z == Hauteurs::RIEN || std::abs(z - corps.z) > MARCHE || !tient(x, y, z)) break;
                bool ouvert = true;
                for (float s = .05f; ouvert && s <= .3f + recul*d; s += .05f) ouvert = tient(x + s*ax, y + s*ay, z);
                if (ouvert) { proche = d; vx = lx; vy = ly; break; }
            }
        }
        if (vx == 0 && vy == 0) return false;
        const float pas = std::min(.7f*l, proche), x = corps.x + vx*pas, y = corps.y + vy*pas;
        if (!tient(x, y, corps.z)) return false;
        corps.x = x; corps.y = y;
        return true;
    }
    /// L'endroit praticable le plus proche d'un point, à moins de `loin` mètres.
    bool proche(P3 p, float loin, P3& r) const {
        for (float d = 0; d <= loin; d += 0.15f) for (int k = 0, n = d == 0 ? 1 : std::max(8, int(d * 24)); k < n; ++k) {
            const float a = 2 * PI * k / n, x = p.x + d * std::cos(a), y = p.y + d * std::sin(a), h = sol.en(x, y);
            if (h != Hauteurs::RIEN && std::abs(h - p.z) < 3 && tient(x, y, h)) { r = {x, y, h}; return true; }
        }
        return false;
    }
    bool descendre(const P3* ou) {
        if (!ou && !sujet.nom.empty()) {
            if (part <= 0) choisirArc();
            pied = true;
            return true;
        }
        P3 r; if (!proche(ou ? *ou : depart, 6, r)) return false;
        corps = r; yeux = r.z + taille; vitesse = {}; avant = cote = 0;
        cap = butCap = ou ? degage(r) : capDepart; site = butSite = ou && sujet.nom.empty() ? 0 : siteDepart;
        if (!sujet.nom.empty()) { sujet.orientation = cap; sujet.marche = 0; sujet.portee = porteeLibre(); }
        if (part <= 0) choisirArc();
        pied = true; return true;
    }
    void remonter() {
        if (!pied) return;
        if (part >= 1) choisirArc();
        pied = false; avant = cote = 0;
        if (!sujet.nom.empty()) { vitesse = {}; court = false; }
    }
    /// Vers où regarder en arrivant : là où la ruelle est la plus longue, plutôt devant soi.
    float degage(P3 p) const {
        float mieux = -1, r = 0; const float devant = orbite.azimut + PI;
        for (int k = 0; k < 24; ++k) {
            const float a = devant + k * PI / 12; float d = 0, z = p.z;
            while (d < 20) { const float h = sol.en(p.x + d * std::cos(a), p.y + d * std::sin(a)); if (h == Hauteurs::RIEN || std::abs(h - z) > MARCHE) break; z = h; d += 0.2f; }
            const float note = d + 3 * std::cos(a - devant); if (note > mieux) { mieux = note; r = a; }
        }
        return r;
    }
    void regarder(float dx, float dy) {
        if (!pied || part <= 0.6f) return;
        butCap -= dx * 2.4f;
        const float vise = butSite - dy * 2.4f;
        butSite = sujet.nom.empty() ? std::clamp(vise, -1.4f, 1.4f) : std::clamp(vise, -1.18f, .29f);
    }

    /// Décomposer une prise de vue réelle en décalage d'épaule, distance et hauteur
    /// au-dessus des pieds. La première image retrouve exactement l'œil de la fiche.
    bool suivreSujet(P3 oeil, float orientation, float champ) {
        corps = depart; yeux = corps.z + taille; cap = butCap = capDepart; site = butSite = siteDepart;
        const P3 ecart = oeil - corps;
        const float c = std::cos(cap), s = std::sin(cap);
        sujet.orientation = orientation;
        sujet.epaule = ecart.x * s - ecart.y * c;
        sujet.distance = -(ecart.x * c + ecart.y * s) / std::cos(site);
        sujet.hauteur = ecart.z + sujet.distance * std::sin(site);
        if (!(sujet.distance >= .6f && sujet.distance <= 12 && std::abs(sujet.epaule) < sujet.distance &&
              sujet.hauteur > .2f && sujet.hauteur < 3 && champ > 0 && champ < PI)) return false;
        champPied = champ;
        pied = true; part = 1;
        sujet.portee = porteeLibre();
        return true;
    }

    // Quand le mur rapproche l'œil, l'épaule rentre et la visée remonte vers le visage.
    P3 oeilSuivi(float portee) const {
        const float h = sujet.hauteur + (taille - sujet.hauteur) * (1 - portee);
        const P3 pivot{corps.x, corps.y, yeux - taille + h};
        const P3 droite{std::sin(cap), -std::cos(cap), 0};
        return pivot - vers(cap, site) * (sujet.distance * portee) + droite * (sujet.epaule * portee * portee);
    }
    float porteeLibre() const {
        // Les fils et les auvents au-dessus d'un sol praticable ne ferment pas la rue.
        // Sonder aussi les bords de l'œil pour ne pas couper les angles des façades.
        const int n = int(std::ceil((sujet.distance + 2 * std::abs(sujet.epaule)) / .055f));
        for (int i = 1; i <= n; ++i) {
            const P3 e = oeilSuivi(float(i) / n);
            for (int k = 0; k < 5; ++k) {
                const float x = e.x + .115f * ((k == 1) - (k == 2)), y = e.y + .115f * ((k == 3) - (k == 4));
                const float solIci = sol.en(x, y);
                const float h = solIci == Hauteurs::RIEN && dessus.n ? dessus.en(x, y) : solIci;
                if (h + .16f > e.z) return float(i - 1) / n;
            }
        }
        return 1;
    }

    void animerSujet(P3 origine, float dt) {
        const P3 pas = corps - origine;
        const float distance = std::hypot(pas.x, pas.y);
        sujet.metres += distance;
        if (distance > 1e-6f) {
            const float ecart = std::remainder(std::atan2(pas.y, pas.x) - sujet.orientation, 2 * PI);
            sujet.orientation += std::clamp(ecart, -15.f * dt, 15.f * dt);
        }
        const float cible = dt > 0 ? std::min(1.f, distance / (dt * .55f)) : sujet.marche;
        sujet.marche += (cible - sujet.marche) * (1 - std::exp(-dt * 19));
        // Un obstacle raccourcit le bras immédiatement. Le retour se fait en douceur.
        const float libre = porteeLibre();
        sujet.portee = std::min(libre, sujet.portee + (libre - sujet.portee) * (1 - std::exp(-dt * 7)));
    }

    void avancer(float dt) {
        dt = std::clamp(dt, 0.f, 0.1f);
        const float k = 1 - std::exp(-dt * 11), v = 1 - std::exp(-dt * 34);
        orbite.cible = orbite.cible + (but.cible - orbite.cible) * k; orbite.azimut += (but.azimut - orbite.azimut) * k; orbite.hauteur += (but.hauteur - orbite.hauteur) * k; orbite.distance *= std::pow(but.distance / orbite.distance, k);
        part = std::clamp(part + (pied ? dt : -dt) / 2.6f, 0.f, 1.f);
        cap += (butCap - cap) * v; site += (butSite - site) * v;
        const bool pilote = !sujet.nom.empty();
        if (pilote) sujet.temps += dt;
        if (!pied) {
            if (pilote) sujet.marche *= std::exp(-dt * 19);
            return;
        }
        const P3 origine = corps;
        const float va = pilote ? sujet.allure.vitesse() * (court ? 1.6f : 1.f) : (court ? 3.4f : 1.6f);
        const float l = std::hypot(avant, cote), a = 1 - std::exp(-dt * (pilote ? 17 : 9)); P3 veut{};
        if (l > 0 && part > 0.85f) veut = P3{std::cos(cap) * avant + std::sin(cap) * cote, std::sin(cap) * avant - std::cos(cap) * cote, 0} * (va / std::max(1.f, l));
        vitesse = vitesse + (veut - vitesse) * a;
        if (pilote && l == 0 && std::hypot(vitesse.x, vitesse.y) < .015f) vitesse = {};
        // à petits pas, sinon une image lente ferait passer au travers d'un mur
        detour = std::max(0.f, detour - dt);
        const int n = std::max(1, int(std::ceil(std::hypot(vitesse.x, vitesse.y) * dt / 0.05f)));
        for (int i = 0; i < n; ++i) {
            const float dx = vitesse.x * dt / n, dy = vitesse.y * dt / n;
            if (dx == 0 && dy == 0) break;
            if (tient(corps.x + dx, corps.y + dy, corps.z)) corps.x += dx, corps.y += dy;
            else {
                const bool x = std::abs(dx) > 1e-6f && tient(corps.x + dx, corps.y, corps.z);
                const bool y = !x && std::abs(dy) > 1e-6f && tient(corps.x, corps.y + dy, corps.z);
                // Presque de face, longer l'obstacle prendrait une minute : chercher d'abord à passer à côté.
                // La direction est celle que l'on demande : longer a déjà dévié la vitesse.
                const float l = std::hypot(dx, dy), w = std::hypot(veut.x, veut.y);
                const float ux = w > 0 ? veut.x / w : dx / l, uy = w > 0 ? veut.y / w : dy / l;
                const float gain = x ? std::abs(ux) : y ? std::abs(uy) : 0;
                if (gain < (detour > 0 ? .7f : .12f) && contourner(ux * l, uy * l)) detour = .5f;
                else if (x) corps.x += dx, vitesse.y = 0;
                else if (y) corps.y += dy, vitesse.x = 0;
                else { vitesse = {}; break; }
            }
            corps.z = sol.douce(corps.x, corps.y);
        }
        yeux += (corps.z + taille - yeux) * (1 - std::exp(-dt * 10));
        if (pilote) animerSujet(origine, dt);
    }

    /// D'où l'on regarde la maquette, jamais sous un toit.
    P3 loin() const {
        P3 e = orbite.cible + vers(orbite.azimut, orbite.hauteur) * orbite.distance;
        const float toit = dessus.n ? dessus.en(e.x, e.y) : Hauteurs::RIEN; if (toit != Hauteurs::RIEN) e.z = std::max(e.z, toit + 0.4f);
        return e;
    }
    /// Entre la maquette (t = 0) et le corps (t = 1). La distance se ferme par rapports égaux : l'approche paraît régulière, sans plonger d'un coup à la fin.
    P3 chemin(P3 e0, float t, float a) const {
        if (t <= 0) return e0;
        const P3 e1 = sujet.nom.empty() ? P3{corps.x, corps.y, yeux} : oeilSuivi(sujet.portee);
        if (t >= 1) return e1;
        const float n = std::max(.0001f, norme(e0 - e1) / 0.5f);
        const float s = (std::pow(n + 1, 1 - t) - 1) / n, k = a == 1 ? s : std::pow(s, a);
        return {e1.x + (e0.x - e1.x) * k, e1.y + (e0.y - e1.y) * k, e1.z + (e0.z - e1.z) * s + 4*survol*s*(1-s)};
    }
    void choisirArc() {
        arc = 1; survol = 0; if (!dessus.n) return;
        const P3 e0 = loin(); int moins = 1 << 30;
        for (float a : {1.f, 1.15f, 1.3f, 1.5f, 1.75f, 2.f, 2.5f, 3.f, 4.f}) {
            int dedans = 0;
            for (int i = 1; i < 240; ++i) {
                const P3 e = chemin(e0, i / 240.f, a); bool pris = false;
                for (int k = 0; k < 9; ++k) { const float h = dessus.en(e.x + (k % 3 - 1) * 0.35f, e.y + (k / 3 - 1) * 0.35f); pris |= h != Hauteurs::RIEN && h + 0.25f > e.z; }
                dedans += pris;
            }
            if (dedans < moins) moins = dedans, arc = a;
            if (!moins) return;
        }

        // Depuis la rive opposée, un simple changement de pente ne suffit pas
        // toujours à franchir un toit. Chercher alors le plus petit détour en hauteur.
        // On garde le trajet précédent si le visiteur est déjà sous un auvent.
        if (!sujet.nom.empty()) return;
        const P3 e1{corps.x,corps.y,yeux};
        float meilleur=std::min(16.f,std::max(3.f,plafond));
        const int n=std::clamp(int(4*norme(e0-e1)),96,720);
        for (float a : {1.f,1.3f,1.6f,2.f,2.5f,3.f,4.f}) {
            float lever=0;
            for (int i=1;i<n && lever<meilleur;++i) {
                const float s=float(i)/n, k=std::pow(s,a);
                const P3 point{e1.x+(e0.x-e1.x)*k,e1.y+(e0.y-e1.y)*k,e1.z+(e0.z-e1.z)*s};
                for (int j=0;j<9;++j) {
                    const float h=dessus.en(point.x+(j%3-1)*.26f,point.y+(j/3-1)*.26f);
                    if (h!=Hauteurs::RIEN && h+.35f>point.z)
                        lever=std::max(lever,(h+.35f-point.z)/(4*s*(1-s)));
                }
            }
            if (lever<meilleur) { meilleur=lever; arc=a; survol=lever; }
        }
    }

    struct Vue { P3 oeil, devant, droite, haut; float champ, part; };
    Vue vue() const {
        const P3 e0 = loin(), f0 = unite(orbite.cible - e0), f1 = vers(cap, site);
        const float t = part * part * part * (part * (part * 6 - 15) + 10); const P3 e = chemin(e0, t, arc);
        const float u = t * t * (3 - 2 * t); P3 f = unite(f0 * (1 - u) + f1 * u);
        const P3 d = unite(P3{f.y, -f.x, 0}), h{d.y * f.z, -d.x * f.z, d.x * f.y - d.y * f.x};
        return {e, f, d, h, champOrbite * std::pow(champPied / champOrbite, u), part};
    }
    static float norme(P3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
    static P3 unite(P3 a) { const float l = norme(a); return l > 1e-6f ? a * (1 / l) : P3{0, 1, 0}; }
    /// Un seul rayon pour la descente, le zoom et la prise. Origine en haut à gauche.
    static P3 rayon(const Vue& v, float px, float py, float allonge) {
        const float t = std::tan(v.champ / 2);
        return unite(v.devant + v.droite * ((2 * px - 1) * t * allonge) + v.haut * ((1 - 2 * py) * t));
    }
    bool sous(float px, float py, float allonge, P3& r) const {
        const Vue v = vue(); const P3 d = rayon(v, px, py, allonge);
        for (float s = 0.5f; s < 400; s += 0.1f) { const P3 p = v.oeil + d * s; const float h = dessus.en(p.x, p.y); if (h != Hauteurs::RIEN && p.z <= h) { r = p; return true; } }
        return false;
    }
};
