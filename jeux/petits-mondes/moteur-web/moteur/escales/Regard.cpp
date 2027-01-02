#include "Regle.hpp"

namespace escales {
namespace {
// Une partie de cache-cache au bord du bois. Aubier entend celui qui bouge et
// tourne la tête vers lui. Le joueur suit ce regard et clique sur la cachette.
class Regard final : public Regle {
    struct Bete { int repos=-1, bond=-1; P3 place{}; float cap=0, saut=0, allure=1; };
    struct Cache { int bete, point; P3 terre, sortie; float cap; string conseil; std::vector<P3> detour; };
    struct Matin { string nom; std::vector<Cache> caches; std::vector<int> leurres; float record=0; };
    struct Course { std::vector<P3> pas; float temps=-1, duree=0, haut=0; bool retour=true; };
    enum Etat { Repos, Fuite, Guet } etat=Repos;
    std::vector<Bete> betes;
    std::vector<Matin> matins;
    std::vector<Course> courses;        // trajet en cours de chaque animal
    std::vector<float> salut;           // temps depuis son dernier petit bond sur place
    std::vector<bool> present;          // assis près d'Aubier
    int tete=-1, corps=-1;
    float neutre=0, aDroite=0, aGauche=0;
    float cap=0, penche=0, capVite=0, pencheVite=0;
    Promenade::Orbite cadre{}, reunion{};
    int numero=0, rang=0, erreurs=0, parties=0;
    float chrono=0, regarde=0;
    bool nouveau=false, lance=false;
    static constexpr float FUITE=2.1f, PERIODE=3.1f;

