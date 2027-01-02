#pragma once
// Encre. Format commun des mondes entre ranger.py, le moteur et Metal.
// Le préfixe JP appartient au format et reste compatible avec les fichiers déjà fabriqués.
// Mètres, z en haut. Tous les tableaux du fichier commencent sur 256 octets.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using JPUInt = unsigned int;
using JPVec4 = metal::float4;
using JPMatrice = metal::float4x4;
#else
#include <cstddef>
#include <cstdint>
#include <cstring>
using JPUInt = std::uint32_t;
#ifdef __APPLE__
#include <simd/simd.h>
using JPVec4 = simd_float4;
using JPMatrice = simd_float4x4;
#else
// Lecture et contrôle de la disposition sur le serveur sans SDK Apple.
struct alignas(16) JPVec4 { float x, y, z, w; };
struct JPMatrice { JPVec4 columns[4]; };
#endif
#endif

struct JPCartes {
    JPVec4 terrain;       // xy coin sud-ouest, zw inverses des dimensions
    JPVec4 ombre;         // même convention après projection selon le soleil
    JPVec4 altitude;      // z du haut, inverse de l'épaisseur, cellules de pluie par axe, vide du sol
    JPVec4 chutes[3];     // x début, x fin, y, z de l'eau au pied
};

struct JPCadre {
    JPMatrice cadre;      // monde vers clip Metal, profondeur 0 à 1
    JPMatrice inverse;    // clip Metal vers monde
    JPVec4 oeil;          // xyz, w vaut 1 en perspective et 0 en vue parallèle
    JPVec4 avant;         // direction unitaire, w mètres par pixel à un mètre ou en vue parallèle
    JPVec4 rendu;         // largeur et hauteur en pixels, temps (s), pluie (0 ou 1)
    JPVec4 vue;           // x part à pied, y champ vertical en radians, z pixels par point, w demi-bloc de coupe (0 si inactif)
    JPCartes cartes;      // copie directe de JPMonde
};

struct JPSommet {
    float x,y,z;
    JPUInt normale;       // trois entiers signés de 10 bits, x au poids faible
    JPUInt couleur;       // octets rouge vert bleu mouillable
    JPUInt encre;         // octets matière souplesse force pièce
};
struct JPPose {
    JPVec4 base;          // xyz translation, w échelle
    float c, s;           // cosinus et sinus autour de z
    JPUInt numero, flaque;
};
struct JPTrait { JPVec4 a, b; };     // a.w largeur, b.w matière
struct JPGoutte { JPVec4 a, b; };    // a.w déphasage, b.w régime
struct JPObstacle {
    JPVec4 centre;        // xyz centre, w demi-longueur locale
    JPVec4 axe;           // xy direction locale x dans le monde, z demi-largeur, w demi-hauteur
};
enum JPType : JPUInt { JPSec = 0, JPEau = 1, JPFlaque = 2, JPTraits = 3, JPVerre = 4, JPCiel = 5, JPTypes = 6 };
enum JPAmbiance : JPUInt { JPVillage=0, JPIle=1, JPMontagne=2, JPVille=3 };
struct JPFaisceau { JPVec4 origine, direction; }; // longueur et tangente du demi-angle dans w
struct JPHeure { JPVec4 astre,bord,ombre,brume,papier; }; // astre.w nuit, bord.w lampes, papier.w heure du ciel de la ville
struct JPBaies { JPVec4 combien, baie[24]; }; // fenêtres allumées : nombre, puis trois vecteurs chacune (voir baies.py)
struct JPEffet { JPUInt animation,type,premier,nombre; }; // type 0 lampe, 1 vapeur, 2 goutte, 3 faisceau

struct JPBloc {
    JPVec4 centre;        // centre monde (local si mobile), w rayon de la sphère englobante
    JPVec4 demi;          // demi-tailles xyz monde, w échelle maximale des poses
    JPUInt objet, premierePose, poses, type;
    JPUInt premier[3];    // premier indice ou premier trait, par niveau
    JPUInt nombre[3];     // nombre d'indices ou de traits, par niveau
    float ecart[2];       // écarts admis dans le monde, niveaux moyen et lointain
};

#ifndef __METAL_VERSION__
struct JPObjet {
    char cle[80], nom[80]; // UTF-8 terminé par zéro
    JPUInt premierSommet, sommets, premierePose, poses;
};
struct JPPlage {
    std::uint64_t octet;
    JPUInt nombre, pas;
};
struct JPMonde {
    char signature[8];  // « JPVILLE » et 0
    JPUInt version, entete;
    std::uint64_t longueur;
    JPUInt cote, coteOmbre;
    JPCartes cartes;
    JPPlage sommets, indices, poses, blocs, traits, obstacles, lampes, gouttes;
    JPPlage sol, dessus, matieres, ombre, vapeurs, objets, aretes, relief;
    JPVec4 bas, haut;
    std::uint64_t triangles[3], traitsPoses;
    unsigned char empreinte[32];
    float x0, y0, pas;
    JPUInt cotePluie;
    unsigned char reserve[16];
};

