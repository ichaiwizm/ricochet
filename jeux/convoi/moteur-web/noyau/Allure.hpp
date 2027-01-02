#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>

namespace sm {

// La vitesse d'un corps au début du calcul de Jolt, une fois la pesanteur et les forces du pas ajoutées.
// why: Jolt prépare les liaisons pendant qu'il ajoute la pesanteur ; sur plusieurs cœurs, un pneu lisait sa vitesse tantôt avant, tantôt après, et la même explosion ne laissait pas tout à fait la même épave.
// Une liaison qui a besoin d'une vitesse pour se préparer la relève donc ici, d'un seul fil, avant le pas (`Interne::bouger`), et ne la relit jamais dans `SetupVelocityConstraint`.
struct Allure { JPH::Vec3 v = JPH::Vec3::sZero(), w = JPH::Vec3::sZero(); };
inline Allure allure(JPH::Body& b, JPH::Vec3Arg pesanteur, float h) {
    if (b.IsStatic()) return {};
    auto& m = *b.GetMotionProperties(); const Allure avant{m.GetLinearVelocity(), m.GetAngularVelocity()};
    if (!b.IsDynamic() || !b.IsActive()) return avant;
    // Le calcul de Jolt lui-même, puis on lui rend ses vitesses : le même résultat au bit près.
    if (b.GetApplyGyroscopicForce()) m.ApplyGyroscopicForceInternal(b.GetRotation(), h);
    m.ApplyForceTorqueAndDragInternal(b.GetRotation(), pesanteur, h);
    const Allure r{m.GetLinearVelocity(), m.GetAngularVelocity()};
    m.SetLinearVelocity(avant.v); m.SetAngularVelocity(avant.w); return r;
}

}
