// Adaptateur pour numpy. Tout le calcul est dans Encre.h, partagé avec l'app.
#include "../../../moteur-web/ombres/Encre.h"
struct MPoint {float x,y,z;};
extern "C" void instant(const JPMouvement* liste,unsigned n,const JPVec4* points,
                        double t,float echelle,JPMobile* resultat) {
    *resultat=jpInstant(liste,n,points,t,echelle);
}
extern "C" void deplacer(const JPMobile* m,unsigned n,const MPoint* p,MPoint* q,
                        const MPoint* normales,MPoint* sortie) {
    for(unsigned i=0;i<n;i++) {
        JPVec4 v{p[i].x,p[i].y,p[i].z,1};
        auto w=jpDeplacer(*m,v);
        q[i]={w.x,w.y,w.z};
        if(normales){
            auto u=jpNormaleMobile(*m,v,{normales[i].x,normales[i].y,normales[i].z,0});
            sortie[i]={u.x,u.y,u.z};
        }
    }
}

// Un tableau de sommets non indexés par pose traversant un bord.
// La copie est consommée immédiatement par l'afficheur.
extern "C" unsigned section(const JPSommet* points,const unsigned* indices,unsigned n,
                            float demi,int axe,int sens,const JPSommet** resultat) {
    thread_local std::vector<JPSommet> sortie;
    sortie.clear();
    jpCoupe::fermer(sortie,points,indices,n,demi,axe,sens);
    *resultat=sortie.data();
    return unsigned(sortie.size());
}
