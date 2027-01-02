// Ce que font les doigts : fermés sur ce qu'on tient, ouverts à plat sur ce qui porte la main, en poing à la course, relâchés sinon.
#include "Mains.hpp"
#include "Mecanique.hpp"
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

namespace sm {
using namespace JPH;
namespace {
constexpr int SEGMENTS = 19, MAIN[2] = {8, 15}, JAMBE[2] = {10, 17};
constexpr float SERRE = .16f, LACHE = .30f, OUVRE = .12f, ETALE = .20f, FERME = .28f;  // s, la durée d'un passage : saisir, relâcher, s'ouvrir pour lâcher, se poser, faire le poing
constexpr float PRES = .12f, LOIN = .14f;    // m, du milieu de la main à ce qui la porte : ses doigts l'atteignent, elle le quitte
constexpr float PULPE = .007f;               // m, du milieu d'un bout de doigt à sa peau
constexpr float POSE = .6f;                  // m/s : plus vite, elle passe devant sans s'y poser
constexpr float FACE = .7f;                  // cosinus : ce qui la porte lui fait face
constexpr float LA = .02f;                    // m : la main est encore là où la posture l'a posée sur le genou, à deux fois ça elle l'a quitté
constexpr float DEBOUT = .6f, COUCHE = .35f, RELEVE[2] = {.7f, .85f};  // ce que son dos garde de la verticale ; rad : la tête relevée contre le thorax, d'où le bord de la coiffe commence à se lever, puis l'est tout à fait
constexpr int POUCE = 4;
constexpr float OPPOSE = .7f, SUIT = .12f;  // rad, ce que le pouce tourne en plus pour venir devant les doigts ; ce qu'un doigt se plie de plus que le voisin qu'il accompagne
constexpr int CRANS = 8;                     // une part se lit par huitièmes : la course qui la redit à chaque pas n'écrit pas une forme par pas
Vec3 v(const V3& a) { return Vec3(a[0], a[1], a[2]); }
Mains::Geste lue(const std::vector<V3>& l, size_t de) { Mains::Geste g{}; if (l.size() >= de + g.size()) std::copy_n(l.begin() + de, g.size(), g.begin()); return g; }
Mains::Geste meler(const Doigts& D, int cote, int f, int cran) {  // de la main relâchée à cette forme
    Mains::Geste a = lue(D.formes[0], size_t(15 * cote)); const auto z = lue(D.formes[f], size_t(15 * cote));
    for (size_t i = 0; i < a.size(); ++i) for (int j = 0; j < 3; ++j) a[i][j] += (z[i][j] - a[i][j]) * cran / CRANS;
    return a;
}
Pose plier(const V3& r, const V3& p) {  // tourner de r autour de p
    const float n = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]), s = n > 1e-6f ? std::sin(.5f * n) / n : .5f;
    Pose m{{}, {r[0] * s, r[1] * s, r[2] * s, std::cos(.5f * n)}};
    const V3 q = tourner(m, p); m.p = {p[0] - q[0], p[1] - q[1], p[2] - q[2]};
    return m;
}
// Le plus bas des quatre bouts de doigts au-dessus de ce plan, tous dans le repère de la main, m.
float pulpes(const Doigts& D, int cote, const Mains::Geste& g, Vec3 p, Vec3 n) {
    float bas = 1e9f;
    for (int d = 0; d < 4; ++d) {
        const V3* q = &D.pivots[15 * cote + 3 * d];
        Pose m; for (int k = 0; k < 3; ++k) m = k ? composer(m, plier(g[3 * d + k], q[k])) : plier(g[3 * d], q[0]);
        const Vec3 b = v(q[2]) + .8f * (v(q[2]) - v(q[1]));
        bas = std::min(bas, n.Dot(v(placer(m, {b.GetX(), b.GetY(), b.GetZ()})) - p));
    }
    return bas - PULPE;
}
}  // namespace

void Mains::demander(int ex, int cote, Forme f, float part) {
    std::erase_if(demandes_, [&](auto& d) { return d.ex == ex && d.cote == cote; });
    demandes_.push_back({ex, cote, f, std::clamp(part, 0.f, 1.f)});
}

void Mains::garder(int ex, int cote, Forme f, float part) {
    auto d = std::find_if(gardees_.begin(), gardees_.end(), [&](auto& d) { return d.ex == ex && d.cote == cote; });
    part = std::clamp(part, 0.f, 1.f);
    if (f == Relachee || part <= 0) { if (d == gardees_.end()) return; gardees_.erase(d); }
    else if (d == gardees_.end()) gardees_.push_back({ex, cote, f, part});
    else if (d->forme == f && d->part == part) return;
    else *d = {ex, cote, f, part};
    neuve_ = true;
}

