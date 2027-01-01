#include "Flottaison.hpp"
#include "Houle.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

namespace sm {
namespace {

using std::size_t;
using Cale = std::vector<Flottaison::Section>;

// Chaque coupe représente deux demi-intervalles longitudinaux. Le dessin
// fournit la paroi intérieure, indépendamment du profil extérieur de la quille.
float pasCoupe(const Cale& cale, size_t i) {
    return .5f*(cale[std::min(i+1, cale.size()-1)].x - cale[i ? i-1 : 0].x);
}

struct Nappe {
    double volume = 0, aire = 0;     // m³ et dérivée du volume par rapport au niveau (m²)
    double roulis = 0, tangage = 0; // moments de volume par rapport à la coque (m⁴)
};

// Trancher le fond par le plan libre. Entre deux sommets, l'épaisseur mouillée
// est linéaire : intégrer le trapèze ou le triangle restant jusqu'à la paroi.
// Inverser le signe de dx retranche la partie au-dessus du plat-bord.
void bande(Nappe& n, float dx, float a, float b, float ha, float hb) {
    if (ha <= 0 && hb <= 0) return;
    if (ha < 0) { a += (b-a)*ha/(ha-hb); ha = 0; }
    if (hb < 0) { b += (a-b)*hb/(hb-ha); hb = 0; }
    const double aire = dx*std::abs(b-a);
    const double v = .5*aire*(ha+hb);
    n.aire += aire;
    n.volume += v;
    n.roulis += a*v + aire*(b-a)*(ha+2*hb)/6;
}

Nappe mesurer(const Flottaison::Donnees& d, float niveau, float px, float py, float centre) {
    const auto& cale = d.cale;
    Nappe n;
    for (size_t i = 0; i < cale.size(); ++i) {
        const auto& c = cale[i];
        const float h = niveau + px*c.x;
        const auto [bord, haut] = c.paroi.front();
        const float fond = c.paroi.back()[1] + d.plancher;
        if (h + std::abs(py)*bord <= fond) continue;
        const float dx = pasCoupe(cale, i);
        const double avant = n.volume;
        for (float cote : {-1.f, 1.f}) {
            float a = 0, ha = h-fond;
            for (size_t j = c.paroi.size()-1; j > 0; --j) {
                const float b = cote*c.paroi[j-1][0], z = c.paroi[j-1][1];
                // Conserver l'angle exact du flanc là où le plancher le rejoint.
                if (c.paroi[j][1] < fond && z > fond) {
                    const float t = (fond-c.paroi[j][1])/(z-c.paroi[j][1]);
                    const float y = std::lerp(a, b, t), hy = h+py*y-fond;
                    bande(n, dx, a, y, ha, hy);
                    a = y;
                    ha = hy;
                }
                const float hb = h + py*b - std::max(fond,z);
                bande(n, dx, a, b, ha, hb);
                a = b;
                ha = hb;
            }
        }
        bande(n, -dx, -bord, bord, h-py*bord-haut, h+py*bord-haut);
        n.tangage += (n.volume-avant)*(c.x-centre);
    }
    return n;
}

// Premier mode de ballottement d'une nappe de profondeur h sur la longueur L.
// Même dispersion que les réservoirs de Feu. Les bancs et membrures dissipent
// l'oscillation. La pente est dans le repère du bateau, donc opposée à sa gîte.
void ballotter(float& pente, float& vitesse, float but, float longueur, float h,
               float gravite, float limite, float dt) {
    const float k = std::numbers::pi_v<float>/longueur;
    const float w2 = std::min(gravite*k*std::tanh(k*h), .25f/(dt*dt));
    const float frein = .6f + .46f*std::sqrt(w2);
    vitesse = (vitesse + dt*w2*(but-pente))/(1+dt*frein);
    pente += dt*vitesse;
    if (std::abs(pente) > limite) {
        pente = std::copysign(limite, pente);
        vitesse = 0;
    }
}

}  // namespace

bool Flottaison::preparerCale() {
    if (d.cale.empty()) return d.dalots.empty();
    if (d.cale.size() < 2 || d.cale.size() > 256 || d.dalots.size() > 32 ||
        (!d.dalots.empty() && (!std::isfinite(d.largeurDalot) || d.largeurDalot <= 0 ||
                               !std::isfinite(d.hauteurDalot) || d.hauteurDalot <= 0)) ||
        !std::isfinite(d.plancher) || d.plancher < 0) return false;
    float precedent = -std::numeric_limits<float>::infinity();
    float bordBas = std::numeric_limits<float>::infinity();
    fondCale = bordBas;
    for (const auto& c : d.cale) {
        if (!std::isfinite(c.x) || c.x <= precedent || c.x < d.couples.front().x-.001f ||
            c.x > d.couples.back().x+.001f || c.paroi.size() < 2 || c.paroi.size() > 128) return false;
        precedent = c.x;
        float y = std::numeric_limits<float>::infinity(), z = y;
        for (auto p : c.paroi) {
            if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || p[0] < 0 || p[0] > y || p[1] > z) return false;
            y = p[0];
            z = p[1];
        }
        if (y != 0 || z+d.plancher >= c.paroi.front()[1]) return false;
        fondCale = std::min(fondCale, z+d.plancher);
        bordBas = std::min(bordBas, c.paroi.front()[1]);
        largeurCale = std::max(largeurCale, 2*c.paroi.front()[0]);
    }
    for (auto& a : d.dalots) for (auto p : {a.seuil,a.sortie}) {
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) ||
            p[0] < d.cale.front().x || p[0] > d.cale.back().x) return false;
    }
    // Garder une réserve de flottabilité. La charge retenue se limite à 26 %
    // du déplacement à vide ou au premier tiers de la hauteur intérieure.
    // Au-delà, l'eau qui recouvre le canot continue de faire partie de la mer.
    const double place = mesurer(d, std::lerp(fondCale, bordBas, .35f), 0, 0, centreX).volume;
    if (!std::isfinite(place) || place < 1.e-6 || largeurCale <= 0) return false;
    capacite = std::min(.26f*volume, float(place));
    e.niveau = fondCale;
    e.debits.resize(d.dalots.size());
    e.clapets.resize(d.dalots.size());
    return true;
}

