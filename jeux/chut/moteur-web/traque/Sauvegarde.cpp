// Écrire et relire l'état exact d'une partie. Une seule liste de champs, parcourue dans les deux sens ; une empreinte refuse un fichier abîmé ou d'un autre récit.
#include "Partie.hpp"
#include <cstdlib>
#include <sstream>
#include <type_traits>
namespace traque {
namespace {
uint32_t empreinte(const std::string& s) { uint32_t h = 2166136261u; for (unsigned char c : s) h = (h ^ c) * 16777619u; return h; }
struct Plume { std::string s; static constexpr bool lit = false; bool ok = true;
    void nombre(double& v) { char c[40]; std::snprintf(c, sizeof c, "%.17g ", v); s += c; } void nombre(float& v) { char c[32]; std::snprintf(c, sizeof c, "%.9g ", double(v)); s += c; }
    void mot(std::string& v) { s += std::to_string(v.size()) + ":" + v + " "; } };
struct Oeil { const char* p; const char* fin; static constexpr bool lit = true; bool ok = true;
    template <class T> void nombre(T& v) { char* q; const double x = std::strtod(p, &q); if (q == p || q >= fin) { ok = false; return; } v = T(x); p = q + 1; }
    void mot(std::string& v) { char* q; const long n = std::strtol(p, &q, 10); if (q == p || *q != ':' || n < 0 || n > fin - q - 2) { ok = false; return; } v.assign(q + 1, size_t(n)); p = q + 1 + n + 1; } };

template <class A> struct Champs {
    A& a;
    template <class... T> void operator()(T&... v) { (un(v), ...); }
    void un(float& v) { a.nombre(v); } void un(double& v) { a.nombre(v); } void un(std::string& v) { a.mot(v); }
    void un(P3& v) { (*this)(v.x, v.y, v.z); } void un(Hasard& v) { un(v.e); }
    template <class T> requires(std::is_integral_v<T> || std::is_enum_v<T>) void un(T& v) { double x = double(v); a.nombre(x); if constexpr (A::lit) if (a.ok) { if constexpr (std::is_same_v<T, bool>) v = x != 0; else v = T(int64_t(x)); } }
    template <class T> void un(std::vector<T>& v) { int n = int(v.size()); un(n); if constexpr (A::lit) { if (!a.ok || n < 0 || n > 1000000) { a.ok = false; return; } v.resize(size_t(n)); } for (auto& x : v) { un(x); if (!a.ok) return; } }
    void un(std::pair<int, int>& v) { (*this)(v.first, v.second); }
    void un(EtatPorte& v) { (*this)(v.part, v.but, v.vite, v.verrou, v.claque, v.muet, v.essais, v.attend); }
    void un(EtatMobile& v) { (*this)(v.p, v.p0, v.p1, v.cap, v.cap0, v.cap1, v.tan, v.tan0, v.tan1, v.rou, v.rou0, v.rou1, v.t, v.en, v.visible, v.angle, v.periode, v.phase, v.attend, v.attVisible, v.attP, v.attCap, v.attTan, v.attRou); }
    void un(EtatVue& v) { (*this)(v.eclaire, v.sombre, v.hors, v.loin, v.vu); } void un(EtatLampe& v) { (*this)(v.a, v.but, v.vite, v.tremble); }
    void un(Fil& v) { (*this)(v.pile, v.reste); } void un(Tenu& v) { (*this)(v.liste, v.i, v.t, v.reste, v.p); } void un(Pas& v) { (*this)(v.dans, v.force, v.matiere); }
    void un(Echo& v) { (*this)(v.liste, v.i, v.reste, v.calme, v.restent, v.file, v.entendu); } void un(Affiche& v) { (*this)(v.texte, v.reste); }
    void un(EtatRodeur& v) { (*this)(v.present, v.immobile, v.inoffensif, v.p, v.cap, v.vitesse, v.phase, v.tete, v.penche, v.allure, v.consigne, v.mode, v.avant, v.ronde, v.rang, v.garde, v.parListe, v.parActe, v.parRang, v.zone, v.t, v.pause, v.repos, v.sourd, v.signe, v.touche, v.silence, v.evite, v.traverse, v.progres, v.recherches, v.echecs, v.froles, v.dernier, v.but, v.eviteP, v.jalon, v.chemin, v.i, v.mur, v.aEntendu); }
    void un(Etat& v) {
        (*this)(v.h, v.temps, v.corps, v.vitesse, v.cap, v.site, v.yeux, v.taille, v.enjambee, v.gauche, v.air, v.essouffle, v.reprise, v.tSouffle, v.retient, v.saoule, v.lampeTenue, v.lampe, v.elan, v.manivelle, v.tourne, v.tManivelle, v.posee, v.poseeEn, v.poseeReste, v.poseeT);
        (*this)(v.mains, v.geste, v.gesteT, v.gesteBruit, v.gesteP, v.porte, v.porteT, v.portes, v.mobiles, v.lampes, v.vues, v.courant, v.quand, v.marques, v.faitsGestes, v.faitsRegles, v.suivis, v.etape, v.tEtape, v.fils, v.attentes, v.tenus, v.echos, v.affiches);
        (*this)(v.moment, v.tenirMoment, v.peur, v.peurBas, v.peurReste, v.noir, v.noirBut, v.noirVite, v.fin, v.finEn, v.fini, v.fort, v.tFort, v.calme, v.tAttire, v.sursauts, v.r);
    }
};
}
std::string ecrire(const Partie& p) {
    Plume a; Champs<Plume> c{a}; Etat e = p.saisie >= 0 ? p.repere : p.e, r = p.repere; int s = p.saisies; float v = p.reveil; c(e, r, s, v);
    return "traque 1 " + std::to_string(p.recit.empreinte) + " " + std::to_string(empreinte(a.s)) + "\n" + a.s;
}
bool relire(Partie& p, const std::string& s) {
    const size_t n = s.find('\n'); if (n == std::string::npos) return false;
    std::istringstream t(s.substr(0, n)); std::string nom; int version = 0; uint32_t recit = 0, corps = 0; t >> nom >> version >> recit >> corps; const std::string reste = s.substr(n + 1);
    if (!t || nom != "traque" || version != 1 || recit != p.recit.empreinte || corps != empreinte(reste)) return false;
    Oeil a{reste.data(), reste.data() + reste.size() + 1}; Champs<Oeil> c{a}; Etat e, r; int saisies = 0; float reveil = 0; c(e, r, saisies, reveil); if (!a.ok) return false;
    for (const Etat* x : {&e, &r}) if (x->portes.size() != p.lieu.portes.size() || x->mobiles.size() != p.lieu.mobiles.size() || x->lampes.size() != p.lieu.lampes.size() || x->vues.size() != p.recit.vues.size() || (!x->r.zone.empty() && x->r.zone.size() != p.lieu.pieces.size()) || x->r.ronde >= int(p.lieu.rondes.size())) return false;
    if (e.r.mode == Mode::Poursuit || e.r.mode == Mode::Elan || e.r.mode == Mode::Saisir) e.r.mode = Mode::Arrive, e.r.t = 0, e.r.chemin.clear();
    p.e = std::move(e); p.repere = std::move(r); p.saisies = saisies; p.reveil = reveil; p.saisie = -1; p.demandeRepere = -2; p.bruits.clear(); p.vise = {}; p.montrer(0, {}); return true;
}
}  // namespace traque
