// Ce qui relie les lois de la casse au monde : qui a été frappé, où, avec quoi ; puis les morceaux prennent leur place et leur élan.
#include "Dedans.hpp"
#include "CasseChocs.hpp"
#include "CasseLois.hpp"
#include "CassePoudre.hpp"
#include "Tole.hpp"
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <algorithm>
#include <bit>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <future>
#include <mutex>
#include <set>
#include <unordered_set>

namespace etabli {
namespace {
using namespace casse;
constexpr int SAUT = 4;                               // la tôle avance tous les quatre pas : 2 ms
constexpr int VIVANTS = 150, PAR_COUP = 44;           // morceaux en tout, et par rupture
D3 vers(const Pose& p, V3 x) { return d3(E(J(p.q).Conjugated() * (J(x) - J(p.p)))); }
D3 tourne(const Pose& p, V3 x) { return d3(E(J(p.q).Conjugated() * J(x))); }
V3 dehors(const Pose& p, D3 x) { return E(J(p.q) * J(v3(x))); }
V3 lieu(const Pose& p, D3 x) { return E(J(p.p) + J(p.q) * J(v3(x))); }
double durete(Matiere m) { return m == Matiere::Acier ? 1 : m == Matiere::Verre || m == Matiere::TerreCuite ? .8 : m == Matiere::FerBlanc ? .15 : .28; }  // supposé : part du choc qui reste brève face à ce matériau

/// Deux morceaux nés l'un dans l'autre s'ignorent : écartés ici, avant que Jolt ne mesure leur croisement à chaque pas. Le résultat est celui de `ignorer`.
struct Sourds final : JPH::GroupFilter {
    std::unordered_set<uint64_t> l; static uint64_t cle(uint32_t a, uint32_t b) { return a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; }
    bool CanCollide(const JPH::CollisionGroup& a, const JPH::CollisionGroup& b) const override { return l.empty() || !l.count(cle(a.GetGroupID(), b.GetGroupID())); }
};

class Casseur : public Metier {
    struct Objet { std::unique_ptr<Brique> brique; std::unique_ptr<Verre> verre; std::unique_ptr<Tole> tole; D3 centre; uint32_t image = RIEN; uint64_t ne = 0, quand = 0, etat = 0; bool occupe = false; uint32_t dessins = 0; Promis<std::unique_ptr<Tole>> trou; std::shared_ptr<const Ecran> ecran; };  // etat : monte à chaque coup reçu, une découpe ne vaut que pour l'état où elle a été prise ; ecran : la peau d'une brique, pour la poudre qui s'y pose
    struct Demande { uint32_t corps, autre; Frappe f; Suite avis; V3 p, n; Matiere ma; };
    struct Prete { Suite s; std::shared_ptr<Objet> apres; std::vector<Masse> poids; std::vector<std::vector<Coquille>> coques; std::vector<std::vector<CoquePrete>> pretes; std::vector<Forme> formes; std::vector<Objet> suite; Gerbe gerbe; bool garde = false; };  // suite : chaque morceau, prêt à casser à son tour
    struct Essai { uint32_t corps = RIEN; uint64_t etat = 0; Frappe f; uint64_t mur = 0, vu = 0; Promis<Prete> f2; };  // mur : le pas où elle peut servir, jamais avant, même si la machine a fini plus tôt
    struct Presse { uint64_t debut = 0, fort = 0, vu = 0, pas = 0; double travail = 0, du = 0; bool dit = false, griffe = false, fini = false, perce = false; std::set<uint32_t> coques; std::vector<std::vector<Plan>> faces; double energie = 0, masse = 0, vite = 0; V3 d; bool libre = false; float v0 = 0; D3 v; V3 p, n; Matiere m{}; };
    struct Appui { Plan f; uint64_t vu; };
    struct Nuage { uint64_t quand; V3 p, n; double volume; uint32_t graine; }; std::vector<Nuage> nuages; std::vector<uint32_t> tas;  // paillettes de verre et poudre de brique posées sur l'établi
    struct Envol { uint64_t ne; V3 sol; std::shared_ptr<Poudre> p; Promis<std::pair<std::shared_ptr<Poudre>, Poudre::Image>> tire; Promis<Poudre::Image> suite; Promis<std::vector<std::pair<uint32_t, Forme>>> parts; uint32_t forme = RIEN, piece = RIEN; bool fini = false; }; std::vector<Envol> envols; struct Depot { uint32_t corps, piece; std::shared_ptr<Poudre> p; }; std::vector<Depot> depots; std::vector<uint32_t> poses;  // la poudre en l'air ; celle posée sur l'établi, la plus vieille d'abord
    Interieur* m = nullptr; std::map<uint32_t, Objet> objets; std::vector<Demande> demandes;
    static constexpr size_t RESERVE = 8, DE_FRONT = 2; std::vector<Essai> reserve; V3 visait{};  // découpes prêtes ou en route autour du point visé
    struct Differe { Demande d; Essai e; uint64_t ne; }; std::vector<Differe> differes;  // rien n'était prêt : l'outil rebondit, et l'objet cède dès que sa découpe est mûre
    struct Dessin { uint64_t quand; uint32_t corps, rang; Promis<Forme> f; }; std::vector<Dessin> dessins;  // une fente qui s'ouvre : rien ne bouge, l'image se fait à côté et se montre deux images plus tard, toujours au même pas
    std::unique_ptr<Chocs> chocs; JPH::Ref<Sourds> sourds = new Sourds;
    template <class T> static void jeter(T&& x) { Rebut::commun().jeter(std::move(x)); }
    void ignorer(uint32_t a, uint32_t b, bool oui) {
        if (oui) sourds->l.insert(Sourds::cle(a, b)); else sourds->l.erase(Sourds::cle(a, b));
        for (uint32_t k : {a, b}) if (JPH::Body* c = m->jolt(k); c && !c->GetCollisionGroup().GetGroupFilter()) c->SetCollisionGroup({sourds, k, 0});
        m->ignorer(a, b, oui);
    }
    std::map<uint64_t, Presse> presses; std::map<uint32_t, std::map<uint32_t, Appui>> appuis; std::vector<std::tuple<uint32_t, uint32_t, uint64_t>> melees; int vivants = 0; std::map<uint32_t, std::vector<Plan>> taillees;  // faces des coques déjà vues
    static D3 ici(const Pose& q, const Objet& o, V3 x) { return vers(q, x) + o.centre; }  // du monde au solide : un morceau garde le repère de l'objet entier, son corps est centré sur lui
    /// Monde rend à l'objet frappé tout l'élan que l'outil a perdu. S'il est posé, c'est l'établi qui le prend ; s'il est libre, il ne part jamais plus vite que l'outil.
    struct Rendu { uint32_t corps; V3 p, n; float j, vite; bool pose; }; std::vector<Rendu> rendus; std::map<uint32_t, uint64_t> bouge;
    bool pose(uint32_t id, V3 n) { JPH::Body* b = m->jolt(id); if (!b) return true; if (!b->IsActive() || m->pas - bouge[id] > 20) return true; for (auto& [_, a] : soutiens[id]) if (m->pas - a.second < 40 && a.first.x * n.x + a.first.y * n.y + a.first.z * n.z < -.3f) return true; return false; }
    std::map<uint32_t, std::map<uint32_t, std::pair<V3, uint64_t>>> soutiens;
    void freiner(const Contact& c, uint32_t id, double e, bool tombe) { if (tombe || e <= 0) return; const float v = c.approche - std::sqrt(std::max(0.f, c.approche * c.approche - 2 * float(e) / std::max(c.masse, 1e-9f))); rendus.push_back({id, c.centre, c.n, c.masse * v, c.approche, pose(id, c.n)}); }
    void rendre() { for (auto& r : rendus) if (JPH::Body* b = m->jolt(r.corps)) { const float garde = r.pose ? 0 : std::min(r.j, m->corps[r.corps].masse * r.vite), j = r.j - garde; if (j > 0 && !m->corps[r.corps].fixe) { m->pousser(r.corps, r.p, E(J(r.n) * j)); } (void)b; } rendus.clear(); }
    static uint64_t paire(uint32_t a, uint32_t b) { return uint64_t(a) << 32 | b; }

