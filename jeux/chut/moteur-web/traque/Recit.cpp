// Lire un récit et refuser d'une phrase tout ce qu'on ne comprend pas. Rien n'est ignoré en silence.
#include "Recit.hpp"
namespace traque {
using sm::Json;
const std::vector<std::string> MOMENTS{"calme", "attente", "menace", "poursuite", "relache", "fin"};
namespace {
struct Refus { std::string phrase; };
[[noreturn]] void refuser(const std::string& ou, const std::string& quoi) { throw Refus{ou + " : " + quoi}; }
std::string g(const std::string& s) { return "« " + s + " »"; }

struct Lecture {
    const Lieu& l; Recit& r; const std::vector<std::string>& recettes; std::map<std::string, std::string> roles; std::map<std::string, int> sons;

    void mots(const Json& j, const std::string& ou, std::initializer_list<const char*> permis) const {
        if (j.genre != Json::Objet) refuser(ou, "il faut un objet { … }");
        std::set<std::string> vus;
        for (auto& [k, v] : j.o) {
            if (!vus.insert(k).second) refuser(ou, "le mot " + g(k) + " est écrit deux fois");
            bool su = k == "commentaire"; for (auto p : permis) su |= k == p;
            if (!su) { std::string s; for (auto p : permis) s += (s.empty() ? "" : ", ") + std::string(p); refuser(ou, "mot inconnu " + g(k) + " (permis : " + s + ")"); }
        }
    }
    static bool a(const Json& j, const char* k) { for (auto& [n, v] : j.o) if (n == k) return true; return false; }
    float nombre(const Json& j, const char* k, const std::string& ou, float defaut, float bas = -1e6f, float haut = 1e6f) const {
        if (!a(j, k)) return defaut;
        const Json& v = j[k]; if (v.genre != Json::Nombre) refuser(ou, g(k) + " doit être un nombre"); if (v.n < bas || v.n > haut) refuser(ou, g(k) + " vaut " + v.texte() + ", hors de " + Json(double(bas)).texte() + " à " + Json(double(haut)).texte()); return float(v.n);
    }
    bool vrai(const Json& j, const char* k, const std::string& ou, bool defaut) const { if (!a(j, k)) return defaut; if (j[k].genre != Json::Vrai) refuser(ou, g(k) + " doit être true ou false"); return j[k].b; }
    std::string texte(const Json& j, const char* k, const std::string& ou, bool obligatoire = true) const { if (!a(j, k) && !obligatoire) return ""; if (j[k].genre != Json::Texte || j[k].t.empty()) refuser(ou, g(k) + " doit être un texte"); return j[k].t; }
    std::string role(const std::string& s, const std::string& ou) const { if (s.empty() || s[0] != '@') return s; auto i = roles.find(s.substr(1)); if (i == roles.end()) refuser(ou, "rôle inconnu " + g(s)); return i->second; }
    std::vector<std::string> liste(const Json& v, const std::string& ou) const {
        std::vector<std::string> s; if (v.genre == Json::Texte) s.push_back(v.t); else if (v.genre == Json::Liste) for (auto& x : v.l) { if (x.genre != Json::Texte) refuser(ou, "la liste ne doit contenir que des identifiants"); s.push_back(x.t); }
        if (s.empty()) refuser(ou, "il faut un identifiant ou une liste d'identifiants");
        return s;
    }
    template <class T> int dans(const std::vector<T>& v, const std::string& brut, const char* quoi, const std::string& ou) const { const std::string id = role(brut, ou); const int i = Lieu::cherche(v, id); if (i < 0) refuser(ou, std::string(quoi) + " " + g(id) + " n'existe pas"); return i; }
    template <class T> std::vector<int> tous(const std::vector<T>& v, const Json& j, const char* quoi, const std::string& ou) const { std::vector<int> r; for (auto& s : liste(j, ou)) r.push_back(dans(v, s, quoi, ou)); return r; }
    Cible cible(const std::string& brut, const std::string& ou, bool place = true) const {
        const std::string id = role(brut, ou); if (int i = Lieu::cherche(l.portes, id); i >= 0) return {Cible::Porte, i};
        const int p = Lieu::cherche(l.places, id), m = Lieu::cherche(l.mobiles, id); if (p >= 0 && (place || m < 0)) return {Cible::Place, p}; if (m >= 0) return {Cible::Mobile, m};
        refuser(ou, "ni place, ni mobile, ni porte ne s'appelle " + g(id));
    }
    int vue(Cible c) { for (size_t i = 0; i < r.vues.size(); ++i) if (r.vues[i] == c) return int(i); r.vues.push_back(c); return int(r.vues.size()) - 1; }
    int marque(const std::string& s) { for (size_t i = 0; i < r.marques.size(); ++i) if (r.marques[i] == s) return int(i); r.marques.push_back(s); return int(r.marques.size()) - 1; }
    std::string recette(const std::string& s, const std::string& ou) const { if (recettes.empty()) return s; for (auto& x : recettes) if (x == s) return s; refuser(ou, "aucun son ne s'appelle " + g(s)); }
    P3 point(const Json& j, const std::string& ou) const { if (j.l.size() != 3 || j.l[0].genre != Json::Nombre || j.l[1].genre != Json::Nombre || j.l[2].genre != Json::Nombre) refuser(ou, "un point s'écrit [x,y,z]"); return {float(j.l[0].n), float(j.l[1].n), float(j.l[2].n)}; }
    Ou endroit(const Json& j, const std::string& ou) const {
        Ou o; auto nom = [&](const std::string& s) { if (s == "joueur") o.genre = Ou::Joueur; else if (s == "rodeur") o.genre = Ou::Rodeur; else o.genre = Ou::Chose, o.c = cible(s, ou); };
        if (j.genre == Json::Texte) nom(j.t);
        else if (j.genre == Json::Liste) o.genre = Ou::Point, o.p = point(j, ou);
        else if (j.genre == Json::Objet) {
            mots(j, ou, {"de", "haut", "derriere", "decale"}); nom(texte(j, "de", ou)); o.p.z = nombre(j, "haut", ou, 0, -20, 20); o.derriere = nombre(j, "derriere", ou, 0, -30, 30);
            if (o.derriere != 0 && o.genre != Ou::Joueur) refuser(ou, "« derriere » ne va qu'avec « joueur »");
            if (a(j, "decale")) { const Json& d = j["decale"]; if (d.l.size() != 2 || d.l[0].genre != Json::Nombre || d.l[1].genre != Json::Nombre) refuser(ou, "« decale » s'écrit [dx,dy]"); o.p.x = float(d.l[0].n); o.p.y = float(d.l[1].n); }
        } else refuser(ou, "il faut dire où : un identifiant, « joueur », « rodeur », [x,y,z] ou {\"de\":…}");
        return o;
    }
    int momentDe(const std::string& s, const std::string& ou) const { for (size_t i = 0; i < MOMENTS.size(); ++i) if (MOMENTS[i] == s) return int(i); refuser(ou, "le moment " + g(s) + " n'existe pas"); }

