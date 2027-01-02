#version 450
#include "matiere.glsl"
layout(location=0) in vec2 q;
layout(location=1) flat in vec4 m;
void main(){ if(m.x>=0. && lire(m,q).a<.5) discard; }
