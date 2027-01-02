// Entre la partie et la page : ce qui se voit à cette image, rangé en tableaux que la carte graphique prend tels quels.
#include "calcul/Convoi.hpp"
#include "Feu.hpp"
#include "Eclats.hpp"
#include "Peau.hpp"
#include "moteur/Poses.hpp"
#include <emscripten.h>
#include <cmath>
#include <cstdio>
#define PONT extern "C" EMSCRIPTEN_KEEPALIVE

namespace {
using namespace ricochet;
using sm::V3;
std::unique_ptr<Convoi> jeu;
std::vector<std::string> noms;                      // le rang d'un objet, ici et dans la page
std::map<const sm::Actif*, int> rangs;
std::string erreur, etat;
struct Plage { uint32_t debut, nombre; };
struct Sortie {                                     // refait à chaque image
    std::vector<float> poses;                       // deux fois quatre nombres par partie : rotation, puis place et roussi
    std::vector<float> corps;                       // par exemplaire, CORPS nombres
    std::vector<uint32_t> tirages;                  // début et nombre d'indices
    std::vector<float> volutes, braises, filets, foyers, lampes, eclats, gerbes, departs, balles;
} s;
constexpr int CORPS = 12;
std::vector<float> gauche(8192), droite(8192);
std::vector<uint32_t> table(64);

std::string utf8(const std::wstring& w) {
    std::string r;
    for (wchar_t c : w) { const uint32_t u = uint32_t(c); if (u < 0x80) r += char(u); else if (u < 0x800) { r += char(0xC0 | u >> 6); r += char(0x80 | (u & 63)); } else { r += char(0xE0 | u >> 12); r += char(0x80 | (u >> 6 & 63)); r += char(0x80 | (u & 63)); } }
    return r;
}
std::string cite(const std::string& t) { std::string r = "\""; for (char c : t) { if (c == '"' || c == '\\') r += '\\'; if (uint8_t(c) >= 32) r += c; } return r + "\""; }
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
    const auto& m = jeu->monde(); const auto& x = m.exemplaires()[e]; const auto& a = *x.actif;
    const auto k = rangs.find(&a); if (k == rangs.end() || a.pieces.empty()) return;
    const V3 c = m.centre(x.premierGrain); const float d = std::hypot(c[0] - oeil[0], c[1] - oeil[1], c[2] - oeil[2]) / focale;
    const size_t niveau = d < 7 ? 0 : d < 26 ? 1 : 2, premier = s.tirages.size(), base = s.poses.size() / 8, np = a.pieces.size();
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
    float os = -1;
    if (a.peau) {
        std::vector<sm::Pose> l;
        for (int i = 0; i < sm::SEGMENTS_CORPS; ++i) { auto p = m.poseVue(x.premierGrain + i); for (float& q : p.p) q /= x.echelle; l.push_back(p); }
        m.toile(int(e), l);
        os = float(s.poses.size() / 8); s.poses.resize(s.poses.size() + l.size() * 8);
        for (size_t i = 0; i < l.size(); ++i) placer(size_t(os) + i, l[i], 0);
    }
    const V3 milieu{(bas[0] + haut[0]) / 2, (bas[1] + haut[1]) / 2, (bas[2] + haut[2]) / 2};
    mettre(s.corps, {float(k->second), float(base), os, x.echelle, float(premier / 2), float((s.tirages.size() - premier) / 2), milieu[0], milieu[1], milieu[2],
        std::hypot(haut[0] - bas[0], haut[1] - bas[1], haut[2] - bas[2]) / 2 + .6f, 0, float(e)});
}

