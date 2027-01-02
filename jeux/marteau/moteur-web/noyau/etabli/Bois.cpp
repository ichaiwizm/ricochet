// Le bois et les clous dans le monde de l'établi. Le calcul vit dans BoisMarque, Clou et BoisFente ; ici, seulement quand et à qui l'appliquer.
// toucher() répond et grave ; tout ce qui bouge un corps attend apres(). Un calcul long (planche fendue) part à côté et rentre à un pas fixé d'avance : même partie, même résultat.
#ifdef __EMSCRIPTEN__
#define FIL_A_PART std::launch::deferred
#else
#define FIL_A_PART std::launch::async
#endif
#include "Bois.hpp"
#include "BoisFente.hpp"
#include "Clou.hpp"
#include "FilPin.h"
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <array>
#include <mutex>
#include <cstring>
#include <algorithm>
#include <future>

namespace etabli {
using namespace bois;
namespace {
using E6 = JPH::SixDOFConstraintSettings::EAxis;
constexpr uint64_t ATTENTE = 72, SEPARE = 160;      // pas laissés au calcul d'une planche fendue, 37 ms, et séparée, 83 ms
constexpr float LOURD = .25f, TOURNE = 2e-4f;       // kg, kg·m² : un clou planté fait corps avec sa planche ; une tige de 4 g entre deux masses de 1 kg ne se résout pas
constexpr float DECOLLE = 1.25f;                    // arrachage : il faut un quart de plus pour décoller le clou que pour le tirer (supposé)
constexpr double PASR = .00025;
bool estBois(Matiere m) { return m == Matiere::Pin || m == Matiere::Chene || m == Matiere::Frene; }
bool estDur(Matiere m) { return m == Matiere::Acier || m == Matiere::TerreCuite || m == Matiere::Verre; }
void filPlanche(float x, float y, float z, float f[3], float& n) { const FilPin q = filPin(x, y, z); for (int k = 0; k < 3; ++k) f[k] = q.fil[k]; n = q.noeud; }
float cernePlanche(float x, float y, float z) { return fpLieu(x, y, z).an; }
float dureteParfaite(float, float, float) { return 1; }
float composante(V3 a, int k) { return k == 0 ? a.x : k == 1 ? a.y : a.z; }
W axe(int k, double s = 1) { return {k == 0 ? s : 0, k == 1 ? s : 0, k == 2 ? s : 0}; }

/// Ce qui ne dépend que des objets fabriqués se garde d'une remise en place à l'autre, et ne se modifie jamais.
struct Cle { uint64_t h = 1469598103934665603ull; void mettre(const void* p, size_t n) { auto* o = static_cast<const unsigned char*>(p); for (; n >= 8; n -= 8, o += 8) { uint64_t x; std::memcpy(&x, o, 8); h = (h ^ x) * 1099511628211ull; h ^= h >> 29; } for (; n; --n, ++o) h = (h ^ *o) * 1099511628211ull; } template <class T> void un(const T& x) { mettre(&x, sizeof x); } };
template <class T> struct Garde { std::mutex m; std::map<uint64_t, T> v; template <class F> T lire(uint64_t k, F&& faire) { std::lock_guard g(m); if (auto it = v.find(k); it != v.end()) return it->second; if (v.size() >= 24) v.clear(); return v.emplace(k, faire()).first->second; } };

/// Une face plane d'un corps en bois. Son relief naît au premier coup.
struct FaceB {
    uint32_t corps = RIEN; int k = 1, s = 1; W coin, u, v, n; double lu = 0, lv = 0; float epaisseur = 0; float fil[3]{}; Essence bois{}; uint32_t graine = 1;
    struct Durete { std::vector<float> v; int l = 0, h = 0; }; std::shared_future<std::shared_ptr<Durete>> mou;  // lue d'avance à côté sur toute la face ; vide : bois sans cernes
    uint32_t mere = RIEN; int di = 0, dj = 0;       // face dont celle-ci est un morceau, et décalage en cases
    struct Vue { size_t relief; Face f; }; std::vector<Vue> vues;  // la face entière, ou des carrés autour des coups sur les grandes
    bool grande() const { return lu * lv / (.00025 * .00025) > 1.6e6; }
};
struct Plante {
    uint32_t clou = RIEN, bois = RIEN; size_t face = 0; Clou c, profond; JPH::Ref<JPH::SixDOFConstraint> lien; uint32_t forme = RIEN; double masse = .0039;
    double ancre = 0;                               // m sortis depuis que la liaison est posée
    double courbe = 0; uint32_t version = 0; bool sale = false;  // ce que montre la forme
    double d = 0, temps = 0, dernier = -1; bool bouge = false, tire = false; uint64_t plia = 0; V3 lieu;  // arrachage en cours
    double pli = 0, cale = -1; int cales = 0; bool traverse = false; JPH::Ref<JPH::FixedConstraint> cloue, tenue;  // tenue : l'autre main plaque le bois pendant qu'on arrache ; la pointe tient aussi dessous
};
/// Le marteau qui descend avec le clou qu'il enfonce.
struct Descente { uint32_t outil, clou, bois; W n, p; double v0, v1, duree, masse; int k = 0; Pose contact; double encore = 0; };
struct Attend { Contact c; float masse, energie; bool doigts; };
struct Appui { Contact c; size_t face; Pose pose; };
struct Trou { uint32_t bois; W p; };
struct Fendre {                                     // un calcul parti à côté
    uint32_t corps, fente = 0; uint64_t echeance; bool separe; std::string matiere;
    struct Rendu { bool ok = false; Forme forme, B; Planche a, b; }; std::future<Rendu> r;
};
}  // namespace

struct Bois final : Metier {
    Interieur* in = nullptr; std::deque<FaceB> faces; std::map<uint32_t, std::shared_ptr<const Outil>> outils; std::vector<Plante> clous; std::vector<Descente> descentes; std::vector<Attend> attend; std::vector<Appui> appuis;
    std::map<uint32_t, std::shared_future<std::shared_ptr<Planche>>> planches; std::vector<Fendre> travaux; std::set<uint32_t> encore; std::vector<Trou> trous; std::map<std::pair<uint32_t, size_t>, float> porte;

