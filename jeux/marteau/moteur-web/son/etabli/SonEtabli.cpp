// Du geste au bruit : qui touche qui, avec quelle force et à quel endroit, donc quelles prises et quelles notes. Fil du jeu.
#include "SonEtabli.hpp"
#include "Json.hpp"
#include "Matieres.hpp"
#include "Prises.hpp"
#include "Voix.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include "Chemin.hpp"
#include <map>
#include <sstream>
#include <unordered_map>
namespace etabli {
using namespace son;
namespace {
constexpr float BON_COUP = 3;                                       // N·s : 0,75 kg à 4 m/s, un coup franc
float borne(float x, float a, float b) { return std::isfinite(x) ? std::min(std::max(x, a), b) : a; }
float loin(V3 a, V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
bool finie(V3 a) { return std::isfinite(a.x + a.y + a.z); }
/// La force du coup, 1 pour un coup franc. Moins étalée que la vraie pression : un effleurement doit rester audible sur des haut-parleurs.
float force(float elan) { return borne(std::pow(std::max(elan, 0.f) / BON_COUP, .74f), 0, 2.2f); }
Nature natureDe(const std::string& objet, bool nee, float grand) {
    static const std::map<std::string, Nature> N{{"marteau", Nature::Marteau}, {"clou", Nature::Clou}, {"planche", Nature::Planche}, {"billot", Nature::Billot}, {"etabli", Nature::Etabli}, {"enclume", Nature::Enclume}, {"brique", Nature::Brique}, {"bocal", Nature::Bocal}, {"boite", Nature::Boite}};
    auto i = N.find(objet); if (i == N.end()) return Nature::Autre;
    if (nee && i->second == Nature::Bocal) return Nature::Tesson;
    if (nee && i->second == Nature::Brique) return grand > .17f ? Nature::Brique : Nature::Gravat;
    if (nee && i->second == Nature::Planche && grand < .12f) return Nature::Copeau;
    return i->second;
}
void grandir(V3& b, V3& h, V3 p) { b = {std::min(b.x, p.x), std::min(b.y, p.y), std::min(b.z, p.z)}; h = {std::max(h.x, p.x), std::max(h.y, p.y), std::max(h.z, p.z)}; }
bool lireJson(const std::string& chemin, sm::Json& j) { std::ifstream f(sm::cheminUTF8(chemin)); if (!f) return false; std::stringstream s; s << f.rdbuf(); return sm::Json::lire(s.str(), j); }
}  // namespace

struct SonEtabli::Dedans {
    File file; Melange melange; Prises prises; std::atomic<float> volume{1};
    std::vector<Chose> livrees; std::unordered_map<uint32_t, std::pair<uint32_t, Chose>> nees;    // par rang de forme ; nées : avec leur version
    std::unordered_map<uint32_t, float> dedans; std::unordered_map<uint64_t, std::pair<double, float>> touches;   // clou : mètres dans le bois ; paire : dernier choc
    std::unordered_map<uint32_t, std::pair<Matiere, V3>> fragiles; struct { double t = -1e9; V3 p; Matiere m = Matiere::Autre; } rompu;   // ce qui chante et peut casser ; la dernière casse
    Hasard h{0x9e3779b9u}; double dernier = -1e9, decale = 0, avant = -1;

