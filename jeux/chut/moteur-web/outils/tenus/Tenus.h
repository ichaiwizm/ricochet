#pragma once
// Tenus. Ce que le joueur voit de lui-même : deux avant-bras, deux mains, la lampe et les objets tenus.
// Format de tenus.bin (rangé là où dit outils/tenus/ou.sh), lu par le moteur (C++) et par Metal. Écrit par outils/tenus/fabriquer.py.
//
// Repère de l'œil : mètres, x à droite, y en haut, -z devant. Rien à moins de 0,12 m de l'œil. Champ vertical prévu : 65 degrés.
// Tous les tableaux commencent sur 256 octets.
//
// Au dessin, une fois par image :
//   tenus::Mains mains;                             // une seule par joueur
//   mains.avancer(modele, ordre, dt);               // voir tenus::Ordre
//   palette : mains.palette, modele.e.os.nombre * 48 octets (plus de 4 Ko : un tampon, pas setVertexBytes)
//   pour chaque pièce i, si mains.visible(i) : dessiner modele.pieces[i].indices indices depuis .premierIndice
//   lampe : mains.ampoule (xyz, w = demi-angle du faisceau) et mains.faisceau (direction), dans le repère de l'œil
// Au sommet Metal : tnPeau(sommet, palette) rend position, normale et fil dans le repère de l'œil. tenus::versMonde donne le passage au monde.
// Le sommet a la même disposition de 36 octets que ROSommet du rôdeur ; seuls les numéros de matière diffèrent.
#include "../../ombres/Encre.h"

// Octet matière de `encre`. Commence à 32 pour ne se confondre ni avec Encre ni avec le rôdeur.
enum TNMatiere : JPUInt {
    TNChair = 32, TNOngle = 33,          // clair
    TNManteau = 34, TNDoublure = 35,     // drap de laine sombre ; envers, presque noir
    TNChemise = 36,                      // poignet de chemise, le plus clair
    TNTole = 37, TNBakelite = 38,        // tôle peinte, moyenne ; bakélite, très sombre et luisante
    TNNickel = 39, TNReflecteur = 40,    // métal clair ; miroir, éclairé quand la lampe l'est
    TNVerre = 41, TNAmpoule = 42,        // transparent ; émet selon la force de la lampe
    TNPorcelaine = 43, TNLaiton = 44, TNFer = 45, TNFil = 46, TNPapier = 47, TNCordon = 48
};
enum { TNOsMax = 128, TNDoigts = 15 };

struct TNSommet {
    JPSommet s;           // l'octet pièce de `encre` sépare les parties qui méritent un trait entre elles
    JPUInt fil;           // xyz signés sur 8 bits : sens de la hachure ; octet haut : creux, 0 ouvert à 255 fond de pli
    JPUInt os;            // quatre indices d'un octet
    JPUInt poids;         // quatre poids d'un octet, somme 255
};
struct TNMat { JPVec4 l[3]; };  // trois lignes d'une matrice 3 x 4

#ifdef __METAL_VERSION__
struct TNPoint { metal::float3 p, n, fil; float creux; };
inline metal::float3 tn10(JPUInt v) {
    metal::int3 e = metal::int3(int(v<<22)>>22, int(v<<12)>>22, int(v<<2)>>22);
    return metal::float3(e)/511.f;
}
inline TNPoint tnPeau(TNSommet v, constant TNMat* palette) {
    metal::float4 l0(0), l1(0), l2(0);
    for (int i=0;i<4;++i) {
        float k = float((v.poids>>(8*i))&255u)/255.f;
        constant TNMat& m = palette[(v.os>>(8*i))&255u];
        l0 += k*m.l[0]; l1 += k*m.l[1]; l2 += k*m.l[2];
    }
    metal::float4 p(v.s.x, v.s.y, v.s.z, 1.f);
    metal::float3 n = tn10(v.s.normale);
    metal::float3 f = metal::float3(int(v.fil<<24)>>24, int(v.fil<<16)>>24, int(v.fil<<8)>>24)/127.f;
    TNPoint r;
    r.p = metal::float3(dot(l0,p), dot(l1,p), dot(l2,p));
    r.n = metal::normalize(metal::float3(dot(l0.xyz,n), dot(l1.xyz,n), dot(l2.xyz,n)));
    r.fil = metal::float3(dot(l0.xyz,f), dot(l1.xyz,f), dot(l2.xyz,f));
    r.creux = float(v.fil>>24)/255.f;
    return r;
}
// La feuille : `s` au repos est dans le repère du papier, centré, x à droite, y en haut. Coordonnées du texte, 0 à 1, v vers le bas :
// uv = float2(.5 + s.x/taille.x, .5 - s.y/taille.y), seulement pour TNPapier et l'octet pièce TNRecto. `taille` : TNEntete.feuille.xy.
#else
#include <algorithm>
#include <cmath>
#include <string>
#endif
enum : JPUInt { TNRecto = 200, TNVerso = 201 };     // octet pièce de la feuille

