// Le corps du joueur : marcher, souffler, éclairer, agir, et les portes.
#include "Partie.hpp"
namespace traque {
using namespace reglage;
namespace {
float sol(const std::string& m) { return m == "tapis" ? .35f : m == "terre" ? .6f : m == "carrelage" ? 1.15f : m == "gravier" ? 1.8f : 1.f; }
float segment(P3 p, P3 a, P3 b) { const float dx = b.x - a.x, dy = b.y - a.y, t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / std::max(1e-6f, dx * dx + dy * dy), 0.f, 1.f); return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy); }
}
bool Partie::passeJoueur(P3 de, P3 a) const {
    if (!lieu.marche.tient(a.x, a.y, de.z)) return false;
    for (size_t i = 0; i < lieu.portes.size(); ++i) if (e.portes[i].part < .6f) { const auto& q = lieu.portes[i]; if (plat(a, q.milieu) > q.largeur) continue; const float d = segment(a, q.a, q.b); if (d < .24f && d < segment(de, q.a, q.b)) return false; }
    for (size_t i = 0; i < lieu.mobiles.size(); ++i) { const float r = lieu.mobiles[i].rayon; if (r <= 0 || !e.mobiles[i].visible) continue; const float d = plat(a, e.mobiles[i].p); if (d < r + .2f && d < plat(de, e.mobiles[i].p)) return false; }
    if (const float d = plat(de, e.r.p); e.r.present && d > .3f && plat(a, e.r.p) < TOUCHE && plat(a, e.r.p) < d) return false;   // s'il nous traverse, on peut toujours ressortir
    return true;
}

void Partie::marcher(const Entrees& n, float dt) {
    e.cap = n.cap; e.site = std::clamp(n.site, -1.4f, 1.4f);   // le regard suit la main dans l'image même
    const float l = std::hypot(n.avant, n.cote), part = std::min(1.f, l); const bool bas = n.accroupi, court = n.court && !bas && part > .5f;
    const float va = bas ? ACCROUPI * part : court ? COURSE : MARCHE * part, k = 1 - std::exp(-dt * 9); P3 veut{};
    if (l > .02f) veut = P3{std::cos(e.cap) * n.avant + std::sin(e.cap) * n.cote, std::sin(e.cap) * n.avant - std::cos(e.cap) * n.cote, 0} * (va / l);
    e.vitesse = e.vitesse + (veut - e.vitesse) * k; if (l <= .02f && std::hypot(e.vitesse.x, e.vitesse.y) < .02f) e.vitesse = {};
    const P3 avant = e.corps; const int pas = std::max(1, int(std::ceil(std::hypot(e.vitesse.x, e.vitesse.y) * dt / .05f)));
    for (int i = 0; i < pas; ++i) {
        const float dx = e.vitesse.x * dt / pas, dy = e.vitesse.y * dt / pas; if (dx == 0 && dy == 0) break;
        const P3 c = e.corps; if (passeJoueur(c, {c.x + dx, c.y + dy, c.z})) e.corps.x += dx, e.corps.y += dy;
        else if (std::abs(dx) > 1e-6f && passeJoueur(c, {c.x + dx, c.y, c.z})) e.corps.x += dx, e.vitesse.y = 0;
        else if (std::abs(dy) > 1e-6f && passeJoueur(c, {c.x, c.y + dy, c.z})) e.corps.y += dy, e.vitesse.x = 0;
        else { e.vitesse = {}; break; }
        e.corps.z = lieu.marche.sol.douce(e.corps.x, e.corps.y);
    }
    e.taille += ((bas ? 1.f : 1.62f) - e.taille) * (1 - std::exp(-dt * 8)); e.yeux += (e.corps.z + e.taille - e.yeux) * (1 - std::exp(-dt * 10));
    const float fait = plat(avant, e.corps), v = dt > 0 ? fait / dt : 0; e.essouffle = court && v > 2 ? std::min(1.f, e.essouffle + dt / 6) : std::max(0.f, e.essouffle - dt / 9);
    const float foulee = bas ? .5f : v < 1 ? .55f : v < 2.2f ? .72f : 1.05f; e.enjambee += fait / foulee; if (v < .05f) e.enjambee = std::max(0.f, std::min(e.enjambee, .5f));   // le premier pas s'entend tôt
    if (e.enjambee >= 1) {
        e.enjambee -= std::floor(e.enjambee); e.gauche = !e.gauche; const std::string& m = lieu.matiere(e.corps);
        const float portee = sol(m) * (bas ? PORTEE_ACCROUPI : v < 1 ? PORTEE_LENT : v < 2.2f ? PORTEE_MARCHE : PORTEE_COURSE), force = bas ? .18f : v < 1 ? .28f : v < 2.2f ? .55f : 1;
        sonner("pas", m, e.corps, force); entendre(e.corps, portee, true); for (auto& q : e.echos) q.file.push_back({recit.listes[size_t(q.liste)][size_t(q.i)].retard, force, m});
    }
}

