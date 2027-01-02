#include "Feu.hpp"

#include <algorithm>
#include <utility>
#include <chrono>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <numeric>
#include <set>

namespace sm {
namespace {
constexpr float PI = 3.14159265f, T0 = 293.15f, P0 = 101325, RHO0 = 1.204f, CP = 1100, R = 8.314f, STEF = 5.67e-8f;
constexpr float TNT = 4.184e6f;           // J/kg
constexpr int MAX_BOUFFEES = 1100;
// Forme de la flamme, réglée ensemble sur la hauteur de Heskestad et sur un corps qui se resserre (réglage, pas une mesure).
constexpr float BAT0 = .2f, BAT1 = 2.1f;       // le foyer lâche ses vapeurs par bouffées, au battement de Cetegen
constexpr float AL0 = .036f, AL1 = .10f;       // air avalé au centre, et en plus au bord : le bord brûle court, le cœur monte
constexpr float REND = 1.25f, SERRE = 5, TIRE = .6f, REM = .11f;  // éclat ; hauteur (en largeurs de foyer) où l'air pousse vers l'axe, et sa force ; remous
constexpr double GARDE = 21;              // s de passé relisible, un peu plus que le film des objets

V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
V3& operator+=(V3& a, V3 b) { return a = a + b; }
float dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float norme(V3 a) { return std::sqrt(dot(a, a)); }
V3 croix(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 unite(V3 a) { float n = norme(a); return n > 1e-9f ? a * (1 / n) : V3{0, 1, 0}; }
V3 tourner(const std::array<float, 4>& q, V3 v) {
    V3 u{q[0], q[1], q[2]}, t{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}; t = t * 2;
    return v + t * q[3] + V3{u[1] * t[2] - u[2] * t[1], u[2] * t[0] - u[0] * t[2], u[0] * t[1] - u[1] * t[0]};
}
V3 placer(const Pose& p, V3 v) { return tourner(p.q, v) + p.p; }
V3 deplacer(const Pose& p, V3 v) { return tourner({-p.q[0], -p.q[1], -p.q[2], p.q[3]}, v - p.p); }
float borne(float x, float a, float b) { return std::min(b, std::max(a, x)); }
float carre(float x) { return x * x; }

// Densité, viscosité, tension : tables usuelles à 20 °C. Limites d'inflammabilité et température d'auto-inflammation : NFPA 325.
// Pression de vapeur : essence, 65 kPa à 37,8 °C (norme EN 228) ramenés à 20 °C ; les autres, tables. Chaleur, vitesse de combustion d'une
// flaque et kβ : Babrauskas, SFPE Handbook. Suie et part rayonnée : Tewarson, même ouvrage. Le bois brûle ici par le même chemin.
const Liquide TABLE[] = {
    {"essence", 740, .60e-6f, .022f, .100f, 3.0e4f, 3.3e5f, .014f, .076f, 43.7e6f, .055f, 2.1f, .045f, .33f, 2200, 553},
    {"gazole", 840, 4.0e-6f, .028f, .200f, 40, 2.5e5f, .006f, .075f, 42.6e6f, .045f, 2.1f, .060f, .33f, 2100, 483},
    {"alcool", 789, 1.5e-6f, .022f, .046f, 5.87e3f, 8.46e5f, .033f, .19f, 26.8e6f, .015f, 100, .003f, .20f, 2440, 636},
    {"eau", 998, 1.0e-6f, .073f, .018f, 2.34e3f, 2.26e6f, 0, 0, 0, 0, 1, 0, 0, 4186, 1e9f},
    {"bois", 480, 1, 1, .030f, 0, 1.8e6f, .05f, .5f, 13.0e6f, .012f, 100, .015f, .30f, 1700, 623},
    // Pétrole lampant : 0,039 kg/m2/s, 3,5 /m et 43,2 MJ/kg (Babrauskas, « Estimating Large Pool Fire Burning Rates », 1983) ; la vapeur est celle qui donne son point éclair, 43 °C.
    {"petrole", 810, 1.9e-6f, .027f, .170f, 200, 2.5e5f, .007f, .05f, 43.2e6f, .039f, 3.5f, .042f, .33f, 2100, 483},
    // Des solides, par le même chemin : chaleur et suie de Tewarson, vitesses de combustion ramenées à une surface libre (estimations dans leur fourchette).
    {"toile enduite", 836, 1, 1, .030f, 0, 1.8e6f, .05f, .5f, 15.0e6f, .014f, 100, .012f, .30f, 1400, 600},
    {"gomme", 1140, 1, 1, .068f, 0, 1.5e6f, .02f, .1f, 27.0e6f, .016f, 100, .110f, .40f, 1900, 640},
    {"plastique", 1040, 1, 1, .104f, 0, 1.8e6f, .02f, .1f, 28.0e6f, .020f, 100, .090f, .35f, 1400, 640},
    // Le sable sec coule par un trou comme un liquide, à son débit à lui (`grenier`).
    {"sable", 1700, 1, .05f, 1, 0, 1e6f, 0, 0, 0, 0, 1, 0, 0, 800, 1e9f},
};
constexpr int NT_LIQ = sizeof TABLE / sizeof *TABLE;
constexpr int EAU = 3, BOIS = 4, PETROLE = 5, TOILE = 6, GOMME = 7, PLASTIQUE = 8;
static_assert(SABLE == NT_LIQ - 1);  // le dessin le reconnaît à ce rang
float noirceur(float suie) { return std::min(1.f, std::max(0.f, (suie - .016f) / .026f)); }  // au-delà de 4 % de suie, une fumée est noire
constexpr float GRAIN = .75e-3f, TALUS = .6745f, COS_TALUS = .829f;  // m, un sable moyen ; pente et cosinus de 34°, où il tient
constexpr int CADENCE = 8;  // pas entre deux gouttes d'une fente : elle en a des dizaines de bords, et chaque bout de filet rejoint le précédent
constexpr int GOUTTES_EN_VOL = 1500;  // tous liquides et sable ensemble ; au-delà, ce qui sort attend au trou et part en plus gros paquets : rien ne se perd
int rangLiquide(const std::string& s) { for (int i = 0; i < NT_LIQ; ++i) if (s == TABLE[i].id) return i; return 0; }

// Le bois s'échauffe par la peau : kρc et montée en température d'allumage, estimés dans la fourchette de Quintiere (0,25 à 1 kW2.s/m4/K2).
constexpr float KRC_BOIS = 2.5e5f, ALLUME_BOIS = 330;
bool boise(const std::string& id) { return id == "bois" || id == "bout" || id == "casse" || id == "tige"; }
}  // namespace

float Liquide::pressionVapeur(float T) const { return vapeur20 * std::exp(-latente * molaire / R * (1 / T - 1 / T0)); }
float Liquide::eclair() const { return bas > 0 && vapeur20 > 0 ? 1 / (1 / T0 - std::log(bas * P0 / vapeur20) * R / (latente * molaire)) : 1e9f; }
const Liquide& liquide(const std::string& id) { return TABLE[rangLiquide(id)]; }

// MARK: l'onde de choc, Kinney et Graham, « Explosive Shocks in Air », 1985
static float ks(float Z) { return 808 * (1 + carre(Z / 4.5f)) / std::sqrt((1 + carre(Z / .048f)) * (1 + carre(Z / .32f)) * (1 + carre(Z / 1.35f))); }
float Souffle::surpression(float r) const { return P0 * ks(std::max(r, .01f) / std::cbrt(energie / TNT)); }
float Souffle::poussee(float r, float larg) const {
    float w = std::cbrt(energie / TNT), Z = std::max(r / w, .05f), p = P0 * ks(Z);
    float td = w * .98f * (1 + std::pow(Z / .54f, 10.f)) / ((1 + std::pow(Z / .02f, 3.f)) * (1 + std::pow(Z / .74f, 6.f)) * std::sqrt(1 + carre(Z / 6.9f)));  // s
    float b = 1.4f + 4 / (1 + 3 * Z), inc = p * td * (1 / b - (1 - std::exp(-b)) / (b * b));                // aire sous la courbe de Friedlander ; décroissance estimée
    float cr = (8 * p + 14 * P0) / (p + 7 * P0), q = 2.5f * p * p / (7 * P0 + p), net = std::min(1.f, 3 * .5f * larg / 340 / td);  // la pression réfléchie se vide par les bords
    return inc * (cr * net + (1 - net) * 1.1f * q / p);
}
float Souffle::front(double t) const {
    if (t <= t0) return 0;
    for (int i = 1; i < 48; ++i) if (t < heures[i]) return rayons[i - 1] + (rayons[i] - rayons[i - 1]) * float((t - heures[i - 1]) / (heures[i] - heures[i - 1]));
    return rayons[47] + 343 * float(t - heures[47]);
}
Souffle souffle(V3 p, double t, float e) {
    Souffle s{p, t, e, -1, {}, {}, 0};
    float w = std::cbrt(e / TNT); double h = t;
    s.rayons[0] = 0; s.heures[0] = float(t);
    double cumul = 0;
    for (int i = 1; i < 48; ++i) {
        float r = w * .05f * std::pow(1.16f, float(i)), m = .5f * (r + s.rayons[i - 1]);
        cumul += (r - s.rayons[i - 1]) / (343 * std::sqrt(1 + 6 * ks(std::max(m / w, .05f)) / 7));
        s.rayons[i] = r; s.heures[i] = float(h + cumul);
    }
    return s;
}

constexpr float BRULE_SUIE = .012f;  // s ; estimation, la boule de feu luit des dizaines de millisecondes

// MARK: l'état
struct Feu::Interne {
    Feu& f; Solide& monde;
    double t = 0;          // la dernière heure calculée
    double tete = 0;       // l'heure des objets, un peu devant
    uint64_t graine = 0x9e3779b97f4a7c15ull;
    long pas = 0; bool eveil = false; int tour = 0, tours = Brulis::PARTS;  // où en est le tour de ce qui brûle, et de combien de pas il est
    float un() { graine ^= graine << 13; graine ^= graine >> 7; graine ^= graine << 17; return float(graine >> 40) / float(1 << 24); }
    float deuxCotes() { return 2 * un() - 1; }
    V3 boule() { for (;;) { V3 a{deuxCotes(), deuxCotes(), deuxCotes()}; if (dot(a, a) < 1) return a; } }

    // Un paquet de gaz : sa masse grandit avec l'air qu'il avale, sa chaleur le fait monter.
    struct B { V3 p, v; float m, carb, air, suie, pous, H, age, brule, alpha, rend, carb0, reste; uint8_t genre; uint32_t id; int lot = -1, conduit = -1; float entre = 0; };  // lot : l'explosion dont il vient ; conduit : celui où il est, depuis quel âge
    std::vector<B> bs; uint32_t suivant = 0;
    // Un nuage réel est inégal : chaque paquet finit de brûler à son heure, de moitié plus vite à deux fois moins vite (étendue estimée).
    static float allure(uint32_t id) { return .6f * std::pow(3.5f, float((id * 2654435761u) >> 8) / (1 << 24)); }
    static float inegal(int i) { return .4f + 1.2f * std::fmod((i + 1) * .618034f, 1.f); }  // parts inégales, 1 en moyenne
    static float theta(const B& b) { return b.H / (b.m * CP); }
    static float volume(const B& b) { return b.m / RHO0 * (T0 + theta(b)) / T0; }
    static float rayon(const B& b) { return std::cbrt(volume(b) * .75f / PI); }

    // Le sol, en cases.
    static constexpr int N = Flaque::N; static constexpr float D = Flaque::pas;
    bool pose = false; V3 coin{};
    std::vector<float> h, vap, chaud, feu, avance, roux; std::vector<uint8_t> liq;
    std::vector<float> eau;  // sous ce qui brûle : l'essence flotte, chaque case garde les deux épaisseurs
    int x0 = N, x1 = 0, y0 = N, y1 = 0; bool coule = false, neuf = false;
    float surfFeu = 0, surfMouille = 0; double brulLoin = 0;
    std::vector<float> reserve;  // vapeur à brûler, par tuile de 8 cases
    std::vector<uint8_t> genreTuile;
    static constexpr int NT = N / 8;
    struct Foyer { float a = 0, x = 0, z = 0, R = 0, D = 0; }; std::vector<Foyer> foyers;

    struct Trouee { V3 p; float r; bool aspire = false; double vol = 0; int filet = -1; bool feu = false; };
    struct Res {
        int ex; int liq; Reservoir f; std::vector<int> coque; std::vector<V3> pts; std::vector<float> haut; float plein /* m3 */, masseCoque;
        double vol, na, nv; float Tl = T0, Tg = T0, Ts = T0; bool eclate = false; std::vector<Trouee> trous; std::vector<char> parti; float verse = 0;
        Pose pose; V3 vit{}; float niveau = 0; float pese = -1; V3 fond{}, fondPese{}; float recu = 0; double feuDedans = -1; int la = 0; bool ote = false;  // ote : effacé avec ce qu'il contient, qui revient avec lui
        V3 s{0, 1, 0}, ds{}, e1{1, 0, 0};  // ce qui ballotte : la normale de la surface et sa vitesse ; le sens où la nappe s'étire le plus
        Solide::Cuve cuve{}; V3 porte{}, ou{}; double enPlus = 0, perdu = 0, lu = 0, luMouv = 0, tLu = -1;  // au dernier pas, avant de lui rendre sa poussée : la cuve ; l'élan de la vague, et où elle poussait ; ce que le liquide a de plus que s'il suivait la cuve d'un bloc, J ; ce que les deux ont perdu depuis, J ; la dernière lecture, pour quel mouvement de la cuve et à quelle heure
        float etale[2] = {0, 0}, epais = 0; double tVu = -1, volMesure = 0; Pose mesuree; bool calme = true;
    };
    std::vector<Res> res;

    struct Goutte { double t0, t1; V3 p, v; float vol, r; int avant; uint8_t liq; bool feu, tombe, fil; uint8_t cadence = 1; };  // cadence : pas entre deux d'un même filet
    std::vector<Goutte> gs; size_t gRetires = 0; int enVol = 0; std::vector<size_t> vives;  // vives : le rang de celles qui volent, gRetires compris
    // Un sac : sa toile, et le sable qu'elle retient, en petits paquets répartis dans ses morceaux. Le poids reste celui des morceaux, jamais compté deux fois.
    struct Paquet { V3 p; float kg; int g; };
    struct Fuite { int g; V3 p, n; float r; std::vector<std::pair<float, int>> file; size_t tete = 0, rangee = 0; double vol = 0; int filet = -1; uint32_t rang = 0; Pose vue; float fente = 0, lame = 0; int jumelle = -1; V3 cote{}; bool coule() const { return tete < file.size() || vol > 0; } };  // file : les paquets qui peuvent glisser jusqu'au trou, dans l'ordre jusqu'à `rangee` ; fente : m de coupure ou de bord nu qu'il représente, large de deux `r` ; lame : `r` au passage de la lame ; jumelle : le même endroit sur l'autre lèvre ; cote : vers le sable de sa lèvre
    struct Sac { int ex; std::vector<int> toile, contenu; std::vector<Paquet> paquets; std::vector<Fuite> fuites; std::map<int, double> parti; bool neuf = false, ouvert = false; std::set<int> tailles; float creux = 0; };  // ouvert : coupé ou sans sa toile, son sable change de forme en partant ; tailles : les morceaux que le monde est en train de raboter ; creux : m, ce dont sa toile est descendue
    std::vector<Sac> sacs;
    struct Tas { V3 p; double kg = 0; float part = 1; bool neuf = true; struct Vu { double t; float kg, x, z, l; }; std::vector<Vu> vus; };
    std::vector<Tas> tas;  // l : hauteur de sa pointe, une fois fondu avec ses voisins
    struct Grain_ {
        int ex, type, parent = -1; float S = 0, reste, masse0, surface, peau = 0, reserve = 0; bool feu = false; V3 p{}; bool la = false, coque = false;  // type : rang dans COMBUSTIBLES, -1 : ne brûle pas ; S : carré de l'échauffement de la peau, ou suie de ce qui ne brûle pas
        V3 demi{}, axes[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; int mince = 0; bool rond = false;  // sa boîte
        bool pris = false; V3 prise{}; float etendue = 0, noir = 0, rouge = 0, eau = 0;         // par où il a pris, jusqu'où ça s'étend ; ce qui reste noir, ce qui rougeoie ; kg d'eau sur sa peau
        float w = 0, portee = 0, parti = 0, faible = 1, vuPartir = 0; bool lambeau = false;  // une étoffe que le feu troue et déchire ici ; un drap souple le fait dans `Tissu`, un vêtement tient sur son corps
        V3 site{}, face{}; uint32_t foyer = 0;                        // W, sa part d'une flamme et laquelle
    };
    std::vector<Grain_> grains; Brulis brulis; Cout cout;
    struct Eclat_ { double t0, t1; V3 p, v; float tau, r, chaud, dur; uint8_t sorte; float reb; };
    std::vector<Eclat_> es;
    std::vector<Souffle> souffles; std::vector<double> souffleVu; size_t onde = 0;  // onde : celle qui passe, quand elle s'arrête en route
    double avant = 0; bool cache = false;  // cache : ses images d'après `avant` attendent que l'onde ait fini
    auto finVue() const { auto i = images.end(); if (cache) while (i != images.begin() && (i - 1)->t > avant) --i; return i; }
    struct Tenue { V3 p; double fin; double jusque = 0; bool pris = false; int touche = 0; int dans = -2; V3 vise{}; bool attend = false; int quoi = -1; }; std::vector<Tenue> tenues;  // jusque : un briquet attend jusque-là que ça prenne ; quoi : le morceau visé
    Refus refus;
    struct AFaire { double t; int res; float e; }; std::vector<AFaire> eclatements;

    // Ce qu'on relit.
    struct BV { float p[3]; float v[3]; uint16_t r, feu, chaud, suie, pous, age, coeur; uint32_t id; bool souffle; uint8_t genre; bool tuyau; };
    struct Image { double t; std::vector<BV> b; std::vector<Lampe> l; std::vector<FoyerFeu> f; };
    std::vector<Image> images;
    std::vector<Flaque> cartes;
    struct Noir { double t; std::vector<uint8_t> v, r; }; std::vector<Noir> noirs;
    std::vector<Lampe> lampes; float puissance = 0, haut = 0;
    std::vector<std::pair<V3, float>> sommets;  // hauteur de flamme lissée

    Meches meches; Meches::Autour autour;
    Interne(Feu& f, Solide& m) : f(f), monde(m) {
        autour.monde = &m; autour.vent = [this](V3 p) { return vent(p); }; autour.flux = [this](V3 p) { return flux(p); };
        autour.niveau = [this](int ex, float& y) { for (auto& o : res) if (o.ex == ex && !o.eclate && o.vol > 0) { V3 c = placer(o.pose, o.f.centre); y = (o.niveau - c[0] * o.s[0] - c[2] * o.s[2]) / std::max(.2f, o.s[1]); return true; } return false; };
        autour.boire = [this](int ex, float kg) { for (auto& o : res) if (o.ex == ex) o.vol = std::max(0., o.vol - kg / TABLE[o.liq].densite); };
        autour.toucher = [this](V3 p, V3 u, float L) { V3 b = p + u * L; if (b[1] > p[1]) b = p; if (b[1] < .08f) allumerSol({b[0], std::max(.01f, b[1]), b[2]}, .03f, true, float(PAS) * 4); };  // l'herbe imbibée monte à sa rencontre
        autour.fumer = [this](V3 p, float kg) { bouffee(p, {0, .4f, 0}, .008f, 480, 0, PETROLE, kg); };
        autour.onde = [this](V3 p, double dt, V3& u) {
            bool un = false; u = {}; for (auto& s : souffles) { float r = norme(p - s.p); if (s.front(t - dt) < r && s.front(t) >= r) { float x = s.surpression(std::max(r, .05f)) / P0; u = u + unite(p - s.p) * (5 * x / 7 * 340 / std::sqrt(1 + 6 * x / 7)); un = true; } } return un; };  // Rankine et Hugoniot
    }
    float& c(std::vector<float>& a, int x, int y) { return a[size_t(y) * N + x]; }

