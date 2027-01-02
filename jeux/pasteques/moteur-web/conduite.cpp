// Le camion, sa benne et ce qu'elle porte, calculés par Jolt. La page donne le terrain et les objets, puis lit des places et des rotations.
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/RegisterTypes.h>
#include <emscripten.h>
#include <memory>
#include <vector>
#define PONT extern "C" EMSCRIPTEN_KEEPALIVE
using namespace JPH;

namespace {
constexpr float PAS = 1.f / 120, RAYON = .505f, CASSE = 5.2f;   // CASSE : m/s, la vitesse de choc qu'une pastèque ne supporte pas
constexpr ObjectLayer FIXE = 0, MOBILE = 1, MIETTE = 2;   // MIETTE : un quartier, qui ne heurte pas les autres quartiers
struct Couches final : BroadPhaseLayerInterface { uint GetNumBroadPhaseLayers() const override { return 2; } BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer l) const override { return BroadPhaseLayer(l == FIXE ? 0 : 1); } };
struct Large final : ObjectVsBroadPhaseLayerFilter { bool ShouldCollide(ObjectLayer a, BroadPhaseLayer b) const override { return a != FIXE || b.GetValue() == 1; } };
struct Paires final : ObjectLayerPairFilter { bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override { return (a != FIXE || b != FIXE) && !(a == MIETTE && b == MIETTE); } };
enum Genre { TERRE = 0, CAMION = 1, PASTEQUE = 2, OBJET = 3, QUARTIER = 4 };
struct Choc { int a, b; Vec3 p; float v; };
struct Ecoute final : ContactListener {
    std::vector<Choc> chocs;
    void OnContactAdded(const Body& a, const Body& b, const ContactManifold& m, ContactSettings&) override {
        const Vec3 p = Vec3(m.GetWorldSpaceContactPointOn1(0)); const float v = std::fabs((a.GetPointVelocity(RVec3(p)) - b.GetPointVelocity(RVec3(p))).Dot(m.mWorldSpaceNormal));
        if (v > .7f) chocs.push_back({int(a.GetUserData()), int(b.GetUserData()), p, v});
    }
};
struct Corps { BodyID id; int genre, sorte, groupe; Vec3 avant; Quat tourne; bool la; };   // sorte : l'objet de la page ; groupe : son quartier
struct Monde {
    Couches couches; Large large; Paires paires; Ecoute ecoute; PhysicsSystem s; TempAllocatorImpl temp{24 << 20}; JobSystemSingleThreaded travail{cMaxPhysicsJobs};
    std::vector<Corps> corps; std::vector<BodyID> fixes; Ref<VehicleConstraint> vehicule; BodyID camion; Ref<VehicleCollisionTester> palpeur;
    Mat44 roues[6], rouesAvant[6]; float reste = 0, volant = 0, gaz = 0; int nombre = 0;
    Monde() { s.Init(4096, 0, 8192, 4096, couches, large, paires); s.SetGravity(Vec3(0, -9.81f, 0)); s.SetContactListener(&ecoute); }
};
std::unique_ptr<Monde> m;
std::vector<Ref<Shape>> formes;       // par sorte d'objet
std::vector<float> masses;
Ref<Shape> caisse, quartiers[8];
std::vector<float> etat, evenements; int graine = 1;
float hasard() { graine = graine * 1103515245 + 12345; return float((graine >> 8) & 0xffff) / 65535.f; }
Ref<Shape> enveloppe(const float* p, int n) { Array<Vec3> l; for (int i = 0; i < n; ++i) l.push_back(Vec3(p[3 * i], p[3 * i + 1], p[3 * i + 2])); ConvexHullShapeSettings c(l, .008f); auto r = c.Create(); return r.IsValid() ? r.Get() : Ref<Shape>(new BoxShape(Vec3::sReplicate(.05f), .005f)); }
BodyInterface& bi() { return m->s.GetBodyInterfaceNoLock(); }
int ajouter(const Shape* f, Vec3 p, Quat q, int genre, int sorte, int groupe, float masse, float frotte, float rebond, Vec3 v = Vec3::sZero(), Vec3 w = Vec3::sZero()) {
    BodyCreationSettings c(f, RVec3(p), q, EMotionType::Dynamic, genre == QUARTIER ? MIETTE : MOBILE); c.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia; c.mMassPropertiesOverride.mMass = masse; c.mFriction = frotte; c.mRestitution = rebond; c.mLinearVelocity = v; c.mAngularVelocity = w; c.mAngularDamping = .25f; c.mLinearDamping = .02f;
    if (genre == PASTEQUE) c.mMotionQuality = EMotionQuality::LinearCast;
    const int k = int(m->corps.size()); c.mUserData = uint64(k + 1); const BodyID id = bi().CreateAndAddBody(c, EActivation::Activate); m->corps.push_back({id, genre, sorte, groupe, p, q, true}); return k;
}
void fabriquerCamion() {
    StaticCompoundShapeSettings c; auto boite = [&](float x0, float x1, float y0, float y1, float z0, float z1) { c.AddShape(Vec3((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), Quat::sIdentity(), new BoxShape(Vec3((x1 - x0) / 2, (y1 - y0) / 2, (z1 - z0) / 2), .01f)); };
    boite(-5.6f, .75f, .62f, 1.0f, -.45f, .45f);      // le châssis
    boite(-1.75f, .74f, 1.0f, 1.62f, -.85f, .85f);    // le capot
    boite(-2.1f, -.85f, 1.0f, 2.42f, -1.15f, 1.15f);  // la cabine
    boite(-5.71f, -2.46f, 1.09f, 1.3f, -1.11f, 1.11f);   // le plancher, épais pour que rien ne le traverse
    boite(-5.71f, -2.46f, 1.3f, 1.84f, -1.2f, -1.06f); boite(-5.71f, -2.46f, 1.3f, 1.84f, 1.06f, 1.2f);   // les ridelles
    boite(-5.8f, -5.67f, 1.3f, 1.84f, -1.2f, 1.2f); boite(-2.56f, -2.4f, 1.3f, 1.84f, -1.2f, 1.2f);        // le hayon et l'avant
    caisse = OffsetCenterOfMassShapeSettings(Vec3(0, -.42f, 0), c.Create().Get()).Create().Get();
}
}