    // MARK: ce qui est posé sur l'établi
    void livrer(const std::string& dossier) {
        sm::Json s; std::vector<std::string> l{"etabli", "planche", "marteau", "enclume", "billot", "brique", "bocal", "boite", "clou"}; for (int i = 0; i < 6; ++i) l.push_back("clou");
        if (lireJson(dossier + "/scene.json", s) && !s["objets"].l.empty()) { l.clear(); for (auto& o : s["objets"].l) l.push_back(o["objet"].t); }
        struct S { const char* id; V3 b, h; float m; };              // tailles de secours : celles de la simulation tant que l'objet n'est pas livré
        static const S SECOURS[] = {{"etabli", {-.8f, -.08f, -.35f}, {.8f, 0, .35f}, 60}, {"marteau", {-.066f, -.3175f, -.016f}, {.062f, .02f, .016f}, .75f}, {"planche", {-.3f, 0, -.0725f}, {.3f, .028f, .0725f}, 1.1f}, {"billot", {-.12f, 0, -.12f}, {.12f, .09f, .12f}, 3.7f},
            {"enclume", {-.1f, 0, -.04f}, {.1f, .08f, .04f}, 5.5f}, {"brique", {-.11f, 0, -.0525f}, {.11f, .06f, .0525f}, 2.5f}, {"bocal", {-.042f, 0, -.042f}, {.042f, .12f, .042f}, .32f}, {"boite", {-.055f, 0, -.04f}, {.055f, .035f, .04f}, .11f}, {"clou", {-.0035f, -.07f, -.0035f}, {.0035f, .0013f, .0035f}, .0039f}};
        std::map<std::string, std::vector<Chose>> vus;
        for (auto& id : l) {
            auto [i, neuf] = vus.try_emplace(id);
            if (neuf) {
                Chose c; c.objet = id; c.nature = natureDe(id, false, 1); c.bas = {-.03f, 0, -.03f}; c.haut = {.03f, .06f, .03f}; c.masse = .2f;
                for (auto& x : SECOURS) if (id == x.id) { c.bas = x.b; c.haut = x.h; c.masse = x.m; }
                sm::Json j; size_t n = 1;
                if (lireJson(dossier + "/" + id + "/objet.json", j) && !j["formes"].l.empty() && !j["coques"].o.empty()) {
                    n = j["formes"].l.size(); V3 b{1e9f, 1e9f, 1e9f}, t{-1e9f, -1e9f, -1e9f}; float m = 0; for (auto& f : j["formes"].l) m += float(f["masse"].n);
                    for (auto& [_, q] : j["coques"].o) for (auto& k : q.l) for (auto& p : k.l) if (p.l.size() == 3) grandir(b, t, {float(p.l[0].n), float(p.l[1].n), float(p.l[2].n)});
                    if (t.x > b.x) { c.bas = b; c.haut = t; } if (m > 0) c.masse = m;
                } else if (id == "marteau") n = 2;
                i->second.assign(n, c);
            }
            livrees.insert(livrees.end(), i->second.begin(), i->second.end());
        }
    }
    Chose chose(uint32_t piece, Matiere m, const Image& im) {
        Chose c; const Piece* p = piece < im.pieces.size() && im.pieces[piece].id == piece ? &im.pieces[piece] : nullptr;
        if (!p) for (auto& x : im.pieces) if (x.id == piece) { p = &x; break; }
        if (p && p->forme < livrees.size()) c = livrees[p->forme];
        else if (p && im.monde) if (const Forme* f = im.monde->forme(p->forme); f && !f->sommets.empty()) {
            auto& n = nees[p->forme];
            if (n.first != f->version + 1) {
                V3 b{1e9f, 1e9f, 1e9f}, t{-1e9f, -1e9f, -1e9f}; for (auto& s : f->sommets) grandir(b, t, s.p);
                Chose& q = n.second; q.bas = b; q.haut = t; const V3 g = q.taille(); if (!f->lots.empty()) q.objet = f->lots[0].matiere.substr(0, f->lots[0].matiere.find('/'));
                q.nature = natureDe(q.objet, true, std::max({g.x, g.y, g.z})); n.first = f->version + 1;
                const float dense = m == Matiere::Verre ? 700.f : m == Matiere::TerreCuite ? 1300.f : m == Matiere::Pin ? 450.f : 3000.f; q.masse = std::max(q.volume() * dense, .0005f);   // une boîte englobante est à moitié vide
            }
            c = n.second;
        }
        if (c.nature == Nature::Autre && !p) {                       // rien ne dit ce que c'est : la matière répond
            c.bas = {-.05f, 0, -.05f}; c.haut = {.05f, .03f, .05f}; c.masse = .3f;
            if (m == Matiere::Chene) { c = {}; c.nature = Nature::Etabli; c.bas = {-.8f, -.08f, -.35f}; c.haut = {.8f, 0, .35f}; c.masse = 60; }
        }
        c.matiere = m; if (p) c.pose = p->pose; return c;
    }

