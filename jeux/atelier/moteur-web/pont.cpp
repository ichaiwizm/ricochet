// Entre l'établi et la page : les objets posés, les gestes de la main et des outils, et ce qui se voit à chaque image, rangé en tableaux que la carte graphique prend tels quels.
#include "calcul/Objet.hpp"
#include "Vallee.hpp"
#include "Feu.hpp"
#include "Eclats.hpp"
#include "Peau.hpp"
#include "Balistique.hpp"
#include "Chacune.hpp"
#include "moteur/Poses.hpp"
#include "moteur/Sonore.hpp"
#include <emscripten.h>
#include <algorithm>
#include <cmath>
#include <map>
#define PONT extern "C" EMSCRIPTEN_KEEPALIVE

namespace {
using namespace ricochet;
using sm::V3;
struct Etabli {
    sm::Simulation monde; sm::Sonore son;
    std::shared_ptr<const ep::Vallee> lieu;
    std::vector<std::shared_ptr<Objet>> objets;     // dans l'ordre demandé par la page
    V3 oeil{0, 1, 3}, avant{0, 0, -1}; float focale = 2;
};
std::unique_ptr<Etabli> jeu;
std::vector<std::string> noms;                      // le rang d'un objet, ici et dans la page
std::map<const sm::Actif*, int> rangs;
std::string erreur;
struct Plage { uint32_t debut, nombre; };
struct Sortie {                                     // refait à chaque image
    std::vector<float> poses;                       // deux fois quatre nombres par partie : rotation, puis place et roussi
    std::vector<float> corps;                       // par exemplaire, CORPS nombres
    std::vector<uint32_t> tirages;                  // début et nombre d'indices
    std::vector<float> volutes, braises, filets, foyers, lampes, eclats, gerbes, departs, balles;
    std::vector<float> coupes;                      // chaque morceau tranché, montré ou non : de qui il vient et par quel plan
    std::vector<float> objets;                      // par exemplaire, de quoi savoir ce qui lui est arrivé
} s;
constexpr int CORPS = 12;
std::vector<float> gauche(8192), droite(8192);
std::vector<uint32_t> table(64);

std::string utf8(const std::wstring& w) {
    std::string r;
    for (wchar_t c : w) { const uint32_t u = uint32_t(c); if (u < 0x80) r += char(u); else if (u < 0x800) { r += char(0xC0 | u >> 6); r += char(0x80 | (u & 63)); } else { r += char(0xE0 | u >> 12); r += char(0x80 | (u >> 6 & 63)); r += char(0x80 | (u & 63)); } }
    return r;
}
void mettre(std::vector<float>& l, std::initializer_list<float> v) { l.insert(l.end(), v); }
void placer(size_t ici, const sm::Pose& p, float reste) {
    float* f = s.poses.data() + ici * 8;
    for (int k = 0; k < 4; ++k) f[k] = p.q[size_t(k)];
    for (int k = 0; k < 3; ++k) f[4 + k] = p.p[size_t(k)];
    f[7] = reste;
}
// Deux plages qui se suivent n'en font qu'une : un camion intact part d'un seul coup.
void tirer(size_t premier, Plage p) {
    if (!p.nombre) return;
    auto& t = s.tirages;
    if (t.size() > premier && t[t.size() - 2] + t.back() == p.debut) { t.back() += p.nombre; return; }
    t.push_back(p.debut); t.push_back(p.nombre);
}
Plage plage(const sm::Maillage& m) { Plage p{0, 0}; if (!m.groupes.empty()) p.debut = m.groupes[0].premierIndice; for (auto& g : m.groupes) p.nombre += g.nombreIndices; return p; }

void exemplaire(size_t e, V3 oeil, float focale, const sm::Feu::Suie& suie) {
    const auto& m = jeu->monde; const auto& x = m.exemplaires()[e]; const auto& a = *x.actif;
    const auto k = rangs.find(&a); if (k == rangs.end() || a.pieces.empty()) return;
    const V3 c = m.centre(x.premierGrain); const float d = std::hypot(c[0] - oeil[0], c[1] - oeil[1], c[2] - oeil[2]) / focale;
    const size_t niveau = d < 2.2f ? 0 : d < 7 ? 1 : 2, premier = s.tirages.size(), base = s.poses.size() / 8, np = a.pieces.size();
    s.poses.resize((base + np + a.morceaux.size()) * 8);
    V3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f};
    auto poser = [&](size_t partie, int g) {
        const auto p = m.poseVue(g); const float r = suie.lire(suie.roussi, size_t(g)), b = suie.lire(suie.braise, size_t(g));
        placer(base + partie, p, std::floor(r * 255) + b * .99f);
        const V3 o = sm::placer(p, V3{m.grains()[size_t(g)].centre}); for (size_t i = 0; i < 3; ++i) bas[i] = std::min(bas[i], o[i]), haut[i] = std::max(haut[i], o[i]);
    };
    for (size_t p = 0; p < np; ++p) {
        const auto& piece = a.pieces[p]; if (piece.morceaux.empty() || piece.niveaux.empty()) continue;
        if (m.entiere(int(e), int(p))) {
            const int g = x.premierGrain + piece.morceaux.front(); if (!m.present(g)) continue;
            poser(p, g); tirer(premier, plage(piece.niveaux[std::min(niveau, piece.niveaux.size() - 1)]));
        } else for (int q : piece.morceaux) {
            const int g = x.premierGrain + q; if (!m.present(g)) continue;
            poser(np + size_t(q), g); tirer(premier, plage(a.morceaux[size_t(q)].maillage));
        }
    }
    if (s.tirages.size() == premier) { s.poses.resize(base * 8); return; }
    const V3 milieu{(bas[0] + haut[0]) / 2, (bas[1] + haut[1]) / 2, (bas[2] + haut[2]) / 2};
    mettre(s.corps, {float(k->second), float(base), -1, x.echelle, float(premier / 2), float((s.tirages.size() - premier) / 2), milieu[0], milieu[1], milieu[2],
        std::hypot(haut[0] - bas[0], haut[1] - bas[1], haut[2] - bas[2]) / 2 + .6f, 0, float(e)});
}