    void ouvrirSol(V3 p) {
        if (pose) return;
        pose = true; coin = {std::floor(p[0] / D - N / 2) * D, 0, std::floor(p[2] / D - N / 2) * D};
        for (auto* a : {&h, &eau, &vap, &chaud, &feu, &avance, &roux}) a->assign(N * N, 0);
        std::fill(chaud.begin(), chaud.end(), T0); liq.assign(N * N, 0);
        reserve.assign(NT * NT, 0); genreTuile.assign(NT * NT, 0); foyers.assign(NT * NT, {});
        x0 = y0 = N; x1 = y1 = 0;
    }
    bool caseDe(V3 p, int& x, int& y) const { if (!pose) return false; x = int(std::floor((p[0] - coin[0]) / D)); y = int(std::floor((p[2] - coin[2]) / D)); return x >= 2 && y >= 2 && x < N - 2 && y < N - 2; }
    void etendre(int x, int y) { x0 = std::min(x0, std::max(1, x - 2)); y0 = std::min(y0, std::max(1, y - 2)); x1 = std::max(x1, std::min(N - 1, x + 3)); y1 = std::max(y1, std::min(N - 1, y + 3)); }
    float retenue() const { return f.herbe_ ? .0022f : .0007f; }  // épaisseur qui reste sur place : rugosité d'un béton, brins d'un gazon ; estimations
    void decouvrir(size_t i) { if (eau[i] > 0) { h[i] = eau[i]; eau[i] = 0; liq[i] = EAU; } }  // le dessus parti, il reste l'eau
    void flotter(size_t i) { eau[i] += h[i]; h[i] = 0; }  // ce qui brûle arrive sur l'eau : elle passe dessous
    // Une nappe trop mince sur l'eau s'éteint : l'eau prend la chaleur qui l'évaporait (environ un millimètre, mesures des feux de nappes en mer).
    bool noyee(size_t i) const { return eau[i] > 5e-4f && h[i] < .8e-3f; }
    void mouiller(V3 p, float vol, int l, float large) {
        ouvrirSol(p); int cx, cy; if (!caseDe(p, cx, cy)) return;
        int k = std::max(0, std::min(6, int(large / D))); float s = 0;
        for (int pass = 0; pass < 2; ++pass) for (int y = cy - k; y <= cy + k; ++y) for (int x = cx - k; x <= cx + k; ++x) {
            if (x < 2 || y < 2 || x >= N - 2 || y >= N - 2 || (x - cx) * (x - cx) + (y - cy) * (y - cy) > k * k + 1) continue;
            if (!pass) ++s; else { const size_t i = size_t(y) * N + x; if (l == EAU && h[i] > 0 && TABLE[liq[i]].bas > 0) { eau[i] += vol / s / (D * D); etendre(x, y); continue; }
                if (TABLE[l].bas > 0 && liq[i] == EAU) flotter(i); h[i] += vol / s / (D * D); liq[i] = uint8_t(l); etendre(x, y); }
        }
        coule = true; neuf = true;
    }

    // MARK: gaz
    void bouffee(V3 p, V3 v, float r, float T, float carb, int genre, float suie = 0, float pous = 0, float alpha = .05f, float rend = .068f) {
        if (int(bs.size()) >= MAX_BOUFFEES) {  // le plus pâle laisse sa place
            size_t k = 0; float pire = 1e30f;
            for (size_t i = 0; i < bs.size(); i += 1) { auto& b = bs[i]; float q = b.carb * 1e4f + (b.suie * 8700 + b.pous * 150) / carre(rayon(b)) + theta(b) * 1e-3f; if (q < pire) { pire = q; k = i; } }
            bs.erase(bs.begin() + k);
        }
        B b{}; b.p = p; b.v = v; b.m = RHO0 * T0 / T * 4 / 3 * PI * r * r * r + carb; b.H = b.m * CP * (T - T0); b.carb = b.carb0 = carb; b.suie = suie; b.pous = pous; b.alpha = alpha; b.rend = rend; b.genre = uint8_t(genre); b.id = suivant++; b.lot = alpha >= .15f ? lot : -1;
        bs.push_back(b);
    }
    V3 remous(V3 p, float ech) const {  // champ sans divergence, qui glisse vers le haut avec les flammes
        float k = 2 * PI / ech, a = float(t);
        float x = p[0] * k, y = p[1] * k - a * 2.2f * std::sqrt(k), z = p[2] * k;
        return {std::sin(y + 1.7f * std::sin(z * .7f)) + .6f * std::sin(1.9f * z + a), .5f * std::sin(x * 1.3f + a * 1.1f) * std::sin(z * 1.1f), std::sin(1.2f * y + 2.1f + std::sin(x * .8f)) + .6f * std::sin(1.7f * x - a * .9f)};
    }
    V3 vent(V3 p) const { return f.vent ? f.vent(p, t) : V3{}; }
    // Une boule de gaz chaud qui monte tourne sur elle-même comme un anneau : le milieu monte, le bord redescend (tourbillon de Hill), et l'air appelé dessous tire la poussière en un pied.
    struct Anneau { V3 c{}, v{}; float m = 0, a = 0; }; std::vector<Anneau> anneaux; int lot = 0;
    void tourbillons() {
        anneaux.assign(size_t(lot) + 1, {});
        for (auto& b : bs) if (b.lot >= 0 && b.pous <= 0 && b.age < 9) { auto& o = anneaux[b.lot]; o.m += b.m; o.c += b.p * b.m; o.v += b.v * b.m; }
        for (auto& o : anneaux) if (o.m > 0) { o.c = o.c * (1 / o.m); o.v = o.v * (1 / o.m); }
        for (auto& b : bs) if (b.lot >= 0 && b.pous <= 0 && b.age < 9) { auto& o = anneaux[b.lot]; V3 d = b.p - o.c; o.a += b.m * dot(d, d); }
        for (auto& o : anneaux) if (o.m > 0) o.a = 1.45f * std::sqrt(o.a / o.m) + .05f;
    }
    V3 rouler(const B& b) const {
        if (b.lot < 0 || b.lot >= int(anneaux.size())) return {}; auto& o = anneaux[b.lot]; float U = std::min(o.v[1], 6.f); if (o.m <= 0 || U < .05f) return {};
        V3 d = b.p - o.c; float a2 = o.a * o.a, r2 = d[0] * d[0] + d[2] * d[2], z = d[1], s2 = r2 + z * z, prise = borne(b.age / .25f, 0, 1);
        if (b.pous > 0 || s2 > a2) { if (z > .3f * o.a) return {}; float k = std::exp(-r2 / (.7f * a2)) * std::exp(z / (3 * o.a)) * U * prise; return {-d[0] / o.a * k * .8f, std::max(0.f, k * .9f - std::max(0.f, b.v[1])), -d[2] / o.a * k * .8f}; }
        float k = 1.1f * U * prise; return {d[0] * z / a2 * k, k * (1 - (2 * r2 + z * z) / a2) - .25f * k, d[2] * z / a2 * k};
    }
    void gaz(float dt) {
        puissance = 0; tourbillons();
        for (size_t i = 0; i < bs.size(); ++i) {
            auto& b = bs[i]; const Liquide& L = TABLE[b.genre];
            float r = rayon(b); V3 w = ventPres(b.p), dv = b.v - w; float al = norme(dv);
            float dm = std::min(RHO0 * 4 * PI * r * r * b.alpha * (al + .12f) * dt, b.m * .25f);
            b.air += dm; b.v = b.v - dv * (dm / (b.m + dm)); b.m += dm;
            float q = 0;
            if (b.carb > 0) {
                float parAir = L.combustion / 2.95e6f;  // 2,95 MJ par kg d'air consommé, quel que soit le combustible
                // Les gaz d'une explosion brûlent dès qu'ils touchent l'air : la boule garde sa chaleur des dizaines de millisecondes (Goroshin 2006). 4 ms est une estimation. Les derniers restes trouvent mal leur air : la flamme faiblit avant de mourir.
                q = std::min({b.carb, b.air * b.rend / parAir * (b.alpha > .19f ? borne(b.carb / (.45f * b.carb0), .05f, 1) : 1), b.carb * dt / std::max(dt, (b.alpha > .21f ? .004f : .035f) * allure(b.id))});
                b.carb -= q; b.air -= q * parAir / b.rend; b.H += q * L.combustion * .92f * (1 - L.rayonne); b.suie += q * L.suie;
                if (b.carb < 1e-7f) b.carb = 0;
            }
            if (b.reste > 0) b.suie += (b.reste - b.suie) * std::min(1.f, dt / BRULE_SUIE);  // la suie d'une explosion brûle dans sa boule de feu
            b.brule = q * L.combustion * .92f / dt; puissance += b.brule;
            float th = theta(b); if (th > 1500) { b.H *= 1500 / th; th = 1500; }  // au-delà, le gaz rayonne et se dissocie
            b.H -= b.H * dt * .35f * carre(th / 1000);
            float rho = RHO0 * T0 / (T0 + th), charge = (b.suie + b.pous) / volume(b);
            b.v[1] += f.g_ * (RHO0 - rho - charge) / (rho + charge + .12f * RHO0) * dt;
            // Au pied d'un feu, l'air aspiré resserre la flamme ; elle bat à la fréquence de sa largeur (Cetegen : 1,5 / √D).
            if (pose && th > 250 && !foyers.empty()) {
                int x, y; if (caseDe(b.p, x, y)) { auto& o = foyers[(y / 8) * NT + x / 8]; if (o.D > 0 && b.p[1] < SERRE * o.D) {
                    // L'air aspiré rapproche les bouffées de l'axe sans le leur faire dépasser ; le vent penche l'axe.
                    float vy = std::max(.3f, b.v[1]), k = TIRE * vy * (1 + .5f * std::sin(2 * PI * 1.5f / std::sqrt(o.D) * float(t))) / std::max(o.D * .5f, .05f), re = std::min(1.f, dt * 8), av = b.p[1] / vy;
                    b.v[0] += (w[0] - (b.p[0] - o.x - w[0] * av) * k - b.v[0]) * re; b.v[2] += (w[2] - (b.p[2] - o.z - w[2] * av) * k - b.v[2]) * re;
                } }
            }
            float v = norme(b.v);
            if ((pas + b.id) % 4 == 0 && v > .3f) {
                float port = v * dt * 4 + .6f * r, k = monde.rayon(b.p, b.v * (1 / v), port, -1);
                if (k >= 0) { V3 d = b.v * (1 / v), l = boule(); l = unite(l - d * dot(l, d)); b.v = b.v * .15f + l * (v * .55f); }
            }
            V3 tr = remous(b.p, std::max(.18f, 3.5f * r)) * (REM * v + .04f) + rouler(b);
            b.p += (b.v + tr) * dt; b.age += dt;
            float bas = .55f * r; if (b.p[1] < bas) { b.p[1] = bas; if (b.v[1] < 0) { const float cote = std::hypot(b.v[0], b.v[2]), k = std::hypot(cote, b.v[1]) / std::max(cote, .01f); b.v[0] *= k; b.v[2] *= k; b.v[1] = 0; } }  // ce qui descendait part de côté, sans rien gagner
        }
        std::erase_if(bs, [&](const B& b) {
            float r = rayon(b), voile = (b.suie * 8700 + b.pous * 150) / (PI * r * r);
            return b.age > 16 || (b.carb <= 0 && theta(b) < 120 && voile < .012f) || (b.age > 4 && voile < .02f && b.carb <= 0) || b.p[1] > 40;
        });
    }
    void eclairer() {  // les flammes des mèches ; sa clarté va du blanc du cœur à l'orange du bord, teinte réglée à l'œil
        static thread_local std::vector<Flammeche> l; meches.lire(1e30, l);
        for (auto& m : l) if (m.allumee && m.lumens > .2f) lampes.push_back({m.pied + m.vers * (m.haut * .45f), std::max(.003f, .5f * m.large), m.lumens, {1, .60f, .27f}, true});
    }
    void lampesDuFeu() {
        lampes.clear(); std::vector<std::pair<int, float>> l; float zmax = 0;
        std::vector<int> qui; for (size_t i = 0; i < bs.size(); ++i) if (bs[i].brule > 0) qui.push_back(int(i));
        std::vector<char> pris(qui.size(), 0);
        std::vector<float> larges(qui.size()); for (size_t i = 0; i < qui.size(); ++i) larges[i] = rayon(bs[qui[i]]);
        for (size_t a = 0; a < qui.size(); ++a) {
            if (pris[a]) continue;
            // un foyer : tout ce qui se touche de proche en proche
            std::vector<int> pile{int(a)}, membres; pris[a] = 1;
            while (!pile.empty()) { int k = pile.back(); pile.pop_back(); membres.push_back(qui[k]); auto& B1 = bs[qui[k]]; float r1 = larges[k];
                for (size_t j = 0; j < qui.size(); ++j) if (!pris[j]) { auto& B2 = bs[qui[j]]; if (norme(B1.p - B2.p) < (r1 + larges[j]) * 1.3f + .1f) { pris[j] = 1; pile.push_back(int(j)); } } }
            Lampe o{{0, 0, 0}, 0, 0, {1, .47f, .15f}}; float s = 0;
            for (int k : membres) { auto& b = bs[k]; s += b.brule; o.p += b.p * b.brule; o.watts += b.brule * TABLE[b.genre].rayonne; zmax = std::max(zmax, b.p[1]); }
            o.p = o.p * (1 / std::max(s, 1e-6f)); float e = 0; for (int k : membres) e += bs[k].brule * dot(bs[k].p - o.p, bs[k].p - o.p);
            o.rayon = std::max(.03f, std::sqrt(e / std::max(s, 1e-6f)));
            if (o.watts > 5) lampes.push_back(o);
        }
        eclairer();
        std::sort(lampes.begin(), lampes.end(), [](auto& a, auto& b) { return a.watts > b.watts; });
        if (lampes.size() > 8) lampes.resize(8);
        // Hauteur : là où brûle encore 1 % de la puissance dans chaque tranche de 10 % ; lissée sur une seconde.
        std::vector<std::pair<float, float>> z; float tot = 0; for (int k : qui) { z.push_back({bs[k].p[1], bs[k].brule}); tot += bs[k].brule; }
        std::sort(z.begin(), z.end()); float cu = 0, top = 0; for (auto& a : z) { cu += a.second; if (cu > .95f * tot) { top = a.first; break; } }
        haut += (top - haut) * std::min(1.f, 1 / 60.f);
        (void)zmax;
    }
    float flux(V3 p) const {
        float contact = 0, ray = 0;
        for (auto& b : bs) if (b.brule > 0 || theta(b) > 350) { float d = norme(b.p - p); if (d * d * d > 3.38f * .75f / PI * volume(b)) continue;  // hors de portée (1,5 rayon, au cube) : inutile d'en tirer la racine
            float r = rayon(b); if (d < 1.5f * r) contact += (1.5f - d / r) * std::min(1.f, theta(b) / 700); }
        contact += meches.contact(p);
        for (auto& l : lampes) if (!l.meche) ray += l.watts / (4 * PI * (dot(p - l.p, p - l.p) + l.rayon * l.rayon));
        for (auto& a : tenues) if (a.fin > t) { V3 e = p - a.p; e[1] = std::max(0.f, e[1] > 0 ? e[1] - .05f : -e[1]); if (dot(e, e) < .03f * .03f) contact += .5f; }
        return 85e3f * std::min(1.f, contact) + std::min(70e3f, ray);  // dans la flamme d'un feu de flaque : 75 à 100 kW/m2 mesurés
    }

#include "Conduits.inc"