    // MARK: écrire un son
    Trait trait(const char* famille, float fort, float vif, float reste = 0) {   // vif : 1 pour un coup franc, l'aigu descend avec lui
        Trait t; auto* f = prises.famille(famille); if (!f || fort < 1e-5f) return t;
        t.prise = f->tirer(uint32_t(h.un() * 16777216)); t.fort = fort * h.entre(.88f, 1.12f); t.vitesse = h.entre(.945f, 1.055f); t.coupe = borne(20000 * std::pow(borne(vif, .01f, 1.3f), .62f), 1400, 20000); t.reste = reste; return t;
    }
    void frapper(Coup c) { Ordre* o = file.place(); if (!o) return; c.graine = uint32_t(h.un() * 16777216) | 1; o->quoi = Ordre::Frappe; o->coup = c; file.pousser(); }
    void etouffer(uint32_t piece, float r) { Ordre* o = file.place(); if (!o) return; o->quoi = Ordre::Etouffe; o->piece = piece; o->combien = r; file.pousser(); }
    void durer(const Dure& d) { Ordre* o = file.place(); if (!o) return; o->quoi = Ordre::Continue; o->dure = d; file.pousser(); }
    static uint64_t paire(uint32_t a, uint32_t b) { return uint64_t(std::max(a, b)) << 32 | std::min(a, b); }
    float poigne(const Chose& c, const Image& im) const { return c.nature == Nature::Marteau && im.tenue.tient ? borne(.35f + .65f * im.tenue.force, .35f, 1) : 0; }

    /// Le marteau après le coup : il chante pour lui-même, comme la main le permet.
    void marteau(const Coup& base, uint32_t piece, float fort, float contact, bool bois, const Image& im) {
        Coup c; c.p = base.p; c.retard = base.retard; c.contact = std::min(contact, .00038f); c.piece = piece; corpsDuMarteau(c.corps, fort, im.tenue.tient ? borne(.35f + .65f * im.tenue.force, .35f, 1) : 0, bois, h); frapper(c);
    }

