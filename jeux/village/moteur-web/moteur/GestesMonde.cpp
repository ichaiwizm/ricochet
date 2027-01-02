#include "GestesMonde.hpp"
#include "PoseMobile.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
constexpr float DEGRE = Promenade::PI / 180, OUVERTE = .6f, BATTANT = .03f;
constexpr float DUREE_PORTE = .9f, DUREE_ASSISE = 1.1f, DUREE_LEVER = .9f, DUREE_MAIN = .45f;
float dot(P3 a, P3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
P3 xyz(JPVec4 p) { return {p.x, p.y, p.z}; }
float doux(float t) { t = std::clamp(t, 0.f, 1.f); return t*t*(3 - 2*t); }
float tour(float a) { return std::remainder(a, 2*Promenade::PI); }
float ecart(P3 a, P3 b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Orientations. Une place vaut T + échelle × R × point du dessin.
void lacet(float a, float* q) { q[0] = q[1] = 0; q[2] = std::sin(a/2); q[3] = std::cos(a/2); }
void suite(const float* a, const float* b, float* r) {
    const float q[4] = {a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1], a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],
                        a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3], a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]};
    std::copy(q, q+4, r);
}
struct Axes { P3 x, y, z; };   // colonnes : où vont les axes du dessin
Axes axes(const float* q) {
    const float x=q[0], y=q[1], z=q[2], w=q[3];
    return {{1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w)}, {2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w)}, {2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y)}};
}
P3 tourner(const float* q, P3 v) { const auto a = axes(q); return a.x*v.x + a.y*v.y + a.z*v.z; }
void depuis(const Axes& a, float* q) {
    const float t = a.x.x + a.y.y + a.z.z;
    if (t > 0) { const float s = 2*std::sqrt(t+1); q[3]=s/4; q[0]=(a.y.z-a.z.y)/s; q[1]=(a.z.x-a.x.z)/s; q[2]=(a.x.y-a.y.x)/s; }
    else if (a.x.x > a.y.y && a.x.x > a.z.z) { const float s = 2*std::sqrt(1+a.x.x-a.y.y-a.z.z); q[3]=(a.y.z-a.z.y)/s; q[0]=s/4; q[1]=(a.y.x+a.x.y)/s; q[2]=(a.z.x+a.x.z)/s; }
    else if (a.y.y > a.z.z) { const float s = 2*std::sqrt(1+a.y.y-a.x.x-a.z.z); q[3]=(a.z.x-a.x.z)/s; q[0]=(a.y.x+a.x.y)/s; q[1]=s/4; q[2]=(a.z.y+a.y.z)/s; }
    else { const float s = 2*std::sqrt(1+a.z.z-a.x.x-a.y.y); q[3]=(a.x.y-a.y.x)/s; q[0]=(a.z.x+a.x.z)/s; q[1]=(a.z.y+a.y.z)/s; q[2]=s/4; }
}
PlaceMonde entre(const PlaceMonde& a, const PlaceMonde& b, float t) {
    PlaceMonde r; r.ou = a.ou + (b.ou - a.ou)*t;
    float c = 0; for (int i = 0; i < 4; ++i) c += a.q[i]*b.q[i];
    const float sens = c < 0 ? -1.f : 1.f; c = std::min(1.f, std::abs(c));
    const float angle = std::acos(c), s = std::sin(angle);
    const float u = s < 1e-3f ? 1-t : std::sin((1-t)*angle)/s, v = s < 1e-3f ? t : std::sin(t*angle)/s;
    float l = 0; for (int i = 0; i < 4; ++i) { r.q[i] = u*a.q[i] + sens*v*b.q[i]; l += r.q[i]*r.q[i]; }
    for (auto& x : r.q) x /= std::sqrt(l);
    return r;
}
PlaceMonde posee(const JPPose& a) { PlaceMonde p; p.ou = xyz(a.base); lacet(std::atan2(a.s, a.c), p.q); return p; }

using namespace poseMonde;
std::string virgule(float v) { char t[32]; std::snprintf(t, sizeof t, "%.2f", double(v)); std::string s = t; std::replace(s.begin(), s.end(), '.', ','); return s; }
}  // namespace

std::string GestesMonde::ouvrir(const char* fichierMonde, const JPMonde& m, const char* octets, std::vector<JPBloc>& blocs, JPAnimationMonde& jeu) {
    const auto chemin = std::filesystem::path(fichierMonde).parent_path() / "gestes.json";
    std::error_code e;
    if (!std::filesystem::exists(chemin, e)) return e ? "La fiche des gestes de ce monde est inaccessible." : "";
    std::ifstream flux(chemin, std::ios::binary);
    if (!flux) return "La fiche des gestes de ce monde est illisible.";
    return appliquer({std::istreambuf_iterator<char>(flux), std::istreambuf_iterator<char>()}, m, octets, blocs, jeu);
}

