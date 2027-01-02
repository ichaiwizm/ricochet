// Un lieu au format maquette, sans dessin. La page lit ici ce qu'il faut montrer à chaque image.
#include "Encre.h"
#include "Accueil.hpp"
#include "CirculationMonde.hpp"
#include "EcouteMonde.hpp"
#include "EffetsMonde.hpp"
#ifdef ATELIER
#define EMSCRIPTEN_KEEPALIVE
#else
#include <emscripten/emscripten.h>
#endif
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
    uint32_t appels[8][2];               // adresse puis nombre : ombres, reflets, sec, ciel, traits, eau, flaques, verre
    uint32_t mobiles, nombreMobiles, os, nombreOs, lampes, nombreLampes, vapeurs, nombreVapeurs, gouttes, nombreGouttes;
    uint32_t faisceaux, nombreFaisceaux, lac, triangles;
};
static_assert(sizeof(Appel)==40 && sizeof(Image)==288+64+400+64+56+8);

std::vector<char> octets;
std::vector<JPBloc> blocs;
JPAnimationMonde jeu;
JPMonde plan{};
Promenade marche;
Barque barque;
GestesMonde gestes;
CirculationMonde circulation;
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
float norme(P3 a) { return Promenade::norme(a); }
void poser() { circulation.placer(temps,marche,jeu,gestes,barque); }

