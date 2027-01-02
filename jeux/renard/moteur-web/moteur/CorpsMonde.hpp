#pragma once
#include "AlluresVillage.hpp"
#include "Encre.h"
#include "Promenade.hpp"
#include "RegardHabitant.hpp"

// Les prises restent dans le fichier du monde, en lecture seule. La maquette,
// les ombres et le pointage partagent les mêmes os pour une image donnée.
class CorpsMonde {
    struct Entete {
        JPUInt objet, sommets, os, images, type, route, aller, attente, retour, fin;
        float cadence, rayon, foulee;
        JPUInt regard[3];
    };
    static_assert(sizeof(Entete)==64);

    struct Acteur {
        AllureVillage allure;
        AllureVillage::Fiche fiche;
        AllureVillage::Pose pose;
        RegardHabitant regard;
        JPUInt numero, os;
        const float* prises;
        const float* route;
    };
    std::vector<Acteur> acteurs;

    static JPVec4 ligne(const float* a, const float* b, float t) {
        return JPVec4{a[0]+t*(b[0]-a[0]), a[1]+t*(b[1]-a[1]),
                a[2]+t*(b[2]-a[2]), a[3]+t*(b[3]-a[3])};
    }

    static void articuler(const Acteur& a, JPRigide* sortie) {
        const auto& p=a.pose;
        const auto* i=a.prises+12*a.os*p.i;
        const auto* j=a.prises+12*a.os*p.j;
        const auto* q0=a.prises+12*a.os*p.q0;
        const auto* q1=a.prises+12*a.os*p.q1;
        const auto rang=[&](size_t k){
            const auto v=ligne(i+k,j+k,p.k);
            if(p.fondu>=1) return v;
            const auto u=ligne(q0+k,q1+k,p.qk);
            return JPVec4{u.x+(v.x-u.x)*p.fondu,u.y+(v.y-u.y)*p.fondu,
                          u.z+(v.z-u.z)*p.fondu,u.w+(v.w-u.w)*p.fondu};
        };
        for(unsigned n=0;n<a.os;n++)
            sortie[n]={rang(n*12),rang(n*12+4),rang(n*12+8)};
    }

public:
    bool disponible() const { return !acteurs.empty(); }
    size_t nombre() const { return acteurs.size(); }
    const AllureVillage::Pose& pose(size_t i) const { return acteurs.at(i).pose; }
    JPUInt numero(size_t i) const { return acteurs.at(i).numero; }

    /// Angle entre le visage et ce point, pour le contrôle du serveur.
    float ecartRegard(size_t i, P3 oeil, const JPAnimationMonde& jeu) const {
        const auto& a=acteurs.at(i);
        const float c=std::cos(a.pose.cap),s=std::sin(a.pose.cap),k=1.f/jeu.poses[a.numero].base.w;
        const float x=oeil.x-a.pose.x,y=oeil.y-a.pose.y;
        return a.regard.ecart(JPVec4{(c*x+s*y)*k,(c*y-s*x)*k,(oeil.z-a.pose.z)*k,1},
                              jeu.articulations.os.data()+jeu.articulations.poses[a.numero].os);
    }

