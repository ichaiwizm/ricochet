#include "Conduite.hpp"
#include "Outils.hpp"
#include "Feu.hpp"
#include <cstdio>
#include <cstdlib>

namespace ep {
using namespace sm;
namespace {
constexpr float PAS_CONDUITE = 1 / 60.f;
constexpr float COTE = 3.4f;        // m : de combien il s'écarte pour doubler une épave
constexpr float DE_COTE = 1.6f;     // m/s² : ce qu'un chauffeur de camion accepte en virage
constexpr float LARGE = .95f;       // m : de sa tôle à l'homme qui s'abrite derrière
constexpr double COUPE = 2.5;       // s à l'arrêt avant de couper le moteur
constexpr float VITRES = 1.7f;      // m : le bas de ses vitres
constexpr float CREVE = 18;         // un pneu de camion percé d'une balle de fusil se vide en une dizaine de secondes au lieu de deux minutes
constexpr float LEGER = 120, LEGER_JEEP = 60;  // kg : en dessous, il le pousse ou l'écrase
constexpr float RECUL = 9;          // m : devant ce qu'il ne peut pas passer il s'arrête là, assez loin pour pouvoir encore braquer
constexpr float DEVERS = .2f, COTE_RAIDE = .35f;  // la pente en travers et en long où il accepte de quitter la route
constexpr double RENONCE = 6;       // s devant ce qui barre la route avant que ses hommes ne descendent
constexpr float ECARTS[] = {1, -1, 1.6f, -1.6f, 2.2f, -2.2f, 2.8f, -2.8f, 3.4f, -3.4f, 4, -4, 4.6f, -4.6f};  // m, du milieu de la route : du plus petit détour au plus grand
constexpr float BRULANT = 3000;     // W/m² : personne ne reste au volant (douleur en une dizaine de secondes)
V3 tourner(const Pose& p, V3 c) {
    const V3 u{p.q[0], p.q[1], p.q[2]}; auto vec = [](V3 a, V3 b) { return V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
    const V3 t = vec(u, c) * 2; return c + t * p.q[3] + vec(u, t);
}
}  // namespace

Engin::Engin(Simulation& s, int rang, const Lieu& l, const Engin* d) : s_(s), ex_(rang), lieu_(l), devant_(d) {
    auto& e = s.exemplaires()[size_t(rang)]; const Actif& a = *e.actif;
    float x0 = 0, x1 = 0, arriere = 0;
    for (size_t i = 0; i < a.morceaux.size(); ++i) {
        const auto& m = a.morceaux[i]; const auto& id = a.pieces[size_t(m.piece)].id;
        x0 = std::min(x0, m.centre[0]); x1 = std::max(x1, m.centre[0]);
        if (id == "commandes-direction") caisse_ = e.premierGrain + int(i);
        if (id == "commandes-volant") cabine_.push_back(e.premierGrain + int(i));
        if (m.piece == a.machine.pieces[size_t(Organe::Bloc)]) moteur_ = e.premierGrain + int(i);
        large_ = std::max(large_, std::fabs(m.centre[2]));
    }
    // Sa vraie forme, vue de côté : le capot est plus bas que la cabine et la bâche.
    profil_.assign(size_t((x1 - x0) * 2) + 1, .6f);
    for (auto& m : a.morceaux) { float u = 1e9f, w = -1e9f, h = 0; for (auto& c : m.coque) u = std::min(u, c[0]), w = std::max(w, c[0]), h = std::max(h, c[1]), large_ = std::max(large_, std::min(1.3f, std::fabs(c[2]))); for (int k = std::max(0, int((x1 - w) * 2)); k <= int((x1 - u) * 2) && k < int(profil_.size()); ++k) if (k >= 0) profil_[size_t(k)] = std::max(profil_[size_t(k)], h); }
    avant_ = x1; for (float h : profil_) plusHaut_ = std::max(plusHaut_, h);
    for (float& h : profil_) if (h < plusHaut_ - .2f) h = std::min(h, VITRES);  // on voit à travers la cabine, au-dessus des portières
    if (std::getenv("DETAIL")) { std::printf("  forme, de %.1f à %.1f m, demi-largeur %.2f :", x1, x0, large_); for (float h : profil_) std::printf(" %.1f", h); std::puts(""); }
    for (auto& k : a.liaisons) { if (k.braque > 0) braque_ = k.braque; if (k.genre == Genre::Roue) arriere = std::min(arriere, k.lieu[0]); }
    long_ = -x0; empattement_ = std::max(1.5f, -arriere); haut_ = long_ > 4 ? 1.6f : 1.05f; cumul_ = {0};
    const auto& r = l.route(); for (size_t i = 1; i < r.size(); ++i) cumul_.push_back(cumul_.back() + loin(r[i - 1], r[i]));
    s.creve = CREVE; s.demarrer(rang); s.roulerDUnBloc(rang); avancer(1);  // intact, il roule d'un bloc ; au premier coup il est vrai
}

V3 Engin::surRoute(float s, V3* sens) const {
    const auto& r = lieu_.route(); size_t i = 1; while (i + 1 < r.size() && cumul_[i] < s) ++i;
    const V3 d = unite(plat(r[i] - r[i - 1])); if (sens) *sens = d;
    return r[i - 1] + d * (s - cumul_[i - 1]);  // au-delà du bout, tout droit
}
Pose Engin::place(const Lieu& l, float s) {
    const auto& r = l.route(); size_t i = 1; float c = loin(r[0], r[1]);
    while (i + 1 < r.size() && c < s) { ++i; c += loin(r[i - 1], r[i]); }
    const V3 d = unite(plat(r[i] - r[i - 1])); const float a = std::atan2(-d[2], d[0]);
    return {r[i] - d * (c - s), {0, std::sin(a / 2), 0, std::cos(a / 2)}};
}

void Engin::conducteur(bool vivant) {
    if (conducteur_ && !vivant) s_.perdreConducteur(ex_, vite_ > 3 && int(avancee_) % 3 == 0);  // une fois sur trois son poids reste sur l'accélérateur
    conducteur_ = vivant;
}

// À côté d'une épave : le sol y est plat, et rien n'y est arrêté.
bool Engin::libre(float s, float cote) const {
    for (float x = 0; x < 26; x += 2) { V3 d; const V3 c = surRoute(s + x, &d); for (float k : {-1.f, 0.f, 1.f}) { const V3 p = c + droite(d) * (cote + k * (large_ + .3f)); if (std::fabs(lieu_.hauteur(p[0], p[2])) > .12f) return false;
        for (auto& a : lieu_.abris()) if (!a.vehicule && loin(plat(a.p + a.dos * .8f), plat(p)) < 1.f) return false; } }
    return true;
}

const Engin* Engin::vif(int ex) const { for (auto* v = devant_; v; v = v->devant_) if (v->ex_ == ex) return v->peutRouler() || v->roule() ? v : nullptr; return nullptr; }

// Ce qui l'arrêterait entre x0 et x1 m devant lui, s'il passait de `de` à `vers` m du milieu de la route. `choix` : il cherche par où passer, avec de la marge, et regarde aussi la pente et les pierres du lieu.
Engin::Gene Engin::gene(float de, float vers, float x0, float x1, bool choix) const {
    constexpr float PAS = 3, R = .65f; Gene r; const float demi = large_ + (choix ? .3f : .1f), bord = std::max(.3f, demi - R), etale = std::max(.1f, 3.2f * std::fabs(vers - de)), leger = long_ > 4 ? LEGER : LEGER_JEEP;
    auto lieu = [&](float x) { const float u = std::clamp((x - avant_) / etale, 0.f, 1.f); V3 d; V3 p = surRoute(avancee_ + x, &d); p = p + droite(d) * (de + (vers - de) * u * u * (3 - 2 * u)); p[1] = lieu_.hauteur(p[0], p[2]); return p; };
    struct Vu { int ex; float masse, x; V3 p; int rang; }; std::vector<Vu> vus; std::vector<Simulation::Contact> l; const auto& G = s_.grains(); const auto& E = s_.exemplaires();
    V3 a = lieu(x0); int rang = 0;
    for (float x = x0; x < x1; x += PAS, ++rang) {
        const V3 b = lieu(x + PAS), d = unite(plat(b - a)), g = droite(d);
        if (choix) {
            V3 q = a; for (float f : {.5f, 1.f}) {
                V3 c = lieu(x + PAS * f); float h[2]; bool passe = lieu_.dedans(c) || !lieu_.dedans(surRoute(avancee_ + x));
                for (int k = 0; k < 2 && passe; ++k) { V3 p = c + g * ((k ? 1.f : -1.f) * bord); p[1] = h[k] = lieu_.hauteur(p[0], p[2]); passe = lieu_.place(p, plusHaut_, R); }
                if (!passe || std::fabs(h[1] - h[0]) > DEVERS * 2 * bord || std::fabs(c[1] - .5f * (h[0] + h[1])) > .2f || std::fabs(c[1] - q[1]) > COTE_RAIDE * .5f * PAS) { r.ou = x; return r; }
                q = c;
            }
        }
        std::erase_if(vus, [&](auto& v) { return v.rang < rang - 1; });
        for (int k = 0; k < (plusHaut_ > 1.9f ? 4 : 2); ++k) {
            const bool haut = k > 1; const V3 o = g * ((k & 1 ? 1.f : -1.f) * bord) + V3{0, haut ? plusHaut_ - R : R + .07f, 0};
            s_.contacts(a + o, b + o, R, 4, l);
            for (auto& c : l) {
                if (c.exemplaire < 0 || c.exemplaire == ex_ || c.fond < (haut ? .15f : .04f) || G[size_t(E[size_t(c.exemplaire)].premierGrain)].segment()) continue;  // les hommes : ceux d'avant les voient déjà
                if (devant_ && c.exemplaire == devant_->ex_ && vif(c.exemplaire)) continue;  // il tient déjà sa distance
                if (std::any_of(vus.begin(), vus.end(), [&](auto& v) { return v.ex == c.exemplaire && v.masse == c.masse && loin(v.p, c.p) < .25f; })) continue;
                const float ou = std::clamp(x + dot(c.p - a, d), x0, x + PAS); vus.push_back({c.exemplaire, c.masse, ou, c.p, rang});
                // Ce que pèse tout ce qui est là, dont chaque objet ne compte jamais plus que son poids.
                float total = 0; for (size_t i = 0; i < vus.size(); ++i) {
                    const int ex = vus[i].ex; bool deja = false; for (size_t j = 0; j < i; ++j) deja |= vus[j].ex == ex; if (deja) continue;
                    float m = 0, seul = 0, tout = 0; for (auto& v : vus) if (v.ex == ex) m += v.masse, seul = std::max(seul, v.masse);
                    if (E[size_t(ex)].actif->machine.presente && s_.dUnBloc(ex)) m = 1e9f;
                    else if (m > leger && seul <= leger) { for (size_t i = size_t(E[size_t(ex)].premierGrain); i < G.size(); ++i) if (G[i].exemplaire == ex) tout += G[i].masse; m = std::min(m, std::max(tout, seul)); }
                    total += m;
                }
                if (total > leger) { r.ou = 1e9f; for (auto& v : vus) r.ou = std::min(r.ou, v.x); r.qui = c.exemplaire; r.allure = std::max(0.f, dot(c.v, d)); }
                else if (total > 30 && r.leger > 1e8f) r.leger = ou;
            }
        }
        if (r.ou < 1e8f) return r;
        a = b;
    }
    return r;
}

// Quatre fois par seconde il regarde la route devant lui ; si elle est barrée il cherche par où passer, un essai par pas.
void Engin::regarder(double dt) {
    const float ici = decale_ + ecart_, nez = avant_ + .2f;
    regarde_ = (veille_ -= dt) <= 0;
    if (regarde_) {
        veille_ = .25;
        const float v = std::max(0.f, vite_), portee = nez + std::clamp(RECUL + 4 + v * v / 4, 14.f, 52.f);
        const Gene g = gene(ici, cote_, nez, portee, false);
        barre_ = g.ou < 1e8f ? avancee_ + g.ou : 1e9f; leger_ = g.leger < 1e8f ? avancee_ + g.leger : -1e9f; qui_ = g.qui; allure_ = g.allure;
        // Passé, de l'avant à l'arrière, il revient au milieu.
        if (cote_ != 0 && avancee_ > objet_ && gene(0, 0, -long_ - 1, avant_ + 14, false).ou > 1e8f) cote_ = 0;
        if (barre_ > 1e8f) essaye_ = 0; else if (essaye_ >= int(std::size(ECARTS))) essaye_ = 0;
    }
    if (barre_ > 1e8f || allure_ > .5f || vif(qui_) || essaye_ >= int(std::size(ECARTS)) || (cote_ != 0 && vite_ > 1)) return;
    if (devant_ && qui_ == devant_->ex_ && attend_ < 2) return;  // une épave de son convoi : il lui laisse le temps de repartir, et essaie d'abord le grand écart
    const float vers = ECARTS[essaye_++];
    if (gene(ici, vers, nez, barre_ - avancee_ + long_ + 8, true).ou > 1e8f) { cote_ = vers; objet_ = barre_; barre_ = 1e9f; bute_ = 0; }
}

bool Engin::perdu() const {
    for (Organe o : {Organe::Reservoir, Organe::Radiateur, Organe::Allumage, Organe::Carburateur, Organe::Boite, Organe::Transmission}) if (m_.sante[size_t(o)] <= 0) return true;
    return m_.sante[size_t(Organe::Bloc)] < .3f || m_.essence <= 0 || montes() < roues_;
}
int Engin::montes() const { int n = 0; for (auto& q : s_.pneus()) n += q.exemplaire == ex_ && q.monte; return n; }
void Engin::renoncer() { panne_ = eteint_ = renonce_ = true; roues_ = montes(); s_.arreter(ex_); }

void Engin::partir() { if (parti_) return; parti_ = true; conducteur_ = false; brule_ = true; vite_ = voulu_ = 0; avancee_ = -1; p_ = {1e5f, 0, 1e5f}; s_.effacer(s_.exemplaires()[size_t(ex_)].premierGrain, Part::Objet); }
void Engin::abris(std::vector<Abri>& l) const {
    if (parti_ || std::fabs(vite_) > .4f) return;
    // Derrière le moteur et les roues, des deux côtés ; au bout, seulement s'il est assez large pour cacher un homme.
    const V3 g = droite(d_);
    for (float cote : {-1.f, 1.f}) for (float x : {.2f, -empattement_, -(long_ - .5f)}) l.push_back({p_ + d_ * x + g * (cote * (large_ + LARGE)), g * -cote, haut_, true});
    l.push_back({p_ - d_ * (long_ + LARGE), d_, haut_, true}); l.push_back({p_ + d_ * (avant_ + LARGE), d_ * -1.f, haut_, true});
}

bool Engin::cache(V3 a, V3 b) const {
    if (parti_) return false;
    if (const float h = lieu_.hauteur(p_[0], p_[2]); h > .3f) a[1] -= h, b[1] -= h;  // posé sur une pente
    if (long_ > 4) {
        if (!coupe({p_ + d_ * ((avant_ - long_) / 2), d_, (avant_ + long_) / 2, large_, plusHaut_, .35f}, a, b)) return false;
        for (size_t k = 0; k < profil_.size(); ++k) if (coupe({p_ + d_ * (avant_ - .25f - .5f * float(k)), d_, .25f, large_, profil_[k] - .05f, .35f}, a, b)) return true;
        return false;
    }
    return coupe({p_ + d_ * ((1 - long_) / 2), d_, (1 + long_) / 2, large_, haut_ - .15f, .35f}, a, b);
}

// Un pneu mou freine et braque de son côté, surtout devant ; s'il se vide d'un coup à pleine vitesse, la secousse déporte l'engin avant que l'homme ne réagisse.
void Engin::pneus(float dt) {
    secousse_ *= std::exp(-dt / .45f); surpris_ = std::max(0.f, surpris_ - dt);
    if (s_.dUnBloc(ex_)) return;  // intact, ou figé à l'arrêt tel qu'il est
    tire_ = 0; morts_ = 0; int devant = 0, roues = 0; size_t k = 0; const float vite = std::clamp((vite_ - 5) / 8, 0.f, 1.f);
    for (auto& q : s_.pneus()) if (q.exemplaire == ex_ && q.monte) {
        const bool avant = q.centre[0] > -.4f * empattement_; const float cote = q.centre[2] > 0 ? 1.f : -1.f;
        if (k >= mous_.size()) mous_.push_back(0);
        const float perd = q.mou - mous_[k]; mous_[k++] = q.mou; ++roues;
        if (perd > .7f * dt && vite > 0) { if (std::fabs(secousse_) < .02f) surpris_ = .35f; secousse_ += cote * perd * vite * (avant ? .32f : .13f); }
        tire_ += cote * q.mou * (avant ? .09f : .03f) * std::clamp(vite_ / 5, 0.f, 1.f);
        if (q.mou > .7f) ++morts_, devant += avant;
    }
    secousse_ = std::clamp(secousse_, -.35f, .35f);
    aPlat_ = roues > 0 && (devant >= 2 || morts_ >= 3);
}

void Engin::avancer(double dt) {
    if (parti_) return;
    if ((reste_ += dt) < PAS_CONDUITE - 1e-6) return;
    dt = reste_; reste_ = 0;
    if (s_.vue() < s_.tete()) s_.allerA(s_.tete());
    s_.machine(ex_, m_);
    const Pose q = s_.pose(caisse_); p_ = plat(q.p); d_ = unite(plat(tourner(q, {1, 0, 0}))); vite_ = m_.vitesse;
    // Où il en est sur la route : le point le plus proche, cherché autour du dernier.
    { float mieux = 1e9f, ou = avancee_; const bool debut = m_.regime <= 0 && avancee_ == 0; const float fin = cumul_.back() + 60;
      for (float s = debut ? 0 : std::max(0.f, avancee_ - 4); s < (debut ? fin : avancee_ + 6); s += .25f) if (const float d = loin(surRoute(s), p_); d < mieux) { mieux = d; ou = s; }
      avancee_ = ou; V3 d; const V3 c = surRoute(ou, &d); ecart_ = dot(p_ - c, droite(d)) - decale_; }
    // Personne n'embraye : contre le talus, un véhicule sans conducteur cale.
    if (!conducteur_) {
        if (!talus_ && lieu_.hauteur(p_[0] + d_[0] * .8f, p_[2] + d_[2] * .8f) > .35f) talus_ = true, s_.arreter(ex_);
        if (talus_ || serre_) s_.conduire(ex_, {0, talus_ ? .9f : .45f, 0, 1});
        return;
    }

    // Le feu chasse qui conduit.
    if (s_.feu().puissance() > 2e4f) { float f = 0; for (int g : cabine_) f = std::max(f, s_.feu().flux(s_.positionTete(g))); if (moteur_ >= 0) f = std::max(f, .3f * s_.feu().flux(s_.positionTete(moteur_))); chaud_ = f > BRULANT ? chaud_ + dt : std::max(0., chaud_ - dt); if (chaud_ > 2) brule_ = true; }
    if (renonce_) { pneus(float(dt)); if (aPlat_ || perdu()) renonce_ = false; }  // barré, puis touché : il est vraiment perdu
    if (brule_ || panne_) { s_.conduire(ex_, {0, 1, 0, 1}); return; }
    pneus(float(dt));
    // Trop de pneus morts : une fois arrêté il coupe tout, et ses hommes descendent.
    if (aPlat_ && std::fabs(vite_) < .4f) { panne_ = true; if (!eteint_) { eteint_ = true; s_.arreter(ex_); } s_.conduire(ex_, {0, 1, 0, 1}); return; }
    // Arrêté pour de bon, il coupe le contact ; il le remet pour repartir.
    if (voulu_ < .2f) { pose_ = std::fabs(vite_) < .05f ? pose_ + dt : 0; if (!eteint_ && pose_ > COUPE) { eteint_ = true; s_.arreter(ex_); } }
    else if (eteint_) { eteint_ = false; pose_ = essai_ = 0; s_.demarrer(ex_); }
    if (eteint_) { s_.conduire(ex_, {0, .5f, 0, 1}); return; }
    // Le moteur s'est tu : il tire sur le démarreur, trois fois, puis renonce.
    if (!m_.tourne) { if ((essai_ += dt) > 2.6) { essai_ = 0; if (++essais_ > 3) panne_ = true; else s_.demarrer(ex_); } } else { essai_ = 0; if (vite_ > 3) essais_ = 0; }

    if (voulu_ < .2f) barre_ = 1e9f, leger_ = -1e9f, bute_ = 0, regarde_ = false; else regarder(dt);
    const float permis = aPlat_ ? 0 : morts_ == 0 ? 1e9f : (morts_ == 1 ? 7.5f : 4.5f) * (fuit_ ? 1.25f : 1.f); const bool boite = voulu_ > permis;
    float v = std::min(voulu_, permis);
    // Sa distance, et l'épave qui lui barre la route.
    const bool degagee = devant_ && !devant_->peutRouler() && std::fabs(devant_->decale_ + devant_->ecart_ - decale_) > devant_->large_ + large_ + .6f;  // sorti de la route tout seul
    if (devant_ && !degagee && devant_->avancee() > avancee_) {
        const float libreDevant = devant_->avancee() - devant_->longueur() - avancee_ - 1.2f;
        const bool epave = !devant_->peutRouler() && !devant_->roule();
        attend_ = epave && libreDevant < 30 && voulu_ > 0 ? attend_ + dt : 0;
        if (attend_ > 1.5 && cote_ == 0 && regarde_) { const float bord = devant_->ecart() + devant_->decale_; for (float c : {bord > 0 ? -1.f : 1.f, bord > 0 ? 1.f : -1.f}) if (const float vers = c * COTE + (c * bord > 0 ? bord : 0); libre(avancee_, vers) && gene(decale_ + ecart_, vers, avant_ + .2f, 26, false).ou > 1e8f) { cote_ = vers; objet_ = devant_->avancee(); barre_ = 1e9f; break; } }
        const bool passe = cote_ != 0 && std::fabs(decale_ + ecart_ - cote_) < 1.2f;
        if (!passe) v = std::min(v, std::max(cote_ != 0 && libreDevant > 1.5f ? 1.6f : 0.f, (libreDevant - (fuit_ ? 5 : 9)) / 1.7f));
        else v = std::min(v, 5.f);
    }
    // Ce qui est posé, tombé ou renversé sur la route : il ralentit d'aussi loin qu'il le voit, passe au pas à côté, ou s'arrête.
    if (cote_ != 0) v = std::min(v, std::max(std::fabs(decale_ + ecart_ - cote_) < .5f ? 5.f : 3.f, std::sqrt(4.4f * std::max(0.f, objet_ - avancee_ - avant_ - 8))));
    if (leger_ > avancee_ && leger_ - avancee_ - avant_ < 12) v = std::min(v, 5.f);
    if (barre_ < 1e8f) {
        v = std::min(v, allure_ + std::sqrt(4.4f * std::max(0.f, barre_ - avancee_ - avant_ - (cote_ != 0 ? 2 : RECUL))));
        bute_ = v < 1 && std::fabs(vite_) < .4f && allure_ < .3f && !vif(qui_) ? bute_ + dt : 0;
        if (bute_ > RENONCE) { renoncer(); s_.conduire(ex_, {0, 1, 0, 1}); return; }  // rien à faire : il coupe tout, et ses hommes descendent
    } else bute_ = 0;
    decale_ += std::clamp(cote_ - decale_, -float(dt) * 1.8f, float(dt) * 1.8f);

    // Il vise un point de la route devant lui, d'autant plus loin qu'il va vite, et ralentit pour le virage qui vient.
    const float regard = 5 + .8f * std::max(0.f, vite_); const V3 arriere = p_ - d_ * empattement_;
    V3 d; V3 but = surRoute(avancee_ + regard, &d); but = but + droite(d) * decale_;
    const V3 a = unite(plat(but - arriere)); const float cote = dot(a, droite(d_)), face = dot(a, d_);
    const float courbe = 2 * (face > 0 ? cote : std::copysign(1.f, cote)) / loin(but, arriere), volant = std::clamp(std::atan(courbe * empattement_) / braque_, -1.f, 1.f);
    V3 d0, d1; surRoute(avancee_ + 4, &d0); surRoute(avancee_ + 4 + 1.6f * regard, &d1);
    const float vire = std::max(std::fabs(courbe), std::acos(std::clamp(dot(d0, d1), -1.f, 1.f)) / (1.6f * regard));
    if (vire > 1e-3f) v = std::min(v, std::max(2.f, std::sqrt(DE_COTE * (fuit_ ? 1.6f : 1.f) / vire)));

    if (surpris_ <= 0) volant_ = volant;
    const float tenu = std::clamp(volant_ + tire_ + secousse_, -1.f, 1.f);
    Commande c; c.volant = std::fabs(tenu) < .004f ? 0 : tenu;
    const float manque = v - vite_;
    if (v < .2f) c.frein = std::fabs(vite_) > 4 ? .75f : .5f;
    else if (manque < -.8f) c.frein = std::clamp(-.14f * manque, .05f, boite ? .35f : .8f);  // sur un pneu mort, il ne freine pas à fond
    else c.gaz = std::clamp(.22f + .3f * manque, 0.f, 1.f);
    s_.conduire(ex_, c);
    // Il a beau accélérer, il ne bouge plus.
    bloque_ = v > 1 && c.gaz > .5f && std::fabs(vite_) < .35f && m_.tourne ? bloque_ + dt : 0;
    if (bloque_ > RENONCE) { renoncer(); }
}
}  // namespace ep
