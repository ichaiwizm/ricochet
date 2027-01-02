// Un lieu au format maquette, sans dessin. La page lit ici ce qu'il faut montrer à chaque image.
#include "Encre.h"
#include "Accueil.hpp"
#include "EcouteMonde.hpp"
#include "EffetsMonde.hpp"
#include "escales/Decouverte.hpp"
#ifdef ATELIER
#define EMSCRIPTEN_KEEPALIVE
#else
#include <emscripten/emscripten.h>
#endif
#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <vector>

namespace {
constexpr unsigned PLAFOND=512u<<20;
constexpr float OMBRE=1024;              // la carte des ombres mobiles, comme dans l'application
constexpr auto FICHIER="/lieu/monde.bin";

/// Un appel de dessin. Les matrices des os et du mobile sont dans leurs tables.
struct Appel { uint32_t nombre, premier, poses, premierePose, mobile, drapeaux, peau[4]; };
/// Ce que la page relit après `preparer`.
struct Image {
    JPCadre cadre;
    JPMatrice envers;
    JPBaies baies;
    JPHeure heure;
    uint32_t appels[8][2];               // adresse puis nombre : ombres, reflets, sec, ciel, traits, eau, flaques, verre
    uint32_t mobiles, nombreMobiles, os, nombreOs, lampes, nombreLampes, vapeurs, nombreVapeurs, gouttes, nombreGouttes;
    uint32_t faisceaux, nombreFaisceaux, lac, triangles;
    uint32_t bord, nombreBord;           // les sections fermées au ras de la dalle, sur la ville seulement
};
static_assert(sizeof(Appel)==40 && sizeof(Image)==288+64+400+64+56+80+8);

std::vector<char> octets;
std::vector<JPBloc> blocs;
JPAnimationMonde jeu;
JPMonde plan{};
Promenade marche;
float champAccueil=Promenade::CHAMP_LOIN;
Barque barque;
GestesMonde gestes;
escales::Decouverte decouverte;
escales::Tableau etat;
std::vector<float> signes;
std::vector<escales::Bruit> bruits;
struct Attache { uint32_t pose; JPVec4 centre, cle; };
std::vector<Attache> attaches;
std::vector<JPSommet> bord;
std::vector<uint32_t> objetDe;
EffetsMonde effets;
double temps=0;
float rayon=46;
bool prete=false;
bool bassin=false;
std::string raison;
Image image{};
std::array<std::vector<Appel>,8> appels;

JPVec4 vec4(P3 a,float w) { return {a.x,a.y,a.z,w}; }
float produit(P3 a,P3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }

/// Projection de l'application, avec la profondeur de -1 à 1 du navigateur.
void projeter(const Promenade::Vue& v,float allonge,float pres,float bout,JPMatrice& m,JPMatrice& inverse) {
    const float sy=1/std::tan(v.champ*.5f), sx=sy/allonge, sz=(bout+pres)/(bout-pres), tz=2*bout*pres/(bout-pres);
    const auto r=v.droite, u=v.haut, f=v.devant, o=v.oeil;
    m={{{r.x*sx,u.x*sy,f.x*sz,f.x},{r.y*sx,u.y*sy,f.y*sz,f.y},{r.z*sx,u.z*sy,f.z*sz,f.z},
        {-produit(r,o)*sx,-produit(u,o)*sy,-produit(f,o)*sz-tz,-produit(f,o)}}};
    inverse.columns[0]=vec4(r*(1/sx),0);
    inverse.columns[1]=vec4(u*(1/sy),0);
    inverse.columns[2]=vec4(o*(-1/tz),-1/tz);
    inverse.columns[3]=vec4(f+o*(sz/tz),sz/tz);
}
JPMatrice reflechir(JPMatrice a,float niveau) {
    const auto z=a.columns[2], w=a.columns[3];
    a.columns[3]={w.x+2*niveau*z.x,w.y+2*niveau*z.y,w.z+2*niveau*z.z,w.w+2*niveau*z.w};
    a.columns[2]={-z.x,-z.y,-z.z,-z.w};
    return a;
}
struct Champ {
    std::array<JPVec4,5> plans;
    explicit Champ(const JPMatrice& m) {
        for (int k=0;k<5;++k) {
            auto ligne=[k](JPVec4 x){
                switch(k){case 0:return x.w+x.x;case 1:return x.w-x.x;case 2:return x.w+x.y;case 3:return x.w-x.y;default:return x.w+x.z;}
            };
            plans[k]={ligne(m.columns[0]),ligne(m.columns[1]),ligne(m.columns[2]),ligne(m.columns[3])};
        }
    }
    bool dehors(const JPVec4& a,const JPVec4& d) const {
        for (const auto& q:plans)
            if (q.x*a.x+q.y*a.y+q.z*a.z+q.w+std::abs(q.x)*d.x+std::abs(q.y)*d.y+std::abs(q.z)*d.z<0) return true;
        return false;
    }
};
float hauteurEau() { return effets.demande()?jeu.suite.limites.y:0; }
float norme(P3 a) { return Promenade::norme(a); }
void poser() { decouverte.animer(barque,jeu,temps); gestes.placer(jeu); decouverte.placer(jeu); }
bool ville() { return jeu.suite.ambiance==JPVille; }

bool ouvrir() {
    const char* o=octets.data();
    if (!jeu.charger(o,octets.size())) { raison="maquette illisible"; return false; }
    std::memcpy(&plan,o,sizeof plan);
    blocs.resize(plan.blocs.nombre);
    std::memcpy(blocs.data(),o+plan.blocs.octet,blocs.size()*sizeof(JPBloc));
    for (const auto& b:blocs) {
        const auto limite=b.type==JPTraits?plan.traits.nombre:plan.indices.nombre;
        bool bon=b.type<JPTypes && b.poses && b.premierePose<plan.poses.nombre && b.poses<=plan.poses.nombre-b.premierePose;
        for (int k=0;k<3;++k) bon=bon && b.premier[k]<=limite && b.nombre[k]<=limite-b.premier[k];
        if (!bon) { raison="groupe de formes illisible"; return false; }
    }
    if (!barque.ouvrir(plan,o,blocs,jeu) || barque.disponible()) { raison="les bateaux ne sont pas encore dessinés par la page"; return false; }
    if (raison=gestes.ouvrir(FICHIER,plan,o,blocs,jeu); !raison.empty()) return false;
    if (raison=decouverte.ouvrir(FICHIER,plan,o,blocs,jeu,barque); !raison.empty()) return false;
    objetDe.assign(plan.poses.nombre,UINT32_MAX);
    const auto* objets=reinterpret_cast<const JPObjet*>(o+plan.objets.octet);
    for (uint32_t i=0;i<plan.objets.nombre;++i)
        for (uint32_t k=0;k<objets[i].poses && objets[i].premierePose+k<plan.poses.nombre;++k) objetDe[objets[i].premierePose+k]=i;
    for (auto [h,plage]:{std::pair{&marche.sol,plan.sol},std::pair{&marche.dessus,plan.dessus}}) {
        h->n=int(plan.cote); h->x0=plan.x0; h->y0=plan.y0; h->pas=plan.pas; h->h.resize(plage.nombre);
        std::memcpy(h->h.data(),o+plage.octet,size_t(plage.nombre)*4);
    }
    marche.preparer();
    rayon=std::max(46.f,norme({std::max(std::abs(plan.bas.x),std::abs(plan.haut.x)),std::max(std::abs(plan.bas.y),std::abs(plan.haut.y)),
                                std::max(std::abs(plan.bas.z-8),std::abs(plan.haut.z-8))}));
    marche.taille=jeu.suite.limites.w; marche.demi=jeu.suite.limites.x;
    const auto d=jeu.suite.depart;
    marche.depart={d.x,d.y,d.z};
    if (!accueillir(marche,FICHIER,temps)) { raison="accueil illisible"; return false; }
    champAccueil=marche.champOrbite;
    if (raison=effets.ouvrir(FICHIER); !raison.empty()) return false;
    poser();
    return true;
}
void ajouter(int liste,const JPBloc& b,unsigned n) {
    Appel a{b.nombre[n],b.premier[n],b.poses,b.premierePose,jeu.parPose[b.premierePose],jeu.poses[b.premierePose].flaque|(b.type==JPSec?0u:256u),{}};
    appels[size_t(liste)].push_back(a);
}
/// `finesse` : 1 garde les formes entières comme l'application, plus grand laisse les lointaines s'alléger.
void trier(const JPCadre& c,const JPMatrice& envers,float finesse,bool miroir) {
    for (auto& l:appels) l.clear();
    bord.clear();
    std::vector<uint32_t> tranches;
    const float demi=jeu.suite.limites.x;
    const Champ bords(c.cadre), retour(envers);
    const float maille=2*jeu.suite.limites.x/OMBRE, niveau=hauteurEau();
    static constexpr int rang[JPTypes]={2,5,6,4,7,3};
    for (const auto& b:blocs) {
        const bool mobile=jeu.parPose[b.premierePose]!=0, ciel=(jeu.poses[b.premierePose].flaque&2u)!=0;
        if (ciel && c.vue.x>=.995f) continue;
        const JPBloc boite=mobile?jeu.placer(b):b;
        const auto& a=boite.centre; const auto& d=boite.demi;
        bool tranche=false;
        if (ville() && mobile && !ciel) {
            // La ville s'arrête net au bord de sa dalle : ce qui la dépasse se coupe, comme dans l'application.
            if (std::abs(a.x)-d.x>demi || std::abs(a.y)-d.y>demi) continue;
            tranche=std::abs(a.x)+d.x>demi || std::abs(a.y)+d.y>demi;
        }
        if (mobile && !ciel && b.type!=JPTraits) if (const auto n=jpNiveau(b,maille); b.nombre[n]) ajouter(0,b,n);
        if (miroir && !ciel && b.type==JPSec && b.nombre[2] && a.z+d.z>niveau && !retour.dehors(a,d)) ajouter(1,b,2);
        if (bords.dehors(a,d)) continue;
        unsigned n=0;
        if (b.type==JPTraits || finesse>1) {
            const P3 e{std::max(0.f,std::abs(c.oeil.x-a.x)-d.x),std::max(0.f,std::abs(c.oeil.y-a.y)-d.y),std::max(0.f,std::abs(c.oeil.z-a.z)-d.z)};
            n=jpNiveau(b,c.avant.w*norme(e)*(b.type==JPTraits?1:finesse-1));
        }
        if (!b.nombre[n]) continue;
        ajouter(rang[b.type],b,n);
        if (tranche && b.type!=JPTraits && std::find(tranches.begin(),tranches.end(),b.premierePose)==tranches.end()) tranches.push_back(b.premierePose);
    }
    const char* o=octets.data();
    for (const auto k:tranches) if (const auto i=objetDe[k]; i<plan.objets.nombre)
        jpFermerBord(bord,reinterpret_cast<const JPObjet*>(o+plan.objets.octet)[i],reinterpret_cast<const JPSommet*>(o+plan.sommets.octet),
                     reinterpret_cast<const uint32_t*>(o+plan.indices.octet),blocs.data(),uint32_t(blocs.size()),jeu.poses[k],jeu.mobiles[jeu.parPose[k]-1],demi);
}
uint32_t adresse(const void* p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
}

#define WEB extern "C" EMSCRIPTEN_KEEPALIVE
WEB char* reserver(unsigned taille) {
    if (prete || taille<sizeof(JPMonde) || taille>PLAFOND) return nullptr;
    octets.resize(taille);
    return octets.data();
}
WEB bool demarrer(bool miroirDuStyle) {
    if (prete || octets.empty()) return false;
    bassin=miroirDuStyle;
    try { prete=ouvrir(); } catch (const std::exception& e) { raison=e.what(); }
    return prete;
}
WEB const char* refus() { return raison.c_str(); }
WEB const void* entete() { return octets.data(); }
WEB const void* atlas() { return octets.data()+jeu.suite.atlas.octet; }
WEB unsigned largeurAtlas() { return jeu.suite.atlas.nombre?jeu.suite.largeurAtlas:0; }
WEB unsigned hauteurAtlas() { return jeu.suite.hauteurAtlas; }

WEB void avancer(double dt,float avant,float cote,bool court) {
    if (marche.pied) {
        const bool lit=gestes.lecture()!=nullptr;
        marche.avant=lit?0:avant; marche.cote=lit?0:cote; marche.court=court;
    } else marche.avant=marche.cote=0;
    temps+=dt;
    if (gestes.disponible()) gestes.avancer(marche,jeu,dt); else marche.avancer(float(dt));
    barque.avancer(marche,dt);
    decouverte.avancer(marche,barque,dt);
    poser();
    const auto neufs=decouverte.entendre();
    bruits.insert(bruits.end(),neufs.begin(),neufs.end());
}
WEB const Image* preparer(unsigned l,unsigned h,float densite,float finesse) {
    auto& c=image.cadre;
    const auto v=marche.vue();
    const float loin=norme(v.oeil-P3{0,0,8});
    projeter(v,float(l)/h,std::max(.045f,loin-rayon),loin+rayon,c.cadre,c.inverse);
    c.oeil=vec4(v.oeil,1); c.avant=vec4(v.devant,2*std::tan(v.champ*.5f)/h);
    const bool pluie=jeu.suite.ambiance==JPVillage || jeu.suite.ambiance==JPMontagne;
    c.rendu={float(l),float(h),jeu.tempsImage,pluie?1.f:0.f};
    c.vue={v.part,v.champ,densite,ville()?jeu.suite.limites.x:0};
    c.cartes=plan.cartes;
    const bool miroir=ville() || bassin || effets.demande(EffetsMonde::Reflet);
    image.envers=reflechir(c.cadre,hauteurEau());
    trier(c,image.envers,finesse,miroir);
    image.lac=miroir && (!appels[5].empty() || !appels[6].empty());
    if (!image.lac) appels[1].clear();
    image.triangles=0;
    for (int k=0;k<8;++k) {
        image.appels[k][0]=adresse(appels[k].data()); image.appels[k][1]=uint32_t(appels[k].size());
        for (const auto& a:appels[k]) image.triangles+=k==4?2*a.nombre*a.poses:a.nombre/3*a.poses*(k==5||k==6?2:k==0?2:1);
    }
    image.baies=effets.proches(v.oeil.x,v.oeil.y,v.oeil.z);
    auto table=[](auto& t,uint32_t& ou,uint32_t& combien){ ou=adresse(t.data()); combien=uint32_t(t.size()); };
    table(jeu.mobiles,image.mobiles,image.nombreMobiles); image.os=image.nombreOs=0;
    table(jeu.lampes,image.lampes,image.nombreLampes); table(jeu.vapeurs,image.vapeurs,image.nombreVapeurs);
    table(jeu.gouttes,image.gouttes,image.nombreGouttes); table(jeu.faisceaux,image.faisceaux,image.nombreFaisceaux);
    table(bord,image.bord,image.nombreBord);
    image.heure=jeu.heure;
    return &image;
}

WEB double heure() { return ::temps; }

// La règle du monde : son but, son conseil et ses repères, en parts de l'image.
/// Sur un écran plus haut que large, la vue de haut s'ouvre pour garder au moins `large` hauteurs d'accueil entre ses bords.
WEB void cadrer(float allonge,float large) {
    const float k=std::clamp(large/allonge,1.f,2.8f);
    marche.champOrbite=k>1?2*std::atan(k*std::tan(champAccueil*.5f)):champAccueil;
}
WEB void regle(float allonge,bool anglais) {
    etat=decouverte.tableau(marche,jeu,allonge);
    if (anglais) decouverte.traduire(etat);
    signes.clear();
    for (const auto& k:etat.reperes) for (float x:{k.x,k.y,k.taille,float(k.aspect),k.relie?1.f:0.f}) signes.push_back(x);
}
WEB const char* titre() { return etat.titre.c_str(); }
WEB const char* phrase() { return etat.phrase.c_str(); }
WEB bool enHaut() { return etat.enHaut; }
WEB const float* reperes() { return signes.data(); }
WEB unsigned nombreReperes() { return unsigned(etat.reperes.size()); }
// Les meilleurs résultats, que la page garde d'une visite à l'autre.
WEB unsigned nombreSouvenirs() { return unsigned(decouverte.souvenirs().size()); }
WEB int souvenir(unsigned i) { return decouverte.souvenirs().at(i); }
WEB void rappeler(unsigned i,int n) { decouverte.rappeler(i,n); }
WEB bool aPied() { return marche.pied; }
WEB bool pose() { return marche.part>.95f; }

// Les commandes, dans les mêmes unités que l'application : des parts de la hauteur de l'image.
WEB bool agir(float x,float y,float allonge) { return decouverte.agir(marche,jeu,barque,x,y,allonge); }
WEB bool survol(float x,float y,float allonge) { return decouverte.survol(marche,jeu,x,y,allonge); }
WEB bool descendre() { gestes.quitter(marche); return marche.descendre(nullptr); }
WEB bool descendreIci(float x,float y,float allonge) {
    P3 ou{};
    if (marche.pied || !marche.sous(x,y,allonge,ou)) return false;
    gestes.quitter(marche);
    return marche.descendre(&ou);
}
WEB void remonter() { gestes.quitter(marche); marche.remonter(); }
WEB void regarder(float dx,float dy) { if (marche.pied && !gestes.lecture()) marche.regarder(dx,dy); }
WEB void tourner(float dx,float dy) { if (!marche.pied) marche.tourner(dx,dy); }
WEB void glisser(float dx,float dy) { if (!marche.pied) marche.glisser(dx,dy); }
WEB void zoomer(float f,float x,float y,float allonge) {
    if (marche.pied) return;
    P3 sous{};
    const bool touche=f<1 && marche.sous(x,y,allonge,sous);
    marche.zoomer(f,sous,touche);
}
WEB void recentrer() { marche.recentrer(); }

// Ce que le son écoute : oreille, droite, devant, haut, pieds, vitesse, à pied, matière.
WEB const float* ecoute(double dt) {
    static float r[18]; static P3 avant=marche.corps;
    const auto v=marche.vue(); const auto o=EcouteMonde::oreille(marche,v);
    int k=0;
    for (P3 a:{o,v.droite,v.devant,v.haut,marche.corps}) { r[k++]=a.x; r[k++]=a.y; r[k++]=a.z; }
    const float fait=std::hypot(marche.corps.x-avant.x,marche.corps.y-avant.y);
    avant=marche.corps;
    r[15]=dt>0?std::min(fait/float(dt),std::hypot(marche.vitesse.x,marche.vitesse.y)):0;
    r[16]=marche.pied && marche.part>=1 && !gestes.assis();
    const int n=int(plan.cotePluie); const float q=n/(plan.pas*plan.cote);
    const int i=int(std::floor((marche.corps.x-plan.x0)*q)), j=int(std::floor((marche.corps.y-plan.y0)*q));
    r[17]=i<0||j<0||i>=n||j>=n?-1.f:float(static_cast<unsigned char>(octets[plan.matieres.octet+size_t(j)*n+i]));
    return r;
}
// Ce que les règles font entendre, et les objets que le son suit.
WEB unsigned nombreBruits() { return unsigned(bruits.size()); }
WEB const char* quandBruit(unsigned i) { return bruits.at(i).quand; }
WEB bool procheBruit(unsigned i) { return bruits.at(i).proche; }
WEB const float* lieuBruit(unsigned i) { return bruits.at(i).ou; }
WEB void oublierBruits() { bruits.clear(); }
WEB int attacher(const char* cle,unsigned mouvement) {
    const char* o=octets.data();
    const auto* objets=reinterpret_cast<const JPObjet*>(o+plan.objets.octet);
    uint32_t i=0;
    while (i<plan.objets.nombre && std::strncmp(objets[i].cle,cle,sizeof objets[i].cle)) ++i;
    if (i==plan.objets.nombre || !objets[i].poses || !jeu.parPose[objets[i].premierePose]) return -1;
    const uint32_t pose=objets[i].premierePose;
    const auto& n=jeu.animations[jeu.parPose[pose]-1];
    if (!mouvement || mouvement>n.nombre) return -1;
    P3 bas{1e9f,1e9f,1e9f},haut{-1e9f,-1e9f,-1e9f};
    const auto* groupes=reinterpret_cast<const JPBloc*>(o+plan.blocs.octet);
    for (uint32_t k=0;k<plan.blocs.nombre;++k) if (const auto& b=groupes[k]; b.premierePose==pose) {
        bas={std::min(bas.x,b.centre.x-b.demi.x),std::min(bas.y,b.centre.y-b.demi.y),std::min(bas.z,b.centre.z-b.demi.z)};
        haut={std::max(haut.x,b.centre.x+b.demi.x),std::max(haut.y,b.centre.y+b.demi.y),std::max(haut.z,b.centre.z+b.demi.z)};
    }
    if (bas.x>haut.x) return -1;
    attaches.push_back({pose,{(bas.x+haut.x)/2,(bas.y+haut.y)/2,(bas.z+haut.z)/2,1},jeu.mouvements[n.premier+mouvement-1].cle});
    return int(attaches.size())-1;
}
/// Place de l'objet, tours faits par son mouvement, allure que la règle lui donne.
WEB const double* suivi(unsigned i) {
    static double r[5];
    const auto& s=attaches.at(i);
    const auto q=jpPlacer(jeu.poses[s.pose],jpDeplacer(jeu.mobiles[jeu.parPose[s.pose]-1],s.centre));
    const double t=decouverte.horloge(temps);
    r[0]=q.x; r[1]=q.y; r[2]=q.z;
    r[3]=(ville() && (jeu.poses[s.pose].flaque&2u)?jpHeureCiel(t):t)*double(s.cle.y)+double(s.cle.z);
    r[4]=decouverte.roulement();
    return r;
}
/// Ce que les parcours de contrôle relisent : œil, regard, ouverture et passage du haut au sol.
WEB const double* position() {
    static double r[8];
    const auto v=marche.vue();
    r[0]=v.oeil.x; r[1]=v.oeil.y; r[2]=v.oeil.z;
    r[3]=v.devant.x; r[4]=v.devant.y; r[5]=v.devant.z; r[6]=v.champ; r[7]=v.part;
    return r;
}