PONT float* m_memoire(int n) { static std::vector<float> l; l.resize(size_t(n)); return l.data(); }
PONT void m_debut() {
    static bool pret = false; if (!pret) { pret = true; RegisterDefaultAllocator(); Factory::sInstance = new Factory; RegisterTypes(); fabriquerCamion(); }
    formes.clear(); masses.clear(); m.reset(); m = std::make_unique<Monde>();
}
// 512 hauteurs par côté, à un mètre, à partir de -256.
PONT void m_terrain(const float* h) {
    HeightFieldShapeSettings c(h, Vec3(-256, 0, -256), Vec3(1, 1, 1), 512); auto r = c.Create(); if (!r.IsValid()) return;
    BodyCreationSettings b(r.Get(), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, FIXE); b.mFriction = .85f; bi().CreateAndAddBody(b, EActivation::DontActivate);
}
PONT void m_murs(const float* p, int n, const uint32_t* f, int k) {
    VertexList s; IndexedTriangleList t; for (int i = 0; i < n; ++i) s.push_back(Float3(p[3 * i], p[3 * i + 1], p[3 * i + 2])); for (int i = 0; i + 2 < k; i += 3) t.push_back(IndexedTriangle(f[i], f[i + 1], f[i + 2]));
    MeshShapeSettings c(s, t); auto r = c.Create(); if (!r.IsValid()) return; BodyCreationSettings b(r.Get(), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, FIXE); b.mFriction = .7f; bi().CreateAndAddBody(b, EActivation::DontActivate);
}
PONT int m_forme(const float* p, int n, float masse) { formes.push_back(enveloppe(p, n)); masses.push_back(masse); return int(formes.size()) - 1; }
PONT void m_quartier(int k, const float* p, int n) { quartiers[k] = enveloppe(p, n); }
PONT void m_fixe(int sorte, float x, float y, float z, float ech, float qx, float qy, float qz, float qw) {
    BodyCreationSettings b(new ScaledShape(formes[size_t(sorte)], Vec3::sReplicate(ech)), RVec3(x, y, z), Quat(qx, qy, qz, qw).Normalized(), EMotionType::Static, FIXE); b.mFriction = .7f; bi().CreateAndAddBody(b, EActivation::DontActivate);
}
// Un tronc ou un poteau : seul ce qui est à hauteur du camion compte.
PONT void m_tronc(float x, float y, float z, float r, float h) { BodyCreationSettings b(new BoxShape(Vec3(r, h / 2, r), .01f), RVec3(x, y + h / 2, z), Quat::sIdentity(), EMotionType::Static, FIXE); bi().CreateAndAddBody(b, EActivation::DontActivate); }

