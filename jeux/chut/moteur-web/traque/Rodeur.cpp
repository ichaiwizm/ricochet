// Celui qui cherche. Il ne lit la position du joueur que pour se cogner à lui, respecter les distances d'apparition et savoir s'il le touche ; il va là où il a entendu.
#include "Partie.hpp"
namespace traque {
using namespace reglage;

void Partie::allure(Allure a) { if (e.r.allure != a) e.r.allure = a, e.r.phase = 0; }
void Partie::signe() { e.r.signe = 0; sonner("gorge-rodeur", "", e.r.p + P3{0, 0, 1.7f}, 1); }

/// Ce qui couvre les bruits là où il se tient : le plus fort des sons tenus qui couvrent, moindre avec la distance.
float Partie::fond() const {
    float f = 0; const P3 o = e.r.p + P3{0, 0, 1.5f};
    for (auto& t : e.tenus) { const auto& a = recit.listes[size_t(t.liste)][size_t(t.i)]; if (a.couvre > 0) f = std::max(f, a.couvre * (1 - echos.chemin(t.p, o, e.portes, true) / a.portee)); }
    return f;
}
void Partie::entendre(P3 p, float portee, bool joueur) {
    if (joueur) { if (portee >= e.fort || e.tFort > 2) e.fort = portee, e.tFort = 0; if (portee > 2) e.calme = 0; }
    ecouter(p, portee, joueur);
}
void Partie::ecouter(P3 p, float portee, bool joueur) {
    auto& r = e.r; if (!r.present || r.immobile || r.sourd > 0 || saisie >= 0 || portee <= 0) return;
    if (ecart(p, r.p) > portee * 1.3f + 2) return;
    if (joueur && r.inoffensif && plat(p, r.p) < 1.6f) return;   // il ne fait que passer : tout contre lui, rien ne le retient
    const float d = echos.chemin(p, r.p + P3{0, 0, 1.5f}, e.portes, true), marge = portee * OUIE.en(intensite) - d - fond() - (r.vitesse > .1f ? .6f : 0); if (marge <= 0) return;
    if (joueur && plat(p, r.p) < 1.6f) r.touche = 0;
    if (joueur && r.repos > 0 && marge < 4 && d > 1.6f) return;   // le repos est un vrai repos
    if (!joueur && plat(p, r.p) < 1.5f) { if (r.mode != Mode::Ordre) r.mode = Mode::Arrive, r.t = 0, r.chemin.clear(); r.dernier = p; r.aEntendu = true; return; }   // il l'a trouvé, il reste devant
    P3 q = p; if (joueur && d > 3) { const float a = e.h.un() * 2 * PI, k = .08f * d; P3 s; if (lieu.marche.proche({p.x + std::cos(a) * k, p.y + std::sin(a) * k, p.z}, .6f, s) && lieu.pieceEn(s) == lieu.pieceEn(p)) q = s; }
    const bool ailleurs = plat(q, r.but) > .4f; r.dernier = q; r.silence = 0; r.aEntendu = true; if (joueur || marge > 0) r.repos = 0;
    const bool alerte = r.mode == Mode::Enquete || r.mode == Mode::Arrive || r.mode == Mode::Cherche || r.mode == Mode::Trop;
    if (r.mode == Mode::Saisir || r.mode == Mode::Elan) return;
    if (r.mode == Mode::Poursuit) { if (ailleurs) aller(q); return; }
    if (joueur && (marge > FORT.en(intensite) || (alerte && marge > 2.5f))) { signe(); r.mode = Mode::Elan; r.t = 0; r.chemin.clear(); return; }
    if (r.mode == Mode::Frole) return;
    if (r.mode == Mode::Ordre) { r.mode = Mode::Suspect; r.t = 0; r.recherches = 0; r.chemin.clear(); r.pause = 0; return; }
    if (r.mode == Mode::Suspect) { if (r.t > .7f) r.t = std::max(r.t, SOUPCON.en(intensite)); return; }
    if (r.mode != Mode::Enquete || ailleurs) r.mode = Mode::Enquete, r.t = 0, aller(q);
}

void Partie::aller(P3 a) {
    auto& r = e.r; r.but = a; r.i = 0; r.mur = 1 << 30; chemins.trouver(r.p, a, e.portes, r.zone, r.evite > 0 ? &r.eviteP : nullptr, r.chemin); r.jalon = r.p; r.progres = 0;
}
/// Avancer sur le trajet. Vrai quand il n'y a plus rien à parcourir. Ouvre les portes, s'arrête contre un corps, et se dégage toujours.
bool Partie::suivre(float v, float dt) {
    auto& r = e.r; const bool vite = r.mode == Mode::Poursuit; while (r.i < int(r.chemin.size()) && plat(r.p, r.chemin[size_t(r.i)]) < .04f) ++r.i;
    if (r.i >= int(r.chemin.size())) { r.vitesse = 0; return true; }
    const P3 c = r.chemin[size_t(r.i)]; const float l = plat(r.p, c), a = std::atan2(c.y - r.p.y, c.x - r.p.x);
    for (float s = 0; s <= std::min(l, .7f); s += .08f) if (const int d = lieu.porteEn(r.p.x + std::cos(a) * s, r.p.y + std::sin(a) * s); d >= 0 && e.portes[size_t(d)].part < .6f) {
        auto& q = e.portes[size_t(d)]; if (q.verrou) { r.chemin.clear(); r.vitesse = 0; ++r.echecs; return true; }
        if (q.but < .9f) ouvrir(d, 1, vite ? .3f : 1.8f, vite, false);
        r.vitesse = 0; r.progres = 0; r.jalon = r.p; r.cap += std::clamp(tour(a - r.cap), -2.5f * dt, 2.5f * dt); allure(Allure::Ecoute); return false;
    }
    const float ecartCap = tour(a - r.cap); r.cap = tour(r.cap + std::clamp(ecartCap, -(vite ? 7.f : 2.6f) * dt, (vite ? 7.f : 2.6f) * dt)); if (std::abs(ecartCap) > 1.2f) v *= .3f;
    allure(vite ? Allure::Poursuit : r.i > r.mur ? Allure::Cherche : Allure::Marche); r.vitesse = vers(r.vitesse, v, dt * (vite ? 6.f : 1.5f));
    float reste = r.vitesse * dt; bool cogne = false;
    while (reste > 0 && r.i < int(r.chemin.size())) {
        const P3 b = r.chemin[size_t(r.i)]; const float m = plat(r.p, b); P3 q = m <= reste ? b : r.p + (b - r.p) * (reste / m);
        if (r.traverse <= 0 && plat(q, e.corps) < TOUCHE && plat(q, e.corps) < plat(r.p, e.corps)) { cogne = true; break; }
        q.z = lieu.marche.sol.douce(q.x, q.y); if (q.z == Hauteurs::RIEN) q.z = r.p.z;
        r.p = q;
        if (m <= reste) ++r.i;
        reste -= m;
    }
    if (cogne) { ++r.froles; r.vitesse = 0; r.avant = r.mode; r.mode = Mode::Frole; r.t = 0; r.eviteP = e.corps; signe(); return false; }
    if ((r.progres += dt) > 2.5f) { const bool pris = plat(r.p, r.jalon) < .08f; r.progres = 0; r.jalon = r.p; if (pris) { ++coince; ++r.echecs; P3 s; if (lieu.marche.proche(r.p, 1.5f, s)) r.p = s; r.chemin.clear(); return true; } r.echecs = 0; }
    return false;
}

P3 Partie::choisir(bool loin) {
    auto& r = e.r; std::vector<int> v; auto permis = [&](int p) { const auto& q = lieu.places[size_t(p)]; return r.zone.empty() || r.zone[size_t(q.piece)]; };
    const bool libre = r.ronde < 0; if (!libre) for (int p : lieu.rondes[size_t(r.ronde)].places) if (permis(p)) v.push_back(p);
    if (v.empty()) for (size_t p = 0; p < lieu.places.size(); ++p) if (permis(int(p)) && !lieu.places[p].est("cache") && echos.chemin(lieu.places[p].p + P3{0, 0, 1}, r.p + P3{0, 0, 1}, e.portes, false) < 60) v.push_back(int(p));
    if (v.empty()) return r.p;
    if (loin) { int m = v[0]; float d = -1; for (int p : v) { const float k = echos.chemin(lieu.places[size_t(p)].p + P3{0, 0, 1}, r.dernier + P3{0, 0, 1}, e.portes, false); if (k < 1e8f && k > d) d = k, m = p; } return lieu.places[size_t(m)].p; }
    if (r.aEntendu && r.silence > 75 && r.silence < 240 && r.rang % 3 == 2) { int m = v[0]; float d = 1e9f; for (int p : v) { const float k = plat(lieu.places[size_t(p)].p, r.dernier); if (k < d) d = k, m = p; } ++r.rang; return lieu.places[size_t(m)].p; }   // la tension remonte : il repasse là où il avait entendu
    if (libre || r.ronde < 0) { ++r.rang; return lieu.places[size_t(v[size_t(e.h.parmi(int(v.size())))])].p; }
    return lieu.places[size_t(v[size_t(r.rang++) % v.size()])].p;
}

/// Vrai là où son corps coupe le passage : autour de lui, le sol libre est en deux morceaux.
bool Partie::bouche() const {
    const P3 p = e.r.p; int bords = 0; bool avant = false; for (int i = 0; i <= 48; ++i) { const float a = 2 * PI * i / 48, x = p.x + std::cos(a) * Chemins::EPAULE, y = p.y + std::sin(a) * Chemins::EPAULE, z = lieu.marche.sol.en(x, y); const bool ici = std::abs(z - p.z) < 1 && lieu.marche.tient(x, y, z); if (i && ici != avant) ++bords; avant = ici; }
    return bords >= 4;
}
/// Ce qu'il fait quand rien ne l'attire.
void Partie::ordre(float dt) {
    auto& r = e.r; const float v = V_MARCHE.en(intensite);
    if (r.pause > 0) { r.pause -= dt; r.vitesse = 0; allure(Allure::Ecoute); return; }
    switch (r.consigne) {
    case Consigne::Ronde:
        if (r.chemin.empty()) { aller(choisir(r.repos > 0)); if (r.chemin.empty()) r.pause = 1.5f; return; }
        if (suivre(v, dt)) { const bool rate = r.chemin.empty(); r.chemin.clear(); r.pause = rate ? .8f : r.repos > 0 ? std::max(3.f, std::min(12.f, r.repos)) : e.h.entre(3, 7); }
        break;
    case Consigne::Garder: {
        const auto& q = lieu.places[size_t(r.garde)]; if (plat(r.p, q.p) > .5f && r.echecs < 3) { if (r.chemin.empty()) aller(q.p); if (r.chemin.empty() || suivre(v, dt)) r.chemin.clear(), r.pause = plat(r.p, q.p) > .5f ? 1.5f : 0; }
        else { r.vitesse = 0; r.chemin.clear(); r.cap += std::clamp(tour(q.cap - r.cap), -1.2f * dt, 1.2f * dt); allure(std::fmod(e.temps, 26) < 17 ? Allure::Ecoute : Allure::Immobile); }
        break;
    }
    case Consigne::Passer: {
        const auto& a = recit.listes[size_t(r.parListe)][size_t(r.parActe)];
        if (r.parRang >= int(a.ids.size())) { r.consigne = a.id == 1 ? Consigne::Ronde : Consigne::Reste; r.t = 0; r.chemin.clear(); if (a.id == 0) { Acte x; x.mot = Fais::Rodeur; x.sorte = int(Ordre::Absent); r.garde = -2; } return; }
        if (r.chemin.empty()) aller(lieu.places[size_t(a.ids[size_t(r.parRang)])].p);
        if (r.chemin.empty() || suivre(v, dt)) { r.chemin.clear(); if (r.echecs > 2 || plat(r.p, lieu.places[size_t(a.ids[size_t(r.parRang)])].p) < .6f) ++r.parRang, r.echecs = 0; else ++r.echecs, r.pause = .5f; }
        break;
    }
    case Consigne::Reste: r.vitesse = 0; allure(std::fmod(e.temps, 26) < 17 ? Allure::Ecoute : Allure::Immobile); if (r.garde == -2 && !champ(r.p)) { r.present = false; r.garde = -1; r.consigne = Consigne::Ronde; }
        if (r.present && r.garde != -2 && r.t > BOUCHE && bouche()) r.consigne = Consigne::Ronde, r.pause = 0;   // il ne barre jamais un passage pour toujours
        break;
    }
}
void Partie::apaiser() { auto& r = e.r; r.mode = Mode::Ordre; r.t = 0; r.repos = REPOS.en(intensite); r.chemin.clear(); r.pause = 0; r.recherches = 0; r.touche = 99; }

void Partie::roder(float dt) {
    auto& r = e.r; for (float* t : {&r.signe, &r.touche, &r.silence}) *t += dt;
    for (float* t : {&r.repos, &r.sourd, &r.evite, &r.traverse}) *t = std::max(0.f, *t - dt);
    if (!r.present) { r.allure = Allure::Absente; r.vitesse = 0; return; }
    if (plat(r.p, e.corps) > 1.5f) r.froles = 0;
    r.t += dt; const P3 bouche = r.p + P3{0, 0, 1.6f}; const float avant = r.phase; const Allure al = r.allure;
    auto tourner = [&](P3 p, float v) { r.cap = tour(r.cap + std::clamp(tour(std::atan2(p.y - r.p.y, p.x - r.p.x) - r.cap), -v * dt, v * dt)); };
    auto ecoute = [&] { r.vitesse = 0; allure(Allure::Ecoute); };
    if (r.immobile) r.vitesse = 0, allure(Allure::Immobile);
    else switch (r.mode) {
    case Mode::Ordre: ordre(dt); break;
    case Mode::Suspect: { ecoute(); const P3 p = echos.passage(r.dernier + P3{0, 0, 1}, bouche, e.portes); if (r.t > .5f) tourner(p, .9f);
    if (r.t > SOUPCON.en(intensite)) { r.mode = Mode::Enquete; r.t = 0; signe(); aller(r.dernier); } break; }
    case Mode::Enquete: if (r.chemin.empty() || suivre(V_MARCHE.en(intensite) * 1.3f, dt)) if (r.mode == Mode::Enquete) r.mode = Mode::Arrive, r.t = 0, r.chemin.clear(); break;
    case Mode::Arrive: ecoute(); if (r.t > 2.5f) { r.t = 0; std::vector<P3> mur; if (r.recherches < 1 + int(intensite * 2.4f) && chemins.longer(r.p, 1.8f, e.h.entre(1.6f, 3.6f), e.portes, r.zone, mur)) { ++r.recherches; r.mode = Mode::Cherche; r.chemin = mur; r.i = 0; r.mur = 0; r.but = mur.back(); r.jalon = r.p; r.progres = 0; } else r.mode = Mode::Trop; } break;
    case Mode::Cherche: if (suivre(r.i > r.mur ? V_CHERCHE.en(intensite) : V_MARCHE.en(intensite), dt)) r.mode = Mode::Arrive, r.t = 0, r.chemin.clear(); break;
    case Mode::Trop: r.vitesse = 0; allure(r.t < 2 ? Allure::Ecoute : Allure::Immobile); if (r.t > TROP.en(intensite)) apaiser(); break;
    case Mode::Elan: ecoute(); tourner(echos.passage(r.dernier + P3{0, 0, 1}, bouche, e.portes), 4); if (r.t > ELAN.en(intensite)) { r.mode = Mode::Poursuit; r.t = 0; r.recherches = 0; aller(r.dernier); } break;
    case Mode::Poursuit: if (r.chemin.empty() || suivre(V_POURSUIT.en(intensite), dt)) if (r.mode == Mode::Poursuit) r.mode = Mode::Arrive, r.t = 0, r.chemin.clear(); break;
    case Mode::Frole:   // quelque chose le touche presque : il écoute, puis contourne ou renonce ; à la troisième fois au même endroit, il a senti
        ecoute(); if (r.t < 2.5f) break;
        r.evite = 6; r.mode = r.avant; r.t = 0;
        if (std::vector<P3> t; r.froles < 3 && !chemins.trouver(r.p, r.but, e.portes, r.zone, &r.eviteP, t)) { r.chemin.clear(); ++r.echecs; r.pause = .5f; }   // pas la place : il renonce et repart ailleurs
        else if (r.froles > 2) { if (plat(e.corps, r.eviteP) < .25f && plat(e.corps, r.p) < .8f && !r.inoffensif) r.touche = 0; else if (plat(e.corps, r.eviteP) < .25f) r.traverse = 4; r.evite = 0; r.froles = 0; }
        if (r.mode == Mode::Cherche || r.mode == Mode::Enquete || r.mode == Mode::Poursuit) r.mode = Mode::Arrive, r.chemin.clear(); else if (!r.chemin.empty()) aller(r.but);
        break;
    case Mode::Saisir: break;
    }
    if (!r.present) return;
    // Le contact : il faut l'avoir entendu tout contre soi, et avoir prévenu.
    if (!r.immobile && !r.inoffensif && r.touche < .9f && plat(r.p, e.corps) < 1.05f && lieu.droit(r.p, e.corps, e.portes)) { if (r.signe > 20) { signe(); r.avant = r.mode; r.mode = Mode::Frole; r.t = 0; r.eviteP = e.corps; } else if (r.signe >= SIGNE) { saisir(); return; } }
    // Ce que son corps montre et fait entendre.
    static const float foulee[] = {0, 0, 0, 1.3f, .9f, 2.9f, 0}, duree[] = {1, 9, 8, 1, 1, 1, .8f}; const int k = int(r.allure); r.phase += foulee[k] > 0 ? r.vitesse * dt / foulee[k] : dt / duree[k]; const bool tourDe = r.phase >= 1; r.phase -= std::floor(r.phase);
    const float pres = plat(r.p, e.corps); const bool attentif = r.allure == Allure::Ecoute; float but = 0; if (attentif && (r.mode != Mode::Ordre)) { const P3 p = echos.passage(r.dernier + P3{0, 0, 1}, bouche, e.portes); but = std::clamp(tour(std::atan2(p.y - r.p.y, p.x - r.p.x) - r.cap), -1.1f, 1.1f); } else if (attentif) but = .5f * std::sin(float(e.temps) * .45f);
    r.tete += (but - r.tete) * (1 - std::exp(-dt * 2.2f)); r.penche += ((r.mode == Mode::Frole ? 1.f : attentif ? .45f : .15f) - r.penche) * (1 - std::exp(-dt * 2)); (void)avant; (void)al;
    if (r.allure == Allure::Marche || r.allure == Allure::Poursuit) { if (tourDe || (avant < .5f && r.phase >= .5f && al == r.allure)) sonner("pas-rodeur", lieu.matiere(r.p), r.p, r.allure == Allure::Poursuit ? 1.2f : .75f); }
    if (r.allure == Allure::Cherche && r.vitesse > .02f) sonner("frottement-mur", "", r.p + P3{-std::sin(r.cap) * .4f, std::cos(r.cap) * .4f, 1.3f}, .8f, 6);
    sonner("souffle-rodeur", "", bouche, r.allure == Allure::Poursuit ? 1 : r.mode == Mode::Frole ? .9f : .4f, 5); if (attentif && pres < 8) sonner("silence-lourd", "", bouche, std::clamp(1 - pres / 8, .1f, 1.f), 7);
}

/// Les ordres du récit.
bool Partie::paraitre(const Acte& a) {
    auto& r = e.r; const bool ecrit = (a.ecrit && (!a.sursaut || e.sursauts > 0 || nuit)) || nuit || e.noir > .98f;
    if (Ordre(a.sorte) == Ordre::Absent) { if (!r.present || ecrit || !champ(r.p)) { const auto z = r.zone; const int ronde = r.ronde; const bool doux = r.inoffensif; r = {}; r.zone = z; r.ronde = ronde; r.inoffensif = doux; return true; } return false; }
    P3 p = ou(a.ou), s; if (lieu.marche.proche({p.x, p.y, lieu.marche.sol.en(p.x, p.y) == Hauteurs::RIEN ? p.z : lieu.marche.sol.en(p.x, p.y)}, 2, s)) p = s;
    const float d = plat(p, e.corps); if (!ecrit && (d < DOS || (champ(p) && d < FACE) || (r.present && champ(r.p)))) return false;
    r.present = true; r.p = p; r.cap = a.aCap ? a.cap : a.ou.genre == Ou::Chose && a.ou.c.genre == Cible::Place ? lieu.places[size_t(a.ou.c.i)].cap : r.cap; r.immobile = a.immobile; r.mode = Mode::Ordre; r.chemin.clear(); r.t = r.vitesse = 0; r.phase = 0; r.allure = a.immobile ? Allure::Immobile : Allure::Ecoute; r.pause = a.immobile ? 0 : 1.5f; r.signe = r.touche = 99; return true;
}
void Partie::ordonner(const Acte& a, int liste, int i) {
    auto& r = e.r; auto lacher = [&] { r.immobile = false; r.chemin.clear(); r.echecs = 0; };
    switch (Ordre(a.sorte)) {
    case Ordre::Present: case Ordre::Absent:
        if (Ordre(a.sorte) == Ordre::Absent) std::erase_if(e.attentes, [](auto&) { return true; });
        if (a.sursaut && !sursaute(a)) { Acte b = a; b.ecrit = false; if (!paraitre(b)) e.attentes.emplace_back(liste, i); break; }
        if (!paraitre(a)) e.attentes.emplace_back(liste, i);
        break;
    case Ordre::Ronde: lacher(); r.consigne = Consigne::Ronde; r.ronde = a.id; r.rang = 0; if (r.mode == Mode::Ordre) r.pause = 0; break;
    case Ordre::Passer: lacher(); r.consigne = Consigne::Passer; r.parListe = liste; r.parActe = i; r.parRang = 0; r.mode = Mode::Ordre; r.pause = 0; break;
    case Ordre::Garder: lacher(); r.consigne = Consigne::Garder; r.garde = a.id; if (r.mode == Mode::Ordre) r.pause = 0; break;
    case Ordre::Zone: r.zone.clear(); if (!a.ids.empty()) { r.zone.assign(lieu.pieces.size(), 0); for (int p : a.ids) r.zone[size_t(p)] = 1; } r.chemin.clear(); if (r.mode == Mode::Enquete || r.mode == Mode::Poursuit || r.mode == Mode::Cherche) r.mode = Mode::Arrive, r.t = 0; break;
    case Ordre::Attirer: if (r.present) { r.immobile = false; r.dernier = ou(a.ou); r.aEntendu = true; r.silence = 0; r.repos = 0; r.recherches = 0; r.mode = Mode::Suspect; r.t = 0; r.chemin.clear(); r.pause = 0; } break;
    case Ordre::Sourd: r.sourd = a.dure; break;
    case Ordre::Inoffensif: r.inoffensif = a.actif; break;
    }
}
/// Au réveil, il est ailleurs, loin, et il se repose. Sauf s'il gardait une place ou s'y tenait immobile : l'histoire l'y a mis.
void Partie::eloigner() {
    auto& r = e.r; if (!r.present || r.immobile || r.consigne == Consigne::Garder) { r.mode = Mode::Ordre; r.sourd = std::max(r.sourd, 6.f); return; }
    r.dernier = e.corps; float mieux = -1; P3 p = r.p; for (int tour = 0; tour < 2 && mieux < 4; ++tour) for (size_t i = 0; i < lieu.places.size(); ++i) { const auto& q = lieu.places[i]; const bool sienne = r.ronde < 0 || tour || std::count(lieu.rondes[size_t(r.ronde)].places.begin(), lieu.rondes[size_t(r.ronde)].places.end(), int(i)); if (!sienne || q.est("cache") || (!r.zone.empty() && !r.zone[size_t(q.piece)])) continue; std::vector<P3> t; const float d = echos.chemin(q.p + P3{0, 0, 1}, oeil(), e.portes, false); if (d < 1e8f && d > mieux && chemins.trouver(r.p, q.p, e.portes, r.zone, nullptr, t)) mieux = d, p = q.p; }
    if (P3 s; lieu.marche.proche(p, 1, s)) r.p = s;
    r.mode = Mode::Ordre; r.chemin.clear(); r.pause = 4; r.repos = std::max(25.f, REPOS.en(intensite) * .6f); r.sourd = 6; r.signe = r.touche = 99; r.vitesse = 0; if (r.consigne == Consigne::Passer) r.parRang = 0;
}
}  // namespace traque