void effets() {
    const auto& m = jeu->monde; const auto& f = m.feu(); const double t = m.vue();
    std::vector<sm::Volute> v; f.bouffees(t, v); m.trainees(v);
    for (auto& q : v) mettre(s.volutes, {q.p[0], q.p[1], q.p[2], q.r, q.feu, q.chaud, q.suie, q.poussiere, q.age, float(q.id % 4096u), q.coeur, q.vapeur ? 1.f : q.sombre > 0 ? -q.sombre : 0.f});
    std::vector<sm::Braise> b; f.eclats(t, b); for (auto& q : b) mettre(s.braises, {q.a[0], q.a[1], q.a[2], q.r, q.b[0], q.b[1], q.b[2], q.sorte ? -1.f : q.chaud});
    std::vector<sm::Filet> l; f.filets(t, l); for (auto& q : l) mettre(s.filets, {q.a[0], q.a[1], q.a[2], q.ra, q.b[0], q.b[1], q.b[2], q.rb, q.feu, float(q.liquide), q.tas ? 1.f : 0.f, 0});
    std::vector<sm::FoyerFeu> g; f.foyers(t, g); for (auto& q : g) mettre(s.foyers, {q.p[0], q.p[1], q.p[2], q.large, q.taille(), float(q.langues()), q.couche[0], q.couche[2], q.monte, q.part, float(q.id % 4096u), q.sombre});
    std::vector<sm::Lampe> h; f.lampes(t, h); for (auto& q : h) mettre(s.lampes, {q.p[0], q.p[1], q.p[2], q.rayon, q.couleur[0], q.couleur[1], q.couleur[2], q.watts});
    const auto& d = m.debris();
    for (auto& q : d.eclats) if (q.la(t)) { const auto p = q.pose(t); const auto k = q.taille(t); mettre(s.eclats, {p.p[0], p.p[1], p.p[2], k[0], p.q[0], p.q[1], p.q[2], p.q[3], q.couleur[0], q.couleur[1], q.couleur[2], k[1], k[2], float(q.graine & 1023u), q.sang ? 1.f : 0.f, 0}); }
    for (auto& q : d.gerbes) if (t >= q.t0 && t < q.t0 + q.duree) mettre(s.gerbes, {q.p[0], q.p[1], q.p[2], float(t - q.t0), q.axe[0], q.axe[1], q.axe[2], q.ouverture, q.vitesse, q.rayon, q.gros, q.fin, q.vent[0], q.vent[1], q.vent[2], q.duree,
        q.couleur[0], q.couleur[1], q.couleur[2], q.pesanteur, q.poudre[0], q.poudre[1], q.poudre[2], float(q.graine & 4095u)});
    for (auto& q : d.departs) if (t >= q.t0 && t < q.t0 + sm::Depart::DUREE * 1.7) mettre(s.departs, {q.p[0], q.p[1], q.p[2], float((t - q.t0) / sm::Depart::DUREE), q.axe[0], q.axe[1], q.axe[2], q.longueur, q.large, float(q.jets), float(q.graine & 4095u), q.energie});
    // Ce qui vole à cet instant : d'où à où pendant les douze derniers millièmes de seconde.
    const auto& tirs = m.tirs();
    for (size_t i = tirs.size() > 400 ? tirs.size() - 400 : 0; i < tirs.size(); ++i) {
        const auto& q = tirs[i]; if (t < q.depart || t > q.fin + .012 || q.trajet.empty()) continue;
        auto ou = [&](double h, V3& p) { h = std::clamp(h, q.trajet.front().t0, q.trajet.back().t1); for (auto& u : q.trajet) if (h <= u.t1) { const float k = u.t1 > u.t0 ? float(std::clamp((h - u.t0) / (u.t1 - u.t0), 0., 1.)) : 1; for (size_t j = 0; j < 3; ++j) p[j] = u.p0[j] + (u.p1[j] - u.p0[j]) * k; return; } p = q.trajet.back().p1; };
        V3 a{}, z{}; ou(t, a); ou(t - .012, z); if (std::hypot(a[0] - z[0], a[1] - z[1], a[2] - z[2]) < .01f) continue;
        mettre(s.balles, {a[0], a[1], a[2], q.balle.charge > 0 ? 1.f : 0.f, z[0], z[1], z[2], float(t - q.depart)});
    }
}