    Condition si(const Json& j, const std::string& ou) {
        Condition c; if (j.genre != Json::Objet || j.o.empty()) refuser(ou, "une condition est un objet non vide");
        static const std::pair<const char*, SiC> noms[] = {{"tous", SiC::Tous}, {"un", SiC::Un}, {"non", SiC::Non}, {"dans", SiC::Dans}, {"pres", SiC::Pres}, {"lu", SiC::Lu}, {"tient", SiC::Tient}, {"agi", SiC::Agi}, {"regarde", SiC::Regarde}, {"a_vu", SiC::AVu}, {"quitte_des_yeux", SiC::Quitte}, {"hors_champ", SiC::HorsChamp}, {"depuis", SiC::Depuis}, {"temps", SiC::Temps}, {"bruit", SiC::Bruit}, {"silence", SiC::Silence}, {"rodeur", SiC::Rodeur}, {"ouverte", SiC::Ouverte}, {"fermee", SiC::Fermee}, {"verrouillee", SiC::Verrouillee}, {"essaye", SiC::Essaye}, {"marque", SiC::Marque}, {"lampe", SiC::Lampe}, {"tourne", SiC::Tourne}, {"accroupi", SiC::Accroupi}, {"retient", SiC::Retient}, {"manivelle", SiC::Manivelle}, {"courant", SiC::Courant}, {"saisi", SiC::Saisi}, {"intensite", SiC::Intensite}};
        static const std::set<std::string> precisions{"distance", "depuis", "dans_le_noir", "au_moins", "temps", "commentaire"};
        std::string m; for (auto& [k, v] : j.o) { bool su = false; for (auto& n : noms) if (k == n.first) { su = true; const bool deux = k == "depuis" || k == "temps"; if (m.empty() || !deux) { if (!m.empty() && !(m == "depuis" || m == "temps")) refuser(ou, "deux conditions dans le même objet, " + g(m) + " et " + g(k) + " : les réunir par « tous » ou « un »"); m = k; } } if (!su && !precisions.count(k)) refuser(ou, "condition inconnue " + g(k)); }
        if (a(j, "depuis") && m == "temps") m = "depuis";
        if (m.empty()) refuser(ou, "aucune condition reconnue");
        for (auto& n : noms) if (m == n.first) c.mot = n.second;
        const Json& v = j[m]; const std::string la = ou + ", " + m; auto precis = [&](std::initializer_list<const char*> p) { std::vector<const char*> t{m.c_str()}; t.insert(t.end(), p); for (auto& [k, x] : j.o) { bool su = k == "commentaire"; for (auto q : t) su |= k == q; if (!su) refuser(la, "la précision " + g(k) + " ne va pas ici"); } };
        auto oui = [&] { precis({}); c.oui = vrai(j, m.c_str(), la, true); };
        switch (c.mot) {
        case SiC::Tous: case SiC::Un: precis({}); if (v.genre != Json::Liste || v.l.empty()) refuser(la, "il faut une liste de conditions"); for (auto& x : v.l) c.c.push_back(si(x, la)); break;
        case SiC::Non: precis({}); c.c.push_back(si(v, la)); break;
        case SiC::Dans: precis({}); c.ids = tous(l.pieces, v, "la pièce", la); break;
        case SiC::Pres: precis({"distance"}); c.cible = cible(texte(j, "pres", la), la); c.distance = nombre(j, "distance", la, 2, .3f, 100); break;
        case SiC::Lu: precis({"au_moins"}); c.ids = tous(r.textes, v, "le texte", la); c.combien = int(nombre(j, "au_moins", la, float(c.ids.size()), 1, float(c.ids.size()))); break;
        case SiC::Tient: precis({}); c.ids = tous(r.objets, v, "l'objet", la); break;
        case SiC::Agi: precis({"au_moins"}); for (auto& s : liste(v, la)) { const int q = Lieu::cherche(r.gestes, s), o = Lieu::cherche(r.objets, s); if (q < 0 && o < 0) refuser(la, "aucun geste ni objet ne s'appelle " + g(s)); c.ids.push_back(q >= 0 ? r.fait(Fait::Geste, q) : r.fait(Fait::Objet, o)); } c.combien = int(nombre(j, "au_moins", la, float(c.ids.size()), 1, float(c.ids.size()))); break;
        case SiC::Regarde: precis({"distance", "depuis", "dans_le_noir"}); c.vue = vue(cible(texte(j, "regarde", la), la, false)); c.distance = nombre(j, "distance", la, 6, .5f, 60); c.x = nombre(j, "depuis", la, 0, 0, 600); c.oui = !vrai(j, "dans_le_noir", la, false); break;
        case SiC::AVu: precis({}); c.vue = vue(cible(texte(j, "a_vu", la), la, false)); break;
        case SiC::Quitte: precis({"depuis"}); c.vue = vue(cible(texte(j, "quitte_des_yeux", la), la, false)); c.x = nombre(j, "depuis", la, 0, 0, 600); break;
        case SiC::HorsChamp: precis({"depuis"}); c.vue = vue(cible(texte(j, "hors_champ", la), la, false)); c.x = nombre(j, "depuis", la, 0, 0, 600); break;
        case SiC::Temps: precis({}); c.x = nombre(j, "temps", la, 0, 0, 36000); break;
        case SiC::Depuis: {
            precis({"temps"}); const std::string s = texte(j, "depuis", la); c.x = nombre(j, "temps", la, 0, 0, 36000); int n = 0;
            auto voir = [&](Fait f, int i) { if (i >= 0) ++n, c.ids = {r.fait(f, i)}; };
            voir(Fait::Geste, Lieu::cherche(r.gestes, s)); voir(Fait::Objet, Lieu::cherche(r.objets, s)); voir(Fait::Texte, Lieu::cherche(r.textes, s)); voir(Fait::Regle, Lieu::cherche(r.regles, s)); voir(Fait::Etape, Lieu::cherche(r.etapes, s)); for (size_t i = 0; i < r.marques.size(); ++i) if (r.marques[i] == s) voir(Fait::Marque, int(i));
            if (!n) refuser(la, "ni geste, ni objet, ni texte, ni règle, ni étape, ni marque ne s'appelle " + g(s));
            if (n > 1) refuser(la, g(s) + " désigne plusieurs choses : un geste et un texte, par exemple");
            break;
        }
        case SiC::Bruit: precis({}); c.x = nombre(j, "bruit", la, 0, 0, 100); break;
        case SiC::Silence: precis({}); c.x = nombre(j, "silence", la, 0, 0, 3600); break;
        case SiC::Rodeur: {
            precis({}); mots(v, la, {"present", "moins_de", "plus_de", "dans", "pres", "distance", "allure", "alerte", "vu"}); if (v.o.empty()) refuser(la, "il faut dire quoi du rôdeur");
            auto trois = [&](const char* k) { return a(v, k) ? int(vrai(v, k, la, true)) : -1; }; c.present = trois("present"); c.alerte = trois("alerte"); c.vu = trois("vu"); c.moins = nombre(v, "moins_de", la, -1, 0, 500); c.plus = nombre(v, "plus_de", la, -1, 0, 500);
            if (a(v, "dans")) c.pieces = tous(l.pieces, v["dans"], "la pièce", la);
            if (a(v, "pres")) c.cible = cible(texte(v, "pres", la), la), c.distance = nombre(v, "distance", la, 2, .3f, 100); else if (a(v, "distance")) refuser(la, "« distance » va avec « pres »");
            if (a(v, "allure")) for (auto& s : liste(v["allure"], la)) { static const char* al[] = {"", "immobile", "ecoute", "marche", "cherche", "poursuit"}; int k = 0; for (int i = 1; i < 6; ++i) if (s == al[i]) k = i; if (!k) refuser(la, "l'allure " + g(s) + " n'existe pas"); c.allures |= 1u << k; }
            break;
        }
        case SiC::Ouverte: case SiC::Fermee: case SiC::Verrouillee: case SiC::Essaye: precis({}); c.ids = tous(l.portes, v, "la porte", la); break;
        case SiC::Marque: { precis({"au_moins"}); const std::string s = texte(j, "marque", la); int k = -1; for (size_t i = 0; i < r.marques.size(); ++i) if (r.marques[i] == s) k = int(i); if (k < 0) refuser(la, "aucun acte ne pose la marque " + g(s)); c.ids = {k}; c.combien = int(nombre(j, "au_moins", la, 1, 1, 1000)); break; }
        case SiC::Lampe: case SiC::Tourne: case SiC::Accroupi: case SiC::Retient: case SiC::Courant: oui(); break;
        case SiC::Manivelle: precis({}); c.x = nombre(j, "manivelle", la, 0, 0, 3600); break;
        case SiC::Saisi: precis({}); c.x = nombre(j, "saisi", la, 1, 1, 1000); break;
        case SiC::Intensite: precis({}); for (auto& s : liste(v, la)) { const int k = s == "douce" ? 0 : s == "normale" ? 1 : s == "terrible" ? 2 : -1; if (k < 0) refuser(la, "l'intensité " + g(s) + " n'existe pas"); c.ids.push_back(k); } break;
        case SiC::Toujours: break;
        }
        return c;
    }

