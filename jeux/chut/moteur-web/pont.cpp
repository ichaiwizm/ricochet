// Entre la page et le jeu. Le même module sert deux fois : dans la page, où il joue et prépare l'image, et dans l'ouvrier, où il calcule le son.
// Les tableaux rendus restent valables jusqu'à l'appel suivant.
#include "traque/include/Traque.hpp"
#include "son/include/Scene.hpp"
#include "ombres/Gravure.h"
#include "outils/rodeur/Rodeur.h"
#include "outils/tenus/Tenus.h"
#include "Json.hpp"
#include <emscripten.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#define PONT extern "C" EMSCRIPTEN_KEEPALIVE
namespace {
using Action=tenus::Action;
enum { Monde, Corps, Mains, Plan, Recit, Fichiers };
struct Octets { char* d=nullptr; size_t n=0; std::string texte() const { return {d,n}; } } fichiers[Fichiers];
std::string rendu;
const char* rendre(std::string s) { rendu=std::move(s); return rendu.c_str(); }

// ---------------------------------------------------------------- la maison
struct Maison {
    JPMonde e{};
    Hauteurs sol;
    JPAnimationMonde jeu;
    std::vector<JPBloc> blocs;
    std::map<std::string,JPUInt> cles;
    std::vector<JPPose> initiales;
    std::vector<JPVec4> sources;
    ROModele rodeur;
    tenus::Modele tenus;
    template<class T> const T* table(const JPPlage& p) const { return reinterpret_cast<const T*>(fichiers[Monde].d+p.octet); }
    std::string ouvrir() {
        if (!jeu.charger(fichiers[Monde].d,fichiers[Monde].n)) return "La maison est illisible.";
        std::memcpy(&e,fichiers[Monde].d,sizeof e);
        blocs.assign(table<JPBloc>(e.blocs),table<JPBloc>(e.blocs)+e.blocs.nombre);
        sol.n=int(e.cote); sol.x0=e.x0; sol.y0=e.y0; sol.pas=e.pas;
        sol.h.assign(table<float>(e.sol),table<float>(e.sol)+e.sol.nombre);
        for (JPUInt i=0;i<e.objets.nombre;++i) {
            const auto& a=table<JPObjet>(e.objets)[i];
            const std::string cle=a.cle; cles[cle]=i;
            if (cle.starts_with("mobile/")) cles.emplace(cle.substr(7),i);
            initiales.push_back(a.poses?jeu.poses[a.premierePose]:JPPose{{0,0,0,1},1,0,0,0});
        }
        if (!roLire(fichiers[Corps].d,fichiers[Corps].n,rodeur) || rodeur.e.os.nombre>128) return "Le rôdeur est illisible.";
        if (!tenus::lire(fichiers[Mains].d,fichiers[Mains].n,tenus) || tenus.e.os.nombre>128) return "Les objets tenus sont illisibles.";
        sm::Json plan; if (!sm::Json::lire(fichiers[Plan].texte(),plan)) return "Le plan est illisible.";
        for (const auto& a:plan["lampes"].l) { const auto& q=a["p"].l; if (q.size()!=3) return "Une lampe n'a pas de place."; sources.push_back({float(q[0].n),float(q[1].n),float(q[2].n),1}); }
        return "";
    }
};
std::unique_ptr<Maison> maison;
std::unique_ptr<traque::Traque> partie;

// ---------------------------------------------------------------- les règles
traque::Entrees commandes;
tenus::Ordre ordre;
bool saisi=false;
bool lecture() { for (const auto& t:partie->textes()) if (t.genre=="note") return true; return false; }
Action geste(const std::string& verbe) {
    const auto mot=verbe.substr(0,verbe.find(' '));
    if (mot=="Ouvrir" || mot=="Fermer" || mot=="Déverrouiller") return Action::Porte;
    if (mot=="Décrocher") return Action::Decrocher;
    if (mot=="Remonter") return Action::Remonter;
    return Action::Aucune;
}

// ---------------------------------------------------------------- l'image
// Une forme à dessiner : sa pose, puis ses indices, sa première pose dans la table et leur nombre. `quoi` : 0 maison, 1 rôdeur, 2 mains.
struct Dessin { GVObjet pose; JPUInt premier,nombre,debut,poses,quoi,reserve[3]; };
// Une vue à remplir. `genre` : 0 ombre de la lampe tenue, 1 face d'une ampoule, 2 image.
struct Passe { JPMatrice vue; JPUInt genre,couche,face,premier,nombre,reserve[3]; };
static_assert(sizeof(Dessin)==96 && sizeof(Passe)==96);
constexpr GVObjet repos{{1,0,0,0},{0,1,0,0},{0,0,1,0},{}};
JPVec4 ligne(JPVec4 a,const GVObjet& b) {
    return {a.x*b.x.x+a.y*b.y.x+a.z*b.z.x,a.x*b.x.y+a.y*b.y.y+a.z*b.z.y,
            a.x*b.x.z+a.y*b.y.z+a.z*b.z.z,a.x*b.x.w+a.y*b.y.w+a.z*b.z.w+a.w};
}
GVObjet apres(const GVObjet& a,const GVObjet& b) { return {ligne(a.x,b),ligne(a.y,b),ligne(a.z,b),a.genre}; }
GVObjet rigide(const JPRigide& r,float k) { GVObjet o{r.x,r.y,r.z,{}}; o.x.w*=k; o.y.w*=k; o.z.w*=k; return o; }
GVObjet placer(P3 p,float roulis,float tangage,float cap) {
    const float cx=std::cos(roulis),sx=std::sin(roulis),cy=std::cos(tangage),sy=std::sin(tangage),cz=std::cos(cap),sz=std::sin(cap);
    return {{cz*cy,cz*sy*sx-sz*cx,cz*sy*cx+sz*sx,p.x},{sz*cy,sz*sy*sx+cz*cx,sz*sy*cx-cz*sx,p.y},{-sy,cy*sx,cy*cx,p.z},{}};
}
GVObjet inverse(const JPPose& a) {
    return {{a.c,a.s,0,-(a.c*a.base.x+a.s*a.base.y)},{-a.s,a.c,0,a.s*a.base.x-a.c*a.base.y},{0,0,1,-a.base.z},{}};
}
struct Volume {
    const JPBloc* b=nullptr; const GVObjet* o=nullptr; JPVec4 centre{},demi{};
    void deplacer(const GVObjet& a,float k=1) {
        auto f=[&](JPVec4 r){return (r.x*centre.x+r.y*centre.y+r.z*centre.z)*k+r.w;};
        auto g=[&](JPVec4 r){return (std::abs(r.x)*demi.x+std::abs(r.y)*demi.y+std::abs(r.z)*demi.z)*k;};
        centre={f(a.x),f(a.y),f(a.z),1}; demi={g(a.x),g(a.y),g(a.z),0};
    }
    bool touche(JPVec4 s) const {
        const float x=std::max(0.f,std::abs(s.x-centre.x)-demi.x),y=std::max(0.f,std::abs(s.y-centre.y)-demi.y),z=std::max(0.f,std::abs(s.z-centre.z)-demi.z);
        return x*x+y*y+z*z<=s.w*s.w;
    }
};
uint64_t empreinte(const void* debut,size_t n,uint64_t h=1469598103934665603ull) {
    const auto* p=static_cast<const uint8_t*>(debut); for (size_t i=0;i<n;++i) h=(h^p[i])*1099511628211ull; return h;
}
struct Planche {
    std::vector<GVObjet> gestes,balances;
    std::vector<uint8_t> bouge,cache,deja;
    std::vector<Volume> volumes;
    std::vector<JPVec4> lampes;
    std::vector<float> forces;
    int lignes[GV_LAMPES],tour=0;
    uint64_t vues[GV_LAMPES]{},places[GV_LAMPES]{};
    ROActeur acteur; tenus::Mains doigts;
    GVObjet ici{}; Volume assaillant{};
    double temps=-1; P3 oeil{}; bool rodait=false; float courant=0;
    GVCadre c{};
    std::vector<Dessin> dessins; std::vector<Passe> passes;
    Planche() {
        const size_t n=maison->initiales.size(); gestes.resize(n); bouge.resize(n); cache.resize(n); deja.resize(maison->sources.size());
        balances.resize(maison->jeu.animations.size()); volumes.reserve(maison->blocs.size()); std::fill(std::begin(lignes),std::end(lignes),-1);
    }
    void ranger() {
        const auto& m=*maison; std::fill(bouge.begin(),bouge.end(),0); std::fill(cache.begin(),cache.end(),0);
        for (const auto& a:partie->poses()) {
            auto i=m.cles.find(a.cle); if (i==m.cles.end()) continue;
            const auto k=i->second; cache[k]=!a.visible; bouge[k]=1;
            gestes[k]=apres(placer(a.p,a.roulis,a.tangage,a.cap),inverse(m.initiales[k]));
        }
        volumes.clear();
        for (const auto& b:m.blocs) {
            if (b.type>JPFlaque || !b.nombre[0] || b.objet>=cache.size() || cache[b.objet]) continue;
            const auto& r=m.jeu.poses[b.premierePose]; if (r.flaque&2u) continue;
            Volume q{&b,bouge[b.objet]?&gestes[b.objet]:nullptr,b.centre,b.demi};
            if (const auto i=m.jeu.parPose[b.premierePose]) {
                const auto& g=m.jeu.mobiles[i-1];
                const GVObjet debout{{r.c,-r.s,0,r.base.x},{r.s,r.c,0,r.base.y},{0,0,1,r.base.z},{}};
                const auto a=apres(debout,apres(apres(rigide(g.apres,r.base.w),rigide(g.avant,r.base.w)),inverse(r)));
                balances[i-1]=q.o?apres(*q.o,a):a; q.o=&balances[i-1]; q.deplacer(debout,r.base.w);
            }
            if (q.o) q.deplacer(*q.o);
            volumes.push_back(q);
        }
    }
    void eclairer(const traque::Vue& v,double instant,float l,float h) {
        const auto& m=*maison; courant=v.courant; lampes=m.jeu.lampes;
        forces.assign(lampes.size(),std::clamp(v.courant,0.f,1.f)); std::fill(deja.begin(),deja.end(),0);
        auto force=[&](size_t k){return k<v.lampes.size()?v.lampes[k]:v.courant;};
        for (size_t i=0;i<lampes.size();++i) {
            float proche=.64f; const auto a=lampes[i];
            for (size_t k=0;k<m.sources.size();++k) {
                const auto s=m.sources[k]; const float dx=s.x-a.x,dy=s.y-a.y,dz=s.z-a.z,d=dx*dx+dy*dy+dz*dz;
                if (d<proche) { proche=d; forces[i]=force(k); deja[k]=1; }
            }
        }
        for (size_t i=0;i<m.sources.size();++i) if (!deja[i] && force(i)>0) { lampes.push_back(m.sources[i]); forces.push_back(force(i)); }
        GVVue g{}; g.oeil[0]=v.oeil.x; g.oeil[1]=v.oeil.y; g.oeil[2]=v.oeil.z; g.cap=v.cap; g.site=v.site; g.roulis=v.roulis;
        g.lampe=v.lampe; g.manivelle=v.manivelle; g.courant=v.courant; g.peur=v.peur; g.noir=v.noir; g.temps=instant;
        if (!v.enMain) {
            if (auto i=m.cles.find(v.lampePosee); !v.lampePosee.empty() && i!=m.cles.end()) {
                const auto k=i->second; const auto& r=m.initiales[k]; auto q=r.base; g.versOu=std::atan2(r.s,r.c);
                if (bouge[k]) {
                    const auto& o=gestes[k]; q.w=1; q={jpLigne(o.x,q),jpLigne(o.y,q),jpLigne(o.z,q),1};
                    g.versOu=std::atan2(o.y.x*r.c+o.y.y*r.s,o.x.x*r.c+o.x.y*r.s);
                }
                g.posee=true; g.ou[0]=q.x; g.ou[1]=q.y; g.ou[2]=q.z;
            } else g.lampe=0;
        }
        gvPreparer(c,g,l,h,m.e,m.jeu.suite.soleil); gvChoisir(c,lampes,lignes,forces.data());
    }
    void personnages(double instant) {
        const auto& m=*maison; const auto& v=partie->vue(); const auto& r=partie->rodeur();
        const bool saut=temps<0 || instant<temps || instant-temps>.5; const auto dt=saut?0.f:float(instant-temps);
        if (r.visible) {
            if (saut || !rodait) acteur.oublier();
            if (dt>0 || saut || !rodait) acteur.poser(m.rodeur,JPUInt(r.allure),r.phase,r.p.x,r.p.y,r.p.z,r.cap,r.tete,r.penche,dt);
            ici=placer(r.p,0,0,r.cap); ici.genre={2,0,0,0};
            const auto* bas=m.rodeur.e.bas; const auto* haut=m.rodeur.e.haut;
            const float rayon=std::max({std::abs(bas[0]),std::abs(bas[1]),std::abs(haut[0]),std::abs(haut[1])})*1.42f+.1f;
            assaillant.centre={r.p.x,r.p.y,r.p.z+(bas[2]+haut[2])*.5f,1}; assaillant.demi={rayon,rayon,(haut[2]-bas[2])*.5f+.1f,0};
        }
        rodait=r.visible;
        if (v.enMain || !v.tient.empty()) {
            ordre.tient=v.tient; ordre.lampe=v.enMain; ordre.manivelle=v.manivelle;
            ordre.vitesse=dt>0?std::hypot(v.oeil.x-oeil.x,v.oeil.y-oeil.y)/dt:0; ordre.peur=v.peur; ordre.site=v.site; ordre.roulis=v.roulis;
            if (saut) doigts.oublier();
            if (saut || dt>0) doigts.avancer(m.tenus,ordre,dt);
        }
        temps=instant; oeil=v.oeil;
    }
    void passe(const JPMatrice& vue,int genre,int couche=0,int face=0) { passes.push_back({vue,JPUInt(genre),JPUInt(couche),JPUInt(face),JPUInt(dessins.size()),0,{}}); }
    void finir() { passes.back().nombre=JPUInt(dessins.size())-passes.back().premier; }
    void batir(const JPMatrice& vue,const JPVec4* portee) {
        const GVBords bords(vue);
        for (const auto& q:volumes) {
            if ((portee && (q.b->type!=JPSec || !q.touche(*portee))) || bords.dehors(q.centre,q.demi)) continue;
            Dessin d{q.o?*q.o:repos,q.b->premier[0],q.b->nombre[0],q.b->premierePose,q.b->poses,0,{q.o?1u:0u}}; d.pose.genre={0,courant,0,0}; dessins.push_back(d);
        }
    }
    void ennemi(const JPMatrice& vue,const JPVec4* portee) {
        if (!rodait || (portee && !assaillant.touche(*portee)) || GVBords(vue).dehors(assaillant.centre,assaillant.demi)) return;
        const auto& e=maison->rodeur.e; const P3 a{ici.x.w-oeil.x,ici.y.w-oeil.y,ici.z.w-oeil.z};
        const float pas=c.oeil.w*std::max(.1f,std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z)-1); const int k=pas>=e.ecart[1]?2:pas>=e.ecart[0]?1:0;
        dessins.push_back({ici,e.niveau[k],e.nombre[k],0,1,1,{1}});
    }
    void ombres() {
        auto tracer=[&](const JPMatrice& vue,JPVec4 s,int genre,int couche=0,int face=0) { passe(vue,genre,couche,face); batir(vue,&s); ennemi(vue,&s); finir(); };
        if (c.torche.w>0) tracer(c.torcheVue,{c.torche.x,c.torche.y,c.torche.z,GV_TORCHE_LOIN},0);
        // Une nouvelle ampoule est peinte aussitôt. Les autres gardent leur ombre jusqu'à ce qu'une porte ou un corps bouge dans leur rayon.
        int faites=0; const int n=int(c.etat.z),depuis=tour;
        for (int j=0;j<n;++j) {
            const int i=(depuis+j)%n,k=int(c.forces[i].y); if (k<0 || c.forces[i].x<=.001f) continue;
            const auto s=c.lieux[i]; const uint64_t place=empreinte(&s,sizeof s); auto h=place;
            for (const auto& q:volumes) if (q.o && q.b->type==JPSec && q.touche(s)) h=empreinte(q.o,48,empreinte(&q.b->objet,sizeof q.b->objet,h));
            h=empreinte(cache.data(),cache.size(),h);
            if (rodait && assaillant.touche(s)) h=empreinte(acteur.palette,maison->rodeur.e.os.nombre*sizeof(GVOs),empreinte(&ici,48,h));
            if (h==vues[k]) continue;
            if (place==places[k]) { if (faites>=3) continue; ++faites; tour=(i+1)%n; }
            vues[k]=h; places[k]=place; for (int f=0;f<6;++f) tracer(gvFaceVue(s,f,s.w),s,1,k,f);
        }
    }
    void peindre(float l,float h,double instant) {
        maison->jeu.avancer(instant); dessins.clear(); passes.clear();
        ranger(); eclairer(partie->vue(),instant,l,h); personnages(instant); ombres();
        passe(c.cadre,2); const auto& v=partie->vue();
        if (v.enMain || !v.tient.empty()) for (JPUInt i=0;i<maison->tenus.e.pieces.nombre;++i) {
            const auto& a=maison->tenus.pieces[i];
            if (doigts.visible(int(i)) && !a.verre && a.indices) dessins.push_back({{repos.x,repos.y,repos.z,{1,0,0,0}},a.premierIndice,a.indices,0,1,2,{1}});
        }
        ennemi(c.cadre,nullptr); batir(c.cadre,nullptr); finir();
    }
};
std::unique_ptr<Planche> planche;
std::string chaine(const std::string& s) { return sm::Json(s).ecrire(); }
}

