#include "Regle.hpp"

namespace escales {
namespace {
// Le poids, le déplacement d’eau et la vitesse viennent de Flottaison.
// On peut amener le canot à la main ou le tirer avec un bout court.
class Traversee final : public Regle {
    enum Type { Plage, Passe, Amarre };
    struct Escale {
        int cle;
        Type type;
        string titre,conseil;
        P3 derive{};
    };
    std::vector<std::vector<Escale>> voyages;
    size_t route=0,etape=0;
    float stable=0,distance=1,appui=0,vitesse=0,charge=0;
    float chrono=0,record=0;
    bool meilleur=false;
    unsigned dernierePrise=0;
    P3 bateau{},debut{},fin{},but{};
    bool tenu=false,hale=false,fini=false,lance=false;
    const Escale& escale() const { return voyages[route][etape]; }
    P3 marque() const {
        const auto& g=escale();
        return centre(g.cle)+g.derive*std::sin(chrono*.93f+2.17f*float(etape));
    }
    static string duree(float t) {
        const auto n=int(std::lround(10.f*std::min(t,99999.f)));
        return std::to_string(n/10)+","+std::to_string(n%10)+" s";
    }
    void lire(const Json& j,const JPAnimationMonde&,const Barque& b) override {
        champs(j,{"minimum","maximum","voyages"});
        debut=position(j["minimum"]);fin=position(j["maximum"]);
        exiger(debut.x<fin.x && debut.y<fin.y && b.disponible(),"Il manque le bassin ou le bateau.");
        exiger(!j["voyages"].l.empty() && j["voyages"].l.size()<=8,"Traversées absentes.");
        for (const auto& v:j["voyages"].l) {
            exiger(!v.l.empty() && v.l.size()<=12,"Traversée incomplète.");
            auto& parcours=voyages.emplace_back();
            for (const auto& g:v.l) {
                champs(g,{"point","type","titre","conseil","derive"});
                const auto& t=g["type"].t;
                exiger(t=="plage" || t=="passe" || t=="amarre","Étape maritime inconnue.");
                const int k=cible(g["point"].t);
                const auto& titre=g["titre"].t;
                const auto& conseil=g["conseil"].t;
                exiger(!titre.empty() && titre.size()<=52 && !conseil.empty() && conseil.size()<=134,
                       "Il manque une consigne.");
                const auto derive=g["derive"].genre==Json::Rien?P3{}:position(g["derive"]);
                const auto& c=cibles[k].centre;
                exiger(c.x-std::abs(derive.x)>=debut.x && c.x+std::abs(derive.x)<=fin.x &&
                       c.y-std::abs(derive.y)>=debut.y && c.y+std::abs(derive.y)<=fin.y &&
                       derive.z==0,"Une marque sort du bassin.");
                parcours.push_back({k,t=="plage"?Plage:t=="passe"?Passe:Amarre,titre,conseil,derive});
            }
        }
    }
    bool selection() const override { return false; }
    bool guider(const Promenade& p,Barque& b,float x,float y,float a) override {
        if (p.pied || p.part>0) return false;
        const auto v=p.vue();
        const auto d=Promenade::rayon(v,x,y,a);
        if (d.z>-.015f) return false;
        P3 ou=v.oeil+d*((debut.z-v.oeil.z)/d.z);
        if (ou.x<debut.x || ou.y<debut.y || ou.x>fin.x || ou.y>fin.y) return false;
        but=ou;
        return b.haler(ou);
    }
    void suivre(Promenade&,const Barque& b,float dt) override {
        const auto& s=b.mobile().etat();
        bateau={s.position[0],s.position[1],s.position[2]};
        appui=s.appui; tenu=b.prise(); hale=b.enRoute();
        vitesse=std::hypot(s.vitesse[0],s.vitesse[1]);
        const bool saisi=b.numeroDePrise()!=dernierePrise;
        dernierePrise=b.numeroDePrise();
        if (fini) {
            if (depuis>.55f && (s.saisi || saisi)) {
                route=std::min(route+1,voyages.size()-1);
                etape=0;charge=stable=chrono=0;
                fini=meilleur=false;lance=true;
                changer();
            }
            return;
        }
        charge=std::max(charge,s.eauABord);
        if (tenu || hale || saisi) lance=true;
        if (lance) chrono+=dt;
        const auto& cible=cibles[escale().cle];
        const P3 ecart=marque()-bateau;
        distance=std::hypot(ecart.x,ecart.y);
        bool proche=distance<cible.rayon;
        const bool flotte=s.immersion>.35f && appui<.19f;
        const auto type=escale().type;
        bool passe=proche && (type==Plage?appui>.33f:flotte);
        if (type==Amarre) passe=passe && !s.saisi && vitesse<.77f;
        stable=passe?stable+dt:0;
        if (lance && stable>=(type==Amarre?.45f:type==Plage?.29f:.06f)) {
            changer();
            stable=0;
            if (etape+1==voyages[route].size()) {
                fini=true;
                if (route && (!record || chrono<record)) { meilleur=record>0;record=chrono; }
            }
            else {
                ++etape;
                commentaire(type==Plage?"Le sable tient la quille. Remets le bateau à flot !":
                    type==Amarre?"Bien amarré. Largue les amarres !":"Passe franchie !",1.3f);
            }
        }
    }
    void decrire(Phase& e,const Promenade& p) const override {
        if (fini) {
            if (route) {
                e.titre=(meilleur?"Nouveau record !   ":"Régate terminée   ")+duree(chrono);
                e.phrase=depuis<3?"Le voilier est à l’abri. Regarde le sillage s’effacer.":
                        "Meilleur temps   "+duree(record)+"   ·   Reprends la voile pour rejouer.";
            } else {
                e.titre=charge<.002f?"Traversée à sec !":"À bon port";
                e.phrase=depuis<3?"Le bateau est à l’abri. Regarde le sillage s’effacer.":
                    "Reprends la voile pour la régate des bouées mouvantes.";
            }
            if (depuis>4 && depuis<10) e.marquer(bateau+P3{0,0,.70f},Piste,.82f);
            return;
        }
        const auto& g=escale();
        const auto& c=cibles[g.cle];
        e.titre=g.titre+"   "+std::to_string(etape+1)+" / "+std::to_string(voyages[route].size());
        if (route) e.titre+="   ·   "+duree(chrono);
        e.phrase=g.conseil;
        if (p.pied && !tenu) e.phrase="Vise la voile et tire-la en regardant autour de toi.";
        else if (g.type==Amarre && distance<c.rayon && tenu) e.phrase="Lâche le bateau. Il doit rester dans le cercle.";
        else if (g.type==Amarre && distance<c.rayon && vitesse>=.77f) e.phrase="Ralentis pour que le bateau reste près du quai.";
        else if (hale && distance<c.rayon && g.type==Amarre) e.phrase="Laisse le cordage se détendre…";
        else if (hale && !route) e.phrase="Le bateau suit la corde. Clique pour changer de cap.";
        else if (std::fmod(depuis,12.f)>7.f && !tenu && !p.pied) e.phrase="Tu peux aussi cliquer dans l’eau ou sur la plage pour le tirer.";
        if (hale && distance>c.rayon) e.marquer(but,Trajet,.53f);
        e.marquer(marque(),stable>0?Juste:Arrivee,1+.085f*std::sin(temps*4.3f));
    }
};
}
std::unique_ptr<Regle> traversee() { return std::make_unique<Traversee>(); }
}