// Depuis la version 2 ce complément suit immédiatement les 512 octets communs.
struct JPComplement {
    JPUInt ambiance, largeurAtlas, hauteurAtlas, cycle;
    JPVec4 soleil, depart;             // pentes xy et 1, puis xyz du sol au départ
    JPPlage animations, mouvements, points, effets, faisceaux, lumieres, atlas;
    JPVec4 limites;                    // demi-côté, altitude eau, dessous, hauteur de l'œil
    JPPlage flottaison;              // JSON facultatif, lié à une pose du montage
    JPPlage peaux;                   // Tables d'os des poses articulées facultatives
    unsigned char reserve[48];
};
static_assert(sizeof(JPComplement)==256 && offsetof(JPComplement,animations)==48 && offsetof(JPComplement,flottaison)==176 && offsetof(JPComplement,peaux)==192);
static_assert(sizeof(JPFaisceau)==32 && sizeof(JPHeure)==80 && sizeof(JPEffet)==16 && sizeof(JPBaies)==400);
static_assert(sizeof(JPCartes)==96 && sizeof(JPCadre)==288 && offsetof(JPCadre, cartes)==192);
static_assert(sizeof(JPSommet)==24 && offsetof(JPSommet, normale)==12);
static_assert(sizeof(JPPose)==32 && sizeof(JPTrait)==32 && sizeof(JPGoutte)==32);
static_assert(sizeof(JPObstacle)==32 && sizeof(JPBloc)==80 && offsetof(JPBloc, nombre)==60);
static_assert(sizeof(JPObjet)==176 && sizeof(JPPlage)==16);
static_assert(sizeof(JPMonde)==512 && offsetof(JPMonde, sommets)==128 && offsetof(JPMonde, bas)==384);

inline bool jpEnteteValide(const JPMonde& m, std::uint64_t taille) {
    if (std::memcmp(m.signature,"JPVILLE",8) || (m.version!=1 && m.version!=2) ||
        m.entete!=(m.version==2?768u:512u) || m.entete>taille ||
        m.longueur!=taille || m.cotePluie==0 || m.cotePluie>8192 || m.cote==0 || m.coteOmbre==0 || m.cote>8192 || m.coteOmbre>8192) return false;
    std::uint64_t fin = m.entete;
    auto lire = [&](JPPlage p, JPUInt pas, JPUInt n = 0) {
        if (p.pas!=pas || (n && p.nombre!=n) || p.octet%256 || p.octet<fin || p.octet>taille ||
            p.nombre>(taille-p.octet)/pas) return false;
        fin = p.octet+std::uint64_t(p.nombre)*pas;
        return true;
    };
    JPUInt n=m.cote*m.cote;
    return lire(m.sommets,24) && lire(m.indices,4) && lire(m.poses,32) && lire(m.blocs,80) &&
           lire(m.traits,32) && lire(m.obstacles,32) && lire(m.lampes,16) && lire(m.gouttes,32) &&
           lire(m.sol,4,n) && lire(m.dessus,4,n) && lire(m.matieres,1,m.cotePluie*m.cotePluie) &&
           lire(m.ombre,2,m.coteOmbre*m.coteOmbre) && lire(m.vapeurs,16) && lire(m.objets,176) &&
           lire(m.aretes,32) && lire(m.relief,2,m.cotePluie*m.cotePluie);
}

inline bool jpLireComplement(const void* donnees,std::size_t longueur,JPComplement& c) {
    if(!donnees || longueur<sizeof(JPMonde)) return false;
    JPMonde m; std::memcpy(&m,donnees,sizeof(m));
    if(!jpEnteteValide(m,longueur)) return false;
    c={};
    if(m.version==1) {
        c.soleil={-.52f,-.65f,1,0};
        c.depart={-11,-11,1.2f,0};
        c.limites={.5f*m.pas*m.cote,0,-6,1.62f};
        return true;
    }
    std::memcpy(&c,static_cast<const unsigned char*>(donnees)+sizeof(m),sizeof(c));
    std::uint64_t fin=m.relief.octet+std::uint64_t(m.relief.pas)*m.relief.nombre;
    auto lire=[&](JPPlage p,JPUInt pas) {
        if(p.pas!=pas || p.octet<fin || p.octet%256 || p.octet>longueur || p.nombre>(longueur-p.octet)/pas) return false;
        fin=p.octet+std::uint64_t(p.nombre)*pas;
        return true;
    };
    return c.ambiance<=JPVille && c.largeurAtlas<=8192 && c.hauteurAtlas<=8192 &&
        c.cycle==c.lumieres.nombre && c.cycle<=3600 && c.atlas.nombre==c.largeurAtlas*c.hauteurAtlas &&
        (c.ambiance!=JPVille || (c.cycle && c.atlas.nombre)) &&
        lire(c.animations,16) && lire(c.mouvements,48) && lire(c.points,16) && lire(c.effets,16) &&
        lire(c.faisceaux,32) && lire(c.lumieres,80) && lire(c.atlas,4) &&
        (!c.peaux.nombre || (c.peaux.nombre<=192u*1024u*1024u && lire(c.peaux,1))) &&
        (!c.flottaison.nombre || (c.flottaison.nombre<=1048576 && lire(c.flottaison,1))) && fin==longueur;
}