std::string GestesMonde::appliquer(const std::string& texte, const JPMonde& m, const char* octets, std::vector<JPBloc>& blocs, JPAnimationMonde& jeu) {
    *this = {};
    FicheGestes f;
    if (auto raison = f.lire(texte); !raison.empty()) return raison;
    if (f.velo && (!velo_.ouvrir(m, octets, jeu) || !velo_.disponible()))
        return "Le vélo de la promenade est absent ou incomplet.";
    const auto* objets = reinterpret_cast<const JPObjet*>(octets + m.objets.octet);
    std::string raison;
    const auto trouver = [&](const std::string& cle, const std::string& qui) {
        for (uint32_t i = 0; i < m.objets.nombre; ++i) {
            const auto& o = objets[i];
            if (cle != std::string(o.cle, strnlen(o.cle, sizeof o.cle))) continue;
            if (o.poses != 1) { raison = qui + " : l’objet « " + cle + " » est posé " + std::to_string(o.poses) + " fois. Il faut une forme posée une seule fois."; return -1; }
            if (o.premierePose >= jeu.poses.size()) break;
            return int(o.premierePose);
        }
        raison = qui + " : l’objet « " + cle + " » n’existe pas dans ce monde.";
        return -1;
    };
    const auto mesurer = [&](int pose, Forme& r) {
        P3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f};
        for (const auto& b : blocs) if (contient(b, pose) && !etendre(m, octets, b, bas, haut)) return false;
        if (bas.x > haut.x) return false;
        r = {pose, milieu(bas, haut), (haut - bas)*.5f};
        return true;
    };
    const std::string abime = "Les formes de ce monde sont incohérentes.";

    for (size_t i = 0; i < f.gestes.size(); ++i) {
        const auto& g = f.gestes[i]; const std::string qui = "geste " + g.id;
        auto& forme = formes_.emplace_back(); mobileDe_.push_back(-1); fixes_.emplace_back(); echelles_.push_back(1);
        if (g.objet.empty()) continue;
        const int pose = trouver(g.objet, qui);
        if (pose < 0) return raison;
        if (!g.parole && jeu.parPose[size_t(pose)]) return qui + " : l’objet « " + g.objet + " » bouge déjà de lui-même.";
        if (!mesurer(pose, forme)) return abime;
        const float w = echelles_[i] = jeu.poses[size_t(pose)].base.w; fixes_[i] = posee(jeu.poses[size_t(pose)]);
        const bool enMain = g.genre == GesteMonde::Prise || (g.genre == GesteMonde::Lecture && !g.fixe);
        if (enMain && Promenade::norme(forme.demi)*w > .45f)
            return qui + " : « " + g.objet + " » mesure " + virgule(2*Promenade::norme(forme.demi)*w) + " m, c’est trop grand pour être tenu.";
        if (g.genre == GesteMonde::Porte) {
            const P3 c = fixes_[i].ou + tourner(fixes_[i].q, forme.milieu)*w;
            if (ecart(c, milieu(g.gond, g.bord)) > .15f + .15f*ecart(g.gond, g.bord))
                return qui + " : le battant « " + g.objet + " » ne se trouve pas entre son gond et son bord.";
        }
        if (enMain || g.genre == GesteMonde::Porte) {
            Mobile b; b.pose = pose; b.geste = int(i); b.repos = b.ici = b.avant = fixes_[i];
            b.veut = g.ouverte; b.ouvert = g.ouverte ? 1.f : 0.f;
            mobileDe_[i] = int(mobiles_.size()); mobiles_.push_back(b);
        }
    }
    for (const auto& r : f.reactions) {
        const std::string qui = "réaction de " + r.objet;
        const int pose = trouver(r.objet, qui);
        if (pose < 0) return raison;
        int rang = -1;
        for (size_t k = 0; k < mobiles_.size(); ++k) if (mobiles_[k].pose == pose) rang = int(k);
        if (rang < 0) {
            if (const auto a = jeu.parPose[size_t(pose)]) for (const auto& e : jeu.effets) if (e.animation == a - 1)
                return qui + " : cet objet porte une lampe ou une vapeur qui ne le suivrait pas.";
            Mobile b; b.pose = pose; b.repos = b.ici = b.avant = posee(jeu.poses[size_t(pose)]);
            const auto& p = jeu.poses[size_t(pose)];
            b.avantDessin = r.avant*DEGRE; b.cap = b.capRepos = b.capBut = std::atan2(p.s, p.c) + b.avantDessin; b.but = b.repos.ou;
            rang = int(mobiles_.size()); mobiles_.push_back(b);
        }
        acteurDe_.push_back(rang);
    }
    for (const auto& b : mobiles_) if (!jeu.parPose[size_t(b.pose)] && !detacher(m, octets, b.pose, blocs, jeu)) return abime;
    if (!pointage_.ouvrir(m, octets, blocs, jeu)) return abime;
    fiche_ = std::move(f);
    depuisReaction_.assign(fiche_.reactions.size(), 0); faits_.assign(fiche_.gestes.size(), 0);
    for (auto& b : mobiles_) if (b.geste >= 0 && fiche_.gestes[size_t(b.geste)].genre == GesteMonde::Porte) b.ici = porte(b);
    return {};
}