// Un morceau tranché n'existe dans aucun fichier : la page taille sa forme d'après le plan, puis la garde.
void coupes() {
    const auto& m = jeu->monde; const auto& l = m.grains(); const auto suie = m.feu().suie(m.vue());
    for (size_t g = 0; g < l.size(); ++g) {
        const auto& x = l[g]; if (x.parent < 0) continue;
        float ici = -1; V3 o{};
        if (m.present(int(g))) { ici = float(s.poses.size() / 8); s.poses.resize(s.poses.size() + 8); const auto p = m.poseVue(int(g)); placer(size_t(ici), p, std::floor(suie.lire(suie.roussi, g) * 255) + suie.lire(suie.braise, g) * .99f); o = sm::placer(p, x.centre); }
        const auto& e = m.exemplaires()[size_t(x.exemplaire)]; const auto k = rangs.find(e.actif); if (k == rangs.end()) continue;
        mettre(s.coupes, {float(g), float(x.parent), float(k->second), float(x.morceau), x.coupe.n[0], x.coupe.n[1], x.coupe.n[2], x.coupe.d / e.echelle, float(x.coupe.cote), ici, e.echelle, float(x.exemplaire), o[0], o[1], o[2], 0});
    }
}

// Ce qui est arrivé à chaque objet : ce qu'il en reste d'un seul tenant, où, et ce qui a brûlé.
void objets() {
    const auto& m = jeu->monde; const auto& l = m.grains(); const auto suie = m.feu().suie(m.tete());
    struct Un { float total = 0, la = 0, roussi = 0; int coupes = 0, premier = -1; std::map<int, float> bouts; };
    std::vector<Un> u(m.exemplaires().size());
    for (size_t g = 0; g < l.size(); ++g) {
        const auto& x = l[g]; auto& q = u[size_t(x.exemplaire)];
        if (x.parent < 0) q.total += x.masse; else if (x.coupe.cote > 0) ++q.coupes;
        if (!m.present(int(g))) continue;
        q.la += x.masse; q.roussi += x.masse * suie.lire(suie.roussi, g); q.bouts[m.corps(int(g))] += x.masse; if (q.premier < 0) q.premier = int(g);
    }
    for (size_t e = 0; e < u.size(); ++e) {
        const auto& x = m.exemplaires()[e]; const auto& q = u[e]; const auto k = rangs.find(x.actif); if (k == rangs.end()) continue;
        float gros = 0; int corps = -1; for (auto& [c, masse] : q.bouts) if (masse > gros) { gros = masse; corps = c; }
        V3 c{}, haut{0, 1, 0}; float somme = 0; int un = -1;
        if (corps >= 0) for (size_t g = 0; g < l.size(); ++g) if (l[g].exemplaire == int(e) && m.present(int(g)) && m.corps(int(g)) == corps) { const V3 p = m.positionTete(int(g)); for (size_t i = 0; i < 3; ++i) c[i] += p[i] * l[g].masse; somme += l[g].masse; un = int(g); }
        if (somme > 0) { for (float& v : c) v /= somme; haut = sm::tourner(m.pose(un, m.tete()), V3{0, 1, 0}); }
        const float t = std::max(q.total, 1e-9f);
        mettre(s.objets, {float(e), float(k->second), x.scene ? 1.f : 0.f, q.la / t, gros / t, c[0], c[1], c[2], haut[1], q.la > 0 ? q.roussi / q.la : 1.f, float(q.coupes), float(q.bouts.size()), q.total, x.depart.p[0], x.depart.p[1], x.depart.p[2]});
    }
}
void image() {
    s.poses.clear(); s.corps.clear(); s.tirages.clear(); for (auto* l : {&s.volutes, &s.braises, &s.filets, &s.foyers, &s.lampes, &s.eclats, &s.gerbes, &s.departs, &s.balles, &s.coupes, &s.objets}) l->clear();
    const auto& m = jeu->monde; const auto suie = m.feu().suie(m.vue());
    for (size_t e = 0; e < m.exemplaires().size(); ++e) exemplaire(e, jeu->oeil, jeu->focale, suie);
    coupes(); effets(); objets();
}
template <class T> void ligne(size_t& k, const std::vector<T>& l) { table[k++] = uint32_t(uintptr_t(l.data())); table[k++] = uint32_t(l.size()); }

