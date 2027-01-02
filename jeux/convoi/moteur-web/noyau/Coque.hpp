#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/ScaleHelpers.h>
#include <atomic>

// La coque de Jolt, au bit près, qui garde ses points rentrés de l'arrondi.
// why: Jolt les recalcule, trois plans par point, à chaque paire examinée ; pendant une explosion c'était le premier coût de la recherche des contacts
class Coque final : public JPH::ConvexShape {
public:
    static constexpr JPH::EShapeSubType GENRE = JPH::EShapeSubType::UserConvex1;
    explicit Coque(JPH::ConvexHullShape* c) : ConvexShape(GENRE, c->GetMaterial()), dedans_(c), boite_(c->GetLocalBounds()) { ConvexShape::SetDensity(c->GetDensity()); }
    // La même matière au même endroit, que rien ne heurte.
    Coque(const Coque& c, bool traversee) : Coque(c.dedans_.GetPtr()) { SetUserData(c.GetUserData()); traversee_ = traversee; }
    static bool traversee(const JPH::Shape* s) { return s->GetSubType() == GENRE && static_cast<const Coque*>(s)->traversee_; }
    ~Coque() override { delete garde_.load(std::memory_order_acquire); }
    static const JPH::ConvexHullShape* de(const JPH::Shape* s) { return s->GetSubType() == GENRE ? static_cast<const Coque*>(s)->dedans_.GetPtr() : nullptr; }
    void SetDensity(float d) { ConvexShape::SetDensity(d); dedans_->SetDensity(d); }

    const Support* GetSupportFunction(ESupportMode mode, SupportBuffer& tampon, JPH::Vec3Arg echelle) const override {
        if (mode != ESupportMode::ExcludeConvexRadius || !JPH::ScaleHelpers::IsNotScaled(echelle)) return dedans_->GetSupportFunction(mode, tampon, echelle);
        Garde* g = garde_.load(std::memory_order_acquire);
        if (!g) {
            auto* n = new Garde; n->appui = dedans_->GetSupportFunction(mode, n->tampon, echelle);
            if (garde_.compare_exchange_strong(g, n, std::memory_order_acq_rel)) g = n; else delete n;
        }
        return g->appui;
    }

    JPH::Vec3 GetCenterOfMass() const override { return dedans_->GetCenterOfMass(); }
    JPH::AABox GetLocalBounds() const override { return boite_; }  // lue à chaque pas pour chaque morceau : un saut de mémoire de moins
    float GetInnerRadius() const override { return dedans_->GetInnerRadius(); }
    float GetVolume() const override { return dedans_->GetVolume(); }
    JPH::MassProperties GetMassProperties() const override { return dedans_->GetMassProperties(); }
    JPH::Vec3 GetSurfaceNormal(const JPH::SubShapeID& i, JPH::Vec3Arg p) const override { return dedans_->GetSurfaceNormal(i, p); }
    void GetSupportingFace(const JPH::SubShapeID& i, JPH::Vec3Arg d, JPH::Vec3Arg e, JPH::Mat44Arg m, SupportingFace& f) const override { dedans_->GetSupportingFace(i, d, e, m, f); }
    void GetSubmergedVolume(JPH::Mat44Arg m, JPH::Vec3Arg e, const JPH::Plane& s, float& tout, float& sous, JPH::Vec3& c JPH_IF_DEBUG_RENDERER(, JPH::RVec3Arg b)) const override { dedans_->GetSubmergedVolume(m, e, s, tout, sous, c JPH_IF_DEBUG_RENDERER(, b)); }
#ifdef JPH_DEBUG_RENDERER
    void Draw(JPH::DebugRenderer* r, JPH::RMat44Arg m, JPH::Vec3Arg e, JPH::ColorArg c, bool mat, bool fil) const override { dedans_->Draw(r, m, e, c, mat, fil); }
#endif
    bool CastRay(const JPH::RayCast& r, const JPH::SubShapeIDCreator& i, JPH::RayCastResult& t) const override { return dedans_->CastRay(r, i, t); }
    void CastRay(const JPH::RayCast& r, const JPH::RayCastSettings& s, const JPH::SubShapeIDCreator& i, JPH::CastRayCollector& c, const JPH::ShapeFilter& f = {}) const override { dedans_->CastRay(r, s, i, c, f); }
    void CollidePoint(JPH::Vec3Arg p, const JPH::SubShapeIDCreator& i, JPH::CollidePointCollector& c, const JPH::ShapeFilter& f = {}) const override { dedans_->CollidePoint(p, i, c, f); }
    void CollideSoftBodyVertices(JPH::Mat44Arg m, JPH::Vec3Arg e, const JPH::CollideSoftBodyVertexIterator& v, JPH::uint n, int k) const override { dedans_->CollideSoftBodyVertices(m, e, v, n, k); }
    void GetTrianglesStart(GetTrianglesContext& c, const JPH::AABox& b, JPH::Vec3Arg p, JPH::QuatArg q, JPH::Vec3Arg e) const override { dedans_->GetTrianglesStart(c, b, p, q, e); }
    int GetTrianglesNext(GetTrianglesContext& c, int n, JPH::Float3* t, const JPH::PhysicsMaterial** m = nullptr) const override { return dedans_->GetTrianglesNext(c, n, t, m); }
    void SaveBinaryState(JPH::StreamOut& s) const override { dedans_->SaveBinaryState(s); }  // rangée comme une coque de Jolt
    Stats GetStats() const override { return dedans_->GetStats(); }

private:
    struct Garde { SupportBuffer tampon; const Support* appui; };
    JPH::Ref<JPH::ConvexHullShape> dedans_;
    JPH::AABox boite_;
    bool traversee_ = false;
    mutable std::atomic<Garde*> garde_{nullptr};
};