// MARK: où sont les choses

PlaceMonde GestesMonde::porte(const Mobile& b) const {
    const auto& g = fiche_.gestes[size_t(b.geste)]; const float u = doux(b.ouvert);
    PlaceMonde r = b.repos;
    if (g.tourne != 0) {
        float q[4]; lacet(g.tourne*DEGRE*u, q);
        const P3 bras = tourner(q, {b.repos.ou.x - g.gond.x, b.repos.ou.y - g.gond.y, 0});
        r.ou = {g.gond.x + bras.x, g.gond.y + bras.y, b.repos.ou.z}; suite(q, b.repos.q, r.q);
    } else {
        const float l = ecart(g.gond, g.bord);
        r.ou.x += (g.bord.x - g.gond.x)/l*g.glisse*u; r.ou.y += (g.bord.y - g.gond.y)/l*g.glisse*u;
    }
    return r;
}
PlaceMonde GestesMonde::auRepos(const Mobile& b, int place) const {
    if (place < 0) return b.repos;
    const auto& d = fiche_.gestes[size_t(b.geste)].depots[size_t(place)];
    PlaceMonde r; r.ou = d.ou; lacet(d.cap*DEGRE, r.q); return r;
}
P3 GestesMonde::cible(const Mobile& b) const {
    const auto& f = formes_[size_t(b.geste)];
    return b.ici.ou + tourner(b.ici.q, f.milieu)*echelles_[size_t(b.geste)];
}
P3 GestesMonde::centre(int i) const {
    const auto& g = fiche_.gestes[size_t(i)];
    if (g.objet.empty()) return g.vers;
    // Une porte coulissante part loin de la main : on la referme en visant l'ouverture.
    if (const int k = mobileDe_[size_t(i)]; k >= 0 && g.glisse == 0) return cible(mobiles_[size_t(k)]);
    const auto& p = fixes_[size_t(i)];
    return p.ou + tourner(p.q, formes_[size_t(i)].milieu)*echelles_[size_t(i)];
}
P3 GestesMonde::siege(int i) const {
    const auto& g = fiche_.gestes[size_t(i)]; P3 c = centre(i);
    c.z += formes_[size_t(i)].demi.z*echelles_[size_t(i)] + g.hauteur; return c;
}
P3 GestesMonde::boite(int i) const { return formes_[size_t(i)].demi*echelles_[size_t(i)]; }
float GestesMonde::etendue(int i) const { return fiche_.gestes[size_t(i)].objet.empty() ? 0 : Promenade::norme(boite(i)); }
int GestesMonde::poseDe(int i) const { return formes_[size_t(i)].pose; }
bool GestesMonde::ouvert(int i) const { const int k = mobileDe_[size_t(i)]; return k >= 0 && mobiles_[size_t(k)].ouvert >= OUVERTE; }

bool GestesMonde::visible(int geste, P3 oeil, P3 point, const JPAnimationMonde& jeu) const {
    std::vector<JPPoseGuidee> sauf;
    for (const int g : {geste, tenu_}) if (g >= 0 && formes_[size_t(g)].pose >= 0) sauf.push_back({JPUInt(formes_[size_t(g)].pose), {}});
    return !pointage_.masque(jeu, sauf, oeil, point);
}
std::vector<P3> GestesMonde::endroits(const ConditionMonde& c) const {
    std::vector<P3> r;
    if (c.geste >= 0) {
        r.push_back(centre(c.geste));
        for (const auto& d : fiche_.gestes[size_t(c.geste)].depots) r.push_back(d.ou);
    } else if (!c.objet.empty()) {
        for (size_t i = 0; i < fiche_.reactions.size(); ++i) if (fiche_.reactions[i].objet == c.objet) {
            if (r.empty()) r.push_back(mobiles_[size_t(acteurDe_[i])].repos.ou);
            if (fiche_.reactions[i].fait == ReactionMonde::Aller) r.push_back(fiche_.reactions[i].vers);
        }
    } else r.push_back(c.point);
    return r;
}

// MARK: les passages