/// Un tampon aligné où la page verse un fichier : maison, rôdeur, mains, plan, récit.
PONT char* ch_place(int quoi,size_t n) { auto& f=fichiers[quoi]; std::free(f.d); f.d=static_cast<char*>(std::aligned_alloc(256,(n+255)/256*256)); f.n=n; return f.d; }
/// Lit tout. Rend une phrase si quelque chose ne va pas.
PONT const char* ch_ouvrir() { maison=std::make_unique<Maison>(); auto r=maison->ouvrir(); traque::Traque::recettesConnues(sm::Scene::recettes()); return rendre(r); }
/// Où lire une table, pour la carte graphique : octet dans la mémoire puis nombre d'éléments.
PONT const JPUInt* ch_table(int quoi) {
    static JPUInt r[2]; const auto& e=maison->e; auto de=[&](const void* p,uint64_t n){ r[0]=JPUInt(reinterpret_cast<uintptr_t>(p)); r[1]=JPUInt(n); };
    switch (quoi) {
        case 0: de(maison->table<char>(e.sommets),e.sommets.nombre); break; case 1: de(maison->table<char>(e.indices),e.indices.nombre); break;
        case 2: de(maison->table<char>(e.poses),e.poses.nombre); break; case 3: de(maison->table<char>(e.ombre),e.coteOmbre); break; case 4: de(maison->table<char>(e.relief),e.cotePluie); break;
        case 5: de(maison->rodeur.sommets,maison->rodeur.e.sommets.nombre); break; case 6: de(maison->rodeur.indices,maison->rodeur.e.indices.nombre); break;
        case 7: de(maison->tenus.sommets,maison->tenus.e.sommets.nombre); break; default: de(maison->tenus.indices,maison->tenus.e.indices.nombre);
    }
    return r;
}
/// Commence, ou reprend si `etat` n'est pas vide. Rend une phrase si c'est impossible ; la partie précédente reste alors en place.
PONT const char* ch_commencer(uint32_t graine,float intensite,const char* etat) {
    auto p=std::make_unique<traque::Traque>(); std::string raison;
    if (!p->charger(maison->sol,fichiers[Plan].texte(),fichiers[Recit].texte(),intensite,graine,raison)) return rendre(raison.empty()?"Le récit est illisible.":raison);
    if (*etat && !p->reprendre(etat)) return rendre("sauvegarde");
    partie=std::move(p); planche=std::make_unique<Planche>(); commandes={}; ordre={}; saisi=false; return rendre("");
}
PONT const char* ch_sauver() { return rendre(partie->sauver()); }
/// avant, cote, cap, site, tete ; b : court 1, accroupi 2, souffle 4, manivelle 8, agir 16, passer 32, tenir 64.
PONT void ch_avancer(const float* e,int b,double dt) {
    auto& k=commandes; k.avant=e[0]; k.cote=e[1]; k.cap=e[2]; k.site=e[3]; k.tete=e[4];
    k.court=b&1; k.accroupi=b&2; k.souffle=b&4; k.manivelle=b&8; k.agir=b&16; k.passer=b&32; k.tenir=b&64;
    const auto& avant=partie->vue(); const float angle=avant.manivelle; const bool enMain=avant.enMain;
    const auto demande=k.agir?geste(avant.viser):Action::Aucune;
    partie->avancer(k,dt);
    const auto& v=partie->vue(); ordre.tourne=v.enMain && v.manivelle!=angle; ordre.souffle=false; bool cle=false;
    for (const auto& a:partie->bruits()) { if (a.recette=="souffle-retenu") ordre.souffle=true; if (a.recette=="remontoir" && a.cle>0) cle=true; }
    const bool commence=demande==Action::Porte || (demande!=Action::Aucune && v.viser.empty());
    ordre.remonte=(commence && demande==Action::Remonter) || (ordre.remonte && cle);
    if (commence && demande!=Action::Remonter) ordre.action=demande;
    if (v.enMain && !enMain) ordre.action=Action::Prendre;
    if (partie->rodeur().allure==traque::Allure::Saisit) saisi=true;
    else if (saisi && v.noir<.99f) { saisi=false; ordre.action=Action::Reveil; }
    ordre.court=k.court && !k.accroupi && std::hypot(k.avant,k.cote)>.5f; ordre.accroupi=k.accroupi; ordre.lit=lecture();
}
/// oeil 3, cap, site, peur, noir, lampe, courant, enMain, fini, rodeur : visible, x, y, z, allure
PONT const float* ch_vue() {
    static float r[16]; const auto& v=partie->vue(); const auto& q=partie->rodeur();
    const float l[16]={v.oeil.x,v.oeil.y,v.oeil.z,v.cap,v.site,v.peur,v.noir,v.lampe,v.courant,float(v.enMain),float(v.fini),float(q.visible),q.p.x,q.p.y,q.p.z,float(q.allure)};
    std::copy(l,l+16,r); return r;
}
/// Ce qui se lit à l'écran.
PONT const char* ch_dire() {
    const auto& v=partie->vue(); std::string s="{\"viser\":"+chaine(v.viser)+",\"moment\":"+chaine(v.moment)+",\"piece\":"+chaine(v.piece)+",\"tient\":"+chaine(v.tient)+",\"etape\":"+chaine(partie->etape())+",\"textes\":[";
    bool un=true; for (const auto& t:partie->textes()) { if (!un) s+=','; un=false; s+="["+chaine(t.genre)+","+chaine(t.contenu)+"]"; }
    return rendre(s+"]}");
}
/// Les bruits de cette image, une ligne chacun, déjà ramenés à la porte par où ils arrivent. En pause, seuls ceux qui durent.
PONT const char* ch_bruits(int pause) {
    std::string s; char l[256]; const auto& v=partie->vue();
    for (const auto& b:partie->bruits()) {
        if (pause && b.cle<=0) continue;
        P3 p=partie->passage(b.p,v.oeil); const P3 a{p.x-v.oeil.x,p.y-v.oeil.y,p.z-v.oeil.z};
        const float d=std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z),n=partie->chemin(b.p,v.oeil); if (d>.05f && n>d && n<1e8f) { const float k=n/d; p={v.oeil.x+a.x*k,v.oeil.y+a.y*k,v.oeil.z+a.z*k}; }
        std::snprintf(l,sizeof l,"%s %s %.3f %.3f %.3f %.4f %.4f %d %u\n",b.recette.c_str(),b.matiere.empty()?"-":b.matiere.c_str(),p.x,p.y,p.z,b.force,partie->etouffe(b.p,v.oeil),b.cle,b.graine); s+=l;
    }
    return rendre(s);
}
/// Prépare l'image. Rend les adresses : cadre, passes, leur nombre, dessins, leur nombre, os du rôdeur, os des mains.
PONT const JPUInt* ch_peindre(float l,float h,double instant) {
    static JPUInt r[7]; planche->peindre(l,h,instant); ordre.action=Action::Aucune; auto& p=*planche; auto a=[](const void* q){return JPUInt(reinterpret_cast<uintptr_t>(q));};
    const JPUInt q[7]={a(&p.c),a(p.passes.data()),JPUInt(p.passes.size()),a(p.dessins.data()),JPUInt(p.dessins.size()),a(p.acteur.palette),a(p.doigts.palette)}; std::copy(q,q+7,r); return r;
}