// pas est le plus petit pixel du bloc, en mètres. Même décision pour une vue immobile ou animée.
inline unsigned jpNiveau(const JPBloc& b, float pas) {
    return pas >= b.ecart[1] ? 2 : pas >= b.ecart[0] ? 1 : 0;
}
#endif

#if !defined(__METAL_VERSION__) && defined(JP_ZLIB)
#include <zlib.h>
// À appeler sur les octets lus avant d'en faire des buffers Metal.
// Le tampon de destination est fourni par l'app pour éviter toute recopie.
inline std::uint64_t jpTailleBrute(const void* p, std::size_t n) {
    if (!p || n<16 || std::memcmp(p,"JPZLIB1",8)) return 0;
    std::uint64_t taille;
    std::memcpy(&taille,static_cast<const unsigned char*>(p)+8,8);
    return taille>=512 && taille<=1073741824ull ? taille : 0;
}
inline bool jpDecompacter(const void* p,std::size_t n,void* cible,std::size_t taille) {
    if(!cible || !taille || jpTailleBrute(p,n)!=taille) return false;
    uLongf longueur=taille;
    if(uncompress(static_cast<Bytef*>(cible),&longueur,static_cast<const Bytef*>(p)+16,n-16)!=Z_OK ||
       longueur!=taille) return false;
    JPComplement c;
    return jpLireComplement(cible,taille,c);
}
#endif

// Chaque liste de mouvements donne à l'instant t deux transformations rigides
// séparées, sur un poisson seulement, par la flexion de son corps. Même code
// au sommet Metal et dans l'afficheur. Les objets fixes n'appellent rien ici.
struct JPRigide { JPVec4 x,y,z; };
struct JPMobile { JPRigide avant,apres; JPVec4 nage; };
struct JPMouvement { JPVec4 cle, a, b; };
struct JPAnimation { JPUInt premier, nombre, pose, reserve; };

#ifdef __METAL_VERSION__
#define JP_SIN metal::sin
#define JP_COS metal::cos
#define JP_RACINE metal::sqrt
#else
#include <cmath>
#define JP_SIN std::sin
#define JP_COS std::cos
#define JP_RACINE std::sqrt
#endif

inline float jpLigne(JPVec4 a, JPVec4 p) {
    return a.x*p.x+a.y*p.y+a.z*p.z+a.w*p.w;
}
inline JPVec4 jpAppliquer(JPRigide r, JPVec4 p) {
    return JPVec4{jpLigne(r.x,p),jpLigne(r.y,p),jpLigne(r.z,p),p.w};
}
inline JPVec4 jpDeplacer(JPMobile m,JPVec4 p) {
    if(m.nage.x!=0.f) {
        p=jpAppliquer(m.avant,p);
        float d=(m.nage.w-p.x)*m.nage.y;
        d=d<0.f?0.f:(d>1.f?1.f:d);
        p.y+=m.nage.x*d*d*JP_SIN(m.nage.z-6.28318530718f*d);
    }
    return jpAppliquer(m.apres,p);
}
inline JPVec4 jpNormaleMobile(JPMobile m,JPVec4 p,JPVec4 n) {
    if(m.nage.x!=0.f) {
        p=jpAppliquer(m.avant,p);
        n=jpAppliquer(m.avant,n);
        float d=(m.nage.w-p.x)*m.nage.y;
        if(d>0.f && d<=1.f) {
            float a=m.nage.z-6.28318530718f*d;
            // Inverse transposée du cisaillement latéral.
            n.x+=n.y*m.nage.x*m.nage.y*d*(2.f*JP_SIN(a)-6.28318530718f*d*JP_COS(a));
            float l=JP_RACINE(n.x*n.x+n.y*n.y+n.z*n.z);
            if(l>0.f){ n.x/=l; n.y/=l; n.z/=l; }
        }
    }
    return jpAppliquer(m.apres,n);
}
#undef JP_SIN
#undef JP_COS
#undef JP_RACINE