    // MARK: sol
    float concentration(int x, int y) const { size_t k = size_t(y) * N + x; auto& L = TABLE[liq[k]]; return vap[k] / (P0 * L.molaire / (R * T0) * .15f); }  // vapeur lourde, couchée sur 15 cm
    void couler(float dt) {
        if (!coule) return;
        static thread_local std::vector<float> d, de; d.assign(N * N, 0); de.assign(N * N, 0); float bouge = 0; const float he = retenue();
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
            float a = c(h, x, y) + c(eau, x, y);
            for (int s = 0; s < 2; ++s) {
                int X = x + !s, Y = y + s; float b = c(h, X, Y) + c(eau, X, Y), g = a - b; if (g == 0) continue;
                float haute = std::max(a, b) - he; if (haute <= 0) continue;
                int sens = g > 0; auto& L = TABLE[liq[size_t(sens ? y : Y) * N + (sens ? x : X)]];
                float vis = f.g_ * haute * haute * haute / (3 * L.viscosite) * std::fabs(g) / D, inert = haute * std::sqrt(f.g_ * haute) * .5f;
                float q = std::min({vis, inert, .22f * std::fabs(g) * D / dt, .24f * haute * D / dt}) * dt / D;
                if (q < 1e-9f) continue;
                size_t v = size_t(sens ? Y : y) * N + (sens ? X : x), o = size_t(sens ? y : Y) * N + (sens ? x : X); const bool brule = TABLE[liq[o]].bas > 0;
                const float dessus = !brule ? 0 : eau[o] > 0 ? q * h[o] / (h[o] + eau[o]) : q, total = h[v] + eau[v];  // les deux couches partent ensemble, chacune à sa part
                if (total < 1e-5f && (brule || d[v] <= 0 || TABLE[liq[v]].bas <= 0)) liq[v] = liq[o]; else if (dessus > 0 && liq[v] == EAU) { flotter(v); liq[v] = liq[o]; }
                if (brule) { d[o] -= dessus; d[v] += dessus; de[o] -= q - dessus; de[v] += q - dessus; } else { de[o] -= q; de[v] += q; } bouge += q;
                if (total <= 0) etendre(int(v % N), int(v / N));
            }
        }
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { const size_t k = size_t(y) * N + x; if (TABLE[liq[k]].bas > 0) { h[k] = std::max(0.f, h[k] + d[k]); eau[k] = std::max(0.f, eau[k] + de[k]); } else h[k] = std::max(0.f, h[k] + de[k]); }
        for (auto* a : {&h, &eau}) for (int i = 0; i < N; ++i) { auto& h = *a; c(h, i, 0) = c(h, i, 1) = c(h, i, N - 1) = c(h, i, N - 2) = 0; c(h, 0, i) = c(h, 1, i) = c(h, N - 1, i) = c(h, N - 2, i) = 0; }
        neuf = true; if (bouge < 2e-7f) coule = false;
    }
    bool prend(int x, int y) const {  // un mélange qui peut s'enflammer ici
        size_t k = size_t(y) * N + x; auto& L = TABLE[liq[k]];
        return L.bas > 0 && !noyee(k) && (concentration(x, y) > L.bas || (h[k] > 2e-5f && chaud[k] > L.eclair()));
    }
    void allumerSol(V3 p, float rayon, bool chauffe, float dt) {
        int cx, cy; if (!caseDe(p, cx, cy) || p[1] > .22f) return;
        int k = std::max(1, int(rayon / D));
        for (int y = std::max(1, cy - k); y <= std::min(N - 2, cy + k); ++y) for (int x = std::max(1, cx - k); x <= std::min(N - 2, cx + k); ++x) {
            size_t i = size_t(y) * N + x;
            if (chauffe && h[i] > 0) chaud[i] += 6e4f * dt / (TABLE[liq[i]].densite * TABLE[liq[i]].capacite * std::max(h[i], 3e-4f) + 1500);  // une flamme posée dessus
            if (feu[i] <= 0 && prend(x, y)) feu[i] = .02f;
        }
    }
    bool liquideEnFeu(V3 p) {
        int cx, cy; if (!caseDe(p, cx, cy) || p[1] > .22f) return false;
        const int k = std::max(1, int(.05f / D)); for (int y = std::max(1, cy - k); y <= std::min(N - 2, cy + k); ++y) for (int x = std::max(1, cx - k); x <= std::min(N - 2, cx + k); ++x) if (c(feu, x, y) > 0 && c(h, x, y) > 0) return true;
        return false;
    }
    // Rien n'a pris : à dire, sauf si une autre flamme y est encore tenue ou si l'objet a éclaté entre-temps.
    void refuser(const Tenue& a) {
        for (auto& b : tenues) if (&b != &a && b.fin > t && norme(b.p - a.p) < .05f) return;
        const int g = a.quoi >= 0 ? a.quoi : a.dans; if (g >= int(grains.size())) return;
        if (g >= 0) for (auto& o : res) if (o.ex == grains[g].ex && o.eclate) return;
        refus = {t, g, g >= 0 && grains[g].type >= 0 && grains[g].type != 4};  // 4 : la peinture d'une tôle cloque et flambe tant qu'on la chauffe, la tôle ne prend pas
    }
    void bruler(float dt) {
        if (!pose) return;
        surfFeu = surfMouille = 0;
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { surfFeu += c(feu, x, y) > 0 && c(h, x, y) > 0; surfMouille += c(h, x, y) + c(eau, x, y) > 2e-5f; }
        surfFeu *= D * D; surfMouille *= D * D;
        const float diam = std::sqrt(4 * surfFeu / PI);
        std::vector<int> nouvelles;
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
            size_t k = size_t(y) * N + x; auto& L = TABLE[liq[k]];
            if (feu[k] > 0) {
                feu[k] = std::min(1.f, feu[k] + dt / .8f);
                float m = std::min(h[k] * L.densite, L.regression * (1 - std::exp(-L.kbeta * std::max(diam, .1f))) * feu[k] * dt); if (noyee(k)) m = 0;
                float eclair = std::min(vap[k], vap[k] * dt / .10f + 1e-5f);  // le nuage déjà là part en une bouffée
                h[k] -= m / L.densite; vap[k] -= eclair;
                chaud[k] = std::min(chaud[k] + 25 * dt * 10, 340.f);
                int tu = (y / 8) * NT + x / 8; reserve[tu] += (m + eclair) * D * D; genreTuile[tu] = liq[k]; brulLoin += (m + eclair) * D * D;
                if (h[k] < 1e-4f) roux[k] = std::min(1.f, roux[k] + dt * .8f);  // le sol ne roussit qu'aux derniers dixièmes de millimètre : avant, le liquide le garde
                if (noyee(k) && vap[k] < 1e-5f) { feu[k] = 0; chaud[k] = T0; continue; }
                if (h[k] < 2e-5f && vap[k] < 1e-5f) { feu[k] = 0; h[k] = 0; decouvrir(k); continue; }
                for (auto [a, b] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                    size_t q = size_t(y + b) * N + x + a; auto& M = TABLE[liq[q]];
                    if (feu[q] > 0 || M.bas <= 0 || noyee(q)) continue;
                    float vit = 0;
                    if (concentration(x + a, y + b) > M.bas) vit = 3.5f;                        // front de flamme dans le mélange, poussé par sa propre dilatation
                    else if (h[q] > 2e-5f && chaud[q] > M.eclair()) vit = 1.3f;                // au-dessus du point éclair : la vapeur porte la flamme
                    else if (h[q] > 2e-5f) { vit = .03f; chaud[q] += 4 * dt; }                 // en dessous : elle doit chauffer le liquide devant elle
                    avance[q] += vit * dt / D; if (avance[q] >= 1) nouvelles.push_back(int(q));
                }
            } else {
                avance[k] *= .98f; chaud[k] += (T0 - chaud[k]) * dt * .1f;
                if (h[k] > 0 && L.vapeur20 > 0) {
                    float hm = .0024f * std::pow(std::max(.3f, norme(vent({coin[0] + x * D, .1f, coin[2] + y * D}))), .78f);  // Mackay et Matsugu
                    float e = std::min(h[k] * L.densite, hm * L.molaire * std::max(0.f, L.pressionVapeur(chaud[k]) - concentration(x, y) * P0) / (R * T0) * dt);
                    h[k] -= e / L.densite; if (h[k] < 1e-6f) h[k] = 0; if (L.bas > 0) vap[k] += e; if (h[k] <= 0) decouvrir(k);
                }
            }
        }
        for (int q : nouvelles) { feu[q] = .02f; etendre(q % N, q / N); }
        neuf = true;
    }
    void vapeursAuSol(float dt) {
        if (!pose) return;
        V3 w = vent({coin[0] + N * D / 2, .1f, coin[2] + N * D / 2});
        // Une case ne donne jamais plus qu'elle n'a : le pas se partage tant que le vent et le mélange en prendraient davantage, sinon le nuage grossit tout seul.
        const float prise = (4 * .012f / D + .5f * (std::fabs(w[0]) + std::fabs(w[2]))) * dt / D; const int parts = std::clamp(int(std::ceil(prise)), 1, 12);
        for (int k = 0; k < parts; ++k) deriver(w * std::min(1.f, parts / prise), dt / parts);
    }
    void deriver(V3 w, float dt) {
        static thread_local std::vector<float> n; n = vap;
        const float ax = w[0] * .5f * dt / D, ay = w[2] * .5f * dt / D, di = .012f * dt / (D * D);
        for (int y = std::max(2, y0 - 2); y < std::min(N - 2, y1 + 2); ++y) for (int x = std::max(2, x0 - 2); x < std::min(N - 2, x1 + 2); ++x) {
            size_t k = size_t(y) * N + x; float a = vap[k];
            float v = a + di * (vap[k - 1] + vap[k + 1] + vap[k - N] + vap[k + N] - 4 * a) + std::max(ax, 0.f) * (vap[k - 1] - a) - std::min(ax, 0.f) * (vap[k + 1] - a) + std::max(ay, 0.f) * (vap[k - N] - a) - std::min(ay, 0.f) * (vap[k + N] - a);
            v *= 1 - dt * (.06f + .1f * norme(w)); if (v < 1e-7f) v = 0; n[k] = v;
            if (v > 1e-4f) { if (h[k] <= 0 && liq[k] == 0 && feu[k] <= 0) for (int q : {-1, 1, -N, N}) if (vap[k + q] > a) liq[k] = liq[k + q]; }
        }
        for (int y = y0; y < y1; ++y) { if (c(n, x0, y) > 1e-4f || c(n, x1 - 1, y) > 1e-4f) { etendre(x0, y); etendre(x1 - 1, y); break; } }
        for (int x = x0; x < x1; ++x) if (c(n, x, y0) > 1e-4f || c(n, x, y1 - 1) > 1e-4f) { etendre(x, y0); etendre(x, y1 - 1); break; }
        vap.swap(n);
    }
    void flammesDuSol(float dt) {
        if (!pose || surfFeu <= 0) return;
        // Chaque tuile regarde le feu à deux mètres et demi autour d’elle : son axe et sa largeur.
        std::vector<Foyer> brut(NT * NT);
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) if (c(feu, x, y) > 0) { auto& o = brut[(y / 8) * NT + x / 8]; o.a += D * D; o.x += (coin[0] + (x + .5f) * D) * D * D; o.z += (coin[2] + (y + .5f) * D) * D * D; }
        int tuiles = 0;
        for (int b = 0; b < NT; ++b) for (int a = 0; a < NT; ++a) {
            auto& o = foyers[b * NT + a]; o = {}; tuiles += brut[b * NT + a].a > 0;
            for (int j = std::max(0, b - 6); j <= std::min(NT - 1, b + 6); ++j) for (int i = std::max(0, a - 6); i <= std::min(NT - 1, a + 6); ++i) { auto& q = brut[j * NT + i]; o.a += q.a; o.x += q.x; o.z += q.z; }
            if (o.a > 0) { o.x /= o.a; o.z /= o.a; o.D = std::sqrt(4 * o.a / PI); }
        }
        const float place = std::min(1.f, 9.f / std::max(1, tuiles));
        for (int k = 0; k < NT * NT; ++k) {
            auto& q = brut[k]; if (reserve[k] <= 0) continue;
            float A = std::max(q.a, .0025f), r = borne(.42f * std::sqrt(A), .03f, .17f), cadence = 2.2f * std::sqrt(9.81f * r) / r * place;
            float lot = A * TABLE[genreTuile[k]].regression * .5f / cadence;  // un paquet part quand il y a assez à brûler
            // Un feu bat (Cetegen : 1,5 / √D) : le combustible part par bouffées entre lesquelles l'air entre.
            auto& fo = foyers[k]; float onde = .5f + .5f * std::sin(2 * PI * 1.5f / std::sqrt(std::max(.1f, fo.D)) * float(t)), bat = BAT0 + BAT1 * onde * onde;
            if (reserve[k] < lot || un() > cadence * dt * 1.2f * bat) continue;
            float m = reserve[k]; reserve[k] = 0;
            int bx = (k % NT) * 8, by = (k / NT) * 8, x = bx + 4, y = by + 4;
            for (int e = 0; e < 40; ++e) { int i = bx + int(un() * 8), j = by + int(un() * 8); if (c(feu, i, j) > 0) { x = i; y = j; break; } }
            r /= std::cbrt(place);
            // Au bord la bouffée respire l'air libre et finit bas ; au centre elle avale les gaz déjà brûlés des voisines et finit haut : le feu se resserre en pointe.
            V3 ici{coin[0] + (x + un()) * D, .5f * r, coin[2] + (y + un()) * D}; float bord = borne(std::hypot(ici[0] - fo.x, ici[2] - fo.z) / std::max(.05f, .5f * fo.D), 0, 1);
            bouffee(ici, {deuxCotes() * .15f, .4f + .5f * std::sqrt(r), deuxCotes() * .15f}, r, 900, m, genreTuile[k], 0, 0, AL0 + AL1 * bord * bord, REND * (.068f - .018f * borne((foyers[k].D - .8f) / .6f, 0, 1)));  // réglé sur la hauteur de flamme de Heskestad
        }
    }

    // MARK: gouttes et jets
    double chute(V3 p, V3 v) const {  // quand touche-t-elle le sol
        float g = std::max(f.g_, .05f); return (v[1] + std::sqrt(std::max(0.f, v[1] * v[1] + 2 * g * p[1]))) / g;
    }
    static V3 ou(const Goutte& o, float g, double t) { float s = float(t - o.t0); return o.p + o.v * s + V3{0, -.5f * g * s * s, 0}; }
    // Une goutte qui passe devant une mèche : l'eau l'étouffe, ce qui brûle y prend.
    void devantLesMeches() {
        for (auto& o : gs) if (o.vol > 0 && o.t0 <= t && o.t1 > t - PAS) {
            V3 a = ou(o, f.g_, std::max(o.t0, t - PAS)), b = ou(o, f.g_, std::min(o.t1, t)); auto& L = TABLE[o.liq];
            if (L.bas > 0) { if (!o.feu && meches.brule(a, b)) o.feu = true; }
            else { for (int i = 0; i < 4; ++i) meches.mouiller(a + (b - a) * (i / 3.f), float(o.vol) * L.densite * .25f, true); if (o.t1 <= t && !o.tombe) meches.mouiller(b, float(o.vol) * L.densite, false); }
        }
    }
    int lancer(V3 p, V3 v, float vol, float r, int l, int avant, bool brule, bool fil, int sauf) {
        Goutte o{t, 0, p, v, vol, r, avant, uint8_t(l), brule, true, fil};
        double d = std::min(6.0, chute(p, v)); V3 a = p;
        for (int i = 1; i <= 5; ++i) {  // un objet sur le chemin
            o.t1 = t + d * i / 5; V3 b = ou(o, f.g_, o.t1), e = b - a; float L = norme(e); if (L < 1e-4f) continue;
            float k = monde.rayon(a, e * (1 / L), L, sauf); if (k >= 0) { d = d * (i - 1 + k / L) / 5; o.tombe = false; break; }
            a = b;
        }
        o.t1 = t + std::max(d, .001);
        gs.push_back(o); vives.push_back(gs.size() - 1 + gRetires); ++enVol; return int(gs.size() + gRetires) - 1;
    }
    std::vector<Goutte> pluie;  // l'eau arrêtée par un objet pendant ce pas
    void gouttes() {
        pluie.clear();
        // why: un sac tranché laisse des centaines de milliers de gouttes tombées, gardées pour revenir en arrière ; on ne relit que celles qui volent
        for (size_t i = 0, n = vives.size(); i < n; ++i) if (auto& o = gs[vives[i] - gRetires]; o.vol > 0 && o.t1 <= t) {  // par rang : lancer() ajoute à gs, qui peut alors changer de place
            V3 p = ou(o, f.g_, o.t1); float v = o.vol; o.vol = 0;
            if (o.liq == SABLE) {
                // Sur un objet, il glisse du côté où il allait, jusqu'au bord.
                if (o.tombe) amasser(p, double(v) * TABLE[SABLE].densite);
                else { V3 u{o.v[0], 0, o.v[2]}; if (norme(u) < 1e-3f) u = {deuxCotes(), 0, deuxCotes()}; u = unite(u); lancer(p + u * .006f, u * .12f, v, o.r, SABLE, -1, false, false, 1 << 30); }
            } else if (o.tombe) { mouiller(p, v, o.liq, std::min(.12f, .03f + .012f * norme(o.v))); if (o.feu) allumerSol({p[0], .02f, p[2]}, .06f, true, .3f); }
            else if (o.liq == EAU) { pluie.push_back(o); pluie.back().p = p; pluie.back().vol = v; }
            else lancer(p + V3{0, -.004f, 0}, {deuxCotes() * .1f, 0, deuxCotes() * .1f}, v, std::cbrt(v * .24f), o.liq, -1, o.feu, false, 1 << 30);  // elle ruisselle jusqu'en bas
        }
        if (!pluie.empty()) { tremper(); for (auto& o : pluie) if (o.vol > 1e-8f) lancer(o.p + V3{0, -.004f, 0}, {deuxCotes() * .1f, 0, deuxCotes() * .1f}, o.vol, std::cbrt(o.vol * .24f), EAU, -1, false, false, 1 << 30); }
        std::erase_if(vives, [&](size_t i) { return gs[i - gRetires].vol <= 0; }); enVol = int(vives.size());
        size_t k = 0; while (k < gs.size() && gs[k].t1 < t - GARDE) ++k;
        if (k > 2000) { gs.erase(gs.begin(), gs.begin() + k); gRetires += k; }
    }