// ---------------------------------------------------------------- le son, dans l'ouvrier
static std::unique_ptr<sm::Scene> sons;
static float gauche[4096],droite[4096];
PONT void ch_son() { sons=std::make_unique<sm::Scene>(); }
PONT void ch_volume(float v) { sons->volume(v); }
PONT void ch_taire() { sons->taire(); }
/// a : oeil 3, cap, site, peur, pièce : x, y, z, absorbe.
PONT void ch_ecouter(const float* a,const char* lignes,double dt,int pause) {
    std::vector<sm::Emission> e; char recette[64],matiere[64]; int n=0;
    while (*lignes) {
        sm::Emission m; if (std::sscanf(lignes,"%63s %63s %f %f %f %f %f %d %u\n%n",recette,matiere,m.p,m.p+1,m.p+2,&m.force,&m.etouffe,&m.cle,&m.graine,&n)<9) break;
        m.recette=recette; if (std::strcmp(matiere,"-")) m.matiere=matiere; e.push_back(std::move(m)); lignes+=n;
    }
    sm::Auditeur o; std::copy(a,a+3,o.p); o.cap=a[3]; o.site=a[4]; o.peur=a[5]; o.piece.x=a[6]; o.piece.y=a[7]; o.piece.z=a[8]; o.piece.absorbe=a[9]; sons->suivre(o,e,dt,pause);
}
PONT float* ch_rendre(int n) { sons->rendre(gauche,droite,n); return gauche; }
PONT float* ch_droite() { return droite; }
