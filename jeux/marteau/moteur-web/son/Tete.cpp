// La direction à l'oreille : ce qu'une vraie tête fait à un son venu de chaque côté (TeteDonnees.hpp), et ce que la pièce en renvoie.
#include "Tete.hpp"
#include "TeteDonnees.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace sm {
namespace {
constexpr float PI = 3.14159265f, FE = 48000, CELERITE = 343;
constexpr int BLOC = 128, POINTS = tete::POINTS;
constexpr int PASSE = POINTS + 40;  // le filtre, le plus long retard (31 échantillons) et ce que lit l'interpolation
constexpr int FONDU = 128, GLISSE = 64;  // échantillons : d'une direction à l'autre, d'un gain à l'autre

struct Filtre { float h[POINTS] = {}; float retard = 0; };
struct Direction { Filtre f[2]; };

// La réponse des deux oreilles entre les quatre directions voisines de la table ; la gauche se lit en miroir.
void chercher(float x, float y, float z, Direction& d) {
    const float haut = (std::asin(std::clamp(z, -1.f, 1.f)) / PI + .5f) * float(tete::HAUTEURS - 1);
    const int i = std::clamp(int(haut), 0, tete::HAUTEURS - 2); const float v = haut - float(i);
    float retard[2];
    for (int k = 0; k < 2; ++k) {
        float tour = std::atan2(k ? x : -x, y) / (2 * PI) * float(tete::TOURS); if (tour < 0) tour += float(tete::TOURS);
        const int a = int(tour), j = a % tete::TOURS, l = (j + 1) % tete::TOURS; const float u = tour - float(a);
        const float p[4] = {(1 - v) * (1 - u), (1 - v) * u, v * (1 - u), v * u};
        const int16_t* q[4] = {tete::REPONSES[i][j], tete::REPONSES[i][l], tete::REPONSES[i + 1][j], tete::REPONSES[i + 1][l]};
        for (int t = 0; t < POINTS; ++t) d.f[k].h[t] = tete::FORCE * (p[0] * q[0][t] + p[1] * q[1][t] + p[2] * q[2][t] + p[3] * q[3][t]);
        retard[k] = (p[0] * tete::RETARDS[i][j] + p[1] * tete::RETARDS[i][l] + p[2] * tete::RETARDS[i + 1][j] + p[3] * tete::RETARDS[i + 1][l]) / 256;
    }
    const float e = .5f * (retard[1] - retard[0]);  // l'oreille la plus proche n'attend jamais
    d.f[0].retard = std::max(0.f, -e); d.f[1].retard = std::max(0.f, e);
}

// `x` : le premier des n échantillons à rendre, précédé de PASSE autres. Écrit n échantillons filtrés et retardés dans `s`.
void filtrer(const float* x, int n, const Filtre& f, float* s) {
    float y[BLOC + POINTS]; const int e = int(f.retard), N = n + POINTS - 1; const float u = f.retard - float(e);
    const float* a = x - POINTS - e;  // un échantillon de retard commun : l'interpolation lit de part et d'autre
    if (u < 1e-4f) std::memcpy(y, a, size_t(N) * sizeof(float));
    else {  // quatre points (Lagrange) : une droite entre deux échantillons mangerait les aigus qui disent la hauteur
        const float c0 = -u * (u - 1) * (u - 2) / 6, c1 = (u + 1) * (u - 1) * (u - 2) / 2, c2 = -(u + 1) * u * (u - 2) / 2, c3 = (u + 1) * u * (u - 1) / 6;
        for (int i = 0; i < N; ++i) y[i] = c0 * a[i + 1] + c1 * a[i] + c2 * a[i - 1] + c3 * a[i - 2];
    }
    for (int i = 0; i < n; ++i) s[i] = 0;
    // why: par quatre points à la fois et l'échantillon en boucle intérieure, le compilateur range tout en vecteurs sans rien changer au calcul.
    for (int t = 0; t < POINTS; t += 4) {
        const float h0 = f.h[t], h1 = f.h[t + 1], h2 = f.h[t + 2], h3 = f.h[t + 3]; const float* b = y + POINTS - 1 - t;
        for (int i = 0; i < n; ++i) s[i] += h0 * b[i] + h1 * b[i - 1] + h2 * b[i - 2] + h3 * b[i - 3];
    }
}
}  // namespace