// Le lieu, une fois pour toutes : deux grilles de hauteurs, l'herbe, ce qui est posé dessus et les murs pierre à pierre.
std::vector<float> places, murs; std::vector<uint32_t> faces; std::vector<float> grilles;
void lieu() {
    const auto& d = *jeu->lieu->decor; places.clear(); murs.clear(); faces.clear(); grilles.clear();
    for (const auto* r : {&d.pres, &d.loin, &d.pousse}) mettre(grilles, {float(r->n), r->pas, r->x0, r->z0, r->trou, r->haut});
    mettre(grilles, {d.route.a, d.route.l, d.route.p, d.route.b, d.route.m, d.route.q, d.route.c, d.route.demi, d.couche[0], d.couche[1], d.couche[2]});
    std::map<int, poses::Forme> formes;
    for (const auto& o : d.objets) {
        const auto& m = d.modeles[size_t(o.modele)]; const float genre = m.actif == "arbre" ? 0.f : m.actif == "rocher" ? 1.f : 2.f;
        if (genre < 2) { mettre(places, {o.pose.p[0], o.pose.p[1], o.pose.p[2], o.echelle, o.pose.q[0], o.pose.q[1], o.pose.q[2], o.pose.q[3], genre}); continue; }
        auto [f, neuf] = formes.try_emplace(o.modele); if (neuf) f->second = poses::mur(d, m, false); if (f->second.s.empty() && neuf) f->second = poses::mur(d, m, true);
        const uint32_t base = uint32_t(murs.size() / 10);
        for (auto& q : f->second.s) { const V3 p = sm::placer(o.pose, V3{q.p[0] * o.echelle, q.p[1] * o.echelle, q.p[2] * o.echelle}), n = sm::tourner(o.pose, V3{q.n[0], q.n[1], q.n[2]}); mettre(murs, {p[0], p[1], p[2], n[0], n[1], n[2], q.couleur[0], q.couleur[1], q.couleur[2], q.creux}); }
        for (uint32_t i : f->second.i) faces.push_back(base + i);
    }
}
}

