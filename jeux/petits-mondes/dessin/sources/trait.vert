#version 430
#include "lavis.glsl"
uniform mat4 cadre;
uniform mat3 tour;
uniform vec4 pose;
uniform vec2 rendu;
uniform float pas;
uniform bool perspective;
in vec3 origine,fin;
in vec2 mine;
out float travers;
flat out float poids;
void main(){
    vec3 a=pose.xyz+tour*origine*pose.w;
    vec3 b=pose.xyz+tour*fin*pose.w;
    vec4 s=cadre*vec4(a,1.), t=cadre*vec4(b,1.);
    if(min(s.w,t.w)<.001){gl_Position=vec4(2.,2.,2.,1.);return;}
    vec2 delta=(s.xy/s.w-t.xy/t.w)*rendu;
    float portee=length(delta);
    vec2 norm=vec2(-delta.y,delta.x)/max(.001,portee);
    bool debut=(gl_VertexID&2)==0;
    vec4 p=debut?s:t;
    float pix=pas*(perspective?p.w:1.);
    float taille=mine.x*pose.w/pix;
    float intensite=jpPression(debut?a:b);
    travers=(gl_VertexID&1)==0?-1.:1.;
    poids=clamp(1.9*taille,.06,.86)*min(1.,portee*.19)*(int(mine.y)==5?.70:1.);
    p.xy += norm*travers*max(.89,taille)*intensite*p.w/rendu;
    p.z-=perspective?(.00006+.14*pix)/p.w:.00004+.00073*pix;
    gl_Position=p;
}
