// Le temps qu'il fait, d'heure en heure. Rien n'est gardé d'un appel à l'autre : tout se recalcule des étapes, donc la pause et le retour en arrière rendent le même ciel.
#include "Meteo.hpp"
#include "Json.hpp"
#include "Noyau.hpp"
#include <algorithm>
#include <cmath>

namespace ep {
using sm::Json;
namespace {
enum { NUAGES, PLUIE, ORAGE, BROUILLARD, NEIGE, SABLE, CENDRES };
using Air = std::array<float, 8>;
const char* const NOMS[] = {"beau", "nuages", "pluie", "orage", "brouillard", "neige", "tempete_de_sable", "cendres"};
std::string nu(const std::string& t) { std::string r; for (size_t i = 0; i < t.size(); ++i) { const char c = t[i]; if (t.compare(i, 2, "ê") == 0 || t.compare(i, 2, "é") == 0) { r += 'e'; ++i; } else r += c >= 'A' && c <= 'Z' ? char(c + 32) : c == ' ' || c == '-' ? '_' : c; } return r; }

struct Lecture {
    std::string& fautes;
    void faute(const std::string& ou, const std::string& quoi) { fautes += ou + " : " + quoi + "\n"; }
    template <class T> bool nombre(const Json& j, const std::string& ou, T& x, double a, double b) { if (j.genre != Json::Nombre || !std::isfinite(j.n)) { faute(ou, "un nombre attendu"); return false; } x = T(std::clamp(j.n, a, b)); return true; }
    bool genre(const Json& j, const std::string& ou, std::array<bool, Meteo::GENRES>& g) {
        std::vector<Json> l = j.genre == Json::Liste ? j.l : std::vector<Json>{j}; std::array<bool, Meteo::GENRES> r{}; if (l.empty()) r[Meteo::Beau] = true;
        for (auto& x : l) {
            std::string t = nu(x.t); if (t == "sable") t = "tempete_de_sable"; if (t == "cendre") t = "cendres"; bool su = false;
            if (x.genre == Json::Texte) for (int i = 0; i < Meteo::GENRES; ++i) if (t == NOMS[i]) r[size_t(i)] = su = true;
            if (!su) { std::string p; for (auto* n : NOMS) p += (p.empty() ? "" : ", ") + std::string(n); faute(ou, "un de ces mots, ou une liste de ces mots, attendu : " + p); return false; }
        }
        g = r; return true;
    }
    void vent(const Json& j, const std::string& ou, Meteo::Etat& e) {
        if (j.genre == Json::Nombre) { nombre(j, ou, e.vent, 0, 40); return; }
        if (j.genre != Json::Objet) return faute(ou, "un objet {\"force\", \"d_ou\"} ou un nombre de m/s attendu");
        for (auto& [k, v] : j.o) {
            if (v.genre == Json::Rien) continue;
            if (k == "force") nombre(v, ou + ".force", e.vent, 0, 40);
            else if (k == "d_ou") {
                if (float d = 0; v.genre == Json::Nombre) { if (nombre(v, ou + ".d_ou", d, -360, 360)) e.cap = std::fmod(720 - d, 360.f); continue; }
                static const std::pair<const char*, float> D[] = {{"nord", 0}, {"devant", 0}, {"sud", 180}, {"derriere", 180}, {"ouest", 90}, {"gauche", 90}, {"est", 270}, {"droite", 270}}; bool su = false;
                std::string t = nu(v.t); if (const size_t q = t.find("è"); q != std::string::npos) t.replace(q, 2, "e");
                for (auto& [n, c] : D) if (t == n) e.cap = c, su = true;
                if (!su) faute(ou + ".d_ou", "nord, sud, est, ouest, devant, derriere, gauche, droite, ou des degrés attendus");
            } else faute(ou + "." + k, "champ inconnu ; permis : force, d_ou");
        }
    }
    bool etat(const std::string& k, const Json& v, const std::string& ou, Meteo::Etat& e) {
        if (k == "genre") genre(v, ou, e.genre); else if (k == "force") nombre(v, ou, e.force, 0, 1); else if (k == "vent") vent(v, ou, e); else if (k == "brouillard") nombre(v, ou, e.brouillard, 0, 1); else return false;
        return true;
    }
};
Air demande(const Meteo::Etat& e) {
    Air a{}; const float f = e.force; auto met = [&](int k, float x) { a[size_t(k)] = std::max(a[size_t(k)], x); }; auto g = [&](Meteo::Genre k) { return e.genre[k]; };
    if (g(Meteo::Nuages)) met(NUAGES, .4f + .6f * f);
    if (g(Meteo::Pluie)) met(PLUIE, std::max(.05f, f)), met(NUAGES, .7f + .3f * f);
    if (g(Meteo::Orage)) met(ORAGE, std::max(.05f, f)), met(PLUIE, .35f + .65f * f), met(NUAGES, 1);
    if (g(Meteo::Brouillard)) met(BROUILLARD, std::max(.05f, f)), met(NUAGES, .6f);
    if (g(Meteo::Neige)) met(NEIGE, std::max(.05f, f)), met(NUAGES, .75f + .25f * f);
    if (g(Meteo::Sable)) met(SABLE, std::max(.05f, f)), met(NUAGES, .35f);
    if (g(Meteo::Cendres)) met(CENDRES, std::max(.05f, f)), met(NUAGES, .9f);
    if (e.brouillard >= 0) a[BROUILLARD] = e.brouillard;
    return a;
}
// Le vent que chaque temps amène, m/s à 10 m ; -1 : il ne dit rien du vent.
float ventDe(const Meteo::Etat& e) {
    if (e.vent >= 0) return e.vent;
    const float f = e.force; float v = -1; auto g = [&](Meteo::Genre k, float a, float b) { if (e.genre[k]) v = std::max(v, a + (b - a) * f); };
    g(Meteo::Nuages, 2, 5); g(Meteo::Pluie, 2, 9); g(Meteo::Orage, 7, 16); g(Meteo::Brouillard, 1.6f, .8f); g(Meteo::Neige, 1.5f, 8); g(Meteo::Sable, 10, 20); g(Meteo::Cendres, 1.5f, 5);
    return v;
}
uint64_t brasser(uint64_t x) { x += 0x9e3779b97f4a7c15ull; x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull; x = (x ^ (x >> 27)) * 0x94d049bb133111ebull; return x ^ (x >> 31); }
float un(uint64_t h, int k) { return float((brasser(h + uint64_t(k) * 7919) >> 24) & 0xffffff) / 16777216.f; }
}  // namespace

bool lireMeteo(const Json& j, Meteo& m, std::string& fautes, std::string& manque) {
    (void)manque; const size_t avant = fautes.size(); Lecture l{fautes}; Meteo r = m;
    if (j.genre != Json::Objet) { l.faute("meteo", "un objet attendu"); return false; }
    r.change.clear();
    for (auto& [k, v] : j.o) {
        if (v.genre == Json::Rien) continue;
        const std::string ou = "meteo." + k; r.dit = true;
        if (l.etat(k, v, ou, r.depart) || k == "change") continue;
        if (k == "heure") l.nombre(v, ou, r.heure, 0, 24); else l.faute(ou, "champ inconnu ; permis : genre, force, vent, brouillard, heure, change");
    }
    // Chaque changement part de l'état d'avant : « le vent se lève » garde la pluie qui tombait.
    if (const Json& c = j["change"]; c.genre == Json::Liste) {
        std::vector<Json> tri = c.l; std::stable_sort(tri.begin(), tri.end(), [](const Json& a, const Json& b) { return a["quand"].n < b["quand"].n; }); Meteo::Etat e = r.depart;
        for (size_t i = 0; i < tri.size() && i < 50; ++i) {
            const std::string ou = "meteo.change[" + std::to_string(i) + "]"; if (tri[i].genre != Json::Objet) { l.faute(ou, "un objet attendu"); continue; }
            Meteo::Change q; if (tri[i]["genre"].genre != Json::Rien) { e.vent = -1; e.brouillard = -1; }  // un autre temps amène son vent
            for (auto& [k, v] : tri[i].o) if (v.genre != Json::Rien && !l.etat(k, v, ou + "." + k, e)) { if (k == "quand") l.nombre(v, ou + ".quand", q.quand, 0, 7200); else if (k == "duree") l.nombre(v, ou + ".duree", q.duree, 1, 3600); else l.faute(ou + "." + k, "champ inconnu ; permis : quand, duree, genre, force, vent, brouillard"); }
            q.vers = e; r.change.push_back(q);
        }
    } else if (c.genre != Json::Rien) l.faute("meteo.change", "une liste attendue");
    if (fautes.size() > avant) return false;
    m = std::move(r); return true;
}

void Climat::poser(const Meteo& m, uint64_t graine) {
    etapes_.clear(); vent_ = cap_ = -1; graine_ = brasser(graine + 77); if (m.rien()) return;
    ajouter(0, 0, m.depart); for (auto& c : m.change) ajouter(c.quand, c.duree, c.vers);
}
void Climat::changer(const Meteo& m, double t) {
    if (m.rien()) return;
    std::erase_if(etapes_, [&](auto& e) { return e.t > t; });
    ajouter(t, 20, m.depart); for (auto& c : m.change) ajouter(t + std::max(c.quand, 20.), c.duree, c.vers);
}
Air Climat::air(const Etape& e, double t) const {
    float k = e.duree > 0 ? float(std::clamp((t - e.t) / e.duree, 0., 1.)) : 1; k = k * k * (3 - 2 * k); Air a; for (size_t i = 0; i < a.size(); ++i) a[i] = e.avant[i] + (e.vers[i] - e.avant[i]) * k; return a;
}
void Climat::ajouter(double t, double duree, const Meteo::Etat& v) {
    Etape e{}; e.t = etapes_.empty() ? t : std::max(t, etapes_.back().t); e.duree = duree; e.vers = demande(v);
    const Etape* p = etapes_.empty() ? nullptr : &etapes_.back(); if (p) e.avant = air(*p, e.t); else if (duree <= 0) e.avant = e.vers;
    const float f = ventDe(v); e.ventDit = f >= 0 || (p && p->ventDit); e.vent1 = f >= 0 ? f : 2;
    e.vent0 = !p ? (duree > 0 ? 0 : e.vent1) : p->vent0 + (p->vent1 - p->vent0) * float(p->duree > 0 ? std::clamp((e.t - p->t) / p->duree, 0., 1.) : 1);
    // Sans rien dire, il souffle de côté : c'est là qu'il se voit et qu'une balle le sent.
    e.cap = v.cap >= 0 ? v.cap : p ? p->cap : (un(graine_, 1) < .5f ? 90.f : 270.f) + 70 * (un(graine_, 2) - .5f);
    e.rafales = std::clamp(.35f + .45f * e.vers[ORAGE] + .3f * e.vers[SABLE] + .15f * e.vers[PLUIE] - .15f * e.vers[BROUILLARD], .2f, .95f);
    etapes_.push_back(e);
}
Temps Climat::a(double t) const {
    Temps r; if (etapes_.empty()) return r;
    const Etape* e = &etapes_.front(); size_t n = 0; for (size_t i = 0; i < etapes_.size(); ++i) if (etapes_[i].t <= t) e = &etapes_[i], n = i;
    const Air x = air(*e, t); r.nuages = x[NUAGES]; r.pluie = x[PLUIE]; r.orage = x[ORAGE]; r.brouillard = x[BROUILLARD]; r.neige = x[NEIGE]; r.sable = x[SABLE]; r.cendres = x[CENDRES];
    // Le sol, étape après étape : il se mouille en vingt secondes, sèche en quatre minutes ; les creux se remplissent et se vident plus lentement ; ce qui est posé reste, la pluie l'emporte.
    auto va = [](float& v, float but, double s, float monte, float baisse) { v = but + (v - but) * float(std::exp(-s / (but > v ? monte : baisse))); };
    for (size_t i = 0; i <= n; ++i) {
        const Etape& q = etapes_[i]; const Air& w = q.vers; const float p = w[PLUIE], sec = 1e6f, lave = p > .02f ? 60 : sec;
        const float but[5] = {p > .01f ? std::min(1.f, .35f + p) : 0, std::pow(p, .8f), w[NEIGE] > .01f ? std::min(1.f, .3f + w[NEIGE]) : 0, w[CENDRES] > .01f ? std::min(1.f, .3f + w[CENDRES]) : 0, w[SABLE] > .01f ? std::min(1.f, .3f + w[SABLE]) : 0};
        float* const v[5] = {&r.mouille, &r.flaques, &r.blanc, &r.gris, &r.poudre}; const float monte[5] = {20, 90, 150, 200, 120}, baisse[5] = {240, 400, lave, lave, lave};
        if (i == 0 && q.duree <= 0) { for (int k = 0; k < 5; ++k) *v[k] = but[k]; continue; }  // le niveau s'ouvre sous un temps installé
        const double fin = i < n ? etapes_[i + 1].t : t, s = std::max(0., fin - q.t - .4 * q.duree); for (int k = 0; k < 5; ++k) va(*v[k], but[k], s, monte[k], baisse[k]);
    }
    const float k = e->duree > 0 ? float(std::clamp((t - e->t) / e->duree, 0., 1.)) : 1;
    r.ventDit = e->ventDit; r.vent = e->vent0 + (e->vent1 - e->vent0) * k; r.cap = e->cap; r.rafales = e->rafales;
    const auto b = brouillard(r); const float s = b.dense + b.partout; r.portee = s > 1e-5f ? 3 / s : 1e9f;
    const float souffle = r.ventDit ? std::clamp((r.vent - 6) / 18, 0.f, 1.f) : 0; r.bruit = std::clamp(1 - (1 - .62f * std::sqrt(r.pluie)) * (1 - .6f * souffle) * (1 - .25f * r.sable), 0.f, .95f);
    return r;
}
BrouillardGPU brouillard(const Temps& t) {  // m-1 ; 3 sur la somme : la distance où il ne reste que 5 % du contraste
    // why: à force moyenne on joue, un homme se voit à cent cinquante mètres sous ce qui tombe ; seul le plein temps bouche la vue
    return {.12f * std::pow(t.brouillard, 3.f), 16, .0107f * std::pow(t.pluie, 3.2f) + .033f * std::pow(t.neige, 4.4f) + .16f * std::pow(t.sable, 3.f) + .025f * std::pow(t.cendres, 3.f), std::min(1.f, t.brouillard * 3)};
}
float aTravers(const Temps& t, const AirGPU& air, const std::array<float, 3>& a, const std::array<float, 3>& b) {
    const BrouillardGPU q = brouillard(t); if (q.dense + q.partout <= 0) return 1;
    const float x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2], l = std::sqrt(x * x + y * y + z * z); if (l < 1e-3f) return 1;
    return std::exp(-smVoile(q, air.gx, air.gz, a[0], a[1], a[2], x / l, y / l, z / l, l));
}
void Climat::eclairs(double de, double jusque, std::vector<Eclair>& l) const {
    if (etapes_.empty()) return;
    constexpr double PAS = 1.5;  // au plus un éclair par tranche
    for (long i = std::max(0l, long(std::floor(de / PAS))); i * PAS <= jusque; ++i) {
        const uint64_t h = brasser(graine_ ^ (uint64_t(i) * 0x100000001b3ull)); const double t = (i + un(h, 1)) * PAS; if (t <= de || t > jusque) continue;
        const Etape* e = &etapes_.front(); for (auto& x : etapes_) if (x.t <= t) e = &x;
        const float o = air(*e, t)[ORAGE]; if (o < .02f || un(h, 2) > float(PAS) / (16 - 12 * o)) continue;
        const float a = 6.2831853f * un(h, 3), d = 260 + 3300 * std::pow(un(h, 4), 1.4f); l.push_back({t, d * std::cos(a), d * std::sin(a), 900, .55f + .45f * un(h, 5), uint32_t(h >> 32)});
    }
}
void Climat::souffler(sm::Simulation& s, double t) {
    const Temps w = a(t); if (!w.ventDit || (vent_ >= 0 && std::fabs(w.vent - vent_) < .4f && std::fabs(w.cap - cap_) < 1)) return;
    vent_ = w.vent; cap_ = w.cap; s.souffler(w.vent, w.cap, w.rafales);
}
}  // namespace ep