// Une partie neuve : tout ce qui bouge s'en va, le lieu reste.
PONT void m_partie(float x, float y, float z, float cap, int charge, int sorte) {
    if (m->vehicule) { m->s.RemoveStepListener(m->vehicule); m->s.RemoveConstraint(m->vehicule); m->vehicule = nullptr; }
    for (auto& c : m->corps) if (c.la) { bi().RemoveBody(c.id); bi().DestroyBody(c.id); } m->corps.clear(); m->ecoute.chocs.clear(); evenements.clear(); m->reste = m->volant = m->gaz = 0; graine = 77;
    const Quat q = Quat::sRotation(Vec3::sAxisY(), cap); const Vec3 p(x, y + .03f, z);
    const int k = ajouter(caisse, p, q, CAMION, 0, 0, 4200, .45f, .05f); m->camion = m->corps[size_t(k)].id; bi().SetMotionQuality(m->camion, EMotionQuality::LinearCast);
    VehicleConstraintSettings v; v.mUp = Vec3::sAxisY(); v.mForward = Vec3::sAxisX(); v.mMaxPitchRollAngle = DegreesToRadians(55);
    const float X[3] = {0, 0, -4.52f}; const float XM = -3.3f;
    for (int i = 0; i < 6; ++i) {
        auto* w = new WheelSettingsWV; const float lx = i / 2 == 0 ? X[0] : i / 2 == 1 ? XM : X[2];
        w->mPosition = Vec3(lx, RAYON + .29f, i % 2 ? .82f : -.82f); w->mSuspensionDirection = Vec3(0, -1, 0); w->mSteeringAxis = Vec3::sAxisY(); w->mWheelUp = Vec3::sAxisY(); w->mWheelForward = Vec3::sAxisX();
        w->mSuspensionMinLength = .1f; w->mSuspensionMaxLength = .42f; w->mSuspensionSpring.mFrequency = 1.5f; w->mSuspensionSpring.mDamping = .42f; w->mRadius = RAYON; w->mWidth = .3f; w->mInertia = 12; w->mMaxSteerAngle = i < 2 ? DegreesToRadians(32) : 0; w->mMaxBrakeTorque = 7500; w->mMaxHandBrakeTorque = i < 2 ? 0 : 9000;
        w->mLongitudinalFriction = LinearCurve(); w->mLongitudinalFriction.AddPoint(0, 0); w->mLongitudinalFriction.AddPoint(.06f, 1.25f); w->mLongitudinalFriction.AddPoint(.2f, 1.05f); w->mLateralFriction = LinearCurve(); w->mLateralFriction.AddPoint(0, 0); w->mLateralFriction.AddPoint(3, 1.25f); w->mLateralFriction.AddPoint(20, 1.05f);
        v.mWheels.push_back(w);
    }
    for (int i = 0; i < 3; ++i) { VehicleAntiRollBar b; b.mLeftWheel = 2 * i; b.mRightWheel = 2 * i + 1; b.mStiffness = 9000; v.mAntiRollBars.push_back(b); }
    auto* w = new WheeledVehicleControllerSettings; w->mEngine.mMaxTorque = 900; w->mEngine.mMinRPM = 700; w->mEngine.mMaxRPM = 2800; w->mEngine.mInertia = 1.2f; w->mTransmission.mMode = ETransmissionMode::Auto; w->mTransmission.mGearRatios = {5.2f, 3.2f, 2.1f, 1.45f, 1.05f}; w->mTransmission.mReverseGearRatios = {-4.8f}; w->mTransmission.mSwitchTime = .25f; w->mTransmission.mClutchReleaseTime = .2f; w->mTransmission.mSwitchLatency = .35f; w->mTransmission.mShiftUpRPM = 2300; w->mTransmission.mShiftDownRPM = 1150; w->mTransmission.mClutchStrength = 30;
    w->mDifferentials.resize(3); for (int i = 0; i < 3; ++i) { auto& d = w->mDifferentials[size_t(i)]; d.mLeftWheel = 2 * i; d.mRightWheel = 2 * i + 1; d.mDifferentialRatio = 5; d.mEngineTorqueRatio = i ? .4f : .2f; } w->mDifferentialLimitedSlipRatio = 1.4f; v.mController = w;
    Body& b = *m->s.GetBodyLockInterfaceNoLock().TryGetBody(m->camion); m->vehicule = new VehicleConstraint(b, v); m->palpeur = new VehicleCollisionTesterCastCylinder(MOBILE, .08f); m->vehicule->SetVehicleCollisionTester(m->palpeur); m->s.AddConstraint(m->vehicule); m->s.AddStepListener(m->vehicule);
    for (int i = 0; i < 6; ++i) m->roues[i] = m->rouesAvant[i] = Mat44(m->vehicule->GetWheelWorldTransform(uint(i), Vec3::sAxisZ(), Vec3::sAxisY()));
    // Les pastèques, couchées en rangs dans la benne.
    const int R = 7, L = 5;
    for (int i = 0; i < charge; ++i) { const int c = i / L % R, l = i % L, e = i / (R * L); const Vec3 o(-5.35f + .43f * c + (l % 2 ? .08f : 0), 1.32f + .36f * e, (float(l) - (L - 1) / 2.f) * .41f); const Quat t = (q * Quat::sRotation(Vec3::sAxisY(), 6.28f * hasard())).Normalized(); ajouter(formes[size_t(sorte)], p + q * o, t, PASTEQUE, sorte, 0, 8, .55f, .12f); }
    m->nombre = charge;
}
PONT int m_poser(int sorte, float x, float y, float z, float lacet) { const int k = ajouter(formes[size_t(sorte)], Vec3(x, y + .02f, z), Quat::sRotation(Vec3::sAxisY(), lacet), OBJET, sorte, 0, std::max(4.f, masses[size_t(sorte)]), .6f, .15f); bi().DeactivateBody(m->corps[size_t(k)].id); return k; }

