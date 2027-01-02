#pragma once
// Gravure. Ce que partagent le moteur, Metal et l'aperçu du serveur : données de l'image, préparation, formules du dessin.
// Les formules (partie GV_DESSIN) sont lues telles quelles par Metal et par GLSL : ni pointeur, ni référence, ni texture ici.
// Mètres, z en haut, matrices à profondeur 0 à 1. Blanc, tons et couvertures sont des parts de lumière ; `gvEncre` donne le sRGB.

#ifndef GV_GLSL
#include "Encre.h"
#endif

#define GV_LAMPES 16              // lampes du lieu éclairant à la fois, les plus proches de l'œil
#define GV_COTE_TORCHE 1536       // ombre de la lampe tenue
#define GV_COTE_FACE 384          // ombre d'une face d'une lampe du lieu ; six faces côte à côte
#define GV_FOND_TENU .02f         // part de la profondeur réservée à ce qui est tenu : jamais derrière un mur
#define GV_PRES .055f
#define GV_LOIN 110.f
#define GV_TENU_PRES .03f
#define GV_TENU_LOIN 3.f
#define GV_TORCHE_PRES .05f
#define GV_TORCHE_LOIN 16.f
#define GV_TORCHE_TAN 1.03f       // tangente du demi-angle couvert par l'ombre de la lampe tenue
#define GV_FACE_PRES .045f        // le culot d'une ampoule ne lui fait pas d'ombre ; plus loin, ce plan couperait les abat-jour en facettes
#define GV_FACE_TAN 1.03f         // un peu plus que 90 degrés, pour filtrer sans couture entre deux faces

struct GVCadre {
    JPMatrice cadre;              // monde vers image
    JPMatrice inverse;
    JPMatrice torcheVue;          // monde vers ombre de la lampe tenue
    JPMatrice tenu;               // repère de l'œil (x droite, y haut, z arrière) vers image
    JPVec4 oeil;                  // xyz, w mètres par pixel à un mètre
    JPVec4 avant, droite, haut;   // axes du regard ; avant.w hauteur de l'image / 1500
    JPVec4 torche;                // xyz, w force de l'instant, tremblement compris
    JPVec4 axe;                   // direction du faisceau, w force sans tremblement
    JPVec4 image;                 // largeur, hauteur, temps, lumière du lieu autour de l'œil
    JPVec4 etat;                  // peur, ce qui reste de lumière (1 - noir), nombre de lampes, rapport largeur / hauteur
    JPVec4 lune;                  // direction vers la lune, w force
    JPVec4 carteOmbre, altitude, terrain;   // JPCartes
    JPVec4 pente;                 // xy pentes de la carte d'ombre
    JPVec4 lieux[GV_LAMPES];      // xyz, w portée
    JPVec4 forces[GV_LAMPES];     // x force reçue, courant et effacement compris ; y ligne dans les ombres ; z rayon du halo ; w ampoule allumée, 0 à 1
};
// Une forme déplacée depuis son repos : trois lignes, puis genre (0 lieu, 1 tenu, 2 rôdeur, 3 rôdeur dans l'ombre) et force d'ampoule.
struct GVObjet { JPVec4 x, y, z, genre; };
// Sommet à quatre os, disposition commune au rôdeur (ROSommet) et aux objets tenus (TNSommet).
#ifndef GV_GLSL
struct GVSommetPeau { JPSommet s; JPUInt fil, os, poids; };
struct GVOs { JPVec4 l[3]; };
#endif

// ---------------------------------------------------------------- préparation, processeur seulement
#if !defined(__METAL_VERSION__) && !defined(GV_GLSL)
#include <algorithm>
#include <cmath>
#include <vector>
static_assert(sizeof(GVCadre)==4*64+13*16+2*16*GV_LAMPES && sizeof(GVObjet)==64);