// Ses bras et son arme, devant l'œil.
void mains() {
    if (!jeu->enMain()) return;
    const auto& b = jeu->bras(); const V3 av = jeu->avance(); auto avancer = [&](sm::Pose p) { for (size_t i = 0; i < 3; ++i) p.p[i] += av[i]; return p; };
    auto finir = [&](int objet, size_t base, float os, size_t premier) {
        if (s.tirages.size() > premier) mettre(s.corps, {float(objet), float(base), os, 1, float(premier / 2), float((s.tirages.size() - premier) / 2), 0, 0, 0, 1e6f, 1, -1}); };
    {
        const auto& o = jeu->objets().at("soldat")->actif; const size_t base = s.poses.size() / 8, premier = s.tirages.size(), np = o.pieces.size();
        s.poses.resize((base + np + o.morceaux.size()) * 8);
        for (size_t i = 0; i < b.os().size() && i < o.morceaux.size(); ++i) placer(base + np + i, avancer(b.os()[i]), 0);
        const size_t os = s.poses.size() / 8, n = size_t(sm::SEGMENTS_CORPS); s.poses.resize((os + n + b.menus().size()) * 8);
        for (size_t i = 0; i < n; ++i) placer(os + i, avancer(b.os()[i]), 0);
        for (size_t i = 0; i < b.menus().size(); ++i) placer(os + n + i, avancer(b.menus()[i]), 0);
        for (int q : b.montres()) tirer(premier, plage(o.morceaux[size_t(q)].maillage));
        finir(rangs.at(&o), base, float(os), premier);
    }
    const auto& noeud = jeu->arme(); const auto& o = jeu->objets().at(noeud)->actif; const size_t base = s.poses.size() / 8, premier = s.tirages.size();
    s.poses.resize((base + o.pieces.size() + o.morceaux.size()) * 8);
    for (size_t p = 0; p < o.pieces.size(); ++p) {
        const auto& piece = o.pieces[p]; if (!b.porte(piece.id) || piece.niveaux.empty()) continue;
        placer(base + p, avancer(sm::composer(b.arme(), b.piece(piece.id))), 0); tirer(premier, plage(piece.niveaux[0]));
    }
    finir(rangs.at(&o), base, -1, premier);
}

