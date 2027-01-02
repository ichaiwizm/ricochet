// L'histoire peut-elle toujours finir ? On suit toutes les façons d'y avancer en n'ayant fait, chaque fois, que le strict nécessaire.
#include "Recit.hpp"
#include <deque>
namespace traque {
namespace {
std::string g(const std::string& s) { return "« " + s + " »"; }
/// Ce qui est sûr en entrant quelque part dans l'histoire.
struct Sur {
    int etape = 0; std::set<int> faits, tenus, verrous, caches, pieces; std::map<int, int> marques; bool fini = false, lampe = false, courant = false;
    std::string cle() const { std::string s = std::to_string(etape) + (fini ? "!" : "") + (lampe ? "l" : "") + (courant ? "c" : ""); for (auto* e : {&faits, &tenus, &verrous, &caches, &pieces}) { s += '|'; for (int i : *e) s += std::to_string(i) + ","; } s += '|'; for (auto& [m, n] : marques) s += std::to_string(m) + ":" + std::to_string(n) + ","; return s; }
};
/// À qui appartient une liste d'actes.
struct Maitre { enum Genre { Geste, Objet, Regle, Entree, Quand, Reveil } genre; int i; int k = 0; bool sure = true; };
struct Suite { const Condition* si; int actes; int vers; int fait; int piece; };   // `fait` : ce qu'on aura fait ; `piece` : là où il faut être

struct Issue {
    const Lieu& l; const Recit& r;
    std::multimap<int, Maitre> textes, marques, ouvre; std::vector<std::vector<int>> lieux; bool rodeur = false; std::set<int> retires;
    struct Vu { std::set<int> pieces, faits, tenus, verrous, caches, joues; std::map<int, int> marques; bool fin = false, lampe = false, courant = false; std::vector<Suite> suites; };

    Issue(const Lieu& a, const Recit& b) : l(a), r(b) {
        lieux.resize(l.mobiles.size()); for (size_t i = 0; i < l.mobiles.size(); ++i) lieux[i].push_back(l.pieceEn(l.mobiles[i].p));
        for (auto& v : r.listes) for (auto& c : v) { if (c.mot == Fais::Rodeur && Ordre(c.sorte) == Ordre::Present) rodeur = true; if (c.mot == Fais::Retirer) retires.insert(c.id); if (c.mot == Fais::Bouger && c.aOu) lieux[size_t(c.id)].push_back(c.ou.genre == Ou::Chose ? piece(c.ou.c) : l.pieceEn(c.ou.p)); }
        auto dire = [&](int liste, Maitre m) { if (liste >= 0) relever(liste, m); };
        for (size_t i = 0; i < r.gestes.size(); ++i) dire(r.gestes[i].actes, {Maitre::Geste, int(i)});
        for (size_t i = 0; i < r.objets.size(); ++i) dire(r.objets[i].actes, {Maitre::Objet, int(i)});
        for (size_t i = 0; i < r.regles.size(); ++i) dire(r.regles[i].actes, {Maitre::Regle, int(i)});
        for (size_t i = 0; i < r.etapes.size(); ++i) { dire(r.etapes[i].entree, {Maitre::Entree, int(i)}); for (size_t k = 0; k < r.etapes[i].quand.size(); ++k) dire(r.etapes[i].quand[k].actes, {Maitre::Quand, int(i), int(k)}); }
    }
    void relever(int liste, Maitre m) {
        for (auto& c : r.listes[size_t(liste)]) {
            if (c.mot == Fais::Texte) textes.emplace(c.id, m);
            if (c.mot == Fais::Marquer || c.mot == Fais::Echo) marques.emplace(c.id, m);
            if (c.mot == Fais::Deverrouiller || c.mot == Fais::Ouvrir) for (int p : c.ids) ouvre.emplace(p, m);
            Maitre n = m; n.sure = false; for (int k : c.listes) if (k >= 0) relever(k, n);
        }
    }
    int piece(Cible c) const { return c.genre == Cible::Place ? l.places[size_t(c.i)].piece : c.genre == Cible::Porte ? l.portes[size_t(c.i)].de : c.genre == Cible::Mobile ? l.pieceEn(l.mobiles[size_t(c.i)].p) : -1; }
    /// Les pièces d'où l'on atteint cette chose.
    bool atteint(Cible c, const std::set<int>& ou) const { if (c.genre == Cible::Porte) return ou.count(l.portes[size_t(c.i)].de) || ou.count(l.portes[size_t(c.i)].vers); if (c.genre == Cible::Mobile) { for (int p : lieux[size_t(c.i)]) if (ou.count(p)) return true; return false; } return ou.count(piece(c)) > 0; }
    std::set<int> etendre(std::set<int> s, const std::set<int>& verrous) const { for (bool plus = true; plus;) { plus = false; for (auto& x : l.seuils) if (x.porte < 0 || !verrous.count(x.porte)) { const bool a = s.count(x.a), b = s.count(x.b); if (a != b) s.insert(a ? x.b : x.a), plus = true; } } return s; }
    /// Les portes verrouillées à franchir pour aller de `s` à une pièce, dans l'ordre ; vide si aucune ou si rien n'y mène.
    std::vector<int> barrieres(const std::set<int>& s, int but, const std::set<int>& verrous) const {
        std::map<int, std::vector<int>> chez; std::deque<int> q; for (int p : s) chez[p] = {}, q.push_back(p);
        while (!q.empty()) { const int p = q.front(); q.pop_front(); if (p == but) return chez[p]; for (auto& x : l.seuils) if (x.a == p || x.b == p) { const int o = x.a == p ? x.b : x.a; if (chez.count(o)) continue; auto c = chez[p]; const bool v = x.porte >= 0 && verrous.count(x.porte); if (v) c.push_back(x.porte); chez[o] = c; if (v) q.push_back(o); else q.push_front(o); } }
        return {};
    }