    // MARK: réservoirs
    bool dansCoque(const Reservoir& f, V3 q) const {
        V3 e = q - f.centre; for (int i = 0; i < 3; ++i) if (std::fabs(e[i]) > f.demi[i]) return false;
        return !f.cylindre || carre(e[(f.axe + 1) % 3] / f.demi[(f.axe + 1) % 3]) + carre(e[(f.axe + 2) % 3] / f.demi[(f.axe + 2) % 3]) <= 1;
    }
    V3 dehors(const Reservoir& f, V3 q) const {
        V3 e = q - f.centre; int k0 = f.axe, a = (k0 + 1) % 3, b = (k0 + 2) % 3; float ax = std::fabs(e[k0]) / f.demi[k0];
        if (f.cylindre) { float r = std::hypot(e[a] / f.demi[a], e[b] / f.demi[b]); if (ax > r) { V3 n{}; n[k0] = e[k0] > 0 ? 1.f : -1.f; return n; } e[k0] = 0; return unite(e); }
        int k = 0; for (int i = 1; i < 3; ++i) if (std::fabs(e[i]) / f.demi[i] > std::fabs(e[k]) / f.demi[k]) k = i;
        V3 n{}; n[k] = e[k] > 0 ? 1 : -1; return n;
    }
    void niveau0() { for (auto& o : res) niveler(o); images.push_back({t, {}, {}}); }
    void niveler(Res& o) {
        o.haut.clear(); for (auto& p : o.pts) o.haut.push_back(dot(placer(o.pose, p), o.s));
        float part = borne(float(o.vol / o.plein), 0, 1); size_t k = std::min(o.haut.size() - 1, size_t(part * o.haut.size()));
        std::nth_element(o.haut.begin(), o.haut.begin() + k, o.haut.end()); o.niveau = o.vol <= 0 ? -1e9f : o.haut[k]; o.fond = o.f.centre; if (o.vol <= 0) return;
        // why: compté point par point, le fond sautait d'un millimètre à l'autre quand la surface penchait, et la vague y perdait plus qu'elle n'avait ; chaque point entre peu à peu dans le liquide.
        const auto [bas, haut] = std::minmax_element(o.haut.begin(), o.haut.end()); const float bord = std::max(1e-5f, .06f * (*haut - *bas)), voulu = part * o.haut.size(); V3 c{}; float plein = 0;
        for (int tour = 0; tour < 12; ++tour) {
            float dedans = 0, la = 0; for (float h : o.haut) { const float w = borne((o.niveau - h) / bord + .5f, 0, 1); dedans += w; la += w > 0 && w < 1; }
            if (la < 1 || std::fabs(voulu - dedans) < 1e-5f * o.haut.size()) break;
            o.niveau += borne((voulu - dedans) * bord / la, -bord, bord);
        }
        for (auto& p : o.pts) { const float w = borne((o.niveau - dot(placer(o.pose, p), o.s)) / bord + .5f, 0, 1); c += p * w; plein += w; }
        if (plein > 0) o.fond = c * (1 / plein);  // le liquide est en bas, même penché
    }
    // La nappe à plat dans la cuve comme elle est posée : son étendue dans chaque sens et son épaisseur moyenne, d'où sortent sa période et ce qu'elle déplace.
    // why: mesurée sur la surface penchée, elle changerait deux fois par oscillation et la relancerait sans fin.
    void nappe(Res& o) {
        o.mesuree = o.pose; o.volMesure = o.vol; V3 s = o.s; o.s = {0, 1, 0}; niveler(o); V3 m = placer(o.pose, o.fond); float xx = 0, xy = 0, yy = 0; int n = 0;
        for (auto& p : o.pts) { V3 q = placer(o.pose, p); if (q[1] > o.niveau) continue; float x = q[0] - m[0], y = q[2] - m[2]; xx += x * x; xy += x * y; yy += y * y; ++n; }
        float w = .5f * std::atan2(2 * xy, xx - yy), c = std::cos(w), e = std::sin(w); n = std::max(n, 1);
        o.e1 = {c, 0, e}; o.etale[0] = std::max(1e-6f, (xx * c * c + 2 * xy * c * e + yy * e * e) / n); o.etale[1] = std::max(1e-6f, (xx * e * e - 2 * xy * c * e + yy * c * c) / n);
        o.epais = std::max(.002f, 2 * (o.niveau - m[1])); o.s = s; niveler(o);
    }
    // Le liquide ballotte : première oscillation d'une nappe entre deux parois (théorie des petites vagues, w² = g k th(k h), k = pi / longueur).
    // La cuve qui accélère le laisse derrière, celle qui penche emporte la nappe mince ; il lui rend sur les parois l'élan qu'il prend.
    // Un cylindre qui roule sur son axe tourne autour de lui sans l'entraîner.
    // Sa vague dans un sens de la nappe : ce qui la rappelle (w² = K g), ce qu'elle entraîne par unité de pente (m), et la part du mouvement de la cuve que le fond suit.
    struct Vague { float K, bras, suit, bout; };
    Vague vague(const Res& o, int i) const {
        const float k = PI / (2 * std::sqrt(3 * o.etale[i])), th = std::tanh(k * o.epais), K = std::min(k * th, .25f / (float(Feu::PAS * Feu::PAS) * 9.81f));
        return {K, o.etale[i] / std::max(o.epais, .3f * std::sqrt(o.etale[i])), 1 - th, 1.2f * std::sqrt(K * std::max(f.g_, 1.f))};  // plus vite que `bout`, la vague se brise
    }
    // Ce que porte une vague qui penche à cette allure, J, sans l'élan qu'elle partage avec sa cuve.
    static double lancee(const Vague* q, const float* n, float kg) { return .5 * kg * (q[0].bras * n[0] * n[0] / q[0].K + q[1].bras * n[1] * n[1] / q[1].K); }
    // Un pas de la vague. Rend ce que le liquide a de plus que s'il suivait la cuve d'un bloc, J : son élan, et sa hauteur au-dessus du centre de l'objet. `vrai` : la cuve en reçoit la poussée ; sinon, c'est une lecture entre deux pas du feu.
    double ballotter(Res& o, float dt, bool vrai) {
        Solide::Cuve c; if (o.vol <= 0 || !monde.cuve(o.ex, c)) { o.tVu = -1; return 0; }
        const Pose avant = o.cuve.pose; const Solide::Cuve c0 = o.cuve; const float kg = float(o.vol) * TABLE[o.liq].densite, PLEIN = float(Feu::PAS);
        // Elle reprend à la cuve l'élan qu'elle lui avait donné (`J0`, en `r0`) et lui donne le neuf (`J`, en `r`).
        const auto donne = [&](V3 J0, V3 r0, V3 J, V3 r) { const V3 somme = J0 + J, tour = croix(r0, J0) + croix(r, J); return dot(somme, c.v) - .5 * f.g_ * c.dt * somme[1] + dot(tour, c.w) + .5 * dot(somme, somme) / c.masse + .5 * dot(tour, monde.tourne(o.ex, tour)); };
        double permis = 1e300;  // ce que les deux ont au plus
        const auto finir = [&](V3 J0, V3 r0, V3 J, V3 r, double total) {
            const double cuve = donne(J0, r0, J, r), trop = std::max(0., total - permis); o.cuve = c; o.tVu = t; o.perdu = 0; if (!vrai) return total - trop;
            if (dot(J0, J0) > 0) monde.pousser(o.ex, J0, c.centre + r0);
            if (dot(J, J) > 0) monde.pousser(o.ex, J, c.centre + r);
            o.cuve.v += (J0 + J) * (1 / c.masse); o.cuve.w += monde.tourne(o.ex, croix(r0, J0) + croix(r, J));
            o.cuve.mouvement += cuve + .5 * f.g_ * c.dt * (J0 + J)[1];
            // why: la nappe que la cuve emporte figée n'a plus rien à rendre ; ce que sa montée coûte de plus se prend sur la course de la cuve, ou elle culbutait un peu plus fort qu'elle n'était tombée.
            if (trop > 0) if (const float k = monde.freiner(o.ex, trop); k < 1) { o.cuve.mouvement *= double(k) * k; o.cuve.v = o.cuve.v * k; o.cuve.w = o.cuve.w * k; }
            o.cuve.haut += .5 * c.dt * (c.v - o.cuve.v)[1]; o.enPlus = total - cuve; return total - trop;
        };
        // Sa hauteur, un demi-pas en arrière comme sa vitesse.
        const auto hauteur = [&](V3 elan) { const V3 r = placer(o.pose, o.fond) - c.centre; return f.g_ * (kg * (r[1] - .5 * c.dt * croix(c.w, r)[1]) + .5 * PLEIN * elan[1]); };
        if (vrai && (o.tVu < 0 || std::fabs(t - o.tVu - dt) > 1e-6)) { o.ds = o.porte = o.ou = {}; return finir({}, {}, {}, {}, hauteur({})); }
        // Ce que la cuve a reçu depuis, et ce que les deux ont donc au plus.
        const double recu = c.mouvement - c0.mouvement + c.masse * f.g_ * (c.haut - c0.haut), reste = o.enPlus - recu + std::max(recu - (c.poids - c0.poids), 0.) - o.perdu;  // son poids n'est pas un autre
        permis = reste + 1e-5 * std::fabs(reste);
        // Où elle pousse. why: une vague ne porte jamais plus que son vase ne peut en recevoir ; sur un vase bien plus léger que son liquide, elle passe plus près du centre.
        const V3 fond0 = o.fond, r0 = placer(o.pose, o.ou) - c.centre; V3 r = placer(o.pose, o.fond) - c.centre;
        const auto cede = [&](V3 r, V3 a) { const V3 x = croix(r, a); return dot(a, a) / c.masse + dot(x, monde.tourne(o.ex, x)); };  // ce que la cuve prend de vitesse à ce point, par N.s
        const V3 dv = c.v + croix(c.w, r0) - c0.v - croix(c0.w, placer(avant, o.ou) - c0.centre);
        auto& A = avant.q; auto& B = o.pose.q;  // ce que la cuve a tourné pendant ce pas : B fois l'inverse de A
        V3 w; { const V3 a{A[0], A[1], A[2]}, b{B[0], B[1], B[2]}; const float reel = A[3] * B[3] + dot(a, b); w = (b * A[3] - a * B[3] - croix(b, a)) * (reel < 0 ? -2.f : 2.f); }
        if (o.f.cylindre) { V3 x{}; x[o.f.axe] = 1; x = tourner(o.pose.q, x); w = w - x * dot(w, x); }
        if (o.calme && norme(dv) < .004f && norme(w) < 2e-4f) { o.ou = o.fond; return finir({}, {}, {}, {}, hauteur({})); }
        const bool repart = std::exchange(o.calme, false) || o.epais <= 0;
        float vire = 0; for (int i = 0; i < 4; ++i) vire += o.pose.q[i] * o.mesuree.q[i];
        const auto sens = [&](V3* e) { e[0] = unite(o.e1 - o.s * dot(o.e1, o.s)); e[1] = croix(o.s, e[0]); };
        V3 e[2]; float n[2]; Vague q[2]; const auto lire = [&] { sens(e); for (int i = 0; i < 2; ++i) { q[i] = vague(o, i); n[i] = dot(o.ds, e[i]); } return lancee(q, n, kg); };
        const auto mesurer = [&] { const double x = o.epais > 0 ? lire() : 0; nappe(o); if (const double y = lire(); y > x) o.ds = o.ds * float(std::sqrt(x / y)); };  // why: la cuve qui tourne change la nappe, plus longue ou plus mince ; à la même allure elle porterait d'un coup le double.
        const auto change = [&] { return o.epais <= 0 || std::fabs(vire) < .99995f || std::fabs(o.vol - o.volMesure) > .02 * o.plein; };
        if (repart && change()) mesurer();
        lire(); float prise = 0; for (int i = 0; i < 2; ++i) prise = std::max(prise, q[i].K * q[i].bras * kg * cede(r, e[i]));
        if (prise > .9f) { float seul = 0; for (int i = 0; i < 2; ++i) seul = std::max(seul, q[i].K * q[i].bras * kg / c.masse); const float k = std::sqrt(borne((.9f - seul) / std::max(1e-6f, prise - seul), 0, 1)); r = r * k; }
        const V3 haut = V3{0, f.g_, 0} + dv * (1 / dt), s0 = o.s; const float g = norme(haut), ecart = std::acos(borne(o.s[1], -1, 1)); float vif = 0, suit = 0;
        for (int i = 0; i < 2; ++i) {
            const float W = std::sqrt(q[i].K * g);
            // Elle s'éteint par le frottement et, haute, en déferlant (3 % de l'amortissement critique, puis plus avec la pente : estimation).
            n[i] = borne((n[i] + q[i].K * dot(haut, e[i]) * dt) / (1 + 2 * (.03f + .25f * std::min(ecart, 1.f)) * W * dt + .1f * dt), -q[i].bout, q[i].bout); vif = std::max(vif, W); suit = std::max(suit, q[i].suit);
        }
        o.s = unite(o.s + croix(w * suit, o.s) + (e[0] * n[0] + e[1] * n[1]) * dt); niveler(o);
        // why: la pente et l'élan de la vague étaient comptés chacun de son côté ; dans une cuve qui culbute, elle montait à la verticale sans ralentir et rendait au baril jusqu'à la moitié de sa chute.
        // Ensemble, la cuve et sa vague n'ont jamais plus qu'au pas d'avant, ou que ce qu'un autre leur a donné depuis. La vague en porte la part `k`, la seule qui laisse ce total juste.
        V3 p{}; for (int i = 0; i < 2; ++i) p += e[i] * (kg * q[i].bras * n[i]);
        const V3 P = o.porte; const double choc = .5 * cede(r0, P), pris = choc - donne(P * -1.f, r0, {}, {}), a = std::max(0., lancee(q, n, kg) - .5 * cede(r, p)), b = .5 * PLEIN * f.g_ * p[1], libre = reste + pris - choc;
        const auto part = [&](double permis) { if (a < 1e-12) return permis >= b ? 1. : -1.; const double d = b * b + 4 * a * permis; return d >= 0 ? (-b + std::sqrt(d)) / (2 * a) : -1.; };
        // Ce que sa pente coûterait si le liquide, pris d'un bloc avec la cuve, ne bougeait que de son élan ; puis l'écart avec sa vraie hauteur, dans les deux sens, passe à son élan.
        const V3 vrai1 = o.fond; o.fond = fond0; const double fixe = hauteur({}) - dt * f.g_ * p[1]; o.fond = vrai1;
        double pot = hauteur({}), k = std::min(1., part(libre - fixe)), rend = 1;
        // why: presque à plat, l'écart est plus petit que l'erreur sur le fond, et la vague s'arrêtait penchée d'un degré ; quand elle redescend, sa pente suffit.
        if (k >= 0) if (const double x = part(k * k * a + k * b + fixe - pot); x >= 0 || p[1] <= 0) k = std::min(2 * k, x);
        if (k < 0) {  // rien à porter : la nappe reste comme elle est dans la cuve, qui l'emporte, et ne reprend de l'élan de la vague que ce que le total permet
            const V3 x{A[0], A[1], A[2]}, y = croix(x, s0) * 2.f; k = 0; o.s = unite(tourner(o.pose.q, s0 - y * A[3] + croix(x, y))); niveler(o); pot = hauteur({});
            // le total selon la part rendue est une parabole
            const double l = reste - pot;
            if (choc - pris > l && choc > 0) { const double d = pris * pris + 4 * choc * l; rend = d > 0 && pris > 0 ? borne(float((pris + std::sqrt(d)) / (2 * choc)), 0, 1) : borne(float(pris / (2 * choc)), 0, 1); }
        }
        p = p * float(k); o.ds = (e[0] * n[0] + e[1] * n[1]) * float(k); o.ds = o.ds - o.s * dot(o.ds, o.s); o.porte = p;
        const double total = k * k * a + k * b + pot + rend * rend * choc - rend * pris; const V3 J0 = P * -float(rend);
        if (vrai && norme(dv) < .004f && norme(w) < 2e-4f && norme(o.ds) < .004f * std::max(1.f, vif) && (o.s[1] > .99999f || f.g_ < .01f)) { o.calme = true; o.ds = o.porte = {}; if (f.g_ >= .01f) o.s = {0, 1, 0}; niveler(o); o.ou = o.fond; return finir(J0, r0, {}, {}, hauteur({}) + donne(J0, r0, {}, {})); }
        const V3 repere = c.centre + r; o.ou = tourner({-o.pose.q[0], -o.pose.q[1], -o.pose.q[2], o.pose.q[3]}, repere - o.pose.p);
        if (vrai && !repart && change()) mesurer();  // pour le pas suivant : une nappe qui changerait en route donnerait deux lectures du même choc
        return finir(J0, r0, p, r, total);
    }
    // why: la cuve fait quatre pas pendant un du feu. Un choc entre les deux était relu quatre fois depuis l'état d'avant lui : ce que la première lecture avait perdu, une suivante pouvait le rendre.
    // À chaque pas de la cuve, ce qui manque au total est noté, et ne revient plus ; qui demande le compte reçoit cette lecture-là, pas une autre.
    void perdre() {
        for (auto& o : res) { Solide::Cuve c; if (o.eclate || o.vol <= 0 || o.tVu < 0 || !monde.cuve(o.ex, c) || c.t - o.tVu < 1e-6) continue;
            const double recu = c.mouvement - o.cuve.mouvement + c.masse * f.g_ * (c.haut - o.cuve.haut), reste = o.enPlus - recu + std::max(recu - (c.poids - o.cuve.poids), 0.);
            static thread_local Res x; x = o; x.pose = c.pose; o.lu = ballotter(x, float(c.t - o.tVu), false); o.luMouv = c.mouvement; o.tLu = c.t; o.perdu = std::max(o.perdu, reste - o.lu); }
    }
    // Entre deux pas du feu : la vague comme si elle avait déjà vu ce que sa cuve a reçu.
    double ballottement(int ex) {
        for (auto& o : res) if (o.ex == ex) {
            if (o.eclate || o.ote || o.vol <= 0) return 0;
            Res x = o;
            Solide::Cuve c; if (!monde.cuve(ex, c)) return 0;
            x.pose = c.pose; if (o.tVu < 0) return double(o.vol) * TABLE[o.liq].densite * f.g_ * (placer(c.pose, o.fond) - c.centre)[1];
            const double depuis = c.t - o.tVu; return depuis < 1e-6 ? o.enPlus : o.tLu == c.t && o.luMouv == c.mouvement ? o.lu : ballotter(x, float(depuis), false);
        }
        return 0;
    }
    double gazVol(const Res& o) const { return std::max(1e-6, o.plein - o.vol); }
    double pression(const Res& o) const { return (o.na + o.nv) * R * o.Tg / gazVol(o); }
    void vidange(Res& o, V3 c, float allure) {  // la coque ouverte lâche tout
        int n = std::min(140, 20 + int(o.vol * 4000)); float v = float(o.vol / n);
        for (int i = 0; i < n && o.vol > 0; ++i) { V3 q = placer(o.pose, o.pts[size_t(un() * (o.pts.size() - 1))]), d = q - c; q[1] = std::max(.01f, q[1]); lancer(q, o.vit + d * (allure / std::max(.05f, norme(d))) * (.4f + un()) + boule() * (.3f * allure), v, std::cbrt(v * .24f), o.liq, -1, false, false, o.ex); }
        o.vol = 0;
    }
    // Une charge qui crève un réservoir en pulvérise une part, que ses gaz brûlants allument aussitôt : c'est la boule de feu d'une cuve soufflée. Huit grammes par gramme de TNT est une estimation
    // prudente (on disperse ainsi jusqu'à cent fois la masse de la charge), moins quand elle est dehors : la part du souffle que la cuve reçoit de face.
    // Une charge plus forte ne nourrit pas la boule sans fin : au-delà de 7 % de ce que contient la cuve (estimation), le reste part en grosses gouttes et brûle au sol.
    struct Charge { V3 p{}; float e = 0; double t = -1e9; } charge;
    float pulverise(const Res& o, V3 c) const { if (t - charge.t > .12 || charge.e < 1000) return 0; float d = norme(charge.p - c), a = std::max({o.f.demi[0], o.f.demi[1], o.f.demi[2]}); return 8 * charge.e / TNT * (d < a ? 1 : borne(6 * a * a / (d * d), 0, 1)); }
    // Le souffle d'une charge posée à côté crève la cuve (dedans, c'est la tôle elle-même qui se brise) : pression réfléchie de face contre deux fois sa tenue à froid, le coup étant bref (estimation).
    bool creve(const Res& o, V3 c) const { if (t - charge.t > .03 || charge.e < 1000 || o.f.eclatement <= 0) return false; float d = norme(charge.p - c); if (d < std::max({o.f.demi[0], o.f.demi[1], o.f.demi[2]})) return false; float p = P0 * ks(d / std::cbrt(charge.e / TNT)); return p * (8 * p + 14 * P0) / (p + 7 * P0) > 2 * o.f.eclatement; }
    void ouvrir(Res& o, bool enflamme) {
        if (o.eclate) return;
        o.eclate = true; auto& L = TABLE[o.liq]; V3 c = placer(o.pose, o.f.centre);
        float P = float(pression(o)), dp = std::max(0.f, P - P0), E = dp * float(gazVol(o)) / .33f;  // Brode : la détente du gaz
        // Un liquide porté au-dessus de son point d'ébullition se change d'un coup en vapeur pour une part.
        float Tb = 1 / (1 / T0 - std::log(P0 / std::max(L.vapeur20, 1.f)) * R / (L.latente * L.molaire)), flash = borne(L.capacite * (o.Tl - Tb) / L.latente, 0, 1);
        float M = float(o.vol) * L.densite, nuage = std::min(M, 3 * flash * M + float(o.nv) * L.molaire);
        E += flash * M * R / L.molaire * T0 * .10f;
        if (float pu = L.bas > 0 ? pulverise(o, c) : 0; pu > .002f) { nuage = std::max(nuage, std::min(.07f * M, pu)); enflamme = true; }
        if (E > 1) { monde.eclater(o.ex, c, std::min(E, 4e6f), true); f.souffler_(c, E * .4f, o.ex); }
        bool feuProche = enflamme || flux(c + V3{0, o.f.demi[1], 0}) > 2.5e3f;
        if (nuage > .002f && L.bas > 0) {
            if (feuProche) bouleDeFeu(c, nuage, o.liq); else brume(c, nuage);
            o.vol -= std::min(o.vol, double(nuage / L.densite));
        }
        vidange(o, c, std::min(12.f, .6f + std::sqrt(E * .1f / std::max(M, .1f))));
        o.na = o.nv = 0; monde.peser(o.ex, 0, o.f.centre);
        if (feuProche) flammes(c, .2, true);
    }
    void flammes(V3 p, double duree, bool large = false) { tenues.push_back({p, t + duree}); if (large) for (int i = 0; i < 6; ++i) tenues.push_back({{p[0] + deuxCotes() * .4f, .05f, p[2] + deuxCotes() * .4f}, t + 1.2}); }
    // Boule de feu : diamètre 5,8 M^1/3 m, durée 0,45 M^1/3 s (CCPS), à retrouver par l'air avalé.
    void bouleDeFeu(V3 c, float M, int l) {
        int n = int(borne(34 + 40 * std::cbrt(M), 24, 130)); float R0 = .75f * std::cbrt(M), r = R0 / std::cbrt(float(n)) * 1.25f, w = 11 * std::pow(M, 1 / 6.f);
        for (int i = 0; i < n; ++i) { V3 d = boule(); V3 p = c + d * R0; p[1] = std::max(p[1], .5f * r); bouffee(p, d * w + V3{0, .25f * w, 0}, r * (.7f + .6f * un()), 1300, M / n * inegal(i), l, 0, 0, .20f, .62f); }
    }
    void brume(V3 c, float M) { for (int i = 0; i < 24; ++i) { V3 d = boule(); bouffee(c + d * .15f, d * 5, .12f, T0 - 8, 0, 0, 0, M / 24 * .3f, .2f, 0); } }

