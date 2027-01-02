// Un seul décodage pour la construction, le moteur Metal et le moteur Direct3D.
#include "FicheActif.hpp"
#include "Json.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace sm {
namespace {
bool a(const Json& j) { return j.genre != Json::Rien; }

struct Invalide {};
void exiger(bool ok) { if (!ok) throw Invalide{}; }

float reel(const Json& j, float defaut = 0) {
    if (j.genre == Json::Vrai) return float(j.b);
    if (!a(j)) return defaut;
    exiger(j.genre == Json::Nombre && std::isfinite(j.n) && std::abs(j.n) <= std::numeric_limits<float>::max());
    return float(j.n);
}

template<class T = int> T entier(const Json& j) {
    exiger(j.genre == Json::Nombre && j.n >= std::numeric_limits<T>::lowest() &&
           j.n <= std::numeric_limits<T>::max() && std::trunc(j.n) == j.n);
    return T(j.n);
}

template<size_t N> std::array<float, N> valeurs(const Json& j) {
    exiger(j.l.size() == N);
    std::array<float, N> r;
    for (size_t i = 0; i < N; ++i) r[i] = reel(j.l[i]);
    return r;
}
V3 v3(const Json& j) { return a(j) ? valeurs<3>(j) : V3{}; }

auto nombres(const Json& j) {
    return [&j](const char* k, float& x) { if (a(j[k])) x = reel(j[k]); };
}
auto vecteurs(const Json& j) {
    return [&j](const char* k, V3& x) { if (a(j[k])) x = v3(j[k]); };
}
auto textes(const Json& j) {
    return [&j](const char* k, std::string& x) { if (a(j[k])) x = j[k].t; };
}

Matiere matiere(const Json& m) {
    Matiere x;
    x.id = m["id"].t;
    x.nom = m["nom"].t;
    x.textures = m["textures"].t;
    x.densite = reel(m["densite"]);
    x.resistance = reel(m["resistance"]);
    x.rupture = reel(m["rupture"]);
    if (a(m["rigidite"])) {
        x.rigidite = reel(m["rigidite"]);
        x.elasticite = reel(m["elasticite"]);
        x.frottement = reel(m["frottement"]);
    }
    x.moduleSon = reel(m["moduleSon"]);
    x.perte = reel(m["perte"], x.perte);
    x.sousSurface = v3(m["sousSurface"]);
    x.diffusion = reel(m["diffusion"]);
    x.vernis = reel(m["vernis"]);
    x.metal = reel(m["metal"]);
    x.peinte = reel(m["peinte"]) != 0;
    x.interieur = a(m["interieur"]) ? v3(m["interieur"]) : V3{.80f, .68f, .36f};
    if (a(m["teinte"])) {
        x.teinte = v3(m["teinte"]);
        x.rugosite = reel(m["rugosite"]);
    } else x.rugosite = reel(m["rugosite"], x.rugosite);
    for (auto [k, p] : std::initializer_list<std::pair<const char*, float*>>{
            {"flexion", &x.flexion}, {"feuille", &x.feuille}, {"epaisseur", &x.epaisseur},
            {"limite", &x.limite}, {"allongement", &x.allongement}, {"fil", &x.fil},
            {"trempe", &x.trempe}, {"etoile", &x.etoile}, {"seuil", &x.seuil},
            {"meurtrissure", &x.meurtrissure}, {"gaz", &x.gaz}, {"referme", &x.referme},
            {"cisaillement", &x.cisaillement}, {"transparence", &x.transparence}}) *p = reel(m[k]);
    if (const auto& g = m["verre"]; a(g)) {
        x.verre = reel(g["plein"]) ? 2 : 1;
        x.indice = reel(g["indice"]);
        x.boit = v3(g["boit"]);
    }
    x.paillettes = reel(m["paillettes"]);
    return x;
}

template<class T> int rang(const std::vector<T>& elements, const std::string& id) {
    for (size_t i = 0; i < elements.size(); ++i)
        if (elements[i].id == id) return int(i);
    return -1;
}
int rangMatiere(const Actif& objet, const Json& j) {
    // Les anciennes fiches sans matière explicite emploient la première.
    return std::max(0, rang(objet.matieres, j.t));
}

Maillage maillage(const Actif& objet, const Json& d) {
    Maillage m{entier<uint32_t>(d["premierSommet"]), entier<uint32_t>(d["nombreSommets"]), {}};
    exiger(uint64_t(m.premierSommet) + m.nombreSommets <= objet.nombreSommets);
    for (const auto& g : d["groupes"].l) {
        Groupe x{rangMatiere(objet, g["matiere"]), entier<uint32_t>(g["premierIndice"]), entier<uint32_t>(g["nombreIndices"])};
        exiger(uint64_t(x.premierIndice) + x.nombreIndices <= objet.nombreIndices && x.nombreIndices % 3 == 0);
        m.groupes.push_back(x);
    }
    return m;
}

void formes(Actif& objet, const Json& d) {
    for (const auto& m : d["matieres"].l) objet.matieres.push_back(matiere(m));
    exiger(!objet.matieres.empty());
    for (const auto& p : d["pieces"].l) {
        Piece x;
        x.id = p["id"].t;
        x.nom = p["nom"].t;
        x.matiere = rangMatiere(objet, p["matiere"]);
        x.ecart = v3(p["ecart"]);
        x.tourne = reel(p["tourne"]);
        x.enveloppe = reel(p["enveloppe"]) != 0;
        x.fil = v3(p["fil"]);
        for (const auto& n : p["niveaux"].l) x.niveaux.push_back(maillage(objet, n));
        for (const auto& n : p["morceaux"].l) x.morceaux.push_back(entier(n));
        exiger(!x.niveaux.empty());
        objet.pieces.push_back(std::move(x));
    }
    for (const auto& m : d["morceaux"].l) {
        Morceau x{entier(m["piece"]), rangMatiere(objet, m["matiere"]), reel(m["masse"]),
                  v3(m["centre"]), {}, maillage(objet, m["maillage"])};
        exiger(size_t(x.piece) < objet.pieces.size());
        for (const auto& c : m["coque"].l) x.coque.push_back(v3(c));
        x.plein = reel(m["plein"], x.plein);
        x.inertie = v3(m["inertie"]);
        x.ancre = reel(m["ancre"]);
        if (a(m["porteur"])) x.porteur = entier(m["porteur"]);
        for (const auto& nuage : m["appuis"].l) {
            auto& points = x.appuis.emplace_back();
            for (const auto& p : nuage.l) points.push_back(v3(p));
        }
        if (const auto& r = m["rond"]; a(r))
            x.rond = {reel(r["rayon"]), reel(r["largeur"]), reel(r["arrondi"]), v3(r["axe"])};
        objet.morceaux.push_back(std::move(x));
    }
    exiger(!objet.morceaux.empty());
    for (const auto& p : objet.pieces)
        for (int i : p.morceaux) exiger(size_t(i) < objet.morceaux.size());
    for (const auto& m : objet.morceaux) exiger(m.porteur == -1 || size_t(m.porteur) < objet.morceaux.size());
}

void poses(Actif& objet, const Json& d) {
    objet.posture = d["posture"].t;
    if (const auto& m = d["mains"]; a(m)) {
        auto liste = [&m](const char* k, std::vector<V3>& l) {
            for (const auto& p : m[k].l) l.push_back(v3(p));
        };
        if (!lireDoigts(objet.doigts, liste, nombres(m))) objet.doigts = {};
    }
    for (const auto& r : d["revers"].l)
        objet.revers.push_back({entier(r["porteur"]), entier(r["tronc"]), v3(r["pivot"]), v3(r["tourne"])});
    auto pose = [](const Json& s) { return Pose{v3(s["p"]), valeurs<4>(s["q"])}; };
    for (const auto& u : d["postures"].l) {
        Posture r{u["nom"].t};
        for (const auto& s : u["segments"].l) r.segments.push_back(pose(s));
        if (const auto& v = u["appui"]; a(v)) {
            r.appui = v["objet"].t;
            r.place.p = v3(v["p"]);
            if (a(v["q"])) r.place.q = valeurs<4>(v["q"]);
            r.seul = reel(v["seul"]) != 0;
            for (const auto& k : v["prises"].l)
                if (a(k["main"]) && a(k["p"]))
                    r.prises.push_back({entier(k["main"]), v3(k["p"]), reel(k["force"]),
                        a(k["morceau"]) ? entier(k["morceau"]) : -1,
                        k["piece"].t, v3(k["axe"]), v3(k["centre"])});
        }
        for (int c = 0; c < 2; ++c) {
            const auto& t = u["mains"][c ? "d" : "g"].l;
            if (t.size() == 15) for (const auto& p : t) r.mains[c].push_back(v3(p));
        }
        for (const auto& k : u["deposes"].l) r.deposes.push_back({k["piece"].t, pose(k)});
        objet.postures.push_back(std::move(r));
    }
}

void assemblage(Actif& objet, const Json& d) {
    auto valide = [&objet](int i) { return size_t(i) < objet.morceaux.size(); };
    for (const auto& l : d["liens"].l) {
        Lien x{entier(l["a"]), entier(l["b"]), reel(l["aire"]), v3(l["centre"]), reel(l["energie"]), v3(l["normale"])};
        exiger(valide(x.a) && valide(x.b));
        objet.liens.push_back(x);
    }
    for (const auto& l : d["liaisons"].l) {
        Liaison x;
        lireLiaison(x, nombres(l), vecteurs(l), [&l](const char* k) { return l[k].t; });
        exiger(valide(x.a) && valide(x.b));
        if (const auto& c = l["came"]; a(c)) {
            const auto& p = c["points"].l;
            lireCame(x, c["liaison"].t, int(p.size()), [&](int i) { return v3(p[i]); }, reel(c["a"], -1), reel(c["b"], -1));
        }
        objet.liaisons.push_back(std::move(x));
    }
    for (const auto& o : d["ouvertures"].l) {
        Ouverture x;
        x.id = o["id"].t;
        x.battant = rang(objet.pieces, o["battant"].t);
        for (const auto& j : o["liaisons"].l)
            for (size_t i = 0; i < objet.liaisons.size(); ++i)
                if (objet.liaisons[i].id == j.t) x.liaisons.push_back(int(i));
        for (const auto& v : o["verrous"].l) {
            exiger(v.l.size() == 2);
            x.verrous.emplace_back(entier(v.l[0]), entier(v.l[1]));
        }
        for (const auto& v : d["verrous"].l)
            if (a(v["puis"]) && v["puis"].t == x.id) x.verrous.emplace_back(entier(v["volet"]), entier(v["bati"]));
        for (const auto& l : o["loquets"].l) x.loquets.push_back(lireLoquet(nombres(l), vecteurs(l)));
        if (x.battant >= 0 && !x.liaisons.empty()) objet.ouvertures.push_back(std::move(x));
    }
    if (const auto& m = d["machine"]; a(m)) {
        lireMachine(objet.machine, nombres(m), [&](const char* role) { return rang(objet.pieces, m["organes"][role].t); });
        if (a(m["rapports"])) {
            objet.machine.rapports.clear();
            for (const auto& r : m["rapports"].l) objet.machine.rapports.push_back(reel(r));
        }
    }
}

void liquides(Actif& objet, const Json& d) {
    auto piece = [&](const std::string& nom) { return rang(objet.pieces, nom); };
    if (const auto& f = d["foyer"]; a(f)) {
        Foyer x;
        x.piece = piece(f["piece"].t);
        x.abri = piece(a(f["abri"]) ? f["abri"].t : "globe");
        x.point = v3(f["point"]);
        x.direction = v3(f["direction"]);
        x.largeur = reel(f["largeur"]);
        x.epaisseur = reel(f["epaisseur"]);
        x.allume = reel(f["allume"]) != 0;
        auto tourne = [&](const std::string& n) { if (int k = piece(n); k >= 0) x.tournent.push_back(k); };
        if (a(f["tournent"])) for (const auto& n : f["tournent"].l) tourne(n.t);
        else for (auto n : {"molette", "ecrou", "etoile-gauche", "etoile-droite", "axe"}) tourne(n);
        if (x.piece >= 0) objet.foyers.push_back(std::move(x));
    }
    auto cuve = [](const Json& r) {
        return Reservoir{r["liquide"].t, bool(reel(r["cylindre"])), v3(r["centre"]), v3(r["demi"]),
                         reel(r["part"]), reel(r["eclatement"]), reel(r["paroi"])};
    };
    if (const auto& r = d["petrole"]["reservoir"]; a(r)) {
        auto x = cuve(r);
        const auto q = v3(r["axe"]);
        for (int i = 0; i < 3; ++i) if (std::abs(q[i]) > .5f) x.axe = i;
        if (!objet.foyers.empty()) x.meche = objet.foyers[0].piece;
        objet.reservoirs.push_back(std::move(x));
    }
    for (const auto& r : d["reservoirs"].l) {
        if (!a(r["contenu"])) { objet.reservoirs.push_back(cuve(r)); continue; }
        Reservoir x;
        x.liquide = r["liquide"].t;
        x.eclatement = 0;
        x.contenu = piece(r["contenu"].t);
        for (const auto& n : r["toile"].l) x.toile.push_back(piece(n.t));
        if (x.contenu >= 0) objet.reservoirs.push_back(std::move(x));
    }
}

void accessoires(Actif& objet, const Json& d) {
    auto piece = [&](const Json& e) {
        return [&e, &objet](const char* k) { return rang(objet.pieces, e[k].t); };
    };
    auto liste = [&](const Json& e, bool ignorer = false) {
        return [&e, &objet, ignorer](const char* k, std::vector<int>& l) {
            for (const auto& n : e[k].l) {
                int i = rang(objet.pieces, n.t);
                if (i >= 0 || !ignorer) l.push_back(i);
            }
        };
    };
    for (const auto& e : d["optiques"].l) {
        Optique x;
        lireOptique(x, nombres(e), vecteurs(e), textes(e), piece(e), liste(e));
        if (x.complete()) objet.optiques.push_back(std::move(x));
    }
    if (const auto& e = d["telemetre"]; a(e))
        lireTelemetre(objet.telemetre, nombres(e), vecteurs(e), piece(e), liste(e));
    for (const auto& e : d["explosifs"].l) {
        Explosif x;
        lireExplosif(x, nombres(e), vecteurs(e), piece(e));
        if (x.piece >= 0) objet.explosifs.push_back(std::move(x));
    }
    for (const auto& e : d["conduits"].l) {
        Conduit x;
        lireConduit(x, nombres(e), vecteurs(e), piece(e));
        if (x.foyer >= 0 && x.bout >= 0) objet.conduits.push_back(std::move(x));
    }
    if (const auto& e = d["rechargement"]; a(e)) lireRechargement(objet.rechargement, nombres(e), vecteurs(e), textes(e));
    for (const auto& e : d["places"].l) {
        Place x;
        auto tour = [&e](const char* k, std::array<float,4>& q) { if (a(e[k])) q = valeurs<4>(e[k]); };
        lirePlace(x, nombres(e), vecteurs(e), tour, textes(e), piece(e), liste(e, true));
        if (x.porteur >= 0) objet.places.push_back(std::move(x));
    }
}
} // namespace