    bool certain(const Condition& c, const Sur& s, int ici) const {
        switch (c.mot) {
        case SiC::Toujours: return true;
        case SiC::Tous: for (auto& x : c.c) if (!certain(x, s, ici)) return false; return true;
        case SiC::Un: for (auto& x : c.c) if (certain(x, s, ici)) return true; return false;
        case SiC::Dans: return ici >= 0 && std::count(c.ids.begin(), c.ids.end(), ici);
        case SiC::Lu: { int n = 0; for (int t : c.ids) n += int(s.faits.count(r.fait(Fait::Texte, t))); return n >= c.combien; }
        case SiC::Agi: { int n = 0; for (int t : c.ids) n += int(s.faits.count(t)); return n >= c.combien; }
        case SiC::Depuis: return c.x <= 0 && s.faits.count(c.ids[0]);
        case SiC::Tient: for (int o : c.ids) if (!s.tenus.count(o) || retires.count(o)) return false; return true;
        default: return false;
        }
    }
    bool possible(const Condition& c, const Sur& s, const Vu& v, int ici) const {
        auto compte = [&](auto f) { int n = 0; for (int i : c.ids) n += f(i) ? 1 : 0; return n >= std::max(1, c.combien); };
        switch (c.mot) {
        case SiC::Tous: for (auto& x : c.c) if (!possible(x, s, v, ici)) return false; return true;
        case SiC::Un: for (auto& x : c.c) if (possible(x, s, v, ici)) return true; return false;
        case SiC::Non: return !certain(c.c[0], s, ici);
        case SiC::Dans: for (int p : c.ids) if (ici >= 0 ? p == ici : v.pieces.count(p) > 0) return true; return false;
        case SiC::Pres: { if (ici < 0) return atteint(c.cible, v.pieces); std::set<int> pres{ici}; for (auto& x : l.seuils) if (x.a == ici || x.b == ici) pres.insert(x.a), pres.insert(x.b); return atteint(c.cible, pres); }
        case SiC::Lu: return compte([&](int t) { return v.faits.count(r.fait(Fait::Texte, t)); });
        case SiC::Agi: return compte([&](int t) { return v.faits.count(t); });
        case SiC::Tient: for (int o : c.ids) if (!v.tenus.count(o)) return false; return true;
        case SiC::Depuis: return v.faits.count(c.ids[0]) > 0;
        case SiC::Marque: { auto i = v.marques.find(c.ids[0]); return i != v.marques.end() && i->second >= c.combien; }
        case SiC::Rodeur: return rodeur || c.present == 0;
        case SiC::Saisi: return rodeur;
        case SiC::Ouverte: for (int p : c.ids) if (v.verrous.count(p)) return false; return true;
        case SiC::Essaye: for (int p : c.ids) if (!s.verrous.count(p) || !atteint({Cible::Porte, p}, v.pieces)) return false; return true;
        case SiC::Lampe: return !c.oui || v.lampe; case SiC::Tourne: return !c.oui || v.lampe; case SiC::Manivelle: return v.lampe;
        case SiC::Courant: return !c.oui || v.courant;
        default: return true;
        }
    }
    /// Jouer une liste en comptant tout ce qu'elle peut donner.
    void peut(int liste, int fois, const Sur& s, Vu& v, int piece, const Condition* si, int fait) const {
        if (liste < 0 || !v.joues.insert(liste).second) return;
        bool ferme = false;
        for (auto& c : r.listes[size_t(liste)]) switch (c.mot) {
            case Fais::Si: case Fais::Choix: for (int k : c.listes) peut(k, fois, s, v, piece, si, fait); break;
            case Fais::Marquer: case Fais::Echo: v.marques[c.id] += fois; v.faits.insert(r.fait(Fait::Marque, c.id)); break;
            case Fais::Texte: v.faits.insert(r.fait(Fait::Texte, c.id)); break;
            case Fais::Donner: v.tenus.insert(c.id); break;
            case Fais::Deverrouiller: case Fais::Ouvrir: for (int p : c.ids) v.verrous.erase(p); break;
            case Fais::Montrer: v.caches.erase(c.id); break;
            case Fais::LampeMain: if (LampeMain(c.sorte) == LampeMain::Donner) v.lampe = true; break;
            case Fais::Courant: if (c.x > 0) v.courant = true; break;
            case Fais::Aller: v.suites.push_back({si, liste, c.id, fait, piece}); break;
            case Fais::Fin: v.fin = true; break;
            case Fais::Verrouiller: ferme = true; break;
            default: break;
        }
        if (ferme && fait >= 0 && !s.faits.count(fait)) v.suites.push_back({si, liste, -1, fait, piece});
    }
    Vu voir(const Sur& s) const {
        Vu v; v.pieces = s.pieces; v.faits = s.faits; v.tenus = s.tenus; v.verrous = s.verrous; v.caches = s.caches; v.marques = s.marques; v.lampe = s.lampe; v.courant = s.courant; v.fin = s.fini;
        std::set<int> quand;
        for (size_t avant = size_t(-1);;) {
            v.pieces = etendre(v.pieces, v.verrous);
            for (auto& [p, o] : r.cles) if (v.verrous.count(p) && v.tenus.count(o) && atteint({Cible::Porte, p}, v.pieces)) v.verrous.erase(p);
            for (size_t i = 0; i < r.objets.size(); ++i) { const auto& o = r.objets[i]; const int f = r.fait(Fait::Objet, int(i)); if (v.faits.count(f) || v.caches.count(o.mobile) || !atteint({Cible::Mobile, o.mobile}, v.pieces) || !possible(o.si, s, v, -1)) continue; v.faits.insert(f); v.tenus.insert(int(i)); peut(o.actes, 1, s, v, piece({Cible::Mobile, o.mobile}), &o.si, f); }
            for (size_t i = 0; i < r.gestes.size(); ++i) { const auto& q = r.gestes[i]; const int f = r.fait(Fait::Geste, int(i)); if (v.faits.count(f) || !atteint(q.ou, v.pieces) || (q.ou.genre == Cible::Mobile && v.caches.count(q.ou.i))) continue; if (!possible(q.si, s, v, -1)) { peut(q.refus, 1, s, v, piece(q.ou), nullptr, -1); continue; } v.faits.insert(f); peut(q.actes, q.fois ? q.fois : 1000, s, v, piece(q.ou), &q.si, f); }
            for (size_t i = 0; i < r.regles.size(); ++i) { const auto& q = r.regles[i]; const int f = r.fait(Fait::Regle, int(i)); if (v.faits.count(f) || (!q.pendant.empty() && !std::count(q.pendant.begin(), q.pendant.end(), s.etape)) || !possible(q.si, s, v, -1)) continue; v.faits.insert(f); peut(q.actes, q.fois ? q.fois : 1000, s, v, -1, &q.si, f); }
            const auto& e = r.etapes[size_t(s.etape)];
            for (size_t k = 0; k < e.quand.size(); ++k) { const auto& q = e.quand[k]; if (quand.count(int(k)) || (!q.toujours && !possible(q.si, s, v, -1))) continue; quand.insert(int(k)); if (q.vers >= 0) v.suites.push_back({q.toujours ? nullptr : &q.si, q.actes, q.vers, -1, -1}); else peut(q.actes, 1, s, v, -1, q.toujours ? nullptr : &q.si, -1); }
            const size_t n = v.pieces.size() + v.faits.size() + v.tenus.size() + quand.size() + v.joues.size() + size_t(v.lampe) + size_t(v.courant) + 100 * (l.portes.size() - v.verrous.size()) + 100 * (l.mobiles.size() - v.caches.size()); if (n == avant) break;
            avant = n;
        }
        return v;
    }