// MARK: une source
struct Oreilles::Dedans {
    float passe[PASSE + 2 + BLOC];  // ce qui vient d'être reçu, puis le bloc en cours
    Direction ici, vers; float ou[3], but[3];  // `ou` : la direction qu'on entend ; `but` : celle vers laquelle on fond
    float gain, cible; int glisse, fond, calme; bool neuve;
    void vider() { std::memset(passe, 0, sizeof passe); gain = cible = 0; glisse = 0; fond = -1; calme = PASSE + 2; neuve = true; }
    void bloc(const float* m, int n, const float* q, float g, float* G, float* D);
};
Oreilles::Oreilles() : d_(std::make_unique<Dedans>()) { d_->vider(); }
Oreilles::~Oreilles() = default;
Oreilles::Oreilles(Oreilles&&) noexcept = default;
Oreilles& Oreilles::operator=(Oreilles&&) noexcept = default;
void Oreilles::vider() { d_->vider(); }

void Oreilles::Dedans::bloc(const float* m, int n, const float* q, float g, float* G, float* D) {
    if (neuve) { neuve = false; gain = cible = g; chercher(q[0], q[1], q[2], ici); std::copy(q, q + 3, ou); }
    if (g != cible) { cible = g; glisse = GLISSE; }
    // Une direction nouvelle attend que le fondu en cours soit fini : le son ne saute jamais, quelle que soit la taille des blocs.
    if (fond < 0 && (q[0] - ou[0]) * (q[0] - ou[0]) + (q[1] - ou[1]) * (q[1] - ou[1]) + (q[2] - ou[2]) * (q[2] - ou[2]) > 1e-6f) { chercher(q[0], q[1], q[2], vers); std::copy(q, q + 3, but); fond = 0; }
    float* x = passe + PASSE + 2; bool muet = true;
    for (int i = 0; i < n; ++i) { x[i] = m[i]; muet = muet && m[i] == 0; }
    calme = muet ? std::min(calme + n, 1 << 20) : 0;
    float k[BLOC];
    for (int i = 0; i < n; ++i) { if (glisse > 0) gain += (cible - gain) / float(glisse--); k[i] = gain; }
    const bool sonne = calme < PASSE + 2 + n;  // plus rien dans le filtre : rien à calculer
    for (int c = 0; c < 2 && sonne; ++c) {
        float a[BLOC], b[BLOC], *s = c ? D : G; filtrer(x, n, ici.f[c], a);
        if (fond >= 0) { filtrer(x, n, vers.f[c], b); for (int i = 0; i < n; ++i) a[i] += (b[i] - a[i]) * std::min(1.f, float(fond + i + 1) / FONDU); }
        for (int i = 0; i < n; ++i) s[i] += a[i] * k[i];
    }
    if (fond >= 0 && (fond += n) >= FONDU) { ici = vers; std::copy(but, but + 3, ou); fond = -1; }
    std::memmove(passe, passe + n, (PASSE + 2) * sizeof(float));
}
void Oreilles::rendre(const float* mono, int n, float x, float y, float z, float gain, float* G, float* D) {
    const float l = std::sqrt(x * x + y * y + z * z); float q[3] = {0, 1, 0};
    if (l > 1e-6f && std::isfinite(l)) { q[0] = x / l; q[1] = y / l; q[2] = z / l; }
    if (!std::isfinite(gain)) gain = 0;
    for (int i = 0; i < n; i += BLOC) d_->bloc(mono + i, std::min(BLOC, n - i), q, gain, G + i, D + i);
}