    // Une coque coupée a laissé sa place à ses moitiés : elle est ouverte, pas partie.
    bool tranchee(const Res& o) const {
        Pose ps; V3 ce, vi; int co;
        for (size_t i = 0; i < grains.size(); ++i) if (grains[i].ex == o.ex && grains[i].parent >= 0 && monde.grain(int(i), ps, ce, vi, co))
            for (int p = grains[i].parent; p >= 0; p = grains[p].parent) if (std::find(o.coque.begin(), o.coque.end(), p) != o.coque.end()) return true;
        return false;
    }
    void reservoirs(float dt) {
        for (auto& o : res) {
            if (o.eclate) continue;
            auto& L = TABLE[o.liq];
            // La coque : où elle est, ce qui en manque.
            float presente = 0; int corps = -1; std::vector<std::pair<int, float>> parCorps; Pose ps; V3 ce, vi; int co;
            std::vector<Pose> poses(1); bool vu = false; o.la = 0;
            for (size_t i = 0; i < o.coque.size(); ++i) {
                if (!monde.grain(o.coque[i], ps, ce, vi, co)) continue;
                ++o.la; auto it = std::find_if(parCorps.begin(), parCorps.end(), [&](auto& a) { return a.first == co; });
                if (it == parCorps.end()) parCorps.push_back({co, 1}); else it->second += 1;
            }
            for (auto& a : parCorps) if (a.second > presente) { presente = a.second; corps = a.first; }
            for (size_t i = 0; i < o.coque.size(); ++i) {
                bool la = monde.grain(o.coque[i], ps, ce, vi, co) && co == corps;
                if (la && !vu) { o.pose = ps; o.vit = vi; vu = true; }
            }
            // why: sa coque effacée passait pour une coque brisée, et ce qu'elle contenait tombait d'un bloc puis prenait feu.
            if (o.ote = !vu && !tranchee(o); o.ote) { if (o.pese > 0) monde.peser(o.ex, 0, o.f.centre); o.pese = 0; o.tVu = -1; o.ds = o.porte = {}; o.calme = true; o.feuDedans = -1; for (auto& h : o.trous) h.filet = -1; continue; }
            if (!vu || presente < .8f * o.coque.size()) { if (o.vol > 0 || o.na > 0) ouvrir(o, false); continue; }
            for (size_t i = 0; i < o.coque.size(); ++i) if (!o.parti[i]) {
                bool la = monde.grain(o.coque[i], ps, ce, vi, co) && co == corps;
                if (!la) { o.parti[i] = 1; o.trous.push_back({grains[o.coque[i]].p, .5f * std::sqrt(grains[o.coque[i]].surface / PI)}); }
            }
            if (o.vol > 0 && !o.eclate && creve(o, placer(o.pose, o.f.centre))) { ouvrir(o, true); continue; }
            const bool ouverte = o.f.eclatement <= 0;  // la cuve d'une lampe respire par son brûleur : jamais de pression
            ballotter(o, dt, true);
            if (o.calme && (pas % 4 == 0 || !o.trous.empty())) niveler(o);  // une vague l'a déjà fait
            // La chaleur : le métal mouillé la passe au liquide, le métal sec se met à rougir.
            if (pas % 12 == 0) {
                o.recu = 0; float sec = 0; int ns = 0, nt = 0;
                for (size_t i = 0; i < o.coque.size(); i += std::max<size_t>(1, o.coque.size() / 24)) { V3 q = placer(o.pose, grains[o.coque[i]].p + dehors(o.f, grains[o.coque[i]].p) * .03f); float fl = flux(q); ++nt; if (dot(q, o.s) < o.niveau) o.recu += fl; else { sec += fl; ++ns; } }
                float surf = 8 * (o.f.demi[0] * o.f.demi[1] + o.f.demi[1] * o.f.demi[2] + o.f.demi[0] * o.f.demi[2]);
                o.recu *= surf / std::max(nt, 1); sec = ns ? sec / ns : 0;
                float DT = dt * 12, pertes = .7f * STEF * (std::pow(o.Ts, 4.f) - std::pow(T0, 4.f)) + 15 * (o.Ts - T0);
                o.Ts = borne(o.Ts + (sec - pertes) * DT / (7850 * 490 * o.f.paroi), T0, 1200);
                float m = float(o.vol) * L.densite; if (m > .01f) o.Tl += (o.recu - 8 * surf * (o.Tl - T0)) * DT / (m * L.capacite);
                o.Tg += ((ns ? .5f * (o.Ts + o.Tl) : o.Tl) - o.Tg) * std::min(1.f, DT * .6f);
            }
            // Évaporation dedans, jusqu'à l'équilibre.
            double V = gazVol(o), pv = o.nv * R * o.Tg / V, P = pression(o);
            if (o.vol > 0) {
                float eq = L.pressionVapeur(o.Tl), A = float(o.plein / (2 * o.f.demi[1])); double dn = .003 * (eq > P ? 30 : 1) * A * (eq - pv) / (R * o.Tl) * dt;
                dn = std::max(dn, -o.nv * .5); dn = std::min(dn, o.vol * L.densite / L.molaire);
                o.nv += dn; o.vol -= dn * L.molaire / L.densite; float m = float(o.vol) * L.densite; if (m > .01f) o.Tl -= float(dn) * L.molaire * L.latente / (m * L.capacite);
            }
            if (ouverte) o.na = std::max(0., P0 * V / (R * o.Tg) - o.nv);
            // Un feu dans le vide au-dessus du liquide : seulement si l'air et la vapeur y sont mêlés comme il faut.
            if (o.feuDedans >= 0) { float part = float(o.nv / std::max(1e-9, o.nv + o.na)); o.feuDedans = -1;
                if (L.bas > 0 && part > L.bas && part < L.haut) {
                    double q = std::min(o.na * .029 * 2.95e6, o.nv * L.molaire * L.combustion); o.Tg = std::min(2600.f, o.Tg + float(q / ((o.na + o.nv) * 29))); o.nv = std::max(0., o.nv - q / (L.molaire * L.combustion));
                } }
            if (ouverte) o.na = std::max(0., P0 * gazVol(o) / (R * o.Tg) - o.nv);
            P = pression(o);
            if (!ouverte && P - P0 > o.f.eclatement * (1 - .6f * borne((o.Ts - 700) / 400, 0, 1))) { ouvrir(o, o.Tg > 900); continue; }  // l'acier perd sa force vers 500 °C
            for (auto& h : o.trous) {
                V3 q = placer(o.pose, h.p), n = tourner(o.pose.q, dehors(o.f, h.p)); float A = PI * h.r * h.r, prof = o.niveau - dot(q, o.s);
                P = pression(o); V = gazVol(o);
                float dp = float(P - P0) + (prof > 0 ? L.densite * f.g_ * prof : 0);
                if (prof > 0) {
                    // Sans autre entrée d'air le bidon se met sous vide : il glougloute.
                    if (!h.aspire && dp < -2 * L.tension / h.r) h.aspire = true; else if (h.aspire && dp > L.densite * f.g_ * .6f * h.r) h.aspire = false;
                    if (h.aspire) { o.na += .35 * std::sqrt(9.81 * 2 * h.r) * A * dt * P0 / (R * T0); h.filet = -1; }
                    else if (dp > 0) {
                        float v = std::sqrt(2 * dp / L.densite); double s = std::min(o.vol, double(.61f * A * v * dt)); o.vol -= s; h.vol += s; o.verse = float(s / dt);
                        float d = 2 * h.r, seuil = std::max(1e-9f, v < .25f ? .5f * d * d * d : 0);
                        if (h.vol > seuil && enVol < GOUTTES_EN_VOL) {
                            bool fil = v >= .25f; V3 vv = n * v + o.vit; if (!fil) vv = o.vit + n * .05f;
                            float rj = fil ? std::sqrt(float(h.vol) / (PI * v * dt)) : std::cbrt(float(h.vol) * .24f);
                            h.filet = lancer(q + n * .003f, vv, float(h.vol), std::min(rj, h.r), o.liq, fil ? h.filet : -1, h.feu, fil, o.ex); h.vol = 0;
                        }
                    }
                } else if (std::fabs(dp) > 1) {  // l'air ou la vapeur passe
                    h.filet = -1; double n0 = o.na + o.nv, cible = P0 * V / (R * o.Tg), dn = .61 * A * std::sqrt(2 * std::min(std::fabs(dp), 9e4f) * 1.2f) * dt / .029;
                    if (dp > 0) { dn = std::min(dn, n0 - cible); double k = dn / n0, sv = o.nv * k; o.na -= o.na * k; o.nv -= sv;
                        if (L.bas > 0 && sv > 0) { float kg = float(sv) * L.molaire; if (h.feu) torche(q + n * .02f, n * std::min(60.f, std::sqrt(2 * dp / 1.8f)), kg, o.liq, h); else if (q[1] < 1.2f) nuage(q, kg, o.liq); } }
                    else o.na += std::min(dn, cible - n0);
                } else h.filet = -1;
                // Le trou prend feu si une flamme le touche et que la vapeur sort ou coule.
                if (pas % 6 == 0 && L.bas > 0) { float fl = 0; if (!h.feu) { fl = flux(q + n * .03f); if (fl > 2.5e4f && L.pressionVapeur(o.Tl) / P0 > L.bas) h.feu = true; } else if (o.vol <= 0 && o.nv * L.molaire < 1e-4) h.feu = false; if (h.feu && prof <= 0) o.feuDedans = 0; }
                if (h.feu && prof > 0 && !h.aspire && dp > 0) torche(q + n * .03f, n * .5f, std::min(.35f * A * 40, o.verse * L.densite) * .05f * dt + 2e-6f, o.liq, h);
            }
            float kg = float(o.vol) * L.densite; if (std::fabs(kg - o.pese) > .02f * std::max(.2f, kg) || (kg <= 0 && o.pese != 0) || (kg > 0 && norme(o.fond - o.fondPese) > .002f)) { o.pese = kg; o.fondPese = o.fond; monde.peser(o.ex, kg, o.fond); }
        }
    }

    // MARK: sable
    // Le trou rond de même surface que deux trous qui se recouvrent. Une balle retouche parfois le pan qu'elle vient de percer : repasser au même endroit n'agrandit rien.
    static float reunis(float r, float q, float d) {
        if (d <= std::fabs(r - q)) return std::max(r, q);
        if (d >= r + q) return std::sqrt(r * r + q * q);
        const float a = std::acos(borne((d * d + r * r - q * q) / (2 * d * r), -1, 1)), b = std::acos(borne((d * d + q * q - r * r) / (2 * d * q), -1, 1));
        return std::sqrt(r * r + q * q - (r * r * (a - std::sin(2 * a) / 2) + q * q * (b - std::sin(2 * b) / 2)) / PI);
    }
    static float rayonTas(double kg) { return std::cbrt(float(kg) / TABLE[SABLE].densite * 3 / (PI * TALUS)); }
    // Des tas voisins ne font qu'une nappe : entre deux pointes court une crête, et tout descend à la même pente. Le dessin (`Feu.metal`, crete) suit les mêmes formules.
    struct Butte { float x, z, kg, l; };
    struct Crete { int i, j; float a, b; };  // hauteur de la crête à ses deux bouts
    static constexpr float SERRES = .85f, SEPARES = 1.15f;  // distance entre deux tas, en part de leurs rayons : la crête est entière, il n'y en a plus
    static float versant(float l, float r) { return 1.3f * l - std::sqrt(1.6f * TALUS * TALUS * r * r + .09f * l * l); }  // un cône à la pointe arrondie
    static std::vector<Crete> cretes(const std::vector<Butte>& b) {
        std::vector<Crete> c;
        for (int i = 0; i < int(b.size()); ++i) for (int j = i + 1; j < int(b.size()); ++j) {
            const float d = std::hypot(b[j].x - b[i].x, b[j].z - b[i].z), u = borne((SEPARES - d / (rayonTas(b[i].kg) + rayonTas(b[j].kg))) / (SEPARES - SERRES), 0, 1);
            if (u <= 0 || std::fabs(b[i].l - b[j].l) > .95f * TALUS * d) continue;  // trop loin, ou l'un est dans l'autre
            // Naissante, la crête est au fond du creux entre les deux ; elle monte à mesure qu'ils se rejoignent.
            const float creux = .5f * (b[i].l + b[j].l - TALUS * d), la = (b[i].l - creux) / (TALUS * d), sous = (1 - u * u * (3 - 2 * u)) * std::max(0.f, b[i].l + (b[j].l - b[i].l) * la - creux);
            if (std::max(b[i].l, b[j].l) > sous) c.push_back({i, j, b[i].l - sous, b[j].l - sous});
        }
        return c;
    }
    // La même quantité de sable, qu'il soit en tas séparés ou en une nappe : la nappe entière monte ou descend.
    void fondre() {
        std::vector<Butte> b; std::vector<float> seul; for (auto& a : tas) { seul.push_back(rayonTas(a.kg) * TALUS); b.push_back({a.p[0], a.p[2], float(a.kg), seul.back() * a.part}); }
        std::vector<int> pere(b.size()); std::iota(pere.begin(), pere.end(), 0); auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
        for (auto& c : cretes(b)) pere[racine(c.i)] = racine(c.j);
        std::map<int, std::vector<int>> nappes; for (int i = 0; i < int(b.size()); ++i) nappes[racine(i)].push_back(i);
        for (auto& [_, l] : nappes) {
            if (l.size() == 1) { tas[l[0]].part = 1; b[l[0]].l = seul[l[0]]; continue; }
            float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, R = 0, part = 0, voulu = 0; for (int i : l) { const float q = seul[i] / TALUS * 1.3f; x0 = std::min(x0, b[i].x - q); x1 = std::max(x1, b[i].x + q); z0 = std::min(z0, b[i].z - q); z1 = std::max(z1, b[i].z + q); R = std::max(R, q); part += tas[i].part / l.size(); voulu += .39583f * PI * seul[i] * q * q / 1.69f; }
            const float c = std::max({.008f, R / 7, (x1 - x0) / 128, (z1 - z0) / 128}); const int nx = int((x1 - x0) / c) + 1, nz = int((z1 - z0) / c) + 1; std::vector<float> h; std::vector<Butte> n(l.size());
            for (int tour = 0; tour < 5; ++tour) {
                for (size_t k = 0; k < l.size(); ++k) { n[k] = b[l[k]]; n[k].l = seul[l[k]] * part; }
                h.assign(size_t(nx) * nz, 0); auto lignes = cretes(n); for (int k = 0; k < int(n.size()); ++k) lignes.push_back({k, k, n[k].l, n[k].l});
                for (auto& q : lignes) {
                    const auto &A = n[q.i], &B = n[q.j]; const float g = std::max(q.a, q.b) / TALUS, ex = B.x - A.x, ez = B.z - A.z, L = std::hypot(ex, ez), ux = L > 0 ? ex / L : 1, uz = L > 0 ? ez / L : 0, m = L > 0 ? 1.3f * (q.b - q.a) / L : 0, biais = m / std::sqrt(1.6f * TALUS * TALUS - m * m);
                    const int i0 = std::max(0, int((std::min(A.x, B.x) - g - x0) / c)), i1 = std::min(nx - 1, int((std::max(A.x, B.x) + g - x0) / c)), j0 = std::max(0, int((std::min(A.z, B.z) - g - z0) / c)), j1 = std::min(nz - 1, int((std::max(A.z, B.z) + g - z0) / c));
                    for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) { const float px = x0 + (i + .5f) * c - A.x, pz = z0 + (j + .5f) * c - A.z, x = px * ux + pz * uz, y = std::fabs(pz * ux - px * uz), s = borne(x + y * biais, 0, L); float& o = h[size_t(j) * nx + i]; o = std::max(o, versant(std::max(0.f, L > 0 ? q.a + (q.b - q.a) * s / L : q.a), std::sqrt((x - s) * (x - s) + y * y))); }
                }
                double V = 0; for (float x : h) V += x; const float k = std::cbrt(voulu / float(std::max(1e-12, V * c * c))); part *= k; if (std::fabs(k - 1) < .003f) break;
            }
            for (int i : l) { tas[i].part = part; b[i].l = seul[i] * part; }
        }
        for (size_t i = 0; i < b.size(); ++i) if (auto& a = tas[i]; a.neuf || a.vus.empty() || std::fabs(b[i].l - a.vus.back().l) > 1e-4f) { a.neuf = false; a.vus.push_back({t, float(a.kg), a.p[0], a.p[2], b[i].l}); }
    }
    void amasser(V3 p, double kg) {
        Tas* o = nullptr; float pres = 1e9f;
        for (auto& a : tas) { float d = std::hypot(a.p[0] - p[0], a.p[2] - p[2]) - rayonTas(a.kg); if (d < pres) { pres = d; o = &a; } }
        if (!o || (pres > .015f && tas.size() < 64)) { tas.push_back({}); o = &tas.back(); o->p = {p[0], 0, p[2]}; }
        o->p = o->p + (V3{p[0], 0, p[2]} - o->p) * float(kg / (o->kg + kg)); o->kg += kg; o->neuf = true;
    }
    void semer(Sac& o) {
        std::vector<V3> l; Pose ps; V3 ce, vi; int co;
        for (int g : o.contenu) { if (!monde.grain(g, ps, ce, vi, co)) continue; l.clear(); monde.semer(g, .012f, l); const float kg = monde.kilos(g) / std::max<size_t>(1, l.size()); for (auto& p : l) o.paquets.push_back({p, kg, g}); }
    }
    // L'air libre devant un bord : on sort de la toile, dont la coque est plus épaisse qu'elle.
    void sortir(V3& p, V3 n) const { V3 q = p; for (int k = 0; k < 8; ++k, q += n * .004f) if (monde.rayon(q + n * .006f, n, .001f, 1 << 30) < 0) { p = q; return; } }
    // Le sable parti laisse sa place : chaque morceau est raboté selon le plan qui sépare le mieux ce qui est parti de ce qui reste. Ce qui reposait dessus, toile comprise, redescend.
    void affaisser(Sac& o, bool fini) {
        std::map<int, std::vector<int>> de; for (size_t i = 0; i < o.paquets.size(); ++i) if (o.paquets[i].g >= 0 && !o.tailles.count(o.paquets[i].g)) de[o.paquets[i].g].push_back(int(i));
        Pose ps; V3 ce, vi; int co;
        for (auto& [g, l] : de) {
            if (!monde.grain(g, ps, ce, vi, co)) continue;
            V3 reste{}, parti{}; size_t nr = 0; for (int i : l) { auto& a = o.paquets[i]; if (a.kg > 0) { reste += a.p; ++nr; } else parti += a.p; }
            const size_t np = l.size() - nr; if (!np || np < l.size() * (fini ? .03f : .15f)) continue;
            V3 n{}; float d = 0;
            if (nr * 20 >= l.size()) {
                std::vector<std::pair<float, bool>> h(l.size()); int mieux = 0;
                const int exige = std::max(3, int(np / (fini ? 12 : 4)));
                auto essayer = [&](V3 m) {
                    // why: trier tout le morceau pour chaque plan essayé coûtait un dixième du calcul ; un compte par tranches dit d'abord le mieux que ce plan peut donner
                    constexpr int TRANCHES = 32; float bas = 1e9f, haut = -1e9f; for (int i : l) { const float x = dot(o.paquets[i].p, m); bas = std::min(bas, x); haut = std::max(haut, x); }
                    int vides[TRANCHES] = {}, pleins[TRANCHES] = {}; const float par = TRANCHES / std::max(1e-6f, haut - bas); for (int i : l) { auto& a = o.paquets[i]; ++(a.kg > 0 ? pleins : vides)[std::clamp(int((dot(a.p, m) - bas) * par), 0, TRANCHES - 1)]; }
                    int somme = 0, plafond = 0; for (int k = TRANCHES - 1; k >= 0; --k) { plafond = std::max(plafond, somme + vides[k]); somme += vides[k] - 2 * pleins[k]; }
                    if (plafond <= mieux || (plafond < exige && exige <= int(np / 2))) return;  // un reste minuscule garde son premier plan : c'est lui qui dispense des autres
                    for (size_t i = 0; i < l.size(); ++i) h[i] = {dot(o.paquets[l[i]].p, m), o.paquets[l[i]].kg > 0}; std::sort(h.begin(), h.end(), std::greater<>());
                    int note = 0; for (size_t i = 0; i + 1 < h.size(); ++i) if (note += h[i].second ? -2 : 1; note > mieux) { mieux = note; n = m; d = .5f * (h[i].first + h[i + 1].first); }
                };
                if (const V3 m = parti * (1.f / np) - reste * (1.f / nr); norme(m) > 1e-4f) essayer(unite(m));
                // Parti de plusieurs côtés à la fois : un pan après l'autre, à la pente où le sable tient ou plus raide.
                if (mieux < int(np / 2)) for (int k = 0; k < 24; ++k) { const float a = (k % 12) * PI / 6, y = k < 12 ? COS_TALUS : .5f, x = std::sqrt(1 - y * y); essayer(deplacer(ps, ps.p + V3{x * std::cos(a), y, x * std::sin(a)})); }
                if (mieux < exige) continue;  // un entonnoir étroit : aucun plan ne le dit
                for (int i : l) { auto& a = o.paquets[i]; const float x = dot(a.p, n) - d; if (x <= 0) continue; if (a.kg > 0) a.p = a.p - n * (x + .003f); else a.g = -1; }
            } else {  // il n'en reste qu'une pincée : elle s'en va avec le plus proche filet
                Fuite* f = nullptr; float pres = 1e9f; for (auto& h : o.fuites) if (float x = norme(h.p - ce); x < pres) { pres = x; f = &h; }
                for (int i : l) { auto& a = o.paquets[i]; f->vol += double(a.kg) / TABLE[SABLE].densite; a.kg = 0; a.g = -1; }
            }
            if (auto p = o.parti.find(g); p != o.parti.end() && p->second > 0) { monde.alleger(g, float(p->second)); p->second = 0; }
            o.tailles.insert(g); o.neuf = true; monde.raboter(g, n, d);
        }
    }
    // La toile coupée suit le sable qui descend sous elle : un creux au milieu de la coupe, aussi large que la pente du sable le demande.
    void creuser(Sac& o) {
        Pose ps; V3 ce, vi; int co; const Pose* ici = nullptr; for (int g : o.contenu) if (monde.grain(g, ps, ce, vi, co)) { ici = &ps; break; }
        if (!ici) return;
        const V3 haut = deplacer(ps, ps.p + V3{0, 1, 0}), e1 = unite(croix(haut, std::fabs(haut[0]) < .9f ? V3{1, 0, 0} : V3{0, 0, 1})), e2 = croix(haut, e1); constexpr float CASE = .03f;
        struct Colonne { float avant = -1e9f, reste = -1e9f, bas = 1e9f; }; std::map<std::pair<int, int>, Colonne> l; auto ou = [&](V3 p) { return std::pair{int(std::floor(dot(p, e1) / CASE)), int(std::floor(dot(p, e2) / CASE))}; };
        float bas = 1e9f, sommet = -1e9f; for (auto& a : o.paquets) { const float y = dot(a.p, haut); auto& c = l[ou(a.p)]; c.avant = std::max(c.avant, y); c.bas = std::min(c.bas, y); if (a.kg > 0) c.reste = std::max(c.reste, y); bas = std::min(bas, y); sommet = std::max(sommet, y); }
        std::set<std::pair<int, int>> coupe; for (auto& h : o.fuites) if (h.jumelle >= 0) if (Pose a; monde.grain(h.g, a, ce, vi, co)) coupe.insert(ou(h.p));
        if (coupe.empty()) return;
        // Entre deux bords de la coupe, la toile passe au-dessus de tout le sable tranché.
        V3 c{}; float baisse = 0; int n = 0; for (auto& [k, x] : l) if (std::any_of(coupe.begin(), coupe.end(), [&](auto& q) { return std::abs(q.first - k.first) + std::abs(q.second - k.second) <= 1; })) { c += e1 * ((k.first + .5f) * CASE) + e2 * ((k.second + .5f) * CASE); baisse += x.avant - std::max(x.reste, x.bas); ++n; }
        if (!n) return;
        baisse = std::min(baisse / n, .8f * (sommet - bas)); if (baisse < o.creux + .012f) return;
        o.creux = baisse; monde.affaisser(o.toile, c * (1.f / n) + haut * (sommet + .006f), haut * -1.f, 1.3f * baisse / TALUS + .03f, baisse, sommet - bas + .02f);
    }
    // Ce qui peut encore glisser jusqu'à chaque trou : tout ce qui est au-dessus de lui dans la pente où le sable tient. L'entonnoir s'élargit, le plus raide part d'abord.
    // Seuls les premiers à partir sont mis dans l'ordre : le reste attend, il sera relu avant son tour.
    static void ranger(Fuite& h) {
        constexpr size_t LOT = 32; const size_t n = std::min(h.file.size(), h.rangee + LOT);
        std::partial_sort(h.file.begin() + h.rangee, h.file.begin() + n, h.file.end()); h.rangee = n;
    }
    void entonnoirs(Sac& o) {
        o.neuf = false; std::map<int, std::pair<bool, Pose>> poses; V3 ce, vi; int co;
        for (int g : o.contenu) { auto& a = poses[g]; a.first = monde.grain(g, a.second, ce, vi, co); }
        struct Lieu { V3 p; int i; bool plein; }; std::vector<Lieu> lieux; lieux.reserve(o.paquets.size()); std::pair<int, const std::pair<bool, Pose>*> dernier{-1, nullptr};
        for (size_t i = 0; i < o.paquets.size(); ++i) if (auto& a = o.paquets[i]; a.g >= 0) { if (a.g != dernier.first) dernier = {a.g, &poses[a.g]}; if (dernier.second->first) lieux.push_back({placer(dernier.second->second, a.p), int(i), a.kg > 0}); }
        std::vector<std::pair<float, int>> l;
        for (auto& h : o.fuites) {
            h.file.clear(); h.tete = h.rangee = 0; Pose ps, autre; if (!monde.grain(h.g, ps, ce, vi, co)) continue; h.vue = ps;
            V3 p = placer(ps, h.p), n = tourner(ps.q, h.n); const V3 cote = tourner(ps.q, h.cote);
            if (h.jumelle >= 0) if (auto& j = o.fuites[h.jumelle]; monde.grain(j.g, autre, ce, vi, co)) h.r = std::min(.12f, h.lame + .5f * norme(placer(autre, j.p) - p));  // les lèvres s'écartent, la fente s'élargit
            if (2 * h.r < 4 * GRAIN || p[1] < .004f || monde.rayon(p + n * .006f, n, .012f, 1 << 30) >= 0) continue;  // trop petit, les grains font voûte ; ou bouché par ce qui le touche
            float pres = 1e9f; l.clear();
            const bool nu = h.fente > 0 && h.jumelle < 0;
            for (auto& a : lieux) {
                const V3 d = a.p - p; const float c2 = d[0] * d[0] + d[2] * d[2]; pres = std::min(pres, c2 + d[1] * d[1]); if (!a.plein || d[1] <= 0) continue;
                float c;
                if (nu) { const float x = d[0] * n[0] + d[2] * n[2], y = std::max(0.f, std::fabs(d[2] * n[0] - d[0] * n[2]) - .5f * h.fente); c = std::sqrt(x * x + y * y); }  // la pente part de tout le bord, pas de son milieu
                else if (c2 * TALUS * TALUS > 1.01f * d[1] * d[1]) continue; else c = h.fente > 0 ? std::sqrt(c2) : std::hypot(d[0], d[2]);
                if (d[1] > c * TALUS && dot(d, cote) > -.008f) l.push_back({(nu ? std::max(0.f, c - h.fente) + .15f * std::max(0.f, -dot(d, n)) : c) / d[1], a.i});
            }
            pres = std::sqrt(pres);
            if (pres > .035f) continue;  // le sable n'est plus derrière la toile
            h.file = l; ranger(h);
        }
    }
    void grenier(float dt) {
        for (auto& o : sacs) {
            if (o.fuites.empty()) continue;
            // Un sac ouvert a des dizaines de bords : il se relit quarante fois par seconde, chacun à son tour.
            const uint64_t rang = pas + 5 * (&o - sacs.data()); const bool relire = o.ouvert ? rang % 12 == 0 : o.neuf || pas % 12 == 0;
            if (relire) entonnoirs(o);
            bool coule = false;
            for (auto& h : o.fuites) if (h.coule()) {
                Pose ps; V3 ce, vi; int co; if (monde.grain(h.g, ps, ce, vi, co)) h.vue = ps; else { ps = h.vue; vi = {}; }
                V3 n = tourner(ps.q, h.n); const float D = 2 * h.r, g = std::max(0.f, f.g_), vite = std::sqrt(g * D);
                // Loi de Beverloo pour un trou tourné vers le bas ; de côté il coule moins, et plus du tout quand il regarde le ciel plus que la pente ne le permet (interpolation, estimation).
                // Une fente suit la même loi par mètre de long (Beverloo, orifice allongé) ; chaque lèvre en donne la moitié.
                const double passe = std::max(0.f, D - 1.4f * GRAIN), trou = h.fente > 0 ? (h.jumelle < 0 ? 1.03 : .515) * h.fente * std::pow(passe, 1.5) : .58 * std::pow(passe, 2.5);
                double q = trou * TABLE[SABLE].densite * std::sqrt(g) * borne((COS_TALUS - n[1]) / (1 + COS_TALUS), 0, 1) * dt;
                // Quand il n'en reste que quelques secondes derrière le trou, les grains s'y coincent et repartent : il coule par à-coups. Rien ne se perd, la fin est retardée (durées estimées).
                double reste = 0; for (size_t i = h.tete; i < h.file.size() && reste < q / dt * 4; ++i) reste += o.paquets[h.file[i].second].kg;
                if (reste < q / dt * 4 && h.tete < h.file.size()) {
                    uint32_t x = (h.rang * 7919u + uint32_t(t / .22)) * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
                    if (float(x >> 8) / (1 << 24) > .35 + .6 * reste / (q / dt * 4)) { h.filet = -1; coule = true; continue; }
                }
                for (; q > 0 && h.tete < h.file.size(); ) { if (h.tete == h.rangee) ranger(h); auto& a = o.paquets[h.file[h.tete].second]; float x = std::min(a.kg, float(q)); a.kg -= x; q -= x; o.parti[a.g] += x; h.vol += double(x) / TABLE[SABLE].densite; if (a.kg <= 0) ++h.tete; else break; }
                if (h.vol > 0 && enVol < GOUTTES_EN_VOL && (h.fente <= 0 || (pas + h.rang) % CADENCE == 0)) { V3 v = n * vite + vi; h.filet = lancer(placer(ps, h.p) + n * .006f, v, float(h.vol), h.r, SABLE, h.filet, false, true, 1 << 30); if (h.fente > 0) gs.back().cadence = CADENCE; h.vol = 0; }
                if (!h.coule()) h.filet = -1;
                coule |= h.tete < h.file.size() || (h.vol > 0 && h.fente <= 0);  // ce qu'une fente garde pour sa prochaine goutte est déjà sorti
            }
            for (auto& [g, kg] : o.parti) if (kg > .005 || (kg > 0 && !coule)) { monde.alleger(g, float(kg)); kg = 0; }
            if (o.ouvert && relire) { affaisser(o, !coule); if (!coule || rang % 24 == 0) creuser(o); }
        }
        if (pas % 12 == 0 && std::any_of(tas.begin(), tas.end(), [](auto& a) { return a.neuf; })) fondre();
    }
    std::vector<std::pair<int, float>> lots;
    float gardeTorche = 0;
    void torche(V3 p, V3 v, float kg, int l, Trouee& h) { gardeTorche += kg; if (gardeTorche < 6e-5f && un() > .1f) return; bouffee(p, v * .5f + V3{0, .4f, 0}, borne(1.6f * h.r + .012f, .015f, .08f), 1000, gardeTorche, l); gardeTorche = 0; }
    void nuage(V3 q, float kg, int l) { ouvrirSol(q); int x, y; if (caseDe(q, x, y)) { size_t k = size_t(y) * N + x; vap[k] += kg / (D * D) * .5f; vap[k + 1] += kg / (D * D) * .25f; vap[k + N] += kg / (D * D) * .25f; if (h[k] <= 0) liq[k] = uint8_t(l); etendre(x, y); } }