    /// Jouer une liste en ne gardant que ce qui arrive à coup sûr.
    void faire(int liste, Sur& s, const Vu& v, int ici) const {
        if (liste < 0) return;
        for (auto& c : r.listes[size_t(liste)]) switch (c.mot) {
            case Fais::Si: if (certain(c.si, s, ici)) faire(c.listes[0], s, v, ici); else if (!possible(c.si, s, v, ici)) faire(c.listes[1], s, v, ici); break;
            case Fais::Marquer: case Fais::Echo: ++s.marques[c.id]; s.faits.insert(r.fait(Fait::Marque, c.id)); break;
            case Fais::Texte: s.faits.insert(r.fait(Fait::Texte, c.id)); break;
            case Fais::Donner: s.tenus.insert(c.id); break;
            case Fais::Retirer: s.tenus.erase(c.id); break;
            case Fais::Deverrouiller: case Fais::Ouvrir: for (int p : c.ids) s.verrous.erase(p); break;
            case Fais::Verrouiller: for (int p : c.ids) s.verrous.insert(p); break;
            case Fais::Montrer: s.caches.erase(c.id); break;
            case Fais::Cacher: s.caches.insert(c.id); break;
            case Fais::LampeMain: if (LampeMain(c.sorte) == LampeMain::Donner) s.lampe = true; else if (LampeMain(c.sorte) == LampeMain::Retirer || LampeMain(c.sorte) == LampeMain::Poser) s.lampe = false; break;
            case Fais::Courant: s.courant = c.x > 0; break;
            case Fais::Fin: s.fini = true; break;
            default: break;
        }
    }
    void avoirFait(int f, Sur& s, const Vu& v) const {
        if (!s.faits.insert(f).second) return;
        auto maitre = [&](const std::multimap<int, Maitre>& m, int i) { if (m.count(i) != 1) return; const Maitre& q = m.find(i)->second; if (q.genre == Maitre::Geste) avoirFait(r.fait(Fait::Geste, q.i), s, v); else if (q.genre == Maitre::Objet) avoirFait(r.fait(Fait::Objet, q.i), s, v); else if (q.genre == Maitre::Regle) avoirFait(r.fait(Fait::Regle, q.i), s, v); };
        if (f < r.fait(Fait::Objet, 0)) { const auto& q = r.gestes[size_t(f)]; forcer(q.si, s, v); rejoindre(piece(q.ou), s, v); faire(q.actes, s, v, piece(q.ou)); }
        else if (f < r.fait(Fait::Texte, 0)) { const int i = f - r.fait(Fait::Objet, 0); forcer(r.objets[size_t(i)].si, s, v); rejoindre(piece({Cible::Mobile, r.objets[size_t(i)].mobile}), s, v); s.tenus.insert(i); faire(r.objets[size_t(i)].actes, s, v, -1); }
        else if (f < r.fait(Fait::Regle, 0)) maitre(textes, f - r.fait(Fait::Texte, 0));
        else if (f < r.fait(Fait::Etape, 0)) { const auto& q = r.regles[size_t(f - r.fait(Fait::Regle, 0))]; forcer(q.si, s, v); faire(q.actes, s, v, -1); }
        else if (f >= r.fait(Fait::Marque, 0)) maitre(marques, f - r.fait(Fait::Marque, 0));
    }
    /// Être allé là a demandé d'ouvrir ce qui en barrait l'accès.
    void rejoindre(int but, Sur& s, const Vu& v) const {
        for (int p : barrieres(s.pieces, but, s.verrous)) {
            if (!s.verrous.count(p)) continue;
            s.verrous.erase(p); if (auto c = r.cles.find(p); c != r.cles.end() && !ouvre.count(p)) avoirFait(r.fait(Fait::Objet, c->second), s, v);
            else if (ouvre.count(p) == 1 && c == r.cles.end()) { const Maitre& m = ouvre.find(p)->second; if (m.genre == Maitre::Geste) avoirFait(r.fait(Fait::Geste, m.i), s, v); else if (m.genre == Maitre::Objet) avoirFait(r.fait(Fait::Objet, m.i), s, v); }
        }
    }
    void forcer(const Condition& c, Sur& s, const Vu& v) const {
        switch (c.mot) {
        case SiC::Tous: for (auto& x : c.c) forcer(x, s, v); break;
        case SiC::Un: { const Condition* seule = nullptr; int n = 0; for (auto& x : c.c) if (possible(x, s, v, -1)) seule = &x, ++n; if (n == 1) forcer(*seule, s, v); break; }
        case SiC::Lu: { int n = 0; for (int t : c.ids) n += int(v.faits.count(r.fait(Fait::Texte, t))); if (n == c.combien) for (int t : c.ids) if (v.faits.count(r.fait(Fait::Texte, t))) avoirFait(r.fait(Fait::Texte, t), s, v); break; }
        case SiC::Agi: { int n = 0; for (int t : c.ids) n += int(v.faits.count(t)); if (n == c.combien) for (int t : c.ids) if (v.faits.count(t)) avoirFait(t, s, v); break; }
        case SiC::Tient: for (int o : c.ids) if (!s.tenus.count(o)) { bool donne = false; for (auto& w : r.listes) for (auto& x : w) donne |= x.mot == Fais::Donner && x.id == o; s.tenus.insert(o); if (!donne) avoirFait(r.fait(Fait::Objet, o), s, v); } break;
        case SiC::Depuis: avoirFait(c.ids[0], s, v); break;
        case SiC::Marque: { auto m = v.marques.find(c.ids[0]); if (m != v.marques.end() && m->second == c.combien) { auto [a, b] = marques.equal_range(c.ids[0]); for (auto i = a; i != b; ++i) { const Maitre& q = i->second; if (q.genre <= Maitre::Regle) avoirFait(r.fait(q.genre == Maitre::Geste ? Fait::Geste : q.genre == Maitre::Objet ? Fait::Objet : Fait::Regle, q.i), s, v); } } else if (c.combien == 1) avoirFait(r.fait(Fait::Marque, c.ids[0]), s, v); s.marques[c.ids[0]] = std::max(s.marques[c.ids[0]], c.combien); break; }
        default: break;
        }
    }
    /// Toutes les situations où l'on peut se retrouver après une suite, une par groupe de pièces qui communiquent.
    std::vector<Sur> apres(const Sur& s, const Vu& v, const Suite& t) const {
        std::map<std::string, Sur> tout;
        for (int ici : v.pieces) {
            if ((t.piece >= 0 && ici != t.piece) || (t.si && !possible(*t.si, s, v, ici))) continue;
            Sur n = s; rejoindre(ici, n, v); if (t.si) forcer(*t.si, n, v); if (t.fait >= 0) avoirFait(t.fait, n, v); else faire(t.actes, n, v, ici);
            for (int vers = t.vers, tours = 0; vers >= 0 && tours < 20; ++tours) { n.etape = vers; n.faits.insert(r.fait(Fait::Etape, vers)); const int e = r.etapes[size_t(vers)].entree; faire(e, n, v, ici); vers = -1; if (e >= 0) for (auto& c : r.listes[size_t(e)]) if (c.mot == Fais::Aller) vers = c.id; }
            n.pieces = etendre({ici}, n.verrous); tout.emplace(n.cle(), n);
        }
        std::vector<Sur> r2; for (auto& [k, n] : tout) r2.push_back(n); return r2;
    }

