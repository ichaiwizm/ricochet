#include "Regle.hpp"

namespace escales {
namespace {
constexpr float MISE=1.35f;          // la ville tourne et la lumière change avant chaque photo
constexpr float ECART=22;            // la comète passe devant le lieu, à cette distance, en mètres
constexpr float SILENCE=.9f;         // le ciel vide entre deux passages
constexpr float BORD=.1f, BIEN=.05f, CENTRE=.024f;   // écarts pour une, deux et trois étoiles, en parts de l'image
constexpr double SOIR=62, AUBE=146;  // la comète se voit entre les deux

// La comète traverse le ciel au-dessus d'un lieu. Tourner la ville la garde dans le cadre,
// cliquer au bon moment fait la photo. Chaque photo retient l'heure, l'angle et la place de la comète.
// Aucun fichier de capture, aucun accès au disque ou à un album personnel.
class Album final : public Regle {
    struct Vue {
        string nom;
        int point;
        double instant;
        P3 centre;
        float recul, azimut, hauteur, allure;   // allure : mètres par seconde, négative vers la gauche
        // La meilleure photo prise ici.
        int note=0;
        Promenade::Orbite photo{};
        double heure=0;
        float passage=0;
    };
    struct Place { P3 ou; float cap, echelle; };
    enum Etat { Invitation, Reglage, Tirage, Fin } etat=Invitation;
    std::vector<std::vector<Vue>> albums;
    std::vector<int> records, eclats;
    int astre=-1, album=0, rang=0, note=0, sonnees=0;
    double heure=0, depart=0, decalage=0, rebrousse=-1, rive=0;
    bool marche=false, reprise=false;
    Vue& vue() { return albums[album][rang]; }
    const Vue& vue() const { return albums[album][rang]; }
    int combien() const { return int(albums[album].size()); }
    int total() const { int n=0; for (auto& v:albums[album]) n+=v.note; return n; }

    void lire(const Json& j,const JPAnimationMonde& m,const Barque&) override {
        champs(j,{"astre","eclats","albums"});
        auto celeste=[&](const string& nom) {
            const int i=cible(nom),pose=cibles[i].pose;
            exiger(pose>=0 && m.parPose[pose] && (m.poses[pose].flaque&2u),"Astre absent du ciel.");
            return i;
        };
        astre=celeste(j["astre"].t);
        for (auto& e:j["eclats"].l) eclats.push_back(celeste(e.t));
        exiger(m.suite.ambiance==JPVille && m.suite.cycle==180,"Ce ciel n'a pas de comète.");
        exiger(!j["albums"].l.empty() && j["albums"].l.size()<=4,"Aucun album.");
        for (auto& l:j["albums"].l) {
            exiger(l.l.size()>=2 && l.l.size()<=9,"Album incomplet.");
            auto& vues=albums.emplace_back();
            for (auto& f:l.l) {
                champs(f,{"nom","dessus","instant","centre","recul","azimut","hauteur","allure"});
                int i=cible(f["dessus"].t);
                const auto h=f["instant"].n, r=f["recul"].n, a=f["azimut"].n, s=f["hauteur"].n, v=f["allure"].n;
                exiger(i!=astre && !f["nom"].t.empty() && f["nom"].t.size()<=45 && h>0 && h<180 && r>25 && r<400 &&
                       std::abs(a)<=180 && s>=15 && s<=45 && std::abs(v)>=1 && std::abs(v)<=6,"Vue hors de la ville.");
                // Le ciel ne montre la comète qu'entre le crépuscule et l'aube (voir jpAplats).
                const double ciel=jpHeureCiel(h);
                exiger(ciel>=65 && ciel<=146,"La comète ne se voit pas à cette heure.");
                vues.push_back({f["nom"].t,i,h,position(f["centre"]),float(r),float(a)*pi/180,float(s)*pi/180,float(v)});
            }
        }
        records.assign(albums.size(),0);
    }
    /// L'heure d'une ville qui attend : la nuit avance, puis le soir revient avant que la comète ne parte.
    double attendre(double t) {
        double h=t-decalage;
        if (rebrousse<0) {
            h=std::fmod(h,180.);
            if (marche || (h>56 && h<AUBE)) return h;
            rebrousse=t;rive=h;
        }
        const float u=float((t-rebrousse)/3);
        if (u>=1) { decalage=t-SOIR;rebrousse=-1;return SOIR; }
        return rive+(SOIR-rive)*doux(u);
    }
    void animer(Barque&,JPAnimationMonde& m,double t) override {
        if (etat==Invitation || marche) heure=attendre(t);
        else {
            const bool vise=etat==Reglage;
            const double but=vise ? vue().instant : vue().heure;
            heure=etat==Tirage ? depart : depart+(but-depart)*doux(depuis/MISE);
            // La ville continue de vivre pendant qu'on vise.
            if (vise) heure=std::min(heure+std::max(0.f,depuis-MISE),AUBE);
        }
        m.avancer(heure);
    }