// Un seul polynôme du départ au but : il part à l'allure qu'avait la main et arrive arrêté.
void Mains::lire(const Passage& p, double t, Geste& g, Geste* w) {
    const float s = p.duree > 0 ? float((t - p.t) / p.duree) : 1;
    if (s >= 1) { g = p.vers; if (w) *w = {}; return; }
    const float u = std::max(0.f, s), h = u * u * (3 - 2 * u), k = u * (1 - u) * (1 - u) * p.duree;
    const float dh = 6 * u * (1 - u) / p.duree, dk = (1 - u) * (1 - 3 * u);
    for (int i = 0; i < PHALANGES; ++i) for (int j = 0; j < 3; ++j) {
        const float d = p.vers[i][j] - p.de[i][j];
        g[i][j] = p.de[i][j] + h * d + k * p.allure[i][j];
        if (w) (*w)[i][j] = dh * d + dk * p.allure[i][j];
    }
}

Mains::Geste Mains::geste(int ex, int cote, double t) const {
    Geste g{};
    auto k = mains_.find({ex, cote});
    if (k == mains_.end() || k->second.film.empty()) return g;
    auto& f = k->second.film;
    auto i = std::upper_bound(f.begin(), f.end(), t + 1e-9, [](double x, auto& p) { return x < p.t; });
    lire(i == f.begin() ? *i : *(i - 1), t, g, nullptr);
    return g;
}

void Mains::vouloir(int ex, int cote, double t, But b, const Geste& vers, float duree) {
    auto& f = mains_[{ex, cote}].film;
    if (!f.empty() && f.back().but == b && f.back().t <= t) return;
    // Sans passé, ou l'heure arrêtée sur sa première image : elle a déjà cette forme.
    if (f.empty() || f.front().t >= t) { f.assign(1, {t, 0, b, vers, vers, {}}); return; }
    while (f.back().t >= t) f.pop_back();
    Passage p{t, duree, b, {}, vers, {}};
    lire(f.back(), t, p.de, &p.allure);
    f.push_back(p); fin_ = std::max(fin_, t + duree);
}

void Mains::oublier(double avant) {
    for (auto& [_, m] : mains_) { size_t k = 0; while (k + 1 < m.film.size() && m.film[k + 1].t <= avant) ++k; m.film.erase(m.film.begin(), m.film.begin() + k); }
}
size_t Mains::ecrits() const { size_t n = 0; for (auto& [_, m] : mains_) n += m.film.size(); return n; }

void Mains::os(int ex, const Actif& a, double t, std::vector<Pose>& os) const {
    const size_t premier = os.size();
    if (a.doigts) for (int c = 0; c < 2; ++c) {
        const Geste g = geste(ex, c, t);
        for (int k = 0; k < PHALANGES; ++k) {
            const Pose& porte = k % 3 ? os.back() : size_t(MAIN[c]) < premier ? os[MAIN[c]] : Pose{};
            os.push_back(composer(porte, plier(g[k], a.doigts.pivots[PHALANGES * c + k])));
        }
    }
    for (auto& r : a.revers) {
        const Pose &tete = os[r.porteur], &dos = os[r.tronc]; const auto part = [](float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); };
        const auto quat = [](const Pose& p) { return Quat(p.q[0], p.q[1], p.q[2], p.q[3]); };
        const float penche = quat(dos).RotateAxisY().GetY(), plie = 2 * std::acos(std::min(1.f, std::abs(quat(tete).Dot(quat(dos)))));
        const float leve = part((DEBOUT - penche) / (DEBOUT - COUCHE)) * part((plie - RELEVE[0]) / (RELEVE[1] - RELEVE[0]));
        os.push_back(composer(tete, plier({r.tourne[0] * leve, r.tourne[1] * leve, r.tourne[2] * leve}, r.pivot)));
    }
}

