#include "Marcheur.hpp"
#include "Outils.hpp"

namespace ep {
namespace {
constexpr double PAS = 1 / 120.;       // s
constexpr float ARRETE = 5;            // kg : plus léger, un débris ne l'arrête ni ne le porte
constexpr float PIED = .15f;           // m
constexpr float SE_BAISSE = 4.5f, SE_LEVE = 3;  // m/s, à quelle allure change sa hauteur
V3 vers(float l) { return {std::sin(l), 0, -std::cos(l)}; }
float hauteurDe(Tenue t) { return t == Tenue::Debout ? Marcheur::DEBOUT : t == Tenue::Accroupi ? Marcheur::ACCROUPI : Marcheur::COUCHE; }
}

struct Marcheur::Dedans {
    const Lieu& l; sm::Simulation& s; Allures a; Elan veut;
    struct Etat { V3 p{}; float haut = DEBOUT, marche = 0; } e, avant;   // marche : ce que l'œil n'a pas encore monté ou descendu d'un ressaut, m
    V3 v{}, tapis{}; bool sol = true, raide = false, saute = false; int sous = -1; double reste = 0, chemin = 0; float chute = 0, heurt = 0, lacet = 0;
    std::vector<sm::Simulation::Contact> c;
    bool avantCourse = false; float lance = 0; V3 sens{};             // s qui restent de sa glissade, et vers où
    struct { float t = -1, duree = 0; V3 de{}, a{}; } hisse;

    V3 normale(V3 p) const { constexpr float E = .3f; return unite({l.hauteur(p[0] - E, p[2]) - l.hauteur(p[0] + E, p[2]), 2 * E, l.hauteur(p[0], p[2] - E) - l.hauteur(p[0], p[2] + E)}); }
    float allure() const {
        float x = e.haut < .9f ? a.couche : e.haut < 1.5f ? a.accroupi : enCourse() ? a.course : a.marche;
        if (veut.vise) x *= a.vise; if (veut.avant < 0) x *= a.recule; return x * a.poids;
    }
    bool enCourse() const { return veut.court && !veut.vise && veut.tenue == Tenue::Debout && e.haut > 1.5f && veut.avant > .3f; }
    // Le dessus d'un véhicule ou d'une caisse sous ses pieds, de `monte` au-dessus d'eux à `descend` au-dessous.
    bool objet(V3 p, float monte, float descend, float& y, sm::Simulation::Contact& k) const {
        if (!s.dessous(p + V3{0, monte + PIED, 0}, PIED, monte + descend, ARRETE, k)) return false;
        y = p[1] + monte - k.fond; return true;
    }
    // La place de se tenir à cette hauteur, au-dessus de celle où il est.
    bool libre(float haut) {
        if (!l.place(e.p, haut, RAYON)) return false;
        const V3 bas = e.p + V3{0, std::max(e.haut - RAYON, RAYON), 0}, sommet = e.p + V3{0, haut - RAYON, 0}; if (sommet[1] <= bas[1]) return true;
        s.contacts(bas, sommet, RAYON * .8f, ARRETE, c); return c.empty();
    }

    // Un rebord devant lui, plus haut qu'une marche et à portée de ses bras : où il se tiendrait dessus.
    bool rebord(V3& ou) {
        const V3 d = vers(veut.lacet); if (veut.avant < .3f || e.haut < 1.5f) return false;
        for (float x : {.5f, .75f}) {
            const V3 q = e.p + d * x; float y = l.appui(q + V3{0, a.grimpe - Lieu::MARCHE, 0}), o; sm::Simulation::Contact k; if (objet(q, a.grimpe, 0, o, k)) y = std::max(y, o);
            const float m = y - e.p[1]; if (m < (sol ? Lieu::MARCHE + .03f : .2f) || m > a.grimpe) continue;
            if (y < l.hauteur(q[0], q[2]) + .1f && normale(q)[1] < 1 / std::sqrt(1 + Lieu::PENTE * Lieu::PENTE)) continue;  // un talus n'est pas un rebord
            ou = {q[0], y, q[2]}; if (!l.place(ou + V3{0, .02f, 0}, ACCROUPI, RAYON * .8f)) continue;
            s.contacts(ou + V3{0, RAYON + .05f, 0}, ou + V3{0, ACCROUPI - RAYON, 0}, RAYON * .8f, ARRETE, c); if (c.empty()) return true;
        }
        return false;
    }
    void hisser(V3 a_) { hisse = {0, .32f + .22f * (a_[1] - e.p[1]), e.p, a_}; v = tapis = {}; sol = raide = saute = false; sous = -1; lance = 0; }