#ifndef __METAL_VERSION__
struct TNOs { char nom[24]; std::int32_t parent; float pivot[3]; };        // pivot au repos, dans le repère de son objet ou de sa main
struct TNCle {                    // une main, et ce qu'elle tient, à un instant
    float p[3], contact;          // poignet dans le repère du clip ; contact : 0 à 1, combien la main est attirée par Ordre::cible
    float q[4];                   // xyzw. Sans rotation : paume vers le bas, doigts devant
    float coude[3], pli;          // où va l'avant-bras, toujours dans le repère de l'œil ; pli : feuille, 0 pliée à 1 ouverte
    float op[3], tenu;            // l'objet dans le repère de la main
    float oq[4];
    float doigts[TNDoigts][4];    // auriculaire, annulaire, majeur, index, pouce ; trois phalanges chacun, dans celle qui la porte
};
enum TNMode : JPUInt { TNBoucle = 0, TNUneFois = 1, TNAngle = 2, TNPas = 3 };  // ce qui fait avancer le clip : temps, temps, manivelle, pas
struct TNClip {
    char nom[24];
    JPUInt cote, mode;            // 0 gauche, 1 droite
    JPUInt images, premiere;      // en boucle, la dernière image précède la première
    JPUInt objet, repere;         // TNObjet tenu ; repère de p et q : 0 l'œil, 1 la lampe
    float duree, fondu;           // secondes
    float instant;                // la main se referme ou lâche ; -1 sinon
    float reprise[2], reserve;    // de la fin au début de ce passage tant que le jeu le demande (Ordre::remonte) ; 0 et 0 sinon
};
enum TNObjet : JPUInt { TNRien = 0, TNLampe = 1, TNFusible = 2, TNCleMaison = 3, TNCombine = 4, TNFeuille = 5, TNRemontoir = 6, TNObjets = 7 };
struct TNPiece {
    char nom[24];
    JPUInt premierIndice, indices, premierSommet, sommets;
    JPUInt quand;                 // 0 toujours, 1 bras gauche, 2 bras droit, sinon 16 + TNObjet
    JPUInt verre;                 // 1 : transparent, à dessiner après le reste
    float centre[3], rayon;       // au repos, repère de l'objet
};
struct TNEntete {
    char signature[8];            // « TENUS » puis trois zéros
    JPUInt version, entete;
    std::uint64_t longueur;
    JPPlage sommets, indices, os, pieces, clips, cles;
    JPUInt mainG, mainD;          // premier os de chaque bras : manche, poignet, main, 15 phalanges, 15 demi-plis
    JPUInt osLampe, osObjet[TNObjets];      // premier os de chaque objet
    JPUInt cordons;               // nombre d'os du cordon, à la suite de celui du combiné
    // Repère de la lampe : origine au milieu du corps, faisceau vers -z.
    float ampoule[3], demiAngle;
    float axe[3], bras;           // un point de l'axe de la manivelle (elle tourne autour de x), sa longueur
    float articulation[3], r0;    // où la poignée se replie, manivelle à 0 (en haut)
    float feuille[2], plis[2];    // largeur et hauteur ouverte ; hauteurs des deux plis
    float cordon[3], longueurCordon;        // départ du cordon dans le repère du combiné
    float laine[3], r1;           // nœud de laine dans le repère de la clé
    float prise[3], r2;           // milieu d'une prise, dans le repère de la main droite : le point amené sur Ordre::cible
    unsigned char reserve[236];
};
static_assert(sizeof(TNSommet)==36 && sizeof(TNMat)==48 && sizeof(TNOs)==40 && sizeof(TNCle)==320);
static_assert(sizeof(TNClip)==72 && sizeof(TNPiece)==64 && sizeof(TNEntete)==512);