    // Dire pourquoi, avec les mots du récit.
    std::string nomFait(int f) const { return f < r.fait(Fait::Objet, 0) ? r.gestes[size_t(f)].id : r.objets[size_t(f - r.fait(Fait::Objet, 0))].id; }
    std::string acces(int but, const Sur& s, const Vu& v, std::vector<std::string>& pile) const {
        const auto b = barrieres(v.pieces, but, v.verrous); const std::string p = g(l.pieces[size_t(but)].id); if (b.empty()) return p + ", qu'aucun passage ne relie";
        const int d = b[0]; std::string t = p + ", derrière " + g(l.portes[size_t(d)].id) + " verrouillée"; const std::string cleDe = "porte " + l.portes[size_t(d)].id; for (auto& x : pile) if (x == cleDe) return t;
        pile.push_back(cleDe);
        if (auto c = r.cles.find(d); c != r.cles.end()) return t + ", qui s'ouvre avec " + objet(c->second, s, v, pile);
        if (auto m = ouvre.find(d); m != ouvre.end()) { if (m->second.genre == Maitre::Geste) return t + ", que le geste " + geste(m->second.i, s, v, pile) + " ouvre"; return t + ", que rien n'a encore ouverte"; }
        return t + ", que rien n'ouvre";
    }
    std::string objet(int i, const Sur& s, const Vu& v, std::vector<std::string>& pile) const {
        const auto& o = r.objets[size_t(i)]; for (auto& x : pile) if (x == "objet " + o.id) return g(o.id) + " : cet objet est enfermé derrière lui-même";
        pile.push_back("objet " + o.id); if (v.tenus.count(i)) return g(o.id);
        if (v.caches.count(o.mobile)) return g(o.id) + ", qui est caché et que rien ne montre";
        if (!atteint({Cible::Mobile, o.mobile}, v.pieces)) return g(o.id) + ", qui est dans " + acces(lieux[size_t(o.mobile)][0], s, v, pile);
        return g(o.id) + ", qu'on ne peut pas prendre : " + manque(o.si, s, v, pile);
    }
    std::string geste(int i, const Sur& s, const Vu& v, std::vector<std::string>& pile) const {
        const auto& q = r.gestes[size_t(i)]; for (auto& x : pile) if (x == "geste " + q.id) return g(q.id) + " (qui dépend de lui-même)";
        pile.push_back("geste " + q.id); if (v.faits.count(r.fait(Fait::Geste, i))) return g(q.id);
        if (!atteint(q.ou, v.pieces)) return g(q.id) + ", à faire dans " + acces(piece(q.ou), s, v, pile);
        return g(q.id) + ", qui demande " + manque(q.si, s, v, pile);
    }
    std::string manque(const Condition& c, const Sur& s, const Vu& v, std::vector<std::string>& pile) const {
        switch (c.mot) {
        case SiC::Tous: for (auto& x : c.c) if (!possible(x, s, v, -1)) return manque(x, s, v, pile); break;
        case SiC::Un: return manque(c.c[0], s, v, pile);
        case SiC::Non: return "le contraire d'une chose déjà sûre";
        case SiC::Dans: return "d'être dans " + acces(c.ids[0], s, v, pile);
        case SiC::Pres: return "d'être près d'une chose dans " + acces(piece(c.cible), s, v, pile);
        case SiC::Tient: for (int o : c.ids) if (!v.tenus.count(o)) return objet(o, s, v, pile); break;
        case SiC::Agi: for (int f : c.ids) if (!v.faits.count(f)) return f < r.fait(Fait::Objet, 0) ? geste(f, s, v, pile) : objet(f - r.fait(Fait::Objet, 0), s, v, pile); break;
        case SiC::Lu: for (int t : c.ids) if (!v.faits.count(r.fait(Fait::Texte, t))) { auto m = textes.find(t); const std::string n = "le texte " + g(r.textes[size_t(t)].id); return n + (m == textes.end() ? ", que rien n'affiche" : m->second.genre == Maitre::Geste ? ", par le geste " + geste(m->second.i, s, v, pile) : ", qu'on a pu manquer avant cette étape"); } break;
        case SiC::Marque: return "la marque " + g(r.marques[size_t(c.ids[0])]) + (c.combien > 1 ? " posée " + std::to_string(c.combien) + " fois" : "") + ", qu'on ne peut plus obtenir";
        case SiC::Depuis: return "une chose qui n'est pas arrivée et ne peut plus arriver";
        case SiC::Rodeur: case SiC::Saisi: return "le rôdeur, qu'aucun acte ne rend présent";
        case SiC::Ouverte: return "que " + g(l.portes[size_t(c.ids[0])].id) + " s'ouvre, mais elle est verrouillée";
        case SiC::Lampe: case SiC::Tourne: case SiC::Manivelle: return "la lampe à manivelle, que rien ne donne";
        case SiC::Courant: return "le courant, que rien ne rend";
        case SiC::Essaye: return "d'essayer une porte qui n'est pas verrouillée ou qu'on n'atteint pas";
        default: break;
        }
        return "une condition impossible";
    }

