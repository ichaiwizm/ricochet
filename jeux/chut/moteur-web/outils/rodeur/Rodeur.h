#pragma once
// Rôdeur. Format de mondes/commun/rodeur/rodeur.bin, lu par le moteur (C++) et par Metal.
// Mètres. Repère du personnage : x devant, y à sa gauche, z en haut, origine au sol sous le bassin ; cap 0 = est.
// Tous les tableaux commencent sur 256 octets. Fichier écrit par outils/rodeur/ranger.py.
//
// Phase : fraction 0 à 1 du clip. Clip qui avance (foulee > 0) : phase += vitesse*dt/foulee, donc les pieds ne glissent
// à aucune vitesse. Clip sur place : phase += dt/duree. Boucle : garder la partie décimale. Sinon : s'arrêter à 1.
// Elle commence à 0 à chaque changement d'allure. `roPhase` fait ce calcul.
//
// Au dessin, une fois par image : ROActeur::poser(...) puis donner `palette` à Metal (os.nombre * 48 octets, plus de 4 Ko :
// un tampon, pas setVertexBytes). Dans le sommet : roPeau(sommet, palette) rend position et normale dans le repère du
// personnage ; reste à tourner de `cap` et à poser en `p`.
#include "../../ombres/Encre.h"

enum ROMatiere : JPUInt { ROChair = 0, ROVisage = 1, ROTissu = 2, ROCheveux = 3, ROOngle = 4, RODedans = 5 }; // RODedans : envers du vêtement, noir
enum { ROOsMax = 128, ROClips = 6 };

struct ROSommet {
    JPSommet s;           // disposition de JPSommet ; l'octet matière de `encre` est un ROMatiere, l'octet pièce vaut 0
    JPUInt fil;           // xyz signés sur 8 bits : sens de la hachure (le long du pli, du cheveu, du membre) ; octet haut : creux, 0 ouvert à 255 fond de pli
    JPUInt os;            // quatre indices d'un octet
    JPUInt poids;         // quatre poids d'un octet, somme 255
};
struct ROMat { JPVec4 l[3]; };  // trois lignes d'une matrice 3 x 4

#ifdef __METAL_VERSION__
struct ROPoint { metal::float3 p, n, fil; float creux; };
inline metal::float3 ro10(JPUInt v) {
    metal::int3 e = metal::int3(int(v<<22)>>22, int(v<<12)>>22, int(v<<2)>>22);
    return metal::float3(e)/511.f;
}
inline ROPoint roPeau(ROSommet v, constant ROMat* palette) {
    metal::float4 l0(0), l1(0), l2(0);
    for (int i=0;i<4;++i) {
        float k = float((v.poids>>(8*i))&255u)/255.f;
        constant ROMat& m = palette[(v.os>>(8*i))&255u];
        l0 += k*m.l[0]; l1 += k*m.l[1]; l2 += k*m.l[2];
    }
    metal::float4 p(v.s.x, v.s.y, v.s.z, 1.f);
    metal::float3 n = ro10(v.s.normale);
    metal::float3 f = metal::float3(int(v.fil<<24)>>24, int(v.fil<<16)>>24, int(v.fil<<8)>>24)/127.f;
    ROPoint r;
    r.p = metal::float3(dot(l0,p), dot(l1,p), dot(l2,p));
    r.n = metal::normalize(metal::float3(dot(l0.xyz,n), dot(l1.xyz,n), dot(l2.xyz,n)));
    r.fil = metal::float3(dot(l0.xyz,f), dot(l1.xyz,f), dot(l2.xyz,f));
    r.creux = float(v.fil>>24)/255.f;
    return r;
}
#else
#include <algorithm>
#include <cmath>

