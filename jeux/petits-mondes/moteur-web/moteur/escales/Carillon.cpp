#include "Regle.hpp"
#include <array>

namespace escales {
namespace {
// Le vent du large porte des pétales jusqu'aux clochettes de la boutique.
// Un clic au moment où le pétale touche le verre fait sonner sa note et allume
// une ampoule de la guirlande. La mélodie se rejoue ensuite toute seule.
class Carillon final : public Regle {
    struct Note { float quand; int cloche; };
    struct Air { string nom; std::vector<Note> notes; };
    enum Etat { Invitation, Jeu, Ecoute, Repos } etat=Invitation;
    enum Sort { Attendue, Touchee, Manquee };
    std::array<int,3> cloches{}, languettes{};
    std::vector<int> petales, ampoules;
    std::vector<Air> airs;
    std::vector<Sort> sorts;
    std::vector<float> ages;                    // temps depuis le contact ou la chute
    std::array<float,3> elans{9,9,9};           // temps depuis le dernier coup sur chaque clochette
    std::vector<float> lueurs;
    std::vector<P3> brise;
    Promenade::Orbite cadre{};
    int numero=0, parfaites=0, record=0, suivante=0, tours=0;
    float temps_=0, vif=1;
    bool premiere=true, suspendu=false, travelling=false;
    static constexpr float VOL=2.5f, MARGE=.34f, JUSTE=.15f, PRELUDE=3.1f;

