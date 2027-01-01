// Un module par promenade. Le programme Web ne reçoit que les trois fiches du lot.
#include "Accueil.hpp"
#include "escales/Decouverte.hpp"
#include <emscripten/emscripten.h>
#include <cstring>
#include <vector>

namespace {
std::vector<char> octets;
std::vector<JPBloc> blocs;
JPAnimationMonde animation;
Promenade marche;
JPMonde plan{};
float pasDuVisiteur[5]{};
Barque voilier;
escales::Decouverte partie;
escales::Tableau texte;
Promenade::Vue vue;
double instant=0;
float rapport=1;
bool initialisee=false;
}

#define WEB extern "C" EMSCRIPTEN_KEEPALIVE
WEB char* reserver(unsigned taille) {
    if(initialisee || taille<sizeof(JPMonde) || taille>48*1024*1024) return nullptr;
    octets.resize(taille);
    return octets.data();
}
WEB bool demarrer() {
    if(initialisee || octets.empty()) return false;
    const char* brut=octets.data();
    JPMonde m{};
    if(!animation.charger(brut,octets.size())) return false;
    std::memcpy(&m,brut,sizeof m);
    blocs.resize(m.blocs.nombre);
    std::memcpy(blocs.data(),brut+m.blocs.octet,blocs.size()*sizeof(JPBloc));
    if(!voilier.ouvrir(m,brut,blocs,animation)) return false;
    for(auto [grille, zone]: {std::pair{&marche.sol,m.sol},std::pair{&marche.dessus,m.dessus}}) {
        grille->n=m.cote; grille->x0=m.x0; grille->y0=m.y0; grille->pas=m.pas;
        grille->h.resize(zone.nombre);
        std::memcpy(grille->h.data(),brut+zone.octet,zone.nombre*sizeof(float));
    }
    plan=m;
    marche.preparer();
    marche.taille=animation.suite.limites.w;
    marche.demi=animation.suite.limites.x;
    const auto depart=animation.suite.depart;
    marche.depart={depart.x,depart.y,depart.z};
    if(voilier.disponible())
        marche.passage=[](float x,float y,float r) {return voilier.mobile().passage(x,y,r);};
    constexpr auto nom="/monde.bin";
    if(!accueillir(marche,nom,instant)) return false;
    if(!partie.ouvrir(nom,m,brut,blocs,animation,voilier).empty() || !partie.disponible()) return false;
    initialisee=true;
    return true;
}
WEB void pas(double dt, float largeur, float avant, float cote, bool court) {
    rapport=largeur;
    marche.avant=avant; marche.cote=cote; marche.court=court;
    marche.avancer(dt);
    voilier.avancer(marche,dt);
    partie.avancer(marche,voilier,dt);
    voilier.placer(animation,instant+=dt);
    partie.placer(animation);
}
WEB const Promenade::Vue* cadrer() {
    vue=marche.vue();
    texte=partie.tableau(marche,animation,rapport);
    return &vue;
}
WEB const char* titre() {return texte.titre.c_str();}
WEB const char* indice() {return texte.phrase.c_str();}
WEB int enHaut() {return texte.enHaut;}
WEB int nombre() {return texte.reperes.size();}
WEB const escales::Repere* reperes() {return texte.reperes.data();}
WEB const JPPose* poses() {return animation.poses.data();}
WEB const JPUInt* affectations() {return animation.parPose.data();}
WEB const JPMobile* mobiles() {return animation.mobiles.data();}
// Même projection que la carte des matières du moteur de bureau.
WEB const float* appui() {
    const auto& p=marche.corps;
    const auto n=static_cast<int>(plan.cotePluie);
    const float k=n/(plan.pas*plan.cote);
    const int i=std::floor((p.x-plan.x0)*k), j=std::floor((p.y-plan.y0)*k);
    int sol=-1;
    if(i>=0 && j>=0 && i<n && j<n)
        sol=static_cast<unsigned char>(octets[plan.matieres.octet+j*n+i]);
    pasDuVisiteur[0]=p.x;
    pasDuVisiteur[1]=p.y;
    pasDuVisiteur[2]=p.z;
    pasDuVisiteur[3]=sol;
    pasDuVisiteur[4]=marche.court;
    return pasDuVisiteur;
}
WEB int aPied() {return marche.pied;}
WEB int route() {return voilier.enRoute();}
WEB int prise() {return voilier.prise();}
WEB int attraper(float x,float y) {
    return !marche.pied && voilier.disponible() && voilier.prendre(marche,animation,x,y,rapport);
}
WEB int montrer(float x,float y) {
    return partie.survol(marche,animation,x,y,rapport);
}
WEB void relacher(float x,float y,bool clic) {
    const bool tirait=voilier.prise();
    if(tirait) voilier.lacher();
    if(clic && (!tirait || montrer(x,y))) partie.agir(marche,animation,voilier,x,y,rapport);
}
WEB void tirer(float x,float y) {if(voilier.prise()) voilier.glisser(marche,x,y,rapport);}
WEB void lever(float metres) {if(voilier.prise()) voilier.lever(metres);}
WEB void orienter(float x,float y) {
    if(marche.pied) marche.regarder(x,y);
    else marche.tourner(x,y);
}
WEB void glisser(float x,float y) {if(!marche.pied) marche.glisser(x,y);}
WEB void zoomer(float f,float x,float y) {
    if(marche.pied) return;
    P3 sous{};
    const bool touche=marche.sous(x,y,rapport,sous);
    marche.zoomer(f,sous,touche);
}
WEB void changer() {
    if(voilier.prise()) voilier.lacher();
    if(marche.pied) marche.remonter();
    else marche.descendre(nullptr);
}
WEB void recentrer() {marche.recentrer();}
static_assert(sizeof(escales::Repere)==20 && sizeof(Promenade::Vue)==56);