    /// Tout ce que le corps dessine, réuni en un solide. Les bulles du verre sont posées dedans, elles ne se coupent pas.
    /// Ce que l'objet contient sans en être fait (les vis d'un bocal) : sa forme porte un autre nom de corps. Rien sinon.
    const Modele::F* apart(uint32_t k) const {
        if (k >= m->formesLivrees.size()) return nullptr; auto& [q, r] = m->formesLivrees[k]; const Modele& o = m->modeles[q]; const auto& f = o.formes[r];
        return f.nom != "bulles" && !f.corps.empty() && f.corps != o.formes[0].corps && o.coques.count(f.corps) ? &f : nullptr;
    }
    Forme peau(const Corps& c) {
        Forme l; for (auto& [i, p] : c.pieces) {
            const uint32_t k = m->pieces[i].forme; if (k < m->formesLivrees.size()) { auto& [q, r] = m->formesLivrees[k]; if (m->modeles[q].formes[r].nom == "bulles" || apart(k)) continue; }
            const Forme* f = m->patron(k); if (!f) continue;
            const uint32_t b = uint32_t(l.sommets.size()), d = uint32_t(l.indices.size()); for (Sommet x : f->sommets) { x.p = lieu(p, d3(x.p)); x.n = dehors(p, d3(x.n)); x.t = dehors(p, d3(x.t)); l.sommets.push_back(x); } for (uint32_t x : f->indices) l.indices.push_back(x + b); for (Lot x : f->lots) { x.debut += d; l.lots.push_back(x); }
        }
        return l;
    }
    /// Un objet entier, prêt à céder. Le préparer prend le quart d'une seconde : fait à côté, et gardé d'une remise à l'autre.
    static std::shared_ptr<const Objet> appreter(const Forme& l, const std::string& nom, Matiere matiere, double masse, uint32_t g) {
        uint64_t cle = 1469598103934665603ull ^ g ^ uint64_t(matiere) << 40; auto mele = [&](const void* d, size_t n) { const uint32_t* q = static_cast<const uint32_t*>(d); for (size_t i = 0; i < n / 4; ++i) cle = (cle ^ q[i]) * 1099511628211ull; }; mele(l.sommets.data(), l.sommets.size() * sizeof(Sommet)); mele(l.indices.data(), l.indices.size() * 4);
        static std::mutex verrou; static std::map<uint64_t, std::shared_ptr<const Objet>> connus; { std::lock_guard<std::mutex> v(verrou); if (auto it = connus.find(cle); it != connus.end()) return it->second; }
        auto o = std::make_shared<Objet>(); const Solide s = souder(l.sommets.data(), l.sommets.size(), l.indices.data(), l.indices.size(), l.lots);
        if (s.t.empty() || bordsLibres(s)) { fprintf(stderr, "casse : %s n'est pas fermé, il ne cassera pas\n", nom.c_str()); return nullptr; }
        if (matiere == Matiere::TerreCuite) o->brique = std::make_unique<Brique>(s, g); else if (matiere == Matiere::Verre) o->verre = std::make_unique<Verre>(s, g, true);
        else {
            double R = 0, H = 0, yf = 0; for (auto& p : s.p) { R = std::max(R, std::hypot(p.x, p.z)); H = std::max(H, p.y); } std::vector<double> sol; for (auto& p : s.p) if (std::hypot(p.x, p.z) < .7 * R && p.y < .3 * H) sol.push_back(p.y); if (!sol.empty()) { std::nth_element(sol.begin(), sol.begin() + long(sol.size() / 2), sol.end()); yf = sol[sol.size() / 2]; }  // milieu des moulures du fond
            std::vector<double> mur; for (auto& p : s.p) if (p.y > .3 * H && p.y < .9 * H) mur.push_back(std::hypot(p.x, p.z)); if (mur.size() > 10) { std::nth_element(mur.begin(), mur.begin() + long(mur.size() / 2), mur.end()); R = mur[mur.size() / 2]; }
            o->tole = std::make_unique<Tole>(s, R, H, yf, .0002, g); o->tole->masse = masse; o->tole->preparer();
        }
        std::lock_guard<std::mutex> v(verrou); if (connus.size() > 11) connus.clear(); connus[cle] = o; return o;
    }
    std::vector<std::pair<uint32_t, Promis<std::unique_ptr<Objet>>>> attente;
    void prets() {  // au premier besoin, jamais avant : la partie ne dépend pas de la vitesse de la machine
        for (auto& [id, f] : attente) if (auto p = prendre(f)) objets[id] = std::move(*p); attente.clear();
    }
public:
    void poser(Interieur& i) override {
        m = &i; chocs.reset(); chocs = std::make_unique<Chocs>(m->monde, m->pas, PAS, [this](const JPH::Body& b) { auto o = objets.find(uint32_t(b.GetUserData()) - 1); return o != objets.end() && o->second.ne; }, [this](const JPH::Body& a, const JPH::Body& b) { return enfonce(uint32_t(a.GetUserData()) - 1, uint32_t(b.GetUserData()) - 1) || enfonce(uint32_t(b.GetUserData()) - 1, uint32_t(a.GetUserData()) - 1) || ensemble(uint32_t(a.GetUserData()) - 1, uint32_t(b.GetUserData()) - 1); }); if (!reserve.empty()) jeter(std::move(reserve)); reserve.clear(); if (!differes.empty()) jeter(std::move(differes)); differes.clear(); dessins.clear(); sourds->l.clear(); attente.clear(); objets.clear(); demandes.clear(); presses.clear(); nuages.clear(); envols.clear(); depots.clear(); poses.clear(); tas.clear(); appuis.clear(); melees.clear(); rendus.clear(); soutiens.clear(); bouge.clear(); vivants = 0;
        for (auto& c : m->corps) if (c.vivant && !c.fixe) {
            if (c.objet != "brique" && c.objet != "bocal" && c.objet != "boite") continue;
            if (c.matiere != Matiere::TerreCuite && c.matiere != Matiere::Verre && c.matiere != Matiere::FerBlanc) continue;
            Forme l = peau(c); if (l.indices.empty()) continue;
            attente.push_back({c.id, confier([l = std::move(l), nom = c.objet, ma = c.matiere, kg = double(c.masse), g = c.id * 2654435761u + 12345] { auto p = appreter(l, nom, ma, kg, g); return p ? dupliquer(*p) : nullptr; })});
        }
        for (auto& c : m->corps) if (c.matiere == Matiere::Acier && c.vivant && !c.fixe && c.coques.size() && !estClou(c)) for (auto& h : c.coques) facettes(&h);
    }