#include "Solides.inc"

    void eclat(V3 p, V3 v, float tau, float r, float chaud, float duree, int sorte) {
        if (es.size() > 6000) return;
        float g = f.g_; double d = duree;
        // Fin au sol : la chute freinée se cherche par pas courts.
        auto ouE = [&](double s) { float k = tau * (1 - std::exp(-float(s) / tau)); return p[1] + (v[1] + g * tau * (sorte || chaud < 1300 ? 1 : .6f)) * k - g * tau * (sorte || chaud < 1300 ? 1 : .6f) * float(s); };
        for (double s = .01; s < duree; s += .01) if (ouE(s) < r) { d = s; break; }
        es.push_back({t, t + (sorte ? std::max(d, .01) + 6 : d), p, v, tau, r, chaud, float(d), uint8_t(sorte), 0});
    }
    static V3 lieuE(const Eclat_& e, float g, double t) {
        float s = std::min(float(t - e.t0), e.dur), k = e.tau * (1 - std::exp(-s / e.tau)), G = g * e.tau * (e.sorte || e.chaud < 1300 ? 1 : .6f);
        return {e.p[0] + e.v[0] * k, std::max(e.r * .5f, e.p[1] + (e.v[1] + G) * k - G * s), e.p[2] + e.v[2] * k};
    }

    // MARK: un pas
    void avancer() {
        const float dt = float(PAS); ++pas; t += PAS;
        for (auto& a : eclatements) if (a.t <= t && a.t > 0) { a.t = -1; auto& o = res[a.res]; if (!o.eclate) { V3 c = placer(o.pose, o.f.centre); monde.eclater(o.ex, c, a.e, false); } }
        std::erase_if(eclatements, [](auto& a) { return a.t < 0; });
        for (auto& a : tenues) if (a.fin > t) {
            allumerSol(a.p, .05f, true, dt); allumerSol({a.p[0], .03f, a.p[2]}, .03f, a.p[1] < .15f, dt);
            if (pas % 5 == 0) bouffee(a.p, {0, .35f, 0}, .008f, 1100, 1.1e-6f * 5, 2);  // la flamme d'un briquet, 50 à 100 W
        }
        std::erase_if(tenues, [&](auto& a) { return a.fin <= t; });
        if (!meches.vide()) devantLesMeches();
        gouttes(); reservoirs(dt); grenier(dt); couler(dt);
        if (!meches.vide()) { autour.t = t; autour.g = f.g_; meches.avancer(dt, autour); }
        if (pas % 3 == 0) bruler(dt * 3);
        if (pas % 6 == 0) vapeursAuSol(dt * 6);
        flammesDuSol(dt); if (!tuyaux.empty()) tirer(); gaz(dt);
        if (pas % 2 == 0) lampesDuFeu();
        { const auto a = std::chrono::steady_clock::now(); if (tour >= tours) { tour = 0; tours = brulis.parts(); } const int part = tour++; solides(dt * tours, part, tours); const double m = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); cout.solides += m; if (m > cout.pireSolides) { cout.pireSolides = m; cout.part = part; cout.parts = tours; } }
        coucher(dt);
        // Une bouffée brûlante rase le sol : elle allume ce qui peut l'être.
        if (pas % 4 == 0 && pose) for (auto& b : bs) if (theta(b) > 500 && b.p[1] < .3f && b.genre != 2) allumerSol({b.p[0], std::min(b.p[1], .1f), b.p[2]}, rayon(b) * .7f, true, dt * 4);
        bool vif = false; for (auto& b : bs) vif |= b.alpha > .19f && b.carb0 > 0 && b.age < .7f;  // une explosion change trop vite pour une image sur deux
        if (pas % 2 == 0 || vif) enregistrer();
    }
    // La flamme est la peau de ce qui reste à brûler : elle se referme sur sa poche et finit en pointe. Dans une explosion tout brûle à la fois.
    static float coeur(const B& b) { return b.alpha > .21f || b.carb0 <= 0 ? 1 : std::max(.25f, std::cbrt(b.carb / b.carb0)); }
    static uint16_t serrer(float x, float max) { return uint16_t(borne(std::sqrt(std::max(0.f, x) / max), 0, 1) * 65535); }
    static float rendre(uint16_t x, float max) { return carre(x / 65535.f) * max; }
    void enregistrer() {
        Image im; im.t = t;
        for (auto& b : bs) { float V = volume(b); BV v; std::memcpy(v.p, b.p.data(), 12); std::memcpy(v.v, b.v.data(), 12); v.r = serrer(rayon(b), 20); v.feu = serrer(b.brule / V, 4e8f); v.chaud = serrer(T0 + theta(b), 3000); v.suie = serrer(b.conduit >= 0 ? 0 : b.suie / V, 2); v.pous = serrer(b.pous / V, 20); v.age = serrer(b.age, 20); v.coeur = serrer(coeur(b), 1); v.id = b.id; v.souffle = b.alpha >= .15f; v.genre = b.genre; v.tuyau = b.conduit != -1; im.b.push_back(v); }
        im.l = lampes; for (auto& o : feux) im.f.push_back(o.f);
        if (!im.b.empty() || !im.l.empty() || !im.f.empty() || (!images.empty() && (!images.back().b.empty() || !images.back().l.empty() || !images.back().f.empty()))) images.push_back(std::move(im));
        if (pas % 12 == 0 && pose && neuf && x1 > x0) {
            Flaque k; k.coin = coin; k.t = t; k.x0 = x0; k.y0 = y0; k.l = x1 - x0; k.h = y1 - y0; k.cases.resize(size_t(k.l) * k.h * 4); neuf = false; size_t i = 0;
            for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { size_t q = size_t(y) * N + x; k.cases[i++] = uint8_t(borne((h[q] + eau[q]) * 40000 + (h[q] > 0 ? .99f : 0), 0, 255)); k.cases[i++] = uint8_t(feu[q] * 255); k.cases[i++] = uint8_t(roux[q] * 255); k.cases[i++] = liq[q]; }
            cartes.push_back(std::move(k));
        }
        if (pas % 24 == 0) {
            Noir n; n.t = t; bool un = false; for (auto& g : grains) { float c = g.type >= 0 ? g.noir : .9f * g.S; n.v.push_back(uint8_t(c * 255)); n.r.push_back(uint8_t(borne(g.rouge, 0, 1) * 255)); un |= c > 0; }
            if (un) noirs.push_back(std::move(n));
        }
        auto elaguer = [&](auto& l, size_t marge) { size_t k = 0; while (k + 1 < l.size() && l[k + 1].t < t - GARDE) ++k; if (k > marge) l.erase(l.begin(), l.begin() + k); };
        elaguer(images, 200); elaguer(cartes, 20); elaguer(noirs, 10); if (pas % 120 == 0) brulis.oublierAvant(t - GARDE);
        size_t k = 0; while (k < es.size() && es[k].t1 < t - GARDE) ++k; if (k > 500) es.erase(es.begin(), es.begin() + k);
    }
};