bool GestesMonde::barre() const {
    return velo_.disponible() || std::any_of(fiche_.gestes.begin(), fiche_.gestes.end(), [](const auto& g) { return g.genre == GesteMonde::Porte && g.passage; });
}
bool GestesMonde::dansLeSeuil(const GesteMonde& g, float x, float y, float rayon) const {
    const float ux = g.bord.x - g.gond.x, uy = g.bord.y - g.gond.y;
    const float t = std::clamp(((x - g.gond.x)*ux + (y - g.gond.y)*uy)/(ux*ux + uy*uy), 0.f, 1.f);
    return std::hypot(x - g.gond.x - t*ux, y - g.gond.y - t*uy) < rayon + BATTANT;
}
bool GestesMonde::passage(float x, float y, float rayon) const {
    if (!velo_.passage(x, y, rayon)) return false;
    for (const auto& b : mobiles_) if (b.geste >= 0) {
        const auto& g = fiche_.gestes[size_t(b.geste)];
        if (g.genre == GesteMonde::Porte && g.passage && b.ouvert < OUVERTE && dansLeSeuil(g, x, y, rayon)) return false;
    }
    return true;
}
void GestesMonde::mettre(int i, bool ouverte) {
    auto& b = mobiles_[size_t(mobileDe_[size_t(i)])];
    b.veut = ouverte; b.ouvert = ouverte ? 1.f : 0.f; b.ici = porte(b);
}

// MARK: agir

