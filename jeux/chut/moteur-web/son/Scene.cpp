// La scène : du fil du jeu au fil du son sans verrou, puis chaque voix à sa place autour de la tête, la pièce, et un dernier étage qui protège l'oreille.
#include "SceneCommun.hpp"
#include "Garde.hpp"
#include <array>
#include <atomic>
namespace sm {

namespace scene {
constexpr int VOIX = 44, PLEINES = 30, CLES = 64;           // PLEINES : ce qui sonne ensemble ; le reste sert à celles qui s'éteignent
// Niveaux réglés sur les mesures de essais-son/scene : à un mètre, à force 1.
// envoi : une vraie pièce rendrait deux fois plus ; on garde le direct devant, car savoir d'où ça vient est tout le jeu.
constexpr Programme PROGRAMMES[] = {
    // nom, famille, dure, niveau, vie, fin, envoi, préparer, rendre (nul : seulement des contacts)
    {"pas", Joueur, false, 0.42f, 0, .1f, .8f, pasPrepare, nullptr},
    {"pas-rodeur", Rodeur, true, 1.0f, 0, .25f, 0.3f, rodeurPrepare, rodeurRend},
    {"pas-dessus", Rodeur, true, 0.83f, 0, .4f, 0.21f, dessusPrepare, dessusRend},
    {"porte-grince", Monde, true, 0.19f, 0, .08f, 0.4f, grincePrepare, grinceRend},
    {"porte-claque", Monde, false, 1.5f, 0, .3f, 0.44f, claquePrepare, claqueRend},
    {"poignee", Monde, false, 0.72f, 0, .1f, 0.32f, poigneePrepare, nullptr},
    {"loquet", Monde, false, 0.51f, 0, .1f, 0.32f, loquetPrepare, nullptr},
    {"manivelle", Monde, true, 0.26f, 0, 3, 0.24f, manivellePrepare, manivelleRend},
    {"souffle", Joueur, true, 0.097f, 0, .09f, .12f, soufflePrepare, souffleRend},
    {"souffle-retenu", Joueur, true, 0.067f, 0, .05f, .1f, retenuPrepare, retenuRend},
    {"souffle-repris", Joueur, true, 0.097f, 0, .12f, .2f, reprisPrepare, reprisRend},
    {"coeur", Intime, true, 1.4f, 6, .25f, 0, coeurPrepare, coeurRend},
    {"souffle-rodeur", Rodeur, true, 0.32f, 0, .16f, 0.15f, souffleRodeurPrepare, souffleRodeurRend},
    {"gorge-rodeur", Rodeur, true, 0.59f, 0, .2f, 0.24f, gorgePrepare, gorgeRend},
    {"frottement-mur", Monde, true, 0.39f, 0, .2f, 0.32f, murPrepare, murRend},
    {"chaise-traine", Monde, true, 0.3f, 0, .3f, 0.4f, chaisePrepare, chaiseRend},
    {"bois-travaille", Fond, true, 0.36f, 0, 1, 0.4f, boisPrepare, boisRend},
    {"vent-dehors", Fond, true, 0.025f, 9, .8f, 0.12f, ventPrepare, ventRend},
    {"goutte", Fond, true, 0.12f, 0, .3f, 0.48f, gouttePrepare, goutteRend},
    {"frigo", Fond, true, 0.22f, 6, 3, 0.28f, frigoPrepare, frigoRend},
    {"neon", Fond, true, 0.097f, 5, .03f, 0.2f, neonPrepare, neonRend},
    {"disjoncteur", Monde, false, 0.53f, 0, .3f, 0.4f, disjoncteurPrepare, disjoncteurRend},
    {"radio-parasite", Monde, true, 0.22f, 6, .03f, 0.32f, radioPrepare, radioRend},
    {"sonnerie-telephone", Monde, true, 0.86f, 0, .16f, 0.4f, sonneriePrepare, sonnerieRend},
    {"decroche", Monde, false, 0.38f, 0, .1f, 0.16f, decrochePrepare, nullptr},
    {"ligne", Intime, true, 0.28f, 5, .02f, .04f, lignePrepare, ligneRend},
    {"echo-de-soi", Intime, true, 0.39f, 9, .02f, .04f, echoPrepare, echoRend},
    {"tic-tac", Fond, true, 0.3f, 0, .2f, 0.32f, ticPrepare, ticRend},
    {"remontoir", Monde, true, 0.41f, 0, .25f, 0.32f, remontoirPrepare, remontoirRend},
    {"carillon", Couvre, true, 0.29f, 0, 2.2f, 0.4f, carillonPrepare, carillonRend},
    {"papier", Monde, false, 0.6f, 0, .1f, 0.16f, papierPrepare, nullptr},
    {"cle", Monde, false, 0.25f, 0, .1f, 0.28f, clePrepare, nullptr},
    {"verre-tinte", Monde, false, 0.12f, 0, .5f, 0.4f, verrePrepare, nullptr},
    {"silence-lourd", Intime, true, 0.24f, 0, 1.4f, 0, silencePrepare, silenceRend},
};
constexpr int NOMBRE = int(sizeof PROGRAMMES / sizeof *PROGRAMMES);
int trouver(const std::string& s) { for (int i = 0; i < NOMBRE; ++i) if (s == PROGRAMMES[i].nom) return i; return -1; }
Mat matiereDe(const std::string& s) {
    static constexpr const char* N[] = {"parquet", "tapis", "carrelage", "terre", "gravier", "comtoise", "cuisine", "salon", "bureau", "laine", "serrure", "paroles", "tonalite", "fidele"};
    const char* c = s.c_str(); if (s.rfind("horloge-", 0) == 0) c += 8;
    for (int i = 0; i < int(Inconnue); ++i) if (!std::strcmp(c, N[i])) return Mat(i);
    return Inconnue;
}
float fini(float x, float sinon) { return std::isfinite(x) ? x : sinon; }

struct Etat { float p[3] = {0, 0, 1.6f}, cap = 0, site = 0, peur = 0; bool pause = true; Salle piece; };
struct Ordre {
    enum Quoi : uint8_t { Situer, Naitre, Tenir, Lacher, Taire } quoi = Situer;
    int recette = 0, cle = 0; Mat matiere = Inconnue; float p[3] = {}, force = 1, etouffe = 0, depuis = 0; uint32_t graine = 1; Etat etat;
};
struct File {  // un seul fil écrit, un seul lit
    static constexpr uint32_t N = 1024; std::array<Ordre, N> l; std::atomic<uint32_t> e{0}, s{0};
    bool poser(const Ordre& o) { const uint32_t k = e.load(std::memory_order_relaxed); if (k - s.load(std::memory_order_acquire) >= N) return false; l[k % N] = o; e.store(k + 1, std::memory_order_release); return true; }
    const Ordre* lire() { const uint32_t k = s.load(std::memory_order_relaxed); return k != e.load(std::memory_order_acquire) ? &l[k % N] : nullptr; }
    void lu() { s.store(s.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
};

}  // namespace scene
using namespace scene;

struct Scene::Dedans {
    // Fil du jeu
    struct Tenue { int cle = 0, recette = 0; bool vue = false; }; std::array<Tenue, CLES> tenues; double temps = 0, dernierRodeur = -1e9; std::atomic<float> vol{.8f};
    File file; std::atomic<Renvoi*> neuf{nullptr}, vieux{nullptr};
    // Fil du son
    std::array<Voix, VOIX> v; std::array<Oreilles, VOIX> o; std::unique_ptr<Renvoi> renvoi = std::make_unique<Renvoi>(); Bibliotheque corps; Commune air; Garde garde; Etat etat;
    float G[BLOC] = {}, D[BLOC] = {}, porte = 0, gainVol = -1; int reste = 0, muet = 1 << 20; bool vider = false; uint32_t compte = 0;
    Dedans() { air.corps = &corps; }
    ~Dedans() { delete neuf.load(); delete vieux.load(); }
    void lire(); void naitre(const Ordre&, bool fantome); void situer(Voix&, const float* p, float etouffe, bool saut); void coeur(); void bloc(); void voix(int i, float* envoi);
};

// MARK: fil du jeu
Scene::Scene() : d_(std::make_unique<Dedans>()) {}
Scene::~Scene() = default;
const std::vector<std::string>& Scene::recettes() { static const std::vector<std::string> l = [] { std::vector<std::string> r; for (auto& p : PROGRAMMES) r.push_back(p.nom); return r; }(); return l; }
void Scene::volume(float v) { d_->vol = std::clamp(fini(v, 0), 0.f, 1.f); }
void Scene::taire() {
    auto& d = *d_; delete d.vieux.exchange(nullptr); delete d.neuf.exchange(new Renvoi);   // la pièce aussi se tait : une neuve attend, l'ancienne se rend au prochain passage ici
    Ordre o; o.quoi = Ordre::Taire; if (d.file.poser(o)) for (auto& t : d.tenues) t.cle = 0;
}
void Scene::suivre(const Auditeur& a, const std::vector<Emission>& l, double dt, bool pause) {
    auto& d = *d_; delete d.vieux.exchange(nullptr);
    Ordre s; s.quoi = Ordre::Situer; for (int k = 0; k < 3; ++k) s.etat.p[k] = fini(a.p[k], 0); s.etat.cap = fini(a.cap, 0); s.etat.site = fini(a.site, 0); s.etat.peur = std::clamp(fini(a.peur, 0), 0.f, 1.f); s.etat.pause = pause; s.etat.piece = a.piece;
    d.file.poser(s); if (pause) return;                                            // en pause, rien ne naît et rien n'est lâché
    d.temps += dt; for (auto& t : d.tenues) t.vue = false;
    for (auto& e : l) {
        Ordre o; o.recette = trouver(e.recette); if (o.recette < 0) continue;
        o.cle = std::max(0, e.cle); o.matiere = matiereDe(e.matiere); o.force = std::clamp(fini(e.force, 0), 0.f, 3.f); o.etouffe = std::clamp(fini(e.etouffe, 0), 0.f, 1.f); o.graine = e.graine;
        bool bon = true; for (int k = 0; k < 3; ++k) { o.p[k] = e.p[k]; bon = bon && std::isfinite(e.p[k]); } if (!bon) continue;
        o.quoi = Ordre::Naitre;
        if (o.cle) {
            Dedans::Tenue *t = nullptr, *vide = nullptr; for (auto& x : d.tenues) { if (x.cle == o.cle && x.recette == o.recette) t = &x; else if (!x.cle && !vide) vide = &x; }
            if (t) { t->vue = true; o.quoi = Ordre::Tenir; d.file.poser(o); continue; }
            if (!vide || o.force <= 0) continue;
            if (d.file.poser(o)) *vide = {o.cle, o.recette, true};
            continue;
        }
        if (o.force <= 0) continue;
        if (o.recette == 1) { o.depuis = float(std::min(d.temps - d.dernierRodeur, 60.)); d.dernierRodeur = d.temps; }
        d.file.poser(o);
    }
    for (auto& t : d.tenues) if (t.cle && !t.vue) { Ordre o; o.quoi = Ordre::Lacher; o.cle = t.cle; o.recette = t.recette; if (d.file.poser(o)) t.cle = 0; }
}

// MARK: fil du son
void Scene::Dedans::situer(Voix& v, const float* p, float etouffe, bool saut) { for (int k = 0; k < 3; ++k) v.p[k] = p[k]; v.etouffe = etouffe; if (saut) v.gain = -1; }
void Scene::Dedans::naitre(const Ordre& q, bool fantome) {
    int libre = -1; for (int i = 0; i < VOIX; ++i) if (!v[size_t(i)].la) { libre = i; break; }
    if (libre < 0) return;
    Voix& x = v[size_t(libre)]; x = Voix{}; const Programme& P = PROGRAMMES[q.recette]; ++compte;
    x.la = true; x.fantome = fantome; x.recette = q.recette; x.cle = q.cle; x.matiere = q.matiere; x.identite = q.graine; x.graine = melange(q.graine * 2654435761u + compte * 7919u); x.h.g = x.graine | 1; for (int k = 0; k < 4; ++k) x.h.b();
    x.force = x.voulue = q.force; x.a[1] = q.recette == 1 && q.depuis < 30 ? q.depuis : 0; situer(x, q.p, q.etouffe, true);
    float r = 0; for (int k = 0; k < 3; ++k) r += (x.p[k] - etat.p[k]) * (x.p[k] - etat.p[k]);
    x.attente = fantome ? 0 : std::sqrt(r) / 343; x.sortie = P.niveau * .1f * q.force / std::max(1.f, std::sqrt(r)) * (1 - .8f * q.etouffe); o[size_t(libre)].vider();
    P.preparer(x, air);
}
void Scene::Dedans::lire() {
    if (vider) return;                                                                // ce qui suit attend que tout soit éteint
    while (const Ordre* q = file.lire()) {
        switch (q->quoi) {
        case Ordre::Situer: etat = q->etat; muet = 0; renvoi->piece(etat.piece); break;
        case Ordre::Naitre: naitre(*q, false); break;
        case Ordre::Tenir: for (auto& x : v) if (x.la && !x.lache && x.cle == q->cle && x.recette == q->recette) { x.voulue = q->force; situer(x, q->p, q->etouffe, false); } break;
        case Ordre::Lacher: for (auto& x : v) if (x.la && x.cle == q->cle && x.recette == q->recette) x.lache = true; break;
        case Ordre::Taire: vider = true; break;
        }
        file.lu(); if (vider) break;
    }
}
void Scene::Dedans::coeur() {
    air.peur += (etat.peur - air.peur) * rampe(etat.peur > air.peur ? 1.5f : 6.f); air.bpm = 58 + 64 * std::pow(air.peur, 1.25f);
    air.un = air.deux = -1; const float pas = BLOC * DT; air.depuis += pas;
    if (!air.second && air.depuis >= .33f * std::sqrt(air.battre)) { air.second = true; air.deux = air.h.g & 31; }
    if (air.depuis >= air.battre) { air.depuis -= air.battre; air.second = false; air.un = air.h.g & 31; air.battre = 60 / air.bpm * (1 + .022f * air.h.b() + .03f * (1 - air.peur) * std::sin(PI2 * .22f * float(std::fmod(air.t, 1000.)))); }   // il ralentit quand on souffle
}
void Scene::Dedans::voix(int i, float* envoi) {
    Voix& x = v[size_t(i)]; const Programme& P = PROGRAMMES[x.recette];
    if (x.attente > 0) { x.attente -= BLOC * DT; return; }
    float m[BLOC] = {}; const float f0 = x.force;
    if (P.dure && x.cle > 0) x.force += (x.voulue - x.force) * rampe(.05f);
    if (P.vie > 0 && x.cle == 0 && x.t > P.vie) x.lache = true;
    if (P.rendre) P.rendre(x, air, m); else commun(x, m);
    x.t += BLOC * DT; if (x.lache) x.tl += BLOC * DT;
    const float f1 = P.dure && P.rendre ? x.force : 1; float fort = 0; { const float a = P.niveau * (P.dure && P.rendre ? f0 : 1), b = P.niveau * f1, s = (b - a) / BLOC; for (int k = 0; k < BLOC; ++k) { m[k] *= a + s * float(k + 1); fort = std::max(fort, std::fabs(m[k])); } }
    if (!(fort < 50)) { x.la = false; return; }                                       // un calcul qui déraille se tait, il n'atteint jamais l'oreille
    if (P.famille == Joueur) for (int k = 0; k < BLOC; ++k) air.memoire[(air.ecrit + uint32_t(k)) & (MEMOIRE - 1)] += m[k];
    // S'éteindre : lâchée, à court de choses à dire, ou chassée par plus fort qu'elle.
    if (x.mourir) x.porte *= .35f; else if (x.lache) x.porte *= std::exp(-BLOC * DT / P.fin); else if (x.finie) x.porte *= std::exp(-BLOC * DT / .12f);
    bool occupe = false; for (auto& c : x.c) occupe |= c.la; for (auto& g : x.g) occupe |= g.la; for (auto& f : x.fo) occupe |= f.la; for (auto& f : x.fr) occupe |= f.la;
    x.muets = fort < 3e-6f && !(P.rendre == nullptr && occupe) ? x.muets + 1 : 0; const bool tient = x.cle > 0 && P.dure && !x.lache;
    if (x.porte < .0008f || (!tient && x.muets > (P.rendre ? 1500 : 40))) { x.la = false; return; }
    if (x.fantome) return;
    // Sa place.
    float q[3], r = 0; for (int k = 0; k < 3; ++k) { q[k] = x.p[k] - etat.p[k]; r += q[k] * q[k]; } r = std::sqrt(r);
    const float cc = std::cos(etat.cap), sc = std::sin(etat.cap), cs = std::cos(etat.site), ss = std::sin(etat.site); const float av = q[0] * cc + q[1] * sc;
    float w[3] = {q[0] * sc - q[1] * cc, av * cs + q[2] * ss, -av * ss + q[2] * cs}; const float n = std::max(r, 1e-4f); for (float& y : w) y /= n;
    // Tout contre soi, une position ne dit plus rien : la bouche est devant et dessous, les pieds dessous, le combiné à droite, le coeur dedans.
    static constexpr float BOUCHE[3] = {0, .72f, -.69f}, PIEDS[3] = {0, .10f, -.99f}, COMBINE[3] = {.97f, .05f, -.24f}; const bool interne = P.famille == Intime && P.envoi == 0;
    if (P.famille == Joueur || P.famille == Intime) { const float* c = P.envoi > 0 && P.famille == Intime ? COMBINE : x.recette == 0 || interne ? PIEDS : BOUCHE; const float pres = interne ? 1 : 1 - doux(.12f, .42f, r); for (int k = 0; k < 3; ++k) w[k] += (c[k] - w[k]) * pres; r += (1 - r) * pres; }
    const float hors = std::hypot(etat.piece.x, etat.piece.y);                          // plus loin que cela, la source n'est plus dans la pièce
    const float direct = std::pow(std::max(r, .22f), -.92f), piece = std::min(1.f, hors / std::max(r, .1f)), et = x.etouffe * (x.recette == 2 ? .4f : 1);   // Renvoi veut chaque source à un mètre ; un pas au-dessus a déjà traversé son plafond
    float g = std::pow(10.f, -1.05f * et) * (P.famille == Fond ? std::pow(10.f, -1.2f * air.silence) : P.famille == Monde ? 1 - .35f * air.silence : 1); if (P.famille == Joueur) g *= 1 - .75f * air.vacarme;   // un vacarme fatigue l'oreille : on s'entend moins soi-même
    const float but = g * direct, c = 20000 * std::pow(.0135f, std::pow(et, .75f)) / (1 + .02f * r), a = rampe(.012f), l1 = pole(x.coupe);
    if (x.gain < 0) { x.gain = but; x.coupe = c; for (int k = 0; k < 3; ++k) x.d[k] = w[k]; } else { x.gain += (but - x.gain) * a; x.coupe += (c - x.coupe) * a; for (int k = 0; k < 3; ++k) x.d[k] += (w[k] - x.d[k]) * a; }
    const float l2 = pole(x.coupe); float haut = 0; for (int k = 0; k < BLOC; ++k) { const float l = entre(l1, l2, float(k) / BLOC); x.l1 += l * (m[k] - x.l1) + 1e-20f; x.l2 += l * (x.l1 - x.l2); m[k] = x.coupe > 17000 ? m[k] : x.l2; haut = std::max(haut, std::fabs(m[k])); }
    const float place = x.gain * x.porte; o[size_t(i)].rendre(m, BLOC, x.d[0], x.d[1], x.d[2], place, G, D);
    if (P.envoi > 0) { const float e = P.envoi * x.porte * piece * x.gain / direct, s = (e - x.a[23]) / BLOC; float y = x.a[23]; for (int k = 0; k < BLOC; ++k) { y += s; envoi[k] += y * m[k]; } x.a[23] = e; }
    x.sortie = std::max(haut * place, x.sortie * .9965f); if (P.famille == Couvre) air.vacarmeIci += haut * haut * place * place;
}
void Scene::Dedans::bloc() {
    lire(); std::memset(G, 0, sizeof G); std::memset(D, 0, sizeof D);
    muet = std::min(muet + 1, 1 << 20); const bool ferme = etat.pause || vider || muet > 375;     // sans nouvelle du jeu depuis une demi-seconde, on se tait
    if (ferme && porte <= 0) {
        if (vider) { for (auto& x : v) x.la = false; std::memset(air.memoire, 0, sizeof air.memoire); air.dernierPas = -1e9; air.silence = air.vacarme = 0; if (!vieux.load()) if (Renvoi* n = neuf.exchange(nullptr)) { vieux.store(renvoi.release()); renvoi.reset(n); } vider = false; }
        return;                                                                      // en pause le temps du son s'arrête : tout reprend là où il en était
    }
    for (int k = 0; k < BLOC; ++k) air.memoire[(air.ecrit + uint32_t(k)) & (MEMOIRE - 1)] = 0;
    air.t += BLOC * DT; coeur(); air.silenceVoulu = 0; air.vacarmeIci = 0;
    int n = 0, faible = -1; float bas = 1e9f; for (int i = 0; i < VOIX; ++i) { auto& x = v[size_t(i)]; if (!x.la || x.mourir || x.fantome) continue; ++n; const Famille f = PROGRAMMES[x.recette].famille; const float s = x.sortie * (f == Rodeur ? 8 : f == Intime ? 4 : 1) * (x.cle ? 2 : 1); if (s < bas) { bas = s; faible = i; } }
    if (n > PLEINES) v[size_t(faible)].mourir = true;
    float envoi[BLOC] = {}; for (int i = 0; i < VOIX; ++i) if (v[size_t(i)].la) voix(i, envoi);
    air.silence += (air.silenceVoulu - air.silence) * rampe(air.silenceVoulu > air.silence ? .45f : 1.7f);
    const float bruit = std::min(1.f, std::sqrt(air.vacarmeIci) / .12f); air.vacarme += (bruit - air.vacarme) * rampe(bruit > air.vacarme ? .02f : .5f);
    if (air.pasDeTrop) { air.pasDeTrop = false; Ordre q; q.recette = 0; q.matiere = air.solDuPas; q.force = air.forceDuPas; q.graine = 4242; naitre(q, true); }
    renvoi->rendre(envoi, BLOC, G, D); air.ecrit += BLOC;
    const float but = ferme ? 0 : 1; for (int k = 0; k < BLOC; ++k) { porte += std::clamp(but - porte, -1 / 240.f, 1 / 240.f); const float p = porte * porte * (3 - 2 * porte); G[k] *= p; D[k] *= p; }
}
void Scene::rendre(float* g, float* d, int n) {
    auto& s = *d_; const float volume = s.vol.load(std::memory_order_relaxed), but = volume * volume; if (s.gainVol < 0) s.gainVol = but;
    for (int i = 0; i < n; ++i) {
        if (!s.reste) { s.bloc(); s.reste = BLOC; }
        const int k = BLOC - s.reste--; float a = s.G[k], b = s.D[k]; s.garde.passer(a, b); s.gainVol += (but - s.gainVol) * .0008f; g[i] = a * s.gainVol; d[i] = b * s.gainVol;
    }
}
}  // namespace sm