#ifndef __METAL_VERSION__
static_assert(sizeof(JPMobile)==112 && sizeof(JPMouvement)==48 && sizeof(JPAnimation)==16);
namespace jpMouvement {
constexpr double tau=6.2831853071795864769;
inline JPRigide identite(){return {{1,0,0,0},{0,1,0,0},{0,0,1,0}};}
inline JPVec4 composer(JPVec4 a,const JPRigide& b) {
    return {a.x*b.x.x+a.y*b.y.x+a.z*b.z.x, a.x*b.x.y+a.y*b.y.y+a.z*b.z.y,
            a.x*b.x.z+a.y*b.y.z+a.z*b.z.z, a.x*b.x.w+a.y*b.y.w+a.z*b.z.w+a.w};
}
inline JPRigide suite(const JPRigide& a,const JPRigide& b) {
    return {composer(a.x,b),composer(a.y,b),composer(a.z,b)};
}
inline JPRigide rotation(JPVec4 axe,JPVec4 centre,double angle) {
    float x=axe.x,y=axe.y,z=axe.z,c=float(std::cos(angle)),s=float(std::sin(angle)),u=1-c;
    JPRigide r={{c+x*x*u,x*y*u-z*s,x*z*u+y*s,0},
                 {y*x*u+z*s,c+y*y*u,y*z*u-x*s,0},
                 {z*x*u-y*s,z*y*u+x*s,c+z*z*u,0}};
    r.x.w=centre.x-jpLigne(r.x,centre);
    r.y.w=centre.y-jpLigne(r.y,centre);
    r.z.w=centre.z-jpLigne(r.z,centre);
    return r;
}
inline float courbe(float a,float b,float c,float d,float u,bool tangente) {
    const float i=(c-a)*.5f,j=(d-b)*.5f,k=3*(c-b)-2*i-j,l=2*(b-c)+i+j;
    return tangente?i+u*(2*k+3*l*u):b+u*(i+u*(k+u*l));
}
inline JPRigide trajet(const JPVec4* points, JPMouvement m,double cycle,float echelle) {
    // Une période est un tour ou un aller-retour entier. Chaque point porte
    // le même temps ; les véhicules d'un convoi suivent exactement les mêmes rails.
    const int n=int(m.a.y);
    const bool boucle=m.a.z>0, oriente=m.a.w>0;
    const double s=boucle?cycle*n:(.5-.5*std::cos(tau*cycle))*(n-1);
    int i=int(s);
    if(!boucle && i>=n-1) i=n-2;
    const float u=float(s-i);
    auto point=[&](int k){return points[int(m.a.x)+(boucle?((k+n)%n):(k<0?0:(k>=n?n-1:k)))];};
    JPVec4 a=point(i-1),b=point(i),c=point(i+1),d=point(i+2);
    JPRigide r=identite();
    if(oriente){
        float x=courbe(a.x,b.x,c.x,d.x,u,true), y=courbe(a.y,b.y,c.y,d.y,u,true);
        float z=courbe(a.z,b.z,c.z,d.z,u,true);
        if(!boucle && cycle>=.5){x=-x;y=-y;z=-z;}
        float l=std::sqrt(x*x+y*y);
        if(l>1.e-7f || std::abs(z)>1.e-7f){
            const double cap=std::atan2(y,x);
            r=rotation(JPVec4{0,0,1,0},JPVec4{},cap);
            if(m.b.x>0) r=suite(r,rotation(JPVec4{0,1,0,0},JPVec4{},-std::atan2(z,l)));
        }
    }
    r.x.w=courbe(a.x,b.x,c.x,d.x,u,false)/echelle;
    r.y.w=courbe(a.y,b.y,c.y,d.y,u,false)/echelle;
    r.z.w=courbe(a.z,b.z,c.z,d.z,u,false)/echelle;
    return r;
}
}
inline JPMobile jpInstant(const JPMouvement* liste,unsigned n,const JPVec4* points,double t,float echelle) {
    using namespace jpMouvement;
    JPMobile m={identite(),identite(),{}};
    for(unsigned i=0;i<n;++i){
        const auto& g=liste[i];
        double cycle=t*double(g.cle.y)+g.cle.z;
        cycle-=std::floor(cycle);
        const double a=tau*cycle;
        JPRigide r=identite();
        switch(int(g.cle.x)){
            case 1: r=rotation(g.b,g.a,a); break;
            case 2: r=rotation(g.b,g.a,std::sin(a)*g.cle.w); break;
            case 3: r=rotation(JPVec4{1,0,0,0},JPVec4{},std::cos(a)*g.a.y);
                    r.z.w=g.a.x*float(std::sin(a)); break;
            case 4: m.avant=m.apres; m.apres=identite();
                    m.nage={g.a.x,g.a.y,float(a),g.a.z}; continue;
            case 5: r=trajet(points,g,cycle,echelle); break;
        }
        m.apres=suite(r,m.apres);
    }
    return m;
}
#endif