// Une fois par image gardée. La forme se lit de ce que la main fait déjà ; elle ne pousse rien.
void Mecanique::doigts(double t) {
    const bool arrete = t <= mains.vu_ + 1e-9;
    mains.vu_ = t;
    for (size_t e = 0; e < m_.exemplaires.size(); ++e) {
        const auto& x = m_.exemplaires[e]; const auto& D = x.actif->doigts;
        if (!D) continue;
        const int ex = int(e);
        for (int c = 0; c < 2; ++c) {
            const int g = x.premierGrain + MAIN[c];
            const Body* b = corps(g);
            if (!b) continue;
            auto forme = [&](Mains::Forme f, float part, float duree) {
                const int cran = f == Mains::Relachee ? 0 : int(std::lround(part * CRANS));
                mains.vouloir(ex, c, t, {cran ? f + 4 * cran : 0, nullptr}, meler(D, c, f, cran), cran ? duree : LACHE);
            };
            const Mains::Demande* demande = nullptr;
            for (auto* l : {&mains.gardees_, &mains.demandes_}) for (auto& d : *l) if (d.ex == ex && d.cote == c) demande = &d;
            const int tenu = D.porte[c] < 0 ? -1 : x.premierGrain + D.porte[c];
            bool plat = false;
            const auto pris = std::find_if(prises_.begin(), prises_.end(), [&](auto& p) { return p.main == g; });
            if (pris != prises_.end() && pris->leger && corps(pris->objet)) {  // ce que la posture ne connaît pas : un chargeur, une culasse
                const Mains::But but{-5, &m_.grains[pris->objet]};
                if (!(mains.but(ex, c) == but)) mains.vouloir(ex, c, t, but, epouser(*b, *corps(pris->objet), D, c, x.echelle), SERRE);
            } else if (pris != prises_.end()) {
                const auto* l = x.posture ? &x.posture->mains[c] : nullptr;
                mains.vouloir(ex, c, t, {-2, l && !l->empty() ? l : nullptr}, l ? lue(*l, 0) : Mains::Geste{}, SERRE);
            } else if (tenu >= 0 && m_.corpsDe[tenu] == m_.corpsDe[g]) mains.vouloir(ex, c, t, {-3, nullptr}, lue(D.tient[c], 0), SERRE);
            else if (demande) {
                plat = demande->forme == Mains::Plat && demande->part > .5f;
                forme(demande->forme, demande->part, demande->forme == Mains::Ouverte ? OUVRE : demande->forme == Mains::Plat ? ETALE : FERME);
            } else if (arrete && std::binary_search(plates_.begin(), plates_.end(), Paume{b->GetID()})) plat = true;
            else {
                auto p = std::lower_bound(plates_.begin(), plates_.end(), Paume{b->GetID()});
                const bool sue = p != plates_.end() && p->id == b->GetID(); const int etait = sue ? p->cran : 0;
                // Assis, l'autre main pend au genou : ses doigts gardent la forme trouvée contre cette jambe tant qu'elle y est.
                if (x.posture && x.posture->appui.empty() && !x.posture->mains[c].empty()) {
                    const auto& l = x.posture->mains[c]; const Mains::But but{-4, &l};
                    const Body* j = corps(x.premierGrain + JAMBE[c]); const Pose& a = x.posture->segments[JAMBE[c]], & m = x.posture->segments[MAIN[c]];
                    const Vec3 la = Quat(a.q[0], a.q[1], a.q[2], a.q[3]).Conjugated() * (v(m.p) - v(a.p)) * x.echelle;
                    const bool pend = j && (Vec3(j->GetWorldTransform().InversedRotationTranslation() * b->GetWorldTransform().GetTranslation()) - la).Length() < LA * x.echelle * (mains.but(ex, c) == but ? 2 : 1);
                    if (pend) { mains.vouloir(ex, c, t, but, lue(l, 0), ETALE); aplatir(g, c, false); continue; }
                }
                const int cran = !b->IsActive() && sue ? etait : posee(*b, ex, c, etait);
                plat = cran > 0; forme(Mains::Plat, float(cran) / CRANS, ETALE);
                aplatir(g, c, plat); if (plat || sue) std::lower_bound(plates_.begin(), plates_.end(), Paume{b->GetID()})->cran = cran;
                continue;
            }
            aplatir(g, c, plat);
        }
    }
    if (!arrete) { mains.demandes_.clear(); mains.neuve_ = false; }
}

