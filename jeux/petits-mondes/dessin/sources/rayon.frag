#version 430
#include "rayon.glsl"
uniform sampler2D profondeur;
uniform vec3 oeil,avant;
uniform mat4 inverseCadre;
uniform bool perspective;
uniform float t;
flat in vec4 depart,axe;
out vec4 sortie;
void main(){
    vec2 uv=gl_FragCoord.xy/vec2(textureSize(profondeur,0));
    vec4 a=inverseCadre*vec4(2.*uv-1.,2.*texture(profondeur,uv).r-1.,1.);
    vec3 p=a.xyz/a.w;
    vec3 v=perspective?normalize(oeil-p):-avant;
    sortie=jpFaisceau(p,v,depart,axe,t,perspective?length(oeil-p):1000.);
}
