#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/RegisterTypes.h>
#include <mutex>

namespace sm {
// La fabrique de types appartient au processus. Une seule inscription, même
// si l'établi et les objets de la galerie terminent de charger simultanément.
inline void preparerJolt() {
    static std::once_flag uneFois;
    std::call_once(uneFois, [] {
        JPH::RegisterDefaultAllocator();
        if (!JPH::Factory::sInstance) {
            JPH::Factory::sInstance = new JPH::Factory();
            JPH::RegisterTypes();
        }
    });
}
}
