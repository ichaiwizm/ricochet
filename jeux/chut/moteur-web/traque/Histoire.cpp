// Jouer le récit : vérifier les conditions, exécuter les actes, tenir les objets, les lampes, les sons et les textes qu'il commande.
#include "Partie.hpp"
namespace traque {
using namespace reglage;

P3 Partie::position(Cible c) const { return c.genre == Cible::Place ? lieu.places[size_t(c.i)].vise : c.genre == Cible::Mobile ? e.mobiles[size_t(c.i)].p : c.genre == Cible::Porte ? lieu.portes[size_t(c.i)].milieu + P3{0, 0, 1} : P3{}; }
P3 Partie::ou(const Ou& o) const {
    switch (o.genre) {
    case Ou::Point: return o.p;
    case Ou::Joueur: return oeil() + o.p + P3{-std::cos(e.cap) * o.derriere, -std::sin(e.cap) * o.derriere, 0};
    case Ou::Rodeur: return e.r.p + P3{0, 0, 1.6f} + o.p;
    case Ou::Chose: return (o.c.genre == Cible::Place ? lieu.places[size_t(o.c.i)].p : o.c.genre == Cible::Mobile ? e.mobiles[size_t(o.c.i)].p : lieu.portes[size_t(o.c.i)].milieu) + o.p;
    case Ou::Rien: break;
    }
    return {};
}
/// Dans l'image, sans mur entre les deux. Large exprès : dans le doute, c'est vu.
bool Partie::champ(P3 p, float demi) const {
    if (nuit || e.noir > .98f) return false;
    const float d = plat(p, e.corps); if (d > .8f && std::abs(tour(std::atan2(p.y - e.corps.y, p.x - e.corps.x) - e.cap)) > demi + std::atan(.5f / d)) return false;
    return lieu.droit(oeil(), p, e.portes);
}
void Partie::regards(float dt) {
    for (size_t i = 0; i < recit.vues.size(); ++i) {
        auto& v = e.vues[i]; const Cible c = recit.vues[i]; const P3 p = position(c); const bool existe = c.genre != Cible::Mobile || e.mobiles[size_t(c.i)].visible;
        v.loin = plat(p, e.corps); const bool dedans = existe && champ(p); v.hors = dedans ? 0 : v.hors + dt; bool regarde = false, clair = false;
        if (dedans) {
            const float a = std::abs(tour(std::atan2(p.y - e.corps.y, p.x - e.corps.x) - e.cap)), haut = p.z + (p.z < e.corps.z + .3f ? 1.4f : 0), z = std::clamp(e.yeux + std::tan(e.site) * v.loin, p.z, haut), s = std::atan2(z - e.yeux, std::max(.1f, v.loin));
            regarde = (a < 20 * RAD || v.loin < .4f) && std::abs(s - e.site) < 25 * RAD; const int k = lieu.pieceEn(p); clair = (e.lampe > .12f && v.loin < 8) || (k >= 0 && lieu.pieces[size_t(k)].absorbe >= .99f && v.loin < 10);
            for (size_t l = 0; l < lieu.lampes.size() && !clair; ++l) clair = lieu.lampes[l].piece == k && e.courant.a * e.lampes[l].a * lieu.lampes[l].force > .12f;
        }
        v.sombre = regarde ? v.sombre + dt : 0; v.eclaire = regarde && clair ? v.eclaire + dt : 0; v.vu |= v.eclaire >= .5f;
    }
}

bool Partie::vrai(const Condition& c) const {
    auto compte = [&](auto f) { int n = 0; for (int i : c.ids) n += f(i) ? 1 : 0; return n >= std::max(1, c.combien); }; auto toutes = [&](auto f) { for (int i : c.ids) if (!f(i)) return false; return true; };
    switch (c.mot) {
    case SiC::Toujours: return true;
    case SiC::Tous: for (auto& x : c.c) if (!vrai(x)) return false; return true;
    case SiC::Un: for (auto& x : c.c) if (vrai(x)) return true; return false;
    case SiC::Non: return !vrai(c.c[0]);
    case SiC::Dans: { const int k = lieu.pieceEn(e.corps); for (int p : c.ids) if (p == k) return true; return false; }
    case SiC::Pres: { const P3 p = ou({Ou::Chose, c.cible, {}, 0}); return plat(p, e.corps) <= c.distance && std::abs(p.z - e.corps.z) < 3; }
    case SiC::Lu: return compte([&](int t) { return e.quand[size_t(recit.fait(Fait::Texte, t))] >= 0; });
    case SiC::Tient: return toutes([&](int o) { return tient(o); });
    case SiC::Agi: return compte([&](int f) { return e.quand[size_t(f)] >= 0; });
    case SiC::Regarde: { const auto& v = e.vues[size_t(c.vue)]; const float t = c.oui ? v.eclaire : v.sombre; return t > 0 && t >= c.x && v.loin <= c.distance; }
    case SiC::AVu: return e.vues[size_t(c.vue)].vu;
    case SiC::Quitte: { const auto& v = e.vues[size_t(c.vue)]; return v.vu && v.hors > 0 && v.hors >= c.x; }
    case SiC::HorsChamp: { const auto& v = e.vues[size_t(c.vue)]; return v.hors > 0 && v.hors >= c.x; }
    case SiC::Temps: return e.tEtape >= c.x;
    case SiC::Depuis: { const float t = e.quand[size_t(c.ids[0])]; return t >= 0 && float(e.temps) - t >= c.x; }
    case SiC::Bruit: return e.tFort <= 2 && e.fort >= c.x;
    case SiC::Silence: return e.calme >= c.x;
    case SiC::Rodeur: {
        const auto& r = e.r; if (c.present == 0) return !r.present; if (!r.present) return false;
        if (c.moins >= 0 || c.plus >= 0) { const float d = echos.chemin(r.p + P3{0, 0, 1.5f}, oeil(), e.portes, true); if ((c.moins >= 0 && d > c.moins) || (c.plus >= 0 && d < c.plus)) return false; }
        if (!c.pieces.empty() && !std::count(c.pieces.begin(), c.pieces.end(), lieu.pieceEn(r.p))) return false;
        if (c.cible.genre != Cible::Rien && plat(ou({Ou::Chose, c.cible, {}, 0}), r.p) > c.distance) return false;
        if (c.allures && !(c.allures >> int(r.allure) & 1)) return false;
        const bool alerte = r.mode != Mode::Ordre && r.mode != Mode::Suspect; if (c.alerte >= 0 && alerte != (c.alerte == 1)) return false;
        return c.vu < 0 || champ(r.p) == (c.vu == 1);
    }
    case SiC::Ouverte: return toutes([&](int p) { return e.portes[size_t(p)].part >= .3f; });
    case SiC::Fermee: return toutes([&](int p) { return e.portes[size_t(p)].part <= .01f; });
    case SiC::Verrouillee: return toutes([&](int p) { return e.portes[size_t(p)].verrou; });
    case SiC::Essaye: return toutes([&](int p) { return e.portes[size_t(p)].essais > 0; });
    case SiC::Marque: return e.marques[size_t(c.ids[0])] >= c.combien;
    case SiC::Lampe: return (e.lampeTenue && e.lampe > .1f) == c.oui;
    case SiC::Tourne: return (e.lampeTenue && e.elan > .3f) == c.oui;
    case SiC::Accroupi: return (e.taille < 1.3f) == c.oui;
    case SiC::Retient: return e.retient == c.oui;
    case SiC::Manivelle: return e.tourne >= c.x;
    case SiC::Courant: return (e.courant.a > .15f) == c.oui;
    case SiC::Saisi: return saisies >= int(c.x);
    case SiC::Intensite: { const int k = intensite < .25f ? 0 : intensite < .75f ? 1 : 2; return std::count(c.ids.begin(), c.ids.end(), k) > 0; }
    }
    return false;
}

void Partie::arrive(Fait f, int i) { e.quand[size_t(recit.fait(f, i))] = float(e.temps); }
void Partie::afficher(int t) {
    const std::string& g = recit.textes[size_t(t)].genre; std::erase_if(e.affiches, [&](const Affiche& a) { return recit.textes[size_t(a.texte)].genre == g; });
    e.affiches.push_back({t, recit.textes[size_t(t)].duree}); arrive(Fait::Texte, t); if (g == "note") sonner("papier", "", oeil() + P3{std::cos(e.cap) * .4f, std::sin(e.cap) * .4f, -.3f}, .6f);
}
void Partie::changer(int i) { e.etape = i; e.tEtape = 0; e.suivis.assign(recit.etapes[size_t(i)].quand.size(), 0); arrive(Fait::Etape, i); lancer(recit.etapes[size_t(i)].entree); }
void Partie::lancer(int liste) { if (liste >= 0) jouer({{liste, 0}, 0}); }
void Partie::jouer(Fil f) {
    for (int garde = 0; !f.pile.empty() && garde < 10000; ++garde) {
        const int i = f.pile.back(), l = f.pile[f.pile.size() - 2]; const Actes& v = recit.listes[size_t(l)]; if (i >= int(v.size())) { f.pile.resize(f.pile.size() - 2); continue; }
        ++f.pile.back(); const Acte& a = v[size_t(i)];
        if (a.mot == Fais::Attendre) { if (a.x > 0) { f.reste = a.x; e.fils.push_back(f); return; } }
        else if (a.mot == Fais::Si) { const int k = a.listes[vrai(a.si) ? 0 : 1]; if (k >= 0) f.pile.push_back(k), f.pile.push_back(0); }
        else if (a.mot == Fais::Choix) { const int k = a.listes[size_t(e.h.parmi(int(a.listes.size())))]; f.pile.push_back(k); f.pile.push_back(0); }
        else faire(a, l, i);
    }
}
bool Partie::sursaute(const Acte& a) { if (!a.sursaut) return true; const int permis = intensite < .25f ? 0 : intensite < .75f ? 1 : 2; if (e.sursauts >= permis) return false; ++e.sursauts; return true; }

void Partie::faire(const Acte& a, int liste, int i) {
    auto attendre = [&](EtatMobile& m) -> EtatMobile& { if (!m.attend) { m.attend = true; m.attVisible = m.visible; m.attP = m.en > 0 ? m.p1 : m.p; m.attCap = m.en > 0 ? m.cap1 : m.cap; m.attTan = m.en > 0 ? m.tan1 : m.tan; m.attRou = m.en > 0 ? m.rou1 : m.rou; } return m; };
    auto poser = [&](EtatMobile& m) { m.attend = false; m.en = 0; m.p = m.attP; m.cap = m.attCap; m.tan = m.attTan; m.rou = m.attRou; m.visible = m.attVisible; };
    auto glisser = [&](EtatMobile& m) { if (a.en <= 0) { poser(m); return; } m.p0 = m.p; m.cap0 = m.cap; m.tan0 = m.tan; m.rou0 = m.rou; m.p1 = m.attP; m.cap1 = m.cap + tour(m.attCap - m.cap); m.tan1 = m.attTan; m.rou1 = m.attRou; m.attend = false; m.t = 0; m.en = a.en; };
    switch (a.mot) {
    case Fais::Attendre: case Fais::Si: case Fais::Choix: break;
    case Fais::Marquer: ++e.marques[size_t(a.id)]; arrive(Fait::Marque, a.id); break;
    case Fais::Effacer: e.marques[size_t(a.id)] = 0; e.quand[size_t(recit.fait(Fait::Marque, a.id))] = -1; break;
    case Fais::Aller: changer(a.id); break;
    case Fais::Bouger: { auto& m = attendre(e.mobiles[size_t(a.id)]); if (a.aOu) m.attP = ou(a.ou); if (a.aCap) m.attCap = a.cap; if (a.vu) glisser(m); break; }
    case Fais::Pencher: { auto& m = attendre(e.mobiles[size_t(a.id)]); (a.roulis ? m.attRou : m.attTan) = a.x; if (a.vu) glisser(m); break; }
    case Fais::Balancer: { auto& m = e.mobiles[size_t(a.id)]; if (a.x > 0 && m.angle <= 0) m.phase = e.h.un(); m.angle = a.x; m.periode = a.en; break; }
    case Fais::Montrer: case Fais::Cacher: { auto& m = attendre(e.mobiles[size_t(a.id)]); m.attVisible = a.mot == Fais::Montrer; if (a.vu) poser(m); break; }
    case Fais::Ouvrir: { const bool fort = sursaute(a); for (int p : a.ids) { ouvrir(p, a.x, fort ? a.en : std::max(a.en, 1.2f), false, a.muet); e.portes[size_t(p)].verrou = false; } break; }
    case Fais::Fermer: { const bool fort = sursaute(a); for (int p : a.ids) ouvrir(p, 0, fort ? a.en : std::max(a.en, 1.2f), a.claque && fort, a.muet); break; }
    case Fais::Verrouiller: for (int p : a.ids) { auto& d = e.portes[size_t(p)]; d.verrou = true; if (d.but > 0) d.but = 0, d.vite = 1 / .5f, d.claque = false; } break;
    case Fais::Deverrouiller: for (int p : a.ids) e.portes[size_t(p)].verrou = false; break;
    case Fais::Bruit: {
        if (!sursaute(a)) break;
        const P3 p = a.ou.genre == Ou::Chose && a.ou.c.genre == Cible::Place && a.ou.p.z == 0 ? position(a.ou.c) + a.ou.p : ou(a.ou);
        if (a.nom.empty()) { sonner(a.recette, a.matiere, p, a.force); if (a.portee > 0 && a.attire) ecouter(p, a.portee, false); }
        else { std::erase_if(e.tenus, [&](const Tenu& t) { return recit.listes[size_t(t.liste)][size_t(t.i)].nom == a.nom; }); e.tenus.push_back({liste, i, 0, a.dure, p}); }
        break;
    }
    case Fais::Taire: { auto dit = [&](int l, int k) { return a.nom == "tout" || recit.listes[size_t(l)][size_t(k)].nom == a.nom; }; std::erase_if(e.tenus, [&](const Tenu& t) { return dit(t.liste, t.i); }); std::erase_if(e.echos, [&](const Echo& t) { return dit(t.liste, t.i); }); break; }
    case Fais::Echo: e.echos.push_back({liste, i, a.dure, 0, a.combien, {}, false}); break;
    case Fais::Courant: e.courant.but = a.x; e.courant.vite = a.en > 0 ? std::abs(a.x - e.courant.a) / a.en : 0; e.courant.tremble = a.vacille ? a.en + .8f : 0; if (a.en <= 0) e.courant.a = a.x; break;
    case Fais::Lampes: for (int l : a.ids) { auto& q = e.lampes[size_t(l)]; q.but = a.x; q.vite = a.en > 0 ? std::abs(a.x - q.a) / a.en : 0; q.tremble = a.vacille ? a.en + .8f : 0; if (a.en <= 0) q.a = a.x; } break;
    case Fais::LampeMain: {
        EtatMobile* m = recit.lampeMobile >= 0 ? &e.mobiles[size_t(recit.lampeMobile)] : nullptr; auto mettre = [&] { m->attend = false; m->en = 0; m->visible = true; m->p = ou(a.ou); if (a.ou.genre == Ou::Chose && a.ou.c.genre == Cible::Place) m->cap = lieu.places[size_t(a.ou.c.i)].cap; };
        switch (LampeMain(a.sorte)) {
        case LampeMain::Donner: e.lampeTenue = true; e.posee = false; if (m) m->visible = false, m->attend = false; break;
        case LampeMain::Retirer: e.lampeTenue = false; e.lampe = 0; break;
        case LampeMain::Eteindre: e.lampe = 0; break;
        case LampeMain::Pleine: e.lampe = 1; break;
        case LampeMain::Poser: e.lampeTenue = false; e.posee = false; mettre(); break;
        case LampeMain::Tourner: e.lampeTenue = false; if (a.aOu && !(a.ou.genre == Ou::Chose && a.ou.c == Cible{Cible::Mobile, recit.lampeMobile})) mettre(); else m->visible = true; e.posee = true; e.poseeEn = a.en; e.poseeReste = a.dure; e.poseeT = 0; break;
        case LampeMain::Arreter: e.posee = false; break;
        }
        break;
    }
    case Fais::Donner: { if (!tient(a.id)) e.mains.push_back(a.id); auto& m = e.mobiles[size_t(recit.objets[size_t(a.id)].mobile)]; m.visible = false; m.attend = false; break; }
    case Fais::Retirer: std::erase(e.mains, a.id); break;
    case Fais::Texte: afficher(a.id); break;
    case Fais::Moment: e.moment = a.id; e.tenirMoment = a.vu; break;
    case Fais::Peur: e.peurBas = a.x; e.peurReste = a.dure; break;
    case Fais::Repere: demandeRepere = a.id; break;
    case Fais::Noir: e.noirBut = a.x; e.noirVite = a.en > 0 ? std::abs(a.x - e.noir) / a.en : 0; if (a.en <= 0) e.noir = a.x; break;
    case Fais::Fin: if (e.fin < 0) e.fin = 0, e.finEn = std::max(.05f, a.en); break;
    case Fais::Rodeur: ordonner(a, liste, i); break;
    }
}

void Partie::raconter(float dt) {
    e.tEtape += dt; for (auto& a : e.affiches) a.reste -= dt; std::erase_if(e.affiches, [](const Affiche& a) { return a.reste <= 0; });
    std::vector<Fil> prets; for (size_t i = 0; i < e.fils.size();) if ((e.fils[i].reste -= dt) <= 0) prets.push_back(e.fils[i]), e.fils.erase(e.fils.begin() + long(i)); else ++i;
    for (auto& f : prets) jouer(f);
    for (size_t i = 0; i < e.attentes.size();) { const auto [l, k] = e.attentes[i]; if (paraitre(recit.listes[size_t(l)][size_t(k)])) e.attentes.erase(e.attentes.begin() + long(i)); else ++i; }
    if (e.fin >= 0) { e.fin += dt; e.noir = std::max(e.noir, std::min(1.f, e.fin / e.finEn)); if (e.fin >= e.finEn) e.fini = true; return; }
    for (int garde = 0; garde < 8; ++garde) {
        const int ici = e.etape; bool change = false; const auto& q = recit.etapes[size_t(ici)].quand;
        for (size_t k = 0; k < q.size() && !change; ++k) { if (e.suivis[k] || (!q[k].toujours && !vrai(q[k].si))) continue; e.suivis[k] = 1; lancer(q[k].actes); if (e.etape != ici) { change = true; break; } if (q[k].vers >= 0) changer(q[k].vers), change = true; }
        if (!change) break;
    }
    for (size_t i = 0; i < recit.regles.size(); ++i) {
        const auto& q = recit.regles[i]; if ((q.fois && e.faitsRegles[i] >= q.fois) || (!q.pendant.empty() && !std::count(q.pendant.begin(), q.pendant.end(), e.etape))) continue;
        if (const float t = e.quand[size_t(recit.fait(Fait::Regle, int(i)))]; t >= 0 && float(e.temps) - t < q.repos) continue;
        if (!vrai(q.si)) continue;
        ++e.faitsRegles[i]; arrive(Fait::Regle, int(i)); lancer(q.actes);
    }
}

void Partie::bruire(float dt) {
    const bool top = (e.tAttire += dt) >= .5f; if (top) e.tAttire = 0;
    for (size_t i = 0; i < e.tenus.size();) {
        auto& t = e.tenus[i]; const auto& a = recit.listes[size_t(t.liste)][size_t(t.i)]; if (t.reste >= 0 && (t.reste -= dt) < 0) { e.tenus.erase(e.tenus.begin() + long(i)); continue; }
        const bool sonne = a.marche <= 0 || std::fmod(t.t, a.marche + a.arret) < a.marche; t.t += dt; if (a.ou.genre == Ou::Rodeur || (a.ou.genre == Ou::Chose && a.ou.c.genre == Cible::Mobile) || (a.ou.genre == Ou::Joueur && a.ou.derriere == 0)) t.p = ou(a.ou);
        const P3 p = t.p; if (sonne) { sonner(a.recette, a.matiere, p, a.force, cleDe(a.nom)); if (top && a.portee > 0 && a.attire) ecouter(p, a.portee, false); }
        ++i;
    }
    for (size_t i = 0; i < e.echos.size();) {   // nos propres pas, revenus d'ailleurs ; et quand on s'arrête, un de trop
        auto& t = e.echos[i]; const auto& a = recit.listes[size_t(t.liste)][size_t(t.i)]; const P3 p = a.ou.genre == Ou::Chose ? position(a.ou.c) + a.ou.p : ou(a.ou); bool fini = (t.reste -= dt) <= 0;
        for (auto& q : t.file) if ((q.dans -= dt) <= 0) sonner(a.recette, q.matiere, p, q.force), t.entendu = true;
        std::erase_if(t.file, [](const Pas& q) { return q.dans <= 0; }); t.calme = t.file.empty() && t.entendu ? t.calme + dt : 0;
        if (t.restent > 0 && t.calme > 1.5f - std::min(1.f, a.retard) + (a.combien - t.restent) * .75f) { sonner(a.recette, lieu.matiere(e.corps), p, .7f); if (--t.restent == 0) fini = true; }
        if (fini) { const int m = a.id; ++e.marques[size_t(m)]; arrive(Fait::Marque, m); e.echos.erase(e.echos.begin() + long(i)); } else ++i;
    }
}

void Partie::deplacer(float dt) {
    for (auto& m : e.mobiles) {
        if (m.angle > 0) m.phase = std::fmod(m.phase + dt / m.periode, 1.f);
        if (m.en > 0) { m.t += dt; const float x = std::min(1.f, m.t / m.en), k = x * x * (3 - 2 * x); m.p = m.p0 + (m.p1 - m.p0) * k; m.cap = m.cap0 + (m.cap1 - m.cap0) * k; m.tan = m.tan0 + (m.tan1 - m.tan0) * k; m.rou = m.rou0 + (m.rou1 - m.rou0) * k; if (x >= 1) m.en = 0; }
        if (m.attend && !(m.visible && champ(m.p)) && !(m.attVisible && champ(m.attP))) { m.attend = false; m.en = 0; m.p = m.attP; m.cap = m.attCap; m.tan = m.attTan; m.rou = m.attRou; m.visible = m.attVisible; }
    }
    auto lampe = [&](EtatLampe& l) { if (l.vite > 0) l.a = vers(l.a, l.but, l.vite * dt); else l.a = l.but; l.tremble = std::max(0.f, l.tremble - dt); };
    for (auto& l : e.lampes) lampe(l);
    lampe(e.courant);
    if (e.fin < 0) { if (e.noirVite > 0) e.noir = vers(e.noir, e.noirBut, e.noirVite * dt); else e.noir = e.noirBut; }
    if (e.peurReste > 0 && (e.peurReste -= dt) <= 0) e.peurBas = 0;
}
}  // namespace traque