bool ouvrir() {
    const char* o=octets.data();
    if (!jeu.charger(o,octets.size())) { raison="maquette illisible"; return false; }
    std::memcpy(&plan,o,sizeof plan);
    if (jeu.suite.ambiance==JPVille) { raison="ce style n'est pas encore dessiné par la page"; return false; }
    blocs.resize(plan.blocs.nombre);
    std::memcpy(blocs.data(),o+plan.blocs.octet,blocs.size()*sizeof(JPBloc));
    for (const auto& b:blocs) {
        const auto limite=b.type==JPTraits?plan.traits.nombre:plan.indices.nombre;
        bool bon=b.type<JPTypes && b.poses && b.premierePose<plan.poses.nombre && b.poses<=plan.poses.nombre-b.premierePose;
        for (int k=0;k<3;++k) bon=bon && b.premier[k]<=limite && b.nombre[k]<=limite-b.premier[k];
        if (!bon) { raison="groupe de formes illisible"; return false; }
    }
    if (!barque.ouvrir(plan,o,blocs,jeu) || barque.disponible()) { raison="les bateaux ne sont pas encore dessinés par la page"; return false; }
    if (!circulation.ouvrir(plan,o,jeu)) { raison="habitants illisibles"; return false; }
    if (raison=gestes.ouvrir(FICHIER,plan,o,blocs,jeu); !raison.empty()) return false;
    for (auto [h,plage]:{std::pair{&marche.sol,plan.sol},std::pair{&marche.dessus,plan.dessus}}) {
        h->n=int(plan.cote); h->x0=plan.x0; h->y0=plan.y0; h->pas=plan.pas; h->h.resize(plage.nombre);
        std::memcpy(h->h.data(),o+plage.octet,size_t(plage.nombre)*4);
    }
    marche.preparer();
    circulation.relier(marche,gestes,barque);
    rayon=std::max(46.f,norme({std::max(std::abs(plan.bas.x),std::abs(plan.haut.x)),std::max(std::abs(plan.bas.y),std::abs(plan.haut.y)),
                                std::max(std::abs(plan.bas.z-8),std::abs(plan.haut.z-8))}));
    marche.taille=jeu.suite.limites.w; marche.demi=jeu.suite.limites.x;
    const auto d=jeu.suite.depart;
    marche.depart={d.x,d.y,d.z};
    if (!accueillir(marche,FICHIER,temps)) { raison="accueil illisible"; return false; }
    if (raison=effets.ouvrir(FICHIER); !raison.empty()) return false;
    poser();
    return true;
}
void ajouter(int liste,const JPBloc& b,unsigned n) {
    Appel a{b.nombre[n],b.premier[n],b.poses,b.premierePose,jeu.parPose[b.premierePose],jeu.poses[b.premierePose].flaque|(b.type==JPSec?0u:256u),{}};
    if (a.mobile) { const auto p=jeu.articulations.peau(b.premierePose); std::memcpy(a.peau,&p,sizeof p); }
    appels[size_t(liste)].push_back(a);
}
/// `finesse` : 1 garde les formes entières comme l'application, plus grand laisse les lointaines s'alléger.
void trier(const JPCadre& c,const JPMatrice& envers,float finesse,bool miroir) {
    for (auto& l:appels) l.clear();
    const Champ bords(c.cadre), retour(envers);
    const float maille=2*jeu.suite.limites.x/OMBRE, niveau=effets.demande(EffetsMonde::Reflet)?jeu.suite.limites.y:0;
    static constexpr int rang[JPTypes]={2,5,6,4,7,3};
    for (const auto& b:blocs) {
        const bool mobile=jeu.parPose[b.premierePose]!=0, ciel=(jeu.poses[b.premierePose].flaque&2u)!=0;
        if (ciel && c.vue.x>=.995f) continue;
        const JPBloc boite=jeu.placer(b);
        const auto& a=boite.centre; const auto& d=boite.demi;
        if (mobile && !ciel && b.type!=JPTraits) if (const auto n=jpNiveau(b,maille); b.nombre[n]) ajouter(0,b,n);
        if (miroir && !ciel && b.type==JPSec && b.nombre[2] && a.z+d.z>niveau && !retour.dehors(a,d)) ajouter(1,b,2);
        if (bords.dehors(a,d)) continue;
        unsigned n=0;
        if (b.type==JPTraits || finesse>1) {
            const P3 e{std::max(0.f,std::abs(c.oeil.x-a.x)-d.x),std::max(0.f,std::abs(c.oeil.y-a.y)-d.y),std::max(0.f,std::abs(c.oeil.z-a.z)-d.z)};
            n=jpNiveau(b,c.avant.w*norme(e)*(b.type==JPTraits?1:finesse-1));
        }
        if (b.nombre[n]) ajouter(rang[b.type],b,n);
    }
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
WEB const void* liens() { return jeu.articulations.liens.data(); }
WEB unsigned nombreLiens() { return unsigned(jeu.articulations.liens.size()); }

WEB void avancer(double dt,float avant,float cote,bool court) {
    if (marche.pied) {
        const bool lit=gestes.lecture()!=nullptr;
        marche.avant=lit?0:avant; marche.cote=lit?0:cote; marche.court=court;
        gestes.filtrerMarche(marche);
    } else marche.avant=marche.cote=0;
    temps+=dt;
    if (gestes.disponible()) gestes.avancer(marche,jeu,dt); else marche.avancer(float(dt));
    circulation.avancer(dt,marche,gestes);
    barque.avancer(marche,dt);
    poser();
}
WEB const Image* preparer(unsigned l,unsigned h,float densite,float finesse) {
    auto& c=image.cadre;
    const auto v=marche.vue();
    const float loin=norme(v.oeil-P3{0,0,8});
    projeter(v,float(l)/h,std::max(.045f,loin-rayon),loin+rayon,c.cadre,c.inverse);
    c.oeil=vec4(v.oeil,1); c.avant=vec4(v.devant,2*std::tan(v.champ*.5f)/h);
    const bool pluie=jeu.suite.ambiance==JPVillage || jeu.suite.ambiance==JPMontagne;
    c.rendu={float(l),float(h),jeu.tempsImage,pluie?1.f:0.f};
    c.vue={v.part,v.champ,densite,0};
    c.cartes=plan.cartes;
    const bool miroir=bassin || effets.demande(EffetsMonde::Reflet);
    image.envers=reflechir(c.cadre,effets.demande(EffetsMonde::Reflet)?jeu.suite.limites.y:0);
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
    table(jeu.mobiles,image.mobiles,image.nombreMobiles); table(jeu.articulations.os,image.os,image.nombreOs);
    table(jeu.lampes,image.lampes,image.nombreLampes); table(jeu.vapeurs,image.vapeurs,image.nombreVapeurs);
    table(jeu.gouttes,image.gouttes,image.nombreGouttes); table(jeu.faisceaux,image.faisceaux,image.nombreFaisceaux);
    return &image;
}

WEB double heure() { return ::temps; }

// Les textes de l'instant.
WEB const char* verbe() { return marche.pied?gestes.verbe().c_str():""; }
WEB const char* dit() { return marche.pied?gestes.dit().c_str():""; }
WEB const char* titre() { const auto* l=gestes.lecture(); return l?l->titre.c_str():""; }
WEB const char* passage() { const auto* l=gestes.lecture(); return l?l->pages.at(size_t(gestes.page())).c_str():""; }
WEB int page() { return gestes.lecture()?gestes.page()+1:0; }
WEB int pages() { const auto* l=gestes.lecture(); return l?int(l->pages.size()):0; }
WEB bool parole() { const auto* l=gestes.lecture(); return l && l->parole; }
WEB bool aPied() { return marche.pied; }
WEB bool pose() { return marche.part>.95f; }
WEB bool enSelle() { return gestes.enSelle(); }
WEB bool assis() { return gestes.assis(); }
WEB bool velo() { return gestes.fiche().velo; }
WEB int etape() { return gestes.etape(); }

// Les commandes, dans les mêmes unités que l'application : des parts de la hauteur de l'image.
WEB bool agir() { return marche.pied && gestes.agir(marche,jeu); }
WEB bool annuler() { return marche.pied && gestes.annuler(marche); }
WEB void feuilleter(int sens) { if (gestes.lecture()) gestes.feuilleter(sens); }
WEB bool descendre() { gestes.quitter(marche); return marche.descendre(nullptr); }
WEB bool descendreIci(float x,float y,float allonge) {
    P3 ou{};
    if (marche.pied || !marche.sous(x,y,allonge,ou)) return false;
    gestes.quitter(marche);
    return marche.descendre(&ou);
}
WEB void remonter() { gestes.quitter(marche); marche.remonter(); }
WEB void regarder(float dx,float dy) { if (marche.pied && !gestes.lecture()) gestes.regarder(marche,dx,dy); }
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
WEB unsigned nombreEvenements() { return unsigned(gestes.evenements.size()); }
WEB const char* momentEvenement(unsigned i) { const auto* m=EcouteMonde::moment(gestes.evenements.at(i).quoi); return m?m:""; }
WEB const char* gesteEvenement(unsigned i) {
    const auto r=size_t(gestes.evenements.at(i).rang); const auto& g=gestes.fiche().gestes;
    return r<g.size()?g[r].id.c_str():"";
}
WEB const float* lieuEvenement(unsigned i) { return &gestes.evenements.at(i).ou.x; }
WEB void oublierEvenements() { gestes.evenements.clear(); }
#include "Atelier.hpp"