void Flottaison::niveler() {
    if (e.eauABord <= 0) {
        e.niveau = fondCale;
        e.penteX = e.penteY = dPenteX = dPenteY = eauR = eauT = 0;
        return;
    }
    // Newton avec encadrement pour les premières gouttes ou un déplacement
    // brutal de la nappe. Le niveau précédent est généralement déjà très proche.
    float bas = std::numeric_limits<float>::infinity(), haut = -bas;
    for (const auto& c : d.cale) {
        const float travers = std::abs(e.penteY)*c.paroi.front()[0];
        bas = std::min(bas, c.paroi.back()[1]+d.plancher-e.penteX*c.x-travers);
        haut = std::max(haut, c.paroi.front()[1]-e.penteX*c.x+travers);
    }
    float z = std::clamp(e.niveau, bas, haut);
    for (int i = 0; i < 22; ++i) {
        const auto n = mesurer(d, z, e.penteX, e.penteY, centreX);
        e.niveau = z;
        eauR = float(n.roulis);
        eauT = float(n.tangage);
        const double erreur = e.eauABord - n.volume;
        if (std::abs(erreur) <= 1.e-9 + 1.e-6*e.eauABord) break;
        if (erreur < 0) haut = z; else bas = z;
        const float suivant = n.aire > 0 ? z + float(erreur/n.aire) : z;
        z = suivant > bas && suivant < haut ? suivant : (bas+haut)*.5f;
    }
}

