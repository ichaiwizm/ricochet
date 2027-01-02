// La ruelle du port sans son dessin : la marche, les passants, les mouvements et la liste de ce qui se voit.
// La page lit ici ce qu'elle doit montrer à chaque image. Mêmes calculs que Rivage dans l'application.
#include "Accueil.hpp"
#include "PassageMobile.hpp"
#include "Route.hpp"
#include "Suites.hpp"
#include "Lointain.hpp"
#ifdef ATELIER
#define EMSCRIPTEN_KEEPALIVE
#else
#include <emscripten/emscripten.h>
#endif
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numeric>
#include <string>
#include <vector>

namespace {
using J=sm::Json;
struct V { float x=0,y=0,z=0,w=0; };
struct Matrice { V c[4]; };
constexpr auto FICHIER="/mondes/ruelle/monde.bin";
constexpr float REFLET=.012f;      // la mer bouge : plus petit que cela, rien ne s'y reconnaît
constexpr float rayons[]={24,360},hauteurs[]={70,760};

struct Cadre {
    Matrice cadre,inverse,envers,ombre[2];
    V oeil,avant,rendu,soleil,astre,zenith,horizon,rebond,brume,encre,texel,bas,haut,mer,rive;
};
struct Lampes { V lampe[24],lueur[24],combien,baie[24]; };
/// Un appel de dessin : les triangles, les exemplaires, puis la forme et la matière à donner.
struct Appel { uint32_t premier,nombre,poses,premierePose,lot,matiere; };
enum Liste { Loin0, Loin1, Pres0, Pres1, Miroir, Sec, Eau, Vitre, Listes };
/// Ce que la page relit après `preparer`.
struct Image {
    Cadre cadre; Lampes lampes; Matrice hier; V pas;
    uint32_t listes[Listes][2];      // adresse, nombre
    uint32_t os,nombreOs,routes,nombreRoutes,places,nombrePlaces;
    uint32_t placesChangees,repos0,repos1,lampesVues,ici;
};
static_assert(sizeof(Cadre)==560 && sizeof(Lampes)==73*16 && sizeof(Appel)==24);

struct Passe { int couche; uint32_t matiere,premier,nombre,raide; };
struct Lot {
    std::vector<Passe> passes; uint32_t pose,poses;
    P3 bas,haut; int route=-1,corps=-1,famille=-1,version=0; float echelle=1; bool reflet=false;
};
struct Mouvement { const float *bas=nullptr,*taille=nullptr; const uint16_t* valeurs=nullptr; };
struct Corps {
    std::string nom; int images=0,nombre=0,reprise=-1,passant=-1; double cadence=0; bool boucle=false;
    Suites suites; uint32_t premierOs=0; Mouvement poses; bool pilote=false;
};
struct Famille { Lointain loin; uint32_t debut; std::vector<float> des; };

J fiche;
std::vector<Lot> lots; std::vector<Corps> corps; std::vector<Route> trajets; std::vector<Famille> familles;
std::vector<V> lampes,teintes,baies;
std::vector<float> places,os,routes; std::vector<uint8_t> sol;
std::vector<uint32_t> pretes,fenetres;
std::vector<std::vector<uint8_t>> tables;      // ce qui doit rester après la lecture
std::array<std::vector<Appel>,Listes> listes;
Promenade marche; PassageMobile passants;
double temps=0; float ampleur=1,cotes[2]={4096,2048};
Cadre cadre{}; Image image{};
Matrice hier{},precedente[2]{}; P3 repere{},dernier{},devant{}; uint32_t rang=0,gardees=0,ici=0;
bool neuf=true; std::string raison;
float simple=1,portee=14,minuscule=0;      // ce que le niveau de finesse épargne
float son[18];

float produit(P3 a,P3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
P3 croix(P3 a,P3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
V v4(P3 a,float w) { return {a.x,a.y,a.z,w}; }
P3 v3(V a) { return {a.x,a.y,a.z}; }
P3 v3(const J& a) { return a.l.size()==3 ? P3{float(a.l[0].n),float(a.l[1].n),float(a.l[2].n)} : P3{}; }
V quatre(const J& a,size_t k=0) { return {float(a.l[k].n),float(a.l[k+1].n),float(a.l[k+2].n),float(a.l[k+3].n)}; }
float arrondir(float x,float multiple) { return std::round(x/multiple)*multiple; }

/// Une table de la version légère : plans d'octets, puis différences d'une ligne à la suivante.
void deplier(const uint8_t* source,size_t nombre,int pas,int mot,uint8_t* vers,int saut) {
    const size_t lignes=nombre/size_t(pas);
    for (int c=0;c<pas;++c) {
        const uint8_t* plan=source+size_t(c)*size_t(mot)*lignes; uint32_t cumul=0;
        for (size_t i=0;i<lignes;++i) {
            uint32_t d=0; for (int o=0;o<mot;++o) d|=uint32_t(plan[size_t(o)*lignes+i])<<(8*o);
            if (mot>1) d=(d>>1)^(0u-(d&1u));
            cumul+=d; std::memcpy(vers+i*size_t(saut)+size_t(c)*size_t(mot),&cumul,size_t(mot));
        }
    }
}
template<class T> std::vector<T> table(const uint8_t* source,const J& d) {
    std::vector<T> r(size_t(d["nombre"].n)); const int pas=int(d["pas"].n),mot=int(d["mot"].n);
    deplier(source+size_t(d["octet"].n),r.size(),pas,mot,reinterpret_cast<uint8_t*>(r.data()),pas*mot);
    return r;
}
template<class T> const T* garder(const uint8_t* source,const J& d) {
    auto t=table<T>(source,d); const auto* o=reinterpret_cast<const uint8_t*>(t.data());
    tables.emplace_back(o,o+t.size()*sizeof(T)); return reinterpret_cast<const T*>(tables.back().data());
}
Mouvement mouvement(const uint8_t* s,const J& d) { return {garder<float>(s,d["bas"]),garder<float>(s,d["taille"]),garder<uint16_t>(s,d["valeurs"])}; }

bool ouvrir(const char* texte,const uint8_t* source) {
    if (!J::lire(texte,fiche)) { raison="la fiche est illisible"; return false; }
    places=table<float>(source,fiche["poses"]);
    size_t rangMatiere=0,sommetsOs=0;
    for (const J& d:fiche["lots"].l) {
        Lot l; l.pose=uint32_t(d["pose"].n); l.poses=uint32_t(d["poses"].n); l.bas=v3(d["bas"]); l.haut=v3(d["haut"]); l.reflet=d["reflet"].b; l.echelle=places[l.pose*8+3];
        uint32_t premier=uint32_t(d["premier"].n);
        for (const J& a:d["passes"].l) {
            Passe p{int(a.l[0].n),uint32_t(rangMatiere++),premier,uint32_t(a.l[2].n),uint32_t(a.l[3].n)};
            premier+=p.nombre; l.passes.push_back(p);
        }
        if (!d["trajet"].l.empty()) {
            l.route=int(trajets.size()); Route r; r.objet=d["nom"].t;
            for (const J& a:d["trajet"].l) { const V q=quatre(a); r.pas.push_back({q.x,q.y,q.z,q.w,float(a.l[4].n)}); }
            trajets.push_back(std::move(r));
        }
        if (const auto& c=d["corps"]; c.genre==J::Objet) {
            Corps x; x.nom=d["nom"].t; x.images=int(c["images"].n); x.nombre=int(c["nombre"].n); x.cadence=c["cadence"].n; x.boucle=c["boucle"].b;
            x.reprise=c["reprise"].genre==J::Nombre ? std::min(int(c["reprise"].n),x.images-2) : -1;
            for (const J& a:c["suites"].l) x.suites.lignes.push_back({int(a.l[0].n),int(a.l[1].n),int(a.l[2].n),int(a.l[3].n)});
            x.suites.cadence=x.cadence; x.premierOs=uint32_t(sommetsOs); sommetsOs+=size_t(x.nombre);
            if (x.images) x.poses=mouvement(source,c["poses"]);
            l.corps=int(corps.size()); corps.push_back(std::move(x));
        }
        lots.push_back(std::move(l));
    }
    os.assign(sommetsOs*12,0); routes.assign(trajets.size()*16,0);
    for (const J& d:fiche["familles"].l) {
        Famille f; for (size_t i=0;i<3;++i) { f.loin.bas[i]=float(d["boite"].l[0].l[i].n); f.loin.haut[i]=float(d["boite"].l[1].l[i].n); }
        for (const J& n:d["des"].l) f.loin.des.push_back(float(n.n));
        f.des=f.loin.des;
        int version=0; uint32_t pose=0,n=0;
        for (const J& i:d["lots"].l) {
            if (i.genre==J::Nombre) { Lot& l=lots[size_t(i.n)]; l.famille=int(familles.size()); l.version=version; pose=l.pose; n=l.poses; }      // les versions ont les mêmes poses
            ++version;
        }
        if (!n) continue;
        f.loin.poses.assign(places.begin()+8*pose,places.begin()+8*(pose+n)); f.debut=uint32_t(places.size()/8); places.resize(places.size()+8*n);
        familles.push_back(std::move(f));
    }
    for (const J& a:fiche["lampes"].l) { lampes.push_back(quatre(a)); teintes.push_back({float(a.l[4].n),float(a.l[5].n),float(a.l[6].n),.9f}); }
    for (const J& a:fiche["baies"].l) for (size_t i=0;i<12;i+=4) baies.push_back(quatre(a,i));
    pretes.resize(lampes.size());

    const auto& m=fiche["marche"]; const int n=int(m["n"].n); sol=table<uint8_t>(source,m["matieres"]);
    for (Hauteurs* h:{&marche.sol,&marche.dessus}) {
        h->n=n; h->x0=float(m["x0"].n); h->y0=float(m["y0"].n); h->pas=float(m["pas"].n); h->h=table<float>(source,m[h==&marche.sol?"sol":"dessus"]);
    }
    auto trajet=[](const J& c) { std::vector<PassageMobile::Cle> r; for (const auto& a:c.l) { const V q=quatre(a); r.push_back({q.x,q.y,q.z,q.w}); } return r; };
    for (const J& q:m["mobiles"].l) {
        PassageMobile::Mobile x; x.l=float(q["demi"].l[0].n); x.w=float(q["demi"].l[1].n); x.avance=float(q["avance"].n); x.pousse=q["pousse"].b; x.boucle=q["boucle"].b; x.trajet=trajet(q["trajet"]);
        if (const auto& k=q["ecart"]; k.genre==J::Objet) {
            x.ecart.declenche=float(k["declenche"].n); x.ecart.relache=float(k["relache"].n); x.ecart.calme=float(k["calme"].n);
            for (const auto& c:k["chemins"].l) x.ecart.chemins.push_back({trajet(c["aller"]),trajet(c["retour"])});
            if (const int i=lots[size_t(q["lot"].n)].corps; i>=0) corps[size_t(i)].passant=int(passants.tous.size());
        }
        passants.tous.push_back(std::move(x));
    }
    marche.preparer(); marche.demi=float(n)*marche.sol.pas/2; marche.depart=v3(m["depart"]); marche.capDepart=float(m["cap"].n)*Promenade::PI/180;

    // L'allure de Sayo est relue par le moteur dans le format de l'application.
    const auto& a=fiche["allure"]; const auto fixe=table<float>(source,a["fixe"]); const auto poses=mouvement(source,a["poses"]);
    std::ofstream f("/mondes/commun/sayo/allure.bin",std::ios::binary); for (const J& o:a["tete"].l) f.put(char(int(o.n)));
    f.write(reinterpret_cast<const char*>(fixe.data()),std::streamsize(fixe.size()*4));
    const size_t par=size_t(a["poses"]["valeurs"]["pas"].n),total=size_t(a["poses"]["valeurs"]["nombre"].n);
    for (size_t i=0;i<total;++i) { const float v=poses.bas[i%par]+poses.taille[i%par]*(float(poses.valeurs[i])/65535); f.write(reinterpret_cast<const char*>(&v),4); }
    f.close();
    if (!accueillir(marche,FICHIER,temps)) { raison="le départ de la promenade est illisible"; return false; }
    for (const Corps& c:corps) if (!c.images && !marche.sujetCompatible(c.nom,size_t(c.nombre))) { raison="un corps n’a pas de mouvement"; return false; }
    passants.incarnation(marche);
    marche.passage=[](float x,float y,float r){ return passants.libre(x,y,r); };

    const auto& h=fiche["heure"]; auto choix=[&](const char* teinte,const char* facteur){ return v4(v3(h[teinte]),float(h[facteur].n)); };
    cadre.soleil=v4(Promenade::unite(v3(h["soleil"])),.02f); cadre.astre=choix("astre","jour"); cadre.zenith=choix("zenith","occlusion"); cadre.horizon=choix("horizon","trait");
    cadre.rebond=choix("rebond","lampes"); cadre.brume=choix("brume","portee"); cadre.encre=choix("encre","exposition"); cadre.mer=choix("mer","houle"); cadre.rive=choix("rive","reflet");
    ampleur=std::max(1.f,float(h["ampleur"].n));
    const auto& s=h["sondes"]; cadre.bas=v4(v3(s["bas"]),1); const P3 haut=v3(s["haut"]); cadre.haut=v4(haut,(haut.x-cadre.bas.x)/float(std::max(1.,s["taille"].l[0].n-1)));
    fiche=J{};
    return true;
}

Matrice versSoleil(P3 s,P3 centre,float rayon,float pas,float haut) {
    const auto f=s*(-1); const auto d=Promenade::unite(croix(f,std::abs(f.z)<.9999f?P3{0,0,1}:P3{0,1,0})),h=croix(d,f);
    const auto x=arrondir(produit(d,centre),pas),y=arrondir(produit(h,centre),pas),z=produit(s,centre);
    return {{{d.x/rayon,h.x/rayon,-s.x/haut,0},{d.y/rayon,h.y/rayon,-s.y/haut,0},{d.z/rayon,h.z/rayon,-s.z/haut,0},{-x/rayon,-y/rayon,z/haut,1}}};
}
Matrice camera(const Promenade::Vue& v,float aspect,V decalage,Matrice& cible,Matrice& inverse) {
    const float sy=1/std::tan(v.champ*.5f),sx=sy/aspect; constexpr float pres=.18f,loin=1600,sz=(loin+pres)/(loin-pres),z0=2*loin*pres/(loin-pres);
    const auto o=v.oeil,r=v.droite,u=v.haut,f=v.devant;
    Matrice m{{{r.x*sx,u.x*sy,f.x*sz,f.x},{r.y*sx,u.y*sy,f.y*sz,f.y},{r.z*sx,u.z*sy,f.z*sz,f.z},{-produit(r,o)*sx,-produit(u,o)*sy,-produit(f,o)*sz-z0,-produit(f,o)}}};
    cible=m; for (auto& a:cible.c) { a.x+=a.w*decalage.x; a.y+=a.w*decalage.y; }
    inverse.c[0]=v4(r*(1/sx),0); inverse.c[1]=v4(u*(1/sy),0); inverse.c[2]=v4(o*(-1/z0),-1/z0);
    inverse.c[3]=v4(f+o*(sz/z0)-r*(decalage.x/sx)-u*(decalage.y/sy),sz/z0);
    return m;
}
/// Le monde retourné sous la mer, dont le niveau est à zéro.
Matrice retourner(Matrice m) { const V z=m.c[2]; m.c[2]={-z.x,-z.y,-z.z,-z.w}; return m; }
bool dehors(const Matrice& vue,P3 bas,P3 haut) {
    auto distance=[](V a,int i) { switch (i) { case 0:return a.w+a.x; case 1:return a.w-a.x; case 2:return a.w+a.y; case 3:return a.w-a.y; case 4:return a.w+a.z; default:return a.w-a.z; } };
    for (int i=0;i<6;++i) {
        const float x=distance(vue.c[0],i),y=distance(vue.c[1],i),z=distance(vue.c[2],i);
        if (x*(x<0?bas.x:haut.x)+y*(y<0?bas.y:haut.y)+z*(z<0?bas.z:haut.z)+distance(vue.c[3],i)<0) return true;
    }
    return false;
}
/// Trop petit vu d'ici pour se lire dans l'image demandée.
bool infime(const Lot& l,float seuil) {
    if (!seuil || l.route>=0) return false;
    const P3 e{std::max({0.f,l.bas.x-dernier.x,dernier.x-l.haut.x}),std::max({0.f,l.bas.y-dernier.y,dernier.y-l.haut.y}),std::max({0.f,l.bas.z-dernier.z,dernier.z-l.haut.z})};
    return Promenade::norme(l.haut-l.bas)<seuil*Promenade::norme(e);
}
enum Part { Tout,Fixe,Vif,Immobile,Mobile };
void formes(Liste liste,int couche,const Matrice& vue,Part part=Tout,float seuil=0) {
    auto& sortie=listes[size_t(liste)]; sortie.clear();
    for (size_t i=0;i<lots.size();++i) {
        const Lot& l=lots[i]; if (liste==Miroir && !l.reflet) continue; const bool anime=l.corps>=0 || l.route>=0;
        if (anime?(part==Fixe || part==Immobile):part==Mobile) continue;
        if (std::none_of(l.passes.begin(),l.passes.end(),[&](const Passe& p){ return p.couche==couche; })) continue;
        const bool pilote=l.corps>=0 && corps[size_t(l.corps)].pilote;
        if (!pilote && l.route<0 && (dehors(vue,l.bas,l.haut) || infime(l,seuil))) continue;
        const bool proche=std::hypot(std::max({0.f,l.bas.x-repere.x,repere.x-l.haut.x}),std::max({0.f,l.bas.y-repere.y,repere.y-l.haut.y}))<portee;
        uint32_t ou=l.pose,n=l.route<0?l.poses:1;
        if (l.famille>=0) { const auto& f=familles[size_t(l.famille)]; ou=f.debut+f.loin.debut[size_t(l.version)]; n=f.loin.combien[size_t(l.version)]; }
        if (!n) continue;
        for (Passe a:l.passes) {
            if (a.couche!=couche) continue;
            if (part==Fixe && proche) a.nombre=a.raide;
            if (part==Vif && !anime) { if (!proche) continue; a.premier+=a.raide; a.nombre-=a.raide; }
            if (a.nombre) sortie.push_back({a.premier,a.nombre,n,ou,uint32_t(i),a.matiere});
        }
    }
}
void animer(Corps& c,double t) {
    float* m=os.data()+size_t(c.premierOs)*12; const size_t total=size_t(c.nombre)*12;
    c.pilote=marche.poserSujet(c.nom,m,size_t(c.nombre)); if (c.pilote || !c.images) return;
    double x=t*c.cadence; const int fin=c.images-1;
    if (!c.boucle && c.reprise>=0 && x>fin) x=c.reprise+std::fmod(x-c.reprise,double(fin-c.reprise));
    x=c.boucle?std::fmod(x,double(c.images)):std::clamp(x,0.,double(fin));
    Suites::Pose q{int(x),c.boucle?(int(x)+1)%c.images:std::min(int(x)+1,fin),float(x-int(x)),0,0,0,1};
    if (!c.suites.lignes.empty()) {
        static const PassageMobile::Ecart assis{};
        q=c.suites.a(c.passant>=0?passants.tous[size_t(c.passant)].ecart:assis,t);
    }
    auto ligne=[&](int i){ return c.poses.valeurs+size_t(i)*total; };
    const auto *a=ligne(q.i),*b=ligne(q.j),*d=ligne(q.q0),*f=ligne(q.q1);
    for (size_t i=0;i<total;++i) {
        float v=float(a[i])*(1-q.k)+float(b[i])*q.k;
        if (q.fondu<1) v=(float(d[i])*(1-q.qk)+float(f[i])*q.qk)*(1-q.fondu)+v*q.fondu;
        m[i]=c.poses.bas[i]+c.poses.taille[i]*(v/65535);
    }
}
float halton(uint32_t i,uint32_t b) { float s=0,p=1; for (;i;i/=b) { p/=float(b); s+=p*float(i%b); } return s-.5f; }
uint32_t adresse(const void* p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
}

#define WEB extern "C" EMSCRIPTEN_KEEPALIVE
WEB void* reserver(size_t n) { return std::malloc(n); }
WEB void liberer(void* p) { std::free(p); }
WEB const char* refus() { return raison.c_str(); }
WEB bool demarrer(const char* texte,const uint8_t* source) {
    try { return ouvrir(texte,source); } catch (const std::exception& e) { raison=e.what(); return false; }
}
/// Une table de la version légère, colonne par colonne, dans un tableau dont les lignes font `saut` octets.
WEB void etaler(const uint8_t* source,size_t nombre,int pas,int mot,uint8_t* vers,int saut) { deplier(source,nombre,pas,mot,vers,saut); }
WEB void carte(float pres) { if (cotes[0]!=pres) { cotes[0]=pres; neuf=true; } }
/// Le niveau de finesse : versions simples prises `k` fois plus près, ombres souples moins loin, menus objets laissés de côté.
WEB void epargner(float k) {
    if (k==simple) return;
    simple=k; portee=14/k; minuscule=k>1 ? .0015f*k : 0; neuf=true;
    for (auto& f:familles) for (size_t i=0;i<f.des.size();++i) f.loin.des[i]=f.des[i]/k;
}
WEB double heure() { return temps; }
WEB void regarder(float x,float y) { marche.regarder(x,y); }
WEB void avancer(double dt,float avant,float cote,bool court) {
    marche.avant=avant; marche.cote=cote; marche.court=court;
    temps+=dt; passants.t=temps; passants.corps=marche.corps; passants.suivre(float(dt));
    marche.avancer(float(dt)); passants.corps=marche.corps;
    const P3 d=passants.pousser(float(dt),Promenade::CORPS);
    if ((d.x || d.y) && marche.tient(marche.corps.x+d.x,marche.corps.y+d.y,marche.corps.z)) {
        marche.corps.x+=d.x; marche.corps.y+=d.y; marche.corps.z=marche.sol.douce(marche.corps.x,marche.corps.y);
    }
}
/// Ce que le son écoute : oreille, droite, devant, haut, pieds, vitesse, à pied, matière.
WEB const float* ecoute(double dt) {
    static P3 avant=marche.corps; const auto v=marche.vue(); const P3 c=marche.corps;
    const float fait=std::hypot(c.x-avant.x,c.y-avant.y); avant=c;
    int i=0; for (P3 p:{v.oeil,v.droite,v.devant,v.haut,c}) { son[i++]=p.x; son[i++]=p.y; son[i++]=p.z; }
    son[15]=dt>0?std::min(fait/float(dt),std::hypot(marche.vitesse.x,marche.vitesse.y)):0; son[16]=1;
    const int n=marche.sol.n,x=int(std::floor((c.x-marche.sol.x0)/marche.sol.pas)),y=int(std::floor((c.y-marche.sol.y0)/marche.sol.pas));
    son[17]=x<0||y<0||x>=n||y>=n?-1:float(sol[size_t(y)*size_t(n)+size_t(x)]);
    return son;
}
WEB double tours(const char* objet) { for (const Route& r:trajets) if (r.objet==objet) return r.tours(temps); return -1; }
WEB const Image* preparer(uint32_t l,uint32_t h,float densite) {
    densite=std::max(1.f,densite); ici=1-ici; const double t=temps;
    for (auto& c:corps) animer(c,t);
    for (const Lot& lot:lots) if (lot.route>=0) {
        const auto a=trajets[size_t(lot.route)].a(t); const float cap=a.cap*Promenade::PI/180; float* r=routes.data()+16*lot.route;
        std::memmove(r+8,r,32); const float q[]{a.x,a.y,a.z,lot.echelle,std::cos(cap),std::sin(cap),0,1}; std::memcpy(r,q,32);
        if (neuf) std::memcpy(r+8,q,32);
    }
    const auto v=marche.vue(); const float aspect=float(l)/float(h); const uint32_t index=rang++%8+1; const float dx=halton(index,2),dy=halton(index,3);
    const auto m=camera(v,aspect,{2*dx/float(l),2*dy/float(h),0,0},cadre.cadre,cadre.inverse);
    const P3 oeil=v.oeil,f=v.devant; if (Promenade::norme(oeil-dernier)>1.5f || produit(f,devant)<.7f) gardees=0;
    cadre.envers=retourner(m);
    const auto plat=P3{f.x,f.y,0}*(1/std::max(1e-6f,std::hypot(f.x,f.y))); const auto pres=oeil+plat*19,loin=oeil+plat*170;
    const P3 centres[]{{arrondir(pres.x,2),arrondir(pres.y,2),arrondir(pres.z-3.5f,2)},{arrondir(loin.x,64),arrondir(loin.y,64),8}};
    const float pas[]{2*rayons[0]/cotes[0],2*rayons[1]/cotes[1]};
    for (int i=0;i<2;++i) cadre.ombre[i]=versSoleil(v3(cadre.soleil),centres[i],rayons[i],pas[i],hauteurs[i]);
    cadre.oeil=v4(oeil,aspect); cadre.avant=v4(f,2*std::tan(v.champ*.5f)/float(h)); cadre.rendu={float(l),float(h),float(t),densite}; cadre.texel={pas[0],pas[1],2*hauteurs[0],2*hauteurs[1]};
    Lampes lumieres{}; auto distance=[&](V a){ const P3 e=v3(a)-oeil; return produit(e,e); };
    std::iota(pretes.begin(),pretes.end(),0); std::sort(pretes.begin(),pretes.end(),[&](uint32_t a,uint32_t b){ return distance(lampes[a])<distance(lampes[b]); });
    const size_t nombre=std::min<size_t>(24,pretes.size()); for (size_t i=0;i<nombre;++i) { lumieres.lampe[i]=lampes[pretes[i]]; lumieres.lueur[i]=teintes[pretes[i]]; }
    fenetres.clear(); for (uint32_t i=0;i+2<baies.size();i+=3) if (distance(baies[i])<45*45) fenetres.push_back(i);
    std::sort(fenetres.begin(),fenetres.end(),[&](uint32_t a,uint32_t b){ return distance(baies[a])<distance(baies[b]); });
    const size_t n=std::min<size_t>(8,fenetres.size()); for (size_t i=0;i<n;++i) for (size_t j=0;j<3;++j) lumieres.baie[3*i+j]=baies[fenetres[i]+j];
    lumieres.combien={float(nombre),ampleur,float(n),1};

    bool change=false; const bool bouge=neuf || std::memcmp(&cadre.ombre[0],&precedente[0],sizeof(Matrice)) || std::hypot(oeil.x-repere.x,oeil.y-repere.y)>2;
    if (bouge) { const double ou[]={oeil.x,oeil.y,oeil.z}; for (auto& q:familles) if (q.loin.choisir(ou)) { change=true; q.loin.trier(places.data()+8*q.debut); } }
    image.repos1=neuf || change || std::memcmp(&cadre.ombre[1],&precedente[1],sizeof(Matrice)); image.repos0=bouge;
    if (image.repos1) { precedente[1]=cadre.ombre[1]; formes(Loin1,0,cadre.ombre[1],Immobile); }
    if (bouge) { precedente[0]=cadre.ombre[0]; repere=oeil; formes(Loin0,0,cadre.ombre[0],Fixe); }
    formes(Pres0,0,cadre.ombre[0],Vif); formes(Pres1,0,cadre.ombre[1],Mobile);
    formes(Sec,0,m,Tout,minuscule); formes(Eau,1,m); formes(Vitre,2,m);
    if (listes[Eau].empty()) listes[Miroir].clear(); else formes(Miroir,0,cadre.envers,Tout,REFLET*simple);
    image.cadre=cadre; image.lampes=lumieres; image.hier=gardees?hier:m; image.pas={dx,dy,std::min(.9f,1-1.f/float(gardees+1)),0};
    hier=m; dernier=oeil; devant=f; gardees=std::min(64u,gardees+1);
    for (size_t i=0;i<Listes;++i) { image.listes[i][0]=adresse(listes[i].data()); image.listes[i][1]=uint32_t(listes[i].size()); }
    image.os=adresse(os.data()); image.nombreOs=uint32_t(os.size()/12); image.routes=adresse(routes.data()); image.nombreRoutes=uint32_t(trajets.size());
    image.places=adresse(places.data()); image.nombrePlaces=uint32_t(places.size()/8); image.placesChangees=neuf||change; image.lampesVues=uint32_t(nombre); image.ici=ici;
    neuf=false;
    return &image;
}
/// Après un changement de taille, rien de ce qui est gardé ne vaut plus.
WEB void oublier() { gardees=0; }
/// Pour les essais : où est Sayo, puis son orientation, puis le nombre de formes et de triangles montrés.
WEB const float* etat() {
    static float e[8]; size_t n=0; for (const Appel& a:listes[Sec]) n+=size_t(a.nombre)/3*a.poses;
    e[0]=marche.corps.x; e[1]=marche.corps.y; e[2]=marche.corps.z; e[3]=marche.cap; e[4]=marche.sujet.orientation; e[5]=float(listes[Sec].size()); e[6]=float(n); e[7]=marche.sujet.portee; return e;
}