    // MARK: la scène
    void poser(Interieur& i) override {
        in = &i; faces.clear(); outils.clear(); clous.clear(); descentes.clear(); attend.clear(); appuis.clear(); planches.clear(); travaux.clear(); encore.clear(); trous.clear(); porte.clear();
        i.reliefs.clear(); i.reliefs.reserve(96);   // why: Face garde l'adresse de son relief
        for (size_t k = 0; k < i.corps.size(); ++k) { const Corps& c = i.corps[k]; if (!c.vivant || !estBois(c.matiere) || c.objet == "marteau") continue; faire(c.id); if (c.objet == "planche") planche(c.id); }
        for (auto& c : i.corps) if (c.vivant && c.objet == "marteau") outil(c.id);
        for (auto& c : i.corps) if (c.vivant && estClou(c) && !c.pieces.empty()) i.patron(i.pieces[c.pieces[0].first].forme);  // lue ici : le premier pli n'attend pas le disque
        for (size_t k = 0; k < i.corps.size(); ++k) if (i.corps[k].vivant && estClou(i.corps[k]) && i.corps[k].enfonce > 0) d_avance(uint32_t(k));
    }
    static uint32_t graine(const Corps& c) { return melange(c.id + 11, uint32_t(c.objet.size() * 131 + uint8_t(c.objet[0]))); }
    void bornes(const Corps& c, double a[3], double b[3]) const { for (int k = 0; k < 3; ++k) { a[k] = 1e9; b[k] = -1e9; } for (auto& h : c.coques) for (auto& p : h) for (int k = 0; k < 3; ++k) { a[k] = std::min<double>(a[k], composante(p, k)); b[k] = std::max<double>(b[k], composante(p, k)); } }
    void faire(uint32_t id, uint32_t vieux = RIEN) {
        const Corps& c = in->corps[id]; double a[3], b[3]; bornes(c, a, b); const W fil = c.objet == "billot" ? W{0, 1, 0} : W{1, 0, 0};
        for (int k : {1, 0, 2}) for (int s : {1, -1}) {
            if (c.objet == "etabli" && !(k == 1 && s == 1) && k != 2) continue;
            FaceB f; f.corps = id; f.k = k; f.s = s; f.n = axe(k, s); f.u = k == 0 ? axe(2) : axe(0); f.v = cross(f.n, f.u); f.bois = essence(c.matiere); f.graine = melange(graine(c), uint32_t(k * 2 + s + 3)); f.epaisseur = float(b[k] - a[k]);
            auto cote = [&](W d) { for (int q = 0; q < 3; ++q) if (std::fabs(q == 0 ? d.x : q == 1 ? d.y : d.z) > .5) return b[q] - a[q]; return 0.; }; f.lu = cote(f.u); f.lv = cote(f.v);
            W o; for (int q = 0; q < 3; ++q) { const double d = composante(V3(f.n), q) + composante(V3(f.u), q) * -1 + composante(V3(f.v), q) * -1; o = o + axe(q, d > 0 ? b[q] : a[q]); } f.coin = o;
            f.fil[0] = float(dot(fil, f.u)); f.fil[1] = float(dot(fil, f.v)); f.fil[2] = float(dot(fil, f.n));
            if (vieux != RIEN) for (size_t m = 0; m < faces.size(); ++m) { const FaceB& a = faces[m]; if (a.corps != vieux || a.k != k || a.s != s || std::fabs(dot(a.coin - f.coin, f.n)) > 3e-4) continue; f.mere = uint32_t(m); f.di = 2 * int(std::lround(dot(f.coin - a.coin, f.u) / (2 * PASR))); f.dj = 2 * int(std::lround(dot(f.coin - a.coin, f.v) / (2 * PASR))); f.coin = a.coin + f.u * (f.di * PASR) + f.v * (f.dj * PASR); }
            if (c.objet == "planche") { if (f.mere != RIEN) f.mou = morceau(faces[f.mere].mou, f.di / 2, f.dj / 2, f); else f.mou = lire(f); }
            faces.push_back(std::move(f));
        }
    }
    static int cases(double l) { return std::max(1, int(l / PASR + .5)); }
    static std::shared_future<std::shared_ptr<FaceB::Durete>> lire(const FaceB& f) {
        const W o = f.coin, u = f.u, v = f.v; const int l = (cases(f.lu) + 1) / 2, h = (cases(f.lv) + 1) / 2;
        static Garde<std::shared_future<std::shared_ptr<FaceB::Durete>>> garde; Cle k; for (const W& q : {o, u, v}) for (double x : {q.x, q.y, q.z}) k.un(x); k.un(l); k.un(h);
        return garde.lire(k.h, [&] { return std::async(FIL_A_PART, [o, u, v, l, h] { auto d = std::make_shared<FaceB::Durete>(); d->l = l; d->h = h; d->v.resize(size_t(l) * h); for (int j = 0; j < h; ++j) for (int i = 0; i < l; ++i) { const W p = o + u * ((2 * i + 1) * PASR) + v * ((2 * j + 1) * PASR); d->v[size_t(j) * l + i] = float(borne(duretePin(float(p.x), float(p.y), float(p.z)), .25, 4)); } return d; }).share(); });
    }
    static std::shared_future<std::shared_ptr<FaceB::Durete>> morceau(const std::shared_future<std::shared_ptr<FaceB::Durete>>& de, int di, int dj, const FaceB& f) {
        auto d = std::make_shared<FaceB::Durete>(); const auto& a = *de.get(); d->l = (cases(f.lu) + 1) / 2; d->h = (cases(f.lv) + 1) / 2; d->v.assign(size_t(d->l) * d->h, 1); for (int j = 0; j < d->h; ++j) for (int i = 0; i < d->l; ++i) d->v[size_t(j) * d->l + i] = a.v[size_t(std::clamp(j + dj, 0, a.h - 1)) * a.l + std::clamp(i + di, 0, a.l - 1)];
        std::promise<std::shared_ptr<FaceB::Durete>> p; p.set_value(d); return p.get_future().share();
    }
    /// La planche fendable, soudée à côté pendant que la scène s'ouvre.
    void planche(uint32_t id) {
        const Corps& c = in->corps[id]; auto f = std::make_shared<Forme>(); std::string mat;
        for (auto& [i, l] : c.pieces) if (const Forme* p = in->patron(in->pieces[i].forme)) { const uint32_t b = uint32_t(f->sommets.size()), d = uint32_t(f->indices.size()); for (auto s : p->sommets) { s.p = placer(l, s.p); s.n = tourner(l.q, s.n); s.t = tourner(l.q, s.t); f->sommets.push_back(s); } for (uint32_t k : p->indices) f->indices.push_back(k + b); for (auto& x : p->lots) f->lots.push_back({x.debut + d, x.nombre, x.matiere}); }
        const Essence e = essence(c.matiere); const uint32_t g = graine(c);
        static Garde<std::shared_future<std::shared_ptr<Planche>>> garde; Cle k; k.mettre(f->sommets.data(), f->sommets.size() * sizeof(Sommet)); k.mettre(f->indices.data(), f->indices.size() * 4); k.un(g); k.un(e.densite);
        auto neuve = garde.lire(k.h, [&] { return std::async(FIL_A_PART, [f, e, g] { auto p = std::make_shared<Planche>(); p->bois = e; p->graine = g; p->fil = filPlanche; p->cerne = cernePlanche; p->entier = casse::souder(f->sommets.data(), f->sommets.size(), f->indices.data(), f->indices.size(), f->lots); p->fermer(); return p; }).share(); });
        planches[id] = std::async(std::launch::deferred, [neuve] { return std::make_shared<Planche>(*neuve.get()); }).share();  // la partie marque et fend sa copie
    }
    const Outil& outil(uint32_t id) {
        if (auto it = outils.find(id); it != outils.end()) return *it->second; const Corps& c = in->corps[id]; static Garde<std::shared_ptr<const Outil>> garde; Cle k;
        if (c.objet == "marteau") for (auto& [i, l] : c.pieces) if (const Forme* p = in->patron(in->pieces[i].forme)) { k.un(l); k.mettre(p->sommets.data(), p->sommets.size() * sizeof(Sommet)); k.mettre(p->indices.data(), p->indices.size() * 4); }
        for (auto& h : c.coques) k.mettre(h.data(), h.size() * sizeof h[0]);
        return *(outils[id] = garde.lire(k.h, [&] { return std::make_shared<const Outil>(tailler(c)); }));
    }
    Outil tailler(const Corps& c) const {
        Outil o;
        if (c.objet == "marteau") for (auto& [i, l] : c.pieces) if (const Forme* p = in->patron(in->pieces[i].forme)) o.ajouter(p->sommets.data(), p->indices.data(), p->indices.size(), l);
        if (o.vide()) for (auto& h : c.coques) {
            JPH::Array<JPH::Vec3> p; for (auto& x : h) p.push_back(J(x)); auto r = JPH::ConvexHullShapeSettings(p, 0).Create(); if (r.HasError()) continue; auto* q = static_cast<const JPH::ConvexHullShape*>(r.Get().GetPtr()); const auto cm = q->GetCenterOfMass(); std::vector<V3> pts; std::vector<uint32_t> ids;
            for (JPH::uint i = 0; i < q->GetNumFaces(); ++i) { JPH::uint l[256]; const JPH::uint n = q->GetFaceVertices(i, 256, l); const uint32_t b = uint32_t(pts.size()); for (JPH::uint k = 0; k < n; ++k) pts.push_back(E(q->GetPoint(l[k]) + cm)); for (JPH::uint k = 2; k < n; ++k) ids.insert(ids.end(), {b, b + k - 1, b + k}); }
            o.ajouter(pts, ids);
        }
        o.fermer(); return o;
    }