void Flottaison::embarquer(float dt, float choc, float ax, float ay) {
    std::fill(e.debits.begin(), e.debits.end(), 0.f);
    // Le battant retombe de lui-même. Une pression sous la lame soulève le
    // battant mouillé, sans ouvrir son voisin. Sa taille règle sa réponse.
    const float reponse = d.dalots.empty() ? 0.f : 1-std::exp(-dt*std::sqrt(1.5f*G/d.hauteurDalot));
    for (float& angle : e.clapets) angle *= 1-reponse;
    // Au contact, une gerbe monte puis retombe sous son propre poids. Seule
    // la fraction qui franchit réellement le plat-bord peut atteindre la cale.
    if (choc > 0) {
        origineJet = e.position;
        jet = 0;
        vitesseJet = .88f*choc;
    }
    const float longueur = d.cale.back().x-d.cale.front().x;
    float gerbe = 0;
    if (jet > 0 || vitesseJet > 0) {
        jet += (vitesseJet-.5f*G*dt)*dt;
        vitesseJet -= G*dt;
        if (jet <= 0) jet = vitesseJet = 0;
        // Le bateau peut quitter la gerbe latéralement avant qu'elle retombe.
        const float dx = e.position[0]-origineJet[0], dy = e.position[1]-origineJet[1];
        const float x = (dx*cosCap+dy*sinCap)/longueur, y = (dy*cosCap-dx*sinCap)/largeurCale;
        gerbe = jet*std::max(0.f, 1-x*x-y*y);
    }
    float flux = 0, avant = 0, travers = 0;
    if (e.eauABord < capacite) {
        for (size_t i = 0; i < d.cale.size(); ++i) {
            const auto& c = d.cale[i];
            const auto [y, z] = c.paroi.front();
            for (float cote : {-1.f, 1.f}) {
                const auto p = monde({c.x, cote*y, z});
                if (p[2] >= d.eau + 4*d.houle/3 + gerbe) continue;
                const float fond = profondeur(p[0], p[1]);
                if (fond <= 0) continue;
                const float h = surface(p[0], p[1]) - p[2];
                // Déversoir à seuil libre. La gerbe est beaucoup moins dense
                // qu'une lame continue et garde moins d'élan dans les hauts-fonds.
                const float lame = std::max(0.f, h);
                const float pointe = std::max(0.f, h + gerbe*houle::part(fond));
                const float q = .4f*std::sqrt(2*G)*pasCoupe(d.cale,i) *
                    std::lerp(lame*std::sqrt(lame), pointe*std::sqrt(pointe), .16f);
                flux += q;
                avant += q*(c.x-centreX);
                travers += q*cote;
            }
        }
    }
    const float ajoute = std::min(capacite-e.eauABord, dt*flux);
    e.eauABord += ajoute;
    if (e.eauABord <= 0) return;
    const float px = -e.axeX[2]/e.axeZ[2], py = -e.axeY[2]/e.axeZ[2];
    if (ajoute > 0) {
        // La première lame arrive d'un côté précis, les suivantes se mélangent.
        const float part = ajoute/e.eauABord;
        e.penteX = std::lerp(e.penteX, px+.20f*avant/(flux*longueur), part);
        e.penteY = std::lerp(e.penteY, py+.15f*travers/flux, part);
    }
    // L'étendue moyenne reste indépendante de la phase de la vague. Le fond
    // se relève aux deux bouts et les flancs se resserrent sous les bancs.
    const float l = .76f*longueur, b = .74f*largeurCale;
    const float h = std::max(.012f, e.eauABord/(l*b));
    ballotter(e.penteX, dPenteX, px-ax/G, l, h, G, .26f, dt);
    ballotter(e.penteY, dPenteY, py-ay/G, b, h, G, .48f, dt);
    niveler();

    // Les clapets s'ouvrent quand la quille émerge. Le débit dépend de la
    // part mouillée du seuil intérieur et de la dénivellation jusqu'à la sortie.
    const float ouverture = std::max(0.f, 1-e.immersion/.5f);
    if (ouverture <= 0 || d.dalots.empty()) return;
    float debit = 0;
    for (size_t i = 0; i < d.dalots.size(); ++i) {
        const auto& a = d.dalots[i];
        const float lame = e.niveau + e.penteX*a.seuil[0] + e.penteY*a.seuil[1] - a.seuil[2];
        if (lame <= 0) continue;
        const auto p = monde(a.sortie);
        if (p[2] <= std::max(surface(p[0],p[1]),d.eau-profondeur(p[0],p[1]))) continue;
        const float charge = monde(a.seuil)[2]+lame*e.axeZ[2]-p[2];
        if (charge <= 0) continue;
        const float hauteur = std::min(d.hauteurDalot,lame);
        // Une plaque de laiton de 3 mm oppose le poids d'environ 25 mm d'eau.
        // La pression ne porte que sur la hauteur effectivement mouillée.
        const float poussee = ouverture*charge*hauteur/d.hauteurDalot;
        e.clapets[i] += reponse*std::min(1.43f,std::atan2(poussee,.025f));
        const float aire = d.largeurDalot*hauteur*std::sin(e.clapets[i]);
        e.debits[i] = ouverture*.78f*aire*std::sqrt(2*G*charge);
        debit += e.debits[i];
    }
    if (debit <= 0) return;
    const float sortie = std::min(e.eauABord, debit*dt);
    if (sortie < debit*dt)
        for (float& q : e.debits) q *= sortie/(debit*dt);
    e.eauABord -= sortie;
    niveler();
}

}  // namespace sm
