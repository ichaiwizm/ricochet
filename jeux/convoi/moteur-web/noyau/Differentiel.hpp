#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/GearConstraint.h>
#include <Jolt/Physics/IslandBuilder.h>
#include <Jolt/Physics/LargeIslandSplitter.h>

// why: Jolt est construit sans RTTI ; la classe ci-dessous réclame quand même la fiche de sa mère, que personne ne lit.
#if !defined(_WIN32)
#ifdef __APPLE__
extern const void* const ficheDeuxCorps[2] __asm__("__ZTIN3JPH17TwoBodyConstraintE");
#else
extern const void* const ficheDeuxCorps[2] __asm__("_ZTIN3JPH17TwoBodyConstraintE");
#endif
__attribute__((weak, used)) const void* const ficheDeuxCorps[2] = {nullptr, "N3JPH17TwoBodyConstraintE"};
#endif

namespace sm {

// Un différentiel : les deux demi-arbres font ensemble deux fois le tour du porte-satellites. L'un freiné, l'autre va d'autant plus vite.
class Differentiel final : public JPH::TwoBodyConstraint {
public:
    JPH_OVERRIDE_NEW_DELETE
    Differentiel(JPH::Body& gauche, JPH::Body& droite, JPH::Body& porte, JPH::Vec3 axe) : TwoBodyConstraint(gauche, droite, JPH::GearConstraintSettings()), porte_(&porte), axe_(axe) {}
    float GetTotalLambda() const { return total_; }

    JPH::EConstraintSubType GetSubType() const override { return JPH::EConstraintSubType::User1; }
    void NotifyShapeChanged(const JPH::BodyID&, JPH::Vec3Arg) override {}
    void SetupVelocityConstraint(float) override {
        float k = 0;
        for (int i = 0; i < 3; ++i) {
            const JPH::Body& c = corps(i);
            j_[i] = c.GetRotation() * axe_ * (i == 2 ? -2.f : 1.f);
            m_[i] = c.IsDynamic() ? c.GetMotionProperties()->MultiplyWorldSpaceInverseInertiaByVector(c.GetRotation(), j_[i]) : JPH::Vec3::sZero();
            k += j_[i].Dot(m_[i]);
        }
        masse_ = k > 1e-12f ? 1 / k : 0; if (!masse_) total_ = 0;
    }
    void ResetWarmStart() override { total_ = 0; }
    void WarmStartVelocityConstraint(float r) override { total_ *= r; pousser(total_); }
    bool SolveVelocityConstraint(float) override {
        float v = 0; for (int i = 0; i < 3; ++i) v += j_[i].Dot(corps(i).GetAngularVelocity());
        const float q = -masse_ * v; total_ += q; pousser(q); return q != 0;
    }
    bool SolvePositionConstraint(float, float) override { return false; }  // les angles se recalent dans Mecanique::caler
    bool IsActive() const override { return TwoBodyConstraint::IsActive() && (mBody1->IsActive() && mBody2->IsActive() && porte_->IsActive()); }
    void BuildIslands(JPH::uint32 rang, JPH::IslandBuilder& iles, JPH::BodyManager&) override {
        const auto a = mBody1->GetIndexInActiveBodiesInternal();
        iles.LinkBodies(a, mBody2->GetIndexInActiveBodiesInternal()); iles.LinkBodies(a, porte_->GetIndexInActiveBodiesInternal()); iles.LinkConstraint(rang, a);
    }
    JPH::uint BuildIslandSplits(JPH::LargeIslandSplitter& s) const override { s.AssignToNonParallelSplit(mBody2); s.AssignToNonParallelSplit(porte_); return s.AssignToNonParallelSplit(mBody1); }
#ifdef JPH_DEBUG_RENDERER
    void DrawConstraint(JPH::DebugRenderer*) const override {}
#endif
    JPH::Ref<JPH::ConstraintSettings> GetConstraintSettings() const override { return nullptr; }
    JPH::Mat44 GetConstraintToBody1Matrix() const override { return JPH::Mat44::sIdentity(); }
    JPH::Mat44 GetConstraintToBody2Matrix() const override { return JPH::Mat44::sIdentity(); }

private:
    JPH::Body& corps(int i) const { return i == 0 ? *mBody1 : i == 1 ? *mBody2 : *porte_; }
    void pousser(float q) { if (q != 0) for (int i = 0; i < 3; ++i) if (corps(i).IsDynamic()) corps(i).GetMotionProperties()->AddAngularVelocityStep(m_[i] * q); }
    JPH::Body* porte_;
    JPH::Vec3 axe_, j_[3]{}, m_[3]{};
    float masse_ = 0, total_ = 0;
};

}