std::optional<FicheActif> lireFicheActif(const std::string& texte) {
    Json d;
    if (!Json::lire(texte, d) || d["format"].n != 1 || d["id"].t.empty()) return std::nullopt;
    try {
        FicheActif fiche;
        auto& objet = fiche.actif;
        objet.id = d["id"].t;
        objet.nom = d["nom"].t;
        objet.nombreSommets = entier<uint32_t>(d["nombreSommets"]);
        objet.nombreIndices = entier<uint32_t>(d["nombreIndices"]);
        formes(objet, d);
        poses(objet, d);
        assemblage(objet, d);
        liquides(objet, d);
        accessoires(objet, d);
        fiche.peau = reel(d["peau"]) != 0;
        fiche.tissu = reel(d["tissu"]) != 0;
        return fiche;
    } catch (const Invalide&) { return std::nullopt; }
}

// Les anciennes fiches gardent la conduite mais pas toujours les passagers.
// Les positions viennent de la même table qu'outils/humains/passager.py.
// La posture complète écrite dans une fiche plus récente reste prioritaire.
void completerPassagers(Actif& a, const std::string& texte) {
    Json d;
    if (a.morceaux.size() < 19 || !Json::lire(texte, d)) return;
    auto pose = [](const Json& j) {
        const auto v = valeurs<7>(j);
        const float n = v[3]*v[3] + v[4]*v[4] + v[5]*v[5] + v[6]*v[6];
        exiger(n > .99f && n < 1.01f);
        return Pose{{v[0],v[1],v[2]}, {v[3],v[4],v[5],v[6]}};
    };
    for (bool jeep : {false,true}) {
        const std::string nom = jeep ? "jeep-passager" : "passager";
        if (std::any_of(a.postures.begin(), a.postures.end(), [&](const Posture& p) { return p.nom == nom; })) continue;
        const std::string vehicule = jeep ? "jeep" : "camion";
        const auto& fiche = d[vehicule][a.id];
        if (fiche["segments"].l.size() != 19) continue;
        try {
            Posture p{nom};
            p.appui = vehicule;
            for (const auto& segment : fiche["segments"].l) p.segments.push_back(pose(segment));
            for (const auto& [id, q] : fiche["deposes"].o) p.deposes.push_back({id, pose(q)});
            const float force = a.id == "mecanicienne" || a.id == "tireuse" ? 290.f : 460.f;
            if (jeep) {
                p.prises.push_back({15, {-1.430f,1.080f,.742f}, force, -1, "cabine-jonc-droit", {1,0,0}});
                p.prises.push_back({8, {-1.400f,1.092f,.197f}, force, -1, "interieur-assise-passagers-toile", {1,0,0}});
            } else p.prises.push_back({15, {-1.560f,1.667f,.905f}, force, -1, "cabine-tirette-droit", {1,0,0}});
            a.postures.push_back(std::move(p));
        } catch (const Invalide&) { continue; }
    }
}
} // namespace sm
