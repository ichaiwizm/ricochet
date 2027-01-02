#version 450
#include "commun.glsl"
layout(location=0) in vec3 position;
layout(location=1) in vec3 normale;
layout(location=2) in vec4 couleur;
layout(location=3) in vec4 encreForme;   // nature, souplesse, trait, pièce (0..1)
layout(location=4) in vec2 uv;
layout(location=5) in vec4 place;        // position, échelle
layout(location=6) in vec4 tour;         // cosinus, sinus, rang, 0
layout(location=7) in vec4 matiere;      // rang de la page, rang du feuillet, relief/taille, mat
layout(location=0) out vec3 p;
layout(location=1) out vec3 n;
layout(location=2) out vec4 c;
layout(location=3) flat out vec4 e;
layout(location=4) out vec2 q;
layout(location=5) flat out vec4 m;
void main(){
    vec3 a=position*place.w;
    p=vec3(tour.x*a.x-tour.y*a.y,tour.y*a.x+tour.x*a.y,a.z)+place.xyz;
    p=vent(p,encreForme.y,rendu.z);
    n=vec3(tour.x*normale.x-tour.y*normale.y,tour.y*normale.x+tour.x*normale.y,normale.z);
    c=couleur; q=uv; m=matiere;
    e=vec4(round(encreForme.x*255.),encreForme.y,encreForme.z,fract(encreForme.w+tour.z*.61803));
    gl_Position=envers*vec4(p,1.);
}
