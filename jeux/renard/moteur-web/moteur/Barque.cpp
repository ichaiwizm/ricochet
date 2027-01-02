#include "Barque.hpp"
#include "Json.hpp"

namespace {
using sm::Json;
using sm::Flottaison;
bool nombre(const Json& x) {
    return x.genre == Json::Nombre && std::isfinite(x.n) && std::abs(x.n) < 1.e6;
}
bool points(const Json& ligne, size_t n) {
    return ligne.l.size() == n && std::all_of(ligne.l.begin(), ligne.l.end(), nombre);
}
bool rectangle(const Json& v, Flottaison::Rectangle& r) {
    if (!points(v, 4)) return false;
    r = {float(v.l[0].n), float(v.l[1].n), float(v.l[2].n), float(v.l[3].n)};
    return true;
}
bool lire(const Json& j, Flottaison::Donnees& d) {
    if (!rectangle(j["limites"], d.limites) || j["quais"].genre != Json::Liste ||
        j["quais"].l.size() > 1024 || j["couples"].l.size() > 256 || j["profil"].l.size() > 128) return false;
    for (const auto& quai : j["quais"].l)
        if (!rectangle(quai, d.quais.emplace_back())) return false;
    for (const auto& c : j["couples"].l) {
        if (!points(c, 5)) return false;
        d.couples.push_back({float(c.l[0].n), float(c.l[1].n), float(c.l[2].n), float(c.l[3].n), float(c.l[4].n)});
    }
    for (const auto& p : j["profil"].l) {
        if (!points(p, 2)) return false;
        d.profil.push_back({float(p.l[0].n), float(p.l[1].n)});
    }
    if (j["cale"].l.size()>256 || j["dalots"].l.size()>32) return false;
    for (const auto& coupe : j["cale"].l) {
        if (!nombre(coupe["x"]) || coupe["paroi"].l.size()>128) return false;
        auto& section=d.cale.emplace_back();
        section.x=float(coupe["x"].n);
        for (const auto& p : coupe["paroi"].l) {
            if (!points(p,2)) return false;
            section.paroi.push_back({float(p.l[0].n),float(p.l[1].n)});
        }
    }
    if (!d.cale.empty()) {
        if (!nombre(j["plancher"])) return false;
        d.plancher=float(j["plancher"].n);
    }
    if (!j["dalots"].l.empty()) {
        if (!points(j["ouverture"],2)) return false;
        d.largeurDalot=float(j["ouverture"].l[0].n);
        d.hauteurDalot=float(j["ouverture"].l[1].n);
        auto point3=[](const Json& p) {
            return Flottaison::Point{float(p.l[0].n),float(p.l[1].n),float(p.l[2].n)};
        };
        for (const auto& p : j["dalots"].l) {
            if (p.l.size()!=2 || !points(p.l[0],3) || !points(p.l[1],3)) return false;
            d.dalots.push_back({point3(p.l[0]),point3(p.l[1])});
        }
    }
    const auto& g = j["fond"];
    if (!points(g["origine"], 2) || !points(g["taille"], 2) || !nombre(g["pas"])) return false;
    auto& f = d.fond;
    f.x0 = g["origine"].l[0].n; f.y0 = g["origine"].l[1].n; f.pas = g["pas"].n;
    f.nx = int(g["taille"].l[0].n); f.ny = int(g["taille"].l[1].n);
    if (f.nx < 2 || f.ny < 2 || f.nx != g["taille"].l[0].n || f.ny != g["taille"].l[1].n ||
        !points(g["hauteurs"], size_t(f.nx) * f.ny)) return false;
    f.hauteurs.reserve(g["hauteurs"].l.size());
    for (const auto& h : g["hauteurs"].l) f.hauteurs.push_back(float(h.n));
    return true;
}

P3 point(Flottaison::Point v) { return {v[0], v[1], v[2]}; }
float dot(P3 a, P3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
}  // namespace

bool Barque::ouvrir(const JPMonde& m, const char* octets, const std::vector<JPBloc>& blocs, const JPAnimationMonde& jeu) {
    const JPPlage& section = jeu.suite.flottaison;
    if (!section.nombre) return true;
    Json j;
    if (!Json::lire(std::string(octets+section.octet, section.nombre), j)) return false;
    const Json& id = j["pose"];
    if (!nombre(id) || id.n < 0 || id.n >= jeu.poses.size() || std::floor(id.n) != id.n) return false;
    pose = JPUInt(id.n);
    if (!jeu.parPose[pose]) return false;
    const auto op = jeu.animations[jeu.parPose[pose]-1];
    if (op.nombre != 1 || jeu.mouvements[op.premier].cle.x != 3) return false;

    const auto& a = jeu.poses[pose];
    Flottaison::Donnees d;
    if (!lire(j,d)) return false;
    // Une pose conduit la coque. Les autres partagent son repère et tournent
    // chacune autour d’une charnière. Les indices viennent du montage du lieu.
    guidees.push_back({pose,{}});
    for (const char* cle : {"clapets","flotteurs"})
        if (j[cle].genre!=Json::Rien && j[cle].genre!=Json::Liste) return false;
    const auto& lames=j["clapets"].l;
    const auto& flotteurs=j["flotteurs"].l;
    if ((!lames.empty() && lames.size()!=d.dalots.size()) || flotteurs.size()>32) return false;
    clapets=lames.size();
    auto attacher=[&](const Json& piece, bool flotteur) {
        const auto& idPiece=piece["pose"];
        if (!nombre(idPiece) || idPiece.n<0 || idPiece.n>=jeu.poses.size() ||
            std::floor(idPiece.n)!=idPiece.n || !points(piece["pivot"],3) || !points(piece["axe"],3)) return false;
        const JPUInt k=JPUInt(idPiece.n);
        if (!jeu.parPose[k] || std::any_of(guidees.begin(),guidees.end(),[&](auto& g){return g.pose==k;})) return false;
        const auto& b=jeu.poses[k];
        if (b.base.x!=a.base.x || b.base.y!=a.base.y || b.base.z!=a.base.z ||
            b.base.w!=a.base.w || b.c!=a.c || b.s!=a.s) return false;
        const auto xyz=[](const Json& v, float w) {
            return JPVec4{float(v.l[0].n),float(v.l[1].n),float(v.l[2].n),w};
        };
        const auto axe=xyz(piece["axe"],0), pivot=xyz(piece["pivot"],1);
        if (std::abs(axe.x*axe.x+axe.y*axe.y+axe.z*axe.z-1)>.0001f) return false;
        charnieres.push_back({pivot,axe});
        guidees.push_back({k,{}});
        if (!flotteur) return true;
        if (!nombre(piece["densite"]) || !nombre(piece["rayon"]) || !nombre(piece["butee"]) ||
            piece["centres"].l.empty() || piece["centres"].l.size()>128) return false;
        auto& f=d.flotteurs.emplace_back();
        const auto metres=[&](JPVec4 p) {
            return Flottaison::Point{a.base.w*p.x,a.base.w*p.y,a.base.w*p.z};
        };
        f.axe={axe.x,axe.y,axe.z}; f.pivot=metres(pivot);
        f.densite=piece["densite"].n; f.rayon=a.base.w*piece["rayon"].n; f.butee=piece["butee"].n;
        for (const auto& p:piece["centres"].l) {
            if (!points(p,3)) return false;
            f.centres.push_back(metres(xyz(p,1)));
        }
        return true;
    };
    for (const auto& piece:lames) if (!attacher(piece,false)) return false;
    for (const auto& piece:flotteurs) if (!attacher(piece,true)) return false;
    d.cap = std::atan2(a.s,a.c)*180/Promenade::PI;
    d.eau = jeu.suite.limites.y;
    d.depart = {a.base.x,a.base.y,a.base.z};
    for (auto& c : d.couples) {
        c.x *= a.base.w; c.demiFlot *= a.base.w; c.zQuille *= a.base.w;
        c.demiMax *= a.base.w; c.zPlatBord *= a.base.w;
        hauteurBord = std::max(hauteurBord,c.zPlatBord);
    }
    for (auto& s : d.cale) {
        s.x *= a.base.w;
        for (auto& p : s.paroi) { p[0] *= a.base.w; p[1] *= a.base.w; }
    }
    for (auto& p : d.dalots) for (auto* q : {&p.seuil,&p.sortie})
        for (auto& v : *q) v *= a.base.w;
    d.plancher *= a.base.w;
    d.hauteurDalot *= a.base.w;
    d.largeurDalot *= a.base.w;
    if (!pointage.ouvrir(m,octets,blocs,jeu)) return false;
    if (!coque.ouvrir(std::move(d))) return false;
    vagues.ouvrir(coque);
    return true;
}

bool Barque::sous(const Promenade& visite, const JPAnimationMonde& jeu, float x, float y, float allonge,
                   P3* rencontre) const {
    if (!disponible() || visite.pied || visite.part>0) return false;
    const auto vue=visite.vue();
    const auto dir=Promenade::rayon(vue,x,y,allonge);
    const float t=pointage.distance(jeu,guidees,vue.oeil,dir);
    if (!(t>0)) return false;
    if (rencontre) *rencontre=vue.oeil+dir*t;
    return true;
}

bool Barque::prendre(Promenade& visite, const JPAnimationMonde& jeu, float x, float y, float allonge) {
    if (!disponible() || (visite.pied ? visite.part < 1 : visite.part > 0)) return false;
    vueInitiale = visite.vue();
    const P3 dir = visite.pied ? vueInitiale.devant : Promenade::rayon(vueInitiale,x,y,allonge);
    portee = pointage.distance(jeu,guidees,vueInitiale.oeil,dir);
    if (!(portee > 0)) return false;
    remorque = false;
    accroche = vueInitiale.oeil + dir*portee;
    // Un clic haut dans la voile tire au pied du gréement pour éviter un bras de
    // levier de quatre mètres. Le point montré sert toujours de référence au glissé.
    const auto& e = coque.etat();
    const P3 haut = point(e.axeZ);
    const float depasse = dot(accroche-point(e.position),haut)-hauteurBord;
    depart = cible = accroche - haut*std::max(0.f,depasse);
    levee = 0;
    doitLacher = traction = false;
    coque.saisir({depart.x,depart.y,depart.z});
    if (visite.pied) {
        visite.butCap=visite.cap;
        visite.butSite=visite.site;
    } else visite.but=visite.orbite;
    if (prise()) ++prises;
    return prise();
}

void Barque::glisser(const Promenade& visite, float x, float y, float allonge) {
    if (!prise() || visite.pied) return;
    const P3 dir = Promenade::rayon(vueInitiale,x,y,allonge);
    // À ras d'eau, le plan horizontal devient parallèle au regard. Garder une
    // portée finie et une vitesse continue, y compris au-dessus de l'horizon.
    // Sur une voile plus haute que l'œil, l'intersection géométrique passerait
    // derrière la caméra. Prolonger la perspective par la tangente en log-distance.
    const float initial = (vueInitiale.oeil.z-accroche.z)/portee;
    const auto profondeur = [](float pente) {
        return pente > .19f ? std::log(pente/.19f) : (pente-.19f)/.19f;
    };
    const float proportion = std::clamp(profondeur(initial)-profondeur(-dir.z), -2.f, 2.f);
    const P3 q = vueInitiale.oeil + dir*(portee*std::exp(proportion));
    cible = depart + (q-accroche);
    traction = true;
    coque.glisser(cible.x,cible.y,levee);
}

void Barque::accompagner(const Promenade& visite) {
    // À pied la souris est captive. Le regard oriente le bras, et le rapproche
    // quand on regarde vers ses pieds. La visée initiale n'impose aucun saut.
    const auto v = visite.vue();
    const float site = std::asin(std::clamp(v.devant.z,-1.f,1.f));
    const float initial = std::asin(std::clamp(vueInitiale.devant.z,-1.f,1.f));
    const float d = std::hypot(depart.x-vueInitiale.oeil.x,depart.y-vueInitiale.oeil.y);
    const float longueur = std::clamp(d*std::exp(1.9f*(site-initial)),.25f,22.f);
    const float a = std::atan2(depart.y-vueInitiale.oeil.y,depart.x-vueInitiale.oeil.x)
                  + std::atan2(v.devant.y,v.devant.x)-std::atan2(vueInitiale.devant.y,vueInitiale.devant.x);
    cible = v.oeil + P3{std::cos(a),std::sin(a),0}*longueur;
    coque.glisser(cible.x,cible.y,levee);
}

bool Barque::haler(P3 but) {
    if (!disponible() || prise() || !std::isfinite(but.x) || !std::isfinite(but.y)) return false;
    const auto position=coque.etat().position;
    coque.saisir(position);
    ++prises;
    remorque=true;
    traction=doitLacher=false;
    reste=4.5f;
    destination=but;
    return true;
}

void Barque::lever(float metres) {
    if (!prise() || !std::isfinite(metres)) return;
    levee = std::clamp(levee+metres,-.72f,2.2f);
    traction = true;
    coque.glisser(cible.x,cible.y,levee);
}
void Barque::lacher() {
    remorque=false;
    // Un dernier mouvement peut arriver entre deux images. Garder sa traction
    // jusqu'au prochain pas physique sans prolonger la prise d'une image entière.
    if (traction && prise()) doitLacher = true;
    else coque.lacher();
}
void Barque::avancer(const Promenade& visite, double dt) {
    if (!disponible() || !std::isfinite(dt) || dt<=0) return;
    coque.obstacle(visite.corps.x,visite.corps.y,visite.pied ? Promenade::CORPS : 0);
    if (prise() && visite.pied && !doitLacher) accompagner(visite);
    if (remorque) {
        const auto& e=coque.etat();
        const float dx=destination.x-e.position[0],dy=destination.y-e.position[1];
        const float d=std::hypot(dx,dy);
        reste-=float(dt);
        if (reste<=0 || visite.pied || (d<.37f && std::hypot(e.vitesse[0],e.vitesse[1])<.37f)) {
            remorque=false;
            coque.lacher();
        } else {
            // Le bout suit la coque à moins d’un mètre. Si elle touche un quai,
            // on n’accumule pas une impulsion pendant tout le temps du blocage.
            const float part=.83f/std::max(.83f,d);
            coque.glisser(e.position[0]+part*dx,e.position[1]+part*dy,0);
        }
    }
    double reste = std::min(dt,.1);
    while (reste>0) {
        const double pas=std::min(reste,1./120.);
        const double avant=coque.temps();
        coque.avancer(pas);
        reste-=pas;
        if (coque.temps()==avant) continue;
        if (doitLacher) coque.lacher();
        traction=doitLacher=false;
        vagues.relever(coque);
    }
}

void Barque::placer(JPAnimationMonde& jeu, double t, const std::vector<JPPoseGuidee>& autres) {
    if (!disponible()) { jeu.avancer(t,autres); return; }
    // Le mobile est exprimé dans le repère de la pose d'origine. On enlève la
    // rotation et l'échelle de cette pose avant que le dessin ne les réapplique.
    const auto& e = coque.etat();
    const auto& a = jeu.poses[pose];
    auto local = [&](Flottaison::Point v) { return JPVec4{a.c*v[0]+a.s*v[1], a.c*v[1]-a.s*v[0], v[2], 0}; };
    const auto x=local(e.axeX), y=local(e.axeY), z=local(e.axeZ);
    const auto p=jpLocal(a,JPVec4{e.position[0],e.position[1],e.position[2],1});
    const JPMobile m={jpMouvement::identite(),{{x.x,y.x,z.x,p.x},{x.y,y.y,z.y,p.y},{x.z,y.z,z.z,p.z}},{}};
    guidees[0].mouvement=m;
    for (size_t i=0; i<charnieres.size(); ++i) {
        const auto& c=charnieres[i];
        const float angle=i<clapets ? e.clapets[i] : e.flotteurs[i-clapets];
        auto& piece=guidees[i+1].mouvement;
        piece=m;
        piece.apres=jpMouvement::suite(m.apres,jpMouvement::rotation(c.axe,c.pivot,angle));
    }
    const auto n=guidees.size();
    guidees.insert(guidees.end(),autres.begin(),autres.end());
    jeu.avancer(t,guidees);
    guidees.resize(n);
}