void Partie::souffler(const Entrees& n, float dt) {
    e.reprise = std::max(0.f, e.reprise - dt); const bool veut = n.souffle && e.reprise <= 0 && e.air > 0 && !e.saoule; if (!n.souffle) e.saoule = false;
    if (veut) { e.retient = true; e.air -= dt / (RETENIR * (1 - .25f * e.peur) * (1 - .4f * e.essouffle)); }
    if (e.retient && (!veut || e.air <= 0)) {   // vidé, on reprend bruyamment et l'on ne peut pas recommencer tout de suite
        const bool vide = e.air <= 0; e.retient = false; if (vide || e.air < .35f) { const float p = vide ? SOUFFLE_REPRIS : SOUFFLE_COURT; sonner("souffle-repris", "", oeil(), vide ? 1 : .5f); entendre(oeil(), p, true); for (auto& q : e.echos) q.file.push_back({recit.listes[size_t(q.liste)][size_t(q.i)].retard, .5f, "souffle"}); }
        if (vide) e.air = 0, e.reprise = 3, e.saoule = true;
    }
    if (!e.retient) e.air = std::min(1.f, e.air + dt / REPRENDRE);
    if (e.retient) { sonner("souffle-retenu", "", oeil(), 1 - std::max(0.f, e.air), 3); return; }
    const float f = std::min(1.f, .25f + .4f * e.peur + .6f * e.essouffle); sonner("souffle", "", oeil(), f, 2); e.tSouffle += dt; if (e.tSouffle < .4f) return;
    e.tSouffle = 0; bool cache = false; if (n.accroupi) for (auto& p : lieu.places) cache |= p.est("cache") && plat(p.p, e.corps) < p.rayon;
    entendre(oeil(), (SOUFFLE + SOUFFLE_PEUR * e.peur + SOUFFLE_COURSE * e.essouffle) * (cache ? .5f : 1), true);
}

void Partie::eclairer(const Entrees& n, float dt) {
    const auto& t = lieu.mobiles; const bool main = e.lampeTenue && n.manivelle; bool seule = false;
    if (!e.lampeTenue && e.posee && recit.lampeMobile >= 0) { e.poseeT += dt; if (e.poseeReste > 0 && (e.poseeReste -= dt) <= 0) e.posee = false; else seule = true; }
    const float but = main ? 1 : seule ? std::min(1.f, e.poseeT / std::max(.05f, e.poseeEn)) : 0; e.elan = seule ? but : vers(e.elan, but, dt * (main ? 5.f : 3.f));
    e.manivelle = std::fmod(e.manivelle + e.elan * dt * 2 * PI * 1.5f, 2 * PI); if (main) e.tourne += dt;
    e.lampe = std::clamp(e.lampe + dt * (e.elan > .3f ? e.elan / LAMPE_CHARGE : 0) - dt / LAMPE_TIENT, 0.f, 1.f); if (!e.lampeTenue && recit.lampeMobile < 0) e.lampe = 0;
    if (e.elan < .05f) { e.tManivelle = .5f; return; }
    const P3 p = e.lampeTenue ? oeil() + P3{std::cos(e.cap) * .3f, std::sin(e.cap) * .3f, -.35f} : recit.lampeMobile >= 0 && size_t(recit.lampeMobile) < t.size() ? e.mobiles[size_t(recit.lampeMobile)].p : oeil();
    sonner("manivelle", "", p, e.elan, e.lampeTenue ? 1 : 8); if ((e.tManivelle += dt) >= .5f) { e.tManivelle = 0; if (e.lampeTenue) entendre(e.corps, PORTEE_MANIVELLE * e.elan, true); }
}