    // MARK: prévoir. Dès que l'outil est au-dessus de l'objet, la découpe du coup possible se calcule à côté : aucun coup n'attend.
    // Ce qui est lancé, et quand cela peut servir, ne dépend que des gestes et du pas : la partie se rejoue pareille sur toute machine.
    void avant(double) override {
        const auto& z = m->visee; if (m->pas % 12 != 1 || !z.sur || m->outil == RIEN || !m->jolt(m->outil)) return;
        if (!attente.empty()) prets();
        const double vif = norme(d3(z.p) - d3(visait)) / (12 * PAS); visait = z.p; if (vif > .3 && !z.geste) return;  // la main passe : elle ne vise pas encore
        struct Vu { double loin; uint32_t id; Frappe f; double leger; }; std::vector<Vu> l;
        for (auto& [k, o] : objets) {
            JPH::Body* b = m->jolt(k); if (o.tole || o.occupe || !b) continue;
            JPH::AABox bo = b->GetWorldSpaceBounds(); bo.ExpandBy(JPH::Vec3::sReplicate(.006f)); if (!bo.Contains(J(z.p))) continue;
            const Pose q = m->pose(k); const D3 x = ici(q, o, z.p); Frappe f; f.p = corps(o).pres(x); const double d = norme(f.p - x); if (d > .02) continue; f.n = tourne(q, z.n); f.d = f.n * -1;
            const JPH::Vec3 c = (J(z.p) - JPH::Vec3(b->GetCenterOfMassPosition())).Cross(J(z.n)); l.push_back({d, k, f, b->GetMotionProperties()->GetInverseMass() + c.Dot(b->GetInverseInertia().Multiply3x3(c))});
        }
        std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.loin != b.loin ? a.loin < b.loin : a.id < b.id; }); if (l.size() > 2) l.resize(2);
        for (const bool libre : {false, true}) for (auto& x : l) for (const float vite : {z.lache, z.geste ? z.tenu : 0.f, z.plein}) {  // libre : un bocal couché peut rouler sous le coup, on prépare aussi ce cas-là
            if (vite < .5f || (libre && (l.size() > 1 || !objets[x.id].verre))) continue; Frappe f = x.f; f.vitesse = vite; f.energie = .5 / (1 / .6 + (libre ? x.leger : 0)) * vite * vite * durete(Matiere::Acier); preparer(x.id, f);
        }
#ifdef __EMSCRIPTEN__
        // Un seul fil : la découpe se fait pendant que l'outil est tenu en haut, immobile, où l'on ne voit pas l'attente.
        if (z.geste && z.tenu > .97f * z.plein && !l.empty()) { Frappe f = l[0].f; f.vitesse = z.tenu; f.energie = .5 * .6 * z.tenu * z.tenu * durete(Matiere::Acier); if (Essai* e = trouver(l[0].id, f, true); e && e->f2.valid()) e->f2.wait(); }
#endif
    }
    void preparer(uint32_t id, const Frappe& f) {
        Objet& o = objets[id]; for (auto& e : reserve) if (const double k = e.f.energie / f.energie; e.corps == id && e.etat == o.etat && norme(e.f.p - f.p) < .007 && k > .72 && k < 1.4) { e.vu = m->pas; return; }
        const bool fort = f.energie > BREF; if (size_t(std::count_if(reserve.begin(), reserve.end(), [&](auto& e) { return e.mur > m->pas && (e.f.energie > BREF) == fort; })) >= DE_FRONT || !(o.brique ? o.brique->juger(f) : o.verre->juger(f)).cede) return;
        if (reserve.size() >= RESERVE) { auto v = reserve.end(); for (auto it = reserve.begin(); it != reserve.end(); ++it) if (it->mur <= m->pas && it->vu != m->pas && (v == reserve.end() || it->vu < v->vu)) v = it; if (v == reserve.end()) return; jeter(std::move(*v)); reserve.erase(v); }
        reserve.push_back(lancer(id, f));
    }
    /// Combien de pas laisser à une découpe. Un coup bref touche 280 ms après le clic ; un coup fort s'est levé plus longtemps, et la sienne, plus longue, a eu le temps.
    static constexpr double BREF = 5; static uint64_t delai(const Objet& o, const Frappe& f) { return o.verre ? (o.verre->entier() ? 840 : 480) : uint64_t(std::clamp(480 + 48 * (f.energie - BREF), 480., 960.)); }
    Essai lancer(uint32_t id, const Frappe& f) {
        const Objet& o = objets[id]; return {id, o.etat, f, m->pas + delai(o, f), m->pas, confier([c = std::shared_ptr<Objet>(dupliquer(o)), f, n = places()] { return calculer(c, f, n); })};
    }
    /// La découpe la plus proche de ce coup ; `bientot` : même si elle n'est pas encore mûre.
    Essai* trouver(uint32_t id, const Frappe& f, bool bientot) {
        Essai* r = nullptr; double mieux = 1e9; const uint64_t etat = objets[id].etat;
        for (auto& e : reserve) if (const double k = f.energie / std::max(1e-9, e.f.energie), d = norme(e.f.p - f.p); e.corps == id && e.etat == etat && (bientot || e.mur <= m->pas) && d < .016 && k > .5 && k < 1.9)
            if (const double note = d / .016 + std::fabs(std::log(k)) + double(e.mur > m->pas ? e.mur - m->pas : 0); note < mieux) { mieux = note; r = &e; }
        return r;
    }
    void oublier(uint32_t id) { for (auto it = reserve.begin(); it != reserve.end();) if (it->corps == id) { jeter(std::move(*it)); it = reserve.erase(it); } else ++it; }
    static const Fige& corps(const Objet& o) { return o.brique ? o.brique->corps() : o.verre->corps(); }
    static std::unique_ptr<Objet> dupliquer(const Objet& o) { auto c = std::make_unique<Objet>(); if (o.tole) c->tole = std::make_unique<Tole>(*o.tole); if (o.brique) c->brique = std::make_unique<Brique>(*o.brique); if (o.verre) c->verre = std::make_unique<Verre>(*o.verre); c->centre = o.centre; c->ecran = o.ecran; return c; }
    int places() const { return std::clamp(VIVANTS - vivants, 1, PAR_COUP); }

    // MARK: recevoir
    void toucher(const Contact& c, Reponse& r) override { if (!attente.empty() && c.energie > .04f) for (auto& [id, _] : attente) if (id == c.a || id == c.b) { prets(); break; }
        encaisser(c, r, c.b, c.a, c.poseB, c.n, c.ma, false); encaisser(c, r, c.a, c.b, c.poseA, E(-J(c.n)), c.mb, true); }
    void encaisser(const Contact& c, Reponse& r, uint32_t id, uint32_t autre, const Pose& q, V3 n, Matiere contre, bool tombe) {
        auto it = objets.find(id); if (it == objets.end()) return;
        if (autre != m->outil) soutiens[id][autre] = {n, m->pas};
        Objet& o = it->second; if (o.tole) { enfoncer(c, r, id, autre, q, n, contre, tombe, *o.tole); return; }
        if (!c.choc || c.energie < .02f || m->pas - o.ne < 20 || (o.occupe && c.energie < 1)) return;
        Frappe f; f.p = ici(q, o, c.centre); f.n = tourne(q, n); D3 rel = (d3(c.va) - d3(c.vb)) * (tombe ? -1 : 1); f.d = tourne(q, v3(rel)); if (norme(f.d) < 1e-6 || point(unite(f.d), f.n) > -.4) f.d = f.n * -1; f.d = unite(f.d);
        f.vitesse = c.approche; f.energie = c.energie * durete(contre); f.galbe = tombe ? .018 : c.zone == Zone::Face ? .05 : c.zone == Zone::Griffe ? .004 : .012; f.face = c.zone == Zone::Face ? .0125 : .009;
        f.p = corps(o).pres(f.p);
        Suite a = o.brique ? o.brique->juger(f) : o.verre->juger(f); if (a.cede && vivants >= VIVANTS) { a.cede = a.passe = false; a.absorbe = .9 * f.energie; }
        if (a.cede) { const Essai* e = trouver(id, f, true); if (!e || e->mur > m->pas + 64) { a.passe = false; if (autre == m->outil && o.ne && m->pas - o.ne < 480) { a.cede = false; a.absorbe = .9 * f.energie; } } }  // rien de prêt : l'outil rebondit. Un morceau qui vient de naître du même coup ne recasse pas
        r.absorbe = float(std::min(double(c.energie), a.absorbe + (c.energie - f.energie) * .5)); if (a.passe && !tombe && m->corps[autre].vivant && !m->corps[autre].fixe) { r.traverse = true; freiner(c, id, r.absorbe, tombe); }
        for (auto& d : demandes) if (d.corps == id) { if (d.f.energie < f.energie) d = {id, autre, f, a, c.centre, n, contre}; return; }
        demandes.push_back({id, autre, f, a, c.centre, n, contre});
    }

