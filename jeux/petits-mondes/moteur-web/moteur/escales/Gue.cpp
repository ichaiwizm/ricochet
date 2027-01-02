#include "Regle.hpp"
#include <array>

namespace escales {
namespace {
// Une chatte traverse la rue de plaque en plaque. Le taxi, les roues, l'eau
// et le chaton lisent tous la même distance parcourue et les mêmes sauts.
class Gue final : public Regle {
    struct Plaque { int cle; float voie; int groupe; };  // voie nulle : à l'abri
    struct Bete {
        std::array<int,5> corps;                          // corps, tête, queue, avant, arrière
        P3 ou{}, de{}, vers{};
        int place=-1, abri=-1;                            // −1 cinéma, −2 café, sinon rang de plaque
        float saut=1, duree=.4f, haut=.45f, cap=0, mouille=0, cabre=0;
        bool pose() const { return saut>=1; }
    };
    enum Etat { Invitation, Sardines, Retour, Deux, Fin } etat=Invitation;
    static constexpr int CINEMA=-1, CAFE=-2;
    std::vector<Plaque> plaques;
    std::vector<int> sardines, gerbes, attente;
    std::array<int,4> roues{};
    std::array<bool,3> prises{};
    Bete chat, petit;
    int taxi=-1, sauts=0, bains=0, tour=0, attendu=-100, depuisPlace=CINEMA, record=0;
    P3 cinema{}, cafe{}, coin{};
    float voie=1.85f, nord=27, sud=-9, portee=2.75f;
    float route=0, allure=0, chrono=0, suite=-1;
    std::array<float,4> vitesses{};
    bool roule=false, marche=false, meilleur=false;
    static constexpr float DEVANT=3.3f, DERRIERE=-2.5f;