    int actes(const Json& j, const std::string& ou) {
        if (j.genre != Json::Liste) refuser(ou, "il faut une liste d'actes [ … ]");
        Actes v; int n = 0; for (auto& x : j.l) v.push_back(acte(x, ou + ", acte " + std::to_string(++n)));
        r.listes.push_back(std::move(v)); return int(r.listes.size()) - 1;
    }
    Acte acte(const Json& j, const std::string& ou) {
        if (j.genre != Json::Objet || j.o.empty()) refuser(ou, "un acte est un objet non vide");
        static const std::pair<const char*, Fais> noms[] = {{"attendre", Fais::Attendre}, {"si", Fais::Si}, {"au_choix", Fais::Choix}, {"marquer", Fais::Marquer}, {"effacer", Fais::Effacer}, {"aller", Fais::Aller}, {"bouger", Fais::Bouger}, {"pencher", Fais::Pencher}, {"balancer", Fais::Balancer}, {"montrer", Fais::Montrer}, {"cacher", Fais::Cacher}, {"ouvrir", Fais::Ouvrir}, {"fermer", Fais::Fermer}, {"verrouiller", Fais::Verrouiller}, {"deverrouiller", Fais::Deverrouiller}, {"bruit", Fais::Bruit}, {"taire", Fais::Taire}, {"echo", Fais::Echo}, {"courant", Fais::Courant}, {"lampes", Fais::Lampes}, {"lampe", Fais::LampeMain}, {"donner", Fais::Donner}, {"retirer", Fais::Retirer}, {"texte", Fais::Texte}, {"moment", Fais::Moment}, {"peur", Fais::Peur}, {"repere", Fais::Repere}, {"noir", Fais::Noir}, {"fin", Fais::Fin}, {"rodeur", Fais::Rodeur}};
        Acte c; std::string m; for (auto& [k, v] : j.o) for (auto& n : noms) if (k == n.first) { if (!m.empty()) refuser(ou, "deux actes dans le même objet, " + g(m) + " et " + g(k)); m = k; c.mot = n.second; }
        if (m.empty()) refuser(ou, "acte inconnu " + g(j.o[0].first));
        const std::string la = ou + " (" + m + ")"; const Json& v = j[m]; const char* k = m.c_str();
        auto mobile = [&] { c.id = dans(l.mobiles, texte(j, k, la), "le mobile", la); if (l.mobiles[size_t(c.id)].porte >= 0) refuser(la, g(l.mobiles[size_t(c.id)].id) + " est une porte : utiliser ouvrir ou fermer"); };
        auto lieu = [&](const char* q, bool obligatoire) { c.aOu = a(j, q); if (c.aOu) c.ou = endroit(j[q], la); else if (obligatoire) refuser(la, "il manque " + g(q)); };
        switch (c.mot) {
        case Fais::Attendre: mots(j, la, {k}); c.x = nombre(j, k, la, 0, 0, 3600); break;
        case Fais::Si: mots(j, la, {k, "alors", "sinon"}); c.si = si(v, la); if (!a(j, "alors") && !a(j, "sinon")) refuser(la, "il manque « alors »"); c.listes = {a(j, "alors") ? actes(j["alors"], la + ", alors") : -1, a(j, "sinon") ? actes(j["sinon"], la + ", sinon") : -1}; break;
        case Fais::Choix: mots(j, la, {k}); if (v.genre != Json::Liste || v.l.empty()) refuser(la, "il faut une liste de listes d'actes"); for (auto& x : v.l) c.listes.push_back(actes(x, la)); break;
        case Fais::Marquer: case Fais::Effacer: mots(j, la, {k}); c.id = marque(texte(j, k, la)); break;
        case Fais::Aller: mots(j, la, {k}); c.id = dans(r.etapes, texte(j, k, la), "l'étape", la); break;
        case Fais::Bouger: mots(j, la, {k, "vers", "cap", "vu", "en"}); mobile(); lieu("vers", false); c.aCap = a(j, "cap"); c.cap = nombre(j, "cap", la, 0) * RAD; if (!c.aOu && !c.aCap) refuser(la, "il faut « vers » ou « cap »"); c.vu = vrai(j, "vu", la, false); c.en = nombre(j, "en", la, 0, 0, 600); if (c.en > 0 && !c.vu) refuser(la, "« en » demande \"vu\":true, sinon personne ne le voit glisser"); break;
        case Fais::Pencher: mots(j, la, {k, "angle", "roulis", "en", "vu"}); mobile(); c.roulis = a(j, "roulis"); if (c.roulis == a(j, "angle")) refuser(la, "il faut « angle » ou « roulis », pas les deux"); c.x = nombre(j, c.roulis ? "roulis" : "angle", la, 0, -360, 360) * RAD; c.en = nombre(j, "en", la, 0, 0, 600); c.vu = vrai(j, "vu", la, true); break;
        case Fais::Balancer: mots(j, la, {k, "angle", "periode"}); mobile(); c.x = nombre(j, "angle", la, 6, 0, 90) * RAD; c.en = nombre(j, "periode", la, 2, .2f, 60); break;
        case Fais::Montrer: case Fais::Cacher: mots(j, la, {k, "vu"}); mobile(); c.vu = vrai(j, "vu", la, false); break;
        case Fais::Ouvrir: mots(j, la, {k, "part", "en", "muet", "sursaut"}); c.ids = tous(l.portes, v, "la porte", la); c.x = nombre(j, "part", la, 1, 0, 1); c.en = nombre(j, "en", la, 1.2f, .05f, 600); c.muet = vrai(j, "muet", la, false); break;
        case Fais::Fermer: mots(j, la, {k, "claque", "en", "muet", "sursaut"}); c.ids = tous(l.portes, v, "la porte", la); c.claque = vrai(j, "claque", la, false); c.en = nombre(j, "en", la, c.claque ? .18f : 1.2f, .05f, 600); c.muet = vrai(j, "muet", la, false); break;
        case Fais::Verrouiller: case Fais::Deverrouiller: mots(j, la, {k}); c.ids = tous(l.portes, v, "la porte", la); break;
        case Fais::Bruit:
            mots(j, la, {k, "a", "force", "matiere", "portee", "couvre", "attire", "tenu", "dure", "rythme", "sursaut"}); c.recette = recette(texte(j, k, la), la); lieu("a", true); c.force = nombre(j, "force", la, 1, 0, 4); c.matiere = texte(j, "matiere", la, false); c.portee = nombre(j, "portee", la, 0, 0, 200); c.couvre = nombre(j, "couvre", la, 0, 0, 200); c.attire = vrai(j, "attire", la, c.couvre <= 0); c.nom = texte(j, "tenu", la, false); c.dure = nombre(j, "dure", la, -1, 0, 3600);
            if (c.nom.empty() && (a(j, "dure") || a(j, "rythme") || c.couvre > 0)) refuser(la, "« dure », « rythme » et « couvre » demandent un son tenu : ajouter \"tenu\":\"un nom\"");
            if (c.couvre > 0 && c.portee <= 0) refuser(la, "« couvre » demande une « portee »");
            if (a(j, "rythme")) { const Json& t = j["rythme"]; if (t.l.size() != 2 || t.l[0].n <= 0 || t.l[1].n < 0) refuser(la, "« rythme » s'écrit [secondes de son, secondes de silence]"); c.marche = float(t.l[0].n); c.arret = float(t.l[1].n); }
            if (!c.nom.empty()) son(c.nom);
            break;
        case Fais::Taire: mots(j, la, {k}); c.nom = texte(j, k, la); if (c.nom != "tout" && !sons.count(c.nom)) attendus.emplace_back(la, c.nom); break;
        case Fais::Echo: mots(j, la, {k, "a", "retard", "dure", "de_plus", "recette"}); c.nom = texte(j, k, la); son(c.nom); c.id = marque(c.nom); lieu("a", true); c.recette = recette(a(j, "recette") ? texte(j, "recette", la) : "echo-de-soi", la); c.retard = nombre(j, "retard", la, 1, .1f, 10); c.dure = nombre(j, "dure", la, 15, 1, 600); c.combien = int(nombre(j, "de_plus", la, 0, 0, 10)); break;
        case Fais::Courant: mots(j, la, {k, "en", "vacille"}); c.x = nombre(j, k, la, 1, 0, 1); c.en = nombre(j, "en", la, 0, 0, 600); c.vacille = vrai(j, "vacille", la, false); break;
        case Fais::Lampes: mots(j, la, {k, "a", "en", "vacille"}); c.ids = tous(l.lampes, v, "la lampe", la); c.x = nombre(j, "a", la, 1, 0, 1); c.en = nombre(j, "en", la, 0, 0, 600); c.vacille = vrai(j, "vacille", la, false); break;
        case Fais::LampeMain: {
            static const char* q[] = {"donner", "retirer", "eteindre", "pleine", "poser", "tourner", "arreter"}; const std::string s = texte(j, k, la); c.sorte = -1; for (int i = 0; i < 7; ++i) if (s == q[i]) c.sorte = i; if (c.sorte < 0) refuser(la, "on ne sait pas " + g(s) + " une lampe");
            const auto f = LampeMain(c.sorte); if (f == LampeMain::Tourner) mots(j, la, {k, "a", "en", "dure"}); else if (f == LampeMain::Poser) mots(j, la, {k, "a"}); else mots(j, la, {k});
            lieu("a", f == LampeMain::Poser); c.en = nombre(j, "en", la, 1, 0, 60); c.dure = nombre(j, "dure", la, -1, 0, 3600); if (f >= LampeMain::Poser && r.lampeMobile < 0) refuser(la, "il faut dire quel objet du lieu est la lampe : etat.lampe.mobile"); break;
        }
        case Fais::Donner: case Fais::Retirer: mots(j, la, {k}); c.id = dans(r.objets, texte(j, k, la), "l'objet", la); break;
        case Fais::Texte: mots(j, la, {k}); c.id = dans(r.textes, texte(j, k, la), "le texte", la); break;
        case Fais::Moment: mots(j, la, {k, "tenir"}); c.vu = vrai(j, "tenir", la, false); c.id = momentDe(texte(j, k, la), la); break;
        case Fais::Peur: mots(j, la, {k, "dure"}); c.x = nombre(j, k, la, 0, 0, 1); c.dure = nombre(j, "dure", la, 5, 0, 3600); break;
        case Fais::Repere: mots(j, la, {k}); if (v.genre == Json::Texte) c.id = dans(l.places, v.t, "la place", la); else if (v.genre != Json::Vrai || !v.b) refuser(la, "« repere » vaut true ou une place"); break;
        case Fais::Noir: mots(j, la, {k, "en"}); c.x = nombre(j, k, la, 1, 0, 1); c.en = nombre(j, "en", la, 1, 0, 600); break;
        case Fais::Fin: mots(j, la, {k, "en"}); if (!vrai(j, k, la, true)) refuser(la, "« fin » vaut true"); c.en = nombre(j, "en", la, 3, 0, 600); break;
        case Fais::Rodeur: {
            static const char* q[] = {"present", "absent", "ronde", "passer", "garder", "zone", "attirer", "sourd", "inoffensif"}; const std::string s = texte(j, k, la); c.sorte = -1; for (int i = 0; i < 9; ++i) if (s == q[i]) c.sorte = i;
            if (c.sorte < 0) refuser(la, "ordre inconnu " + g(s) + " pour le rôdeur");
            switch (Ordre(c.sorte)) {
            case Ordre::Present: mots(j, la, {k, "a", "ecrit", "immobile", "cap", "sursaut"}); lieu("a", true); c.ecrit = vrai(j, "ecrit", la, false); c.immobile = vrai(j, "immobile", la, false); c.aCap = a(j, "cap"); c.cap = nombre(j, "cap", la, 0) * RAD; break;
            case Ordre::Absent: mots(j, la, {k, "ecrit", "sursaut"}); c.ecrit = vrai(j, "ecrit", la, false); break;
            case Ordre::Ronde: mots(j, la, {k, "ronde"}); if (a(j, "ronde")) c.id = dans(l.rondes, texte(j, "ronde", la), "la ronde", la); break;
            case Ordre::Passer: { mots(j, la, {k, "par", "puis"}); c.ids = tous(l.places, j["par"], "la place", la); const std::string p = a(j, "puis") ? texte(j, "puis", la) : "absent"; c.id = p == "absent" ? 0 : p == "ronde" ? 1 : p == "ecoute" ? 2 : -1; if (c.id < 0) refuser(la, "« puis » vaut absent, ronde ou ecoute"); break; }
            case Ordre::Garder: mots(j, la, {k, "a"}); c.id = dans(l.places, texte(j, "a", la), "la place", la); break;
            case Ordre::Zone: mots(j, la, {k, "pieces"}); if (!(j["pieces"].genre == Json::Texte && j["pieces"].t == "partout")) c.ids = tous(l.pieces, j["pieces"], "la pièce", la); break;
            case Ordre::Attirer: mots(j, la, {k, "a"}); lieu("a", true); break;
            case Ordre::Sourd: mots(j, la, {k, "dure"}); c.dure = nombre(j, "dure", la, 10, 0, 3600); break;
            case Ordre::Inoffensif: mots(j, la, {k, "actif"}); c.actif = vrai(j, "actif", la, true); break;
            }
        }
        }
        if (a(j, "sursaut")) c.sursaut = vrai(j, "sursaut", la, false);
        return c;
    }
    std::vector<std::pair<std::string, std::string>> attendus;
    void son(const std::string& s) { if (sons.emplace(s, int(sons.size())).second) r.tenus.push_back(s); }