    // MARK: rompre
    uint32_t piece(uint32_t k) const { return k < m->corps.size() && !m->corps[k].pieces.empty() ? m->corps[k].pieces[0].first : RIEN; }
    void montrer(uint32_t id, Objet& o, Forme f) {  // le corps garde son nom et change de peau
        ++o.dessins;
        Forme& g = o.image == RIEN ? m->forger() : m->formes[o.image]; const uint32_t i = g.id, v = o.image == RIEN ? 1 : g.version + 1; g = std::move(f); g.id = i; g.version = v;
        if (o.image == RIEN) { o.image = i; m->rhabiller(id, i); }
    }
    /// À chaque image d'un pli : la tôle remet à jour les seuls sommets qui ont bougé, sans recopier les mégaoctets qui n'ont pas changé.
    void redessiner(uint32_t id, Objet& o) {
        Forme* g = o.image == RIEN ? nullptr : &m->formes[o.image]; std::vector<Sommet>* l = g && o.tole->pareille(*g) ? &g->sommets : nullptr; const Forme& f = o.tole->image(0, 1, l);
        if (l) { ++o.dessins; ++g->version; } else montrer(id, o, f);
    }
    static std::vector<Coquille> coquilles(const Solide& s, bool verre) {
        if (!verre) return coques(s, 0, {}, 40);
        double lo = 1e9, hi = -1e9, tmin = 9, tmax = -9, r0 = 1e9, R = 0; for (auto& p : s.p) { double r = std::hypot(p.x, p.z); lo = std::min(lo, p.y); hi = std::max(hi, p.y); r0 = std::min(r0, r); R = std::max(R, r); } (void)tmin; (void)tmax;
        std::vector<double> y; if (r0 < .6 * R && hi - lo > .012) y.push_back(lo + .0075); else if (hi - lo > .06) y.push_back((lo + hi) / 2);
        // Un tesson : une coque par 40 degrés de courbure, une seule s'il est petit. Chaque coque coûte à chaque pas, pour tout ce qui la touche.
        const double v = volume(s); if (v < 1e-6) return coques(s, 0, {}, 12); return coques(s, M_PI / 4.5, v < 6e-6 ? std::vector<double>{} : y, 14);
    }
    /// Tout ce qui peut se faire d'avance, sans toucher au monde : découpe, poids, coques, images.
    static Prete calculer(std::shared_ptr<Objet> o, Frappe f, int places) {
        struct Duree { double h = Attentes::ms(); ~Duree() { Attentes::plus(Attentes::ici().calcul, Attentes::ms() - h); } } duree; Prete r; const bool verre = bool(o->verre); r.s = verre ? o->verre->frapper(f, places) : o->brique->frapper(f, places); r.apres = o; if (!r.s.cede) { if (r.s.fend) r.formes.push_back(image(*o)); return r; }
        if (!verre) r.gerbe = Gerbe::tirer(r.s, f, uint32_t(f.energie * 1e6)); double tout = r.s.poudre; for (auto& x : r.s.morceaux) { r.poids.push_back(peser(x)); tout += r.poids.back().volume; }
        r.garde = r.poids[0].volume > .8 * tout && (!verre || o->verre->entier()); const size_t n = r.poids.size(); r.coques.resize(n); r.pretes.resize(n); r.formes.resize(n); r.suite.resize(n);
        Atelier::commun().faire(n, [&](size_t i) { {
            const D3 c = !i && r.garde ? o->centre : r.poids[i].centre; r.coques[i] = coquilles(r.s.morceaux[i], verre); for (auto& h : r.coques[i]) for (auto& p : h) p = v3(d3(p) - c); for (auto& h : r.coques[i]) r.pretes[i].push_back(construireCoque(h)); std::shared_ptr<const Ecran> ecran; if (!verre) ecran = std::make_shared<Ecran>(r.s.morceaux[i]);
            if (!i && r.garde) r.formes[i] = image(*o); else { r.formes[i] = forme(r.s.morceaux[i], 0, 1); decaler(r.formes[i], c); }
            if (!i && r.garde) { o->ecran = ecran; return; } Objet& e = r.suite[i]; e.ecran = ecran; e.centre = r.poids[i].centre; if (verre) e.verre = std::make_unique<Verre>(std::move(r.s.morceaux[i]), 0, false); else { e.brique = std::make_unique<Brique>(std::move(r.s.morceaux[i]), 0); e.brique->fatigue = .2; } } });
        return r;
    }
    static void decaler(Forme& f, D3 c) { if (norme(c) > 0) for (auto& x : f.sommets) x.p = v3(d3(x.p) - c); }
    static Forme image(const Objet& o) { Forme f = o.brique ? o.brique->image(0, 1) : o.verre->image(0, 1); decaler(f, o.centre); return f; }
    void rompre(Demande& d, Essai* faite = nullptr) {
        auto it = objets.find(d.corps); if (it == objets.end() || !m->jolt(d.corps)) return;
        Objet& o = it->second; const bool verre = bool(o.verre); const double rho = verre ? RHO_VERRE : RHO_BRIQUE; Prete z; if (o.occupe && !faite) return;
        if (!d.avis.cede) { z.s = verre ? o.verre->frapper(d.f, 0) : o.brique->frapper(d.f, 0);
            if (z.s.fend) { o.dessins++; dessins.push_back({m->pas + 64, d.corps, o.dessins, confier([c = std::shared_ptr<Objet>(dupliquer(o))] { return image(*c); })}); } }
        else {
            Essai* e = faite ? faite : trouver(d.corps, d.f, true);
            if (!faite && (!e || e->mur > m->pas)) { Essai x; if (e) { x = std::move(*e); reserve.erase(reserve.begin() + (e - reserve.data())); } else x = lancer(d.corps, d.f); o.occupe = true; differes.push_back({d, std::move(x), o.ne}); return; }
            z = prendre(e->f2); z.s.elan *= d.f.energie / std::max(1e-9, e->f.energie);
            o.occupe = false; o.ecran = z.apres->ecran; if (z.apres->brique) o.brique = std::move(z.apres->brique); else { z.apres->verre->fatigue = std::max(z.apres->verre->fatigue, o.verre->fatigue); o.verre = std::move(z.apres->verre); }
        }
        Suite& s = z.s; if (!verre || d.avis.cede) { ++o.etat; oublier(d.corps); } const Corps& c = m->corps[d.corps]; const uint32_t pa = piece(d.autre), pb = piece(d.corps); const float E = float(d.f.energie); const double t = m->temps();
        if (!s.cede) { if (s.fend) { if (!z.formes.empty()) montrer(d.corps, o, std::move(z.formes[0])); m->evenements.push_back({Genre::Fend, t, d.p, d.n, d.ma, c.matiere, pa, pb, float(d.f.vitesse), E * .3f, 0, .0005f, .02f}); } return; }
        // Élan du corps au moment où il cède ; l'impulsion du coup lui est déjà passée. Les éclats ne partent guère plus vite que ce qui les a frappés.
        JPH::Body* b = m->jolt(d.corps); const Pose q = m->pose(d.corps); const V3 v = E2(b->GetLinearVelocity()), w = E2(b->GetAngularVelocity()); const D3 g = ici(q, o, E2(JPH::Vec3(b->GetCenterOfMassPosition()))), centre = o.centre;
        double kg = 0; for (auto& x : z.poids) kg += x.volume * rho; s.elan = std::min(s.elan, .5 * kg * d.f.vitesse * d.f.vitesse * .25);
        auto lance = elancer(z.poids, rho, tourne(q, v), tourne(q, w), g, d.f.p, d.f.d, s.elan, uint32_t(m->pas) * 2u + 1);
        for (auto& x : lance) { const double a = std::max(4., 1.3 * d.f.vitesse), l = norme(x.v), k = norme(x.w); if (l > a) x.v = x.v * (a / l); if (k > 250) x.w = x.w * (250 / k); }
        const std::string objet = c.objet; const Matiere ma = c.matiere; std::vector<uint32_t> nes; std::vector<Naissance> dedans;
        for (auto& [i, p] : c.pieces) if (const uint32_t k = m->pieces[i].forme; const Modele::F* y = apart(k)) {  // le contenu s'échappe, entier
            Naissance n; n.objet = objet; n.matiere = Matiere::Acier; n.masse = y->masse; n.pose = q; n.rotation = w; n.formes = {{k, p}}; n.coques = m->modeles[m->formesLivrees[k].first].coques.at(y->corps);
            D3 x; double nb = 0; for (auto& h : n.coques) for (auto& a : h) { a = lieu(p, d3(a)); x = x + d3(a); ++nb; } const D3 bras = d3(lieu(q, x * (1 / std::max(1., nb)))) - d3(E2(JPH::Vec3(b->GetCenterOfMassPosition())));
            n.vitesse = v3(d3(v) + croix(d3(w), bras)); dedans.push_back(std::move(n));
        }
        for (size_t i = 0; i < s.morceaux.size(); ++i) {
            const double kilos = z.poids[i].volume * rho; if (z.coques[i].empty()) continue;
            if (!i && z.garde) {
                montrer(d.corps, o, std::move(z.formes[i])); m->recoquer(d.corps, std::move(z.coques[i]), float(kilos), std::move(z.pretes[i])); o.ne = m->pas; cacherBulles(d.corps);
                if (JPH::Body* y = m->jolt(d.corps)) { y->SetLinearVelocity(J(dehors(q, lance[0].v))); y->SetAngularVelocity(J(dehors(q, lance[0].w))); } nes.push_back(d.corps); continue;
            }
            Forme& f = m->forger(); { const uint32_t id = f.id; f = std::move(z.formes[i]); f.id = id; f.version = 1; }
            Naissance n; n.objet = objet; n.matiere = ma; n.masse = float(kilos); n.pose = {lieu(q, z.poids[i].centre - centre), q.q}; n.vitesse = dehors(q, lance[i].v); n.rotation = dehors(q, lance[i].w); n.coques = std::move(z.coques[i]); n.pretes = std::move(z.pretes[i]); n.formes = {{f.id, {}}};
            const uint32_t k = m->naitre(n); if (!m->jolt(k)) continue;
            Objet& e = z.suite[i]; e.ne = m->pas; e.image = f.id; const uint32_t gr = k * 2654435761u + 77; if (verre) e.verre->nommer(gr); else e.brique->nommer(gr);
            objets[k] = std::move(e); nes.push_back(k); ++vivants;
        }
        if (!z.garde) { m->retirer(d.corps); if (auto x = objets.extract(d.corps)) jeter(std::move(x.mapped())); }
        for (auto& n : dedans) if (const uint32_t k = m->naitre(n); m->jolt(k)) nes.push_back(k);
        std::vector<std::pair<uint32_t, uint32_t>> deux; for (size_t i = 0; i < nes.size(); ++i) for (size_t j = i + 1; j < nes.size(); ++j) deux.push_back({uint32_t(i), uint32_t(j)}); std::vector<float> croises(deux.size());
        partager(deux.size(), [&](size_t de, size_t a) { for (size_t k = de; k < a; ++k) croises[k] = melee(nes[deux[k].first], nes[deux[k].second]); });
        for (size_t k = 0; k < deux.size(); ++k) if (const auto [i, j] = deux[k]; croises[k] > .0006f) { ignorer(nes[i], nes[j], true); melees.push_back({nes[i], nes[j], m->pas}); }
        for (auto& x : depots) if (x.corps == d.corps) {  // ce qui dormait dessus retombe là où il peut
            m->pieces[x.piece].visible = false; for (auto& y : x.p->portes(d.corps)) { y.p = d3(lieu(q, y.p)) + D3{0, 8e-4, 0}; y.p = vers(q, v3(y.p)) + centre; y.v = tourne(q, v); z.gerbe.grains.push_back(y); } }
        std::erase_if(depots, [&](auto& x) { return x.corps == d.corps; });
        if (!verre) souffler(d, q, centre, z.gerbe); else nuages.push_back({m->pas + 230, d.p, d.n, std::max(s.poudre, 2e-8) /* un bord de verre perd toujours quelques paillettes : 50 mg, supposé */, uint32_t(m->pas) * 97u + d.corps});
        m->evenements.push_back({Genre::Casse, t, d.p, d.n, d.ma, ma, pa, nes.empty() ? pb : piece(nes[0]), float(d.f.vitesse), E, float(2 * E / std::max(.1, d.f.vitesse)), verre ? .0003f : .0008f, 0});
        jeter(std::move(z));
    }
    /// L'établi, ou rien : un morceau bougerait sous sa poudre.
    bool sous(V3 p, float haut, V3& ou) {
        struct Fixes final : JPH::BodyFilter { bool ShouldCollideLocked(const JPH::Body& b) const override { return b.IsStatic(); } } f; JPH::RRayCast r(J(p), JPH::Vec3(0, -haut, 0)); JPH::RayCastResult k;
        if (!m->monde.GetNarrowPhaseQueryNoLock().CastRay(r, k, {}, {}, f)) return false; ou = E2(JPH::Vec3(r.GetPointOnRay(k.mFraction))); return true;
    }
    /// La poudre de brique part avec le coup. Chaque image se calcule à côté pendant la précédente et se montre à son heure, au dernier pas de l'image : personne n'attend.
    static constexpr uint64_t POSE = 32;
    void souffler(const Demande& d, const Pose& q, D3 centre, Gerbe& g) {
        Envol e; if (g.grains.empty() || !sous(d.p, .6f, e.sol)) return; for (auto& x : g.grains) { x.p = d3(lieu(q, x.p - centre)); x.v = d3(dehors(q, x.v)); } e.ne = m->pas;
        e.tire = confier([l = std::move(g.grains), y = double(e.sol.y), gr = uint32_t(m->pas) * 97u + d.corps, dt = double(2 * POSE - 1 - m->pas % POSE) * PAS, c = obstacles(double(2 * POSE - 1 - m->pas % POSE) * PAS)] { auto p = std::make_shared<Poudre>(l, y, gr); auto i = p->avancer(0, dt, c); return std::pair{p, std::move(i)}; }); envols.push_back(std::move(e));
    }
    /// Tout ce qui peut recevoir un grain, à cet instant. L'outil tenu n'en garde pas.
    std::vector<Obstacle> obstacles(double dt) const {
        std::vector<Obstacle> r; for (auto& c : m->corps) {
            if (!c.vivant || c.id == m->outil) continue; const JPH::Body* b = m->jolt(c.id); if (!b) continue; const Pose q = m->pose(c.id); auto place = [](JPH::Vec3Arg p, JPH::QuatArg t) { Place l; l.p = d3(E2(p)); l.x = t.GetX(); l.y = t.GetY(); l.z = t.GetZ(); l.w = t.GetW(); return l; };
            Obstacle o; o.corps = c.id; o.fixe = c.fixe; o.de = o.a = place(J(q.p), J(q.q)); JPH::AABox z = b->GetWorldSpaceBounds(); float marge = .001f;
            if (!c.fixe && b->IsActive()) { const JPH::Vec3 v = b->GetLinearVelocity(), w = b->GetAngularVelocity(); const float l = w.Length(); const JPH::Quat t = l > 1e-6f ? JPH::Quat::sRotation(w / l, l * float(dt)) : JPH::Quat::sIdentity(); const JPH::Vec3 g(b->GetCenterOfMassPosition()); o.a = place(g + v * float(dt) + t * (J(q.p) - g), (t * J(q.q)).Normalized()); o.v = d3(E2(v)); marge += (v.Length() + l * z.GetExtent().Length()) * float(dt); }
            z.ExpandBy(JPH::Vec3::sReplicate(marge)); o.lo = d3(E2(z.mMin)); o.hi = d3(E2(z.mMax)); if (auto it = objets.find(c.id); it != objets.end() && it->second.ecran) { o.ecran = it->second.ecran; o.centre = it->second.centre; }
            else o.coque = [s = JPH::ShapeRefC(b->GetShape()), g = s_centre(b)](D3 a, D3 d, double& f, D3& n) {
                JPH::RayCast ra(J(v3(a)) - g, J(v3(d))); JPH::RayCastSettings op; op.SetBackFaceMode(JPH::EBackFaceMode::IgnoreBackFaces); op.mTreatConvexAsSolid = false; JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> k; s->CastRay(ra, op, {}, k); if (!k.HadHit() || k.mHit.mFraction > f) return false;
                f = k.mHit.mFraction; n = d3(E2(s->GetSurfaceNormal(k.mHit.mSubShapeID2, ra.GetPointOnRay(k.mHit.mFraction)))); return true; };
            r.push_back(std::move(o));
        } return r;
    }
    static JPH::Vec3 s_centre(const JPH::Body* b) { return b->GetShape()->GetCenterOfMass(); }
    void voler() {
        if ((m->pas + 1) % POSE) return;
        for (auto& e : envols) {
            const uint64_t age = m->pas - e.ne; if (age < POSE) continue; const double dt = double(POSE) * PAS, t = double(age) * PAS;
            if (e.parts.valid()) {  // tout est posé : chaque morceau garde ses grains
                auto l = prendre(e.parts); for (auto& [k, f] : l) {
                    if (k == Poudre::LIBRE) { Forme& g = m->formes[e.forme]; f.id = g.id; f.version = g.version + 1; std::swap(g, f); continue; }
                    if (k >= m->corps.size() || !m->corps[k].vivant) continue; Forme& g = m->forger(); const uint32_t id = g.id; g = std::move(f); g.id = id; g.version = 1; depots.push_back({k, uint32_t(m->pieces.size()), e.p}); m->corps[k].pieces.push_back({uint32_t(m->pieces.size()), {}}); m->pieces.push_back({uint32_t(m->pieces.size()), id, m->pose(k), true});
                }
                jeter(std::move(l)); e.fini = true; poses.push_back(e.piece); if (poses.size() > 24) { m->pieces[poses[0]].visible = false; poses.erase(poses.begin()); } continue;
            }
            if (e.tire.valid()) { auto [p, i] = prendre(e.tire); e.p = p; Forme& f = m->forger(); e.forme = f.id; f.indices = e.p->forme.indices; f.lots = e.p->forme.lots; f.version = 0; e.piece = uint32_t(m->pieces.size()); m->pieces.push_back({e.piece, e.forme, {}, true});
                f.sommets = std::move(i.sommets); ++f.version; }
            else { auto i = prendre(e.suite); std::swap(m->formes[e.forme].sommets, i.sommets); ++m->formes[e.forme].version; const bool pose = i.pose || age > 4800; jeter(std::move(i)); if (pose) { e.parts = confier([p = e.p, c = obstacles(0)] { return p->partager(c); }); continue; } }
            e.suite = confier([p = e.p, t, dt, c = obstacles(dt)] { return p->avancer(t, dt, c); });
        }
        std::erase_if(envols, [](auto& e) { return e.fini; });
    }
    static void enterrer(Naissance& a, V3 s) { const float y = s.y - .004f; a.coques = {{{s.x, y, s.z}, {s.x + .001f, y, s.z}, {s.x, y, s.z + .001f}, {s.x, y + .001f, s.z}}}; }  // sous la surface : rien ne bute dessus
    void ranger(uint32_t k) { tas.push_back(k); if (tas.size() > 24) { m->retirer(tas[0]); tas.erase(tas.begin()); } }
    /// Les paillettes de verre ne se simulent pas : un huitième de seconde après le coup, elles sont par terre, là où l'établi les reçoit.
    void retomber(const Nuage& z) {
        Tirage t{z.graine | 1}; Forme& f = m->forger(); double reste = z.volume; const int n = 260; int mis = 0; const float cote = .05f; f.version = 1; V3 sol{}; bool vu = false;
        for (int i = 0; i < 4 * n && mis < n && reste > 0; ++i) {
            const double th = t.entre(0, 2 * M_PI), q = t.un(), l = .008 + .125 * std::pow(q, 1.7), c = std::pow(t.un(), 3.5), r = .0003 + .0013 * c, e = std::min(r * .5, .0005);
            const V3 o{z.p.x + float(l * std::cos(th)) + z.n.x * .01f, z.p.y + .03f, z.p.z + float(l * std::sin(th)) + z.n.z * .01f};
            JPH::RRayCast ra(J(o), JPH::Vec3(0, -.6f, 0)); JPH::RayCastResult k; if (!m->monde.GetNarrowPhaseQueryNoLock().CastRay(ra, k)) continue;
            bool fixe = false; for (auto& x : m->corps) if (x.fixe && x.vivant && x.jolt == k.mBodyID) fixe = true; if (!fixe) continue;  // un morceau bougerait sous sa poudre
            const V3 p = E2(JPH::Vec3(ra.GetPointOnRay(k.mFraction))); if (!vu) { sol = p; vu = true; } if (std::fabs(p.y - sol.y) > .002f) continue;
            ++mis; const int cotes = 3; const uint32_t b = uint32_t(f.sommets.size()); const double tour = t.entre(0, 6.28); const float u0 = float(t.un()), v0 = float(t.un());
            auto poser = [&](D3 w, D3 nn) { f.sommets.push_back({{p.x + float(w.x), p.y + float(w.y), p.z + float(w.z)}, v3(unite(nn)), u0 + float(w.x) / cote, v0 + float(w.z) / cote, v3(unite(D3{1, 0, 0} - unite(nn) * unite(nn).x)), float(e)}); };
            poser({r * t.entre(-.3, .3), e, r * t.entre(-.3, .3)}, {0, 1, 0});
            for (int s = 0; s < cotes; ++s) { const double a = tour + 6.2832 * s / cotes + t.entre(-.35, .35), w = r * t.entre(.7, 1.15); poser({w * std::cos(a), e * t.entre(.15, .6), w * std::sin(a)}, {std::cos(a), .7, std::sin(a)}); }
            poser({0, -.0001, 0}, {0, -1, 0});
            for (int s = 0; s < cotes; ++s) { const uint32_t a = b + 1 + uint32_t(s), d = b + 1 + uint32_t((s + 1) % cotes); for (uint32_t x : {b, d, a, b + uint32_t(cotes) + 1, a, d}) f.indices.push_back(x); }
            reste -= 1.6 * r * r * e;
        }
        if (f.indices.empty()) return;
        f.lots = {{0, uint32_t(f.indices.size()), "bocal/verre_bord"}};
        Naissance a; a.objet = "bocal"; a.matiere = Matiere::Verre; a.masse = .001f; a.fixe = true; a.formes = {{f.id, {}}}; enterrer(a, sol); ranger(m->naitre(a));
    }
    /// Un verre percé n'a plus ses bulles dessinées à part : elles resteraient dans le vide.
    void cacherBulles(uint32_t k) { const Corps& c = m->corps[k]; for (size_t i = 1; i < c.pieces.size(); ++i) m->pieces[c.pieces[i].first].visible = false; }
    static V3 E2(JPH::Vec3Arg a) { return etabli::E(a); }
    /// De combien deux corps se croisent encore, en mètres.
    float melee(uint32_t a, uint32_t b) {
        JPH::Body *x = m->jolt(a), *y = m->jolt(b); if (!x || !y || !x->GetWorldSpaceBounds().Overlaps(y->GetWorldSpaceBounds())) return 0;
        struct Pire : JPH::CollideShapeCollector { float p = 0; void AddHit(const JPH::CollideShapeResult& r) override { p = std::max(p, r.mPenetrationDepth); } } c; JPH::CollideShapeSettings s;
        const JPH::Mat44 ox = x->GetCenterOfMassTransform().ToMat44(), oy = y->GetCenterOfMassTransform().ToMat44();
        JPH::CollisionDispatch::sCollideShapeVsShape(x->GetShape(), y->GetShape(), JPH::Vec3::sReplicate(1), JPH::Vec3::sReplicate(1), ox, oy, {}, {}, s, c); return c.p;
    }

