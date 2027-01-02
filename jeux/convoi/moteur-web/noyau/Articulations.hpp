#pragma once
#include "Noyau.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

namespace sm {
// Déplace le centre de masse sans déplacer la coque. Garde le poids et l'inertie des habits.
JPH::MassProperties peserSegment(JPH::ShapeRefC& forme, const Grain&, const JPH::Shape& coque, JPH::Vec3 origine);
Pose posture(const Exemplaire&, int morceau);
}  // namespace sm
