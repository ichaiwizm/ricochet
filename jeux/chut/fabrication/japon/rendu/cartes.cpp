// Calculs hors ligne. Les sommets, indices et poses restent ceux de la fiche.
// On remplit deux vues du relief et on teste les verticales réelles des gouttières.
#include "../../../moteur-web/ombres/Encre.h"
#include "../../humains/tiers/meshoptimizer.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstddef>
using namespace std;

struct Point { float x,y,z; };

static Point pose(Point p, const JPPose& t) {
    return {t.base.x+t.base.w*(p.x*t.c-p.y*t.s),
            t.base.y+t.base.w*(p.x*t.s+p.y*t.c), t.base.z+t.base.w*p.z};
}

struct Grille {
    int cote;
    JPVec4 repere;
    float *haut;
    unsigned char *mat;
    const float *sol;
    float *relief;
    Point pixel(Point p) const {
        return {(p.x-repere.x)*(repere.z*cote)-.5f,(p.y-repere.y)*(repere.w*cote)-.5f,p.z};
    }

    void poser(Point a, Point b, Point c, int m) const {
        int x0=max(0, int(ceil(min({a.x,b.x,c.x}))));
        int x1=min(cote-1, int(floor(max({a.x,b.x,c.x}))));
        if (x1<x0) return;
        int y0=max(0, int(ceil(min({a.y,b.y,c.y}))));
        int y1=min(cote-1, int(floor(max({a.y,b.y,c.y}))));
        if (y1<y0) return;
        float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
        float det=bx*cy-cx*by;
        if (abs(det)<1.e-10f) return;
        float inv=1.f/det;
        for(int y=y0; y<=y1; ++y) {
            for(int x=x0; x<=x1; ++x) {
                float u=((x-a.x)*cy-(y-a.y)*cx)*inv;
                float v=(bx*(y-a.y)-by*(x-a.x))*inv;
                if (u<-.00001f || v<-.00001f || u+v>1.00001f) continue;
                float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
                int i=y*cote+x;
                if (z>haut[i]) {
                    haut[i]=z;
                    if(mat) mat[i]=(unsigned char)m;
                }
                if(relief && det>0 && m!=8 && abs(sol[i]-z)<.036f)
                    relief[i]=max(relief[i],z);
            }
        }
    }
};

// Cases de gouttières de 50 cm. Le jet va à la première surface sous l'arête,
// y compris le rebord d'une jarre ou un second toit.
struct Jets {
    const JPGoutte *jets;
    float *pieds;
    int cote;
    JPVec4 repere;
    vector<vector<int>> cellules;
    float f;
    int indice(float x, float y) const {
        int i=int(floor((x-repere.x)*f)), j=int(floor((y-repere.y)*f));
        return (i<0 || j<0 || i>=cote || j>=cote) ? -1 : j*cote+i;
    }
    Jets(const JPGoutte* jets_,int n,float* pieds_,JPVec4 r):
        jets(jets_), pieds(pieds_), cote(n?max(1,int(ceil(2.f/r.z))):0),repere(r),
        cellules(size_t(cote)*cote),f(cote*r.z) {
        for(int i=0;i<n;++i) {
            int k=indice(jets[i].a.x,jets[i].a.y);
            if (k>=0) cellules[k].push_back(i);
        }
    }
    void toucher(Point a,Point b,Point c) {
        if(!cote) return;
        int x0=max(0,int(floor((min({a.x,b.x,c.x})-repere.x)*f)));
        int x1=min(cote-1,int(floor((max({a.x,b.x,c.x})-repere.x)*f)));
        int y0=max(0,int(floor((min({a.y,b.y,c.y})-repere.y)*f)));
        int y1=min(cote-1,int(floor((max({a.y,b.y,c.y})-repere.y)*f)));
        for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
            for(int i:cellules[y*cote+x]) {
                JPVec4 p=jets[i].a;
                float bx=b.x-a.x, by=b.y-a.y, cx=c.x-a.x, cy=c.y-a.y;
                float det=bx*cy-cx*by;
                if (abs(det)<1.e-12f) continue;
                float u=((p.x-a.x)*cy-(p.y-a.y)*cx)/det;
                float v=(bx*(p.y-a.y)-by*(p.x-a.x))/det;
                if(u<0 || v<0 || u+v>1) continue;
                float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
                if (z<p.z-.105f && z>pieds[i]) pieds[i]=z;
            }
        }
    }
};