    // MARK: la tôle
    /// Deux morceaux nés du même coup se touchent par toute leur cassure : pendant leurs douze premières millisecondes, une comparaison sur six suffit à les écarter.
    bool ensemble(uint32_t a, uint32_t b) const { auto x = objets.find(a), y = objets.find(b); return x != objets.end() && y != objets.end() && x->second.ne && x->second.ne == y->second.ne && m->pas - x->second.ne < 24 && (m->pas - x->second.ne) % 6 != 1; }
    /// L'outil déjà dans la tôle : rien ne le repousse, et elle n'avance qu'un pas sur quatre. Comparer leurs coques, très enfoncées, ne sert qu'à ce pas-là.
    bool enfonce(uint32_t id, uint32_t autre) const { if (autre != m->outil || m->pas % SAUT == SAUT - 1) return false; auto p = presses.find(paire(id, autre)); return p != presses.end() && !p->second.griffe && !p->second.fini && m->pas - p->second.debut > 8 && m->pas - p->second.vu <= SAUT; }
    void enfoncer(const Contact& c, Reponse& r, uint32_t id, uint32_t autre, const Pose& q, V3 n, Matiere contre, bool tombe, Tole& t) {
        const Corps& x = m->corps[autre]; auto it = presses.find(paire(id, autre)); const bool mou = contre != Matiere::Acier && contre != Matiere::TerreCuite;
        if (x.fixe || tombe || (it == presses.end() && !(c.choc && c.energie > .05 && c.ma != Matiere::Verre && !mou))) {
            D3 no = tourne(q, n) * -1; no = no * -1; D3 p = vers(q, c.centre); (void)no; D3 f = tourne(q, n) * -1; appuis[id][autre] = {{f, point(f, p)}, m->pas};  // la boîte s'y appuie : elle ne passe pas à travers
            if (tombe && c.choc && c.energie > .15f) { r.absorbe = .9f * c.energie; }
            return;
        }
        if (it == presses.end()) { it = presses.emplace(paire(id, autre), Presse{}).first; it->second.debut = it->second.fort = m->pas; it->second.v0 = c.approche; it->second.griffe = c.zone == Zone::Griffe; }
        if (it->second.fini) { it->second.vu = m->pas; return; }  // l'outil n'enfonce plus : il repose sur la tôle
        Presse& p = it->second; const Pose& po = tombe ? c.poseB : c.poseA; p.m = contre; p.p = c.centre; p.n = n; p.vu = m->pas; p.coques.insert(tombe ? c.coqueB : c.coqueA);
        if (p.griffe && !p.perce && p.debut == m->pas) {
            const double demi = .0105, fond = .0045, W = t.prix(demi, fond); Objet& o = objets[id];
            if (c.energie > W && !o.trou.valid()) {  // la fente se découpe à côté, pendant que les pointes sont dedans ; toujours prête au même pas ; d'ici là la tôle ne bouge plus, la copie se fait là-bas aussi
                const D3 ou = vers(q, c.centre), no = tourne(q, n), large = tourne(q, E2(J(po.q) * JPH::Vec3(0, 0, 1)));
                o.quand = m->pas + 96; o.trou = confier([&t, ou, no, large, demi, fond] { auto z = std::make_unique<Tole>(t); z->percer(ou, no, large, demi, fond); z->preparer(); return z; });
                p.du = W; p.travail = W; p.perce = p.dit = true; m->evenements.push_back({Genre::Fend, m->temps(), c.centre, n, contre, Matiere::FerBlanc, piece(autre), piece(id), c.approche, float(W), 0, .002f, .0045f});
            } else p.griffe = false;
        }
        r.traverse = true; r.absorbe = float(std::min(double(c.energie), p.du)); p.du = std::max(0., p.du - r.absorbe); if (r.absorbe > 0) freiner(c, id, r.absorbe, tombe); if (p.debut != m->pas) r.muet = true;
    }
    /// Ce que l'outil a d'élan vers la tôle, mesuré sur les corps eux-mêmes : sa masse ressentie au point touché, sa vitesse, et si l'établi est derrière la boîte.
    bool peserOutil(Presse& p, uint32_t id, uint32_t autre) {
        JPH::Body *a = m->jolt(autre), *b = m->jolt(id); if (!a || !b || !a->IsDynamic() || !b->IsDynamic()) return false; const JPH::Vec3 x = J(p.p), v = a->GetPointVelocity(x) - b->GetPointVelocity(x); p.vite = v.Length(); if (p.vite < 1e-3f) { p.energie = 0; return true; }
        const JPH::Vec3 d = v / float(p.vite); p.d = E2(d); auto leger = [&](const JPH::Body& k) { const JPH::Vec3 c = (x - JPH::Vec3(k.GetCenterOfMassPosition())).Cross(d); return double(k.GetMotionProperties()->GetInverseMass() + c.Dot(k.GetInverseInertia().Multiply3x3(c))); };
        p.libre = !(d.GetY() < -.5f && pose(id, E2(-d))); p.masse = 1 / (leger(*a) + (p.libre ? leger(*b) : 0)); p.energie = .5 * p.masse * p.vite * p.vite; return true;
    }
    void retenir(const Presse& p, uint32_t id, uint32_t autre, double W) {  // le travail pris par les plis est retiré à l'outil, exactement
        const double j = p.masse * (p.vite - std::sqrt(std::max(0., p.vite * p.vite - 2 * W / p.masse))); if (j <= 0) return;
        m->pousser(autre, p.p, E2(J(p.d) * float(-j))); if (p.libre) m->pousser(id, p.p, E2(J(p.d) * float(j)));
    }
    const std::vector<Plan>& facettes(const Coquille* f) { uint32_t h = uint32_t(f->size()); for (auto& p : *f) { h = (h ^ std::bit_cast<uint32_t>(p.x)) * 16777619u; h = (h ^ std::bit_cast<uint32_t>(p.y)) * 16777619u; h = (h ^ std::bit_cast<uint32_t>(p.z)) * 16777619u; } auto it = taillees.find(h); return it != taillees.end() ? it->second : taillees.emplace(h, plans(*f)).first->second; }
    void plier(double dt) {
        if (m->pas % SAUT != SAUT - 1) return;
        for (auto& [id, o] : objets) if (o.tole) {
            std::vector<Tole::Outil> l; std::vector<Presse*> q; for (auto it = presses.begin(); it != presses.end();) {
                if (uint32_t(it->first >> 32) != id) { ++it; continue; } Presse& p = it->second; const uint32_t autre = uint32_t(it->first);
                if (m->pas - p.vu > 6 || !m->jolt(autre)) { if (!p.dit && p.travail > .01) dire(p, id, autre); it = presses.erase(it); continue; }
                if (m->pas - p.vu < SAUT && !p.griffe && !p.fini && peserOutil(p, id, autre)) {
                    if (p.energie > .03) p.fort = m->pas; else if (m->pas - p.fort > 24) p.fini = true;
                    const Pose ici = m->pose(id), la = m->pose(autre); const D3 o2 = vers(ici, la.p); auto& cs = m->corps[autre].coques; p.faces.clear(); p.v = tourne(ici, v3(d3(p.d) * p.vite));
                    for (uint32_t k : p.coques) if (k < cs.size()) { p.faces.push_back(facettes(&cs[k])); for (auto& z : p.faces.back()) { z.n = tourne(ici, dehors(la, z.n)); z.d += point(z.n, o2); } }
                    for (size_t k = 0; k < p.faces.size(); ++k) l.push_back({&p.faces[k], p.v, k ? 0 : p.energie}); q.push_back(&p); p.coques.clear();
                }
                if (p.griffe && p.perce && m->pas - p.vu < SAUT && peserOutil(p, id, autre)) {  // les pointes sont dans la tôle : elle se déchire devant elles, et les serre quand elles ressortent
                    const V3 a = p.d, b = p.n; const double entre = a.x * b.x + a.y * b.y + a.z * b.z < 0 ? .8 * o.tole->perce() : 25, W = std::min(p.energie, entre * p.vite * dt * SAUT); retenir(p, id, autre, W); p.travail += W;
                }
                if (!p.dit && m->pas - p.debut > 9) dire(p, id, autre);
                ++it;
            }
            if (o.trou.valid()) { if (m->pas < o.quand) continue; o.tole = prendre(o.trou); montrer(id, o, o.tole->image(0, 1));
                // Les pointes sont passées : elles ressortent par leur fente sans emporter la boîte.
                if (const uint32_t h = m->outil; h != RIEN && presses.count(paire(id, h)) && presses[paire(id, h)].perce && std::find_if(melees.begin(), melees.end(), [&](auto& z) { return std::get<0>(z) == h && std::get<1>(z) == id; }) == melees.end()) { ignorer(h, id, true); melees.push_back({h, id, m->pas}); }
                continue; }
            Tole& t = *o.tole; if (t.calme() && l.empty()) continue;
            std::vector<Plan> a; for (auto& [_, x] : appuis[id]) if (m->pas - x.vu < 20) a.push_back(x.f);
            const double W = t.avancer(dt * SAUT, l, a, 2);
            double tout = 1e-12; for (auto* p : q) tout += p->energie; for (auto* p : q) { const double part = W * p->energie / tout; uint32_t autre = 0; for (auto& [k, z] : presses) if (&z == p) autre = uint32_t(k); retenir(*p, id, autre, part); p->travail += part; }
            if (t.calme() || m->pas % 32 == 31) { redessiner(id, o); auto neuves = t.coques(); std::vector<CoquePrete> pretes(neuves.size());
                partager(neuves.size(), [&](size_t de, size_t a) { for (size_t i = de; i < a; ++i) pretes[i] = construireCoque(neuves[i]); }); m->recoquer(id, std::move(neuves), float(t.masse), std::move(pretes)); degager(id);
                // Une tôle pliée autour du marteau ne doit pas le pincer et repartir avec lui : il ressort d'abord du creux.
                if (const uint32_t h = m->outil; h != RIEN && l.empty() && lache(id, h) && m->jolt(h) && melee(h, id) > .0003f && std::find_if(melees.begin(), melees.end(), [&](auto& z) { return std::get<0>(z) == h && std::get<1>(z) == id; }) == melees.end()) { ignorer(h, id, true); melees.push_back({h, id, m->pas}); } }
        }
    }
    /// L'outil ne pousse plus cette tôle, et aucune pointe n'y est plantée.
    bool lache(uint32_t id, uint32_t h) const { auto z = presses.find(paire(id, h)); return z == presses.end() || (z->second.fini && !z->second.griffe); }
    /// La tôle a changé de forme : elle se repose sur ce qui la porte au lieu d'y rester enfoncée.
    void degager(uint32_t id) {
        for (int tour = 0; tour < 2; ++tour) for (auto& [autre, _] : appuis[id]) {
            JPH::Body *b = m->jolt(id), *c = m->jolt(autre); if (!b || !c || !(m->corps[autre].fixe || m->corps[autre].masse > .5f) || autre == m->outil || !b->GetWorldSpaceBounds().Overlaps(c->GetWorldSpaceBounds())) continue;
            struct Pire : JPH::CollideShapeCollector { float p = 0; JPH::Vec3 a = JPH::Vec3::sZero(); void AddHit(const JPH::CollideShapeResult& r) override { if (r.mPenetrationDepth > p) { p = r.mPenetrationDepth; a = r.mPenetrationAxis; } } } k; JPH::CollideShapeSettings s;
            JPH::CollisionDispatch::sCollideShapeVsShape(b->GetShape(), c->GetShape(), JPH::Vec3::sReplicate(1), JPH::Vec3::sReplicate(1), b->GetCenterOfMassTransform().ToMat44(), c->GetCenterOfMassTransform().ToMat44(), {}, {}, s, k);
            if (k.p < .0002f || k.a.LengthSq() < 1e-12f) continue; const JPH::Vec3 d = k.a.Normalized() * -(k.p - .0001f); if (d.GetY() < 0) continue;
            m->monde.GetBodyInterfaceNoLock().SetPosition(b->GetID(), b->GetPosition() + d, JPH::EActivation::DontActivate);
        }
    }
    void dire(Presse& p, uint32_t id, uint32_t autre) { p.dit = true; m->evenements.push_back({Genre::Tord, m->temps(), p.p, p.n, p.m, Matiere::FerBlanc, piece(autre), piece(id), p.v0, float(p.travail), 0, .006f, 0}); }