// MARK: la pièce
namespace {
constexpr int LIGNES = 8, ECHOS = 10, LONG = 1 << 14, COURT = 1 << 13, PASSAGE = 4800;  // PASSAGE : un dixième de seconde d'une pièce à l'autre
struct Reglage {
    int echo[ECHOS][2] = {}; float fort[ECHOS][2] = {}, voile[2] = {1, 1};  // premiers renvois : retard, force, et ce que les murs laissent d'aigu
    int ligne[LIGNES] = {}; float rend[LIGNES] = {}, sourd[LIGNES] = {}, traine = 0;  // la traîne : longueurs, ce qui reste à chaque tour, aigus perdus
};
Reglage regler(const Salle& p) {
    Reglage r;
    auto borne = [](float v, float d) { return std::isfinite(v) ? std::clamp(v, 1.f, 30.f) : d; };
    const float X = borne(p.x, 4), Y = borne(p.y, 4), Z = borne(p.z, 2.5f), nu = std::isfinite(p.absorbe) ? std::clamp(p.absorbe, 0.f, 1.f) : .3f;
    const float boit = .06f + .94f * nu, renvoie = std::sqrt(1 - boit);  // un carrelage nu garde quand même six centièmes de l'énergie (porte, joints, corps)
    // L'oreille n'est jamais au milieu exact, sinon les murs opposés répondraient ensemble. Une paroi à la distance d renvoie le son 2d plus loin.
    const float gauche = .43f * X, devant = .56f * Y, bas = std::min(1.6f, .64f * Z);
    const float mur[6][3] = {{-2 * gauche, 0, 0}, {2 * (X - gauche), 0, 0}, {0, 2 * devant, 0}, {0, -2 * (Y - devant), 0}, {0, 0, -2 * bas}, {0, 0, 2 * (Z - bas)}};
    for (int e = 0; e < ECHOS; ++e) {
        float q[3]; const int a = (e - 6) & 1, b = 2 + ((e - 6) >> 1);  // après les six parois, les quatre angles des murs
        for (int k = 0; k < 3; ++k) q[k] = e < 6 ? mur[e][k] : mur[a][k] + mur[b][k];
        const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]), cote = q[0] / l, fort = (e < 6 ? renvoie : renvoie * renvoie) / l;
        for (int k = 0; k < 2; ++k) {
            const float s = k ? cote : -cote, loin = std::max(0.f, -s);
            // Devant et derrière n'arrivent pas tout à fait pareil aux deux oreilles : la tête n'est jamais droite devant un mur.
            const float biais = q[0] == 0 ? (k ? 3.f : 0.f) * float(1 + (e & 1)) : 0;
            r.echo[e][k] = std::clamp(int(l / CELERITE * FE + .0875f / CELERITE * (std::asin(loin) + loin) * FE + biais + .5f), 1, LONG - 1);
            r.fort[e][k] = fort * (1 + .12f * s - .4f * loin);
        }
    }
    // Un mur un peu plus près ne doit pas faire pencher toute la pièce : les deux oreilles reçoivent la même énergie.
    float e[2] = {0, 0}; for (auto& f : r.fort) for (int k = 0; k < 2; ++k) e[k] += f[k] * f[k];
    for (auto& f : r.fort) for (int k = 0; k < 2; ++k) f[k] *= std::sqrt(.5f * (e[0] + e[1]) / std::max(e[k], 1e-9f));
    const float V = X * Y * Z, S = 2 * (X * Y + Y * Z + X * Z), libre = 4 * V / S;  // libre : m entre deux parois
    const float duree = std::min(.161f * V / (S * std::max(-std::log(1 - std::min(boit, .999f)), .01f)), 1.2f);  // s pour perdre 60 dB (Eyring), jamais plus long que cela ici
    static constexpr float PART[LIGNES] = {.61f, .74f, .87f, .97f, 1.09f, 1.23f, 1.41f, 1.63f};
    float reste = 0;
    for (int i = 0; i < LIGNES; ++i) {
        r.ligne[i] = std::clamp(int(PART[i] * libre / CELERITE * FE) | 1, 32, COURT - 1);
        const float t = float(r.ligne[i]) / FE; r.rend[i] = std::pow(10.f, -3 * t / duree);
        const float aigu = std::pow(10.f, -3 * t / (.55f * duree)) / r.rend[i];  // les aigus meurent presque deux fois plus vite : tissu, bois, air
        r.sourd[i] = (1 - aigu) / (1 + aigu); reste += r.rend[i] * r.rend[i] / LIGNES;
    }
    // Énergie d'un champ diffus pour une source entendue à un mètre : 16 pi / R, R = S a / (1 - a).
    const float champ = 16 * PI * (1 - boit) / (S * boit);
    r.traine = nu >= 1 ? 0 : std::sqrt(champ * (1 - reste) * LIGNES);
    r.voile[0] = r.voile[1] = 1 - std::exp(-2 * PI * (9000 - 5500 * nu) / FE);
    if (nu >= 1) for (auto& e : r.fort) e[0] = e[1] = 0;
    return r;
}
struct Diffuseur { float l[512] = {}; int n; float passe(float x, int t) { float& c = l[(t - n) & 511]; const float y = c - .6f * x; l[t & 511] = x + .6f * y; return y; } };
}  // namespace