void GestesMonde::signaler(Evenement::Quoi q, int rang, P3 ou) {
    if (evenements.size() < 64) evenements.push_back({q, rang, ou});
}
void GestesMonde::raconter(int e) {
    etape_ = e; const auto& x = fiche_.etapes[size_t(e)];
    depuisIssue_.assign(x.issues.size(), 0); std::fill(faits_.begin(), faits_.end(), 0);
    dit_ = x.dit; resteDit_ = dit_.empty() ? 0 : std::clamp(2.5f + .06f*float(dit_.size()), 4.f, 12.f);
    signaler(Evenement::Etape, e, {});
}
void GestesMonde::viser(const Promenade& p, const JPAnimationMonde& jeu) {
    vise_ = {}; verbe_.clear(); proposeVelo_ = false;
    if (!p.pied || p.part < 1 || activite_ == Lit || posture_ == SAssoit || posture_ == SeLeve) return;
    if (activite_ == Regarde) return;
    if (enSelle()) {
        if (!velo_.demandeArret()) verbe_ = std::abs(velo_.vitesse()) < .04f ? "Descendre du vélo" : "Freiner et descendre";
        return;
    }
    const auto vue = p.vue();
    struct Piste { Visee v; P3 ou; float note; };
    std::vector<Piste> pistes;
    const auto essayer = [&](Visee v, P3 ou, float portee, float taille, float hauteur = 2.4f) {
        const P3 d = ou - vue.oeil; const float l = Promenade::norme(d);
        if (ecart(p.corps, ou) > portee || std::abs(d.z) > hauteur || l < .05f) return;
        const float angle = std::acos(std::clamp(dot(vue.devant, d)/l, -1.f, 1.f));
        if (angle > 22*DEGRE + std::min(std::atan(taille/l), 28*DEGRE)) return;
        pistes.push_back({v, ou, angle + .12f*l});
    };
    for (int i = 0; i < int(fiche_.gestes.size()); ++i) {
        const auto& g = fiche_.gestes[size_t(i)];
        switch (g.genre) {
        case GesteMonde::Porte: if (posture_ == Debout) essayer({i}, centre(i), g.portee, etendue(i)); break;
        case GesteMonde::Assise: if (posture_ == Debout) essayer({i}, centre(i), g.portee, etendue(i)); break;
        case GesteMonde::Lecture: if (tenu_ < 0 || g.fixe) essayer({i}, centre(i), g.portee, etendue(i)); break;
        case GesteMonde::Prise:
            if (tenu_ < 0) essayer({i}, centre(i), g.portee, etendue(i));
            else if (tenu_ == i) for (int k = -1; k < int(g.depots.size()); ++k) {
                const P3 ou = auRepos(mobiles_[size_t(mobileDe_[size_t(i)])], k).ou;
                essayer({i, k}, ou + P3{0, 0, .05f}, g.portee, .15f);
            }
            break;
        case GesteMonde::Regard:
            if (ecart(p.corps, g.depuis) <= g.rayon && std::abs(p.corps.z - g.depuis.z) < 1.5f) essayer({i}, centre(i), 1e6f, 0, 1e6f);   // un regard porte aussi haut que l'on voit
            break;
        }
    }
    std::sort(pistes.begin(), pistes.end(), [](const auto& a, const auto& b) { return a.note < b.note; });
    for (const auto& x : pistes) if (visible(x.v.geste, vue.oeil, x.ou, jeu)) { vise_ = x.v; break; }
    if (vise_.geste >= 0) {
        const auto& g = fiche_.gestes[size_t(vise_.geste)];
        verbe_ = vise_.depot > -2 ? "Reposer" : g.genre != GesteMonde::Porte ? g.verbe
               : mobiles_[size_t(mobileDe_[size_t(vise_.geste)])].veut ? "Fermer" : "Ouvrir";
    } else if (tenu_ >= 0 && posture_ == Debout && velo_.proche(p) && velo_.devant(vue.oeil, vue.devant)) {
        verbe_ = "Prendre le vélo"; proposeVelo_ = true;
    } else if (tenu_ >= 0 && !fiche_.gestes[size_t(tenu_)].pages.empty()) verbe_ = "Lire";
    else if (posture_ == Assis) verbe_ = "Se lever";
    else if (tenu_ < 0 && velo_.proche(p)) { verbe_ = "Prendre le vélo"; proposeVelo_ = true; }
}
bool GestesMonde::agir(Promenade& p, const JPAnimationMonde& jeu) {
    if (!p.pied || p.part < 1) return false;
    if (activite_ == Lit) { feuilleter(1); return true; }
    if (activite_ == Regarde) { cesser(p); return true; }
    if (enSelle() || proposeVelo_) {
        const bool agi = velo_.agir(p);
        // Il faut ses deux mains pour rouler : ce que l'on tenait retourne à sa place.
        if (agi && tenu_ >= 0) { mobiles_[size_t(mobileDe_[size_t(tenu_)])].repartir(); tenu_ = -1; }
        viser(p, jeu);
        return agi;
    }
    // Le geste proposé, jamais un autre : la tête a pu tourner depuis la dernière visée.
    if (verbe_.empty()) return false;
    visee_ = 0;
    const auto lire = [&](int i) {
        activite_ = Lit; sujet_ = i; page_ = plusLoin_ = 0; relache_ = false; verbe_.clear();
        lu_ = fiche_.gestes[size_t(i)];
        if (etape_ >= 0) for (const auto& s : lu_.suites)
            if (std::find(s.etapes.begin(), s.etapes.end(), fiche_.etapes[size_t(etape_)].id) != s.etapes.end()) { lu_.pages = s.pages; break; }
        if (const int k = mobileDe_[size_t(i)]; k >= 0) { auto& b = mobiles_[size_t(k)]; b.repartir(); }
        if (!fiche_.gestes[size_t(i)].parole) signaler(Evenement::Ouvrage, i, centre(i));
    };
    if (vise_.geste < 0) {
        if (tenu_ >= 0 && !fiche_.gestes[size_t(tenu_)].pages.empty()) { lire(tenu_); return true; }
        if (posture_ == Assis) { lever(p); return true; }
        return false;
    }
    const int i = vise_.geste; const auto& g = fiche_.gestes[size_t(i)];
    auto* b = mobileDe_[size_t(i)] >= 0 ? &mobiles_[size_t(mobileDe_[size_t(i)])] : nullptr;
    switch (g.genre) {
    case GesteMonde::Porte:
        b->veut = !b->veut; faits_[size_t(i)] = 1;
        signaler(b->veut ? Evenement::Ouvre : Evenement::Ferme, i, centre(i)); break;
    case GesteMonde::Assise:
        posture_ = SAssoit; siege_ = i; posee_ = 0; relache_ = false;
        levee_ = p.corps; depart_ = {p.corps.x, p.corps.y, p.yeux}; arrivee_ = siege(i);
        guide_ = true; capGuide_ = g.cap*DEGRE; siteGuide_ = g.site*DEGRE; signaler(Evenement::Assoit, i, centre(i)); break;
    case GesteMonde::Lecture: lire(i); break;
    case GesteMonde::Prise:
        b->repartir();
        if (vise_.depot > -2) { b->place = vise_.depot; tenu_ = -1; signaler(Evenement::Pose, i, auRepos(*b, b->place).ou); }
        else { tenu_ = i; signaler(Evenement::Prend, i, centre(i)); }
        faits_[size_t(i)] = 1; break;
    case GesteMonde::Regard: {
        activite_ = Regarde; sujet_ = i; regarde_ = 0; relache_ = false;
        const auto vue = p.vue(); const P3 d = Promenade::unite(centre(i) - vue.oeil);
        guide_ = true; capGuide_ = std::atan2(d.y, d.x); siteGuide_ = std::clamp(std::asin(std::clamp(d.z, -1.f, 1.f)), -1.4f, 1.4f);
        signaler(Evenement::Regarde, i, centre(i)); break;
    }
    }
    viser(p, jeu);
    return true;
}
void GestesMonde::lever(Promenade& p) {
    P3 r = levee_;
    // La place où l'on se tenait a pu être prise entre-temps.
    if (!p.tient(r.x, r.y, r.z) && !p.proche(levee_, 2, r)) return;
    levee_ = r; posture_ = SeLeve; posee_ = 0; guide_ = false; verbe_.clear(); vise_ = {};
    depart_ = {p.corps.x, p.corps.y, p.yeux}; arrivee_ = {r.x, r.y, r.z + p.taille};
    signaler(Evenement::Releve, siege_, centre(siege_));
}
void GestesMonde::refermer(bool lu) {
    if (activite_ != Lit) return;
    activite_ = Rien; relache_ = false; visee_ = 0;
    if (lu) faits_[size_t(sujet_)] = 1;
    if (const int k = mobileDe_[size_t(sujet_)]; k >= 0) { auto& b = mobiles_[size_t(k)]; b.repartir(); }
    if (!fiche_.gestes[size_t(sujet_)].parole) signaler(Evenement::Referme, sujet_, centre(sujet_));
    sujet_ = -1;
}
void GestesMonde::cesser(Promenade&) { if (activite_ == Regarde) { activite_ = Rien; sujet_ = -1; guide_ = false; visee_ = 0; } }
bool GestesMonde::annuler(Promenade& p) {
    if (enSelle()) { velo_.agir(p); verbe_.clear(); visee_ = 0; return true; }
    if (activite_ == Lit) { refermer(plusLoin_ + 1 >= int(lu_.pages.size())); return true; }
    if (activite_ == Regarde) { cesser(p); return true; }
    if (posture_ == SAssoit || posture_ == Assis) { lever(p); return posture_ == SeLeve; }
    return false;
}
void GestesMonde::feuilleter(int sens) {
    if (activite_ != Lit || !sens) return;
    const int n = int(lu_.pages.size()), suivante = page_ + (sens > 0 ? 1 : -1);
    if (suivante >= n) { refermer(true); return; }
    if (suivante < 0) return;
    page_ = suivante; plusLoin_ = std::max(plusLoin_, page_);
    if (!fiche_.gestes[size_t(sujet_)].parole) signaler(Evenement::Page, sujet_, centre(sujet_));
}
void GestesMonde::regarder(Promenade& p, float dx, float dy) {
    if (dx != 0 || dy != 0) guide_ = false;
    const float k = p.champPied/Promenade::CHAMP_PIED;   // de près, la même main déplace moins l'image
    p.regarder(dx*k, dy*k);
}
void GestesMonde::quitter(Promenade& p) {
    velo_.quitter(p); proposeVelo_ = false;
    refermer(false); cesser(p);
    posture_ = Debout; siege_ = -1; guide_ = false; vise_ = {}; verbe_.clear();
    if (tenu_ >= 0) { auto& b = mobiles_[size_t(mobileDe_[size_t(tenu_)])]; b.repartir(); tenu_ = -1; }
}