struct ROPose { float q[4], t[3], reserve; };                  // os vers son parent, quaternion xyzw
struct ROOs { char nom[24]; std::int32_t parent; JPUInt chaine; float reserve[2]; ROMat inverse; };  // inverse : modèle au repos vers os. chaine : 0 corps, 1 jupe, 2 cheveux
struct ROClip {
    char nom[16];
    JPUInt allure;        // valeur de traque::Allure
    JPUInt images, premiere, boucle;   // `images` poses de `os.nombre` ROPose, la première à l'indice `premiere`*os.nombre ; en boucle la dernière précède la première
    float duree;          // secondes, à la vitesse annoncée
    float foulee;         // mètres parcourus en un cycle, 0 sur place
    float vitesse;        // foulee/duree, 0 sur place
    float fondu;          // secondes pour entrer dans ce clip
    JPUInt premierAppui, appuis;
    float haut;           // point le plus haut du personnage dans ce clip
    float reserve[3];
};
struct ROAppui { float debut, fin; JPUInt pied, genre; };      // phases ; fin peut dépasser 1. pied 0 gauche, 1 droit. genre 0 posé immobile, 1 frotte au sol
struct RORepere { char nom[24]; JPUInt os; float p[3], devant[3], reserve; };   // dans le repère de l'os
struct ROEntete {
    char signature[8];    // « RODEUR » puis deux zéros
    JPUInt version, entete;
    std::uint64_t longueur;
    float bas[3], haut[3];                                     // boîte de tous les clips, pour écarter hors champ
    JPPlage sommets, indices, os, poses, clips, appuis, reperes;
    JPUInt niveau[3], nombre[3];                               // premier indice et nombre d'indices : près, moyen, loin
    float ecart[2];                                            // mètres par pixel à partir desquels prendre moyen, puis loin
    unsigned char reserve[512-24-24-7*16-32];
};
static_assert(sizeof(ROSommet)==36 && sizeof(ROMat)==48 && sizeof(ROPose)==32 && sizeof(ROOs)==88+8);
static_assert(sizeof(ROClip)==72 && sizeof(ROAppui)==16 && sizeof(RORepere)==56 && sizeof(ROEntete)==512);

struct ROModele {
    ROEntete e{};
    const ROSommet* sommets=nullptr; const JPUInt* indices=nullptr; const ROOs* os=nullptr; const ROPose* poses=nullptr;
    const ROClip* clips=nullptr; const ROAppui* appuis=nullptr; const RORepere* reperes=nullptr;
    int cherche(const char* n) const { for (JPUInt i=0;i<e.os.nombre;++i) if (!std::strcmp(os[i].nom,n)) return int(i); return -1; }
    int repere(const char* n) const { for (JPUInt i=0;i<e.reperes.nombre;++i) if (!std::strcmp(reperes[i].nom,n)) return int(i); return -1; }
    const ROClip* clip(JPUInt allure) const { for (JPUInt i=0;i<e.clips.nombre;++i) if (clips[i].allure==allure) return clips+i; return clips; }
};
/// Les octets doivent rester en mémoire, alignés sur 16, tant que le modèle sert.
inline bool roLire(const void* d, std::size_t n, ROModele& m) {
    if (!d || n<sizeof(ROEntete)) return false;
    std::memcpy(&m.e,d,sizeof(ROEntete));
    const ROEntete& e=m.e;
    if (std::memcmp(e.signature,"RODEUR\0",8) || e.version!=1 || e.entete!=512 || e.longueur!=n) return false;
    auto voir=[&](const JPPlage& p, std::size_t pas) { return p.pas==pas && p.nombre && p.octet%256==0 && p.octet>=512 && p.octet<=n && p.nombre<=(n-p.octet)/pas; };
    if (!voir(e.sommets,36)||!voir(e.indices,4)||!voir(e.os,96)||!voir(e.poses,32)||!voir(e.clips,72)||!voir(e.appuis,16)||!voir(e.reperes,56)||e.os.nombre>ROOsMax) return false;
    const char* o=static_cast<const char*>(d);
    m.sommets=reinterpret_cast<const ROSommet*>(o+e.sommets.octet); m.indices=reinterpret_cast<const JPUInt*>(o+e.indices.octet);
    m.os=reinterpret_cast<const ROOs*>(o+e.os.octet); m.poses=reinterpret_cast<const ROPose*>(o+e.poses.octet);
    m.clips=reinterpret_cast<const ROClip*>(o+e.clips.octet); m.appuis=reinterpret_cast<const ROAppui*>(o+e.appuis.octet);
    m.reperes=reinterpret_cast<const RORepere*>(o+e.reperes.octet);
    for (JPUInt i=0;i<e.os.nombre;++i) if (m.os[i].parent>=int(i)) return false;
    for (JPUInt i=0;i<e.clips.nombre;++i) { const ROClip& c=m.clips[i];
        if (!c.images || (c.premiere+std::uint64_t(c.images))*e.os.nombre>e.poses.nombre || std::uint64_t(c.premierAppui)+c.appuis>e.appuis.nombre) return false; }
    for (JPUInt i=0;i<3;++i) if (std::uint64_t(e.niveau[i])+e.nombre[i]>e.indices.nombre) return false;
    return true;
}
inline float roPhase(const ROClip& c, float phase, float vitesse, float dt) {
    phase += c.foulee>0 ? vitesse*dt/c.foulee : dt/c.duree;
    return c.boucle ? phase-std::floor(phase) : std::min(phase,1.f);
}

