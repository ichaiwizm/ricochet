#include "Regle.hpp"
#include <array>

namespace escales {
namespace {
// Le vent du large porte des pétales jusqu'aux clochettes de la boutique.
// Chaque clochette a sa couleur, chaque pétale aussi. Cliquer sur la bonne clochette
// au moment où il touche le verre sonne sa note et allume un lampion.
// La mélodie se rejoue ensuite toute seule, puis les étoiles se comptent.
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
    P3 photo{};
    Promenade::Orbite cadre{};
    int numero=0, parfaites=0, suivante=0, tours=0, serie=0, note=0, voeu=-1;
    std::vector<int> etoiles;                   // la meilleure note de chaque air
    bool meilleur=false;
    float temps_=0, vif=1;
    bool premiere=true, suspendu=false, travelling=false;
    static constexpr float VOL=2.5f, MARGE=.34f, JUSTE=.17f, PRELUDE=3.1f;

    const Air& air() const { return airs[numero]; }
    float instant(int n) const { return PRELUDE+air().notes[n].quand/vif; }
    int allumees() const { return int(std::count(sorts.begin(),sorts.end(),Touchee)); }

    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"cloches","languettes","petales","ampoules","brise","cadre","photo","airs"});
        photo=position(j["photo"]);
        auto piece=[&](const Json& x) {
            const int i=cible(x.t);
            exiger(cibles[i].mobile && cibles[i].pose>=0 && m.parPose[cibles[i].pose],"Pièce mobile attendue.");
            return i;
        };
        exiger(j["cloches"].l.size()==3 && j["languettes"].l.size()==3,"Trois clochettes attendues.");
        for (int i=0;i<3;++i) { cloches[i]=piece(j["cloches"].l[i]);languettes[i]=piece(j["languettes"].l[i]); }
        for (auto& x:j["petales"].l) petales.push_back(piece(x));
        for (auto& x:j["ampoules"].l) ampoules.push_back(piece(x));
        exiger(petales.size()>=6 && petales.size()<=24 && petales.size()%3==0 && ampoules.size()>=6 && ampoules.size()<=24,"Pétales ou ampoules absents.");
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
        etoiles.assign(airs.size(),0);
        remettre();
    }
    void remettre() {
        sorts.assign(ampoules.size(),Attendue);
        ages.assign(ampoules.size(),0.f);
        temps_=0;parfaites=suivante=serie=note=0;suspendu=meilleur=false;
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
    // Le clic choisit la clochette la plus proche sur la largeur de l'image : inutile de viser le verre.
    bool guider(const Promenade& p,Barque&,float x,float y,float a) override {
        if (p.pied || p.part>.02f) return false;
        const auto v=p.vue();
        const auto d=Promenade::rayon(v,x,y,a);
        float mieux=-2;
        for (int k=0;k<3;++k) {
            const P3 q=unite(centre(cloches[k])-v.oeil);
            // L'écart de hauteur ne compte presque pas, seule la colonne importe.
            const float u=produit(d,v.droite)/produit(d,v.devant)-produit(q,v.droite)/produit(q,v.devant);
            if (-std::abs(u)>mieux || !k) { mieux=-std::abs(u);voeu=k; }
        }
        return true;
    }
    static P3 unite(P3 a) { return a*(1/std::max(1e-6f,std::sqrt(produit(a,a)))); }
    bool touche(int,Promenade&) override { return false; }
    void choisir(int k,Promenade& p) {
        inactif=0;
        if (etat==Invitation) { tinter(k);commencer(p);return; }
        // Pendant que la brise rejoue, on l'accompagne comme on veut.
        if (etat==Ecoute) { tinter(k);return; }
        if (etat==Repos) {
            if (depuis<1.6f) { tinter(k);return; }
            if (note) { if (++numero==int(airs.size())) { numero=0;++tours;vif=std::min(1.35f,1+.12f*tours); } }
            tinter(k);
            commencer(p);
            return;
        }
        frapper(k);
    }
    void frapper(int k) {
        static constexpr const char* NOMS[3]={"Pas celle-ci : la bleue !","Pas celle-ci : la rose !","Pas celle-ci : la jaune !"};
        tinter(k);
        int n=-1,autre=-1;
        for (int i=0;i<int(sorts.size());++i) if (sorts[i]==Attendue) {
            const float e=std::abs(temps_-instant(i));
            if (air().notes[i].cloche==k) { if (n<0 || e<std::abs(temps_-instant(n))) n=i; }
            else if (e<=MARGE && (autre<0 || e<std::abs(temps_-instant(autre)))) autre=i;
        }
        const float e=n<0?9:temps_-instant(n);
        if (std::abs(e)>MARGE) {
            if (autre>=0) { serie=0;commentaire(NOMS[air().notes[autre].cloche],1.1f,cloches[k],false); }
            else if (e<0 && e>-1.2f) commentaire("Un peu trop tôt. Attends que le pétale touche le verre.",1.1f);
            return;
        }
        const bool juste=std::abs(e)<=JUSTE || suspendu;
        sorts[n]=Touchee;ages[n]=0;
        suspendu=premiere=false;
        if (juste) ++parfaites;
        ++serie;
        commentaire(serie>=4?std::to_string(serie)+" notes d’affilée !":juste?"En plein dans la note !":
                    e<0?"Un peu tôt, mais ça sonne.":"Un peu tard, mais ça sonne.",.6f,cloches[k],true);
    }
    // Une étoile pour un air reconnaissable, deux sans rien perdre, trois si presque tout est juste.
    int compter() const {
        const int n=allumees(),tout=int(sorts.size());
        return n*4<tout*3?0:n<tout?1:parfaites*6<tout*5?2:3;
    }
    P3 repos(int i) const { return cibles[i].centre; }
    bool admis(int i,const Promenade& p) const override {
        if (p.pied) return false;
        for (int k=0;k<3;++k) if (i==cloches[k] || i==languettes[k]) return true;
        return false;
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        for (auto& e:elans) e+=dt;
        if (voeu>=0) choisir(std::exchange(voeu,-1),p);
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
                    sorts[k]=Manquee;ages[k]=0;serie=0;
                    commentaire("Raté, il s’envole. Clique quand le pétale touche le verre.",1.1f,cloches[air().notes[k].cloche],false);
                }
            }
            if (temps_>instant(int(sorts.size())-1)+1.8f) { etat=Ecoute;changer();temps_=0;suivante=0;note=compter();
                // On recule pour voir danser les pétales.
                p.but.distance=1.9f*cadre.distance;p.but.hauteur=cadre.hauteur+.06f; }
        } else if (etat==Ecoute) {
            // La brise rejoue seule les notes gagnées. Celles qui manquent laissent un silence.
            temps_+=dt;
            const auto& l=air().notes;
            while (suivante<int(l.size()) && temps_>=.9f+(l[suivante].quand-l[0].quand)/(vif*1.25f)) {
                if (sorts[suivante]==Touchee) { tinter(l[suivante].cloche);ages[suivante]=0; }
                ++suivante;
            }
            for (auto& a:ages) a+=dt;
            // Sans une seule note, il n'y a rien à rejouer.
            const bool muet=!allumees();
            if (muet?temps_>1.5f:suivante==int(l.size()) && temps_>1.9f+(l.back().quand-l[0].quand)/(vif*1.25f)) { etat=Repos;changer();meilleur=etoiles[numero] && note>etoiles[numero];etoiles[numero]=std::max(etoiles[numero],note); }
        } else for (auto& a:ages) a+=dt;
    }

    // Les pétales sont rangés par couleur : chaque note prend le suivant de sa clochette.
    size_t petale(int n) const {
        const int k=air().notes[n].cloche,par=int(petales.size())/3;
        int rang=0;
        for (int i=0;i<n;++i) rang+=air().notes[i].cloche==k;
        return size_t(k*par+rang%par);
    }
    P3 souffle(int n,float u) const {
        // Un arc venu de la mer, qui se resserre vers le verre.
        const P3 but=cibles[cloches[air().notes[n].cloche]].centre+P3{.0f,-.2f,-.03f};
        const float k=1-u;
        // Chacun arrive un peu au large de sa clochette, pour que sa colonne se lise de loin.
        const P3 large=brise[1]+P3{.75f*(but.x-brise[1].x),0,0};
        P3 q=brise[0]*(k*k)+large*(2*k*u)+but*(u*u);
        const float ample=.3f*k;
        q.z+=ample*std::sin(u*7+n*1.7f);
        q.y+=ample*.6f*std::cos(u*6+n*2.1f);
        return q;
    }
    void animer(Barque&,JPAnimationMonde& j,double t) override {
        j.avancer(t);
        for (int k=0;k<3;++k) {
            const float a=.5f*std::exp(-1.5f*elans[k])*std::sin(6.4f*elans[k]);
            if (elans[k]>5) continue;
            deplacer(j,cloches[k],{},0,a*.35f,a);
            deplacer(j,languettes[k],{},0,a*.35f,a*1.15f);
        }
        for (size_t k=0;k<ampoules.size();++k)
            if (lueurs[k]<.5f) deplacer(j,ampoules[k],{0,0,-9});
        if (etat==Jeu) for (int n=0;n<int(sorts.size());++n) {
            const float u=1-(instant(n)-temps_)/VOL;
            if (u<=0 || (sorts[n]!=Attendue && ages[n]>1.5f)) continue;
            const size_t k=petale(n);
            P3 q;float tourne=temps_*2.6f+n,penche=.5f*std::sin(temps_*3.1f+n);
            if (sorts[n]==Attendue) {
                q=souffle(n,std::min(1.f,u));
                if (suspendu) q.z+=.012f*std::sin(temps*5);
            } else {
                const float a=ages[n];
                q=souffle(n,1);
                if (sorts[n]==Touchee) q=q+P3{.7f*a+.9f*a*a,-.3f*a,.5f*a+.8f*a*a};      // emporté vers le ciel
                else q=q+P3{.22f*a+.05f*std::sin(a*9),-.1f*a,-.35f*a-.62f*a*a};            // il tombe au pied du comptoir
                tourne+=a*4;
            }
            const auto& b=j.poses[cibles[petales[k]].pose].base;
            deplacer(j,petales[k],q-P3{b.x,b.y,b.z},tourne,penche,.4f*std::cos(temps_*2.3f+n));
        }
        danser(j);
    }
    // Après un air réussi, tous les pétales dansent autour du portique.
    void danser(JPAnimationMonde& j) const {
        if (!note || (etat!=Ecoute && etat!=Repos)) return;
        const float monte=etat==Ecoute?doux(depuis/1.5f):1;
        const P3 o=(cibles[cloches[0]].centre+cibles[cloches[2]].centre)*.5f;
        for (size_t k=0;k<petales.size();++k) {
            const float a=temps*(.55f+.05f*float(k%4))+float(k)*2.4f,r=1.9f+.35f*std::sin(temps*.7f+float(k));
            const P3 q=o+P3{r*std::cos(a),.9f*std::sin(a),.15f+.75f*std::sin(temps*.9f+float(k)*1.7f)-3*(1-monte)};
            const auto& b=j.poses[cibles[petales[k]].pose].base;
            deplacer(j,petales[k],q-P3{b.x,b.y,b.z},a*2,.6f*std::sin(temps*2+float(k)),.4f*std::cos(temps*1.7f+float(k)));
        }
    }
    std::vector<int>* souvenirs() override { return &etoiles; }
    int plafond() const override { return 3; }
    void decrire(Phase& e,const Promenade& p) const override {
        if (p.pied) {
            e.titre="Les carillons d’été";
            e.phrase="La brise t’attend au portique. Remonte pour jouer.";
            return;
        }
        if (etat==Invitation) {
            e.titre="Les carillons d’été";
            // Au retour, l'accueil rappelle les étoiles déjà gagnées.
            int gagnees=0;for (int n:etoiles) gagnees+=n;
            if (gagnees) e.titre+="   ·   "+std::to_string(gagnees)+(gagnees>1?" étoiles sur ":" étoile sur ")+std::to_string(3*airs.size());
            e.phrase="Trois clochettes, trois couleurs, un vent de mer. Clique pour les faire chanter.";
            e.marquer(centre(cloches[1]),Survol,2.2f+.2f*std::sin(temps*3));
            return;
        }
        const string n=std::to_string(allumees())+" / "+std::to_string(sorts.size());
        e.titre=air().nom+"   ·   "+n+" lampions";
        if (etat==Ecoute) { e.phrase=note?"Écoute… la brise rejoue ton air.":allumees()?"Écoute… il manque des notes à l’air.":"Silence… aucune clochette n’a tinté.";return; }
        if (etat==Repos) {
            const int tout=int(sorts.size());
            e.titre=(meilleur?string("Nouveau record !"):air().nom)+"   ·   "+n+" lampions"+
                    (parfaites?"   ·   "+std::to_string(parfaites)+(parfaites>1?" notes parfaites":" note parfaite"):"");
            // Une carte postale du portique, avec ses étoiles dans la marge.
            e.marquer(photo,Photo,11.f*(.5f+.5f*doux(depuis/.25f)));
            e.marquer(photo,Etoiles,std::clamp((depuis-.5f)/.3f,0.f,float(note)));
            e.phrase=!note?"Il fait encore sombre. Clique pour rejouer cet air.":
                     note==1?"Allume les "+std::to_string(tout)+" lampions pour la deuxième étoile. Clique pour l’air suivant.":
                     note==2?std::to_string((tout*5+5)/6)+" notes parfaites donnent la troisième étoile. Clique pour l’air suivant.":
                     numero+1<int(airs.size())?"Trois étoiles ! Clique pour l’air suivant.":"Trois étoiles ! Clique pour un vent plus fort.";
            return;
        }
        e.phrase=suspendu?"Maintenant ! Clique sur la clochette bleue.":
                 premiere?"Un pétale bleu arrive de la mer, vers la clochette bleue.":
                 "Clique sur la clochette du pétale, quand il touche le verre.";
        // L'anneau se resserre sur le verre à mesure que le pétale approche.
        for (int k=0,vus=0;k<int(sorts.size()) && vus<2;++k) if (sorts[k]==Attendue) {
            const float reste=instant(k)-temps_;
            if (reste>1.1f) break;
            e.marquer(repos(cloches[air().notes[k].cloche]),std::abs(reste)<=JUSTE?Arrivee:Viseur,1.7f+2.2f*std::max(0.f,reste));
            ++vus;
        }
    }
};
}
std::unique_ptr<Regle> carillon() { return std::make_unique<Carillon>(); }
}