// MARK: le temps

bool GestesMonde::vraie(const ConditionMonde& c, const Promenade& p) const {
    using C = ConditionMonde;
    switch (c.genre) {
    case C::Fait: return faits_[size_t(c.geste)];
    case C::Porte: { const auto& b = mobiles_[size_t(mobileDe_[size_t(c.geste)])]; return c.ouverte ? b.ouvert >= 1 : b.ouvert <= 0; }
    case C::Assis: return posture_ == Assis && siege_ == c.geste;
    case C::Tenu: return tenu_ == c.geste;
    case C::Pose: return tenu_ != c.geste && mobiles_[size_t(mobileDe_[size_t(c.geste)])].place == c.depot;
    case C::Pres: case C::Loin: break;
    }
    if (!p.pied || p.part < 1) return false;
    P3 ou = c.point;
    if (c.geste >= 0) ou = centre(c.geste);
    else if (!c.objet.empty()) for (size_t i = 0; i < acteurDe_.size(); ++i) if (fiche_.reactions[i].objet == c.objet) ou = mobiles_[size_t(acteurDe_[i])].ici.ou;
    const float d = ecart(p.corps, ou), v = std::hypot(p.vitesse.x, p.vitesse.y);
    if (c.allure == C::Arret && v > .2f) return false;
    if (c.allure == C::Marche && (v <= .2f || v > 2.4f)) return false;
    if (c.allure == C::Course && v <= 2.4f) return false;
    return c.genre == C::Pres ? d <= c.distance : d >= c.distance;
}