    // MARK: les faces
    /// La face de ce corps tournée vers `n` (repère du corps), et qui porte le point.
    int face(uint32_t corps, W n, W p, double seuil = .6) const {
        int m = -1; double d = seuil; for (size_t k = 0; k < faces.size(); ++k) { auto& f = faces[k]; if (f.corps != corps) continue; const double q = dot(f.n, n); if (q <= d) continue; const W e = p - f.coin; const double a = dot(e, f.u), b = dot(e, f.v); if (a < -.02 || b < -.02 || a > f.lu + .02 || b > f.lv + .02) continue; d = q; m = int(k); } return m;
    }
    /// Le relief sous ce point, créé s'il manque. Nul : plus de place.
    Face* relief(size_t k, W p) {
        FaceB& f = faces[k]; const double a = dot(p - f.coin, f.u), b = dot(p - f.coin, f.v); const double marge = .028;
        auto dedans = [&](const Relief& r, double m) { const W q = p - W(r.origine); const double x = dot(q, f.u), y = dot(q, f.v); return x > m && y > m && x < r.largeur * r.pas - m && y < r.hauteur * r.pas - m; };
        if (!f.grande() && !f.vues.empty()) return &f.vues[0].f;
        for (auto& v : f.vues) if (dedans(in->reliefs[v.relief], marge)) return &v.f;
        // Un seul relief couvre un endroit : l'image ne lit que le premier. Une plaque gravée qui en rejoint une autre l'avale.
        const Relief* avant[16]; size_t na = 0, place = in->reliefs.size(); double x0 = 0, y0 = 0, x1 = f.lu, y1 = f.lv;
        if (f.grande()) {
            x0 = borne(a - .06, 0, f.lu); x1 = borne(a + .06, 0, f.lu); y0 = borne(b - .06, 0, f.lv); y1 = borne(b + .06, 0, f.lv); std::array<bool, 16> pris{};
            for (bool change = true; change;) { change = false; for (size_t i = 0; i < f.vues.size(); ++i) if (!pris[i]) { const Relief& r = in->reliefs[f.vues[i].relief]; const double u = dot(W(r.origine) - f.coin, f.u), v = dot(W(r.origine) - f.coin, f.v), U = u + r.largeur * r.pas, V = v + r.hauteur * r.pas; if (u >= x1 || v >= y1 || U <= x0 || V <= y0) continue; x0 = std::min(x0, u); y0 = std::min(y0, v); x1 = std::max(x1, U); y1 = std::max(y1, V); pris[i] = change = true; avant[na++] = &r; } }
            if ((x1 - x0) * (y1 - y0) > .16 || (!na && (f.vues.size() >= 14 || place >= in->reliefs.capacity()))) { for (auto& v : f.vues) if (dedans(in->reliefs[v.relief], 0)) return &v.f; return nullptr; }
        } else if (place >= in->reliefs.capacity()) return nullptr;
        x0 = std::floor(x0 / PASR + .01) * PASR; y0 = std::floor(y0 / PASR + .01) * PASR;
        Relief n; n.piece = in->corps[f.corps].pieces[0].first; n.pas = float(PASR); n.largeur = cases(x1 - x0); n.hauteur = cases(y1 - y0); n.origine = f.coin + f.u * x0 + f.v * y0; n.u = f.u; n.v = f.v; n.creux.assign(size_t(n.largeur) * n.hauteur, 0); n.ecrase.assign(n.creux.size(), 0);
        for (size_t i = 0; i < na; ++i) { const Relief& r = *avant[i]; const W o = W(r.origine) - W(n.origine); const int di = int(std::lround(dot(o, f.u) / PASR)), dj = int(std::lround(dot(o, f.v) / PASR)); n.version = std::max(n.version, r.version + 2);
            for (int j = std::max(0, -dj); j < std::min(r.hauteur, n.hauteur - dj); ++j) for (int k_ = std::max(0, -di); k_ < std::min(r.largeur, n.largeur - di); ++k_) { const size_t de = size_t(j) * r.largeur + k_, a_ = size_t(j + dj) * n.largeur + k_ + di; n.creux[a_] = r.creux[de]; n.ecrase[a_] = r.ecrase[de]; } }
        if (na) {  // la première plaque avalée garde sa place, les autres se vident
            place = size_t(avant[0] - in->reliefs.data()); for (size_t i = 1; i < na; ++i) { Relief& r = in->reliefs[size_t(avant[i] - in->reliefs.data())]; const uint32_t v = r.version; r = {}; r.piece = n.piece; r.version = v + 2; }
            std::erase_if(f.vues, [&](auto& v) { for (size_t i = 0; i < na; ++i) if (v.relief == size_t(avant[i] - in->reliefs.data())) return true; return false; }); in->reliefs[place] = std::move(n);
        } else in->reliefs.push_back(std::move(n));
        Relief& r = in->reliefs[place];
        f.vues.push_back({place, {}}); Face& q = f.vues.back().f; q.r = &r; q.n = f.n; q.bois = f.bois; q.epaisseur = f.epaisseur; q.graine = f.graine; for (int z = 0; z < 3; ++z) q.fil[z] = f.fil[z];
        if (f.mou.valid()) { const auto& d = *f.mou.get(); q.mou = d.v; q.ml = d.l; q.mh = d.h; } q.nouvelleImage(); return &q;
    }
    /// Toute écriture passe ici : une version par geste, et la zone de ce seul geste.
    template <class F> auto graver(Face& f, F&& geste) { const uint32_t v = f.r->version; f.nouvelleImage(); auto r = geste(); f.r->version = f.r->x1 > f.r->x0 ? v + 1 : v; return r; }

    /// La main ne tient jamais la tête bien à plat : pendant le contact elle bascule, d'un degré et demi pour un petit coup à six pour un coup plein, et un bord s'imprime plus que l'autre : même profonde, la marque s'efface d'un côté (angles supposés). La pose du marteau, elle, ne change pas.
    static Pose basculer(Pose q, W p, W n, float E, uint32_t graine) {
        const uint32_t g = melange(graine, 57); const double a = 6.2831853 * hasard(g, 1), t = .0174533 * (std::max(1.5, (2.2 + 1.6 * hasard(g, 2)) * borne(E / 4, .25, 1)) + 2.8 * borne((E - 5) / 9, 0, 1)); const W u = unite(cross(n, std::fabs(n.x) < .7 ? W{1, 0, 0} : W{0, 0, 1})), r = (u * std::cos(a) + cross(n, u) * std::sin(a)) * t;
        const double l = norme(r); const W k = r * (std::sin(l / 2) / std::max(l, 1e-12)); q.p = p + tourner(W(q.p) - p, r); q.q = mul({float(k.x), float(k.y), float(k.z), float(std::cos(l / 2))}, q.q); return q;
    }

