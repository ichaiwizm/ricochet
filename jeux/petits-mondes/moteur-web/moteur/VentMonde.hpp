#pragma once
// Généré par outils/japon/rendu/metal.py à partir de lavis.glsl.
#include "Promenade.hpp"
namespace ventMonde {
using std::sin;
inline float dot(P3 a,P3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline P3 operator*(float k,P3 a) { return a*k; }
inline P3 jpVent(P3 p,float souplesse,float t) {
    float souffle=.031f*sin(2.07f*t + dot(p,P3{-.74f,-.45f,.81f}));
    souffle += .011f*sin(4.12f*t + dot(p,P3{-1.18f,.59f,2.7f}));
    return p + souplesse*souffle*P3{1.f,.51f,.21f};
}
}