    void choc(const Evenement& e, double retard, const Image& im, bool doux) {
        Chose a = chose(e.pieceA, e.a, im), b = chose(e.pieceB, e.b, im); uint32_t ia = e.pieceA, ib = e.pieceB;
        if (b.nature == Nature::Marteau || (a.nature == Nature::Etabli && b.nature != Nature::Etabli)) { std::swap(a, b); std::swap(ia, ib); }   // b : ce qui reçoit
        float v = std::max(std::fabs(e.vitesse), .01f), J = e.impulsion > 0 ? e.impulsion : e.energie > 0 ? 2 * e.energie / v : std::min(a.masse, b.masse) * v; if (doux) J *= .4f;
        if (!(J > 2e-5f)) return;
        // Un objet qui tremble au repos ne sonne pas : pour la même paire, seul un choc plus fort repart aussitôt.
        auto& t = touches[paire(ia, ib)]; const double age = im.temps - t.first; if (age < .012 || (age < .045 && J < .5f * t.second)) return; t = {im.temps, J};
        const bool outil = a.nature == Nature::Marteau, bois = outil && (e.a == Matiere::Frene || e.b == Matiere::Frene);
        // Lâché, l'outil tombe sur une arête, sans main pour l'amortir : contact plus bref, acier plus présent.
        const bool lache = outil && !bois && !im.tenue.tient; const float f = force(J), vif = borne(v / 4 + (lache ? .5f : 0), 0, 1.2f), bout = contact(a, b, bois, v) * (lache ? .5f : 1);
        V3 la = chezLui(b, e.p); la.x += h.entre(-.012f, .012f); la.z += h.entre(-.008f, .008f);   // la face a 25 mm : elle ne porte jamais deux fois sur le même point
        if (b.matiere == rompu.m && std::fabs(e.t - rompu.t) < .012 && loin(e.p, rompu.p) < .2f) { if (outil) { Coup c; c.p = e.p; c.retard = retard; marteau(c, ia, f * .2f, bout, bois, im); } return; }   // la casse a déjà dit ce choc
        for (auto* q : {&a, &b}) if (q->nature == Nature::Bocal || q->nature == Nature::Brique) fragiles[q == &a ? ia : ib] = {q->matiere, e.p};
        Coup c; c.p = e.p; c.retard = retard; c.piece = ib; c.contact = bout;
        corpsDe(c.corps, b, la, f * poids(b.nature), 0, h);
        const Matiere mb = b.matiere; const bool dur = !bois && (a.matiere == Matiere::Acier || a.nature == Nature::Marteau);
        if (dur && (mb == Matiere::Pin || mb == Matiere::Chene || mb == Matiere::Frene)) c.traits[1] = trait("acier", f * (lache ? 1.6f * std::min(2.2f / v, 1.f) : b.nature == Nature::Etabli ? .26f : .095f), vif + .1f, .03f);   // le fer de la tête, à peine, au-dessus du bois
        if (b.nature == Nature::Enclume && dur) c.traits[0] = trait("enclume", f * .43f, vif, .05f);
        else if (mb == Matiere::Pin || mb == Matiere::Chene || mb == Matiere::Frene) c.traits[0] = trait(b.nature == Nature::Billot ? "debout" : "bois", f * (b.nature == Nature::Billot ? 1.7f : b.nature == Nature::Etabli ? .72f : 1.f) * (dur ? .46f : .30f), vif * (dur ? 1 : .55f), lache ? .15f : .11f);
        if (c.traits[0].prise && (mb == Matiere::Pin || mb == Matiere::Chene || mb == Matiere::Frene)) {   // deux prises mêlées : douze en font plus de cent
            const float w = h.entre(.15f, .6f); c.traits[2] = trait(b.nature == Nature::Billot ? "debout" : "bois", c.traits[0].fort * w, vif * (dur ? 1 : .55f), .11f); c.traits[2].retard = h.entre(0, .0012f); c.traits[0].fort *= 1 - .45f * w;
        } else if (mb == Matiere::Verre) c.traits[0] = trait(b.nature == Nature::Tesson ? "tesson" : "verre", f * .48f, vif + .35f, .05f);
        else if (mb == Matiere::TerreCuite) c.traits[0] = trait("brique", f * .54f, vif + .35f, .05f), c.traits[0].passe = 420, c.traits[1] = trait("acier", f * (dur ? .22f : 0), vif + .2f, .02f);
        else if (mb == Matiere::FerBlanc) c.traits[0] = trait("boite", f * .42f, vif + .1f, .12f);
        else if (mb == Matiere::Acier) c.traits[0] = trait("acier", f * .30f, vif, .04f);
        // Ce qui repose sur l'établi le fait répondre, en grave.
        const float porte = b.nature == Nature::Etabli ? 0 : b.nature == Nature::Enclume ? .19f : b.nature == Nature::Clou ? .05f : b.nature == Nature::Brique ? .025f : b.nature == Nature::Bocal ? .12f : .24f; if (porte > 0 && J > .02f) corpsDeLEtabli(c.corps, e.p, f * porte, 6, h);
        frapper(c);
        if (outil) marteau(c, ia, f * (bois ? .16f : lache ? .42f : .24f), bout, bois, im);
        else if (a.nature != Nature::Etabli) {                       // l'autre pièce sonne aussi : le tesson, le clou, la boîte qui tombe
            Coup d; d.p = e.p; d.retard = retard; d.piece = ia; d.contact = bout; corpsDe(d.corps, a, chezLui(a, e.p), f * poids(a.nature), poigne(a, im), h);
            if (a.nature == Nature::Tesson) d.traits[0] = trait("tesson", f * .55f, 1); else if (a.nature == Nature::Gravat || a.nature == Nature::Brique) d.traits[0] = trait("gravat", f * .5f, vif + .3f);
            else if (a.nature == Nature::Boite) d.traits[0] = trait("boite", f * .4f, vif + .1f, .12f); else if (a.nature == Nature::Bocal) d.traits[0] = trait("verre", f * .3f, vif + .2f, .05f); frapper(d);
        }
        if (b.nature == Nature::Planche && outil && J > .15f) {      // frappée loin du milieu, la planche se soulève et retape l'établi
            const float bord = std::max(std::fabs(2 * (la.x - b.bas.x) / std::max(b.taille().x, .01f) - 1), .8f * std::fabs(2 * (la.z - b.bas.z) / std::max(b.taille().z, .01f) - 1));
            if (bord > .55f) { Coup d; d.p = {b.pose.p.x - .6f * (e.p.x - b.pose.p.x), .002f, b.pose.p.z}; d.retard = retard + h.entre(.007f, .016f); d.piece = ib; d.contact = .0014f; const float g = f * (bord - .55f) * .75f;
                corpsDe(d.corps, b, {-la.x, 0, -la.z}, g * poids(b.nature), 0, h); corpsDeLEtabli(d.corps, d.p, g * .3f, 6, h); d.traits[0] = trait("bois", g * .3f, .3f, .08f); frapper(d); }
        }
    }
    static float poids(Nature n) {
        switch (n) { case Nature::Enclume: return .25f; case Nature::Clou: return .20f; case Nature::Planche: return .42f; case Nature::Billot: return .62f; case Nature::Etabli: return .26f; case Nature::Brique: return .22f; case Nature::Gravat: return .40f;
            case Nature::Bocal: return .50f; case Nature::Tesson: return .70f; case Nature::Boite: return .24f; case Nature::Marteau: return .22f; case Nature::Copeau: return .5f; default: return .4f; }
    }