// MARK: l'extérieur
Feu::Feu(Solide& m) : in_(std::make_unique<Interne>(*this, m)) {}
Feu::~Feu() = default;
void Feu::vider() { Solide& m = in_->monde; in_ = std::make_unique<Interne>(*this, m); }
void Feu::matiere(int g, const Grain& x, const Matiere& m, const std::vector<V3>* coque, float ech, bool tient) {
    auto& l = in_->grains; if (int(l.size()) <= g) l.resize(g + 1);
    using I = Interne; I::Grain_ n{}; n.ex = x.exemplaire; n.parent = x.parent; n.type = x.parent >= 0 ? l[x.parent].type : tient ? I::nomme(m) : I::combustible(m); n.masse0 = std::max(x.masse, 1e-6f); n.reste = 1; n.p = x.centre; n.lambeau = x.parent >= 0 ? l[x.parent].lambeau : !tient && !x.molle;
    const float cube = std::cbrt(std::max(x.volume, 1e-9f)); n.demi = {.5f * cube, .5f * cube, .5f * cube}; n.rond = m.gaz > 0;
    if (coque && coque->size() > 3) I::mesurer(n, *coque, ech);
    if (x.parent >= 0) {  // une moitié tranchée : la boîte de son parent, raccourcie, et ce qui lui était déjà arrivé
        auto& p = l[x.parent]; n.S = p.S; n.reste = p.reste; n.feu = p.feu; n.noir = p.noir; n.rouge = p.rouge; n.pris = p.pris; n.etendue = p.etendue; n.eau = p.eau * .5f; n.rond = false; if (!coque) { n.demi = p.demi; n.mince = p.mince; for (int k = 0; k < 3; ++k) n.axes[k] = p.axes[k]; }
        int k = 0; if (!coque) for (int q = 1; q < 3; ++q) if (n.demi[q] > n.demi[k]) k = q; if (!coque) n.demi[k] *= std::min(1.f, x.masse / std::max(p.masse0, 1e-9f)); n.masse0 = std::max(1e-6f, x.masse); for (int q = 0; q < 3; ++q) n.prise[q] = borne(p.prise[q], -n.demi[q], n.demi[q]);
    }
    // Sa peau : une feuille a deux faces, dont sa masse dit l'étendue ; un bloc, celle de sa boîte, moins ce qui lui manque.
    auto& d = n.demi; const float boite = 8 * (d[0] * d[1] + d[1] * d[2] + d[2] * d[0]), plein = std::min(1.f, x.volume / std::max(8 * d[0] * d[1] * d[2], 1e-12f)), e = m.epaisseur > 0 ? m.epaisseur : n.type >= 0 ? I::COMBUSTIBLES[n.type].mince : 0;
    n.surface = std::max(1e-6f, n.type == I::FEUILLAGE ? 2 * x.masse / I::FEUILLE : e > 0 ? 2 * x.masse / (m.densite * e) : boite * std::sqrt(plein));
    n.peau = std::min(n.surface, std::max(1e-6f, boite));  // une toile froissée ou bourrée : l'eau ne sèche que par son enveloppe, pas par chacun de ses plis
    l[g] = n;
    {   Brulis::Matiere b; b.sorte = n.type; if (n.type >= 0) { auto& C = I::COMBUSTIBLES[n.type]; auto& L = TABLE[C.rang]; b = {n.type, C.krc, C.allume, C.propre, C.cendre, C.front, C.braise, L.regression, L.combustion, C.capacite > 0 ? C.capacite : L.capacite, noirceur(L.suie)};
            if (n.type == 0 && m.densite > 850) b.krc *= 1.6f * carre(m.densite / 480), b.cendre = .5f, b.regression /= 2.4f, b.front /= 2.4f, b.propre *= .6f, b.braise = 4;
            if (b.cendre > .45f) b.combustion *= .7f; }  // bois vert, gorgé d'eau : elle conduit, pèse, et boit la chaleur (KRC selon la masse, 1,6 pour sa chaleur massique ; estimation). Chaque kilo sec en traîne un d'eau à bouillir : 1,8 + 2,6 MJ/kg à fournir au lieu de 1,8, il se consume 2,4 fois moins vite, sa flamme lui rend moins et son rouge ne tient pas ; la vapeur emporte 3,8 des 13 MJ/kg de la flamme, feuilles comprises
        else b.capacite = m.metal > .3f || I::peinte(m) ? 480 : 900;
        if (n.type < 0 && I::peinte(m)) b.sorte = 4;  // sa peinture cloque et flambe, la tôle dessous reste
        b.etoffe = n.type == 1 && n.lambeau;
        Brulis::Corps c; c.centre = n.p; for (int k = 0; k < 3; ++k) c.axes[k] = n.axes[k]; c.demi = n.demi; if (coque) for (auto& q : *coque) c.coque.push_back(q * ech); c.masse = n.masse0 / std::max(.3f, x.parent >= 0 ? n.reste : 1.f); c.surface = n.type == I::FEUILLAGE ? n.surface : n.peau; c.rond = n.rond;
        in_->brulis.declarer(g, b, c, x.parent, x.coupe.n, x.coupe.d, x.coupe.cote); }
    if (x.parent >= 0) for (auto& o : in_->sacs) if (o.ex == x.exemplaire) {  // un morceau tranché : sa toile, son sable et ses trous vont à la moitié la plus proche
        for (auto* q : {&o.toile, &o.contenu}) if (std::find(q->begin(), q->end(), x.parent) != q->end()) { q->push_back(g); o.neuf = true; }
        auto suivre = [&](int& a, V3 p) { if (a >= 0 && (a == x.parent || (l[a].parent == x.parent && norme(p - x.centre) < norme(p - l[a].p)))) a = g; };
        if (auto i = o.parti.find(x.parent); i != o.parti.end()) { o.parti[g] += i->second; o.parti.erase(x.parent); }
        for (auto& a : o.paquets) if (a.g >= 0 && (a.g == x.parent || l[a.g].parent == x.parent) && (x.coupe.cote > 0) == (dot(a.p, x.coupe.n) > x.coupe.d)) a.g = g;
        for (auto& h : o.fuites) suivre(h.g, h.p);
    }
}
void Feu::reservoir(int ex, const std::vector<Grain>& tous, const Reservoir& r, float e) {
    if (r.contenu >= 0) {
        Interne::Sac s{ex, {}, {}, {}, {}, {}}; for (size_t i = 0; i < tous.size(); ++i) if (tous[i].exemplaire == ex) { if (tous[i].piece == r.contenu) s.contenu.push_back(int(i)); else if (std::find(r.toile.begin(), r.toile.end(), tous[i].piece) != r.toile.end()) s.toile.push_back(int(i)); }
        if (!s.contenu.empty()) in_->sacs.push_back(std::move(s)); return;
    }
    Interne::Res o{}; o.ex = ex; o.liq = rangLiquide(r.liquide); o.f = r; for (int i = 0; i < 3; ++i) { o.f.centre[i] *= e; o.f.demi[i] *= e; }
    for (size_t i = 0; i < tous.size(); ++i) if (tous[i].exemplaire == ex) {  // la paroi : ce qui borde le creux
        V3 q = tous[i].centre - o.f.centre; bool pres = true; for (int k = 0; k < 3; ++k) pres &= std::fabs(q[k]) < o.f.demi[k] + (r.eclatement > 0 ? .02f : .004f) * e;
        if (!pres || tous[i].piece == r.meche || (r.eclatement <= 0 && in_->dansCoque(o.f, q * (1 / .85f) + o.f.centre))) continue;  // d'une petite cuve, la peau seule
        o.coque.push_back(int(i)); o.masseCoque += tous[i].masse; auto& g = in_->grains[i]; g.coque = true; g.surface = g.peau = std::max(1e-4f, tous[i].volume / o.f.paroi);
    }
    if (o.coque.empty()) return;
    o.la = int(o.coque.size()); o.parti.assign(o.coque.size(), 0);
    auto h = [](int i, int b) { float f = 1, r = 0; while (i) { f /= b; r += f * (i % b); i /= b; } return r; };
    for (int i = 1; o.pts.size() < 700 && i < 4000; ++i) { V3 q{o.f.centre[0] + o.f.demi[0] * (2 * h(i, 2) - 1), o.f.centre[1] + o.f.demi[1] * (2 * h(i, 3) - 1), o.f.centre[2] + o.f.demi[2] * (2 * h(i, 5) - 1)}; if (in_->dansCoque(o.f, q)) o.pts.push_back(q); }
    o.plein = 8 * o.f.demi[0] * o.f.demi[1] * o.f.demi[2] * (r.cylindre ? PI / 4 : 1); o.vol = o.plein * std::min(.985f, r.part);
    // Fermé depuis longtemps : la vapeur y est à l'équilibre, et la pression est celle d'un bidon qu'on a laissé respirer.
    auto& L = TABLE[o.liq]; double V = in_->gazVol(o), pv = o.vol > 0 ? L.pressionVapeur(T0) : 0; o.nv = pv * V / (R * T0); o.na = (P0 - pv) * V / (R * T0);
    Pose ps; V3 c, v; int co; if (in_->monde.grain(o.coque[0], ps, c, v, co)) o.pose = ps;
    in_->niveler(o); o.pese = float(o.vol) * L.densite; o.fondPese = o.fond; in_->res.push_back(o); in_->monde.peser(ex, o.pese, o.fond);
}
void Feu::conduit(int ex, const std::vector<Grain>& tous, const Actif& a, const Conduit& c, float e) { in_->conduit(ex, tous, a, c, e); }
void Feu::meche(int ex, int premier, const Actif& a, const Foyer& f, float e) { in_->meches.ajouter(ex, premier, a, f, e, in_->monde); if (f.allume) in_->eveil = true; }
bool Feu::regler(int ex, float r) { bool b = in_->meches.regler(ex, r, std::max(in_->t, in_->tete)); in_->eveil |= b; return b; }
const Meches& Feu::meches() const { return in_->meches; }
void Feu::verser(V3 p, V3 v, float kg, const char* l) { in_->eveil = true; int k = rangLiquide(l); float vol = kg / TABLE[k].densite; in_->lancer(p, v, vol, std::cbrt(vol * .24f), k, -1, false, false, 1 << 30); }
void Feu::etincelle(V3 p) { in_->eveil = true;
    in_->allumerSol(p, .04f, false, 0);
    for (auto& o : in_->res) if (!o.eclate && in_->dansCoque(o.f, deplacer(o.pose, p)) && dot(p, o.s) > o.niveau) o.feuDedans = 0;
}
void Feu::flamme(V3 p, double d, int grain) { in_->eveil = true; int quoi = grain; if (V3 q; in_->meches.viser(p, q, &quoi)) p = q; in_->flammes(p, d > 0 ? d : 2); in_->tenues.back().quoi = quoi; if (grain >= 0) in_->tenues.back().dans = grain, in_->tenues.back().vise = p; if (d <= 0) in_->tenues.back().jusque = in_->t + BRIQUET; }
const Feu::Refus& Feu::refus() const { return in_->refus; }
int Feu::briquets() const { int n = 0; for (auto& a : in_->tenues) n += a.jusque > 0 && a.fin > in_->t; return n; }
float Feu::corde(int ex, V3 o, V3 d, float a, float b, float& rho) const {
    for (auto& r : in_->res) if (r.ex == ex && !r.eclate && r.vol > 0) {
        rho = TABLE[r.liq].densite; int n = 0; const int N = 40;
        for (int i = 0; i < N; ++i) { V3 q = o + d * (a + (b - a) * (i + .5f) / N); n += dot(q, r.s) < r.niveau && in_->dansCoque(r.f, deplacer(r.pose, q)); }
        return (b - a) * n / N;
    }
    return 0;
}
void Feu::percer(int ex, V3 p, float r) { in_->eveil = true; for (auto& o : in_->res) if (o.ex == ex && !o.eclate && o.trous.size() < 24) {
    V3 e = p - o.f.centre; bool pres = true; for (int k = 0; k < 3; ++k) pres &= std::fabs(e[k]) < o.f.demi[k] + .015f; if (!pres) return;
    for (auto& h : o.trous) if (norme(h.p - p) < h.r) { h.r = std::sqrt(h.r * h.r + r * r); return; }
    o.trous.push_back({p, r}); } }
void Feu::trouer(int g, V3 a, V3 b, float r) {
    for (auto& o : in_->sacs) if (std::find(o.toile.begin(), o.toile.end(), g) != o.toile.end()) {
        if (o.paquets.empty()) in_->semer(o);
        // Le bout le plus loin du sable est dehors ; le trou regarde à l'opposé du sable qui l'entoure.
        Pose ps, pc; V3 ce, vi; int co; if (!in_->monde.grain(g, ps, ce, vi, co)) return; float da = 1e9f, db = 1e9f; std::vector<V3> l;
        std::map<int, Pose> poses; for (int k : o.contenu) if (in_->monde.grain(k, pc, ce, vi, co)) poses[k] = pc;
        for (auto& q : o.paquets) if (auto i = poses.find(q.g); i != poses.end()) { l.push_back(deplacer(ps, placer(i->second, q.p))); da = std::min(da, norme(l.back() - a)); db = std::min(db, norme(l.back() - b)); }
        V3 p = da > db ? a : b, n{}; const float pres = std::max(da, db) + .03f; if (l.empty() || pres > .08f) return;
        for (auto& q : l) if (V3 d = p - q; norme(d) < pres) n += unite(d); if (norme(n) < 1e-4f) return;
        for (auto& h : o.fuites) if (h.g == g && norme(h.p - p) < h.r) { h.r = Interne::reunis(h.r, r, norme(h.p - p)); o.neuf = true; in_->eveil = true; return; }
        Interne::Fuite h{g, p, unite(n), r, {}}; h.vue = ps; h.rang = uint32_t(o.fuites.size() + 61 * o.ex); o.fuites.push_back(std::move(h)); o.neuf = true; in_->eveil = true; return;
    }
}
void Feu::denuder(const std::vector<int>& otes) {
    constexpr int TOURS = 24, ETAGES = 6; constexpr float ETAGE = .03f; auto& k = *in_;
    for (auto& o : k.sacs) {
        std::vector<V3> otee, garde; Pose ps; V3 ce, vi; int co;
        for (int g : o.toile) if (std::find(otes.begin(), otes.end(), g) != otes.end()) k.monde.semer(g, .012f, otee); else if (k.monde.grain(g, ps, ce, vi, co)) k.monde.semer(g, .012f, garde);
        if (otee.empty()) continue;
        if (o.paquets.empty()) k.semer(o);
        std::map<int, Pose> poses; for (int g : o.contenu) if (k.monde.grain(g, ps, ce, vi, co)) poses[g] = ps;
        std::vector<std::pair<V3, const Interne::Paquet*>> l; V3 c{}; float bas = 1e9f;
        for (auto& a : o.paquets) if (auto i = poses.find(a.g); a.kg > 0 && i != poses.end()) { l.push_back({placer(i->second, a.p), &a}); c += l.back().first; bas = std::min(bas, l.back().first[1]); }
        if (l.empty()) continue; c = c * (1.f / l.size());
        // Tout autour, le bord le plus bas que plus rien ne couvre : le sable tient au-dessus de lui dans sa pente, pas plus haut.
        struct Bord { float loin = -1; const std::pair<V3, const Interne::Paquet*>* q = nullptr; } bords[TOURS][ETAGES];
        for (auto& q : l) { const float x = q.first[0] - c[0], z = q.first[2] - c[2], r = std::hypot(x, z); auto& b = bords[std::min(TOURS - 1, int((std::atan2(z, x) / (2 * PI) + .5f) * TOURS))][std::min(ETAGES - 1, int((q.first[1] - bas) / ETAGE))]; if (r > b.loin) b = {r, &q}; }
        auto pres = [](const std::vector<V3>& l, V3 p) { float d = 1e9f; for (auto& q : l) d = std::min(d, norme(q - p)); return d; };
        for (auto& tour : bords) for (auto& b : tour) if (b.q && (garde.empty() || pres(otee, b.q->second->p) < pres(garde, b.q->second->p))) {
            const V3 n = unite(V3{b.q->first[0] - c[0], 0, b.q->first[2] - c[2]}); V3 p = b.q->first + n * .006f; p[1] = std::min(p[1], bas + ETAGE * float(&b - tour) + .006f); k.sortir(p, n); const Pose& ici = poses[b.q->second->g];
            Interne::Fuite h{b.q->second->g, deplacer(ici, p), deplacer(ici, ici.p + n), ETAGE, {}}; h.vue = ici; h.fente = std::max(.01f, 2 * PI * b.loin / TOURS); h.rang = uint32_t(o.fuites.size() + 61 * o.ex); o.fuites.push_back(std::move(h)); o.ouvert = o.neuf = k.eveil = true; break;
        }
    }
}
void Feu::fendre(int g, V3 oeil, V3 d0, V3 b0, float t0, float t1, float loin, float large) {
    constexpr int TOURS = 24; auto& k = *in_; const V3 n = unite(croix(d0, b0));
    for (auto& o : k.sacs) if (std::find(o.toile.begin(), o.toile.end(), g) != o.toile.end()) {
        if (o.paquets.empty()) k.semer(o);
        Pose ps; V3 ce, vi; int co; std::map<int, Pose> poses; for (int i : o.contenu) if (k.monde.grain(i, ps, ce, vi, co)) poses[i] = ps;
        // Le tour de la coupe : le sable le plus au bord dans le plan de la lame, là où elle est passée.
        std::vector<V3> l; V3 c{}; for (auto& a : o.paquets) if (auto i = poses.find(a.g); a.kg > 0 && i != poses.end()) if (V3 p = placer(i->second, a.p); std::fabs(dot(p - oeil, n)) < .012f) { l.push_back(p); c += p; }
        if (l.empty()) return; c = c * (1.f / l.size());
        std::pair<float, V3> bords[TOURS]; for (auto& b : bords) b.first = -1;
        for (auto& p : l) { const float x = dot(p - c, d0), y = dot(p - c, b0), r = std::hypot(x, y); auto& b = bords[std::min(TOURS - 1, int((std::atan2(y, x) / (2 * PI) + .5f) * TOURS))]; if (r > b.first) b = {r, p}; }
        struct Pan { int g; V3 c; Pose ps; }; std::vector<Pan> pans; for (int i : o.toile) if (k.monde.grain(i, ps, ce, vi, co)) pans.push_back({i, ce, ps}); if (pans.empty()) return;
        for (auto& [r, q] : bords) if (r > .01f) {
            const V3 e = q - oeil; const float t = std::atan2(dot(e, b0), dot(e, d0)); if (t < t0 || t > t1 || norme(e) > loin + .02f) continue;
            const V3 w = q - c, dehors = unite(w - n * dot(w, n)); V3 p = q - n * dot(q - oeil, n) + dehors * .006f; k.sortir(p, dehors);
            if (std::any_of(o.fuites.begin(), o.fuites.end(), [&](auto& h) { return h.jumelle >= 0 && k.monde.grain(h.g, ps, ce, vi, co) && norme(placer(ps, h.p) - p) < .012f; })) continue;  // le dessus et le dessous se partagent le tour
            for (int s : {-1, 1}) {
                const Pan* mieux = nullptr; float pres = 1e9f; for (auto& a : pans) { float x = norme(a.c - p) + (dot(a.c - oeil, n) * s < 0 ? 10 : 0); if (x < pres) { pres = x; mieux = &a; } }
                Interne::Fuite h{mieux->g, deplacer(mieux->ps, p), deplacer(mieux->ps, mieux->ps.p + dehors), .5f * large, {}}; h.vue = mieux->ps; h.fente = 2 * PI * r / TOURS; h.lame = h.r; h.cote = deplacer(mieux->ps, mieux->ps.p + n * float(s));
                h.rang = uint32_t(o.fuites.size() + 61 * o.ex); h.jumelle = int(o.fuites.size()) - s; o.fuites.push_back(std::move(h));
            }
            o.ouvert = o.neuf = k.eveil = true;
        }
        return;
    }
}
void Feu::rabote(int avant, int parti, int reste) {
    for (auto& o : in_->sacs) if (o.tailles.erase(avant)) {
        if (parti < 0) return;
        std::erase(o.contenu, parti); o.neuf = true;
        for (auto& a : o.paquets) if (a.g == avant || a.g == parti) a.g = reste;
        if (auto i = o.parti.find(parti); i != o.parti.end()) { if (reste >= 0) o.parti[reste] += i->second; o.parti.erase(parti); }
        for (auto& h : o.fuites) if (h.g == avant || h.g == parti) {  // un bord nu tient au sable le plus proche qui reste
            h.g = reste; float pres = 1e9f; if (reste < 0) for (auto& a : o.paquets) if (a.g >= 0) if (float d = norme(a.p - h.p); d < pres) { pres = d; h.g = a.g; }
        }
        return;
    }
}
double Feu::sableAuSol() const { double s = 0; for (auto& a : in_->tas) s += a.kg; return s; }
double Feu::sableEnVol() const { double s = 0; for (auto& o : in_->gs) if (o.liq == SABLE) s += o.vol; for (auto& o : in_->sacs) for (auto& h : o.fuites) s += h.vol; return s * TABLE[SABLE].densite; }
int Feu::enVol() const { return in_->enVol; }
void Feu::impact(V3 p, V3 d, const Matiere& m, const Projectile& b) {
    auto& k = *in_; in_->eveil = true; bool metal = m.metal > .5f || m.id == "acier"; float v = b.vitesse;
    // Plomb et cuivre ne jettent presque rien ; l'acier frappé vite arrache quelques grains brûlants, trop petits et trop brefs pour allumer.
    int n = metal ? int(borne((v - 250) * .05f, 0, 34)) : 0; if (b.incendiaire) n += 40;
    for (int i = 0; i < n; ++i) { V3 u = k.boule(); k.eclat(p - d * .004f, (unite(u) - d * (.9f + .5f * dot(u, u))) * (3 + 16 * k.un()), .22f, .00035f, b.incendiaire ? 2300.f : 1350.f + 350 * k.un(), .06f + .3f * k.un() * k.un(), 0); }
    if (b.incendiaire) { k.allumerSol(p, .1f, false, 0); k.tenues.push_back({p, k.t + .25}); for (auto& o : k.res) if (!o.eclate && !o.ote && k.dansCoque(o.f, deplacer(o.pose, p + d * .03f)) && dot(p, o.s) > o.niveau) o.feuDedans = 0; }
}
void Feu::coupBelier(int ex, V3 p, float e) { in_->eveil = true;
    for (size_t i = 0; i < in_->res.size(); ++i) { auto& o = in_->res[i]; if (o.ex != ex || o.eclate || o.ote) continue;
        // Peu de vide au-dessus : le liquide chassé n'a que la paroi à pousser. Part transmise estimée, 2 à 10 % (essais de coup de bélier sur réservoirs d'avion).
        float vide = float(in_->gazVol(o) / o.plein); in_->monde.eclater(ex, p, e * (.02f + .08f * borne(1 - vide * 2.5f, 0, 1)), false); }
}
void Feu::souffler_(V3 p, float e, int dedans) { if (e < 50) return; Souffle s = souffle(p, in_->tete, e); s.dedans = dedans; in_->souffles.push_back(s); in_->souffleVu.push_back(in_->tete); }
void Feu::fumer(V3 p, V3 v, float r, float kg) { auto& k = *in_; k.eveil = true; k.bouffee(p, v + k.boule() * (.15f * norme(v)), r, T0 + 150, 0, 0, 0, kg, .09f); }
void Feu::exploser(V3 p, float e, int dedans) {
    auto& k = *in_; in_->eveil = true; float W = e / TNT; souffler_(p, e, dedans); k.charge = {p, e, k.t}; ++k.lot;
    if (e < 20) return;
    // La boule de gaz porte la moitié de l'énergie en chaleur.
    // Suie : 1,7 % du carbone du TNT une fois la boule éteinte (essais BangBox de l'armée américaine), et il est fait de 37 % de carbone. Au départ, 14 % (estimation) : c'est elle qui luit.
    const float th = 1900, SUIE = .017f * .37f; float m = .5f * e / (CP * th), V = m / RHO0 * (T0 + th) / T0, B = std::cbrt(V * .75f / PI); int n = int(borne(10 + 7 * std::log10(e), 12, 56));
    for (int i = 0; i < n; ++i) { V3 d = k.boule(); V3 q = p + d * (.6f * B); q[1] = std::max(q[1], .1f * B); k.bouffee(q, unite(d) * (24 * std::sqrt(B) * (.35f + .65f * k.un())), B / std::cbrt(float(n)) * 1.1f, T0 + th, .10f * W / n * Interne::inegal(i), 0, .14f * W / n, 0, .22f, .6f); k.bs.back().reste = SUIE * W / n; }
    if (p[1] < 2.5f * B + .05f) {  // près du sol : terre ou poussière
        float pous = (f_sol() ? .20f : .08f) * W;  // poussière fine : 0,20 kg par kg de TNT sur terre nue (essais de Tooele), moins sur un sol dur (estimation)
        int np = int(borne(n * .7f, 8, 40));
        for (int i = 0; i < np; ++i) { float a = 2 * PI * k.un(), c = .3f + .7f * k.un(); V3 d{std::cos(a) * c, .25f + .9f * k.un(), std::sin(a) * c}; k.bouffee({p[0] + d[0] * B * .4f, .15f * B, p[2] + d[2] * B * .4f}, d * (12 * std::sqrt(B)), B * .22f, T0 + 25, 0, 0, 0, pous / np, .22f, 0); }
        if (herbe_) { int ne = int(borne(12 + 90 * std::cbrt(W), 6, 90)); for (int i = 0; i < ne; ++i) { float a = 2 * PI * k.un(), c = k.un(); k.eclat({p[0] + std::cos(a) * B * .3f * c, .01f, p[2] + std::sin(a) * B * .3f * c}, V3{std::cos(a) * c, .8f + .8f * k.un(), std::sin(a) * c} * (3 + 14 * std::sqrt(B) * k.un()), .9f, borne(.10f * B * k.un() * k.un(), .0015f, .018f), T0, 4, 1); }
            k.ouvrirSol(p); int x, y; if (k.caseDe(p, x, y)) { int q = std::max(1, int(.6f * B / Interne::D)); for (int j = -q; j <= q; ++j) for (int i = -q; i <= q; ++i) if (i * i + j * j <= q * q + 1 && x + i > 1 && y + j > 1 && x + i < Interne::N - 2 && y + j < Interne::N - 2) { auto& z = k.c(k.roux, x + i, y + j); z = std::max(z, 1.f - .7f * (i * i + j * j) / float(q * q + 1)); k.etendre(x + i, y + j); } k.neuf = true; } }
    }
    for (int i = 0; i < std::min(60, 8 + int(20 * std::cbrt(W * 100))); ++i) k.eclat(p, unite(k.boule()) * (12 + 45 * k.un()) , .12f, .0006f, 1500 + 500 * k.un(), .1f + .5f * k.un(), 0);
    k.allumerSol({p[0], .02f, p[2]}, B, true, .05f);
    if (herbe_ == false) return;
}
bool Feu::avancer(double tete) {
    auto& k = *in_; k.tete = tete; k.avant = k.t;
    if (!k.eveil) {  // un réservoir qu'on bouge, qu'on perce ou qu'on casse réveille tout
        Pose p; V3 c, v; int co; ++k.pas;
        if (k.pas % 4 == 0) for (auto& o : k.res) if (!o.eclate) {
            int n = 0; for (size_t i = 1; i < o.coque.size(); ++i) n += k.monde.grain(o.coque[i], p, c, v, co);  // un pan effacé ou rappelé le réveille aussi
            const bool la = k.monde.grain(o.coque[0], p, c, v, co); if (n + la != o.la || (la && (norme(p.p - o.pose.p) > 1e-4f || std::fabs(p.q[0] * o.pose.q[0] + p.q[1] * o.pose.q[1] + p.q[2] * o.pose.q[2] + p.q[3] * o.pose.q[3]) < .99999f))) k.eveil = true;
        }
        if (k.pas % 4 == 0) for (auto& o : k.sacs) for (auto& h : o.fuites) if (k.monde.grain(h.g, p, c, v, co) && (norme(p.p - h.vue.p) > 1e-3f || std::fabs(p.q[0] * h.vue.q[0] + p.q[1] * h.vue.q[1] + p.q[2] * h.vue.q[2] + p.q[3] * h.vue.q[3]) < .9999f)) k.eveil = true;
        if (!k.eveil) { k.t = std::max(k.t, tete); return false; }
    }
    while (k.t + PAS <= tete + 1e-9) {
        const auto a = std::chrono::steady_clock::now(); k.avancer(); const double m = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); k.cout.tout += m; k.cout.pire = std::max(k.cout.pire, m); ++k.cout.pas;
        if (k.pas % 12 == 0 && !vivant_()) { k.eveil = false; k.niveau0(); break; }
    }
    k.perdre();
    return true;
}
// L'onde va au pas des objets : à 340 m/s elle ferait 3 m entre deux pas du feu.
bool Feu::souffler(double tete, bool attendre) {
    auto& k = *in_; k.cache = true; if (attendre) return false;
    for (; k.onde < k.souffles.size(); ++k.onde) if (const size_t i = k.onde; k.souffleVu[i] >= 0) { auto o = k.souffles[i]; float donne = 0; if (!k.monde.souffler(o, k.souffleVu[i], tete, donne)) return false; k.souffles[i].donne += donne; k.souffleVu[i] = o.front(tete) > 40 * std::cbrt(o.energie / TNT) + 2 ? -1 : tete; }
    k.onde = 0; k.cache = false; return true;
}
Feu::Cout Feu::cout() { return std::exchange(in_->cout, {}); }
bool Feu::actif() const { return in_->eveil; }
bool Feu::vivant_() const {
    auto& k = *in_; if (!k.bs.empty() || !k.tenues.empty() || k.coule || k.surfFeu > 0 || !k.eclatements.empty() || k.meches.vivantes()) return true;
    for (double v : k.souffleVu) if (v >= 0) return true;
    if (k.enVol > 0) return true;
    for (auto& o : k.sacs) { if (!o.tailles.empty() || (o.ouvert && o.neuf)) return true; for (auto& h : o.fuites) if (h.coule()) return true; }
    for (auto& a : k.tas) if (a.neuf) return true;
    if (!k.es.empty() && k.es.back().t0 + k.es.back().dur > k.t) return true;
    for (auto& o : k.res) if (!o.eclate && !o.ote && (o.feuDedans >= 0 || o.Tl > T0 + 5 || (!o.calme && o.vol > 0))) return true;
    for (auto& o : k.res) if (!o.eclate) for (auto& h : o.trous) if (dot(placer(o.pose, h.p), o.s) < o.niveau && o.vol > 1e-7) return true;
    for (auto& g : k.grains) if (g.feu || g.rouge > .02f) return true;
    if (!k.feux.empty() || k.brulis.vivant()) return true;
    if (k.pose) for (int y = k.y0; y < k.y1; ++y) for (int x = k.x0; x < k.x1; ++x) if (k.vap[size_t(y) * k.N + x] > 1e-3f || (k.h[size_t(y) * k.N + x] > 1e-5f && TABLE[k.liq[size_t(y) * k.N + x]].haut > 0)) return true;  // ça s'évapore encore
    return false;
}
bool Feu::f_sol() const { return herbe_; }
float Feu::fumee(V3 p) const { float s = 0; for (auto& b : in_->bs) { float r = Interne::rayon(b); if (norme(b.p - p) < r) s += b.suie / Interne::volume(b); } return s; }
float Feu::flux(V3 p) const { return in_->flux(p); }
EtatReservoir Feu::etat(int ex) const { for (auto& o : in_->res) if (o.ex == ex) { double n = std::max(1e-12, o.na + o.nv); return {&TABLE[o.liq], o.ote ? 0 : float(o.vol * 1000), o.eclate ? 0 : float(in_->pression(o) - P0), o.Tl, float(o.nv / n), float(o.na / n), !o.trous.empty(), o.eclate}; } return {}; }
V3 Feu::surface(int ex) const { for (auto& o : in_->res) if (o.ex == ex) return o.s; return {0, 1, 0}; }
double Feu::ballottement(int ex) const { return in_->ballottement(ex); }
float Feu::puissance() const { return in_->puissance; }
float Feu::hauteurFlamme() const { return in_->haut; }
float Feu::surfaceFlaque() const { return in_->surfMouille; }
float Feu::surfaceEnFeu() const { return in_->surfFeu; }
float Feu::litresAuSol() const { double s = 0; for (float x : in_->h) s += x; for (float x : in_->eau) s += x; return float(s * Interne::D * Interne::D * 1000); }
float Feu::vapeurs(V3 p) const { int x, y; return in_->caseDe(p, x, y) ? in_->concentration(x, y) : 0; }