    static string dixieme(int n) { return std::to_string(n/10)+","+std::to_string(n%10)+" s"; }
    static float loin(P3 a,P3 b) { return std::hypot(a.x-b.x,a.y-b.y); }
    P3 place(int i) const {
        if (i==CINEMA) return cinema;
        if (i==CAFE) return cafe;
        return cibles[plaques[i].cle].centre+P3{0,0,.06f-noyee(i)*.3f};
    }
    bool abrite(int i) const { return i<0 || !plaques[i].voie; }
    // Troisième trajet : les plaques des voies plongent à tour de rôle, après un frisson.
    float cycle(int i) const { return std::fmod(chrono+3.1f*plaques[i].groupe,6.2f); }
    bool plonge(int i) const { return etat==Deux && i>=0 && plaques[i].groupe>0; }
    float noyee(int i) const {
        if (!plonge(i)) return 0;
        const float t=cycle(i);
        return doux((t-4.3f)/.25f)*(1-doux((t-5.9f)/.3f));
    }
    bool frissonne(int i) const { return plonge(i) && cycle(i)>3.3f && cycle(i)<4.35f; }

    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"taxi","roues","gerbes","chat","chaton","attente","sardines","plaques","cinema","cafe","coin",
                  "portee","voie","vitesses"});
        auto liste=[&](const char* cle,size_t n) {
            exiger(j[cle].genre==Json::Liste && j[cle].l.size()==n,string("Nombre de pièces incorrect : ")+cle);
            std::vector<int> r;
            for (const auto& c:j[cle].l) {
                r.push_back(cible(c.t));
                exiger(cibles[r.back()].pose>=0 && m.parPose[cibles[r.back()].pose],"Pièce fixe dans la traversée.");
            }
            return r;
        };
        taxi=cible(j["taxi"].t);
        exiger(cibles[taxi].pose>=0 && m.parPose[cibles[taxi].pose],"Le taxi doit rouler.");
        const auto r=liste("roues",4),c=liste("chat",5),p=liste("chaton",5);
        std::copy(r.begin(),r.end(),roues.begin());
        std::copy(c.begin(),c.end(),chat.corps.begin());
        std::copy(p.begin(),p.end(),petit.corps.begin());
        gerbes=liste("gerbes",2); attente=liste("attente",2); sardines=liste("sardines",3);
        cinema=position(j["cinema"]); cafe=position(j["cafe"]); coin=position(j["coin"]);
        portee=float(j["portee"].n);
        exiger(portee>1 && portee<5,"Portée de saut incorrecte.");
        const auto& v=j["voie"];
        champs(v,{"ecart","nord","sud"});
        voie=float(v["ecart"].n); nord=float(v["nord"].n); sud=float(v["sud"].n);
        exiger(voie>1 && voie<3 && nord-sud>20 && nord-sud<80,"Voie incorrecte.");
        exiger(j["vitesses"].l.size()==4,"Quatre allures attendues.");
        for (int i=0;i<4;++i) {
            vitesses[i]=float(j["vitesses"].l[i].n);
            exiger(vitesses[i]>=3 && vitesses[i]<=16,"Allure incorrecte.");
        }
        exiger(j["plaques"].l.size()>=6 && j["plaques"].l.size()<=24,"Gué incomplet.");
        for (const auto& f:j["plaques"].l) {
            champs(f,{"point","voie","groupe"});
            const double a=f["voie"].n, g=f["groupe"].n;
            exiger((a==0 || a==1 || a==-1) && (g==0 || ((g==1 || g==2) && a!=0)),"Plaque incorrecte.");
            plaques.push_back({cible(f["point"].t),float(a),int(g)});
            exiger(cibles[plaques.back().cle].pose>=0 && m.parPose[cibles[plaques.back().cle].pose],"Plaque fixe.");
        }
        // Le café doit rester accessible depuis le cinéma.
        std::vector<int> file{CINEMA};
        for (size_t i=0;i<file.size();++i) for (int k=-2;k<int(plaques.size());++k)
            if (k!=file[i] && std::find(file.begin(),file.end(),k)==file.end() && proche(file[i],k)) file.push_back(k);
        exiger(file.size()==plaques.size()+2,"Une plaque est hors de portée.");
        remettre();
    }
    bool proche(int a,int b) const {
        if (a==b) return false;
        auto ou=[&](int i) { return i==CINEMA?cinema:i==CAFE?cafe:cibles[plaques[i].cle].centre; };
        return loin(ou(a),ou(b))<=portee;
    }
    static void poser(Bete& b,P3 ou,int place,float cap) {
        b.ou=b.de=b.vers=ou; b.place=b.abri=place; b.saut=1; b.cap=cap; b.mouille=0;
    }
    void remettre() {
        poser(chat,cinema,CINEMA,0); poser(petit,coin,CINEMA,.35f);
        prises={}; sauts=bains=0; chrono=0; suite=-1; attendu=-100; marche=meilleur=false;
    }

    // Stade parcouru par le taxi. Il descend côté café et remonte côté cinéma.
    struct Place { P3 ou; float cap; };
    Place rouler(float s) const {
        const float droit=nord-sud, demi=pi*voie, total=2*(droit+demi);
        s=std::fmod(std::fmod(s,total)+total,total);
        const float a=-pi/2;
        if (s<droit) return {{voie,nord-s,0},a};
        s-=droit;
        if (s<demi) { const float u=s/voie;return {{voie*std::cos(u),sud-voie*std::sin(u),0},a-u}; }
        s-=demi;
        if (s<droit) return {{-voie,sud+s,0},a-pi};
        s-=droit;
        const float u=s/voie;
        return {{-voie*std::cos(u),nord+voie*std::sin(u),0},a-pi-u};
    }
    Place voiture() const {
        const auto& c=cibles[taxi].centre;
        auto r=rouler(nord-c.y+route);
        // Le stationnement le long du trottoir s'efface pendant le démarrage.
        const float reste=roule?1-doux(route/5):1;
        r.ou.x+=(c.x-voie)*reste;
        r.cap-=4*pi/180*reste;
        return r;
    }
    float limite() const { return vitesses[std::min(3,tour?3:etat==Sardines?0:etat==Retour?1:2)]; }
    bool menace(P3 p,float devant) const {
        if (!roule || allure<1) return false;
        const auto v=voiture();
        const P3 d=p-v.ou;
        const float u=d.x*std::cos(v.cap)+d.y*std::sin(v.cap), l=d.y*std::cos(v.cap)-d.x*std::sin(v.cap);
        return std::abs(l)<1.2f && u>DERRIERE && u<devant;
    }

    static void viser(Bete& b,P3 but,int place,float duree,float haut) {
        b.de=b.ou; b.vers=but; b.place=place; b.saut=0; b.duree=duree; b.haut=haut;
        if (loin(b.de,but)>.1f) b.cap+=std::remainder(std::atan2(but.y-b.ou.y,but.x-b.ou.x)-b.cap,2*pi);
    }
    void sauter(int i,Promenade& p) {
        depuisPlace=chat.place;
        const P3 but=place(i);
        viser(chat,but,i,.34f+.035f*loin(but,chat.ou),.42f+.07f*loin(but,chat.ou));
        ++sauts; marche=true; inactif=0;
        if (etat==Deux) suite=.13f;
        accompagner(p,but);
    }
    // La caméra accompagne la chatte, plongeon compris, sans reprendre l'angle choisi par le joueur.
    P3 ancre{};
    void accompagner(Promenade& p,P3 but) {
        const P3 pas=but-ancre;
        ancre=but;
        p.but.cible=p.but.cible+P3{pas.x*.62f,pas.y*.86f,0};
        p.but.azimut-=pas.x*.078f;
    }
    // Le lieu où le chaton rejoint sa mère, un peu en retrait.
    P3 aupres(int i,P3 de) const {
        P3 but=place(i);
        if (i<0) return but+P3{i==CAFE?.25f:-.35f,-1.f,0};
        const P3 d=de-but; const float n=std::max(.01f,std::hypot(d.x,d.y));
        return but+P3{d.x/n*.3f,d.y/n*.3f,0};
    }
    void tremper(Bete& b,Promenade& p) {
        if (b.mouille>0) return;
        ++bains; suite=-1; attendu=-100;
        bruit("plonge",b.ou);
        const int retourVers=chat.abri;
        chat.mouille=1.55f;
        viser(chat,place(retourVers),retourVers,.55f,1.25f);
        accompagner(p,place(retourVers));
        if (etat==Deux) {
            petit.mouille=1.55f;
            viser(petit,aupres(retourVers,petit.ou),retourVers,.58f,1.15f);
            petit.abri=retourVers;
        }
        depuisPlace=retourVers;
        commentaire(&b==&petit?"Le petit est trempé ! Repartez ensemble, sans traîner.":
                    "Splash ! Pelote revient au sec et se secoue.",2.1f);
    }
    static void voler(Bete& b,float dt) {
        b.mouille=std::max(0.f,b.mouille-dt);
        if (b.saut>=1) { b.cabre=0;return; }
        b.saut=std::min(1.f,b.saut+dt/b.duree);
        const float u=b.saut;
        b.ou=entre(b.de,b.vers,u); b.ou.z+=4*b.haut*u*(1-u);
        b.cabre=-.5f*std::sin(2*pi*u);
        if (u>=1) b.ou=b.vers;
    }

    bool selection() const override { return true; }
    bool admis(int i,const Promenade& p) const override {
        if (p.pied) return false;
        if (etat==Invitation || etat==Fin)
            return i==chat.corps[0] || i==chat.corps[1] || i==petit.corps[0];
        if (i==attente[0] || i==attente[1]) return true;
        for (const auto& f:plaques) if (f.cle==i) return true;
        return i==petit.corps[0] && etat==Retour;
    }
    void cadrer(Promenade& p,P3 c,float azimut,float recul) const {
        p.but={c,p.orbite.azimut+std::remainder(azimut-p.orbite.azimut,2*pi),.47f,recul};
    }
    bool touche(int i,Promenade& p) override {
        if (p.pied || p.part>.02f || i<0) return false;
        if (etat==Invitation || etat==Fin) {
            if (etat==Fin) {
                if (depuis<2.5f) return true;
                tour=1;
            }
            remettre(); roule=true; etat=Sardines; changer();
            bruit("appelle",chat.ou);
            cadrer(p,{-2.1f,.3f,.5f},-1.17f,9.8f);
            ancre=chat.ou;
            p.couloir={-voie-1.6f,sud-12,voie+1.6f,nord};
            return true;
        }
        int but=-100;
        if (i==attente[0] || i==attente[1]) but=CAFE;
        else if (i==petit.corps[0]) but=CINEMA;
        else for (size_t k=0;k<plaques.size();++k) if (plaques[k].cle==i) but=int(k);
        demander(but,p);
        return true;
    }
    void demander(int but,Promenade& p) {
        if (but==-100 || chat.mouille>.35f) return;
        // Un clic donné pendant le saut part dès que les pattes touchent.
        if (!chat.pose()) { attendu=but;return; }
        if (but==chat.place) return;
        if (!proche(chat.place,but)) { commentaire("Trop loin pour un seul bond. Passe par une plaque voisine.",1.7f);return; }
        sauter(but,p);
    }
    // Un clic sur le trottoir vaut un clic sur son refuge.
    bool guider(const Promenade& p,Barque&,float x,float y,float a) override {
        if (p.pied || p.part>.02f || etat==Invitation || etat==Fin) return false;
        const auto v=p.vue();
        const auto d=Promenade::rayon(v,x,y,a);
        if (d.z>-.015f) return false;
        const P3 q=v.oeil+d*((.1f-v.oeil.z)/d.z);
        for (int k:{CINEMA,CAFE}) if (loin(q,place(k))<1.15f && proche(chat.place,k)) { voeu=k;return true; }
        return false;
    }
    int voeu=-100;

    void suivre(Promenade& p,const Barque&,float dt) override {
        if (p.pied) return;
        if (roule) {
            const float but=etat==Fin?vitesses[0]:limite();
            allure+=std::clamp(but-allure,-3*dt,2.6f*dt);
            route+=allure*dt;
        }
        if (etat==Invitation) return;
        if (marche && etat!=Fin) chrono+=dt;
        if (voeu!=-100) { const int k=voeu;voeu=-100;demander(k,p); }
        const bool enVol=!chat.pose();
        voler(chat,dt); voler(petit,dt);
        for (auto* b:{&chat,&petit}) if (b->pose() && b->place>=0) b->ou.z=place(b->place).z;
        if (etat==Fin) return;
        if (suite>=0 && (suite-=dt)<0) {
            // Le petit prend la plaque que sa mère vient de quitter.
            viser(petit,depuisPlace>=0?place(depuisPlace):aupres(depuisPlace,petit.ou),depuisPlace,.4f,.5f);
        }
        // Sur un refuge, il vient se serrer contre elle.
        const bool loinDelle=etat==Deux && suite<0 && chat.pose() && petit.pose() && petit.place!=chat.place &&
                             chat.mouille<=0 && abrite(chat.place);
        rejoint=loinDelle?rejoint+dt:0;
        if (rejoint>.35f) viser(petit,aupres(chat.place,petit.ou),chat.place,.4f,.5f);

        for (auto* b:{&chat,&petit}) {
            if (b==&petit && etat!=Deux) continue;
            if (b->mouille<=0 && menace(b->ou,DEVANT)) { tremper(*b,p);return; }
            if (b->mouille<=0 && b->pose() && b->place>=0 && noyee(b->place)>.5f) { tremper(*b,p);return; }
        }
        if (enVol && chat.pose()) poserChat();
        if (chat.pose() && attendu!=-100) { const int k=attendu;attendu=-100;demander(k,p); }
        if (etat==Deux && chat.place==CAFE && petit.place==CAFE && petit.pose() && chat.pose()) finir(p);
    }
    float rejoint=0;
    void poserChat() {
        bruit("saute",chat.ou);
        if (abrite(chat.place) && chat.mouille<=0) chat.abri=chat.place;
        if (etat==Sardines) {
            for (int i=0;i<3;++i) if (!prises[i] && loin(chat.ou,cibles[sardines[i]].centre)<.6f) {
                prises[i]=true;
                bruit("ramasse",chat.ou);
                const int n=reste();
                commentaire(n>1?"Miam ! Encore deux sardines.":n?"Miam ! Plus qu’une sardine.":"Les trois ! File au café.",1.6f);
            }
            if (chat.place==CAFE) {
                if (reste()) commentaire(reste()>1?"Il en manque encore. Les chatons ont faim !":"Il manque une sardine. Les chatons ont faim !",2.2f);
                else { etat=Retour;changer();bruit("rejoint",cafe); }
            }
        } else if (etat==Retour && chat.place==CINEMA) {
            etat=Deux; petit.abri=CINEMA; changer();
            bruit("rejoint",petit.ou);
            viser(petit,aupres(CINEMA,petit.ou),CINEMA,.4f,.4f);
        }
    }
    int reste() const { return int(std::count(prises.begin(),prises.end(),false)); }
    void finir(Promenade& p) {
        const int n=int(std::lround(chrono*10))+50*bains;
        meilleur=record && n<record;
        record=record?std::min(record,n):n;
        etat=Fin; changer(); roule=true;
        bruit("termine",chat.ou);
        chat.cap=.35f; petit.cap=.2f;
        cadrer(p,{4.2f,8.1f,.8f},-2.15f,9.2f);
    }

    static float angle(const JPPose& a) { return std::atan2(a.s,a.c); }
    static P3 base(const JPPose& a) { return {a.base.x,a.base.y,a.base.z}; }
    const JPPose& pose(const JPAnimationMonde& m,int i) const { return m.poses[cibles[i].pose]; }
    // Une pièce portée garde son attache au repos, tournée avec le corps.
    P3 attache(const JPAnimationMonde& m,int corps,int i,float cap,float cabre) const {
        const P3 d=base(pose(m,i))-base(pose(m,corps));
        const float a=angle(pose(m,corps));
        const P3 r{d.x*std::cos(a)+d.y*std::sin(a),d.y*std::cos(a)-d.x*std::sin(a),d.z};
        const float x=r.x*std::cos(cabre)+r.z*std::sin(cabre), z=r.z*std::cos(cabre)-r.x*std::sin(cabre);
        return {x*std::cos(cap)-r.y*std::sin(cap),x*std::sin(cap)+r.y*std::cos(cap),z};
    }
    P3 ventre(const JPAnimationMonde& m,const Bete& b) const {
        const auto& a=pose(m,b.corps[0]);
        return b.ou+P3{0,0,.25f*a.base.w+(b.pose()?.007f*std::sin(temps*2.6f+b.cap):0)};
    }
    float secousse(const Bete& b) const {
        return b.mouille>0 && b.pose()?.32f*std::sin(temps*46)*borne(b.mouille*1.6f):0;
    }
    void animer(Barque&,JPAnimationMonde& m,double t) override {
        const auto v=voiture();
        std::vector<JPPoseGuidee> pieces;
        const auto& a=pose(m,taxi);
        const float moteur=.006f*std::sin(temps*41);
        pieces.push_back({JPUInt(cibles[taxi].pose),
            geste(m,taxi,v.ou+P3{0,0,base(a).z+std::abs(moteur)}-base(a),v.cap-angle(a),moteur*.5f)});
        for (auto* b:{&chat,&petit}) {
            const int k=b->corps[0];
            const auto& c=pose(m,k);
            pieces.push_back({JPUInt(cibles[k].pose),geste(m,k,ventre(m,*b)-base(c),b->cap-angle(c),secousse(*b),b->cabre)});
        }
        m.avancer(t,pieces);
    }
    void habiller(JPAnimationMonde& j,const Bete& b,P3 danger) const {
        const P3 v=ventre(j,b);
        const float s=secousse(b), vol=b.pose()?0:std::sin(pi*b.saut);
        for (int i=1;i<5;++i) {
            const int k=b.corps[i];
            float cap=b.cap, tangage=s, roulis=b.cabre;
            if (i==1) {
                // Elle suit le taxi des yeux, sinon elle regarde devant elle.
                const P3 d=danger-b.ou;
                const float vers=std::hypot(d.x,d.y)<10 && allure>1?std::remainder(std::atan2(d.y,d.x)-b.cap,2*pi):
                                 .35f*std::sin(temps*.7f+b.cap);
                cap+=std::clamp(vers,-.75f,.75f)*(1-vol); tangage=s*1.5f; roulis*=.4f;
            }
            else if (i==2) { tangage=s+.16f*std::sin(temps*1.9f+b.cap)*(1-vol);roulis+=.75f*vol; }
            else if (i==3) roulis-=1.15f*vol;
            else roulis+=1.1f*vol;
            deplacer(j,k,v+attache(j,b.corps[0],k,b.cap,b.cabre)-base(pose(j,k)),cap-angle(pose(j,k)),tangage,roulis);
        }
    }
    void placer(JPAnimationMonde& j) const override {
        const auto v=voiture();
        habiller(j,chat,v.ou); habiller(j,petit,v.ou);
        const auto& a=pose(j,taxi);
        for (int k:roues) {
            const P3 d=attache(j,taxi,k,v.cap,0);
            deplacer(j,k,v.ou+P3{0,0,base(a).z}+d-base(pose(j,k)),v.cap-angle(pose(j,k)),0,route/.324f);
        }
        // L'eau se lève par bouffées, franchement quand le taxi vient d'arroser.
        const float force=borne((allure-3.5f)/4)*borne(.45f+.75f*std::sin(route*.83f)+(chat.mouille>.7f?1:0));
        for (int i=0;i<2;++i) {
            const float l=i?.62f:-.62f;
            const P3 ou=v.ou+P3{-1.2f*std::cos(v.cap)-l*std::sin(v.cap),-1.2f*std::sin(v.cap)+l*std::cos(v.cap),
                                force>.02f?-.75f*(1-force)+.04f*std::sin(temps*37+i):-2.4f};
            deplacer(j,gerbes[i],ou-base(pose(j,gerbes[i])),v.cap-angle(pose(j,gerbes[i])));
        }
        for (int i=0;i<3;++i) {
            const P3 b=base(pose(j,sardines[i]));
            if (etat==Fin) deplacer(j,sardines[i],cafe+P3{.34f,.45f+.3f*i,.1f}-b,.4f*i);
            else if (prises[i]) deplacer(j,sardines[i],{0,0,-4});
            else deplacer(j,sardines[i],{0,0,.09f*std::sin(temps*2.3f+i)},temps*.9f+i,.12f*std::sin(temps*3.1f));
        }
        for (int i=0;i<2;++i) {
            const bool joie=etat==Fin || (etat==Retour && depuis<3) || (etat==Deux && chat.place==CAFE);
            const float h=joie?.2f*std::abs(std::sin(temps*6.2f+i*1.1f)):0;
            deplacer(j,attente[i],{0,0,h},.25f*std::sin(temps*.8f+2*i));
        }
        for (size_t i=0;i<plaques.size();++i) {
            const bool tremble=frissonne(int(i));
            deplacer(j,plaques[i].cle,{0,0,-.3f*noyee(int(i))},0,tremble?.035f*std::sin(temps*34):0,
                     tremble?.03f*std::cos(temps*29):0);
        }
    }

    void decrire(Phase& e,const Promenade& p) const override {
        const P3 tete=chat.ou+P3{0,0,1.02f};
        if (p.pied) {
            e.titre="Après la séance";
            e.phrase=etat==Invitation?"Remonte et clique sur Pelote, la chatte du cinéma.":
                     etat==Fin?"Toute la famille est à l’abri sous le store.":"Pelote t’attend. Remonte pour la guider.";
            return;
        }
        if (etat==Invitation) {
            e.titre="Après la séance";
            e.phrase="Clique sur Pelote, la chatte du cinéma, pour l’aider à traverser au sec.";
            e.marquer(tete,Survol,1.25f+.12f*std::sin(temps*3));
            return;
        }
        if (etat==Fin) {
            e.titre=(meilleur?"Nouveau record !   ":"Tous au sec   ")+dixieme(int(std::lround(chrono*10))+50*bains)+
                (bains?"   ·   "+std::to_string(bains)+(bains>1?" bains":" bain"):"   ·   Pas une goutte");
            e.phrase=depuis<3.5f?"Trois sardines pour trois chatons.":
                "Clique sur Pelote pour rejouer sous une circulation plus vive.";
            if (depuis>3.5f) e.marquer(tete,Survol,1.1f);
            return;
        }
        const string temps10=tour?"   ·   "+dixieme(int(std::lround(chrono*10))+50*bains):"";
        const bool pret=chat.pose() && chat.mouille<=0;
        const bool alerte=pret && ((!abrite(chat.place) && menace(chat.ou,DEVANT+1.7f*allure)) ||
                                   (etat==Deux && petit.place>=0 && !abrite(petit.place) && menace(petit.ou,DEVANT+1.7f*allure)));
        if (etat==Sardines) {
            e.titre="Les sardines   ·   "+std::to_string(3-reste())+" / 3"+temps10;
            e.phrase=sauts<2?"Clique sur une plaque voisine pour y sauter.":
                     !reste()?"Rejoins les chatons sous le store du café.":
                     sauts<5?"Le milieu de la rue est à l’abri. Attends que le taxi passe.":"Ramasse les trois sardines sur les plaques.";
            for (int i=0;i<3;++i) if (!prises[i]) e.marquer(cibles[sardines[i]].centre,Etincelle,.95f);
            if (!reste()) e.marquer(cafe+P3{0,0,.3f},Arrivee,1+.08f*std::sin(temps*4));
        } else if (etat==Retour) {
            e.titre="Le petit dernier"+temps10;
            e.phrase=depuis<4?"Il manque un chaton ! Il est resté devant le cinéma.":"Retourne le chercher. Le taxi roule plus vite.";
            e.marquer(petit.ou+P3{0,0,.8f},Arrivee,.9f+.08f*std::sin(temps*4));
        } else {
            e.titre="Tous les deux"+temps10;
            e.phrase=depuis<5?"Le petit te suit, une plaque derrière toi.":
                     depuis<11?"Traverse chaque voie sans t’arrêter : il passe juste après toi.":"Une plaque qui tremble va plonger. Passe avant ou attends.";
            e.marquer(cafe+P3{0,0,.3f},Arrivee,1+.08f*std::sin(temps*4));
        }
        if (alerte) { e.phrase="Le taxi arrive ! Saute à l’abri.";e.marquer(chat.ou+P3{0,0,.1f},Erreur,1.05f); }
        if (pret && (sauts<3 || inactif>5))
            for (int k=-2;k<int(plaques.size());++k)
                if (proche(chat.place,k) && (k!=CAFE || !reste())) e.marquer(place(k)+P3{0,0,.05f},Survol,.5f);
    }
};
}
std::unique_ptr<Regle> gue() { return std::make_unique<Gue>(); }
}