    void clou(const Evenement& e, double retard, const Image& im, bool tordu) {
        Chose a = chose(e.pieceA, e.a, im), b = chose(e.pieceB, e.b, im); uint32_t ia = e.pieceA, ib = e.pieceB; if (a.nature == Nature::Clou && b.nature != Nature::Clou) { std::swap(a, b); std::swap(ia, ib); }
        const bool outil = a.nature == Nature::Marteau; const float longueur = std::max(b.taille().y, .02f) - .001f, v = std::max(std::fabs(e.vitesse), .1f), vif = borne(v / 4, 0, 1.2f);
        const float J = e.impulsion > 0 ? e.impulsion : e.energie > 0 ? 2 * e.energie / v : .7f * v, part = tordu && e.energie > 0 ? borne(std::sqrt(2 * e.energie / std::max(J * v, 1e-4f)), .05f, 1) : 1, f = force(J) * part; if (!(J > 1e-3f)) return;   // plié d'un rien, il ne crie pas
        float& p = dedans[ib]; if (e.profondeur > 0) p = e.profondeur; const float sorti = std::max(longueur - p, 0.f), entre = borne(p / longueur, 0, 1); const bool ras = sorti < .0018f;
        auto& t = touches[paire(ia, ib)]; const bool deja = im.temps - t.first < .03 && t.second > 0; if (!tordu) t = {im.temps, J};   // le pli arrive avec son coup, il ne le remplace pas
        // Le fer : la tige chante plus haut et plus court à chaque coup. À ras, plus de tige libre : la frappe touche le bois, tout devient mat.
        if (!deja || tordu) {
            Coup c; c.p = e.p; c.retard = retard; c.piece = ib; c.contact = ras ? .0007f : contact(a, b, false, v) * (tordu ? 2.2f : 1 + .5f * entre);
            corpsDuClou(c.corps, tordu ? std::max(sorti, .02f) : sorti, longueur, f * (tordu ? .24f : .38f), tordu, h); c.traits[0] = trait(tordu ? "tordu" : "clou", f * (ras ? .22f : .72f), vif * (ras ? .45f : 1), ras ? .03f : .045f); if (!ras) c.traits[0].passe = 550; if (!tordu) c.traits[0].vitesse *= .90f + .24f * entre; frapper(c);   // la prise monte avec le clou
            if (outil && !deja) marteau(c, ia, f * .045f, c.contact, false, im);
        }
        if (tordu && deja) return;                                   // le coup qui l'a plié a déjà fait répondre le bois
        // Le bois : il répond d'autant mieux que le clou le tient.
        Coup d; d.p = e.p; d.retard = retard; d.piece = e.pieceB + 0x40000000u; d.contact = ras ? .0007f : .0030f - .0017f * entre; const Chose sous = dessous(e.p, im); const float g = f * (ras ? 1.05f : .16f + .22f * entre) * (tordu ? .6f : 1);
        corpsDe(d.corps, sous, chezLui(sous, e.p), g * poids(sous.nature), 0, h); corpsDeLEtabli(d.corps, e.p, g * .15f, 6, h); d.traits[0] = trait("bois", g * .46f, ras ? .8f * vif : .5f * vif, .06f); frapper(d);
    }
    Chose dessous(V3 p, const Image& im) {                           // la pièce de bois où le clou est planté
        for (auto& x : im.pieces) if (x.visible) {
            Chose c; if (x.forme < livrees.size()) c = livrees[x.forme]; else { auto i = nees.find(x.forme); if (i == nees.end()) continue; c = i->second.second; }
            if (c.nature != Nature::Planche && c.nature != Nature::Billot) continue; c.pose = x.pose; c.matiere = c.nature == Nature::Planche ? Matiere::Pin : Matiere::Chene;
            const V3 q = chezLui(c, p); if (q.x > c.bas.x - .01f && q.x < c.haut.x + .01f && q.z > c.bas.z - .01f && q.z < c.haut.z + .01f && q.y > c.bas.y - .02f && q.y < c.haut.y + .09f) return c;
        }
        Chose c; c.nature = Nature::Etabli; c.matiere = Matiere::Chene; c.bas = {-.8f, -.08f, -.35f}; c.haut = {.8f, 0, .35f}; c.masse = 60; return c;
    }