    // MARK: pendant Jolt
    Plante* plante(uint32_t clou) { for (auto& p : clous) if (p.clou == clou) return &p; return nullptr; }
    float masseAu(uint32_t k, V3 p, V3 n) const {
        const JPH::Body* b = in->jolt(k); if (!b || !b->IsDynamic()) return 1e6f; const auto l = (J(p) - JPH::Vec3(b->GetCenterOfMassPosition())).Cross(J(n)); return 1 / (b->GetMotionProperties()->GetInverseMass() + l.Dot(b->GetInverseInertia() * l));
    }
    void toucher(const Contact& c, Reponse& r) override {
        for (auto& d : descentes) if (d.outil == c.a && (d.clou == c.b || (d.k <= d.duree / PAS && d.bois == c.b))) { r.traverse = true; r.muet = true; r.absorbe = 0; return; }
        const bool doigts = c.b == in->doigts && in->doigts != RIEN;
        if (c.choc && estDur(c.ma) && !estClou(in->corps[c.a]) && (doigts || plante(c.b))) {
            const float m = masseAu(c.a, c.centre, c.n), e = .5f * m * c.approche * c.approche; if (e < .02f || (doigts && !plante(c.b) && dessous(c.b) < 0)) return;
            for (auto& a : attend) if (a.c.b == c.b) { r.traverse = true; r.muet = true; r.absorbe = 0; return; }
            attend.push_back({c, m, e, doigts}); r.traverse = true; r.muet = true; r.absorbe = 0; return;
        }
        // Un dur contre du bois, dans un sens ou dans l'autre
        const bool ab = estBois(c.mb) && estDur(c.ma), ba = estBois(c.ma) && estDur(c.mb); if (!ab && !ba) return;
        const uint32_t b = ab ? c.b : c.a, o = ab ? c.a : c.b; if (in->corps[b].objet == "marteau" || estClou(in->corps[o])) return;
        const Pose pb = ab ? c.poseB : c.poseA, po = ab ? c.poseA : c.poseB; const W n = tourner(conj(pb.q), W(c.n) * (ab ? 1 : -1)), p = tourner(conj(pb.q), W(c.centre) - W(pb.p));
        if (c.choc && c.energie > .04f) {
            const int k = face(b, n, p); if (k < 0) return; Face* f = relief(size_t(k), p); if (!f) return;
            const W g = tourner(conj(pb.q), (W(c.va) - W(c.vb)) * (ab ? 1 : -1)); const Marque m = graver(*f, [&] { return frapper(*f, outil(o), basculer(dans(pb, po), p, f->n, c.energie, f->graine ^ f->r->version), c.energie, c.masse, g - f->n * dot(g, f->n)); });
            if (m.touche) { r.absorbe = std::max(r.absorbe, m.absorbe); r.duree = m.duree; r.profondeur = m.creuxMax; secouer_.push_back({b, p, c.energie}); }
        } else if (!c.choc && c.tenu && c.effort > 250 && in->pas % 8 == 0) { const int k = face(b, n, p, .5); if (k >= 0) appuis.push_back({c, size_t(k), dans(pb, po)}); }
    }
    struct Secousse { uint32_t bois; W p; float energie; }; std::vector<Secousse> secouer_;