    void pas(float h) {
        avant = e; lacet = veut.lacet;
        if (hisse.t >= 0) {  // d'abord vers le haut, puis par-dessus
            hisse.t = std::min(1.f, hisse.t + h / hisse.duree); const float k = hisse.t, y = std::min(1.f, k / .7f), x = std::max(0.f, (k - .45f) / .55f); auto doux = [](float u) { return u * u * (3 - 2 * u); };
            e.p = {hisse.de[0] + (hisse.a[0] - hisse.de[0]) * doux(x), hisse.de[1] + (hisse.a[1] - hisse.de[1]) * doux(y), hisse.de[2] + (hisse.a[2] - hisse.de[2]) * doux(x)};
            e.haut = std::max(ACCROUPI, e.haut - SE_BAISSE * h);
            if (k >= 1) { hisse.t = -1; v = vers(veut.lacet) * (a.marche * .5f * std::max(0.f, veut.avant)); }
            return;
        }
        // Sa taille.
        const float but = hauteurDe(veut.tenue);
        if (e.haut > but) e.haut = std::max(but, e.haut - SE_BAISSE * h); else if (e.haut < but) { const float y = std::min(but, e.haut + SE_LEVE * h); if (libre(y)) e.haut = y; }
        e.marche *= std::exp(-h * 14);

        if (sol && !lance && veut.tenue == Tenue::Accroupi && avantCourse && dot(plat(v), plat(v)) > a.marche * a.marche * 1.3f) lance = a.tient, sens = unite(plat(v)), v = sens * std::max(norme(plat(v)), a.glissade * a.poids);
        avantCourse = enCourse();
        if (!sol || veut.tenue != Tenue::Accroupi) lance = 0;

        // Ce qu'il veut, à plat.
        const V3 d = vers(veut.lacet); V3 w = d * veut.avant + droite(d) * veut.cote; const float n = norme(w); w = n > 1 ? w * (1 / n) : w; w = w * allure();
        const V3 N = sous < 0 ? normale(e.p) : V3{0, 1, 0}; const bool terre = sol && sous < 0 && e.p[1] < l.hauteur(e.p[0], e.p[2]) + .02f;
        raide = terre && N[1] < 1 / std::sqrt(1 + Lieu::PENTE * Lieu::PENTE);
        V3 plate = plat(v);
        if (raide) {  // la pente l'emporte ; ses jambes ne font que l'infléchir
            const V3 aval = unite(plat(N)); const float g = s.gravite() * std::sqrt(1 - N[1] * N[1]) * N[1];
            if (const float m = dot(w, aval); m < 0) w = w - aval * m;
            plate = plate + aval * (g * h) + (w - plate) * (1 - std::exp(-1.5f * h));
        } else if (sol && lance > 0) {
            // Lancé, il file presque droit et s'use ; la descente l'emmène plus loin.
            lance = std::max(0.f, lance - h * (1 - std::clamp(2.2f * dot(plat(N), sens), -.9f, .8f))); const float u = 1 - lance / a.tient; sens = unite(sens + d * (.6f * h)); plate = sens * std::min(norme(plate), (a.glissade + (a.accroupi - a.glissade) * u * u) * a.poids);
            if (norme(plate) < a.accroupi) lance = 0;
        } else if (sol) plate = plate + (w - plate) * (1 - std::exp(-(dot(w, w) >= dot(plate, plate) ? a.elan : a.freine) * h));
        else if (n > .05f) plate = plate + (w - (plate - tapis)) * (1 - std::exp(-a.enLAir * h));
        v = {plate[0], v[1], plate[2]};

        if (V3 ou; ((sol && saute) || (!sol && v[1] < 2)) && rebord(ou)) { hisser(ou); return; }
        if (sol && saute && e.haut > 1.5f) { v[1] = std::sqrt(2 * s.gravite() * a.saut); v = v + tapis; sol = raide = false; saute = false; }
        else if (sol && saute && veut.tenue != Tenue::Debout) saute = false;
        else if (sol) saute = saute && e.haut < DEBOUT - .01f;

        V3 p = e.p, voulu;
        if (sol) {
            v[1] = 0; voulu = (v + tapis) * h; const bool pose = sous >= 0; p = l.marcher(e.p, voulu, e.haut, RAYON, pose);
        } else { v[1] -= s.gravite() * h; voulu = v * h; p = l.marcher(e.p, voulu, e.haut, RAYON, true); }
        // Arrêté par le décor : il perd l'allure qu'il avait vers lui.
        { const V3 fait = plat(p - e.p) * (1 / h) - (sol ? plat(tapis) : V3{}), voulue = plat(v); if (norme(fait) < .98f * norme(voulue)) { v[0] = fait[0]; v[2] = fait[2]; } }
        pousser(p, h);

        // Où il se pose.
        const float decor = l.appui(p); float y = decor; int dessus = -1; V3 t{}; sm::Simulation::Contact k; float o;
        if (objet(p, sol ? marcheMax() : .05f + std::max(0.f, -v[1] * h), sol ? .3f : .05f, o, k) && o > decor - .005f && v[1] <= 0) { y = o; dessus = k.exemplaire; t = k.v; }
        if (sol) {
            if (y < p[1] - .3f || (dessus < 0 && sous >= 0 && y < p[1] - .02f)) { v = v + tapis; v[1] = 0; sol = false; sous = -1; tapis = {}; }  // plus rien dessous
            else { if (std::fabs(y - p[1]) > .04f) e.marche += p[1] - y; p[1] = y; sous = dessus; tapis = plat(t); }
        } else if (v[1] <= 0 && p[1] <= y + .01f) { chute = -v[1]; p[1] = y; sol = true; sous = dessus; tapis = plat(t); v = plat(v) - tapis; }
        if (sol) chemin += norme(plat(v)) * h;
        e.p = p;
    }
    float marcheMax() const { return std::clamp(e.haut - 2 * RAYON, .05f, Lieu::MARCHE); }