    bool juger(std::string& err) const {
        Sur s; s.etape = r.debut; s.lampe = r.lampe; s.courant = r.courant > 0; s.verrous.insert(r.verrous.begin(), r.verrous.end()); s.caches.insert(r.caches.begin(), r.caches.end()); const int ici = r.depart >= 0 ? l.places[size_t(r.depart)].piece : l.pieceEn(l.depart); s.pieces = {ici};
        s = apres(s, voir(s), {nullptr, -1, r.debut, -1, ici})[0];
        std::map<std::string, int> connus; std::vector<Sur> etats; std::vector<std::vector<int>> avant; std::vector<uint8_t> finit; std::set<int> atteintes; std::deque<int> file;
        auto mettre = [&](const Sur& x) { auto [i, neuf] = connus.emplace(x.cle(), int(etats.size())); if (neuf) etats.push_back(x), avant.emplace_back(), finit.push_back(0), file.push_back(i->second); return i->second; };
        mettre(s); std::vector<int> fins;
        while (!file.empty() && etats.size() < 6000) {
            const int k = file.front(); file.pop_front(); const Sur e = etats[size_t(k)]; atteintes.insert(e.etape); for (int f : e.faits) if (f >= r.fait(Fait::Etape, 0) && f < r.fait(Fait::Marque, 0)) atteintes.insert(f - r.fait(Fait::Etape, 0));
            const Vu v = voir(e); if (v.fin) { fins.push_back(k); if (e.fini) continue; }
            bool sort = v.fin; for (auto& t : v.suites) for (auto& n : apres(e, v, t)) { sort |= t.vers >= 0; avant[size_t(mettre(n))].push_back(k); }
            if (sort) continue;
            const auto& etape = r.etapes[size_t(e.etape)]; std::string pourquoi; std::vector<std::string> pile;
            for (auto& q : etape.quand) if (q.vers >= 0 && pourquoi.empty()) pourquoi = " Pour passer à " + g(r.etapes[size_t(q.vers)].id) + ", il faut " + manque(q.si, e, v, pile) + ".";
            err = "Étape " + g(etape.id) + " : on peut y rester sans issue." + (pourquoi.empty() ? " Rien n'en sort : ni « vers », ni « aller », ni « fin »." : pourquoi); return false;
        }
        for (size_t i = 0; i < r.etapes.size(); ++i) if (!atteintes.count(int(i)) && file.empty()) {
            bool cite = false; for (size_t a = 0; a < r.etapes.size(); ++a) for (auto& q : r.etapes[a].quand) if (q.vers == int(i) && atteintes.count(int(a))) { const Sur* e = nullptr; for (auto& x : etats) if (x.etape == int(a)) { e = &x; break; } std::vector<std::string> pile; if (e) { const Vu v = voir(*e); if (!possible(q.si, *e, v, -1)) { err = "Étape " + g(r.etapes[i].id) + " : inatteignable. Depuis " + g(r.etapes[a].id) + ", il faut " + manque(q.si, *e, v, pile) + "."; return false; } cite = true; } }
            err = "Étape " + g(r.etapes[i].id) + (cite ? " : inatteignable, une autre suite passe toujours avant." : " : inatteignable, aucune étape atteinte n'y mène."); return false;
        }
        if (fins.empty()) { err = "Le récit n'a pas de fin atteignable : aucun acte « fin » ne peut se jouer."; return false; }
        for (int f : fins) finit[size_t(f)] = 1;
        while (!fins.empty()) { const int k = fins.back(); fins.pop_back(); for (int a : avant[size_t(k)]) if (!finit[size_t(a)]) finit[size_t(a)] = 1, fins.push_back(a); }
        if (file.empty()) for (size_t i = 0; i < etats.size(); ++i) if (!finit[i]) { err = "Étape " + g(r.etapes[size_t(etats[i].etape)].id) + " : à partir de là, on tourne en rond sans jamais pouvoir finir."; return false; }
        return true;
    }
};
}
bool Recit::finissable(const Lieu& l, std::string& err) const { return Issue(l, *this).juger(err); }
}  // namespace traque
