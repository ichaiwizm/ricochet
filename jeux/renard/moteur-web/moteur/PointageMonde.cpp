#include "PointageMonde.hpp"
#include "VentMonde.hpp"
#include <limits>

namespace {
float dot(P3 a, P3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
P3 croix(P3 a, P3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
bool traverse(P3 o, P3 d, P3 centre, P3 demi, float fin) {
    float debut = 0;
    auto axe = [&](float p, float v, float r) {
        if (std::abs(v) < 1.e-7f) return std::abs(p) <= r;
        const float u = (-p-r)/v, w = (-p+r)/v;
        debut = std::max(debut, std::min(u,w)); fin = std::min(fin, std::max(u,w));
        return debut <= fin;
    };
    return axe(o.x-centre.x, d.x, demi.x) && axe(o.y-centre.y, d.y, demi.y)
        && axe(o.z-centre.z, d.z, demi.z);
}
void sonder(P3 o, P3 d, P3 a, P3 b, P3 c, float& proche) {
    const P3 ab = b-a, ac = c-a, p = croix(d,ac), s = o-a;
    const float k = dot(ab,p);
    if (std::abs(k) < 1.e-9f) return;
    const float u = dot(s,p)/k;
    if (u < 0 || u > 1) return;
    const P3 q = croix(s,ab);
    const float v = dot(d,q)/k;
    if (v < 0 || u+v > 1) return;
    const float t = dot(ac,q)/k;
    if (t > .01f && t < proche) proche = t;
}

JPUInt souplesse(const JPSommet& s) { return (s.encre>>8)&255u; }
P3 marge(float r) { return {r,r,r}; }
P3 xyz(JPVec4 p) { return {p.x,p.y,p.z}; }
P3 inverse(const JPRigide& m,P3 v) {
    return {m.x.x*v.x+m.y.x*v.y+m.z.x*v.z,
            m.x.y*v.x+m.y.y*v.y+m.z.y*v.z,
            m.x.z*v.x+m.y.z*v.y+m.z.z*v.z};
}
} // namespace

bool PointageMonde::ouvrir(const JPMonde& m, const char* octets, const std::vector<JPBloc>& blocs,
                            const JPAnimationMonde& jeu) {
    // Ne jamais suivre un indice issu d'une plage incorrecte lors de la prise.
    for (const auto& b : blocs) {
        if (!b.poses || uint64_t(b.premierePose)+b.poses > jeu.poses.size()) return false;
        if (b.type == JPSec && (b.nombre[0]%3 || uint64_t(b.premier[0])+b.nombre[0] > m.indices.nombre)) return false;
    }
    sommets = reinterpret_cast<const JPSommet*>(octets+m.sommets.octet);
    indices = reinterpret_cast<const JPUInt*>(octets+m.indices.octet);
    if (std::any_of(indices, indices+m.indices.nombre, [&](JPUInt i){return i >= m.sommets.nombre;})) return false;

    formes.clear();
    // Les triangles voisins d'une même pièce sont proches dans le fichier.
    // Les indexer par petits paquets évite de relire toute l'île au survol.
    constexpr JPUInt paquet=48*3;
    for (const auto& b : blocs) {
        if (b.type!=JPSec || !b.nombre[0]) continue;
        auto& f=formes.emplace_back();
        f.bloc=b;
        const JPUInt fin=b.premier[0]+b.nombre[0];
        for (JPUInt i=b.premier[0]; i<fin;) {
            const JPUInt suivant=i+std::min(paquet,fin-i);
            const auto v=sommets[indices[i]];
            P3 bas{v.x,v.y,v.z}, haut=bas;
            JPUInt libre=souplesse(v);
            for (JPUInt k=i+1;k<suivant;++k) {
                const auto& q=sommets[indices[k]];
                libre=std::max(libre,souplesse(q));
                bas={std::min(bas.x,q.x),std::min(bas.y,q.y),std::min(bas.z,q.z)};
                haut={std::max(haut.x,q.x),std::max(haut.y,q.y),std::max(haut.z,q.z)};
            }
            // Les deux ondes de jpVent déplacent un sommet de moins de 5 cm
            // dans le monde, indépendamment de l'échelle de la pose.
            const float reserve=.05f*libre/255.f;
            f.margeVent=std::max(f.margeVent,reserve);
            f.groupes.push_back({(bas+haut)*.5f,(haut-bas)*.5f+marge(.0001f),i,suivant,reserve});
            i=suivant;
        }
    }
    return true;
}

// Traverser l'eau et le verre. `cible` choisit les formes à lire : la pièce
// visée, dont on garde la surface la plus proche, ou tout le reste, où la
// première surface plus proche que `t` suffit et rend faux.
bool PointageMonde::parcourir(const JPAnimationMonde& jeu,const std::vector<JPPoseGuidee>& cibles,
                              bool cible,P3 oeil,P3 direction,float& t) const {
    for (const auto& f : formes) {
        const auto& b=f.bloc;
        const auto concerne=[&](JPUInt debut, JPUInt nombre){
            return std::any_of(cibles.begin(),cibles.end(),[&](const auto& g){
                return g.pose>=debut && g.pose-debut<nombre;
            });
        };
        const bool dedans=concerne(b.premierePose,b.poses);
        if ((cible && !dedans) || (!cible && dedans && b.poses==1)) continue;
        const auto boite=jeu.placer(b);
        if (!traverse(oeil,direction,xyz(boite.centre),xyz(boite.demi)+marge(f.margeVent),t)) continue;
        const auto* mobile=jeu.mobile(b);
        const bool souple=mobile && mobile->nage.x!=0;
        for (JPUInt k=0;k<b.poses;++k) {
            if (b.poses>1 && concerne(b.premierePose+k,1)!=cible) continue;
            const auto& a=jeu.poses[b.premierePose+k];
            const auto peau=jeu.articulations.peau(b.premierePose+k);
            P3 o=xyz(jpLocal(a,JPVec4{oeil.x,oeil.y,oeil.z,1}));
            P3 d{(a.c*direction.x+a.s*direction.y)/a.base.w,
                 (a.c*direction.y-a.s*direction.x)/a.base.w,direction.z/a.base.w};
            // Sur une pièce rigide, ramener le rayon dans le repère du
            // dessin coûte une rotation, quel que soit le nombre de faces.
            if (mobile && !souple) {
                const auto& m=mobile->apres;
                o=inverse(m,o-P3{m.x.w,m.y.w,m.z.w});
                d=inverse(m,d);
            }
            for (const auto& g : f.groupes) {
                if (!peau.nombre && !souple && !traverse(o,d,g.centre,g.demi+marge(g.margeVent/a.base.w),t)) continue;
                // Le souffle dépend de la position dans le monde. Seuls
                // les groupes touchés et déformables y repassent.
                const bool monde=g.margeVent>0 || souple;
                const auto sommet=[&](JPUInt i) {
                    const auto& s=sommets[indices[i]];
                    JPVec4 p={s.x,s.y,s.z,1};
                    if (peau.nombre) p=jeu.articulations.deplacer(peau,indices[i],p);
                    if (!monde) return xyz(p);
                    if (mobile) p=jpDeplacer(*mobile,p);
                    const P3 q=xyz(jpPlacer(a,p));
                    const auto libre=souplesse(s);
                    return libre ? ventMonde::jpVent(q,libre/255.f,jeu.tempsImage) : q;
                };
                const float avant=t;
                for (JPUInt i=g.debut;i<g.fin;i+=3)
                    sonder(monde ? oeil : o,monde ? direction : d,sommet(i),sommet(i+1),sommet(i+2),t);
                if (!cible && t<avant) return false;
            }
        }
    }
    return true;
}

// D'abord le volume visé, puis, seulement si le rayon le touche, les
// surfaces opaques qui pourraient le masquer.
float PointageMonde::distance(const JPAnimationMonde& jeu,const std::vector<JPPoseGuidee>& cibles,
                               P3 oeil,P3 direction) const {
    float t=std::numeric_limits<float>::infinity();
    parcourir(jeu,cibles,true,oeil,direction,t);
    if (!std::isfinite(t) || !parcourir(jeu,cibles,false,oeil,direction,t)) return 0;
    return t;
}

bool PointageMonde::masque(const JPAnimationMonde& jeu,const std::vector<JPPoseGuidee>& cibles,
                           P3 oeil,P3 point) const {
    const P3 ecart=point-oeil;
    const float d=Promenade::norme(ecart);
    // Un point posé contre une surface ne se cache pas derrière elle.
    float t=d-std::max(.02f,.01f*d);
    return t>0 && !parcourir(jeu,cibles,false,oeil,ecart*(1/d),t);
}