    void fendre(const Evenement& e, double retard, const Image& im) {
        if (e.a == Matiere::TerreCuite || e.b == Matiere::TerreCuite || e.a == Matiere::FerBlanc || e.b == Matiere::FerBlanc) { percer(e, retard, im); return; }
        const float f = borne(std::pow(std::max(e.energie, .003f) / 4, .4f), .05f, 1.2f); const Chose c = chose(e.a == Matiere::Pin ? e.pieceA : e.pieceB, Matiere::Pin, im);
        Coup d; d.p = e.p; d.retard = retard; d.contact = .00025f; d.traits[0] = trait("fend", .62f * f, 1); corpsDe(d.corps, c, chezLui(c, e.p), .20f * f, 0, h); frapper(d);
        for (int i = 0, n = 2 + int(h.un() * 4); i < n; ++i) { Coup k; k.p = {e.p.x + h.entre(-.1f, .1f), e.p.y, e.p.z}; k.retard = retard + h.entre(.012f, .16f); k.contact = .0001f; k.traits[0] = trait("fend", .16f * f * h.un(), .8f, .03f); frapper(k); }   // les dernières fibres
    }
    /// La brique se fêle sans céder, ou la griffe troue la tôle : un claquement sec de la matière, rien ne tombe.
    void percer(const Evenement& e, double retard, const Image& im) {
        const bool tole = e.a == Matiere::FerBlanc || e.b == Matiere::FerBlanc; const Matiere m = tole ? Matiere::FerBlanc : Matiere::TerreCuite; const uint32_t p = e.b == m ? e.pieceB : e.pieceA; const float f = borne(std::pow(std::max(e.energie, .02f) / 4, .4f), .1f, 1.1f);
        const Chose c = chose(p, m, im); Coup d; d.p = e.p; d.retard = retard; d.piece = p; d.contact = .0002f; d.traits[0] = trait(tole ? "plie" : "brique", (tole ? .42f : .60f) * f, 1, tole ? .16f : .05f); d.traits[0].passe = tole ? 20 : 500; if (tole) { d.traits[1] = trait("frotte-fer", .10f * f, 1, .09f); d.traits[1].retard = .004f; }
        corpsDe(d.corps, c, chezLui(c, e.p), (tole ? .20f : .22f) * f, .5f, h); frapper(d);
    }
    void casser(const Evenement& e, double retard, const Image& im) {
        const bool verre = e.a == Matiere::Verre || e.b == Matiere::Verre; const float f = borne(std::pow(std::max(e.energie, .05f) / 6, .3f), .3f, 1.15f); const uint32_t p = (verre ? e.a == Matiere::Verre : e.a == Matiere::TerreCuite) ? e.pieceA : e.pieceB;
        // `p` est déjà un morceau : ce qui chantait encore sous l'ancien nom se tait aussi.
        rompu = {e.t, e.p, verre ? Matiere::Verre : Matiere::TerreCuite}; for (auto i = fragiles.begin(); i != fragiles.end();) if (i->second.first == rompu.m && loin(i->second.second, e.p) < .3f) { etouffer(i->first, .80f); i = fragiles.erase(i); } else ++i;
        etouffer(p, .80f);                                           // en morceaux, il ne chante plus
        Coup d; d.p = e.p; d.retard = retard; d.contact = .0002f; d.traits[0] = trait(verre ? "verre-casse" : "brique-casse", .52f * f, 1); if (!verre) corpsDeLEtabli(d.corps, e.p, .35f * f, 6, h); frapper(d);
        // Les miettes, trop petites pour être simulées : elles retombent autour, de plus en plus rares.
        Chose m; m.nature = verre ? Nature::Tesson : Nature::Gravat; m.matiere = verre ? Matiere::Verre : Matiere::TerreCuite;
        for (int i = 0, n = (verre ? 9 : 7) + int(h.un() * 5); i < n; ++i) {
            const float s = verre ? h.entre(.006f, .028f) : h.entre(.005f, .018f); m.bas = {}; m.haut = {s, verre ? .0028f : s * .6f, s * h.entre(.4f, .9f)};
            Coup k; k.p = {e.p.x + h.entre(-.16f, .16f), .005f, e.p.z + h.entre(-.16f, .16f)}; const float t = h.un(); k.retard = retard + .06f + .75f * t * t; k.contact = verre ? .00006f : .00018f; const float g = f * h.entre(.03f, .13f) * (1 - .6f * t);
            corpsDe(k.corps, m, {s * h.un(), 0, s * h.un()}, g, 0, h); k.traits[0] = trait(verre ? "tesson" : "gravat", g * .7f, 1); frapper(k);
        }
        (void)im;
    }
    void tordreTole(const Evenement& e, double retard, const Image& im) {
        const float f = borne(std::pow(std::max(e.energie, .02f) / 5, .4f), .1f, 1.1f); const uint32_t p = e.a == Matiere::FerBlanc ? e.pieceA : e.pieceB; const Chose c = chose(p, Matiere::FerBlanc, im);
        Coup d; d.p = e.p; d.retard = retard; d.piece = p; d.contact = .0004f; d.traits[0] = trait("plie", .42f * f, 1); corpsDe(d.corps, c, chezLui(c, e.p), .22f * f, .6f, h); corpsDeLEtabli(d.corps, e.p, .2f * f, 5, h); frapper(d);
    }