struct ROV { float x,y,z; };
inline ROV operator+(ROV a,ROV b){return{a.x+b.x,a.y+b.y,a.z+b.z};}
inline ROV operator-(ROV a,ROV b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline ROV operator*(ROV a,float k){return{a.x*k,a.y*k,a.z*k};}
inline float roDot(ROV a,ROV b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline ROV roCroix(ROV a,ROV b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float roLong(ROV a){return std::sqrt(roDot(a,a));}
inline ROV roUnit(ROV a){float n=roLong(a);return n>1e-9f?a*(1/n):ROV{1,0,0};}
struct ROQ { float x,y,z,w; };
inline ROQ operator*(ROQ a,ROQ b){return{a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};}
inline ROQ roInv(ROQ q){return{-q.x,-q.y,-q.z,q.w};}
inline ROQ roNorme(ROQ q){float n=1/std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);return{q.x*n,q.y*n,q.z*n,q.w*n};}
inline ROV roTourne(ROQ q,ROV v){ROV u{q.x,q.y,q.z};ROV t=roCroix(u,v)*2;return v+t*q.w+roCroix(u,t);}
inline ROQ roAxe(ROV a,float r){a=roUnit(a);float s=std::sin(r/2);return{a.x*s,a.y*s,a.z*s,std::cos(r/2)};}
inline ROQ roMele(ROQ a,ROQ b,float k){float s=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w<0?-1.f:1.f;return roNorme({a.x+(s*b.x-a.x)*k,a.y+(s*b.y-a.y)*k,a.z+(s*b.z-a.z)*k,a.w+(s*b.w-a.w)*k});}
/// Le plus court tour de a vers b, borné à `borne` radians.
inline ROQ roVers(ROV a,ROV b,float borne=3.2f){a=roUnit(a);b=roUnit(b);ROV c=roCroix(a,b);float s=roLong(c),r=std::atan2(s,roDot(a,b));if(s<1e-6f)return{0,0,0,1};return roAxe(c,std::min(r,borne));}

struct ROTrame { ROQ q[ROOsMax]; ROV t[ROOsMax]; };            // os vers parent, ou vers le modèle
inline void roPrendre(const ROModele& m, const ROClip& c, float phase, ROTrame& r) {
    JPUInt n=m.e.os.nombre; float f; JPUInt a,b;
    if (c.boucle) { phase-=std::floor(phase); f=phase*c.images; a=JPUInt(f)%c.images; b=(a+1)%c.images; }
    else { f=std::clamp(phase,0.f,1.f)*(c.images-1); a=JPUInt(f); b=std::min(a+1,c.images-1); }
    f-=std::floor(f);
    const ROPose *A=m.poses+(c.premiere+a)*n, *B=m.poses+(c.premiere+b)*n;
    for (JPUInt i=0;i<n;++i) {
        r.q[i]=roMele({A[i].q[0],A[i].q[1],A[i].q[2],A[i].q[3]},{B[i].q[0],B[i].q[1],B[i].q[2],B[i].q[3]},f);
        ROV x{A[i].t[0],A[i].t[1],A[i].t[2]}, y{B[i].t[0],B[i].t[1],B[i].t[2]}; r.t[i]=x+(y-x)*f;
    }
}
inline void roMeler(ROTrame& a, const ROTrame& b, float k, JPUInt n) { for (JPUInt i=0;i<n;++i) { a.q[i]=roMele(a.q[i],b.q[i],k); a.t[i]=a.t[i]+(b.t[i]-a.t[i])*k; } }
inline void roMonter(const ROModele& m, const ROTrame& l, ROTrame& g, JPUInt de=0) {
    for (JPUInt i=de;i<m.e.os.nombre;++i) { int p=m.os[i].parent;
        if (p<0) { g.q[i]=l.q[i]; g.t[i]=l.t[i]; } else { g.q[i]=g.q[p]*l.q[i]; g.t[i]=g.t[p]+roTourne(g.q[p],l.t[i]); } }
}

/// Le personnage joué : fond d'un clip à l'autre, garde les pieds au sol, tourne la tête, rend la palette.
/// Rien n'y dépend de l'horloge ni du hasard. Une seule instance par rôdeur ; `oublier()` après un saut de place.
class ROActeur {
public:
    ROMat palette[ROOsMax];
    void oublier() { neuf_=true; }
    /// allure, phase, vitesse, x y z, cap : ceux de traque::Rodeur. `tete` : lacet en plus, radians, positif vers sa gauche ;
    /// `penche` : roulis en plus, positif vers sa droite. `cible` : point du monde vers lequel tendre l'oreille, ou nullptr ; il remplace `tete`.
    void poser(const ROModele& m, JPUInt allure, float phase, float x, float y, float z, float cap, float tete, float penche, float dt, const ROV* cible=nullptr) {
        const ROClip* c=m.clip(allure); JPUInt n=m.e.os.nombre;
        ROQ tour=roAxe({0,0,1},cap); ROV ici{x,y,z};
        if (m.os!=vu_) { vu_=m.os; reperer(m); neuf_=true; }
        if (neuf_) { clip_=c; passe_=1; ecart_[0]=ecart_[1]={0,0,0}; tient_[0]=tient_[1]=false; lacet_=tete; roulis_=penche; vise_=0; }
        else if (c!=clip_) { clip_=c; passe_=0; avant_=joue_; for (int k=0;k<2;++k) { depart_[k]=monde_[k]; tient_[k]=false; } }
        roPrendre(m,*c,phase,joue_);
        if (passe_<1) {
            passe_=std::min(1.f,passe_+dt/std::max(.02f,c->fondu));
            float k=passe_*passe_*(3-2*passe_); ROTrame a=avant_; roMeler(a,joue_,k,n); joue_=a;
        }
        ROTrame l=joue_, g; roMonter(m,l,g);
        // La tête, répartie du bas du cou au crâne, lissée pour ne jamais sauter.
        float suit=neuf_?1.f:1-std::exp(-dt*7.f);
        lacet_+=(std::clamp(tete,-1.2f,1.2f)-lacet_)*suit; roulis_+=(std::clamp(penche,-.7f,.7f)-roulis_)*suit;
        vise_+=((cible?1.f:0.f)-vise_)*(neuf_?1.f:1-std::exp(-dt*3.f));
        if (cible) { ROV d=roTourne(roInv(tour),*cible-ici); vers_=neuf_?d:vers_+(d-vers_)*suit; }
        static constexpr float PART[4]={.16f,.24f,.28f,.32f};
        for (int i=0;i<4;++i) if (cou_[i]>=0) {
            int o=cou_[i], p=m.os[o].parent; ROQ w={0,0,0,1};
            if (vise_>.001f && oreille_>=0) {
                const RORepere& r=m.reperes[oreille_]; int oo=int(r.os);
                ROV src=g.t[oo]+roTourne(g.q[oo],{r.p[0],r.p[1],r.p[2]}), dir=roTourne(g.q[oo],{r.devant[0],r.devant[1],r.devant[2]});
                static constexpr float RESTE[4]={.2f,.35f,.55f,1.f}; ROQ e=roVers(dir,vers_-src,.6f);
                w=roMele(w,e,RESTE[i]*vise_);
            }
            float lib=1-vise_; ROV devant{1,0,0};
            w=roAxe({0,0,1},lacet_*PART[i]*lib)*roAxe(devant,roulis_*PART[i])*w;
            ROQ gp=p<0?ROQ{0,0,0,1}:g.q[p]; l.q[o]=roNorme(roInv(gp)*w*g.q[o]); roMonter(m,l,g,JPUInt(o));
        }
        // Les pieds : posés, ils restent où ils sont dans le monde, même quand le corps tourne ou change d'allure.
        for (int k=0;k<2;++k) if (pied_[k]>=0) {
            ROV loc=g.t[pied_[k]], veut=ici+roTourne(tour,loc), met=veut; bool pose=false;
            for (JPUInt i=0;i<c->appuis;++i) { const ROAppui& a=m.appuis[c->premierAppui+i];
                float f=phase<a.debut&&c->boucle ? phase+1 : phase;
                if (a.pied==JPUInt(k) && !a.genre && f>=a.debut && f<=a.fin) pose=true; }
            if (passe_<1) {                                      // changement d'allure : un pied, puis l'autre
                float u=std::clamp(passe_*2-(k==premier_?0.f:1.f),0.f,1.f), s=u*u*(3-2*u), d=roLong(veut-depart_[k]);
                met=depart_[k]+(veut-depart_[k])*s; met.z+=std::min(.05f,d*.25f)*4*u*(1-u);
                ecart_[k]=met-veut; tient_[k]=false;
            } else if (pose) {
                if (!tient_[k]) { tient_[k]=true; ancre_[k]=veut+ecart_[k]; ancre_[k].z=veut.z; }
                ROV e=ancre_[k]-veut; e.z=0; float d=roLong(e); if (d>.22f) { e=e*(.22f/d); ancre_[k]=veut+e; }
                ecart_[k]=e; met=veut+e;
            } else { tient_[k]=false; ecart_[k]=ecart_[k]*std::exp(-dt*9.f); met=veut+ecart_[k]; }
            if (semelle_[k]>=0) { const RORepere& r=m.reperes[semelle_[k]];     // jamais la plante sous le sol
                float b=met.z+roTourne(g.q[pied_[k]],{r.p[0],r.p[1],r.p[2]}).z-z; if (b<-.001f) met.z-=b; }
            if (roLong(met-veut)>.0005f) plier(m,l,g,k,roTourne(roInv(tour),met-ici));
            monde_[k]=ici+roTourne(tour,g.t[pied_[k]]);
        }
        if (passe_>=1) premier_=tient_[0]&&!tient_[1]?1:0;
        for (JPUInt i=0;i<n;++i) {
            const ROMat& b=m.os[i].inverse; ROV X=roTourne(g.q[i],{1,0,0}),Y=roTourne(g.q[i],{0,1,0}),Z=roTourne(g.q[i],{0,0,1}),T=g.t[i];
            const float R[3][4]={{X.x,Y.x,Z.x,T.x},{X.y,Y.y,Z.y,T.y},{X.z,Y.z,Z.z,T.z}};
            for (int r=0;r<3;++r) { const JPVec4 *L=b.l; const float* q=R[r];
                palette[i].l[r]=JPVec4{q[0]*L[0].x+q[1]*L[1].x+q[2]*L[2].x,q[0]*L[0].y+q[1]*L[1].y+q[2]*L[2].y,
                                       q[0]*L[0].z+q[1]*L[1].z+q[2]*L[2].z,q[0]*L[0].w+q[1]*L[1].w+q[2]*L[2].w+q[3]}; }
        }
        monte_=g; ici_=ici; tour_=tour; neuf_=false;
    }
    /// Point d'un repère (« oreille », « main-g », « main-d », « pied-g », « pied-d », « souffle », « nuque ») dans le monde, pour le son.
    ROV point(const ROModele& m, const char* nom) const { int i=m.repere(nom); if (i<0) return ici_; const RORepere& r=m.reperes[i];
        return ici_+roTourne(tour_,monte_.t[r.os]+roTourne(monte_.q[r.os],{r.p[0],r.p[1],r.p[2]})); }
private:
    bool neuf_=true, tient_[2]={false,false}; const ROOs* vu_=nullptr; const ROClip* clip_=nullptr;
    ROTrame joue_{}, avant_{}, monte_{}; float passe_=1, lacet_=0, roulis_=0, vise_=0; int premier_=0;
    ROV depart_[2]{}, monde_[2]{}, ancre_[2]{}, ecart_[2]{}, vers_{1,0,1.6f}, ici_{}; ROQ tour_{0,0,0,1};
    int cou_[4]{-1,-1,-1,-1}, cuisse_[2]{-1,-1}, jambe_[2]{-1,-1}, pied_[2]{-1,-1}, semelle_[2]{-1,-1}, oreille_=-1;
    void reperer(const ROModele& m) {
        const char* c[4]={"cou1","cou2","cou3","tete"}; for (int i=0;i<4;++i) cou_[i]=m.cherche(c[i]);
        cuisse_[0]=m.cherche("cuisse.g"); cuisse_[1]=m.cherche("cuisse.d"); jambe_[0]=m.cherche("jambe.g"); jambe_[1]=m.cherche("jambe.d");
        pied_[0]=m.cherche("pied.g"); pied_[1]=m.cherche("pied.d"); oreille_=m.repere("oreille");
        semelle_[0]=m.repere("pied-g"); semelle_[1]=m.repere("pied-d");
    }
    /// Deux os, longueurs constantes : la cheville va en `but`, le genou garde son plan, le pied son angle au sol.
    void plier(const ROModele& m, ROTrame& l, ROTrame& g, int k, ROV but) {
        int a=cuisse_[k], b=jambe_[k], c=pied_[k]; if (a<0||b<0) return;
        ROV A=g.t[a], B=g.t[b], C=g.t[c]; float ab=roLong(B-A), bc=roLong(C-B); ROQ plat=g.q[c];
        ROV v=but-A; float d=std::clamp(roLong(v),std::abs(ab-bc)+.01f,(ab+bc)*.9995f); ROV u=roUnit(v);
        ROV pole=B-A; pole=pole-u*roDot(pole,u); if (roLong(pole)<1e-4f) pole={1,0,0}; pole=roUnit(pole-u*roDot(pole,u));
        float x=(ab*ab-bc*bc+d*d)/(2*d), h=std::sqrt(std::max(0.f,ab*ab-x*x));
        ROV B2=A+u*x+pole*h, C2=A+u*d;
        ROQ qa=roVers(B-A,B2-A)*g.q[a]; ROQ qb=roVers(roTourne(roVers(B-A,B2-A),C-B),C2-B2)*roVers(B-A,B2-A)*g.q[b];
        int p=m.os[a].parent; l.q[a]=roNorme(roInv(g.q[p])*qa); l.q[b]=roNorme(roInv(qa)*qb); l.q[c]=roNorme(roInv(qb)*plat);
        roMonter(m,l,g,JPUInt(a));
    }
};
#endif