// Les doigts autour de ce que cette main vient de prendre : chacun part ouvert et se plie jusqu'à le toucher. La phalange qui touche s'arrête, les suivantes finissent le tour.
Mains::Geste Mecanique::epouser(const Body& b, const Body& o, const Doigts& D, int cote, float e) const {
    const auto large = lue(D.formes[Mains::Ouverte], size_t(15 * cote)), poing = lue(D.formes[Mains::Poing], size_t(15 * cote));
    const SphereShape bout(PULPE * e); bout.SetEmbedded();
    const TransformedShape forme = o.GetTransformedShape(); const RMat44 M = b.GetWorldTransform();
    auto touche = [&](const Pose& m, Vec3 p) {
        AnyHitCollisionCollector<CollideShapeCollector> h;
        forme.CollideShape(&bout, Vec3::sOne(), RMat44::sTranslation(M * (v(placer(m, {p.GetX(), p.GetY(), p.GetZ()})) * e)), {}, RVec3::sZero(), h);
        return h.HadHit();
    };
    constexpr int PAS = 24;
    std::array<std::array<float, 3>, 5> plis{}; std::array<bool, 5> pris{};
    auto pli = [&](int d, int k, float part) { V3 r; for (int j = 0; j < 3; ++j) r[j] = large[3 * d + k][j] + (poing[3 * d + k][j] - large[3 * d + k][j]) * part; return r; };
    for (int d = 0; d < 5; ++d) {
        const V3* q = &D.pivots[15 * cote + 3 * d];
        const Vec3 fin[3] = {v(q[1]), v(q[2]), v(q[2]) + .8f * (v(q[2]) - v(q[1]))};
        for (int pas = 1, libre = 0; pas <= PAS && libre < 3;) {
            Pose m; int arret = -1;
            for (int k = 0; k < 3 && arret < 0; ++k) {
                const Pose z = plier(pli(d, k, k < libre ? plis[d][k] : float(pas) / PAS), q[k]);
                m = k ? composer(m, z) : z;
                if (k >= libre && (touche(m, fin[k]) || touche(m, .5f * (v(q[k]) + fin[k])))) arret = k;
            }
            if (arret >= 0) { libre = arret + 1; pris[d] = true; continue; }
            for (int k = libre; k < 3; ++k) plis[d][k] = float(pas) / PAS;
            ++pas;
        }
    }
    // Un pouce que le poing laisse à côté va droit à l'objet ; s'il ne l'atteint pas, il reste au poing.
    V3 vire = pli(POUCE, 0, plis[POUCE][0]);
    if (!pris[POUCE]) {
        const V3* q = &D.pivots[15 * cote + 3 * POUCE]; const Vec3 fin = v(q[2]) + .8f * (v(q[2]) - v(q[1]));
        const Pose z[2] = {plier(pli(POUCE, 1, 1), q[1]), plier(pli(POUCE, 2, 1), q[2])}; const V3 deja = vire;
        const Quat poing0 = Quat::sRotation(Vec3(v(deja)).NormalizedOr(Vec3::sAxisX()), v(deja).Length());
        auto bout3 = [&](const V3& r) { return composer(composer(plier(r, q[0]), z[0]), z[1]); };
        const Vec3 but = M.InversedRotationTranslation() * o.GetCenterOfMassPosition() / e, tip = v(placer(bout3(deja), {fin.GetX(), fin.GetY(), fin.GetZ()}));
        const Vec3 axe = (tip - v(q[0])).Cross(but - v(q[0])).NormalizedOr(Vec3::sZero());
        for (float a = .02f; a < OPPOSE && !pris[POUCE] && axe.LengthSq() > .5f; a += .02f) {
            Vec3 n; float t; (Quat::sRotation(axe, a) * poing0).GetAxisAngle(n, t); const V3 r{n.GetX() * t, n.GetY() * t, n.GetZ() * t};
            const Pose m = bout3(r); if (touche(m, fin) || touche(m, .5f * (v(q[2]) + fin))) { pris[POUCE] = true; vire = r; }
        }
    }
    // Un doigt qui passe à côté accompagne son voisin, un peu plus plié ; il ne se dresse ni ne se ferme seul.
    const auto seuls = plis;
    for (int d = 0; d < POUCE; ++d) if (!pris[d])
        for (int n = 1, f = 0; n < POUCE && !f; ++n) for (int a : {d - n, d + n}) if (!f && a >= 0 && a < POUCE && pris[a]) {
            f = 1; for (int k = 0; k < 3; ++k) plis[d][k] = std::min(1.f, seuls[a][k] + SUIT * n);
        }
    Mains::Geste g;
    for (int d = 0; d < 5; ++d) for (int k = 0; k < 3; ++k) g[3 * d + k] = pli(d, k, plis[d][k]);
    g[3 * POUCE] = vire;
    return g;
}

