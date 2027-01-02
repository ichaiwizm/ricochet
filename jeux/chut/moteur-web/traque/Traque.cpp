// L'ordre d'une image, et ce que l'extérieur en voit.
#include "Partie.hpp"
namespace traque {
using namespace reglage;
namespace { std::vector<std::string>& connues() { static std::vector<std::string> v; return v; } }

void Partie::commencer(uint32_t graine) {
    e = {}; e.h.e = graine ? graine * 2654435761u | 1u : 1u; for (int i = 0; i < 4; ++i) e.h.brut();
    e.portes.resize(lieu.portes.size()); e.mobiles.resize(lieu.mobiles.size()); e.lampes.resize(lieu.lampes.size()); e.vues.resize(recit.vues.size());
    for (size_t i = 0; i < lieu.mobiles.size(); ++i) e.mobiles[i].p = lieu.mobiles[i].p, e.mobiles[i].cap = lieu.mobiles[i].cap;
    for (int i : recit.caches) e.mobiles[size_t(i)].visible = false;
    for (auto [i, v] : recit.ouvertes) e.portes[size_t(i)].part = e.portes[size_t(i)].but = v;
    for (int i : recit.verrous) e.portes[size_t(i)].verrou = true;
    e.quand.assign(size_t(recit.faits()), -1); e.marques.assign(recit.marques.size(), 0); e.faitsGestes.assign(recit.gestes.size(), 0); e.faitsRegles.assign(recit.regles.size(), 0);
    e.lampeTenue = recit.lampe; if (recit.lampe && recit.lampeMobile >= 0) e.mobiles[size_t(recit.lampeMobile)].visible = false;
    e.courant.a = e.courant.but = recit.courant; e.moment = recit.moment;
    P3 p = lieu.depart, r; e.cap = lieu.capDepart; if (recit.depart >= 0) p = lieu.places[size_t(recit.depart)].p, e.cap = lieu.places[size_t(recit.depart)].cap;
    e.corps = lieu.marche.proche(p, 3, r) ? r : p; e.yeux = e.corps.z + e.taille; saisies = 0; saisie = -1; reveil = 0; bruits.clear(); coince = 0;
    changer(recit.debut); deplacer(0); demandeRepere = -2; repere = e; montrer(0, {});
}

void Partie::saisir() {
    auto& r = e.r; const float a = std::atan2(r.p.y - e.corps.y, r.p.x - e.corps.x); r.mode = Mode::Saisir; saisie = 0; r.p = {e.corps.x + std::cos(a) * .75f, e.corps.y + std::sin(a) * .75f, e.corps.z}; r.cap = tour(a + PI); r.vitesse = 0; allure(Allure::Saisit); sonner("gorge-rodeur", "", r.p + P3{0, 0, 1.6f}, 1.4f);
}
void Partie::reveiller() {
    const Hasard h = e.h; const int s = e.sursauts; const float tourne = e.tourne; e = repere; e.h = h; e.sursauts = s; e.tourne = tourne; saisie = -1; reveil = 2.8f; e.vitesse = {}; e.air = 1; e.retient = false; e.peur = .5f; e.elan = 0; e.geste = e.porte = -1; e.yeux = e.corps.z + e.taille;
    nuit = true; if (saisies < int(recit.reveils.size())) lancer(recit.reveils[size_t(saisies)]); deplacer(0); nuit = false; ++saisies; eloigner();
}

void Partie::avancer(const Entrees& entrees, float dt) {
    bruits.clear(); if (e.fini) { montrer(dt, entrees); return; }
    Entrees n = entrees; const bool fige = saisie >= 0 || reveil > 2.5f || e.noir > .9f; if (fige) n.avant = n.cote = 0, n.agir = n.passer = n.manivelle = n.souffle = n.tenir = false;
    if (reveil > 2.5f || saisie > .8f || e.noir > .99f) n.cap = e.cap, n.site = e.site;   // dans le noir, le regard est posé pour l'instant d'après
    e.temps += dt; e.tFort += dt; e.calme += dt; reveil = std::max(0.f, reveil - dt);
    if (saisie >= 0) {
        saisie += dt; e.cap = n.cap; e.site = n.site; auto& r = e.r; r.phase = std::min(1.f, saisie / .8f); if (saisie > .8f) { const P3 o = oeil() + P3{-std::sin(e.cap) * .16f, std::cos(e.cap) * .16f, 0}; sonner("souffle-rodeur", "", o, 1.3f, 5); } sonner("coeur", "", oeil(), 1, 4);
        if (saisie > 3.8f) reveiller();
        montrer(dt, n); return;
    }
    if (n.passer && !e.affiches.empty()) e.affiches.pop_back();
    marcher(n, dt); souffler(n, dt); eclairer(n, dt); viser(); agir(n, dt); battants(dt); roder(dt); regards(dt); deplacer(dt); raconter(dt); bruire(dt);
    if (demandeRepere > -2 && saisie < 0) {
        repere = e; if (demandeRepere >= 0) { const auto& p = lieu.places[size_t(demandeRepere)]; P3 r = p.p; lieu.marche.proche(p.p, 1.5f, r); repere.corps = r; repere.cap = p.cap; repere.site = 0; } demandeRepere = -2;
    }
    montrer(dt, n);
}

void Partie::montrer(float dt, const Entrees& n) {
    const auto& r = e.r; const float d = r.present ? echos.chemin(r.p + P3{0, 0, 1.5f}, oeil(), e.portes, true) : 1e9f; const bool alerte = r.present && !r.immobile && r.mode != Mode::Ordre && r.mode != Mode::Suspect;
    float peur = r.present ? std::clamp(1 - d / 13, 0.f, 1.f) * .65f : 0; if (alerte && d < 14) peur = std::max(peur, .6f); if (r.present && (r.mode == Mode::Poursuit || r.mode == Mode::Elan) && d < 20) peur = 1; if (saisie >= 0) peur = 1;
    peur = std::max(peur, e.peurBas); e.peur = vers(e.peur, peur, dt * (peur > e.peur ? 1.4f : .12f)); if (e.peur > .25f && saisie < 0 && dt > 0) sonner("coeur", "", oeil(), e.peur, 4);
    int m = e.moment; if (r.present && !r.immobile && !e.tenirMoment) m = r.mode == Mode::Poursuit || r.mode == Mode::Elan ? 3 : alerte && d < 16 ? 2 : r.repos > 0 ? 4 : d < 7 ? 2 : std::max(1, e.moment == 4 ? 1 : e.moment); if (e.fin >= 0) m = 5;
    const float v = std::hypot(e.vitesse.x, e.vitesse.y), b = std::clamp(n.tete, 0.f, 1.f) * std::min(1.4f, v / MARCHE), s = std::sin(PI * std::clamp(e.enjambee, 0.f, 1.f)), c = (e.gauche ? 1 : -1) * s * b;
    vue.oeil = oeil() + P3{-std::sin(e.cap) * .007f * c, std::cos(e.cap) * .007f * c, .013f * s * b}; vue.cap = e.cap; vue.site = e.site; vue.roulis = .0045f * c;
    vue.lampe = e.lampe; vue.manivelle = e.manivelle; vue.enMain = e.lampeTenue; vue.lampePosee = !e.lampeTenue && recit.lampeMobile >= 0 && e.mobiles[size_t(recit.lampeMobile)].visible ? cles[size_t(recit.lampeMobile)] : "";
    auto tremble = [&](const EtatLampe& l, int g) { if (l.tremble <= 0) return l.a; const float t = float(e.temps) * 17 + g * 3.7f, x = std::sin(t) + std::sin(t * 2.3f + 1) + std::sin(t * .71f); return l.a * (x > .4f ? 1.f : x > -.6f ? .45f : .05f); };
    vue.courant = tremble(e.courant, 0); vue.lampes.resize(e.lampes.size()); for (size_t i = 0; i < e.lampes.size(); ++i) vue.lampes[i] = std::clamp(vue.courant * tremble(e.lampes[i], int(i) + 1) * lieu.lampes[i].force, 0.f, 1.f);
    vue.peur = e.peur; vue.noir = std::max({e.noir, saisie >= 0 ? std::clamp((saisie - .35f) / .45f, 0.f, 1.f) : 0, std::clamp(reveil / 2.5f, 0.f, 1.f)}); vue.fini = e.fini; vue.moment = MOMENTS[size_t(m)];
    const int k = lieu.pieceEn(e.corps); vue.piece = k >= 0 ? lieu.pieces[size_t(k)].id : ""; vue.viser = saisie >= 0 || e.geste >= 0 || e.fin >= 0 ? "" : vise.verbe; vue.tient = e.mains.empty() ? "" : recit.objets[size_t(e.mains.back())].id;
    rodeur = {r.present, r.p, r.cap, r.vitesse, r.phase, r.tete, r.penche, r.present ? r.allure : Allure::Absente}; if (saisie > .85f) rodeur.visible = false;
    poses.clear();
    for (size_t i = 0; i < e.mobiles.size(); ++i) {
        const auto& q = e.mobiles[i]; const auto& o = lieu.mobiles[i]; Pose p{cles[i], q.p, q.cap, q.visible, q.rou, q.tan}; if (q.angle > 0) p.roulis += q.angle * std::sin(2 * PI * q.phase);
        if (o.porte >= 0) p.cap = o.cap + lieu.portes[size_t(o.porte)].ouvre * e.portes[size_t(o.porte)].part;
        if (!p.visible || ecart(p.p, o.p) > 1e-4f || std::abs(tour(p.cap - o.cap)) > 1e-4f || p.roulis != 0 || p.tangage != 0) poses.push_back(std::move(p));
    }
    textes.clear(); for (auto& a : e.affiches) textes.push_back({recit.textes[size_t(a.texte)].genre, recit.textes[size_t(a.texte)].contenu, a.reste});
}

struct Traque::Dedans { Partie p; };
Traque::Traque() : d_(std::make_unique<Dedans>()) {}
Traque::~Traque() = default;
void Traque::recettesConnues(std::vector<std::string> v) { connues() = std::move(v); }
bool Traque::charger(const Hauteurs& sol, const std::string& lieu, const std::string& scenario, float intensite, uint32_t graine, std::string& erreur) {
    auto n = std::make_unique<Dedans>(); Partie& p = n->p; erreur.clear();
    if (sol.n <= 0) { erreur = "Le lieu n'a pas de sol."; return false; }
    if (!p.lieu.lire(sol, lieu, erreur) || !p.recit.lire(p.lieu, scenario, connues(), erreur) || !p.recit.finissable(p.lieu, erreur)) return false;
    p.intensite = std::clamp(intensite, 0.f, 1.f); p.echos.preparer(p.lieu); p.chemins.preparer(p.lieu); for (auto& m : p.lieu.mobiles) p.cles.push_back("mobile/" + m.id);
    p.commencer(graine); p.prete = true; d_ = std::move(n); return true;
}
void Traque::avancer(const Entrees& n, double dt) { if (d_->p.prete && dt > 0) d_->p.avancer(n, float(std::min(dt, .1))); }
const Vue& Traque::vue() const { return d_->p.vue; }
const Rodeur& Traque::rodeur() const { return d_->p.rodeur; }
const std::vector<Pose>& Traque::poses() const { return d_->p.poses; }
const std::vector<Bruit>& Traque::bruits() const { return d_->p.bruits; }
const std::vector<Texte>& Traque::textes() const { return d_->p.textes; }
float Traque::etouffe(P3 s, P3 o) const { return d_->p.prete ? d_->p.echos.etouffe(s, o, d_->p.e.portes) : 0; }
P3 Traque::passage(P3 s, P3 o) const { return d_->p.prete ? d_->p.echos.passage(s, o, d_->p.e.portes) : s; }
float Traque::chemin(P3 s, P3 o) const { return d_->p.prete ? d_->p.echos.chemin(s, o, d_->p.e.portes, false) : ecart(s, o); }
std::string Traque::etape() const { const auto& p = d_->p; return p.e.etape >= 0 && size_t(p.e.etape) < p.recit.etapes.size() ? p.recit.etapes[size_t(p.e.etape)].id : ""; }
std::string Traque::sauver() const { return d_->p.prete ? ecrire(d_->p) : ""; }
bool Traque::reprendre(const std::string& s) { return d_->p.prete && relire(d_->p, s); }
}  // namespace traque