void effets() {
    const auto& m = jeu->monde(); const auto& f = m.feu(); const double t = m.vue();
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

void ecran() {
    const auto& v = jeu->vue(); const double t = jeu->monde().vue(); char b[1024];
    std::snprintf(b, sizeof b, "{\"phase\":%d,\"oeil\":[%.5f,%.5f,%.5f],\"vers\":[%.6f,%.6f,%.6f],\"focale\":%.4f,\"visee\":%.3f,\"grossi\":%.3f,\"distance\":%.1f,\"arme\":%d,\"armes\":%d,\"chargeur\":%d,\"balles\":%d,\"reserve\":%d,\"vie\":%.3f,\"souffle\":%.3f,\"segments\":%d,\"soins\":%d,\"soin\":%.3f,"
        "\"ennemis\":%d,\"vehicules\":%d,\"alerte\":%.3f,\"duree\":%.2f,\"tirs\":%d,\"touches\":%d,\"tetes\":%d,\"loin\":%.1f,\"portes\":%d,\"portesTete\":%d,\"tues\":%d,\"reglage\":%.1f,\"derive\":%.2f,\"jumelles\":%d,\"lunette\":%d,\"cible\":%d,\"recharge\":%d,\"aplati\":%d,\"t\":%.4f",
        int(v.phase), v.oeil[0], v.oeil[1], v.oeil[2], v.direction[0], v.direction[1], v.direction[2], v.focale, v.visee, v.grossissement, v.distance, v.arme, v.nombreArmes, v.chargeur, v.balles, v.reserve, v.vie, v.souffle, v.segments, v.soins, v.soin,
        v.ennemis, v.vehicules, v.alerte, v.duree, v.tirs, v.touches, v.tetes, v.plusLoin, v.portes, v.portesTete, v.tues, v.reglage, v.derive, v.jumelles, v.lunette, v.surEnnemi, v.recharge, v.aplati, t);
    etat = b; etat += ",\"objet\":" + cite(jeu->arme()) + ",\"fin\":" + cite(v.fin) + ",\"recus\":[";
    bool un = false; for (auto& q : v.recus) if (t - q.quand < 1.5) { std::snprintf(b, sizeof b, "%s[%.2f,%.2f,%.2f,%.3f,%d]", un ? "," : "", q.depuis[0], q.depuis[1], q.depuis[2], t - q.quand, q.touche); etat += b; un = true; }
    etat += "],\"guets\":["; un = false; for (auto& q : v.guets) { std::snprintf(b, sizeof b, "%s[%.2f,%.2f,%.2f,%.3f,%d]", un ? "," : "", q.ou[0], q.ou[1], q.ou[2], q.jauge, q.vu); etat += b; un = true; }
    etat += "],\"attaquants\":["; un = false; for (auto& q : v.attaquants) { std::snprintf(b, sizeof b, "%s[%.2f,%.2f,%.2f]", un ? "," : "", q.ou[0], q.ou[1], q.ou[2]); etat += b; un = true; }
    etat += "]}";
}
void image() {
    s.poses.clear(); s.corps.clear(); s.tirages.clear(); for (auto* l : {&s.volutes, &s.braises, &s.filets, &s.foyers, &s.lampes, &s.eclats, &s.gerbes, &s.departs, &s.balles}) l->clear();
    const auto& m = jeu->monde(); const auto& v = jeu->vue(); const auto suie = m.feu().suie(m.vue());
    for (size_t e = 0; e < m.exemplaires().size(); ++e) exemplaire(e, v.oeil, v.focale, suie);
    mains(); effets(); ecran();
}
template <class T> void ligne(size_t& k, const std::vector<T>& l) { table[k++] = uint32_t(uintptr_t(l.data())); table[k++] = uint32_t(l.size()); }

// Le lieu, une fois pour toutes : deux grilles de hauteurs, l'herbe, ce qui est posé dessus et les murs pierre à pierre.
std::vector<float> places, murs; std::vector<uint32_t> faces; std::vector<float> grilles;
void lieu() {
    const auto& d = jeu->decor(); places.clear(); murs.clear(); faces.clear(); grilles.clear();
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

PONT int cv_ouvrir(const char* ou, const char* taille) {
    sm::Simulation::gore = 0;                       // ni membre perdu ni sang
    std::wstring e; jeu.reset(); jeu = Convoi::ouvrir(ou, taille, e); erreur = utf8(e); if (!jeu) return 0;
    noms.clear(); rangs.clear(); for (auto& [n, o] : jeu->objets()) { rangs[&o->actif] = int(noms.size()); noms.push_back(n); }
    lieu(); image(); return 1;
}
PONT const char* cv_erreur() { return erreur.c_str(); }
PONT const char* cv_objet(int k) { return k >= 0 && size_t(k) < noms.size() ? noms[size_t(k)].c_str() : ""; }
PONT const char* cv_ecran() { return etat.c_str(); }
PONT void cv_avancer(float dt, const float* c) {
    CommandesConvoi k; k.dx = c[0]; k.dy = c[1]; k.avant = c[2]; k.cote = c[3]; k.courir = c[4] > 0; k.viser = c[5] > 0; k.tirer = c[6] > 0; k.jumelles = c[7] > 0;
    k.sauter = c[8] > 0; k.baisser = c[9] > 0; k.allonger = c[10] > 0; k.recharger = c[11] > 0; k.soigner = c[12] > 0; k.arme = int(c[13]); k.suivante = int(c[14]); k.zoom = c[15]; k.hauteur = int(c[16]); k.lateral = int(c[17]);
    jeu->avancer(dt, k); image();
}
PONT void cv_rejouer(int graine) { jeu->rejouer(uint64_t(graine)); image(); }
// Adresse puis nombre d'éléments de chaque tableau, dans cet ordre.
PONT const uint32_t* cv_image() { size_t k = 0; ligne(k, s.poses); ligne(k, s.corps); ligne(k, s.tirages); for (auto* l : {&s.volutes, &s.braises, &s.filets, &s.foyers, &s.lampes, &s.eclats, &s.gerbes, &s.departs, &s.balles}) ligne(k, *l); return table.data(); }
PONT const uint32_t* cv_lieu() { const auto& d = jeu->decor(); size_t k = 0; ligne(k, grilles); ligne(k, d.pres.h); ligne(k, d.loin.h); ligne(k, d.pousse.h); ligne(k, places); ligne(k, murs); ligne(k, faces); return table.data(); }
PONT void cv_son(int oui) { jeu->son(oui != 0); }
PONT void cv_volume(float v) { jeu->voix().volume(v); }
PONT float* cv_rendre(int n) { n = std::min(n, int(gauche.size())); jeu->voix().rendre(gauche.data(), droite.data(), n); return gauche.data(); }
PONT float* cv_droite() { return droite.data(); }