#ifndef __METAL_VERSION__
#include <algorithm>
#include <vector>

// Coupe d'un objet clos à la limite du socle. Seuls les triangles qui
// traversent le plan contribuent. On balaie les segments de la section
// par hauteur et on remplit leurs intervalles selon le nombre d'enroulements.
// Ainsi les vides restent vides et un siège, une vitre ou un plancher ont
// chacun leur propre épaisseur. Les sommets produits sont déjà dans le monde.
namespace jpCoupe {
struct Point {float x,y,z;};
struct Segment {
    float z0,z1,u0,pente;
    JPUInt couleur,encre;
    int sens;
    float u(float z) const {return u0+(z-z0)*pente;}
};
inline void fermer(std::vector<JPSommet>& sortie,const JPSommet* points,const JPUInt* indices,
                    unsigned nombre,float demi,int axe,int sens) {
    std::vector<Segment> bords;
    std::vector<float> lignes;
    const float limite=demi*sens;
    auto lire=[&](JPUInt i) {
        const auto& p=points[i];
        return axe==0?Point{p.x-limite,p.y,p.z}:Point{p.y-limite,p.x,p.z};
    };
    for(unsigned i=0;i+2<nombre;i+=3){
        Point p[3]={lire(indices[i]),lire(indices[i+1]),lire(indices[i+2])};
        if((p[0].x<0)==(p[1].x<0) && (p[1].x<0)==(p[2].x<0)) continue;
        Point q[2]; int rang=0;
        for(int j=0;j<3;j++){
            auto a=p[j],b=p[(j+1)%3];
            if((a.x<0)==(b.x<0)) continue;
            if(b.x<a.x) std::swap(a,b);
            float t=-a.x/(b.x-a.x);
            q[rang++]={0,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
        }
        if(rang!=2 || std::abs(q[1].z-q[0].z)<1.e-6f) continue;
        if(q[1].z<q[0].z) std::swap(q[0],q[1]);
        float normal=(p[1].z-p[0].z)*(p[2].x-p[0].x)-(p[1].x-p[0].x)*(p[2].z-p[0].z);
        auto& m=points[indices[i]];
        bords.push_back({q[0].z,q[1].z,q[0].y,(q[1].y-q[0].y)/(q[1].z-q[0].z),m.couleur,m.encre,normal<0?1:-1});
        lignes.push_back(q[0].z);
        lignes.push_back(q[1].z);
    }
    if(bords.empty()) return;
    std::sort(bords.begin(),bords.end(),[](const Segment&a,const Segment&b){return a.z0<b.z0;});
    std::sort(lignes.begin(),lignes.end());
    lignes.erase(std::unique(lignes.begin(),lignes.end()),lignes.end());
    std::vector<const Segment*> actifs;
    auto prochain=bords.begin();
    const JPUInt normale=(JPUInt(sens*511)&1023u)<<(axe*10);
    for(size_t i=1;i<lignes.size();++i){
        float bas=lignes[i-1],haut=lignes[i],milieu=(bas+haut)*.5f;
        while(prochain!=bords.end() && prochain->z0<=bas) actifs.push_back(&*prochain++);
        actifs.erase(std::remove_if(actifs.begin(),actifs.end(),[&](const Segment* s){return s->z1<=bas;}),actifs.end());
        if(haut-bas<1.e-6f || actifs.size()<2) continue;
        std::sort(actifs.begin(),actifs.end(),[&](const Segment* a,const Segment* b){return a->u(milieu)<b->u(milieu);});
        int compte=0;
        const Segment* gauche=nullptr;
        for(const Segment* droite:actifs){
            if(!compte) gauche=droite;
            compte+=droite->sens;
            if(compte || !gauche) continue;
            auto tenir=[&](float x){return std::max(-demi,std::min(demi,x));};
            float a=tenir(gauche->u(bas)),b=tenir(droite->u(bas)),c=tenir(droite->u(haut)),d=tenir(gauche->u(haut));
            if(a>=b && d>=c) continue;
            auto sommet=[&](float u,float z){
                // Une tranche reçoit le pigment de la matière. Une lampe
                // sectionnée révèle son corps au lieu d'émettre par la coupe.
                JPUInt encre=(gauche->encre&0xff000000u)|(116u<<16u)|6u;
                return JPSommet{axe==0?limite:u,axe==0?u:limite,z,normale,gauche->couleur,encre};
            };
            auto ajouter=[&](JPSommet x,JPSommet y,JPSommet z){
                if((sens>0)==(axe==1)) std::swap(y,z);
                sortie.push_back(x); sortie.push_back(y); sortie.push_back(z);
            };
            auto A=sommet(a,bas),B=sommet(b,bas),C=sommet(c,haut),D=sommet(d,haut);
            if(a<b) ajouter(A,B,D);
            if(d<c) ajouter(B,C,D);
        }
    }
}
}
#endif

#ifndef __METAL_VERSION__
inline JPVec4 jpLocal(JPPose a,JPVec4 v) {
    const float x=v.x-a.base.x,y=v.y-a.base.y;
    return {(x*a.c+y*a.s)/a.base.w,(y*a.c-x*a.s)/a.base.w,(v.z-a.base.z)/a.base.w,1};
}
inline JPVec4 jpPlacer(JPPose a,JPVec4 v) {
    return {a.base.x+a.base.w*(v.x*a.c-v.y*a.s),a.base.y+a.base.w*(v.y*a.c+v.x*a.s),a.base.z+a.base.w*v.z,v.w};
}
inline JPVec4 jpTransporter(JPPose a,JPMobile m,JPVec4 p) {
    JPVec4 q=jpPlacer(a,jpDeplacer(m,jpLocal(a,p))); q.w=p.w; return q;
}
// Replacer la boîte locale avant le test de frustum et le choix du niveau.
// La flexion d'une nage est bornée par son amplitude.
inline JPBloc jpBlocMobile(JPBloc b,JPPose a,JPMobile m) {
    using namespace jpMouvement;
    const JPRigide pose={{a.c,-a.s,0,0},{a.s,a.c,0,0},{0,0,1,0}};
    JPRigide r=suite(pose,suite(m.apres,m.avant));
    float souple=std::abs(m.nage.x);
    JPVec4 p=b.centre; p.w=1;
    JPVec4 q=jpPlacer(a,jpAppliquer(m.apres,jpAppliquer(m.avant,p)));
    auto rayon=[&](JPVec4 ligne){
        return a.base.w*(std::abs(ligne.x)*b.demi.x+std::abs(ligne.y)*b.demi.y+std::abs(ligne.z)*b.demi.z+souple);
    };
    float x=rayon(r.x),y=rayon(r.y),z=rayon(r.z);
    q.w=std::sqrt(x*x+y*y+z*z);
    b.centre=q; b.demi={x,y,z,a.base.w};
    return b;
}

inline JPHeure jpInterpoler(const JPHeure* ligne,unsigned n,double t) {
    if(!n) return {};
    t-=std::floor(t/n)*n;
    unsigned i=unsigned(t)%n;
    const auto& a=ligne[i];const auto& b=ligne[(i+1)%n];
    float u=float(t-std::floor(t));
    auto meler=[&](JPVec4 v,JPVec4 w){
        return JPVec4{v.x+u*(w.x-v.x),v.y+u*(w.y-v.y),v.z+u*(w.z-v.z),v.w+u*(w.w-v.w)};
    };
    JPHeure h={meler(a.astre,b.astre),meler(a.bord,b.bord),meler(a.ombre,b.ombre),meler(a.brume,b.brume),meler(a.papier,b.papier)};
    auto& p=h.astre; float l=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);
    if(l>0){p.x/=l;p.y/=l;p.z/=l;}
    return h;
}

