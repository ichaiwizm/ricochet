#include "Regle.hpp"
#include <deque>

namespace escales {
namespace {
// Le joueur tient la lentille. Un clic dans l'eau y pose la lumière, la
// baleine et le canot n'obéissent qu'à elle.
class Veille final : public Regle {
    struct Cachette { string conseil; P3 centre, tour; };
    struct Passage { string nom, conseil; P3 ou; };
    struct Coque { P3 centre; float cap, longueur, largeur; };
    enum Etat { Invitation, Recherche, Saut, Appel, Route, Accostage, Fin } etat=Invitation;
    // Chaque nuit a ses cachettes, son départ et sa route.
    struct Nuit { P3 depart; float cap, vue; std::vector<Cachette> cachettes; std::vector<Passage> passages; };
    std::vector<Nuit> nuits;
    std::vector<int> flotte, moutons;
    std::vector<Coque> coques;
    std::vector<int> gerbes;
    const Nuit& nuit() const { return nuits[houle?1:0]; }
    const Hauteurs* sol=nullptr;
    const Hauteurs* dessus=nullptr;
    int feu=-1, baleine=-1, canot=-1, rang=0, chocs=0;
    int records[2]{};
    P3 lentille{}, quai{};
    float capQuai=0;
    // La lumière tourne avant de s'étirer, comme une vraie optique.
    float gisement=0, portee=20, duree=0, tenue=0, chrono=0;
    P3 vise{}, tache{};
    bool allume=false, houle=false, ordre=false, meilleur=false;
    P3 bateau{}; float capBateau=0, allure=0, heurt=0;
    P3 accoste{}; float capAccoste=0;
    P3 corps{}, elan{}; float capCorps=0;
    std::deque<P3> sillage;

