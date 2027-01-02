#pragma once
// Ce qui est planté dans le sol, vu comme une charpente : pour chaque morceau, la section qui le porte et tout ce qu'elle porte.
// Elle ne change que lorsqu'un lien casse. Lecture : `Planter.inc`.
#include "Noyau.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <mutex>

namespace sm {
struct Plante {
    JPH::BodyID corps;
    int exemplaire = 0;
    JPH::Ref<JPH::TwoBodyConstraint> prise;  // avec le sol
    JPH::Vec3 pied = JPH::Vec3::sZero();     // dans le repère de l'objet
    float force = 0, couple = 0;             // ce que l'ancrage tient, N et N.m
    JPH::Vec3 effort = JPH::Vec3::sZero(), moment = JPH::Vec3::sZero();  // ce qu'il retient en ce moment
    struct Section {
        int grain, parent;                   // parent : rang de la section qui le porte, -1 au pied
        bool souple;                         // un feuillage : il plie, il ne porte rien
        std::vector<int> liens, porte;       // les liens coupés par la section ; les morceaux qu'elle porte, lui compris
        JPH::Vec3 centre; float aire, longueur;
    };
    std::vector<Section> sections;           // du pied vers les bouts
    std::vector<int> pieds;                  // les morceaux que la terre tient
    std::vector<int> rang;                   // grain - premier grain -> section, ou -1
    int premier = 0;
    // Le dernier vent sous lequel elle a été jugée : ux, uz, rafales.
    float vent[3] = {-1, 0, 0}; bool tient = false, jugee = false;
    float souffle = 0;                       // m/s, le plus fort palier qu'il a connu sous ce vent, s'il peut le casser
    // Ses deux dernières formes pliées, par l'heure du vent.
    struct Pli { double t = -1e18; AirGPU air{}; std::vector<Pose> poses; };
    mutable std::mutex verrou; mutable Pli plis[2]; mutable int dernier = 0;
};
}  // namespace sm
