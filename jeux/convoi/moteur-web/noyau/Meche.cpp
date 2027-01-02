#include "Meche.hpp"
#include "Feu.hpp"

#include <algorithm>
#include <cmath>

namespace sm {
namespace {
constexpr float G0 = 9.81f;
V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float norme(V3 a) { return std::sqrt(dot(a, a)); }
V3 unite(V3 a) { float n = norme(a); return n > 1e-9f ? a * (1 / n) : V3{0, 1, 0}; }
V3 croix(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 tourner(const std::array<float, 4>& q, V3 v) { V3 u{q[0], q[1], q[2]}, t = croix(u, v) * 2; return v + t * q[3] + croix(u, t); }
V3 placer(const Pose& p, V3 v) { return tourner(p.q, v) + p.p; }
float borne(float x, float a, float b) { return std::min(b, std::max(a, x)); }
float loinDe(V3 p, V3 a, V3 b) { V3 d = b - a; float k = borne(dot(p - a, d) / std::max(dot(d, d), 1e-12f), 0, 1); return norme(p - a - d * k); }

// Le coton : perméabilité et montée la plus haute du pétrole, estimées ; la mèche nourrit alors sa plus grande flamme jusqu'au fond de la cuve, comme une vraie.
constexpr float PERMEABLE = 3e-11f, MONTEE = .20f;
constexpr float GORGEE = 1.5e-4f;         // kg que garde le bout de la mèche : une demi-minute de flamme quand la cuve est vide (estimation)
constexpr float PAR_WATT = .22e-3f;       // m de flamme par watt : 31 mm pour 140 W (estimation, flamme plate d'une mèche de 12 mm)
constexpr float LUMENS = .15f;            // lumens par watt : 37 lumens pour 25 ml de pétrole à l'heure (Mills, « The Specter of Fuel-Based Lighting », Science 2005)
constexpr float FILE = .025f, TIRAGE = 2.2f;  // m : au-delà la flamme file ; 25 mm est le point de fumée du pétrole lampant (ASTM D1322) ; ce que le verre y ajoute par son tirage est estimé
constexpr float SOUFFLEE = 2.2f;          // m/s d'air qui éteignent une flamme nue de 150 W (estimation, comme on souffle une bougie)
constexpr float MOUILLEE = 5e-6f;         // kg d'eau sur le bout de la mèche qui l'étouffent (estimation)
constexpr float BAS = -.0015f, HAUTE = .007f;  // course de la mèche hors du bec, m
constexpr float PIGNON = .0055f;          // m, rayon des étoiles qui entraînent la mèche
}  // namespace

void Meches::ajouter(int ex, int premier, const Actif& a, const Foyer& f, float e, const Solide& monde) {
    if (f.piece < 0 || a.pieces[f.piece].morceaux.empty()) return;
    M m{}; m.ex = ex; m.premier = premier; m.ech = e; m.f = f; m.sortie = f.sortie;
    float pres = 1e9f, bas = 1e9f;
    for (int k : a.pieces[f.piece].morceaux) {
        auto c = a.morceaux[k].centre; float d = norme(c - f.point); m.meche.push_back(premier + k); if (d < pres) { pres = d; m.grain = premier + k; }
        float h = dot(c, f.direction); if (h < bas) { bas = h; m.pied = k; }
    }
    m.pied += premier; m.f.pied = a.morceaux[m.pied - premier].centre;
    if (f.abri >= 0) for (int k : a.pieces[f.abri].morceaux) m.abri.push_back(premier + k);
    auto milieu = [&](int p) { V3 c{}; float s = 0; for (int k : a.pieces[p].morceaux) { c = c + a.morceaux[k].centre * a.morceaux[k].masse; s += a.morceaux[k].masse; } return c * (1 / std::max(s, 1e-9f)); };
    if (!f.tournent.empty()) {  // la première pièce est celle qu'on prend, la dernière l'axe
        m.centre = milieu(f.tournent[0]); V3 b = milieu(f.tournent.back()); m.axe = unite(m.centre - b);
        for (int p : f.tournent) for (int k : a.pieces[p].morceaux) m.tournent.push_back(premier + k);
        m.cote = unite(m.axe - f.direction * dot(m.axe, f.direction));
    } else m.cote = unite(croix(f.direction, std::fabs(f.direction[0]) < .9f ? V3{1, 0, 0} : V3{0, 0, 1}));
    V3 c, v; int co; if (monde.grain(m.grain, m.pose, c, v, co)) m.p = pointe(m);
    m.bu = GORGEE; if (f.allume) { m.feu = true; m.vie = 1; }
    l_.push_back(std::move(m)); prendre(0);
}
V3 Meches::pointe(const M& m) const { return placer(m.pose, (m.f.point + m.f.direction * (m.sortie - m.f.sortie)) * m.ech); }

void Meches::avancer(float dt, const Autour& z) {
    if (l_.empty()) return;
    ++pas_; const Liquide& L = liquide("petrole");
    for (auto& m : l_) {
        V3 ce, vi, rien; int co, cq; Pose ps;
        if (!z.monde->grain(m.grain, m.pose, ce, vi, co)) { m.feu = false; m.haut = m.watts = 0; m.vu = false; continue; }
        m.p = pointe(m); V3 repere = placer(m.pose, m.f.point * m.ech), v = m.vu ? (repere - m.avant) * (1 / dt) : V3{};
        if (float n = norme(v); n > 40) v = v * (40 / n);
        V3 dv = m.vu ? v - m.vit : V3{}; m.avant = repere; m.vit = v; m.vu = true;

        // Le verre : ce qu'il en reste autour d'elle. Une fêlure n'y change rien, la moitié partie l'air entre comme dehors.
        int la = 0; for (int g : m.abri) la += z.monde->grain(g, ps, ce, rien, cq) && cq == co;
        float o = m.ouvert = m.abri.empty() ? 1 : borne((1 - la / float(m.abri.size()) - .03f) / .5f, 0, 1);
        // L'air dedans avance avec la lampe et continue quand elle s'arrête ; ouvert, c'est le vent.
        m.air = m.air - dv * (1 - o); V3 cible = (z.vent(m.p) - v) * (.03f + .97f * o);
        m.air = m.air + (cible - m.air) * std::min(1.f, (2 + 40 * o + norme(m.air) / (.1f * m.ech)) * dt);
        V3 onde; if (z.onde(m.p, dt, onde)) m.air = m.air + onde * (.15f + .85f * o);
        m.acc = m.acc + (dv * (1 / dt) * (1 - o) - m.acc) * std::min(1.f, dt / .05f);  // dans le verre, l'air chaud monte à l'opposé de ce que la lampe subit
        V3 pese = V3{0, z.g, 0} + m.acc; float poids = norme(pese), w = norme(m.air);
        V3 vers = unite((poids > .05f ? unite(pese) : tourner(m.pose.q, m.f.direction)) * (.1f + .9f * std::sqrt(poids / G0)) + m.air);
        m.vers = unite(m.vers + (vers - m.vers) * std::min(1.f, dt / .04f));

        // Ce qu'elle boit : loi de Darcy, d'autant moins que le liquide est bas.
        float niveau, e2 = m.ech * m.ech, coupe = m.f.largeur * m.f.epaisseur * e2;
        if (m.bu < GORGEE * e2 && z.niveau(m.ex, niveau) && z.monde->grain(m.pied, ps, ce, rien, cq) && cq == co && placer(m.pose, m.f.pied * m.ech)[1] < niveau + .002f) {
            float h = std::max(.01f, m.p[1] - niveau), q = L.densite * z.g * PERMEABLE / L.viscosite * std::max(0.f, MONTEE / h - 1) * coupe;  // la viscosité est déjà divisée par la densité
            q = std::min(q * dt, GORGEE * e2 - m.bu); m.bu += q; z.boire(m.ex, q);
        }
        if (m.eau > 0) m.eau = std::max(0.f, m.eau - (m.eau / 90 + m.watts * .02f / 2.26e6f + 1e-9f) * dt);  // elle s'égoutte et sèche

        // Prendre.
        const float nu = std::max(0.f, m.sortie + .001f), aire = (2 * (m.f.largeur + m.f.epaisseur) * std::max(0.f, m.sortie) + m.f.largeur * m.f.epaisseur * borne(nu / .001f, 0, 1)) * e2;
        if (!m.feu) {
            m.haut = std::max(0.f, m.haut - dt * .5f); m.watts = 0; m.fume = 0;
            bool prend = aire > 0 && m.bu > .1f * GORGEE * e2 && m.eau < MOUILLEE && w < SOUFFLEE * .8f && (m.chaleur > 0 || (pas_ + m.ex) % 6 == 0) && z.flux(m.p) > 2.5e4f;
            m.chaleur = prend ? m.chaleur + dt : std::max(0.f, m.chaleur - dt * ((pas_ + m.ex) % 6 == 0 ? 6 : 0));
            if (m.chaleur > .25f) { m.feu = true; m.vie = .2f; m.chaleur = 0; }  // un quart de seconde pour chauffer le coton mouillé (estimation)
            continue;
        }
        // Tenir. Elle brûle comme la surface d'une flaque de la même taille que ce qui sort du bec.
        m.limite = SOUFFLEE * std::sqrt(borne(m.watts, 20, 400) / 150); float q = w / m.limite;
        m.vie += q > 1 ? -(q - .7f) * dt / .12f : (1 - m.vie) * std::min(1.f, dt / .3f);
        float debit = L.regression * aire * borne(m.bu / (.15f * GORGEE * e2), 0, 1) * borne(m.vie, 0, 1); m.bu -= std::min(m.bu, debit * dt);
        float cible_w = debit * L.combustion * (1 - .35f * std::min(1.f, q * q)); m.watts += (cible_w - m.watts) * std::min(1.f, dt / .12f);
        if (m.vie <= .02f || m.eau > MOUILLEE || aire <= 0 || m.bu < 1e-7f) { m.feu = false; continue; }
        // Une flamme plate respire à peine ; dans l'air qui bouge elle bat.
        float a = float(std::fmod(z.t, 1000.)) + m.ex * 3.7f, bat = .5f * std::sin(61 * a) + .3f * std::sin(37.3f * a + 1) + .2f * std::sin(97.1f * a + 2);
        float h = PAR_WATT * m.watts / m.ech * borne(poids / 4, .4f, 1) * (1 + bat * (.02f + .45f * std::min(1.f, q)));  // sans pesanteur elle se met en boule
        m.haut += (h - m.haut) * std::min(1.f, dt / .03f);
        float file = FILE * (1 + (TIRAGE - 1) * (1 - o)); m.fume = borne((PAR_WATT * m.watts / m.ech - file) / (.4f * file), 0, 1);
        m.suie += debit * dt * L.suie * m.fume; if (m.suie > 2e-7f) { z.fumer(m.p + m.vers * (m.haut * .8f) + V3{0, (1 - o) * .16f * m.ech, 0}, m.suie); m.suie = 0; }  // par la cheminée s'il y a un verre
        if (o > .5f && pas_ % 4 == 0) z.toucher(m.p, m.vers, m.haut);
    }
    if (pas_ % 2 == 0) prendre(z.t);
}
void Meches::prendre(double t) {
    Prise p{t, {}};
    for (auto& m : l_) { Flammeche f; f.exemplaire = m.ex; f.allumee = m.feu; f.pied = m.p; f.vers = m.vers; f.cote = tourner(m.pose.q, m.cote); f.haut = m.haut; f.large = m.f.largeur * m.ech; f.epais = m.f.epaisseur * m.ech; f.watts = m.watts; f.lumens = LUMENS * m.watts * (1 - .5f * m.fume); f.fume = m.fume; f.sortie = m.sortie; f.tour = m.tour; p.l.push_back(f); }
    if (!prises_.empty() && t <= prises_.back().t) prises_.pop_back();
    prises_.push_back(std::move(p));
    size_t k = 0; while (k + 1 < prises_.size() && prises_[k + 1].t < t - 21) ++k; if (k > 200) prises_.erase(prises_.begin(), prises_.begin() + k);
}
int Meches::molette(int g) const { for (auto& m : l_) for (int k : m.tournent) if (k == g) return m.grain; return -1; }
bool Meches::regler(int ex, float rad, double t) {
    for (auto& m : l_) if (m.ex == ex && !m.tournent.empty()) {
        float s = borne(m.sortie + PIGNON * rad, BAS, HAUTE); m.tour += (s - m.sortie) / PIGNON; m.sortie = s; m.remue = t + .3; m.p = pointe(m); prendre(t); return true;
    }
    return false;
}
void Meches::mouiller(V3 p, float kg, bool passe) {
    for (auto& m : l_) {
        float d = norme(p - m.p);
        if (passe) { if (d < .014f * m.ech) m.eau += kg * .3f; }
        else if (m.ouvert > .4f && d < .05f * m.ech) m.eau += kg * .05f;  // elle éclate sur le brûleur et rejaillit
    }
}
bool Meches::vivantes() const { for (auto& m : l_) if (m.feu || m.chaleur > 0 || m.haut > 0 || (!prises_.empty() && m.remue > prises_.back().t)) return true; return false; }
bool Meches::brule(V3 a, V3 b) const { for (auto& m : l_) if (m.feu) for (int i = 0; i < 3; ++i) if (loinDe(m.p + m.vers * (m.haut * (.2f + .3f * i)), a, b) < .008f * m.ech) return true; return false; }
float Meches::contact(V3 p) const { float c = 0; for (auto& m : l_) if (m.feu) { float d = loinDe(p, m.p, m.p + m.vers * (m.haut * 1.2f)), r = .5f * m.f.largeur * m.ech + .004f; c = std::max(c, borne(1.6f - d / r, 0, 1)); } return c; }
bool Meches::allumee(V3 p) const { for (auto& m : l_) if (m.feu && norme(p - m.p) < .03f) return true; return false; }
bool Meches::viser(V3 p, V3& q, int* grain) const {
    for (auto& m : l_) if (norme(p - (m.p + tourner(m.pose.q, m.f.direction) * (.02f * m.ech))) < .078f * m.ech) { q = m.p; if (grain) *grain = m.grain; return true; }
    return false;
}
void Meches::lire(double t, std::vector<Flammeche>& l) const {
    l.clear(); auto it = std::upper_bound(prises_.begin(), prises_.end(), t, [](double a, auto& b) { return a < b.t; }); if (it == prises_.begin()) return;
    auto& a = *(it - 1); l = a.l; if (it == prises_.end()) return;
    float k = borne(float((t - a.t) / std::max(it->t - a.t, 1e-6)), 0, 1); if (it->t - a.t > .1) return;  // endormie entre les deux
    for (size_t i = 0; i < l.size() && i < it->l.size(); ++i) { auto& x = l[i]; auto& y = it->l[i]; x.pied = x.pied + (y.pied - x.pied) * k; x.vers = unite(x.vers + (y.vers - x.vers) * k); for (auto [u, w] : {std::pair<float*, float>{&x.haut, y.haut}, {&x.watts, y.watts}, {&x.lumens, y.lumens}, {&x.fume, y.fume}, {&x.sortie, y.sortie}, {&x.tour, y.tour}}) *u += (w - *u) * k; }
}
bool Meches::bouge(int g, double t, V3& c, V3& axe, float& angle, V3& glisse) const {
    for (size_t i = 0; i < l_.size(); ++i) {
        auto& m = l_[i]; bool tourne = std::find(m.tournent.begin(), m.tournent.end(), g) != m.tournent.end(), monte = !tourne && std::find(m.meche.begin(), m.meche.end(), g) != m.meche.end(); if (!tourne && !monte) continue;
        static thread_local std::vector<Flammeche> l; lire(t, l); if (i >= l.size() || l[i].tour == 0) return false;
        c = m.centre * m.ech; axe = m.axe; angle = tourne ? l[i].tour : 0; glisse = monte ? m.f.direction * ((l[i].sortie - m.f.sortie) * m.ech) : V3{}; return true;
    }
    return false;
}

}  // namespace sm
