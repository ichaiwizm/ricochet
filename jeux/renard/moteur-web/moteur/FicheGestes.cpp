#include "FicheGestes.hpp"
#include "Json.hpp"
#include <algorithm>
#include <set>

namespace {
using sm::Json;
struct Refus { std::string dit; };
[[noreturn]] void refuser(const std::string& ou, const std::string& dit) { throw Refus{ou + " : " + dit}; }
std::string cite(const std::string& s) { return "« " + s + " »"; }

size_t lettres(const std::string& s) {
    return size_t(std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}
void mots(const Json& j, const std::string& ou, const std::set<std::string>& permis) {
    if (j.genre != Json::Objet) refuser(ou, "un objet JSON est attendu.");
    std::set<std::string> vus;
    for (const auto& [cle, valeur] : j.o) {
        if (!permis.count(cle)) refuser(ou, "mot inconnu " + cite(cle) + ".");
        if (!vus.insert(cle).second) refuser(ou, "mot répété " + cite(cle) + ".");
    }
}
bool a(const Json& j, const char* cle) { return j[cle].genre != Json::Rien; }
float nombre(const Json& j, const std::string& ou, const char* cle, double bas, double haut) {
    const auto& v = j[cle];
    if (v.genre != Json::Nombre || !(v.n >= bas && v.n <= haut))
        refuser(ou, cite(cle) + " attend un nombre de " + Json(bas).texte() + " à " + Json(haut).texte() + ".");
    return float(v.n);
}
float nombre(const Json& j, const std::string& ou, const char* cle, double bas, double haut, float defaut) {
    return a(j, cle) ? nombre(j, ou, cle, bas, haut) : defaut;
}
bool ouiNon(const Json& j, const std::string& ou, const char* cle, bool defaut) {
    if (!a(j, cle)) return defaut;
    if (j[cle].genre != Json::Vrai) refuser(ou, cite(cle) + " attend true ou false.");
    return j[cle].b;
}
std::string texte(const Json& j, const std::string& ou, const char* cle, size_t bout) {
    const auto& v = j[cle];
    if (v.genre != Json::Texte || v.t.find_first_not_of(" \n\t") == std::string::npos) refuser(ou, cite(cle) + " attend un texte.");
    if (lettres(v.t) > bout) refuser(ou, cite(cle) + " dépasse " + Json(int(bout)).texte() + " caractères.");
    return v.t;
}
std::string identifiant(const Json& j, const std::string& ou, const char* cle) {
    const auto s = texte(j, ou, cle, 40);
    if (!(s[0] >= 'a' && s[0] <= 'z') || s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos)
        refuser(ou, cite(cle) + " attend des minuscules sans accent, des chiffres ou des tirets.");
    return s;
}
P3 point(const Json& v, const std::string& ou, const char* cle) {
    if (v.genre != Json::Liste || v.l.size() != 3) refuser(ou, cite(cle) + " attend trois coordonnées.");
    for (const auto& x : v.l) if (x.genre != Json::Nombre || !(std::abs(x.n) <= 4096)) refuser(ou, cite(cle) + " attend trois coordonnées en mètres.");
    return {float(v.l[0].n), float(v.l[1].n), float(v.l[2].n)};
}
const std::vector<Json>& liste(const Json& j, const std::string& ou, const char* cle, size_t bas, size_t haut) {
    const auto& v = j[cle];
    if (v.genre != Json::Liste || v.l.size() < bas || v.l.size() > haut)
        refuser(ou, cite(cle) + " attend une liste de " + Json(int(bas)).texte() + " à " + Json(int(haut)).texte() + " éléments.");
    return v.l;
}
void pages(const Json& j, const std::string& ou, GesteMonde& g) {
    g.titre = a(j, "titre") ? texte(j, ou, "titre", 60) : "";
    for (const auto& p : liste(j, ou, "pages", 1, 40)) {
        // Une page doit tenir d'un regard, sans défiler.
        Json seule = Json::objet({{"pages", p}});
        g.pages.push_back(texte(seule, ou, "pages", 420));
    }
}

GesteMonde lireGeste(const Json& j, const std::string& rang) {
    if (j.genre != Json::Objet) refuser(rang, "un objet JSON est attendu.");
    GesteMonde g;
    g.id = identifiant(j, rang, "id");
    const std::string ou = "geste " + g.id, genre = texte(j, ou, "genre", 20);
    std::set<std::string> permis{"id", "genre", "portee"};
    const auto avec = [&](std::initializer_list<const char*> l) { for (auto* m : l) permis.insert(m); mots(j, ou, permis); };
    if (genre == "porte") {
        g.genre = GesteMonde::Porte;
        avec({"objet", "gond", "bord", "tourne", "glisse", "ouverte", "passage"});
        g.gond = point(j["gond"], ou, "gond"); g.bord = point(j["bord"], ou, "bord");
        const float l = std::hypot(g.bord.x - g.gond.x, g.bord.y - g.gond.y);
        if (!(l >= .15f && l <= 6)) refuser(ou, "du gond au bord, un battant mesure de 0,15 à 6 m.");
        if (a(j, "tourne") == a(j, "glisse")) refuser(ou, "une porte tourne ou glisse, l’un des deux.");
        if (a(j, "tourne")) g.tourne = nombre(j, ou, "tourne", -175, 175); else g.glisse = nombre(j, ou, "glisse", -6, 6);
        g.ouverte = ouiNon(j, ou, "ouverte", false); g.passage = ouiNon(j, ou, "passage", true);
        if (g.tourne != 0 ? std::abs(g.tourne) < 20 : std::abs(g.glisse) < .15f) refuser(ou, "la porte s’ouvre trop peu pour que cela se voie.");
        if (g.passage && (g.tourne != 0 ? std::abs(g.tourne) < 60 : std::abs(g.glisse) < .7f * l))
            refuser(ou, "ouverte, la porte barre encore le passage.");
    } else if (genre == "assise") {
        g.genre = GesteMonde::Assise; g.verbe = "S’asseoir";
        avec({"objet", "verbe", "cap", "site", "hauteur"});
        g.cap = nombre(j, ou, "cap", -360, 360); g.site = nombre(j, ou, "site", -70, 70, -5);
        g.hauteur = nombre(j, ou, "hauteur", .4, 1.1, .74f);
    } else if (genre == "conversation") {
        g.genre = GesteMonde::Lecture; g.verbe = "Parler"; g.fixe = true; g.parole = true;
        avec({"objet", "verbe", "nom", "repliques", "selon"});
        g.titre = texte(j, ou, "nom", 60);
        for (const auto& p : liste(j, ou, "repliques", 1, 16))
            g.pages.push_back(texte(Json::objet({{"repliques", p}}), ou, "repliques", 250));
        if (a(j, "selon")) for (const auto& s : liste(j, ou, "selon", 1, 12)) {
            mots(s, ou, {"etapes", "repliques"});
            GesteMonde::Suite x;
            for (const auto& e : liste(s, ou, "etapes", 1, 60)) x.etapes.push_back(texte(Json::objet({{"etapes", e}}), ou, "etapes", 40));
            for (const auto& p : liste(s, ou, "repliques", 1, 16)) x.pages.push_back(texte(Json::objet({{"repliques", p}}), ou, "repliques", 250));
            g.suites.push_back(std::move(x));
        }
    } else if (genre == "lecture") {
        g.genre = GesteMonde::Lecture; g.verbe = "Lire";
        avec({"objet", "verbe", "titre", "pages", "main", "fixe"});
        pages(j, ou, g); g.main = nombre(j, ou, "main", -360, 360, 0); g.fixe = ouiNon(j, ou, "fixe", false);
        if (g.fixe && a(j, "main")) refuser(ou, "ce qui reste fixé ne vient pas dans la main.");
    } else if (genre == "prise") {
        g.genre = GesteMonde::Prise; g.verbe = "Prendre";
        avec({"objet", "verbe", "main", "depots", "titre", "pages"});
        g.main = nombre(j, ou, "main", -360, 360, 0);
        if (a(j, "pages")) pages(j, ou, g); else if (a(j, "titre")) refuser(ou, cite("titre") + " va avec " + cite("pages") + ".");
        if (a(j, "depots")) for (const auto& d : liste(j, ou, "depots", 1, 24)) {
            mots(d, ou, {"id", "ou", "cap"});
            DepotMonde x{identifiant(d, ou, "id"), point(d["ou"], ou, "ou"), nombre(d, ou, "cap", -360, 360, 0)};
            if (x.id == "origine") refuser(ou, "« origine » nomme déjà la place de départ.");
            for (const auto& y : g.depots) if (y.id == x.id) refuser(ou, "deux dépôts s’appellent " + cite(x.id) + ".");
            g.depots.push_back(std::move(x));
        }
    } else if (genre == "regard") {
        g.genre = GesteMonde::Regard; g.verbe = "Regarder";
        permis.erase("portee");
        avec({"objet", "verbe", "depuis", "rayon", "vers", "champ"});
        if (a(j, "objet") == a(j, "vers")) refuser(ou, "on regarde un objet ou un point « vers », l’un des deux.");
        if (a(j, "vers")) g.vers = point(j["vers"], ou, "vers");
        g.depuis = point(j["depuis"], ou, "depuis");
        g.rayon = nombre(j, ou, "rayon", .5, 12, 1.5f); g.champ = nombre(j, ou, "champ", 10, 60, 30);
    } else refuser(ou, "genre inconnu " + cite(genre) + ". Les genres sont porte, assise, lecture, conversation, prise et regard.");
    if (g.genre != GesteMonde::Regard || a(j, "objet")) g.objet = texte(j, ou, "objet", 79);
    if (a(j, "verbe")) g.verbe = texte(j, ou, "verbe", 28);
    g.portee = nombre(j, ou, "portee", .5, 3, 1.5f);
    return g;
}

int chercher(const FicheGestes& f, const std::string& id) {
    for (size_t i = 0; i < f.gestes.size(); ++i) if (f.gestes[i].id == id) return int(i);
    return -1;
}
ConditionMonde lireCondition(const Json& j, const std::string& ou, const FicheGestes& f, const std::set<std::string>& acteurs) {
    ConditionMonde c;
    if (j.genre != Json::Objet || j.o.empty()) refuser(ou, "une condition est un objet JSON non vide.");
    const auto geste = [&](const char* cle, std::initializer_list<GesteMonde::Genre> genres) {
        const auto id = texte(j, ou, cle, 40); const int i = chercher(f, id);
        if (i < 0) refuser(ou, "aucun geste ne s’appelle " + cite(id) + ".");
        if (genres.size() && std::find(genres.begin(), genres.end(), f.gestes[size_t(i)].genre) == genres.end())
            refuser(ou, cite(id) + " n’est pas un geste que « " + cle + " » peut constater.");
        c.geste = i;
    };
    if (a(j, "fait")) { mots(j, ou, {"fait"}); c.genre = c.Fait; geste("fait", {}); }
    else if (a(j, "porte")) {
        mots(j, ou, {"porte", "est"}); c.genre = c.Porte; geste("porte", {GesteMonde::Porte});
        const auto est = texte(j, ou, "est", 20);
        if (est != "ouverte" && est != "fermee") refuser(ou, "une porte est « ouverte » ou « fermee ».");
        c.ouverte = est == "ouverte";
    }
    else if (a(j, "assis")) { mots(j, ou, {"assis"}); c.genre = c.Assis; geste("assis", {GesteMonde::Assise}); }
    else if (a(j, "tenu")) { mots(j, ou, {"tenu"}); c.genre = c.Tenu; geste("tenu", {GesteMonde::Prise}); }
    else if (a(j, "pose")) {
        mots(j, ou, {"pose", "a"}); c.genre = c.Pose; geste("pose", {GesteMonde::Prise});
        const auto id = texte(j, ou, "a", 40); const auto& d = f.gestes[size_t(c.geste)].depots;
        if (id != "origine") {
            const auto i = std::find_if(d.begin(), d.end(), [&](const auto& x) { return x.id == id; });
            if (i == d.end()) refuser(ou, cite(f.gestes[size_t(c.geste)].id) + " n’a pas de dépôt " + cite(id) + ".");
            c.depot = int(i - d.begin());
        }
    }
    else if (a(j, "pres") || a(j, "loin")) {
        const char* cle = a(j, "pres") ? "pres" : "loin";
        mots(j, ou, {cle, "a", "allure"}); c.genre = a(j, "pres") ? c.Pres : c.Loin;
        c.distance = nombre(j, ou, "a", .4, 60);
        if (j[cle].genre == Json::Liste) c.point = point(j[cle], ou, cle);
        else {
            const auto id = texte(j, ou, cle, 79);
            c.geste = chercher(f, id);
            if (c.geste < 0) { if (!acteurs.count(id)) refuser(ou, cite(id) + " n’est ni un geste, ni l’objet d’une réaction, ni un point."); c.objet = id; }
        }
        if (a(j, "allure")) {
            const auto s = texte(j, ou, "allure", 20);
            c.allure = s == "arret" ? c.Arret : s == "marche" ? c.Marche : s == "course" ? c.Course : c.Toute;
            if (c.allure == c.Toute) refuser(ou, "allure inconnue " + cite(s) + ". Les allures sont arret, marche et course.");
        }
    }
    else refuser(ou, "condition inconnue " + cite(j.o[0].first) + ".");
    return c;
}
/// Deux constats qui ne peuvent pas être vrais ensemble laisseraient l'histoire bloquée.
void accorder(const std::vector<ConditionMonde>& l, float pendant, const std::string& ou) {
    using C = ConditionMonde;
    for (size_t i = 0; i < l.size(); ++i) {
        const auto& x = l[i];
        if ((x.allure == C::Marche || x.allure == C::Course) && pendant > 2) refuser(ou, "une allure de marche ne se demande pas plus de 2 s.");
        for (size_t k = i + 1; k < l.size(); ++k) {
            const auto& y = l[k]; const bool meme = x.geste == y.geste;
            const auto paire = [&](C::Genre p, C::Genre q) { return (x.genre == p && y.genre == q) || (x.genre == q && y.genre == p); };
            const bool memeLieu = meme && x.objet == y.objet && Promenade::norme(x.point - y.point) < .001f;
            const bool contre = (paire(C::Porte, C::Porte) && meme && x.ouverte != y.ouverte)
                || (paire(C::Assis, C::Assis) && !meme) || (paire(C::Tenu, C::Tenu) && !meme) || (paire(C::Tenu, C::Pose) && meme)
                || (paire(C::Pose, C::Pose) && meme && x.depot != y.depot)
                || (x.allure != C::Toute && y.allure != C::Toute && x.allure != y.allure)
                || (paire(C::Assis, C::Pres) && (x.allure > C::Arret || y.allure > C::Arret))
                || (paire(C::Assis, C::Loin) && (x.allure > C::Arret || y.allure > C::Arret))
                || (paire(C::Pres, C::Loin) && memeLieu && (x.genre == C::Pres ? x.distance <= y.distance : y.distance <= x.distance));
            if (contre) refuser(ou, "deux conditions se contredisent, elles ne seront jamais vraies ensemble.");
        }
    }
}
std::vector<ConditionMonde> lireConditions(const Json& j, const std::string& ou, const FicheGestes& f, const std::set<std::string>& acteurs, float pendant) {
    std::vector<ConditionMonde> r;
    for (const auto& c : liste(j, ou, "quand", 1, 8)) r.push_back(lireCondition(c, ou, f, acteurs));
    accorder(r, pendant, ou);
    return r;
}

void lireHistoire(const Json& h, FicheGestes& f, const std::set<std::string>& acteurs) {
    const std::string titre = "histoire";
    mots(h, titre, {"etapes"});
    const auto& l = liste(h, titre, "etapes", 2, 60);
    for (const auto& j : l) {
        if (j.genre != Json::Objet) refuser(titre, "une étape est un objet JSON.");
        EtapeMonde e; e.id = identifiant(j, titre, "id");
        for (const auto& x : f.etapes) if (x.id == e.id) refuser(titre, "deux étapes s’appellent " + cite(e.id) + ".");
        f.etapes.push_back(std::move(e));
    }
    for (size_t i = 0; i < l.size(); ++i) {
        auto& e = f.etapes[i]; const std::string ou = "étape " + e.id;
        mots(l[i], ou, {"id", "dit", "issues", "fin"});
        if (a(l[i], "dit")) e.dit = texte(l[i], ou, "dit", 160);
        e.fin = ouiNon(l[i], ou, "fin", false);
        if (e.fin == a(l[i], "issues")) refuser(ou, e.fin ? "une fin n’a pas d’issue." : "l’étape n’a pas d’issue et n’est pas une fin.");
        if (e.fin) continue;
        for (const auto& s : liste(l[i], ou, "issues", 1, 8)) {
            mots(s, ou, {"quand", "pendant", "vers"});
            IssueMonde x; x.pendant = nombre(s, ou, "pendant", 0, 20, 0);
            x.quand = lireConditions(s, ou, f, acteurs, x.pendant);
            const auto id = texte(s, ou, "vers", 40);
            for (size_t k = 0; k < f.etapes.size(); ++k) if (f.etapes[k].id == id) x.vers = int(k);
            if (x.vers < 0) refuser(ou, "l’issue mène à " + cite(id) + ", qui n’existe pas.");
            e.issues.push_back(std::move(x));
        }
    }
    // Du début on atteint chaque étape, et de chaque étape on atteint une fin.
    std::vector<char> vue(f.etapes.size()), finit(f.etapes.size()); vue[0] = 1;
    for (size_t tour = 0; tour < f.etapes.size(); ++tour) for (size_t i = 0; i < f.etapes.size(); ++i) {
        finit[i] = finit[i] || f.etapes[i].fin;
        for (const auto& s : f.etapes[i].issues) { if (vue[i]) vue[size_t(s.vers)] = 1; if (finit[size_t(s.vers)]) finit[i] = 1; }
    }
    for (size_t i = 0; i < f.etapes.size(); ++i) {
        if (!vue[i]) refuser("étape " + f.etapes[i].id, "aucune issue n’y mène.");
        if (!finit[i]) refuser("étape " + f.etapes[i].id, "on n’en rejoint aucune fin.");
    }
}
}  // namespace

std::string FicheGestes::lire(const std::string& source) {
    *this = {};
    try {
        const std::string tout = "fiche des gestes";
        Json j;
        if (source.size() > 262144) refuser(tout, "elle dépasse 256 Ko.");
        if (!Json::lire(source, j)) refuser(tout, "le JSON est mal formé.");
        mots(j, tout, {"version", "gestes", "reactions", "histoire", "velo"});
        if (j["version"].genre != Json::Nombre || j["version"].n != 1) refuser(tout, "la version attendue est 1.");
        velo = ouiNon(j, tout, "velo", false);
        std::set<std::string> pris;
        for (const auto& x : liste(j, tout, "gestes", 1, 200)) {
            auto g = lireGeste(x, "geste n° " + Json(int(gestes.size() + 1)).texte());
            if (chercher(*this, g.id) >= 0) refuser("geste " + g.id, "ce nom sert deux fois.");
            if (!g.objet.empty() && !pris.insert(g.objet).second) refuser("geste " + g.id, "l’objet " + cite(g.objet) + " porte déjà un geste.");
            gestes.push_back(std::move(g));
        }
        std::set<std::string> acteurs;
        if (a(j, "reactions")) {
            const auto& l = liste(j, tout, "reactions", 1, 60);
            for (const auto& r : l) {
                const auto id = texte(r, "réaction", "objet", 79);
                if (pris.count(id)) refuser("réaction de " + id, "cet objet porte déjà un geste.");
                acteurs.insert(id);
            }
            for (const auto& r : l) {
                ReactionMonde x; x.objet = r["objet"].t; const std::string ou = "réaction de " + x.objet;
                const auto fait = texte(r, ou, "fait", 20);
                if (fait == "tourner") mots(r, ou, {"objet", "avant", "quand", "pendant", "fait"});
                else if (fait == "aller") mots(r, ou, {"objet", "avant", "quand", "pendant", "fait", "vers", "cap", "vitesse"});
                else refuser(ou, "réaction inconnue " + cite(fait) + ". Les réactions sont tourner et aller.");
                x.avant = nombre(r, ou, "avant", -360, 360); x.pendant = nombre(r, ou, "pendant", 0, 20, 0);
                for (const auto& y : reactions) if (y.objet == x.objet && y.avant != x.avant) refuser(ou, "le devant change d’une réaction à l’autre.");
                x.quand = lireConditions(r, ou, *this, acteurs, x.pendant);
                for (const auto& c : x.quand) if (c.genre == ConditionMonde::Fait) refuser(ou, "« fait » appartient aux étapes d’une histoire.");
                if (fait == "aller") {
                    x.fait = x.Aller; x.vers = point(r["vers"], ou, "vers"); x.cap = nombre(r, ou, "cap", -360, 360);
                    x.vitesse = nombre(r, ou, "vitesse", .1, 6, 1);
                }
                reactions.push_back(std::move(x));
            }
        }
        if (a(j, "histoire")) lireHistoire(j["histoire"], *this, acteurs);
        for (const auto& g : gestes) for (const auto& s : g.suites) for (const auto& id : s.etapes)
            if (std::none_of(etapes.begin(), etapes.end(), [&](const auto& e) { return e.id == id; }))
                refuser("geste " + g.id, "aucune étape ne s’appelle " + cite(id) + ".");
        return {};
    } catch (const Refus& r) { *this = {}; return r.dit; }
}