// L'heure du ciel de la ville, pour l'horloge t : le jour passe plus vite, le soir et la nuit durent, et la comète
// est là les deux tiers du cycle. Sans saut ni cassure ; tout ce qui n'est pas le ciel garde l'horloge t.
inline double jpHeureCiel(double t){
    auto monte=[](double h,double a,double b){double u=std::min(1.,std::max(0.,(h-a)/(b-a)));return (b-a)*u*u*u*(1.-.5*u)+std::max(0.,h-b);};
    auto lent=[&](double h){return monte(h,48.,72.)-monte(h,146.,166.);};
    const double b=.8,a=1.-b*lent(180.)/180.,tours=std::floor(t/180.);
    t-=180.*tours;
    double bas=0.,haut=180.;
    for(int i=0;i<40;++i){double h=.5*(bas+haut); (a*h+b*lent(h)<t?bas:haut)=h;}
    return 180.*tours+.5*(bas+haut);
}

// Plusieurs pièces d’un même assemblage peuvent être conduites par la physique.
struct JPPoseGuidee { JPUInt pose; JPMobile mouvement; };

// Une tête de lecture par pose articulée. Les indices restent ceux du monde,
// même si le niveau de détails change. Les poids de chaque sommet totalisent 255.
struct JPPeau { JPUInt nombre, premier, liens, os; };
struct JPLien { std::uint8_t os[4], poids[4]; };
static_assert(sizeof(JPPeau)==16 && sizeof(JPLien)==8 && sizeof(JPRigide)==48);