/// Ceux qui réagissent. La première réaction vraie l'emporte ; un trajet commencé se termine.
void GestesMonde::suivre(const Promenade& p, float dt) {
    std::vector<char> pris(mobiles_.size());
    for (size_t i = 0; i < fiche_.reactions.size(); ++i) {
        const auto& r = fiche_.reactions[i]; const auto k = size_t(acteurDe_[i]); auto& b = mobiles_[k];
        const bool vrai = std::all_of(r.quand.begin(), r.quand.end(), [&](const auto& c) { return vraie(c, p); });
        depuisReaction_[i] = vrai ? depuisReaction_[i] + dt : 0;
        if (!vrai || depuisReaction_[i] < r.pendant || pris[k]) continue;
        pris[k] = 1;
        if (r.fait == ReactionMonde::Aller) {
            b.but = r.vers; b.capRepos = r.cap*DEGRE; b.vitesse = r.vitesse; b.marche = Promenade::norme(b.but - b.ici.ou) > .02f;
            if (!b.marche) b.capBut = b.capRepos;
        } else if (!b.marche) b.capBut = std::atan2(p.corps.y - b.ici.ou.y, p.corps.x - b.ici.ou.x);
    }
    for (size_t k = 0; k < mobiles_.size(); ++k) if (auto& b = mobiles_[k]; b.geste < 0) {
        const P3 reste = b.but - b.ici.ou; const float l = Promenade::norme(reste);
        if (b.marche && l < 1e-3f) b.marche = false;
        if (b.marche && std::hypot(reste.x, reste.y) > .01f) b.capBut = std::atan2(reste.y, reste.x);
        else if (!pris[k]) b.capBut = b.capRepos;
        const float d = tour(b.capBut - b.cap);
        b.cap += std::clamp(d*(1 - std::exp(-dt*7)), -4.f*dt, 4.f*dt);
        // On se tourne avant de partir, puis on part.
        if (b.marche && std::abs(d) < 50*DEGRE) b.ici.ou = b.ici.ou + reste*std::min(1.f, b.vitesse*dt/l);
        lacet(b.cap - b.avantDessin, b.ici.q);
    }
}

void GestesMonde::animer(const Promenade& p, float dt) {
    const auto vue = p.vue();
    for (auto& b : mobiles_) {
        if (b.geste < 0) continue;
        const auto& g = fiche_.gestes[size_t(b.geste)]; const auto& f = formes_[size_t(b.geste)];
        const float w = echelles_[size_t(b.geste)];
        if (g.genre == GesteMonde::Porte) {
            const float avant = b.ouvert, but = b.veut ? 1.f : 0.f, pas = dt/DUREE_PORTE;
            b.ouvert += std::clamp(but - b.ouvert, -pas, pas);
            // Elle attend que le passage soit dégagé : elle ne se referme sur personne.
            if (g.passage && avant >= OUVERTE && b.ouvert < OUVERTE && p.pied && dansLeSeuil(g, p.corps.x, p.corps.y, Promenade::CORPS)) b.ouvert = OUVERTE;
            b.ici = porte(b);
            continue;
        }
        PlaceMonde but;
        if (activite_ == Lit && sujet_ == b.geste) {
            // Le haut de la page (+Y du dessin) vers le haut de l'image, la page face aux yeux.
            const float penche = 14*DEGRE, loin = .30f + 1.2f*std::max(f.demi.x, f.demi.y)*w;
            const Axes a{vue.droite, vue.haut*std::cos(penche) + vue.devant*std::sin(penche), vue.haut*std::sin(penche) - vue.devant*std::cos(penche)};
            float q[4], r[4]; depuis(a, q); lacet(g.main*DEGRE, r); suite(q, r, but.q);
            but.ou = vue.oeil + vue.devant*loin + vue.haut*(.10f*loin) - tourner(but.q, f.milieu)*w;
        } else if (tenu_ == b.geste) {
            // Dans la main droite, debout comme il était posé.
            const float loin = .34f + .8f*std::max(f.demi.x, f.demi.y)*w;
            lacet(std::atan2(vue.droite.y, vue.droite.x) + g.main*DEGRE, but.q);
            but.ou = vue.oeil + vue.devant*loin + vue.droite*(.42f*loin) - vue.haut*(.36f*loin) - tourner(but.q, f.milieu)*w;
        } else but = auRepos(b, b.place);
        b.part = std::min(1.f, b.part + dt/DUREE_MAIN);
        b.ici = b.part < 1 ? entre(b.avant, but, doux(b.part)) : but;
    }
}

