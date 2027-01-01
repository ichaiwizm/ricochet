#include "Regle.hpp"

namespace escales {
namespace {
// Le même arbre entraîne toutes les roues, y compris au ralenti, à l’arrêt et en marche arrière.
class Constellations final : public Regle {
    enum Etat { Invitation, Montrer, Relier, Reprendre, Dessin, Final } etat=Invitation;
    struct Figure { string nom; std::vector<int> points; };
    std::vector<Figure> figures;
    int pivot=-1,verso=-1,manche=0,faits=0,erreurs=0,mode=0;
    float elan=0,vitesse=0;
    double arbre=0;
    bool inverse=false;
    const Figure& figure() const { return figures[manche]; }
    int point(int k) const {
        const auto& v=figure().points;
        return v[mode==1?int(v.size())-1-k:k];
    }
    float battement() const { return erreurs>=2 ? 1.12f : mode==1?.65f:.86f; }
    bool face(const Promenade& p) const { return devant(cibles[pivot],p.vue()); }
    void vers(Etat e) {
        changer(); etat=e;
        if (e==Montrer) faits=0;
    }
    void lire(const Json& j,const JPAnimationMonde& jeu,const Barque&) override {
        champs(j,{"depart","revers","figures"});
        pivot=cible(j["depart"].t); verso=cible(j["revers"].t);
        for (const auto& c:cibles)
            exiger(c.pose>=0 && jeu.parPose[c.pose] && jeu.animations[jeu.parPose[c.pose]-1].nombre>0,
                    "Il faut un mouvement mécanique sur chaque axe.");
        exiger(!j["figures"].l.empty() && j["figures"].l.size()<=12,"Figures attendues.");
        for (const auto& f:j["figures"].l) {
            champs(f,{"nom","ordre"});
            Figure v{f["nom"].t,{}};
            exiger(!v.nom.empty() && v.nom.size()<=48 && f["ordre"].l.size()>=2 &&
                f["ordre"].l.size()<=12,"Figure incomplète.");
            for (const auto& a:f["ordre"].l) {
                int i=cible(a.t);
                exiger(i!=verso && (v.points.empty() || v.points.back()!=i),"Axe impossible.");
                v.points.push_back(i);
            }
            figures.push_back(v);
        }
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        // Le visiteur peut aller voir le balancier sans perdre la série.
        if (etat==Montrer && (!face(p) || (p.part>0 && p.part<1))) depuis=0;
        const float fin=.54f+figure().points.size()*battement();
        if (etat==Montrer && depuis>=fin) vers(Relier);
        if (etat==Reprendre && depuis>=1.05f) vers(Montrer);
        if (etat==Dessin && depuis>=2.15f) {
            if (manche+1==int(figures.size())) vers(Final);
            else { ++manche;vers(Montrer); }
        }
        elan*=std::exp(-dt*3);
        float cibleV=(etat==Final ? 2.f : etat==Dessin ? 5.f : etat==Relier ? .18f : .8f)+elan;
        if (etat==Reprendre) cibleV=0;
        vitesse+=(cibleV-vitesse)*(1-std::exp(-dt*7));
        arbre+=dt*vitesse*(inverse?-1:1);
    }
    void placer(JPAnimationMonde& j) const override {
        for (int i=0;i<int(cibles.size());++i) if (i!=verso) rejouer(j,i,arbre);
    }
    bool touche(int i,Promenade& p) override {
        if (i<0) return false;
        if (i==verso) {
            inverse=!inverse;
            commentaire(inverse?"Le temps remonte. Regarde les roues de l’autre côté.":"Les roues tournent de nouveau à l’endroit.",3,i,true);
            elan=4;
            return true;
        }
        if (!face(p)) return false;
        if (etat==Invitation || etat==Final) {
            if (etat==Final) mode=1-mode;
            manche=erreurs=0;
            elan=3.5f;vers(Montrer);return true;
        }
        if (etat!=Relier) return true;
        if (i==point(faits)) {
            ++faits;inactif=0;elan=4;
            if (faits==int(figure().points.size())) vers(Dessin);
        } else {
            ++erreurs;
            vers(Reprendre);
            commentaire("Une étoile s’est échappée. Regarde encore…",1.04f,i);
        }
        return true;
    }
    void decrire(Phase& e,const Promenade& p) const override {
        if (!face(p)) {
            e.titre="Au revers";
            e.phrase=inverse?"Touche le balancier pour remettre le temps à l’endroit.":"Touche le balancier pour faire reculer le temps.";
            if (devant(cibles[verso],p.vue())) e.marquer(centre(verso),Piste,.86f);
            return;
        }
        if (etat==Invitation) {
            e.titre="Le ciel mécanique";
            e.phrase=p.pied?"Vise une roue et clique pour allumer les étoiles.":"Clique sur une roue et retiens l’ordre des étoiles.";
            e.marquer(centre(pivot),Etincelle,1.05f+.10f*std::sin(temps*4));
            return;
        }
        const int n=int(figure().points.size());
        e.titre=figure().nom+"   "+std::to_string(manche+1)+" / "+std::to_string(figures.size());
        if (etat==Montrer) {
            int k=int(std::floor((depuis-.32f)/battement()));
            e.phrase=k<0 ? "Retiens l’ordre des étoiles…" : "Retiens l’ordre des étoiles…   "+std::to_string(std::min(k+1,n))+" / "+std::to_string(n);
            if (k>=0 && k<n) {
                float f=(depuis-.32f)/battement()-k;
                if (f<.9f) e.marquer(centre(point(k)),Etincelle,1.35f+.47f*std::sin(pi*f/.9f));
            }
        } else if (etat==Relier || etat==Dessin || etat==Final) {
            if (etat==Relier) {
                e.phrase="À toi de toucher les roues dans le même ordre.   "+std::to_string(faits)+" / "+std::to_string(n);
                if (inactif>(mode?14.f:9.f)) {
                    e.marquer(centre(point(faits)),Piste,.88f+.10f*std::sin(temps*5));
                    e.phrase="Une piste… continue par cette roue.";
                }
            } else if (etat==Dessin) e.phrase="La constellation est complète !";
            else {
                if (mode) e.titre=erreurs==0?"Sans faute à rebours !":"Ciel à rebours";
                else e.titre=erreurs==0?"Sans faute !":"Ciel complet";
                if (depuis<6 && inverse) e.phrase="Au dos, touche le balancier pour remettre le temps à l’endroit.";
                else if (depuis<6 && !mode) e.phrase="Retourne l’horloge pour trouver le secret du balancier.";
                else e.phrase=mode?"Touche une roue pour retrouver les premières étoiles.":
                    "Touche une roue pour jouer les figures à rebours.";
            }
            for (int k=0;k<faits && (etat!=Final || depuis<6);++k)
                e.marquer(centre(point(k)),etat==Relier?Juste:Etincelle,etat==Relier?.72f:1.04f,k>0);
        }
    }
};
}
std::unique_ptr<Regle> constellations() { return std::make_unique<Constellations>(); }
}