// `liste` : les objets de la scène, séparés par des espaces ; ils portent ensuite leur rang.
PONT int at_ouvrir(const char* ou, const char* liste) {
    sm::Simulation::gore = 0; jeu.reset(); jeu = std::make_unique<Etabli>(); noms.clear(); rangs.clear(); std::wstring e;
    auto charger = [&](const std::string& n, bool physique) { auto o = chargerObjet(ou, n, e, physique); if (!o) { erreur = n + " : " + utf8(e); return false; } rangs[&o->actif] = int(noms.size()); noms.push_back(n); jeu->objets.push_back(std::move(o)); return true; };
    std::string l = liste; for (size_t i = 0; i < l.size();) { const size_t j = std::min(l.find(' ', i), l.size()); if (!charger(l.substr(i, j - i), true)) return 0; i = j + 1; }
    const size_t n = noms.size(); if (!charger("rocher", false) || !charger("arbre", false)) return 0;
    jeu->lieu = ep::vallee(&jeu->objets[n]->actif, &jeu->objets[n + 1]->actif); if (!jeu->lieu) { erreur = "lieu"; return 0; }
    auto& m = jeu->monde; m.decor(jeu->lieu->decor); m.sol(sm::herbe()); m.hauteurHerbe(0); m.souffler(1.2f, 70, .4f);
    lieu(); image(); return 1;
}
PONT const char* at_erreur() { return erreur.c_str(); }
PONT const char* at_objet(int k) { return k >= 0 && size_t(k) < noms.size() ? noms[size_t(k)].c_str() : ""; }

// MARK: la scène
PONT void at_vider() { jeu->son.son.taire(); jeu->monde.lacher(); jeu->monde.vider(); jeu->monde.gravite(9.81f); }
// Poser à un endroit exact, ou par-dessus ce qui s'y trouve. Rend le rang de l'exemplaire.
PONT int at_poser(int objet, float x, float y, float z, float lacet, int dessus) {
    if (objet < 0 || size_t(objet) + 2 >= noms.size()) return -1;
    auto& m = jeu->monde; const auto& o = jeu->objets[size_t(objet)]; sm::Pose p; p.p = {x, y, z};
    if (dessus) p = m.placeLibre(*o->type, p.p);
    const float a = p.q[1], b = p.q[3], c = std::sin(lacet / 2), d = std::cos(lacet / 2); p.q = {0, a * d + b * c, 0, b * d - a * c};
    return m.ajouter(o->type, p, 1, !dessus);
}
PONT void at_remettre() { jeu->son.son.taire(); jeu->monde.lacher(); jeu->monde.remettre(); image(); }

