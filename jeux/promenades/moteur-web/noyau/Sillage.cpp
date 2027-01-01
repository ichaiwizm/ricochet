#include "Sillage.hpp"
#include "Houle.hpp"
#include <algorithm>
#include <cmath>

namespace sm {
namespace {
constexpr float DT = 1.f/60;
float saturation(float a) { return std::clamp(a,0.f,1.f); }
float mix(float a, float b, float t) { return a+(b-a)*t; }
}  // namespace

void Sillage::ouvrir(const Flottaison& coque) {
    const auto& d = coque.bassinInitial();
    const float largeur = std::max(d.limites.xmax-d.limites.xmin,d.limites.ymax-d.limites.ymin);
    // Au moins 6 cm par case, propagation explicite stable même en eau profonde.
    maille = std::max(.06f,largeur/250.f);
    n = 3+int(std::ceil(largeur/maille));
    x = d.limites.xmin-maille;
    y = d.limites.ymin-maille;
    fond.assign(n*n,{}); eau.assign(n*n,{}); phases.resize(n*n);
    const auto temps=houle::instant(coque.temps());
    for (int j=1; j<n-1; ++j) for (int i=1; i<n-1; ++i) {
        const float u=x+i*maille, v=y+j*maille;
        if (u>d.limites.xmax || v>d.limites.ymax) continue;
        const float profondeur = coque.profondeur(u,v);
        if (profondeur<=0) continue;
        bool libre = true;
        for (auto r : d.quais) if (u>=r.xmin && u<=r.xmax && v>=r.ymin && v<=r.ymax) { libre=false; break; }
        if (!libre) continue;
        auto& f = fond[j*n+i];
        f.part=houle::part(profondeur);
        phases[j*n+i]=houle::lieu(u,v,d.houle*f.part);
        f.voile=houle::ecart(phases[j*n+i],temps);
        eau[j*n+i].hauteur=f.voile;
    }
    empreinte(coque);
    for (auto& f : fond) f.precedent=f.chasse;
    vol.clear(); sable.assign(d.fond.hauteurs.size(),{});
    ecoule.assign(d.dalots.size(),0);
    choc=0;
    echantillon=heure=coque.temps();
}

// Section du bordé à hauteur d'eau. Contrairement à un disque centré sur le
// bateau, cette empreinte se raccourcit et se décale sous le vent quand il gîte.
void Sillage::empreinte(const Flottaison& coque) {
    const auto& d=coque.bassinInitial();
    const auto& e=coque.etat();
    const auto& couples=d.couples;
    const auto& p=e.position;
    const float rayon=std::max(std::abs(couples.front().x),std::abs(couples.back().x))+
        std::max_element(couples.begin(),couples.end(),[](auto a,auto b){return a.demiMax<b.demiMax;})->demiMax+.4f;
    if (p[2]-rayon>d.eau) return;
    auto indice=[&](float v){return std::clamp(int(v/maille),1,n-2);};
    const int l=indice(p[0]-x-rayon), r=indice(p[0]-x+rayon);
    const int b=indice(p[1]-y-rayon), h=indice(p[1]-y+rayon);
    for (int j=b; j<=h; ++j) for (int i=l; i<=r; ++i) {
        auto& f=fond[j*n+i]; if (!f.part) continue;
        auto& s=eau[j*n+i];
        const float dx=x+maille*i-p[0], dy=y+maille*j-p[1];
        const float dz=d.eau+f.voile-p[2];
        auto local=[&](const Flottaison::Point& v){return dx*v[0]+dy*v[1]+dz*v[2];};
        const float a=local(e.axeX);
        if (a<couples.front().x || a>couples.back().x) continue;
        auto sup=std::lower_bound(couples.begin()+1,couples.end(),a,[](auto c,float q){return c.x<q;});
        const auto& bas=sup[-1];
        const float t=(a-bas.x)/(sup->x-bas.x);
        const float quille=mix(bas.zQuille,sup->zQuille,t), haut=mix(bas.zPlatBord,sup->zPlatBord,t);
        const float largeur=mix(bas.demiMax,sup->demiMax,t), z=local(e.axeZ);
        // La ligne visible suit aussi la ride renvoyée par la plage. La
        // chasse d'eau reste mesurée sur la houle incidente, sinon une ride
        // réveillerait elle-même une nouvelle impulsion sous la coque.
        const float visible=z+s.onde*std::min(1.f,3*f.part)*e.axeZ[2];
        if (std::max(z,visible)<quille || largeur<.001f) continue;
        const float ordonnee=std::abs(local(e.axeY));
        const float niveau=saturation((visible-quille)/(haut-quille));
        const float v=ordonnee/largeur;
        float bord=std::sqrt(niveau), couche=std::min(v*v,1.f);
        if (!d.profil.empty()) {
            float dernierZ=0, dernierB=0;
            for (auto point : d.profil) {
                if (niveau>=dernierZ && niveau<=point[0] && point[0]>dernierZ)
                    bord=mix(dernierB,point[1],(niveau-dernierZ)/(point[0]-dernierZ));
                if (v>=dernierB && v<=point[1] && point[1]>dernierB)
                    couche=mix(dernierZ,point[0],(v-dernierB)/(point[1]-dernierB));
                dernierZ=point[0]; dernierB=point[1];
            }
        }
        const float ecart=ordonnee-bord*largeur;
        // Le fond sec de la cale est masqué par le bois. Lorsque la mer
        // franchit le plat-bord, elle redevient visible par-dessus la coque.
        if (visible>=quille && visible<haut)
            s.bord=std::max(ecart,std::max(couples.front().x-a,a-couples.back().x));
        f.chasse=std::max(0.f,std::min(z,haut)-mix(quille,haut,couche));
        if (std::abs(ecart)<.092f) {
            // Les deux extrémités d'une coque qui vire ne chassent pas la même eau.
            const auto v=coque.vitesseEn({x+maille*i,y+maille*j,d.eau+f.voile});
            const float allure=saturation(.36f*std::hypot(v[0],v[1])+.25f*std::abs(v[2]));
            f.apport=(1-std::abs(ecart)/.092f)*allure*std::sqrt(f.part);
        }
    }
}

void Sillage::relever(const Flottaison& coque) {
    const float dt=float(coque.temps()-echantillon);
    if (dt<=0) return;
    echantillon=coque.temps();
    const auto& e=coque.etat();
    for (size_t i=0; i<ecoule.size(); ++i) ecoule[i]+=dt*e.debits[i];
    for (auto a : coque.appuis()) marquer(coque,a.x,a.y,a.impulsion,0);
    choc=std::max(choc,e.impact);
    if (coque.temps()+1.e-9 < heure+1./60.) return;
    heure=coque.temps();
    const auto temps=houle::instant(heure);
    for (int j=1; j<n-1; ++j) for (int i=1; i<n-1; ++i) {
        const int k=j*n+i;
        auto& f=fond[k];
        if (!f.part) continue;
        f.voile=houle::ecart(phases[k],temps);
        f.precedent=f.chasse;
        f.chasse=0; f.apport=0;
        eau[k].bord=1;
    }
    empreinte(coque);
    // Le sable mouillé pâlit plus vite que le creux laissé par la quille.
    for (auto& g : sable) {
        g.humide=std::max(0.f,g.humide-DT/18);
        g.tasse=std::max(0.f,g.tasse-DT/74);
    }
    ruisseler(coque,DT);
    // Les flux de deux voisins sont opposés. Les marches et la plage à sec ne
    // laissent passer aucun flux. La vitesse décroît dans les petits fonds.
    const float c=std::pow(1.86f*DT/maille,2.f);
    for (int k=n+1; k<n*(n-1)-1; ++k) {
        auto& f=fond[k];
        if (!f.part) continue;
        const float h=eau[k].onde;
        auto flux=[&](int a){return std::min(fond[a].part,f.part)*(eau[a].onde-h);};
        const float voisins=flux(k-1)+flux(k+1)+flux(k-n)+flux(k+n);
        f.vitesse=(f.vitesse+c*voisins)*(.92f+.051f*f.part);
    }
    for (int k=n+1; k<n*(n-1)-1; ++k) {
        auto& f=fond[k];
        if (!f.part) continue;
        auto& s=eau[k];
        const float chasse=(f.chasse-f.precedent)*f.part;
        s.onde=std::clamp(s.onde+f.vitesse+.31f*chasse,-.15f,.15f);
        s.hauteur=f.voile+s.onde*std::min(1.f,3*f.part);
        const float brisure=saturation((std::abs(f.vitesse)-.003f)*43.f);
        s.ecume=std::max({.944f*s.ecume, f.apport, brisure, saturation(7.f*std::abs(chasse))});
    }
}
}  // namespace sm