extern "C" void jpCartes(const Point* positions, int n, const unsigned* indices, int triangles,
                         const unsigned char* encre, const JPPose* poses, int nombre,
                         const JPCartes* cartes, int cote, int coteOmbre,
                         float* dessus, unsigned char* mat, const float* sol, float* relief, float* ombres,
                         const JPGoutte* jets, int nbJets, float* pieds, float penteX, float penteY) {
    Grille toit{cote,cartes->terrain,dessus,mat,sol,relief};
    Grille ombre{coteOmbre,cartes->ombre,ombres,nullptr,nullptr,nullptr};
    Jets eau(jets,nbJets,pieds,cartes->terrain);
    vector<Point> p(n), t(n), s(n);
    for(int k=0;k<nombre;++k) {
        for(int i=0;i<n;++i) {
            Point a=pose(positions[i],poses[k]);
            p[i]=a;
            t[i]=toit.pixel(a);
            s[i]=ombre.pixel({a.x-penteX*a.z,a.y-penteY*a.z,a.z});
        }
        for(int i=0;i<triangles;++i) {
            unsigned a=indices[3*i], b=indices[3*i+1], c=indices[3*i+2];
            int m=encre[4*a];
            toit.poser(t[a],t[b],t[c],m);
            if (m!=8 && m!=13) ombre.poser(s[a],s[b],s[c],m);
            eau.toucher(p[a],p[b],p[c]);
        }
    }
}

extern "C" int jpAlleger(unsigned* resultat, const unsigned* indices, int triangles,
    const float* positions, int n, const float* attr, float etendue, float cible, float limite, int retirer, const unsigned char* verrou, float* erreur) {
    if (triangles<16) return triangles;
    unsigned flags=meshopt_SimplifyLockBorder | meshopt_SimplifySparse | meshopt_SimplifyErrorAbsolute |
                   meshopt_SimplifyPermissive | meshopt_SimplifyPreserveFolds;
    if(retirer) flags|=meshopt_SimplifyPrune;
    // Normale, couleur, matière. Le poids ramené au bloc garde la même valeur en mètres.
    float inv=1.f/max(.001f,etendue);
    float poids[]={.0012f*inv,.0012f*inv,.0012f*inv,.009f*inv,.009f*inv,.009f*inv,.032f*inv};
    size_t r=meshopt_simplifyWithAttributes(resultat,indices,size_t(3)*triangles,
        positions,n,12,attr,28,poids,7,verrou,3*size_t(triangles*cible),limite,flags,erreur);
    return int(r/3);
}

// Échantillon au centre des cases de marche, indépendant du lissage de la pluie.
extern "C" void jpDessus(const Point* positions, int n, const unsigned* indices, int triangles,
                         const JPPose* poses, int nombre, const JPCartes* cartes, int cote, float* dessus) {
    Grille g{cote,cartes->terrain,dessus,nullptr,nullptr,nullptr};
    vector<Point> p(n);
    for(int k=0;k<nombre;++k){
        for(int i=0;i<n;++i) p[i]=g.pixel(pose(positions[i],poses[k]));
        for(int i=0;i<triangles;++i){
            const auto* f=indices+3*i;
            g.poser(p[f[0]],p[f[1]],p[f[2]],0);
        }
    }
}

#include <unordered_map>
#include <cstring>
// Une soudure ne peut modifier ni un pli, ni un aplat, ni un numéro de pièce.
struct Hachage {
    size_t operator()(const JPSommet& p) const {
        unsigned u[6]; std::memcpy(u,&p,sizeof(u));
        size_t h=0;
        for(auto x:u) h=(h^x)*1099511628211ull;
        return h;
    }
};
struct Memes {
    bool operator()(const JPSommet& a,const JPSommet& b) const {return !std::memcmp(&a,&b,sizeof(a));}
};
extern "C" int jpPartager(const JPSommet* s,int n,unsigned* ids,int compte,unsigned* uniques) {
    unordered_map<JPSommet,unsigned,Hachage,Memes> vus;
    vus.reserve(n);
    for(int k=0;k<compte;k++) {
        unsigned i=ids[k];
        auto r=vus.emplace(s[i],unsigned(vus.size()));
        ids[k]=r.first->second;
        if(r.second) uniques[ids[k]]=i;
    }
    return int(vus.size());
}

// Les arêtes entre deux aplats ne doivent pas disparaître par une fusion
// qui étalerait la peinture de l'un sur l'autre. Retrouver les sommets
// géométriques communs même quand la normale ou la pièce les dédouble.
extern "C" void jpTeintes(const JPSommet* sommets, int n, unsigned char* proteger) {
    unordered_map<JPSommet,unsigned,Hachage,Memes> vus;
    vus.reserve(n);
    for(int i=0;i<n;++i){
        auto s=sommets[i];
        JPSommet point={s.x+0.f,s.y+0.f,s.z+0.f,0,0,0};
        auto v=vus.emplace(point,i);
        if(v.second) continue;
        unsigned j=v.first->second;
        auto t=sommets[j];
        bool limite=(s.encre&255u)!=(t.encre&255u) || ((s.couleur^t.couleur)&0xffffffu);
        if(limite) proteger[i]=proteger[j]=meshopt_SimplifyVertex_Protect;
    }
    for(int i=0;i<n;++i){
        auto s=sommets[i];
        JPSommet point={s.x+0.f,s.y+0.f,s.z+0.f,0,0,0};
        proteger[i]=proteger[vus.at(point)];
    }
}
