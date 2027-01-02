#include "Regle.hpp"

namespace escales {
namespace {
// Un cliché retient l'heure exacte et la position choisie par le joueur.
// Aucun fichier de capture, aucun accès au disque ou à un album personnel.
class Album final : public Regle {
    struct Vue {
        string nom;
        int point;
        double instant;
        P3 centre;
        float recul;
        Promenade::Orbite photo{};
    };
    enum Etat { Invitation, Reglage, Tirage, Lecture } etat=Invitation;
    std::vector<std::vector<Vue>> albums;
    std::vector<int> records;
    int astre=-1, album=0, rang=0, prises=0, parfaites=0, pages=0;
    double heure=0, depart=0;
    bool marche=false, aide=false, parfaite=false;
    const std::vector<Vue>& vues() const { return albums[album]; }
    const Vue& vue() const { return vues()[rang]; }
    bool dernierCliche() const { return prises==int(vues().size()); }
    P3 milieu() const { return entre(centre(vue().point),centre(astre),.5f); }

    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"astre","albums"});
        astre=cible(j["astre"].t);
        const int pose=cibles[astre].pose;
        exiger(pose>=0 && m.parPose[pose] && (m.poses[pose].flaque&2u) &&
               m.suite.ambiance==JPVille && m.suite.cycle==180,"Astre absent du ciel.");
        exiger(!j["albums"].l.empty() && j["albums"].l.size()<=4,"Aucun album.");
        for (auto& l:j["albums"].l) {
            exiger(l.l.size()>=2 && l.l.size()<=9,"Album incomplet.");
            auto& vues=albums.emplace_back();
            for (auto& f:l.l) {
                champs(f,{"nom","dessus","instant","centre","recul"});
                int i=cible(f["dessus"].t);
                const auto h=f["instant"].n, r=f["recul"].n;
                exiger(i!=astre && !f["nom"].t.empty() && f["nom"].t.size()<=45 &&
                       h>0 && h<180 && r>25 && r<400,"Vue hors de la ville.");
                // Le ciel ne montre la comète qu'entre le crépuscule et l'aube (voir jpAplats).
                const double ciel=jpHeureCiel(h);
                exiger(ciel>=65 && ciel<=146,"La comète ne se voit pas à cette heure.");
                vues.push_back({f["nom"].t,i,h,position(f["centre"]),float(r)});
            }
        }
        records.assign(albums.size(),0);
    }
    void animer(Barque&,JPAnimationMonde& m,double t) override {
        if (etat==Invitation || marche) heure=t;
        else heure=depart+(vue().instant-depart)*doux(depuis/1.35f);
        m.avancer(heure);
    }
    void suivre(Promenade& p,const Barque&,float dt) override {
        if (marche && !p.pied) {
            depart=std::fmod(heure,180.);
            changer();
        }
        marche=p.pied;
        if (!marche && etat==Reglage && retour>0 && net(p)) retour=0;
        // Le sujet ne quitte jamais l'image : la vue le rattrape doucement.
        if (!marche && etat==Reglage && depuis>1.32f) {
            const auto v=p.vue();
            const P3 d=centre(vue().point)-v.oeil;
            const float z=std::max(.01f,produit(d,v.devant)),k=1/(std::tan(v.champ*.5f)*z);
            if (std::abs(produit(d,v.droite)*k)>1.05f || std::abs(produit(d,v.haut)*k)>.72f)
                p.but.cible=entre(p.but.cible,milieu(),1-std::exp(-2.4f*dt));
        }
    }
    void ouvrir(Promenade& p) {
        rang=prises=parfaites=pages=0;
        etat=Reglage;aide=false;cadrer(p);
    }
    void cadrer(Promenade& p) {
        changer();
        depart=std::fmod(heure,180.);
        p.but.cible=vue().centre;
        p.but.distance=vue().recul;
    }
    // Aligner deux points par parallaxe, quel que soit le zoom. Vu depuis
    // le côté opposé de la tour, la comète peut passer derrière le faîte.
    float erreur(const Promenade& p,float& da,float& dh) const {
        P3 a=centre(astre), b=centre(vue().point);
        P3 d=a-b;
        if (d.z<0) d=d*(-1.f);
        da=std::remainder(std::atan2(d.y,d.x)-p.orbite.azimut,2*pi);
        dh=std::atan2(d.z,std::hypot(d.x,d.y))-p.orbite.hauteur;
        // La caméra peut être décentrée par le joueur : mesurer l'écart
        // de l'image réelle, et non le seul écart en angles.
        const auto v=p.vue();
        P3 x=a-v.oeil,y=b-v.oeil;
        x=x*(1.f/std::max(.01f,produit(x,v.devant)));
        y=y*(1.f/std::max(.01f,produit(y,v.devant)));
        return Promenade::norme(x-y)/std::tan(v.champ*.5f)*.5f;
    }
    float tolerance() const { return prises==0?.045f:prises==1?.036f:.029f; }
    bool net(const Promenade& p) const {
        float a,h;
        return depuis>=1.32f && erreur(p,a,h)<tolerance();
    }
    bool admis(int i,const Promenade& p) const override {
        return !p.pied && (i==astre || (etat!=Invitation && i==vue().point));
    }
    void viser(Promenade& p,float a,float h) {
        // Un clic sur le cadre donne un petit coup de pouce sur un axe.
        // Si l'on a perdu le ciel en zoomant, il remet aussi le sujet en vue.
        aide=true;
        p.but.cible=milieu();
        p.but.distance=vue().recul;
        const float k=std::max(std::abs(a),std::abs(h));
        const float f=std::min(1.f,.34f/std::max(.001f,k));
        p.but.azimut=p.orbite.azimut+a*f;
        p.but.hauteur=std::clamp(p.orbite.hauteur+h*f,.1f,1.45f);
    }
    bool touche(int i,Promenade& p) override {
        if (p.pied || p.part>.02f) return false;
        if (etat==Invitation) {
            if (i<0) return false;
            ouvrir(p);return true;
        }
        if (etat==Tirage || etat==Lecture) {
            if (depuis<.52f) return true;
            bruit("tourne",{},true);
            if (etat==Lecture && ++pages==int(vues().size())) {
                album=(album+1)%int(albums.size());
                ouvrir(p);return true;
            }
            rang=(rang+1)%int(vues().size());
            if (dernierCliche() && etat!=Lecture) { etat=Lecture;pages=0; }
            else if (etat!=Lecture) etat=Reglage;
            aide=false;cadrer(p);
            if (etat==Lecture) {
                auto q=vue().photo;
                q.azimut=p.orbite.azimut+std::remainder(q.azimut-p.orbite.azimut,2*pi);
                p.but=q;
            }
            return true;
        }
        if (depuis<1.32f) return true;
        float a,h;
        const float e=erreur(p,a,h);
        if (e>=tolerance()) {
            viser(p,a,h);
            commentaire("Le cadre se rapproche. Glisse pour ajuster ou clique encore.",1.55f);
            return true;
        }
        // Le tirage garde l'angle du joueur, recentré sur ce qu'il a visé.
        p.but=p.orbite;
        p.but.cible=milieu();
        p.but.distance=std::min(p.orbite.distance,vue().recul)*.8f;
        albums[album][rang].photo=p.but;
        ++prises;
        parfaite=!aide && e<.018f;
        if (parfaite) ++parfaites;
        records[album]=std::max(records[album],parfaites);
        etat=Tirage;
        changer();
        depart=heure;
        return true;
    }
    void decrire(Phase& e,const Promenade& p) const override {
        e.titre="L’album du lac";
        if (p.pied) {
            e.phrase="Regarde le ciel depuis la rue. Remonte pour cadrer la comète.";
            return;
        }
        if (etat==Invitation) {
            e.phrase="Clique sur la comète pour commencer ton album.";
            e.marquer(centre(astre),Viseur,1.45f+.12f*std::sin(temps*3));
            return;
        }
        string compte=std::to_string(rang+1)+" / "+std::to_string(vues().size());
        e.titre=vue().nom+"   ·   "+compte;
        if (etat==Tirage || etat==Lecture) {
            // Le cadre se referme comme un obturateur, puis la photo sort sur son carton.
            if (etat==Tirage && depuis<.26f) e.marquer(centre(astre),Cadre,1.55f+5.2f*doux(depuis/.26f));
            else if (etat==Tirage || depuis>1.1f) e.marquer(milieu(),Photo,15);
            if (etat==Lecture) e.phrase=pages+1<int(vues().size())?"Clique pour tourner la page.":"Dernière page. Clique pour ouvrir un nouvel album.";
            else if (!dernierCliche()) {
                e.phrase=parfaite?"Photo parfaite, en plein centre ! Clique pour le prochain ciel.":
                    aide?"Photo prise avec le coup de pouce. Clique pour le prochain ciel.":
                         "Photo prise ! Clique pour passer au prochain ciel.";
            }
            else {
                e.titre="Album complet   ·   "+std::to_string(parfaites)+(parfaites>1?" parfaites":" parfaite")+
                    " sur "+std::to_string(vues().size())+(records[album]>parfaites?"   ·   Record "+std::to_string(records[album]):"");
                e.phrase=parfaites==int(vues().size())?"Tous les ciels en plein centre, bravo ! Clique pour feuilleter.":
                    parfaites?"Clique pour feuilleter tes photos.":
                    "Clique pour feuilleter. En glissant seul, vise le plein centre.";
            }
            return;
        }
        if (depuis<1.32f) { e.phrase="La lumière change au-dessus du lac…";return; }
        bool fin=net(p);
        e.marquer(centre(vue().point),fin?Cadre:Viseur,1.55f);
        e.preserver=vue().point;
        if (fin) e.phrase="La comète est dans le cadre. Clique pour la saisir !";
        else {
            e.marquer(centre(astre),Survol,1.05f+.1f*std::sin(temps*3));
            float a,h;
            erreur(p,a,h);
            if (inactif<3.8f) e.phrase="Glisse la maquette pour amener la comète dans le cadre.";
            else if (inactif>8) e.phrase="Clique pour rapprocher le cadre, ou glisse pour viser seul.";
            else if (std::abs(a)>std::abs(h)) e.phrase=a>0?"Glisse vers la gauche.":"Glisse vers la droite.";
            else e.phrase=h>0?"Glisse vers le bas.":"Glisse vers le haut.";
        }
    }
};
}
std::unique_ptr<Regle> album() { return std::make_unique<Album>(); }
}