namespace tenus {
struct Modele {
    TNEntete e{};
    const TNSommet* sommets=nullptr; const JPUInt* indices=nullptr; const TNOs* os=nullptr;
    const TNPiece* pieces=nullptr; const TNClip* clips=nullptr; const TNCle* cles=nullptr;
    int clip(const char* n) const { for (JPUInt i=0;i<e.clips.nombre;++i) if (!std::strcmp(clips[i].nom,n)) return int(i); return -1; }
    int piece(const char* n) const { for (JPUInt i=0;i<e.pieces.nombre;++i) if (!std::strcmp(pieces[i].nom,n)) return int(i); return -1; }
};
/// Les octets doivent rester en mémoire, alignés sur 16, tant que le modèle sert.
inline bool lire(const void* d, std::size_t n, Modele& m) {
    if (!d || n<sizeof(TNEntete)) return false;
    std::memcpy(&m.e,d,sizeof(TNEntete));
    const TNEntete& e=m.e;
    if (std::memcmp(e.signature,"TENUS\0\0",8) || e.version!=1 || e.entete!=512 || e.longueur!=n) return false;
    auto voir=[&](const JPPlage& p, std::size_t pas) { return p.pas==pas && p.nombre && p.octet%256==0 && p.octet>=512 && p.octet<=n && p.nombre<=(n-p.octet)/pas; };
    if (!voir(e.sommets,36)||!voir(e.indices,4)||!voir(e.os,40)||!voir(e.pieces,64)||!voir(e.clips,72)||!voir(e.cles,320)) return false;
    if (e.os.nombre>TNOsMax || e.pieces.nombre>32 || e.mainG+33>e.os.nombre || e.mainD+33>e.os.nombre || e.osLampe+3>e.os.nombre) return false;
    static constexpr JPUInt BESOIN[TNObjets]={0,3,1,2,1,3,1};
    for (JPUInt i=1;i<TNObjets;++i) if (e.osObjet[i]>=e.os.nombre || e.osObjet[i]+BESOIN[i]+(i==TNCombine?e.cordons:0)>e.os.nombre) return false;
    const char* o=static_cast<const char*>(d);
    m.sommets=reinterpret_cast<const TNSommet*>(o+e.sommets.octet); m.indices=reinterpret_cast<const JPUInt*>(o+e.indices.octet);
    m.os=reinterpret_cast<const TNOs*>(o+e.os.octet); m.pieces=reinterpret_cast<const TNPiece*>(o+e.pieces.octet);
    m.clips=reinterpret_cast<const TNClip*>(o+e.clips.octet); m.cles=reinterpret_cast<const TNCle*>(o+e.cles.octet);
    for (JPUInt i=0;i<e.pieces.nombre;++i) if (std::uint64_t(m.pieces[i].premierIndice)+m.pieces[i].indices>e.indices.nombre) return false;
    for (JPUInt i=0;i<e.clips.nombre;++i) { const TNClip& c=m.clips[i];
        if (!c.images || std::uint64_t(c.premiere)+c.images>e.cles.nombre || c.cote>1 || c.objet>=TNObjets || !(c.duree>0)) return false; }
    return true;
}

struct V { float x=0,y=0,z=0; };
inline V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float k){return{a.x*k,a.y*k,a.z*k};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V croix(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float norme(V a){return std::sqrt(dot(a,a));}
inline V unite(V a,V sinon={0,0,1}){float n=norme(a);return n>1e-7f?a*(1/n):sinon;}
inline V v3(const float* p){return{p[0],p[1],p[2]};}
struct Q { float x=0,y=0,z=0,w=1; };
inline Q operator*(Q a,Q b){return{a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};}
inline Q inv(Q q){return{-q.x,-q.y,-q.z,q.w};}
inline Q norme(Q q){float n=1/std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);return{q.x*n,q.y*n,q.z*n,q.w*n};}
inline V tourne(Q q,V v){V u{q.x,q.y,q.z};V t=croix(u,v)*2;return v+t*q.w+croix(u,t);}
inline Q axe(V a,float r){a=unite(a);float s=std::sin(r/2);return{a.x*s,a.y*s,a.z*s,std::cos(r/2)};}
inline Q mele(Q a,Q b,float k){float s=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w<0?-1.f:1.f;return norme(Q{a.x+(s*b.x-a.x)*k,a.y+(s*b.y-a.y)*k,a.z+(s*b.z-a.z)*k,a.w+(s*b.w-a.w)*k});}
inline Q vers(V a,V b){a=unite(a);b=unite(b);V c=croix(a,b);float s=norme(c),r=std::atan2(s,dot(a,b));if(s<1e-6f)return{};return axe(c,r);}
inline V vecteur(Q q){if(q.w<0)q={-q.x,-q.y,-q.z,-q.w};V u{q.x,q.y,q.z};float s=norme(u);return s<1e-7f?u*2:u*(2*std::atan2(s,q.w)/s);}
inline Q tour(V v){float r=norme(v);return r<1e-7f?Q{}:axe(v,r);}
struct Lieu { V p; Q q; };                                   // repère : tourner puis déplacer
inline Lieu operator*(Lieu a,Lieu b){return{a.p+tourne(a.q,b.p),a.q*b.q};}
inline V operator*(Lieu a,V p){return a.p+tourne(a.q,p);}
inline Lieu inv(Lieu a){Q q=inv(a.q);return{tourne(q,a.p)*-1,q};}
inline Lieu autour(V pivot,Q q){return{pivot-tourne(q,pivot),q};}
inline TNMat matrice(Lieu l,V e={1,1,1}) {
    V x=tourne(l.q,{e.x,0,0}),y=tourne(l.q,{0,e.y,0}),z=tourne(l.q,{0,0,e.z});
    return {{JPVec4{x.x,y.x,z.x,l.p.x},JPVec4{x.y,y.y,z.y,l.p.y},JPVec4{x.z,y.z,z.z,l.p.z}}};
}
/// De l'œil au monde du jeu (x est, y nord, z haut) : `cap`, `site` et `roulis` de traque::Vue.
inline Lieu versMonde(float x,float y,float z,float cap,float site,float roulis=0) {
    Q debout=axe({1,0,0},1.57079633f);                       // y en haut devient z en haut, -z devient le nord
    return {{x,y,z},axe({0,0,1},cap-1.57079633f)*debout*axe({1,0,0},site)*axe({0,0,1},-roulis)};
}

enum class Action : std::uint8_t { Aucune, Prendre, Porte, Decrocher, Remonter, Reveil };

/// Ce que le jeu demande à cette image. Rien n'est obligatoire : tout à zéro donne la main gauche et sa lampe, au repos.
struct Ordre {
    bool tourne=false;            // la main droite est sur la manivelle
    float manivelle=0;            // angle de la manivelle, radians (traque::Vue::manivelle) ; croissant : le haut part vers l'avant
    bool court=false, accroupi=false, souffle=false;
    bool lit=false;               // un texte est ouvert : la feuille monte devant les yeux
    std::string tient;            // traque::Vue::tient. Un nouvel objet déclenche « prendre » tout seul
    Action action=Action::Aucune; // vrai une seule image ; joué jusqu'au bout
    bool remonte=false;           // vrai tant qu'il remonte une horloge : le tour de clé se répète, la main redescend quand il cesse
    float vitesse=0, pas=0;       // m/s ; phase du pas, radians, 2 pi pour deux pas (0 et 0 : le temps en tient lieu)
    float peur=0;                 // 0 à 1 : les mains tremblent
    float site=0, roulis=0;       // pour que la laine et le cordon pendent droit
    bool aCible=false; V cible;   // poignée, objet, clé d'horloge, dans le repère de l'œil : la main va dessus (à 35 cm près)
    bool aCordon=false; V cordon; // où le cordon rejoint le téléphone, dans le repère de l'œil
    bool lampe=true;              // faux : elle est posée ailleurs (traque::Vue::enMain), la main gauche descend
    float replie=0;               // 1 : poignée de la manivelle rabattue
};

class Mains {
public:
    TNMat palette[TNOsMax];
    JPVec4 ampoule{}, faisceau{};                            // repère de l'œil ; ampoule.w : demi-angle, radians
    Lieu lampe, droite, gauche, objet;                       // repères courants, pour le son ou un accrochage
    float ouverte=0;                                         // la feuille, 0 pliée à 1 ouverte : le texte s'affiche au-delà de 0,9
    bool visible(int piece) const { return (vues_>>piece)&1u; }
    bool occupee() const { return action_!=Action::Aucune; }
    const char* poseGauche() const { return bras_[0].clip?bras_[0].clip->nom:""; }
    const char* poseDroite() const { return bras_[1].clip?bras_[1].clip->nom:""; }
    void oublier() { neuf_=true; }

    void avancer(const Modele& m, const Ordre& o, float dt) {
        dt=std::clamp(dt,1e-4f,.1f); temps_+=dt; if (temps_>628.3185307f) temps_-=628.3185307f;
        if (neuf_) { for (Bras& b:bras_) b=Bras{}; action_=Action::Aucune; tenu_=TNRien; range_=0; vu_=TNRien; }
        // Ce qu'il fait. Un nouvel objet se prend ; une action va jusqu'au bout, sauf devant le souffle retenu.
        JPUInt veut=nomme(o.tient);
        if (o.action!=Action::Aucune) lancer(o.action);
        else if (veut!=tenu_ && veut!=TNRien && !neuf_ && action_==Action::Aucune) lancer(veut==TNCombine?Action::Decrocher:Action::Prendre);
        if (o.remonte && action_==Action::Aucune) lancer(Action::Remonter);
        if (remontait_ && !o.remonte && action_==Action::Remonter) action_=Action::Aucune;
        remontait_=o.remonte;
        tenu_=veut;
        if (action_==Action::Reveil) { if (fini(m,"reveil-g",0)) action_=Action::Aucune; }
        else if (action_!=Action::Aucune && ((o.souffle && action_!=Action::Decrocher) || fini(m,nom(action_),1))) action_=Action::Aucune;
        bool sol=action_==Action::Reveil;
        const char* g= sol?"reveil-g": !o.lampe?"vide-g": o.lit?"lire-g": o.souffle?"souffle-g": o.tourne?"manivelle-g": o.court?"course-g": o.accroupi?"accroupi-g":"repos-g";
        const char* d= sol?"reveil-d": o.souffle?"souffle-d": action_!=Action::Aucune?nom(action_): o.lit?"lire-d": o.tourne?"manivelle-d":
            tenu_!=TNRien?tenir(tenu_): o.court?"course-d": o.accroupi?"accroupi-d":"repos-d";
        // Un objet n'apparaît ni ne disparaît dans une main visible : elle descend d'abord hors du cadre.
        const TNClip* cd=chercher(m,d); JPUInt apres=!cd?JPUInt(TNRien):action_==Action::Prendre?tenu_:cd->objet;
        bool seul=cd && cd->instant>=0;                      // la main se referme sur l'objet pendant le geste
        if (!neuf_ && vu_!=apres && !(seul && vu_==TNRien)) {
            if (range_<=0) range_=.30f;
            range_-=dt; d="ranger";
            if (range_<=0) { vu_=seul?JPUInt(TNRien):apres; d=cd?cd->nom:d; }
        } else range_=0;
        if (neuf_) vu_=seul?JPUInt(TNRien):apres;
        if (range_>0) suivre(m,1,chercher(m,"ranger"),o,dt,true); // descend sans attendre son tour
        suivre(m,0,chercher(m,g),o,dt,false);
        lampe=gauche*Lieu{v3(bras_[0].joue.op),q4(bras_[0].joue.oq)};
        if (range_<=0) suivre(m,1,cd,o,dt,false);
        if (seul && range_<=0 && bras_[1].temps>=cd->instant) vu_=action_==Action::Porte?JPUInt(TNRien):action_==Action::Prendre?tenu_:apres;
        if (action_==Action::Prendre && vu_!=TNRien && vu_==tenu_) objetDe(m,tenir(vu_));      // chaque objet a sa prise
        objet=droite*Lieu{v3(bras_[1].joue.op),q4(bras_[1].joue.oq)};
        monter(m,o,dt);
        neuf_=false;
    }

private:
    struct Bras {
        const TNClip* clip=nullptr; float temps=0, fondu=.3f;
        TNCle joue{}, avant{}; bool plein=false;
        V dp[3], vp[3];                                      // écart et vitesse d'écart : poignet, coude, objet
        V dq[17], vq[17];                                    // main, objet, phalanges
    } bras_[2];
    bool neuf_=true, remontait_=false; float temps_=0, range_=0; Action action_=Action::Aucune; JPUInt tenu_=TNRien, vu_=TNRien, vues_=0;
    V laine_{0,-1,0}, laineV_; float pli_=0;

    static Q q4(const float* q){return{q[0],q[1],q[2],q[3]};}
    static void poserQ(float* r,Q q){r[0]=q.x;r[1]=q.y;r[2]=q.z;r[3]=q.w;}
    static void poserV(float* r,V v){r[0]=v.x;r[1]=v.y;r[2]=v.z;}
    static JPUInt nomme(const std::string& s) {
        auto a=[&](const char* t){return s.find(t)!=std::string::npos;};
        return s.empty()?TNRien:a("fusible")?TNFusible:a("combine")?TNCombine:a("remontoir")?TNRemontoir:a("cle")?TNCleMaison:(a("feuille")||a("note")||a("papier"))?TNFeuille:TNRien;
    }
    static const char* nom(Action a){static const char* N[]={"","prendre","porte","decrocher","remonter","reveil-d"};return N[int(a)];}
    static const char* tenir(JPUInt o){static const char* N[TNObjets]={"repos-d","repos-d","tenir-fusible","tenir-cle","tenir-combine","tenir-feuille","remonter"};return N[o];}
    static const TNClip* chercher(const Modele& m,const char* n){int i=m.clip(n);return i<0?nullptr:m.clips+i;}
    void lancer(Action a){ action_=a; for (Bras& b:bras_) if (b.clip && !std::strcmp(b.clip->nom,nom(a))) b.clip=nullptr; }
    bool fini(const Modele& m,const char* n,int c) const { const TNClip* k=chercher(m,n); return !k || (bras_[c].clip==k && bras_[c].temps>=k->duree); }

    static TNCle prendre(const Modele& m,const TNClip& c,float phase) {
        float f; JPUInt a,b;
        if (c.mode!=TNUneFois) { phase-=std::floor(phase); f=phase*c.images; a=JPUInt(f)%c.images; b=(a+1)%c.images; }
        else { f=std::clamp(phase,0.f,1.f)*(c.images-1); a=std::min(JPUInt(f),c.images-1); b=std::min(a+1,c.images-1); }
        f-=std::floor(f);
        const TNCle &A=m.cles[c.premiere+a], &B=m.cles[c.premiere+b]; TNCle r;
        const float *x=&A.p[0], *y=&B.p[0]; float* z=&r.p[0];
        for (int i=0;i<80;++i) z[i]=x[i]+(y[i]-x[i])*f;
        poserQ(r.q,mele(q4(A.q),q4(B.q),f)); poserQ(r.oq,mele(q4(A.oq),q4(B.oq),f));
        for (int i=0;i<TNDoigts;++i) poserQ(r.doigts[i],mele(q4(A.doigts[i]),q4(B.doigts[i]),f));
        return r;
    }
    void objetDe(const Modele& m,const char* n) {
        const TNClip* c=chercher(m,n); if (!c) return; const TNCle& k=m.cles[c->premiere];
        std::memcpy(bras_[1].joue.op,k.op,sizeof k.op); std::memcpy(bras_[1].joue.oq,k.oq,sizeof k.oq);
    }
    /// Avance un bras. À chaque changement de pose, l'écart et sa vitesse s'éteignent sans à-coup au lieu de fondre deux images.
    void suivre(const Modele& m,int k,const TNClip* c,const Ordre& o,float dt,bool presse) {
        if (!c) return;
        Bras& b=bras_[k];
        bool change=c!=b.clip;
        if (change) { b.temps=0; } else b.temps+=dt;
        if (o.remonte && c->reprise[1]>c->reprise[0]) while (b.temps>=c->reprise[1]) b.temps-=c->reprise[1]-c->reprise[0];
        float ph = c->mode==TNAngle ? o.manivelle/6.28318531f : c->mode==TNPas && (o.pas!=0 || o.vitesse!=0) ? o.pas/6.28318531f : b.temps/c->duree;
        TNCle v=prendre(m,*c,ph);
        // « prendre » se referme sur l'objet du moment : ses doigts sont ceux de la tenue.
        if (action_==Action::Prendre && k==1 && tenu_!=TNRien && !std::strcmp(c->nom,"prendre")) if (const TNClip* t=chercher(m,tenir(tenu_))) {
            const TNCle& T=m.cles[t->premiere]; float f=std::clamp((b.temps-c->instant+.16f)/.18f,0.f,1.f); f=f*f*(3-2*f);
            for (int i=0;i<TNDoigts;++i) poserQ(v.doigts[i],mele(q4(v.doigts[i]),q4(T.doigts[i]),f));
            std::memcpy(v.op,T.op,sizeof T.op); std::memcpy(v.oq,T.oq,sizeof T.oq);
        }
        if (c->repere==1) { Lieu l=lampe*Lieu{v3(v.p),q4(v.q)}; poserV(v.p,l.p); poserQ(v.q,l.q); }
        vivre(v,k,c,o);
        if (o.aCible && k==1 && v.contact>0) {
            V e=o.cible-(Lieu{v3(v.p),q4(v.q)}*v3(m.e.prise)); float n=norme(e); if (n>.35f) e=e*(.35f/n);
            poserV(v.p,v3(v.p)+e*v.contact); poserV(v.coude,v3(v.coude)+e*(.6f*v.contact));
        }
        if (!b.plein) { b.joue=b.avant=v; b.plein=true; b.clip=c; poserBras(k,v); return; }
        if (change) {
            bool meme=b.clip && b.clip->objet==c->objet;
            auto ecart=[&](V& d,V& w,const float* j,const float* a,const float* n){ d=v3(j)-v3(n); w=(v3(j)-v3(a))*(1/pas_); float l=norme(w); if (l>3) w=w*(3/l); };
            ecart(b.dp[0],b.vp[0],b.joue.p,b.avant.p,v.p); ecart(b.dp[1],b.vp[1],b.joue.coude,b.avant.coude,v.coude); ecart(b.dp[2],b.vp[2],b.joue.op,b.avant.op,v.op);
            auto angle=[&](V& d,V& w,const float* j,const float* a,const float* n){ d=vecteur(q4(j)*inv(q4(n))); w=vecteur(q4(j)*inv(q4(a)))*(1/pas_); float l=norme(w); if (l>12) w=w*(12/l); };
            angle(b.dq[0],b.vq[0],b.joue.q,b.avant.q,v.q); angle(b.dq[1],b.vq[1],b.joue.oq,b.avant.oq,v.oq);
            for (int i=0;i<TNDoigts;++i) angle(b.dq[2+i],b.vq[2+i],b.joue.doigts[i],b.avant.doigts[i],v.doigts[i]);
            if (!meme) { b.dp[2]=b.vp[2]=V{}; b.dq[1]=b.vq[1]=V{}; }
            b.clip=c; b.fondu=presse?.24f:std::max(std::max(.05f,c->fondu),std::min(.45f,1.1f*norme(b.dp[0])));   // de loin, elle prend son temps
        }
        float w=4.7f/b.fondu, e=std::exp(-w*dt);
        auto eteindre=[&](V& d,V& s){ V j=s+d*w; d=(d+j*dt)*e; s=(s-j*(w*dt))*e; };
        for (int i=0;i<3;++i) eteindre(b.dp[i],b.vp[i]);
        for (int i=0;i<17;++i) eteindre(b.dq[i],b.vq[i]);
        poserV(v.p,v3(v.p)+b.dp[0]); poserV(v.coude,v3(v.coude)+b.dp[1]); poserV(v.op,v3(v.op)+b.dp[2]);
        poserQ(v.q,norme(tour(b.dq[0])*q4(v.q))); poserQ(v.oq,norme(tour(b.dq[1])*q4(v.oq)));
        for (int i=0;i<TNDoigts;++i) poserQ(v.doigts[i],norme(tour(b.dq[2+i])*q4(v.doigts[i])));
        // Le passage d'une pose à l'autre contourne le visage.
        V p=v3(v.p); float r=norme(p); if (r<.17f) poserV(v.p,unite(p,{0,-.6f,-.8f})*.17f);
        b.avant=b.joue; b.joue=v; pas_=dt; poserBras(k,v);
    }
    float pas_=1/60.f;
    /// Le pas et la peur, ajoutés à la pose. Des sinus du temps : jamais de tirage au sort.
    void vivre(TNCle& v,int k,const TNClip* c,const Ordre& o) const {
        if (c->repere==1) return;                            // la main droite suit déjà la lampe
        float s=k?1.f:-1.f, t=temps_, a=c->mode==TNPas?0.f:std::min(1.f,o.vitesse/2.5f)*(o.accroupi?.6f:1.f);
        V d{.0045f*a*std::sin(o.pas+.4f*s),.0055f*a*std::cos(2*o.pas+.5f*s),.003f*a*std::sin(2*o.pas)};
        float f=std::clamp(o.peur,0.f,1.f); f*=f;
        V h{std::sin(47.1f*t+s)+.6f*std::sin(61.7f*t),std::sin(53.3f*t+2*s)+.6f*std::sin(71.9f*t+1),std::sin(43.7f*t+3*s)};
        poserV(v.p,v3(v.p)+d+h*(.0006f*f));
        poserQ(v.q,norme(tour(h*(.0055f*f)+V{.012f*a*std::cos(2*o.pas),.010f*a*std::sin(o.pas),0})*q4(v.q)));
    }
    void poserBras(int k,const TNCle& v){ (k?droite:gauche)=Lieu{v3(v.p),q4(v.q)}; }

    void monter(const Modele& m,const Ordre& o,float dt) {
        const TNEntete& e=m.e;
        for (int k=0;k<2;++k) {
            const TNCle& v=bras_[k].joue; JPUInt i=k?e.mainD:e.mainG;
            Lieu main=k?droite:gauche;
            // L'avant-bras part du poignet vers le coude, sans vrille propre ; le poignet fait la moitié du chemin.
            V dir=unite(v3(v.coude)-main.p); Lieu manche{main.p,vers(tourne(main.q,{0,0,1}),dir)*main.q};
            palette[i]=matrice(manche); palette[i+1]=matrice({main.p,mele(manche.q,main.q,.5f)}); palette[i+2]=matrice(main);
            Lieu g[TNDoigts];
            for (int j=0;j<TNDoigts;++j) {
                const TNOs& os=m.os[i+3+j]; int p=os.parent-int(i)-3; Lieu porte=p<0?main:g[p]; V c=v3(os.pivot); Q q=q4(v.doigts[j]);
                g[j]=porte*autour(c,q); palette[i+3+j]=matrice(g[j]);
                palette[i+18+j]=matrice(porte*autour(c,mele(Q{},q,.5f)));
            }
        }
        // La lampe et sa manivelle.
        JPUInt l=e.osLampe; Lieu man=lampe*autour(v3(e.axe),axe({-1,0,0},o.manivelle));
        palette[l]=matrice(lampe); palette[l+1]=matrice(man);
        palette[l+2]=matrice(man*autour(v3(e.articulation),axe({0,0,1},-1.57079633f*std::clamp(o.replie,0.f,1.f))));
        V a=lampe*v3(e.ampoule), f=tourne(lampe.q,{0,0,-1});
        ampoule=JPVec4{a.x,a.y,a.z,e.demiAngle}; faisceau=JPVec4{f.x,f.y,f.z,0};
        V bas=tourne(axe({0,0,1},o.roulis)*axe({1,0,0},-o.site),{0,-1,0});
        for (JPUInt k=TNFusible;k<TNObjets;++k) palette[e.osObjet[k]]=matrice(objet);
        // La laine de la clé pend et se balance.
        V but=bas, x=(but-laine_)*170.f-laineV_*9.f; laineV_=laineV_+x*dt; laine_=unite(laine_+laineV_*dt,bas); if (neuf_) { laine_=bas; laineV_=V{}; }
        V local=tourne(inv(objet.q),laine_); palette[e.osObjet[TNCleMaison]+1]=matrice(objet*autour(v3(e.laine),vers({0,-1,0},local)));
        // La feuille, pliée en trois ; ouverte elle garde un peu de ses plis.
        float pv=vu_==TNFeuille?std::clamp(bras_[1].joue.pli,0.f,1.f):0.f; pli_=vu_==TNFeuille?pli_+(pv-pli_)*(1-std::exp(-6.5f*dt)):0; if (neuf_) pli_=pv; ouverte=pli_; float ferme=3.02f*(1-ouverte)+.15f*ouverte; JPUInt p=e.osObjet[TNFeuille];
        palette[p+1]=matrice(objet*autour({0,e.plis[0],0},axe({1,0,0},ferme))); palette[p+2]=matrice(objet*autour({0,e.plis[1],0},axe({1,0,0},-ferme*.97f)));
        cordon(m,o,bas);
        vues_=0;
        for (JPUInt i=0;i<e.pieces.nombre;++i) { JPUInt q=m.pieces[i].quand;
            if (q<16 || (q==16+TNLampe ? o.lampe : q==16+vu_)) vues_|=1u<<i; }
    }
    /// Du combiné au téléphone : une courbe qui pend, coupée en tronçons.
    void cordon(const Modele& m,const Ordre& o,V bas) {
        const TNEntete& e=m.e; JPUInt n=e.cordons, i0=e.osObjet[TNCombine]+1; if (!n) return;
        V a=objet*v3(e.cordon), sort=tourne(objet.q,{0,-1,0}), b=o.aCordon?o.cordon:a+V{-.30f,-.55f,-.25f};
        float d=norme(b-a), mou=std::max(.05f,e.longueurCordon-d); V p1=a+sort*(.10f+.10f*d)+bas*(.25f*mou), p2=b+bas*(.35f*mou)+(a-b)*.12f;
        auto en=[&](float t){ float u=1-t; return a*(u*u*u)+p1*(3*u*u*t)+p2*(3*u*t*t)+b*(t*t*t); };
        Q q=objet.q; V avant{0,-1,0}; float L=e.longueurCordon/n; V u=a;
        for (JPUInt k=0;k<n;++k) {
            V w=en(float(k+1)/n), s=w-u; float l=norme(s); V dir=unite(s,sort);
            q=norme(vers(tourne(q,avant),dir)*q);
            // Au repos le cordon descend selon -y depuis l'origine ; chaque os en porte un tronçon.
            float k1=l/L; Lieu t{u,q}; TNMat r=matrice(t,{1,k1,1}); V o0=tourne(q,{0,k1*L*k,0});
            r.l[0].w+=o0.x; r.l[1].w+=o0.y; r.l[2].w+=o0.z; palette[i0+k]=r; u=w;
        }
    }
};
}  // namespace tenus
#endif
