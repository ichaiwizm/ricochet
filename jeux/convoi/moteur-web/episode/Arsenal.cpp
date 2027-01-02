#include "Arsenal.hpp"
#include "Json.hpp"
#include "Marcheur.hpp"
#include "Outils.hpp"

namespace ep {
namespace {
constexpr float GARDE_CLIC = .18f;     // s : un clic un peu trop tôt n'est pas perdu
constexpr float APRES_COURSE = .18f;   // s, l'arme revient devant lui
constexpr float POUSSE = 28;           // 1/s, à quelle vitesse l'arme monte après le coup
}
struct Arsenal::Dedans {
    std::vector<Arme> a; std::vector<sm::Projectile> p; std::vector<int> b, r; Hasard x; int en = 0, voulue = 0, tires = 0;
    Geste g = Geste::Prete; float t = 0, duree = 1, attend = 0, clic = 0, course = 0, visee = 0, serie = 0, ecart = 0, but[2]{}, recul[2]{}; bool appuie = false, vise = false, glisse = false;
    const Arme& ici() const { return a[size_t(en)]; }
    int& balles() { return b[size_t(en)]; } int& reserve() { return r[size_t(en)]; }
    void faire(Geste q, float s) { g = q; t = 0; duree = std::max(s, 1e-3f); }
    bool recharger() {
        if (g != Geste::Prete || balles() >= ici().chargeur || reserve() <= 0) return false;
        faire(Geste::Recharge, balles() == 0 && ici().rechargeVide > 0 ? ici().rechargeVide : ici().recharge); clic = 0; return true;
    }
    void finir() {
        switch (g) {
            case Geste::Range: en = voulue; attend = serie = 0; faire(Geste::Sort, ici().sortie); break;
            case Geste::Recharge: { const int n = std::min(ici().uneParUne ? 1 : ici().chargeur - balles(), reserve()); balles() += n; reserve() -= n;
                if (ici().uneParUne && balles() < ici().chargeur && reserve() > 0 && clic <= 0) faire(Geste::Recharge, ici().recharge); else g = Geste::Prete; break; }
            default: g = Geste::Prete;
        }
    }
};

Arsenal::Arsenal(std::vector<Arme> a, uint64_t graine) : d_(new Dedans) {
    auto& d = *d_; d.a = std::move(a); d.x = Hasard(graine * 104729 + 11);
    for (auto& w : d.a) {
        sm::Projectile p = w.balle == "roquette" ? sm::roquette(w.charge) : w.balle == "chevrotine" ? sm::chevrotine() : sm::munitions()[2];
        for (auto& m : sm::munitions()) if (m.nom == w.balle) p = m;
        d.p.push_back(p);
    }
    remplir();
}
void Arsenal::remplir() { auto& d = *d_; d.b.clear(); d.r.clear(); for (auto& w : d.a) d.b.push_back(w.chargeur), d.r.push_back(w.reserve); d.en = d.voulue = d.tires = 0; d.attend = d.clic = d.course = d.visee = d.serie = 0; d.but[0] = d.but[1] = d.recul[0] = d.recul[1] = 0; d.appuie = d.vise = false; d.faire(Geste::Sort, d.ici().sortie); }
bool Arsenal::choisir(int k) {
    auto& d = *d_; if (k < 0 || k >= int(d.a.size()) || k == d.voulue) return false;
    d.voulue = k; d.clic = 0;
    if (d.g == Geste::Range) { if (k == d.en) d.faire(Geste::Sort, d.ici().sortie); return true; }  // il revient sur son choix avant de l'avoir rangée
    const float deja = d.g == Geste::Sort ? 1 - part() : 0; d.faire(Geste::Range, d.ici().range); d.t = deja * d.duree; return true;
}
void Arsenal::suivante(int sens) { const int n = int(d_->a.size()); if (n > 1) choisir(((d_->voulue + sens) % n + n) % n); }
void Arsenal::gachette(bool oui) { auto& d = *d_; if (oui && !d.appuie) d.clic = GARDE_CLIC; d.appuie = oui; }
void Arsenal::viser(bool v) { d_->vise = v; }
bool Arsenal::recharger() { return d_->recharger(); }

int Arsenal::avancer(float dt, const Posture& q) {
    auto& d = *d_; int n = 0; const Arme* w = &d.ici();
    d.course = q.court ? APRES_COURSE : std::max(0.f, d.course - dt);
    if (d.g != Geste::Prete && d.g != Geste::Attend) { d.t += dt; while (d.g != Geste::Prete && d.t >= d.duree) { const float trop = d.t - d.duree; d.finir(); if (d.g != Geste::Prete) d.t = trop; } }
    // Cartouche par cartouche, un clic arrête de charger.
    if (d.g == Geste::Recharge && w->uneParUne && d.clic > 0 && d.balles() > 0) d.g = Geste::Prete;
    w = &d.ici();
    const bool libre = d.g == Geste::Prete && !q.court && d.course <= 0;
    d.visee = std::clamp(d.visee + (d.vise && libre ? dt : -dt) / std::max(.01f, w->viser), 0.f, 1.f);
    d.attend = std::max(d.attend - dt, -dt); const float avant = d.serie;
    while (d.g == Geste::Prete && !q.court && d.course <= 0 && d.attend <= 1e-6f && (d.clic > 0 || (w->automatique && d.appuie))) {
        if (d.balles() <= 0) { d.clic = 0; d.recharger(); break; }
        --d.balles(); ++n; ++d.tires; d.clic = 0; d.attend += 1 / w->cadence; d.serie += 1;
        const float tient = (q.tenue == Tenue::Couche ? .55f : q.tenue == Tenue::Accroupi ? .8f : 1.f) * (1 - .25f * d.visee);
        d.but[0] += w->monte * tient * d.x.entre(.85f, 1.15f); d.but[1] += w->cote * tient * d.x.entre(-1, 1);
    }
    d.clic = std::max(0.f, d.clic - dt);
    if (d.serie == avant) d.serie = std::max(0.f, d.serie - dt * 5);
    for (int k = 0; k < 2; ++k) { d.recul[k] += (d.but[k] - d.recul[k]) * (1 - std::exp(-POUSSE * dt)); d.but[k] *= std::exp(-w->revient * dt); }
    const float pose = q.tenue == Tenue::Couche ? .5f : q.tenue == Tenue::Accroupi ? .72f : 1;
    d.ecart = w->gerbe + (1 - d.visee) * w->hanche * pose + (1 - .7f * d.visee) * (w->marche * std::min(1.5f, q.allure / 4.2f) + (q.enLAir ? w->enLAir : 0)) + w->chauffe * std::max(0.f, d.serie - 1) * pose * (1 - .4f * d.visee);
    if (d.balles() == 0 && d.g == Geste::Prete && d.attend <= 0 && !n) d.recharger();  // vide : il recharge de lui-même
    return n;
}
void Arsenal::coup(V3 vers, std::vector<Trait>& l) {
    auto& d = *d_; const Arme& w = d.ici(); const V3 c = unite(droite(unite(plat(vers)))), h{c[1] * vers[2] - c[2] * vers[1], c[2] * vers[0] - c[0] * vers[2], c[0] * vers[1] - c[1] * vers[0]};
    auto dans = [&](V3 v, float r) { const float a = d.x.entre(0, 2 * float(M_PI)); r *= 1e-3f; return unite(v + c * (r * std::cos(a)) + h * (r * std::sin(a))); };
    const V3 axe = dans(vers, (w.plombs > 1 ? d.ecart - w.gerbe : d.ecart) * std::sqrt(d.x.un()) * d.x.entre(.4f, 1));
    for (int k = 0; k < w.plombs; ++k) l.push_back({w.plombs > 1 ? dans(axe, w.gerbe * std::sqrt(d.x.un())) : axe, &d.p[size_t(d.en)]});
}
int Arsenal::rang() const { return d_->en; }
const Arme& Arsenal::arme() const { return d_->ici(); }
const std::vector<Arme>& Arsenal::armes() const { return d_->a; }
int Arsenal::balles() const { return d_->balles(); }
int Arsenal::reserve() const { return d_->reserve(); }
int Arsenal::balles(int k) const { return d_->b[size_t(k)]; }
int Arsenal::reserve(int k) const { return d_->r[size_t(k)]; }
void Arsenal::rendre(int k, int n) { d_->r[size_t(k)] += n; }
bool Arsenal::vide() const { for (size_t k = 0; k < d_->a.size(); ++k) if (d_->b[k] || d_->r[k]) return false; return true; }
Arsenal::Geste Arsenal::geste() const { return d_->g == Geste::Prete && d_->attend > 0 ? Geste::Attend : d_->g; }
float Arsenal::part() const { const auto g = geste(); return g == Geste::Prete ? 1 : g == Geste::Attend ? std::clamp(1 - d_->attend * d_->ici().cadence, 0.f, 1.f) : std::clamp(d_->t / d_->duree, 0.f, 1.f); }
float Arsenal::visee() const { return d_->visee; }
float Arsenal::ecart() const { return d_->ecart; }
float Arsenal::reculH() const { return d_->recul[0]; }
float Arsenal::reculC() const { return d_->recul[1]; }
int Arsenal::coups() const { return d_->tires; }

bool lireJoueur(const std::string& texte, std::vector<Arme>& armes, Allures& corps) {
    sm::Json j; if (!sm::Json::lire(texte, j)) return false; std::vector<Arme> l; Allures a;
    // Une faute de frappe dans le fichier se voit tout de suite.
    auto nombre = [](std::initializer_list<std::pair<const char*, float*>> noms, const std::string& k, const sm::Json& v) { for (auto& [n, x] : noms) if (k == n && v.genre == sm::Json::Nombre) { *x = float(v.n); return true; } return false; };
    for (auto& [k, v] : j["corps"].o) if (!nombre({{"marche", &a.marche}, {"course", &a.course}, {"accroupi", &a.accroupi}, {"couche", &a.couche}, {"vise", &a.vise}, {"recule", &a.recule}, {"saut", &a.saut}, {"elan", &a.elan}, {"freine", &a.freine}, {"enLAir", &a.enLAir}, {"glissade", &a.glissade}, {"tient", &a.tient}, {"grimpe", &a.grimpe}}, k, v)) return false;
    for (auto& o : j["armes"].l) {
        Arme w; float plombs = 1, chargeur = 1, reserve = 0;
        for (auto& [k, v] : o.o) {
            if (k == "objet") w.objet = v.t; else if (k == "nom") w.nom = v.t; else if (k == "balle") w.balle = v.t; else if (k == "automatique") w.automatique = v.b; else if (k == "uneParUne") w.uneParUne = v.b;
            else if (!nombre({{"plombs", &plombs}, {"cadence", &w.cadence}, {"chargeur", &chargeur}, {"reserve", &reserve}, {"recharge", &w.recharge}, {"rechargeVide", &w.rechargeVide}, {"sortie", &w.sortie}, {"range", &w.range}, {"viser", &w.viser}, {"grossit", &w.grossit}, {"gerbe", &w.gerbe}, {"hanche", &w.hanche}, {"marche", &w.marche}, {"enLAir", &w.enLAir}, {"chauffe", &w.chauffe}, {"monte", &w.monte}, {"cote", &w.cote}, {"revient", &w.revient}, {"poids", &w.poids}, {"charge", &w.charge}}, k, v)) return false;
        }
        w.plombs = int(plombs); w.chargeur = int(chargeur); w.reserve = int(reserve);
        bool su = w.balle == "roquette" || w.balle == "chevrotine"; for (auto& m : sm::munitions()) su |= m.nom == w.balle;
        if (!su || w.objet.empty() || w.cadence <= 0 || w.chargeur < 1 || w.plombs < 1) return false;
        l.push_back(std::move(w));
    }
    if (l.empty()) return false;
    armes = std::move(l); corps = a; return true;
}
}  // namespace ep
