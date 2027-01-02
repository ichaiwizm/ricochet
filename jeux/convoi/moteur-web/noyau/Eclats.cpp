// Vitesses, nombres et tailles : estimations réglées sur la matière partie du cratère ; la chute et le frein de l'air sont calculés.
#include "Balistique.hpp"
#include "Eclats.hpp"
#include <algorithm>
#include <cmath>

namespace sm {
namespace {
struct Tirage {
    uint32_t s;
    float un() { s = s * 747796405u + 2891336453u; uint32_t w = ((s >> ((s >> 28) + 4)) ^ s) * 277803737u; return float(((w >> 22) ^ w) >> 8) / 16777216.f; }
    float entre(float a, float b) { return a + (b - a) * un(); }
};
V3 plus(V3 a, V3 b, float s = 1) { return {a[0] + b[0] * s, a[1] + b[1] * s, a[2] + b[2] * s}; }
V3 fois(V3 a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float point(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float norme(V3 a) { return std::sqrt(point(a, a)); }
V3 unite(V3 a) { float l = norme(a); return l > 1e-9f ? fois(a, 1 / l) : V3{0, 1, 0}; }
V3 croix(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
void base(V3 n, V3& x, V3& y) { x = unite(croix(std::fabs(n[1]) < .9f ? V3{0, 1, 0} : V3{1, 0, 0}, n)); y = croix(n, x); }
V3 cone(V3 n, float angle, float tour) { V3 x, y; base(n, x, y); float s = std::sin(angle); return plus(plus(fois(n, std::cos(angle)), x, s * std::cos(tour)), y, s * std::sin(tour)); }

// Chute dans l'air : frein au carré de la vitesse, vent compris. `limite` : la vitesse où l'air porte son poids sur Terre.
void suivre(std::vector<Instant>& r, V3 p, V3 v, float limite, float duree, const Milieu& m, double t0, float pose, Tirage& h, float rebond) {
    const float k = 9.81f / (limite * limite);
    float t = 0, garde = 0; r.push_back({0, p, v});
    while (t < duree) {
        V3 w = m.vent ? m.vent(p, t0 + t) : V3{0, 0, 0}, u = plus(v, w, -1);
        const float f = k * norme(u), dt = std::clamp(.12f / std::max(f, 6.f), 2e-5f, .02f);  // d'autant plus fin que l'air freine fort
        const float a = std::exp(-f * dt);
        V3 n = plus(w, u, a); n[1] -= m.pesanteur * dt * (f * dt > 1e-4f ? (1 - a) / (f * dt) : 1);
        V3 q = plus(plus(p, v, dt * .5f), n, dt * .5f);
        t += dt; garde += dt; p = q; v = n;
        const float terre = m.relief ? pose + m.relief(p[0], p[2]) : pose;
        bool sol = p[1] <= terre && v[1] < 0;
        if (sol) {
            p[1] = terre;
            if (rebond <= 0 || -v[1] < .35f) { r.push_back({t, p, {0, 0, 0}}); return; }
            r.push_back({t, p, v});
            float g = h.entre(-.35f, .35f); v = {v[0] * .55f + v[1] * g * .4f, -v[1] * rebond, v[2] * .55f - v[1] * g * .3f};
            r.push_back({t, p, v}); garde = 0;
        } else if (garde > (t < .03f ? .003f : t < .2f ? .015f : .05f)) { r.push_back({t, p, v}); garde = 0; }
    }
    r.push_back({t, p, v});
}
V3 lire(const std::vector<Instant>& r, float t, float* fait = nullptr) {
    if (t >= r.back().t) { if (fait) *fait = r.back().t; return r.back().p; }
    size_t k = std::upper_bound(r.begin(), r.end(), t, [](float x, auto& i) { return x < i.t; }) - r.begin();
    if (!k) return r[0].p;
    auto &a = r[k - 1], &b = r[k]; float h = b.t - a.t, s = (t - a.t) / std::max(h, 1e-9f), s2 = s * s, s3 = s2 * s; V3 p;
    for (int i = 0; i < 3; ++i) p[i] = (2 * s3 - 3 * s2 + 1) * a.p[i] + (s3 - 2 * s2 + s) * h * a.v[i] + (3 * s2 - 2 * s3) * b.p[i] + (s3 - s2) * h * b.v[i];
    if (fait) *fait = t;
    return p;
}
}  // namespace

Pose Eclat::pose(double t) const {
    if (genre == Tache) return {route[0].p, plat};
    float vecu; Pose r; r.p = lire(route, float(t - t0), &vecu);
    if (filet > 0) {
        const V3 d = unite(plus(lire(route, vecu), lire(route, std::max(0.f, vecu - .01f)), -1)), u = vecu > .011f ? d : unite(route[0].v);
        if (u[0] < -.999f) r.q = {0, 0, 1, 0}; else { const float w = std::sqrt((1 + u[0]) * 2); r.q = {0, -u[2] / w, u[1] / w, w / 2}; }
        return r;
    }
    // Il tourne tant qu'il vole ; au sol il se couche sur sa plus grande face.
    float a = tour * vecu * .5f + graine % 628 * .01f, s = std::sin(a), pose = std::clamp((float(t - t0) - route.back().t) / .04f + 1, 0.f, 1.f);
    std::array<float, 4> q{axe[0] * s, axe[1] * s, axe[2] * s, std::cos(a)};
    if (route.back().v == V3{0, 0, 0} && pose > 0) {
        float c = (graine >> 8) % 628 * .005f; std::array<float, 4> plat{0, std::sin(c), 0, std::cos(c)};
        float d = q[1] * plat[1] + q[3] * plat[3], n = 0;
        for (int i = 0; i < 4; ++i) { q[i] = q[i] * (1 - pose) + (d < 0 ? -1 : 1) * plat[i] * pose; n += q[i] * q[i]; }
        n = 1 / std::sqrt(std::max(n, 1e-9f)); for (auto& x : q) x *= n;
    }
    r.q = q;
    return r;
}

// Une feuille : assez plate et légère pour que l'air la porte presque ; elle descend à un mètre par seconde et suit chaque souffle.
void Debris::effeuiller(V3 centre, V3 demi, V3 vitesse, int combien, const Matiere& m, const Milieu& air, double t, uint32_t graine) {
    Tirage h{graine | 1};
    for (int k = 0; k < combien; ++k) {
        Eclat e; e.t0 = t + h.un() * .02; e.graine = uint32_t(h.un() * 4e9f); e.genre = Eclat::Esquille;
        const float l = .5f * m.feuille * h.entre(.7f, 1.15f); e.demi = {l, .02f * l, l * .52f};
        e.axe = cone({0, 1, 0}, std::acos(h.entre(-1, 1)), h.un() * 6.283f); e.tour = h.entre(3, 9);
        const float c = h.entre(.72f, 1.25f), jaune = h.un() < .2f ? 1.35f : 1; e.couleur = {std::min(1.f, m.interieur[0] * c * jaune), std::min(1.f, m.interieur[1] * c), std::min(1.f, m.interieur[2] * c)};
        V3 p = centre; for (int j = 0; j < 3; ++j) p[j] += demi[j] * h.entre(-1, 1); p[1] = std::max(p[1], .02f);
        V3 v = fois(vitesse, h.entre(.2f, 1)); for (int j = 0; j < 3; ++j) v[j] += h.entre(-.8f, .8f);
        suivre(e.route, p, v, h.entre(.8f, 1.5f), 14, air, e.t0, .004f, h, 0);
        fin = std::max(fin, e.t0 + e.route.back().t); eclats.push_back(std::move(e));
    }
    if (eclats.size() > MAX_ECLATS) eclats.erase(eclats.begin(), eclats.end() - MAX_ECLATS);
}

void Debris::jaillir(V3 p, V3 axe, float vitesse, float ouverture, float cache, float duree, float rayon, V3 couleur, const Milieu& air, double t, uint32_t graine, uint32_t groupe) {
    Gerbe g{}; g.t0 = t; g.duree = duree; g.p = p; g.axe = unite(axe); g.ouverture = ouverture; g.vitesse = vitesse; g.rayon = rayon; g.gros = 0; g.fin = cache; g.pesanteur = .15f * air.pesanteur; g.humide = false;
    g.vent = air.vent ? air.vent(p, t) : V3{0, 0, 0}; g.couleur = g.poudre = couleur; g.graine = graine | 1; g.groupe = groupe; g.voiles = int(std::clamp(500 * cache, 24.f, 140.f));
    fin = std::max(fin, t + duree); gerbes.push_back(g); if (gerbes.size() > MAX_GERBES) gerbes.erase(gerbes.begin(), gerbes.end() - MAX_GERBES);
}
void Debris::arracher(V3 p, V3 vitesse, int combien, float taille, V3 couleur, const Milieu& air, double t, uint32_t graine) {
    Tirage h{graine * 747796405u | 1};
    for (int k = 0; k < combien; ++k) {
        Eclat e; e.t0 = t + h.un() * .02; e.graine = uint32_t(h.un() * 4e9f); e.genre = Eclat::Esquille;
        const float l = taille * h.entre(.35f, 1.f); e.demi = {l, std::min(.006f, .12f * l), l * h.entre(.25f, .5f)};
        e.axe = cone({0, 1, 0}, std::acos(h.entre(-1, 1)), h.un() * 6.283f); e.tour = h.entre(8, 30); e.couleur = fois(couleur, h.entre(.8f, 1.2f));
        V3 v = fois(vitesse, h.entre(.5f, 1.1f)); for (int j = 0; j < 3; ++j) v[j] += h.entre(-1.6f, 1.6f);
        p[1] = std::max(p[1], e.demi[1] + .01f + (air.relief ? air.relief(p[0], p[2]) : 0));
        suivre(e.route, p, v, 13, 6, air, e.t0, e.demi[1], h, .3f);
        fin = std::max(fin, e.t0 + e.route.back().t); eclats.push_back(std::move(e));
    }
    if (eclats.size() > MAX_ECLATS) eclats.erase(eclats.begin(), eclats.end() - MAX_ECLATS);
}

void Debris::naitre(const Impact& i, const Matiere& m, const Milieu& air) {
    Tirage h{i.graine | 1};
    const bool humide = m.resistance < 1.5e6f, metal = m.metal > .5f || m.limite > 1e8f, sol = i.grain < 0 && i.decor < 0, meuble = sol && m.resistance < 1e8f;
    const bool souple = !sol && !humide && m.rigidite > 0 && m.rigidite < 2.5e8f;  // peau, toile, cuir, gomme : cela s'écarte et se déchire, rien n'y est broyé ; le bois le plus tendre est au-dessus
    const float casse = cassant(m);  // 0 se déchire, 1 vole en éclats
    const bool sortie = i.genre == Impact::Sortie;
    const float R = std::max(i.cratere, i.rayon * 1.2f), force = std::clamp(std::sqrt(i.energie / 3000), .12f, 1.3f);
    // Le volume du cratère part en éclats, la poudre en plus.
    // Une paroi ne donne que son épaisseur de matière. La terre meuble se creuse selon l'énergie qu'elle reçoit : un sixième saute, le reste se tasse (estimation).
    const float volume = meuble ? .15f * i.energie / m.resistance : 1.05f * R * R * (m.epaisseur > 0 ? std::min(R, m.epaisseur) : R) * .45f * (casse > .2f ? 1 : .55f);
    const int n = metal ? 0 : int(std::clamp((humide ? 26 : 10 + 44 * casse) * (sortie ? 1.3f : 1) * std::sqrt(force) * (i.genre == Impact::Ricochet ? .5f : 1), 4.f, 64.f));  // une tôle se perce ou s'emboutit : aucun morceau ne s'en arrache
    std::vector<float> t(n); double somme = 0;
    for (auto& x : t) { x = .16f + .84f * std::pow(h.un(), 2.6f); somme += double(x) * x * x; }
    const float grand = std::min(float(std::cbrt(volume / (4.2 * somme))), meuble ? .004f : R * .42f);  // une motte se défait en l'air
    const V3 repart = plus(i.d, i.n, -2 * point(i.d, i.n));
    for (float x : t) {
        Eclat e; e.t0 = i.t + h.un() * 2e-5; e.graine = uint32_t(h.un() * 4e9f);
        const float r = x * grand;
        e.genre = humide ? Eclat::Goutte : casse < .2f && !sol ? Eclat::Esquille : Eclat::Morceau;
        const float l = e.genre == Eclat::Esquille ? h.entre(2.2f, 4.5f) : e.genre == Eclat::Goutte ? 1.05f : h.entre(1.1f, 1.7f), w = e.genre == Eclat::Goutte ? 1 : h.entre(.75f, 1.05f);
        e.demi = {r * l, r / (l * w), r * w};  // le volume ne change pas avec la forme
        e.axe = cone({0, 1, 0}, std::acos(h.entre(-1, 1)), h.un() * 6.283f); e.tour = h.entre(30, 260) * std::min(1.f, .002f / r);
        const float c = h.entre(.72f, 1.18f); e.couleur = {std::min(m.interieur[0] * c, 1.f), std::min(m.interieur[1] * c, 1.f), std::min(m.interieur[2] * c, 1.f)};
        // À l'entrée la matière jaillit en couronne vers le tireur, à la sortie en gerbe devant la balle. Les petits partent plus vite.
        const float vite = std::pow(1 / x, .55f) * force * h.entre(.4f, 1.25f) * (humide ? .8f : .5f + .5f * casse);
        V3 dir = sortie ? cone(unite(i.d), std::pow(h.un(), .7f) * (humide ? .75f : .50f), h.un() * 6.283f) : i.genre == Impact::Ricochet ? unite(plus(cone(unite(repart), h.un() * .5f, h.un() * 6.283f), i.n, .35f)) : unite(plus(cone(i.n, h.entre(.25f, 1.15f), h.un() * 6.283f), repart, .30f));
        if (!sortie && point(dir, i.n) < .05f) dir = unite(plus(dir, i.n, .1f - point(dir, i.n)));
        V3 v = fois(dir, vite * (sortie ? 19.f : sol ? 9.f : 11.f)), X, Y; base(sortie ? i.d : i.n, X, Y);
        const float rr = R * std::sqrt(h.un()) * .7f, a = h.un() * 6.283f;
        V3 p = plus(plus(plus(i.p, X, rr * std::cos(a)), Y, rr * std::sin(a)), dir, r);
        // Vitesse limite d'un caillou : poids contre traînée, coefficient 1,1.
        const float limite = std::sqrt(2 * m.densite * 9.81f * (4.19f * r) / (3.14f * 1.225f * 1.1f));
        p[1] = std::max(p[1], e.demi[1] + (air.relief ? air.relief(p[0], p[2]) : 0));
        suivre(e.route, p, v, std::max(limite, .3f), 6, air, e.t0, e.demi[1] * .8f, h, humide || meuble ? 0 : .32f);
        fin = std::max(fin, e.t0 + e.route.back().t);
        eclats.push_back(std::move(e));
    }
    // Le reste part en grains et en poudre. Ce qu'ils cachent : 1,5 fois leur volume divisé par leur taille.
    Gerbe g; g.t0 = i.t; g.graine = i.graine | 1; g.groupe = coups; g.humide = humide; g.rayon = std::max(i.rayon, R * .5f); g.pesanteur = air.pesanteur;
    g.axe = sortie ? unite(i.d) : i.genre == Impact::Ricochet ? unite(plus(unite(repart), i.n, .35f)) : unite(plus(i.n, repart, .30f));
    g.p = plus(i.p, sortie ? i.d : i.n, .004f); g.ouverture = sortie ? .30f : i.genre == Impact::Ricochet ? .28f : sol ? .30f : .48f;
    g.vitesse = force * (sortie ? 24.f : sol ? 15.f : 18.f) * (humide ? .6f : 1);
    // Parts et tailles des grains : estimations. Sur le métal, il n'y a que le plomb écrasé de la balle et la peinture qui saute.
    const float grains = metal ? 4e-8f * force : volume * (souple ? .02f : humide ? .5f : sol ? .9f : .30f + .25f * casse), poudre = metal ? 3e-8f * force : volume * (souple ? 0 : humide ? .01f : meuble ? .04f : sol ? .12f : .03f + .05f * casse);
    g.gros = 1.5f * grains / (metal ? 1.5e-4f : humide ? 1.2e-3f : 8e-4f); g.fin = 1.5f * poudre / (metal ? 1e-5f : casse < .2f && !sol ? 8e-5f : 4e-5f);
    // La balle broie aussi ce qu'elle a devant elle, et le début de son canal se vide par le trou : en poudre si c'est cassant ; le bois se tasse surtout, le reste part en sciure (estimations).
    if (!metal && !humide && !meuble && !souple) {
        const float canal = 3.14f * i.rayon * i.rayon * std::min(12 * i.rayon, m.epaisseur > 0 ? m.epaisseur : 1.f);
        if (casse > .2f) g.fin += 1.5f * .25f * canal / 4e-5f; else { g.gros += 1.5f * .20f * canal / 3e-4f; g.fin += 1.5f * .04f * canal / 8e-5f; }
    }
    g.duree = humide ? 1.6f : metal ? .8f : 2.4f; g.vent = air.vent ? air.vent(g.p, i.t) : V3{0, 0, 0};
    for (int k = 0; k < 3; ++k) { g.couleur[k] = metal ? .34f : m.interieur[k]; g.poudre[k] = metal ? .46f : m.interieur[k] + (.92f - m.interieur[k]) * (humide ? .3f : meuble ? .10f : .26f); }  // une poudre fine renvoie plus de lumière que la masse
    fin = std::max(fin, g.t0 + g.duree); gerbes.push_back(g);
    ++coups;
    if (eclats.size() > MAX_ECLATS) eclats.erase(eclats.begin(), eclats.end() - MAX_ECLATS);
    if (gerbes.size() > MAX_GERBES) gerbes.erase(gerbes.begin(), gerbes.end() - MAX_GERBES);
}

// Du sang, rouge franc même à l'ombre.
constexpr V3 SANG{.46f, .008f, .010f};
void Debris::tacher(V3 p, V3 n, V3 sens, float rayon, const Milieu& air, double t, float croit, uint32_t graine) {
    // Sur la même place, une tache s'élargit au lieu de s'empiler.
    for (size_t k = eclats.size(), vus = 0; k-- > 0 && vus < 400; ++vus) if (auto& e = eclats[k]; e.genre == Eclat::Tache && e.t0 <= t) {
        const V3 q = plus(e.route[0].p, p, -1); const float r = .6f * std::min(e.demi[0], e.demi[2]);
        if (point(q, q) < r * r && std::fabs(point(q, n)) < .01f) { if (e.demi[0] > .16f) return; e.demi[0] = std::sqrt(e.demi[0] * e.demi[0] + .5f * rayon * rayon); e.demi[2] = std::sqrt(e.demi[2] * e.demi[2] + .5f * rayon * rayon); return; }
    }
    Tirage h{graine * 747796405u | 1}; Eclat e; e.genre = Eclat::Tache; e.sang = true; e.t0 = t; e.graine = uint32_t(h.un() * 4e9f); e.croit = croit; e.axe = {0, 1, 0}; e.tour = 0;
    n = unite(n); V3 x = plus(sens, n, -point(sens, n)); const float biais = std::min(1.f, norme(x)); if (norme(x) < .05f) { V3 y; base(n, x, y); } x = unite(x); const V3 z = croix(x, n);
    // Reçue de biais, la tache s'allonge dans le sens du vol.
    const float gros = h.un(), k = .55f + 1.1f * gros * gros; e.demi = {rayon * k * (1 + 2.2f * biais * biais * h.un()) * h.entre(.9f, 1.3f), .0015f, rayon * k * h.entre(.55f, 1.05f)};
    const float m[3][3] = {{x[0], n[0], z[0]}, {x[1], n[1], z[1]}, {x[2], n[2], z[2]}}; const float w = 1 + m[0][0] + m[1][1] + m[2][2];
    if (w > .01f) { const float s = 2 * std::sqrt(w); e.plat = {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4}; }
    else { const int i = m[0][0] > m[1][1] && m[0][0] > m[2][2] ? 0 : m[1][1] > m[2][2] ? 1 : 2, j = (i + 1) % 3, k = (i + 2) % 3; const float s = 2 * std::sqrt(std::max(1e-6f, 1 + m[i][i] - m[j][j] - m[k][k])); e.plat[i] = s / 4; e.plat[j] = (m[j][i] + m[i][j]) / s; e.plat[k] = (m[k][i] + m[i][k]) / s; e.plat[3] = (m[k][j] - m[j][k]) / s; }
    e.couleur = fois(SANG, h.entre(.62f, .8f)); e.route = {{0, plus(p, n, .001f), {0, 0, 0}}}; (void)air;
    fin = std::max(fin, t + croit); const V3 demi = e.demi; eclats.push_back(std::move(e));
    // Une grosse goutte en éclabousse de petites, devant elle.
    if (rayon > .022f) for (int i = 0, m = int(h.entre(0, 3.4f)); i < m; ++i) { const float r = rayon * h.entre(.10f, .30f); tacher(plus(plus(p, x, demi[0] * h.entre(1.1f, 2.1f)), z, demi[2] * h.entre(-1.1f, 1.1f)), n, sens, r, air, t + .02, .05f, uint32_t(h.un() * 4e9f)); }
}
void Debris::goutter(V3 p, V3 vitesse, int combien, float gros, const Milieu& air, double t, uint32_t graine) {
    Tirage h{graine * 2654435761u | 1}; const float vite = norme(vitesse);
    for (int k = 0; k < combien; ++k) {
        Eclat e; e.t0 = t + h.un() * .03; e.graine = uint32_t(h.un() * 4e9f); e.genre = Eclat::Goutte; e.sang = true; const float r = gros * h.entre(.5f, 1.1f);
        e.demi = {r * 1.25f, r * .9f, r * .9f}; e.axe = cone({0, 1, 0}, std::acos(h.entre(-1, 1)), h.un() * 6.283f); e.tour = 8; e.couleur = fois(SANG, h.entre(.85f, 1.1f));
        V3 v = vitesse; for (int j = 0; j < 3; ++j) v[j] += h.entre(-1, 1) * (.12f + .22f * vite);
        suivre(e.route, p, v, 8, 4, air, e.t0, .002f, h, 0);
        const auto b = e.route.back(); const double chute = e.t0 + b.t; const bool pose = b.v == V3{0, 0, 0} && b.p[1] < p[1] + .5f;
        fin = std::max(fin, chute); const V3 s = plus(b.p, p, -1);
        if (pose) { V3 q = b.p; q[1] -= .002f; V3 n{0, 1, 0}; if (air.relief) { const float c = .04f; n = unite({air.relief(q[0] - c, q[2]) - air.relief(q[0] + c, q[2]), 2 * c, air.relief(q[0], q[2] - c) - air.relief(q[0], q[2] + c)}); } e.jusque = chute + .02; eclats.push_back(std::move(e)); tacher(q, n, unite(s), r * h.entre(2.2f, 4.f), air, chute, .25f, graine + 77u * k); }
        else eclats.push_back(std::move(e));
    }
    borner(t);
}
void Debris::gicler(V3 p, V3 axe, float force, const Milieu& air, double t, uint32_t graine) {
    Tirage h{graine * 1597334677u | 1}; axe = unite(axe); const float k = std::sqrt(force);
    // Un filet est une suite de gouttes parties du même trait, la tête plus vite que la queue : il s'étire, se courbe en tombant, puis se rompt.
    static constexpr float GROS[] = {.34f, .62f, .9f, 1, .84f, .55f, .3f}; constexpr int M = 7;
    for (int i = 0, n = int(3 + 4.5f * force); i < n; ++i) {
        const float u = h.un(), loin = h.un(), serre = h.entre(.045f, .075f); const V3 d = cone(axe, .05f + .24f * loin * loin, h.un() * 6.283f);
        const float r0 = (.009f + .020f * (1 - loin) * h.un()) * std::min(k, 1.5f), vite = (2.6f + 6.f * (1 - u)) * k, teinte = h.entre(.9f, 1.15f); const double part = t + .09 * u * u;
        for (int q = 0; q < M; ++q) {
            Eclat e; e.genre = Eclat::Goutte; e.sang = true; e.t0 = part; e.graine = uint32_t(h.un() * 4e9f); e.tour = 0; e.axe = {0, 1, 0}; e.couleur = fois(SANG, teinte);
            const float r = r0 * GROS[q], V = vite * (1 - serre * float(q)); e.demi = {r * 1.15f, r, r}; e.filet = 1.35f * serre * vite;
            V3 v = plus(fois(d, V), cone(axe, 1.5f, h.un() * 6.283f), .02f * V); v[1] += .5f * k; if (const float haut = (2.2f + 2.f * u) * (1 - serre * float(q)); v[1] > haut) v[1] = haut;  // un mètre au plus : c'est du sang, pas une fontaine
            suivre(e.route, plus(p, d, .02f), v, 11, 4, air, e.t0, .002f, h, 0);
            const auto b = e.route.back(); const double chute = e.t0 + b.t; fin = std::max(fin, chute);
            const bool pose = b.v == V3{0, 0, 0}; const V3 w = plus(b.p, p, -1); if (pose) e.jusque = chute + .02; eclats.push_back(std::move(e));
            if (pose && (q == 3 || h.un() < .3f)) { V3 o = b.p; o[1] -= .002f; V3 m{0, 1, 0}; if (air.relief) { const float c = .04f; m = unite({air.relief(o[0] - c, o[2]) - air.relief(o[0] + c, o[2]), 2 * c, air.relief(o[0], o[2] - c) - air.relief(o[0], o[2] + c)}); } tacher(o, m, unite(w), r * h.entre(2.f, 4.f), air, chute, .2f, graine + 91u * i + 7u * q); }
        }
    }
    borner(t);
}
void Debris::borner(double t) {
    if (eclats.size() <= MAX_ECLATS + 128) return;  // par paquets : goutte à goutte, chacune relisait toutes les autres
    size_t trop = eclats.size() - MAX_ECLATS; std::erase_if(eclats, [&](auto& e) { return trop && e.jusque < t && trop--; });
    std::erase_if(eclats, [&](auto& e) { return trop && !e.filet && (e.genre != Eclat::Tache || e.demi[0] < .015f) && trop--; });
    if (trop) eclats.erase(eclats.begin(), eclats.begin() + long(trop));
}
void Debris::saigner(V3 p, V3 axe, float force, float ouverture, const Milieu& air, double t, uint32_t graine) {
    Tirage h{graine * 1274126177u | 1}; axe = unite(axe);
    for (int k = 0, n = int(6 + 16 * force); k < n; ++k) { const V3 d = cone(axe, ouverture * std::sqrt(h.un()), h.un() * 6.283f); const float u = h.un(); V3 v = fois(d, (1.2f + 6.5f * u * u) * std::sqrt(force)); v[1] = std::min(v[1], 2.f + 2.2f * u); goutter(plus(p, d, .01f), v, 1, .0045f + .006f * (1 - u) * h.un(), air, t, graine + 131u * k); }
    Gerbe g{}; g.t0 = t; g.duree = 1.1f; g.p = plus(p, axe, .004f); g.axe = axe; g.ouverture = .8f * ouverture; g.vitesse = 9 * std::sqrt(force); g.rayon = .012f + .012f * force; g.gros = .010f * force; g.fin = .006f * force; g.pesanteur = air.pesanteur; g.humide = g.sang = true;
    g.vent = air.vent ? air.vent(p, t) : V3{0, 0, 0}; g.couleur = SANG; g.poudre = fois(SANG, 1.15f); g.graine = graine | 1; g.groupe = coups; g.voiles = 60;
    fin = std::max(fin, t + g.duree); gerbes.push_back(g); if (gerbes.size() > MAX_GERBES) gerbes.erase(gerbes.begin(), gerbes.end() - MAX_GERBES);
}

// La fumée d'une poudre moderne : peu de matière, claire, que le jet laisse devant la bouche et que l'air emporte. Quantités : estimation.
void Debris::flamber(Depart d, const Milieu& air) {
    d.graine |= 1; const float c = std::cbrt(d.energie);
    Gerbe g{}; g.t0 = d.t0; g.duree = std::clamp(1.1f + .07f * c, 1.3f, 3.5f); g.p = plus(d.p, d.axe, .15f * d.longueur); g.axe = d.axe;
    g.ouverture = d.jets ? .34f : .20f; g.vitesse = d.longueur * 30; g.rayon = std::max(.012f, d.ame * 1.5f); g.gros = 0; g.fin = 4.5e-4f * c * c; g.pesanteur = -.35f * air.pesanteur; g.humide = false;  // chaude, elle monte un peu
    g.vent = air.vent ? air.vent(d.p, d.t0) : V3{0, 0, 0}; g.couleur = g.poudre = {.80f, .79f, .77f}; g.graine = d.graine; g.groupe = 0x80000000u | d.graine; g.voiles = int(std::clamp(9 * c, 48.f, 260.f));
    fin = std::max(fin, g.t0 + g.duree); gerbes.push_back(g); departs.push_back(d);
    if (gerbes.size() > MAX_GERBES) gerbes.erase(gerbes.begin(), gerbes.end() - MAX_GERBES);
    if (departs.size() > MAX_DEPARTS) departs.erase(departs.begin(), departs.end() - MAX_DEPARTS);
}
}  // namespace sm
