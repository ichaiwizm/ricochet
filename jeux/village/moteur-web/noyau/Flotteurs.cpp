#include "Flottaison.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace sm {
namespace {
using Point=Flottaison::Point;
float produit(Point a,Point b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
Point difference(Point a,Point b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
Point croix(Point a,Point b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
bool fini(Point p) { return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]); }
}  // namespace

bool Flottaison::preparerFlotteurs() {
    if (d.flotteurs.size()>32) return false;
    attaches.resize(d.flotteurs.size());
    e.flotteurs.resize(attaches.size());
    for (std::size_t i=0; i<attaches.size(); ++i) {
        const auto& f=d.flotteurs[i];
        if (!fini(f.pivot) || !fini(f.axe) || std::abs(produit(f.axe,f.axe)-1)>1.e-4f ||
            f.centres.empty() || f.centres.size()>128 || !std::isfinite(f.butee) ||
            f.butee<=0 || f.butee>std::numbers::pi_v<float> || !std::isfinite(f.densite) ||
            f.densite<=0 || !std::isfinite(f.rayon) || f.rayon<=0) return false;
        for (auto p:f.centres) if (!fini(p)) return false;
        attaches[i].centres=f.centres;
        attaches[i].vitesse=vitesseEn(monde(f.pivot));
    }
    return true;
}

void Flottaison::placerFlotteur(std::size_t i, float angle) {
    e.flotteurs[i]=angle;
    const auto& f=d.flotteurs[i];
    const float s=std::sin(angle), c=std::cos(angle);
    for (std::size_t k=0; k<f.centres.size(); ++k) {
        const Point p=difference(f.centres[k],f.pivot);
        const Point v=croix(f.axe,p);
        const float h=produit(f.axe,p)*(1-c);
        auto& q=attaches[i].centres[k];
        for (int j=0; j<3; ++j) q[j]=f.pivot[j]+c*p[j]+s*v[j]+f.axe[j]*h;
    }
}

void Flottaison::balancer(float dt) {
    for (std::size_t i=0; i<attaches.size(); ++i) {
        const auto& f=d.flotteurs[i];
        auto& a=attaches[i];
        const Point vitesse=vitesseEn(monde(f.pivot));
        Point effort=difference(a.vitesse,vitesse);
        a.vitesse=vitesse;
        for (auto& v:effort) v/=dt;
        effort[2]-=G;
        const Point local{produit(effort,e.axeX),produit(effort,e.axeY),produit(effort,e.axeZ)};
        // Corps suspendu aux deux points où les courroies quittent le bord.
        // Chaque section reçoit son poids et sa propre poussée d'Archimède.
        float moment=0, inertie=0, mouille=0;
        for (auto p:a.centres) {
            const Point q=monde(p);
            const auto bras=croix(f.axe,difference(p,f.pivot));
            const float hauteur=bras[0]*e.axeX[2]+bras[1]*e.axeY[2]+bras[2]*e.axeZ[2];
            const float fond=profondeur(q[0],q[1]);
            const float h=surface(q[0],q[1])-q[2];
            const float part=fond>0 ? std::clamp(.5f+.5f*h/f.rayon,0.f,1.f) : 0.f;
            const float immersion=part*part*(3-2*part);
            const float sol=std::max(0.f,d.eau-fond+f.rayon-q[2]);
            const float pousse=G*(1000.f/f.densite)*immersion+std::min(5*G,sol*600.f);
            moment+=produit(local,bras)+hauteur*pousse;
            inertie+=produit(bras,bras)+.5f*f.rayon*f.rayon;
            mouille+=immersion;
        }
        mouille/=float(a.centres.size());
        const float frein=1.1f+7.f*mouille;
        a.rotation=std::clamp((a.rotation+dt*moment/inertie)/(1+dt*frein),-7.f,7.f);
        const float ancien=e.flotteurs[i];
        const float angle=std::clamp(ancien+dt*a.rotation,0.f,f.butee);
        if (angle==0 || angle==f.butee) a.rotation=0;
        if (angle==ancien) continue;
        placerFlotteur(i,angle);
        // Le quai et le promeneur limitent aussi le débattement des pièces.
        if (!libre()) { placerFlotteur(i,ancien); libre(); a.rotation=0; }
    }
}

}  // namespace sm