    void apres(double dt) override {
        rendre();
        for (auto& [id, o] : objets) if (JPH::Body* b = m->jolt(id)) { if (b->IsActive() && b->GetLinearVelocity().LengthSq() + b->GetAngularVelocity().LengthSq() * 1e-3f > .0025f) bouge[id] = m->pas; else if (!b->IsActive()) for (auto& [_, a] : appuis[id]) a.vu = m->pas; }
        // Les pointes prises dans la fente retiennent la boîte une demi-seconde, le temps que la griffe ressorte (amorti supposé) : sans cela elle part rouler.
        // Un morceau qui n'a presque plus d'élan s'arrête sur ses pointes au lieu de trembler pendant des secondes : amorti supposé, jamais en vol.
        if (m->pas % 32 == 0) for (auto& [id, o] : objets) if (JPH::Body* b = m->jolt(id); b && !o.tole && o.ne && m->pas - o.ne > 600 && b->IsActive()) {
            const bool lent = b->GetLinearVelocity().LengthSq() < .04f; b->GetMotionProperties()->SetLinearDamping(lent ? 5 : 0); b->GetMotionProperties()->SetAngularDamping(lent ? 9 : 0);
        }
        std::vector<Demande> d; d.swap(demandes); for (auto& x : d) rompre(x);
        for (size_t i = 0; i < differes.size();) if (m->pas >= differes[i].e.mur) { Differe x = std::move(differes[i]); differes.erase(differes.begin() + long(i)); auto o = objets.find(x.d.corps); if (o != objets.end() && o->second.ne == x.ne && o->second.occupe) rompre(x.d, &x.e); } else ++i;
        for (size_t i = 0; i < dessins.size();) if (m->pas >= dessins[i].quand) { Dessin x = std::move(dessins[i]); dessins.erase(dessins.begin() + long(i)); Forme g = prendre(x.f); auto o = objets.find(x.corps); if (o != objets.end() && o->second.dessins == x.rang) montrer(x.corps, o->second, std::move(g)); } else ++i;
        plier(dt);
        for (size_t i = 0; i < nuages.size();) if (m->pas >= nuages[i].quand) { const Nuage z = nuages[i]; nuages.erase(nuages.begin() + long(i)); retomber(z); } else ++i;
        voler();
        // Deux morceaux nés l'un dans l'autre s'ignorent tant qu'ils se croisent. Endormis ainsi, on les laisse : les forcer à se toucher ferait ressauter tout le tas.
        if (m->pas % 16 == 0) for (size_t i = 0; i < melees.size();) {
            auto& [a, b, ne] = melees[i]; JPH::Body *x = m->jolt(a), *y = m->jolt(b);
            if (x && y && a != m->outil && ((m->pas / 16 + i) % 4 || (!x->IsActive() && !y->IsActive()))) { ++i; continue; }
            if (!x || !y || melee(a, b) < .0003f) { if (x && y) ignorer(a, b, false); else sourds->l.erase(Sourds::cle(a, b)); melees[i] = melees.back(); melees.pop_back(); } else ++i;
        }
    }
};
}  // namespace
std::unique_ptr<Metier> nouvelleCasse() { return std::make_unique<Casseur>(); }
}  // namespace etabli