/// Le geste, l'objet ou la porte qu'on regarde le mieux parmi ceux à portée de main.
void Partie::viser() {
    vise = {}; if (e.geste >= 0 || saisie >= 0 || e.fini) return;
    const P3 o = oeil(), f{std::cos(e.site) * std::cos(e.cap), std::cos(e.site) * std::sin(e.cap), std::sin(e.site)}; float mieux = 1e9f;
    auto note = [&](P3 p, float limite, float& r) { const P3 d = p - o; const float l = Promenade::norme(d), a = l < .3f ? 0 : std::acos(std::clamp((d.x * f.x + d.y * f.y + d.z * f.z) / l, -1.f, 1.f)); r = a + .12f * l; return a < limite; };
    auto droit = [&](P3 p) { return lieu.droit(o, p, e.portes); };
    auto proposer = [&](Vise v, float r) { if (r < mieux) mieux = r, vise = std::move(v); };
    auto hauteur = [&](P3 p) { return P3{p.x, p.y, p.z < e.corps.z + .3f ? std::clamp(o.z + std::tan(e.site) * plat(o, p), p.z, p.z + 1.1f) : p.z}; };   // une chose posée au sol se regarde sur toute sa hauteur
    for (size_t i = 0; i < recit.gestes.size(); ++i) {
        const auto& g = recit.gestes[i]; if (g.fois && e.faitsGestes[i] >= g.fois) continue;
        P3 p; float r, bonus = 0; const Cible c = g.ou;
        if (c.genre == Cible::Place) { const auto& q = lieu.places[size_t(c.i)]; if (std::abs(q.p.z - e.corps.z) > 1 || (plat(q.p, e.corps) > q.rayon && plat(q.vise, e.corps) > 1.3f)) continue; p = q.vise; if (plat(p, e.corps) < .35f && std::abs(p.z - o.z) < 1) p = o + f; }
        else if (c.genre == Cible::Mobile) { if (!e.mobiles[size_t(c.i)].visible || plat(e.mobiles[size_t(c.i)].p, e.corps) > 1.6f) continue; p = hauteur(e.mobiles[size_t(c.i)].p); }
        else { const auto& q = lieu.portes[size_t(c.i)]; if (plat(q.milieu, e.corps) > 1.5f) continue; p = hauteur(q.milieu); bonus = .6f; }
        if (!note(p, 40 * RAD, r) || r - bonus >= mieux) continue;
        const bool ok = vrai(g.si); if ((!ok && g.refus < 0) || (c.genre != Cible::Porte && !droit(p))) continue;
        proposer({Vise::Geste, int(i), !ok, g.verbe}, r - bonus);
    }
    for (size_t i = 0; i < recit.objets.size(); ++i) {
        const auto& g = recit.objets[i]; const auto& m = e.mobiles[size_t(g.mobile)]; float r; if (!m.visible || tient(int(i)) || plat(m.p, e.corps) > 1.6f || std::abs(m.p.z - e.corps.z) > 2.2f) continue;
        if (const P3 p = hauteur(m.p); note(p, 40 * RAD, r) && r < mieux && vrai(g.si) && droit(p)) proposer({Vise::Objet, int(i), false, g.verbe}, r);
    }
    for (size_t i = 0; i < lieu.portes.size(); ++i) {
        const auto& q = lieu.portes[i]; const auto& d = e.portes[i]; float r; if (plat(q.milieu, e.corps) > 1.5f || std::abs(q.p.z - e.corps.z) > 1.2f) continue;
        const float c = q.cap + q.ouvre * d.part; const P3 battant = q.a + P3{std::cos(c), std::sin(c), 0} * (q.largeur * .55f); float r2;
        const bool a = note(hauteur(q.milieu), 42 * RAD, r), b = d.part > .3f && note(hauteur(battant), 42 * RAD, r2); if (!a && !b) continue;
        if (b && (!a || r2 < r)) r = r2;
        auto k = recit.cles.find(int(i)); const bool cle = d.verrou && k != recit.cles.end() && tient(k->second); proposer({Vise::Porte, int(i), false, d.part >= .6f ? "Fermer" : cle ? "Déverrouiller" : "Ouvrir"}, r + .05f);
    }
}

void Partie::ouvrir(int i, float part, float en, bool claque, bool muet) { auto& d = e.portes[size_t(i)]; d.but = part; d.vite = 1 / std::max(.05f, en); d.claque = claque; d.muet = muet; if (part > 0) d.verrou = false; if (part > 0 && d.part <= 0 && !muet) sonner("poignee", "bois", lieu.portes[size_t(i)].milieu + P3{0, 0, 1}, claque ? 1 : .5f); }

