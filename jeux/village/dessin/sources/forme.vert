#version 430
#include "lavis.glsl"
uniform mat4 cadre;
uniform mat3 tour;
uniform vec4 pose;
uniform int numero;
uniform float t;
uniform bool celeste;
in vec3 position, normale;
in vec4 couleur, encre;
out vec3 n;
out float auDessus;
out vec4 c;
flat out vec3 e;
void main(){
    vec3 p=pose.xyz + tour*position*pose.w;
    auDessus=p.z;
    gl_Position=cadre*vec4(jpVent(p,encre.y,t),1.);
    n=tour*normale;
    c=couleur;
    e=vec3(JPClimat==3 && celeste?(encre.x*255.>9.5?15.:14.):encre.x*255.,encre.z,mod(encre.w*255.+float(numero*71),256.)/255.);
}
