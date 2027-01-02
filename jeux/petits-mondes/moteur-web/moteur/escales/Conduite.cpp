#include "Regle.hpp"

namespace escales {
namespace {
// Le nez de la machine, ses bielles et jusqu'au dernier essieu lisent la
// même distance parcourue. Le téléphérique et les gens gardent leur heure.
class Conduite final : public Regle {
    struct Arret {
        string nom;
        double part;
        float vitesse, frein, marge;
        Promenade::Orbite vue;
    };
    enum Etat { Invitation, Approche, Freinage, Recul, Court, Quai, Fin } etat=Invitation;
    std::vector<Arret> gares;
    std::vector<JPPoseGuidee> rame;
    std::vector<P3> chemin;
    int nez=-1, etape=0, points=0, meilleur=0, gagnees=0;
    // Dans la montagne, personne ne voit la rame : elle file, puis reprend sa marche avant de sortir.
    static constexpr float ENTREE=53, SORTIE=22.5f;
    double longueur=0, frequence=0, decalage=0, metres=0, but=0, retrait=0;
    float vitesse=0, ecart=0, frein=0;
    bool reprise=false, hiver=false, cache=false;
    Promenade::Orbite vue{}, arrivee{};
    bool travelling=false;
    const Arret& arret() const { return gares[etape]; }
    double reste() const { return but-metres; }
    double arreteDans() const { return double(vitesse)*vitesse/(2*frein); }
    double avance() const { return reste()-arreteDans(); }
    float marge() const { return arret().marge*(hiver?.72f:1.f); }
    bool tunnel() const { return etape==int(gares.size())-1 && reste()>SORTIE && reste()<ENTREE; }
    static string etoiles(int n) { return std::to_string(n)+(n>1?" étoiles":" étoile"); }
    static string centimetres(float d) { return std::to_string(int(std::round(std::abs(d)*100)))+" cm"; }
    double horloge(double) const override { return (metres/longueur-decalage)/frequence; }
    float roulement() const override {
        return std::min(1.f,float(std::abs(vitesse)/(longueur*frequence)));
    }
    P3 rail(double x,float h) const {
        double f=x/longueur;
        f=(f-std::floor(f))*chemin.size();
        size_t i=size_t(f);
        return entre(chemin[i%chemin.size()],chemin[(i+1)%chemin.size()],float(f-i))+P3{0,0,h};
    }
    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"machine","voie","departs","arrivee"});
        nez=cible(j["machine"].t);
        for (auto& c:cibles) {
            exiger(c.pose>=0 && m.parPose[c.pose] && m.animations[m.parPose[c.pose]-1].nombre,
                   "Pièce de rame absente ou fixe.");
            rame.push_back({JPUInt(c.pose),{}});
        }
        auto a=m.animations[m.parPose[cibles[nez].pose]-1];
        const auto& g=m.mouvements[a.premier];
        longueur=j["voie"].n;
        frequence=g.cle.y;
        decalage=g.cle.z;
        exiger(g.cle.x==5 && g.a.z>0 && g.a.y>=8 && longueur>70 && longueur<700 &&
               frequence>0 && frequence<1 && decalage>=0 && decalage<1,"Il faut un circuit fermé.");
        for (unsigned i=0;i<unsigned(g.a.y);++i) {
            auto p=m.points[unsigned(g.a.x)+i];
            chemin.push_back({p.x,p.y,p.z});
        }
        metres=longueur*decalage;
        exiger(j["departs"].l.size()>=2 && j["departs"].l.size()<=8,"Gares manquantes.");
        for (auto& f:j["departs"].l) {
            champs(f,{"nom","tour","vitesse","frein","marge","centre","angle","hauteur","recul"});
            Arret b{f["nom"].t,f["tour"].n,float(f["vitesse"].n),float(f["frein"].n),float(f["marge"].n),
                {position(f["centre"]),float(f["angle"].n)*pi/180,float(f["hauteur"].n)*pi/180,float(f["recul"].n)}};
            exiger(b.nom.size() && b.nom.size()<45 && b.part>0 && b.part<1 && b.vitesse>=1 &&
                   b.vitesse<7 && b.frein>.25f && b.frein<6 && b.marge>.1f && b.marge<4 &&
                   b.vue.hauteur>.1f && b.vue.hauteur<1.46f && b.vue.distance>=30 && b.vue.distance<400 &&
                   std::abs(b.vue.azimut)<=2*pi,"Réglage d'arrêt incorrect.");
            gares.push_back(b);
        }
        const auto& f=j["arrivee"];
        champs(f,{"centre","angle","hauteur","recul"});
        arrivee={position(f["centre"]),float(f["angle"].n)*pi/180,float(f["hauteur"].n)*pi/180,float(f["recul"].n)};
        exiger(arrivee.hauteur>.1f && arrivee.hauteur<1.46f && arrivee.distance>=20 && arrivee.distance<400,"Vue d'arrivée incorrecte.");
    }
    void animer(Barque&,JPAnimationMonde& m,double t) override {
        const double s=horloge(t);
        for (auto& r:rame) {
            auto a=m.animations[m.parPose[r.pose]-1];
            r.mouvement=jpInstant(m.mouvements.data()+a.premier,a.nombre,m.points.data(),s,m.poses[a.pose].base.w);
        }
        m.avancer(t,rame);
    }
    void panorama(const Promenade& p,Promenade::Orbite destination) {
        vue=destination;
        vue.azimut=p.orbite.azimut+std::remainder(vue.azimut-p.orbite.azimut,2*pi);
        travelling=true;
    }
    void partir(Promenade& p,bool nouvelArret) {
        if (nouvelArret) {
            but=longueur*(std::floor(metres/longueur)+arret().part);
            if (but<metres+4) but+=longueur;
            reprise=false;
            cache=false;
        }
        frein=arret().frein*(hiver?.82f:1.f);
        panorama(p,arret().vue);
        etat=Approche;changer();
        bruit("part",centre(nez));
    }
    void manquer() {
        etat=Recul;
        retrait=but-9;
        vitesse=0;
        reprise=true;
        changer();
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        if (p.pied || p.part>.02f) { travelling=false;return; }
        if (travelling) {
            float k=1-std::exp(-2.2f*dt);
            p.but.azimut+=(vue.azimut-p.but.azimut)*k;
            p.but.cible=entre(p.but.cible,vue.cible,k);
            p.but.distance+=(vue.distance-p.but.distance)*k;
            p.but.hauteur+=(vue.hauteur-p.but.hauteur)*k;
            if (std::abs(vue.distance-p.but.distance)<.25f && std::abs(vue.azimut-p.but.azimut)<.008f) travelling=false;
        }
        if (etat==Recul) {
            if (depuis<.85f) return;
            vitesse=-std::min({2.95f,-vitesse+dt*2.7f,float(std::sqrt(6*std::max(0.,metres-retrait)))});
            metres+=dt*vitesse;
            if (metres<=retrait+.01) { vitesse=0;etat=Court;changer(); }
            return;
        }
        if (etat==Invitation || etat==Court || etat==Quai || etat==Fin) return;
        if (etat==Approche) {
            float limite=arret().vitesse*(hiver?1.08f:1.f);
            const bool dedans=tunnel();
            if (dedans) limite=std::min(10.f,std::sqrt(limite*limite+7.f*float(reste()-SORTIE)));
            // Le sifflet répond à la sortie, pour préparer le freinage.
            if (cache && !dedans) bruit("part",centre(nez));
            cache=dedans;
            const float v0=vitesse;
            vitesse=std::min(limite,vitesse+dt*(dedans?4.f:reprise?1.05f:1.55f));
            metres+=dt*(v0+vitesse)*.5;
            if (avance() < -marge()-.18 && reste()<16) {
                etat=Freinage;
                changer();
            }
            return;
        }
        if (etat!=Freinage) return;
        const float u=std::min(dt,vitesse/frein);
        metres+=vitesse*u-.5*frein*u*u;
        vitesse=std::max(0.f,vitesse-frein*u);
        if (vitesse>.0001f) return;
        vitesse=0;
        ecart=float(reste());
        if (ecart < -marge()) { manquer();return; }
        if (ecart>marge()) { reprise=true;etat=Court;changer();return; }
        gagnees=reprise?1:std::abs(ecart)<.32f?3:std::abs(ecart)<marge()*.7f?2:1;
        points+=gagnees;
        etat=etape+1==int(gares.size())?Fin:Quai;
        if (etat==Fin) {
            meilleur=std::max(meilleur,points);
            panorama(p,arrivee);
            bruit("juste",centre(nez));
        }
        changer();
    }
    bool admis(int i,const Promenade& p) const override { return !p.pied && (i==nez || etat==Invitation); }
    bool touche(int i,Promenade& p) override {
        if (p.pied || p.part>.02f) return false;
        if (etat==Invitation || etat==Fin) {
            if (i<0 && etat==Invitation) return false;
            if (etat==Fin) {
                if (depuis<.65f) return true;
                hiver=!hiver;
            }
            etape=points=0;
            partir(p,true);
        } else if (etat==Quai) {
            if (depuis<.45f) return true;
            ++etape;partir(p,true);
        } else if (etat==Court) {
            if (depuis>=.36f) partir(p,false);
        } else if (etat==Approche) {
            if (tunnel()) return true;
            if (depuis<.35f || vitesse<.15f) return true;
            etat=Freinage;changer();
        }
        return true;
    }
    void decrire(Phase& e,const Promenade& p) const override {
        const string n=std::to_string(etape+1)+" / "+std::to_string(gares.size());
        e.titre=arret().nom+"   ·   "+n+(hiver?"   ·   Verglas":"");
        P3 train=centre(nez);
        if (p.pied) {
            e.titre="La Sept";
            e.phrase="La rame t’attend. Remonte pour la conduire.";
            return;
        }
        if (etat==Invitation) {
            e.titre="La Sept   ·   "+std::to_string(gares.size())+" arrêts";
            e.phrase="Clique sur le train pour le conduire.";
            e.marquer(train,Survol,1.31f+.12f*std::sin(temps*3));
        } else if (etat==Quai || etat==Fin) {
            if (etat==Fin) {
                e.titre="Terminus   ·   "+etoiles(points)+" sur "+std::to_string(gares.size()*3)+
                    (meilleur>points?"   ·   Record "+std::to_string(meilleur):"");
                e.phrase=depuis<2.6f?"Tout le monde descend ! Le village t’attendait.":
                    hiver?"Clique pour repartir dans la neige fraîche.":"Clique pour recommencer sur le verglas.";
            } else {
                e.titre+="   ·   "+etoiles(gagnees);
                e.phrase=(gagnees==3?"Arrêt parfait, à "+centimetres(ecart)+" !":
                    reprise?"Arrêté à "+centimetres(ecart)+", au deuxième essai.":
                    "Arrêté à "+centimetres(ecart)+". Moins de 32 cm en donne trois.")+" Clique pour repartir.";
            }
            e.marquer(train+P3{0,0,2.4f},Juste,.84f);
        } else if (etat==Recul || etat==Court) {
            e.phrase=etat==Recul?"Trop tard. La rame recule pour reprendre son élan.":
                ecart>0?"Arrêt trop tôt. Clique pour repartir.":"Clique pour retenter le freinage.";
            e.marquer(rail(but,1),Arrivee,1);
        } else if (tunnel() && etat==Approche) {
            e.phrase=reste()>34?"La rame file sous la montagne…":"Elle va sortir à gauche. Prépare-toi à freiner.";
            e.marquer(rail(metres,6),Survol,.8f);
        } else {
            const bool pret=std::abs(avance())<=marge();
            const auto distance=std::to_string(int(std::round(std::max(0.,reste()))))+" m";
            e.titre+="   ·   "+distance;
            if (etat==Freinage) e.phrase=avance()<-marge()?"Trop tard, tu dépasses le signal…":"Freinage en cours…";
            else if (pret) e.phrase="Freine maintenant ! Clique n’importe où.";
            else if (etape==1 && depuis<2.8f) e.phrase="Neige tassée. La rame glisse plus loin.";
            else e.phrase="Clique pour freiner quand l’étoile entre dans le cercle.";
            const P3 rep=rail(but,.9f);
            e.marquer(rep,Arrivee,1.25f);
            e.marquer(rail(metres+arreteDans(),.9f),pret?Juste:Etincelle,.72f);
        }
    }
};
}
std::unique_ptr<Regle> conduite() { return std::make_unique<Conduite>(); }
}