    static string dixieme(int n) { return std::to_string(n/10)+","+std::to_string(n%10)+" s"; }
    static P3 plan(P3 p) { p.z=0;return p; }
    static float loin(P3 a,P3 b) { return std::hypot(a.x-b.x,a.y-b.y); }
    static float versCap(float a,float b,float pas) {
        return a+std::clamp(std::remainder(b-a,2*pi),-pas,pas);
    }
    P3 derive(int i) const {
        if (!houle) return {};
        return {.55f*std::sin(chrono*.8f+2*i),.28f*std::sin(chrono*.63f+i),0};
    }

    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"feu","baleine","canot","capQuai","gerbes","flotte","moutons","nuits","coques"});
        feu=cible(j["feu"].t); baleine=cible(j["baleine"].t); canot=cible(j["canot"].t);
        for (int i:{feu,baleine,canot}) {
            const int p=cibles[i].pose;
            exiger(p>=0 && m.parPose[p] && m.animations[m.parPose[p]-1].nombre,"Le feu, la baleine et le canot doivent bouger.");
        }
        for (const auto& g:j["gerbes"].l) gerbes.push_back(cible(g.t));
        exiger(gerbes.size()<=2,"Deux gerbes au plus, la sortie et la plongée.");
        for (const auto& g:j["flotte"].l) flotte.push_back(cible(g.t));
        for (const auto& g:j["moutons"].l) moutons.push_back(cible(g.t));
        for (const auto* l:{&flotte,&moutons}) for (int i:*l)
            exiger(cibles[i].pose>=0 && m.parPose[cibles[i].pose],"La houle demande des pièces mobiles.");
        unsigned rayons=0;
        for (const auto& e:m.effets) if (e.type==3 && e.animation==m.parPose[cibles[feu].pose]-1) rayons+=e.nombre;
        exiger(rayons>=1,"La lentille n'a pas de faisceau.");
        const auto& l=m.poses[cibles[feu].pose].base;
        const auto& q=m.poses[cibles[canot].pose].base;
        lentille={l.x,l.y,l.z}; quai={q.x,q.y,0};
        auto angle=[](const Json& v) {
            exiger(v.genre==Json::Nombre && std::abs(v.n)<=360,"Cap incorrect.");return float(v.n)*pi/180;
        };
        capQuai=angle(j["capQuai"]);
        exiger(j["nuits"].l.size()==2 && j["coques"].l.size()<=16,"Il faut une nuit calme et une nuit de houle.");
        auto texte=[](const Json& v,size_t n) {
            exiger(v.genre==Json::Texte && !v.t.empty() && v.t.size()<=n,"Consigne absente ou trop longue.");return v.t;
        };
        for (auto& q:j["nuits"].l) {
            champs(q,{"depart","cap","angle","cachettes","passages"});
            exiger(!q["cachettes"].l.empty() && q["cachettes"].l.size()<=6 && !q["passages"].l.empty() &&
                   q["passages"].l.size()<=8,"Veille incomplète.");
            auto& n=nuits.emplace_back(Nuit{position(q["depart"]),angle(q["cap"]),angle(q["angle"]),{},{}});
            for (auto& f:q["cachettes"].l) {
                champs(f,{"conseil","centre","tour"});
                n.cachettes.push_back({texte(f["conseil"],110),position(f["centre"]),position(f["tour"])});
            }
            for (auto& f:q["passages"].l) {
                champs(f,{"nom","conseil","centre"});
                n.passages.push_back({texte(f["nom"],45),texte(f["conseil"],110),position(f["centre"])});
            }
        }
        for (auto& f:j["coques"].l) {
            champs(f,{"centre","cap","longueur","largeur"});
            coques.push_back({position(f["centre"]),angle(f["cap"]),float(f["longueur"].n),float(f["largeur"].n)});
            exiger(coques.back().longueur>0 && coques.back().longueur<9 && coques.back().largeur>0 &&
                   coques.back().largeur<4,"Coque incorrecte.");
        }
        placerDepart();
    }
    void placerDepart() {
        bateau=nuit().depart;capBateau=nuit().cap;allure=heurt=0;
        corps=nuit().cachettes[0].centre;capCorps=0;
        sillage.clear();ordre=false;
    }

    // L'eau libre est lue dans les hauteurs du lieu, sans seconde carte.
    bool eau(float x,float y) const {
        return std::abs(x)<23.6f && std::abs(y)<23.6f && sol && sol->en(x,y)==Hauteurs::RIEN &&
               dessus->en(x,y)<.85f;
    }
    bool navigable(P3 p,float r) const {
        for (int k=0;k<12;++k) {
            const float a=k*pi/6;
            if (!eau(p.x+r*std::cos(a),p.y+r*std::sin(a))) return false;
        }
        for (const auto& c:coques) {
            const P3 d=p-c.centre;
            const float u=d.x*std::cos(c.cap)+d.y*std::sin(c.cap), v=d.y*std::cos(c.cap)-d.x*std::sin(c.cap);
            const float a=std::max(0.f,std::abs(u)-(c.longueur-c.largeur));
            if (std::hypot(a,v)<c.largeur+r) return false;
        }
        return true;
    }
    // Un clic tout près d'un quai veut dire l'eau d'à côté.
    bool abriter(P3& p,float r) const {
        for (float d=0;d<=2.4f;d+=.15f) for (int k=0;k<(d==0?1:20);++k) {
            const P3 q{p.x+d*std::cos(k*pi/10),p.y+d*std::sin(k*pi/10),0};
            if (navigable(q,r)) { p=q;return true; }
        }
        return false;
    }
    bool guider(const Promenade& p,Barque&,float x,float y,float a) override {
        if (p.pied || p.part>0 || etat==Invitation || etat==Fin) return false;
        const auto v=p.vue();
        const auto d=Promenade::rayon(v,x,y,a);
        if (d.z>-.015f) return false;
        inactif=0;
        for (float h=27;h>0;h-=.06f) {
            const P3 q=v.oeil+d*((h-v.oeil.z)/d.z);
            if (std::abs(q.x)>=24 || std::abs(q.y)>=24) continue;
            if (dessus->en(q.x,q.y)>h && dessus->en(q.x,q.y)>=.85f) {
                P3 bord=plan(q);
                if (h>1.6f || !abriter(bord,.3f)) { commentaire("La terre cache la lampe. Vise l’eau.",1.5f);return true; }
                vise=bord;ordre=true;return true;
            }
        }
        P3 q=plan(v.oeil+d*(-v.oeil.z/d.z));
        if (std::max(std::abs(q.x),std::abs(q.y))>25.5f) return false;
        q.x=std::clamp(q.x,-23.f,23.f);q.y=std::clamp(q.y,-23.f,23.f);
        vise=q;ordre=true;
        return true;
    }
    bool selection() const override { return etat==Invitation || etat==Fin; }
    bool admis(int i,const Promenade& p) const override { return !p.pied && i==feu; }
    bool touche(int i,Promenade& p) override {
        if (p.pied || p.part>.02f) return false;
        if (i<0) return false;
        if (etat==Fin) {
            if (depuis<SALUT) return true;
            houle=!houle;
        } else if (etat!=Invitation) return true;
        sol=&p.sol;dessus=&p.dessus;
        rang=chocs=0;chrono=tenue=0;meilleur=false;
        placerDepart();
        // Le feu reste où il était et attend le premier ordre.
        if (!allume) { allume=true;portee=26; }
        tache=vise=pointe();
        etat=Recherche;changer();
        montrer(p,{0,-4,5},146,.68f,nuits[0].vue);
        return true;
    }
    static void montrer(Promenade& p,P3 ou,float recul,float hauteur,float azimut) {
        p.but={ou,p.orbite.azimut+std::remainder(azimut-p.orbite.azimut,2*pi),hauteur,recul};
    }
    P3 pointe() const {
        return {lentille.x+portee*std::cos(gisement),lentille.y+portee*std::sin(gisement),0};
    }
    void nager(float t) {
        const auto& c=nuit().cachettes[std::min(rang,int(nuit().cachettes.size())-1)];
        const float w=(houle?.68f:.42f);
        corps=c.centre+P3{c.tour.x*std::cos(w*t),c.tour.y*std::sin(w*t),0};
        capCorps=std::atan2(c.tour.y*std::cos(w*t),-c.tour.x*std::sin(w*t));
        // Un dos rond crève l'eau à chaque souffle.
        const float s=std::max(0.f,std::sin(t*1.45f-.4f));
        corps.z=-1.15f+1.35f*s*s;
    }
    static constexpr float SAUT=2.7f, SALUT=6.2f;
    void bondir(float t) {
        const float u=borne(t/SAUT);
        corps=elan+P3{std::cos(capCorps),std::sin(capCorps),0}*(4.1f*(u-.35f));
        corps.z=-1.9f+4*4.9f*u*(1-u);
    }
    void naviguer(float dt) {
        const P3 d=tache-bateau;
        const float reste=std::hypot(d.x,d.y);
        float veut=0;
        if (ordre && reste>.35f) {
            const float cap=std::atan2(d.y,d.x);
            capBateau=versCap(capBateau,cap,1.5f*dt);
            veut=std::min(3.5f,1.15f*reste)*std::max(.10f,std::cos(std::remainder(cap-capBateau,2*pi)));
        }
        allure+=std::clamp(veut-allure,-3.2f*dt,1.9f*dt);
        P3 pas=P3{std::cos(capBateau),std::sin(capBateau),0}*(allure*dt);
        if (houle) pas=pas+P3{.34f*std::sin(chrono*.51f),.22f*std::cos(chrono*.37f),0}*dt;
        heurt=std::max(0.f,heurt-dt);
        constexpr float R=.92f;
        P3 q=bateau+pas;
        // Le bord de la maquette retient le canot sans compter comme un choc.
        q.x=std::clamp(q.x,-22.6f,22.6f);q.y=std::clamp(q.y,-22.6f,22.6f);
        if (!navigable(q,R)) {
            // Glisser le long de l'obstacle plutôt que rester planté dessus.
            const float force=allure;
            P3 mieux=bateau;float gain=-1;
            for (int k=-3;k<=3;++k) {
                const float a=capBateau+k*pi/7;
                const P3 s=bateau+P3{std::cos(a),std::sin(a),0}*(allure*dt*.7f);
                const float g=std::cos(k*pi/7);
                if (navigable(s,R) && g>gain) { gain=g;mieux=s; }
            }
            q=mieux;
            if (gain<.3f || (gain<.95f && force>1.6f)) {
                allure=-.35f*force;
                if (heurt<=0 && force>1.1f) {
                    ++chocs;
                    commentaire("La coque a touché. Éclaire l’eau libre, plus près du canot.",1.9f,canot,false);
                    bruit("tombe",centre(canot));
                }
                if (force>1.1f) { ordre=false;heurt=1.2f; }
            }
        }
        bateau=q;
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        sol=&p.sol;dessus=&p.dessus;
        if (!allume) { gisement=std::remainder(gisement+dt*.21f,2*pi);nager(temps);return; }
        duree+=dt;
        // Deux axes à vitesse limitée : on voit le rayon balayer la mer.
        const P3 d=vise-plan(lentille);
        gisement=versCap(gisement,std::atan2(d.y,d.x),1.35f*dt);
        const float but=std::hypot(d.x,d.y);
        portee+=std::clamp(but-portee,-19*dt,19*dt);
        tache=pointe();
        switch (etat) {
        case Recherche: {
            chrono+=dt;
            nager(temps);
            const bool vue=loin(tache,corps)<2.5f;
            tenue=vue?tenue+dt:std::max(0.f,tenue-2*dt);
            if (tenue>.42f) { elan=corps;tenue=0;etat=Saut;changer();bruit("plonge",corps); }
            break;
        }
        case Saut:
            bondir(depuis);
            if (depuis>=SAUT) {
                ++rang;
                etat=rang<int(nuit().cachettes.size())?Recherche:Appel;
                if (etat==Appel) {
                    rang=0;ordre=false;corps.z=-2.4f;
                    // La dernière cachette se trouve souvent de dos : revenir face au canot.
                    if (!p.pied) montrer(p,{0,-4,5},146,.68f,nuit().vue);
                }
                changer();
            }
            break;
        case Appel:
            chrono+=dt;
            if (ordre) { etat=Route;changer(); }
            break;
        case Route: {
            chrono+=dt;
            naviguer(dt);
            suivreSillage(dt);
            const bool dernier=rang==int(nuit().passages.size());
            const P3 but2=dernier?quai:nuit().passages[rang].ou+derive(rang);
            if (loin(bateau,but2)<(dernier?1.9f:1.75f)) {
                if (!dernier) {
                    ++rang;
                    commentaire("Passe franchie !",.9f);depuis=0;
                    bruit("juste",centre(canot));
                } else if (allure<2.3f) {
                    accoste=bateau;capAccoste=capBateau;
                    etat=Accostage;changer();
                }
            }
            break;
        }
        case Accostage: {
            const float u=doux(depuis/2.2f);
            bateau=entre(accoste,quai,u);
            capBateau=capAccoste+std::remainder(capQuai-capAccoste,2*pi)*u;
            allure=0;
            if (depuis>=2.2f) {
                const int temps10=int(std::lround(10*chrono))+50*chocs;
                int& record=records[houle?1:0];
                meilleur=record && temps10<record;
                record=record?std::min(record,temps10):temps10;
                elan=nuit().passages.back().ou;capCorps=.5f*pi;
                // Le retour se regarde depuis le quai, avec la baleine et le canot dans la même image.
                if (!p.pied) montrer(p,{15,-12.6f,1.5f},64,.33f,-.64f);
                vise=elan;
                etat=Fin;changer();bruit("termine",centre(canot));
            }
            break;
        }
        case Fin:
            // La baleine salue au large, puis reprend son tour.
            if (!p.pied && depuis>SALUT && depuis-dt<=SALUT) montrer(p,{0,-1,8},152,.5f,-.95f);
            bondir(std::fmod(depuis,6.5f));
            if (std::fmod(depuis,6.5f)>SAUT) corps.z=-2.6f;
            break;
        default: break;
        }
    }
    void suivreSillage(float dt) {
        if (sillage.empty() || loin(sillage.back(),bateau)>.12f) sillage.push_back(bateau);
        while (sillage.size()>46) sillage.pop_front();
        if (sillage.size()<8) { corps.z=-2.4f;return; }
        const P3 d=sillage.front()-corps;
        const float n=std::hypot(d.x,d.y);
        if (n>.06f) {
            capCorps=versCap(capCorps,std::atan2(d.y,d.x),1.8f*dt);
            const float pas=std::min(n,(n>6?9.f:3.9f)*dt);
            corps=corps+P3{d.x/n*pas,d.y/n*pas,0};
        }
        const float s=std::max(0.f,std::sin(temps*1.3f));
        corps.z=-2.1f+1.65f*s*s*s;
    }

    void animer(Barque&,JPAnimationMonde& m,double t) override {
        using namespace jpMouvement;
        std::vector<JPPoseGuidee> pieces;
        const int lanterne=cibles[feu].pose, bete=cibles[baleine].pose;
        if (allume) pieces.push_back({JPUInt(lanterne),{identite(),rotation(JPVec4{0,0,1,0},JPVec4{},gisement),{}}});
        if (allume) {
            // Garder la nage de la queue, remplacer seulement son chemin.
            const auto& a=m.animations[m.parPose[bete]-1];
            JPUInt n=0;
            while (n<a.nombre && m.mouvements[a.premier+n].cle.x!=5) ++n;
            auto corpsMobile=jpInstant(m.mouvements.data()+a.premier,n,m.points.data(),t,m.poses[bete].base.w);
            float tangage=0;
            if (etat==Saut || etat==Fin) {
                const float u=etat==Saut?depuis/SAUT:std::fmod(depuis,6.5f)/SAUT;
                tangage=-1.05f*(1-2*borne(u));
            }
            auto r=suite(rotation(JPVec4{0,0,1,0},JPVec4{},capCorps),rotation(JPVec4{0,1,0,0},JPVec4{},tangage));
            const auto& b=m.poses[bete].base;
            r.x.w=corps.x-b.x;r.y.w=corps.y-b.y;r.z.w=corps.z-b.z;
            corpsMobile.apres=suite(r,corpsMobile.apres);
            pieces.push_back({JPUInt(bete),corpsMobile});
        }
        m.avancer(t,pieces);
        if (!allume) return;
        const P3 d=tache-lentille;
        const float n=Promenade::norme(d);
        bool premier=true,halo=true;
        for (const auto& e:m.effets) {
            if (e.animation!=m.parPose[lanterne]-1) continue;
            if (e.type==3) for (JPUInt i=e.premier;i<e.premier+e.nombre;++i) {
                auto& f=m.faisceaux[i];
                const bool versEst=f.direction.x*d.x+f.direction.y*d.y>0;
                if (versEst && premier) {
                    premier=false;
                    f.direction={d.x/n,d.y/n,d.z/n,-.062f};  // rayon posé : sa force va jusqu’à l’eau
                    f.origine.w=n+.3f;
                }
            }
            // Une lampe de la lentille va éclairer l'eau au bout du rayon.
            if (e.type==0 && halo && e.nombre) {
                halo=false;
                m.lampes[e.premier]={tache.x,tache.y,-1.1f,7.6f+.15f*std::sin(temps*2.2f)};
            }
        }
    }
    // La nuit de grosse houle se voit : les moutons se creusent et toute la flotte danse.
    void soulever(JPAnimationMonde& j) const {
        for (size_t k=0;k<moutons.size();++k) {
            const int i=cibles[moutons[k]].pose;
            if (!j.parPose[i]) continue;
            auto& m=j.mobiles[j.parPose[i]-1].apres;
            const float haut=3.1f+.9f*std::sin(temps*(.9f+.13f*k)+2.1f*k);
            m.z.x*=haut;m.z.y*=haut;m.z.z*=haut;m.z.w=m.z.w*haut+.12f*std::sin(temps*.8f+k);
        }
        for (int i:flotte) {
            const P3 c=cibles[i].centre;
            const float t=temps*1.15f-.16f*c.x+.11f*c.y;
            deplacer(j,i,{0,0,.19f*std::sin(t)},.05f*std::sin(.7f*t),.13f*std::sin(t+.8f),.085f*std::cos(.86f*t));
        }
    }
    void placer(JPAnimationMonde& j) const override {
        if (houle) soulever(j);
        // L'eau jaillit où la baleine sort, puis où elle retombe. Le reste
        // du temps ces deux paquets de mer battent leur falaise.
        const float t=etat==Saut?depuis:etat==Fin?std::fmod(depuis,6.5f):-1;
        for (size_t i=0;i<gerbes.size() && t>=0;++i) {
            const float v=(t-(i?SAUT*.80f:SAUT*.02f))/1.05f;
            if (v<0 || v>1) continue;
            const P3 ou=elan+P3{std::cos(capCorps),std::sin(capCorps),0}*(4.1f*((i?.9f:.1f)-.35f));
            P3 d=ou-cibles[gerbes[i]].centre;
            d.z=-1.9f+2.5f*std::sin(pi*v);
            deplacer(j,gerbes[i],d);
        }
        const float vague=temps*1.3f-.16f*bateau.x+.11f*bateau.y;
        deplacer(j,canot,bateau-quai+P3{0,0,houle?.2f*std::sin(vague):0},capBateau-capQuai,
                 houle?.15f*std::sin(vague+.7f):0,.05f*std::min(1.f,std::abs(allure))+(houle?.1f*std::cos(.8f*vague):0));
    }
    static string sur(int i,size_t n) { return std::to_string(i+1)+" / "+std::to_string(n); }
    void decrire(Phase& e,const Promenade& p) const override {
        if (p.pied) {
            e.titre="La veille du phare";
            e.phrase=etat==Invitation?"Remonte et clique sur le phare pour prendre la lampe.":"La lampe t’attend. Remonte pour la diriger.";
            return;
        }
        const string mer=houle?"   ·   Grosse houle":"";
        switch (etat) {
        case Invitation:
            e.titre="La veille du phare";
            e.phrase="Clique sur le phare pour prendre la lampe.";
            e.marquer(lentille,Survol,1.4f+.14f*std::sin(temps*3));
            return;
        case Recherche: {
            e.titre="La baleine   ·   "+sur(rang,nuit().cachettes.size())+mer;
            if (depuis<5 && rang==0) e.phrase="Clique dans l’eau pour y poser la lumière. Cherche la baleine.";
            else e.phrase=nuit().cachettes[rang].conseil;
            if (tenue>0) e.marquer(corps,Juste,.9f);
            else if (depuis>(rang==0?7.f:10.f)) {
                if (depuis>16) e.phrase="Clique dans le cercle, là où elle souffle.";
                e.marquer(plan(corps),Piste,1.05f);
            }
            return;
        }
        case Saut:
            e.titre="La baleine   ·   "+sur(rang,nuit().cachettes.size())+mer;
            e.phrase=rang+1<int(nuit().cachettes.size())?"Trouvée ! Elle replonge, suis-la.":"Trouvée ! Maintenant, ramène le canot rouge, La Brise.";
            return;
        case Appel: case Route: {
            const bool dernier=rang==int(nuit().passages.size());
            const P3 but=dernier?quai:nuit().passages[rang].ou+derive(rang);
            e.titre=(dernier?string("Le quai"):nuit().passages[rang].nom)+"   ·   "+sur(rang,nuit().passages.size()+1)+mer;
            if (etat==Appel || !ordre) e.phrase="Clique dans l’eau devant le canot. Il suit la lumière.";
            else if (dernier) e.phrase="Pose la lumière dans le cercle, le long de la jetée.";
            else e.phrase=nuit().passages[rang].conseil;
            e.marquer(but,Arrivee,1+.08f*std::sin(temps*4.1f));
            if (!ordre) e.marquer(bateau+P3{0,0,2.6f},Survol,.85f);
            return;
        }
        case Accostage:
            e.titre="La Brise est à quai";
            e.phrase="L’équipage lance les amarres…";
            return;
        case Fin:
            e.titre=string(meilleur?"Nouveau record !   ":"Tous rentrés   ")+dixieme(int(std::lround(10*chrono))+50*chocs)+
                (chocs?"   ·   "+std::to_string(chocs)+(chocs>1?" chocs":" choc"):"   ·   Sans un choc");
            e.phrase=depuis<SALUT?"La Brise est à quai, et la baleine te dit merci.":
                houle?"Clique sur le phare pour une nuit calme.":"Clique sur le phare pour une nuit de grosse houle.";
            if (depuis>SALUT+1) e.marquer(lentille,Survol,1.2f);
            return;
        }
    }
};
}
std::unique_ptr<Regle> veille() { return std::make_unique<Veille>(); }
}