    void frotter(const Evenement& e, const Image& im) {
        const float dt = borne(e.duree, .001f, .1f), N = borne(e.impulsion / dt, 0, 400), v = borne(std::fabs(e.vitesse), 0, 4), f = borne(.055f * std::pow(N * v, .42f), 0, .30f); if (f < .0012f || v < .004f) return;
        const bool fer = (e.a == Matiere::Acier || e.a == Matiere::FerBlanc || e.a == Matiere::Verre || e.a == Matiere::TerreCuite) && (e.b == Matiere::Acier || e.b == Matiere::FerBlanc || e.b == Matiere::Verre || e.b == Matiere::TerreCuite);
        Dure d; d.p = e.p; d.cle = paire(e.pieceA, e.pieceB) ^ 0x8000000000000000ull; d.fort = f; d.vitesse = borne(.72f + .5f * std::sqrt(v), .6f, 1.4f); d.coupe = borne(1600 + 9000 * v, 1600, 14000); d.passe = fer ? 500 : 130; d.grains = prises.famille(fer ? "frotte-fer" : "frotte-bois"); d.graine = uint32_t(h.un() * 16777216);
        Chose b = chose(e.pieceB, e.b, im); if (chose(e.pieceA, e.a, im).nature == Nature::Planche) b = chose(e.pieceA, e.a, im);
        corpsDe(d.corps, b, chezLui(b, e.p), .5f, .5f, h); durer(d);
    }
    void arracher(const Evenement& e, double retard, const Image& im) {
        const uint32_t p = chose(e.pieceA, e.a, im).nature == Nature::Clou ? e.pieceA : e.pieceB; float& reste = dedans[p]; const float avant_ = reste; reste = std::max(e.profondeur, 0.f);
        const float dt = borne(e.duree, .001f, .1f), F = borne(e.impulsion > 0 ? e.impulsion / dt : 300, 0, 2500), v = borne(std::fabs(e.vitesse), 0, 2);
        (void)avant_; if (e.profondeur <= .0005f) {              // il lâche : un petit coup sourd et la tige qui tinte
            Coup c; c.p = e.p; c.retard = retard; c.contact = .0005f; c.traits[0] = trait("bois", .12f, .4f, .06f); corpsDuClou(c.corps, .06f, .07f, .10f, false, h); frapper(c); return;
        }
        if (v < .0008f) return;
        // Le bois retient, lâche, retient : la cadence de ces à-coups est la note du couinement. Elle monte avec la vitesse.
        Dure d; d.p = e.p; d.cle = paire(p, p) ^ 0x4000000000000000ull; d.fort = borne(.020f * std::pow(F * v, .40f), .01f, .30f); d.vitesse = borne(.8f + 1.2f * v, .75f, 1.35f); d.coupe = borne(4500 + 20000 * v, 4500, 14000); d.passe = 180;
        d.bat = borne(v / .00016f, 70, 780) * h.entre(.96f, 1.04f); d.couine = borne(.55f + .4f * std::sin(float(im.temps) * 11), .1f, 1); d.grains = prises.famille("couine"); d.graine = uint32_t(h.un() * 16777216);
        static constexpr float R[] = {410, 930, 1370, 1960, 2840, 3900}, G[] = {.35f, .7f, 1, .8f, .55f, .3f}; for (int i = 0; i < 6; ++i) d.corps.ajouter(R[i] * h.entre(.97f, 1.03f), .035f, .5f * G[i]);
        durer(d);
    }
    /// La griffe plie le clou en tirant : rien ne claque, l'acier et le bois grincent.
    void plier(const Evenement& e, const Image& im) {
        const uint32_t p = chose(e.pieceA, e.a, im).nature == Nature::Clou ? e.pieceA : e.pieceB; Dure d; d.p = e.p; d.cle = paire(p, p) ^ 0x2000000000000000ull; d.fort = borne(.05f * std::pow(std::max(e.energie, 0.f), .4f), .004f, .12f);
        d.vitesse = h.entre(.8f, .95f); d.coupe = 6000; d.passe = 250; d.bat = 95 * h.entre(.9f, 1.1f); d.couine = .35f; d.grains = prises.famille("couine"); d.graine = uint32_t(h.un() * 16777216); corpsDuClou(d.corps, .05f, .07f, .5f, true, h); durer(d);
    }
    void main(const Evenement& e, double retard, const Image& im, bool prend) {
        const uint32_t p = im.tenue.tient ? im.tenue.piece : e.pieceB; for (auto q : {e.pieceA, e.pieceB, p}) etouffer(q, prend ? .93f : .985f);
        const float v = borne(std::fabs(e.vitesse), .15f, 2);
        Coup c; c.p = e.p; c.retard = retard; c.contact = .005f; c.traits[0] = trait("main", .085f * std::pow(v / .5f, .5f), .30f); c.traits[1] = trait("serre", .030f, .35f); c.traits[1].retard = h.entre(.015f, .04f);
        const Chose o = chose(p, e.b, im); if (prend) corpsDe(c.corps, o, chezLui(o, e.p), .04f, .9f, h); frapper(c);
    }