struct JPArticulations {
    std::vector<JPPeau> poses;
    std::vector<JPLien> liens;
    std::vector<JPRigide> os;
    JPPeau peau(JPUInt pose) const { return pose<poses.size()?poses[pose]:JPPeau{}; }

    // Pour le pointage, lire la même géométrie que dans les deux dessins.
    JPVec4 deplacer(JPPeau a,JPUInt i,JPVec4 p) const {
        if(i-a.premier>=a.nombre) return p;
        const auto& l=liens[a.liens+i-a.premier];
        JPVec4 r{0,0,0,p.w};
        for(unsigned k=0;k<4;++k) if(l.poids[k]){
            const auto v=jpAppliquer(os[a.os+l.os[k]],p);
            const float q=l.poids[k]/255.f;
            r.x+=q*v.x; r.y+=q*v.y; r.z+=q*v.z;
        }
        return r;
    }
};

// Propriétaire des données d’animation calculées par le processeur. Le pointage
// lit encore les grandes tables dans la mémoire partagée avec Metal.
struct JPAnimationMonde {
    JPComplement suite{};
    JPHeure heure{};
    float tempsImage = 0;              // Même vent sous le pointeur et à l'écran
    std::vector<JPPose> poses;
    std::vector<JPUInt> parPose;       // zéro pour un objet immobile, sinon rang + 1
    std::vector<JPAnimation> animations;
    std::vector<JPMouvement> mouvements;
    std::vector<JPVec4> points,lampes,vapeurs;
    std::vector<JPEffet> effets;
    std::vector<JPFaisceau> faisceaux;
    std::vector<JPGoutte> gouttes;
    std::vector<JPHeure> lumieres;
    std::vector<JPMobile> mobiles;
    JPArticulations articulations;
    std::vector<JPVec4> lampesFixes,vapeursFixes;
    std::vector<JPFaisceau> faisceauxFixes;
    std::vector<JPGoutte> gouttesFixes;
    bool charger(const void* donnees,std::size_t longueur){
        if(!jpLireComplement(donnees,longueur,suite)) return false;
        articulations={};
        JPMonde h; std::memcpy(&h,donnees,sizeof(h));
        auto copier=[&](auto& table,JPPlage p){
            table.resize(p.nombre);
            if(p.nombre) std::memcpy(table.data(),static_cast<const unsigned char*>(donnees)+p.octet,std::size_t(p.nombre)*p.pas);
        };
        copier(poses,h.poses); copier(lampes,h.lampes); copier(vapeurs,h.vapeurs); copier(gouttes,h.gouttes);
        copier(animations,suite.animations); copier(mouvements,suite.mouvements); copier(points,suite.points);
        copier(effets,suite.effets); copier(faisceaux,suite.faisceaux); copier(lumieres,suite.lumieres);
        parPose.assign(poses.size(),0);
        mobiles.resize(animations.size());
        for(JPUInt i=0;i<animations.size();++i){
            auto a=animations[i];
            if(!a.nombre || a.pose>=poses.size() || parPose[a.pose] ||
               a.premier>mouvements.size() || a.nombre>mouvements.size()-a.premier ||
               !(poses[a.pose].base.w>0.f)) return false;
            parPose[a.pose]=i+1;
        }
        for(const auto& g:mouvements){
            if(!(g.cle.x>=1 && g.cle.x<=5) || !std::isfinite(g.cle.y) || !std::isfinite(g.cle.z)) return false;
            if(g.cle.x>=5 && !(g.a.x>=0 && g.a.y>=2 && double(g.a.x)+double(g.a.y)<=points.size() &&
                 g.a.x==std::floor(g.a.x) && g.a.y==std::floor(g.a.y))) return false;
        }
        std::size_t tailles[]={lampes.size(),vapeurs.size(),gouttes.size(),faisceaux.size()};
        for(auto e:effets){
            if(e.animation>=animations.size() || e.type>3 || e.premier>tailles[e.type] ||
               e.nombre>tailles[e.type]-e.premier) return false;
        }
        lampesFixes=lampes; vapeursFixes=vapeurs; gouttesFixes=gouttes; faisceauxFixes=faisceaux;
        return true;
    }
    void avancer(double t, const std::vector<JPPoseGuidee>& guidees={}){
        tempsImage=float(std::fmod(t,3600.));
        const bool ville=suite.ambiance==JPVille && suite.cycle==180;
        const double ciel=ville?jpHeureCiel(t):t;
        if(!lumieres.empty()) heure=jpInterpoler(lumieres.data(),unsigned(lumieres.size()),ciel);
        if(ville) heure.papier.w=float(ciel-180.*std::floor(ciel/180.));  // lue par le dessin du ciel et de la comète
        for(std::size_t i=0;i<animations.size();++i){
            auto a=animations[i];
            mobiles[i]=jpInstant(mouvements.data()+a.premier,a.nombre,points.data(),(poses[a.pose].flaque&2u)?ciel:t,poses[a.pose].base.w);
        }
        // Les sources de lumière et la géométrie suivent exactement la même pose.
        for(const auto& g:guidees)
            if(g.pose<parPose.size() && parPose[g.pose]) mobiles[parPose[g.pose]-1]=g.mouvement;
        for(const JPEffet& e:effets){
            auto m=mobiles[e.animation]; auto a=poses[animations[e.animation].pose];
            auto situer=[&](JPVec4 p){return jpTransporter(a,m,p);};
            for(JPUInt i=e.premier;i<e.premier+e.nombre;++i){
                if(e.type==0) lampes[i]=situer(lampesFixes[i]);
                if(e.type==1) vapeurs[i]=situer(vapeursFixes[i]);
                if(e.type==2) {
                    auto g=gouttesFixes[i]; g.a=situer(g.a);
                    g.b.x=g.a.x;g.b.y=g.a.y;g.b.z=std::min(g.b.z,g.a.z);
                    gouttes[i]=g;
                }
                if(e.type==3) {
                    auto f=faisceauxFixes[i]; auto o=f.origine;auto d=f.direction;
                    auto u=situer(JPVec4{o.x+d.x,o.y+d.y,o.z+d.z,1});
                    f.origine=situer(o);
                    float x=u.x-f.origine.x,y=u.y-f.origine.y,z=u.z-f.origine.z;
                    float l=std::max(.000001f,std::sqrt(x*x+y*y+z*z));
                    f.direction={x/l,y/l,z/l,d.w}; faisceaux[i]=f;
                }
            }
        }
        if(suite.ambiance==JPVille){
            double s=ciel-std::floor(ciel/suite.cycle)*suite.cycle;
            float aube=s>150.?float(std::sin((s-150.)*jpMouvement::tau/60.)):0.f;
            for(std::size_t i=0;i<vapeurs.size();i++) if(vapeursFixes[i].z<suite.limites.y+.06f)
                vapeurs[i].w=vapeursFixes[i].w*aube;
        }
    }
    const JPMobile* mobile(const JPBloc& b) const {
        auto i=parPose[b.premierePose];
        return i?&mobiles[i-1]:nullptr;
    }
    JPBloc placer(const JPBloc& b) const {
        if(auto m=mobile(b)) return jpBlocMobile(b,poses[b.premierePose],*m);
        return b;
    }
};
#endif

