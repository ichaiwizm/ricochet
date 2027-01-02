// De la liste des bruits aux voix (fil du jeu), puis des voix aux échantillons (fil du son). Une voix est une fonction du temps du monde :
// le ralenti l'étire et la descend, la pause l'arrête, un retour en arrière la reprend où elle en était.
#include "Son.hpp"
#include "Tete.hpp"
#include "Balistique.hpp"
#include <cmath>
#include <cstring>
#include "Averse.hpp"
#include "Moteur.hpp"
namespace sm {
static constexpr float PI = 3.14159265f, IMPEDANCE = 413, RHO = 1.2f, SEUIL = 3e-4f;  // SEUIL : 23 dB, on n'entend pas moins
static constexpr int BLOC = 64, MODES = 16, VOIX = 384, MOTEURS = 4, AVANCE = 96, TETE = 32;
static constexpr int PLEINES = 48, RESERVE = 8;  // voix qui ont la direction complète, et têtes en plus pour celles qui entrent pendant que d'autres finissent
static constexpr float PORTE = 1 / 240.f;  // 5 ms pour ouvrir ou fermer sans clic

static uint32_t melange(uint32_t h) { h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
static float alea(uint32_t h) { return float(melange(h) & 0xffffff) / float(0x1000000); }
static float ecart(V3 a, V3 b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return std::sqrt(x * x + y * y + z * z); }

struct Son::Voix {
    enum Genre : uint8_t { Modes, Souffle, Onde, Bruine, Traine, Chant } genre = Modes;
    bool la = false, lancee = false;
    double t = 0;                // arrivée à l'oreille, temps du son
    V3 p{}; float r = 1;         // lieu ; distance pour laquelle les niveaux sont calculés
    float niveau = 0; int cle = -1;
    int n = 0;
    float f[MODES], am[MODES], re[MODES], im[MODES];
    float clic = 0, duree = 0;   // accélération de la pièce au choc ; souffle et onde : leur durée
    float amp = 0, coupe = 20000, bas = 0, monte = 0, tombe = 0;
    // état
    double tau = 0, tauH = 0, vu = 0;
    float lp1 = 0, lp2 = 0, hp = 0, cible = 0; uint32_t graine = 1;
    float g[2] = {-1, -1}, retard[2] = {0, 0}, ombre[2] = {0, 0}, passe[TETE + BLOC] = {};
    // Comment elle s'entend. Entre et Sort durent un bloc ; Vide laisse sortir ce que l'oreille simple retenait encore.
    enum Ecoute : uint8_t { Neuve, Simple, Entre, Vide, Pleine, Sort } ecoute = Neuve; int8_t place = -1; float fort = 0;
};
struct Son::Ordre {
    enum { Neuve, Vider, Temps, Moteur } quoi = Neuve;
    Voix v; Releve releve;
    double son = 0; float allure = 1; bool pause = false; Oreille o; float vent = 0, pluie = 0, sable = 0;
};
struct Son::File {  // un seul fil écrit, un seul lit ; jamais d'attente
    static constexpr size_t N = 1024;
    std::vector<Ordre> l{std::vector<Ordre>(N)};
    std::atomic<size_t> e{0}, s{0};
    Ordre* place() { size_t k = e.load(std::memory_order_relaxed); return k - s.load(std::memory_order_acquire) < N ? &l[k % N] : nullptr; }
    void poser() { e.fetch_add(1, std::memory_order_release); }
    Ordre* lire() { size_t k = s.load(std::memory_order_relaxed); return k < e.load(std::memory_order_acquire) ? &l[k % N] : nullptr; }
    void lu() { s.fetch_add(1, std::memory_order_release); }
};
struct Son::Table {
    Voix v[VOIX];
    double T = 0, cible = 0; float allure = 1; bool pause = true, neuf = true, vide = false;
    Oreille o; float vent = 0, ventNiveau = 0, vl[2][3] = {}, rafale = 0; double ventT = 0; uint32_t gv = 77;
    float porte = 0, niv = 0, gain = 0, vol = -1;
    float ligne[2][AVANCE] = {}; int k = 0;
    float g[BLOC], d[BLOC], m[BLOC];
    Averse averse; float pluie = 0, sable = 0;
    Machine machines[MOTEURS]; Voix lieu[MOTEURS][2];
    void voix(Voix&, int i0, float dT, float dH);
    // Une tête complète, prêtée à une voix. Rendue, elle finit de sonner `reste` blocs avant de servir à une autre.
    struct Place { Oreilles o; Voix* a = nullptr; int reste = 0; float q[3] = {0, 1, 0}, g = 0; };
    Place places[PLEINES + RESERVE]; Oreilles tuyaux[MOTEURS][2];
    float base[3][3] = {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}};  // droite, devant, dessus
    void tourner(const Oreille&);
    float vers(const Voix&, float* q) const;  // où elle est dans le repère de la tête ; rend sa distance
    void tete(Voix&);  // ce que `m` donne à chaque oreille
    void simple(Voix&, const float* entree);  // gauche et droite seulement
    bool prendre(Voix&); void rendrePlace(Voix&);
    void finir();      // avant chaque bloc : ce que les têtes rendues retiennent encore
    void partager();   // après chaque bloc : les places vont aux plus fortes
};

Son::Son() : file_(std::make_unique<File>()), table_(std::make_unique<Table>()) {}
Son::~Son() = default;
int Son::retardInterne() { return AVANCE; }
int Son::voixPleines() { return PLEINES; }

// MARK: fil du jeu
double Son::arrivee(double t, V3 p, V3 q) const {
    float r = std::max(ecart(p, q), .001f), w = 0;
    for (int i = 0; i < 3; ++i) w += air_.vent[i] * (q[i] - p[i]) / r;
    return t + decalage_ + r / (vitesseDuSon(air_.celsius) + w);
}
void Son::deposer(Voix& v) {
    // Un moteur couvre les petits bruits : ce qui sonne 26 dB sous lui ne s'entend pas, et ne coûte donc rien.
    if (v.genre == Voix::Modes && std::fabs(v.t - fondA_) < .1 && v.niveau < .05f * fond_) return;
    v.la = true;
    if (auto* o = file_->place()) { o->quoi = Ordre::Neuve; o->v = v; file_->poser(); } else ++perdues_;
}

static bool enEtoffe(const Vibrant& x) { return x.module < 1e9f && x.densite < 700; }                    // tissu, toile
static bool enGrains(const Vibrant& x) { return x.module < 1e8f && x.densite > 1500 && x.perte > .3f; }  // sable, terre en sac
void Son::sonner(const Vibrant& a, V3 p, double t, float J, float duree, float energie, const Obstacle& o, float r, int max, float clic) {
    Mode m[MODES];
    int n = modes(a, m, std::min(max, MODES));
    Voix v; v.t = t; v.p = p; v.r = r; v.clic = clic; v.duree = duree;
    const float c = vitesseDuSon(air_.celsius), aire = 2 * (a.taille[0] * a.taille[1] + a.taille[1] * a.taille[2] + a.taille[0] * a.taille[2]);
    float vit[MODES], somme = 0, poids = 0;
    auto g = [&](float f) { float x = 1.9f * f * duree; return std::pow(1 + x * x, a.rigidite < 3e7f ? -1.5f : -1.05f); };  // un choc mou ne réveille pas les aigus
    for (int i = 0; i < n; ++i) poids += m[i].poids * m[i].poids * g(m[i].f) * g(m[i].f);
    for (int i = 0; i < n; ++i) {
        vit[i] = (J >= 0 ? J / a.masse : std::sqrt(2 * energie / (a.masse * std::max(poids, 1e-9f)))) * m[i].poids * g(m[i].f);
        somme += .5f * a.masse * vit[i] * vit[i];
    }
    // Le bilan tient : la vibration ne prend jamais plus de 0,3 % de ce que le choc a perdu, le reste écrase et chauffe (estimation).
    // Ce qui boit ses vibrations n'en laisse sortir presque rien : la chair, le sable et la toile cognent sans sonner.
    const float mat = std::min(1.f, .05f / std::max(a.perte, 1e-3f)), part = .003f * mat;
    float k = J >= 0 && somme > part * energie ? std::sqrt(part * energie / somme) : J < 0 ? std::sqrt(mat) : 1;
    for (int i = 0; i < n; ++i) {
        float x = 2 * PI * m[i].f / c * std::sqrt(aire / (4 * PI)), ray = rayonne(x, a);
        float pr = IMPEDANCE * k * vit[i] * std::sqrt(ray * aire / PI) / r * masque(o, m[i].f, c) * airAbsorbe(m[i].f, r);
        if (pr < SEUIL * .1f) continue;
        v.f[v.n] = m[i].f; v.am[v.n] = m[i].amorti; v.re[v.n] = pr; v.im[v.n] = 0; ++v.n;
        v.niveau += pr;
    }
    v.clic *= masque(o, 1 / std::max(duree, 1e-4f), c) / r;
    v.niveau = std::max(v.niveau, v.clic);
    if (v.niveau > SEUIL) deposer(v);
}
void Son::bruine(V3 p, double t, float pr, float r, float bas, float haut, float monte, float tombe, uint32_t graine, const Obstacle& o) {
    const float c = vitesseDuSon(air_.celsius);
    Voix v; v.genre = Voix::Bruine; v.t = t; v.p = p; v.r = r; v.bas = bas; v.monte = monte; v.tombe = tombe; v.graine = graine | 1;
    v.coupe = haut;
    for (float f = 500; f < haut; f *= 1.4f) if (airAbsorbe(f, r) * masque(o, f, c) < .5f * masque(o, 300, c)) { v.coupe = f; break; }
    v.amp = v.niveau = pr * masque(o, .5f * (bas + v.coupe), c);
    if (v.niveau > SEUIL) deposer(v);
}
// Un bruit qui dure, reconnu à sa clé d'un relevé au suivant ; il s'éteint seul quand les relevés cessent.
void Son::tenir(int cle, V3 p, double t, float pr, float r, float bas, float haut, float bat, uint32_t graine, const Vibrant* corps, float chante) {
    if (pr < SEUIL) return;
    Voix v; v.genre = Voix::Traine; v.cle = cle; v.t = t; v.p = p; v.r = r; v.amp = v.niveau = pr; v.monte = std::max(bas, 1.f); v.coupe = haut; v.bas = bat; v.graine = graine | 1;
    if (corps) { Mode m[MODES]; v.n = modes(*corps, m, 6); for (int i = 0; i < v.n; ++i) { v.f[i] = m[i].f; v.am[i] = std::max(m[i].amorti, 12.f); v.re[i] = v.im[i] = 0; } v.duree = v.n ? chante : 0; }
    deposer(v);
}
void Son::souffle(V3 p, double t, float pr, float r, float duree, float coupure) {
    Voix v; v.genre = Voix::Souffle; v.t = t; v.p = p; v.r = r; v.amp = v.niveau = pr; v.duree = duree; v.coupe = coupure;
    if (pr > SEUIL) deposer(v);
}
// Le tonnerre : l'éclair est une ligne tordue de plus d'un kilomètre, et chaque bout s'entend à son heure. Tout près il claque d'abord ; loin, il ne reste que le roulement.
void Son::tonner(const Foudre& f, const Oreille& o) {
    const int N = ecart(f.p, o.p) < 1200 ? 14 : 8; V3 q = f.p;  // au loin tout roule ensemble : moins de bouts, la même force
    const Obstacle libre{};
    for (int i = 0; i < N; ++i) {
        const uint32_t h = f.graine * 31u + uint32_t(i) * 977u; const float r = std::max(ecart(q, o.p), 30.f), a = alea(h), haut = std::clamp(8e5f / r, 90.f, 6500.f);
        const float P = 16 * (.3f + .7f * f.force) * 100 / r * (i ? .45f + .75f * a : 1.5f) * std::sqrt(14.f / N);
        if (r < 700 && i < 3) souffle(q, arrivee(f.t, q, o.p), 1.6f * P, r, .0025f + r * 4e-6f, std::min(9000.f, haut * 2));
        bruine(q, arrivee(f.t, q, o.p) + .05 * a, P, r, 28, haut, r < 700 ? .003f : .02f + r * 3e-5f, .22f + r * 1.6e-4f + .35f * alea(h + 1), h + 5, libre);
        if (i % 2) bruine(q, arrivee(f.t, q, o.p) + 1.2 + 5 * alea(h + 2), .22f * P, r, 25, std::min(260.f, haut), .35f, .8f + .7f * alea(h + 3), h + 6, libre);  // ce que les collines renvoient
        q[0] += (alea(h + 7) - .5f) * 420; q[1] += f.haut / N; q[2] += (alea(h + 8) - .5f) * 420;
    }
}
static float coupure(const Obstacle& o, float r, float c) {  // là où il ne reste que la moitié de ce qui passe à 300 Hz
    float b = masque(o, 300, c);
    for (float f = 300; f < 20000; f *= 1.25f) if (airAbsorbe(f, r) * masque(o, f, c) < .5f * b) return f;
    return 20000;
}

// Une détonation : le souffle direct, son reflet au sol, l'écho des grands pans, puis ce que le paysage renvoie.
template <class F> void Son::detonation(const Simulation& s, V3 p, double t, const Oreille& o, F pression, float duree) {
    const float c = vitesseDuSon(air_.celsius), r = std::max(ecart(p, o.p), .15f);
    Obstacle ob = s.obstacle(p, o.p);
    auto duree_ = [&](float x) { return duree * std::pow(std::max(x, .3f) / 3, .2f); };  // l'onde s'étale en route
    const float pressionIci = pression(p, o.p, r);
    souffle(p, arrivee(t, p, o.p), pressionIci * masque(ob, 300, c), r, duree_(r), coupure(ob, r, c));
    const bool mou = s.leSol().rigidite < 1e8f;
    V3 q{p[0], -p[1], p[2]}; float R = ecart(q, o.p);
    if (p[1] > 0 && R > .1f) { Obstacle os = s.obstacle({p[0], .02f, p[2]}, o.p); souffle(q, arrivee(t, q, o.p), pression(p, o.p, R) * (mou ? .45f : .92f) * masque(os, 300, c), R, duree_(R), std::min(mou ? 1500.f : 12000.f, coupure(os, R, c))); }
    for (auto& w : s.parois()) {
        float a = 0, b = 0;
        for (int i = 0; i < 3; ++i) { a += (p[i] - w.c[i]) * w.n[i]; b += (o.p[i] - w.c[i]) * w.n[i]; }
        if (a < .02f || b < .02f) continue;
        V3 m; float u = 0, v = 0, k = a / (a + b);
        for (int i = 0; i < 3; ++i) { m[i] = p[i] - 2 * a * w.n[i]; float x = m[i] + (o.p[i] - m[i]) * k - w.c[i]; u += x * w.u[i]; v += x * w.v[i]; }
        if (std::fabs(u) > w.hu || std::fabs(v) > w.hv) continue;
        float x = ecart(m, o.p), renvoi = std::sqrt(1 - std::pow(10.f, -std::max(0.f, 20 * std::log10(std::max(500 * w.surfacique, 1.f)) - 47) / 10));
        // Un pan plus petit que l'onde en laisse passer une part autour (première zone de Fresnel, 500 Hz).
        renvoi *= std::min(1.f, 4 * w.hu * w.hv / (PI * c / 500 * a * b / (a + b)));
        souffle(m, arrivee(t, m, o.p), pression(p, o.p, x) * renvoi * .9f, x, duree_(x), 14000);
    }
    // Ce qui s'éparpille ne peut pas être plus grave que ce qui est parti : sous la note de l'onde (0,16 sur sa durée), un coup bref n'a presque rien à donner.
    auto grave = [&](float x) { return std::clamp(.16f / duree_(x), 25.f, 900.f); };
    // Les gaz continuent de souffler, le sol inégal éparpille : une traîne courte, le dixième du coup (relevés de Maher et Routh).
    bruine(p, arrivee(t, p, o.p) + duree, pressionIci * .12f, r, grave(r), 3000, duree * 2, .011f, uint32_t(t * 48000), ob);
    // Puis chaque touffe, chaque caillou des trente mètres alentour en rend un peu : 25 dB sous le coup, un dixième de seconde (prises réelles, SOURCES.md).
    if (air_.renvoi > 0) bruine(p, arrivee(t, p, o.p) + 5 * duree, pressionIci * .02f, r, grave(r), 2600, .004f, .06f, uint32_t(t * 48000) + 11, ob);
    if (air_.renvoi <= 0) return;
    for (int i = 0; i < 6; ++i) {
        static const float LOIN[] = {.06f, .15f, .45f, .8f, 1.25f, 2};
        float d = 2 * air_.relief * LOIN[i], an = 2 * PI * alea(uint32_t(i) * 31 + 5);
        V3 l{o.p[0] + std::cos(an) * d, 10, o.p[2] + std::sin(an) * d};
        bruine(l, t + decalage_ + d / c, pression(p, o.p, d) * air_.renvoi, d, std::min(grave(d), 500 / (1 + d / 400)), 1400 / (1 + d / 400), .01f + .03f * i, .08f + d / 1500, uint32_t(i * 7919 + 3), {});
    }
}

}  // namespace sm
#include "Arme.hpp"
namespace sm {
// Des feuilles et des rameaux écrasés : mille petits bruits secs. Ce qu'un houppier prend en se tassant, il le perd en rameaux brisés : la part qui devient bruit est celle d'un bois qui casse.
static constexpr float FROISSE = 3e-4f;
static float froisse(const Vibrant& f, float v) { return 5000 * std::pow(std::clamp(v / 3, .3f, 3.f), .3f) * std::sqrt(.1f / f.feuille); }

Obstacle Son::entre(const Simulation& s, const Bruit& b, const Oreille& o) {
    if (!nombreux_) return s.obstacle(b.p, o.p, b.a.exemplaire);
    const float large = std::clamp(ecart(b.p, o.p) / 40, .1f, 1.f);  // m : vu de l'oreille, moins de deux degrés
    const auto [x, neuf] = entre_.try_emplace({int(std::floor(b.p[0] / large)), int(std::floor(b.p[1] / large)), int(std::floor(b.p[2] / large)), b.a.exemplaire});
    if (neuf) x->second = s.obstacle(b.p, o.p, b.a.exemplaire);
    return x->second;
}

void Son::placer(const Simulation& s, const Bruit& b, const Oreille& o) {
    const float c = vitesseDuSon(air_.celsius), r = std::max(ecart(b.p, o.p), .15f);
    const double t = arrivee(b.t, b.p, o.p);
    const uint32_t graine = melange(uint32_t(b.t * 48000) ^ uint32_t(b.a.cle * 7919));
    const float champ = std::sqrt(IMPEDANCE / (2 * PI)) / r;  // d'une puissance en W à une pression, au-dessus du sol
    auto ca = [](const Vibrant& a) { return std::sqrt(a.module / a.densite); };
    switch (b.genre) {
    case Bruit::Choc: {
        // Trop faible pour s'entendre d'ici ? On ne calcule pas plus loin.
        if (std::sqrt(b.energie * .01f / .01f) * champ < SEUIL) return;
        Obstacle ob = entre(s, b, o);
        if (const Vibrant& f = b.a.feuille > 0 ? b.a : b.b; f.feuille > 0) {  // un feuillage s'écrase : une bouffée, d'autres suivent tant qu'il se tasse
            const float dure = .05f, haut = froisse(f, b.vitesse);
            bruine(b.p, t, std::sqrt(FROISSE * b.energie / dure) * champ * masque(ob, 2000, c), r, .12f * haut, std::min(haut, coupure(ob, r, c)), .3f * dure, dure, graine, ob); return;
        }
        float d = dureeChoc(b), J = 1.4f * b.masse * b.vitesse, clic = 0;
        // Du sable ne rebondit pas : il s'étale jusqu'à ce que sa face le porte, et ne s'arrête qu'au bout de cette course (150 kPa, sable meuble, estimation).
        for (auto* x : {&b.a, &b.b}) if (x->cle != -1 && enGrains(*x)) { const float s = std::min(b.energie / (1.5e5f * std::max(x->taille[0] * x->taille[1], 1e-4f)), .4f * x->taille[2]); d = std::max(d, std::min(2 * s / std::max(b.vitesse, .05f), .05f)); }
        const bool battant = b.duree > 0 || (b.b.cle != -1 && b.b.exemplaire == b.a.exemplaire && b.b.taille[0] * b.b.taille[1] > b.a.taille[0] * b.a.taille[1]);  // il plie avant de s'arrêter : son air part plus bas
        for (auto* x : {&b.a, &b.b}) if (x->masse > 0 && !(battant && x == &b.b)) {  // la pièce s'arrête net et pousse l'air
            float a = std::cbrt(x->masse / x->densite * .239f), k = 2 * a / (c * d), lie = b.duree > 0 ? std::max(1 - x->tenue, .02f) : 1;  // un montant ne recule qu'avec le mur qui le tient
            clic = std::max(clic, RHO * a * a * a / (2 * c) * 2 * J * lie / (x->masse * d) * PI / d / (1 + k * k));
        }
        if (b.b.cle == -1) { float a = std::sqrt(std::max(b.longueur, .003f) * .5f * b.vitesse * d); clic += RHO * std::min(a, b.a.taille[0]) * 2 * J / d * PI * PI / (d * d) / (b.b.rigidite * 2 * PI) / (1 + std::pow(2 * a / (c * d), 2.f)); }  // le sol recule
        sonner(b.a, b.p, t, J, d, b.energie, ob, r, 14, clic);
        if (b.b.cle != -1) sonner(b.b, b.p, t, J, d, battant ? .06f * b.energie : b.energie, ob, r, 8);  // tenu tout autour, un battant laisse l'essentiel au bâti (part calée sur les prises)
        if (b.energie > 1e-3f) {  // les grains de la surface s'écrasent : un bruit bref sans note (part estimée)
            // Un battant de bois ne touche son montant que par ses bosses : chacune n'arrête d'abord que le bois autour d'elle, une épaisseur de planche en tout sens, bien plus vite que la porte entière.
            const float bosse = b.duree > 0 ? std::min(d, PI * b.b.taille[2] * std::sqrt(10 * b.b.densite / b.b.rigidite)) : d;  // appui large d'un dixième de l'épaisseur (estimation)
            float haut = std::clamp(2.5f / bosse, 150.f, 9000.f), ka = 2 * PI * haut / c * .5f * b.a.taille[1], tombe = 3 * d + .002f;
            const float part = b.duree > 0 ? 1.2e-4f : 2e-5f;  // des planches clouées claquent en plus l'une sur l'autre (calé sur cinq vraies portes)
            bruine(b.p, t, std::sqrt(part * b.energie / tombe) * champ * std::min(1.f, ka), r, std::min(haut, 2.5f / d) * .1f, haut, d * .3f, tombe, graine, ob);
            // Ce qui est mou ne claque pas mais froisse : les plis d'une étoffe glissent, les grains d'un sac roulent l'un sur l'autre, bien plus aigu que le coup (parts estimées sur les prises).
            float froisse = 0, aigu = 0;
            for (auto* x : {&b.a, &b.b}) if (x->cle != -1 && (enGrains(*x) || enEtoffe(*x))) { const bool grains = enGrains(*x); froisse = std::max(froisse, grains ? 3e-5f : 1.5e-5f); aigu = std::max(aigu, grains ? 12000.f : 7000.f); }
            if (froisse > 0) { const float dure = aigu > 9000 ? .05f : .02f; bruine(b.p, t, std::sqrt(froisse * b.energie / dure) * champ, r, 500, aigu, d, dure, graine + 3, ob); }
        }
        // Une face large qui s'arrête chasse l'air devant elle : c'est le « vlan » d'une porte. Un quart de ce débit s'échappe, le reste tourne autour des bords (estimation).
        const Vibrant& face = battant ? b.b : b.a;
        if (const float A = std::min(face.taille[0] * face.taille[1], 1.5f); A > .01f && face.masse > 0) {
            const float arret = std::max(d, 1.5f * std::sqrt(A) / c);
            souffle(b.p, t, .25f * RHO * A * b.vitesse * std::min(1.f, b.masse / face.masse) / (2 * PI * r * arret) * masque(ob, 200, c), r, arret, coupure(ob, r, c));
        }
        break;
    }
    case Bruit::Jet: {
        const float M = b.vitesse / 343, haute = .2f * b.vitesse / b.longueur;  // un jet chante autour de 0,2 fois sa vitesse sur son diamètre (Strouhal)
        Obstacle ob = entre(s, b, o);
        if (b.duree > 0) {  // une amorce : un claquement sec, puis ses gaz qui s'échappent
            const float P = surpression(.03f * b.energie, std::max(r, .3f)) * masque(ob, 2000, c); souffle(b.p, t, P, r, 1.2e-4f, coupure(ob, r, c)); bruine(b.p, t, .3f * P, r, 900, 9000, 3e-4f, b.duree, graine, ob); return;
        }
        tenir(-2000 - b.a.cle, b.p, t, std::sqrt(1e-4f * std::pow(M, 5.f) * b.energie) * champ * masque(ob, 3000, c), r, .22f * haute, std::min({1.6f * haute, 14000.f, coupure(ob, r, c)}), 3.1f, graine);
        return;
    }
    case Bruit::Feu: {
        // Un feu gronde de ce que sa flamme varie : un milliardième de sa chaleur à cent kilowatts, davantage s'il est plus gros (estimation calée sur les prises, SOURCES.md).
        Obstacle ob = s.obstacle(b.p, o.p); const float P = std::sqrt(1e-9f * b.energie * std::sqrt(b.energie / 1e5f)) * champ * masque(ob, 300, c);
        tenir(-3000, b.p, t, P, r, 35, std::clamp(230 / std::sqrt(b.longueur), 150.f, 900.f), 1.5f / std::sqrt(b.longueur), graine);
        tenir(-3001, b.p, t, .35f * P, r, 900, 7000, 2.3f / std::sqrt(b.longueur), graine + 2);  // l'air avalé au pied des flammes
        // Le bois craque : l'eau et la sève enfermées crèvent leurs parois. Beaucoup de petits coups, peu de gros.
        if (b.fin <= 0) return;
        const float combien = std::min(12 * std::pow(b.fin * b.energie / 1e4f, .7f), 80.f) / 60;
        for (int i = 0; i < 4; ++i) {
            const uint32_t h = melange(graine + 977u * uint32_t(i)); if (alea(h) > combien / 4) continue;
            const float u = std::max(alea(h + 1), .002f), p1 = std::min(.022f * std::pow(1 / u, .85f), 3.f), d = 6e-5f + 3e-4f * alea(h + 2), an = 2 * PI * alea(h + 3), loin = .5f * b.longueur * alea(h + 4);
            const V3 p{b.p[0] + std::cos(an) * loin, b.p[1], b.p[2] + std::sin(an) * loin}; const double q = t + alea(h + 5) / 60;
            souffle(p, q, p1 / r * masque(ob, 2000, c), r, d, coupure(ob, r, c));
            bruine(p, q, .35f * p1 / r, r, 1200, 9000, 2e-4f, .002f + .012f * alea(h + 6) * alea(h + 7), h, ob);
        }
        return;
    }
    case Bruit::Feuillage: {
        // Un chêne à dix mètres par seconde fait environ 65 dB à cinq mètres, et chaque doublement du vent ajoute 13 à 14 dB (estimation, spectre calé sur les prises).
        // Les feuilles se cognent et glissent par le bord : plus l'air va vite, plus c'est clair ; une grande feuille est plus sourde.
        Obstacle ob = entre(s, b, o); const float u = b.vitesse / 10;
        const float P = std::sqrt(2.4e-7f * b.energie * std::pow(u, 1.5f)) * champ * masque(ob, 2000, c), haut = 5000 * std::pow(u, .3f) * std::sqrt(.1f / b.longueur);
        tenir(-7000 - b.a.cle, b.p, t, P, r, .12f * haut, std::min(haut, coupure(ob, r, c)), 0, graine);
        return;
    }
    case Bruit::Lames: case Bruit::Freine: {
        // Des lames grasses qui glissent l'une sur l'autre grincent à peine. Une garniture souffle tant qu'elle va vite, et le tambour se met à chanter quand elle ralentit :
        // le frottement monte alors que la vitesse baisse, et rend ce qu'il devrait prendre. Parts estimées d'après les niveaux relevés à un mètre.
        const bool lames = b.genre == Bruit::Lames; Obstacle ob = entre(s, b, o);
        const float lent = lames ? 0 : std::exp(-(b.vitesse / .8f) * (b.vitesse / .8f)) * std::min(1.f, b.vitesse / .1f), part = lames ? 1e-8f : 5e-10f + 1.2e-7f * lent;
        tenir(-4000 - b.a.cle, b.p, t, std::sqrt(part * b.energie) * champ * masque(ob, 1000, c), r, lames ? 150 : 300, std::min(lames ? 2500.f : 5000.f, coupure(ob, r, c)), lames ? 0 : b.vitesse / (2 * PI * std::max(b.longueur, .05f)), graine, &b.a, lames ? .7f : .1f + .85f * lent);
        return;
    }
    case Bruit::Frotte: case Bruit::Roule: {
        if (const Vibrant& f = b.a.feuille > 0 ? b.a : b.b; f.feuille > 0) {
            Obstacle ob = entre(s, b, o); const float haut = froisse(f, b.vitesse), P = std::sqrt(FROISSE * b.energie) * champ * masque(ob, 2000, c); if (P < SEUIL) return;
            tenir(-8000 - f.cle, b.p, t, P, r, .12f * haut, std::min(haut, coupure(ob, r, c)), 0, graine); return;
        }
        const bool gomme = b.a.module < 3e7f && b.a.densite > 1000 && b.a.masse > 1;
        if (b.genre == Bruit::Roule && gomme && b.vitesse > .5f) {
            // Un pneu qui roule : ses pavés tapent le sol et chassent l'air. Niveau et pente des mesures routières (CNOSSOS-EU, roulement) ; sur la terre ou l'herbe, il ne reste que le sourd.
            Obstacle ob = entre(s, b, o); const bool mou = s.leSol().rigidite < 1e8f;
            const float Lw = 96.8f + 2.2f * std::log10(std::max(b.a.masse, 5.f) / 12.7f) + 31 * std::log10(b.vitesse / 19.4f) - (mou ? 6 : 0);
            tenir(b.a.cle, b.p, t, std::sqrt(1e-12f * std::pow(10.f, .1f * Lw)) * champ * masque(ob, 700, c), r, mou ? 45 : 90, std::min(mou ? 600.f : 1400.f, coupure(ob, r, c)), 0, graine);
            tenir(-6000 - b.a.cle, b.p, t, std::sqrt(1e-12f * std::pow(10.f, .1f * (Lw - (mou ? 9 : 14)))) * champ * masque(ob, 2500, c), r, 1500, std::min(7000.f, coupure(ob, r, c)), 0, graine + 2);
            return;
        }
        Voix v; v.genre = Voix::Traine; v.t = t; v.p = b.p; v.r = r; v.cle = b.a.cle; v.graine = graine | 1;
        bool roule = b.genre == Bruit::Roule;
        // Un dix-millième du frottement part en bruit entre deux choses dures ; bien moins dès que l'une est de la gomme ou de la chair, et presque rien pour une étoffe (estimations).
        const bool mousse = b.a.module < 1e9f || (b.b.cle == -1 ? s.leSol().rigidite < 1e8f : b.b.module < 1e9f), etoffe = enEtoffe(b.a), grains = enGrains(b.a);  // le sable, lui, crisse
        v.amp = std::sqrt(b.energie * (etoffe ? 6e-8f : grains ? 2e-5f : mousse ? 3e-6f : 1e-4f)) * champ;
        v.coupe = std::clamp(b.vitesse / (roule ? .004f : grains ? .0001f : etoffe ? .0002f : .0006f), 80.f, 9000.f);  // les aspérités défilent : plus vite, plus aigu
        v.bas = roule ? b.vitesse / (2 * PI * std::max(b.longueur, .003f)) : 0;
        if (v.amp < SEUIL) return;
        Obstacle ob = entre(s, b, o);
        Mode m[MODES]; int n = modes(b.a, m, 8); float w = 0;
        for (int i = 0; i < n; ++i) { v.f[i] = m[i].f; v.am[i] = m[i].amorti + 15; float x = m[i].f / v.coupe; v.re[i] = v.im[i] = 0; v.am[i] = std::max(v.am[i], 30.f); w += (m[i].poids /= 1 + x * x) * m[i].poids; }
        v.n = n; v.amp *= masque(ob, std::min(v.coupe, 1000.f), c); v.niveau = v.amp;
        v.duree = n ? std::min(.7f, w) : 0;                          // part que la pièce chante, le reste est le contact nu
        deposer(v);
        break;
    }
    case Bruit::Casse: case Bruit::Tranche: {
        Obstacle ob = entre(s, b, o);
        float cm = ca(b.a), petit = std::cbrt(std::max(b.a.masse / b.a.densite, 1e-8f));
        bool lame = b.genre == Bruit::Tranche;
        float d = lame ? b.longueur / 4 : .002f + b.longueur / (.03f * cm);  // la fissure avance par à-coups, bien moins vite que le son dans la matière (estimation)
        int n = std::min(b.nombre, 6);
        for (int i = 0; i < n; ++i) sonner(b.a, b.p, t + d * alea(graine + uint32_t(i)), -1, .3f * petit / cm, b.energie * .02f / float(n), ob, r, 10);
        float haut = std::clamp(cm / (2 * std::max(petit * .5f, .004f)), 700.f, 9000.f);
        bruine(b.p, t, std::sqrt(3e-4f * b.energie / d) * champ, r, haut * .12f, haut, d * .1f, d, graine, ob);
        break;
    }
    case Bruit::Perce: {
        Obstacle ob = entre(s, b, o);
        float moy = std::max(.5f * (b.vitesse + b.fin), 20.f), d = std::max(b.longueur / moy, 2e-5f);
        sonner(b.a, b.p, t, b.masse * (b.vitesse - b.fin), std::min(d, .3f * b.a.taille[2] / ca(b.a) + 2e-5f), b.energie * .3f, ob, r, 14);
        float trou = std::cbrt(6 * b.energie / (PI * b.a.resistance)), haut = std::clamp(.25f * c / trou, 300.f, 9000.f), tombe = trou / 8;
        bruine(b.p, t, std::sqrt(1e-4f * b.energie / tombe) * champ, r, haut * .15f, haut * 1.6f, d * .3f, tombe, graine, ob);
        break;
    }
    case Bruit::Explose: {
        float W = b.energie / 4.6e6f;
        detonation(s, b.p, b.t, o, [&](V3, V3, float x) { return surpression(b.energie, x); }, 1.5e-3f * std::pow(W, 1 / 6.f) * std::sqrt(3.f));
        break;
    }
    case Bruit::Tire: {
        if (b.pression > 0) arme(s, b, o);
        if (size_t(b.nombre) < s.tirs().size()) claquer(s, b, s.tirs()[size_t(b.nombre)], o);
        break;
    }
    case Bruit::Moteur: {
        auto& m = b.moteur; Releve x; x.r = m; x.t = t; x.p[0] = b.p; x.p[1] = m.sortie; x.d[0] = r; x.d[1] = std::max(ecart(m.sortie, o.p), .15f);
        // Ce qui se trouve entre lui et l'oreille change lentement : on ne le relit qu'un relevé sur quatre.
        auto& f = filtres_[size_t(m.exemplaire) % filtres_.size()];
        if (f.compte++ % 4 == 0) for (int k = 0; k < 2; ++k) { Obstacle ob = s.obstacle(x.p[k], o.p, m.exemplaire); f.coupe[k] = coupure(ob, x.d[k], c); f.passe[k] = masque(ob, 300, c); }
        for (int k = 0; k < 2; ++k) { x.coupe[k] = f.coupe[k]; x.passe[k] = f.passe[k]; }
        if (m.regime > 0 && std::max(x.passe[0] / x.d[0], x.passe[1] / x.d[1]) < SEUIL) return;
        Mode q[MODES]; Vibrant bloc = b.a; bloc.tenue = 0; x.n = modes(bloc, q, 8);
        for (int i = 0; i < x.n; ++i) { x.f[i] = q[i].f; x.poids[i] = q[i].poids; }
        tolesDuBloc(x, bloc);
        // Le tuyau est taillé pour que les gaz y passent à 70 m/s à plein régime.
        x.section = m.cylindree * m.regimeMax / 120 * 2.5f / 70; x.longueur = std::clamp(1.2f * ecart(b.p, m.sortie), .4f, 7.f); x.pot = b.b.masse > 0;
        if (x.pot) { x.chambre = std::clamp(b.b.taille[0], .2f, 1.2f); x.enfle = std::clamp(.785f * b.b.taille[1] * b.b.taille[2] / x.section, 2.f, 14.f); x.longueur = std::max(.4f, x.longueur - x.chambre); }
        const float ici = 1.3f * std::pow(m.cylindree / .0078f, .6f) * std::pow(m.regime / 700, 1.2f) * (.8f + m.charge) * std::max(x.passe[0] / x.d[0], x.passe[1] / x.d[1]);
        if (std::fabs(t - fondA_) > .02 || ici > fond_) { fond_ = ici; fondA_ = t; }
        if (auto* q_ = file_->place()) { q_->quoi = Ordre::Moteur; q_->releve = x; file_->poser(); } else ++perdues_;
        break;
    }
    }
}

void Son::claquer(const Simulation& s, const Bruit& b, const Tir& tir, const Oreille& o) {
    const float c = vitesseDuSon(air_.celsius);
    auto onde = [&](V3 q, float part) {
        auto k = claquement(b, tir, q, c);
        if (!k.la) return;
        float x = std::max(ecart(k.p, q), .1f);
        Obstacle ob = s.obstacle(k.p, o.p);
        Voix v; v.genre = Voix::Onde; v.t = k.t + decalage_; v.p = k.p; v.r = x; v.amp = v.niveau = k.pression * part * masque(ob, 1000, c); v.duree = k.duree; v.coupe = std::min(part < 1 ? 5000.f : 20000.f, coupure(ob, x, c));
        deposer(v);
    };
    onde(o.p, 1); onde({o.p[0], -o.p[1], o.p[2]}, s.leSol().rigidite < 1e8f ? .4f : .85f);
}
void Son::appeler(const Simulation& s, const Appel& a, const Oreille& o) {
    const float c = vitesseDuSon(air_.celsius);
    if (a.quoi == Appel::Coup || a.quoi == Appel::Precision) {  // la même voix qu'une vraie balle de cette arme
        const auto& M = munitions(); const char* nom = a.quoi == Appel::Precision ? "308" : "39"; const auto i = std::find_if(M.begin(), M.end(), [&](auto& m) { return m.nom.find(nom) != std::string::npos; }); const Projectile& m = i == M.end() ? M[0] : *i;
        const float L = std::max(ecart(a.p, a.vers), .1f); Bruit b{Bruit::Tire}; b.t = a.t; b.p = a.p; for (int k = 0; k < 3; ++k) b.d[size_t(k)] = (a.vers[size_t(k)] - a.p[size_t(k)]) / L;
        b.vitesse = m.vitesse; b.masse = m.masse; b.calibre = m.calibre; b.nombre = 1 << 30; b.longueur = 1.25f * m.masse / (11000 * .785f * m.calibre * m.calibre); b.pression = 4000 * std::sqrt(m.energie() / 3845); b.duree = 5e-4f * std::pow(m.energie() / 3845, 1 / 6.f);
        arme(s, b, o); Tir tir; tir.depart = a.t; tir.balle = m; tir.trajet.push_back({a.t, a.t + L / m.vitesse, a.p, a.vers, m.vitesse}); claquer(s, b, tir, o); return;
    }
    const float r = std::max(ecart(a.p, o.p), 1.f); const Obstacle ob = s.obstacle(a.p, o.p);
    if (a.quoi == Appel::Roquette) {  // le départ, puis ce qui file : on l'entend passer d'un bout à l'autre
        const float P = 900 / r * masque(ob, 500, c); souffle(a.p, arrivee(a.t, a.p, o.p), P, r, .002f, 6000); bruine(a.p, arrivee(a.t, a.p, o.p), .5f * P, r, 60, 5000, .003f, .12f, a.graine, ob);
        const float L = ecart(a.p, a.vers); for (float x = 5; x < L; x += 7) { V3 p; for (size_t k = 0; k < 3; ++k) p[k] = a.p[k] + (a.vers[k] - a.p[k]) * x / L; const float d = std::max(ecart(p, o.p), 1.f); bruine(p, arrivee(a.t + x / 120, p, o.p), 2.2f / d, d, 350, 3500, .03f, .05f, a.graine + uint32_t(x) * 77, {}); }
        return;
    }
    Voix v; v.genre = Voix::Chant; for (int k = 0; k < 3; ++k) v.re[k] = v.im[k] = 0; v.p = a.p; v.r = r; v.graine = a.graine | 1; v.t = arrivee(a.t, a.p, o.p); const float h = alea(a.graine), g = alea(a.graine + 5); float P = 0;
    switch (a.quoi) {  // bas : 0 une note, 1 un sifflet à bille, 2 ce qui tombe, 3 une voix
    case Appel::Bip: P = .9f; v.bas = 0; v.f[0] = v.f[1] = v.f[2] = 2100; v.duree = .055f; v.monte = .002f; v.tombe = .008f; break;
    case Appel::Sifflet: P = 16; v.bas = 1; v.f[0] = 2500; v.f[1] = 2850; v.f[2] = 2750; v.duree = .55f; v.monte = .015f; v.tombe = .03f; break;
    case Appel::Chute: P = 20; v.t = a.t + decalage_; v.bas = 2; v.f[0] = 2300; v.f[1] = 1700; v.f[2] = 900; v.duree = std::max(a.dure - .03f, .2f); v.monte = .15f; v.tombe = .01f; break;  // il va plus vite que le retard du son ne compte : il finit quand ça éclate
    default: { const float f = 175 + 120 * h; P = 9; v.bas = 3; v.f[0] = f; v.f[1] = f * (1.5f + .35f * g); v.f[2] = f * (1.05f + .3f * h); v.duree = .32f + .5f * g; v.monte = .03f; v.tombe = .07f; break; }
    }
    v.coupe = coupure(ob, r, c); v.amp = v.niveau = P / r * std::max(masque(ob, 900, c), .3f); if (v.niveau > SEUIL) deposer(v);
}

void Son::taire() {
    if (auto* q = file_->place()) { q->quoi = Ordre::Vider; file_->poser(); }
    sauter_ = true;
}

void Son::suivre(const Simulation& s, const Oreille& o, double dt, double allure, bool pause) {
    const double v = s.vue();
    if (s.monde() != monde_) { monde_ = s.monde(); sauter_ = true; suivant_ = 0; vue_ = -1; decalage_ = 0; }
    // Le temps n'est pas venu là tout seul : on l'a déplacé.
    if (vue_ >= 0 && (v < vue_ - 1e-9 || v > vue_ + dt * allure + 2 * Simulation::PAS)) sauter_ = true;
    double avance = vue_ >= 0 ? v - vue_ : 0; const double avant = son_;
    vue_ = v; pause_ = pause;
    auto& l = s.bruits();
    if (!pause) {
        if (sauter_) {
            sauter_ = false; decalage_ = 0; tonne_ = v - 15;
            if (auto* q = file_->place()) { q->quoi = Ordre::Vider; file_->poser(); }
            // Ce qui sonnait encore à cette heure-là reprend en cours de route.
            suivant_ = s.premierBruit() + size_t(std::lower_bound(l.begin(), l.end(), v - 2, [](auto& x, double t) { return x.t < t; }) - l.begin());
        } else if (s.auRepos()) decalage_ += std::max(0., dt * allure - avance);
        son_ = v + decalage_;
        suivant_ = std::max(suivant_, s.premierBruit());
        entre_.clear(); { size_t n = 0; for (size_t i = suivant_ - s.premierBruit(); i < l.size() && l[i].t < v + .02; ++i) ++n; nombreux_ = n > 40; }
        while (suivant_ - s.premierBruit() < l.size() && l[suivant_ - s.premierBruit()].t < v + .02) {
            auto& b = l[suivant_++ - s.premierBruit()];
            // Après un saut, un choc sonne encore une demi-seconde, une détonation plus longtemps ; ce qui dure n'a besoin que de son dernier relevé.
            const bool dure = b.genre == Bruit::Frotte || b.genre == Bruit::Roule || (b.genre >= Bruit::Jet && b.genre != Bruit::Moteur);
            if (b.t > v - (dure ? .1 : .6) || b.genre == Bruit::Tire || b.genre == Bruit::Explose) placer(s, b, o);
        }
    }
    nombreux_ = false;
    if (!pause) for (auto& f : foudre_) if (f.t > tonne_ + .1 && f.t < v + .02) { tonne_ = f.t; tonner(f, o); }
    if (!appels_.empty() && appels_.back().rang < appele_) appele_ = 0;
    if (!pause) for (auto& a : appels_) if (a.rang > appele_) { if (a.t >= v + .02) break; appele_ = a.rang; if (a.t > v - .5) appeler(s, a, o); }
    // Au repos l'heure du monde s'arrête, le vent non : les feuilles se relisent alors à l'heure de l'air.
    if (!pause && s.auRepos() && v >= s.tete() - 1e-9) { std::vector<Bruit> l; s.feuillages(s.tete(), l); for (auto& b : l) { b.t = v; placer(s, b, o); } }
    if (auto* q = file_->place()) {
        q->quoi = Ordre::Temps; q->son = son_; q->pause = pause; q->o = o;
        q->allure = float(dt > 0 && son_ > avant && son_ - avant < dt * allure ? std::max((son_ - avant) / dt, .5 * allure) : allure);
        q->vent = ecart(air_.vent, {0, 0, 0}); q->pluie = air_.pluie; q->sable = air_.sable; file_->poser();
    }
}

// MARK: fil du son
void Son::Table::voix(Voix& v, int i0, float dT, float dH) {
    for (int i = 0; i < i0; ++i) m[i] = 0;
    auto bruit = [&] { v.graine = v.graine * 1664525u + 1013904223u; return float(int32_t(v.graine)) * 4.6566e-10f; };
    auto pole = [&](float f) { return 1 - std::exp(-2 * PI * std::min(f * dH, .45f)); };
    const double fin = v.tau + double(BLOC - i0) * dT;
    switch (v.genre) {
    case Voix::Modes: case Voix::Traine: {
        float c[MODES], s[MODES], e[MODES] = {};
        const bool traine = v.genre == Voix::Traine;
        for (int k = 0; k < MODES; ++k) { c[k] = s[k] = 0; if (k >= v.n) { v.re[k] = v.im[k] = 0; continue; } float a = 2 * PI * v.f[k] * dH, d = std::exp(-v.am[k] * dT); if (a > 3) d = 0; c[k] = d * std::cos(a); s[k] = d * std::sin(a); if (traine) e[k] = std::sqrt(12 * v.am[k] * dT / std::max(v.n, 1)); }
        if (!traine) {
            for (int i = i0; i < BLOC; ++i) {
                float x = 0;
                for (int k = 0; k < MODES; ++k) { float r = v.re[k] * c[k] - v.im[k] * s[k]; v.im[k] = v.re[k] * s[k] + v.im[k] * c[k]; v.re[k] = r; }
                for (int k = 0; k < MODES; ++k) x += v.im[k];
                double u = v.tauH + (i - i0 + 1) * double(dH);
                if (v.clic > 0 && u < v.duree) x += v.clic * std::sin(2 * PI * float(u) / v.duree);
                m[i] = x;
            }
            float reste = 0; for (int k = 0; k < v.n; ++k) reste += std::fabs(v.re[k]) + std::fabs(v.im[k]);
            if (reste < SEUIL * .2f && v.tauH > v.duree) v.la = false;
        } else {
            float a = 1 - std::exp(-dT / .006f), l = pole(v.coupe), h = pole(v.monte > 0 ? v.monte : v.coupe * .08f), n = std::sqrt(3 / std::max(l, 1e-4f)) * 1.3f;
            for (int i = i0; i < BLOC; ++i) {
                v.amp += (v.cible - v.amp) * a;
                float w = bruit(), x = 0, tour = v.bas > 0 ? .65f + .35f * std::sin(2 * PI * v.bas * float(std::fmod(v.tau + (i - i0) * double(dT), 1000.))) : 1;
                for (int k = 0; k < MODES; ++k) { float r = v.re[k] * c[k] - v.im[k] * s[k] + w * e[k]; v.im[k] = v.re[k] * s[k] + v.im[k] * c[k]; v.re[k] = r; }
                for (int k = 0; k < MODES; ++k) x += v.im[k];
                v.lp1 += l * (w - v.lp1); v.lp2 += l * (v.lp1 - v.lp2); v.hp += h * (v.lp2 - v.hp);
                m[i] = v.amp * tour * (x * v.duree + (v.lp2 - v.hp) * n * (1 - v.duree));
            }
            if (T > v.vu + .03) v.cible = 0;
            if (v.cible == 0 && v.amp < SEUIL * .3f) v.la = false;
        }
        break;
    }
    case Voix::Souffle: case Voix::Onde: {
        // La moyenne exacte sur l'échantillon : un front plus court que lui ne se replie pas dans les graves.
        auto F = [&](double t) { float x = float(t / v.duree); if (v.genre == Voix::Onde) { x = std::min(x, 1.f); return x - x * x; } return std::exp(-x) * x; };
        const float l = pole(v.coupe); float a = F(v.tauH);
        for (int i = i0; i < BLOC; ++i) { float b = F(v.tauH + (i - i0 + 1) * double(dH)); v.lp1 += l * (v.amp * (b - a) * v.duree / dH - v.lp1); v.lp2 += l * (v.lp1 - v.lp2); m[i] = v.lp2; a = b; }
        if (v.tauH > v.duree * 14 && std::fabs(v.lp2) < SEUIL) v.la = false;
        break;
    }
    case Voix::Chant: {
        // Une note qui glisse de f[0] à f[2] en passant par f[1]. `vu` : où en est sa phase, en tours ; re, im : ce que la gorge fait résonner.
        const float l = pole(v.coupe); float c[3], s[3], e[3]; constexpr float F[3] = {760, 1350, 2650}, B[3] = {90, 130, 220}, G[3] = {1, .8f, .45f};
        for (int k = 0; k < 3; ++k) { const float a = 2 * PI * F[k] * dH, d = std::exp(-PI * B[k] * dH); c[k] = d * std::cos(a); s[k] = d * std::sin(a); e[k] = (1 - d) * G[k]; }
        for (int i = i0; i < BLOC; ++i) {
            const float u = float(v.tau + (i - i0) * double(dT)), k = std::clamp(u / v.duree, 0.f, 1.f), porte = std::min(1.f, u / v.monte) * (u > v.duree ? std::exp(-(u - v.duree) / v.tombe) : 1); const float w = bruit(); v.hp += .004f * (w - v.hp);
            float f = k < .5f ? v.f[0] + (v.f[1] - v.f[0]) * 2 * k : v.f[1] + (v.f[2] - v.f[1]) * (2 * k - 1), x = 0;
            if (v.bas == 1) f *= 1 + .035f * std::sin(2 * PI * 38 * u); else if (v.bas == 3) f *= 1 + .5f * v.hp + .015f * std::sin(2 * PI * 6.5f * u);
            v.vu += double(f) * dH; v.vu -= std::floor(v.vu); const float ph = float(v.vu), n = std::sin(2 * PI * ph);
            if (v.bas == 0) x = n + .3f * std::sin(4 * PI * ph);
            else if (v.bas == 1) x = n * (.72f + .28f * std::sin(2 * PI * 38 * u)) + .10f * w;
            else if (v.bas == 2) x = (n * .8f + .25f * std::sin(4 * PI * ph) + .16f * w) * (.12f + .88f * k * k);
            else { const float q = (2 * ph - 1) + .25f * w; for (int j = 0; j < 3; ++j) { const float r = v.re[j] * c[j] - v.im[j] * s[j] + q; v.im[j] = v.re[j] * s[j] + v.im[j] * c[j]; v.re[j] = r; x += 2.4f * e[j] * v.im[j]; } }
            v.lp1 += l * (v.amp * porte * x - v.lp1); m[i] = v.lp1;
        }
        if (v.tau > v.duree + 8 * v.tombe) v.la = false;
        break;
    }
    case Voix::Bruine: {
        const float l = pole(v.coupe), h = pole(v.bas), n = 1.9f / std::sqrt(std::max(l, 1e-4f));
        for (int i = i0; i < BLOC; ++i) {
            float u = float(v.tau + (i - i0) * double(dT)), e = (1 - std::exp(-u / std::max(v.monte, 1e-5f))) * std::exp(-u / v.tombe);
            v.lp1 += l * (bruit() - v.lp1); v.lp2 += l * (v.lp1 - v.lp2); v.hp += h * (v.lp2 - v.hp);
            m[i] = v.amp * e * n * (v.lp2 - v.hp);
        }
        if (v.tau > v.tombe * 3 && v.amp * std::exp(-float(v.tau) / v.tombe) < SEUIL) v.la = false;
        break;
    }
    }
    v.tau = fin; v.tauH += double(BLOC - i0) * dH;
    tete(v);
}
void Son::Table::tourner(const Oreille& q) {
    o = q; auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    float d[3] = {q.droite[0], q.droite[1], q.droite[2]}, a[3] = {q.avant[0], q.avant[1], q.avant[2]}; const float l = std::sqrt(dot(d, d));
    if (!(l > .1f)) return;  // regard à la verticale : la tête garde son dernier sens
    for (float& x : d) x /= l;
    if (dot(a, a) < 1e-6f) { a[0] = d[2]; a[1] = 0; a[2] = -d[0]; }
    const float k = dot(a, d); for (int i = 0; i < 3; ++i) a[i] -= k * d[i];
    const float n = std::sqrt(dot(a, a)); if (!(n > 1e-3f)) return;
    for (int i = 0; i < 3; ++i) { base[0][i] = d[i]; base[1][i] = a[i] / n; }
    for (int i = 0; i < 3; ++i) { const int j = (i + 1) % 3, m = (i + 2) % 3; base[2][i] = base[0][j] * base[1][m] - base[0][m] * base[1][j]; }
}
float Son::Table::vers(const Voix& v, float* q) const {
    float x[3], r = 0; for (int i = 0; i < 3; ++i) { x[i] = v.p[i] - o.p[i]; r += x[i] * x[i]; }
    r = std::sqrt(r); const float l = std::max(r, 1e-4f);
    for (int k = 0; k < 3; ++k) q[k] = (x[0] * base[k][0] + x[1] * base[k][1] + x[2] * base[k][2]) / l;
    if (r < .3f) {  // tout contre soi, un son n'a plus vraiment de côté : il glisse vers le milieu
        q[0] *= std::max(r, .15f) / .3f; const float reste = std::sqrt(std::max(0.f, 1 - q[0] * q[0])), h = std::sqrt(q[1] * q[1] + q[2] * q[2]);
        if (h > 1e-3f) { q[1] *= reste / h; q[2] *= reste / h; } else { q[1] = reste; q[2] = 0; }
    }
    return std::max(r, .15f);
}
bool Son::Table::prendre(Voix& v) {
    for (int k = 0; k < PLEINES + RESERVE; ++k) if (auto& p = places[k]; !p.a && p.reste <= 0) { p.o.vider(); p.a = &v; v.place = int8_t(k); return true; }
    return false;
}
void Son::Table::rendrePlace(Voix& v) {
    if (v.place < 0) return;
    auto& p = places[v.place]; p.a = nullptr; p.reste = 2; v.place = -1;  // deux blocs : plus que ce que la tête retient
}
void Son::Table::tete(Voix& v) {
    float q[3]; const float r = vers(v, q), gain = v.r / r;
    float e = 0; for (int i = 0; i < BLOC; ++i) e += m[i] * m[i];
    v.fort = std::max(std::sqrt(e / BLOC) * gain, .95f * v.fort);
    if (v.ecoute == Voix::Neuve) v.ecoute = prendre(v) ? Voix::Pleine : Voix::Simple;
    if (v.ecoute == Voix::Simple) return simple(v, m);
    // D'une écoute à l'autre, la voix se partage entre les deux le temps d'un bloc.
    float a[BLOC], b[BLOC];
    for (int i = 0; i < BLOC; ++i) { const float u = float(i + 1) / BLOC, k = v.ecoute == Voix::Entre ? u : v.ecoute == Voix::Sort ? 1 - u : 1; a[i] = m[i] * k; b[i] = m[i] - a[i]; }
    auto& p = places[v.place]; std::copy(q, q + 3, p.q); p.g = gain;
    p.o.rendre(a, BLOC, q[0], q[1], q[2], gain, g, d);
    if (v.ecoute != Voix::Pleine) simple(v, b);
    if (v.ecoute == Voix::Entre) v.ecoute = Voix::Vide;
    else if (v.ecoute == Voix::Vide) v.ecoute = Voix::Pleine;
    else if (v.ecoute == Voix::Sort) { rendrePlace(v); v.ecoute = Voix::Simple; }
}
void Son::Table::finir() {
    static constexpr float RIEN[BLOC] = {};
    for (auto& p : places) if (!p.a && p.reste > 0) { --p.reste; p.o.rendre(RIEN, BLOC, p.q[0], p.q[1], p.q[2], p.g, g, d); }
}
void Son::Table::partager() {
    int prises = 0; Voix *faible = nullptr, *forte = nullptr;
    for (auto& p : places) {
        if (p.a && !p.a->la) rendrePlace(*p.a);  // elle a fini de sonner
        if (p.a) { if (p.a->ecoute == Voix::Pleine) { ++prises; if (!faible || p.a->fort < faible->fort) faible = p.a; } else if (p.a->ecoute != Voix::Sort) ++prises; }
    }
    for (auto& x : v) if (x.la && x.ecoute == Voix::Simple && (!forte || x.fort > forte->fort)) forte = &x;
    // Une voix prend la place d'une autre si elle est deux fois plus forte : sans cette marge, deux voix voisines se l'échangeraient sans fin.
    if (forte && (prises < PLEINES || (faible && forte->fort > 2 * faible->fort)) && prendre(*forte)) { forte->ecoute = Voix::Entre; ++prises; }
    if (prises > PLEINES && faible) { faible->ecoute = Voix::Sort; std::memset(faible->passe, 0, sizeof faible->passe); for (int k = 0; k < 2; ++k) { faible->g[k] = -1; faible->ombre[k] = 0; } }
}
void Son::Table::simple(Voix& v, const float* entree) {
    // Où ça se passe : l'oreille d'en face reçoit plus tard, moins fort et moins clair (tête de 8,75 cm, Woodworth).
    float x[3], r = 0, s = 0;
    for (int i = 0; i < 3; ++i) { x[i] = v.p[i] - o.p[i]; r += x[i] * x[i]; }
    r = std::max(std::sqrt(r), .15f);
    for (int i = 0; i < 3; ++i) s += x[i] / r * o.droite[i];
    s = std::clamp(s, -1.f, 1.f) * std::min(1.f, r / .3f);
    std::memmove(v.passe, v.passe + BLOC, TETE * sizeof(float));
    std::memcpy(v.passe + TETE, entree, BLOC * sizeof(float));
    for (int k = 0; k < 2; ++k) {
        float cote = k ? s : -s, loin = std::max(0.f, -cote), th = std::asin(loin);
        float g1 = v.r / r * (1 + .12f * cote - .33f * loin), d1 = .0875f / 343 * (th + loin) * FREQUENCE;
        bool neuve = v.g[k] < 0; if (neuve) { v.g[k] = g1; v.retard[k] = d1; }
        float lo = 1 - std::exp(-2 * PI * std::min(.45f, 18000 * std::pow(.09f, loin) / FREQUENCE)), *s_ = k ? d : g;
        for (int i = 0; i < BLOC; ++i) {
            float u = float(i + 1) / BLOC, y = v.retard[k] + (d1 - v.retard[k]) * u, z = TETE + i - y; int e = int(z); float f = z - e;
            float w = v.passe[e] + (v.passe[std::min(e + 1, TETE + BLOC - 1)] - v.passe[e]) * f;
            v.ombre[k] += lo * (w - v.ombre[k]);
            s_[i] += v.ombre[k] * (v.g[k] + (g1 - v.g[k]) * u);
        }
        v.g[k] = g1; v.retard[k] = d1;
    }
}

void Son::rendre(float* G, float* D, int n) {
    auto& t = *table_;
    static_assert(TETE > 32 - 1);
    int fait = 0;
    // Le rendu va par blocs entiers ; ce qui dépasse attend le prochain appel.
    while (fait < n) {
        if (t.k % BLOC == 0) {
            while (!t.vide) {
                auto* q = file_->lire();
                if (!q) break;
                if (q->quoi == Ordre::Vider) t.vide = true;
                else if (q->quoi == Ordre::Temps) {
                    t.cible = q->son - RETARD_S * q->allure; t.allure = q->allure; t.pause = q->pause; t.tourner(q->o); t.vent = q->vent; t.pluie = q->pluie; t.sable = q->sable;
                    if (t.neuf && !t.pause) { t.T = t.cible; t.neuf = false; }
                } else if (q->quoi == Ordre::Moteur) {
                    Machine* p = nullptr; const int ex = q->releve.r.exemplaire;
                    for (auto& x : t.machines) if (x.la && x.cle == ex) p = &x;
                    if (!p) for (auto& x : t.machines) if (!x.la) { p = &x; p->vider(); p->cle = ex; for (auto& v : t.lieu[p - t.machines]) { v = Voix{}; v.r = 1; } for (auto& o : t.tuyaux[p - t.machines]) o.vider(); break; }
                    if (p) p->poser(q->releve); else ++perdues_;
                } else {
                    Voix* p = nullptr; float bas = q->v.niveau;
                    if (q->v.genre == Voix::Traine) for (auto& v : t.v) if (v.la && v.genre == Voix::Traine && v.cle == q->v.cle) {
                        v.cible = q->v.amp; v.vu = q->v.t; v.coupe = q->v.coupe; v.monte = q->v.monte; v.duree = q->v.duree; v.bas = q->v.bas; v.p = q->v.p; v.r = q->v.r; p = &v; break;
                    }
                    if (!p) {
                        for (auto& v : t.v) if (!v.la) { p = &v; break; }
                        // Plus de place : la voix la plus faible, déjà couverte par les autres, laisse la sienne.
                        if (!p) for (auto& v : t.v) if (v.niveau < bas && v.genre != Voix::Traine) { bas = v.niveau; p = &v; }
                        if (p) { t.rendrePlace(*p); *p = q->v; if (p->genre == Voix::Traine) { p->cible = p->amp; p->amp = 0; p->vu = p->t; } } else ++perdues_;
                    }
                }
                file_->lu();
            }
            std::memset(t.g, 0, sizeof t.g); std::memset(t.d, 0, sizeof t.d);
            const bool ferme = t.pause || t.vide || t.neuf;
            if (ferme && t.porte <= 0) {
                if (t.vide) { for (auto& v : t.v) v.la = false; for (auto& x : t.machines) x.la = false; for (auto& p : t.places) { p.a = nullptr; p.reste = 0; } for (auto& v : t.v) v.place = -1; t.vide = false; t.neuf = true; }
                actives_ = 0;
            } else {
                // Le temps du son rattrape doucement celui du monde : jamais de saut de hauteur audible.
                double ecart_ = t.cible - t.T, a = t.allure;
                if (std::fabs(ecart_) > .12 * std::max(t.allure, .02f)) t.T = t.cible;
                else a *= 1 + std::clamp(4 * ecart_ / std::max(t.allure, 1e-4f), -.05, .05);
                const float dT = float(a / FREQUENCE), dH = float(std::max<double>(a, std::min<double>(t.allure < 1 ? grave_.load() : a, 1)) / FREQUENCE);
                int actives = 0; t.finir();
                const double T1 = t.T + BLOC * double(dT);
                for (auto& v : t.v) if (v.la && v.t < T1) {
                    int i0 = 0;
                    if (!v.lancee) {
                        v.lancee = true;
                        double tard = t.T - v.t;
                        if (tard <= 0) i0 = std::clamp(int(-tard / dT), 0, BLOC - 1);
                        else if (tard > .05 * t.allure) {
                            v.tau = v.tauH = tard;
                            if (v.genre == Voix::Modes) for (int k = 0; k < v.n; ++k) { float e = v.re[k] * std::exp(-v.am[k] * float(tard)), ph = float(std::fmod(2 * double(PI) * v.f[k] * tard, 2 * double(PI))); v.re[k] = e * std::cos(ph); v.im[k] = e * std::sin(ph); }
                        }
                    }
                    t.voix(v, i0, dT, dH); ++actives;
                }
                for (int k = 0; k < MOTEURS; ++k) if (auto& x = t.machines[k]; x.la) {
                    float pot[BLOC];
                    if (auto* e = x.rendre(t.T, dT, dH, BLOC, t.m, pot)) {
                        for (int j = 0; j < 2; ++j) {
                            auto& v = t.lieu[k][j]; const float g = e->passe[j] - v.amp; v.p = e->p[j];
                            if (j) std::memcpy(t.m, pot, sizeof pot);
                            for (int i = 0; i < BLOC; ++i) t.m[i] *= v.amp + g * float(i) / BLOC;
                            v.amp = e->passe[j]; float q[3]; const float r = t.vers(v, q); t.tuyaux[k][j].rendre(t.m, BLOC, q[0], q[1], q[2], v.r / r, t.g, t.d);
                        }
                        ++actives;
                    }
                }
                t.partager(); actives_ = actives;
                // Le vent dans l'oreille : 75 dB à 5 m/s, grave, par rafales.
                t.ventNiveau += (.0045f * t.vent * t.vent - t.ventNiveau) * .01f;
                if (t.ventNiveau > SEUIL) {
                    t.ventT += BLOC * double(dT);
                    float raf = .7f + .3f * float(std::sin(t.ventT * 1.1) * std::sin(t.ventT * .37 + 1)), l = 1 - std::exp(-2 * PI * std::min(.4f, 25 * t.vent * dH)), h = l * .1f, k = 2.6f / std::sqrt(l);
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < BLOC; ++i) {
                        t.gv = t.gv * 1664525u + 1013904223u; auto* y = t.vl[c];
                        y[0] += l * (float(int32_t(t.gv)) * 4.6566e-10f - y[0]); y[1] += l * (y[0] - y[1]); y[2] += h * (y[1] - y[2]);
                        (c ? t.d : t.g)[i] += t.ventNiveau * raf * k * (y[1] - y[2]);
                    }
                }
                t.averse.rendre(t.pluie, t.sable, t.vent, dT, dH, BLOC, t.g, t.d);
                const float pas = ferme ? -PORTE : PORTE;
                for (int i = 0; i < BLOC; ++i) { t.porte = std::clamp(t.porte + pas, 0.f, 1.f); float p = t.porte * t.porte * (3 - 2 * t.porte); t.g[i] *= p; t.d[i] *= p; }
                t.T += BLOC * double(dT); t.cible += BLOC * double(t.allure) / FREQUENCE;
            }
        }
        // L'étage de l'oreille : de 45 à 165 dB, tout tient dans ce qu'un haut-parleur sait rendre ; un coup de feu couvre le reste un moment, comme en vrai.
        const int i = t.k % BLOC, l = t.k % AVANCE;
        const float volume = volume_ * volume_; if (t.vol < 0) t.vol = volume;
        t.vol += (volume - t.vol) * .0008f;
        float g = t.g[i], d = t.d[i], fort = std::max(std::fabs(g), std::fabs(d));
        std::swap(g, t.ligne[0][l]); std::swap(d, t.ligne[1][l]);
        t.niv = std::max(fort, t.niv * .99992f);
        float dB = 20 * std::log10(std::max(t.niv, 3.5e-3f) / 2e-5f), cible = -1.5f + .32f * (dB - 165) - dB;
        t.gain += (cible - t.gain) * .06f;
        if (brut_) { G[fait] = g; D[fait] = d; }
        else {
            float k = std::pow(10.f, t.gain / 20) / 2e-5f * t.vol;
            auto doux = [](float x) { float a = std::fabs(x); return a < .8f ? x : std::copysign(.8f + .2f * std::tanh((a - .8f) / .2f), x); };
            G[fait] = doux(g * k); D[fait] = doux(d * k);
        }
        ++fait; t.k = (t.k + 1) % (BLOC * AVANCE);
    }
    if (const int q = signe_.exchange(0)) sonne_ = q, depuis_ = 0;
    if (!sonne_ || brut_) return;
    // Touché : un tic sec ; la tête, plus clair ; mort : deux notes qui montent.
    auto note = [](float s, float f, float eteint) { return s < 0 ? 0.f : std::min(1.f, s * 1500) * std::exp(-eteint * s) * (std::sin(2 * PI * f * s) + .35f * std::sin(2 * PI * 2.76f * f * s) * std::exp(-60 * s)); };
    const float fort = volume_ * volume_;
    for (int i = 0; i < n; ++i, ++depuis_) {
        const float s = float(depuis_) / FREQUENCE; if (s > (sonne_ == Mort ? .35f : .08f)) { sonne_ = 0; break; }
        const float x = fort * (sonne_ == Mort ? .26f * note(s, 740, 26) + .30f * note(s - .075f, 1110, 20) : sonne_ == Tete ? .24f * note(s, 2350, 70) : .17f * note(s, 1650, 95));
        G[i] = std::clamp(G[i] + x, -1.f, 1.f); D[i] = std::clamp(D[i] + x, -1.f, 1.f);
    }
}
}  // namespace sm
