// Ce que tous les sons calculés d'un lieu partagent : la voix, ce qui la fait sonner, ce qu'elle sait de la personne qui écoute.
// Lu par les autres fichiers Scene*.cpp ; seul, il ne produit rien. Rien ici n'alloue ni n'attend : tout vit au fil du son.
#ifndef RICOCHET_SCENE_COMMUN
#define RICOCHET_SCENE_COMMUN
#include "Scene.hpp"
#include "Son.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace sm::scene {
inline constexpr float PI2 = 6.2831853f, FE = 48000, DT = 1 / FE;
inline constexpr int BLOC = 64, MODES = 24, COUPS = 32, MEMOIRE = 1 << 17;

inline uint32_t melange(uint32_t h) { h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
inline float alea(uint32_t h) { return float(melange(h) & 0xffffff) / float(0x1000000); }
inline float entre(float a, float b, float u) { return a + (b - a) * u; }
inline float doux(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
inline float pole(float f) { return 1 - std::exp(-PI2 * std::min(f, 20000.f) * DT); }
inline float rampe(float tau) { return 1 - std::exp(-float(BLOC) * DT / tau); }  // approche d'une valeur, bloc par bloc

struct Hasard {
    uint32_t g = 1;
    float b() { g = g * 1664525u + 1013904223u; return float(int32_t(g)) * 4.6566e-10f; }   // -1 à 1
    float u() { return .5f + .5f * b(); }
    float dans(float a, float c) { return a + (c - a) * u(); }
    float autour(float x, float part) { return x * (1 + part * b()); }
};

struct Svf {  // passe-bande qui supporte qu'on bouge sa note à tout moment
    float a1 = 0, a2 = 0, k = 1, s1 = 0, s2 = 0;
    void note(float f, float q) { const float g = std::tan(.5f * PI2 * std::clamp(f, 20.f, 19000.f) * DT); k = 1 / q; a1 = 1 / (1 + g * (g + k)); a2 = g * a1; }
    float bande(float x) { const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a2 * (a2 / a1) * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return k * v1; }
};

// Un corps qui chante : ses notes ne changent pas avec la force du coup, seule l'attaque en réveille plus ou moins.
struct Banc {
    int n = 0;
    float f[MODES] = {}, po[MODES] = {}, en[MODES] = {}, c[MODES] = {}, s[MODES] = {}, re[MODES] = {}, im[MODES] = {};
    void mode(float fr, float amorti, float poids) {
        if (n == MODES || fr < 18 || fr > 18000) return;
        const float a = PI2 * fr * DT, d = std::exp(-amorti * DT); f[n] = fr; c[n] = d * std::cos(a); s[n] = d * std::sin(a); po[n] = en[n] = poids; re[n] = im[n] = 0; ++n;
    }
    void frappeA(float ou) { for (int k = 0; k < n; ++k) en[k] = po[k] * (.35f + .65f * std::fabs(std::sin(PI2 * .5f * ou * float(k + 1)))); }  // au bord ou au milieu, ce ne sont pas les mêmes notes
    void chanter(const float* x, float* m) {
        float r[MODES], q[MODES]; std::memcpy(r, re, sizeof r); std::memcpy(q, im, sizeof q);
        for (int i = 0; i < BLOC; ++i) {
            float y = 0;
            for (int k = 0; k < MODES; ++k) { const float a = r[k] * c[k] - q[k] * s[k] + x[i] * en[k]; q[k] = r[k] * s[k] + q[k] * c[k]; r[k] = a; }
            for (int k = 0; k < MODES; ++k) y += q[k];
            m[i] += y;
        }
        for (int k = 0; k < MODES; ++k) { const bool mort = std::fabs(r[k]) + std::fabs(q[k]) < 1e-9f; re[k] = mort ? 0 : r[k]; im[k] = mort ? 0 : q[k]; }
    }
};

// Les objets du lieu, calculés une fois à la création par la physique de Matiere.cpp.
struct Corps { int n = 0; Mode m[16]; };
struct Bibliotheque {
    Corps planche[6], dalle, porte, panneau, pied, assise, poutre, tole, levier, ressort, cle[3], bakelite, caisse, platre, boitier;
    Bibliotheque();
};
inline void charger(Banc& b, const Corps& c, int max, float ton, float gain, float amorti, float mini) {  // amorti : combien de fois plus vite qu'une pièce libre ; mini : ce que la pose lui retire de toute façon, 1/s
    for (int i = 0; i < std::min(max, c.n); ++i) b.mode(c.m[i].f * ton, std::max(c.m[i].amorti * amorti, mini + .02f * c.m[i].f), c.m[i].poids * gain * std::clamp(std::pow(c.m[i].f / 400, .4f), .5f, 2.2f));
}

struct Coup {  // un contact : il pousse le corps, claque dans l'air, écrase les grains de la surface
    float t = 0, d = .002f, corps = 0, clic = 0, bruit = 0, bas = 200, haut = 3000, monte = .0005f, tombe = .005f, ou = .3f;
    float z0 = 0, z1 = 0, z2 = 0; bool la = false, parti = false;
};
struct Grippe {  // deux surfaces qui collent puis lâchent : la cadence suit la vitesse, les accrocs sont attachés à la surface
    bool la = false; float t0 = 0, dure = 1e9f, v = 0, rang = 200, irr = .4f, corps = 1, clic = 0, large = .0004f;
    float tens = 0, seuil = .7f, x = 0, p1 = 0, p2 = 0, vu = 0; uint32_t id = 1;
};
struct Foule {  // des grains qu'on ne compte plus : gravier, papier, craquements
    bool la = false; float t0 = 0, dure = 1e9f, cadence = 0, f0 = 1000, f1 = 5000, tombe = .002f, amp = 0, rares = 3;
    static constexpr int G = 6; float c[G] = {}, s[G] = {}, re[G] = {}, im[G] = {}; int k = 0;
};
struct Frottis {  // une surface qui glisse sans accrocher
    bool la = false; float t0 = 0, dure = 1e9f, amp = 0, f0 = 800, f1 = 800, q = .7f, relief = .4f, cadence = 40, monte = .3f, corps = 0;
    float x = 0, vu = 0, l = 0, w = 0; uint32_t id = 1; Svf a, b;
};

enum Mat : uint8_t { Parquet, Tapis, Carrelage, Terre, Gravier, Comtoise, Cuisine, Salon, Bureau, Laine, Serrure, Paroles, Tonalite, Fidele, Inconnue };

struct Voix {
    int recette = -1, cle = 0; Mat matiere = Inconnue; uint32_t graine = 1, identite = 1; Hasard h;
    bool la = false, lache = false, finie = false, fantome = false, preparee = false; int muets = 0;
    float force = 1, voulue = 1, tl = 0, t = 0;   // tl : temps depuis qu'on l'a lâchée
    Banc b; Coup c[COUPS]; Grippe g[2]; Foule fo[2]; Frottis fr[3]; Svf f[8];
    float a[24] = {}, z[16] = {}, passe = 0; int e[8] = {};
    // sa place, tenue par Scene.cpp
    float p[3] = {}, etouffe = 0, attente = 0, sortie = 0, porte = 1; bool mourir = false;
    float gain = -1, coupe = 20000, l1 = 0, l2 = 0, d[3] = {0, 1, 0};
    void coup(const Coup& x) { Coup* p_ = &c[0]; for (auto& y : c) { if (!y.la) { p_ = &y; break; } if (y.t < p_->t) p_ = &y; } *p_ = x; p_->la = true; p_->parti = false; }
};

struct Commune {  // ce que les voix partagent d'un bloc à l'autre
    double t = 0;
    float peur = 0;                                          // lissée : elle monte en une seconde et demie, redescend en six
    int un = -1, deux = -1; float bpm = 62, battre = .9f, depuis = 0; bool second = false;   // le coeur : échantillon du bloc où tombe chaque bruit
    float silence = 0, silenceVoulu = 0;                     // 1 : tout le fond s'est retiré
    float vacarme = 0, vacarmeIci = 0;                       // ce que les horloges donnent à l'oreille
    float memoire[MEMOIRE] = {}; uint32_t ecrit = 0;         // tout ce que la personne a fait entendre, sec, à un mètre
    double dernierPas = -1e9; Mat solDuPas = Parquet; float forceDuPas = .8f, cadence = .6f; bool pasDeTrop = false;
    int planche = 0; uint32_t compte = 0; Hasard h{7919};
    const Bibliotheque* corps = nullptr;
};

void commun(Voix&, float* m);   // coups, accrocs, foules et frottis, puis le corps ; AJOUTE à m
typedef void (*Preparer)(Voix&, Commune&);
typedef void (*Rendre)(Voix&, Commune&, float* m);
enum Famille : uint8_t { Joueur, Monde, Rodeur, Fond, Intime, Couvre };   // Intime : dans le corps ou contre l'oreille
struct Programme { const char* nom; Famille famille; bool dure; float niveau, vie, fin, envoi; Preparer preparer; Rendre rendre; };
// dure : continue tant que la clé est redonnée. vie : durée si elle est appelée sans clé. fin : extinction une fois lâchée. envoi : part donnée à la pièce.

// ScenePas.cpp
void pasPrepare(Voix&, Commune&); void rodeurPrepare(Voix&, Commune&); void rodeurRend(Voix&, Commune&, float*); void dessusPrepare(Voix&, Commune&); void dessusRend(Voix&, Commune&, float*);
// SceneBois.cpp
void grincePrepare(Voix&, Commune&); void grinceRend(Voix&, Commune&, float*); void claquePrepare(Voix&, Commune&); void claqueRend(Voix&, Commune&, float*); void poigneePrepare(Voix&, Commune&); void loquetPrepare(Voix&, Commune&);
void murPrepare(Voix&, Commune&); void murRend(Voix&, Commune&, float*); void chaisePrepare(Voix&, Commune&); void chaiseRend(Voix&, Commune&, float*); void boisPrepare(Voix&, Commune&); void boisRend(Voix&, Commune&, float*);
void papierPrepare(Voix&, Commune&); void clePrepare(Voix&, Commune&); void verrePrepare(Voix&, Commune&);
// SceneCorps.cpp
void soufflePrepare(Voix&, Commune&); void souffleRend(Voix&, Commune&, float*); void retenuPrepare(Voix&, Commune&); void retenuRend(Voix&, Commune&, float*); void reprisPrepare(Voix&, Commune&); void reprisRend(Voix&, Commune&, float*);
void coeurPrepare(Voix&, Commune&); void coeurRend(Voix&, Commune&, float*); void souffleRodeurPrepare(Voix&, Commune&); void souffleRodeurRend(Voix&, Commune&, float*); void gorgePrepare(Voix&, Commune&); void gorgeRend(Voix&, Commune&, float*);
void silencePrepare(Voix&, Commune&); void silenceRend(Voix&, Commune&, float*);
// SceneMachines.cpp
void manivellePrepare(Voix&, Commune&); void manivelleRend(Voix&, Commune&, float*); void ventPrepare(Voix&, Commune&); void ventRend(Voix&, Commune&, float*); void gouttePrepare(Voix&, Commune&); void goutteRend(Voix&, Commune&, float*);
void frigoPrepare(Voix&, Commune&); void frigoRend(Voix&, Commune&, float*); void neonPrepare(Voix&, Commune&); void neonRend(Voix&, Commune&, float*); void disjoncteurPrepare(Voix&, Commune&); void disjoncteurRend(Voix&, Commune&, float*);
// SceneFil.cpp
void radioPrepare(Voix&, Commune&); void radioRend(Voix&, Commune&, float*); void sonneriePrepare(Voix&, Commune&); void sonnerieRend(Voix&, Commune&, float*); void decrochePrepare(Voix&, Commune&);
void lignePrepare(Voix&, Commune&); void ligneRend(Voix&, Commune&, float*); void echoPrepare(Voix&, Commune&); void echoRend(Voix&, Commune&, float*);
// SceneHorloges.cpp
void ticPrepare(Voix&, Commune&); void ticRend(Voix&, Commune&, float*); void remontoirPrepare(Voix&, Commune&); void remontoirRend(Voix&, Commune&, float*); void carillonPrepare(Voix&, Commune&); void carillonRend(Voix&, Commune&, float*);
}  // namespace sm::scene
#endif