struct Renvoi::Dedans {
    // Demandée depuis n'importe quel fil : quatre nombres et un compteur, relus tant que le compteur bouge.
    std::atomic<float> x{4}, y{4}, z{2.5f}, absorbe{.3f}; std::atomic<uint32_t> tour{1}; uint32_t lu = 0;
    Reglage ici, vers; int fond = -1, t = 0; bool neuve = true;
    float ligne[LONG] = {}, boucle[LIGNES][COURT] = {}, sourd[LIGNES] = {}, voile[2] = {};
    Diffuseur flou[2] = {{{}, 149}, {{}, 211}};
};
Renvoi::Renvoi() : d_(std::make_unique<Dedans>()) {}
Renvoi::~Renvoi() = default;
void Renvoi::piece(const Salle& p) {
    auto& d = *d_;
    if (p.x == d.x.load() && p.y == d.y.load() && p.z == d.z.load() && p.absorbe == d.absorbe.load()) return;
    d.x = p.x; d.y = p.y; d.z = p.z; d.absorbe = p.absorbe; d.tour.fetch_add(1);
}
void Renvoi::rendre(const float* mono, int n, float* G, float* D) {
    auto& d = *d_;
    if (d.fond < 0) if (const uint32_t v = d.tour.load(); v != d.lu) {
        d.lu = v; const Reglage r = regler({d.x.load(), d.y.load(), d.z.load(), d.absorbe.load()});
        if (d.neuve) d.ici = r; else { d.vers = r; d.fond = 0; }
    }
    d.neuve = false;
    for (int i = 0; i < n; ++i, d.t = (d.t + 1) & (LONG - 1)) {
        const int t = d.t; const Reglage &a = d.ici, &b = d.vers; const bool passe = d.fond >= 0;
        const float u = passe ? float(d.fond + 1) / PASSAGE : 0;
        auto mele = [&](float p, float q) { return p + (q - p) * u; };
        const float x = std::isfinite(mono[i]) ? mono[i] : 0; d.ligne[t] = x;
        float s[2] = {0, 0};
        for (int e = 0; e < ECHOS; ++e) for (int k = 0; k < 2; ++k) {
            float v = a.fort[e][k] * d.ligne[(t - a.echo[e][k]) & (LONG - 1)];
            if (passe) v = mele(v, b.fort[e][k] * d.ligne[(t - b.echo[e][k]) & (LONG - 1)]);
            s[k] += v;
        }
        for (int k = 0; k < 2; ++k) { d.voile[k] += (passe ? mele(a.voile[k], b.voile[k]) : a.voile[k]) * (s[k] - d.voile[k]) + 1e-20f; s[k] = d.voile[k]; }
        // Huit lignes qui se nourrissent l'une l'autre : une matrice d'Hadamard mêle tout sans rien ajouter.
        const float w = d.flou[1].passe(d.flou[0].passe(x, t), t) * .35355339f; float h[LIGNES];
        for (int j = 0; j < LIGNES; ++j) {
            float v = a.rend[j] * d.boucle[j][(t - a.ligne[j]) & (COURT - 1)], o = a.sourd[j];
            if (passe) { v = mele(v, b.rend[j] * d.boucle[j][(t - b.ligne[j]) & (COURT - 1)]); o = mele(o, b.sourd[j]); }
            d.sourd[j] = v + (d.sourd[j] - v) * o + 1e-20f; h[j] = d.sourd[j];
        }
        const float f = passe ? mele(a.traine, b.traine) : a.traine;
        s[0] += f * .35355339f * (h[0] - h[1] + h[2] - h[3] + h[4] - h[5] + h[6] - h[7]);
        s[1] += f * .35355339f * (h[0] + h[1] - h[2] - h[3] + h[4] + h[5] - h[6] - h[7]);
        for (int m = 1; m < LIGNES; m *= 2) for (int j = 0; j < LIGNES; ++j) if (!(j & m)) { const float p = h[j], q = h[j + m]; h[j] = p + q; h[j + m] = p - q; }
        for (int j = 0; j < LIGNES; ++j) d.boucle[j][t & (COURT - 1)] = h[j] * .35355339f + (0b10010111 >> j & 1 ? w : -w);  // signes sans parenté avec ceux des sorties
        G[i] += s[0]; D[i] += s[1];
        if (passe && ++d.fond >= PASSAGE) { d.ici = d.vers; d.fond = -1; }
    }
}
}  // namespace sm
