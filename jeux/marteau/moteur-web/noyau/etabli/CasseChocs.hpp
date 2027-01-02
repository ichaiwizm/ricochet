#pragma once
// Un tas de morceaux, c'est cent paires de coques à comparer à chaque pas. Jolt les compare une par une ; ici elles se comparent toutes ensemble, sur plusieurs
// fils, dès que Jolt demande la première. Jolt reçoit ensuite chaque réponse à son tour, dans son ordre : rien ne change pour lui.
// Une réponse ne sert que si elle a été calculée avec exactement les mêmes places et les mêmes réglages ; sinon la paire se recalcule.
#include <algorithm>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/ShapeFilter.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include "CasseFils.hpp"

namespace etabli::casse {
class Chocs {
public:
    /// `sauter` : cette paire n'a rien à dire à ce pas.
    /// `proche` : pour ce corps, un contact ne se cherche pas plus loin que le chemin du pas. Monde prend pour tous celui du plus rapide ; dans un tas, presque tous sont lents.
    Chocs(JPH::PhysicsSystem& monde, const uint64_t& pas, double dt, std::function<bool(const JPH::Body&)> proche, std::function<bool(const JPH::Body&, const JPH::Body&)> sauter) : monde(monde), pas(pas), dt(float(dt)), proche(std::move(proche)), sauter(std::move(sauter)) {
        if (monde.GetSimShapeFilter()) return;
        monde.SetSimCollideBodyVsBody([this](const JPH::Body& a, const JPH::Body& b, JPH::Mat44Arg ta, JPH::Mat44Arg tb, JPH::CollideShapeSettings& s, JPH::CollideShapeCollector& c, const JPH::ShapeFilter& f) { comparer(a, b, ta, tb, s, c, f); });
    }
    ~Chocs() { monde.SetSimCollideBodyVsBody(&JPH::PhysicsSystem::sDefaultSimCollideBodyVsBody); }
    Chocs(const Chocs&) = delete;
private:
    struct Releve final : JPH::CollideShapeCollector { std::vector<JPH::CollideShapeResult>* l; void AddHit(const JPH::CollideShapeResult& r) override { l->push_back(r); } };
    struct Paire { const JPH::Body *p = nullptr, *q = nullptr; JPH::Mat44 ta, tb; JPH::CollideShapeSettings s; std::vector<JPH::CollideShapeResult> touches; };
    static constexpr size_t ASSEZ = 48;  // en dessous, réveiller d'autres fils coûte plus que le calcul
    static uint64_t cle(JPH::BodyID a, JPH::BodyID b) { return uint64_t(a.GetIndexAndSequenceNumber()) << 32 | b.GetIndexAndSequenceNumber(); }
    static bool voisins(const JPH::Body& a, const JPH::Body& b, float d) { JPH::AABox z = a.GetWorldSpaceBounds(); z.ExpandBy(JPH::Vec3::sReplicate(d)); return z.Overlaps(b.GetWorldSpaceBounds()); }
    void comparer(const JPH::Body& a, const JPH::Body& b, JPH::Mat44Arg ta, JPH::Mat44Arg tb, JPH::CollideShapeSettings& s, JPH::CollideShapeCollector& c, const JPH::ShapeFilter& f) {
        if (sauter(a, b)) return; const bool ici = proche(a) || proche(b); if (ici) s.mMaxSeparationDistance = portee(a, b, s.mMaxSeparationDistance);
        if (vu != pas) { vu = pas; std::swap(voulues, demandees); demandees.clear(); prevoir(s); }
        if (ici && !voisins(a, b, s.mMaxSeparationDistance)) return;
        if (!(ici && a.IsActive() && b.IsActive())) demandees.push_back({a.GetID(), b.GetID()});  // les autres se retrouvent seules au pas suivant
        const uint64_t k = cle(a.GetID(), b.GetID()); auto it = std::lower_bound(rangs.begin(), rangs.end(), std::pair{k, uint32_t(0)});
        if (it != rangs.end() && it->first == k) if (const Paire& x = paires[it->second]; x.p == &a && x.ta == ta && x.tb == tb && x.s.mMaxSeparationDistance == s.mMaxSeparationDistance && x.s.mActiveEdgeMovementDirection == s.mActiveEdgeMovementDirection) {
            for (auto& t : x.touches) { if (c.ShouldEarlyOut()) break; c.AddHit(t); } return; }
        JPH::PhysicsSystem::sDefaultSimCollideBodyVsBody(a, b, ta, tb, s, c, f);
    }
    static float bras(const JPH::Body& k) { const JPH::AABox z = k.GetShape()->GetLocalBounds(); return z.GetCenter().Length() + z.GetExtent().Length(); }
    float portee(const JPH::Body& a, const JPH::Body& b, float d) const {
        float v = ((a.IsStatic() ? JPH::Vec3::sZero() : a.GetLinearVelocity()) - (b.IsStatic() ? JPH::Vec3::sZero() : b.GetLinearVelocity())).Length(); for (const JPH::Body* k : {&a, &b}) if (!k->IsStatic()) v += k->GetAngularVelocity().Length() * bras(*k);  // des éclats partis ensemble ne se rejoignent que de ce qui les sépare
        return std::min(d, .0003f + 1.2f * v * dt);
    }
    void prevoir(const JPH::CollideShapeSettings& modele) {
        n = 0; rangs.clear(); const float loin = monde.GetPhysicsSettings().mSpeculativeContactDistance;
        auto prendre = [&](const JPH::Body* a, const JPH::Body* b) {
            const bool ici = proche(*a) || proche(*b); float d = a->IsSensor() || b->IsSensor() ? 0.f : loin; if (ici) d = portee(*a, *b, d); if (!voisins(*a, *b, d)) return;
            if (n == paires.size()) paires.emplace_back(); rangs.push_back({cle(a->GetID(), b->GetID()), uint32_t(n)}); Paire& x = paires[n++]; x.p = a; x.q = b; x.s = modele; x.touches.clear(); x.s.mMaxSeparationDistance = d; x.s.mActiveEdgeMovementDirection = a->GetLinearVelocity() - b->GetLinearVelocity();
            x.ta = JPH::Mat44::sRotation(a->GetRotation()); x.tb = b->GetCenterOfMassTransform().PostTranslated(-a->GetCenterOfMassPosition()).ToMat44();
        };
        auto& corps = monde.GetBodyLockInterfaceNoLock();
        for (auto& [ia, ib] : voulues) { const JPH::Body *a = corps.TryGetBody(ia), *b = corps.TryGetBody(ib); if (a && b && (a->IsActive() || b->IsActive()) && !(a->IsActive() && b->IsActive() && (proche(*a) || proche(*b)))) prendre(a, b); }
        // Les morceaux éveillés, deux à deux : même ceux qui viennent de naître ou de se rejoindre sont prévus. Jolt met le plus petit numéro devant.
        eveilles.clear(); const JPH::BodyID* l = monde.GetActiveBodiesUnsafe(JPH::EBodyType::RigidBody); for (uint32_t i = 0, k = monde.GetNumActiveBodies(JPH::EBodyType::RigidBody); i < k; ++i) if (const JPH::Body* b = corps.TryGetBody(l[i]); b && b->IsDynamic()) eveilles.push_back({b, proche(*b)});
        std::sort(eveilles.begin(), eveilles.end(), [](auto& a, auto& b) { return a.first->GetID() < b.first->GetID(); });
        for (size_t i = 0; i < eveilles.size(); ++i) for (size_t j = i + 1; j < eveilles.size(); ++j) if (auto [a, pa] = eveilles[i]; pa || eveilles[j].second) if (const JPH::Body* b = eveilles[j].first; voisins(*a, *b, loin) && a->GetCollisionGroup().CanCollide(b->GetCollisionGroup()) && !sauter(*a, *b)) prendre(a, b);
        if (n < ASSEZ) { n = 0; rangs.clear(); return; } std::sort(rangs.begin(), rangs.end());
        Equipe::commune().faire(n, [&](size_t i) { Paire& x = paires[i]; Releve r; r.l = &x.touches; JPH::CollideShapeSettings s = x.s; JPH::PhysicsSystem::sDefaultSimCollideBodyVsBody(*x.p, *x.q, x.ta, x.tb, s, r, {}); });
    }
    JPH::PhysicsSystem& monde; const uint64_t& pas; const float dt; std::function<bool(const JPH::Body&)> proche; std::function<bool(const JPH::Body&, const JPH::Body&)> sauter; uint64_t vu = ~0ull; size_t n = 0; std::vector<std::pair<uint64_t, uint32_t>> rangs; std::vector<std::pair<const JPH::Body*, bool>> eveilles; std::vector<Paire> paires; std::vector<std::pair<JPH::BodyID, JPH::BodyID>> voulues, demandees;
};
}  // namespace etabli::casse