    const Air& air() const { return airs[numero]; }
    float instant(int n) const { return PRELUDE+air().notes[n].quand/vif; }
    int allumees() const { return int(std::count(sorts.begin(),sorts.end(),Touchee)); }

    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"cloches","languettes","petales","ampoules","brise","cadre","airs"});
        auto piece=[&](const Json& x) {
            const int i=cible(x.t);
            exiger(cibles[i].mobile && cibles[i].pose>=0 && m.parPose[cibles[i].pose],"Pièce mobile attendue.");
            return i;
        };
        exiger(j["cloches"].l.size()==3 && j["languettes"].l.size()==3,"Trois clochettes attendues.");
        for (int i=0;i<3;++i) { cloches[i]=piece(j["cloches"].l[i]);languettes[i]=piece(j["languettes"].l[i]); }
        for (auto& x:j["petales"].l) petales.push_back(piece(x));
        for (auto& x:j["ampoules"].l) ampoules.push_back(piece(x));
        exiger(petales.size()>=6 && petales.size()<=16 && ampoules.size()>=6 && ampoules.size()<=24,"Pétales ou ampoules absents.");
        for (auto& x:j["brise"].l) brise.push_back(position(x));
        exiger(brise.size()==2,"Chemin de la brise incomplet.");
        const auto& c=j["cadre"];
        champs(c,{"centre","angle","hauteur","recul"});
        cadre={position(c["centre"]),float(c["angle"].n*pi/180),float(c["hauteur"].n*pi/180),float(c["recul"].n)};
        exiger(cadre.distance>.5f && cadre.distance<60,"Cadre incorrect.");
        exiger(!j["airs"].l.empty() && j["airs"].l.size()<=8,"Aucune mélodie.");
        for (auto& x:j["airs"].l) {
            champs(x,{"nom","notes"});
            Air a{x["nom"].t,{}};
            exiger(!a.nom.empty() && a.nom.size()<=40 && x["notes"].l.size()==ampoules.size(),"Une note par ampoule.");
            float avant=-1;
            for (auto& n:x["notes"].l) {
                exiger(n.l.size()==2 && n.l[0].genre==Json::Nombre && n.l[1].genre==Json::Nombre,"Note illisible.");
                const float t=float(n.l[0].n);const int k=int(n.l[1].n);
                exiger(t>avant+.3f && t<90 && k>=0 && k<3 && n.l[1].n==k,"Note hors de la mélodie.");
                a.notes.push_back({t,k});avant=t;
            }
            airs.push_back(a);
        }
        lueurs.assign(ampoules.size(),1.f);
        remettre();
    }
    void remettre() {
        sorts.assign(ampoules.size(),Attendue);
        ages.assign(ampoules.size(),0.f);
        temps_=0;parfaites=suivante=0;suspendu=false;
    }
    void commencer(Promenade& p) {
        remettre();
        etat=Jeu;changer();
        p.but=cadre;
        p.but.azimut=p.orbite.azimut+std::remainder(cadre.azimut-p.orbite.azimut,2*pi);
    }
    void tinter(int k) {
        static constexpr const char* NOMS[3]={"note-grave","note-moyenne","note-aigue"};
        elans[k]=0;
        bruit(NOMS[k],centre(cloches[k]));
    }
    bool touche(int i,Promenade& p) override {
        if (p.pied || p.part>.02f) return false;
        if (etat==Invitation) {
            if (i<0) return false;
            tinter(1);
            commencer(p);
            return true;
        }
        if (etat==Ecoute) return true;
        if (etat==Repos) {
            if (depuis<.6f) return true;
            if (allumees()*4>=int(sorts.size())*3) {
                if (++numero==int(airs.size())) { numero=0;++tours;vif=std::min(1.35f,1+.12f*tours); }
            }
            commencer(p);
            return true;
        }
        return frapper(i);
    }
    // Un clic joue le pétale le plus proche du verre. Viser la clochette n'est pas exigé.
    bool frapper(int) {
        int n=-1;
        for (int k=0;k<int(sorts.size());++k) if (sorts[k]==Attendue && (n<0 || std::abs(temps_-instant(k))<std::abs(temps_-instant(n)))) n=k;
        inactif=0;
        if (n<0) return true;
        const float e=temps_-instant(n);
        const int cloche=cloches[air().notes[n].cloche];
        if (std::abs(e)>MARGE) {
            if (e<0 && temps_>1) commentaire("Trop tôt ! Attends que le pétale touche la clochette.",1.1f);
            return true;
        }
        const bool juste=std::abs(e)<=JUSTE || suspendu;
        sorts[n]=Touchee;ages[n]=0;
        suspendu=false;premiere=false;
        if (juste) ++parfaites;
        commentaire(juste?"En plein dans la note !":e<0?"Un peu tôt, mais ça sonne.":"Un peu tard, mais ça sonne.",.6f,cloche,true);
        tinter(air().notes[n].cloche);
        return true;
    }
    P3 repos(int i) const { return cibles[i].centre; }
    bool admis(int i,const Promenade& p) const override {
        if (p.pied) return false;
        for (int k=0;k<3;++k) if (i==cloches[k] || i==languettes[k]) return true;
        return false;
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        for (auto& e:elans) e+=dt;
        for (size_t k=0;k<lueurs.size();++k) {
            // Au départ les ampoules s'éteignent l'une après l'autre, puis chaque note rallume la sienne.
            const bool voulue=etat==Invitation || sorts[k]==Touchee || (etat==Jeu && temps_<.25f+.11f*float(k) && !sorts[k]);
            lueurs[k]+=(float(voulue)-lueurs[k])*(1-std::exp(-14*dt));
        }
        if (p.pied) return;
        if (etat==Jeu) {
            // Le tout premier pétale attend le joueur contre le verre.
            if (premiere && !numero && temps_+dt>=instant(0) && sorts[0]==Attendue) { temps_=instant(0);suspendu=true; }
            else temps_+=dt;
            for (int k=0;k<int(sorts.size());++k) {
                if (sorts[k]!=Attendue) { ages[k]+=dt;continue; }
                if (!suspendu && temps_>instant(k)+MARGE) {
                    sorts[k]=Manquee;ages[k]=0;
                    commentaire("Le pétale est tombé. Clique quand il touche le verre.",1.1f,cloches[air().notes[k].cloche],false);
                }
            }
            if (temps_>instant(int(sorts.size())-1)+1.8f) { etat=Ecoute;changer();temps_=0;suivante=0;record=std::max(record,allumees()); }
        } else if (etat==Ecoute) {
            // La brise rejoue seule les notes gagnées. Celles qui manquent laissent un silence.
            temps_+=dt;
            const auto& l=air().notes;
            while (suivante<int(l.size()) && temps_>=.9f+(l[suivante].quand-l[0].quand)/(vif*1.25f)) {
                if (sorts[suivante]==Touchee) { tinter(l[suivante].cloche);ages[suivante]=0; }
                ++suivante;
            }
            for (auto& a:ages) a+=dt;
            if (suivante==int(l.size()) && temps_>1.9f+(l.back().quand-l[0].quand)/(vif*1.25f)) { etat=Repos;changer(); }
        } else for (auto& a:ages) a+=dt;
    }

    P3 souffle(int n,float u) const {
        // Un arc venu de la mer, qui se resserre vers le verre.
        const P3 but=cibles[cloches[air().notes[n].cloche]].centre+P3{-.05f,-.07f,-.02f};
        const float k=1-u;
        P3 q=brise[0]*(k*k)+brise[1]*(2*k*u)+but*(u*u);
        const float ample=.16f*k;
        q.z+=ample*std::sin(u*7+n*1.7f);
        q.y+=ample*.6f*std::cos(u*6+n*2.1f);
        return q;
    }
    void animer(Barque&,JPAnimationMonde& j,double t) override {
        j.avancer(t);
        for (int k=0;k<3;++k) {
            const float a=.62f*std::exp(-1.5f*elans[k])*std::sin(8.2f*elans[k]);
            if (elans[k]>5) continue;
            deplacer(j,cloches[k],{},0,a*.35f,a);
            deplacer(j,languettes[k],{},0,a*.35f,a*1.15f);
        }
        for (size_t k=0;k<ampoules.size();++k)
            if (lueurs[k]<.5f) deplacer(j,ampoules[k],{0,0,-9});
        if (etat==Jeu) for (int n=0;n<int(sorts.size());++n) {
            const float u=1-(instant(n)-temps_)/VOL;
            if (u<=0 || (sorts[n]!=Attendue && ages[n]>1.5f)) continue;
            const size_t k=size_t(n)%petales.size();
            P3 q;float tourne=temps_*2.6f+n,penche=.5f*std::sin(temps_*3.1f+n);
            if (sorts[n]==Attendue) {
                q=souffle(n,std::min(1.f,u));
                if (suspendu) q.z+=.012f*std::sin(temps*5);
            } else {
                const float a=ages[n];
                q=souffle(n,1);
                if (sorts[n]==Touchee) q=q+P3{.5f*a+.9f*a*a,-.25f*a,.42f*a+.5f*a*a};      // emporté vers le ciel
                else q=q+P3{.22f*a+.05f*std::sin(a*9),-.1f*a,-.35f*a-.62f*a*a};            // il tombe au pied du comptoir
                tourne+=a*4;
            }
            const auto& b=j.poses[cibles[petales[k]].pose].base;
            deplacer(j,petales[k],q-P3{b.x,b.y,b.z},tourne,penche,.4f*std::cos(temps_*2.3f+n));
        }
    }
    void decrire(Phase& e,const Promenade& p) const override {
        if (p.pied) {
            e.titre="Les carillons d’été";
            e.phrase=etat==Invitation?"Remonte et clique sur une clochette pour appeler le vent.":"La brise t’attend. Remonte pour jouer.";
            return;
        }
        if (etat==Invitation) {
            e.titre="Les carillons d’été";
            e.phrase="Clique sur une clochette de verre pour appeler le vent de la mer.";
            e.marquer(centre(cloches[1]),Survol,1.2f+.14f*std::sin(temps*3));
            return;
        }
        const string n=std::to_string(allumees())+" / "+std::to_string(sorts.size());
        e.titre=air().nom+"   ·   "+n+" lampes";
        if (etat==Ecoute) { e.phrase="Écoute… la brise rejoue ta mélodie.";return; }
        if (etat==Repos) {
            const bool tout=allumees()==int(sorts.size());
            const bool assez=allumees()*4>=int(sorts.size())*3;
            e.titre=(tout?"Toute la guirlande brille":air().nom)+"   ·   "+n+" lampes   ·   "+
                    std::to_string(parfaites)+(parfaites>1?" notes parfaites":" note parfaite");
            e.phrase=!assez?"Il fait encore sombre. Clique pour rejouer cet air.":
                     numero+1<int(airs.size())?"Clique pour l’air suivant, un peu plus vif.":
                     "Tu connais tous les airs. Clique pour un vent plus fort.";
            return;
        }
        e.phrase=suspendu?"Maintenant ! Clique pour faire tinter la clochette.":
                 premiere?"Un pétale arrive de la mer. Clique quand il touchera la clochette.":
                 "Clique quand le pétale touche le verre.";
        // L'anneau se resserre sur le verre à mesure que le pétale approche.
        for (int k=0;k<int(sorts.size());++k) if (sorts[k]==Attendue) {
            const float reste=instant(k)-temps_;
            if (reste>1.25f) break;
            e.marquer(repos(cloches[air().notes[k].cloche]),std::abs(reste)<=JUSTE?Arrivee:Viseur,1.15f+1.5f*std::max(0.f,reste));
            if (reste>.45f) break;
        }
    }
};
}
std::unique_ptr<Regle> carillon() { return std::make_unique<Carillon>(); }
}
