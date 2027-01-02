// Le vol et la traversée d'une balle.
#include "Balistique.hpp"
#include <algorithm>
#include <cmath>

namespace sm {
namespace {
// Traînée des deux projectiles de référence selon le nombre de Mach (tables G1 et G7 du laboratoire balistique de l'armée américaine, BRL).
constexpr float G1[][2] = {
    {0.f, 0.2629f}, {0.05f, 0.2558f}, {0.1f, 0.2487f}, {0.15f, 0.2413f}, {0.2f, 0.2344f}, {0.25f, 0.2278f}, {0.3f, 0.2214f}, {0.35f, 0.2155f}, {0.4f, 0.2104f}, {0.45f,
    0.2061f}, {0.5f, 0.2032f}, {0.55f, 0.202f}, {0.6f, 0.2034f}, {0.7f, 0.2165f}, {0.725f, 0.223f}, {0.75f, 0.2313f}, {0.775f, 0.2417f}, {0.8f, 0.2546f}, {0.825f,
    0.2706f}, {0.85f, 0.2901f}, {0.875f, 0.3136f}, {0.9f, 0.3415f}, {0.925f, 0.3734f}, {0.95f, 0.4084f}, {0.975f, 0.4448f}, {1.f, 0.4805f}, {1.025f, 0.5136f}, {1.05f,
    0.5427f}, {1.075f, 0.5677f}, {1.1f, 0.5883f}, {1.125f, 0.6053f}, {1.15f, 0.6191f}, {1.2f, 0.6393f}, {1.25f, 0.6518f}, {1.3f, 0.6589f}, {1.35f, 0.6621f}, {1.4f,
    0.6625f}, {1.45f, 0.6607f}, {1.5f, 0.6573f}, {1.55f, 0.6528f}, {1.6f, 0.6474f}, {1.65f, 0.6413f}, {1.7f, 0.6347f}, {1.75f, 0.628f}, {1.8f, 0.621f}, {1.85f,
    0.6141f}, {1.9f, 0.6072f}, {1.95f, 0.6003f}, {2.f, 0.5934f}, {2.05f, 0.5867f}, {2.1f, 0.5804f}, {2.15f, 0.5743f}, {2.2f, 0.5685f}, {2.25f, 0.563f}, {2.3f,
    0.5577f}, {2.35f, 0.5527f}, {2.4f, 0.5481f}, {2.45f, 0.5438f}, {2.5f, 0.5397f}, {2.6f, 0.5325f}, {2.7f, 0.5264f}, {2.8f, 0.5211f}, {2.9f, 0.5168f}, {3.f,
    0.5133f}, {3.1f, 0.5105f}, {3.2f, 0.5084f}, {3.3f, 0.5067f}, {3.4f, 0.5054f}, {3.5f, 0.504f}, {3.6f, 0.503f}, {3.7f, 0.5022f}, {3.8f, 0.5016f}, {3.9f, 0.501f}, {4.f,
    0.5006f}, {4.2f, 0.4998f}, {4.4f, 0.4995f}, {4.6f, 0.4992f}, {4.8f, 0.499f}, {5.f, 0.4988f}};
constexpr float G7[][2] = {
    {0.f, 0.1198f}, {0.05f, 0.1197f}, {0.1f, 0.1196f}, {0.15f, 0.1194f}, {0.2f, 0.1193f}, {0.25f, 0.1194f}, {0.3f, 0.1194f}, {0.35f, 0.1194f}, {0.4f, 0.1193f}, {0.45f,
    0.1193f}, {0.5f, 0.1194f}, {0.55f, 0.1193f}, {0.6f, 0.1194f}, {0.65f, 0.1197f}, {0.7f, 0.1202f}, {0.725f, 0.1207f}, {0.75f, 0.1215f}, {0.775f, 0.1226f}, {0.8f,
    0.1242f}, {0.825f, 0.1266f}, {0.85f, 0.1306f}, {0.875f, 0.1368f}, {0.9f, 0.1464f}, {0.925f, 0.166f}, {0.95f, 0.2054f}, {0.975f, 0.2993f}, {1.f, 0.3803f}, {1.025f,
    0.4015f}, {1.05f, 0.4043f}, {1.075f, 0.4034f}, {1.1f, 0.4014f}, {1.125f, 0.3987f}, {1.15f, 0.3955f}, {1.2f, 0.3884f}, {1.25f, 0.381f}, {1.3f, 0.3732f}, {1.35f,
    0.3657f}, {1.4f, 0.358f}, {1.5f, 0.344f}, {1.55f, 0.3376f}, {1.6f, 0.3315f}, {1.65f, 0.326f}, {1.7f, 0.3209f}, {1.75f, 0.316f}, {1.8f, 0.3117f}, {1.85f,
    0.3078f}, {1.9f, 0.3042f}, {1.95f, 0.301f}, {2.f, 0.298f}, {2.05f, 0.2951f}, {2.1f, 0.2922f}, {2.15f, 0.2892f}, {2.2f, 0.2864f}, {2.25f, 0.2835f}, {2.3f,
    0.2807f}, {2.35f, 0.2779f}, {2.4f, 0.2752f}, {2.45f, 0.2725f}, {2.5f, 0.2697f}, {2.55f, 0.267f}, {2.6f, 0.2643f}, {2.65f, 0.2615f}, {2.7f, 0.2588f}, {2.75f,
    0.2561f}, {2.8f, 0.2533f}, {2.85f, 0.2506f}, {2.9f, 0.2479f}, {2.95f, 0.2451f}, {3.f, 0.2424f}, {3.1f, 0.2368f}, {3.2f, 0.2313f}, {3.3f, 0.2258f}, {3.4f,
    0.2205f}, {3.5f, 0.2154f}, {3.6f, 0.2106f}, {3.7f, 0.206f}, {3.8f, 0.2017f}, {3.9f, 0.1975f}, {4.f, 0.1935f}, {4.2f, 0.1861f}, {4.4f, 0.1793f}, {4.6f, 0.173f}, {4.8f,
    0.1672f}, {5.f, 0.1618f}};
constexpr double BC_SI = 703.069578;         // lb/in2 -> kg/m2
constexpr double PORTANCE = .35;             // part de la poussée qui devient de côté quand elle vole de travers ; estimation
constexpr double CULOT = .8;                 // culot devant, elle freine presque comme une face plate
constexpr double RENDU_SURFACE = .55;        // ce qu'une matière tendre rend de sa poussée quand la balle ressort, presque rien pour une matière dure ; calé sur le contreplaqué
constexpr double APPUI = 1.3, APPUI_VITESSE = .13;  // poussée de la surface : part de la résistance, part de la densité fois la vitesse au carré
constexpr double MASSE_MINI = .30;           // ce qui reste toujours d'un seul tenant : le culot

double somme(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 plus(const D3& a, const D3& b, double k = 1) { return {a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k}; }
D3 fois(const D3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }
D3 vect(const D3& a, const D3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
D3 norme(const D3& a) { double l = std::sqrt(somme(a, a)); return l > 0 ? fois(a, 1 / l) : D3{0, 0, 1}; }
D3 travers(const D3& d, double tour) {
    D3 x = norme(vect(std::fabs(d[1]) < .9 ? D3{0, 1, 0} : D3{1, 0, 0}, d)), y = vect(d, x);
    return plus(fois(x, std::cos(tour)), y, std::sin(tour));
}
}  // namespace

double coefficient(Loi l, double m) {
    auto lire = [&](auto& t) {
        size_t n = std::size(t), k = 1;
        if (m >= t[n - 1][0]) return double(t[n - 1][1]);
        while (t[k][0] < m) ++k;
        return t[k - 1][1] + (t[k][1] - t[k - 1][1]) * (m - t[k - 1][0]) / (t[k][0] - t[k - 1][0]);
    };
    return l == Loi::G1 ? lire(G1) : lire(G7);
}
double densite(const Air& a) {
    double k = a.temperature + 273.15, vapeur = a.humidite * 610.94 * std::exp(17.625 * a.temperature / (a.temperature + 243.04));  // Magnus
    return (a.pression - vapeur) / (287.055 * k) + vapeur / (461.495 * k);
}
double son(const Air& a) { return 20.0468 * std::sqrt(a.temperature + 273.15); }

double Balle::vitesse() const { return std::sqrt(somme(v, v)); }
Balle chargee(const Projectile& pr, V3 o, V3 d, double t) {
    Balle b;
    b.p = {o[0], o[1], o[2]};
    b.v = fois(norme({d[0], d[1], d[2]}), pr.vitesse);
    b.t = t; b.masse = pr.masse;
    // why: d'où part la balle décide de quel côté elle bascule ; le même tir donne toujours le même trou, deux tirs voisins non
    double g = std::sin(o[0] * 127.1 + o[1] * 311.7 + o[2] * 74.7 + d[0] * 2693 + d[1] * 1847 + d[2] * 1213) * 43758.5453;
    b.tour = float((g - std::floor(g)) * 2 * M_PI);
    b.bascule = .035f;  // 2°, ce qu'une balle bien lancée garde à l'arrivée
    return b;
}

void voler(Balle& b, const Projectile& pr, const Milieu& m, double dt) {
    const double rho = densite(m.air), c = son(m.air), aire = M_PI * .25 * pr.calibre * pr.calibre;
    const V3 w = m.vent ? m.vent({float(b.p[0]), float(b.p[1]), float(b.p[2])}, b.t) : V3{0, 0, 0};
    auto acc = [&](const D3& v, double vol) {
        D3 r{v[0] - w[0], v[1] - w[1], v[2] - w[2]};
        double s = std::sqrt(somme(r, r)), mach = s / c, k;
        if (b.instable) k = .5 * rho * .9 * aire * b.ouverture * b.ouverture * 1.6 / b.masse;  // écrasée, elle culbute : un caillou
        else {
            double bc = pr.coefficient;
            if (pr.coefficientLent > 0) bc += (pr.coefficientLent - bc) * std::clamp((1.0 - mach) / .1, 0., 1.);
            k = M_PI / 8 * rho * coefficient(pr.loi, mach) / (bc * BC_SI) * (b.masse > 0 ? pr.masse / b.masse : 1);
        }
        D3 a = fois(r, -k * s);
        a[1] -= m.pesanteur;
        if (!b.instable && vol > 1e-3) {
            // Dérive : sur une trajectoire courbe, la balle qui tourne garde le nez un peu à droite (formule de Litz, 1,25 (Sg + 1,2) t^1,83 pouces).
            double k2 = .0254 * 1.25 * (pr.stabilite + 1.2) * 1.83 * .83 * std::pow(vol, -.17) * m.pesanteur / 9.80665;
            double h = std::hypot(v[0], v[2]);
            if (h > 1) { a[0] += -v[2] / h * k2; a[2] += v[0] / h * k2; }
        }
        return a;
    };
    D3 k1 = acc(b.v, b.vol), v2 = plus(b.v, k1, dt / 2), k2 = acc(v2, b.vol + dt / 2), v3 = plus(b.v, k2, dt / 2), k3 = acc(v3, b.vol + dt / 2), v4 = plus(b.v, k3, dt), k4 = acc(v4, b.vol + dt);
    for (int i = 0; i < 3; ++i) {
        b.p[i] += dt / 6 * (b.v[i] + 2 * v2[i] + 2 * v3[i] + v4[i]);
        b.v[i] += dt / 6 * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]);
    }
    b.t += dt; b.vol += dt;
}

float cassant(const Matiere& m) { return std::clamp(std::log10(m.resistance / m.rupture / 2e4f), 0.f, 1.6f) / 1.6f; }

double pasPercer(const Balle&, const Projectile& pr) { return pr.calibre * .125; }

Perte percer(Balle& b, const Projectile& pr, const Matiere& m, const Face& f, double ds) {
    Perte r;
    const double v0 = b.vitesse(), e0 = b.energie(), cal = pr.calibre;
    const D3 q0 = fois(b.v, b.masse), d = fois(b.v, 1 / v0);
    const double creuse = f.la ? std::max(0., -somme(plus(b.p, f.p, -1), f.n)) : 1;
    // Près de l'autre face, une matière cassante lâche d'un bloc : épaisseur percée = 1,24 fois la profondeur + 1,32 calibre (formule du NDRC, béton).
    const double R = f.reste < 1.32 * cal + .24 * creuse ? m.resistance * (1 - .85 * std::min(1., cassant(m) * 2.)) : m.resistance;
    const double pointe = R + .5 * m.densite * v0 * v0;  // ce que la pointe encaisse, Pa
    // Elle s'écrase, puis se défait.
    if (pointe > pr.ecrasement && b.ouverture < pr.expansion) b.ouverture = std::min<float>(pr.expansion, b.ouverture + float(.6 * std::min(2., pointe / pr.ecrasement - 1) * ds / cal));
    if (pointe > pr.eclatement && b.masse > pr.masse * MASSE_MINI) {
        float reste = std::max<float>(pr.masse * MASSE_MINI, b.masse * float(std::exp(-.16 * std::min(4., pointe / pr.eclatement - 1) * ds / cal)));
        r.detachee = b.masse - reste; b.masse = reste;
    }
    // Elle se met en travers d'autant plus vite que la matière est dense, et moins dans une matière qui la tient serrée : dans la pierre et la brique, presque plus.
    const double tenue = .058 * std::sqrt(1040. / m.densite) * (1 + R / 1e8 + 2 * std::pow(R / 2e8, 4));
    b.bascule = std::min<float>(float(M_PI), b.bascule + float(std::sin(b.bascule) * ds / tenue));
    const double si = std::sin(b.bascule), front = M_PI * .25 * cal * cal * b.ouverture * b.ouverture, flanc = std::max(front, cal * b.ouverture * pr.longueur * .8 / b.ouverture);
    const double aire = front + (flanc - front) * si * si, plat = std::max({si * si, b.bascule > M_PI / 2 ? CULOT : 0., pr.expansion > 1 ? (b.ouverture - 1.) / (pr.expansion - 1) * .5 : 0.});  // de la pointe intacte (0) à la face plate (1)
    const double trainee = pr.trainee + (1 - pr.trainee) * plat, perce = std::min(1., .3 + 2 * pr.trainee);  // une pointe fine écarte la matière avec moins de force
    const double dedans = std::clamp(.12 + creuse / cal, 0., 1.);  // au ras de la surface, seule la part enfoncée laboure
    const double frein = dedans * aire * ((perce + (1 - perce) * plat) * R + .5 * trainee * m.densite * v0 * v0);
    // Poussées de côté : la bascule, et la surface d'entrée tant qu'elle est proche.
    D3 cote = fois(travers(d, b.tour), frein * PORTANCE * std::sin(2 * b.bascule));
    if (f.la) {
        double sort = somme(d, f.n);
        double pousse = front * (APPUI * R + APPUI_VITESSE * m.densite * v0 * v0) * std::exp(-creuse / cal) * (sort > 0 ? RENDU_SURFACE / (1 + std::pow(R / 1e8, 2)) : 1);
        D3 n = plus(f.n, d, -sort);  // sans la part qui freinerait : le frein est déjà compté
        double l = std::sqrt(somme(n, n));
        // why: droit devant, la surface ne pousse d'aucun côté ; l'angle seul donne le bras
        cote = plus(cote, n, pousse * (l > 0 ? 1 : 0));
    }
    const double e = std::max(0., .5 * b.masse * v0 * v0 - frein * ds), v1 = std::sqrt(2 * e / b.masse);
    const double dt = ds / std::max(.5 * (v0 + v1), 1e-3);
    D3 nd = norme(plus(d, cote, dt / (b.masse * std::max(.5 * (v0 + v1), 1.))));
    b.p = plus(b.p, norme(plus(d, nd)), ds);
    b.v = fois(nd, v1);
    b.t += dt;
    if (v1 < 3) b.v = {0, 0, 0};
    r.energie = e0 - b.energie();
    r.elan = plus(q0, b.v, -b.masse);
    return r;
}

Reglage regler(const Projectile& pr, const Milieu& m, double distance, double sousLunette, double montee) {
    Reglage r;
    double cote = 0, hausse = 0; const double sn = std::clamp(montee, -.99, .99), cs = std::sqrt(1 - sn * sn);  // la ligne de visée va vers (0, sn, -cs), « au-dessus d'elle » est (0, cs, sn)
    for (int k = 0; k < 12; ++k) {
        const double h = std::sin(hausse), l = std::cos(cote) * std::cos(hausse);
        Balle b = chargee(pr, {0, 0, 0}, {float(std::sin(cote)), float(h * cs + l * sn), float(h * sn - l * cs)}, 0), a = b;
        auto loin = [&](const D3& q) { return q[1] * sn - q[2] * cs; }; auto haut = [&](const D3& q) { return q[1] * cs + q[2] * sn; };
        while (loin(b.p) < distance && b.vol < 12 && loin(b.v) > 1) { a = b; voler(b, pr, m, 1. / 480); }
        if (loin(b.p) < distance) return r;
        double f = (distance - loin(a.p)) / (loin(b.p) - loin(a.p)), y = haut(a.p) + (haut(b.p) - haut(a.p)) * f - sousLunette, x = a.p[0] + (b.p[0] - a.p[0]) * f;
        r = {hausse, cote, a.vol + (b.vol - a.vol) * f, b.vitesse(), true};
        if (std::fabs(x) + std::fabs(y) < 1e-4) break;
        hausse -= y / distance; cote -= x / distance;
    }
    return r;
}
V3 pointer(V3 vi, const Reglage& r) {
    D3 d = norme({vi[0], vi[1], vi[2]}), droite = norme(vect(d, {0, 1, 0})), haut = vect(droite, d);
    d = norme(plus(plus(d, haut, std::tan(r.hausse)), droite, std::tan(r.cote)));
    return {float(d[0]), float(d[1]), float(d[2])};
}

// chevrotine 00 : neuf grains de 3,5 g à 400 m/s
Projectile chevrotine() { Projectile p{"Chevrotine", .0035f, .0084f, 400, .47f, 1.4f, Loi::G1, .045f, 0, .0084f, 1.5f, 3.0e7f, 2.0e8f}; p.souffle = 3000; p.dureeSouffle = 5e-4f; p.elanGaz = .19f; return p; }
Projectile roquette(float charge) {  // roquette de 60 mm à moteur brûlé dans le tube : 1,55 kg, 82 m/s ; souffle estimé d'après les 170 dB et plus mesurés au tireur
    Projectile p{"Roquette", 1.55f, .06f, 82, .5f, 1}; p.longueur = .5f; p.souffle = 1800; p.dureeSouffle = 2.5e-3f; p.charge = charge; return p;
}
const std::vector<Projectile>& munitions() {
    // Masse, calibre, vitesse, coefficient : fiches des fabricants (Lapua Scenar 10,85 g ; Federal AE9AP ; CCI Standard Velocity ; RWS M80 mesurée au radar).
    // Écrasement et éclatement : estimations calées sur les essais de pénétration des essais du cœur. Plomb de 4,5 mm : estimation.
    static const std::vector<Projectile> l = [] { std::vector<Projectile> l = {
        {"Plomb 4,5 mm", .00053f, .0045f, 230, .45f, 1.4f, Loi::G1, .021f, 0, .0055f, 1.5f, 3.0e7f, 2.0e8f},
        {".22 LR", .00259f, .0057f, 326, .35f, 1.6f, Loi::G1, .120f, 0, .0115f, 1.6f, 6.0e7f, 2.4e8f},
        {"9 mm", .00804f, .00902f, 350.5f, .35f, 1.5f, Loi::G1, .150f, 0, .0150f, 2.0f, 1.6e8f, 4.5e8f},
        {".308 Winchester", .01085f, .00782f, 820, .15f, 1.8f, Loi::G7, .223f, 0, .0312f, 1.8f, 1.3e8f, 3.0e8f},
        {".308 incendiaire", .01080f, .00782f, 820, .15f, 1.5f, Loi::G7, .213f, .122f, .0310f, 1.8f, 1.6e8f, 4.5e8f, -1, 0, 0, true},  // estimation : la même, un peu de mélange éclairant à la place du plomb
        {"7,62 OTAN M80", .00946f, .00782f, 825, .15f, 1.6f, Loi::G7, .213f, .122f, .0290f, 1.9f, 1.6e8f, 4.5e8f},
        // Celle de la kalachnikov, plus courte et moins poussée : 7,9 g à 718 m/s, 0,155 en G7 (Haag 2001, relevés d'Aberdeen). Le noyau d'acier s'écrase peu ; le reste, comme la M80 : estimation.
        {"7,62 × 39 M43", .0079f, .00792f, 718, .15f, 1.4f, Loi::G7, .155f, .100f, .0268f, 1.7f, 1.8e8f, 5.0e8f},
        };
        // À la bouche, pression à 3 m et durée : estimé pour le plomb (environ 105 dB à 1 m), 140 dB à l'oreille du tireur pour la .22, Maher et Routh (AES 2016) pour les autres.
        const float bouche[][2] = {{2, 5e-4f}, {200, 2.5e-4f}, {3000, 3.5e-4f}, {4000, 5e-4f}, {4000, 5e-4f}, {4000, 5e-4f}, {3500, 4.5e-4f}};
        for (size_t i = 0; i < l.size(); ++i) { l[i].souffle = bouche[i][0]; l[i].dureeSouffle = bouche[i][1]; }
        // Les gaz : charge (0,065 g ; 0,32 g ; 2,9 g ; 2,98 g pour l'OTAN ; 1,6 g pour la M43, tables de rechargement et fiche M80) par leur vitesse de sortie, 1,5 fois celle de la balle au pistolet et 1,75 fois au fusil (SAAMI, recul libre). L'air comprimé : négligé.
        const float gaz[] = {0, 6.5e-5f * 1.5f, 3.2e-4f * 1.5f, 2.9e-3f * 1.75f, 2.9e-3f * 1.75f, 2.98e-3f * 1.75f, 1.6e-3f * 1.75f};
        for (size_t i = 0; i < l.size(); ++i) l[i].elanGaz = gaz[i] * l[i].vitesse;
        return l;
    }();
    return l;
}
}  // namespace sm
