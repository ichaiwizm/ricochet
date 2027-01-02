#include "Herbe.hpp"
#include "Chacune.hpp"
#include "Quatre.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <numeric>
#include <thread>
#include <utility>
#ifdef __APPLE__
#include <pthread.h>
#endif

namespace sm {
// Une dalle ne lit jamais ses voisines : `chacune` les fait avancer sur plusieurs cœurs.
static float lisse(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
static float norme(float a, float b) { return std::sqrt(a * a + b * b); }
static int64_t cle(int x, int z) { return (int64_t(x) << 32) ^ uint32_t(z); }
static int bas(int i, int n) { return i >= 0 ? i / n : -((-i + n - 1) / n); }
static constexpr float PLI_VU = .05f;  // sous ce pli, l'onde est à plus de dix mètres et déplace le bout d'un brin de moins d'un millimètre et demi : rien à voir
static constexpr float DROIT = .01f, PLAT = .985f, SON = 340, AIR = 1.2f;
static constexpr float PRES = 3;  // m ; une onde qui va plus loin ne calcule que l'herbe regardée ou touchée

// L'autre cœur. Les tâches se font toujours dans l'ordre où elles sont venues, par lui ou par celui qui les attend.
struct Herbe::Aide {
    std::mutex verrou; std::condition_variable reveil, fini;
    std::vector<Tache> file; std::atomic<bool> reste = false;  // reste : une tâche attend ou se fait
    bool appel = false, travaille = false, fin = false;
    std::thread fil;
    explicit Aide(Herbe& h) : fil([this, &h] {
#ifdef __APPLE__
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
        std::vector<Tache> miennes; std::unique_lock l(verrou);
        for (;;) {
            reveil.wait(l, [&] { return fin || (appel && !file.empty()); });
            if (fin) return;
            appel = false; travaille = true; miennes.swap(file); l.unlock();
            for (auto& t : miennes) h.faire(t);
            miennes.clear(); l.lock(); travaille = false; reste = !file.empty(); fini.notify_all();
        }
    }) {}
    ~Aide() { { std::lock_guard l(verrou); fin = true; } reveil.notify_one(); fil.join(); }
};
Herbe::Herbe() = default;
Herbe::~Herbe() { aide_.reset(); }
void Herbe::faire(const Tache& t) { if (t.dt < 0) garderTout(t.t); else balancerTout(t.t, t.dt); }
void Herbe::attendre() const {
    if (!aide_ || !aide_->reste.load(std::memory_order_acquire)) return;
    auto& a = *aide_; std::unique_lock l(a.verrou);
    a.fini.wait(l, [&] { return !a.travaille; });
    for (auto& t : a.file) const_cast<Herbe*>(this)->faire(t);  // pas encore commencées : plus vite faites ici qu'attendues
    a.file.clear(); a.reste = false;
}
void Herbe::avancer(double t, double dt, bool aide) {
    if (!pousse()) return;
    attendre();
    if (!aide || suivies_.size() < SEUL) { balancerTout(t, dt); return; }
    if (!aide_) aide_ = std::make_unique<Aide>(*this);
    std::lock_guard l(aide_->verrou); aide_->file.push_back({t, dt}); aide_->reste = true;  // réveillé par `enregistrer`, juste après : un seul réveil pour les deux
}
void Herbe::enregistrer(double t) {
    if (aide_ && aide_->reste.load(std::memory_order_acquire)) {
        std::unique_lock l(aide_->verrou);
        if (aide_->travaille || !aide_->file.empty()) { aide_->file.push_back({t, -1}); aide_->reste = aide_->appel = true; l.unlock(); aide_->reveil.notify_one(); return; }
    }
    garderTout(t);
}
void Herbe::vider() { attendre(); dalles_.clear(); toutes_.clear(); menage_ = 0; appuis_.clear(); ailleurs_.clear(); regardee_ = false; tour_ = 0; ondes_.clear(); actives_ = attente_ = 0; films_ = 0; seuil_ = FILMS; suivies_.clear(); lentes_ = {}; pas_.clear(); heure_ = oublie_ = repos_ = 0; }
// Poutre encastrée au pied.
float Herbe::frequence() const { return .56f * std::sqrt(RIGIDITE * EPAISSEUR * EPAISSEUR / (12 * MASSE_VOL)) / (h_ * h_); }
float Herbe::pliVent(float u) const {
    float x = .5f * AIR * 1.2f * u * u * 1.5f * h_ * h_ * h_ / (RIGIDITE * EPAISSEUR * EPAISSEUR * EPAISSEUR);
    return x / std::sqrt(1 + x * x);  // en se couchant, un brin se dérobe au vent
}
Herbe::Dalle& Herbe::naitre(int x, int z) const {
    auto& d = dalles_[cle(x, z)]; d = std::make_unique<Dalle>(); d->x = x; d->z = z; toutes_.push_back(d.get());
    return *d;
}
Herbe::Dalle& Herbe::dalle(int x, int z) {
    if (auto it = dalles_.find(cle(x, z)); it != dalles_.end()) return *it->second;
    auto& d = naitre(x, z); if (soufflee(d)) inscrire(d, rejouer(d));
    return d;
}
int Herbe::en(int i, int j, Dalle*& q) {
    int x = bas(i, COTE), z = bas(j, COTE);
    auto& d = dalle(x, z);
    eveiller(d); q = &d;
    return (j - z * COTE) * COTE + i - x * COTE;
}
void Herbe::rendre(Dalle& d) const {
    for (int i = 0; i < COTE * COTE; ++i) if (d.c->plafond[i] < 1) return;  // un objet s'y appuie
    d.c.reset();
}
void Herbe::reprendre(Dalle& d) const {
    if (d.c) return;
    d.c = std::make_unique<Cases>();
    if (d.vues.empty()) return;
    auto& v = d.vues.back();
    auto& c = *d.c;
    for (int i = 0; i < COTE * COTE; ++i) { for (int a = 0; a < 2; ++a) { c.b[a][i] = c.garde[a][i] = v.f->de(i, a); if (d.lente) c.souple[a][i] = v.souple->de(i, a); } if (v.f->roussi) c.roussi[i] = v.f->roussi[i] / 255.f; if (c.b[0][i] != 0 || c.b[1][i] != 0 || c.souple[0][i] != 0 || c.souple[1][i] != 0) c.toucher(i); }
}
void Herbe::laisser(Dalle& d, double heure) const {
    float m = 0; d.lente = true; d.depuis = heure; d.ecrit = -1;
    auto& c = *d.c;
    for (int i = 0; i < COTE * COTE; ++i) { c.v[0][i] = c.v[1][i] = 0; float l = norme(c.souple[0][i], c.souple[1][i]); if (l < DROIT) c.souple[0][i] = c.souple[1][i] = 0; else m = std::max(m, l); }
    d.duree = m > 0 ? RETOUR * std::log(m / DROIT) : 0;
}
void Herbe::relever(Dalle& d, double heure) const {
    const double retard = heure - d.depuis; const float oubli = std::exp(-float(retard) / RETOUR); d.lente = false; d.ecrit = -1;
    auto& c = *d.c; const bool fini = retard >= d.duree;
    for (int a = 0; a < 2; ++a) for (int i = 0; i < COTE * COTE; ++i) { c.souple[a][i] = fini ? 0 : c.souple[a][i] * oubli; c.b[a][i] = c.garde[a][i] + c.souple[a][i]; }
}
void Herbe::liberer(const std::function<bool(uint32_t)>& pose) {
    attendre();
    const bool neuve = std::exchange(regardee_, false);
    for (auto i = appuis_.begin(); i != appuis_.end();) {
        if (pose(i->first) && !(neuve && ailleurs_.count(i->first))) { ++i; continue; }
        ailleurs_.erase(i->first);
        for (auto& [_, l] : i->second.bandes) for (auto& x : l) lacher(x);
        i = appuis_.erase(i);
    }
    retenir();
}
void Herbe::lacher(Appui& x) {
    if (!x.d->lachee) { eveiller(*x.d); x.d->lachee = true; lachees_.push_back(x.d); }
    x.d->c->plafond[x.n] = 1; x.d->c->relever(x.n); x.plafond = 1;
}
void Herbe::retenir() {
    // why: deux objets couchent la même case ; que l'un parte, l'autre la tient encore. Sans quoi l'herbe se relevait sous lui, et sa dalle rendue lui laissait des cases qui n'existaient plus
    if (lachees_.empty()) return;
    std::set<int> rangees; for (auto* d : lachees_) rangees.insert(d->z);
    for (auto& [_, o] : appuis_) for (auto& [b, l] : o.bandes) if (!o.feuillage || rangees.count(bas(8 * b, COTE))) for (auto& x : l) if (x.d->lachee) { float& p = x.d->c->plafond[x.n]; p = std::min(p, x.plafond); }
    for (auto* d : lachees_) d->lachee = false;
    lachees_.clear();
}
// Le rang de cette case dans cette dalle, -1 si elle n'y est pas.
int Herbe::rang(const Dalle& d, int i, int j) { const unsigned x = unsigned(i - d.x * COTE), z = unsigned(j - d.z * COTE); return x < COTE && z < COTE ? int(z * COTE + x) : -1; }
// Les cases que cet objet couche : f(i, j, hauteur qu'il leur laisse, part couverte).
template <class F> void Herbe::couvrir(const Dessous& s, const F& f) const {
    const float H = std::min(h_, s.sommet), lx = s.n * s.dx, lz = s.m * s.dz;
    int i0 = int(std::ceil(s.x0 / CASE - .5f)), i1 = int(std::floor((s.x0 + lx) / CASE - .5f)), j0 = int(std::ceil(s.z0 / CASE - .5f)), j1 = int(std::floor((s.z0 + lz) / CASE - .5f));
    if (i1 < i0 || j1 < j0) {
        float mini = H; for (int i = 0; i < s.n * s.m; ++i) mini = std::min(mini, s.y[i]);
        if (mini < H) f(int(std::floor(s.centre[0] / CASE)), int(std::floor(s.centre[2] / CASE)), std::max(mini, 0.f), std::min(1.f, lx * lz / (CASE * CASE)));
        return;
    }
    float y[Dessous::MAX * Dessous::MAX]; for (int i = 0; i < s.n * s.m; ++i) y[i] = std::clamp(s.y[i], 0.f, H);
    auto entre = [](int i, float debut, float pas, int n) { float u = ((i + .5f) * CASE - debut) / pas - .5f; int a = std::clamp(int(std::floor(u)), 0, n - 2); return std::pair{a, std::clamp(u - a, 0.f, 1.f)}; };
    std::vector<std::pair<int, float>> colonnes; for (int i = i0; i <= i1; ++i) colonnes.push_back(entre(i, s.x0, s.dx, s.n));
    int fins[Dessous::MAX] = {}; for (int i = i0; i <= i1; ++i) fins[colonnes[i - i0].first] = i + 1;
    for (int j = j0; j <= j1; ++j) {
        if (s.passe(j)) continue;
        auto [b, w] = entre(j, s.z0, s.dz, s.m); const float *A = y + b * s.n, *B = A + s.n;
        for (int i = i0; i <= i1;) {
            const int a = colonnes[i - i0].first, fin = fins[a];
            // why: la boîte d'un houppier couché fait un million de cases, il n'en touche pas une sur dix ; entre quatre colonnes où rien ne descend dans l'herbe, il n'y a rien à calculer.
            if (A[a] >= H && A[a + 1] >= H && B[a] >= H && B[a + 1] >= H) { i = fin; continue; }
            for (; i < fin; ++i) {
                const float u = colonnes[i - i0].second, q = (A[a] * (1 - u) + A[a + 1] * u) * (1 - w) + (B[a] * (1 - u) + B[a + 1] * u) * w;
                if (q < H) f(i, j, q, 1);
            }
        }
    }
}
Poussee Herbe::presser(uint32_t k, const Dessous& s, double dt) { Poussee r = sentir(s, dt); if (s.coucher) { const Plis p = plier(k, s, dt); coucher({{k, &p}}); } return r; }
// Ce que l'herbe oppose à cet objet. Ne lit aucune case : plusieurs objets se calculent à la fois.
Poussee Herbe::sentir(const Dessous& s, double dt) const {
    Poussee r;
    if (s.sommet <= 0) return r;  // un éclat enfoncé tout entier dans le sol n'a plus d'herbe devant lui
    const float H = std::min(h_, s.sommet);
    auto y = [&](int i, int j) { return i < 0 || j < 0 || i >= s.n || j >= s.m ? H : std::clamp(s.y[j * s.n + i], 0.f, H); };
    double F[3] = {}, P[3] = {}, T[3] = {}, poids = 0;
    auto subir = [&](float x, float yy, float z, int axe, float aire, float sens) {  // une facette qui avance dans l'herbe
        float q[3] = {x - s.centre[0], yy - s.centre[1], z - s.centre[2]}; int a = (axe + 1) % 3, b = (axe + 2) % 3;
        float u = (s.vitesse[axe] + s.tour[a] * q[b] - s.tour[b] * q[a]) * sens;
        if (u <= 0) return;
        float f = TENUE * aire * u / (u + .002f);
        F[axe] -= f * sens; P[0] += f * x; P[1] += f * yy; P[2] += f * z; poids += f;
        T[a] -= f * sens * q[b]; T[b] += f * sens * q[a];
    };
    bool touche = false;
    for (int j = 0; j <= s.m; ++j) for (int i = 0; i <= s.n; ++i) {
        float c = y(i, j), x = s.x0 + i * s.dx, z = s.z0 + j * s.dz;
        if (c < H) { touche = true; subir(x + .5f * s.dx, c, z + .5f * s.dz, 1, s.dx * s.dz, -1); }
        if (j < s.m) { float a = y(i - 1, j); if (a != c) subir(x, .5f * (a + c), z + .5f * s.dz, 0, std::fabs(c - a) * s.dz, c > a ? 1.f : -1.f); }
        if (i < s.n) { float a = y(i, j - 1); if (a != c) subir(x + .5f * s.dx, .5f * (a + c), z, 2, std::fabs(c - a) * s.dx, c > a ? 1.f : -1.f); }
    }
    if (!touche) return r;
    if (poids > 0) {
        for (int a = 0; a < 3; ++a) r.point[a] = float(P[a] / poids);
        auto allure = [&](int a) { int b = (a + 1) % 3, c = (a + 2) % 3; return s.vitesse[a] + s.tour[b] * (r.point[c] - s.centre[c]) - s.tour[c] * (r.point[b] - s.centre[b]); };
        // why: ce que l'herbe porte frotte sur elle comme sur le sol ; sans quoi une planche posée dessus glissait quinze secondes
        const float porte = FROTTE * std::clamp(float(F[1]), 0.f, s.masse * std::fabs(allure(1)) / float(std::max(dt, 1e-6))), tx = allure(0), tz = allure(2), glisse = norme(tx, tz) + 1e-4f;
        for (int a = 0; a < 3; ++a) {  // dans chaque direction, au plus ce qui arrête l'objet : freiner d'un côté n'en lance pas un autre
            float u = allure(a), l = s.masse * std::fabs(u) / float(std::max(dt, 1e-6));
            r.force[a] = std::clamp(float(F[a]) - (a == 1 ? 0 : porte * u / glisse), -l, l);
        }
        // why: sur les bords d'une plaque qui tourne à plat, les forces s'annulent et il ne reste que leur couple ; sans lui un éclat tournait des secondes dans l'herbe
        for (int a = 0; a < 3; ++a) { int b = (a + 1) % 3, c = (a + 2) % 3; r.couple[a] = float(T[a] - (r.point[b] - s.centre[b]) * F[c] + (r.point[c] - s.centre[c]) * F[b]); }
        r.couple[1] -= porte * (s.n * s.dx + s.m * s.dz) / 6 * s.tour[1] / (std::fabs(s.tour[1]) + .01f);  // et ce qui pivote à plat y frotte aussi
    }
    return r;
}
// Les cases qu'il couche et vers où, sans en toucher une seule : elles aussi se calculent à la fois pour plusieurs objets.
Herbe::Plis Herbe::plier(uint32_t k, const Dessous& s, double dt) const {
    Plis r; const float H = std::min(h_, s.sommet);
    static const Couche aucune; const auto deja = appuis_.find(k); const Couche& o = deja == appuis_.end() ? aucune : deja->second; auto it = o.bandes.begin(); const auto fin = o.bandes.end(); uint32_t x = 0;
    r.feuillage = s.feuillage;
    auto quitter = [&] { r.quittees.push_back({it->first, x++}); };
    auto finir = [&](bool toutes) { if (toutes || !s.feuillage || !s.passe(8 * it->first)) while (x < it->second.size()) quitter(); ++it; x = 0; };
    if (H <= 0 || std::none_of(s.y, s.y + s.n * s.m, [&](float y) { return y < H; })) { while (it != fin) finir(true); return r; }
    // Les brins sous l'objet se couchent dans le sens où il passe, et vers l'extérieur quand il descend droit.
    float lx = s.n * s.dx, lz = s.m * s.dz;
    r.touche = true; r.pression = s.masse * (9.81f + float(std::fabs(s.vitesse[1] + s.chute * dt) / std::max(dt, .01))) / std::max(lx * lz * .5f, 1e-5f);
    const float v = norme(s.vitesse[0], s.vitesse[2]), p = v / (v + .15f), px = p * s.vitesse[0] / std::max(v, 1e-4f), pz = p * s.vitesse[2] / std::max(v, 1e-4f);
    if (o.bandes.empty()) r.cases.reserve(size_t(lx / CASE + 1) * size_t(lz / CASE + 1) / s.bandes);
    // why: un houppier couché couvre cent mille brins ; il tremblait d'un rien, et toute l'herbe sous lui se relevait et se recouchait quinze fois par seconde. Une case dont le pli ne change pas de ce qui se voit reste comme elle est ; le poids y tient les brins, ils ne tournent pas quand il tremble.
    couvrir(s, [&](int ci, int cj, float hauteur, float part) {
        const float q = 1 - part + part * hauteur / h_;
        const int b = s.feuillage ? cj >> 3 : 0; while (it != fin && it->first < b) finir(false);
        static const std::vector<Appui> aucun; const auto& l = it != fin && it->first == b ? it->second : aucun;
        while (x < l.size() && (l[x].j < cj || (l[x].j == cj && l[x].i < ci))) quitter();
        if (x < l.size() && l[x].j == cj && l[x].i == ci) {
            if (q == l[x].plafond || (q < 1 && std::fabs(std::sqrt(1 - q * q) - std::sqrt(1 - l[x].plafond * l[x].plafond)) < PLI_VU)) { ++x; return; }
            quitter();
        }
        const float ex = (ci + .5f) * CASE - s.centre[0], ez = (cj + .5f) * CASE - s.centre[2], e = std::max(norme(ex, ez), .004f);
        r.cases.push_back({ci, cj, q, px + (1 - p) * ex / e, pz + (1 - p) * ez / e});
    });
    while (it != fin) finir(false);
    return r;
}
void Herbe::coucher(const std::vector<std::pair<uint32_t, const Plis*>>& objets) {
    attendre();
    for (auto& [k, p] : objets) if (!p->quittees.empty()) { auto& o = appuis_.at(k); int b = p->quittees[0].first; auto* l = &o.bandes.at(b); for (auto [c, x] : p->quittees) { if (c != b) l = &o.bandes.at(b = c); lacher((*l)[x]); } }
    retenir();
    std::vector<Appui> neufs;
    for (auto& [k, p] : objets) {
        const Plis& plis = *p; ailleurs_.erase(k);
        if (!plis.touche) { appuis_.erase(k); continue; }
        auto& o = appuis_[k]; o.feuillage = plis.feuillage;
        if (plis.cases.empty() && plis.quittees.empty()) continue;
        for (size_t i = 0; i < plis.quittees.size(); ++i) if (const int b = plis.quittees[i].first; !i || b != plis.quittees[i - 1].first) if (auto l = o.bandes.find(b); l != o.bandes.end()) { std::erase_if(l->second, [](const Appui& x) { return x.plafond >= 1; }); if (l->second.empty() && plis.feuillage) o.bandes.erase(l); }
        neufs.clear(); neufs.reserve(plis.feuillage ? 0 : plis.cases.size()); int bande = 0;
        auto ranger = [&] {
            if (neufs.empty()) return;
            auto& l = o.bandes[bande]; const size_t m = l.size(); l.insert(l.end(), neufs.begin(), neufs.end()); neufs.clear();
            if (m) std::inplace_merge(l.begin(), l.begin() + m, l.end(), [](const Appui& a, const Appui& b) { return a.j != b.j ? a.j < b.j : a.i < b.i; });
        };
        Dalle* d = nullptr; Dalle vide; bool loin = false;  // vide : la dernière dalle laissée de côté
        for (auto& [ci, cj, q, dx, dz] : plis.cases) {
            if (plis.feuillage && (cj >> 3) != bande) { ranger(); bande = cj >> 3; }
            if (loin && rang(vide, ci, cj) >= 0) continue;
            int n = d ? rang(*d, ci, cj) : -1;
            // why: une foule d'éclats retombe sur de l'herbe soufflée que personne ne regarde ; la rejouer pour la coucher prenait les deux tiers du temps. L'objet la couche le jour où on la regarde (`liberer`).
            if (n < 0 && !ondes_.empty() && !dalles_.count(cle(bas(ci, COTE), bas(cj, COTE)))) { vide.x = bas(ci, COTE); vide.z = bas(cj, COTE); loin = soufflee(vide); if (loin) { ailleurs_.insert(k); continue; } }
            if (n < 0) n = en(ci, cj, d);
            auto& c = *d->c; c.toucher(n); c.dort |= plis.feuillage;
            if (q < c.plafond[n]) { c.plafond[n] = q; c.charge[n] = plis.pression; }
            c.dir[0][n] = dx; c.dir[1][n] = dz;
            if (q < 1) neufs.push_back({d, n, q, ci, cj});
        }
        ranger();
    }
}
// Le gaz chaud prend la place de l'air : à la distance r, tout recule de volume / (2 pi r2), la moitié de l'espace étant sous terre.
void Herbe::souffler(V3 p, float energie, double t) {
    if (!pousse()) return;
    attendre();
    Onde o{p, energie * .4f / 1.013e5f, t}; o.fin = std::sqrt(o.volume / (2 * float(M_PI) * h_ * PLI_VU)); ondes_.push_back(o);
    if (o.fin <= PRES) {  // peu de dalles : toutes tout de suite
        const float L = COTE * CASE; const int n = int(o.fin / L) + 2, x = int(std::floor(p[0] / L)), z = int(std::floor(p[2] / L));
        for (int b = -n; b <= n; ++b) for (int a = -n; a <= n; ++a) { Dalle d; d.x = x + a; d.z = z + b; if (portee(o, d).first <= o.fin) dalle(d.x, d.z); }
        repos_ = std::max(repos_, t + o.fin / SON); return;
    }
    // Quand tout ce qu'elle a couché est redressé, vu ou non : l'heure du repos ne dépend pas de l'endroit qu'on regarde.
    const float y = .5f * h_ - p[1]; const bool cede = o.volume / (2 * float(M_PI) * std::max(y * y, 1e-6f) * h_) > .4f;
    repos_ = std::max(repos_, t + o.fin / SON + 12 / (AMORTI * 2 * M_PI * frequence()) + (cede ? RETOUR * std::log(PLAT / DROIT) : 0));
}
void Herbe::fremir(V3 a, V3 b, float vitesse, float calibre) {
    if (!pousse()) return;
    attendre();
    // Le sillage : l'élan perdu par la balle dans l'air, réparti sur 3 cm autour d'elle (largeur : estimation).
    const float R = .03f, portee = 2 * R;
    float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, L = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (L < 1e-6f || std::min(a[1], b[1]) > h_ + portee) return;
    // Seule la partie basse du trajet, et 40 m au plus.
    float s0 = 0, s1 = std::min(L, 40.f);
    if (std::fabs(d[1]) > 1e-6f) { float q = (h_ + portee - a[1]) / (d[1] / L); if (d[1] < 0) s0 = std::max(s0, q); else s1 = std::min(s1, q); }
    float u0 = .5f * vitesse * .3f * calibre * calibre * .25f / (R * R), pousse = .5f * 1.2f * AIR * u0 * u0 / (MASSE_VOL * EPAISSEUR) * std::min(.02f, R / std::max(u0, .1f)) / h_;
    float ux = d[0] / L, uy = d[1] / L, uz = d[2] / L, hz = norme(ux, uz);
    int n = int(portee / CASE) + 1;
    if (hz < .05f) { ux = 0; uz = 0; }
    std::vector<std::pair<int, int>> vues;
    float x0 = a[0] + d[0] / L * s0, x1 = a[0] + d[0] / L * s1, z0 = a[2] + d[2] / L * s0, z1 = a[2] + d[2] / L * s1;
    // Chaque case une seule fois : on balaie l'axe le plus long.
    bool enX = std::fabs(x1 - x0) > std::fabs(z1 - z0);
    float A0 = enX ? x0 : z0, A1 = enX ? x1 : z1, B0 = enX ? z0 : x0, B1 = enX ? z1 : x1; if (A0 > A1) { std::swap(A0, A1); std::swap(B0, B1); }
    int large = int(n * std::sqrt(2.f)) + 1;
    for (int i = int(std::floor(A0 / CASE)); i < int(std::floor(A1 / CASE)) + (A1 - A0 < CASE ? 1 : 0); ++i) {
        float f = A1 - A0 > 1e-6f ? std::clamp(((i + .5f) * CASE - A0) / (A1 - A0), 0.f, 1.f) : .5f; int j0 = int(std::floor((B0 + (B1 - B0) * f) / CASE));
        for (int j = j0 - large; j <= j0 + large; ++j) {
            float x = ((enX ? i : j) + .5f) * CASE, z = ((enX ? j : i) + .5f) * CASE;
            float w[3] = {x - a[0], .7f * h_ - a[1], z - a[2]}, s = std::clamp((w[0] * d[0] + w[1] * d[1] + w[2] * d[2]) / L, 0.f, L);
            float ex = w[0] - d[0] / L * s, ey = w[1] - uy * s, ez = w[2] - d[2] / L * s, e2 = ex * ex + ey * ey + ez * ez;
            if (e2 > portee * portee) continue;
            float k = pousse * std::exp(-e2 / (R * R)), e = std::max(norme(ex, ez), 1e-3f);
            Dalle* q; const int n = en(enX ? i : j, enX ? j : i, q); auto& c = *q->c; c.toucher(n);
            c.v[0][n] += k * (ux + .3f * ex / e); c.v[1][n] += k * (uz + .3f * ez / e);
        }
    }
}
void Herbe::roussir(V3 p, float rayon, float part) {
    if (!pousse()) return;
    attendre();
    int n = int(rayon / CASE) + 1, i = int(std::floor(p[0] / CASE)), j = int(std::floor(p[2] / CASE));
    for (int b = -n; b <= n; ++b) for (int a = -n; a <= n; ++a) { float e = norme(float(a), float(b)) * CASE / rayon; if (e < 1) { Dalle* d; const int n = en(i + a, j + b, d); float& c = d->c->roussi[n]; c = std::max(c, part * lisse(1, .6f, e)); } }
}
// Ce que l'onde fait à une dalle pendant un pas : seules les cases de la couronne qu'elle vient de traverser.
bool Herbe::onder(const Onde& o, double t, double dt, Dalle& d, double heure) const {
    const float r0 = float(std::max(0., t - o.t) * SON), r1 = float((t + dt - o.t) * SON), y = .5f * h_ - o.p[1];
    if (r1 <= 0 || r0 > o.fin) return false;
    auto [pres, loin] = portee(o, d); if (pres > r1 + CASE || loin < r0 - CASE) return false;
    bool prise = false;
    for (int j = 0; j < COTE; ++j) for (int i = 0; i < COTE; ++i) {
        float x = (d.x * COTE + i + .5f) * CASE - o.p[0], z = (d.z * COTE + j + .5f) * CASE - o.p[2], e = norme(x, z), r = std::sqrt(e * e + y * y);
        if (r < r0 || r >= r1 || r > o.fin) continue;
        if (!prise) { prise = true; reprendre(d); d.active = true; d.douce = false; if (d.lente) relever(d, heure); }
        float recul = o.volume / (2 * float(M_PI) * r * r) / h_; d.c->toucher(j * COTE + i);
        float &b0 = d.c->b[0][j * COTE + i], &b1 = d.c->b[1][j * COTE + i], &charge = d.c->charge[j * COTE + i]; e = std::max(e, 1e-3f);
        float q = std::min(PLAT, recul), m = norme(b0 + q * x / e, b1 + q * z / e), f = m > PLAT ? PLAT / m : 1;
        b0 = (b0 + q * x / e) * f; b1 = (b1 + q * z / e) * f; charge = std::max(charge, 1e4f * q);
    }
    return prise;
}
// Distance de l'onde à la case la plus proche et à la plus lointaine de la dalle.
std::pair<float, float> Herbe::portee(const Onde& o, const Dalle& d) const {
    const float L = COTE * CASE, x = d.x * L - o.p[0], z = d.z * L - o.p[2], y = .5f * h_ - o.p[1];
    auto a = [&](float v) { return std::max({v, -v - L, 0.f}); }; auto b = [&](float v) { return std::max(std::fabs(v), std::fabs(v + L)); };
    return {std::sqrt(a(x) * a(x) + a(z) * a(z) + y * y), std::sqrt(b(x) * b(x) + b(z) * b(z) + y * y)};
}
bool Herbe::soufflee(const Dalle& d) const {
    for (auto& o : ondes_) if (float p = portee(o, d).first; p <= o.fin && p < (heure_ - o.t) * SON) return true;
    return false;
}
// why: une grosse charge couche l'herbe à quarante mètres, cinquante mille dalles dont on ne verra que quelques-unes. Une dalle que rien d'autre n'a touchée ne dépend que des ondes : elle se calcule le jour où on la regarde ou la touche, par les mêmes pas aux mêmes heures.
size_t Herbe::rejouer(Dalle& d) const {
    size_t films = 0; std::vector<const Onde*> l; for (auto& o : ondes_) if (portee(o, d).first <= o.fin) l.push_back(&o);
    for (size_t i = 0; i < pas_.size();) {
        const Pas& p = pas_[i];
        if (d.lente && d.depuis + d.duree <= p.t) { eteindre(d); d.pas = -1; }
        if (d.lente || (!d.active && (d.pas < 0 || d.ecrit < 0))) {  // rien ne bouge : droit au pas où la prochaine onde arrive
            double t = 1e18; for (auto* o : l) { auto [a, b] = portee(*o, d); if (p.t - o->t <= (b + CASE) / SON) t = std::min(t, o->t + (a - CASE) / SON); }
            size_t k = std::partition_point(pas_.begin() + i, pas_.end(), [&](const Pas& q) { return q.t + q.dt <= t; }) - pas_.begin();
            if (k > i) { i = k; continue; }
        }
        const double heure = p.t + p.dt;
        for (auto* o : l) onder(*o, p.t, p.dt, d, p.t);
        if (d.active && !d.lente) balancer(d, p.dt, heure);
        if (doitGarder(d, heure, false)) films += garder(d, heure);
        ++i;
    }
    if (d.lente && d.depuis + d.duree <= heure_) { eteindre(d); d.pas = -1; }
    return films;
}
void Herbe::inscrire(Dalle& d, size_t films) const {
    films_ += films; actives_ += d.active;
    if (d.lente && d.pas == 0 && d.ecrit >= 0) lentes_.push({d.depuis + d.duree, &d, d.depuis});
    else if (d.active || (d.pas >= 0 && d.c)) { d.suivie = true; suivies_.push_back(&d); }
}
void Herbe::balancerTout(double t, double dt_) {
    const float dt = float(dt_); double jeune = -1;
    for (auto& o : ondes_) {
        jeune = std::max(jeune, o.t + o.fin / SON + 2);  // deux secondes après elle, plus rien ne balance
        if (o.passee) continue;
        for (auto& [k, d] : dalles_) { const bool vivait = d->active; if (onder(o, t, dt_, *d, heure_)) { actives_ += !vivait; if (!d->suivie) { d->suivie = true; suivies_.push_back(d.get()); } } }
        o.passee = float((t + dt_ - o.t) * SON) > o.fin;
    }
    if (t < jeune) pas_.push_back({t, dt_});
    heure_ = t + dt_;
    // why: derrière ce qui passe, l'herbe met plusieurs secondes à se redresser sans plus balancer, et une voiture laisse mille dalles derrière elle : leur suite se connaît d'avance
    while (!lentes_.empty() && lentes_.top().fin <= heure_) {
        auto [f, d, depuis] = lentes_.top(); lentes_.pop();
        if (d->lente && d->depuis == depuis && !d->suivie) { if (d->c) relever(*d, heure_); eteindre(*d); d->pas = -1; --actives_; }
    }
    std::vector<Dalle*> vivantes; vivantes.reserve(suivies_.size()); ++tour_;
    // why: autour et dessous d'un houppier, l'herbe lâchée met des secondes à se redresser sans plus balancer, à côté de brins tenus qui interdisent de la laisser (`laisser`). Un calcul sur six lui suffit, un sur deux quand elle balance encore, chaque dalle à son tour.
    for (auto* d : suivies_) if (d->active && !d->lente) { if (d->c->dort && (tour_ + unsigned(d->x + 3 * d->z)) % (d->douce ? 6 : 2)) d->retard += dt; else vivantes.push_back(d); }
    chacune(vivantes.size(), [&](size_t n) { auto& d = *vivantes[n]; balancer(d, dt + std::exchange(d.retard, 0.f), heure_); });
    for (auto* d : vivantes) actives_ -= !d->active;  // compté ici : les dalles avancent sur plusieurs cœurs
}
// Quatre cases à la fois ; `ou(quand, a, b)` : a là où c'est vrai, b ailleurs.
static Quatre tous(float x) { return Quatre{x, x, x, x}; }
static Quatre grand(Quatre a, Quatre b) { return ou(a < b, b, a); }
static Quatre petit(Quatre a, Quatre b) { return ou(b < a, b, a); }
static Quatre carre(Quatre a, Quatre b) { return a * a + b * b; }
static Quatre norme(Quatre a, Quatre b) { return racines(carre(a, b)); }
// why: la racine est la moitié du prix d'une dalle. Elle garde l'ordre : le plus grand se cherche sur les carrés, et un seuil sur la longueur en a un, exact, sur son carré : le plus petit dont la racine l'atteint.
static float seuil(float x) { float c = x * x; while (std::sqrt(c) >= x) c = std::nextafter(c, 0.f); while (std::sqrt(c) < x) c = std::nextafter(c, 1e9f); return c; }
static const float LENT2 = seuil(.02f), PRES2 = seuil(.01f), PLAT2 = seuil(std::nextafter(PLAT, 2.f)), PLIE2 = seuil(std::nextafter(.45f, 2.f));
static bool un(Vrai v) { return (v[0] | v[1] | v[2] | v[3]) != 0; }
static float haut(Quatre a) { return std::max(std::max(a[0], a[1]), std::max(a[2], a[3])); }

void Herbe::balancer(Dalle& d, float dt, double heure) const {
    const float w = 2 * float(M_PI) * frequence(), oubli = std::exp(-dt / RETOUR);
    // Petits pas si le brin est raide : son balancement reste juste.
    const int sous = std::max(1, int(std::ceil(w * dt / .35f))); const float q = dt / sous, frein = 1 / (1 + 2 * AMORTI * w * q);
    Quatre vite2{}, loin2{}, pli2{}, elan2{}; Vrai pris{}; Cases& C = *d.c;
    C.parPaquet([&](int i) {
        if (C.posee(i)) { pris |= Vrai{-1, -1, -1, -1}; return; }
        auto lire = [i](const float* p) { Quatre q; std::memcpy(&q, p + i, sizeof q); return q; };
        const Quatre plafond = lire(C.plafond), g0 = lire(C.garde[0]), g1 = lire(C.garde[1]), b0 = lire(C.b[0]), b1 = lire(C.b[1]), v0 = lire(C.v[0]), v1 = lire(C.v[1]), s0 = lire(C.souple[0]), s1 = lire(C.souple[1]);
        const Vrai bouge = (plafond < 1) | (v0 != 0) | (v1 != 0) | (b0 != g0) | (b1 != g1) | (s0 != 0) | (s1 != 0);
        if (!un(bouge)) return;
        Quatre b[2] = {b0, b1}, v[2] = {v0, v1}, s[2] = {s0, s1}, g[2] = {g0, g1}, charge = lire(C.charge);
        for (int n = 0; n < sous; ++n) for (int a = 0; a < 2; ++a) { v[a] = (v[a] - w * w * q * (b[a] - s[a] - g[a])) * frein; b[a] += v[a] * q; }
        Quatre m2 = carre(b[0], b[1]), m{};
        const Vrai trop = m2 >= PLAT2, couvert = plafond < 1; const bool dessous = un(couvert);
        if (dessous || un(trop)) m = racines(m2);
        if (un(trop)) { for (int a = 0; a < 2; ++a) { b[a] = ou(trop, b[a] * (PLAT / m), b[a]); v[a] = ou(trop, v[a] * .3f, v[a]); } m = ou(trop, tous(PLAT), m); }
        Vrai tenu{};
        if (dessous) {
            const Quatre faut = ou(couvert, petit(tous(PLAT), racines(1 - plafond * plafond)), Quatre{});
            tenu = (m < faut + 1e-4f) & (faut > 0); pris |= faut > 0;
            Quatre x = b[0] + lire(C.dir[0]) * grand(tous(.02f), faut - m), z = b[1] + lire(C.dir[1]) * grand(tous(.02f), faut - m), l = norme(x, z);
            const Vrai nul = l < 1e-5f; x = ou(nul, tous(1), x); z = ou(nul, Quatre{}, z); l = ou(nul, tous(1), l);
            b[0] = ou(tenu, x / l * faut, b[0]); b[1] = ou(tenu, z / l * faut, b[1]); v[0] = ou(tenu, Quatre{}, v[0]); v[1] = ou(tenu, Quatre{}, v[1]); m = ou(tenu, faut, m);
        }
        // Au-delà d'un certain pli, la fibre cède : une part s'efface vite, une part reste, d'autant plus grande que c'était lourd.
        if (const Vrai fort = dessous || un(trop) ? m > .45f : m2 >= PLIE2; un(fort)) {
            m = norme(b[0], b[1]);
            Quatre x = petit(grand((m - .45f) / (.95f - .45f), Quatre{}), tous(1)); const Quatre cede = x * x * (3 - 2 * x);
            const Vrai plie = fort & (cede * m > norme(s[0] + g[0], s[1] + g[1]));
            const Quatre part = .25f + .6f * petit(tous(1), charge / 2e4f);  // 20 kPa : un pied (estimation)
            const Vrai marque = plie & (norme(g[0], g[1]) < cede * m * part);  // les deux sens ensemble : un seul des deux laissait un pli plus couché que terre, qui tremblait sans fin
            for (int a = 0; a < 2; ++a) { g[a] = ou(marque, b[a] * cede * part, g[a]); s[a] = ou(plie, b[a] * cede * .95f - g[a], s[a]); }
        }
        if (const Vrai libre = bouge & ~tenu; un(libre)) {
            for (int a = 0; a < 2; ++a) s[a] = ou(tenu, s[a], s[a] * oubli);
            const Quatre allure2 = carre(v[0], v[1]), e2 = carre(b[0] - g[0], b[1] - g[1]);
            const Vrai calme = libre & (allure2 < LENT2) & (e2 < PRES2), vit = libre & ~calme;
            for (int a = 0; a < 2; ++a) { b[a] = ou(calme, g[a], b[a]); v[a] = ou(calme, Quatre{}, v[a]); s[a] = ou(calme, Quatre{}, s[a]); }
            vite2 = grand(vite2, ou(vit, allure2, Quatre{})); loin2 = grand(loin2, ou(vit, e2, Quatre{}));
            pli2 = grand(pli2, ou(vit, carre(b[0] - s[0] - g[0], b[1] - s[1] - g[1]), Quatre{})); elan2 = grand(elan2, ou(vit, carre(v[0] + s[0] / RETOUR, v[1] + s[1] / RETOUR), Quatre{}));
        }
        auto rendre = [i, bouge, lire](float* p, Quatre x) { const Quatre l = lire(p), n = ou(bouge, x, l); if (un(Vrai(n) != Vrai(l))) std::memcpy(p + i, &n, sizeof n); };  // sous un objet posé, presque rien ne change : ne pas réécrire évite de renvoyer cinquante kilo-octets par dalle en mémoire
        for (int a = 0; a < 2; ++a) { rendre(C.b[a], b[a]); rendre(C.v[a], v[a]); rendre(C.souple[a], s[a]); rendre(C.garde[a], g[a]); }
        rendre(C.charge, ou(plafond < 1, charge, Quatre{}));
        // Le poids la garde aussi plus couchée qu'il ne faut : ce qui est sous lui n'a pas la place de se redresser.
        if (C.dort && !un(~couvert)) { rendre(C.v[0], Quatre{}); rendre(C.v[1], Quatre{}); C.poser(i); }
    });
    d.vive = std::sqrt(haut(vite2)) > 3; d.douce = C.dort && haut(vite2) < .7f * .7f;
    if (haut(vite2) == 0 && haut(loin2) == 0) eteindre(d); else if (!un(pris) && std::max(std::sqrt(haut(pli2)), .05f * std::sqrt(haut(elan2))) < .01f) laisser(d, heure);
}
// La plus grande de ces valeurs, sans leur signe ; en entiers, l'ordre est le même et le calcul se fait par paquets.
static float sommet(const float* p, int n) { int32_t m = 0; for (int i = 0; i < n; ++i) m = std::max(m, std::bit_cast<int32_t>(p[i]) & 0x7fffffff); return std::bit_cast<float>(m); }
// L'entier le plus proche, comme lrintf, mais par paquets : ajouté à ce nombre, un petit réel y laisse son arrondi dans les derniers bits.
static int entier(float x) { return std::bit_cast<int32_t>(x + 12582912.f) - 0x4B400000; }
static Vrai entier(Quatre x) { return Vrai(x + 12582912.f) - 0x4B400000; }
static Vrai sans(Quatre x) { return Vrai(x) & 0x7fffffff; }  // sans son signe, comme dans `sommet`
static float sommet(Vrai m) { return std::bit_cast<float>(std::max(std::max(m[0], m[1]), std::max(m[2], m[3]))); }
void Herbe::Film::ecrire(const Cases& c, const float (&plis)[2][COTE * COTE], const float* brule) {
    auto lire = [&](int a, int i) { Quatre q; std::memcpy(&q, plis[a] + i, sizeof q); return q; };
    Vrai h{}; c.parPaquet([&](int i) { h = plusGrands(h, plusGrands(sans(lire(0, i)), sans(lire(1, i)))); });
    const float m = sommet(h); echelle = m / 127; const float k = m > 0 ? 127 / m : 0;
    c.parPaquet([&](int i) { entrelacer(pli + i * 2, entier(lire(0, i) * k), entier(lire(1, i) * k)); });
    if (brule && sommet(brule, COTE * COTE) > 0) { roussi = std::make_unique<uint8_t[]>(COTE * COTE); for (int i = 0; i < COTE * COTE; ++i) roussi[i] = uint8_t(entier(std::min(1.f, brule[i]) * 255)); }
}
void Herbe::Film::ligne(int j, int16_t* q) const {
    const float k = echelle * 32767; const int8_t* p = pli + j * COTE * 2;
    for (int i = 0; i < COTE; ++i) { q[i * 4] = int16_t(p[i * 2] * k); q[i * 4 + 1] = int16_t(p[i * 2 + 1] * k); q[i * 4 + 2] = roussi ? int16_t(roussi[j * COTE + i] * 128) : int16_t(0); q[i * 4 + 3] = 0; }
}
float Herbe::Film::ecart(const Cases& c, const Film& o) const {
    Vrai h{}; c.parPaquet([&](int i) {
        const int8_t *p = pli + i * 2, *q = o.pli + i * 2;
        const Quatre p0 = etendre(p), p1 = etendre(p + 4), q0 = etendre(q), q1 = etendre(q + 4);
        h = plusGrands(h, plusGrands(sans(p0 * echelle - q0 * o.echelle), sans(p1 * echelle - q1 * o.echelle)));
    });
    float e = sommet(h);
    if (roussi || o.roussi) for (int i = 0; i < COTE * COTE; ++i) e = std::max(e, std::abs((roussi ? roussi[i] : 0) - (o.roussi ? o.roussi[i] : 0)) / 255.f);
    return e;
}
bool Herbe::doitGarder(const Dalle& d, double t, bool foule) const { return d.c && (d.active || d.pas >= 0) && t - d.ecrit >= (d.vive && (!foule || !d.active || d.lente) ? 1.9 : 7.9) / 480; }
// Une image de plus de cette dalle, si elle a bougé ; rend combien.
int Herbe::garder(Dalle& d, double t) const {
    static const std::shared_ptr<const Film> droite = std::make_shared<Film>();  // l'herbe jamais touchée, la même pour toutes
    const bool fin = !d.active;
    d.ecrit = t; d.pas = fin ? -1 : 0;
    auto f = std::make_shared<Film>(); f->ecrire(*d.c, d.lente ? d.c->garde : d.c->b, d.c->roussi);
    if (d.vues.empty()) d.vues.push_back({t - 1. / 480, droite});
    if (d.lente) {
        auto q = std::make_shared<Film>();
        q->ecrire(*d.c, d.c->souple, nullptr);
        d.vues.push_back({t, std::move(f), std::move(q)}); rendre(d); return 2;
    }
    // why: moins d'un demi-centième de pli de plus ne se voit pas ; l'image précédente vaut encore
    const float ecart = f->ecart(*d.c, *d.vues.back().f);
    if (fin) rendre(d);
    if (ecart > (d.c ? .005f : 0) || (d.vues.back().souple && !fin)) { d.vues.push_back({t, std::move(f)}); return 1; }
    return 0;
}
void Herbe::garderTout(double t) {
    attente_ = 0;
    // why: une grosse explosion réveille cinq mille dalles d'un coup ; 240 images par seconde de chacune prennent un gigaoctet. L'arrivée de l'onde garde son instant exact : la première image d'une dalle n'attend pas.
    const bool foule = actives_ > FOULE;
    std::vector<Dalle*> neuves;
    for (auto* d : suivies_) {
        if ((!d->active && d->pas < 0) || d->retard > 0) continue;
        if (!doitGarder(*d, t, foule)) { attente_ += !d->active; continue; }  // sous un objet qui tremble, une dalle s'arrête et repart à chaque pas
        neuves.push_back(d);
    }
    std::vector<uint8_t> ajout(neuves.size());
    chacune(neuves.size(), [&](size_t n) { ajout[n] = garder(*neuves[n], t); });
    for (auto a : ajout) films_ += a;
    std::erase_if(suivies_, [&](Dalle* d) {
        if (d->active && !d->lente) return false;
        if (d->active) lentes_.push({d->depuis + d->duree, d, d->depuis}); else if (d->pas >= 0) return false;
        d->suivie = false; return true;
    });
    if (films_ > seuil_) { alleger(t - 1); seuil_ = std::max(FILMS, films_ + films_ / 4); }
    menage();
}
// Avant t, soixante images par seconde suffisent : la lecture passe de l'une à l'autre sans saut.
void Herbe::alleger(double t) {
    std::vector<uint32_t> films(toutes_.size());
    chacune(toutes_.size(), [&](size_t k) {
        oublier(*toutes_[k]);
        auto& v = toutes_[k]->vues; size_t n = 0;
        for (size_t i = 0; i < v.size(); ++i) {
            bool garde = !n || v[i].t >= t || v[i].souple || i + 1 == v.size() || v[i + 1].t - v[n - 1].t > .0215;
            if (garde) { if (n != i) v[n] = std::move(v[i]); films[k] += v[n].souple ? 2 : 1; ++n; }
        }
        v.resize(n);
    });
    films_ = std::accumulate(films.begin(), films.end(), size_t(0));
}
void Herbe::oublier(Dalle& d) const {
    size_t n = 0; while (n + 1 < d.vues.size() && d.vues[n + 1].t <= oublie_) ++n;
    if (n) d.vues.erase(d.vues.begin(), d.vues.begin() + n);
}
void Herbe::oublierAvant(double t) {
    if (t < oublie_ + .5) return;
    attendre();
    oublie_ = t; menage_ = 0;
}
// why: vingt secondes après une grosse explosion, quatre cent mille images s'effaçaient d'un coup et l'écran se figeait. Un peu à chaque pas, le tour fait en deux secondes et demie.
void Herbe::menage() { for (size_t fin = std::min(toutes_.size(), menage_ + toutes_.size() / 600 + 1); menage_ < fin; ++menage_) oublier(*toutes_[menage_]); }
size_t Herbe::octets() const { attendre(); size_t n = 0; for (auto& [k, d] : dalles_) { n += sizeof(Dalle) + (d->c ? sizeof(Cases) : 0); for (auto& v : d->vues) n += (v.souple ? 2 : 1) * (sizeof(Film) + 48) + (v.f->roussi ? COTE * COTE : 0); } return n; }

void Herbe::fenetre(V3 p, int& x0, int& z0) const { x0 = int(std::floor(p[0] / (CASE * COTE))) - FENETRE / 2; z0 = int(std::floor(p[2] / (CASE * COTE))) - FENETRE / 2; }
// Les dalles qu'on va lire et qu'une onde a couchées sans que personne ne regarde.
void Herbe::montrer(int x0, int z0, int cote) const {
    if (ondes_.empty()) return;
    std::vector<Dalle*> l;
    for (int z = z0; z < z0 + cote; ++z) for (int x = x0; x < x0 + cote; ++x) {
        Dalle essai; essai.x = x; essai.z = z; if (dalles_.count(cle(x, z)) || !soufflee(essai)) continue;
        l.push_back(&naitre(x, z));
    }
    std::vector<size_t> films(l.size());
    chacune(l.size(), [&](size_t i) { films[i] = rejouer(*l[i]); });
    for (size_t i = 0; i < l.size(); ++i) inscrire(*l[i], films[i]);
    regardee_ |= !l.empty() && !ailleurs_.empty();
}
int Herbe::lire(double t, int x0, int z0, int16_t* cases, uint64_t* etats) const {
    attendre(); montrer(x0, z0, FENETRE);
    int n = 0; const int L = COTE * FENETRE;
    for (int z = z0; z < z0 + FENETRE; ++z) for (int x = x0; x < x0 + FENETRE; ++x) {
        int sx = x & (FENETRE - 1), sz = z & (FENETRE - 1); int16_t* o = cases + size_t(sz * COTE * L + sx * COTE) * 4;
        const Film *A = nullptr, *B = nullptr, *S = nullptr; float k = 0;
        auto it = dalles_.find(cle(x, z));
        if (it != dalles_.end() && !it->second->vues.empty()) {
            auto& v = it->second->vues;
            size_t i = std::upper_bound(v.begin(), v.end(), t, [](double a, auto& b) { return a < b.t; }) - v.begin();
            if (i) { A = v[i - 1].f.get(); if (v[i - 1].souple) { k = efface(v[i - 1], t); if (k > DROIT) S = v[i - 1].souple.get(); else k = 0; } else if (i < v.size() && v[i].t - v[i - 1].t < .03) { B = v[i].f.get(); k = float((t - v[i - 1].t) / (v[i].t - v[i - 1].t)); } }
        }
        // why: un numéro par contenu
        uint64_t e = A ? (A->numero * 0x9E3779B97F4A7C15ull ^ uint64_t(uint32_t(x)) << 32 ^ uint32_t(z)) + uint64_t(k * (S ? 1e3 : 1e6)) * 7919 + (S ? 2 : 1) : 1;
        uint64_t& deja = etats[sz * FENETRE + sx];
        if (deja == e || (deja == 0 && e == 1)) continue;
        deja = e; ++n;
        for (int j = 0; j < COTE; ++j) {
            int16_t* q = o + size_t(j) * L * 4;
            if (!A) { std::fill(q, q + COTE * 4, int16_t(0)); continue; }
            int16_t a[COTE * 4], b[COTE * 4]; A->ligne(j, a);
            if (S) { S->ligne(j, b); for (int i = 0; i < COTE * 4; ++i) q[i] = int16_t(a[i] + b[i] * k); }
            else if (!B) std::copy(a, a + COTE * 4, q);
            else { B->ligne(j, b); for (int i = 0; i < COTE * 4; ++i) q[i] = int16_t(a[i] + (b[i] - a[i]) * k); }
        }
    }
    return n;
}
std::array<float, 2> Herbe::pli(V3 p, double t) const {
    int i = int(std::floor(p[0] / CASE)), j = int(std::floor(p[2] / CASE)), x = bas(i, COTE), z = bas(j, COTE);
    attendre(); montrer(x, z, 1);
    auto it = dalles_.find(cle(x, z)); if (it == dalles_.end()) return {0, 0};
    const Vue *A = nullptr, *B = nullptr; for (auto& v : it->second->vues) if (v.t <= t) A = &v; else { B = &v; break; }
    if (!A) return {0, 0};
    int k = (j - z * COTE) * COTE + i - x * COTE; float s = efface(*A, t), f = !A->souple && B && B->t - A->t < .03 ? float((t - A->t) / (B->t - A->t)) : 0;
    auto m = [&](int c) { float a = A->f->de(k, c); if (s > DROIT) a += A->souple->de(k, c) * s; return f > 0 ? a + (B->f->de(k, c) - a) * f : a; };
    return {m(0), m(1)};
}
}  // namespace sm