    const Matin& matin() const { return matins[numero]; }
    const Cache& cache() const { return matin().caches[rang]; }
    static float angle(const Json& x) { return float(x.n)*pi/180; }
    static string duree(float s) { const int n=int(std::lround(s*10));return std::to_string(n/10)+","+std::to_string(n%10)+" s"; }
    Promenade::Orbite vue(const Json& c) const {
        champs(c,{"centre","angle","hauteur","recul"});
        Promenade::Orbite o{position(c["centre"]),angle(c["angle"]),angle(c["hauteur"]),float(c["recul"].n)};
        exiger(o.distance>1 && o.distance<40,"Vue incorrecte.");
        return o;
    }
    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"tete","corps","neutre","droite","gauche","cadre","reunion","betes","matins"});
        auto piece=[&](const Json& x) {
            const int i=cible(x.t);
            exiger(cibles[i].mobile && cibles[i].pose>=0 && m.parPose[cibles[i].pose],"Animal fixe ou absent.");
            return i;
        };
        tete=piece(j["tete"]);corps=cible(j["corps"].t);
        neutre=angle(j["neutre"]);aDroite=angle(j["droite"]);aGauche=angle(j["gauche"]);
        exiger(aDroite<neutre && neutre<aGauche && aGauche-aDroite<2*pi,"Mouvement de tête incorrect.");
        cadre=vue(j["cadre"]);reunion=vue(j["reunion"]);
        std::vector<string> noms;
        for (auto& x:j["betes"].l) {
            champs(x,{"cle","repos","bond","place","cap","saut","allure"});
            Bete b;
            b.repos=piece(x["repos"]);b.bond=x["bond"].genre==Json::Rien?b.repos:piece(x["bond"]);
            b.place=position(x["place"]);b.cap=angle(x["cap"]);b.saut=float(x["saut"].n);b.allure=float(x["allure"].n);
            exiger(b.saut>=0 && b.saut<2 && b.allure>.3f && b.allure<9,"Allure incorrecte.");
            noms.push_back(x["cle"].t);betes.push_back(b);
        }
        exiger(betes.size()>=2 && betes.size()<=8 && !j["matins"].l.empty() && j["matins"].l.size()<=6,"Partie incomplète.");
        for (auto& x:j["matins"].l) {
            champs(x,{"nom","caches","leurres"});
            Matin q;
            q.nom=x["nom"].t;
            exiger(!q.nom.empty() && q.nom.size()<=50 && x["caches"].l.size()==betes.size(),"Une cachette par animal.");
            std::vector<bool> vus(betes.size());
            for (auto& y:x["caches"].l) {
                champs(y,{"bete","point","terre","sortie","cap","conseil","detour"});
                const auto i=std::find(noms.begin(),noms.end(),y["bete"].t);
                exiger(i!=noms.end() && !vus[size_t(i-noms.begin())],"Animal inconnu ou caché deux fois.");
                Cache c{int(i-noms.begin()),cible(y["point"].t),position(y["terre"]),position(y["sortie"]),angle(y["cap"]),y["conseil"].t,{}};
                vus[size_t(c.bete)]=true;
                exiger(!c.conseil.empty() && c.conseil.size()<=150,"Conseil absent.");
                for (auto& d:y["detour"].l) c.detour.push_back(position(d));
                q.caches.push_back(c);
            }
            for (auto& y:x["leurres"].l) q.leurres.push_back(cible(y.t));
            matins.push_back(q);
        }
        courses.resize(betes.size());
        salut.assign(betes.size(),9);
        present.assign(betes.size(),true);
        cap=neutre;
    }
    // Une suite de bonds posés sur le sol réel. Un oiseau garde sa hauteur.
    void partir(int b,std::vector<P3> route,const Promenade& p,float vif=1) {
        const Bete& q=betes[b];
        Course c;
        c.haut=q.saut;
        float longueur=0;
        for (size_t i=1;i<route.size();++i) longueur+=norme(route[i]-route[i-1]);
        c.pas.push_back(route.front());
        const float foulee=q.saut>.5f?longueur+1:std::max(.2f,q.saut*3.1f);
        for (size_t i=1;i<route.size();++i) {
            const P3 a=route[i-1],d=route[i]-a;
            // Pour monter sur un dos ou quitter une branche, un seul grand saut.
            const int n=std::abs(d.z)>.6f?1:std::max(1,int(std::ceil(norme(d)/foulee)));
            for (int k=1;k<=n;++k) {
                P3 u=a+d*(float(k)/n);
                if (q.saut<=.5f && (k<n || i+1<route.size())) {
                    // Entre deux hauteurs, le bond monte ou descend d'un trait.
                    const float sol=p.sol.douce(u.x,u.y);
                    if (std::isfinite(sol)) u.z=std::max(u.z,std::min(sol,u.z+.35f));
                }
                c.pas.push_back(u);
            }
        }
        c.temps=0;c.duree=std::max(.45f,longueur/(q.allure*vif));
        courses[b]=c;
    }
    static float norme(P3 a) { return std::sqrt(produit(a,a)); }
    void commencer(Promenade& p) {
        // Chacun file se cacher. Le joueur ne voit partir personne vers sa vraie cachette.
        const Matin& avant=matins[(numero+int(matins.size())-1)%int(matins.size())];
        for (const auto& c:avant.caches) {
            std::vector<P3> route{betes[c.bete].place};
            for (size_t i=c.detour.size();i>0;--i) route.push_back(c.detour[i-1]);
            route.push_back(c.sortie);route.push_back(c.terre);
            partir(c.bete,route,p,1.35f);
            // Le plus lointain presse le pas : tous sont cachés quand la recherche commence.
            auto& course=courses[c.bete];
            course.retour=false;course.duree=std::min(course.duree,FUITE-.15f);
            present[c.bete]=false;
        }
        bruit("part",centre(corps));
        etat=Fuite;rang=0;erreurs=0;chrono=0;lance=false;
        changer();cadrer(p,cadre);
    }
    void cadrer(Promenade& p,Promenade::Orbite o) const {
        o.azimut=p.orbite.azimut+std::remainder(o.azimut-p.orbite.azimut,2*pi);
        p.but=o;
    }
    bool admis(int i,const Promenade& p) const override {
        if (p.pied) return false;
        if (etat==Repos) return i==corps || i==tete;
        if (etat==Fuite) return false;
        for (int k=rang;k<int(matin().caches.size());++k) if (matin().caches[k].point==i) return true;
        return std::find(matin().leurres.begin(),matin().leurres.end(),i)!=matin().leurres.end();
    }
    bool touche(int i,Promenade& p) override {
        if (i<0 || p.pied || p.part>.02f) return false;
        if (etat==Repos) {
            if (depuis<.8f && parties) return true;
            if (parties) numero=(numero+1)%int(matins.size());
            commencer(p);
            return true;
        }
        if (etat!=Guet) return false;
        if (i!=cache().point) {
            ++erreurs;
            commentaire("Personne ici. Regarde où Aubier pointe son nez.",1.9f,i,false);
            bruit("tombe",centre(i));
            return true;
        }
        const Cache& c=cache();
        std::vector<P3> route{c.sortie};
        route.insert(route.end(),c.detour.begin(),c.detour.end());
        route.push_back(betes[c.bete].place);
        partir(c.bete,route,p);
        bruit("juste",c.sortie);
        if (++rang==int(matin().caches.size())) {
            nouveau=matins[numero].record<=0 || chrono+5*erreurs<matins[numero].record;
            if (nouveau) matins[numero].record=chrono+5*erreurs;
            --rang;++parties;
            etat=Repos;changer();
            cadrer(p,reunion);
        } else { changer();regarde=0; }
        commentaire("Trouvé !",1.1f,i,true);
        return true;
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        for (size_t b=0;b<betes.size();++b) {
            salut[b]+=dt;
            auto& c=courses[b];
            if (c.temps<0) continue;
            c.temps+=dt;
            if (c.temps<c.duree) continue;
            c.temps=-1;
            if (c.retour) { present[b]=true;salut[b]=0;bruit("rejoint",betes[b].place); }
        }
        const bool tous=std::all_of(present.begin(),present.end(),[](bool v){return v;});
        if (etat==Repos && parties && tous && !lance) { lance=true;bruit("termine",centre(corps)); }
        if (etat==Fuite && depuis>FUITE) { etat=Guet;changer();regarde=0;bruit("appelle",cache().sortie); }
        if (etat==Guet && !p.pied) {
            const float avant=regarde;
            chrono+=dt;regarde+=dt;
            if (std::floor((avant-.9f)/PERIODE)<std::floor((regarde-.9f)/PERIODE)) bruit("appelle",cache().sortie);
        }
        // La tête suit ce qu'il entend avec un peu d'élan, puis se pose.
        float vise=neutre,bas=0;
        if (etat==Guet) {
            const P3 d=cache().sortie-centre(tete);
            vise=std::atan2(d.y,d.x);
            // Derrière lui, il tourne la tête du côté le plus proche.
            if (vise<aDroite || vise>aGauche) {
                const float g=std::abs(std::remainder(vise-aGauche,2*pi)),r=std::abs(std::remainder(vise-aDroite,2*pi));
                vise=g<r?aGauche:aDroite;
            }
            bas=std::clamp(-std::atan2(d.z,std::hypot(d.x,d.y)),-.45f,.42f);
        } else if (etat==Repos && parties) { vise=neutre+.05f*std::sin(temps*.7f);bas=.34f; }
        else if (etat==Repos) vise=neutre+.06f*std::sin(temps*.6f);
        auto ressort=[dt](float& x,float& v,float but) {
            const float k=30,c=8.4f;
            v+=((but-x)*k-v*c)*dt;x+=v*dt;
        };
        ressort(cap,capVite,vise);ressort(penche,pencheVite,bas);
    }
    // Le nez sort un instant, de plus en plus haut si le joueur cherche encore.
    float sorti() const {
        if (regarde<.9f) return 0;
        const float u=std::fmod(regarde-.9f,PERIODE);
        const float pris=std::min(.82f,.5f+.03f*regarde);
        return pris*doux(u/.28f)*(1-doux((u-1.15f)/.35f));
    }
    void poser(JPAnimationMonde& j,int i,P3 ou,float vers,float nez=0) const {
        const auto& b=j.poses[cibles[i].pose].base;
        deplacer(j,i,ou-P3{b.x,b.y,b.z},vers,0,nez);
    }
    void animer(Barque&,JPAnimationMonde& j,double t) override {
        j.avancer(t);
        const float a=cap-neutre;
        deplacer(j,tete,{0,0,.006f*std::sin(temps*1.7f)},a,.407f*penche,.914f*penche);
        for (size_t b=0;b<betes.size();++b) {
            const Bete& q=betes[b];
            const Course& c=courses[b];
            if (c.temps>=0) {
                const float s=std::min(.9999f,c.temps/c.duree)*(c.pas.size()-1);
                const size_t k=size_t(s);
                const float u=s-k;
                const P3 d=c.pas[k+1]-c.pas[k];
                P3 ou=c.pas[k]+d*u;
                const float loin=norme(d);
                const float h=c.haut>.5f?.16f*loin:std::min(c.haut,.5f*loin);
                ou.z+=4*h*u*(1-u);
                const float pente=std::atan2(d.z+4*h*(1-2*u),std::max(.15f,std::hypot(d.x,d.y)));
                const float ailes=c.haut>.5f?.10f*std::sin(temps*21):0;
                poser(j,q.bond,ou+P3{0,0,.3f*ailes},std::atan2(d.y,d.x),std::clamp(-pente*.7f,-.7f,.7f)+ailes);
            } else if (present[b]) {
                const float s=salut[b],u=std::fmod(s,.42f)/.42f;
                // À l'arrivée il rebondit une fois. À la fin, tous sautent de joie à leur tour.
                const float fete=etat==Repos && parties && lance?depuis-.9f-.16f*float(b):-1;
                const float f=fete>0 && fete<.84f?std::fmod(fete,.42f)/.42f:-1;
                const float h=(s<.42f?.10f*4*u*(1-u):0)+(f>=0?.13f*4*f*(1-f):0);
                const float vivant=.045f*std::sin(temps*(1.1f+.17f*b)+2.1f*b);
                poser(j,q.repos,q.place+P3{0,0,h*(q.saut>.1f?1:.4f)},q.cap+vivant,.4f*vivant);
            } else if (etat==Guet && cache().bete==int(b)) {
                const float s=sorti();
                if (s>.01f) poser(j,q.repos,entre(cache().terre,cache().sortie,s),cache().cap+.05f*std::sin(temps*7));
            }
        }
    }
    void decrire(Phase& e,const Promenade& p) const override {
        e.titre="Le regard d’Aubier";
        // Les cachettes du premier plan restent libres sous la consigne.
        e.enHaut=true;
        if (p.pied) { e.phrase="Aubier t’attend. Remonte pour jouer à cache-cache.";return; }
        const int n=int(betes.size());
        const string matinee=matin().nom+"   ·   "+std::to_string(etat==Repos?n:rang)+" / "+std::to_string(n);
        if (etat==Repos && !parties) {
            e.phrase="Clique sur le grand cerf pour jouer à cache-cache avec ses amis.";
            e.marquer(centre(corps),Survol,1.5f+.15f*std::sin(temps*3));
            return;
        }
        if (etat==Fuite) { e.titre=matinee;e.phrase="Ils filent se cacher ! Aubier, lui, entend tout.";return; }
        if (etat==Repos) {
            e.titre=(nouveau && parties>int(matins.size())?"Nouveau record !   ":"Tous retrouvés   ")+duree(chrono+5*erreurs)+
                (erreurs?"   ·   "+std::to_string(erreurs)+(erreurs>1?" erreurs":" erreur"):"   ·   Sans une erreur");
            e.phrase=depuis<2.4f?"Toute la bande est là. Aubier les salue.":
                numero+1<int(matins.size())?"Clique sur Aubier pour une autre matinée de cache-cache.":
                "Clique sur Aubier pour rejouer, plus vite cette fois.";
            return;
        }
        e.titre=matinee+"   ·   "+duree(chrono+5*erreurs);
        if (depuis<7) e.phrase=rang?"Aubier a entendu quelqu’un d’autre. Suis son regard.":"Aubier dresse la tête. Suis son regard et clique sur la cachette.";
        else e.phrase=cache().conseil;
        if (depuis>14) e.marquer(centre(cache().point),Piste,1.1f);
    }
public:
    Regard()=default;
};
}
std::unique_ptr<Regle> regard() { return std::make_unique<Regard>(); }
}
