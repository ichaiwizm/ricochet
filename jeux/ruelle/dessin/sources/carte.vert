#version 450
#include "commun.glsl"
layout(location=0) in vec3 position;
layout(location=3) in vec4 encreForme;
layout(location=4) in vec2 uv;
layout(location=5) in vec4 place;
layout(location=6) in vec4 tour;
layout(location=7) in vec4 matiere;
layout(location=8) uniform int etage;
layout(location=0) out vec2 q;
layout(location=1) flat out vec4 m;
void main(){
    vec3 a=position*place.w;
    vec3 p=vec3(tour.x*a.x-tour.y*a.y,tour.y*a.x+tour.x*a.y,a.z)+place.xyz;
    p=vent(p,encreForme.y,rendu.z);
    q=uv; m=matiere;
    gl_Position=ombre[etage]*vec4(p,1.);
}
