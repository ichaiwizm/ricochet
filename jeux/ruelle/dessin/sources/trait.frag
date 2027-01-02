#version 450
#include "commun.glsl"
layout(location=0) in float travers;
layout(location=1) in float force;
layout(location=2) in vec3 p;
layout(location=0) out vec4 sortie;
void main(){ float r=abs(travers); float a=force*(1.-smoothstep(.72,1.2,r)); sortie=vec4(air(encre.rgb*.05+zenith.rgb*.012,p),a*.93); }