    // Après JPAnimationMonde::charger. Le propriétaire du monde garde le
    // tampon déplié vivant aussi longtemps que les tableaux des mouvements.
    bool ouvrir(const JPMonde& m, const char* octets, JPAnimationMonde& jeu) {
        acteurs.clear();
        jeu.articulations={};
        const auto plage=jeu.suite.peaux;
        if(!plage.nombre) return true;
        if(!octets || plage.nombre<16 || plage.octet>m.longueur ||
            plage.nombre>m.longueur-plage.octet) return false;
        const char* cur=octets+plage.octet;
        const char* fin=cur+plage.nombre;
        if(std::memcmp(cur,"JPCORPS1",8)) return false;
        JPUInt n, pas;
        std::memcpy(&n,cur+8,4); std::memcpy(&pas,cur+12,4);
        cur+=16;
        if(n==0 || n>1024 || n>m.objets.nombre || pas!=sizeof(Entete)) return false;
        JPArticulations tables;
        tables.poses.resize(jeu.poses.size());
        std::vector<Acteur> liste;
        liste.reserve(n);
        for(unsigned k=0;k<n;k++){
            if(size_t(fin-cur)<sizeof(Entete)) return false;
            Entete e;
            std::memcpy(&e,cur,sizeof(e)); cur+=sizeof(e);
            if(e.objet>=m.objets.nombre ||
               !e.sommets || !e.os || e.os>256 || !e.images || e.images>36000 ||
               e.type>2 || e.route!=(e.type==AllureVillage::TRAJET) ||
               !(e.cadence>0 && e.cadence<=240 && e.rayon>=0 && e.rayon<=2 &&
                 e.foulee>=0 && e.foulee<=20) ||
               e.aller>e.images || e.attente>e.images || e.retour>e.images || e.fin>e.images) return false;
            JPObjet o;
            std::memcpy(&o,octets+m.objets.octet+e.objet*sizeof(o),sizeof(o));
            if(o.poses!=1 || o.premierePose>=tables.poses.size() ||
               !jeu.parPose[o.premierePose] || tables.poses[o.premierePose].nombre ||
               o.sommets!=e.sommets || o.premierSommet>m.sommets.nombre ||
               e.sommets>m.sommets.nombre-o.premierSommet) return false;
            const auto& base=jeu.poses[o.premierePose];
            if(!(base.base.w>0 && std::isfinite(base.base.w) && std::isfinite(base.base.x) &&
                 std::isfinite(base.base.y) && std::isfinite(base.base.z) &&
                 std::abs(base.c*base.c+base.s*base.s-1.f)<.001f)) return false;

            const size_t poids=size_t(e.sommets)*sizeof(JPLien);
            const size_t composantes=size_t(12*e.os+4*e.route)*e.images;
            if(poids+composantes*sizeof(float)>size_t(fin-cur)) return false;
            auto& peau=tables.poses[o.premierePose];
            peau={e.sommets,o.premierSommet,JPUInt(tables.liens.size()),JPUInt(tables.os.size())};
            tables.liens.resize(tables.liens.size()+e.sommets);
            std::memcpy(tables.liens.data()+peau.liens,cur,poids); cur+=poids;
            for(size_t j=peau.liens;j<tables.liens.size();j++){
                const auto& l=tables.liens[j];
                if(l.poids[0]+l.poids[1]+l.poids[2]+l.poids[3]!=255 ||
                   *std::max_element(l.os,l.os+4)>=e.os) return false;
            }
            const auto* debut=reinterpret_cast<const float*>(cur);
            for(size_t j=0;j<composantes;j++) if(!(std::abs(debut[j])<10000.f)) return false;
            cur+=composantes*sizeof(float);
            Acteur a{};
            a.fiche={int(e.images),e.cadence,int(e.type),e.rayon,e.foulee,int(e.aller),
                     int(e.attente),int(e.retour),int(e.fin)};
            if(!AllureVillage::valide(a.fiche) || !a.regard.lire(e.regard,e.os)) return false;
            a.numero=o.premierePose; a.os=e.os; a.prises=debut;
            a.route=e.route?debut+12*e.os*e.images:nullptr;
            a.pose.x=base.base.x; a.pose.y=base.base.y; a.pose.z=base.base.z;
            a.pose.cap=std::atan2(base.s,base.c);
            tables.os.resize(tables.os.size()+e.os);
            articuler(a,tables.os.data()+peau.os);
            liste.push_back(a);
        }
        if(cur!=fin) return false;
        acteurs=std::move(liste);
        jeu.articulations=std::move(tables);
        return true;
    }

    bool passage(float x, float y, float rayon) const {
        for(const auto& a:acteurs) if(a.fiche.rayon>0){
            const float dx=x-a.pose.x,dy=y-a.pose.y,r=rayon+a.fiche.rayon;
            if(dx*dx+dy*dy<r*r) return false;
        }
        return true;
    }

    // `interlocuteur` est la pose à qui l'on parle, ou -1.
    void placer(double t, const Promenade& p, JPAnimationMonde& jeu, bool aVelo=false, int interlocuteur=-1) {
        using namespace jpMouvement;
        const P3 yeux=p.vue().oeil;
        for(auto& a:acteurs){
            const auto& o=jeu.poses[a.numero];
            const float cap=std::atan2(o.s,o.c);
            const bool pieton=a.fiche.type==AllureVillage::TRAJET;
            const AllureVillage::Visiteur visiteur{p.corps.x,p.corps.y,p.corps.z,
                std::hypot(p.vitesse.x,p.vitesse.y),p.pied && p.part>.95f && (!aVelo || pieton),interlocuteur==int(a.numero)};
            const auto sol=[&](float x,float y) {
                if(p.passage && !p.passage(x,y,.03f)) return Hauteurs::RIEN;
                return p.sol.en(x,y);
            };
            const auto& q=a.pose=a.allure.avancer(t,a.fiche,o.base.x,o.base.y,o.base.z,cap,visiteur,sol,a.route);
            auto mouvement=rotation(JPVec4{0,0,1,0},JPVec4{},q.cap-cap);
            const JPVec4 delta=jpLocal(o,JPVec4{q.x,q.y,q.z,1});
            mouvement.x.w=delta.x; mouvement.y.w=delta.y; mouvement.z.w=delta.z;
            jeu.mobiles[jeu.parPose[a.numero]-1]={identite(),mouvement,{}};
            auto* os=jeu.articulations.os.data()+jeu.articulations.poses[a.numero].os;
            articuler(a,os);
            if(a.regard.actif()){
                const float c=std::cos(q.cap),s=std::sin(q.cap),k=1.f/o.base.w,x=yeux.x-q.x,y=yeux.y-q.y;
                a.regard.tourner(t,interlocuteur==int(a.numero),p.pied && p.part>.95f,
                                 JPVec4{(c*x+s*y)*k,(c*y-s*x)*k,(yeux.z-q.z)*k,1},a.os,os);
            }
        }
    }
};