    // MARK: l'image
    void suivre(const Image& im) {
        if (im.temps < avant - 1e-6) { dedans.clear(); touches.clear(); nees.clear(); fragiles.clear(); rompu = {}; dernier = -1e9; } avant = im.temps;
        auto traiter = [&](const Evenement& e) {
            if (!finie(e.p)) return;
            // Le premier bruit après un silence part tout de suite. Les suivants gardent leur écart avec lui.
            const double age = std::max(im.temps - e.t, 0.); if (e.t - dernier > .15) decale = std::min(age, .02); dernier = std::max(dernier, e.t); const double retard = std::max(decale - age, 0.);
            switch (e.genre) {
            case Genre::Choc: choc(e, retard, im, false); break;
            case Genre::Enfonce: clou(e, retard, im, false); break;
            case Genre::Tord: if (e.a == Matiere::FerBlanc || e.b == Matiere::FerBlanc) tordreTole(e, retard, im); else if (e.duree > .02f) plier(e, im); else clou(e, retard, im, true); break;
            case Genre::Frotte: frotter(e, im); break;
            case Genre::Arrache: arracher(e, retard, im); break;
            case Genre::Fend: fendre(e, retard, im); break;
            case Genre::Casse: casser(e, retard, im); break;
            case Genre::Saisit: main(e, retard, im, true); break;
            case Genre::Pose: main(e, retard, im, false); if (e.vitesse > .01f) choc(e, retard, im, true); break;
            }
        };
        // Le clou d'abord : le choc du marteau sur sa tête, inscrit au même instant, est le même bruit.
        for (auto& e : im.evenements) if (e.genre == Genre::Enfonce || e.genre == Genre::Tord) traiter(e);
        for (auto& e : im.evenements) if (e.genre != Genre::Enfonce && e.genre != Genre::Tord) traiter(e);
        if (touches.size() > 4096) touches.clear();
    }
};

SonEtabli::SonEtabli(const std::string& dossier) : d_(std::make_unique<Dedans>()) { d_->livrer(dossier); d_->prises.lire(dossier + "/sons"); }
SonEtabli::~SonEtabli() = default;
void SonEtabli::suivre(const Image& im, const OreilleEtabli& o, bool pause) {
    if (pause) return;
    if (Ordre* q = d_->file.place()) { q->quoi = Ordre::Tete; q->tete = o; d_->file.pousser(); }
    d_->suivre(im);
}
void SonEtabli::rendre(float* G, float* D, int n) { d_->melange.rendre(d_->file, G, D, n, d_->volume.load(std::memory_order_relaxed)); }
void SonEtabli::volume(float v) { d_->volume = borne(v, 0, 1); }
void SonEtabli::taire() { d_->dedans.clear(); d_->touches.clear(); d_->nees.clear(); d_->fragiles.clear(); d_->rompu = {}; d_->dernier = -1e9; if (Ordre* q = d_->file.place()) { q->quoi = Ordre::Tais; d_->file.pousser(); } }
int SonEtabli::voix() const { return d_->melange.actives.load(std::memory_order_relaxed); }
}  // namespace etabli