    // MARK: les clous
    /// La face de bois sous la pointe du clou tenu, −1 sinon.
    int dessous(uint32_t clou, W* entree = nullptr, W* sens = nullptr) const {
        const Pose q = in->pose(clou); const W pointe = placer(q, {0, -.070, 0}), bas = tourner(q.q, {0, -1, 0}); int m = -1; double pres = .004;
        for (size_t k = 0; k < faces.size(); ++k) { const Pose b = in->pose(faces[k].corps); if (!in->corps[faces[k].corps].vivant) continue; const FaceB& f = faces[k]; const W p = tourner(conj(b.q), pointe - W(b.p)), d = tourner(conj(b.q), bas); if (dot(d, f.n) > -.5) continue; const W e = p - f.coin; const double h = dot(e, f.n), x = dot(e, f.u), y = dot(e, f.v); if (std::fabs(h) >= pres || x < 0 || y < 0 || x > f.lu || y > f.lv) continue; pres = std::fabs(h); m = int(k); if (entree) *entree = p - f.n * h; if (sens) *sens = d; } return m;
    }
    void d_avance(uint32_t id) {
        const Corps& c = in->corps[id]; const Pose q = in->pose(id); const double L = FormeClou{}.longueur, s = L - c.enfonce; const W ou = placer(q, {0, -s, 0}), bas = tourner(q.q, {0, -1, 0}); int m = -1; double pres = .012; W e, d;
        for (size_t k = 0; k < faces.size(); ++k) { const FaceB& f = faces[k]; const Pose b = in->pose(f.corps); const W p = tourner(conj(b.q), ou - W(b.p)), dd = tourner(conj(b.q), bas); if (dot(dd, f.n) > -.5) continue; const W x = p - f.coin; const double h = dot(x, f.n), a = dot(x, f.u), g = dot(x, f.v); if (std::fabs(h) >= pres || a < 0 || g < 0 || a > f.lu || g > f.lv) continue; pres = std::fabs(h); m = int(k); e = p + dd * (h / -dot(dd, f.n)); d = dd; }
        if (m < 0) return; Plante p; p.clou = id; p.bois = faces[m].corps; p.face = size_t(m); p.c = planter({}, e, d, L - norme(e - tourner(conj(in->pose(p.bois).q), W(q.p) - W(in->pose(p.bois).p)))); tenir(std::move(p));
        if (Face* f = relief(size_t(m), e)) graver(*f, [&] { entrainer(*f, e, float(FormeClou{}.diametre), float(clous.back().c.dedans)); return 0; });
    }
    Plante& tenir(Plante&& p) {
        p.masse = in->corps[p.clou].masse; p.profond = p.c; for (auto& c : in->corps) if (c.vivant && estBois(c.matiere) && c.objet != "marteau") in->ignorer(p.clou, c.id, true);
        in->corps[p.clou].plante = float(p.c.dedans); for (auto& t : trous) if (t.bois == p.bois && norme(t.p - p.c.entree) < .002) p.c.usure = .35;  // un trou qui a déjà servi (supposé)
        clous.push_back(std::move(p)); lier(clous.back(), true); return clous.back();
    }
    void delier(Plante& p) { if (p.lien) { in->monde.RemoveConstraint(p.lien); p.lien = nullptr; } }
    double retenue(const Plante& p) const { return p.c.retenue(faces[p.face].bois) * (p.bouge ? 1 : DECOLLE) + 1; }
    /// L'autre main et la tête du marteau plaquent le bois pendant qu'on arrache : sans elles, le clou qui résiste emporte la planche.
    void tenir(Plante& p, bool oui) {
        if (p.tenue) { in->monde.RemoveConstraint(p.tenue); p.tenue = nullptr; } JPH::Body* b = in->jolt(p.bois); if (!oui || !b || b->IsStatic()) return;
        JPH::FixedConstraintSettings s; s.mAutoDetectPoint = true; p.tenue = static_cast<JPH::FixedConstraint*>(s.Create(JPH::Body::sFixedToWorld, *b)); in->monde.AddConstraint(p.tenue);
    }
    /// Hors de la griffe, le clou fait corps avec le bois : le poids qu'on lui prête glisserait à chaque secousse de la planche.
    /// Dans la griffe, il coulisse dans son trou contre le frottement du bois, et plie contre le moment que la tige ou le trou peut porter.
    void lier(Plante& p, bool replacer) {
        delier(p); p.tire = in->arrache == p.clou; JPH::Body *b = in->jolt(p.bois), *c = in->jolt(p.clou); if (!b || !c) return; auto& bi = in->monde.GetBodyInterfaceNoLock(); const Pose q = in->pose(p.bois);
        if (replacer) { const Pose t = p.c.tete(); const V3 o = placer(q, t.p); bi.SetPositionAndRotation(c->GetID(), JPH::RVec3(J(o)), J(mul(q.q, t.q)).Normalized(), JPH::EActivation::Activate); bi.SetLinearAndAngularVelocity(c->GetID(), b->IsStatic() ? JPH::Vec3::sZero() : b->GetPointVelocity(JPH::RVec3(J(o))), b->IsStatic() ? JPH::Vec3::sZero() : b->GetAngularVelocity()); }
        auto* m = c->GetMotionProperties(); m->SetInverseMass(1 / LOURD); m->SetInverseInertia(JPH::Vec3::sReplicate(1 / TOURNE), JPH::Quat::sIdentity()); m->SetGravityFactor(float(p.masse / LOURD));
        JPH::SixDOFConstraintSettings s; s.mSpace = JPH::EConstraintSpace::WorldSpace; const W a = tourner(q.q, tourner(p.c.axe, {0, 1, 0})), y = tourner(q.q, tourner(p.c.axe, {1, 0, 0}));
        s.mPosition1 = s.mPosition2 = JPH::RVec3(J(placer(q, p.c.entree))); s.mAxisX1 = s.mAxisX2 = J(V3(unite(a))); s.mAxisY1 = s.mAxisY2 = J(V3(unite(y)));
        s.SetLimitedAxis(E6::TranslationX, 0, .09f); s.MakeFixedAxis(E6::TranslationY); s.MakeFixedAxis(E6::TranslationZ); s.MakeFixedAxis(E6::RotationX); s.MakeFreeAxis(E6::RotationY); s.MakeFreeAxis(E6::RotationZ);
        if (!p.tire) for (auto x : {E6::TranslationX, E6::RotationY, E6::RotationZ}) s.MakeFixedAxis(x);
        s.mMaxFriction[E6::TranslationX] = float(retenue(p)); const float M = float(std::max(.01, std::min(p.c.cede(), p.c.tient()))); s.mMaxFriction[E6::RotationY] = s.mMaxFriction[E6::RotationZ] = M; s.mNumVelocityStepsOverride = 30;
        p.lien = static_cast<JPH::SixDOFConstraint*>(s.Create(*b, *c)); in->monde.AddConstraint(p.lien); p.ancre = 0; if (!b->IsStatic()) bi.ActivateBody(b->GetID());
        clouer(p);
    }
    /// Passée sous la planche, la pointe tient aussi ce qui est dessous.
    void clouer(Plante& p) {
        const Pose b = in->pose(p.bois); std::array<Noeud, Clou::N + 1> n; p.c.ligne(n); const W bout = placer(b, n[Clou::N].p); bool oui = false; uint32_t sous = RIEN;
        for (auto& c : in->corps) if (c.vivant && c.id != p.bois && estBois(c.matiere) && c.objet != "marteau") { double x0[3], x1[3]; bornes(c, x0, x1); const Pose q = in->pose(c.id); const W l = tourner(conj(q.q), bout - W(q.p)); if (l.x > x0[0] && l.x < x1[0] && l.y > x0[1] && l.y < x1[1] - .002 && l.z > x0[2] && l.z < x1[2]) { oui = true; sous = c.id; break; } }
        if (oui == p.traverse) return; if (!oui) { if (p.cloue) in->monde.RemoveConstraint(p.cloue); p.cloue = nullptr; p.traverse = false; return; }
        JPH::Body *x = in->jolt(sous), *y = in->jolt(p.bois); if (!x || !y || (x->IsStatic() && y->IsStatic())) return; JPH::FixedConstraintSettings s; s.mAutoDetectPoint = true; p.cloue = static_cast<JPH::FixedConstraint*>(s.Create(*x, *y)); in->monde.AddConstraint(p.cloue); p.traverse = true;
    }
    void habit(Plante& p) {
        if (p.c.courbure() < .004 && p.forme == RIEN) return; Corps& c = in->corps[p.clou]; if (c.pieces.empty()) return; if (droit_.find(p.clou) == droit_.end()) droit_[p.clou] = in->pieces[c.pieces[0].first].forme;
        const Forme* d = in->patron(droit_[p.clou]); if (!d) return; Forme* f = nullptr; if (p.forme == RIEN) { f = &in->forger(); p.forme = f->id; f->lots = d->lots; f->indices = d->indices; tordre(p.c, d->sommets, f->sommets); in->rhabiller(p.clou, p.forme); } else { f = &in->formes[p.forme]; tordre(p.c, d->sommets, f->sommets); ++f->version; }
        p.courbe = p.c.courbure(); p.version = p.c.version; p.sale = false;
    }
    std::map<uint32_t, uint32_t> droit_;            // clou -> sa forme droite livrée
    static std::vector<Coquille> coques(const Clou& c) {
        std::array<Noeud, Clou::N + 1> n; c.ligne(n); const Pose t{n[0].p, n[0].q}; auto anneau = [&](const Noeud& k, double r, Coquille& h) { for (int i = 0; i < 8; ++i) { const double a = (i + .5) * .78539816; h.push_back(tourner(conj(t.q), k.p + tourner(k.q, W{std::cos(a), 0, std::sin(a)} * r) - W(t.p))); } };
        std::vector<Coquille> l; Coquille tete; for (double y : {0., c.f.epaisseur}) for (int i = 0; i < 12; ++i) { const double a = (i + .5) * .5235988; tete.push_back(W{std::cos(a) * c.f.tete / 2, y, std::sin(a) * c.f.tete / 2}); } l.push_back(tete);
        int k = 0; while (k < Clou::N) { int q = k + 1; W a = tourner(n[k].q, {0, 1, 0}); while (q < Clou::N && q - k < 40 && dot(tourner(n[q].q, {0, 1, 0}), a) > .9985) ++q; Coquille h; anneau(n[k], c.f.diametre / 2, h); anneau(n[q], q == Clou::N ? .0002 : c.f.diametre / 2, h); if (q == Clou::N && q - k > 6) { h.clear(); anneau(n[k], c.f.diametre / 2, h); anneau(n[q - 5], c.f.diametre / 2, h); h.push_back(tourner(conj(t.q), n[q].p - W(t.p))); } l.push_back(h); k = q; } return l;
    }
    void evenement(Genre g, V3 p, V3 n, uint32_t a, uint32_t b, double v, double e, double j, double d, double prof) {
        auto m = [&](uint32_t k) { return k < in->corps.size() ? in->corps[k].matiere : Matiere::Autre; }; auto q = [&](uint32_t k) { return k < in->corps.size() && !in->corps[k].pieces.empty() ? in->corps[k].pieces[0].first : RIEN; }; in->evenements.push_back({g, in->temps(), p, n, m(a), m(b), q(a), q(b), float(v), float(e), float(j), float(d), float(prof)});
    }
    /// Le marteau sur un clou : tout le calcul, puis le marteau descend avec lui.
    void clouter(const Attend& a) {
        const Contact& c = a.c; if (!in->jolt(c.a) || !in->jolt(c.b)) return; Plante* p = plante(c.b);
        if (!p) { W e, d; const int k = dessous(c.b, &e, &d); if (k < 0) return; Plante n; n.clou = c.b; n.bois = faces[k].corps; n.face = size_t(k); n.c = planter({}, e, d, .0006); p = &tenir(std::move(n)); }
        Face* f = relief(p->face, p->c.entree); if (!f) return; const Pose b = in->pose(p->bois); Clou& k = p->c; const W v = tourner(conj(b.q), W(c.va) - W(c.vb)), n = tourner(conj(b.q), W(c.n)), pt = tourner(conj(b.q), W(c.centre) - W(b.p));
        auto haut = [&] { const Pose t = k.tete(); return W(t.p) + tourner(t.q, {0, k.f.epaisseur, 0}); }; const W avant = haut(); const auto duretes = in->corps[p->bois].objet == "planche" ? duretePin : dureteParfaite;
        const Pose po = dans(b, c.poseA); const CoupClou r = graver(*f, [&] { return coup(*f, k, outil(c.a), po, v, a.energie, a.masse, pt, n, duretes); });
        if (k.dedans > p->profond.dedans) p->profond = k; p->bouge = false; p->sale |= k.version != p->version;
        const double v0 = std::max<double>(c.approche, .05), D = r.tete ? std::max(0., dot(avant - haut(), n)) : 0; const bool passe = !r.arrive && (r.plie > .05 || r.bascule > .05 || !r.tete);  // il a glissé de la tête : ce qui reste d'élan continue
        Descente d{c.a, c.b, p->bois, c.n, c.centre, v0, (passe ? 1 : -1) * std::sqrt(2 * std::max(0., r.rendue) / a.masse), 0, a.masse, 0, c.poseA, passe ? .012 : 0}; d.v1 = borne(d.v1, -v0, v0); d.duree = borne(d.v1 > 0 ? r.duree : 2 * D / std::max(.3 * v0, v0 + d.v1), PAS, .03); descentes.push_back(d);
        const double elan = a.masse * (v0 - d.v1); in->corps[p->clou].plante = float(std::max(1e-5, k.dedans));
        if (r.tete) evenement(Genre::Enfonce, c.centre, c.n, c.a, c.b, v0, r.energie, elan, r.duree, k.dedans); else evenement(Genre::Choc, c.centre, c.n, c.a, c.b, v0, r.energie, elan, r.duree, 0);
        if (r.plie + r.bascule > .01) evenement(Genre::Tord, c.centre, c.n, c.a, c.b, v0, std::min(r.energie, k.cede() * (r.plie + r.bascule)), elan, r.duree, k.dedans);
        if (r.tombe) { sortir(*p, W(c.va) * .25); return; }
        lier(*p, true); if (r.enfonce > 1e-4) fente(*p); if (r.arrive) secouer_.push_back({p->bois, k.entree, float(r.energie)});  // la tête au ras, le coup passe au bois et rouvre la fente
    }
    void sortir(Plante& p, W vitesse) {
        const Pose q = in->pose(p.clou); const bool percer = p.profond.dedans > .002; if (percer) { if (Face* f = relief(p.face, p.profond.entree)) graver(*f, [&] { laisserTrou(*f, p.profond); return 0; }); trous.push_back({p.bois, p.profond.entree}); }
        habit(p); delier(p); tenir(p, false); if (p.cloue) in->monde.RemoveConstraint(p.cloue); const uint32_t id = p.clou; JPH::Body* b = in->jolt(id); if (b) b->GetMotionProperties()->SetGravityFactor(1);
        in->recoquer(id, coques(p.c), float(p.masse)); in->corps[id].plante = 0; const uint32_t bois = p.bois; for (size_t i = 0; i < clous.size(); ++i) if (clous[i].clou == id) { clous.erase(clous.begin() + long(i)); break; }
        for (auto& c : in->corps) if (c.vivant && estBois(c.matiere)) in->ignorer(id, c.id, false); (void)bois; (void)q;
        if (norme(vitesse) > 0 && in->jolt(id)) in->monde.GetBodyInterfaceNoLock().SetLinearVelocity(in->corps[id].jolt, J(V3(vitesse)));
    }
    /// Le marteau prend appui sur le bois pour lever le clou : sa tête ou le dos de la griffe y laisse une légère empreinte, là où il est le plus bas. L'appui rend ce que le clou retient (levier et à-coups : supposé égal au double).
    void caler(Plante& p) {
        if (in->outil >= in->corps.size() || !in->jolt(in->outil)) return; const FaceB& g = faces[p.face]; Pose o = dans(in->pose(p.bois), in->pose(in->outil)); const Outil& t = outil(in->outil);
        // son point le plus bas au-dessus de la planche, lu sur ses sommets
        const W n = tourner(conj(o.q), g.n), u = tourner(conj(o.q), g.u), v = tourner(conj(o.q), g.v), d = W(o.p) - g.coin; const double h0 = dot(d, g.n), x0 = dot(d, g.u), y0 = dot(d, g.v); double h = .012, x = 0, y = 0;
        // un groupe entier au-dessus de la planche borne déjà le point bas : ceux qui restent plus haut se sautent (un centième de millimètre de marge pour les arrondis)
        constexpr double JEU = 1e-5; double plafond = h; for (auto& c : t.g) { const double R = c.rayon + JEU, q = x0 + dot(W(c.centre), u), r = y0 + dot(W(c.centre), v); if (q > R && r > R && q + R < g.lu && r + R < g.lv) plafond = std::min(plafond, h0 + dot(W(c.centre), n) + R); }
        for (auto& c : t.g) if (const double bas = h0 + dot(W(c.centre), n) - c.rayon - JEU; bas < h && bas <= plafond) for (uint32_t i = c.debut; i < c.fin; ++i) for (const V3& a : {t.t[i].a, t.t[i].b, t.t[i].c}) { const double z = h0 + dot(W(a), n); if (z >= h) continue; const double q = x0 + dot(W(a), u), r = y0 + dot(W(a), v); if (q < 0 || r < 0 || q > g.lu || r > g.lv) continue; h = z; x = q; y = r; }
        if (h >= .012 || h < -.004 || std::min({x, y, g.lu - x, g.lv - y}) < .012) return;  // trop haut, ou au ras du bord : ce n'est pas un appui
        if (Face* f = relief(p.face, p.c.entree)) graver(*f, [&] { bois::caler(*f, g.coin + g.u * x + g.v * y, tourner(o.q, {0, 1, 0}), float(2 * retenue(p))); return 0; });
    }
    /// Ce que la simulation a fait du clou pendant ce pas : sorti d'un peu, plié d'un peu.
    bool suivre(Plante& p, double dt) {
        JPH::Body* b = in->jolt(p.clou); if (!b || !in->jolt(p.bois)) return true;
        if (p.tire != (in->arrache == p.clou)) { lier(p, true); tenir(p, p.tire); if (!p.tire) { p.bouge = false; p.d = p.temps = 0; } return true; }
        if (!p.tire) { if (p.sale && in->pas % 32 == 0) habit(p); return true; }
        const Pose q = dans(in->pose(p.bois), in->pose(p.clou)); Pose e = p.c.tete(); Q r = mul(q.q, conj(e.q)); if (r.w < 0) r = {-r.x, -r.y, -r.z, -r.w}; W w = W{r.x, r.y, r.z} * 2; const W a = tourner(p.c.axe, {0, 1, 0}); w = w - a * dot(w, a);
        if (norme(w) > .0025) { const double avant = p.c.courbure(); p.c.courber(w); e = p.c.tete(); p.sale = true; if (p.c.courbure() > avant + 1e-4) p.pli += p.c.courbure() - avant; }
        const double dl = dot(W(q.p) - W(e.p), a);
        if (dl > 2e-5) { p.c.avancer(-dl); p.ancre += dl; p.bouge = true; p.d += dl; p.dernier = in->temps(); } else if (in->temps() - p.dernier > .06) p.bouge = false;
        if (p.bouge && p.d > 0) p.temps += dt;
        if (p.bouge && p.cales < 2 && (p.cale < 0 || p.cale - p.c.dedans > .003)) { p.cale = p.c.dedans; ++p.cales; caler(p); }  // deux empreintes au plus, au départ du clou
        if (p.pli > .05 && in->pas > p.plia + 288) { p.plia = in->pas; evenement(Genre::Tord, in->pose(p.clou).p, {0, 1, 0}, in->outil, p.clou, p.pli / .03, p.c.cede() * p.pli, p.c.cede() * p.pli / .05, .03, p.c.dedans); p.pli = 0; }
        const bool sorti = p.c.dedans < 6e-4;
        if ((p.temps > .03 || sorti) && p.d > 0) { const double F = retenue(p); evenement(Genre::Arrache, placer(in->pose(p.bois), p.c.entree), tourner(in->pose(p.bois).q, a), in->outil, p.clou, p.d / std::max(p.temps, dt), F * p.d, F * p.temps, p.temps, sorti ? 0 : p.c.dedans); p.d = p.temps = 0; }
        if (sorti) { sortir(p, {}); return false; }
        in->corps[p.clou].plante = float(p.c.dedans);
        if (p.ancre > .0012 || norme(w) > .03) { const auto v = b->GetLinearVelocity(), g = b->GetAngularVelocity(); lier(p, false); b->SetLinearVelocity(v); b->SetAngularVelocity(g); }
        else if (p.lien) { p.lien->SetMaxFriction(E6::TranslationX, float(retenue(p))); const float M = float(std::max(.01, std::min(p.c.cede(), p.c.tient()))); p.lien->SetMaxFriction(E6::RotationY, M); p.lien->SetMaxFriction(E6::RotationZ, M); }
        if (p.sale && in->pas % 32 == 0) habit(p); return true;
    }