namespace {
void briser(int k, Vec3 v) {
    auto& c = m->corps[size_t(k)]; const Vec3 p = bi().GetPosition(c.id), w = bi().GetAngularVelocity(c.id); const Quat q = bi().GetRotation(c.id); const int s = c.sorte; c.la = false; bi().RemoveBody(c.id); bi().DestroyBody(c.id);
    for (int i = 0; i < 8; ++i) { const Vec3 o = q * Vec3(i & 1 ? .1f : -.1f, i & 2 ? .085f : -.085f, i & 4 ? .085f : -.085f); ajouter(quartiers[i], p + .05f * o.Normalized(), q, QUARTIER, s, i + 1, 1, .7f, .05f, v * .7f + o.Normalized() * (1.f + 1.3f * hasard()) + Vec3(0, .7f, 0), w + Vec3(hasard() - .5f, hasard() - .5f, hasard() - .5f) * 9); }
}
void pas() {
    for (auto& c : m->corps) if (c.la) { c.avant = bi().GetPosition(c.id); c.tourne = bi().GetRotation(c.id); } std::copy(m->roues, m->roues + 6, m->rouesAvant);
    m->s.Update(PAS, 1, &m->temp, &m->travail);
    for (int i = 0; i < 6; ++i) m->roues[i] = Mat44(m->vehicule->GetWheelWorldTransform(uint(i), Vec3::sAxisZ(), Vec3::sAxisY()));
    auto chocs = std::move(m->ecoute.chocs); m->ecoute.chocs.clear();
    for (auto& c : chocs) {
        int casse = 0; for (int x : {c.a, c.b}) if (x > 0) { const int k = x - 1; if (m->corps[size_t(k)].la && m->corps[size_t(k)].genre == PASTEQUE && c.v > CASSE) { casse = 1; briser(k, bi().GetLinearVelocity(m->corps[size_t(k)].id)); } }
        auto genre = [&](int x) { return float(x > 0 ? m->corps[size_t(x - 1)].genre : 0); }; if (evenements.size() < 400) evenements.insert(evenements.end(), {float(casse), c.p.GetX(), c.p.GetY(), c.p.GetZ(), c.v, genre(c.a), genre(c.b), 0});
    }
}
}
// gaz de -1 à 1, frein et frein à main de 0 à 1, volant de -1 (gauche) à 1.
PONT void m_avancer(float dt, float gaz, float frein, float volant, float main) {
    evenements.clear(); m->reste += std::min(dt, .1f); auto* c = static_cast<WheeledVehicleController*>(m->vehicule->GetController());
    while (m->reste >= PAS) {
        m->reste -= PAS; const float v = bi().GetLinearVelocity(m->camion).Length(), fin = 1 / (1 + v * v / 110), but = volant * fin; m->volant += std::clamp(but - m->volant, -2.6f * PAS, 2.6f * PAS); m->gaz += std::clamp(gaz - m->gaz, -6 * PAS, 2.2f * PAS);
        c->SetDriverInput(v > 19 && m->gaz > 0 ? 0 : m->gaz, m->volant, frein, main); if (gaz || frein || volant) bi().ActivateBody(m->camion); pas();
    }
}
// Par corps : genre, sorte, groupe, présent, place, rotation, dans la benne. Les sept premiers sont la caisse et ses roues.
PONT float* m_etat() {
    etat.clear(); const float k = m->reste / PAS; Mat44 dedans; 
    auto mettre = [&](int g, int s, int u, bool la, Vec3 p, Quat q, bool benne) { etat.insert(etat.end(), {float(g), float(s), float(u), la ? 1.f : 0.f, p.GetX(), p.GetY(), p.GetZ(), q.GetX(), q.GetY(), q.GetZ(), q.GetW(), benne ? 1.f : 0.f}); };
    for (size_t i = 0; i < m->corps.size(); ++i) {
        auto& c = m->corps[i]; if (!c.la) { mettre(c.genre, c.sorte, c.groupe, false, Vec3::sZero(), Quat::sIdentity(), false); continue; }
        const Vec3 p = c.avant + k * (Vec3(bi().GetPosition(c.id)) - c.avant); const Quat q = c.tourne.SLERP(bi().GetRotation(c.id), k);
        if (!i) dedans = Mat44::sRotationTranslation(q, p).InversedRotationTranslation(); const Vec3 l = dedans * p; mettre(c.genre, c.sorte, c.groupe, true, p, q, i && l.GetX() > -5.75f && l.GetX() < -2.4f && std::fabs(l.GetZ()) < 1.15f && l.GetY() > 1.2f && l.GetY() < 3.4f);
        if (!i) for (int r = 0; r < 6; ++r) { const Mat44 &a = m->rouesAvant[r], &b = m->roues[r]; mettre(CAMION, 0, r + 1, true, a.GetTranslation() + k * (b.GetTranslation() - a.GetTranslation()), a.GetQuaternion().SLERP(b.GetQuaternion(), k), false); }
    }
    return etat.data();
}
PONT int m_nombre() { return int(etat.size()); }
PONT float* m_evenements() { return evenements.data(); }
PONT int m_evenementsNombre() { return int(evenements.size()); }
PONT float* m_bord() {
    static float t[8]; auto* c = static_cast<WheeledVehicleController*>(m->vehicule->GetController()); const Vec3 v = bi().GetLinearVelocity(m->camion); const Quat q = bi().GetRotation(m->camion);
    t[0] = v.Dot(q * Vec3::sAxisX()); t[1] = c->GetEngine().GetCurrentRPM(); t[2] = float(c->GetTransmission().GetCurrentGear()); t[3] = (q * Vec3::sAxisY()).GetY(); t[4] = m->volant; t[5] = 0; for (auto* w : m->vehicule->GetWheels()) if (w->HasContact()) t[5] += 1; t[6] = v.Length(); return t;
}
