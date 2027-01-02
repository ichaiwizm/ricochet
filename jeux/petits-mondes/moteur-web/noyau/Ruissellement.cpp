#include "Sillage.hpp"
#include "Houle.hpp"
#include <algorithm>
#include <cmath>

namespace sm {

// Le tassement vient de la réaction du fond. Les gouttes tombées à terre
// mouillent ces mêmes grains. Rien ne s'inscrit en dehors du sable émergé.
void Sillage::marquer(const Flottaison& coque,float u,float v,float pression,float gouttes) {
    const auto& d=coque.bassinInitial();
    const auto& f=d.fond;
    if (sable.empty()) return;
    const float a=(u-f.x0)/f.pas, b=(v-f.y0)/f.pas;
    if (a<0 || b<0 || a>=f.nx || b>=f.ny) return;
    const float r=gouttes>0 ? .127f : .092f;
    const int autour=int(std::ceil(r/f.pas));
    const int l=std::max(0,int(a)-autour), h=std::min(f.nx-1,int(a)+autour);
    const int bas=std::max(0,int(b)-autour), haut=std::min(f.ny-1,int(b)+autour);
    const float facteur=f.pas*f.pas/(r*r);
    for (int j=bas; j<=haut; ++j) for (int i=l; i<=h; ++i) {
        const auto k=size_t(j)*f.nx+i;
        if (f.hauteurs[k]<d.eau-.01f) continue;
        const float relief=1-facteur*((a-i)*(a-i)+(b-j)*(b-j));
        if (relief<=0) continue;
        const float poids=relief*relief;
        auto& g=sable[k];
        g.tasse=std::min(1.f,g.tasse+poids*3.2f*pression);
        g.humide=std::min(1.f,g.humide+poids*6800*gouttes);
    }
}

// Après la sortie, l'eau garde sa vitesse propre et celle de l'ouverture.
// La marée ne l'emporte que lorsqu'elle touche effectivement la nappe.
void Sillage::ruisseler(const Flottaison& coque, float dt) {
    constexpr float g=9.81f;
    const auto& d=coque.bassinInitial();
    const auto& e=coque.etat();
    std::erase_if(vol,[&](EauEnVol& a) {
        ++a.age;
        auto& p=a.p;
        auto& v=a.vitesse;
        p[0]+=v[0]*dt; p[1]+=v[1]*dt;
        p[2]+=dt*(v[2]-.5f*g*dt); v[2]-=g*dt;
        const int i=int(std::round((p[0]-x)/maille)), j=int(std::round((p[1]-y)/maille));
        if (i<1 || j<1 || i>=n-1 || j>=n-1 || a.age>120) return true;
        const int k=j*n+i;
        const auto& f=fond[k];
        const float sol=d.eau-coque.profondeur(p[0],p[1]);
        if (p[2]<=sol) {
            if (sol>=d.eau) marquer(coque,p[0],p[1],0,a.volume);
            return true;
        }
        if (p[2]>d.eau+eau[k].hauteur) return false;
        if (f.part>0) {
            // Le creux au point de chute refoule l'eau autour de lui.
            const float baisse=std::min(.006f,a.volume*std::abs(v[2])*.23f/(maille*maille));
            fond[k].vitesse-=baisse;
            fond[k].apport=std::max(fond[k].apport,std::min(1.f,baisse*340));
            for (int q : {k-1,k+1,k-n,k+n}) if (fond[q].part>0) fond[q].vitesse+=.25f*baisse;
        }
        return true;
    });

    for (size_t i=0; i<ecoule.size(); ++i) {
        const float volume=ecoule[i];
        ecoule[i]=0;
        if (volume<=0) continue;
        // La lame de laiton rabat le filet sur la lèvre basse. Lorsqu'elle
        // se relève, l'eau porte plus loin et garde la vitesse du bord.
        auto a=d.dalots[i].sortie;
        a[2]-=.5f*d.hauteurDalot;
        const auto p=coque.monde(a);
        const float vitesse=volume/(dt*d.largeurDalot*d.hauteurDalot);
        const float pente=.64f*e.clapets[i];
        const float lateral=std::copysign(std::sin(pente)*vitesse,a[1]);
        const float chute=std::cos(pente)*vitesse;
        auto v=coque.vitesseEn(p);
        for (int k=0;k<3;++k) v[k]+=lateral*e.axeY[k]-chute*e.axeZ[k];
        vol.push_back({p,v,volume,int(i),0});
    }

    // Une gerbe au premier contact de la quille. Les deux côtés ne plongent
    // pas nécessairement ensemble. Les hauts-fonds en atténuent la portée.
    const float impact=choc;
    choc=0;
    if (impact<.78f) return;
    unsigned rang=0;
    for (const auto& c : d.couples) {
        for (float cote : {-1.f,1.f}) {
            const auto bas=coque.monde({c.x,0,c.zQuille});
            const auto p=coque.monde({c.x,cote*(c.demiMax+.008f),0});
            const float z=coque.surface(p[0],p[1]);
            const float energie=houle::part(coque.profondeur(p[0],p[1]))
                *std::clamp(1.f-(bas[2]-z)/(.058f+.027f*impact),0.f,1.f);
            if (energie<=0) continue;
            const float force=impact*std::sqrt(energie);
            const auto elan=coque.vitesseEn(p);
            // Échantillonnage régulier des volumes, à phases décalées le long
            // du bord. Une même chute donne les mêmes gouttes.
            const int nombre=std::min(5,int(force*1.35f));
            for (int i=0;i<nombre;++i) {
                const float a=2.399963f*float(++rang);
                const float u=std::cos(a), w=std::sin(a);
                const float depart=force*(.21f+.12f*u);
                const float hauteur=force*(.61f+.26f*w);
                const float rayon=std::clamp(.004f+force*(.0028f-.0013f*w),.004f,.027f);
                const float volume=4.18879f*rayon*rayon*rayon;
                Flottaison::Point q{},v{};
                for (int k=0;k<2;++k) {
                    q[k]=p[k]+e.axeX[k]*.065f*u;
                    v[k]=.56f*elan[k]+e.axeY[k]*cote*depart+e.axeX[k]*.103f*force*w;
                }
                q[2]=z+.013f;
                v[2]=hauteur;
                vol.push_back({q,v,volume,-1,0});
            }
        }
    }
}
}  // namespace sm