    // MARK: la fente
    void fente(Plante& p) {
        auto it = planches.find(p.bois); if (it == planches.end() || faces[p.face].k != 1 || faces[p.face].s != 1) return; Planche& P = *it->second.get(); const Fendu r = fendre(P, p.c.entree, p.c.f.diametre, p.c.dedans, std::max(0., -p.c.sortie())); dire(p.bois, r, p.c.entree);
        if (r.quoi >= Fendu::Ouvre) p.c.usure = std::min(p.c.usure, .45);  // le bois ouvert serre moins (supposé)
    }
    void dire(uint32_t bois, const Fendu& r, W ou) {
        if (r.quoi == Fendu::Rien) return; const Pose q = in->pose(bois); const W p = placer(q, ou);
        if (r.quoi == Fendu::Gerce) { for (size_t k = 0; k < faces.size(); ++k) if (faces[k].corps == bois && faces[k].k == 1 && faces[k].s == 1) if (Face* f = relief(k, ou)) graver(*f, [&] { gercer(*f, r.ligne, .00035f, .003f); return 0; }); }
        else partir(bois, r.fente, r.quoi == Fendu::Separe);
        if (r.energie > .005) evenement(Genre::Fend, p, tourner(q.q, {0, 1, 0}), bois, bois, 1, r.energie, r.energie, .004, r.longueur);
    }
    void partir(uint32_t bois, uint32_t fente, bool separe) {
        for (auto& t : travaux) if (t.corps == bois) { if (separe || !t.separe) encore.insert(bois); return; }
        auto it = planches.find(bois); if (it == planches.end()) return; auto P = std::make_shared<Planche>(*it->second.get()); Fendre t; t.corps = bois; t.fente = fente; t.separe = separe; t.echeance = in->pas + (separe ? SEPARE : ATTENTE); const std::string m = "planche/fendu";
        t.r = std::async(FIL_A_PART, [P, fente, separe, m] { Fendre::Rendu r; if (!separe) { r.ok = montrer(*P, r.forme, m); return r; } r.ok = separer(*P, fente, m, r.a, r.b); if (r.ok) { r.forme = casse::forme(r.a.entier, 0); habiller(r.forme, r.a, m); r.B = casse::forme(r.b.entier, 0); habiller(r.B, r.b, m); } return r; });
        travaux.push_back(std::move(t));
    }
    void rentrer() {
        for (size_t i = 0; i < travaux.size();) { if (in->pas < travaux[i].echeance) { ++i; continue; } Fendre t = std::move(travaux[i]); travaux.erase(travaux.begin() + long(i)); Fendre::Rendu r = t.r.get(); if (!in->jolt(t.corps)) continue;
            if (r.ok && !t.separe) { Forme& f = in->forger(); f.sommets = std::move(r.forme.sommets); f.indices = std::move(r.forme.indices); f.lots = std::move(r.forme.lots); in->rhabiller(t.corps, f.id); }
            else if (r.ok) { partager(t, r); continue; }
            else if (t.separe) { retenir(*planches[t.corps].get(), t.fente); encore.erase(t.corps); partir(t.corps, t.fente, false); continue; }  // jamais une fente de part en part qui ne s'ouvre pas
            else ouvrirEnSurface(t.corps);
            if (encore.erase(t.corps)) { auto& P = *planches[t.corps].get(); for (uint32_t k = 0; k < P.fentes.size(); ++k) if (P.fentes[k].nette) { partir(t.corps, k, true); break; } if (travaux.empty() || travaux.back().corps != t.corps) partir(t.corps, 0, false); } }
    }
    /// Le maillage a refusé la fente : elle se grave au moins sur la face, à sa vraie longueur.
    void ouvrirEnSurface(uint32_t bois) {
        const Planche& P = *planches[bois].get(); for (size_t k = 0; k < faces.size(); ++k) if (faces[k].corps == bois && faces[k].k == 1 && faces[k].s == 1) for (auto& F : P.fentes) { std::vector<W> l; const int n = std::max(2, int(std::fabs(F.pointe - F.bouche) / .002)); for (int i = 0; i <= n; ++i) { const double x = F.bouche + (F.pointe - F.bouche) * i / n; l.push_back({x, P.y1, F.lieu(x, P.y1)}); } if (Face* f = relief(k, l[l.size() / 2])) graver(*f, [&] { gercer(*f, l, float(borne(F.ecart, .0004, .002)), .012f); return 0; }); }
    }
    /// La planche devient deux planches, chacune avec ses marques et ses clous.
    void partager(Fendre& t, Fendre::Rendu& r) {
        const uint32_t vieux = t.corps; const Pose q = in->pose(vieux); auto& bi = in->monde.GetBodyInterfaceNoLock(); const V3 v = E(bi.GetLinearVelocity(in->corps[vieux].jolt)), w = E(bi.GetAngularVelocity(in->corps[vieux].jolt)); const std::shared_ptr<Planche> P = planches[vieux].get(); const Planche::Fente F = P->fentes[t.fente]; const double vol = casse::volume(P->entier), masse = in->corps[vieux].masse; const Matiere mat = in->corps[vieux].matiere; const std::string objet = in->corps[vieux].objet; uint32_t neufs[2];
        for (int s = 0; s < 2; ++s) { Forme& f = in->forger(); Forme& d = s ? r.B : r.forme; f.sommets = std::move(d.sommets); f.indices = std::move(d.indices); f.lots = std::move(d.lots); Planche& p = s ? r.b : r.a; Naissance n; n.objet = objet; n.matiere = mat; n.masse = float(masse * casse::volume(p.entier) / std::max(vol, 1e-9)); n.pose = q; n.coques = casse::coques(p.entier); n.formes = {{f.id, {}}}; const W pousse = tourner(q.q, {0, 0, s ? .12 : -.12}); n.vitesse = W(v) + pousse * (s ? F.bras[0] : F.bras[1]) * (1 / (F.bras[0] + F.bras[1])); n.rotation = w; neufs[s] = in->naitre(n); }
        for (int s = 0; s < 2; ++s) { planches[neufs[s]] = [&] { std::promise<std::shared_ptr<Planche>> o; o.set_value(std::make_shared<Planche>(std::move(s ? r.b : r.a))); return o.get_future().share(); }(); const size_t de = faces.size(); faire(neufs[s], vieux); for (size_t k = de; k < faces.size(); ++k) reprendre(k, F, s); }
        for (auto& p : clous) if (p.bois == vieux) { delier(p); tenir(p, false); if (p.cloue) { in->monde.RemoveConstraint(p.cloue); p.cloue = nullptr; p.traverse = false; } const double z = p.c.entree.z - F.lieu(p.c.entree.x, p.c.entree.y); const int s = std::fabs(z) < p.c.f.diametre / 2 ? F.bras[1] > F.bras[0] : z > 0; p.bois = neufs[s]; if (std::fabs(z) < p.c.f.diametre / 2) p.c.usure = .12; const int kf = face(p.bois, faces[p.face].n, p.c.entree, .9); if (kf >= 0) p.face = size_t(kf); for (uint32_t n : neufs) in->ignorer(p.clou, n, true); }
        for (auto& x : trous) if (x.bois == vieux) x.bois = neufs[x.p.z > F.lieu(x.p.x, x.p.y)];
        for (auto& d : descentes) if (d.bois == vieux) d.bois = neufs[F.bras[1] > F.bras[0]];
        in->retirer(vieux); planches.erase(vieux); for (auto& p : clous) if (p.bois == neufs[0] || p.bois == neufs[1]) lier(p, true);
    }
    void reprendre(size_t k, const Planche::Fente& F, int s) {
        if (faces[k].mere == RIEN || faces[faces[k].mere].vues.empty()) return; const FaceB& a = faces[faces[k].mere]; Face* n = relief(k, faces[k].coin + faces[k].u * (faces[k].lu / 2) + faces[k].v * (faces[k].lv / 2)); if (!n) return;
        Relief& R = *n->r; const Relief& V = *a.vues[0].f.r; const int dx = faces[k].di, dy = faces[k].dj;
        for (int j = 0; j < R.hauteur; ++j) for (int i = 0; i < R.largeur; ++i) { const int x = i + dx, y = j + dy; if (x < 0 || y < 0 || x >= V.largeur || y >= V.hauteur) continue; R.creux[size_t(j) * R.largeur + i] = V.creux[size_t(y) * V.largeur + x]; R.ecrase[size_t(j) * R.largeur + i] = V.ecrase[size_t(y) * V.largeur + x]; }
        if (a.k == 1) for (int j = 0; j < n->mh; ++j) for (int i = 0; i < n->ml; ++i) { const W p = W(R.origine) + a.u * ((2 * i + 1) * PASR) + a.v * ((2 * j + 1) * PASR); if ((p.z > F.lieu(p.x, p.y)) != (s == 1)) n->mou[size_t(j) * n->ml + i] = .02f; }
        ++R.version;
    }