    // MARK: le passage
    static float duree(const Vue& v) { return 26/std::abs(v.allure); }
    Place passage(const Vue& v,float t) const {
        const float d=duree(v),s=(t-.5f*d)*std::abs(v.allure),sens=v.allure<0?-1.f:1.f;
        const P3 cote{-std::sin(v.azimut)*sens,std::cos(v.azimut)*sens,0};
        P3 ou=centre(v.point)+Promenade::vers(v.azimut,v.hauteur)*ECART+cote*s;
        ou.z-=.26f*s+.01f*s*s;
        // La traîne reste derrière la tête. Au repos elle part à 36 degrés.
        return {ou,std::atan2(-cote.y,-cote.x)-.628f,1.5f*doux(t/.7f)*doux((d-t)/.6f)};
    }
    float chrono() const { return std::fmod(std::max(0.f,depuis-MISE),duree(vue())+SILENCE); }
    float instantVu() const { return etat==Reglage ? (depuis<MISE ? 0 : chrono()) : etat==Tirage ? passagePris : vue().passage; }
    float passagePris=0;
    void mettre(JPAnimationMonde& j,int i,P3 ecart,float cap,float echelle) const {
        auto& m=j.mobiles[j.parPose[cibles[i].pose]-1];
        auto g=geste(j,i,ecart,cap).apres;
        const float x=m.apres.x.w,y=m.apres.y.w,z=m.apres.z.w;
        for (auto* l:{&g.x,&g.y,&g.z}) { l->x*=echelle;l->y*=echelle;l->z*=echelle; }
        g.x.w+=x;g.y.w+=y;g.z.w+=z;
        m.apres=g;
    }
    void placer(JPAnimationMonde& j) const override {
        if (marche) return;
        if (etat==Invitation) { mettre(j,astre,{},0,1.6f);return; }
        const int pose=cibles[astre].pose;
        const auto& c=cibles[astre].centre;
        const auto q=jpTransporter(j.poses[pose],j.mobiles[j.parPose[pose]-1],JPVec4{c.x,c.y,c.z,1});
        const auto p=passage(vue(),instantVu());
        const P3 ecart=p.ou-P3{q.x,q.y,q.z};
        mettre(j,astre,ecart,p.cap,p.echelle);
        for (int i:eclats) mettre(j,i,ecart,0,p.echelle>.5f ? 1.f : 0.f);
    }

