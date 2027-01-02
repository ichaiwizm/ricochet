#pragma once
#include "Barque.hpp"
#include "CorpsMonde.hpp"
#include "GestesMonde.hpp"
#include "PassageNiveau.hpp"

// L'occupation des chemins est commune au Mac et au PC. Elle suit l'heure de
// la promenade, pas les passes de dessin qui peuvent relire la même image.
class CirculationMonde {
    std::vector<JPPoseGuidee> guidees;
public:
    CorpsMonde habitants;
    PassageNiveau voie;

    bool ouvrir(const JPMonde& e, const char* octets, JPAnimationMonde& jeu) {
        return habitants.ouvrir(e,octets,jeu) && voie.ouvrir(e,octets,jeu);
    }

    void relier(Promenade& p, const GestesMonde& gestes, const Barque& barque) const {
        if (!barque.disponible() && !gestes.barre() && !habitants.disponible() && !voie.disponible()) return;
        p.passage=[this,&gestes,&barque](float x,float y,float r) {
            return gestes.passage(x,y,r) && habitants.passage(x,y,r) && voie.passage(x,y,r) &&
                   (!barque.disponible() || barque.mobile().passage(x,y,r));
        };
    }

    void avancer(double dt, const Promenade& p, const GestesMonde& gestes) {
        if (!voie.disponible()) return;
        const auto& velo=gestes.velo();
        const auto centre=velo.centre();
        const auto ou=velo.enSelle()?centre:p.corps;
        voie.reserver(centre.x,centre.y,velo.enSelle()?0.f:velo.encombrement());
        voie.avancer(dt,ou.x,ou.y,velo.enSelle()?velo.encombrement():Promenade::CORPS,p.pied);
    }

    void placer(double t, const Promenade& p, JPAnimationMonde& jeu, GestesMonde& gestes, Barque& barque) {
        guidees.clear();
        voie.guider(guidees);
        barque.placer(jeu,t,guidees);
        gestes.placer(jeu);
        gestes.prevenir(voie.annonce());
        habitants.placer(t,p,jeu,gestes.enSelle(),gestes.interlocuteur());
        for (size_t i=0;i<habitants.nombre();++i) {
            const auto& q=habitants.pose(i);
            gestes.croiser(int(habitants.numero(i)),{q.x,q.y,q.z});
        }
    }
};