// Ce qui porte cette main : une surface devant la paume, tout près, et qui ne file pas dessous. Elle s'ouvre juste assez pour que le bout des doigts s'y pose : 0, il ne l'atteint pas ; CRANS, la main est à plat.
int Mecanique::posee(const Body& b, int ex, int cote, int etait) const {
    const auto& x = m_.exemplaires[ex]; const float e = x.echelle;
    struct Autres final : BodyFilter {
        uint64 moi; explicit Autres(uint64 m) : moi(m) {}
        bool ShouldCollideLocked(const Body& o) const override { return o.IsStatic() || o.GetUserData() != moi; }
    } autres{uint64(ex)};
    const Vec3 o = Vec3(b.GetWorldTransform() * (v(m_.grains[x.premierGrain + MAIN[cote]].centre) * e)), n = b.GetRotation() * Vec3(0, 0, cote ? -1.f : 1.f);
    const RRayCast rayon{RVec3(o), n * ((etait ? LOIN : PRES) * e)};
    RayCastResult h;
    if (!m_.monde.GetNarrowPhaseQueryNoLock().CastRay(rayon, h, {}, {}, autres)) return 0;
    const Body* s = m_.monde.GetBodyLockInterfaceNoLock().TryGetBody(h.mBodyID);
    if (!s) return 0;
    const RVec3 p = rayon.GetPointOnRay(h.mFraction);
    const Vec3 face = s->GetWorldSpaceSurfaceNormal(h.mSubShapeID2, p);
    if (face.Dot(-n) < FACE) return 0;
    if ((b.GetPointVelocity(p) - (s->IsStatic() ? Vec3::sZero() : s->GetPointVelocity(p))).Length() > POSE * (etait ? 2 : 1)) return 0;
    const Vec3 la = Vec3(b.GetWorldTransform().InversedRotationTranslation() * p) / e, nl = b.GetRotation().Conjugated() * face;
    int cran = 0; while (cran < CRANS && pulpes(x.actif->doigts, cote, meler(x.actif->doigts, cote, Mains::Plat, cran), la, nl) < 0) ++cran;
    return cran && etait && std::abs(cran - etait) < 2 ? etait : cran;  // un tremblement ne remue pas les doigts
}

// why: les coques des doigts sont celles d'une main fermée ; à plat elles la tenaient à cinq centimètres du sol. Elles laissent alors passer ce qui touche la paume,
// et quand la main se referme, ce qui y est déjà reste permis tant qu'il ne s'en éloigne pas : rien n'est jamais poussé.
void Mecanique::aplatir(int g, int cote, bool plat) {
    const Body* b = corps(g); if (!b) return;
    auto p = std::lower_bound(plates_.begin(), plates_.end(), Paume{b->GetID()});
    const bool la = p != plates_.end() && p->id == b->GetID();
    if (!la && !plat) return;
    if (!la) {
        const auto& x = m_.exemplaires[m_.grains[g].exemplaire]; const auto& f = x.actif->morceaux[MAIN[cote]];
        float fond = cote ? 1e9f : -1e9f;
        for (auto& q : f.appuis.empty() ? f.coque : f.appuis[0]) fond = cote ? std::min(fond, q[2]) : std::max(fond, q[2]);
        p = plates_.insert(p, {b->GetID(), cote ? 1.f : -1.f, fond * x.echelle, .13f * x.echelle, false});
    }
    if (p->ouverte == plat) return;
    p->ouverte = plat;
    auto& bi = m_.monde.GetBodyInterfaceNoLock();
    bi.InvalidateContactCache(b->GetID()); if (plat) bi.ActivateBody(b->GetID());
}

float Mecanique::etale(const Body& a, SubShapeID sa, const Body& b, SubShapeID sb, float d) const {
    if (plates_.empty()) return 0;
    for (auto [c, s] : {std::pair{&a, sa}, std::pair{&b, sb}}) {
        auto p = std::lower_bound(plates_.begin(), plates_.end(), Paume{c->GetID()});
        if (p == plates_.end() || p->id != c->GetID()) continue;
        SubShapeID reste;
        const AABox l = c->GetShape()->GetSubShapeTransformedShape(s, Vec3::sZero(), Quat::sIdentity(), Vec3::sOne(), reste).GetWorldSpaceBounds();
        const float z = c->GetShape()->GetCenterOfMass().GetZ(), bord = p->sens > 0 ? l.mMin.GetZ() + z : -(l.mMax.GetZ() + z);
        if (bord > p->sens * p->fond - .004f || l.GetSize().ReduceMax() > p->large) continue;      // la paume, ou ce qu'elle porte
        std::array<uint32_t, 4> cle{a.GetID().GetIndexAndSequenceNumber(), sa.GetValue(), b.GetID().GetIndexAndSequenceNumber(), sb.GetValue()};
        if (cle[0] > cle[2]) { std::swap(cle[0], cle[2]); std::swap(cle[1], cle[3]); }
        std::unique_lock verrou(verrouCalages_);
        if (p->ouverte) { etales_[cle] = std::max(0.f, d); return 1e3f; }
        auto k = etales_.find(cle);
        return k == etales_.end() ? 0 : k->second = std::min(k->second, std::max(0.f, d));
    }
    return 0;
}
}  // namespace sm