void GestesMonde::avancer(Promenade& p, const JPAnimationMonde& jeu, double temps) {
    const float dt = float(std::clamp(temps, 0., .1));
    const float avant = p.avant, cote = p.cote; const bool marche = avant != 0 || cote != 0;
    if (!marche) relache_ = true;
    // Marcher quitte le regard, puis le siège. Une touche tenue depuis avant le geste ne compte pas.
    if (p.pied && marche && relache_) { if (activite_ == Regarde) cesser(p); else if (activite_ == Rien && posture_ == Assis) lever(p); }
    const bool retenu = p.pied && (posture_ != Debout || activite_ != Rien);
    if (retenu) { p.avant = p.cote = 0; p.vitesse = {}; }
    if (guide_ && p.pied) {
        const float k = 1 - std::exp(-dt*5), d = tour(capGuide_ - p.butCap), s = siteGuide_ - p.butSite;
        p.butCap += d*k; p.butSite += s*k;
        if (std::abs(d) + std::abs(s) < .003f) guide_ = false;
    }
    if (enSelle()) {
        const bool bloque = velo_.descenteBloquee();
        velo_.avancer(p, temps);
        if (velo_.descenteBloquee() && !bloque) {
            dit_ = "Il manque de la place. Avance un peu pour poser le vélo.";
            resteDit_ = 4;
        } else if (bloque && !velo_.descenteBloquee()) { dit_.clear(); resteDit_ = 0; }
        if (!enSelle()) visee_ = 0;
    } else {
        p.avancer(dt);
        p.avant = avant; p.cote = cote;
    }
    const float champ = activite_ == Regarde ? fiche_.gestes[size_t(sujet_)].champ*DEGRE : Promenade::CHAMP_PIED;
    p.champPied = std::abs(p.champPied - champ) < 1e-4f ? champ : p.champPied + (champ - p.champPied)*(1 - std::exp(-dt*6));

    if (p.pied && posture_ != Debout) {
        posee_ = std::min(1.f, posee_ + dt/(posture_ == SeLeve ? DUREE_LEVER : DUREE_ASSISE));
        const P3 o = posture_ == Assis ? arrivee_ : depart_ + (arrivee_ - depart_)*doux(posee_);
        p.corps.x = o.x; p.corps.y = o.y; p.yeux = o.z;
        if (posee_ >= 1 && posture_ == SAssoit) { posture_ = Assis; faits_[size_t(siege_)] = 1; signaler(Evenement::Assis, siege_, centre(siege_)); visee_ = 0; }
        else if (posee_ >= 1 && posture_ == SeLeve) { posture_ = Debout; p.corps = levee_; signaler(Evenement::Leve, siege_, levee_); siege_ = -1; visee_ = 0; }
    }
    if (activite_ == Regarde && (regarde_ += dt) > 1.2f) faits_[size_t(sujet_)] = 1;
    animer(p, dt); suivre(p, dt);

    if (p.pied && p.part >= 1) {
        if (etape_ < 0 && !fiche_.etapes.empty()) raconter(0);
        if (etape_ >= 0) {
            const auto& issues = fiche_.etapes[size_t(etape_)].issues;
            for (size_t i = 0; i < issues.size(); ++i) {
                const bool vrai = std::all_of(issues[i].quand.begin(), issues[i].quand.end(), [&](const auto& c) { return vraie(c, p); });
                depuisIssue_[i] = vrai ? depuisIssue_[i] + dt : 0;
                if (vrai && depuisIssue_[i] >= issues[i].pendant) { raconter(issues[i].vers); break; }
            }
        }
        if (activite_ != Lit && resteDit_ > 0 && (resteDit_ -= dt) <= 0) dit_.clear();
    }
    // La tête bouge à chaque image, la visée se refait dix fois par seconde.
    if ((visee_ -= dt) <= 0) { visee_ = .1; viser(p, jeu); }
}

void GestesMonde::prevenir(std::string_view mot) {
    if (mot.empty() || (!dit_.empty() && dit_ != mot)) return;
    dit_ = mot; resteDit_ = .4f;
}
void GestesMonde::croiser(int pose, P3 ou) {
    for (size_t i = 0; i < formes_.size(); ++i) if (fiche_.gestes[i].parole && formes_[i].pose == pose) fixes_[i].ou = ou;
}
void GestesMonde::placer(JPAnimationMonde& jeu) const {
    velo_.placer(jeu);
    for (const auto& b : mobiles_) {
        const auto& a = jeu.poses[size_t(b.pose)];
        float retour[4], q[4]; lacet(-std::atan2(a.s, a.c), retour); suite(retour, b.ici.q, q);
        const auto r = axes(q); const P3 t = tourner(retour, b.ici.ou - xyz(a.base))*(1/a.base.w);
        const JPRigide d{{r.x.x, r.y.x, r.z.x, t.x}, {r.x.y, r.y.y, r.z.y, t.y}, {r.x.z, r.y.z, r.z.z, t.z}};
        auto& m = jeu.mobiles[jeu.parPose[size_t(b.pose)] - 1];
        m.apres = jpMouvement::suite(d, m.apres);
    }
}