    // Hors des véhicules et des objets. Un vrai choc se retient ; un camion qui avance le pousse.
    void pousser(V3& p, float h) {
        const V3 allait = sol ? v + tapis : v;
        for (int tour = 0; tour < 4; ++tour) {
            const float b = std::min(marcheMax() + RAYON, e.haut - RAYON); s.contacts(p + V3{0, b, 0}, p + V3{0, e.haut - RAYON, 0}, RAYON, ARRETE, c);
            const sm::Simulation::Contact* pire = nullptr; for (auto& k : c) if (!pire || k.fond > pire->fond) pire = &k;
            if (!pire || pire->fond < 5e-4f) return;
            V3 m = plat(pire->n); const float q = norme(m);
            if (q < .3f) { if (pire->n[1] < 0) { v[1] = std::min(v[1], 0.f); if (!sol) { p[1] -= pire->fond; continue; } } else if (!sol) { p[1] += pire->fond; v[1] = std::max(v[1], 0.f); continue; } return; }
            m = m * (1 / q); heurt = std::max(heurt, dot(pire->v, m) - std::max(0.f, dot(allait, m)));
            const V3 x = l.marcher(p, m * std::min(pire->fond / q, .25f), e.haut, RAYON, !sol || sous >= 0); p = {x[0], sol && sous < 0 ? x[1] : p[1], x[2]};
            if (const float u = dot(v, m) - std::max(0.f, dot(pire->v - (sol ? tapis : V3{}), m)); u < 0) v = v - m * u;
        }
    }
    Etat vu() const { const float k = float(std::clamp(reste / PAS, 0., 1.)); return {mele(avant.p, e.p, k), avant.haut + (e.haut - avant.haut) * k, avant.marche + (e.marche - avant.marche) * k}; }
};

Marcheur::Marcheur(const Lieu& l, sm::Simulation& s, Allures a) : d_(new Dedans{l, s, a, {}, {}, {}}) {}
void Marcheur::placer(V3 p, Tenue t) { auto& d = *d_; p[1] = std::max(p[1], d.l.hauteur(p[0], p[2])); d.e = {p, hauteurDe(t), 0}; d.avant = d.e; d.veut.tenue = t; d.v = d.tapis = {}; d.sol = p[1] < d.l.appui(p) + .02f; d.sous = -1; d.reste = 0; d.saute = d.avantCourse = false; d.lance = 0; d.hisse.t = -1; d.chute = d.heurt = 0; }
void Marcheur::vouloir(const Elan& e) { d_->veut = e; }
void Marcheur::sauter() { if (d_->sol) d_->saute = true; }
void Marcheur::allures(const Allures& a) { d_->a = a; }
void Marcheur::avancer(double dt) { auto& d = *d_; d.reste += std::min(dt, .25); while (d.reste >= PAS - 1e-9) { d.reste = std::max(0., d.reste - PAS); d.pas(float(PAS)); } }
V3 Marcheur::oeil() const { const auto e = d_->vu(); return e.p + V3{0, e.haut - YEUX + e.marche, 0}; }
V3 Marcheur::pieds() const { return d_->vu().p; }
V3 Marcheur::vitesse() const { return d_->sol ? d_->v + d_->tapis : d_->v; }
Tenue Marcheur::tenue() const { const float h = d_->e.haut; return h < .9f ? Tenue::Couche : h < 1.5f ? Tenue::Accroupi : Tenue::Debout; }
float Marcheur::haut() const { return d_->vu().haut; }
void Marcheur::corps(V3& tete, V3& reins) const {
    tete = oeil(); const V3 p = pieds();
    if (tenue() != Tenue::Couche) { reins = p + V3{0, .25f, 0}; return; }
    reins = p - vers(d_->lacet) * .9f; reins[1] = std::max(d_->l.hauteur(reins[0], reins[2]), d_->sous < 0 ? -1e9f : p[1]) + .15f;
}
bool Marcheur::auSol() const { return d_->sol; }
bool Marcheur::glisse() const { return d_->raide; }
bool Marcheur::court() const { return d_->sol && d_->enCourse() && norme(plat(d_->v)) > d_->a.marche; }
bool Marcheur::glissade() const { return d_->lance > 0; }
float Marcheur::grimpe() const { return d_->hisse.t < 0 ? 0 : std::max(.001f, d_->hisse.t); }
int Marcheur::porte() const { return d_->sous; }
double Marcheur::chemin() const { return d_->chemin; }
float Marcheur::chute() { return std::exchange(d_->chute, 0.f); }
float Marcheur::heurt() { return std::exchange(d_->heurt, 0.f); }
}  // namespace ep
