#include "MondeLire.hpp"
#include "Json.hpp"
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include "Chemin.hpp"
#include <sstream>

namespace etabli {
using sm::Json;
static bool fichier(const std::string& chemin, Json& j) {
    std::ifstream f(sm::cheminUTF8(chemin)); if (!f) return false;
    std::stringstream s; s << f.rdbuf(); return Json::lire(s.str(), j);
}
static V3 v3(const Json& j) { return j.l.size() < 3 ? V3{} : V3{float(j.l[0].n), float(j.l[1].n), float(j.l[2].n)}; }

Matiere matiereDe(const std::string& nom, const std::string& objet) {
    auto a = [&](const char* m) { return nom.find(m) != std::string::npos; };
    if (a("verre")) return Matiere::Verre;
    if (a("fer_blanc") || a("ferblanc") || a("fer-blanc") || a("tole")) return Matiere::FerBlanc;
    if (a("frene")) return Matiere::Frene;
    if (a("pin")) return Matiere::Pin;
    if (a("chene")) return Matiere::Chene;
    if (a("brique") || a("terre")) return Matiere::TerreCuite;
    if (objet == "boite") return Matiere::FerBlanc;
    if (a("acier") || a("fonte") || a("fer")) return Matiere::Acier;
    if (objet == "planche") return Matiere::Pin;
    if (objet == "etabli" || objet == "billot") return Matiere::Chene;
    if (objet == "brique") return Matiere::TerreCuite;
    if (objet.starts_with("clou") || objet == "enclume") return Matiere::Acier;
    return Matiere::Autre;
}

// MARK: coques de secours
static Coquille bloc(float x0, float x1, float y0, float y1, float z0, float z1) {
    Coquille c; for (int i = 0; i < 8; ++i) c.push_back({i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0}); return c;
}
/// Un tronc rond le long de l'axe `a` (0 x, 1 y), de `d` à `e`, rayons ra et rb.
static Coquille rond(int a, float d, float e, float ra, float rb, int n = 16, float aplati = 1) {
    Coquille c;
    for (int i = 0; i < n; ++i) { const float t = 6.2831853f * (i + .5f) / n, u = std::cos(t), w = std::sin(t) * aplati;
        for (int k = 0; k < 2; ++k) { const float r = k ? rb : ra, l = k ? e : d; c.push_back(a ? V3{r * u, l, r * w} : V3{l, r * u, r * w}); } }
    return c;
}
static Modele secours(const std::string& id) {
    Modele m; m.id = id; m.secours = true;
    auto forme = [&](const char* nom, const char* matiere, float masse, std::vector<Coquille> c) { m.formes.push_back({nom, matiere, nom, 0, 0, masse}); m.coques[nom] = std::move(c); };
    if (id == "etabli") forme("plateau", "chene", 60, {bloc(-.8f, .8f, -.08f, 0, -.35f, .35f)});
    else if (id == "marteau") {
        std::vector<Coquille> tete{rond(0, .022f, .062f, .0125f, .0145f), rond(0, -.013f, .024f, .0125f, .0115f)};
        for (float s : {-1.f, 1.f}) {  // chaque dent : trois tronçons, la courbe tourne vers le manche
            const float x[4] = {-.011f, -.031f, -.050f, -.066f}, y[4] = {.0115f, .0085f, -.002f, -.018f}, e[4] = {.018f, .012f, .0075f, .002f};
            for (int k = 0; k < 3; ++k) { Coquille c; for (int i : {k, k + 1}) { const float z0 = k ? .0018f + .0006f * i : .0012f, z1 = .0105f + .0005f * i; for (float z : {z0, z1}) for (float h : {0.f, e[i]}) c.push_back({x[i], y[i] - h, s * z}); } tete.push_back(c); }
        }
        forme("tete", "acier", .55f, tete);
        forme("manche", "frene", .20f, {rond(1, -.012f, -.10f, .0095f, .011f, 12, .75f), rond(1, -.10f, -.3175f, .011f, .0155f, 12, .75f)});
    } else if (id == "planche") forme("planche", "pin", 1.1f, {bloc(-.30f, .30f, 0, .028f, -.0725f, .0725f)});
    else if (id == "billot") forme("billot", "chene", 3.7f, {bloc(-.12f, .12f, 0, .09f, -.12f, .12f)});
    else if (id == "enclume") forme("enclume", "acier", 5.5f, {bloc(-.10f, .10f, .055f, .080f, -.03f, .03f), bloc(-.035f, .035f, .02f, .055f, -.022f, .022f), bloc(-.06f, .06f, 0, .02f, -.04f, .04f)});
    else if (id == "brique") forme("brique", "terre_cuite", 2.5f, {bloc(-.11f, .11f, 0, .06f, -.0525f, .0525f)});
    else if (id == "bocal") {
        std::vector<Coquille> c{rond(1, 0, .005f, .042f, .042f)};
        for (int i = 0; i < 12; ++i) { Coquille p; for (int k : {i, i + 1}) for (float r : {.0385f, .042f}) for (float y : {.005f, .12f}) { const float t = 6.2831853f * k / 12; p.push_back({r * std::cos(t), y, r * std::sin(t)}); } c.push_back(p); }
        forme("bocal", "verre", .32f, c);
    } else if (id == "boite") forme("boite", "fer_blanc", .11f, {bloc(-.055f, .055f, 0, .0015f, -.04f, .04f), bloc(-.055f, -.0535f, .0015f, .035f, -.04f, .04f), bloc(.0535f, .055f, .0015f, .035f, -.04f, .04f), bloc(-.0535f, .0535f, .0015f, .035f, -.04f, -.0385f), bloc(-.0535f, .0535f, .0015f, .035f, .0385f, .04f)});
    else if (id == "clou") {
        Coquille tige = rond(1, 0, -.064f, .0015f, .0015f, 8); tige.push_back({0, -.070f, 0});
        forme("clou", "acier", .0039f, {tige, rond(1, 0, .0013f, .0035f, .0034f, 12)});
    } else forme(id.c_str(), "", .2f, {bloc(-.03f, .03f, 0, .06f, -.03f, .03f)});
    return m;
}

// Ce que l'objet ne dit pas se lit dans ses coques, selon les repères du plan commun.
static void lieux(Modele& m, const Json& j) {
    if (auto& p = j["prises"]["manche"]; p.genre == Json::Objet && p["de"].l.size() == 3 && p["a"].l.size() == 3) { m.manche = true; m.mancheDe = v3(p["de"]); m.mancheA = v3(p["a"]); if (p["rayon"].n > 0) m.mancheRayon = float(p["rayon"].n); }
    auto place = [&](const char* nom, bool& a, V3& p, V3& n) { auto& q = j["places"][nom]; if (q["p"].l.size() == 3 && q["n"].l.size() == 3) { a = true; p = v3(q["p"]); n = E(J(v3(q["n"])).NormalizedOr(JPH::Vec3::sAxisY())); } return a; };
    if (place("frappe", m.frappe, m.frappeP, m.frappeN) && j["places"]["frappe"]["rayon"].n > 0) m.frappeRayon = float(j["places"]["frappe"]["rayon"].n);
    place("griffe", m.griffe, m.griffeP, m.griffeN);
    if (m.id != "marteau") return;
    float xmax = -1, ymin = 1, xmin = 1; for (auto& [_, cs] : m.coques) for (auto& c : cs) for (auto& p : c) { xmax = std::max(xmax, p.x); ymin = std::min(ymin, p.y); xmin = std::min(xmin, p.x); }
    if (!m.manche) { m.manche = true; m.mancheDe = {0, -.035f, 0}; m.mancheA = {0, ymin + .012f, 0}; }
    if (!m.frappe) {
        m.frappe = true; V3 s; int n = 0; float r = 0;
        for (auto& [_, cs] : m.coques) for (auto& c : cs) for (auto& p : c) if (p.x > xmax - .003f) { s.y += p.y; s.z += p.z; ++n; }
        s.y /= float(std::max(n, 1)); s.z /= float(std::max(n, 1));
        for (auto& [_, cs] : m.coques) for (auto& c : cs) for (auto& p : c) if (p.x > xmax - .003f) r = std::max(r, std::hypot(p.y - s.y, p.z - s.z));
        m.frappeP = {xmax, s.y, s.z}; m.frappeN = {1, 0, 0}; if (r > .004f) m.frappeRayon = r;
    }
    if (!m.griffe) { m.griffe = true; m.griffeP = {xmin * .5f, 0, 0}; m.griffeN = {-1, 0, 0}; }
}

Modele lireModele(const std::string& dossier, const std::string& id) {
    Json j; Modele m;
    if (!fichier(dossier + "/" + id + "/objet.json", j) || j["formes"].l.empty() || j["coques"].o.empty()) { m = secours(id); lieux(m, {}); return m; }
    m.id = id;
    for (auto& f : j["formes"].l) m.formes.push_back({f["nom"].t, f["matiere"].t, f["corps"].t.empty() ? f["nom"].t : f["corps"].t, uint32_t(f["debut"].n), uint32_t(f["nombre"].n), float(f["masse"].n)});
    for (auto& [nom, cs] : j["coques"].o) for (auto& c : cs.l) { Coquille q; for (auto& p : c.l) q.push_back(v3(p)); if (q.size() >= 4) m.coques[nom].push_back(std::move(q)); }
    lieux(m, j); return m;
}

std::vector<Depart> lireScene(const std::string& dossier) {
    Json j; std::vector<Depart> l;
    if (fichier(dossier + "/scene.json", j) && !j["objets"].l.empty()) {
        for (auto& o : j["objets"].l) {
            Depart d; d.objet = o["objet"].t; d.pose.p = v3(o["p"]); d.fixe = o["fixe"].b; d.enfonce = float(o["enfonce"].n);
            if (auto& q = o["q"]; q.l.size() == 4) d.pose.q = E(JPH::Quat(float(q.l[0].n), float(q.l[1].n), float(q.l[2].n), float(q.l[3].n)).Normalized());
            l.push_back(d);
        }
        return l;
    }
    const float r = .70710678f;
    l = {{"etabli", {{0, 0, 0}, {}}, true}, {"planche", {{0, 0, .02f}, {}}}, {"marteau", {{.27f, .042f, .06f}, {-r, 0, 0, r}}}, {"enclume", {{-.46f, 0, .06f}, {}}}, {"billot", {{.52f, 0, -.15f}, {}}},
         {"brique", {{-.42f, 0, -.18f}, {}}}, {"bocal", {{.26f, 0, -.22f}, {}}}, {"boite", {{.02f, 0, -.2f}, {}}}, {"clou", {{-.12f, .078f, .02f}, {}}, false, .020f}};
    for (int i = 0; i < 6; ++i) l.push_back({"clou", {{-.14f + .03f * float(i), .0036f, .17f}, {r, 0, 0, r}}});
    return l;
}

bool lireMaillage(const std::string& dossier, const Modele& m, uint32_t rang, Forme& s) {
    auto& f = m.formes[rang]; const std::string nom = m.id + "/" + f.matiere;
    if (m.secours) {
        auto it = m.coques.find(f.corps); if (it == m.coques.end()) return false;
        for (auto& c : it->second) {
            JPH::Array<JPH::Vec3> p; for (auto& x : c) p.push_back(J(x));
            auto r = JPH::ConvexHullShapeSettings(p, 0).Create(); if (r.HasError()) continue;
            auto* h = static_cast<const JPH::ConvexHullShape*>(r.Get().GetPtr()); const auto cm = h->GetCenterOfMass();
            for (JPH::uint i = 0; i < h->GetNumFaces(); ++i) {
                JPH::uint l[256]; const JPH::uint n = h->GetFaceVertices(i, 256, l); const auto no = h->GetPlanes()[i].GetNormal(); const uint32_t b = uint32_t(s.sommets.size());
                for (JPH::uint k = 0; k < n; ++k) { const auto q = h->GetPoint(l[k]) + cm; s.sommets.push_back({E(q), E(no), q.GetX(), q.GetZ(), {1, 0, 0}}); }
                for (JPH::uint k = 2; k < n; ++k) s.indices.insert(s.indices.end(), {b, b + k - 1, b + k});
            }
        }
    } else {
        std::ifstream b(sm::cheminUTF8(dossier + "/" + m.id + "/objet.bin"), std::ios::binary); if (!b) return false;
        b.seekg(0, std::ios::end); const size_t taille = size_t(b.tellg());
        size_t fin = 0; for (auto& x : m.formes) fin = std::max(fin, size_t(x.debut) + x.nombre);
        if (taille < fin * 4) return false;
        const size_t ici = taille - fin * 4, n = ici / 48;  // sommets, puis indices
        std::vector<uint32_t> id(f.nombre); b.seekg(std::streamoff(ici + size_t(f.debut) * 4)); b.read(reinterpret_cast<char*>(id.data()), std::streamsize(id.size() * 4));
        std::vector<uint32_t> place(n, RIEN); b.seekg(0); std::vector<float> v(n * 12); b.read(reinterpret_cast<char*>(v.data()), std::streamsize(n * 48));
        if (!b) return false;
        for (auto i : id) { if (i >= n) return false; if (place[i] == RIEN) { place[i] = uint32_t(s.sommets.size()); const float* q = &v[i * 12]; s.sommets.push_back({{q[0], q[1], q[2]}, {q[3], q[4], q[5]}, q[6], q[7], {q[8], q[9], q[10]}, q[11]}); } s.indices.push_back(place[i]); }
    }
    s.lots = {{0, uint32_t(s.indices.size()), nom}}; return true;
}
}  // namespace etabli