struct GVVue {                    // ce que le jeu demande, sans type Apple
    float oeil[3]={0,0,1.62f}, cap=0, site=0, roulis=0, champ=0, lampe=0, manivelle=0, courant=0, peur=0, noir=0;
    double temps=0;
    bool posee=false; float ou[3]={0,0,0}, versOu=0;   // la lampe est posée dans le lieu : où, et vers quel cap
};
struct GVV { float x=0,y=0,z=0; };
inline GVV operator+(GVV a,GVV b){return{a.x+b.x,a.y+b.y,a.z+b.z};}
inline GVV operator-(GVV a,GVV b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline GVV operator*(GVV a,float k){return{a.x*k,a.y*k,a.z*k};}
inline float gvPt(GVV a,GVV b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline GVV gvCroix(GVV a,GVV b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline GVV gvUn(GVV a){float l=std::sqrt(gvPt(a,a));return l>1e-9f?a*(1/l):GVV{1,0,0};}
inline JPVec4 gv4(GVV a,float w){return JPVec4{a.x,a.y,a.z,w};}

/// Vue en perspective : r droite, u haut, f devant, o œil, kx ky tangentes des demi-champs.
inline JPMatrice gvPerspective(GVV r,GVV u,GVV f,GVV o,float kx,float ky,float pres,float loin,float part0=0) {
    const float sx=1/kx, sy=1/ky, sz=loin/(loin-pres), k=1-part0; JPMatrice m;
    auto col=[&](float a,float b,float c,float d,float e){ return JPVec4{a*sx,b*sy,k*(c*sz+d)+part0*e,e}; };
    m.columns[0]=col(r.x,u.x,f.x,0,f.x); m.columns[1]=col(r.y,u.y,f.y,0,f.y); m.columns[2]=col(r.z,u.z,f.z,0,f.z);
    m.columns[3]=col(-gvPt(r,o),-gvPt(u,o),-gvPt(f,o),-pres*sz,-gvPt(f,o));
    return m;
}
/// L'inverse exact d'une telle vue, écrit à la main pour ne dépendre d'aucune bibliothèque.
inline JPMatrice gvInverse(GVV r,GVV u,GVV f,GVV o,float kx,float ky,float pres,float loin,float part0) {
    // clip (x,y,z,w), w = distance devant : p = o + r*x*kx + u*y*ky + f*w ; w' = 1 rendu à partir de z et w.
    const float sz=loin/(loin-pres), k=1-part0, a=k*sz+part0, b=-k*pres*sz;   // z = a*w + b
    JPMatrice m; m.columns[0]=gv4(r*kx,0); m.columns[1]=gv4(u*ky,0); m.columns[2]=gv4(o*(1/b),1/b); m.columns[3]=gv4(f-o*(a/b),-a/b);
    return m;
}
inline JPVec4 gvFois(const JPMatrice& m,JPVec4 v) {
    const auto& c=m.columns; auto l=[&](float a,float b,float d,float e){return a*v.x+b*v.y+d*v.z+e*v.w;};
    return JPVec4{l(c[0].x,c[1].x,c[2].x,c[3].x),l(c[0].y,c[1].y,c[2].y,c[3].y),l(c[0].z,c[1].z,c[2].z,c[3].z),l(c[0].w,c[1].w,c[2].w,c[3].w)};
}
/// Les six faces d'une lampe : l'axe principal, puis droite et haut. Même table que gvFace.
inline JPMatrice gvFaceVue(JPVec4 lampe,int face,float portee) {
    const float s=face&1?-1.f:1.f; GVV f,r,u;
    if(face<2){f={s,0,0};r={0,1,0};u={0,0,1};} else if(face<4){f={0,s,0};r={1,0,0};u={0,0,1};} else {f={0,0,s};r={1,0,0};u={0,1,0};}
    return gvPerspective(r,u,f,{lampe.x,lampe.y,lampe.z},GV_FACE_TAN,GV_FACE_TAN,GV_FACE_PRES,portee);
}
struct GVBords {                  // écarter ce qui n'est pas dans une vue
    JPVec4 plans[5];
    explicit GVBords(const JPMatrice& m) {
        const auto& c=m.columns; auto lig=[&](int i){ auto q=[&](JPVec4 v){return i==0?v.x:i==1?v.y:i==2?v.z:v.w;}; return JPVec4{q(c[0]),q(c[1]),q(c[2]),q(c[3])}; };
        const JPVec4 x=lig(0),y=lig(1),w=lig(3); auto mel=[](JPVec4 a,JPVec4 b,float k){return JPVec4{a.x+k*b.x,a.y+k*b.y,a.z+k*b.z,a.w+k*b.w};};
        plans[0]=mel(w,x,1);plans[1]=mel(w,x,-1);plans[2]=mel(w,y,1);plans[3]=mel(w,y,-1);plans[4]=w;
    }
    bool dehors(JPVec4 c,JPVec4 d) const { for(const auto& p:plans) if(p.x*c.x+p.y*c.y+p.z*c.z+p.w < -(std::abs(p.x)*d.x+std::abs(p.y)*d.y+std::abs(p.z)*d.z)) return true; return false; }
};

/// Tout ce qui se déduit de la vue. Les lampes viennent de gvChoisir.
inline void gvPreparer(GVCadre& c,const GVVue& v,float largeur,float hauteur,const JPMonde& m,JPVec4 pentes) {
    const float champ=v.champ>.05f?v.champ:1.13f, ky=std::tan(champ*.5f), kx=ky*largeur/hauteur;
    const GVV o{v.oeil[0],v.oeil[1],v.oeil[2]}, f{std::cos(v.site)*std::cos(v.cap),std::cos(v.site)*std::sin(v.cap),std::sin(v.site)};
    const GVV plat{std::cos(v.cap),std::sin(v.cap),0}, d0{std::sin(v.cap),-std::cos(v.cap),0}, h0=gvCroix(d0,f);
    const float cr=std::cos(v.roulis), sr=std::sin(v.roulis); const GVV d=d0*cr+h0*sr, h=h0*cr-d0*sr;
    c.cadre=gvPerspective(d,h,f,o,kx,ky,GV_PRES,GV_LOIN,GV_FOND_TENU);
    c.inverse=gvInverse(d,h,f,o,kx,ky,GV_PRES,GV_LOIN,GV_FOND_TENU);
    c.tenu=gvPerspective({1,0,0},{0,1,0},{0,0,-1},{0,0,0},kx,ky,GV_TENU_PRES,GV_TENU_LOIN);
    c.oeil=gv4(o,2*ky/hauteur); c.avant=gv4(f,hauteur/1500.f); c.droite=gv4(d,0); c.haut=gv4(h,0);
    // La lampe est à gauche, sous l'œil, à moins d'un corps de lui : elle ne traverse jamais un mur que le corps ne traverse pas.
    const float tour=v.manivelle; const GVV sens{std::cos(v.versOu),std::sin(v.versOu),0};
    const GVV t=v.posee?GVV{v.ou[0],v.ou[1],v.ou[2]+.12f}+sens*.10f:o+d0*-.20f+GVV{0,0,-.26f}+plat*.11f;
    const GVV vise=(v.posee?t+sens*3.6f+GVV{0,0,.25f}:o+f*3.6f)+d0*(.022f*std::sin(tour))+h0*(.016f*std::cos(tour));
    const GVV a=gvUn(vise-t), dt=gvUn(gvCroix(a,std::abs(a.z)<.99f?GVV{0,0,1}:plat)), ht=gvCroix(dt,a);
    const float reste=1-std::clamp(v.noir,0.f,1.f), force=std::clamp(v.lampe,0.f,1.f);
    c.torche=gv4(t,force*(.955f+.045f*std::cos(tour))); c.axe=gv4(a,force);
    c.torcheVue=gvPerspective(dt,ht,a,t,GV_TORCHE_TAN,GV_TORCHE_TAN,GV_TORCHE_PRES,GV_TORCHE_LOIN);
    c.image=JPVec4{largeur,hauteur,float(std::fmod(v.temps,3600.)),std::clamp(v.courant,0.f,1.f)};
    c.etat.x=std::clamp(v.peur,0.f,1.f); c.etat.y=reste*reste; c.etat.w=largeur/hauteur;
    const GVV l=gvUn({pentes.x,pentes.y,1}); c.lune=gv4(l,1); c.pente=JPVec4{pentes.x,pentes.y,0,0};
    c.carteOmbre=m.cartes.ombre; c.altitude=m.cartes.altitude; c.terrain=m.cartes.terrain;
}
/// Les lampes les plus proches. Au-delà de GV_LAMPES, la dernière gardée s'éteint avant de céder sa place : aucun saut.
/// `allumees` : la force de chacune ; sans elles, toutes suivent le courant.
/// `lignes` : la lampe rangée à chaque ligne des ombres, -1 si libre ; une lampe gardée garde sa ligne.
inline void gvChoisir(GVCadre& c,const std::vector<JPVec4>& lampes,int* lignes,const float* allumees=nullptr) {
    std::vector<std::pair<float,int>> l; l.reserve(lampes.size());
    for(size_t i=0;i<lampes.size();++i){ const auto& a=lampes[i]; const GVV e{a.x-c.oeil.x,a.y-c.oeil.y,a.z-c.oeil.z}; l.push_back({std::sqrt(gvPt(e,e)),int(i)}); }
    std::sort(l.begin(),l.end());
    const float seuil=l.size()>GV_LAMPES?l[GV_LAMPES].first:1e9f; const int n=int(std::min<size_t>(l.size(),GV_LAMPES));
    bool pris[GV_LAMPES]={}; int ou[GV_LAMPES];
    for(int i=0;i<n;++i){ ou[i]=-1; for(int k=0;k<GV_LAMPES;++k) if(lignes[k]==l[i].second) {ou[i]=k;pris[k]=true;} }
    for(int i=0;i<n;++i) if(ou[i]<0) for(int k=0;k<GV_LAMPES;++k) if(!pris[k]) {ou[i]=k;pris[k]=true;lignes[k]=l[i].second;break;}
    for(int k=0;k<GV_LAMPES;++k) if(!pris[k]) lignes[k]=-1;
    const float courant=c.image.w; c.image.w=0;
    for(int i=0;i<GV_LAMPES;++i) {
        if(i>=n){c.lieux[i]=c.forces[i]=JPVec4{0,0,0,0};continue;}
        const JPVec4 a=lampes[l[i].second]; const float f=allumees?std::clamp(allumees[l[i].second],0.f,1.f):courant, r=std::clamp(a.w,.2f,2.f), fin=std::clamp((seuil-l[i].first)/1.5f,0.f,1.f);
        c.lieux[i]=JPVec4{a.x,a.y,a.z,3.2f+2.2f*r}; c.forces[i]=JPVec4{f*fin*(.55f+.45f*std::min(r,1.5f)),float(ou[i]),.16f+.17f*r,f};
        const float t=std::clamp((1.7f*c.lieux[i].w-l[i].first)/c.lieux[i].w,0.f,1.f); c.image.w=std::max(c.image.w,f*t*t*(3-2*t));
    }
    c.etat.z=float(n);
}
#endif

// ---------------------------------------------------------------- formules du dessin, Metal et GLSL
#if defined(__METAL_VERSION__) || defined(GV_GLSL)
#ifdef GV_GLSL
#define GV_F
#else
#define GV_F static inline
#endif

struct GVPoint {                  // une surface vue par un pixel
    float3 p, n;                  // dans le monde
    float3 q, m;                  // au repos : c'est là que les tailles sont accrochées
    float3 qx, qy;                // ce que q change d'un pixel à l'autre
    float3 fil;                   // sens imposé des tailles, nul si la forme décide
    float clair, matiere, piece, creux;
    float grain;                  // 0 taille franche, 1 taille brisée d'un tissu
};
struct GVTrace { float blanc, jaune, ton; };

GV_F float gvBorne(float a){return clamp(a,0.f,1.f);}
GV_F float gvHasard(float a){float x=fract(a*.1031f);x*=x+33.33f;x*=x+x;return fract(x);}
GV_F float gvHasard2(float2 p){float3 a=fract(float3(p.x,p.y,p.x)*float3(.1031f,.1030f,.0973f));a+=dot(a,a.yzx+33.33f);return fract((a.x+a.y)*a.z);}
/// Bruit doux, de -1 à 1, fait d'ondes : continu, sans table, le même partout.
GV_F float gvOndes(float3 p){
    float3 a=float3(dot(p,float3(2.82f,-.77f,1.23f)),dot(p,float3(-1.31f,3.54f,1.93f)),dot(p,float3(.34f,-2.14f,3.84f)));
    float3 s=sin(a); return .5f*sin(a.x+1.7f*s.y+s.z)+.3f*sin(a.y+1.3f*s.z)+.2f*s.x;
}
GV_F float gvBruit(float2 p){
    float2 i=floor(p),f=p-i; f=f*f*(3.f-2.f*f);
    return mix(mix(gvHasard2(i),gvHasard2(i+float2(1.f,0.f)),f.x),mix(gvHasard2(i+float2(0.f,1.f)),gvHasard2(i+1.f),f.x),f.y);
}
/// Part d'un pixel couverte par un trait de demi-largeur h centré à x, en pixels. Exacte aussi sous le pixel : rien ne scintille.
GV_F float gvCouvre(float x,float h){return gvBorne(h-x+.5f)-gvBorne(-h-x+.5f);}

/// Une famille de tailles : les plans perpendiculaires à `axe` coupent la surface, comme un burin qui la contourne.
/// Leur écart suit la taille à l'écran par doublements ; une taille sur deux naît ou s'efface en s'amincissant, les autres restent en place.
GV_F float gvTailles(float3 q,float3 axe,float3 qx,float3 qy,float ton,float echelle,float grain){   // echelle : gvFin compris
    if(ton<=.003f) return 0.f;
    float pas=max(length(float2(dot(axe,qx),dot(axe,qy))),1e-6f);
    float phi=dot(q,axe)+.0060f*sin(dot(q,float3(3.1f,2.3f,2.7f)))+.0018f*sin(dot(q,float3(-9.f,11.f,8.f)));
    float o=log2(max(pas*5.4f*echelle,.0008f))+1.9f*(1.f-sqrt(ton));      // dans l'ombre les tailles s'écartent
    float e=exp2(floor(o)),f=o-floor(o),nait=1.f-smoothstep(0.f,1.f,f),px=e/pas;
    float u=phi/(2.f*e),i=floor(u+.5f),d=abs(u-i)*2.f,j=2.f*floor(u)+1.f;
    float2 rang=float2(gvHasard(i*2.f*e*731.f+3.f),gvHasard(j*e*731.f+3.f));  // la même taille garde son tremblé à toute distance
    float3 a=q/(11.f*e),b=q/(22.f*e);
    float ng=mix(gvOndes(a+rang.x*19.f),gvOndes(b+rang.x*19.f),f),nf=mix(gvOndes(a+rang.y*19.f),gvOndes(b+rang.y*19.f),f);
    float2 nn=float2(ng,nf),t=ton*(1.f+(.20f+grain)*min(nn,float2(0.f,0.f))+min(.20f+grain,.38f)*max(nn,float2(0.f,0.f))+.22f*(rang-.5f))-(.022f+.09f*grain)*max(float2(-ng,-nf)-.15f,float2(0.f,0.f));
    t=clamp(t,float2(0.f,0.f),float2(1.f,1.f));
    float w=t.x/(1.f+nait),v=t.y*nait/(1.f+nait);
    return gvBorne(gvCouvre(d*px,w*px)+gvCouvre((1.f-d)*px,v*px));
}
/// Les numéros de matière d'Encre, du rôdeur et des objets tenus ramenés à ceux que ce dessin connaît.
/// 0 mate, 1 bois, 4 et 5 feuillage, 6 métal, 10 ampoule, 12 glacé, 13 verre, 20 noir complet,
/// 21 boit la lumière : une masse noire dont un seul bord prend quelques tailles ; 22 de même, en mèches ; 23 de même, mais à un bras elle se sculpte.
GV_F float gvMatiere(float m,float genre){
    if(genre>1.5f) return m==5.f?20.f:(m==3.f?22.f:(m==1.f?23.f:(m==2.f?21.f:0.f)));
    if(m==8.f) return 12.f;                    // l'eau luit, elle n'a pas de matière à graver
    if(m<32.f) return m;
    if(m==42.f||m==40.f) return 10.f;
    if(m==37.f||m==38.f||m==39.f||m>=44.f&&m<=46.f) return 6.f;
    return m==43.f?12.f:(m==35.f?20.f:0.f);
}
/// Combien les tailles se brisent : la peau et les cheveux peu, le tissu beaucoup, un objet dur à peine.
GV_F float gvGrain(float m,float genre){ return genre>1.5f?(m==2.f?.85f:.25f):(m>=34.f&&m<=36.f?.85f:(m==32.f||m==33.f?.25f:.12f)); }
/// Toujours plus sombre que ce qu'on éclaire. Ce qui est tenu, dans le repère de l'œil : la lueur du réflecteur par la tranche, puis ce que la pièce éclairée renvoie.
GV_F float gvMain(float3 p,float3 n,float force){
    float3 l=float3(-.10f,-.12f,-.50f)-p; float d2=dot(l,l);
    return force*(.20f*gvBorne(dot(n,l)/sqrt(max(d2,1e-4f))*.7f+.3f)/(1.f+9.f*d2)+.10f*gvBorne(.42f+.38f*n.y-.30f*n.x));
}
/// De près le burin s'affine : à moins de 60 cm de l'œil, les tailles se resserrent.
GV_F float gvFin(float loin){return mix(.50f,1.f,smoothstep(.30f,.75f,loin));}
/// Où accrocher les tailles d'un tissu : un creux les écarte en travers de leur sens, elles contournent les plis.
GV_F float3 gvPlisser(float3 q,float3 m,float3 fil,float creux){return q+cross(m,fil)*(.012f*creux);}
/// Un pli : deux faces qui se rencontrent, ou deux pièces dans le même plan.
GV_F float gvPli(float3 n,float3 a,float3 b,float3 c,float3 d,float4 pieces,float piece){
    float k=min(min(dot(n,a),dot(n,b)),min(dot(n,c),dot(n,d)));
    float4 e=abs(pieces-piece); return max(1.f-smoothstep(.55f,.88f,k),.55f*step(.003f,max(max(e.x,e.y),max(e.z,e.w))));
}
/// Les numéros de pièce qui font un joint. Sur ce qui est tenu, seules les coutures du tissu : la peau n'en a pas entre la paume et le pouce.
GV_F float4 gvJoint(float4 pieces,float z){ return z<GV_FOND_TENU?pieces*step(float4(.07f,.07f,.07f,.07f),pieces):pieces; }
GV_F float2 gvOcta(float3 n){
    float2 p=n.xy/max(.0001f,abs(n.x)+abs(n.y)+abs(n.z));
    if(n.z<0.f) p=(1.f-abs(p.yx))*(step(float2(0.f,0.f),p)*2.f-1.f);
    return p*.5f+.5f;
}
GV_F float3 gvNormale(float2 code){
    float2 p=code*2.f-1.f; float3 n=float3(p,1.f-abs(p.x)-abs(p.y)); float a=max(-n.z,0.f);
    n.x+=n.x<0.f?a:-a; n.y+=n.y<0.f?a:-a; return normalize(n);
}
GV_F float3 gvAxe(int i){
    float3 a=i<3?float3(i==0?1.f:0.f,i==1?1.f:0.f,i==2?1.f:0.f):(i<5?float3(.7071f,i==3?.7071f:-.7071f,0.f):(i<7?float3(.7071f,0.f,i==5?.7071f:-.7071f):float3(0.f,.7071f,i==7?.7071f:-.7071f)));
    return a;
}
/// La lumière reçue devient de la matière enlevée. Une famille, puis une seconde qui la croise dans les clairs.
GV_F float gvGraver(GVPoint s,float ton,float echelle){
    if(ton<=.003f) return 0.f;
    float grain=(s.matiere==4.f||s.matiere==5.f)?.45f:0.f;
    float un=min(ton,.50f+.20f*ton),deux=(ton-un)/max(1.f-un,.01f);
    if(dot(s.fil,s.fil)>.04f){
        // Un corps vivant se grave dans sa longueur, sans jamais être croisé.
        // Neuf familles de plans ; chacune trace un seul sens sur la peau, celle qui suit le mieux le fil l'emporte. Moins de familles : des escaliers.
        float3 g=normalize(s.fil); float w[9],somme=1e-6f,c=0.f;
        for(int i=0;i<9;++i){ float3 k=cross(s.m,gvAxe(i)); w[i]=pow(abs(dot(k,g))*length(k)+1e-4f,20.f); somme+=w[i]; }
        ton/=1.f+.62f*ton;      // même en pleine lampe, l'encre reste entre les tailles : un corps blanc n'a plus de forme
        for(int i=0;i<9;++i) if(w[i]>.05f*somme) c+=gvTailles(s.q,gvAxe(i),s.qx,s.qy,ton*w[i]/somme,echelle*.82f,s.grain);
        return gvBorne(c);
    }
    float sol=smoothstep(.62f,.80f,abs(s.m.z)),rang=s.matiere==0.f||s.matiere==6.f?.31f:s.piece,h=gvHasard(rang*37.f+1.f),g=gvHasard(rang*53.f+7.f),c=0.f;
    if(sol<.98f){
        float a=6.2832f*g,b=.20f+.34f*h;
        float3 x=float3(cos(a)*sin(b),sin(a)*sin(b),cos(b)),y=normalize(float3(cos(a+.9f),sin(a+.9f),.62f));
        c=gvTailles(s.q,x,s.qx,s.qy,un*(1.f-sol),echelle,grain);
        if(deux>.003f) c+=(1.f-c)*gvTailles(s.q,y,s.qx,s.qy,deux*(1.f-sol),echelle,grain);
    }
    if(sol>.02f){
        float a=.62f+.5f*(h-.5f);
        float3 x=float3(cos(a),sin(a),.12f),y=float3(cos(a+1.15f),sin(a+1.15f),-.10f);
        float k=gvTailles(s.q,x,s.qx,s.qy,un*sol,echelle,grain);
        if(deux>.003f) k+=(1.f-k)*gvTailles(s.q,y,s.qx,s.qy,deux*sol,echelle,grain);
        c+=(1.f-c)*k;
    }
    return gvBorne(c);
}

/// Lumière de la lampe tenue, avant son ombre : un cœur, une épaule, un bord irrégulier comme un verre mal coulé.
GV_F float gvTorche(float4 torche,float4 axe,float3 p,float3 n){
    float3 l=torche.xyz-p; float d2=dot(l,l),d=sqrt(d2); l/=max(d,.001f);
    float c=dot(-l,axe.xyz); if(c<.70f||axe.w<=0.f) return 0.f;
    float angle=acos(min(c,1.f));
    float cone=.982f*(1.f-smoothstep(.19f,.36f,angle))+.015f*(1.f-smoothstep(.36f,.765f,angle));
    // Plafonnée : tout près, il reste de l'encre entre les tailles. Puis elle s'éteint vite : au-delà de sept mètres, on devine.
    float r=cone*gvBorne(dot(n,l)*.93f+.07f)*9.5f/(1.f+.42f*d2)*(1.f-.93f*smoothstep(6.0f,9.4f,d));
    return r/sqrt(1.f+r*r*.76f);
}
/// Un corps à portée de bras : le verre de la lampe, large et trop proche, le sculpte par-dessous, hors du faisceau comme entre ses propres bras.
/// Rien ne déborde du côté sans lumière : il reste noir.
GV_F float gvProche(float4 torche,float3 p,float3 n){
    float3 l=torche.xyz-p; float d=length(l),k=1.f-smoothstep(.85f,1.55f,d); if(k<=0.f) return 0.f;
    return torche.w*k*1.25f*pow(gvBorne(dot(n,l)/max(d,.001f)*1.12f-.12f),1.7f);
}
/// Ce que la lampe tenue renvoie autour d'elle : de quoi lire les bords proches, sans ombre portée.
GV_F float gvRenvoi(float4 axe,float3 oeil,float3 p,float3 n){
    float3 v=oeil-p; float d2=dot(v,v);
    return axe.w*.020f*(.35f+.65f*abs(dot(n,v))/max(sqrt(d2),.001f))/(1.f+.30f*d2);
}
GV_F float gvLampeLieu(float4 lieu,float4 force,float3 p,float3 n){
    float3 l=lieu.xyz-p; float d2=dot(l,l),k=gvBorne(1.f-d2/(lieu.w*lieu.w)); if(k<=0.f) return 0.f;
    float f=force.x*k*gvBorne(dot(n,l)/sqrt(max(d2,1e-4f))*.9f+.1f)*2.5f/(.45f+1.05f*d2);
    return f*(.32f+.68f*smoothstep(.06f,.46f,f));   // une ampoule tient un coin ; plus loin, quelques tailles fines, puis le noir au bout de sa portée
}
/// xy dans la face, z profondeur, w numéro de face. Même table que gvFaceVue.
GV_F float4 gvFace(float3 v,float portee){
    float3 a=abs(v); float f,m; float2 u;
    if(a.x>=a.y&&a.x>=a.z){f=v.x<0.f?1.f:0.f;m=a.x;u=v.yz;}
    else if(a.y>=a.z){f=v.y<0.f?3.f:2.f;m=a.y;u=v.xz;}
    else{f=v.z<0.f?5.f:4.f;m=a.z;u=v.xy;}
    m=max(m,.0001f); return float4(u/(m*GV_FACE_TAN),(m-GV_FACE_PRES)*portee/((portee-GV_FACE_PRES)*m),f);
}
/// Un reste de nuit. `lune` et `ciel` : 1 si rien ne les cache.
GV_F float gvNuit(float4 lune,float3 n,float dehorsLune,float ciel){
    return lune.w*(.15f*dehorsLune*gvBorne(dot(n,lune.xyz))+.020f*ciel*(.55f+.45f*n.z));
}
/// Ce qui reste de la lumière sur une matière qui la boit.
GV_F float gvBoire(GVPoint s,float3 vue,float loin){
    float pres=1.f-smoothstep(.95f,1.70f,loin);
    float cote=dot(s.n,normalize(cross(vue,float3(0.f,0.f,1.f))+1e-5f)),bord=smoothstep(.60f,.96f,cote);
    float choix=smoothstep(-.15f,.45f,gvOndes(s.q*float3(9.f,9.f,1.7f)));       // le bord lui-même s'interrompt
    if(s.matiere==22.f) return .015f+.55f*smoothstep(.30f,.52f,gvOndes(s.q*float3(31.f,31.f,1.1f)));
    return mix(.015f+.75f*bord*choix,1.f,pres*(s.matiere==23.f?1.f:.16f));
}
/// Le dernier mot sur une surface. `torche` et `lieu` : lumières reçues, ombres comprises ; `proche` : part venue d'une ampoule toute proche.
GV_F GVTrace gvSurface(GVPoint s,float3 vue,float torche,float renvoi,float lieu,float proche,float nuit,float eclat,float feu,float reste,float echelle,float loin){
    GVTrace r; float encre=s.matiere==20.f?0.f:.16f+.84f*smoothstep(.02f,.80f,s.clair);
    float recu=(torche+renvoi+lieu)*encre*(1.f-.80f*s.creux)+nuit*(.5f+.5f*encre);
    if(s.matiere>20.5f) recu*=gvBoire(s,vue,loin);
    if(s.matiere==6.f||s.matiere==12.f||s.matiere==13.f) recu=recu*.62f+eclat*1.7f; else recu+=eclat*.10f;
    float ton=(1.f-exp(-recu*1.22f))*.88f; r.jaune=gvBorne(proche/max(recu,.05f))*step(.001f,proche);
    if(s.matiere==10.f){ float f=gvBorne(feu); ton=mix(ton,.90f+.10f*abs(dot(s.n,vue)),f); r.jaune=max(r.jaune,f); }
    r.ton=ton*reste; r.blanc=gvGraver(s,r.ton,echelle); return r;
}
GV_F float gvEclat(float3 n,float3 l,float3 v,float matiere){
    if(matiere!=6.f&&matiere!=12.f&&matiere!=13.f&&matiere!=1.f) return 0.f;
    float h=gvBorne(dot(n,normalize(l+v))); return matiere==1.f?pow(h,18.f):pow(h,42.f);
}
/// Le ciel, à peine moins noir que les toits : de longues tailles couchées, plus serrées à l'horizon.
GV_F float gvCiel(float3 d,float pixel,float echelle,float reste){
    float a=atan(d.y,d.x),h=d.z/max(length(d.xy),.05f),y=h*90.f+.5f*sin(a*3.f)+.21f*sin(a*11.f)+.06f*sin(a*31.f);
    float pas=max(pixel*90.f*(1.f+h*h),1e-5f),rang=floor(y+.5f),x=abs(y-rang)/pas,g=gvHasard(rang+90.f);
    float brise=smoothstep(-.25f,.40f,gvOndes(float3(a*2.1f+g*40.f,g*9.f,.3f*sin(a*5.f)))+.30f*exp(-3.f*abs(h)));
    return gvCouvre(x,.055f*brise*(.25f+1.1f*g*g)*exp(-1.6f*max(h,0.f))/pas)*.22f*reste;
}

/// Un pixel de l'image finie. `t` : blanc, jaune, ton, pièce ; `h b g d` : profondeur en haut, en bas, à gauche, à droite.
struct GVBord { float bord, devant, saut; };
GV_F GVBord gvBordProfond(float z,float4 v){
    // L'inverse de la distance est plat sur un plan : seul un vrai bord dépasse. Un sol vu en rasant ne se couvre pas de traits.
    // Ce qui est tenu occupe le tout premier fond : le déplier, et y voir des écarts d'un centimètre, sinon les doigts se fondent.
    float g=1.f; if(z<GV_FOND_TENU){ z/=GV_FOND_TENU; v=min(v/GV_FOND_TENU,float4(1.f,1.f,1.f,1.f)); g=3.f; }
    GVBord r; float x=1.f-z; float4 w=1.f-v;
    float2 c=abs(float2(w.x+w.y,w.z+w.w)-2.f*x); float k=max(c.x,c.y)/max(x,1e-6f);
    float loin=min(min(w.x,w.y),min(w.z,w.w)),pres=max(max(w.x,w.y),max(w.z,w.w));
    float e=(pres-loin)/max(pres,1e-6f);
    r.bord=smoothstep(.022f,.055f,k*g)*smoothstep(.006f,.020f,e*g); r.devant=step(pres-x,x-loin); r.saut=smoothstep(.10f,.45f,e); return r;   // une arête sans saut est un pli : en faire un bord la hacherait en pointillés
}
/// Bord de la planche : l'encre laissée autour, en coups irréguliers. La peur la fait avancer. 0 encre, 1 image.
GV_F float gvPlanche(float2 uv,float rapport,float peur){
    float2 a=min(uv,1.f-uv)*float2(rapport,1.f); float coin=min(a.x,a.y);
    float2 c=(uv-.5f)*float2(rapport,1.f); float ovale=length(c*float2(.80f,1.f));
    float tour=atan(c.y,c.x),b=gvBruit(float2(tour*9.f,3.f))*.6f+gvBruit(float2(tour*37.f,ovale*3.f))*.4f;
    float coup=gvBruit(float2((uv.x+uv.y*.35f)*rapport*190.f,uv.y*9.f));       // des coups de burin couchés
    float cadre=smoothstep(0.f,.010f,coin-.010f-.010f*b-.006f*coup);
    float serre=mix(1.02f,.40f,peur*(.7f+.3f*peur));
    return cadre*(1.f-smoothstep(-.10f,.10f,ovale-serre-(.24f*(coup-.5f)+.20f*(b-.5f))*(.30f+.70f*peur)));
}
GV_F float3 gvEncre(float blanc,float jaune){
    float3 c=mix(float3(.86f,.83f,.75f),float3(.80f,.60f,.055f),jaune)*blanc;    // en lumière
    return mix(1.055f*pow(max(c,float3(1e-6f,1e-6f,1e-6f)),float3(.41667f,.41667f,.41667f))-.055f,c*12.92f,step(c,float3(.0031308f,.0031308f,.0031308f)));
}
/// Une bande étroite à l'écran, moulure ou montant : ses deux bords sont tout près. Hachée, elle vibre et devient plus claire que tout.
/// `a` et `b`, `c` et `d` : ce qu'on voit de part et d'autre, normale puis pièce. 1 : ne garder que le filet de bord.
GV_F float gvAutre(float4 ici,float4 la){ return max(1.f-smoothstep(.80f,.95f,dot(ici.xyz,la.xyz)),step(.003f,abs(ici.w-la.w))*step(.26f,max(ici.w,la.w))); }
/// Un petit objet rond n'est pas une bande : il faut un plat, d'un côté au moins, ou moins de place encore. `a` et `b` : à six points.
GV_F float gvPlat(float4 ici,float4 a,float4 b){ return max(smoothstep(.985f,.998f,max(dot(ici.xyz,a.xyz),dot(ici.xyz,b.xyz))),gvAutre(ici,a)*gvAutre(ici,b)); }
/// Du plus loin au plus près, `bute` garde le premier pas où l'on sort de la bande, de chaque côté. La largeur est la même pour tous ses points : elle s'éteint d'un bloc, sans raie au milieu.
GV_F float4 gvButer(float4 bute,float4 ici,float4 a,float4 b,float4 c,float4 d,float pas){ return mix(bute,float4(pas,pas,pas,pas),step(.5f,float4(gvAutre(ici,a),gvAutre(ici,b),gvAutre(ici,c),gvAutre(ici,d)))); }
GV_F float gvEtroit(float4 bute,float2 plat){ return max((1.f-smoothstep(26.f,60.f,bute.x+bute.y))*plat.x,(1.f-smoothstep(26.f,60.f,bute.z+bute.w))*plat.y); }
/// Tout réunir : tailles, bords clairs dans l'ombre et noirs dans la lumière, puis ce qu'on devine sans lampe.
/// `fil` : point du monde vu, pour accrocher les traits brisés ; `loin` : sa distance ; `pli` : 1 sur une arête.
GV_F float3 gvImage(float4 t,float etroit,float voisin,GVBord b,float pli,float3 fil,float loin,float lampe,float courant,float reste,float2 uv,float rapport,float peur){
    float bord=max(b.bord,.75f*pli),ton=max(t.z,voisin*.8f);
    float clair=smoothstep(.015f,.16f,t.z)*(1.f-smoothstep(.34f,.62f,ton));     // un bord éclairé de peu se creuse, un bord en pleine lumière se garde noir
    float trait=(bord*b.devant*clair*.85f+pli*(1.f-b.bord)*clair*.35f)*(1.f-.72f*etroit);
    float garde=1.f-bord*max(1.f-b.devant,smoothstep(.45f,.70f,ton))*.96f;
    float casse=smoothstep(-.10f,.35f,gvOndes(fil*1.3f)+.45f*gvOndes(fil*3.7f+2.f));
    float devine=max(b.bord*b.devant*(.35f*exp(-1.1f*loin)+.30f*b.saut*exp(-.42f*loin)),.16f*pli*exp(-1.3f*loin))*casse;
    devine*=.42f*reste*(1.f-.75f*max(lampe,courant));
    float blanc=max(t.x*garde*(1.f-.98f*etroit*(1.f-t.y)),max(trait,devine));
    return gvEncre(blanc*gvPlanche(uv,rapport,peur),t.y);
}
/// Cinq points d'une étoile, en cases de la carte : une ombre douce sans tirage au sort.
#define GV_ETOILE(i) ((i)==0?float2(0.f,0.f):(i)==1?float2(1.3f,.5f):(i)==2?float2(-.5f,1.3f):(i)==3?float2(-1.3f,-.5f):float2(.5f,-1.3f))
/// Adoucit l'escalier d'un bord de forme et lui seul : les tailles, déjà justes, ne sont pas touchées. Quatre lectures à cheval sur les pixels.
GV_F float3 gvLisser(float3 m,float3 a,float3 b,float3 c,float3 d,float bord){ return mix(m,(a+b+c+d)*.25f,.75f*gvBorne(bord*1.5f)); }
/// Éclat d'une ampoule : de courts coups de burin qui partent d'elle, inégaux, jamais un cercle. `u` de -1 à 1.
GV_F float gvHalo(float2 u,float pixel){
    float r=length(u); if(r>=1.f||r<.20f) return 0.f;
    float a=(atan(u.y,u.x)+3.14159265f)*(52.f/6.2831853f),i=floor(a),g=gvHasard(i*3.f+5.f),h=gvHasard(i*7.f+2.f);
    float bout=.32f+.30f*g,debut=.22f+.10f*h,x=(a-i-.5f)*(6.2831853f/52.f)*r/max(pixel,1e-5f);
    return gvCouvre(x,.0095f*gvBorne((bout-r)/(bout-debut))*smoothstep(debut-.03f,debut+.03f,r)/max(pixel,1e-5f))*(1.f-.5f*r);
}
/// Le numéro de pièce rangé avec le pixel. Carreaux et pierres d'un même mur portent la même gravure : leurs numéros se serrent sous .26, et n'en font pas des bandes étroites.
GV_F float gvRanger(float piece,float matiere,float genre){ return genre>.5f?piece:(matiere==0.f||matiere==6.f?.25f*piece:.27f+.73f*piece); }
/// Les joints de pierre et de carrelage s'effacent en s'éloignant, avant de faire une grille.
GV_F float gvPliPierre(float pli,float piece,float z,float loin){ return z<GV_FOND_TENU||piece>.26f?pli:pli*mix(.8f,.18f,smoothstep(.8f,3.f,loin)); }
#endif