    /// Les marques se posent n'importe où, y compris après la condition qui les lit : les connaître d'abord.
    void ramasser(const Json& j) { for (auto& [k, v] : j.o) { if ((k == "marquer" || k == "echo") && v.genre == Json::Texte) marque(v.t); ramasser(v); } for (auto& x : j.l) ramasser(x); }
    template <class T> void noms(const Json& j, std::vector<T>& v, const char* quoi) {
        if (j.genre == Json::Rien) return;
        if (j.genre != Json::Liste) refuser(quoi, "il faut une liste [ … ]");
        for (auto& x : j.l) { T t; t.id = x["id"].t; if (t.id.empty()) refuser(quoi, "l'un d'eux n'a pas d'« id »"); if (Lieu::cherche(v, t.id) >= 0) refuser(quoi, g(t.id) + " est donné deux fois"); v.push_back(t); }
    }
    void tout(const Json& j) {
        mots(j, "Le récit", {"langage", "version", "titre", "roles", "depart", "debut", "etat", "cles", "objets", "textes", "gestes", "etapes", "regles", "reveils"});
        if (j["langage"].t != "recit") refuser("Le récit", "« langage » doit valoir « recit »");
        if (j["version"].n != 1) refuser("Le récit", "seule la version 1 est connue");
        r.titre = j["titre"].t; for (auto& [k, v] : j["roles"].o) { if (v.genre != Json::Texte) refuser("Rôle " + g(k), "il faut un identifiant du lieu"); roles[k] = v.t; cible_ou_autre(v.t, "Rôle " + g(k)); }
        for (auto& [k, v] : j["textes"].o) {
            const std::string ou = "Texte " + g(k); if (Lieu::cherche(r.textes, k) >= 0) refuser(ou, "il est donné deux fois"); mots(v, ou, {"genre", "contenu", "duree"}); Ecrit e; e.id = k; e.genre = texte(v, "genre", ou); e.contenu = texte(v, "contenu", ou);
            if (e.genre != "note" && e.genre != "pensee" && e.genre != "telephone" && e.genre != "titre") refuser(ou, "le genre " + g(e.genre) + " n'existe pas (note, pensee, telephone, titre)");
            int lettres = 0; for (unsigned char q : e.contenu) lettres += (q & 0xC0) != 0x80; e.duree = nombre(v, "duree", ou, 3 + float(lettres) / 14, .5f, 600); r.textes.push_back(e);
        }
        noms(j["objets"], r.objets, "Objets"); noms(j["gestes"], r.gestes, "Gestes"); noms(j["etapes"], r.etapes, "Étapes"); noms(j["regles"], r.regles, "Règles");
        for (auto& x : r.gestes) if (Lieu::cherche(r.objets, x.id) >= 0) refuser("Geste " + g(x.id), "un objet porte déjà ce nom");
        if (r.etapes.empty()) refuser("Le récit", "aucune étape");
        ramasser(j);

        const Json& e = j["etat"]; if (e.genre != Json::Rien) {
            const std::string ou = "État"; mots(e, ou, {"lampe", "courant", "moment", "verrous", "portes", "caches"});
            if (e["lampe"].genre == Json::Objet) { const Json& q = e["lampe"]; mots(q, ou + ", lampe", {"mobile", "tenue"}); r.lampeMobile = dans(l.mobiles, texte(q, "mobile", ou), "le mobile", ou); r.lampe = vrai(q, "tenue", ou, false); } else r.lampe = vrai(e, "lampe", ou, false);
            r.courant = nombre(e, "courant", ou, 0, 0, 1); if (a(e, "moment")) r.moment = momentDe(texte(e, "moment", ou), ou);
            auto vide = [&](const char* k) { return !a(e, k) || (e[k].genre == Json::Liste && e[k].l.empty()); };
            if (!vide("verrous")) r.verrous = tous(l.portes, e["verrous"], "la porte", ou);
            if (!vide("caches")) r.caches = tous(l.mobiles, e["caches"], "le mobile", ou);
            for (auto& [k, v] : e["portes"].o) { const int p = dans(l.portes, k, "la porte", ou); if (v.genre != Json::Nombre || v.n < 0 || v.n > 1) refuser(ou, "la porte " + g(k) + " s'ouvre de 0 à 1"); for (int q : r.verrous) if (q == p && v.n > 0) refuser(ou, "la porte " + g(k) + " est à la fois ouverte et verrouillée"); r.ouvertes.emplace_back(p, float(v.n)); }
        }
        if (a(j, "depart")) r.depart = dans(l.places, texte(j, "depart", "Le récit"), "la place", "Départ");
        r.debut = dans(r.etapes, texte(j, "debut", "Le récit"), "l'étape", "Début");
        for (auto& [k, v] : j["cles"].o) { const int p = dans(l.portes, k, "la porte", "Clés"); if (v.genre != Json::Texte) refuser("Clés", "il faut le nom d'un objet"); r.cles[p] = dans(r.objets, v.t, "l'objet", "Clés"); }
        size_t i = 0;
        for (auto& x : j["objets"].l) {
            Objet& o = r.objets[i++]; const std::string ou = "Objet " + g(o.id); mots(x, ou, {"id", "mobile", "verbe", "si", "actes"}); o.mobile = dans(l.mobiles, texte(x, "mobile", ou), "le mobile", ou); if (l.mobiles[size_t(o.mobile)].porte >= 0) refuser(ou, "une porte ne se ramasse pas"); o.verbe = a(x, "verbe") ? texte(x, "verbe", ou) : "Prendre"; if (a(x, "si")) o.si = si(x["si"], ou); if (a(x, "actes")) o.actes = actes(x["actes"], ou);
        }
        i = 0;
        for (auto& x : j["gestes"].l) {
            Geste& q = r.gestes[i++]; const std::string ou = "Geste " + g(q.id); mots(x, ou, {"id", "place", "verbe", "si", "duree", "bruit", "actes", "refus", "fois"}); q.verbe = texte(x, "verbe", ou);
            const std::string id = role(texte(x, "place", ou), ou); const int p = Lieu::cherche(l.places, id); q.ou = p >= 0 ? Cible{Cible::Place, p} : cible(id, ou);
            if (a(x, "si")) q.si = si(x["si"], ou);
            q.duree = nombre(x, "duree", ou, 0, 0, 600); q.fois = int(nombre(x, "fois", ou, 1, 0, 1000));
            if (a(x, "bruit")) { const Json& b = x["bruit"]; mots(b, ou + ", bruit", {"recette", "portee", "matiere"}); q.recette = recette(texte(b, "recette", ou), ou); q.portee = nombre(b, "portee", ou, 3, 0, 200); q.matiere = texte(b, "matiere", ou, false); }
            if (a(x, "actes")) q.actes = actes(x["actes"], ou);
            if (a(x, "refus")) q.refus = actes(x["refus"], ou + ", refus");
            if (q.refus >= 0 && !a(x, "si")) refuser(ou, "« refus » n'a de sens qu'avec « si »");
        }
        i = 0;
        for (auto& x : j["etapes"].l) {
            const std::string ou = "Étape " + g(r.etapes[i].id); mots(x, ou, {"id", "entree", "quand"}); if (a(x, "entree")) { const int n = actes(x["entree"], ou + ", entree"); r.etapes[i].entree = n; }
            if (a(x, "quand") && x["quand"].genre != Json::Liste) refuser(ou, "« quand » est une liste");
            int n = 0;
            for (auto& y : x["quand"].l) { const std::string la = ou + ", quand " + std::to_string(++n); mots(y, la, {"si", "actes", "vers"}); Suivi s; s.toujours = !a(y, "si"); if (!s.toujours) s.si = si(y["si"], la); if (a(y, "actes")) s.actes = actes(y["actes"], la); if (a(y, "vers")) s.vers = dans(r.etapes, texte(y, "vers", la), "l'étape", la); if (s.actes < 0 && s.vers < 0) refuser(la, "il ne se passe rien : ni « actes » ni « vers »"); r.etapes[i].quand.push_back(s); }
            ++i;
        }
        i = 0;
        for (auto& x : j["regles"].l) { Regle& q = r.regles[i++]; const std::string ou = "Règle " + g(q.id); mots(x, ou, {"id", "pendant", "si", "actes", "fois", "repos"}); if (a(x, "si")) q.si = si(x["si"], ou); if (a(x, "pendant")) q.pendant = tous(r.etapes, x["pendant"], "l'étape", ou); if (!a(x, "actes")) refuser(ou, "il manque « actes »"); q.actes = actes(x["actes"], ou); q.fois = int(nombre(x, "fois", ou, 1, 0, 1000)); q.repos = nombre(x, "repos", ou, 0, 0, 3600); if (q.fois != 1 && q.repos <= 0) refuser(ou, "une règle qui revient a besoin d'un « repos »"); }
        if (a(j, "reveils")) { if (j["reveils"].genre != Json::Liste) refuser("Réveils", "il faut une liste de listes d'actes"); int n = 0; for (auto& x : j["reveils"].l) r.reveils.push_back(actes(x, "Réveil " + std::to_string(++n))); }
        for (auto& [ou, s] : attendus) if (!sons.count(s)) refuser(ou, "aucun son tenu ne s'appelle " + g(s));
        boucle();
    }
    void cible_ou_autre(const std::string& s, const std::string& ou) const {
        if (Lieu::cherche(l.portes, s) < 0 && Lieu::cherche(l.places, s) < 0 && Lieu::cherche(l.mobiles, s) < 0 && Lieu::cherche(l.pieces, s) < 0 && Lieu::cherche(l.lampes, s) < 0 && Lieu::cherche(l.rondes, s) < 0) refuser(ou, "rien dans le lieu ne s'appelle " + g(s));
    }
    /// Des étapes qui s'enchaînent sans condition en tournant en rond ne rendraient jamais la main.
    void boucle() const {
        for (size_t d = 0; d < r.etapes.size(); ++d) { size_t e = d; for (size_t n = 0; n <= r.etapes.size(); ++n) { int v = -1; for (auto& s : r.etapes[e].quand) if (s.toujours && s.vers >= 0) { v = s.vers; break; } if (v < 0) break; e = size_t(v); if (e == d) refuser("Étape " + g(r.etapes[d].id), "elle revient à elle-même sans aucune condition"); } }
    }
};
}

bool Recit::lire(const Lieu& l, const std::string& texte, const std::vector<std::string>& recettes, std::string& err) {
    Json j; if (!Json::lire(texte, j) || j.genre != Json::Objet) { err = "Le récit n'est pas un JSON lisible : virgule, guillemet ou accolade à revoir."; return false; }
    empreinte = 2166136261u; for (unsigned char c : j.ecrire()) empreinte = (empreinte ^ c) * 16777619u;
    try { Lecture{l, *this, recettes, {}, {}, {}}.tout(j); } catch (const Refus& x) { err = x.phrase + "."; return false; }
    return true;
}
}  // namespace traque
