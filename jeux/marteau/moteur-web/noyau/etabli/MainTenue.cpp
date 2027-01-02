// Ne pas nommer ce fichier Main.cpp : SwiftPM le prendrait pour le point d’entrée d’un programme.
#include "Main.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <algorithm>
#include <cmath>

namespace etabli {
using namespace JPH;
using E6 = SixDOFConstraintSettings::EAxis;
namespace {
// Le bras. Couples du poignet : Delp 1996, déviation radiale 11 ± 2 N·m, cubitale 9,5 ± 2,2, flexion 12,2 ± 3,7 (hommes). Le reste est supposé, à l'échelle d'un adulte.
constexpr float MAIN_KG = .9f, MAIN_I = .0025f;      // main et part de l'avant-bras qui la suit
constexpr float FORCE = 200, COUPLE = 11;            // N, N·m, poignet et avant-bras engagés
constexpr float FORCE_TIRE = 300, COUPLE_TIRE = 22;  // arracher se fait des deux bras
constexpr float PLAQUE = 400;   // N, l'appui de l'autre main, avec le poids du corps (supposé)
constexpr float ROULE = .045f;  // rayon du dos de la griffe : elle roule sur le bois sans glisser, et le clou monte presque droit (supposé)
constexpr float SERRE_N = 450, SERRE_NM = 16;        // au-delà, le manche glisserait dans la paume
constexpr float AVANT_BRAS = .28f;
constexpr float PHI_MAX = .92f, PSI_MAX = 1.55f;     // rad : coude et poignet à pleine levée
constexpr float FOUET = 2.6f;                        // le poignet part après le coude
constexpr float PLANE = .012f, PLANE_PSI = .18f, PLANE_PHI = .05f;     // l'outil au repos au-dessus de la cible
constexpr float MIN_LEVE = .20f, MAX_LEVE = 1.2f;
const Vec3 HAUT = Vec3::sAxisY();

Vec3 horizontal(Vec3Arg a, Vec3Arg defaut) { return Vec3(a.GetX(), 0, a.GetZ()).NormalizedOr(defaut); }
float doux(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
Vec3 vecteur(QuatArg q) { Vec3 a; float t; q.EnsureWPositive().GetAxisAngle(a, t); return a * t; }
Quat depuis(Vec3Arg r) { const float l = r.Length(); return l < 1e-7f ? Quat::sIdentity() : Quat::sRotation(r / l, l); }
Quat repere(Vec3Arg xl, Vec3Arg yl, Vec3Arg xm, Vec3Arg ym) {  // la rotation qui mène (xl, yl) sur (xm, ym)
    auto base = [](Vec3Arg x, Vec3Arg y) { const Vec3 z = x.Cross(y).Normalized(); return Mat44(Vec4(x, 0), Vec4(z.Cross(x), 0), Vec4(z, 0), Vec4(0, 0, 0, 1)); };
    return (base(xm, ym) * base(xl, yl).Transposed3x3()).GetQuaternion().Normalized();
}
struct Sauf final : BodyFilter {
    BodyID a, b, c; bool ShouldCollide(const BodyID& i) const override { return i != a && i != b && i != c; }
    bool ShouldCollideLocked(const Body& b) const override { return b.GetObjectLayer() != 2; }  // le bras ne se vise pas
};
struct Pres final : CastShapeCollector { float f = 2; void AddHit(const ShapeCastResult& r) override { if (r.mFraction < f) { f = r.mFraction; UpdateEarlyOutFraction(f); } } };
}  // namespace

// MARK: liaisons
void Main::preparer() {
    auto& bi = in.monde.GetBodyInterfaceNoLock(); Ref<Shape> s = new SphereShape(.02f);
    for (Prise* p : {&droite_, &gauche_}) {
        BodyCreationSettings a(s, RVec3::sZero(), Quat::sIdentity(), EMotionType::Kinematic, 2), m(s, RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, 2);
        a.mAllowSleeping = m.mAllowSleeping = false; m.mLinearDamping = m.mAngularDamping = 0; m.mMaxAngularVelocity = 200;
        m.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided; m.mMassPropertiesOverride.mMass = MAIN_KG; m.mMassPropertiesOverride.mInertia = Mat44::sScale(MAIN_I);
        p->ancre = bi.CreateBody(a)->GetID(); p->main = bi.CreateBody(m)->GetID();
    }
}
static Ref<SixDOFConstraint> sixAxes(PhysicsSystem& m, const BodyID& a, const BodyID& b, Vec3Arg pa, Vec3Arg pb) {
    SixDOFConstraintSettings s; s.mSpace = EConstraintSpace::LocalToBodyCOM; s.mPosition1 = RVec3(pa); s.mPosition2 = RVec3(pb);
    auto& l = m.GetBodyLockInterfaceNoLock();
    Ref<SixDOFConstraint> c = static_cast<SixDOFConstraint*>(s.Create(*l.TryGetBody(a), *l.TryGetBody(b)));
    for (int i = 0; i < 6; ++i) c->SetMotorState(E6(i), EMotorState::Position);
    m.AddConstraint(c); return c;
}
static void regler(SixDOFConstraint& c, int de, float k, float amorti, float limite, float bas = -1) {
    for (int i = de; i < de + 3; ++i) { auto& m = c.GetMotorSettings(E6(i)); m.mSpringSettings = SpringSettings(ESpringMode::StiffnessAndDamping, k, amorti); if (de == 0) m.SetForceLimit(limite); else m.SetTorqueLimit(limite); }
    if (bas >= 0) c.GetMotorSettings(E6::TranslationY).SetForceLimits(-bas, limite);
}
void Main::lier(Prise& p, uint32_t corps, V local, float serreN, float serreNm) {
    auto& bi = in.monde.GetBodyInterfaceNoLock(); Body& o = *in.jolt(corps);
    const Quat q = o.GetRotation(); const RVec3 g = o.GetWorldTransform() * local; const Vec3 vg = o.GetPointVelocity(g);
    for (auto id : {p.ancre, p.main}) { if (!bi.IsAdded(id)) bi.AddBody(id, EActivation::Activate); bi.SetPositionAndRotation(id, g, q, EActivation::Activate); }
    bi.SetLinearAndAngularVelocity(p.main, vg, o.GetAngularVelocity()); bi.SetLinearAndAngularVelocity(p.ancre, Vec3::sZero(), Vec3::sZero()); bi.ActivateBody(o.GetID());
    p.bras = sixAxes(in.monde, p.ancre, p.main, Vec3::sZero(), Vec3::sZero());
    p.serre = sixAxes(in.monde, p.main, o.GetID(), Vec3::sZero(), local - o.GetShape()->GetCenterOfMass());
    // La prise : raide mais pas soudée ; le choc de la tête n'arrive dans la main qu'adouci.
    const float mo = 1 / o.GetMotionProperties()->GetInverseMass(), m = mo * MAIN_KG / (mo + MAIN_KG), w = 2 * JPH_PI * 70;
    regler(*p.serre, 0, m * w * w, 2 * .7f * m * w, serreN);
    const float i = MAIN_I; const float wr = 2 * JPH_PI * 60; regler(*p.serre, 3, i * wr * wr * 4, 2 * .7f * i * wr * 3, serreNm);
    p.s = {}; p.s.p = Vec3(g); p.s.q = q; p.active = true; p.corps = corps;
}
void Main::delier(Prise& p) {
    if (!p.active) return;
    in.monde.RemoveConstraint(p.bras); in.monde.RemoveConstraint(p.serre); p.bras = p.serre = nullptr;
    auto& bi = in.monde.GetBodyInterfaceNoLock(); bi.RemoveBody(p.ancre); bi.RemoveBody(p.main);
    if (in.jolt(p.corps)) bi.ActivateBody(in.corps[p.corps].jolt);
    p.active = false; p.corps = RIEN;
}
void Main::raideur(Prise& p, float hz, float hzTour, float force, float couple, float bas) {
    const float m = MAIN_KG + in.corps[p.corps].masse, w = 2 * JPH_PI * hz, wr = 2 * JPH_PI * hzTour, i = MAIN_I + inertie_;
    regler(*p.bras, 0, m * w * w, 2 * m * w, force, bas); regler(*p.bras, 3, i * wr * wr, 2 * i * wr, couple);
}
void Main::suivre(Suiveur& s, const But& b, float w, float vmax, float wmax, float dt) {
    auto borne = [](Vec3 a, float m) { const float l = a.Length(); return l > m ? a * (m / l) : a; };
    s.v = borne(s.v + (w * w * (b.p - s.p) - 2 * w * s.v) * dt, vmax); s.p += s.v * dt;
    const Vec3 e = vecteur(b.q * s.q.Conjugated());
    s.w = borne(s.w + (w * w * e - 2 * w * s.w) * dt, wmax); s.q = (depuis(s.w * dt) * s.q).Normalized();
}
void Main::mener(Prise& p, float dt) { in.monde.GetBodyInterfaceNoLock().MoveKinematic(p.ancre, RVec3(p.s.p), p.s.q, dt); }

// MARK: viser
float Main::dessus(V p, float rayon, float depart) const {
    Sauf f; if (droite_.active) f.a = in.corps[droite_.corps].jolt;
    if (clou_ != RIEN && in.jolt(clou_)) f.b = in.corps[clou_].jolt;
    CylinderShape c(.001f, rayon, 0); c.SetEmbedded();
    RShapeCast r = RShapeCast::sFromWorldTransform(&c, Vec3::sOne(), RMat44::sTranslation(RVec3(p.GetX(), depart, p.GetZ())), Vec3(0, -depart - .3f, 0));
    Pres h; ShapeCastSettings s; in.monde.GetNarrowPhaseQueryNoLock().CastShape(r, s, RVec3::sZero(), h, {}, {}, f);
    return h.f > 1 ? 0 : depart - h.f * (depart + .3f) - .001f;
}
static V3 sommet(const Corps& c) { float h = 0; for (auto& q : c.coques) for (auto& p : q) h = std::max(h, p.y); return {0, h, 0}; }
void Main::viser() {
    const Vec3 o = J(c_.oeil), d = J(c_.vers).NormalizedOr(-Vec3::sAxisZ());
    Sauf f; if (droite_.active) f.a = in.corps[droite_.corps].jolt;
    RRayCast r{RVec3(o), d * 4}; RayCastResult h; const bool touche = in.monde.GetNarrowPhaseQueryNoLock().CastRay(r, h, {}, {}, f);
    vise_ = RIEN; Vec3 p = o + d * (touche ? h.mFraction * 4 : 1.f); bool bon = touche;
    if (touche) vise_ = uint32_t(in.monde.GetBodyInterfaceNoLock().GetUserData(h.mBodyID)) - 1;
    // Une tête de clou fait sept millimètres : à moins de `pres`, le rayon la vise, mais l'écart reste entier. Un coup de travers reste de travers.
    const bool clouTenu = droite_.active && genre_ == Genre::Clou; const float pres = droite_.active ? (griffe_ ? .022f : .013f) : .007f;
    float mieux = pres; if (!clouTenu && phase_ != Phase::Admire) for (auto& c : in.corps) if (c.vivant && estClou(c) && c.id != droite_.corps && (touche || true)) {
        const Body& b = *in.jolt(c.id); const Vec3 t = Vec3(b.GetWorldTransform() * J(sommet(c)));
        const bool debout = b.GetRotation().RotateAxisY().GetY() > .6f; const float l = (t - o).Dot(d); if (l < .05f || (touche && l > h.mFraction * 4 + .12f)) continue;
        if (droite_.active) { if (!debout || std::fabs(d.GetY()) < .05f) continue; const Vec3 q = o + d * ((t.GetY() - o.GetY()) / d.GetY()); const float e = (q - t).Length(); if (e < mieux) { mieux = e; vise_ = c.id; p = q; bon = true; } }
        else for (const auto& s : c.coques) { Vec3 a(0, 1, 0), z(0, -1, 0); for (auto& x : s) { if (x.y < a.GetY()) a = J(x); if (x.y > z.GetY()) z = J(x); }  // toute la tige se prend
            const Vec3 A = Vec3(b.GetWorldTransform() * a), Z = Vec3(b.GetWorldTransform() * z); for (int k = 0; k <= 6; ++k) { const Vec3 q = A + (Z - A) * (k / 6.f); const float e = (q - o - d * (q - o).Dot(d)).Length(); if (e < mieux - 1e-4f) { mieux = e; vise_ = c.id; p = q; bon = true; } } }
    }
    if (bon) viseBrut_ = p;
    // Ce que la main ferait ici
    survol_ = {}; survol_.p = E(p); if (!bon || vise_ == RIEN || vise_ >= in.corps.size()) { vise_ = RIEN; return; }
    auto& c = in.corps[vise_]; const bool plante = estClou(c) && c.plante > .002f; const char* v = "";
    if (!droite_.active) { if (!c.fixe && !plante && vise_ != in.doigts) v = "Prendre"; }
    else if (genre_ == Genre::Outil && griffe_) v = estClou(c) ? c.plante > 0 ? "Arracher" : "" : c.objet.starts_with("boite") || c.objet.starts_with("couvercle") ? "Percer" : "Frapper";
    else if (genre_ == Genre::Outil) v = estClou(c) ? "Enfoncer" : c.matiere == Matiere::TerreCuite || c.matiere == Matiere::Verre ? "Casser" : "Frapper";
    else if (genre_ == Genre::Clou) v = c.matiere == Matiere::Pin || c.matiere == Matiere::Chene || c.matiere == Matiere::Frene ? "Planter" : "Poser";
    else v = "Poser";
    survol_.verbe = v; survol_.piece = c.pieces.empty() ? 0 : c.pieces[0].first; survol_.vise = *v != 0;
}

// MARK: où l'outil doit être
// Ce qui frappe : la face, ou les pointes de la griffe quand le marteau est retourné
std::pair<Vec3, Vec3> Main::bout() const {
    const auto& c = in.corps[droite_.corps]; const Modele& m = *in.modele(c.objet); if (!griffe_) return {J(m.frappeP), J(m.frappeN)};
    const Vec3 l = (J(m.mancheA) - J(m.mancheDe)).Normalized(), g = J(m.griffeN), n = (g - l * g.Dot(l)).Normalized(); float loin = -1;
    for (auto& k : c.coques) for (auto& v : k) loin = std::max(loin, J(v).Dot(n));
    Vec3 p = Vec3::sZero(); int q = 0; for (auto& k : c.coques) for (auto& v : k) if (J(v).Dot(n) > loin - .002f) { p += J(v); ++q; }
    return {p / float(q), n};
}
Main::But Main::outil(V t, float phi, float psi, float haut) const {
    const Modele& m = *in.modele(in.corps[droite_.corps].objet); const auto [fp, fn] = bout(); const Vec3 l = (J(m.mancheA) - J(m.mancheDe)).Normalized(), d = versSoi_, axe = (-d).Cross(HAUT);
    const Quat pose = repere(fn, l, -HAUT, d); const Vec3 main0 = t + pose * (local_ - fp);
    const Vec3 coude = main0 + (d * .97f + HAUT * .24f).Normalized() * AVANT_BRAS;            // le coude, un peu plus haut que la main
    const Quat tour = Quat::sRotation(axe, phi); const Vec3 main = coude + tour * (main0 - coude) + HAUT * (haut + .10f * phi);
    return {main, (Quat::sRotation(axe, psi) * pose).Normalized()};
}
Main::But Main::plane(float leve, bool aDistance) const {
    const Vec3 t(cible_.GetX(), haut_, cible_.GetZ()); But b;
    if (genre_ == Genre::Outil && griffe_ && !perce_) b = griffe(0, versSoi_ * .05f + HAUT * .035f);
    else if (genre_ == Genre::Outil) b = outil(t, PLANE_PHI * std::max(0.f, 1 - leve) + PHI_MAX * leve, PLANE_PSI * std::max(0.f, 1 - leve) + PSI_MAX * leve, PLANE * std::max(0.f, 1 - leve));
    else {
        const Quat q = tour_ * depart_; float bas = 1e9f; for (auto& c : in.corps[droite_.corps].coques) for (auto& p : c) bas = std::min(bas, (q * J(p)).GetY());
        b = {t + HAUT * ((q * local_).GetY() - bas + (genre_ == Genre::Clou ? .012f : .035f) + .26f * leve), q};
    }
    if (aDistance && approche_ > 0) b.p += (J(c_.oeil) - b.p) * approche_;
    if (passe_ < .22f) return {avantTour_.p + HAUT * .22f, avantTour_.q};
    b.p += HAUT * (.16f * (1 - doux((passe_ - .5f) / .35f)));  // l'outil qui se retourne passe au-dessus de ce qui dépasse
    // jamais dans l'œil
    if (const Vec3 e = b.p - J(c_.oeil); e.Length() < .20f) b.p = J(c_.oeil) + e.NormalizedOr(J(c_.vers)) * .20f;
    return b;
}
// Où la fente serre le clou : sous la tête, ou plus bas sur la tige quand il dépasse, car le levier ne tire droit que près du bois.
Vec3 Main::mord(uint32_t k) const {
    const Vec3 t(in.jolt(k)->GetWorldTransform().GetTranslation()); const float h = t.GetY() - dessus(t + versSoi_ * .022f, .006f, .45f);
    return Vec3(0, -std::clamp(h - .010f, .001f, .06f), 0);
}
Main::But Main::griffe(float tire, V ecart) const {
    const Modele& m = *in.modele(in.corps[droite_.corps].objet); const Vec3 l = (J(m.mancheA) - J(m.mancheDe)).Normalized(), g = J(m.griffeN), fente = J(m.griffeP) + g * .010f;
    const Vec3 gn = (g - l * g.Dot(l)).Normalized();
    Vec3 tete(cible_.GetX(), haut_, cible_.GetZ());
    const uint32_t k = clou_ != RIEN ? clou_ : vise_ != RIEN && estClou(in.corps[vise_]) ? vise_ : RIEN;
    if (k != RIEN && in.jolt(k)) tete = Vec3(in.jolt(k)->GetWorldTransform() * mord(k));
    // Le manche part penché vers l'avant, puis vient vers soi ; la tête roule sur le bois
    const float th = -.45f + 2.0f * tire, c = std::cos(th), s = std::sin(th); const Vec3 d = versSoi_;
    const Quat q = repere(gn, l, -(d * c - HAUT * s), HAUT * c + d * s);
    const Vec3 origine = tete - q * fente; return {origine + q * local_ + ecart, q};
}

// MARK: gestes
void Main::evenement(etabli::Genre g, float v) {
    auto& c = in.corps[droite_.corps]; Evenement e{}; e.genre = g; e.t = in.temps(); e.p = E(Vec3(in.jolt(c.id)->GetWorldTransform() * local_)); e.n = {0, 1, 0}; e.a = Matiere::Autre; e.b = c.matiere;
    e.pieceA = RIEN; e.pieceB = c.pieces.empty() ? 0 : c.pieces[0].first; e.vitesse = v; in.evenements.push_back(e);
}
void Main::saisir(uint32_t k, V point) {
    auto& c = in.corps[k]; Body& b = *in.jolt(k); const Modele* m = in.modele(c.objet); const Mat44 inv = b.GetWorldTransform().InversedRotationTranslation().ToMat44();
    local_ = inv * point; genre_ = estClou(c) ? Genre::Clou : m && m->manche && m->frappe ? Genre::Outil : Genre::Objet;
    if (genre_ == Genre::Outil) { const Vec3 a = J(m->mancheDe), z = J(m->mancheA), l = z - a; local_ = a + l * std::clamp((local_ - a).Dot(l) / l.LengthSq(), 0.f, 1.f); }
    if (genre_ == Genre::Clou) local_ = Vec3(0, -.012f, 0);
    const Vec3 r = local_ - b.GetShape()->GetCenterOfMass(); const Mat44 ii = b.GetMotionProperties()->GetLocalSpaceInverseInertia();
    inertie_ = 1 / std::max(1e-4f, (ii(0, 0) + ii(1, 1) + ii(2, 2)) / 3 * .6f) + c.masse * r.LengthSq();
    depart_ = genre_ == Genre::Clou ? Quat::sIdentity() : b.GetRotation(); tour_ = Quat::sIdentity(); griffe_ = false; leve_ = vLeve_ = voulu_ = tire_ = approche_ = 0; frappeVoulue_ = pose_ = false;
    if (k == in.doigts) ouvrirDoigts();
    lier(droite_, k, local_, genre_ == Genre::Clou ? 25.f : SERRE_N, genre_ == Genre::Clou ? .6f : SERRE_NM);
    in.outil = k; attend_ = true; phase_ = Phase::Prend; t_ = 0; cible_ = Vec3(b.GetWorldTransform() * local_); if (genre_ == Genre::Outil) cible_ = Vec3(b.GetCenterOfMassPosition()); vCible_ = Vec3::sZero(); haut_ = std::max(0.f, cible_.GetY() - .02f);
    evenement(etabli::Genre::Saisit, 0);
}
void Main::decrocher() {
    if (croc_) { in.monde.RemoveConstraint(croc_); croc_ = nullptr; }
    if (clou_ != RIEN && droite_.active) { degage_.push_back({droite_.corps, clou_, in.temps() + .25}); }  // encore dans la fente : ils se retouchent une fois séparés, sinon le clou saute
    clou_ = in.arrache = RIEN; accroche_ = 0; tire_ = 0;
}
void Main::lacher(bool) {
    if (!droite_.active) return; decrocher();
    evenement(etabli::Genre::Pose, in.jolt(droite_.corps)->GetPointVelocity(in.jolt(droite_.corps)->GetWorldTransform() * local_).Length());
    delier(droite_); in.outil = RIEN; in.enFrappe = false; phase_ = Phase::Vide; attend_ = true;
}
void Main::ouvrirDoigts() { delier(gauche_); in.doigts = RIEN; }
void Main::perdre(uint32_t k) {
    if (clou_ == k) decrocher();
    if (gauche_.active && gauche_.corps == k) ouvrirDoigts();
    if (droite_.active && droite_.corps == k) { decrocher(); delier(droite_); in.outil = RIEN; in.enFrappe = false; phase_ = Phase::Vide; attend_ = true; }
}
void Main::refaire(uint32_t k) {
    for (Prise* p : {&droite_, &gauche_}) if (p->active && p->corps == k) { const Suiveur s = p->s; const Vec3 l = p == &droite_ ? local_ : Vec3(0, -.012f, 0); delier(*p); lier(*p, k, l, p == &gauche_ ? 25.f : SERRE_N, p == &gauche_ ? .6f : SERRE_NM); p->s = s; }
}
void Main::ordre(const Commande& a, const Commande& b, int k, int n) {
    // Une prise se décide au premier pas du clic. Un déplacement entre deux images
    // doit viser le point cliqué, pas un objet traversé en chemin.
    // Une fois saisie, la pièce attend le relâchement du bouton. Tous les pas de
    // cette première image gardent la cible. Déplacer ou lever l'outil reste interpolé.
    const bool prise = b.appui && !a.appui && (!droite_.active || attend_);
    const float x = prise ? 1.f : float(k + 1) / float(n); c_ = b;
    auto mel = [x](V3 p, V3 q) { return V3{p.x + (q.x - p.x) * x, p.y + (q.y - p.y) * x, p.z + (q.z - p.z) * x}; };
    c_.oeil = mel(a.oeil, b.oeil); c_.vers = mel(a.vers, b.vers); c_.droite = mel(a.droite, b.droite); c_.haut = mel(a.haut, b.haut);
    c_.dx = b.dx / float(n); c_.dy = b.dy / float(n); c_.approche = b.approche / float(n);
    // Arrondi au soixante-millième : les sommes faites à 30 ou à 120 images par seconde donnent alors les mêmes nombres
    for (V3* v : {&c_.oeil, &c_.vers, &c_.droite, &c_.haut}) for (float* f : {&v->x, &v->y, &v->z}) *f = std::round(*f * 65536) / 65536;
    if (k) c_.retourner = c_.annuler = c_.lacher = c_.reposer = false;
}

// La pose voulue pendant le coup, x de 0 (levé) à 1 (contact)
Main::But Main::coup(float x) const {
    But b;
    if (genre_ == Genre::Outil) { const Vec3 t(cible_.GetX(), haut_, cible_.GetZ()); b = outil(t, (PLANE_PHI * std::max(0.f, 1 - leve0_) + PHI_MAX * leve0_) * (1 - x * x), (PLANE_PSI * std::max(0.f, 1 - leve0_) + PSI_MAX * leve0_) * (1 - std::pow(x, FOUET)), PLANE * std::max(0.f, 1 - leve0_) * (1 - x * x)); }
    else { b = plane(0, false); b.p += HAUT * ((.26f * leve0_ + .035f) * (1 - x * x) - .035f); }
    return b;
}
// La durée du geste : à peu près constante chez l'homme, plus longue quand le couple manque (outil lourd, pris au bout)
float Main::duree(float leve) const {
    if (genre_ == Genre::Objet) return std::max(.20f, std::sqrt(2 * .3f * leve * (MAIN_KG + in.corps[droite_.corps].masse) / (.6f * FORCE)));
    const float psi = PSI_MAX * leve; return std::max(.145f + .055f * std::min(leve, 1.f), std::sqrt(FOUET * (FOUET - 1) * psi * inertie_ / (.8f * COUPLE)));
}
// Où la face va toucher et à quelle vitesse, d'après le geste : la casse s'y prépare pendant la descente.
void Main::annoncer() {
    in.but = {cible_.GetX(), haut_, cible_.GetZ()}; in.butN = {0, 1, 0};
    Vec3 f = Vec3::sZero(); if (genre_ == Genre::Outil) f = bout().first - local_;
    const But a = coup(.98f), b = coup(1); in.butVite = ((b.p + b.q * f) - (a.p + a.q * f)).Length() / (.02f * duree_);
}

// Ce que ferait le coup s'il partait bientôt : la casse a le temps de se préparer, quel que soit le moment où l'on lâche.
void Main::prevenir() {
    in.visee = {}; const bool leve = phase_ == Phase::Leve, frappe = phase_ == Phase::Frappe; if (!droite_.active || genre_ == Genre::Clou || (griffe_ && !perce_) || !(leve || frappe || phase_ == Phase::Plane || phase_ == Phase::Rebond)) return;
    Vec3 p = cible_, v = vCible_; const float pas = .01f;  // la cible rejoint le pointeur : vite avant le coup, mollement pendant
    for (auto [w, temps] : {std::pair{24.f, frappe ? 0.f : leve ? .05f : .12f}, std::pair{9.f, frappe ? std::max(0.f, duree_ - float(t_)) : .16f}}) for (float t = 0; t < temps; t += pas) { v += (w * w * (viseBrut_ - p) - 2 * w * v) * pas; if (const float l = v.Length(); l > 2.5f) v *= 2.5f / l; p += v * pas; }
    const Modele* m = in.modele(in.corps[droite_.corps].objet); const float h = dessus(p, genre_ == Genre::Outil ? m->frappeRayon * .95f : .03f, .45f);
    const Vec3 cible = cible_; const float haut = haut_, leve0 = leve0_, d = duree_; const V3 but = in.but, butN = in.butN; const float butVite = in.butVite; cible_ = p; haut_ = h;
    auto si = [&](float l) { leve0_ = l; duree_ = duree(l); annoncer(); return in.butVite; };
    auto& z = in.visee; z.sur = true; z.geste = leve || frappe; const float l = frappe ? leve0 : leve ? std::max({voulu_, MIN_LEVE, leve_}) : MIN_LEVE; z.lache = si(l); z.p = in.but; if (!frappe && !(leve && frappeVoulue_)) { z.tenu = si(std::min(MAX_LEVE, l + .35f)); z.plein = si(MAX_LEVE); }
    cible_ = cible; haut_ = haut; leve0_ = leve0; duree_ = d; in.but = but; in.butN = butN; in.butVite = butVite;
}

// Pendant que le levier tire, l'autre main plaque le bois sur l'établi : elle rend au bois ce que le clou lui prend, sans le pousser plus loin.
void Main::plaquer(float dt) {
    Body& o = *in.jolt(droite_.corps); Body& c = *in.jolt(clou_); const Modele& m = *in.modele(in.corps[droite_.corps].objet);
    const Vec3 g = J(m.griffeN), l = (J(m.mancheA) - J(m.mancheDe)).Normalized(), gn = (g - l * g.Dot(l)).Normalized(), a = croc_->GetTotalLambdaPosition();
    Vec3 f = o.GetRotation() * (gn * a.GetX() + l * a.GetY() + gn.Cross(l) * a.GetZ()) / dt; if (f.GetY() <= 0) return; if (const float n = f.Length(); n > PLAQUE) f *= PLAQUE / n;
    Sauf s; s.a = o.GetID(); s.b = c.GetID(); const Vec3 t(c.GetWorldTransform().GetTranslation()), bas = c.GetRotation() * Vec3(0, -.10f, 0);
    RRayCast r{RVec3(t), bas}; RayCastResult h; if (!in.monde.GetNarrowPhaseQueryNoLock().CastRay(r, h, {}, {}, s)) return;
    if (Body* b = in.monde.GetBodyLockInterfaceNoLock().TryGetBody(h.mBodyID); b && b->IsDynamic()) b->AddForce(-f, RVec3(c.GetWorldTransform() * mord_));
}

// La griffe : approcher, passer sous la tête, puis tirer le manche vers soi.
void Main::griffer(float dt) {
    if (clou_ == RIEN) {
        if (c_.appui && !appuiAvant_ && vise_ != RIEN && estClou(in.corps[vise_]) && in.corps[vise_].plante > 0) { clou_ = vise_; accroche_ = 0; tire_ = 0; in.ignorer(droite_.corps, clou_, true); t_ = 0; }
        suivre(droite_.s, plane(0, true), 16, 2.f, 14, dt); raideur(droite_, 10, 7, FORCE, COUPLE); return;
    }
    if (!in.jolt(clou_)) { decrocher(); return; }
    t_ += dt; Body& o = *in.jolt(droite_.corps); Body& c = *in.jolt(clou_); const Modele& m = *in.modele(in.corps[droite_.corps].objet);
    const Vec3 g = J(m.griffeN), fente = J(m.griffeP) + g * .010f; if (!croc_) mord_ = mord(clou_); const Vec3 sous = mord_;
    if (!croc_) {
        const float a = 1 - doux(float(t_) / .35f); suivre(droite_.s, griffe(0, versSoi_ * (.05f * a) + HAUT * (.02f * a)), 22, 1.2f, 10, dt); raideur(droite_, 12, 9, FORCE, COUPLE);
        const float e = Vec3(o.GetWorldTransform() * fente - c.GetWorldTransform() * sous).Length();
        if (t_ > .3 && (e < .003f || (e < .012f && t_ > .7))) {
            // La tête repose sur les deux dents : elle glisse le long de la fente, tourne librement, et ne passe pas au travers.
            const Vec3 l = (J(m.mancheA) - J(m.mancheDe)).Normalized(), gn = (g - l * g.Dot(l)).Normalized();
            SixDOFConstraintSettings s; s.mSpace = EConstraintSpace::LocalToBodyCOM; s.mPosition1 = RVec3(fente - o.GetShape()->GetCenterOfMass()); s.mPosition2 = RVec3(sous - c.GetShape()->GetCenterOfMass());
            s.mAxisX1 = s.mAxisX2 = gn; s.mAxisY1 = s.mAxisY2 = l; s.SetLimitedAxis(E6::TranslationX, -.010f, .014f); s.SetLimitedAxis(E6::TranslationY, -.004f, .004f); s.SetLimitedAxis(E6::TranslationZ, -.003f, .003f);
            for (int i = 3; i < 6; ++i) s.mMaxFriction[i] = .006f;  // N·m, les dents pincent la tige : sorti, le clou reste dans la fente au lieu de tournoyer (supposé)
            croc_ = static_cast<SixDOFConstraint*>(s.Create(o, c)); in.monde.AddConstraint(croc_); in.monde.GetBodyInterfaceNoLock().ActivateBody(c.GetID()); in.arrache = clou_; accroche_ = in.temps();
            prise0_ = {droite_.s.p, droite_.s.q}; axe_ = HAUT.Cross(versSoi_); const Vec3 t = Vec3(c.GetWorldTransform() * sous); const float sol = dessus(t + versSoi_ * .022f, .006f, .45f), e = ROULE - std::clamp(t.GetY() - sol, 0.f, ROULE); pivot_ = Vec3(t.GetX(), sol + ROULE, t.GetZ()) + versSoi_ * std::sqrt(ROULE * ROULE - e * e);  // figés : suivre le clou qu'on tire ferait courir la main après elle-même
        } else if (t_ > 1.5 || (!c_.appui && t_ > .3)) decrocher();
        return;
    }
    const bool sorti = in.corps[clou_].plante <= 0;
    if (!sorti) plaquer(dt);
    if (c_.appui && !sorti) tire_ = std::clamp(tire_ + .9f * dt + 2.2f * c_.dy, 0.f, 1.f); else if (!sorti) tire_ = std::max(0.f, tire_ - 1.6f * dt);
    const Quat r = Quat::sRotation(axe_, 2.0f * tire_); But b{pivot_ + versSoi_ * (ROULE * 2.0f * tire_) + r * (prise0_.p - pivot_), (r * prise0_.q).Normalized()}; if (sorti) b.p += HAUT * .12f;  // le clou vient avec la griffe
    suivre(droite_.s, b, 20, 1.2f, 8, dt); raideur(droite_, 10, 7, sorti ? FORCE * .4f : FORCE_TIRE, sorti ? COUPLE : COUPLE_TIRE);
    if (in.corps[clou_].plante <= 0 && !c_.appui) decrocher();     // sorti : la main se relève, le clou tombe
    else if (!c_.appui && tire_ <= 0) decrocher();
}

void Main::avant(double pas) {
    const float dt = float(pas); if (in.pas % 12 == 0) in.visee.sur = false;
    if (in.pas % 16 == 0) std::erase_if(degage_, [&](const Degage& d) {
        const Body *o = in.jolt(d.outil), *c = in.jolt(d.clou); if (o && c) { if (clou_ == d.clou) return true; if (in.temps() < d.des || o->GetWorldSpaceBounds().Overlaps(c->GetWorldSpaceBounds())) return false; in.ignorer(d.outil, d.clou, false); } return true; });
    if (in.pas % 4 == 0 || (!droite_.active && c_.appui && !appuiAvant_ && !attend_)) viser();
    if (gauche_.active) {  // la main gauche tient le clou debout, sans l'empêcher de s'enfoncer
        if (in.corps[gauche_.corps].plante > .002f) ouvrirDoigts();
        else { raideur(gauche_, 8, 8, 22, .5f, 2.5f); mener(gauche_, dt); }
    }
    if (attend_ && !c_.appui) attend_ = false;
    const bool appui = c_.appui && !attend_, vient = appui && !appuiAvant_, part = !appui && appuiAvant_;
    if (!droite_.active) {
        phase_ = Phase::Vide; serrage_ = 0;
        if (vient && vise_ != RIEN && survol_.vise) saisir(vise_, viseBrut_);
        appuiAvant_ = appui; if (!droite_.active) return;
    }
    if (c_.lacher) { lacher(false); appuiAvant_ = appui; return; }
    if (c_.annuler && phase_ == Phase::Leve) { phase_ = Phase::Plane; t_ = 0; frappeVoulue_ = false; voulu_ = leve_ = vLeve_ = 0; attend_ = true; }  // le relâcher qui suit ne frappe pas
    if (c_.annuler && clou_ != RIEN) { decrocher(); attend_ = true; }
    if (c_.retourner && genre_ == Genre::Outil && in.modele(in.corps[droite_.corps].objet)->griffe && phase_ != Phase::Frappe) { decrocher(); griffe_ = !griffe_; passe_ = 0; avantTour_ = {droite_.s.p, droite_.s.q}; leve_ = vLeve_ = 0; frappeVoulue_ = false; if (phase_ == Phase::Leve || phase_ == Phase::Rebond) phase_ = Phase::Plane; }
    if (c_.reposer && phase_ != Phase::Repose) { decrocher(); phase_ = Phase::Repose; t_ = 0; griffe_ = false; }
    approche_ = std::clamp(approche_ + .6f * c_.approche, 0.f, .75f);

    // La cible suit le pointeur comme un bras : ni saut, ni retard qu'on ne sente pas
    { const float w = phase_ == Phase::Frappe ? 9.f : 24.f; const Vec3 e = viseBrut_ - cible_; vCible_ += (w * w * e - 2 * w * vCible_) * dt; if (const float l = vCible_.Length(); l > 2.5f) vCible_ *= 2.5f / l; cible_ += vCible_ * dt; }
    if (in.pas % 4 == 0 && phase_ != Phase::Admire && phase_ != Phase::Repose) {
        const Modele* m = in.modele(in.corps[droite_.corps].objet); float r = genre_ == Genre::Outil ? m->frappeRayon * .95f : genre_ == Genre::Clou ? .0015f : .03f;
        const Vec3 ici = cible_; float h = dessus(ici, r, .45f);
        if (phase_ == Phase::Plane || phase_ == Phase::Prend || phase_ == Phase::Rebond) h = std::max({h, dessus(ici, r + .012f, .45f), dessus(ici + vCible_ * .06f, r + .008f, .45f)});  // on passe par-dessus ce qui dépasse
        if (phase_ == Phase::Plane && genre_ == Genre::Outil && (!griffe_ || perce_)) {  // le manche aussi : au ras d'un clou planté, il l'accrochait et emportait la planche
            const But b = plane(0, false); const Vec3 de = b.p + b.q * (J(m->mancheDe) - local_), a = b.p + b.q * (J(m->mancheA) - local_), l = a - de, sol = Vec3(l.GetX(), 0, l.GetZ()); const float L = sol.Length();
            if (L > .05f) {
                BoxShape barre(Vec3(.016f, .001f, .5f * L + .02f), 0); barre.SetEmbedded(); Sauf f; f.a = in.corps[droite_.corps].jolt; if (clou_ != RIEN && in.jolt(clou_)) f.b = in.corps[clou_].jolt;
                const Quat q = Quat::sRotation(HAUT, std::atan2(sol.GetX(), sol.GetZ())); const Vec3 milieu = (de + a) * .5f;
                for (float v : {0.f, .07f, .14f}) {
                    const Vec3 c = milieu + vCible_ * v; RShapeCast r = RShapeCast::sFromWorldTransform(&barre, Vec3::sOne(), RMat44::sRotationTranslation(q, RVec3(c.GetX(), .45f, c.GetZ())), Vec3(0, -.75f, 0));
                    struct Haut final : CastShapeCollector { float f = 2; Vec3 p; void AddHit(const ShapeCastResult& r) override { if (r.mFraction < f) { f = r.mFraction; p = r.mContactPointOn2; UpdateEarlyOutFraction(f); } } } x;
                    in.monde.GetNarrowPhaseQueryNoLock().CastShape(r, ShapeCastSettings(), RVec3::sZero(), x, {}, {}, f); if (x.f > 1) continue;
                    const float k = std::clamp((x.p - vCible_ * v - de).Dot(sol) / (L * L), 0.f, 1.f); h = std::max(h, haut_ + .45f - x.f * .75f - .001f + .015f + .010f - (de.GetY() + l.GetY() * k));
                }
            }
        }
        const float montee = phase_ == Phase::Frappe || phase_ == Phase::Leve ? 1.f : (h > haut_ ? .20f : .06f); haut_ += (h - haut_) * montee;
        const Vec3 epaule = J(c_.oeil) + J(c_.droite) * .20f; if (phase_ != Phase::Frappe) versSoi_ = horizontal(epaule - cible_, versSoi_);
    }
    Body& o = *in.jolt(droite_.corps); auto& s = droite_.s; t_ += dt; passe_ = std::min(1.f, passe_ + dt); const bool admire = c_.tourner && phase_ != Phase::Frappe && phase_ != Phase::Repose && clou_ == RIEN;
    if (admire && phase_ != Phase::Admire) { phase_ = Phase::Admire; t_ = 0; tour_ = o.GetRotation() * depart_.Conjugated(); loin_ = .40f; }
    if (!admire && phase_ == Phase::Admire) { phase_ = Phase::Plane; t_ = 0; }

    const bool leger = genre_ == Genre::Clou; const float F = leger ? 18.f : FORCE, C = leger ? .4f : COUPLE;
    // Un clic venu pendant le coup ou le rebond compte pour le coup suivant
    suivant_ = (phase_ == Phase::Frappe || phase_ == Phase::Rebond) && (suivant_ || vient);
    switch (phase_) {
        case Phase::Vide: break;
        case Phase::Prend: {
            // La main se referme : la force vient d'abord, le poignet ensuite. Pris par un bout, l'outil pivote et traîne avant de décoller.
            const float x = float(t_); suivre(s, plane(0, false), 7, .9f, 4.5f, dt); raideur(droite_, 7, 5, F * doux(x / .2f), C * (.008f + .992f * doux((x - .26f) / .45f)));
            serrage_ = .5f; if (t_ > .75) { phase_ = Phase::Plane; t_ = 0; }
            break;
        }
        case Phase::Plane:
            serrage_ = .35f;
            perce_ = griffe_ && clou_ == RIEN && !(vise_ != RIEN && estClou(in.corps[vise_]) && in.corps[vise_].plante > 0);  // ailleurs que sur un clou planté, les pointes frappent
            if (griffe_ && !perce_) { griffer(dt); break; }
            if (vient && genre_ == Genre::Clou) { phase_ = Phase::Leve; t_ = 0; break; }
            if (vient) { phase_ = Phase::Leve; t_ = 0; leve_ = vLeve_ = 0; voulu_ = .10f; frappeVoulue_ = false; }
            suivre(s, plane(0, true), 24, 3.f, 16, dt); raideur(droite_, 11, 8, F, C);
            break;
        case Phase::Leve: {
            serrage_ = .7f;
            if (genre_ == Genre::Clou) {  // le clou descend, sa pointe touche, la main gauche le garde debout
                But b = plane(0, false); b.p -= HAUT * .0118f; suivre(s, b, 14, .5f, 8, dt); raideur(droite_, 10, 8, F, C);
                float bas = 0; for (auto& q : in.corps[droite_.corps].coques) for (auto& p : q) bas = std::min(bas, p.y);
                const Vec3 pointe = Vec3(o.GetWorldTransform() * Vec3(0, bas, 0)); const bool droit = o.GetRotation().RotateAxisY().GetY() > .99f && o.GetLinearVelocity().Length() < .05f;
                if (droit && pointe.GetY() < haut_ + .0012f) { const uint32_t k = droite_.corps; const Vec3 l = local_; evenement(etabli::Genre::Pose, .02f); delier(droite_); in.outil = RIEN; phase_ = Phase::Vide; attend_ = true; ouvrirDoigts(); lier(gauche_, k, l, 25, .6f); in.doigts = k; appuiAvant_ = appui; return; }
                if (t_ > 1.2) { phase_ = Phase::Plane; t_ = 0; }
                break;
            }
            if (appui && !frappeVoulue_) voulu_ = std::clamp(voulu_ + 1.15f * dt + 2.2f * c_.dy, .06f, MAX_LEVE);
            if (part) { frappeVoulue_ = true; voulu_ = std::max({voulu_, MIN_LEVE, leve_}); }
            const float w = frappeVoulue_ ? 48.f : 20.f; vLeve_ += (w * w * (voulu_ - leve_) - 2 * w * vLeve_) * dt; leve_ += vLeve_ * dt;
            suivre(s, plane(leve_, false), 30, 4.f, 22, dt); raideur(droite_, 14, 11, F, C);
            if (frappeVoulue_ && leve_ > voulu_ - .02f) {
                phase_ = Phase::Frappe; t_ = 0; leve0_ = leve_; in.enFrappe = true; const But b = plane(leve_, false); ecartP_ = s.p - b.p; ecartQ_ = vecteur(s.q * b.q.Conjugated());
                duree_ = duree(leve0_);
                annoncer();
            }
            break;
        }
        case Phase::Frappe: {
            serrage_ = 1; const float x = float(t_) / duree_, reste = std::max(0.f, 1 - x);
            const But b = coup(x);
            const Vec3 p = b.p + ecartP_ * reste; const Quat q = (depuis(ecartQ_ * reste) * b.q).Normalized();
            annoncer(); s.v = (p - s.p) / dt; s.w = vecteur(q * s.q.Conjugated()) / dt; s.p = p; s.q = q; raideur(droite_, 26, 24, F, C);
            if (x > 1.10f) { phase_ = Phase::Rebond; t_ = .1; in.enFrappe = false; }
            break;
        }
        case Phase::Rebond: {
            // La main accompagne : elle ne retient presque rien pendant le rebond, puis reprend l'outil
            const float x = doux((float(t_) - .05f) / .22f); serrage_ = .3f; leve_ = 0;
            suivre(s, plane(0, true), 9 + 9 * x, 3.f, 20, dt); raideur(droite_, 4 + 7 * x, 4 + 4 * x, 45 + (F - 45) * x, std::min(C, 5.f + (C - 5) * x));
            if (suivant_ && t_ > .09 && (!griffe_ || perce_)) { phase_ = Phase::Leve; t_ = 0; vLeve_ = 0; voulu_ = appui ? .10f : MIN_LEVE; frappeVoulue_ = !appui; }
            else if (t_ > .45) { phase_ = Phase::Plane; t_ = 0; }
            break;
        }
        case Phase::Admire: {
            serrage_ = .3f; loin_ = std::clamp(loin_ * std::exp(-c_.approche), .16f, .8f);
            tour_ = (Quat::sRotation(J(c_.haut).NormalizedOr(HAUT), 5.f * c_.dx) * Quat::sRotation(J(c_.droite).NormalizedOr(Vec3::sAxisX()), 5.f * c_.dy) * tour_).Normalized();
            const Quat q = (tour_ * depart_).Normalized(); Vec3 centre = J(c_.oeil) + J(c_.vers).NormalizedOr(-Vec3::sAxisZ()) * loin_;
            // Assez haut pour tourner sans cogner ce qui est dessous
            if (in.pas % 4 == 0) haut_ = dessus(centre, .12f, .45f);
            float bas = 0; for (auto& k : in.corps[droite_.corps].coques) for (auto& v : k) bas = std::min(bas, (q * (J(v) - o.GetShape()->GetCenterOfMass())).GetY());
            centre.SetY(std::max(centre.GetY(), haut_ - bas + .03f));
            suivre(s, {centre + q * (local_ - o.GetShape()->GetCenterOfMass()), q}, 13, 1.8f, 12, dt); raideur(droite_, 9, 7, F, C);
            break;
        }
        case Phase::Repose: {
            serrage_ = .3f; const Pose& d = in.corps[droite_.corps].depart; const Quat q = J(d.q); const Vec3 p = J(d.p) + q * local_, ici = Vec3(o.GetWorldTransform() * local_);
            const float plat = std::hypot(p.GetX() - ici.GetX(), p.GetZ() - ici.GetZ()); const float tour = vecteur(q * o.GetRotation().Conjugated()).Length();
            if (plat < .012f && tour < .12f) pose_ = true;
            suivre(s, {p + HAUT * (pose_ ? -.004f : std::max(.07f, .5f * std::min(plat, .25f))), q}, pose_ ? 7.f : 9.f, pose_ ? .16f : 1.2f, 7, dt); raideur(droite_, 8, 6, F, C);
            if (pose_ && ((o.GetWorldTransform().GetTranslation() - RVec3(J(d.p))).Length() < .004f || t_ > 3)) { lacher(true); appuiAvant_ = appui; return; }
            break;
        }
    }
    if (in.pas % 12 == 0) prevenir();
    mener(droite_, dt); appuiAvant_ = appui;
}

void Main::choc(const Contact& c) {
    if (!droite_.active || c.a != droite_.corps || phase_ != Phase::Frappe) return;
    // Le coup est donné : le bras repart de là où la main est vraiment
    phase_ = Phase::Rebond; t_ = 0; in.enFrappe = false;
    Body& m = *in.monde.GetBodyLockInterfaceNoLock().TryGetBody(droite_.main); auto& s = droite_.s; s.p = Vec3(m.GetPosition()); s.q = m.GetRotation(); s.v = m.GetLinearVelocity() * .3f; s.w = m.GetAngularVelocity() * .15f;
}
void Main::apres(double) { if (clou_ != RIEN && !in.jolt(clou_)) decrocher(); }
Vec3 Main::elanDonne(uint32_t k) const {
    Vec3 l = Vec3::sZero();
    for (const Prise* p : {&droite_, &gauche_}) if (p->active && p->corps == k) l += in.monde.GetBodyInterfaceNoLock().GetRotation(p->main) * p->serre->GetTotalLambdaMotorTranslation();
    return l;
}
Tenue Main::tenue() const {
    Tenue t; if (!droite_.active) return t; auto& c = in.corps[droite_.corps]; auto& bi = in.monde.GetBodyInterfaceNoLock();
    t.tient = true; t.piece = c.pieces.empty() ? 0 : c.pieces[0].first; t.main = {E(Vec3(bi.GetPosition(droite_.main))), E(bi.GetRotation(droite_.main))}; t.leve = std::clamp(phase_ == Phase::Leve ? leve_ : phase_ == Phase::Frappe ? leve0_ : tire_, 0.f, 1.f); t.force = serrage_; t.griffe = griffe_;
    if (genre_ == Genre::Outil) if (auto* m = in.modele(c.objet)) t.retournable = m->griffe;
    return t;
}
}  // namespace etabli
