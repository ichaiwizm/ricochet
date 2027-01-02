#include "Flottaison.hpp"
#include "Houle.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <utility>

namespace sm {
namespace {

using std::size_t;
using Point = Flottaison::Point;
using Rectangle = Flottaison::Rectangle;
constexpr double PAS = 1. / 120.;
constexpr float ROULIS_MAX = .29f, TANGAGE_MAX = .235f;

bool fini(float a) { return std::isfinite(a); }
bool valide(Point p) { return fini(p[0]) && fini(p[1]) && fini(p[2]); }
bool valide(Rectangle r) {
    return fini(r.xmin) && fini(r.xmax) && fini(r.ymin) && fini(r.ymax)
        && r.xmin < r.xmax && r.ymin < r.ymax;
}

float scalaire(Point a, Point b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

// Dérivée de l'altitude par rapport au tangage pour chacun des trois axes
// locaux. Les bras de levier partent du centre de masse à vide (centreX, 0, 0).
Point brasTangage(const Flottaison::Etat& e, float cosCap, float sinCap) {
    auto projeter = [&](Point a) { return cosCap*a[0] + sinCap*a[1]; };
    return {projeter(e.axeX), projeter(e.axeY), projeter(e.axeZ)};
}

// Pour une impulsion horizontale, u est le déplacement du point d’application
// par radian de lacet. Résoudre ensemble rotation et translation évite qu’une
// même force entraîne à la fois la coque entière et son extrémité à pleine vitesse.
void repartir(float& x, float& y, float ux, float uy, float inertie) {
    const float tour = (x*ux + y*uy)/(inertie + ux*ux + uy*uy);
    x -= tour*ux;
    y -= tour*uy;
}

template<class Essai>
bool tournerJusquAuContact(Essai appliquer) {
    if (appliquer(1)) return true;
    float bas = 0, haut = 1;
    for (int i = 0; i < 8; ++i) {
        const float milieu = (bas+haut)*.5f;
        if (appliquer(milieu)) bas = milieu; else haut = milieu;
    }
    appliquer(bas);
    return false;
}

void limiter(float& x, float& y, float rayon) {
    const float carre = x*x + y*y;
    if (carre > rayon*rayon) {
        const float k = rayon / std::sqrt(carre);
        x *= k;
        y *= k;
    }
}

float sommet(Rectangle b, float x, float y) {
    return x * (x < 0 ? b.xmin : b.xmax) + y * (y < 0 ? b.ymin : b.ymax);
}

struct Sol { float z, dx, dy; };

Sol sonder(const Flottaison::Fond& f, float x, float y) {
    constexpr Sol profond{-std::numeric_limits<float>::infinity(), 0, 0};
    if (f.hauteurs.empty()) return profond;
    const float u = (x - f.x0) / f.pas, v = (y - f.y0) / f.pas;
    if (u < 0 || v < 0 || u > f.nx-1 || v > f.ny-1) return profond;
    const int i = std::min(int(u), f.nx-2), j = std::min(int(v), f.ny-2);
    const float a = u-i, b = v-j;
    const float* q = f.hauteurs.data() + size_t(j)*f.nx + i;
    // Même diagonale SO–NE que la grille dessinée. La pente provient du triangle
    // effectivement touché, y compris au dernier sommet de la dernière maille.
    const float dx = b >= a ? q[f.nx+1]-q[f.nx] : q[1]-q[0];
    const float dy = b >= a ? q[f.nx]-q[0] : q[f.nx+1]-q[1];
    return {q[0] + a*dx + b*dy, dx/f.pas, dy/f.pas};
}

// Une seule houle pour l'appui, le franchissement du plat-bord et le dessin.
// La vitesse de rencontre ne sert qu'au premier contact avec la surface.
struct Onde { float z, vitesse; };
Onde lireHoule(const Flottaison::Donnees& d, double heure, float x, float y, float sol,
           const Point* v = nullptr) {
    if (sol >= d.eau || d.houle == 0) return {d.eau, 0};
    const float amplitude = d.houle * houle::part(d.eau-sol);
    Onde resultat{d.eau,0};
    for (auto onde : {houle::clapot,houle::travers}) {
        const double a = onde.phase(x,y) - onde.pulsation*heure;
        resultat.z += float(amplitude*onde.gain*std::sin(a));
        if (v) resultat.vitesse += float(amplitude*onde.gain*std::cos(a)
                                           *(onde.phase((*v)[0],(*v)[1])-onde.pulsation));
    }
    return resultat;
}

}  // namespace

bool Flottaison::ouvrir(Donnees donnees) {
    const auto& f = donnees.fond;
    if (!valide(donnees.limites) || !valide(donnees.depart)
        || !fini(donnees.cap) || !fini(donnees.eau) || !fini(donnees.houle)
        || donnees.houle < 0 || donnees.couples.size() < 2) return false;
    for (auto r : donnees.quais) if (!valide(r)) return false;
    if (!f.hauteurs.empty() || f.nx || f.ny) {
        if (f.nx < 2 || f.ny < 2 || size_t(f.nx)*f.ny != f.hauteurs.size()
            || !fini(f.x0) || !fini(f.y0) || !fini(f.pas) || f.pas <= 0) return false;
        for (auto h : f.hauteurs) if (!fini(h)) return false;
    }
    float dernier = -std::numeric_limits<float>::infinity();
    for (auto c : donnees.couples) {
        if (!fini(c.x) || c.x <= dernier || !fini(c.zQuille) || !fini(c.zPlatBord)
            || c.zQuille >= c.zPlatBord || c.zPlatBord <= 0
            || !fini(c.demiMax) || !fini(c.demiFlot)
            || c.demiFlot < 0 || c.demiMax < c.demiFlot) return false;
        dernier = c.x;
    }
    if (!donnees.profil.empty()) {
        float z = 0, largeur = 0;
        for (auto p : donnees.profil) {
            if (!fini(p[0]) || !fini(p[1]) || p[0] < z || p[0] > 1 || p[1] < 0 || p[1] > 1) return false;
            z = p[0];
            largeur = std::max(largeur, p[1]);
        }
        if (donnees.profil.front() != std::array<float, 2>{0, 0} || z != 1 || largeur != 1) return false;
    }

    Flottaison bateau;
    bateau.d = std::move(donnees);
    bateau.e.position = bateau.d.depart;
    bateau.cap = std::remainder(bateau.d.cap, 360.f) * (std::numbers::pi_v<float>/180);
    bateau.orienter();
    bateau.preparerCoque();
    if (!bateau.actif() || !bateau.preparerCale() || !bateau.preparerFlotteurs() || !bateau.libre()) return false;
    bateau.sonderCoque();
    bateau.e.impact = 0;
    *this = std::move(bateau);
    return true;
}

void Flottaison::preparerCoque() {
    // Intégration par trapèzes entre couples et de part et d'autre de la quille.
    // Les arêtes du bordé et la ligne de flottaison sont aussi des points d'appui.
    for (size_t i = 0; i < d.couples.size(); ++i) {
        const auto c = d.couples[i];
        const float dx = .5f*(d.couples[std::min(i+1, d.couples.size()-1)].x - d.couples[i ? i-1 : 0].x);
        float y = 0, z = c.zQuille;
        const size_t debut = colonnes.size();
        colonnes.push_back({{c.x, 0, z}, 0, c.zPlatBord});
        auto ajouter = [&](float bord, float haut) {
            if (bord <= y) return;
            const float aire = .5f*dx*(bord-y);
            colonnes.back().aire += aire;
            colonnes.push_back({{c.x, bord, haut}, aire, c.zPlatBord});
            y = bord;
            z = haut;
        };
        if (d.profil.empty()) {
            if (c.zQuille < 0) {
                ajouter(.48f*c.demiFlot, .72f*c.zQuille);
                ajouter(c.demiFlot, 0);
            }
            ajouter(c.demiMax, c.zPlatBord);
        } else {
            for (auto p : d.profil) {
                const float haut = std::lerp(c.zQuille, c.zPlatBord, p[0]);
                if (z < 0 && haut > 0) ajouter(c.demiFlot, 0);
                ajouter(p[1]*c.demiMax, haut);
            }
        }
        colonnes[debut].aire *= 2;
        const size_t fin = colonnes.size();
        for (size_t j = debut+1; j < fin; ++j) {
            auto autre = colonnes[j];
            autre.bas[1] *= -1;
            colonnes.push_back(autre);
        }
    }

    // Masse à vide = masse de l'eau déplacée au flot nominal. Les forces sont
    // exprimées par kg, la densité de l'eau se simplifie dans les deux intégrales.
    for (auto c : colonnes) {
        const float v = c.aire * std::max(0.f, -c.bas[2]);
        volume += v;
        centreX += v*c.bas[0];
    }
    if (volume < 1.e-6f || !fini(volume)) { colonnes.clear(); return; }
    centreX /= volume;
    for (auto c : colonnes) {
        const float part = c.aire * std::max(0.f, -c.bas[2]) / volume;
        const float x = c.bas[0]-centreX, y = c.bas[1];
        // Le bordé et la mâture ajoutent leur inertie aux fonds de la coque.
        const float hauteur = c.haut-c.bas[2];
        inertieX += part*(y*y + .20f*hauteur*hauteur);
        inertieY += part*(x*x + .25f*hauteur*hauteur);
        inertieZ += part*(x*x + y*y);
    }
    inertieX = std::max(inertieX, .01f);
    inertieY = std::max(inertieY, .01f);
    inertieZ = std::max(inertieZ, .01f);
    contacts.reserve(colonnes.size());

    // Directions de séparation communes à tous les quais. Les quatre premières
    // sont exactement alignées sur la coupe, pour conserver des bords étanches.
    for (size_t i = 0; i < contour.size()/4; ++i) {
        const float angle = 2*std::numbers::pi_v<float>*float(i)/float(contour.size());
        const float x = std::cos(angle), y = std::sin(angle);
        contour[4*i] = { x, y, 0};
        contour[4*i+1] = {-y, x, 0};
        contour[4*i+2] = {-x,-y, 0};
        contour[4*i+3] = { y,-x, 0};
    }
}

void Flottaison::orienter() {
    // Un tangage positif lève la proue, un roulis positif lève le bord +Y.
    cosCap = std::cos(cap);
    sinCap = std::sin(cap);
    const float r = std::sin(roulis), s = std::cos(roulis);
    const float t = std::sin(tangage), u = std::cos(tangage);
    e.axeX = {cosCap*u, sinCap*u, t};
    e.axeY = {-sinCap*s-cosCap*t*r, cosCap*s-sinCap*t*r, u*r};
    e.axeZ = {sinCap*r-cosCap*t*s, -cosCap*r-sinCap*t*s, u*s};
}

float Flottaison::profondeur(float x, float y) const {
    if (!fini(x) || !fini(y)) return 2;
    const float z = sonder(d.fond, x, y).z;
    return fini(z) ? d.eau-z : 2;
}

float Flottaison::surface(float x, float y) const {
    if (!fini(x) || !fini(y)) return d.eau;
    return lireHoule(d, heure, x, y, sonder(d.fond, x, y).z).z;
}

Flottaison::Point Flottaison::monde(Point p) const {
    Point q = e.position;
    for (int i = 0; i < 3; ++i) q[i] += p[0]*e.axeX[i] + p[1]*e.axeY[i] + p[2]*e.axeZ[i];
    return q;
}

Flottaison::Point Flottaison::vitesseEn(Point p) const {
    // Axe de roulis porté par la quille, tangage autour du travers horizontal,
    // lacet autour de la verticale qui passe par le centre de masse.
    const Point w{e.axeX[0]*dRoulis+sinCap*dTangage, e.axeX[1]*dRoulis-cosCap*dTangage,
                  e.axeX[2]*dRoulis+dCap};
    for (int i=0; i<3; ++i) p[i] -= e.position[i]+centreX*e.axeX[i];
    return {e.vitesse[0]+w[1]*p[2]-w[2]*p[1],
            e.vitesse[1]+w[2]*p[0]-w[0]*p[2],
            e.vitesse[2]+w[0]*p[1]-w[1]*p[0]};
}

void Flottaison::saisir(Point p) {
    if (!actif() || !valide(p)) return;
    cible = {p[0], p[1], 0};
    for (int i = 0; i < 3; ++i) p[i] -= e.position[i];
    ancre = {scalaire(e.axeX, p), scalaire(e.axeY, p), scalaire(e.axeZ, p)};
    e.saisi = true;
}

Flottaison::Point Flottaison::prise() const { return monde(ancre); }

void Flottaison::glisser(float x, float y, float elevation) {
    if (!e.saisi || !fini(x) || !fini(y) || !fini(elevation)) return;
    cible = {std::clamp(x, d.limites.xmin, d.limites.xmax),
             std::clamp(y, d.limites.ymin, d.limites.ymax), std::max(-.72f, elevation)};
}

void Flottaison::lacher() { e.saisi = false; }

bool Flottaison::passage(float x,float y,float rayon) const {
    for (auto f : contour) {
        const float distance=f.x*(e.position[0]-x)+f.y*(e.position[1]-y);
        if (distance>=f.limite+rayon) return true;
    }
    return false;
}

void Flottaison::obstacle(float x,float y,float rayon) {
    disque = rayon>0 && fini(rayon) && fini(x) && fini(y) ? Point{x,y,rayon} : Point{};
}

float Flottaison::limiteObstacle(const Plan& f,size_t i) const {
    if (i<d.quais.size()) return sommet(d.quais[i], f.x, f.y)+f.limite;
    return f.x*disque[0]+f.y*disque[1]+disque[2]+f.limite;
}

bool Flottaison::libre() {
    // Pour chaque normale n, un quai est dilaté de la portée de la coque vers
    // -n. Cette enveloppe contient aussi les segments entre deux couples. Elle
    // suit le roulis et le tangage, sans réserver à quai la gîte maximale.
    for (auto& f : contour) {
        const float x = f.x*e.axeX[0] + f.y*e.axeX[1];
        const float y = f.x*e.axeY[0] + f.y*e.axeY[1];
        const float z = f.x*e.axeZ[0] + f.y*e.axeZ[1];
        float portee = -std::numeric_limits<float>::infinity();
        for (auto c : d.couples) {
            const float hauteur = z < 0 ? c.zPlatBord : c.zQuille;
            portee = std::max(portee, -x*c.x + std::abs(y)*c.demiMax - z*hauteur);
        }
        for (size_t i=0; i<attaches.size(); ++i)
            for (const auto& p : attaches[i].centres)
                portee = std::max(portee, -x*p[0]-y*p[1]-z*p[2]+d.flotteurs[i].rayon);
        f.limite = portee + .006f;
    }
    bassin = {d.limites.xmin + contour[0].limite, d.limites.xmax - contour[2].limite,
              d.limites.ymin + contour[1].limite, d.limites.ymax - contour[3].limite};
    const float x = e.position[0], y = e.position[1];
    if (x < bassin.xmin || x > bassin.xmax || y < bassin.ymin || y > bassin.ymax) return false;
    if (disque[2]>0 && !passage(disque[0],disque[1],disque[2])) return false;
    for (auto quai : d.quais) {
        bool separe = false;
        for (auto f : contour) {
            if (f.x*x + f.y*y >= sommet(quai, f.x, f.y) + f.limite) { separe = true; break; }
        }
        if (!separe) return false;
    }
    return true;
}

void Flottaison::incliner(float dt) {
    const float r = roulis, t = tangage;
    const float dr = std::clamp(r + dRoulis*dt, -ROULIS_MAX, ROULIS_MAX) - r;
    const float dtg = std::clamp(t + dTangage*dt, -TANGAGE_MAX, TANGAGE_MAX) - t;
    if (dr == 0 && dtg == 0) return;
    // La vitesse transporte le centre de masse. La pose publique conserve
    // l'origine du dessin, décalée de ce centre le long de la quille.
    const Point origine = e.position, axe = e.axeX;
    auto essayer = [&](float k) {
        roulis = r + k*dr;
        tangage = t + k*dtg;
        orienter();
        for (int i = 0; i < 3; ++i) e.position[i] = origine[i] + centreX*(axe[i]-e.axeX[i]);
        return libre();
    };
    // Un plat-bord peut rencontrer une paroi pendant que le bateau roule sur place.
    if (!tournerJusquAuContact(essayer)) dRoulis = dTangage = 0;
}

void Flottaison::pivoter(float dt) {
    if (std::abs(dCap) < .0001f) { dCap=0; return; }
    // Une étrave arrêtée par les marches laisse toujours le bateau rouler.
    // Les essais d'angle partent du même centre, sans translation parasite.
    const float avant = cap;
    const Point origine = e.position, axe = e.axeX;
    auto essayer = [&](float k) {
        cap = std::remainder(avant + k*dCap*dt, 2*std::numbers::pi_v<float>);
        orienter();
        for (int i=0; i<2; ++i) e.position[i] = origine[i]+centreX*(axe[i]-e.axeX[i]);
        return libre();
    };
    if (!tournerJusquAuContact(essayer)) dCap = 0;
}

void Flottaison::deplacer(float dt) {
    // Balayer le segment entier. À chaque choc on annule sa composante normale
    // et on balaie le trajet restant le long du quai, y compris à ses angles.
    auto& p = e.position;
    auto& v = e.vitesse;
    for (int i = 0; i < 5 && dt > 0 && (v[0] != 0 || v[1] != 0); ++i) {
        float temps = dt, nx = 0, ny = 0;
        auto bord = [&](float marge, float vitesse, float x, float y) {
            if (vitesse < 0 && marge <= -temps*vitesse) {
                temps = std::max(0.f, -marge/vitesse);
                nx = x; ny = y;
            }
        };
        bord(p[0]-bassin.xmin, v[0], 1, 0);
        bord(bassin.xmax-p[0], -v[0], -1, 0);
        bord(p[1]-bassin.ymin, v[1], 0, 1);
        bord(bassin.ymax-p[1], -v[1], 0, -1);

        const size_t obstacles = d.quais.size() + (disque[2]>0);
        for (size_t obstacle=0; obstacle<obstacles; ++obstacle) {
            float entree = 0, sortie = temps;
            Plan face{};
            bool touche = true;
            for (auto f : contour) {
                const float ecart = f.x*p[0] + f.y*p[1] - limiteObstacle(f,obstacle);
                const float vitesse = f.x*v[0] + f.y*v[1];
                if (ecart >= -1.e-6f) {
                    if (vitesse >= 0) { touche = false; break; }
                    const float t = std::max(0.f, -ecart/vitesse);
                    if (t >= entree) { entree = t; face = f; }
                } else if (vitesse > 0) {
                    sortie = std::min(sortie, -ecart/vitesse);
                }
                if (entree > sortie) { touche = false; break; }
            }
            if (touche && (face.x != 0 || face.y != 0)) {
                temps = entree;
                nx = face.x; ny = face.y;
            }
        }
        const float normale = nx*v[0] + ny*v[1];
        const float duree = normale < 0 ? std::max(0.f, temps + 2.e-6f/normale) : temps;
        p[0] += duree*v[0];
        p[1] += duree*v[1];
        if (normale >= 0) return;
        v[0] -= normale*nx;
        v[1] -= normale*ny;
        dt -= temps;
    }
}

void Flottaison::appuyer(float dt) {
    // Impulsions unilatérales du sable. La normale non normalisée (-dx,-dy,1)
    // donne directement la part verticale de chaque réaction. Une impulsion à
    // l'arrière peut soulever la poupe alors que l'avant est encore à flot.
    const float rMin = (-ROULIS_MAX-roulis)/dt, rMax = (ROULIS_MAX-roulis)/dt;
    const float tMin = (-TANGAGE_MAX-tangage)/dt, tMax = (TANGAGE_MAX-tangage)/dt;
    dRoulis = std::clamp(dRoulis, rMin, rMax);
    dTangage = std::clamp(dTangage, tMin, tMax);
    pressions.clear();
    if (contacts.empty()) { e.appui = 0; return; }
    auto& v = e.vitesse;
    float charge = 0;
    for (int tour = 0; tour < 10; ++tour) {
        for (size_t i = 0; i < contacts.size(); ++i) {
            auto& c = contacts[tour%2 == 0 ? i : contacts.size()-1-i];
            const float approche = v[2] + c.brasR*dRoulis + c.brasT*dTangage
                                  + c.brasL*dCap - c.penteX*v[0] - c.penteY*v[1];
            // Libre jusqu'au contact. Une empreinte millimétrique s'efface
            // progressivement, sans rendre à la coque l'énergie de la chute.
            const float seuil = c.ecart > 0 ? -c.ecart/dt : std::min(.36f, -.18f*c.ecart/dt);
            if (approche >= seuil && c.impulsion == 0) continue;
            const float inverse = 1 + c.penteX*c.penteX + c.penteY*c.penteY
                                    + c.brasR*c.brasR/inertieX + c.brasT*c.brasT/inertieY
                                    + c.brasL*c.brasL/inertieZ;
            const float ajout = std::max(-c.impulsion, (seuil-approche)/inverse);
            c.impulsion += ajout;
            charge += ajout;
            v[0] -= ajout*c.penteX;
            v[1] -= ajout*c.penteY;
            v[2] += ajout;
            dRoulis = std::clamp(dRoulis + ajout*c.brasR/inertieX, rMin, rMax);
            dTangage = std::clamp(dTangage + ajout*c.brasT/inertieY, tMin, tMax);
            dCap += ajout*c.brasL/inertieZ;
            // Une poupe qui porte sur le sable retient la coque à cet endroit.
            // La proue peut encore pivoter dans le chenal. L'adhérence de chaque
            // appui est limitée par sa propre part du poids.
            float x = -v[0]-c.ux*dCap, y = -v[1]-c.uy*dCap;
            const float frottement = x*x+y*y < .08f*.08f ? .94f : .68f;
            repartir(x,y,c.ux,c.uy,inertieZ);
            x += c.fx; y += c.fy;
            limiter(x, y, frottement*c.impulsion);
            v[0] += x-c.fx;
            v[1] += y-c.fy;
            dCap += ((x-c.fx)*c.ux + (y-c.fy)*c.uy)/inertieZ;
            c.fx = x; c.fy = y;
        }
    }
    for (const auto& c : contacts) if (c.impulsion>0) pressions.push_back({c.x,c.y,c.impulsion});
    const float portee = std::clamp(charge/(G*dt), 0.f, 1.f);
    e.appui = std::lerp(e.appui, portee, .28f);
}

float Flottaison::sonderCoque() {
    // Une lecture par pas, sur la pose atteinte. Le sillage voit le contact
    // immédiatement et les efforts sont prêts pour le pas qui suit.
    contacts.clear();
    float deplace = 0, choc = 0;
    momentR = momentT = 0;
    assise = -std::numeric_limits<float>::infinity();
    const bool sec = e.immersion < .00001f;
    const Point projection = brasTangage(e, cosCap, sinCap);
    const float centreZ = e.position[2] + centreX*e.axeX[2];
    for (auto c : colonnes) {
        const Point p = monde(c.bas);
        const Sol sol = sonder(d.fond, p[0], p[1]);
        const float dz = p[2]-centreZ;
        const float ecart = p[2]-sol.z;
        assise = std::max(assise, sol.z-dz);
        const float x = c.bas[0]-centreX, y = c.bas[1], z = c.bas[2];
        const float brasR = y*e.axeZ[2] - z*e.axeY[2];
        const float brasT = scalaire(projection, {x,y,z});
        const float rx = y*e.axeZ[0] - z*e.axeY[0], ry = y*e.axeZ[1] - z*e.axeY[1];
        if (ecart < .16f) {
            // Variation de la garde au sol quand le point tourne sur une pente.
            const float ux = e.position[1]+centreX*e.axeX[1]-p[1];
            const float uy = p[0]-e.position[0]-centreX*e.axeX[0];
            contacts.push_back({ecart, sol.dx, sol.dy, brasR - sol.dx*rx - sol.dy*ry,
                                brasT + dz*(sol.dx*cosCap + sol.dy*sinCap), -sol.dx*ux-sol.dy*uy,
                                p[0], p[1], ux, uy});
        }

        // Les deux trains de houle parcourent le bassin à l'heure de la scène.
        // Leur amplitude décroît à l'approche du sable. Une colonne ne déplace
        // que l'eau comprise entre le fond, le bordé et la surface libre.
        if (p[2] > d.eau + 4*d.houle/3 || sol.z >= d.eau) continue;
        const Point vitessePoint = sec ? vitesseEn(p) : Point{};
        const auto onde = lireHoule(d, heure, p[0], p[1], sol.z, sec ? &vitessePoint : nullptr);
        const float haut = std::min(onde.z, p[2]+e.axeZ[2]*(c.haut-z));
        const float bas = std::max(sol.z, p[2]);
        if (haut <= bas) continue;
        const float dv = c.aire*(haut-bas)/e.axeZ[2];
        deplace += dv;
        momentR += dv*y;
        momentT += dv*x;
        if (sec) choc = std::max(choc, onde.vitesse - vitessePoint[2]);
    }
    support = std::max(d.eau, assise);
    e.immersion = deplace/volume;
    if (!sec || e.immersion < .00001f) return 0;
    e.impact = std::max(e.impact, choc);
    return choc;
}

void Flottaison::pas(float dt) {
    auto& v = e.vitesse;
    const float vxAvant=v[0], vyAvant=v[1];
    const float avant = cosCap*v[0] + sinCap*v[1], travers = cosCap*v[1] - sinCap*v[0];
    const float eau = std::min(1.f, e.immersion*2);
    // Même densité à bord et sous la quille. L'immersion publiée reste rapportée
    // au volume à vide. Le poids excentré n'exerce plus de couple en chute libre.
    const float masse = volume + e.eauABord, part = volume/masse;
    const float charge = e.saisi && cible[2] != 0 ? 1.f : std::min(1.f, e.immersion*part+e.appui);
    float az = G*(e.immersion*part-1);
    // Les moments de la poussée et de l'eau embarquée sont tous deux ramenés
    // au plan local de flottaison. Projeter leurs bras comme ceux des contacts.
    const Point moments{momentT-charge*eauT, momentR-charge*eauR, 0};
    float ar = G*e.axeZ[2]*moments[1]/(masse*inertieX);
    float at = G*scalaire(brasTangage(e, cosCap, sinCap), moments)/(masse*inertieY);
    float ax = 0, ay = 0, lacet = 0;
    if (e.saisi) {
        const Point p = prise();
        const float centreZ = e.position[2] + centreX*e.axeX[2];
        // La cible agit sur le point pris, sans modifier directement la pose.
        float vx = 10*(cible[0]-p[0]), vy = 10*(cible[1]-p[1]);
        limiter(vx, vy, 3.65f);
        // La traction est appliquée au point tenu. Au milieu, la main translate
        // surtout la coque. Aux extrémités, une traction de travers la fait virer.
        const float ux = e.position[1]+centreX*e.axeX[1]-p[1];
        const float uy = p[0]-e.position[0]-centreX*e.axeX[0];
        const auto vp = vitesseEn(p);
        ax = 23*part*(vx-vp[0]);
        ay = 23*part*(vy-vp[1]);
        repartir(ax,ay,ux,uy,inertieZ);
        limiter(ax, ay, 27*part);
        lacet = (ux*ax+uy*ay)/inertieZ;
        const float bras = std::clamp(ancre[2], -.25f, .43f);
        ar -= .26f*bras*(ay*cosCap-ax*sinCap);
        at -= .14f*bras*(ax*cosCap+ay*sinCap);
        if (cible[2] > 0) {
            // Une levée est relative au niveau qui porte la coque ici. Le même
            // geste peut donc la reprendre à sec et la redéposer en pleine eau.
            const float leve = std::min(1.f, cible[2]/.10f);
            const float vz = std::clamp(8*(support+cible[2]-centreZ), -2.2f, 2.6f);
            az = std::lerp(az, std::clamp(19*part*(vz-v[2]), -G, 18.f*part), leve);
            const float r = std::clamp(.42f*ancre[1], -.17f, .17f);
            const float t = std::clamp(.10f*(ancre[0]-centreX), -.14f, .14f);
            ar += leve*(38*(r-roulis)-8*dRoulis);
            at += leve*(36*(t-tangage)-8*dTangage);
        } else if (cible[2] < 0 && assise < d.eau) {
            // Pousser au lieu de tirer. La prise près du plat-bord fait gîter
            // la coque de ce côté. L'appui du sable arrête la descente et la
            // résistance croissante de l'eau réduit la course du centre.
            const float course = -cible[2];
            const float pousse = std::min(1.f, course/.10f);
            const float but = std::max(assise, d.eau - course/(1 + .6f*course));
            const float vz = std::clamp(10*(but-centreZ), -2.35f, 2.1f);
            az = std::lerp(az, std::clamp(23*(vz-v[2]), -22.f, 22.f), pousse);
            const float r = std::clamp(-1.16f*course*ancre[1], -.27f, .27f);
            const float t = std::clamp(-.21f*course*(ancre[0]-centreX), -.19f, .19f);
            ar += pousse*(82*(r-roulis)-11*dRoulis);
            at += pousse*(70*(t-tangage)-10*dTangage);
        }
    }

    // La coque chasse davantage d'eau en travers que dans l'axe de la quille.
    // Les freins implicites restent dissipatifs même lors d'une rentrée rapide.
    const float longitudinal = avant/(1 + dt*eau*(.78f + .56f*std::abs(avant)));
    const float lateral = travers/(1 + dt*eau*(2.45f + 1.65f*std::abs(travers)));
    v[0] = cosCap*longitudinal - sinCap*lateral + dt*ax;
    v[1] = sinCap*longitudinal + cosCap*lateral + dt*ay;
    v[2] = (v[2] + dt*az)/(1 + dt*eau*(4.6f + 3.2f*std::abs(v[2])));
    dRoulis = (dRoulis + dt*ar)/(1 + dt*(.42f + 2.75f*eau + 11*e.appui));
    dTangage = (dTangage + dt*at)/(1 + dt*(.42f + 5.85f*eau + 11*e.appui));
    dRoulis = std::clamp(dRoulis, -1.65f, 1.65f);
    dTangage = std::clamp(dTangage, -1.25f, 1.25f);
    // La résistance transversale agit aussi aux extrémités d'une coque en
    // rotation. L'air seul oppose une résistance bien plus faible.
    const float frein = .36f + eau*(2.45f + 1.65f*std::sqrt(inertieZ)*std::abs(dCap));
    dCap = (dCap + dt*lacet)/(1 + dt*frein);
    appuyer(dt);
    dCap = std::clamp(dCap,-1.85f,1.85f);
    deplacer(dt);
    e.position[2] += dt*v[2];
    incliner(dt);
    pivoter(dt);
    heure += PAS;
    const float choc = sonderCoque();
    if (!attaches.empty()) balancer(dt);
    if (!d.cale.empty()) {
        // Une rotation seule ne change pas la vitesse du centre dans le monde.
        const float axCale = (cosCap*(v[0]-vxAvant)+sinCap*(v[1]-vyAvant))/dt;
        const float ayCale = (cosCap*(v[1]-vyAvant)-sinCap*(v[0]-vxAvant))/dt;
        embarquer(dt, choc, axCale, ayCale);
    }
}

void Flottaison::avancer(double secondes) {
    e.impact = 0;
    if (!actif() || !std::isfinite(secondes) || secondes <= 0) return;
    // Compter les pas avant de les jouer évite une dérive de l'horloge lors
    // d'un rattrapage. Une même durée produit le même nombre de pas.
    const double nombre = std::floor((reste + secondes)/PAS + 1.e-10);
    if (nombre > std::numeric_limits<int>::max()) return;
    reste += secondes - nombre*PAS;
    for (int i = 0; i < int(nombre); ++i) pas(float(PAS));
}

}  // namespace sm
