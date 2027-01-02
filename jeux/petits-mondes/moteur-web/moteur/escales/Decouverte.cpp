#include "Regle.hpp"
#include "../PoseMobile.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

namespace escales {
namespace {
struct Projection {
    Promenade::Vue vue;
    float allonge;
    bool projet(P3 point, float& x, float& y, float& k) const {
        const P3 d=point-vue.oeil;
        const float profondeur=produit(d,vue.devant);
        if (!(profondeur>.02f && allonge>.01f)) return false;
        k=.5f/(std::tan(vue.champ*.5f)*profondeur);
        x=.5f+produit(d,vue.droite)*k/allonge;
        y=.5f-produit(d,vue.haut)*k;
        return std::isfinite(x) && std::isfinite(y);
    }
};
bool identifiant(const string& s) {
    return !s.empty() && s.size()<80 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_/")==string::npos;
}
}

void champs(const Json& j,std::initializer_list<std::string_view> mots) {
    exiger(j.genre==Json::Objet,"Objet attendu.");
    std::set<string> vus;
    for (const auto& [nom,valeur] : j.o) {
        exiger(std::find(mots.begin(),mots.end(),nom)!=mots.end() && vus.insert(nom).second,
               "Champ inconnu ou répété dans la découverte.");
    }
}
P3 position(const Json& j) {
    exiger(j.genre==Json::Liste && j.l.size()==3 &&
        std::all_of(j.l.begin(),j.l.end(),[](const auto& v){return v.genre==Json::Nombre && std::abs(v.n)<=1000;}),
        "Point hors de la maquette.");
    return {float(j.l[0].n),float(j.l[1].n),float(j.l[2].n)};
}
int Regle::cible(const string& nom) const {
    for (size_t i=0;i<cibles.size();++i) if (cibles[i].nom==nom) return int(i);
    throw std::invalid_argument("Point de découverte absent.");
}
void Regle::monter(const Json& j,const JPMonde& m,const char* o,std::vector<JPBloc>& blocs,
                    JPAnimationMonde& jeu,const Barque& barque) {
    auto& points=j["points"];
    exiger(points.genre==Json::Objet && !points.o.empty() && points.o.size()<=64,"Liste de points incorrecte.");
    std::set<string> noms;
    std::set<int> poses;
    for (const auto& [nom,f] : points.o) {
        champs(f,{"objet","centre","rayon","face","mobile","exact","rang"});
        exiger(identifiant(nom) && noms.insert(nom).second,"Nom de point invalide.");
        Cible c;
        c.nom=nom; c.actuel=c.centre=position(f["centre"]);
        exiger(f["rayon"].genre==Json::Nombre && f["rayon"].n>0 && f["rayon"].n<100,"Rayon de prise incorrect.");
        c.rayon=float(f["rayon"].n);
        if (f["face"].genre!=Json::Rien) {
            exiger(f["face"].n==1 || f["face"].n==-1,"Face inconnue.");
            c.face=int(f["face"].n);
        }
        for (auto cle:{"mobile","exact"}) exiger(f[cle].genre==Json::Rien || f[cle].genre==Json::Vrai,"Valeur logique attendue.");
        c.mobile=f["mobile"].b;
        c.exacte=f["exact"].b;
        if (f["objet"].genre!=Json::Rien) {
            auto& cle=f["objet"].t;
            exiger(identifiant(cle),"Nom de forme incorrect.");
            const auto* objets=reinterpret_cast<const JPObjet*>(o+m.objets.octet);
            for (JPUInt i=0;i<m.objets.nombre;++i) {
                const auto& g=objets[i];
                if (cle!=string(g.cle,strnlen(g.cle,sizeof g.cle))) continue;
                auto& n=f["rang"];
                exiger((g.poses==1 && n.genre==Json::Rien) || (n.genre==Json::Nombre && n.n>=0 &&
                    n.n<g.poses && std::floor(n.n)==n.n),"Préciser quelle pose utiliser.");
                exiger(uint64_t(g.premierePose)+g.poses<=jeu.poses.size(),"Pose hors du décor.");
                c.pose=int(g.premierePose+JPUInt(n.n));
                break;
            }
            exiger(c.pose>=0,"Forme absente de la maquette : "+cle);
            if (c.mobile) {
                exiger(poses.insert(c.pose).second,"Deux commandes pour une seule forme.");
                if (!jeu.parPose[c.pose])
                    exiger(poseMonde::detacher(m,o,c.pose,blocs,jeu),"Impossible de séparer cette forme.");
            }
        } else exiger(!c.exacte && !c.mobile && f["rang"].genre==Json::Rien,"Il manque une forme.");
        surfaces|=c.exacte;
        cibles.push_back(c);
    }
    if (surfaces) exiger(pointage.ouvrir(m,o,blocs,jeu),"Impossible de viser le décor.");
    lire(j["partie"],jeu,barque);
}
void Regle::avancer(Promenade& p,const Barque& barque,double dt) {
    if (!std::isfinite(dt) || dt<=0) return;
    const auto t=float(std::min(dt,.1));
    temps+=t; depuis+=t; inactif+=t; retour=std::max(0.f,retour-t);
    suivre(p,barque,t);
}
int Regle::pointer(const Promenade& p,const JPAnimationMonde& jeu,float x,float y,float allonge,bool precis) const {
    if (!selection() || (p.pied ? p.part<.98f : p.part>.02f)) return -1;
    const Projection q{p.vue(),allonge};
    if (p.pied) x=y=.5f;
    const P3 direction=Promenade::rayon(q.vue,x,y,allonge);
    int index=-1;
    float meilleur=1.01f;
    for (int i=0;i<int(cibles.size());++i) {
        const Cible& c=cibles[i];
        if (!admis(i,p) || !devant(c,q.vue)) continue;
        float u,v,k;
        const auto ou=centre(i);
        if (!q.projet(ou,u,v,k)) continue;
        // La tolérance minimale est mesurée en hauteur d’écran. Le vrai maillage
        // reste cliquable, jusqu’au bout d’une aile ou de la queue du chat.
        const float d=std::hypot((x-u)*allonge,y-v);
        float ecart=d/std::max(p.pied?.046f:.032f,k*c.rayon);
        if (precis && c.exacte) {
            const std::vector<JPPoseGuidee> formes{{JPUInt(c.pose),{}}};
            if (pointage.distance(jeu,formes,q.vue.oeil,direction)>0) return i;
            if (ecart>1 || pointage.masque(jeu,formes,q.vue.oeil,ou)) continue;
        }
        if (ecart<meilleur) { index=i; meilleur=ecart; }
    }
    return index;
}
Tableau Regle::tableau(const Promenade& p,const JPAnimationMonde& jeu,float allonge) const {
    const Projection q{p.vue(),allonge};
    Phase e;
    decrire(e,p);
    if (retour>0) {
        if (!remarque.empty()) e.phrase=remarque;
        if (dernier>=0) e.marquer(centre(dernier),bon?Juste:Erreur,.93f);
    }
    if (p.pied && p.part>.98f) {
        const int i=pointer(p,jeu,.5f,.5f,allonge,false);
        if (i>=0 && e.points.empty()) e.marquer(centre(i),Survol,.65f);
    }
    Tableau r{e.titre,e.phrase,{}};
    r.enHaut=e.enHaut && !p.pied;
    auto premiereLigne=[&](float x,float y) {
        return !p.pied && y>.765f && y<1.035f && x>.095f && x<.905f;
    };
    if (e.preserver>=0) {
        float x,y,k;
        if (q.projet(centre(e.preserver),x,y,k)) r.enHaut=premiereLigne(x,y);
    }
    bool precedent=false;
    for (const auto& a:e.points) {
        float x,y,k;
        if (!q.projet(a.ou,x,y,k) || x<0 || x>1 || y<0 || y>1) { precedent=false;continue; }
        if (a.aspect==Arrivee || a.aspect==Piste || a.aspect==Viseur || a.aspect==Cadre) r.enHaut|=premiereLigne(x,y);
        // Un repère immobile ne doit pas obliger les deux interfaces à se redessiner.
        auto pas=[](float v){return std::round(v*1600.f)/1600.f;};
        r.reperes.push_back({pas(x),pas(y),std::round(a.taille*24)/24,int(a.aspect),precedent && a.relie});
        precedent=true;
    }
    return r;
}
void Regle::situer(const JPAnimationMonde& j) {
    for (auto& c:cibles) {
        if (c.pose<0 || !j.parPose[c.pose]) continue;
        const auto v=jpTransporter(j.poses[c.pose],j.mobiles[j.parPose[c.pose]-1],
                                    JPVec4{c.centre.x,c.centre.y,c.centre.z,1});
        c.actuel={v.x,v.y,v.z};
    }
}
JPMobile Regle::geste(const JPAnimationMonde& j,int i,P3 d,float cap,float tangage,float roulis) const {
    using namespace jpMouvement;
    const auto& a=j.poses[cibles[i].pose];
    const auto t=rotation(JPVec4{1,0,0,0},JPVec4{},tangage),r=rotation(JPVec4{0,1,0,0},JPVec4{},roulis);
    auto delta=suite(rotation(JPVec4{0,0,1,0},JPVec4{},cap),suite(t,r));
    delta.x.w=(a.c*d.x+a.s*d.y)/a.base.w;
    delta.y.w=(a.c*d.y-a.s*d.x)/a.base.w;
    delta.z.w=d.z/a.base.w;
    return {identite(),delta,{}};
}
void Regle::deplacer(JPAnimationMonde& j,int i,P3 d,float cap,float tangage,float roulis) const {
    const int k=cibles[i].pose;
    if (k<0 || !j.parPose[k]) return;
    auto& m=j.mobiles[j.parPose[k]-1];
    m.apres=jpMouvement::suite(geste(j,i,d,cap,tangage,roulis).apres,m.apres);
}
void Regle::rejouer(JPAnimationMonde& j,int i,double secondes) const {
    const int k=cibles[i].pose;
    if (k<0 || !j.parPose[k]) return;
    const auto rang=j.parPose[k]-1;
    const auto& a=j.animations[rang];
    if (a.nombre) j.mobiles[rang]=jpInstant(j.mouvements.data()+a.premier,a.nombre,j.points.data(),secondes,j.poses[k].base.w);
}

namespace {
bool chiffre(char c) { return c>='0' && c<='9'; }
string traduit(const string& mot,const std::map<string,string>& mots,std::set<string>* absents) {
    string cle;
    std::vector<string> nombres;
    for (size_t i=0;i<mot.size();) {
        if (!chiffre(mot[i])) { cle+=mot[i++];continue; }
        size_t j=i;
        while (j<mot.size() && chiffre(mot[j])) ++j;
        nombres.push_back(mot.substr(i,j-i));
        cle+='#';i=j;
    }
    // Un compteur ou un point médian se lit dans toutes les langues.
    if (cle.find_first_not_of("# /·")==string::npos) return mot;
    const auto i=mots.find(cle);
    if (i==mots.end()) { if (absents) absents->insert(cle);return mot; }
    string r;
    size_t n=0;
    for (char c:i->second) if (c=='#') r+=nombres[n++]; else r+=c;
    return r;
}
std::map<string,string> lireMots(const std::filesystem::path& chemin) {
    std::error_code ec;
    if (!std::filesystem::exists(chemin,ec)) return {};
    exiger(std::filesystem::file_size(chemin,ec)<=65536 && !ec,"Textes anglais trop longs.");
    std::ifstream flux(chemin,std::ios::binary);
    Json j;
    exiger(flux && Json::lire({std::istreambuf_iterator<char>(flux),{}},j) && j.genre==Json::Objet,
           "Textes anglais illisibles.");
    std::map<string,string> mots;
    for (const auto& [de,vers]:j.o)
        exiger(vers.genre==Json::Texte && !vers.t.empty() && mots.emplace(de,vers.t).second &&
               std::count(de.begin(),de.end(),'#')==std::count(vers.t.begin(),vers.t.end(),'#'),
               "Texte anglais incorrect : "+de);
    return mots;
}
}

Decouverte::Decouverte()=default;
Decouverte::~Decouverte()=default;
std::string Decouverte::ouvrir(const char* fichier,const JPMonde& m,const char* o,std::vector<JPBloc>& blocs,
                               JPAnimationMonde& jeu,const Barque& barque) {
    regle.reset();
    anglais.clear();
    const auto chemin=std::filesystem::path(fichier).parent_path()/"decouverte.json";
    std::error_code ec;
    if (!std::filesystem::exists(chemin,ec)) return ec?"Découverte inaccessible.":"";
    try {
        exiger(std::filesystem::file_size(chemin,ec)<=65536 && !ec,"Découverte trop longue.");
        std::ifstream flux(chemin,std::ios::binary);
        Json j;
        exiger(flux && Json::lire({std::istreambuf_iterator<char>(flux),{}},j),"Découverte illisible.");
        champs(j,{"version","genre","points","partie"});
        exiger(j["version"].n==1,"Version de découverte inconnue.");
        const auto& genre=j["genre"].t;
        if (genre=="constellations") regle=constellations();
        else if (genre=="courrier") regle=courrier();
        else if (genre=="traversee") regle=traversee();
        else if (genre=="album") regle=album();
        else if (genre=="conduite") regle=conduite();
        else if (genre=="veille") regle=veille();
        else if (genre=="reparation") regle=reparation();
        else if (genre=="gue") regle=gue();
        else if (genre=="carillon") regle=carillon();
        else if (genre=="regard") regle=regard();
        else return "Découverte inconnue.";
        regle->monter(j,m,o,blocs,jeu,barque);
        anglais=lireMots(chemin.parent_path()/"anglais.json");
        return {};
    } catch (const std::invalid_argument& erreur) { regle.reset();return erreur.what(); }
}
void Decouverte::avancer(Promenade& p,const Barque& b,double dt) { if (regle) regle->avancer(p,b,dt); }
void Decouverte::animer(Barque& b,JPAnimationMonde& j,double t) {
    if (regle && !b.disponible()) regle->animer(b,j,t);
    else b.placer(j,t);
}
std::vector<Bruit> Decouverte::entendre() { return regle ? regle->entendre() : std::vector<Bruit>{}; }
double Decouverte::horloge(double t) const { return regle ? regle->horloge(t) : t; }
std::vector<int> Decouverte::souvenirs() const {
    const auto* s=regle?regle->souvenirs():nullptr;
    return s?*s:std::vector<int>{};
}
void Decouverte::rappeler(size_t i,int n) {
    auto* s=regle?regle->souvenirs():nullptr;
    if (s && i<s->size() && n>0 && n<=regle->plafond()) (*s)[i]=n;
}
float Decouverte::roulement() const { return regle ? regle->roulement() : 1; }
void Decouverte::placer(JPAnimationMonde& j) const {
    if (!regle) return;
    regle->placer(j);
    regle->situer(j);
}
bool Decouverte::agir(Promenade& p,const JPAnimationMonde& j,Barque& b,float x,float y,float a) {
    if (!regle || b.prise()) return false;
    return regle->guider(p,b,x,y,a) || regle->agir(p,regle->pointer(p,j,x,y,a,true));
}
bool Decouverte::survol(const Promenade& p,const JPAnimationMonde& j,float x,float y,float a) const {
    if (!regle) return false;
    if (regle->pointer(p,j,x,y,a,false)>=0) return true;
    if (!p.pied && p.part==0 && !regle->ciblesDirectes()) {
        // La bouée passe parfois devant la voile. Elle reste cliquable tandis
        // qu’un glissé au même endroit garde la prise physique du gréement.
        for (const auto& k:regle->tableau(p,j,a).reperes)
            if (k.aspect==Arrivee && std::hypot((x-k.x)*a,(y-k.y)*1.45f)<.048f) return true;
    }
    return false;
}
Tableau Decouverte::tableau(const Promenade& p,const JPAnimationMonde& j,float a) const {
    return regle ? regle->tableau(p,j,a) : Tableau{};
}
void Decouverte::traduire(Tableau& t,std::set<string>* absents) const {
    if (anglais.empty() && !absents) return;
    for (string* ligne:{&t.titre,&t.phrase}) {
        string r;
        for (size_t debut=0;;) {
            const auto fin=ligne->find("   ",debut);
            r+=traduit(ligne->substr(debut,fin-debut),anglais,absents);
            if (fin==string::npos) break;
            r+="   ";debut=fin+3;
        }
        *ligne=std::move(r);
    }
}
}