#ifndef __METAL_VERSION__
// Un passage par mobile qui franchit un bord suffit, même si les indices sont
// répartis entre plusieurs matériaux. Un objet est traité au niveau fin.
inline void jpFermerBord(std::vector<JPSommet>& sortie,const JPObjet& objet,const JPSommet* sommets,
                          const JPUInt* indices,const JPBloc* blocs,JPUInt n,const JPPose& pose,
                          const JPMobile& mobile,float demi) {
    std::vector<JPSommet> v(objet.sommets);
    JPVec4 bas={demi,demi,0,0},haut={-demi,-demi,0,0};
    for(JPUInt i=0;i<objet.sommets;++i) {
        auto& q=v[i]; q=sommets[objet.premierSommet+i];
        auto p=jpPlacer(pose,jpDeplacer(mobile,JPVec4{q.x,q.y,q.z,1}));
        q.x=p.x; q.y=p.y; q.z=p.z;
        bas.x=std::min(bas.x,p.x);bas.y=std::min(bas.y,p.y);
        haut.x=std::max(haut.x,p.x);haut.y=std::max(haut.y,p.y);
    }
    std::vector<JPUInt> ids;
    for(JPUInt i=0;i<n;++i){
        auto& b=blocs[i];
        if(b.type==JPTraits || b.type==JPCiel || b.premierePose+1!=pose.numero) continue;
        for(JPUInt j=0;j<b.nombre[0];++j) ids.push_back(indices[b.premier[0]+j]-objet.premierSommet);
    }
    for(int s:{-1,1}){
        if(bas.x<demi*s && haut.x>=demi*s) jpCoupe::fermer(sortie,v.data(),ids.data(),unsigned(ids.size()),demi,0,s);
        if(bas.y<demi*s && haut.y>=demi*s) jpCoupe::fermer(sortie,v.data(),ids.data(),unsigned(ids.size()),demi,1,s);
    }
}
#endif