    // MARK: le geste
    void suivre(Promenade& p,const Barque&,float dt) override {
        if (marche && !p.pied) {
            depart=std::fmod(heure,180.);
            changer();
        }
        marche=p.pied;
        if (marche) return;
        if (etat==Reglage && retour>0 && net(p)) retour=0;
        // Le lieu visé ne quitte jamais l'image : la vue le rattrape doucement.
        if (etat==Reglage && depuis>MISE) {
            const auto v=p.vue();
            const P3 d=centre(vue().point)-v.oeil;
            const float z=std::max(.01f,produit(d,v.devant)),k=1/(std::tan(v.champ*.5f)*z);
            if (std::abs(produit(d,v.droite)*k)>1.05f || std::abs(produit(d,v.haut)*k)>.72f)
                p.but.cible=entre(p.but.cible,vue().centre,1-std::exp(-2.4f*dt));
        }
        // Une note de verre par étoile gagnée.
        static constexpr const char* NOMS[]={"etoile1","etoile2","etoile3"};
        if (etat==Tirage && sonnees<note && depuis>.62f+.24f*sonnees) bruit(NOMS[sonnees++],{},true);
        // L'album se feuillette seul.
        if (etat==Fin && depuis>4.4f) { bruit("tourne",{},true);tourner(p,(rang+1)%combien()); }
    }
    void ouvrir(Promenade& p) {
        rang=0;reprise=false;
        for (auto& v:albums[album]) v.note=0;
        viserVue(p);
    }
    void viserVue(Promenade& p) {
        etat=Reglage;
        depart=std::fmod(heure,180.);
        changer();
        const auto& v=vue();
        // Arriver un peu à côté : il reste à tourner la ville.
        const float a=v.azimut+(v.allure<0?-.34f:.34f);
        p.but={v.centre,p.orbite.azimut+std::remainder(a-p.orbite.azimut,2*pi),v.hauteur+.06f,v.recul};
    }
    void tourner(Promenade& p,int k) {
        etat=Fin;rang=k;
        depart=std::fmod(heure,180.);
        changer();
        auto q=vue().photo;
        q.azimut=p.orbite.azimut+std::remainder(q.azimut-p.orbite.azimut,2*pi);
        p.but=q;
    }
    // L'écart entre la comète et le point visé, dans l'image réelle, quels que soient le zoom et le cadrage.
    float ecart(const Promenade& p) const {
        const auto v=p.vue();
        P3 x=centre(astre)-v.oeil,y=centre(vue().point)-v.oeil;
        x=x*(1.f/std::max(.01f,produit(x,v.devant)));
        y=y*(1.f/std::max(.01f,produit(y,v.devant)));
        return Promenade::norme(x-y)/std::tan(v.champ*.5f)*.5f;
    }
    /// L'angle d'où la comète, placée en `a`, recouvre exactement le point visé.
    void aligner(Promenade& p,P3 a) const {
        const P3 b=centre(vue().point),c=vue().centre;
        const P3 u=(a-b)*(1.f/std::max(.01f,Promenade::norme(a-b))),o=b-c;
        const float m=produit(o,u),r=vue().recul;
        const P3 d=o+u*(-m+std::sqrt(std::max(0.f,m*m-produit(o,o)+r*r)));
        p.but={c,p.orbite.azimut+std::remainder(std::atan2(d.y,d.x)-p.orbite.azimut,2*pi),
               std::clamp(std::atan2(d.z,std::hypot(d.x,d.y)),.1f,1.45f),r};
    }
    bool presente() const { return depuis>=MISE && passage(vue(),chrono()).echelle>.75f; }
    bool net(const Promenade& p) const { return presente() && ecart(p)<BORD; }
    bool admis(int i,const Promenade& p) const override {
        return !p.pied && (i==astre || (etat!=Invitation && i==vue().point));
    }
    bool touche(int i,Promenade& p) override {
        if (p.pied || p.part>.02f) return false;
        if (etat==Invitation) {
            if (i<0) return false;
            ouvrir(p);return true;
        }
        if (etat==Tirage) {
            if (depuis<.9f) return true;
            bruit("tourne",{},true);
            if (rang+1<combien() && !reprise) { ++rang;viserVue(p); }
            else tourner(p,0);
            return true;
        }
        if (etat==Fin) {
            if (depuis<.5f) return true;
            bruit("tourne",{},true);
            if (!reprise && total()<3*combien()) {
                // Une seconde chance pour la photo la plus faible : la meilleure des deux reste.
                reprise=true;
                for (int k=0;k<combien();++k) if (albums[album][k].note<vue().note) rang=k;
                viserVue(p);
            } else { album=(album+1)%int(albums.size());ouvrir(p); }
            return true;
        }
        if (!presente()) return true;
        if (!net(p)) {
            // Le cadre va là où la comète sera dans une seconde.
            const float t=std::min(chrono()+1.1f,duree(vue())-.6f);
            aligner(p,passage(vue(),t).ou);
            commentaire("Le cadre va à sa rencontre. Clique quand elle est au centre.",1.5f);
            return true;
        }
        const float e=ecart(p);
        note=e<CENTRE?3:e<BIEN?2:1;
        sonnees=0;
        passagePris=chrono();
        // Le tirage garde l'angle du joueur et montre la comète avec le lieu.
        p.but=p.orbite;
        p.but.cible=entre(centre(vue().point),centre(astre),.5f)-P3{0,0,5.5f};
        p.but.distance=vue().recul*.92f;
        auto& v=vue();
        if (note>v.note) { v.note=note;v.photo=p.but;v.heure=heure;v.passage=passagePris; }
        records[album]=std::max(records[album],total());
        bruit("declic",{},true);
        etat=Tirage;
        changer();
        depart=heure;
        return true;
    }
    std::vector<int>* souvenirs() override { return &records; }
    int plafond() const override { return 3*int(albums.empty()?0:albums[0].size()); }
    void decrire(Phase& e,const Promenade& p) const override {
        constexpr float CADRE=6.5f;
        e.titre="L’album du lac";
        if (p.pied) {
            e.phrase="Regarde le ciel depuis la rue. Remonte pour cadrer la comète.";
            return;
        }
        if (etat==Invitation) {
            // Au retour, l'accueil rappelle le meilleur album.
            if (const int n=*std::max_element(records.begin(),records.end())) e.titre+="   ·   "+std::to_string(n)+(n>1?" étoiles sur ":" étoile sur ")+std::to_string(plafond());
            e.phrase="La comète passe trois fois cette nuit. Clique sur elle pour la prendre en photo.";
            e.marquer(centre(astre),Viseur,CADRE*(.86f+.05f*std::sin(temps*3)));
            return;
        }
        const P3 milieu=p.orbite.cible;
        auto etoiles=[](int n){ return std::to_string(n)+(n>1?" étoiles":" étoile"); };
        e.titre=vue().nom+"   ·   "+(reprise && etat!=Fin ? "Seconde chance" : std::to_string(rang+1)+" / "+std::to_string(combien()));
        if (etat==Tirage) {
            // Le cadre se referme comme un obturateur, puis la photo sort sur son carton.
            if (depuis<.26f) { e.marquer(centre(vue().point),Cadre,CADRE*(1-.8f*doux(depuis/.26f)));return; }
            e.marquer(milieu,Photo,15);
            e.marquer(milieu,Etoiles,std::clamp((depuis-.5f)/.24f,0.f,float(note)));
            static constexpr const char* DIT[]={"","Dans le cadre, une étoile.","Belle photo, deux étoiles !","En plein centre, trois étoiles !"};
            e.phrase=string(DIT[note])+"   "+(rang+1<combien() && !reprise ? "Clique pour le ciel suivant." : "Clique pour ouvrir ton album.");
            return;
        }
        if (etat==Fin) {
            if (depuis>1.1f) {
                e.marquer(milieu,Photo,15);
                e.marquer(milieu,Etoiles,float(vue().note));
            }
            const int n=total(),plein=3*combien();
            e.titre="Album complet   ·   "+etoiles(n)+" sur "+std::to_string(plein)+
                (records[album]>n?"   ·   Record "+std::to_string(records[album]):"");
            e.phrase=n==plein ? "Un album parfait, bravo ! Clique pour trois nouveaux ciels." :
                reprise ? "Clique pour photographier trois nouveaux ciels." :
                          "Clique pour retenter ta photo la plus faible.";
            return;
        }
        if (depuis<MISE) { e.phrase="La lumière change au-dessus du lac…";return; }
        const bool la=presente(),dedans=net(p);
        e.marquer(centre(vue().point),dedans?Cadre:Viseur,CADRE);
        e.preserver=vue().point;
        if (dedans) {
            const float d=ecart(p);
            e.phrase=d<CENTRE ? "Maintenant, clique !" : d<BIEN ? "Presque au centre…" : "Elle entre dans le cadre…";
            return;
        }
        if (!la) { e.phrase=depuis>duree(vue())+MISE ? "La comète revient, prépare-toi…" : "La comète arrive…";return; }
        e.marquer(centre(astre),Survol,1.3f+.12f*std::sin(temps*3));
        e.phrase=inactif>6+MISE ? "Clique une fois pour envoyer le cadre à sa rencontre." : "Glisse pour tourner la ville et garder la comète dans le cadre.";
    }
};
}
std::unique_ptr<Regle> album() { return std::make_unique<Album>(); }
}