    // MARK: après Jolt
    void apres(double dt) override {
        for (auto& a : attend) clouter(a); attend.clear();
        auto& bi = in->monde.GetBodyInterfaceNoLock();
        for (size_t i = 0; i < descentes.size();) { Descente& d = descentes[i]; JPH::Body* o = in->jolt(d.outil); if (!o) { descentes.erase(descentes.begin() + long(i)); continue; }
            if (d.k == 0) { const double x = dot(W(d.contact.p) - W(in->pose(d.outil).p), d.n); if (std::fabs(x) < .02) bi.SetPosition(o->GetID(), o->GetPosition() + JPH::RVec3(J(V3(d.n * x))), JPH::EActivation::Activate); }
            ++d.k; const double t = std::min(1., d.k * dt / d.duree), v = d.v0 + (d.v1 - d.v0) * t;
            if (d.k * dt < d.duree + dt) { JPH::Body* b = in->jolt(d.bois); const double vb = b && !b->IsStatic() ? dot(E(b->GetPointVelocity(JPH::RVec3(J(V3(d.p))))), d.n) : 0, va = dot(E(o->GetPointVelocity(JPH::RVec3(J(V3(d.p))))), d.n), j = d.masse * ((-v) - (va - vb)); in->pousser(d.outil, d.p, d.n * j); if (b && !b->IsStatic()) in->pousser(d.bois, d.p, d.n * -j); d.p = d.p - d.n * (v * dt); }
            if (d.k * dt > d.duree + d.encore) descentes.erase(descentes.begin() + long(i)); else ++i; }
        for (auto& a : appuis) { Face* f = relief(a.face, tourner(conj(a.c.a == in->outil ? a.c.poseB.q : a.c.poseA.q), W(a.c.centre) - W(a.c.a == in->outil ? a.c.poseB.p : a.c.poseA.p))); if (f) graver(*f, [&] { appuyer(*f, outil(a.c.a), a.pose, a.c.effort); return 0; }); } appuis.clear();
        for (size_t i = 0; i < clous.size();) if (suivre(clous[i], dt)) ++i;
        for (auto& p : clous) if (p.sale && in->arrache != p.clou) { habit(p); p.sale = false; }
        // Un coup sur une planche déjà fendue l'ouvre davantage
        for (auto& s : secouer_) if (auto it = planches.find(s.bois); it != planches.end() && s.energie > 1) { Planche& P = *it->second.get(); const int k = P.fentes.empty() ? -1 : fenteProche(P, s.p, .02); if (k >= 0) dire(s.bois, ecarter(P, uint32_t(k), P.fentes[size_t(k)].ecart + 6e-5 * s.energie), P.fentes[size_t(k)].clou > 1e8 ? s.p : W{P.fentes[size_t(k)].clou, P.y1, s.p.z}); } secouer_.clear();
        if (!travaux.empty()) rentrer();
    }
};
std::unique_ptr<Metier> nouveauBois() { return std::make_unique<Bois>(); }
}  // namespace etabli
