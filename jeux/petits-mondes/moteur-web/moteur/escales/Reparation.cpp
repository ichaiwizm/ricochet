#include "Regle.hpp"
#include <array>

namespace escales {
namespace {
// Deux pièces à retrouver, deux pneus à gonfler au manomètre, puis la grande
// roue de l’enseigne rouvre l’atelier. Tous les gestes tiennent en un clic.
class Reparation final : public Regle {
    struct Pneu { float bars, debit; bool avant; };
    enum Etat { Depart, Recherche, Serrage, Gonflage, Enseigne, Ouvert, Defi, Resultat } etat=Depart;
    std::vector<Pneu> reparation, defi;
    std::vector<P3> route;
    std::vector<float> reperes;     // distance parcourue par la roue à chaque point
    std::array<int,5> panneaux{}, planches{};
    std::vector<float> chutes;
    std::array<float,5> sols{};     // à quel moment chaque planche touche le sol
    P3 clou{}, cache{}, pose{};
    int velo=-1,roue=-1,cle=-1,gonfleur=-1,aiguille=-1,dos=-1,secteur=-1,embleme=-1,ecriteau=-1,lumiere=-1,pneus=-1;
    std::array<int,3> tuyaux{};
    Promenade::Orbite devanture{}, manometre{};
    int rang=0,coups=0,score=0,record=0,elans=0,reussites=0;
    float bars=0,cadran=0,cible_=0,arret=10,ouvertDepuis=0,rouvert=0,tour=0,rotation=0;
    float ageRoue=-1,ageCle=-1,affaisseAvant=1,affaisseArriere=1,eclat=10,pression=0;
    bool air=false,fuite=false,bonneMesure=false;
    bool travelling=false;
    Promenade::Orbite vue{},pas{};
    static constexpr float TOLERANCE=.25f, COURSE=2.72f, TRAJET=3.4f;
    static constexpr float PAR_BAR=2*pi/9;

