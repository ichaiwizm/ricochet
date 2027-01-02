#pragma once
#include "Allure.hpp"
#include "Differentiel.hpp"
#include "Mecanique.hpp"
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <algorithm>
#include <vector>

namespace sm {

// Une came : jusqu'où une charnière peut aller dépend de l'angle d'une autre, qui partage une pièce avec elle.
// why: changer la butée d'un pas à l'autre aurait relevé l'arme sans que rien ne le paie ; ici une seule poussée agit sur les trois pièces, et ce qui relève l'une freine l'autre d'autant.
class Came final : public JPH::TwoBodyConstraint {
public:
    JPH_OVERRIDE_NEW_DELETE
    // `mene` bascule entre ses corps 1 et 2 ; `guide` tourne entre `autre` et le corps 1 de `mene`, dans ce sens si `sens` vaut 1. Profil : angle du guide, plus bas, plus haut.
    Came(JPH::Body& a, JPH::Body& b, JPH::Body& autre, JPH::HingeConstraint* mene, JPH::HingeConstraint* guide, float sens, JPH::Vec3 axeMene, JPH::Vec3 axeGuide, const std::vector<V3>& profil)
        : TwoBodyConstraint(a, b, JPH::GearConstraintSettings()), mene(mene), guide(guide), autre_(&autre), sens_(sens), axeMene_(axeMene), axeGuide_(axeGuide), profil_(profil) {}
    JPH::Ref<JPH::HingeConstraint> mene, guide;
    // Les deux limites pour cet angle du guide, et leur pente. Hors du profil, rien.
    // `bientot` : l'angle à la fin du pas ; c'est la pente de là-bas qui compte, sinon elle entrerait d'un pas dans un coin du profil.
    static bool limites(const std::vector<V3>& p, float x, float bientot, float (&l)[2], float (&pente)[2]) {
        if (p.size() < 2 || bientot < p.front()[0] || bientot > p.back()[0]) return false;
        size_t i = 1; while (i + 1 < p.size() && bientot > p[i][0]) ++i;
        const float large = std::max(p[i][0] - p[i - 1][0], 1e-4f);
        for (int c = 0; c < 2; ++c) { pente[c] = (p[i][c + 1] - p[i - 1][c + 1]) / large; l[c] = p[i - 1][c + 1] + pente[c] * (x - p[i - 1][0]); }
        return true;
    }
    JPH::BodyID autre() const { return autre_->GetID(); }

    JPH::EConstraintSubType GetSubType() const override { return JPH::EConstraintSubType::User3; }
    void NotifyShapeChanged(const JPH::BodyID&, JPH::Vec3Arg) override {}
    void relever(JPH::Vec3Arg pesanteur, float h) { tour_ = allure(*mBody1, pesanteur, h).w - allure(*autre_, pesanteur, h).w; }  // avant chaque pas
    void SetupVelocityConstraint(float dt) override {
        const int avant = cote_; preparer(dt);
        if (cote_ != avant) total_ = 0;
        marge_ = std::max(0.f, ecart_) / dt;  // elle s'arrête au contact, pas avant ni après
    }
    void ResetWarmStart() override { total_ = 0; }
    void WarmStartVelocityConstraint(float r) override { total_ *= r; pousser(total_); }
    bool SolveVelocityConstraint(float) override {
        if (cote_ < 0) return false;
        const float t = std::max(0.f, total_ - masse_ * (vitesse() + marge_)), q = t - total_; total_ = t; pousser(q); return q != 0;
    }
    bool SolvePositionConstraint(float, float part) override {
        preparer(0); if (cote_ < 0 || ecart_ > -1e-4f) return false;
        const float q = -part * masse_ * ecart_;
        for (int i = 0; i < 3; ++i) if (corps(i).IsDynamic()) corps(i).AddRotationStep(m_[i] * q);
        return true;
    }
    bool IsActive() const override { return TwoBodyConstraint::IsActive() && (mBody1->IsActive() || mBody2->IsActive()); }
    void BuildIslands(JPH::uint32 rang, JPH::IslandBuilder& iles, JPH::BodyManager& tous) override {
        TwoBodyConstraint::BuildIslands(rang, iles, tous);
        if (autre_->IsActive() && autre_->IsDynamic()) iles.LinkBodies((mBody1->IsActive() ? mBody1 : mBody2)->GetIndexInActiveBodiesInternal(), autre_->GetIndexInActiveBodiesInternal());
    }
    JPH::uint BuildIslandSplits(JPH::LargeIslandSplitter& s) const override { s.AssignToNonParallelSplit(mBody2); s.AssignToNonParallelSplit(autre_); return s.AssignToNonParallelSplit(mBody1); }
#ifdef JPH_DEBUG_RENDERER
    void DrawConstraint(JPH::DebugRenderer*) const override {}
#endif
    JPH::Ref<JPH::ConstraintSettings> GetConstraintSettings() const override { return nullptr; }
    JPH::Mat44 GetConstraintToBody1Matrix() const override { return JPH::Mat44::sIdentity(); }
    JPH::Mat44 GetConstraintToBody2Matrix() const override { return JPH::Mat44::sIdentity(); }

private:
    JPH::Body& corps(int i) const { return i == 0 ? *mBody1 : i == 1 ? *mBody2 : *autre_; }
    float vitesse() const { float v = 0; for (int i = 0; i < 3; ++i) v += j_[i].Dot(corps(i).GetAngularVelocity()); return v; }
    void preparer(float dt) {
        float l[2], pente[2]; cote_ = -1;
        const JPH::Vec3 a = (sens_ > 0 ? *autre_ : *mBody1).GetRotation() * axeGuide_ * sens_; const float g = guide->GetCurrentAngle();
        if (!limites(profil_, g, g + tour_.Dot(a) * dt, l, pente)) { total_ = 0; return; }
        const float x = mene->GetCurrentAngle(), bas = x - l[0], haut = l[1] - x;
        cote_ = bas < haut ? 0 : 1; ecart_ = std::min(bas, haut);
        // L'écart en vitesse : l'angle mené moins la pente fois celui du guide, ou l'inverse au plus haut.
        const float s = cote_ ? -1.f : 1.f;
        const JPH::Vec3 u = mBody1->GetRotation() * axeMene_ * s, w = a * (-s * pente[cote_]);
        j_[0] = w - u; j_[1] = u; j_[2] = -w;
        float k = 0; for (int i = 0; i < 3; ++i) { m_[i] = corps(i).IsDynamic() ? corps(i).GetInverseInertia().Multiply3x3(j_[i]) : JPH::Vec3::sZero(); k += j_[i].Dot(m_[i]); }
        masse_ = k > 1e-12f ? 1 / k : 0;
    }
    void pousser(float q) { if (q != 0) for (int i = 0; i < 3; ++i) if (corps(i).IsDynamic()) corps(i).GetMotionProperties()->AddAngularVelocityStep(m_[i] * q); }
    JPH::Body* autre_;
    float sens_; JPH::Vec3 axeMene_, axeGuide_, j_[3]{}, m_[3]{};
    std::vector<V3> profil_; JPH::Vec3 tour_ = JPH::Vec3::sZero();
    int cote_ = -1; float ecart_ = 0, marge_ = 0, masse_ = 0, total_ = 0;
};

}
