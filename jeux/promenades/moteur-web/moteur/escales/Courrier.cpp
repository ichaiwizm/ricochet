#include "Regle.hpp"

namespace escales {
namespace {
// Une devinette désigne une pièce. L’objet trouvé donne la prochaine adresse.
// Les plis ne quittent leur place que le temps de les regarder ou de les porter.
class Courrier final : public Regle {
    struct Lettre { int piece; string adresse,indice; };
    struct Tour { string nom,fin; std::vector<Lettre> lettres; };
    std::vector<Tour> tours;
    int numero=0,etape=0,avion=-1,chat=-1,messager=-1,boite=-1,carte=-1;
    int anime=-1,essais=0;
    float age=10,vol=10,attente=0;
    bool fini=false;
    float salut=0;
    const Tour& tour() const { return tours[numero]; }
    const Lettre& lettre() const { return tour().lettres[etape]; }
    void lire(const Json& j,const JPAnimationMonde&,const Barque&) override {
        champs(j,{"avion","chat","messager","boite","carte","tournees"});
        avion=cible(j["avion"].t);chat=cible(j["chat"].t);
        messager=cible(j["messager"].t);boite=cible(j["boite"].t);
        carte=cible(j["carte"].t);
        for (auto k:{avion,chat,messager,boite,carte}) exiger(cibles[k].mobile,"Pièce mobile attendue.");
        exiger(!j["tournees"].l.empty() && j["tournees"].l.size()<=12,"Courrier absent.");
        for (const auto& t:j["tournees"].l) {
            champs(t,{"nom","fin","lettres"});
            Tour v{t["nom"].t,t["fin"].t,{}};
            exiger(!v.nom.empty() && v.nom.size()<=48 && !v.fin.empty() && v.fin.size()<=144 &&
                !t["lettres"].l.empty() && t["lettres"].l.size()<=16,"Tournée incomplète.");
            for (const auto& a:t["lettres"].l) {
                champs(a,{"pour","adresse","indice"});
                Lettre l{cible(a["pour"].t),a["adresse"].t,a["indice"].t};
                exiger(!l.adresse.empty() && l.adresse.size()<=144 && !l.indice.empty() &&
                    l.indice.size()<=144,"Il manque une adresse ou un indice.");
                v.lettres.push_back(l);
            }
            tours.push_back(v);
        }
    }
    void suivre(Promenade&,const Barque&,float dt) override {
        age+=dt;vol+=dt;attente=std::max(0.f,attente-dt);
    }
    bool touche(int i,Promenade& p) override {
        if (attente>0) return false;
        if (i<0) {
            if (fini || devant(cibles[lettre().piece],p.vue())) return false;
            commentaire(p.pied?"Passe de l’autre côté du bureau.":"Glisse pour regarder de l’autre côté.",2);
            return true;
        }
        if (fini) {
            if (i!=boite && i!=messager && i!=avion) {
                commentaire("La prochaine tournée part de la boîte rouge.",2);
                return true;
            }
            numero=(numero+1)%int(tours.size());
            etape=essais=0;fini=false;changer();attente=.3f;
            return true;
        }
        if (i!=lettre().piece) {
            ++essais;
            commentaire(lettre().indice,2.4f);
            if (i!=avion || vol>=4.2f) { anime=i;age=0;salut=0; }
            return true;
        }
        changer();essais=0;age=0;anime=i;salut=0;
        if (i==avion) vol=0;
        if (etape+1==int(tour().lettres.size())) {
            fini=true;vol=0;attente=2.2f;
            // Une petite figurine saute sur son socle et vient saluer la personne qui la regarde.
            const auto v=p.vue().oeil-cibles[messager].centre;
            if (i==messager) salut=std::atan2(v.x,-v.y);
        } else {
            ++etape;attente=i==avion?.85f:.38f;
            if (p.pied && !devant(cibles[lettre().piece],p.vue()))
                commentaire("Fais le tour de la carte. Regarde aussi derrière !",2.4f);
        }
        return true;
    }
    void placer(JPAnimationMonde& j) const override {
        // À l’échelle de la figurine, le petit soulèvement se lit aussi dans le panier.
        deplacer(j,chat,{0,0,.005f*(1-std::cos(temps*2.7f))},0,0,.009f*std::sin(temps*2.7f));
        if (age<1.6f && anime>=0 && cibles[anime].mobile) {
            const float u=age/1.6f,s=std::sin(pi*u),a=std::sin(2*pi*u)*s;
            if (anime==messager) {
                const float v=doux(u*3)*doux((1-u)*3);
                const float bond=std::abs(std::sin(pi*borne(u<.5f?u*3:(1-u)*3)));
                deplacer(j,messager,{0,0,.12f*bond},salut*v+.14f*a,0,.038f*bond);
            } else if (anime==chat) deplacer(j,chat,{0,0,.035f*s},-.22f*s,.045f*a);
            else if (anime==boite) deplacer(j,boite,{},.16f*a);
            else if (anime==carte) deplacer(j,carte,{0,0,.035f*s},.16f*a,-.07f*s);
            else if (anime!=avion || vol>=4.2f) deplacer(j,anime,{0,0,.32f*s},.48f*a,-.64f*s,.09f*a);
        }
        if (vol<4.2f) {
            // Le pli décolle vers le visiteur, vire autour de Milo, rase le phare
            // et se repose sur le paquet. Sa tangente commande le nez et l’inclinaison.
            static constexpr P3 tour[]={{0,0,0},{.52f,-1.03f,.88f},{1.68f,-1.57f,1.34f},
                {3.46f,-.79f,1.04f},{3.47f,.93f,1.1f},{1.8f,1.83f,1.31f},
                {.05f,1.73f,1.17f},{-.77f,.87f,.82f},{-.47f,.32f,.46f},{0,0,0}};
            const float t=vol/4.2f;
            auto place=[](float v) {
                const float f=borne(v)*9;
                const int k=std::min(8,int(f));
                auto axe=[&](float P3::*coord) {
                    return jpMouvement::courbe(tour[std::max(0,k-1)].*coord,tour[k].*coord,
                        tour[k+1].*coord,tour[std::min(9,k+2)].*coord,f-k,false);
                };
                return P3{axe(&P3::x),axe(&P3::y),axe(&P3::z)};
            };
            const P3 d=place(t+.01f)-place(t-.01f);
            const auto& base=j.poses[cibles[avion].pose];
            const float part=doux(t*12)*doux((1-t)*9);
            const float cap=std::atan2(d.y,d.x)-std::atan2(base.s,base.c);
            const float tangage=-std::atan2(d.z,std::hypot(d.x,d.y));
            // Le cap rejoint l’orientation de repos par le chemin court à chaque extrémité.
            deplacer(j,avion,place(t),std::remainder(cap,2*pi)*part,.68f*tangage*part,.42f*part);
        }
    }
    void decrire(Phase& e,const Promenade& p) const override {
        if (fini) {
            e.titre=numero+1==int(tours.size())?"Tout le courrier est arrivé !":"Lettre remise";
            e.phrase=depuis<5?tour().fin:numero+1==int(tours.size())?
                "Touche la boîte rouge pour recommencer.":"Touche la boîte rouge pour la prochaine lettre.";
            if (depuis>6 && depuis<12) e.marquer(centre(boite),Etincelle,.74f);
            return;
        }
        e.titre=tour().nom+"   "+std::to_string(etape+1)+" / "+std::to_string(tour().lettres.size());
        const int i=lettre().piece;
        const bool cache=!devant(cibles[i],p.vue());
        if (!cache) e.preserver=i;
        // L’adresse revient toujours, même quand on a pris le temps de faire le tour.
        e.phrase=std::fmod(inactif,15.f)>9 || essais>1 ? lettre().indice : lettre().adresse;
        if (cache && inactif>4) {
            if (p.pied) e.phrase="Passe de l’autre côté du bureau pour voir la suite.";
            else if (i==carte) e.phrase="Retourne la carte en faisant tourner le bureau.";
            else if (i==chat) e.phrase="Glisse de côté pour regarder derrière la carte du phare.";
            else e.phrase="Glisse pour faire le tour du bureau.";
        }
        if (!cache && ((etape==0 && numero==0) || inactif>14 || essais>=3)) {
            // Le sceau et ses couleurs doivent rester visibles au centre.
            e.marquer(centre(i),Survol,1.14f+.10f*std::sin(temps*4.6f));
        }
    }
};
}
std::unique_ptr<Regle> courrier() { return std::make_unique<Courrier>(); }
}