void Partie::agir(const Entrees& n, float dt) {
    if (e.geste >= 0) {   // un geste long tient tout seul tant qu'on ne bouge pas
        const auto& g = recit.gestes[size_t(e.geste)]; const P3 p = position(g.ou) + P3{0, 0, g.ou.genre == Cible::Place ? 0.f : .8f}; e.gesteT += dt;
        if (plat(e.corps, e.gesteP) > .12f) { e.geste = -1; return; }
        if (!g.recette.empty()) { sonner(g.recette, g.matiere, p, 1, 300); if ((e.gesteBruit += dt) >= .5f) e.gesteBruit = 0, entendre(e.corps, g.portee, true); }
        if (e.gesteT >= g.duree) { const int i = e.geste; e.geste = -1; ++e.faitsGestes[size_t(i)]; arrive(Fait::Geste, i); lancer(g.actes); }
        return;
    }
    if (e.porte >= 0) {   // la porte qu'on accompagne de la main
        auto& d = e.portes[size_t(e.porte)]; e.porteT += dt; const bool loin = plat(lieu.portes[size_t(e.porte)].milieu, e.corps) > 1.8f, finie = d.part == d.but;
        if (!n.tenir || loin || finie) { if (!finie) { if (e.porteT < .3f) d.vite = 1 / .9f, entendre(lieu.portes[size_t(e.porte)].milieu, PORTE_NORMALE, true); else d.but = d.part; } e.porte = -1; }
    }
    if (!n.agir || vise.genre == Vise::Rien) return;
    const int i = vise.i;
    if (vise.genre == Vise::Geste) {
        const auto& g = recit.gestes[size_t(i)]; if (vise.refus) { lancer(g.refus); return; }
        if (g.duree > 0) { e.geste = i; e.gesteT = 0; e.gesteBruit = .5f; e.gesteP = e.corps; return; }
        if (!g.recette.empty()) sonner(g.recette, g.matiere, position(g.ou), 1), entendre(e.corps, g.portee, true);
        ++e.faitsGestes[size_t(i)]; arrive(Fait::Geste, i); lancer(g.actes);
    } else if (vise.genre == Vise::Objet) {
        const auto& o = recit.objets[size_t(i)]; auto& m = e.mobiles[size_t(o.mobile)]; m.visible = false; m.attend = false; e.mains.push_back(i); entendre(e.corps, PRENDRE, true); arrive(Fait::Objet, i); lancer(o.actes);
    } else {
        auto& d = e.portes[size_t(i)]; const P3 p = lieu.portes[size_t(i)].milieu + P3{0, 0, 1};
        if (d.verrou) {
            auto k = recit.cles.find(i); if (k != recit.cles.end() && tient(k->second)) { d.verrou = false; sonner("loquet", "metal", p, 1); entendre(p, POIGNEE, true); return; }
            ++d.essais; sonner("poignee", "metal", p, 1); entendre(p, POIGNEE, true); return;
        }
        const float but = d.part >= .6f ? 0.f : 1.f;
        if (n.court) ouvrir(i, but, .22f, true, false), entendre(p, PORTE_BRUSQUE, true);
        else ouvrir(i, but, 2.8f, false, false), entendre(p, PORTE_DOUCE, true), e.porte = i, e.porteT = 0;
    }
}

void Partie::battants(float dt) {
    for (size_t i = 0; i < e.portes.size(); ++i) {
        auto& d = e.portes[i]; const auto& q = lieu.portes[i]; const P3 p = q.milieu + P3{0, 0, 1};
        if (d.part == d.but) { d.attend = false; continue; }
        if (d.but < d.part && d.part - dt * d.vite < .7f) {   // elle ne se referme sur personne
            const bool pris = segment(e.corps, q.a, q.b) < .5f || (e.r.present && segment(e.r.p, q.a, q.b) < .5f); d.attend = pris; if (pris) continue;
        }
        d.part = vers(d.part, d.but, dt * d.vite); if (!d.muet) sonner("porte-grince", "bois", p, std::clamp(.12f + d.vite * .5f, .1f, 1.f), 10 + int(i));
        if (d.part == d.but && !d.muet) { if (d.claque) sonner("porte-claque", "bois", p, 1); else if (d.part == 0) sonner("loquet", "metal", p, .5f); d.claque = false; }
    }
}
}  // namespace traque