// La plus grosse goutte que l'air laisse entière à cette vitesse : nombre de Weber critique, 12.
static float goutteEntiere(const Liquide& L, float v) { return 12 * L.tension / (RHO0 * std::max(v * v, .01f)); }
constexpr float EMBRUN = .004f;  // m : en dessous, un paquet lancé n'est plus des gouttes qu'on distingue mais une brume (estimation)
void Feu::brumes(double t, std::vector<Volute>& l) const {  // dessin ; volume et chute restent ceux du paquet
    auto& k = *in_; auto& gs = k.gs; auto fin = std::upper_bound(gs.begin(), gs.end(), t, [](double a, auto& b) { return a < b.t0; });
    for (auto i = fin; i != gs.begin();) {
        --i; if (i->t0 < t - 6) break; if (i->t1 <= t || i->fil || i->r <= .006f) continue;
        auto& L = TABLE[i->liq]; float v = norme(i->v), d = goutteEntiere(L, v), s = float(t - i->t0); if (d >= EMBRUN) continue;
        uint32_t id = 0x80000000u | uint32_t(&*i - gs.data() + k.gRetires); float h = float((id * 2654435761u) >> 8) / (1 << 24);
        Volute o{}; o.p = Interne::ou(*i, g_, t); o.v = i->v + V3{0, -g_ * s, 0}; o.r = i->r * 1.5f + std::min(.6f, (.09f + .07f * h) * v * s); if (o.p[1] < .5f * o.r) o.p[1] = .5f * o.r;
        float V = 4 / 3.f * PI * o.r * o.r * o.r, M = i->r * i->r * i->r / .24f * L.densite;   // vidange : r = (0,24 v)^1/3
        o.poussiere = M * 1.5f / (L.densite * d) / 150 / V;                                    // ce qu'un nuage de gouttes de cette taille cache, en poussière de même effet
        o.chaud = T0; o.age = s; o.coeur = 1; o.id = id; o.souffle = true; if (i->feu) { o.feu = 6e6f * borne(1 - s / .5f, 0, 1); o.chaud = 1200; o.poussiere *= .3f; }
        l.push_back(o);
    }
}
void Feu::bouffees(double t, std::vector<Volute>& l) const {
    l.clear(); auto& im = in_->images; const auto fin = in_->finVue(), it = std::upper_bound(im.cbegin(), fin, t, [](double a, auto& b) { return a < b.t; });
    brumes(t, l);
    if (it == im.begin()) return; const auto& a = *(it - 1); if (t - a.t > 3 * PAS) return;
    // À la tête du temps il n'y a pas encore d'image suivante : ce qui montait ou baissait continue, au lieu de se figer puis de sauter.
    const Interne::Image* c = it == fin && it - im.begin() > 1 && a.t - (it - 2)->t < 3 * PAS ? &*(it - 2) : nullptr; const float suite = c ? borne(float((t - a.t) / std::max(1e-6, a.t - c->t)), 0, 1) : 0; size_t jc = 0;
    const Interne::Image* b = it != fin ? &*it : nullptr; float k = b ? borne(float((t - a.t) / (b->t - a.t)), 0, 1) : 0; size_t j = 0;
    using I = Interne;
    for (auto& x : a.b) {
        const I::BV* y = nullptr; if (b) { while (j < b->b.size() && b->b[j].id < x.id) ++j; if (j < b->b.size() && b->b[j].id == x.id) y = &b->b[j]; }
        const I::BV* w = nullptr; if (c) { while (jc < c->b.size() && c->b[jc].id < x.id) ++jc; if (jc < c->b.size() && c->b[jc].id == x.id) w = &c->b[jc]; }
        auto m = [&](uint16_t I::BV::* c, float s) { float u = I::rendre(x.*c, s); return y ? u + (I::rendre(y->*c, s) - u) * k : w ? std::max(0.f, u + (u - I::rendre(w->*c, s)) * suite) : u; };
        Volute o; float dt = float(t - a.t); for (int i = 0; i < 3; ++i) { o.p[i] = y ? x.p[i] + (y->p[i] - x.p[i]) * k : x.p[i] + x.v[i] * dt; o.v[i] = x.v[i]; }
        o.r = m(&I::BV::r, 20); o.feu = m(&I::BV::feu, 4e8f); o.chaud = m(&I::BV::chaud, 3000); o.suie = m(&I::BV::suie, 2); o.poussiere = m(&I::BV::pous, 20); o.age = m(&I::BV::age, 20); o.coeur = std::min(1.f, m(&I::BV::coeur, 1)); o.id = x.id; o.souffle = x.souffle; o.sombre = noirceur(TABLE[x.genre].suie); o.solide = x.genre == BOIS || x.genre >= TOILE; o.vapeur = x.genre == EAU && x.suie > 0; o.tuyau = x.tuyau;
        l.push_back(o);
    }
}
void Feu::lampes(double t, std::vector<Lampe>& l) const {
    l.clear(); auto& im = in_->images; auto it = std::upper_bound(im.begin(), im.end(), t, [](double a, auto& b) { return a < b.t; });
    if (it == im.begin() || t - (it - 1)->t > 3 * PAS) return; l = (it - 1)->l;
}
void Feu::filets(double t, std::vector<Filet>& l) const {
    l.clear(); auto& k = *in_; auto& gs = k.gs;
    std::vector<Interne::Butte> buttes;
    for (auto& a : k.tas) {
        auto b = std::upper_bound(a.vus.begin(), a.vus.end(), t, [](double x, auto& v) { return x < v.t; }); if (b == a.vus.begin()) continue;
        auto v = *(b - 1); if (b != a.vus.end()) { float u = float((t - v.t) / (b->t - v.t)); if (b->t - v.t > .15) u = std::max(0.f, float((t - b->t) / .1 + 1)); v.kg += (b->kg - v.kg) * u; v.x += (b->x - v.x) * u; v.z += (b->z - v.z) * u; v.l += (b->l - v.l) * u; }
        const float R = v.l / TALUS; l.push_back({{v.x, 0, v.z}, {v.x, v.l, v.z}, R, R, 0, SABLE, true}); buttes.push_back({v.x, v.z, v.kg, v.l});
        const auto d = b - 1; const bool arrive = b != a.vus.end() ? b->kg > d->kg : d == a.vus.begin() || d->kg > (d - 1)->kg;
        if (arrive && (b != a.vus.end() ? b->t : t) - d->t < .15) l.push_back({{v.x, v.l, v.z}, {v.x, v.l + .06f, v.z}, .05f, .05f, 0, SABLE, false, -1, 0, float(std::fmod(t, 64.0))});  // il en arrive : des grains rebondissent, un peu de poudre se lève
    }
    for (auto& c : Interne::cretes(buttes)) { auto &a = buttes[c.i], &b = buttes[c.j]; Filet f{{a.x, c.a, a.z}, {b.x, c.b, b.z}, std::max(0.f, c.a) / TALUS, std::max(0.f, c.b) / TALUS, 0, SABLE, true}; f.crete = true; l.push_back(f); }
    auto fin = std::upper_bound(gs.begin(), gs.end(), t, [](double a, auto& b) { return a < b.t0; });
    for (auto i = fin; i != gs.begin();) {
        --i; if (i->t0 < t - 6) break; if (i->t1 <= t) continue;
        V3 p = Interne::ou(*i, g_, t); float s = float(t - i->t0); auto& L = TABLE[i->liq];
        if (i->liq == SABLE) {  // chaque bout de filet sait depuis quand il tombe, à ses deux bouts : le dessin le défait en grains avec l'âge
            const V3 u = i->v + V3{0, -g_ * s, 0}; V3 a = p - unite(u) * std::clamp(norme(u) * float(PAS), .004f, .03f); float sa = s + float(PAS);
            if (i->fil && i->avant >= int(k.gRetires)) { auto& q = gs[i->avant - k.gRetires]; V3 b = Interne::ou(q, g_, std::min(t, q.t1)); if (norme(b - p) < .25f) { a = b; sa = float(t - q.t0); } }
            l.push_back({p, a, i->r, i->r, 0, SABLE, false, i->fil ? s : .2f, i->fil ? sa : .2f + float(PAS), float(std::fmod(i->t0, 64.0))});
            if (i->fil && s < (i->cadence + .5) * PAS) l.push_back({i->p - unite(i->v) * .012f, p, i->r, i->r, 0, SABLE, false, 0, s, float(std::fmod(t, 64.0))});  // du fond du trou, pas du point où il s'en est dégagé
            continue;
        }
        float v = norme(i->v), rupture = 12 * 2 * i->r * std::sqrt(L.densite * v * v * 2 * i->r / L.tension) / std::max(v, .1f);  // le jet se défait en gouttes (Rayleigh)
        if (i->fil && s < rupture && i->avant >= int(k.gRetires)) { auto& q = gs[i->avant - k.gRetires]; double tq = std::min(t, q.t1); V3 a = Interne::ou(q, g_, tq); if (norme(a - p) < .25f) { float va = std::max(v, norme(i->v + V3{0, -g_ * s, 0})), r = i->r * std::sqrt(v / std::max(va, .01f)); l.push_back({p, a, r, r, i->feu ? 1.f : 0.f, i->liq}); continue; } }
        if (!i->fil && i->r > .006f) {  // un paquet de liquide lancé ne vole pas en boule : l'air le déchire en gerbe, de plus en plus ouverte (dessin ; volume et chute restent ceux du paquet)
            V3 u = i->v + V3{0, -g_ * s, 0}; float va = std::max(norme(u), .3f); u = u * (1 / va); float ouvre = i->r * .8f + std::min(.05f * norme(i->v) * s, 7 * i->r); uint32_t h = uint32_t(&*i - gs.data() + k.gRetires) * 2654435761u + 1;
            auto al = [&] { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return float(h >> 8) / (1 << 23) - 1; };
            const float entiere = goutteEntiere(L, norme(i->v)); if (entiere < EMBRUN) continue;  // une brume : voir brumes
            for (int n = 0; n < 14; ++n) { V3 e{al(), al(), al()}; float g = .30f + .16f * al(), rn = std::min(i->r * g, .5f * entiere); V3 c = p + e * ouvre + u * (al() * ouvre), d = u * (rn * std::min(.8f, .1f * va)); if (c[1] < rn) c[1] = rn; l.push_back({c + d * .5f, c - d * .5f, rn, rn * .6f, i->feu ? 1.f : 0.f, i->liq}); }
            continue;
        }
        float r = i->fil ? 1.7f * i->r : i->r; if (i->fil && (&*i - gs.data()) % 2) continue; l.push_back({p, p, r, r, i->feu ? 1.f : 0.f, i->liq});
    }
}
void Feu::eclats(double t, std::vector<Braise>& l) const {
    l.clear(); for (auto& e : in_->es) if (e.t0 <= t && t < e.t1) { float s = float(t - e.t0); V3 a = Interne::lieuE(e, g_, t), b = Interne::lieuE(e, g_, std::max(e.t0, t - (e.sorte ? 0 : .012))); l.push_back({a, b, e.r, e.sorte ? T0 : e.chaud * (1 - .45f * borne(s / e.dur, 0, 1)), e.sorte}); }
}
const Flaque* Feu::flaque(double t) const { auto& c = in_->cartes; auto it = std::upper_bound(c.begin(), c.end(), t, [](double a, auto& b) { return a < b.t; }); return it == c.begin() ? nullptr : &*(it - 1); }
void Feu::foyers(double t, std::vector<FoyerFeu>& l) const {
    l.clear(); auto& im = in_->images; auto it = std::upper_bound(im.begin(), im.end(), t, [](double a, auto& b) { return a < b.t; });
    if (it == im.begin() || t - (it - 1)->t > 3 * PAS) return; auto& a = *(it - 1); l = a.f; if (it == im.end()) return;
    const float k = borne(float((t - a.t) / (it->t - a.t)), 0, 1); auto m = [&](float& x, float y) { x += (y - x) * k; };
    for (auto& o : l) for (auto& q : it->f) if (q.id == o.id) { for (int i = 0; i < 3; ++i) { m(o.p[i], q.p[i]); m(o.n[i], q.n[i]); m(o.couche[i], q.couche[i]); m(o.pan[i], q.pan[i]); } m(o.large, q.large); m(o.monte, q.monte); m(o.haut, q.haut); m(o.watts, q.watts); m(o.sombre, q.sombre); m(o.abri, q.abri); break; }
}
Feu::Suie Feu::suie(double t) const {
    auto& c = in_->noirs; auto it = std::upper_bound(c.begin(), c.end(), t, [](double a, auto& b) { return a < b.t; }); if (it == c.begin()) return {};
    return {&(it - 1)->v, &(it - 1)->r};
}
bool Feu::tole(int g) const { return size_t(g) < in_->grains.size() && in_->grains[g].type < 0; }
const Brulis& Feu::brulis() const { return in_->brulis; }
void Feu::pleuvoir(float herbe, float reste) { in_->brulis.pleuvoir(herbe, reste); }
void Feu::terre(std::function<float(float, float)> f) { in_->brulis.terre(std::move(f)); }
float Feu::braise(int g, double t) const { auto& c = in_->noirs; auto it = std::upper_bound(c.begin(), c.end(), t, [](double a, auto& b) { return a < b.t; }); return it == c.begin() || size_t(g) >= (it - 1)->r.size() ? 0 : (it - 1)->r[g] / 255.f; }
float Feu::roussi(int g, double t) const { auto& c = in_->noirs; auto it = std::upper_bound(c.begin(), c.end(), t, [](double a, auto& b) { return a < b.t; }); return it == c.begin() || size_t(g) >= (it - 1)->v.size() ? 0 : (it - 1)->v[g] / 255.f; }
const std::vector<Souffle>& Feu::souffles() const { return in_->souffles; }
bool Feu::ondeEnRoute() const { return std::any_of(in_->souffleVu.begin(), in_->souffleVu.end(), [](double t) { return t >= 0; }); }
size_t Feu::octets() const { size_t n = 0; for (auto& i : in_->images) n += i.b.size() * sizeof(Interne::BV); for (auto& c : in_->cartes) n += c.cases.size(); for (auto& c : in_->noirs) n += 2 * c.v.size(); return n + in_->gs.size() * sizeof(Interne::Goutte) + in_->es.size() * sizeof(Interne::Eclat_); }

}  // namespace sm
