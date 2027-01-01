#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace sm::houle {
// Deux trains d'ondes en mètres et secondes. Une seule définition pour les
// points mobiles de la coque et les échantillons fixes de la surface libre.
struct Train {
    double x,y,pulsation,gain;
    double phase(double u,double v) const { return x*u+y*v; }
};
constexpr Train clapot{.22,.49,2.12,1}, travers{-.71,.98,3.43,1./3};
inline float part(float profondeur) { return std::clamp(profondeur/.37f,0.f,1.f); }

using Phase=std::array<float,4>;
inline Phase lieu(float x,float y,float amplitude) {
    const auto a=clapot.phase(x,y), b=travers.phase(x,y);
    return {float(amplitude*clapot.gain*std::sin(a)),float(amplitude*clapot.gain*std::cos(a)),
            float(amplitude*travers.gain*std::sin(b)),float(amplitude*travers.gain*std::cos(b))};
}
inline Phase instant(double t) {
    const auto a=clapot.pulsation*t, b=travers.pulsation*t;
    return {float(std::cos(a)),float(-std::sin(a)),float(std::cos(b)),float(-std::sin(b))};
}
inline float ecart(const Phase& p, const Phase& t) {
    return p[0]*t[0]+p[1]*t[1]+p[2]*t[2]+p[3]*t[3];
}
} // namespace sm::houle