    const std::vector<Pneu>& serie() const { return etat==Defi?defi:reparation; }
    const Pneu& pneu() const { return serie()[std::min(rang,int(serie().size())-1)]; }
    bool roueLa() const { return ageRoue>=TRAJET; }
    bool cleLa() const { return ageCle>=1.15f; }
    bool gonfle() const { return etat==Gonflage || etat==Defi; }
    static string nombre(float v) {
        const int n=int(std::round(v*10));
        return std::to_string(n/10)+","+std::to_string(n%10);
    }
    static string lesBars(float v) { return nombre(v)+(v<1.95f?" bar":" bars"); }
    static Promenade::Orbite orbite(const Json& j) {
        champs(j,{"centre","angle","hauteur","recul"});
        Promenade::Orbite o{position(j["centre"]),float(j["angle"].n)*pi/180,float(j["hauteur"].n)*pi/180,float(j["recul"].n)};
        exiger(std::abs(o.azimut)<=2*pi && o.hauteur>=.1f && o.hauteur<1.4f && o.distance>=9 && o.distance<80,"Cadrage incorrect.");
        return o;
    }
    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"clou","route","cache","pose_cle","devanture","manometre","pneus","defi"});
        auto piece=[&](const char* nom) {
            const int i=cible(nom);
            exiger(cibles[i].mobile,"Pièce mobile attendue.");
            return i;
        };
        velo=piece("velo");roue=piece("roue");cle=piece("cle");aiguille=piece("aiguille");dos=piece("aiguille-dos");
        secteur=piece("secteur");embleme=piece("embleme");ecriteau=piece("ecriteau");lumiere=piece("lumiere");
        tuyaux={piece("tuyau-repos"),piece("tuyau-avant"),piece("tuyau-arriere")};
        gonfleur=cible("borne");pneus=cible("pneus");
        for (int i=0;i<5;++i) {
            panneaux[i]=piece(("panneau-"+std::to_string(i)).c_str());
            planches[i]=piece(("planche-"+std::to_string(i)).c_str());
        }
        clou=position(j["clou"]);cache=position(j["cache"]);pose=position(j["pose_cle"]);
        exiger(j["route"].l.size()>=3 && j["route"].l.size()<=16,"Chemin de la roue absent.");
        route.push_back(clou);
        for (const auto& p:j["route"].l) route.push_back(position(p));
        const auto& b=m.poses[cibles[roue].pose].base;
        route.push_back({b.x,b.y,b.z});
        reperes.push_back(0);
        for (size_t i=1;i<route.size();++i) {
            const auto d=Promenade::norme(route[i]-route[i-1]);
            exiger(d>.02f,"Deux points confondus sur le chemin.");
            reperes.push_back(reperes.back()+d);
        }
        devanture=orbite(j["devanture"]);manometre=orbite(j["manometre"]);
        for (auto [nom,liste]:{std::pair{"pneus",&reparation},std::pair{"defi",&defi}}) {
            exiger(j[nom].l.size()>=2 && j[nom].l.size()<=9,"Pneus absents.");
            for (const auto& f:j[nom].l) {
                champs(f,{"bars","debit","avant"});
                Pneu v{float(f["bars"].n),float(f["debit"].n),f["avant"].b};
                exiger(v.bars>=1 && v.bars<=5.5f && v.debit>.3f && v.debit<5,"Pression incorrecte.");
                liste->push_back(v);
            }
        }
        chutes.assign(5,-1.f);
        for (int i=0;i<5;++i) {
            exiger(cibles[planches[i]].pose>=0,"Planche absente.");
            sols[i]=.3f+dureeChute(m.poses[cibles[planches[i]].pose].base.z,i);
        }
    }
    void regarder(const Promenade& p,Promenade::Orbite o) {
        vue=o;
        vue.azimut=p.orbite.azimut+std::remainder(o.azimut-p.orbite.azimut,2*pi);
        travelling=!p.pied;
        pas=p.but;
    }
    void filmer(Promenade& p,float dt) {
        if (!travelling) return;
        // La main reprend la caméra dès qu’elle la touche.
        const auto& b=p.but;
        if (p.pied || std::abs(b.azimut-pas.azimut)+std::abs(b.hauteur-pas.hauteur)+
                std::abs(b.distance-pas.distance)*.1f+Promenade::norme(b.cible-pas.cible)>1e-3f) { travelling=false;return; }
        const float k=1-std::exp(-2.4f*dt);
        p.but.azimut+=(vue.azimut-b.azimut)*k;
        p.but.hauteur+=(vue.hauteur-b.hauteur)*k;
        p.but.distance+=(vue.distance-b.distance)*k;
        p.but.cible=entre(b.cible,vue.cible,k);
        pas=p.but;
        if (std::abs(vue.azimut-b.azimut)<.004f && std::abs(vue.distance-b.distance)<.04f) travelling=false;
    }
    void brancher() {
        bars=0;coups=0;air=fuite=false;arret=10;
        cible_=pneu().bars;
        (pneu().avant?affaisseAvant:affaisseArriere)=1;
        changer();
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        filmer(p,dt);
        eclat+=dt;arret+=dt;
        if (ageRoue>=0) ageRoue+=dt;
        if (ageCle>=0) ageCle+=dt;
        for (size_t k=0;k<chutes.size();++k) if (chutes[k]>-1) {
            // La planche quitte le mur, puis touche le sol.
            const float avant=chutes[k];
            chutes[k]+=dt;
            if (avant<sols[k] && chutes[k]>=sols[k]) bruit("tombe",centre(planches[k]));
        }
        if (etat==Recherche && roueLa() && cleLa()) { etat=Serrage;changer();bruit("serre",centre(velo)); }
        if (etat==Serrage && depuis>1.75f) {
            etat=Gonflage;rang=0;brancher();
            regarder(p,manometre);
        }
        if (gonfle()) gonfler(p,dt);
        // L’aiguille a un peu de masse : elle dépasse à peine puis se pose.
        // Petits pas : sur une machine lente, un seul grand pas la ferait osciller sans fin.
        for (int n=std::max(1,int(std::ceil(dt*120))),k=0;k<n;++k) {
            pression+=(150*(bars-cadran)-17*pression)*dt/float(n);
            cadran+=pression*dt/float(n);
        }
        rotation=std::max(elans>=3?.55f:0.f,rotation-dt*(1.1f+.34f*rotation));
        tour=std::fmod(tour+rotation*dt,2*pi);
        const float but=elans/3.f;
        rouvert+=std::min(but-rouvert,dt*.29f);
        if (etat==Enseigne && elans==3 && rouvert>.995f) { etat=Ouvert;ouvertDepuis=0;changer();bruit("termine",centre(velo)); }
        if (etat>=Ouvert) ouvertDepuis+=dt;
    }
    void gonfler(Promenade& p,float dt) {
        float& creux=pneu().avant?affaisseAvant:affaisseArriere;
        if (air) {
            bars+=pneu().debit*dt*doux(arret/.22f);
            if (bars>5.9f) { bars=5.9f;air=false;arret=0; }
            creux=std::min(creux,1-borne(bars/cible_));
            return;
        }
        if (fuite) {
            const float bas=std::max(0.f,cible_-1.4f);
            bars=std::max(bas,bars-dt*2.6f);
            if (bars<=bas) { fuite=false;changer(); }
            return;
        }
        if (bonneMesure) {
            if (eclat<1.25f) return;
            bonneMesure=false;
            if (++rang<int(serie().size())) { brancher();return; }
            if (etat==Gonflage) { etat=Enseigne;changer();regarder(p,devanture); }
            else { etat=Resultat;record=std::max(record,score);changer();regarder(p,devanture); }
            bars=0;
            return;
        }
        if (coups && arret>.4f && arret-dt<=.4f) {
            const float e=bars-cible_;
            if (e>TOLERANCE) { fuite=true;changer(); }
            else if (e>=-TOLERANCE) {
                bonneMesure=true;eclat=0;creux=0;
                bruit("juste",centre(velo));
                const int n=coups==1 && std::abs(e)<=.1f?3:coups==1?2:1;
                if (etat==Defi) score+=n;
                else if (coups==1) ++reussites;
                changer();
            } else inactif=0;
        }
    }
    bool admis(int i,const Promenade&) const override {
        if (i==roue) return etat<=Recherche && ageRoue<0;
        if (i==cle) return etat<=Recherche && ageCle<0;
        if (i==velo) return etat<=Recherche || gonfle();
        if (i==gonfleur) return etat!=Enseigne && etat!=Serrage;
        if (i==embleme) return etat>=Enseigne && !gonfle();
        return i==pneus && !gonfle();
    }
    void elan() { rotation=std::min(13.f,rotation+5.2f); }
    bool touche(int i,Promenade& p) override {
        if (gonfle()) {
            if (fuite || bonneMesure || (!air && arret<.45f) || depuis<.35f) return true;
            air=!air;arret=0;inactif=0;
            if (air) ++coups;
            return true;
        }
        if (i<0) return false;
        if (i==pneus) { commentaire("Ceux-là ont déjà fait trois fois le tour du monde.",2.6f);return true; }
        if (etat<=Recherche) {
            if (i==roue) { ageRoue=0;regarder(p,devanture);etat=Recherche;changer();return true; }
            if (i==cle) { ageCle=0;etat=Recherche;changer();return true; }
            if (i==gonfleur) { commentaire("D’abord la roue, ensuite de l’air !",2.2f);etat=Recherche;return true; }
            if (i==velo) {
                if (etat==Depart) { etat=Recherche;changer(); }
                else commentaire(roueLa()?"La roue est là. Il manque la grande clé pour la serrer.":
                    "La fourche est vide. Où est passée la roue avant ?",2.4f);
                return true;
            }
            return false;
        }
        if (i==embleme) {
            if (etat==Enseigne) {
                if (elans>=3 || (elans && depuis<.25f)) return true;
                elan();
                for (int k=elans*2;k<std::min(5,elans*2+2);++k) chutes[k]=-.28f*(k-elans*2);
                ++elans;changer();
            } else elan();
            return true;
        }
        if (i==gonfleur && (etat==Ouvert || etat==Resultat)) {
            if (depuis<.5f) return true;
            etat=Defi;rang=score=0;brancher();regarder(p,manometre);
            return true;
        }
        return false;
    }
    P3 surRoute(float metres) const {
        size_t i=1;
        while (i+1<route.size() && reperes[i]<metres) ++i;
        const auto a=route[i>1?i-2:0],b=route[i-1],c=route[i],d=route[std::min(i+1,route.size()-1)];
        const float t=borne((metres-reperes[i-1])/(reperes[i]-reperes[i-1]));
        if (i==1) return entre(b,c,t);      // la chute le long du mur reste droite
        return {jpMouvement::courbe(a.x,b.x,c.x,d.x,t,false),jpMouvement::courbe(a.y,b.y,c.y,d.y,t,false),entre(b,c,t).z};
    }
    void cacher(JPAnimationMonde& j,int i) const { deplacer(j,i,cache); }
    void poserRoue(JPAnimationMonde& j) const {
        const auto& m=j.poses[cibles[roue].pose];
        const P3 ici{m.base.x,m.base.y,m.base.z};
        const float base=std::atan2(m.s,m.c);
        if (ageRoue<0) {
            deplacer(j,roue,clou-ici,pi/2-base,0,.35f);
            return;
        }
        if (roueLa()) { deplacer(j,roue,{0,0,-.032f*affaisseAvant});return; }
        // Une chute et deux rebonds, puis elle roule seule jusqu’à la fourche.
        constexpr float chute=.72f;
        if (ageRoue<chute) {
            const float t=ageRoue/.36f,h=clou.z-route[1].z;
            const float z=t<1?h*(1-t*t):.17f*std::abs(std::sin(pi*(t-1)))*(2-t);
            P3 p=entre(clou,route[1],borne(t));p.z=route[1].z+z;
            deplacer(j,roue,p-ici,pi/2-base,0,.35f);
            return;
        }
        const float u=(ageRoue-chute)/(TRAJET-chute);
        const float s=u*u*(3-2*u)*.45f+u*.55f;
        const float total=reperes.back()-reperes[1],metres=reperes[1]+total*s;
        const P3 p=surRoute(metres),d=surRoute(metres+.03f)-surRoute(metres-.03f);
        float cap=std::atan2(d.y,d.x)-base;
        cap=std::remainder(cap,2*pi)*doux((1-u)*9);
        cap+=(-pi/2-base-cap)*(1-doux(u/.12f));
        deplacer(j,roue,p-ici+P3{0,0,-.032f*doux((u-.9f)*10)},cap,0,.35f+(metres-reperes[1])/.345f);
    }
    void poserCle(JPAnimationMonde& j) const {
        if (ageCle<0) return;
        const auto& b=j.poses[cibles[cle].pose].base;
        const P3 depart{b.x,b.y,b.z};
        P3 sol=pose;
        const auto& r=j.poses[cibles[roue].pose].base;
        const P3 axe{r.x,r.y-.14f,r.z};
        if (etat==Serrage) {
            const float u=depuis;
            const float k=doux(u/.35f)*doux((1.75f-u)/.35f);
            P3 p=entre(sol,axe,k);
            // L’œil reste sur l’écrou et le manche tourne autour de lui.
            const float a=-2.4f*pi*doux((u-.35f)/1.05f);
            p=p+P3{.27f*std::cos(a)*k,0,-.27f*std::sin(a)*k};
            deplacer(j,cle,p-depart,-std::atan2(j.poses[cibles[cle].pose].s,j.poses[cibles[cle].pose].c)*k,pi/2*k,a*k);
            return;
        }
        const float u=borne(ageCle/1.15f);
        P3 p=entre(depart,sol,doux(u));
        p.z+=1.35f*4*u*(1-u)*.6f;
        deplacer(j,cle,p-depart,2*pi*doux(u)+.5f*u);
    }
    void placer(JPAnimationMonde& j) const override {
        poserRoue(j);
        poserCle(j);
        const bool monte=roueLa();
        float a=-.032f*(monte?affaisseAvant:.55f), r=-.032f*affaisseArriere;
        // Le cadre ressent chaque bouffée d’air.
        if (air) (pneu().avant?a:r)+=.0035f*std::sin(temps*31);
        const float saut=eclat<.5f && etat>=Gonflage?.05f*std::sin(pi*eclat/.5f):0;
        deplacer(j,velo,{0,0,(a+r)*.5f+saut},0,0,(r-a)/1.15f);
        if (monte && saut>0) deplacer(j,roue,{0,0,saut});
        const float frisson=air?.012f*std::sin(temps*47):0;
        deplacer(j,aiguille,{},0,0,cadran*PAR_BAR+frisson);
        deplacer(j,dos,{},0,0,-cadran*PAR_BAR-frisson);
        const bool jauge=gonfle();
        if (jauge) deplacer(j,secteur,{},0,0,cible_*PAR_BAR);
        else cacher(j,secteur);
        const int branche=jauge?(pneu().avant?1:2):0;
        for (int i=0;i<3;++i) if (i!=branche) cacher(j,tuyaux[i]);
        deplacer(j,embleme,{},0,0,tour);
        for (int i=0;i<5;++i) {
            poserPanneau(j,i);
            poserPlanche(j,i);
        }
        const float allume=doux(ouvertDepuis/.2f-.5f);
        if (etat<Ouvert || allume<.5f || (ouvertDepuis>.34f && ouvertDepuis<.43f)) deplacer(j,lumiere,{0,3.5f,-1.35f});
        if (etat>=Ouvert) {
            const float u=ouvertDepuis-.55f;
            const float v=doux(u/.7f);
            deplacer(j,ecriteau,{},pi*v+.42f*std::sin(u*5.2f)*std::exp(-1.1f*std::max(0.f,u))*borne(u*3));
        }
    }
    // Un rail vertical, un quart de cercle, puis le plafond de l’atelier.
    void poserPanneau(JPAnimationMonde& j,int i) const {
        const float z0=j.poses[cibles[panneaux[i]].pose].base.z;
        constexpr float haut=2.33f,rayon=.3f,quart=rayon*pi/2;
        const float u=rouvert;
        float s=z0+COURSE*u;
        if (etat==Enseigne && u<elans/3.f-.01f) s+=.006f*std::sin(temps*41+i);
        float y=0,z=s,a=0;
        if (s>haut) {
            a=std::min(pi/2,(s-haut)/rayon);
            y=rayon*(1-std::cos(a))+std::max(0.f,s-haut-quart);
            z=haut+rayon*std::sin(a);
        }
        deplacer(j,panneaux[i],{0,y,z-z0},0,-a);
    }
    static float pile(int i) { return .035f+.06f*i; }
    static float dureeChute(float z,int i) { return std::sqrt(2*std::max(0.f,z-pile(i))/9.81f); }
    void poserPlanche(JPAnimationMonde& j,int i) const {
        if (chutes[i]<=-1) return;
        const float t=std::max(0.f,chutes[i]);
        const auto& b=j.poses[cibles[planches[i]].pose].base;
        // Le bout gauche lâche, la planche pivote, tombe puis s’allonge sur la pile.
        static constexpr float pente[5]={.3413f,-.4727f,-1.1261f,.5583f,.0868f};
        const float z=pile(i);
        const float pivot=doux(t/.32f)*.3f*(i%2?-1:1);
        const float u=std::max(0.f,t-.3f),sol=dureeChute(b.z,i);
        const float f=borne(u/sol),rebond=u>sol?.09f*std::abs(std::sin((u-sol)*11))*std::exp(-7*(u-sol)):0;
        const float couche=doux(f*1.05f);
        P3 d{-.1f*i*couche+.2f*couche,(-.98f-b.y+.05f*std::sin(i*2.3f))*couche,(z-b.z)*f*f+rebond};
        deplacer(j,planches[i],d,std::atan(pente[i])*couche+.06f*std::sin(i*3.1f)*couche,pi/2*couche,pivot*(1-couche));
    }
    bool coteGauche(const Promenade& p) const { return std::cos(p.orbite.azimut-pi)>.35f; }
    void decrire(Phase& e,const Promenade& p) const override {
        const float souffle=.10f*std::sin(temps*4.2f);
        if (etat==Depart) {
            e.titre="L’atelier est fermé";
            e.phrase="Clique sur le vélo. Il lui manque quelque chose.";
            e.marquer(centre(velo)+P3{.3f,0,.2f},Survol,1.2f+souffle);
            return;
        }
        if (etat==Recherche) {
            const int trouves=(ageRoue>=0)+(ageCle>=0);
            e.titre="Réparer le vélo   ·   "+std::to_string(trouves)+" / 2 pièces";
            if (ageRoue>=0 && !roueLa()) { e.phrase="La voilà qui file toute seule vers le vélo !";return; }
            if (ageRoue>=0) {
                e.phrase=inactif>7?"Regarde sur les caisses, à droite de la borne.":"Il faut la grande clé rouge pour serrer la roue.";
                if (inactif>13) e.marquer(centre(cle),Survol,.9f+souffle);
                return;
            }
            const bool cote=coteGauche(p);
            if (inactif<7) e.phrase=ageCle>=0?"La clé est là. Retrouve maintenant la roue avant.":
                "Retrouve la roue avant et la grande clé rouge.";
            else if (p.pied) e.phrase="Longe l’atelier par la gauche et regarde le mur.";
            else e.phrase=cote?"La roue est pendue au mur, entre les deux fenêtres.":"Glisse vers la droite pour voir le côté de l’atelier.";
            if (cote && inactif>11) e.marquer(centre(roue),Survol,1+souffle);
            return;
        }
        if (etat==Serrage) { e.titre="Réparer le vélo   ·   2 / 2 pièces";e.phrase="Un bon tour de clé…";return; }
        if (gonfle()) {
            const string n=std::to_string(rang+1)+" / "+std::to_string(serie().size());
            e.titre=(etat==Defi?"Défi   ·   "+n:string(pneu().avant?"Pneu avant":"Pneu arrière")+"   ·   "+n)+
                "   ·   "+lesBars(bars);
            if (etat==Defi) e.titre+="   ·   "+std::to_string(score)+(score>1?" points":" point");
            if (bonneMesure) {
                e.phrase=coups==1 && std::abs(bars-cible_)<=.1f?"En plein milieu, du premier coup !":
                    coups==1?"Dans le vert du premier coup !":"Dans le vert !";
                e.marquer(centre(gonfleur)+P3{0,0,.62f},Juste,.9f);
            } else if (fuite) e.phrase="Trop d’air ! Pschhh… il se dégonfle un peu.";
            else if (air) e.phrase="Clique pour couper l’air dans la zone verte.";
            else if (coups && bars>.05f) e.phrase=bars<cible_?"Encore un peu. Clique pour rouvrir l’air.":"Clique pour rouvrir l’air.";
            else e.phrase="Clique pour ouvrir l’air, puis coupe quand l’aiguille est dans le vert.";
            return;
        }
        if (etat==Enseigne) {
            e.titre="Rouvrir l’atelier   ·   "+std::to_string(elans)+" / 3";
            e.phrase=elans==0?"Le vélo est prêt ! Lance la grande roue de l’enseigne.":
                elans<3?"Le rideau monte ! Encore un élan.":"Ça tourne…";
            if (elans<3) e.marquer(centre(embleme),Survol,1.35f+souffle);
            return;
        }
        if (etat==Ouvert) {
            e.titre="L’atelier est ouvert !";
            e.phrase=depuis<4?(reussites==2?"Deux pneus, deux coups. Le quartier roule à nouveau.":"Le quartier roule à nouveau."):
                "Clique sur la borne pour le défi des "+std::to_string(defi.size())+" pneus.";
        } else {
            e.titre="Défi terminé   ·   "+std::to_string(score)+" / "+std::to_string(3*defi.size())+
                "   ·   Record "+std::to_string(record);
            e.phrase=score==int(3*defi.size())?"Main d’or ! Clique sur la borne pour rejouer.":
                "Vise le milieu du vert. Clique sur la borne pour rejouer.";
        }
        if (depuis>4) e.marquer(centre(gonfleur)+P3{0,0,.5f},Survol,1.1f+souffle);
    }
};
}
std::unique_ptr<Regle> reparation() { return std::make_unique<Reparation>(); }
}