// MARK: les gestes. Chacun part de l'œil, le long d'un rayon.
namespace { float loin = 0; }
PONT int at_viser(float ox, float oy, float oz, float dx, float dy, float dz) { auto& m = jeu->monde; m.allerA(m.tete()); loin = -1; const int g = m.viser({ox, oy, oz}, {dx, dy, dz}, loin); return g; }
PONT float at_distance() { return loin; }
// Ce qui se trouve derrière l'objet en main, le long du regard : la distance, ou -1 s'il n'y a que le sol et le ciel.
PONT float at_derriere(int main, float ox, float oy, float oz, float dx, float dy, float dz, float jusque) {
    auto& m = jeu->monde; const auto& l = m.grains(); float t = 0;
    for (int i = 0; i < 24 && t < jusque; ++i) { float d = -1; const int g = m.viser({ox + dx * t, oy + dy * t, oz + dz * t}, {dx, dy, dz}, d, nullptr, nullptr, false); if (g < 0 || t + d > jusque) return -1; if (l[size_t(g)].exemplaire != main) return t + d; t += d + .04f; }
    return -1;
}
PONT int at_exemplaire(int g) { const auto& l = jeu->monde.grains(); return g >= 0 && size_t(g) < l.size() ? l[size_t(g)].exemplaire : -1; }
PONT void at_attraper(int g, float x, float y, float z) { jeu->monde.attraper(g, {x, y, z}); }
PONT void at_tenir(float x, float y, float z) { if (jeu->monde.tenu()) jeu->monde.tenir({x, std::max(y, .01f), z}); }
PONT void at_lacher() { jeu->monde.lacher(); }
PONT int at_tenu() { return jeu->monde.tenu(); }
PONT void at_cogner(int g, float x, float y, float z, float dx, float dy, float dz, float masse, float vitesse) { auto& m = jeu->monde; m.cogner(g, {x, y, z}, {dx, dy, dz}, masse > 0 ? masse : m.marteau(g), vitesse); }
PONT void at_allumer(float x, float y, float z) { jeu->monde.allumer({x, y, z}); }
PONT void at_exploser(float x, float y, float z, float joules) { jeu->monde.exploser({x, y, z}, joules); }
// La lame donne `energie` joules le long du trait : une pastèque s'ouvre, un plateau de table ne garde qu'une entaille.
PONT float at_resistance(float ox, float oy, float oz, float ax, float ay, float az, float bx, float by, float bz) { return float(jeu->monde.resistance({ox, oy, oz}, {ax, ay, az}, {bx, by, bz})); }
PONT int at_couper(float ox, float oy, float oz, float ax, float ay, float az, float bx, float by, float bz, float energie) { return jeu->monde.couper({ox, oy, oz}, {ax, ay, az}, {bx, by, bz}, energie); }
PONT float at_tirer(float ox, float oy, float oz, float dx, float dy, float dz, int munition) { auto& m = jeu->monde; m.allerA(m.tete()); const auto& l = sm::munitions(); const auto& t = m.tirer({ox, oy, oz}, {dx, dy, dz}, l[size_t(std::clamp(munition, 0, int(l.size()) - 1))]); return t.touche ? 1.f : 0.f; }
PONT void at_effacer(int g) { jeu->monde.effacer(g, sm::Part::Objet); }
PONT void at_gravite(float g) { jeu->monde.gravite(g); }

// MARK: le temps
PONT void at_regard(float ox, float oy, float oz, float fx, float fy, float fz, float focale) { jeu->oeil = {ox, oy, oz}; jeu->avant = {fx, fy, fz}; jeu->focale = focale; }
PONT void at_avancer(float dt, float allure) {
    auto& j = *jeu; if (dt > 0 && allure > 0) j.monde.avancer(std::min(dt, .1f) * allure, std::clamp(dt * 600., 8., 24.));
    if (j.son.sortie.ouverte()) j.son.image(j.monde, j.oeil, {j.oeil[0] + j.avant[0], j.oeil[1] + j.avant[1], j.oeil[2] + j.avant[2]}, dt, allure, allure == 0);
    image();
}
PONT double at_heure() { return jeu->monde.tete(); }
PONT int at_eveilles() { return jeu->monde.eveilles(); }
// Adresse puis nombre d'éléments de chaque tableau, dans cet ordre.
PONT const uint32_t* at_image() { size_t k = 0; ligne(k, s.poses); ligne(k, s.corps); ligne(k, s.tirages); for (auto* l : {&s.volutes, &s.braises, &s.filets, &s.foyers, &s.lampes, &s.eclats, &s.gerbes, &s.departs, &s.balles, &s.coupes, &s.objets}) ligne(k, *l); return table.data(); }
PONT const uint32_t* at_lieu() { const auto& d = *jeu->lieu->decor; size_t k = 0; ligne(k, grilles); ligne(k, d.pres.h); ligne(k, d.loin.h); ligne(k, d.pousse.h); ligne(k, places); ligne(k, murs); ligne(k, faces); return table.data(); }
PONT void at_son(int oui) { if (oui) jeu->son.sortie.ouvrir(); else { jeu->son.sortie.fermer(); jeu->son.finir(); } }
PONT void at_volume(float v) { jeu->son.son.volume(v); }
PONT float* at_rendre(int n) { n = std::min(n, int(gauche.size())); jeu->son.son.rendre(gauche.data(), droite.data(), n); return gauche.data(); }
PONT float* at_droite() { return droite.data(); }
